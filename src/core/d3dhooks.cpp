// Direct3D 9 device hooks: the plugins' device hook chains, the frame and reset points, screenshots, frame timing
// and a one-frame tracer.
//
// The hooks patch the device's vtable (shared by every device of this class in d3d9.dll), so every caller
// goes through them, Ribosome's own code included. They exist to find out, from the running game, how
// Spore's frame binds render targets, depth buffers and viewports: the ground truth for rendering the 3D
// scene at a higher resolution.
//
// Tracing: create <home>\trace.request; the frame after the next Present is written to <home>\trace.txt.
// Render-target and depth-buffer creations are logged to ribosome.log whenever they happen.
//
// Plugins hook the same methods (api->hook_device, ChainDeviceMethod): their detours go inside Ribosome's own
// hooks, which call g_real[slot], so the tracer sees what the game asks for. Supersampling and the scene
// screenshot live in graphics.dll (src/graphics/supersample.cpp) that way.
//
// Screenshots: Ctrl+Shift+S (or <home>\shot.request, or a test drive's `shot`) ask the plugins first
// (api->on_screenshot; graphics.dll saves the supersampled scene); when none takes it, the screen is saved.
//
// Frame timing: every ten seconds ribosome.log gets a "perf:" line (frame rate, frame times, and the time spent
// inside Present, which grows when the GPU is the bottleneck).
//
// Facts from the decompilation: rw::graphics::Device::ShowRaster (0x011f8120) is Present (the device's,
// or a swap chain's when the raster has one), and cRenderer::Render calls it before the layers, so one
// Present-to-Present span is one frame. cRenderer + 0x654 holds the number of the layer being drawn.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "core.h"

namespace ribosome {

namespace {

constexpr uint32_t kCurrentLayer = 0x654;  // cRenderer: number of the layer being drawn
constexpr size_t kMaxEvents = 20000;

// ---- vtable slots (IDirect3DDevice9) ----
enum Slot {
    kReset = 16, kGetViewport = 48, kPresent = 17, kGetBackBuffer = 18, kCreateTexture = 23, kCreateRenderTarget = 28, kCreateDepthStencil = 29,
    kUpdateSurface = 30, kGetRenderTargetData = 32, kStretchRect = 34, kColorFill = 35, kSetRenderTarget = 37,
    kGetRenderTarget = 38, kSetDepthStencil = 39, kGetDepthStencil = 40, kClear = 43, kSetViewport = 47,
    kSetTexture = 65, kSetScissorRect = 75, kDrawPrimitive = 81, kDrawIndexedPrimitive = 82,
    kDrawPrimitiveUP = 83, kDrawIndexedPrimitiveUP = 84, kSetVertexShaderConstantF = 94,
};
constexpr int kSwapChainPresent = 3;

void* g_real[128];  // original device functions, by slot
unsigned long long g_frameNumber = 0;  // Presents so far (bone capture)
void* g_realSwapPresent = nullptr;
struct Hooked {
    int slot;
    void* hook;
};
std::vector<Hooked> g_hooked;  // what Install patched, for the trace's ownership check

std::string ModuleOf(const void* p)
{
    HMODULE m = nullptr;
    wchar_t name[MAX_PATH] = L"?";
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCWSTR>(p), &m))
        GetModuleFileNameW(m, name, MAX_PATH);
    std::wstring n(name);
    size_t slash = n.find_last_of(L"\\/");
    return Utf8(slash == std::wstring::npos ? n : n.substr(slash + 1));
}

template <class F> F Real(int slot) { return reinterpret_cast<F>(g_real[slot]); }

bool Patch(void** vtbl, int slot, void* hook, void** saveTo)
{
    if (vtbl[slot] == hook)
        return true;
    DWORD old;
    if (!VirtualProtect(&vtbl[slot], sizeof(void*), PAGE_READWRITE, &old))
        return false;
    *saveTo = vtbl[slot];
    vtbl[slot] = hook;
    VirtualProtect(&vtbl[slot], sizeof(void*), old, &old);
    return true;
}

// ---- the tracer ----
CRITICAL_SECTION g_lock;
bool g_armed = false, g_tracing = false;
std::string g_out;
size_t g_events = 0;
IDirect3DSurface9 *g_bb = nullptr, *g_ds0 = nullptr;  // identity only (not owned)
IDirect3DSurface9 *g_curRT = nullptr, *g_curDS = nullptr;
std::map<std::tuple<int, void*, void*>, int> g_draws;  // (layer, RT, DS) -> draw calls
// (layer, how the vertices are placed) -> draw calls: "shader", "fixed" or "screen" (pre-transformed, in pixels)
std::map<std::pair<int, std::string>, int> g_drawKinds;
std::set<std::tuple<int, DWORD, void*>> g_sampled;     // (layer, stage, texture) already reported
unsigned g_presents = 0;

// ---- device state ----
IDirect3DSurface9* g_autoDS = nullptr;       // the device's automatic depth buffer (identity only)
UINT g_bbW = 0, g_bbH = 0;                   // backbuffer size
thread_local bool t_exempt = false;          // textures created on this thread keep their size (plugins ask)
unsigned g_texSets = 0;                      // per traced frame

int Layer()
{
    uint32_t r = Renderer();
    return r ? *reinterpret_cast<volatile int*>(r + kCurrentLayer) : -1;
}

const char* Fmt(D3DFORMAT f)
{
    switch ((unsigned)f) {
    case D3DFMT_A8R8G8B8: return "A8R8G8B8";
    case D3DFMT_X8R8G8B8: return "X8R8G8B8";
    case D3DFMT_R5G6B5: return "R5G6B5";
    case D3DFMT_A2R10G10B10: return "A2R10G10B10";
    case D3DFMT_D24S8: return "D24S8";
    case D3DFMT_D24X8: return "D24X8";
    case D3DFMT_D16: return "D16";
    case D3DFMT_D32: return "D32";
    case D3DFMT_R32F: return "R32F";
    case D3DFMT_R16F: return "R16F";
    case D3DFMT_G16R16F: return "G16R16F";
    case D3DFMT_G16R16: return "G16R16";
    case D3DFMT_A16B16G16R16F: return "A16B16G16R16F";
    case D3DFMT_A8: return "A8";
    case D3DFMT_L8: return "L8";
    case MAKEFOURCC('I', 'N', 'T', 'Z'): return "INTZ";
    case MAKEFOURCC('D', 'F', '2', '4'): return "DF24";
    case MAKEFOURCC('D', 'F', '1', '6'): return "DF16";
    case MAKEFOURCC('N', 'U', 'L', 'L'): return "NULL";
    }
    static char buf[4][16];
    static int i = 0;
    char* b = buf[i++ & 3];
    snprintf(b, 16, "fmt%u", (unsigned)f);
    return b;
}

std::string Label(IDirect3DSurface9* s)
{
    if (!s)
        return "none";
    if (s == g_bb)
        return "BACKBUFFER";
    if (s == g_ds0)
        return "DEPTH0";
    D3DSURFACE_DESC d;
    char b[96];
    if (FAILED(s->GetDesc(&d)))
        snprintf(b, sizeof b, "%p(?)", (void*)s);
    else
        snprintf(b, sizeof b, "%p %ux%u %s%s", (void*)s, d.Width, d.Height, Fmt(d.Format),
                 d.MultiSampleType ? " MSAA" : "");
    return b;
}

std::string RectStr(const RECT* r)
{
    if (!r)
        return "all";
    char b[64];
    snprintf(b, sizeof b, "(%ld,%ld)-(%ld,%ld)", r->left, r->top, r->right, r->bottom);
    return b;
}

void EventImpl(const char* fmt, ...)
{
    char b[512];
    int n = snprintf(b, sizeof b, "L%-3d ", Layer());
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b + n, sizeof b - n, fmt, ap);
    va_end(ap);
    g_out += b;
    g_out += '\n';
    if (++g_events == kMaxEvents)
        g_out += "(event limit reached)\n";
}

// A trace event. The arguments are evaluated only while a frame is being traced: they describe surfaces
// (Label), and outside a trace the remembered surfaces may already be freed (a device reset frees them).
#define Event(...) ((g_tracing && g_events < kMaxEvents) ? EventImpl(__VA_ARGS__) : (void)0)

void StartTrace(IDirect3DDevice9* dev)
{
    g_out.clear();
    g_events = 0;
    g_draws.clear();
    g_drawKinds.clear();
    g_sampled.clear();
    g_texSets = 0;
    IDirect3DSurface9* s = nullptr;
    if (SUCCEEDED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &s)) && s) {
        g_bb = s;
        s->Release();
    }
    if (g_real[kGetRenderTarget] &&
        SUCCEEDED(Real<HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, IDirect3DSurface9**)>(kGetRenderTarget)(dev, 0, &s)) && s) {
        g_curRT = s;
        s->Release();
    }
    if (g_real[kGetDepthStencil] &&
        SUCCEEDED(Real<HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, IDirect3DSurface9**)>(kGetDepthStencil)(dev, &s)) && s) {
        g_curDS = s;
        s->Release();
    }
    if (!g_ds0)
        g_ds0 = g_curDS;
    g_tracing = true;
    void** vtbl = *reinterpret_cast<void***>(dev);
    for (const Hooked& h : g_hooked)
        if (vtbl[h.slot] != h.hook)
            Event("vtable slot %d no longer points to Ribosome: %p in %s (Ribosome's real: %p in %s)", h.slot, vtbl[h.slot],
                  ModuleOf(vtbl[h.slot]).c_str(), g_real[h.slot], ModuleOf(g_real[h.slot]).c_str());
    Event("SetTexture: vtable %p in %s; Ribosome's real %p in %s", vtbl[kSetTexture], ModuleOf(vtbl[kSetTexture]).c_str(),
          g_real[kSetTexture], ModuleOf(g_real[kSetTexture]).c_str());
    D3DVIEWPORT9 vp = {};
    dev->GetViewport(&vp);
    Event("frame start: RT %s, depth %s, viewport (%lu,%lu) %lux%lu", Label(g_curRT).c_str(), Label(g_curDS).c_str(),
          vp.X, vp.Y, vp.Width, vp.Height);
}

void EndTrace()
{
    g_tracing = false;
    std::string s = g_out;
    char counts[160];
    snprintf(counts, sizeof counts, "\nSetTexture calls: %u\n", g_texSets);
    s += counts;
    s += "\ndraw calls by layer, render target and depth buffer:\n";
    for (const auto& [k, n] : g_draws) {
        char b[256];
        snprintf(b, sizeof b, "  L%-3d %5d draws  RT %s  depth %s\n", std::get<0>(k), n,
                 Label(static_cast<IDirect3DSurface9*>(std::get<1>(k))).c_str(),
                 Label(static_cast<IDirect3DSurface9*>(std::get<2>(k))).c_str());
        s += b;
    }
    s += "\ndraw calls by layer and how their vertices are placed:\n";
    for (const auto& [k, n] : g_drawKinds) {
        char b[160];
        snprintf(b, sizeof b, "  L%-3d %5d draws  %s\n", k.first, n, k.second.c_str());
        s += b;
    }
    FILE* f = _wfopen((HomeDir() + L"trace.txt").c_str(), L"wb");
    if (f) {
        fwrite(s.data(), 1, s.size(), f);
        fclose(f);
    }
    Log("trace: wrote trace.txt (%zu events, %zu draw groups)", g_events, g_draws.size());
}

struct Lock {
    Lock() { EnterCriticalSection(&g_lock); }
    ~Lock() { LeaveCriticalSection(&g_lock); }
};

// ---- hooks ----
#define H(ret, name, ...) ret STDMETHODCALLTYPE name(IDirect3DDevice9* dev, __VA_ARGS__)
#define REAL(slot, ret, ...) Real<ret(STDMETHODCALLTYPE*)(IDirect3DDevice9*, __VA_ARGS__)>(slot)

unsigned g_bbScale = 1;  // the real backbuffer is this many times the game's (hidpi.cpp, set at each Reset)

void ReadBackbufferSize(IDirect3DDevice9* dev)
{
    IDirect3DSurface9* bb = nullptr;
    D3DSURFACE_DESC d;
    if (SUCCEEDED(Real<HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface9**)>(
            kGetBackBuffer)(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) {
        if (SUCCEEDED(bb->GetDesc(&d))) {
            g_bbW = d.Width;
            g_bbH = d.Height;
        }
        bb->Release();
    }
}

void ReadAutoDepth(IDirect3DDevice9* dev)
{
    IDirect3DSurface9* ds = nullptr;
    g_autoDS = nullptr;
    if (SUCCEEDED(REAL(kGetDepthStencil, HRESULT, IDirect3DSurface9**)(dev, &ds)) && ds) {
        g_autoDS = ds;
        ds->Release();
    }
    g_ds0 = g_autoDS;
}

H(HRESULT, HReset, D3DPRESENT_PARAMETERS* pp)
{
    RunPluginReset(dev, true);
    // high-resolution screens (hidpi.cpp): the window has DisplayScale() times the game's pixels, and so does the
    // backbuffer; the game's own parameters keep its size
    D3DPRESENT_PARAMETERS scaled;
    if (pp && pp->Windowed && DisplayScale() > 1 && pp->BackBufferWidth && pp->BackBufferHeight) {
        scaled = *pp;
        scaled.BackBufferWidth *= DisplayScale();
        scaled.BackBufferHeight *= DisplayScale();
        Log("hidpi: Reset at %ux%u, for the game's %ux%u", scaled.BackBufferWidth, scaled.BackBufferHeight,
            pp->BackBufferWidth, pp->BackBufferHeight);
        pp = &scaled;
    }
    g_bbScale = pp == &scaled ? DisplayScale() : 1;
    HRESULT hr = REAL(kReset, HRESULT, D3DPRESENT_PARAMETERS*)(dev, pp);
    {
        Lock l;
        g_curRT = g_curDS = nullptr;  // the game released them; Reset binds the backbuffer and the automatic depth buffer
        ReadBackbufferSize(dev);
        ReadAutoDepth(dev);
    }
    RunPluginReset(dev, false);  // the plugins see the new backbuffer size
    return hr;
}

void BeforePresent(const char* via)
{
    Lock l;
    if (++g_presents == 1)
        Log("hooks: first Present, via %s, on thread %lu", via, GetCurrentThreadId());
    if (g_tracing)
        EndTrace();
}

// ---- frame timing ----
LARGE_INTEGER g_qpf = {};
LONGLONG g_lastPresent = 0, g_windowStart = 0;
unsigned g_frames = 0;
double g_sumFrame = 0, g_maxFrame = 0, g_sumPresent = 0;

void TimeFrame(LONGLONG before, LONGLONG after)
{
    if (!g_qpf.QuadPart)
        QueryPerformanceFrequency(&g_qpf);
    const double ms = 1000.0 / double(g_qpf.QuadPart);
    if (!g_lastPresent) {
        g_lastPresent = g_windowStart = after;
        return;
    }
    double frame = double(after - g_lastPresent) * ms;
    g_lastPresent = after;
    g_sumFrame += frame;
    if (frame > g_maxFrame)
        g_maxFrame = frame;
    g_sumPresent += double(after - before) * ms;
    ++g_frames;
    double window = double(after - g_windowStart) * ms;
    if (window < 10000)
        return;
    Log("perf: %.1f fps over %.0f s; frames %.1f ms on average, %.1f ms the longest; %.1f ms of each spent in Present",
        g_frames * 1000.0 / window, window / 1000.0, g_sumFrame / g_frames, g_maxFrame, g_sumPresent / g_frames);
    g_windowStart = after;
    g_frames = 0;
    g_sumFrame = g_maxFrame = g_sumPresent = 0;
}

LONGLONG Now()
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

// ---- high-resolution screenshots ----
volatile LONG g_shotRequest = 0;
bool g_shotKey = false;

}  // namespace

void SetNextShotPath(const std::wstring& path);  // screenshot.cpp

void RequestScreenshot(const std::wstring& path)
{
    SetNextShotPath(path);
    InterlockedExchange(&g_shotRequest, 1);
}

namespace {

void ShootScreen(IDirect3DDevice9* dev, const char* why)
{
    // The swap effect is COPY, so the backbuffer still holds the frame just presented.
    IDirect3DSurface9* bb = nullptr;
    if (SUCCEEDED(REAL(kGetBackBuffer, HRESULT, UINT, UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface9**)(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) {
        Log("screenshot: %s; saving the screen", why);
        SaveRenderTarget(dev, bb, "the screen");
        bb->Release();
    }
}

// Rebuilding the scene (a plugin asks: graphics.dll at a new render scale): RenderWare's reset-and-restore (rwg_D3D9ResetAndRestoreDevice, the
// function ShowRaster calls right after Present when the device is lost) runs the game's device-lost and
// release callbacks, resets the device and restores, and the game recreates its screen-sized render
// targets, through the plugins' hooks. Called here, right after Present, it runs
// where the game itself runs it.
uintptr_t g_resetAndRestore = 0;
volatile LONG g_rebuild = 0;

void Rebuild()
{
    Log("hooks: rebuilding the scene (device reset through RenderWare)");
    reinterpret_cast<void(__cdecl*)()>(Live(g_resetAndRestore))();
    Log("hooks: rebuild done");
}

void AfterPresent(IDirect3DDevice9* dev)
{
    LoadPackages();  // the first time: the packages that replace the game's resources
    CheckPackages();  // the game's own copies of what they replace
    RunScheduler();  // script tasks: on the game's main thread, between frames
    PollOptions();   // the Mods tab waiting for a new key
    ServeUiQuery();  // a test drive looking for a window
    EditorFrame();   // the plant editor's size list
    RunPluginFrame(dev);
    CrashReportsFrame();
    if (g_resetAndRestore && InterlockedExchange(&g_rebuild, 0))
        Rebuild();  // without the lock: the game's callbacks run inside
    if (HotkeyPressed('S', g_shotKey)) {
        Log("screenshot: requested (Ctrl+Shift+S)");
        InterlockedExchange(&g_shotRequest, 1);
    }
    Lock l;
    if (g_presents % 60 == 0) {
        std::wstring req = HomeDir() + L"shot.request";
        if (GetFileAttributesW(req.c_str()) != INVALID_FILE_ATTRIBUTES) {
            DeleteFileW(req.c_str());
            Log("screenshot: requested (shot.request)");
            InterlockedExchange(&g_shotRequest, 1);
        }
    }
    if (InterlockedExchange(&g_shotRequest, 0) && !PluginTakesScreenshot(dev))
        ShootScreen(dev, "no plugin takes it");
    if (g_presents % 60 == 0) {
        std::wstring req = HomeDir() + L"trace.request";
        if (GetFileAttributesW(req.c_str()) != INVALID_FILE_ATTRIBUTES) {
            DeleteFileW(req.c_str());
            g_armed = true;
            Log("trace: requested (trace.request); tracing the next frame");
            return;
        }
    }
    if (g_armed) {
        g_armed = false;
        StartTrace(dev);
    }
}

H(HRESULT, HPresent, const RECT* a, const RECT* b, HWND w, const RGNDATA* r)
{
    ++g_frameNumber;
    BeforePresent("the device");
    LONGLONG before = Now();
    HRESULT hr = REAL(kPresent, HRESULT, const RECT*, const RECT*, HWND, const RGNDATA*)(dev, a, b, w, r);
    TimeFrame(before, Now());
    AfterPresent(dev);
    return hr;
}

HRESULT STDMETHODCALLTYPE HSwapPresent(IDirect3DSwapChain9* sc, const RECT* a, const RECT* b, HWND w, const RGNDATA* r,
                                       DWORD flags)
{
    BeforePresent("a swap chain");
    LONGLONG before = Now();
    HRESULT hr = reinterpret_cast<HRESULT(STDMETHODCALLTYPE*)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND,
                                                              const RGNDATA*, DWORD)>(g_realSwapPresent)(sc, a, b, w, r, flags);
    TimeFrame(before, Now());
    IDirect3DDevice9* dev = nullptr;
    if (SUCCEEDED(sc->GetDevice(&dev)) && dev) {
        AfterPresent(dev);
        dev->Release();
    }
    return hr;
}

H(HRESULT, HCreateTexture, UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT fmt, D3DPOOL pool,
  IDirect3DTexture9** out, HANDLE* sh)
{
    HRESULT hr = REAL(kCreateTexture, HRESULT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9**, HANDLE*)(
        dev, w, h, levels, usage, fmt, pool, out, sh);
    if (usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL))
        Log("create: %s texture %ux%u %s, %u levels -> %p (%#lx)", usage & D3DUSAGE_RENDERTARGET ? "render-target" : "depth",
            w, h, Fmt(fmt), levels, out ? (void*)*out : nullptr, hr);
    return hr;
}

H(HRESULT, HCreateRenderTarget, UINT w, UINT h, D3DFORMAT fmt, D3DMULTISAMPLE_TYPE ms, DWORD q, BOOL lockable,
  IDirect3DSurface9** out, HANDLE* sh)
{
    HRESULT hr = REAL(kCreateRenderTarget, HRESULT, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL,
                      IDirect3DSurface9**, HANDLE*)(dev, w, h, fmt, ms, q, lockable, out, sh);
    Log("create: render-target surface %ux%u %s, multisample %u -> %p (%#lx)", w, h, Fmt(fmt), (unsigned)ms,
        out ? (void*)*out : nullptr, hr);
    return hr;
}

H(HRESULT, HCreateDepthStencil, UINT w, UINT h, D3DFORMAT fmt, D3DMULTISAMPLE_TYPE ms, DWORD q, BOOL discard,
  IDirect3DSurface9** out, HANDLE* sh)
{
    HRESULT hr = REAL(kCreateDepthStencil, HRESULT, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL,
                      IDirect3DSurface9**, HANDLE*)(dev, w, h, fmt, ms, q, discard, out, sh);
    Log("create: depth surface %ux%u %s, multisample %u -> %p (%#lx)", w, h, Fmt(fmt), (unsigned)ms,
        out ? (void*)*out : nullptr, hr);
    return hr;
}

H(HRESULT, HGetBackBuffer, UINT sc, UINT i, D3DBACKBUFFER_TYPE t, IDirect3DSurface9** out)
{
    HRESULT hr = REAL(kGetBackBuffer, HRESULT, UINT, UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface9**)(dev, sc, i, t, out);
    Lock l;
    Event("GetBackBuffer -> %s", out && SUCCEEDED(hr) ? Label(*out).c_str() : "failed");
    return hr;
}

H(HRESULT, HUpdateSurface, IDirect3DSurface9* src, const RECT* sr, IDirect3DSurface9* dst, const POINT* p)
{
    {
        Lock l;
        Event("UpdateSurface %s -> %s", Label(src).c_str(), Label(dst).c_str());
    }
    return REAL(kUpdateSurface, HRESULT, IDirect3DSurface9*, const RECT*, IDirect3DSurface9*, const POINT*)(dev, src, sr, dst, p);
}

H(HRESULT, HGetRenderTargetData, IDirect3DSurface9* rt, IDirect3DSurface9* dst)
{
    {
        Lock l;
        Event("GetRenderTargetData %s -> %s", Label(rt).c_str(), Label(dst).c_str());
    }
    return REAL(kGetRenderTargetData, HRESULT, IDirect3DSurface9*, IDirect3DSurface9*)(dev, rt, dst);
}

H(HRESULT, HStretchRect, IDirect3DSurface9* src, const RECT* sr, IDirect3DSurface9* dst, const RECT* dr,
  D3DTEXTUREFILTERTYPE f)
{
    {
        Lock l;
        Event("StretchRect %s %s -> %s %s filter %u", Label(src).c_str(), RectStr(sr).c_str(), Label(dst).c_str(),
              RectStr(dr).c_str(), (unsigned)f);
    }
    return REAL(kStretchRect, HRESULT, IDirect3DSurface9*, const RECT*, IDirect3DSurface9*, const RECT*,
                D3DTEXTUREFILTERTYPE)(dev, src, sr, dst, dr, f);
}

H(HRESULT, HColorFill, IDirect3DSurface9* s, const RECT* r, D3DCOLOR c)
{
    {
        Lock l;
        Event("ColorFill %s %s %08lx", Label(s).c_str(), RectStr(r).c_str(), c);
    }
    return REAL(kColorFill, HRESULT, IDirect3DSurface9*, const RECT*, D3DCOLOR)(dev, s, r, c);
}

H(HRESULT, HSetRenderTarget, DWORD i, IDirect3DSurface9* s)
{
    HRESULT hr = REAL(kSetRenderTarget, HRESULT, DWORD, IDirect3DSurface9*)(dev, i, s);
    Lock l;
    if (i == 0 && SUCCEEDED(hr))
        g_curRT = s;
    Event("SetRenderTarget %lu %s", i, Label(s).c_str());
    return hr;
}

H(HRESULT, HGetRenderTarget, DWORD i, IDirect3DSurface9** out)
{
    HRESULT hr = REAL(kGetRenderTarget, HRESULT, DWORD, IDirect3DSurface9**)(dev, i, out);
    Lock l;
    Event("GetRenderTarget %lu -> %s", i, out && SUCCEEDED(hr) ? Label(*out).c_str() : "failed");
    return hr;
}

H(HRESULT, HSetDepthStencil, IDirect3DSurface9* s)
{
    HRESULT hr = REAL(kSetDepthStencil, HRESULT, IDirect3DSurface9*)(dev, s);
    Lock l;
    if (SUCCEEDED(hr))
        g_curDS = s;
    Event("SetDepthStencilSurface %s", Label(s).c_str());
    return hr;
}

H(HRESULT, HGetDepthStencil, IDirect3DSurface9** out)
{
    HRESULT hr = REAL(kGetDepthStencil, HRESULT, IDirect3DSurface9**)(dev, out);
    Lock l;
    Event("GetDepthStencilSurface -> %s", out && SUCCEEDED(hr) ? Label(*out).c_str() : "failed");
    return hr;
}

H(HRESULT, HClear, DWORD n, const D3DRECT* rects, DWORD flags, D3DCOLOR c, float z, DWORD st)
{
    {
        Lock l;
        Event("Clear %lu rects, flags %#lx (%s%s%s) on RT %s", n, flags, flags & D3DCLEAR_TARGET ? "color " : "",
              flags & D3DCLEAR_ZBUFFER ? "depth " : "", flags & D3DCLEAR_STENCIL ? "stencil" : "", Label(g_curRT).c_str());
    }
    return REAL(kClear, HRESULT, DWORD, const D3DRECT*, DWORD, D3DCOLOR, float, DWORD)(dev, n, rects, flags, c, z, st);
}

H(HRESULT, HSetViewport, const D3DVIEWPORT9* v)
{
    {
        Lock l;
        if (v)
            Event("SetViewport (%lu,%lu) %lux%lu z %.2f-%.2f", v->X, v->Y, v->Width, v->Height, v->MinZ, v->MaxZ);
    }
    return REAL(kSetViewport, HRESULT, const D3DVIEWPORT9*)(dev, v);
}

H(HRESULT, HGetViewport, D3DVIEWPORT9* v)
{
    return REAL(kGetViewport, HRESULT, D3DVIEWPORT9*)(dev, v);
}

H(HRESULT, HSetScissorRect, const RECT* r)
{
    {
        Lock l;
        Event("SetScissorRect %s", RectStr(r).c_str());
    }
    return REAL(kSetScissorRect, HRESULT, const RECT*)(dev, r);
}

H(HRESULT, HSetTexture, DWORD stage, IDirect3DBaseTexture9* t)
{
    if (g_tracing) {
        Lock l;
        ++g_texSets;
    }
    if (t && g_tracing) {
        Lock l;
        D3DSURFACE_DESC d;
        D3DRESOURCETYPE type = t->GetType();
        bool ok = (type == D3DRTYPE_TEXTURE && SUCCEEDED(static_cast<IDirect3DTexture9*>(t)->GetLevelDesc(0, &d))) ||
                  (type == D3DRTYPE_CUBETEXTURE && SUCCEEDED(static_cast<IDirect3DCubeTexture9*>(t)->GetLevelDesc(0, &d)));
        if (ok && (d.Usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL)) &&
            g_sampled.insert({Layer(), stage, t}).second)
            Event("samples %s%s texture %p %ux%u %s at stage %lu", type == D3DRTYPE_CUBETEXTURE ? "cube " : "",
                  d.Usage & D3DUSAGE_DEPTHSTENCIL ? "depth" : "render-target", (void*)t, d.Width, d.Height, Fmt(d.Format), stage);
    }
    return REAL(kSetTexture, HRESULT, DWORD, IDirect3DBaseTexture9*)(dev, stage, t);
}

// How a draw's vertices reach the screen: through a vertex shader, the fixed-function transform, or already in
// screen pixels (D3DFVF_XYZRHW, or a declaration with POSITIONT), which the viewport doesn't scale.
std::string DrawKind(IDirect3DDevice9* dev)
{
    IDirect3DVertexShader9* vs = nullptr;
    bool shader = SUCCEEDED(dev->GetVertexShader(&vs)) && vs;
    if (vs)
        vs->Release();
    bool screen = false;
    DWORD fvf = 0;
    IDirect3DVertexDeclaration9* decl = nullptr;
    if (SUCCEEDED(dev->GetVertexDeclaration(&decl)) && decl) {
        D3DVERTEXELEMENT9 e[MAXD3DDECLLENGTH + 1];
        UINT n = MAXD3DDECLLENGTH + 1;
        if (SUCCEEDED(decl->GetDeclaration(e, &n)))
            for (UINT i = 0; i < n && e[i].Stream != 0xFF; ++i)
                screen = screen || e[i].Usage == D3DDECLUSAGE_POSITIONT;
        decl->Release();
    } else if (SUCCEEDED(dev->GetFVF(&fvf))) {
        screen = (fvf & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW;
    }
    if (screen)
        return "screen";
    return shader ? "shader" : "fixed";
}

void CountDraw(IDirect3DDevice9* dev)
{
    if (!g_tracing)
        return;
    Lock l;
    ++g_draws[{Layer(), g_curRT, g_curDS}];
    ++g_drawKinds[{Layer(), DrawKind(dev)}];
}

H(HRESULT, HDrawPrimitive, D3DPRIMITIVETYPE t, UINT a, UINT b)
{
    CountDraw(dev);
    return REAL(kDrawPrimitive, HRESULT, D3DPRIMITIVETYPE, UINT, UINT)(dev, t, a, b);
}

// Bone capture ([debug] bone_capture=<vertex count>, for working out creatures' skeletons): a copy of the vertex
// shader's 256 constant registers is kept, and each draw of a mesh with that many vertices appends them to
// <home>\bones.bin (u32 frame, u32 vertices, 256 x float4), at most kCaptureMax records. Spore's skinning shader
// reads each creature's bone matrices from those registers (SkinBones, 3 float4 rows a bone).
UINT g_captureVertices = 0;
float g_vsConst[256][4];
HANDLE g_captureFile = INVALID_HANDLE_VALUE;
unsigned g_captured = 0;
constexpr unsigned kCaptureMax = 4000;

H(HRESULT, HSetVertexShaderConstantF, UINT start, const float* data, UINT count)
{
    if (g_captureVertices && data && start < 256) {
        UINT n = start + count > 256 ? 256 - start : count;
        memcpy(&g_vsConst[start][0], data, n * 16);
    }
    return REAL(kSetVertexShaderConstantF, HRESULT, UINT, const float*, UINT)(dev, start, data, count);
}

void** g_deviceVtbl = nullptr;  // the hooked device's vtable (StartBoneCapture hooks one more slot later)

void CaptureBones(UINT vertices)
{
    if (g_captureVertices == 1) {  // survey: log each mesh size drawn (of 1000 vertices or more), once
        static std::set<UINT> seen;
        if (vertices >= 1000 && seen.insert(vertices).second)
            Log("bones: a draw of %u vertices", vertices);
        return;
    }
    if (!g_captureVertices || vertices != g_captureVertices || g_captured >= kCaptureMax)
        return;
    if (g_captureFile == INVALID_HANDLE_VALUE) {
        g_captureFile = CreateFileW((HomeDir() + L"bones.bin").c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                    CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (g_captureFile == INVALID_HANDLE_VALUE)
            return;
        Log("bones: capturing the constants of draws of %u vertices to bones.bin", vertices);
    }
    uint32_t head[2] = {uint32_t(g_frameNumber), vertices};
    DWORD w = 0;
    WriteFile(g_captureFile, head, sizeof head, &w, nullptr);
    WriteFile(g_captureFile, g_vsConst, sizeof g_vsConst, &w, nullptr);
    if (++g_captured == kCaptureMax) {
        CloseHandle(g_captureFile);
        Log("bones: %u draws captured", g_captured);
    }
}

// A saved creation's picture (render layer 32) is drawn from the editor's own parts, the leaves first, as solid. A
// leaf is a flat shape with see-through gaps: the gaps left nothing to see, but they were in the depth buffer, where
// they hid the stalk behind the leaf. For a plant's picture, pixels under half opaque are left out.
constexpr int kPictureLayer = 32;
constexpr DWORD kPlantAlphaRef = 127;
struct PlantPictureCut {  // the state for one draw; put back after it
    IDirect3DDevice9* dev = nullptr;
    DWORD test = 0, func = 0, ref = 0;
    explicit PlantPictureCut(IDirect3DDevice9* d)
    {
        DWORD depth = 0;
        if (Layer() != kPictureLayer || !PlantEditorUp() || FAILED(d->GetRenderState(D3DRS_ZWRITEENABLE, &depth)) || !depth ||
            FAILED(d->GetRenderState(D3DRS_ALPHATESTENABLE, &test)) || FAILED(d->GetRenderState(D3DRS_ALPHAFUNC, &func)) ||
            FAILED(d->GetRenderState(D3DRS_ALPHAREF, &ref)))
            return;
        dev = d;
        dev->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        dev->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
        dev->SetRenderState(D3DRS_ALPHAREF, kPlantAlphaRef);
    }
    ~PlantPictureCut()
    {
        if (!dev)
            return;
        dev->SetRenderState(D3DRS_ALPHATESTENABLE, test);
        dev->SetRenderState(D3DRS_ALPHAFUNC, func);
        dev->SetRenderState(D3DRS_ALPHAREF, ref);
    }
};

H(HRESULT, HDrawIndexedPrimitive, D3DPRIMITIVETYPE t, INT bv, UINT mi, UINT nv, UINT si, UINT pc)
{
    CountDraw(dev);
    CaptureBones(nv);
    PlantPictureCut cut(dev);
    return REAL(kDrawIndexedPrimitive, HRESULT, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT)(dev, t, bv, mi, nv, si, pc);
}

H(HRESULT, HDrawPrimitiveUP, D3DPRIMITIVETYPE t, UINT pc, const void* v, UINT stride)
{
    CountDraw(dev);
    return REAL(kDrawPrimitiveUP, HRESULT, D3DPRIMITIVETYPE, UINT, const void*, UINT)(dev, t, pc, v, stride);
}

H(HRESULT, HDrawIndexedPrimitiveUP, D3DPRIMITIVETYPE t, UINT mi, UINT nv, UINT pc, const void* idx, D3DFORMAT f,
  const void* v, UINT stride)
{
    CountDraw(dev);
    return REAL(kDrawIndexedPrimitiveUP, HRESULT, D3DPRIMITIVETYPE, UINT, UINT, UINT, const void*, D3DFORMAT, const void*,
                UINT)(dev, t, mi, nv, pc, idx, f, v, stride);
}

// Hook a function in place through its hot-patch area (the 5 spare bytes before it and a 2-byte `mov edi,edi`
// at its start), so every caller is caught, whichever pointer it called through. Returns the address to call
// for the original behaviour (just past the `mov edi,edi`), or nullptr if the function has no such area.
void* HotPatch(void* fn, void* hook)
{
    uint8_t* p = static_cast<uint8_t*>(fn);
    uint8_t head[7];
    if (!ReadMem(reinterpret_cast<uintptr_t>(p - 5), head, 7))
        return nullptr;
    Log("hooks: %s starts %02x %02x, preceded by %02x %02x %02x %02x %02x", ModuleOf(fn).c_str(), head[5], head[6], head[0],
        head[1], head[2], head[3], head[4]);
    if (head[5] != 0x8b || head[6] != 0xff)
        return nullptr;
    for (int i = 0; i < 5; ++i)
        if (head[i] != 0x90 && head[i] != 0xcc)
            return nullptr;
    DWORD old;
    if (!VirtualProtect(p - 5, 7, PAGE_EXECUTE_READWRITE, &old))
        return nullptr;
    p[-5] = 0xe9;  // jmp hook
    int32_t rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(hook) - reinterpret_cast<uintptr_t>(p));
    memcpy(p - 4, &rel, 4);
    const uint16_t shortJump = 0xf9eb;  // jmp -7 (to p - 5), written in one store
    *reinterpret_cast<volatile uint16_t*>(p) = shortJump;
    VirtualProtect(p - 5, 7, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p - 5, 7);
    return p + 2;
}

void Install(IDirect3DDevice9* dev)
{
    void** vtbl = *reinterpret_cast<void***>(dev);
    const struct {
        int slot;
        void* hook;
    } hooks[] = {
        {kReset, (void*)&HReset}, {kGetViewport, (void*)&HGetViewport}, {kPresent, (void*)&HPresent}, {kGetBackBuffer, (void*)&HGetBackBuffer}, {kCreateTexture, (void*)&HCreateTexture},
        {kCreateRenderTarget, (void*)&HCreateRenderTarget}, {kCreateDepthStencil, (void*)&HCreateDepthStencil},
        {kUpdateSurface, (void*)&HUpdateSurface}, {kGetRenderTargetData, (void*)&HGetRenderTargetData},
        {kStretchRect, (void*)&HStretchRect}, {kColorFill, (void*)&HColorFill}, {kSetRenderTarget, (void*)&HSetRenderTarget},
        {kGetRenderTarget, (void*)&HGetRenderTarget}, {kSetDepthStencil, (void*)&HSetDepthStencil},
        {kGetDepthStencil, (void*)&HGetDepthStencil}, {kClear, (void*)&HClear}, {kSetViewport, (void*)&HSetViewport},
        {kSetTexture, (void*)&HSetTexture}, {kSetScissorRect, (void*)&HSetScissorRect},
        {kDrawPrimitive, (void*)&HDrawPrimitive}, {kDrawIndexedPrimitive, (void*)&HDrawIndexedPrimitive},
        {kDrawPrimitiveUP, (void*)&HDrawPrimitiveUP}, {kDrawIndexedPrimitiveUP, (void*)&HDrawIndexedPrimitiveUP},
    };
    // the state the hooks rely on is read before any hook can run
    g_real[kGetBackBuffer] = vtbl[kGetBackBuffer];
    g_real[kGetDepthStencil] = vtbl[kGetDepthStencil];
    ReadBackbufferSize(dev);
    ReadAutoDepth(dev);
    Log("hooks: backbuffer %ux%u", g_bbW, g_bbH);
    int ok = 0;
    // SetTexture: in place if possible (the game's binds were not seen through the vtable), else the vtable
    if (void* after = HotPatch(vtbl[kSetTexture], (void*)&HSetTexture)) {
        g_real[kSetTexture] = after;
        Log("hooks: SetTexture hooked in place");
    }
    for (const auto& h : hooks) {
        if (h.slot == kSetTexture && g_real[kSetTexture]) {
            ++ok;
            continue;
        }
        ok += Patch(vtbl, h.slot, h.hook, &g_real[h.slot]);
        g_hooked.push_back({h.slot, h.hook});
    }
    g_deviceVtbl = vtbl;
    if (int v = IniInt(L"debug", L"bone_capture", 0); v > 0)
        StartBoneCapture(unsigned(v));
    Log("hooks: device %p, vtable %p; SetTexture calls %p in %s", (void*)dev, (void*)vtbl, g_real[kSetTexture],
        ModuleOf(g_real[kSetTexture]).c_str());
    IDirect3DSwapChain9* sc = nullptr;
    bool swap = false;
    if (SUCCEEDED(dev->GetSwapChain(0, &sc)) && sc) {
        swap = Patch(*reinterpret_cast<void***>(sc), kSwapChainPresent, (void*)&HSwapPresent, &g_realSwapPresent);
        sc->Release();
    }
    Log("hooks: %d of %zu device methods hooked, swap-chain Present %s", ok, sizeof hooks / sizeof *hooks,
        swap ? "hooked" : "not hooked");
    InstallPluginDeviceHooks(dev);

    D3DPRESENT_PARAMETERS pp;
    if (ReadMem(Live(kPresentParams), &pp, sizeof pp))
        Log("hooks: present parameters: %ux%u %s, %u back buffers, multisample %u, swap effect %u, windowed %d, "
            "auto depth %d (%s), flags %#lx, interval %#x",
            pp.BackBufferWidth, pp.BackBufferHeight, Fmt(pp.BackBufferFormat), pp.BackBufferCount, (unsigned)pp.MultiSampleType,
            (unsigned)pp.SwapEffect, pp.Windowed, pp.EnableAutoDepthStencil, Fmt(pp.AutoDepthStencilFormat), pp.Flags,
            pp.PresentationInterval);
}

DWORD WINAPI WaitForDevice(void*)
{
    for (int i = 0; i < 600 * 100; ++i) {  // ten minutes
        IDirect3DDevice9* dev = nullptr;
        if (ReadMem(Live(kD3D9Device), &dev, sizeof dev) && dev) {
            Install(dev);
            return 0;
        }
        Sleep(10);
    }
    Log("hooks: no Direct3D device after ten minutes; not installed");
    return 1;
}

}  // namespace

void ExemptFromSupersampling(bool exempt) { t_exempt = exempt; }
bool ExemptedFromSupersampling() { return t_exempt; }

bool ChainDeviceMethod(void* device, int slot, void* detour, void** original)
{
    if (slot < 0 || slot >= kDeviceSlots)
        return false;
    Lock l;
    if (slot < (int)(sizeof g_real / sizeof *g_real) && g_real[slot]) {  // inside Ribosome's own hook
        *original = g_real[slot];
        InterlockedExchangePointer(&g_real[slot], detour);
        return true;
    }
    void** vtbl = *static_cast<void***>(device);
    return Patch(vtbl, slot, detour, original);  // *original is set before the vtable points at the detour
}

bool BackbufferSize(unsigned& width, unsigned& height)
{
    width = g_bbW / g_bbScale;  // the game's size: on a high-resolution screen the real one is larger
    height = g_bbH / g_bbScale;
    return g_bbW != 0;
}

void RequestSceneRebuild() { InterlockedExchange(&g_rebuild, 1); }

void StartDeviceHooks(const GameBuild& build)
{
    if (strcmp(build.id, "spore-2024") == 0)
        g_resetAndRestore = 0x011f7de0;  // rwg_D3D9ResetAndRestoreDevice
    else if (strcmp(build.id, "ga-2024") == 0)
        g_resetAndRestore = 0x011f7e10;
    else
        return;
    InitializeCriticalSection(&g_lock);
    HANDLE t = CreateThread(nullptr, 0, WaitForDevice, nullptr, 0, nullptr);
    if (t)
        CloseHandle(t);
}

// A new capture (bones.bin is started over); the constants hook goes in on the first one. The constants seen so
// far are unknown, so draws are recorded only after a frame has set them again.
bool StartBoneCapture(unsigned vertices)
{
    if (!g_deviceVtbl)
        return false;
    if (!g_real[kSetVertexShaderConstantF]) {
        if (void* after = HotPatch(g_deviceVtbl[kSetVertexShaderConstantF], (void*)&HSetVertexShaderConstantF))
            g_real[kSetVertexShaderConstantF] = after;
        else
            Patch(g_deviceVtbl, kSetVertexShaderConstantF, (void*)&HSetVertexShaderConstantF,
                  &g_real[kSetVertexShaderConstantF]);
    }
    if (g_captureFile != INVALID_HANDLE_VALUE && g_captured < kCaptureMax)
        CloseHandle(g_captureFile);
    g_captureFile = INVALID_HANDLE_VALUE;
    g_captured = 0;
    g_captureVertices = UINT(vertices);
    Log("bones: capture on for draws of %u vertices", g_captureVertices);
    return true;
}

}  // namespace ribosome

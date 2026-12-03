// Direct3D 9 device hooks, and a one-frame tracer built on them.
//
// The hooks patch the device's vtable (shared by every device of this class in d3d9.dll), so every caller
// goes through them, Ribosome's own code included. They exist to find out, from the running game, how
// Spore's frame binds render targets, depth buffers and viewports: the ground truth for rendering the 3D
// scene at a higher resolution.
//
// Tracing: create <home>\trace.request; the frame after the next Present is written to <home>\trace.txt.
// Render-target and depth-buffer creations are logged to ribosome.log whenever they happen.
//
// Supersampling (ribosome.ini, [graphics] supersample=N, default 2; 1 turns it off). A frame trace showed that
// Spore never draws its 3D scene into the backbuffer: layer 3 renders it into screen-sized render-target
// textures (with the device's automatic depth buffer), and layer 22 composites them to the backbuffer with one
// full-screen draw. So screen-sized render-target textures are created N times larger; while one is bound, the
// automatic depth buffer is swapped for an N-times one and viewports and scissor rectangles are scaled. Layer
// 22's composite and bloom read the scene at screen size: when the game binds an enlarged texture for reading
// while drawing into a normal-size target, Ribosome first averages each NxN block into a screen-sized copy
// (the resolve, shaders/resolve_ps.hlsl) and binds that instead. The UI, the shadow maps and the bloom chain
// keep their sizes.
//
// High-resolution screenshots: Ctrl+Shift+S (or <home>\shot.request) saves the 3D scene at the render scale,
// as the scene texture holds it just before its resolve (so without the UI, and without the bloom layer 22
// adds while compositing), to <Pictures>\Spore. At 1x, or where no scene is resolved, it saves the screen.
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
#include "shaders/fullscreen_vs.h"
#include "shaders/resolve_ps.h"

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
    kDrawPrimitiveUP = 83, kDrawIndexedPrimitiveUP = 84,
};
constexpr int kSwapChainPresent = 3;

void* g_real[128];  // original device functions, by slot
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
std::set<std::tuple<int, DWORD, void*>> g_sampled;     // (layer, stage, texture) already reported
unsigned g_presents = 0;

// ---- supersampling state ----
int g_scale = 1;                             // from ribosome.ini; 1 = off
IDirect3DSurface9* g_autoDS = nullptr;       // the device's automatic depth buffer (identity only)
IDirect3DSurface9* g_bigDS = nullptr;        // ours: g_scale times its size (default pool, owned)
IDirect3DSurface9* g_gameDS = nullptr;       // the depth buffer the game believes is bound
bool g_bigRT = false;                        // render target 0 is one of the enlarged textures
UINT g_bbW = 0, g_bbH = 0;                   // backbuffer size
thread_local bool t_exempt = false;          // Ribosome's own textures
thread_local bool t_internal = false;        // inside Ribosome's own resolve: hooks pass calls straight through

// An enlarged scene texture and its screen-sized resolved copy.
struct BigTexture {
    IDirect3DTexture9* big;      // the game's (identity only)
    IDirect3DSurface9* level;    // its level 0, as the game binds it as a render target (identity only)
    UINT w, h;                   // the size the game asked for
    IDirect3DTexture9* copy;     // ours: default pool, released before Reset
    bool dirty;                  // drawn into since the last resolve
};
std::vector<BigTexture> g_bigs;
IDirect3DVertexShader9* g_resolveVs = nullptr;
IDirect3DPixelShader9* g_resolvePs = nullptr;
IDirect3DVertexDeclaration9* g_resolveDecl = nullptr;
IDirect3DStateBlock9* g_resolveState = nullptr;  // released before Reset
unsigned g_texSets = 0, g_texSubs = 0, g_resolves = 0;  // per traced frame
bool g_resolveBroken = false;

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
    g_sampled.clear();
    g_texSets = g_texSubs = g_resolves = 0;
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
    snprintf(counts, sizeof counts, "\nSetTexture calls: %u; resolved copies substituted: %u; resolves drawn: %u\n", g_texSets,
             g_texSubs, g_resolves);
    s += counts;
    s += "\ndraw calls by layer, render target and depth buffer:\n";
    for (const auto& [k, n] : g_draws) {
        char b[256];
        snprintf(b, sizeof b, "  L%-3d %5d draws  RT %s  depth %s\n", std::get<0>(k), n,
                 Label(static_cast<IDirect3DSurface9*>(std::get<1>(k))).c_str(),
                 Label(static_cast<IDirect3DSurface9*>(std::get<2>(k))).c_str());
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
    g_gameDS = g_autoDS;
    g_ds0 = g_autoDS;
}

bool IsBig(IDirect3DSurface9* s)
{
    D3DSURFACE_DESC d;
    return g_scale > 1 && s && g_bbW && SUCCEEDED(s->GetDesc(&d)) && d.Width == g_bbW * g_scale && d.Height == g_bbH * g_scale;
}

// The depth buffer actually bound for what the game asked for: our enlarged one in place of the automatic one
// while an enlarged render target is bound.
IDirect3DSurface9* EffectiveDepth(IDirect3DDevice9* dev, IDirect3DSurface9* wanted)
{
    if (!g_bigRT || !wanted || wanted != g_autoDS)
        return wanted;
    if (!g_bigDS) {
        D3DSURFACE_DESC d;
        if (FAILED(wanted->GetDesc(&d)))
            return wanted;
        HRESULT hr = REAL(kCreateDepthStencil, HRESULT, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL,
                          IDirect3DSurface9**, HANDLE*)(dev, g_bbW * g_scale, g_bbH * g_scale, d.Format,
                                                        D3DMULTISAMPLE_NONE, 0, FALSE, &g_bigDS, nullptr);
        Log("supersample: depth buffer %ux%u %s (%#lx)", g_bbW * g_scale, g_bbH * g_scale, Fmt(d.Format), hr);
        if (FAILED(hr)) {
            g_bigDS = nullptr;
            return wanted;
        }
    }
    return g_bigDS;
}

void BindDepth(IDirect3DDevice9* dev)
{
    REAL(kSetDepthStencil, HRESULT, IDirect3DSurface9*)(dev, EffectiveDepth(dev, g_gameDS));
}

H(HRESULT, HReset, D3DPRESENT_PARAMETERS* pp)
{
    {
        Lock l;
        if (g_bigDS) {
            g_bigDS->Release();
            g_bigDS = nullptr;
        }
        g_bigRT = false;
        for (BigTexture& b : g_bigs)
            if (b.copy)
                b.copy->Release();
        g_bigs.clear();  // the game releases and recreates its textures around a Reset
        if (g_resolveState) {
            g_resolveState->Release();
            g_resolveState = nullptr;
        }
    }
    RunPluginReset(dev, true);
    HRESULT hr = REAL(kReset, HRESULT, D3DPRESENT_PARAMETERS*)(dev, pp);
    RunPluginReset(dev, false);
    Lock l;
    g_curRT = g_curDS = nullptr;  // the game released them; Reset binds the backbuffer and the automatic depth buffer
    ReadBackbufferSize(dev);
    ReadAutoDepth(dev);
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
    Log("perf: %.1f fps over %.0f s at %dx; frames %.1f ms on average, %.1f ms the longest; %.1f ms of each spent in Present",
        g_frames * 1000.0 / window, window / 1000.0, g_scale, g_sumFrame / g_frames, g_maxFrame, g_sumPresent / g_frames);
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
int g_shotWait = 0;  // frames left to catch the scene's resolve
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

int ScaleSetting()
{
    int s = Setting(L"supersample", 2);
    return s < 1 || s > 4 ? 1 : s;
}

// Rebuilding the scene at a new scale: RenderWare's reset-and-restore (rwg_D3D9ResetAndRestoreDevice, the
// function ShowRaster calls right after Present when the device is lost) runs the game's device-lost and
// release callbacks, resets the device and restores, and the game recreates its screen-sized render
// targets; the CreateTexture hook makes them at the new scale. Called here, right after Present, it runs
// where the game itself runs it.
uintptr_t g_resetAndRestore = 0;
volatile LONG g_rebuild = 0;

void Rebuild()
{
    int scale = ScaleSetting();
    Log("supersample: rebuilding the scene at %dx (device reset through RenderWare)", scale);
    {
        Lock l;
        g_scale = scale;
    }
    reinterpret_cast<void(__cdecl*)()>(Live(g_resetAndRestore))();
    Log("supersample: rebuild done");
}

void AfterPresent(IDirect3DDevice9* dev)
{
    RunScheduler();  // script tasks: on the game's main thread, between frames
    PollOptions();   // the Mods tab waiting for a new key
    RunPluginFrame(dev);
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
    if (InterlockedExchange(&g_shotRequest, 0)) {
        if (g_scale > 1 && !g_resolveBroken && !g_bigs.empty())
            g_shotWait = 3;  // Resolve saves the scene
        else
            ShootScreen(dev, g_scale > 1 ? "no supersampled scene here" : "the render scale is 1x");
    } else if (g_shotWait > 0 && --g_shotWait == 0) {
        ShootScreen(dev, "no scene was resolved in the last frames");
    }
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
    UINT cw = w, ch = h;
    if ((usage & D3DUSAGE_RENDERTARGET) && pool == D3DPOOL_DEFAULT && g_scale > 1 && !t_exempt) {
        Lock l;
        ReadBackbufferSize(dev);
        if (w == g_bbW && h == g_bbH) {
            cw = w * g_scale;
            ch = h * g_scale;
        }
    }
    HRESULT hr = REAL(kCreateTexture, HRESULT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9**, HANDLE*)(
        dev, cw, ch, levels, usage, fmt, pool, out, sh);
    if (FAILED(hr) && cw != w) {  // no room: fall back to the size the game asked for
        Log("supersample: %ux%u texture failed (%#lx); creating it at %ux%u", cw, ch, hr, w, h);
        cw = w;
        ch = h;
        hr = REAL(kCreateTexture, HRESULT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9**, HANDLE*)(
            dev, w, h, levels, usage, fmt, pool, out, sh);
    }
    if (SUCCEEDED(hr) && cw != w && out && *out) {
        IDirect3DSurface9* level = nullptr;
        if (SUCCEEDED((*out)->GetSurfaceLevel(0, &level)) && level) {
            level->Release();  // the texture keeps it alive; we only need its identity
            Lock l;
            for (auto it = g_bigs.begin(); it != g_bigs.end();)  // an old entry at a reused address
                if (it->big == *out || it->level == level) {
                    if (it->copy)
                        it->copy->Release();
                    it = g_bigs.erase(it);
                } else {
                    ++it;
                }
            g_bigs.push_back({*out, level, w, h, nullptr, true});
        }
    }
    if (usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL))
        Log("create: %s texture %ux%u %s, %u levels -> %p (%#lx)%s", usage & D3DUSAGE_RENDERTARGET ? "render-target" : "depth",
            cw, ch, Fmt(fmt), levels, out ? (void*)*out : nullptr, hr, cw != w ? " (enlarged for supersampling)" : "");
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
    if (i == 0 && SUCCEEDED(hr)) {
        g_curRT = s;
        for (BigTexture& b : g_bigs)
            if (b.level == s)
                b.dirty = true;
        bool big = IsBig(s);
        if (big != g_bigRT) {
            g_bigRT = big;
            BindDepth(dev);  // the automatic depth buffer or ours, to match
        }
    }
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
    Lock l;
    HRESULT hr = REAL(kSetDepthStencil, HRESULT, IDirect3DSurface9*)(dev, EffectiveDepth(dev, s));
    if (SUCCEEDED(hr)) {
        g_curDS = s;
        g_gameDS = s;
    }
    Event("SetDepthStencilSurface %s", Label(s).c_str());
    return hr;
}

H(HRESULT, HGetDepthStencil, IDirect3DSurface9** out)
{
    HRESULT hr = REAL(kGetDepthStencil, HRESULT, IDirect3DSurface9**)(dev, out);
    Lock l;
    if (SUCCEEDED(hr) && out && *out && *out == g_bigDS && g_gameDS) {  // report what the game bound
        (*out)->Release();
        *out = g_gameDS;
        g_gameDS->AddRef();
    }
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
    D3DVIEWPORT9 scaled;
    {
        Lock l;
        if (v)
            Event("SetViewport (%lu,%lu) %lux%lu z %.2f-%.2f%s", v->X, v->Y, v->Width, v->Height, v->MinZ, v->MaxZ,
                  g_bigRT ? " (scaled)" : "");
        if (v && g_bigRT) {
            scaled = *v;
            scaled.X *= g_scale;
            scaled.Y *= g_scale;
            scaled.Width *= g_scale;
            scaled.Height *= g_scale;
            v = &scaled;
        }
    }
    return REAL(kSetViewport, HRESULT, const D3DVIEWPORT9*)(dev, v);
}

H(HRESULT, HGetViewport, D3DVIEWPORT9* v)
{
    HRESULT hr = REAL(kGetViewport, HRESULT, D3DVIEWPORT9*)(dev, v);
    if (SUCCEEDED(hr) && v && g_bigRT) {  // report the viewport in the game's units
        v->X /= g_scale;
        v->Y /= g_scale;
        v->Width /= g_scale;
        v->Height /= g_scale;
    }
    return hr;
}

H(HRESULT, HSetScissorRect, const RECT* r)
{
    RECT scaled;
    {
        Lock l;
        Event("SetScissorRect %s", RectStr(r).c_str());
        if (r && g_bigRT) {
            scaled = {r->left * g_scale, r->top * g_scale, r->right * g_scale, r->bottom * g_scale};
            r = &scaled;
        }
    }
    return REAL(kSetScissorRect, HRESULT, const RECT*)(dev, r);
}

bool ResolveFail(const char* what, HRESULT hr)
{
    Log("supersample: resolve %s failed (%#lx); the game reads the enlarged textures directly from now on", what, hr);
    g_resolveBroken = true;
    return false;
}

// Average each NxN block of b.big into b.copy. Every state it changes is restored.
bool Resolve(IDirect3DDevice9* dev, BigTexture& b)
{
    HRESULT hr;
    if (!g_resolveVs && FAILED(hr = dev->CreateVertexShader(reinterpret_cast<const DWORD*>(g_fullscreen_vs), &g_resolveVs)))
        return ResolveFail("CreateVertexShader", hr);
    if (!g_resolvePs && FAILED(hr = dev->CreatePixelShader(reinterpret_cast<const DWORD*>(g_resolve_ps), &g_resolvePs)))
        return ResolveFail("CreatePixelShader", hr);
    if (!g_resolveDecl) {
        const D3DVERTEXELEMENT9 elements[] = {
            {0, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
            {0, 16, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
            D3DDECL_END()};
        if (FAILED(hr = dev->CreateVertexDeclaration(elements, &g_resolveDecl)))
            return ResolveFail("CreateVertexDeclaration", hr);
    }
    if (!g_resolveState && FAILED(hr = dev->CreateStateBlock(D3DSBT_ALL, &g_resolveState)))
        return ResolveFail("CreateStateBlock", hr);
    if (!b.copy) {
        D3DSURFACE_DESC d;
        if (FAILED(hr = b.big->GetLevelDesc(0, &d)))
            return ResolveFail("GetLevelDesc", hr);
        if (FAILED(hr = REAL(kCreateTexture, HRESULT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9**,
                             HANDLE*)(dev, b.w, b.h, 1, D3DUSAGE_RENDERTARGET, d.Format, D3DPOOL_DEFAULT, &b.copy, nullptr)))
            return ResolveFail("CreateTexture", hr);
        Log("supersample: resolving %p (%ux%u) into %p (%ux%u)", (void*)b.big, b.w * g_scale, b.h * g_scale, (void*)b.copy,
            b.w, b.h);
        b.dirty = true;
    }
    if (!b.dirty)
        return true;

    IDirect3DSurface9 *target = nullptr, *savedRT = nullptr, *savedDS = nullptr;
    if (FAILED(hr = b.copy->GetSurfaceLevel(0, &target)))
        return ResolveFail("GetSurfaceLevel", hr);
    t_internal = true;
    REAL(kGetRenderTarget, HRESULT, DWORD, IDirect3DSurface9**)(dev, 0, &savedRT);
    REAL(kGetDepthStencil, HRESULT, IDirect3DSurface9**)(dev, &savedDS);
    g_resolveState->Capture();

    REAL(kSetRenderTarget, HRESULT, DWORD, IDirect3DSurface9*)(dev, 0, target);
    REAL(kSetDepthStencil, HRESULT, IDirect3DSurface9*)(dev, nullptr);
    D3DVIEWPORT9 vp = {0, 0, b.w, b.h, 0.0f, 1.0f};
    REAL(kSetViewport, HRESULT, const D3DVIEWPORT9*)(dev, &vp);
    const float halfPixel[4] = {-1.0f / b.w, 1.0f / b.h, 0, 0};
    const float params[4] = {1.0f / (b.w * g_scale), 1.0f / (b.h * g_scale), (float)g_scale, 0};
    dev->SetVertexShader(g_resolveVs);
    dev->SetPixelShader(g_resolvePs);
    dev->SetVertexDeclaration(g_resolveDecl);
    dev->SetVertexShaderConstantF(0, halfPixel, 1);
    dev->SetPixelShaderConstantF(0, params, 1);
    REAL(kSetTexture, HRESULT, DWORD, IDirect3DBaseTexture9*)(dev, 0, b.big);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
    dev->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    dev->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
    dev->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    dev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    dev->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    dev->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    dev->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
    dev->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
    dev->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
    dev->SetRenderState(D3DRS_FOGENABLE, FALSE);
    struct Vertex {
        float x, y, z, w, u, v;
    };
    const Vertex tri[3] = {{-1, -1, 0, 1, 0, 1}, {-1, 3, 0, 1, 0, -1}, {3, -1, 0, 1, 2, 1}};
    hr = REAL(kDrawPrimitiveUP, HRESULT, D3DPRIMITIVETYPE, UINT, const void*, UINT)(dev, D3DPT_TRIANGLELIST, 1, tri, sizeof(Vertex));

    REAL(kSetRenderTarget, HRESULT, DWORD, IDirect3DSurface9*)(dev, 0, savedRT);
    REAL(kSetDepthStencil, HRESULT, IDirect3DSurface9*)(dev, savedDS);
    g_resolveState->Apply();  // after the render target: setting one resets the viewport
    if (savedRT)
        savedRT->Release();
    if (savedDS)
        savedDS->Release();
    target->Release();
    t_internal = false;
    if (FAILED(hr))
        return ResolveFail("draw", hr);
    b.dirty = false;
    ++g_resolves;
    if (g_shotWait > 0) {
        g_shotWait = 0;
        IDirect3DSurface9* level = nullptr;
        if (SUCCEEDED(b.big->GetSurfaceLevel(0, &level))) {
            char what[48];
            snprintf(what, sizeof what, "the 3D scene at %dx", g_scale);
            SaveRenderTarget(dev, level, what);
            level->Release();
        }
    }
    return true;
}

H(HRESULT, HSetTexture, DWORD stage, IDirect3DBaseTexture9* t)
{
    if (t_internal)
        return REAL(kSetTexture, HRESULT, DWORD, IDirect3DBaseTexture9*)(dev, stage, t);
    if (t && !g_bigs.empty() && !g_bigRT && !g_resolveBroken) {  // read at screen size: substitute the resolved copy
        Lock l;
        for (BigTexture& b : g_bigs)
            if (b.big == t) {
                if (Resolve(dev, b)) {
                    t = b.copy;
                    ++g_texSubs;
                }
                break;
            }
    }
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

void CountDraw()
{
    if (!g_tracing)
        return;
    Lock l;
    ++g_draws[{Layer(), g_curRT, g_curDS}];
}

H(HRESULT, HDrawPrimitive, D3DPRIMITIVETYPE t, UINT a, UINT b)
{
    CountDraw();
    return REAL(kDrawPrimitive, HRESULT, D3DPRIMITIVETYPE, UINT, UINT)(dev, t, a, b);
}

H(HRESULT, HDrawIndexedPrimitive, D3DPRIMITIVETYPE t, INT bv, UINT mi, UINT nv, UINT si, UINT pc)
{
    CountDraw();
    return REAL(kDrawIndexedPrimitive, HRESULT, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT)(dev, t, bv, mi, nv, si, pc);
}

H(HRESULT, HDrawPrimitiveUP, D3DPRIMITIVETYPE t, UINT pc, const void* v, UINT stride)
{
    CountDraw();
    return REAL(kDrawPrimitiveUP, HRESULT, D3DPRIMITIVETYPE, UINT, const void*, UINT)(dev, t, pc, v, stride);
}

H(HRESULT, HDrawIndexedPrimitiveUP, D3DPRIMITIVETYPE t, UINT mi, UINT nv, UINT pc, const void* idx, D3DFORMAT f,
  const void* v, UINT stride)
{
    CountDraw();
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
    g_scale = ScaleSetting();
    // the state the hooks rely on is read before any hook can run
    g_real[kGetBackBuffer] = vtbl[kGetBackBuffer];
    g_real[kGetDepthStencil] = vtbl[kGetDepthStencil];
    ReadBackbufferSize(dev);
    ReadAutoDepth(dev);
    Log("supersample: %dx (backbuffer %ux%u)%s", g_scale, g_bbW, g_bbH, g_scale > 1 ? "" : ", off");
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

bool BackbufferSize(unsigned& width, unsigned& height)
{
    width = g_bbW;
    height = g_bbH;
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

}  // namespace ribosome

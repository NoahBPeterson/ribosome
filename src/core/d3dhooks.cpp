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

#include "core.h"

namespace ribosome {

namespace {

constexpr uint32_t kCurrentLayer = 0x654;  // cRenderer: number of the layer being drawn
constexpr size_t kMaxEvents = 20000;

// ---- vtable slots (IDirect3DDevice9) ----
enum Slot {
    kPresent = 17, kGetBackBuffer = 18, kCreateTexture = 23, kCreateRenderTarget = 28, kCreateDepthStencil = 29,
    kUpdateSurface = 30, kGetRenderTargetData = 32, kStretchRect = 34, kColorFill = 35, kSetRenderTarget = 37,
    kGetRenderTarget = 38, kSetDepthStencil = 39, kGetDepthStencil = 40, kClear = 43, kSetViewport = 47,
    kSetTexture = 65, kSetScissorRect = 75, kDrawPrimitive = 81, kDrawIndexedPrimitive = 82,
    kDrawPrimitiveUP = 83, kDrawIndexedPrimitiveUP = 84,
};
constexpr int kSwapChainPresent = 3;

void* g_real[128];  // original device functions, by slot
void* g_realSwapPresent = nullptr;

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

void Event(const char* fmt, ...)
{
    if (!g_tracing || g_events >= kMaxEvents)
        return;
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

void StartTrace(IDirect3DDevice9* dev)
{
    g_out.clear();
    g_events = 0;
    g_draws.clear();
    g_sampled.clear();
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
    D3DVIEWPORT9 vp = {};
    dev->GetViewport(&vp);
    Event("frame start: RT %s, depth %s, viewport (%lu,%lu) %lux%lu", Label(g_curRT).c_str(), Label(g_curDS).c_str(),
          vp.X, vp.Y, vp.Width, vp.Height);
}

void EndTrace()
{
    g_tracing = false;
    std::string s = g_out;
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

void BeforePresent(const char* via)
{
    Lock l;
    if (++g_presents == 1)
        Log("hooks: first Present, via %s", via);
    if (g_tracing)
        EndTrace();
}

void AfterPresent(IDirect3DDevice9* dev)
{
    Lock l;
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
    HRESULT hr = REAL(kPresent, HRESULT, const RECT*, const RECT*, HWND, const RGNDATA*)(dev, a, b, w, r);
    AfterPresent(dev);
    return hr;
}

HRESULT STDMETHODCALLTYPE HSwapPresent(IDirect3DSwapChain9* sc, const RECT* a, const RECT* b, HWND w, const RGNDATA* r,
                                       DWORD flags)
{
    BeforePresent("a swap chain");
    HRESULT hr = reinterpret_cast<HRESULT(STDMETHODCALLTYPE*)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND,
                                                              const RGNDATA*, DWORD)>(g_realSwapPresent)(sc, a, b, w, r, flags);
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

void Install(IDirect3DDevice9* dev)
{
    void** vtbl = *reinterpret_cast<void***>(dev);
    const struct {
        int slot;
        void* hook;
    } hooks[] = {
        {kPresent, (void*)&HPresent}, {kGetBackBuffer, (void*)&HGetBackBuffer}, {kCreateTexture, (void*)&HCreateTexture},
        {kCreateRenderTarget, (void*)&HCreateRenderTarget}, {kCreateDepthStencil, (void*)&HCreateDepthStencil},
        {kUpdateSurface, (void*)&HUpdateSurface}, {kGetRenderTargetData, (void*)&HGetRenderTargetData},
        {kStretchRect, (void*)&HStretchRect}, {kColorFill, (void*)&HColorFill}, {kSetRenderTarget, (void*)&HSetRenderTarget},
        {kGetRenderTarget, (void*)&HGetRenderTarget}, {kSetDepthStencil, (void*)&HSetDepthStencil},
        {kGetDepthStencil, (void*)&HGetDepthStencil}, {kClear, (void*)&HClear}, {kSetViewport, (void*)&HSetViewport},
        {kSetTexture, (void*)&HSetTexture}, {kSetScissorRect, (void*)&HSetScissorRect},
        {kDrawPrimitive, (void*)&HDrawPrimitive}, {kDrawIndexedPrimitive, (void*)&HDrawIndexedPrimitive},
        {kDrawPrimitiveUP, (void*)&HDrawPrimitiveUP}, {kDrawIndexedPrimitiveUP, (void*)&HDrawIndexedPrimitiveUP},
    };
    int ok = 0;
    for (const auto& h : hooks)
        ok += Patch(vtbl, h.slot, h.hook, &g_real[h.slot]);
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

void StartDeviceHooks(const GameBuild& build)
{
    if (strcmp(build.id, "spore-2024") != 0 && strcmp(build.id, "ga-2024") != 0)
        return;
    InitializeCriticalSection(&g_lock);
    HANDLE t = CreateThread(nullptr, 0, WaitForDevice, nullptr, 0, nullptr);
    if (t)
        CloseHandle(t);
}

}  // namespace ribosome

// Supersampling in graphics.dll: Spore's 3D scene rendered N times larger than the screen and averaged down.
//
// A frame trace showed that Spore never draws its 3D scene into the backbuffer: layer 3 renders it into
// screen-sized render-target textures (with the device's automatic depth buffer), and layer 22 composites them to
// the backbuffer with one full-screen draw. So screen-sized render-target textures are created N times larger;
// while one is bound, the automatic depth buffer is swapped for an N-times one and viewports and scissor
// rectangles are scaled. Layer 22's composite and bloom read the scene at screen size: when the game binds an
// enlarged texture for reading while drawing into a normal-size target, the plugin first averages each NxN block
// into a screen-sized copy (the resolve, shaders/resolve_ps.hlsl) and binds that instead. The UI, the shadow maps
// and the bloom chain keep their sizes.
//
// Settings: ribosome.ini [graphics] supersample=N (1 to 4, 2 when absent; 1 is off), and the Render scale row on
// the Image quality tab; a new scale rebuilds the scene at once (api->request_scene_rebuild: the game's own
// device reset recreates its render targets, and the CreateTexture hook makes them at the new size).
//
// High-resolution screenshots: a screenshot request (Ctrl+Shift+S, shot.request, a drive's `shot`) at 2x or more
// saves the 3D scene at the render scale, as the scene texture holds it just before its resolve (so without the
// UI, and without the bloom layer 22 adds while compositing). At 1x, or where no scene is resolved, Ribosome
// saves the screen.
//
// Every device method goes through Ribosome's device hook chain (api->hook_device); the plugin's own calls to
// the methods it hooks go through the originals (Orig), so they are not scaled again.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "graphics.h"
#include "shaders/fullscreen_vs.h"
#include "shaders/resolve_ps.h"

namespace graphics {

namespace {

constexpr int kMaxScale = 4;

// ---- IDirect3DDevice9 vtable slots ----
enum Slot {
    kCreateTexture = 23, kSetRenderTarget = 37, kSetDepthStencil = 39, kGetDepthStencil = 40, kSetViewport = 47,
    kGetViewport = 48, kSetTexture = 65, kSetScissorRect = 75, kGetScissorRect = 76, kSlots = 119,
};
void* g_orig[kSlots];  // what each hook calls to go on (only the hooked slots are set)

template <class F> F Orig(int slot) { return reinterpret_cast<F>(g_orig[slot]); }
#define H(ret, name, ...) ret STDMETHODCALLTYPE name(IDirect3DDevice9* dev, __VA_ARGS__)
#define ORIG(slot, ret, ...) Orig<ret(STDMETHODCALLTYPE*)(IDirect3DDevice9*, __VA_ARGS__)>(slot)

CRITICAL_SECTION g_lock;
struct Lock {
    Lock() { EnterCriticalSection(&g_lock); }
    ~Lock() { LeaveCriticalSection(&g_lock); }
};

int g_scale = 1;                        // in force; 1 = off
volatile LONG g_pending = 0;            // a scale chosen since, applied at the next device reset (0: none)
IDirect3DSurface9* g_autoDS = nullptr;  // the device's automatic depth buffer (identity only)
IDirect3DSurface9* g_bigDS = nullptr;   // ours: g_scale times its size (default pool, owned)
IDirect3DSurface9* g_gameDS = nullptr;  // the depth buffer the game believes is bound
int g_rtScale = 0;                      // render target 0 is this many times the game's size (0: as it asked)
UINT g_bbW = 0, g_bbH = 0;              // backbuffer size, as the game knows it
int g_display = 1;                      // the real backbuffer is this many times larger (high-resolution screens)

// An enlarged scene texture and its screen-sized resolved copy.
struct BigTexture {
    IDirect3DTexture9* big;    // the game's (identity only)
    IDirect3DSurface9* level;  // its level 0, as the game binds it as a render target (identity only)
    UINT w, h;                 // the size the game asked for
    IDirect3DTexture9* copy;   // ours, at the game's size: default pool, released before Reset
    bool dirty;                // drawn into since copy's last resolve
    IDirect3DTexture9* copyD;  // ours, at the real backbuffer's size (g_display > 1 and the scene larger still)
    bool dirtyD;
};
std::vector<BigTexture> g_bigs;
IDirect3DVertexShader9* g_resolveVs = nullptr;
IDirect3DPixelShader9* g_resolvePs = nullptr;
IDirect3DVertexDeclaration9* g_resolveDecl = nullptr;
IDirect3DStateBlock9* g_resolveState = nullptr;  // released before Reset
bool g_resolveBroken = false;
int g_shotWait = 0;  // frames left to catch the scene's resolve for a screenshot

int Clamp(int scale) { return scale < 1 || scale > kMaxScale ? 1 : scale; }

// The scene's scale in force: the render scale, but on a high-resolution screen at least the screen's scale and a
// multiple of it (so the composite onto the larger backbuffer reads whole blocks): 3x on a 2x screen is 4x.
int Scene()
{
    if (g_display <= 1)
        return g_scale;
    int s = (g_scale + g_display - 1) / g_display * g_display;
    return s > kMaxScale ? g_display : s;
}

// The game's backbuffer size (on a high-resolution screen the real backbuffer is larger: treated as enlarged).
void ReadBackbufferSize(IDirect3DDevice9* dev)
{
    unsigned w = 0, h = 0;
    if (api->backbuffer_size(&w, &h) && w) {
        g_bbW = w;
        g_bbH = h;
    }
    IDirect3DSurface9* bb = nullptr;
    D3DSURFACE_DESC d;
    if (g_bbW && SUCCEEDED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) {
        if (SUCCEEDED(bb->GetDesc(&d)) && d.Width >= g_bbW)
            g_display = int(d.Width / g_bbW);
        bb->Release();
    }
}

// Before this plugin's GetDepthStencil hook goes in, or with nothing of ours bound (after a Reset).
void ReadAutoDepth(IDirect3DDevice9* dev)
{
    IDirect3DSurface9* ds = nullptr;
    g_autoDS = nullptr;
    if (SUCCEEDED(dev->GetDepthStencilSurface(&ds)) && ds) {
        g_autoDS = ds;
        ds->Release();
    }
    g_gameDS = g_autoDS;
}

// How many times larger than the screen the scene is drawn into the enlarged textures: g_scale, or, for the plain
// view, 1 (in a corner of them).
int DrawScale() { return PlainView() && g_display == 1 ? 1 : g_rtScale; }

// How many times the game's size a render target is: Scene() for the enlarged scene textures, g_display for the
// real backbuffer on a high-resolution screen, 0 for anything else.
int RtScale(IDirect3DSurface9* s)
{
    D3DSURFACE_DESC d;
    if (!s || !g_bbW || FAILED(s->GetDesc(&d)))
        return 0;
    for (int n : {Scene(), g_display})
        if (n > 1 && d.Width == g_bbW * n && d.Height == g_bbH * n)
            return n;
    return 0;
}

// The depth buffer actually bound for what the game asked for: our enlarged one in place of the automatic one
// while an enlarged render target is bound.
IDirect3DSurface9* EffectiveDepth(IDirect3DDevice9* dev, IDirect3DSurface9* wanted)
{
    // the automatic depth buffer is the real backbuffer's size: swapped only for a scene larger than that
    if (!g_rtScale || g_rtScale == g_display || !wanted || wanted != g_autoDS)
        return wanted;
    if (!g_bigDS) {
        D3DSURFACE_DESC d;
        if (FAILED(wanted->GetDesc(&d)))
            return wanted;
        HRESULT hr = dev->CreateDepthStencilSurface(g_bbW * Scene(), g_bbH * Scene(), d.Format, D3DMULTISAMPLE_NONE, 0,
                                                    FALSE, &g_bigDS, nullptr);
        Log("supersample: depth buffer %ux%u (format %u) (%#lx)", g_bbW * Scene(), g_bbH * Scene(), (unsigned)d.Format, hr);
        if (FAILED(hr)) {
            g_bigDS = nullptr;
            return wanted;
        }
    }
    return g_bigDS;
}

void BindDepth(IDirect3DDevice9* dev)
{
    ORIG(kSetDepthStencil, HRESULT, IDirect3DSurface9*)(dev, EffectiveDepth(dev, g_gameDS));
}

void ReleaseAll()
{
    if (g_bigDS) {
        g_bigDS->Release();
        g_bigDS = nullptr;
    }
    g_rtScale = 0;
    for (BigTexture& b : g_bigs) {
        if (b.copy)
            b.copy->Release();
        if (b.copyD)
            b.copyD->Release();
    }
    g_bigs.clear();  // the game releases and recreates its textures around a Reset
    if (g_resolveState) {
        g_resolveState->Release();
        g_resolveState = nullptr;
    }
}

bool ResolveFail(const char* what, HRESULT hr)
{
    Log("supersample: resolve %s failed (%#lx); the game reads the enlarged textures directly from now on", what, hr);
    g_resolveBroken = true;
    return false;
}

// Average each block of b.big into the copy `factor` times the game's size (1: b.copy; g_display: b.copyD), each
// block Scene() / factor across. Every state it changes is restored.
bool Resolve(IDirect3DDevice9* dev, BigTexture& b, int factor)
{
    IDirect3DTexture9*& copy = factor == 1 ? b.copy : b.copyD;
    bool& dirty = factor == 1 ? b.dirty : b.dirtyD;
    const UINT cw = b.w * factor, ch = b.h * factor;
    const int n = Scene() / factor;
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
    if (!copy) {
        D3DSURFACE_DESC d;
        if (FAILED(hr = b.big->GetLevelDesc(0, &d)))
            return ResolveFail("GetLevelDesc", hr);
        if (FAILED(hr = ORIG(kCreateTexture, HRESULT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9**,
                             HANDLE*)(dev, cw, ch, 1, D3DUSAGE_RENDERTARGET, d.Format, D3DPOOL_DEFAULT, &copy, nullptr)))
            return ResolveFail("CreateTexture", hr);
        Log("supersample: resolving %p (%ux%u) into %p (%ux%u)", (void*)b.big, b.w * Scene(), b.h * Scene(), (void*)copy,
            cw, ch);
        dirty = true;
    }
    if (!dirty)
        return true;

    IDirect3DSurface9 *target = nullptr, *savedRT = nullptr, *savedDS = nullptr;
    if (FAILED(hr = copy->GetSurfaceLevel(0, &target)))
        return ResolveFail("GetSurfaceLevel", hr);
    dev->GetRenderTarget(0, &savedRT);  // not hooked here
    ORIG(kGetDepthStencil, HRESULT, IDirect3DSurface9**)(dev, &savedDS);
    g_resolveState->Capture();

    ORIG(kSetRenderTarget, HRESULT, DWORD, IDirect3DSurface9*)(dev, 0, target);
    ORIG(kSetDepthStencil, HRESULT, IDirect3DSurface9*)(dev, nullptr);
    D3DVIEWPORT9 vp = {0, 0, cw, ch, 0.0f, 1.0f};
    ORIG(kSetViewport, HRESULT, const D3DVIEWPORT9*)(dev, &vp);
    const float halfPixel[4] = {-1.0f / cw, 1.0f / ch, 0, 0};
    const float params[4] = {1.0f / (b.w * Scene()), 1.0f / (b.h * Scene()), (float)n, 0};
    dev->SetVertexShader(g_resolveVs);
    dev->SetPixelShader(g_resolvePs);
    dev->SetVertexDeclaration(g_resolveDecl);
    dev->SetVertexShaderConstantF(0, halfPixel, 1);
    dev->SetPixelShaderConstantF(0, params, 1);
    ORIG(kSetTexture, HRESULT, DWORD, IDirect3DBaseTexture9*)(dev, 0, b.big);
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
    hr = dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, tri, sizeof(Vertex));
    if (PlainView() && factor == 1 && g_display == 1) {  // the plain view's scene is in the corner, at 1x: copy it as it is
        IDirect3DSurface9* level = nullptr;
        if (SUCCEEDED(b.big->GetSurfaceLevel(0, &level))) {
            const RECT corner = {0, 0, (LONG)b.w, (LONG)b.h};
            hr = dev->StretchRect(level, &corner, target, nullptr, D3DTEXF_NONE);
            level->Release();
        }
    }

    ORIG(kSetRenderTarget, HRESULT, DWORD, IDirect3DSurface9*)(dev, 0, savedRT);
    ORIG(kSetDepthStencil, HRESULT, IDirect3DSurface9*)(dev, savedDS);
    g_resolveState->Apply();  // after the render target: setting one resets the viewport
    if (savedRT)
        savedRT->Release();
    if (savedDS)
        savedDS->Release();
    target->Release();
    if (FAILED(hr))
        return ResolveFail("draw", hr);
    dirty = false;
    if (g_shotWait > 0) {
        g_shotWait = 0;
        IDirect3DSurface9* level = nullptr;
        if (SUCCEEDED(b.big->GetSurfaceLevel(0, &level))) {
            char what[48];
            snprintf(what, sizeof what, "the 3D scene at %dx", Scene());
            api->save_render_target(dev, level, what);
            level->Release();
        }
    }
    return true;
}

// ---- the hooks ----
H(HRESULT, HCreateTexture, UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT fmt, D3DPOOL pool,
  IDirect3DTexture9** out, HANDLE* sh)
{
    UINT cw = w, ch = h;
    if ((usage & D3DUSAGE_RENDERTARGET) && pool == D3DPOOL_DEFAULT && !api->is_exempt_from_supersampling()) {
        Lock l;
        ReadBackbufferSize(dev);
        if (Scene() > 1 && w == g_bbW && h == g_bbH) {
            cw = w * Scene();
            ch = h * Scene();
        }
    }
    HRESULT hr = ORIG(kCreateTexture, HRESULT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9**, HANDLE*)(
        dev, cw, ch, levels, usage, fmt, pool, out, sh);
    if (FAILED(hr) && cw != w) {  // no room: fall back to the size the game asked for
        Log("supersample: %ux%u texture failed (%#lx); creating it at %ux%u", cw, ch, hr, w, h);
        cw = w;
        ch = h;
        hr = ORIG(kCreateTexture, HRESULT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9**, HANDLE*)(
            dev, w, h, levels, usage, fmt, pool, out, sh);
    }
    if (SUCCEEDED(hr) && cw != w && out && *out) {
        Log("supersample: render target %ux%u enlarged to %ux%u -> %p", w, h, cw, ch, (void*)*out);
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
            g_bigs.push_back({*out, level, w, h, nullptr, true, nullptr, true});
        }
    }
    return hr;
}

H(HRESULT, HSetRenderTarget, DWORD i, IDirect3DSurface9* s)
{
    HRESULT hr = ORIG(kSetRenderTarget, HRESULT, DWORD, IDirect3DSurface9*)(dev, i, s);
    Lock l;
    if (i == 0 && SUCCEEDED(hr)) {
        for (BigTexture& b : g_bigs)
            if (b.level == s)
                b.dirty = b.dirtyD = true;
        int scale = RtScale(s);
        if (scale != g_rtScale) {
            g_rtScale = scale;
            BindDepth(dev);  // the automatic depth buffer or ours, to match
        }
        if (scale && PlainView() && g_display == 1) {  // setting a target also sets the viewport to all of it
            const D3DVIEWPORT9 corner = {0, 0, g_bbW, g_bbH, 0.0f, 1.0f};
            ORIG(kSetViewport, HRESULT, const D3DVIEWPORT9*)(dev, &corner);
        }
    }
    return hr;
}

H(HRESULT, HSetDepthStencil, IDirect3DSurface9* s)
{
    Lock l;
    HRESULT hr = ORIG(kSetDepthStencil, HRESULT, IDirect3DSurface9*)(dev, EffectiveDepth(dev, s));
    if (SUCCEEDED(hr))
        g_gameDS = s;
    return hr;
}

H(HRESULT, HGetDepthStencil, IDirect3DSurface9** out)
{
    HRESULT hr = ORIG(kGetDepthStencil, HRESULT, IDirect3DSurface9**)(dev, out);
    Lock l;
    if (SUCCEEDED(hr) && out && *out && *out == g_bigDS && g_gameDS) {  // report what the game bound
        (*out)->Release();
        *out = g_gameDS;
        g_gameDS->AddRef();
    }
    return hr;
}

H(HRESULT, HSetViewport, const D3DVIEWPORT9* v)
{
    D3DVIEWPORT9 scaled;
    if (v && g_rtScale) {
        scaled = *v;
        scaled.X *= DrawScale();
        scaled.Y *= DrawScale();
        scaled.Width *= DrawScale();
        scaled.Height *= DrawScale();
        v = &scaled;
    }
    return ORIG(kSetViewport, HRESULT, const D3DVIEWPORT9*)(dev, v);
}

H(HRESULT, HGetViewport, D3DVIEWPORT9* v)
{
    HRESULT hr = ORIG(kGetViewport, HRESULT, D3DVIEWPORT9*)(dev, v);
    if (SUCCEEDED(hr) && v && g_rtScale) {  // report the viewport in the game's units
        v->X /= DrawScale();
        v->Y /= DrawScale();
        v->Width /= DrawScale();
        v->Height /= DrawScale();
    }
    return hr;
}

H(HRESULT, HSetScissorRect, const RECT* r)
{
    RECT scaled;
    if (r && g_rtScale) {
        scaled = {r->left * DrawScale(), r->top * DrawScale(), r->right * DrawScale(), r->bottom * DrawScale()};
        r = &scaled;
    }
    return ORIG(kSetScissorRect, HRESULT, const RECT*)(dev, r);
}

H(HRESULT, HGetScissorRect, RECT* r)
{
    HRESULT hr = ORIG(kGetScissorRect, HRESULT, RECT*)(dev, r);
    if (SUCCEEDED(hr) && r && g_rtScale) {  // in the game's units: it sets back what it read
        const LONG n = DrawScale();
        *r = {r->left / n, r->top / n, r->right / n, r->bottom / n};
    }
    return hr;
}

H(HRESULT, HSetTexture, DWORD stage, IDirect3DBaseTexture9* t)
{
    // read while drawing into a target of another scale: the copy resolved to that target's scale instead (the
    // game's size, or on a high-resolution screen the real backbuffer's)
    const int want = g_rtScale ? g_rtScale : 1;
    if (t && !g_bigs.empty() && want != Scene() && !g_resolveBroken) {
        Lock l;
        for (BigTexture& b : g_bigs)
            if (b.big == t) {
                if (Resolve(dev, b, want))
                    t = want == 1 ? b.copy : b.copyD;
                break;
            }
    }
    return ORIG(kSetTexture, HRESULT, DWORD, IDirect3DBaseTexture9*)(dev, stage, t);
}

// ---- the device, its resets, the frames and screenshots ----
void OnDeviceReady(void*, void* device)
{
    IDirect3DDevice9* dev = static_cast<IDirect3DDevice9*>(device);
    Lock l;
    ReadBackbufferSize(dev);
    ReadAutoDepth(dev);
    g_rtScale = g_display > 1 ? g_display : 0;  // the backbuffer is bound
    Log("supersample: %dx (backbuffer %ux%u%s)%s", Scene(), g_bbW, g_bbH, g_display > 1 ? ", twice that in real pixels" : "",
        Scene() > 1 ? "" : ", off");
}

void OnReset(void*, void* device, int before)
{
    Lock l;
    if (before) {
        ReleaseAll();
        if (LONG pending = InterlockedExchange(&g_pending, 0)) {
            g_scale = (int)pending;  // the game recreates its render targets after this Reset: at the new scale
            Log("supersample: now %dx", g_scale);
        }
        return;
    }
    IDirect3DDevice9* dev = static_cast<IDirect3DDevice9*>(device);
    ReadBackbufferSize(dev);
    ReadAutoDepth(dev);  // nothing of ours is bound: Reset binds the backbuffer and the automatic depth buffer
    g_rtScale = g_display > 1 ? g_display : 0;
}

void OnFrame(void*, void* device)
{
    if (g_shotWait > 0 && --g_shotWait == 0) {  // asked for, but no scene was resolved: the screen instead
        IDirect3DDevice9* dev = static_cast<IDirect3DDevice9*>(device);
        IDirect3DSurface9* bb = nullptr;
        if (SUCCEEDED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) {
            Log("screenshot: no scene was resolved in the last frames; saving the screen");
            api->save_render_target(dev, bb, "the screen");
            bb->Release();
        }
    }
}

int OnScreenshot(void*, void*)
{
    Lock l;
    if (Scene() < 2 || g_resolveBroken || g_bigs.empty())
        return 0;  // Ribosome saves the screen
    g_shotWait = 3;  // Resolve saves the scene
    return 1;
}

void ScaleChosen(void*, int scale)
{
    InterlockedExchange(&g_pending, Clamp(scale));
    Log("supersample: render scale %dx chosen; rebuilding the scene", Clamp(scale));
    api->request_scene_rebuild();
}

// "1x (off)", "2x  (2336 x 1460)": the resolution each scale gives.
const char* g_off = "off";
int DescribeScale(void*, int index, char* text, size_t size)
{
    int scale = index + 1;
    unsigned w = 0, h = 0;
    if (scale == 1)
        snprintf(text, size, "1x (%s)", g_off);
    else if (api->backbuffer_size(&w, &h) && w)
        snprintf(text, size, "%dx  (%u x %u)", scale, w * scale, h * scale);
    else
        snprintf(text, size, "%dx", scale);
    return 1;
}


}  // namespace

void SetViewportExactly(IDirect3DDevice9* dev, const D3DVIEWPORT9& vp)
{
    ORIG(kSetViewport, HRESULT, const D3DVIEWPORT9*)(dev, &vp);
}

bool StartSupersampling()
{
    if (strcmp(api->build, "spore-2024") != 0 && strcmp(api->build, "ga-2024") != 0) {
        Log("supersample: unknown game build %s; off", api->build);
        return true;  // the rest of the plugin still works
    }
    InitializeCriticalSection(&g_lock);
    g_scale = Clamp(api->setting(api->plugin, "supersample", 1));  // off until the player picks a scale
    const struct {
        int slot;
        void* detour;
    } hooks[] = {
        {kCreateTexture, (void*)&HCreateTexture}, {kSetRenderTarget, (void*)&HSetRenderTarget},
        {kSetDepthStencil, (void*)&HSetDepthStencil}, {kGetDepthStencil, (void*)&HGetDepthStencil},
        {kSetViewport, (void*)&HSetViewport}, {kGetViewport, (void*)&HGetViewport},
        {kSetScissorRect, (void*)&HSetScissorRect}, {kGetScissorRect, (void*)&HGetScissorRect},
        {kSetTexture, (void*)&HSetTexture},
    };
    if (api->on_device_ready(api->plugin, OnDeviceReady, nullptr) != 0 || api->on_reset(api->plugin, OnReset, nullptr) != 0 ||
        api->on_frame(api->plugin, OnFrame, nullptr) != 0 || api->on_screenshot(api->plugin, OnScreenshot, nullptr) != 0)
        return false;
    for (const auto& h : hooks)
        if (api->hook_device(api->plugin, h.slot, h.detour, &g_orig[h.slot]) != 0)
            return false;
    g_off = graphics_word("render_scale.off", "off");
    const char* scales[kMaxScale] = {"1x", "2x", "3x", "4x"};
    RibosomeChoice c = {sizeof(RibosomeChoice), "supersample", graphics_word("render_scale", "Render scale"), scales, kMaxScale, 1, 1, ScaleChosen, nullptr, DescribeScale};
    api->add_choice(api->plugin, &c);
    return true;
}

}  // namespace graphics

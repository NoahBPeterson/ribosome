// Anti-aliasing and sharpening on Spore's 3D scene: render layer 29, after the 3D scene and before the UI
// (layer 30). Each pass copies the backbuffer into a texture and draws it back through a shader:
//   FXAA: one pass (shaders/fxaa_ps.hlsl)
//   SMAA: three (shaders/smaa.hlsl, from third_party/smaa): edges into one texture, blending weights into
//         another (with SMAA's precomputed area and search textures), then the blend into the backbuffer
//   Sharpening (RCAS, shaders/rcas_ps.hlsl): one pass after either, at one of three strengths
// Settings: ribosome.ini [graphics] antialiasing (0 off, 1 FXAA, 2 SMAA) and sharpening (0 off, 1-3), also set
// from the options screen (options.cpp) and, for the method, cycled with Ctrl+Shift+A.
//
// Facts from the decompilation (both 2024 executables):
//   cRenderer vtable +0x4c: SetLayer(cILayer*, layerNumber, flags); thiscall, takes the renderer's lock
//   cILayer vtable as cRenderer::Render calls it: AddRef +0x0, Release +0x4, (destructor) +0x8, DrawLayer +0xc
//   rw::graphics::ActiveState::m_d3d9Device at 0x016f89d0: the IDirect3DDevice9*
// RenderWare caches Direct3D state, so every state the passes change is restored with a state block (and the
// render target, which state blocks don't hold, by hand).
// Direct3D 9 refuses Device::Reset while default-pool resources or state blocks exist, so the device's Reset
// (vtable slot 16) is wrapped to release them first.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core.h"
#include "shaders/fullscreen_vs.h"
#include "shaders/fxaa_ps.h"
#include "shaders/rcas_ps.h"
#include "shaders/smaa_blend_ps.h"
#include "shaders/smaa_blend_vs.h"
#include "shaders/smaa_edge_ps.h"
#include "shaders/smaa_edge_vs.h"
#include "shaders/smaa_weight_ps.h"
#include "shaders/smaa_weight_vs.h"
#include "../../third_party/smaa/AreaTex.h"
#include "../../third_party/smaa/SearchTex.h"

namespace ribosome {

namespace {

constexpr uint32_t kSetLayerOffset = 0x4c;
// Spore's UI is render layer 30 (registered by cSPUILayerManager::Init; the developers' enum calls 30
// "Swatches" and 29 "UI", but 29 is never registered). 29 runs after the 3D scene (0-26) and before the UI.
constexpr uint32_t kLayerNumber = 29;
constexpr int kResetSlot = 16;
// RCAS strength per level, in stops (0 = strongest): off, low, medium, high
const float kSharpenStops[kSharpenLevels] = {0, 1.5f, 0.8f, 0.2f};

CRITICAL_SECTION g_lock;
volatile int g_method = kAAOff;
volatile int g_sharpen = 0;
volatile bool g_measure = false;  // Ctrl+Shift+D: log how many pixels the next frame's passes change
bool g_broken = false;  // a resource could not be created: stay out of the way from then on

IDirect3DDevice9* g_device = nullptr;  // the device the resources below belong to
// default pool (released before Reset)
IDirect3DTexture9* g_copy = nullptr;   // the frame, copied for a pass to read
IDirect3DTexture9* g_edges = nullptr;  // SMAA
IDirect3DTexture9* g_blend = nullptr;  // SMAA
IDirect3DStateBlock9* g_state = nullptr;
UINT g_width = 0, g_height = 0;
D3DFORMAT g_format = D3DFMT_UNKNOWN;
// managed pool or not a resource (kept over Reset)
IDirect3DTexture9* g_area = nullptr;
IDirect3DTexture9* g_search = nullptr;
IDirect3DVertexShader9* g_vs = nullptr;
IDirect3DPixelShader9* g_fxaaPs = nullptr;
IDirect3DPixelShader9* g_rcasPs = nullptr;
IDirect3DVertexShader9* g_smaaVs[3] = {};
IDirect3DPixelShader9* g_smaaPs[3] = {};
IDirect3DVertexDeclaration9* g_decl = nullptr;

using ResetFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
ResetFn g_realReset = nullptr;

template <class T> void SafeRelease(T*& p)
{
    if (p) {
        p->Release();
        p = nullptr;
    }
}

void ReleaseDeviceBound()
{
    SafeRelease(g_copy);
    SafeRelease(g_edges);
    SafeRelease(g_blend);
    SafeRelease(g_state);
    g_width = g_height = 0;
}

void ReleaseAll()
{
    ReleaseDeviceBound();
    SafeRelease(g_area);
    SafeRelease(g_search);
    SafeRelease(g_vs);
    SafeRelease(g_fxaaPs);
    SafeRelease(g_rcasPs);
    for (int i = 0; i < 3; ++i) {
        SafeRelease(g_smaaVs[i]);
        SafeRelease(g_smaaPs[i]);
    }
    SafeRelease(g_decl);
}

HRESULT STDMETHODCALLTYPE HookedReset(IDirect3DDevice9* dev, D3DPRESENT_PARAMETERS* pp)
{
    EnterCriticalSection(&g_lock);
    ReleaseDeviceBound();
    LeaveCriticalSection(&g_lock);
    HRESULT hr = g_realReset(dev, pp);
    Log("AA: device Reset to %ux%u, result %#lx", pp ? pp->BackBufferWidth : 0, pp ? pp->BackBufferHeight : 0, hr);
    return hr;
}

void WrapReset(IDirect3DDevice9* dev)
{
    void** vtbl = *reinterpret_cast<void***>(dev);
    if (vtbl[kResetSlot] == reinterpret_cast<void*>(&HookedReset))
        return;
    DWORD old;
    if (!VirtualProtect(&vtbl[kResetSlot], sizeof(void*), PAGE_READWRITE, &old)) {
        Log("AA: cannot wrap Device::Reset (VirtualProtect failed), staying off");
        g_broken = true;
        return;
    }
    g_realReset = reinterpret_cast<ResetFn>(vtbl[kResetSlot]);
    vtbl[kResetSlot] = reinterpret_cast<void*>(&HookedReset);
    VirtualProtect(&vtbl[kResetSlot], sizeof(void*), old, &old);
}

bool Fail(const char* what, HRESULT hr)
{
    Log("AA: %s failed (%#lx); anti-aliasing and sharpening stay off", what, hr);
    g_broken = true;
    return false;
}

template <class T> const DWORD* Code(const T& bytes) { return reinterpret_cast<const DWORD*>(bytes); }

// A managed-pool texture filled from SMAA's tables (rows of `pitch` bytes).
bool MakeTable(IDirect3DDevice9* dev, UINT w, UINT h, D3DFORMAT format, const unsigned char* bytes, UINT pitch,
               IDirect3DTexture9*& out, const char* what)
{
    HRESULT hr = dev->CreateTexture(w, h, 1, 0, format, D3DPOOL_MANAGED, &out, nullptr);
    if (FAILED(hr))
        return Fail(what, hr);
    D3DLOCKED_RECT lr;
    if (FAILED(hr = out->LockRect(0, &lr, nullptr, 0)))
        return Fail(what, hr);
    for (UINT y = 0; y < h; ++y)
        memcpy(static_cast<uint8_t*>(lr.pBits) + y * lr.Pitch, bytes + y * pitch, pitch);
    out->UnlockRect(0);
    return true;
}

bool MakeTarget(IDirect3DDevice9* dev, const D3DSURFACE_DESC& rt, D3DFORMAT format, IDirect3DTexture9*& out,
                const char* what)
{
    ExemptFromSupersampling(true);
    HRESULT hr = dev->CreateTexture(rt.Width, rt.Height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &out, nullptr);
    ExemptFromSupersampling(false);
    return SUCCEEDED(hr) || Fail(what, hr);
}

bool EnsureResources(IDirect3DDevice9* dev, const D3DSURFACE_DESC& rt, bool smaa)
{
    HRESULT hr;
    if (!g_vs && FAILED(hr = dev->CreateVertexShader(Code(g_fullscreen_vs), &g_vs)))
        return Fail("CreateVertexShader", hr);
    if (!g_fxaaPs && FAILED(hr = dev->CreatePixelShader(Code(g_fxaa_ps), &g_fxaaPs)))
        return Fail("CreatePixelShader (FXAA)", hr);
    if (!g_rcasPs && FAILED(hr = dev->CreatePixelShader(Code(g_rcas_ps), &g_rcasPs)))
        return Fail("CreatePixelShader (RCAS)", hr);
    if (!g_decl) {
        const D3DVERTEXELEMENT9 elements[] = {
            {0, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
            {0, 16, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
            D3DDECL_END()};
        if (FAILED(hr = dev->CreateVertexDeclaration(elements, &g_decl)))
            return Fail("CreateVertexDeclaration", hr);
    }
    if (!g_state && FAILED(hr = dev->CreateStateBlock(D3DSBT_ALL, &g_state)))
        return Fail("CreateStateBlock", hr);
    if (!g_copy || rt.Width != g_width || rt.Height != g_height || rt.Format != g_format) {
        ReleaseDeviceBound();
        if (FAILED(hr = dev->CreateStateBlock(D3DSBT_ALL, &g_state)))
            return Fail("CreateStateBlock", hr);
        if (!MakeTarget(dev, rt, rt.Format, g_copy, "CreateTexture (copy)"))
            return false;
        g_width = rt.Width;
        g_height = rt.Height;
        g_format = rt.Format;
        Log("AA: working at %ux%u (format %u)", g_width, g_height, (unsigned)g_format);
    }
    if (!smaa)
        return true;
    if (!g_smaaVs[0]) {
        const BYTE* vs[3] = {g_smaa_edge_vs, g_smaa_weight_vs, g_smaa_blend_vs};
        const BYTE* ps[3] = {g_smaa_edge_ps, g_smaa_weight_ps, g_smaa_blend_ps};
        for (int i = 0; i < 3; ++i) {
            if (FAILED(hr = dev->CreateVertexShader(Code(vs[i]), &g_smaaVs[i])))
                return Fail("CreateVertexShader (SMAA)", hr);
            if (FAILED(hr = dev->CreatePixelShader(Code(ps[i]), &g_smaaPs[i])))
                return Fail("CreatePixelShader (SMAA)", hr);
        }
    }
    if (!g_area && !MakeTable(dev, AREATEX_WIDTH, AREATEX_HEIGHT, D3DFMT_A8L8, areaTexBytes, AREATEX_PITCH, g_area,
                              "SMAA area texture"))
        return false;
    if (!g_search && !MakeTable(dev, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, D3DFMT_L8, searchTexBytes, SEARCHTEX_PITCH,
                                g_search, "SMAA search texture"))
        return false;
    if (!g_edges && !MakeTarget(dev, rt, D3DFMT_A8R8G8B8, g_edges, "CreateTexture (SMAA edges)"))
        return false;
    if (!g_blend && !MakeTarget(dev, rt, D3DFMT_A8R8G8B8, g_blend, "CreateTexture (SMAA weights)"))
        return false;
    return true;
}

// Read a render target back into system memory (diagnostics; stalls the GPU for one frame).
IDirect3DSurface9* ReadBack(IDirect3DDevice9* dev, IDirect3DSurface9* rt)
{
    IDirect3DSurface9* s = nullptr;
    if (FAILED(dev->CreateOffscreenPlainSurface(g_width, g_height, g_format, D3DPOOL_SYSTEMMEM, &s, nullptr)))
        return nullptr;
    if (FAILED(dev->GetRenderTargetData(rt, s)))
        SafeRelease(s);
    return s;
}

// 24-bit BMP from a locked 32-bit (A/X8R8G8B8) surface.
void SaveBmp(const std::wstring& path, const D3DLOCKED_RECT& lr)
{
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f)
        return;
    const uint32_t rowBytes = (g_width * 3 + 3) & ~3u, imageBytes = rowBytes * g_height;
    uint8_t header[54] = {'B', 'M'};
    auto put32 = [&](int at, uint32_t v) { memcpy(header + at, &v, 4); };
    put32(2, 54 + imageBytes);
    put32(10, 54);
    put32(14, 40);
    put32(18, g_width);
    put32(22, g_height);
    header[26] = 1;
    header[28] = 24;
    put32(34, imageBytes);
    fwrite(header, 1, 54, f);
    std::vector<uint8_t> row(rowBytes, 0);
    for (UINT y = g_height; y-- > 0;) {  // BMP rows go bottom-up
        const uint8_t* src = static_cast<const uint8_t*>(lr.pBits) + y * lr.Pitch;
        for (UINT x = 0; x < g_width; ++x)
            memcpy(&row[3 * x], src + 4 * x, 3);  // B, G, R
        fwrite(row.data(), 1, rowBytes, f);
    }
    fclose(f);
}

// Compare the frame before and after the pass; optionally save both as BMPs next to ribosome.dll.
void Inspect(IDirect3DDevice9* dev, IDirect3DSurface9* before, IDirect3DSurface9* after, bool save)
{
    IDirect3DSurface9* a = ReadBack(dev, before);
    IDirect3DSurface9* b = ReadBack(dev, after);
    D3DLOCKED_RECT la, lb;
    if (!a || !b || FAILED(a->LockRect(&la, nullptr, D3DLOCK_READONLY))) {
        Log("AA inspect: could not read the frame back");
        SafeRelease(a);
        SafeRelease(b);
        return;
    }
    if (SUCCEEDED(b->LockRect(&lb, nullptr, D3DLOCK_READONLY))) {
        unsigned long long changed = 0, sum = 0, maxd = 0;
        for (UINT y = 0; y < g_height; ++y) {
            const uint8_t* ra = static_cast<const uint8_t*>(la.pBits) + y * la.Pitch;
            const uint8_t* rb = static_cast<const uint8_t*>(lb.pBits) + y * lb.Pitch;
            for (UINT x = 0; x < g_width; ++x) {
                unsigned d = 0;
                for (int c = 0; c < 3; ++c)
                    d += (unsigned)abs((int)ra[4 * x + c] - (int)rb[4 * x + c]);
                if (d) {
                    ++changed;
                    sum += d;
                    if (d > maxd)
                        maxd = d;
                }
            }
        }
        unsigned long long total = (unsigned long long)g_width * g_height;
        Log("AA inspect: %llu of %llu pixels changed (%.2f%%); mean change %.1f, max %llu (sum over RGB, 0-765)",
            changed, total, 100.0 * changed / total, changed ? (double)sum / changed : 0.0, maxd);
        if (save) {
            SaveBmp(HomeDir() + L"capture_before.bmp", la);
            SaveBmp(HomeDir() + L"capture_after.bmp", lb);
            Log("AA inspect: saved capture_before.bmp and capture_after.bmp (%ux%u)", g_width, g_height);
        }
        b->UnlockRect();
    }
    a->UnlockRect();
    SafeRelease(a);
    SafeRelease(b);
}

void Sampler(IDirect3DDevice9* dev, DWORD stage, IDirect3DBaseTexture9* tex, bool linear)
{
    dev->SetTexture(stage, tex);
    dev->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(stage, D3DSAMP_MINFILTER, linear ? D3DTEXF_LINEAR : D3DTEXF_POINT);
    dev->SetSamplerState(stage, D3DSAMP_MAGFILTER, linear ? D3DTEXF_LINEAR : D3DTEXF_POINT);
    dev->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    dev->SetSamplerState(stage, D3DSAMP_SRGBTEXTURE, FALSE);
}

void Triangle(IDirect3DDevice9* dev)
{
    struct Vertex {
        float x, y, z, w, u, v;
    };
    const Vertex tri[3] = {{-1, -1, 0, 1, 0, 1}, {-1, 3, 0, 1, 0, -1}, {3, -1, 0, 1, 2, 1}};
    dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, tri, sizeof(Vertex));
}

bool CopyFrame(IDirect3DDevice9* dev, IDirect3DSurface9* backbuffer)
{
    IDirect3DSurface9* copy = nullptr;
    if (FAILED(g_copy->GetSurfaceLevel(0, &copy)))
        return false;
    HRESULT hr = dev->StretchRect(backbuffer, nullptr, copy, nullptr, D3DTEXF_NONE);
    copy->Release();
    return SUCCEEDED(hr);
}

bool Target(IDirect3DDevice9* dev, IDirect3DTexture9* tex, bool clear)
{
    IDirect3DSurface9* s = nullptr;
    if (FAILED(tex->GetSurfaceLevel(0, &s)))
        return false;
    HRESULT hr = dev->SetRenderTarget(0, s);
    s->Release();
    if (SUCCEEDED(hr) && clear)
        dev->Clear(0, nullptr, D3DCLEAR_TARGET, 0, 1.0f, 0);
    return SUCCEEDED(hr);
}

// One pass that reads the frame (copied) and writes it back: FXAA or RCAS, through the full-screen vertex shader.
void SinglePass(IDirect3DDevice9* dev, IDirect3DSurface9* backbuffer, IDirect3DPixelShader9* ps, const float* params,
                bool linear)
{
    if (!CopyFrame(dev, backbuffer))
        return;
    const float w = (float)g_width, h = (float)g_height;
    const float halfPixel[4] = {-1.0f / w, 1.0f / h, 0, 0};
    dev->SetVertexShader(g_vs);
    dev->SetPixelShader(ps);
    dev->SetVertexShaderConstantF(0, halfPixel, 1);
    dev->SetPixelShaderConstantF(0, params, 1);
    Sampler(dev, 0, g_copy, linear);
    Triangle(dev);
}

void Smaa(IDirect3DDevice9* dev, IDirect3DSurface9* backbuffer)
{
    if (!CopyFrame(dev, backbuffer))
        return;
    const float w = (float)g_width, h = (float)g_height;
    const float metrics[4] = {1.0f / w, 1.0f / h, w, h};
    dev->SetVertexShaderConstantF(0, metrics, 1);
    dev->SetPixelShaderConstantF(0, metrics, 1);
    Sampler(dev, 0, g_copy, true);
    Sampler(dev, 2, g_area, true);
    Sampler(dev, 3, g_search, false);
    // edges
    if (!Target(dev, g_edges, true))
        return;
    dev->SetVertexShader(g_smaaVs[0]);
    dev->SetPixelShader(g_smaaPs[0]);
    Triangle(dev);
    // blending weights
    if (!Target(dev, g_blend, true))
        return;
    Sampler(dev, 1, g_edges, true);
    dev->SetVertexShader(g_smaaVs[1]);
    dev->SetPixelShader(g_smaaPs[1]);
    Triangle(dev);
    // the blend, into the frame
    dev->SetRenderTarget(0, backbuffer);
    Sampler(dev, 1, nullptr, true);
    Sampler(dev, 4, g_blend, true);
    dev->SetVertexShader(g_smaaVs[2]);
    dev->SetPixelShader(g_smaaPs[2]);
    Triangle(dev);
}

void Draw(IDirect3DDevice9* dev, IDirect3DSurface9* backbuffer, int method, int sharpen)
{
    g_state->Capture();
    D3DVIEWPORT9 vp = {0, 0, g_width, g_height, 0.0f, 1.0f};
    dev->SetViewport(&vp);
    dev->SetVertexDeclaration(g_decl);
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

    const float w = (float)g_width, h = (float)g_height;
    if (method == kAAFxaa) {
        const float rcpFrame[4] = {1.0f / w, 1.0f / h, 0, 0};
        SinglePass(dev, backbuffer, g_fxaaPs, rcpFrame, true);
    } else if (method == kAASmaa) {
        Smaa(dev, backbuffer);
        dev->SetRenderTarget(0, backbuffer);
        for (DWORD stage = 1; stage <= 4; ++stage)
            dev->SetTexture(stage, nullptr);
    }
    if (sharpen > 0 && sharpen < kSharpenLevels) {
        const float params[4] = {1.0f / w, 1.0f / h, std::exp2(-kSharpenStops[sharpen]), 0};
        SinglePass(dev, backbuffer, g_rcasPs, params, false);
    }
    g_state->Apply();
}

// A small square at the top centre for two seconds after Ctrl+Shift+A: red off, yellow FXAA, green SMAA.
DWORD g_indicatorUntil = 0;
void DrawIndicator(IDirect3DDevice9* dev, UINT width)
{
    if ((LONG)(g_indicatorUntil - GetTickCount()) <= 0)
        return;
    static const D3DCOLOR colors[kAACount] = {D3DCOLOR_XRGB(230, 0, 0), D3DCOLOR_XRGB(240, 200, 0),
                                              D3DCOLOR_XRGB(0, 220, 0)};
    D3DVIEWPORT9 saved;
    DWORD scissor = FALSE;
    dev->GetViewport(&saved);
    dev->GetRenderState(D3DRS_SCISSORTESTENABLE, &scissor);
    IDirect3DSurface9* rt = nullptr;
    D3DSURFACE_DESC d;
    if (SUCCEEDED(dev->GetRenderTarget(0, &rt)) && SUCCEEDED(rt->GetDesc(&d))) {
        D3DVIEWPORT9 full = {0, 0, d.Width, d.Height, 0.0f, 1.0f};
        dev->SetViewport(&full);
        dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        D3DRECT r = {(LONG)width / 2 - 10, 8, (LONG)width / 2 + 10, 28};
        dev->Clear(1, &r, D3DCLEAR_TARGET, colors[g_method], 1.0f, 0);
        dev->SetRenderState(D3DRS_SCISSORTESTENABLE, scissor);
        dev->SetViewport(&saved);
    }
    SafeRelease(rt);
}

// Ctrl+Shift+<key>, edge-triggered, only while the game's window has focus
bool Pressed(int key, bool& wasDown) { return HotkeyPressed(key, wasDown); }

volatile bool g_capture = false;  // ribosome\capture.request: save the next frame before and after the passes

const char* const kMethodNames[kAACount] = {"off", "FXAA", "SMAA"};

void PollInputs()
{
    static bool aDown = false, dDown = false;
    static unsigned frames = 0;
    if (Pressed('A', aDown)) {
        SetAntiAliasing((g_method + 1) % kAACount);
        g_indicatorUntil = GetTickCount() + 2000;
    }
    if (Pressed('D', dDown)) {
        g_measure = true;
        Log("AA measure requested (Ctrl+Shift+D)");
    }
    if (++frames % 30 == 0) {  // about once a second
        std::wstring req = HomeDir() + L"capture.request";
        if (GetFileAttributesW(req.c_str()) != INVALID_FILE_ATTRIBUTES) {
            DeleteFileW(req.c_str());
            g_capture = true;
            Log("AA capture requested (capture.request)");
        }
    }
}

void Frame()
{
    PollInputs();
    if (g_broken)
        return;
    IDirect3DDevice9* dev = *reinterpret_cast<IDirect3DDevice9**>(Live(kD3D9Device));
    if (!dev)
        return;
    EnterCriticalSection(&g_lock);
    if (dev != g_device) {
        ReleaseAll();
        g_device = dev;
        WrapReset(dev);
    }
    const int method = g_method, sharpen = g_sharpen;
    const bool inspect = g_measure || g_capture, work = method != kAAOff || sharpen > 0;
    if (!g_broken && dev->TestCooperativeLevel() == D3D_OK) {
        IDirect3DSurface9 *rt = nullptr, *bb = nullptr;
        dev->GetRenderTarget(0, &rt);
        dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb);
        D3DSURFACE_DESC desc;
        // only when the 3D scene is in the (non-multisampled) backbuffer, as it is in normal play
        if (rt && rt == bb && SUCCEEDED(rt->GetDesc(&desc)) && desc.MultiSampleType == D3DMULTISAMPLE_NONE) {
            if ((work || inspect) && EnsureResources(dev, desc, method == kAASmaa)) {
                IDirect3DTexture9* before = nullptr;  // for an inspection: the frame before any pass
                if (inspect && SUCCEEDED(dev->CreateTexture(g_width, g_height, 1, D3DUSAGE_RENDERTARGET, g_format,
                                                            D3DPOOL_DEFAULT, &before, nullptr))) {
                    IDirect3DSurface9* s = nullptr;
                    if (SUCCEEDED(before->GetSurfaceLevel(0, &s))) {
                        dev->StretchRect(rt, nullptr, s, nullptr, D3DTEXF_NONE);
                        s->Release();
                    }
                }
                if (work)
                    Draw(dev, rt, method, sharpen);
                if (inspect) {
                    IDirect3DSurface9* s = nullptr;
                    if (before && SUCCEEDED(before->GetSurfaceLevel(0, &s))) {
                        Log("AA inspect: %s, sharpening %d", kMethodNames[method], sharpen);
                        Inspect(dev, s, rt, g_capture);
                        s->Release();
                    }
                    SafeRelease(before);
                    g_measure = false;
                    g_capture = false;
                }
            }
            DrawIndicator(dev, desc.Width);
        }
        SafeRelease(rt);
        SafeRelease(bb);
    } else if (!g_broken) {
        ReleaseDeviceBound();  // lost: release now so the game's Reset can succeed
    }
    LeaveCriticalSection(&g_lock);
}

// ---- the layer object Spore's renderer calls ----
// Calls between thiscall game code and ours go through __fastcall with an unused edx argument: ecx is
// `this`, the remaining arguments are on the stack and the callee pops them, on MSVC and MinGW alike.
struct Layer {
    const void* const* vtbl;
    volatile LONG refs;
};

int __fastcall LayerAddRef(Layer* self, void*) { return InterlockedIncrement(&self->refs); }
int __fastcall LayerRelease(Layer* self, void*) { return InterlockedDecrement(&self->refs); }  // static object
int __fastcall LayerDestroy(Layer*, void*) { return 0; }
void __fastcall LayerDraw(Layer*, void*, uint32_t, uint32_t, void*, void*) { Frame(); }

const void* const kLayerVtbl[] = {reinterpret_cast<const void*>(&LayerAddRef), reinterpret_cast<const void*>(&LayerRelease),
                                  reinterpret_cast<const void*>(&LayerDestroy), reinterpret_cast<const void*>(&LayerDraw)};
Layer g_layer = {kLayerVtbl, 1};

DWORD WINAPI Register(void*)
{
    for (int tries = 0; tries < 600; ++tries) {
        uint32_t renderer = Renderer();
        if (renderer) {
            uint32_t vtbl = 0, fn = 0;
            if (!ReadMem(renderer, &vtbl, 4) || !ReadMem(vtbl + kSetLayerOffset, &fn, 4)) {
                Log("AA: renderer %08x has no readable vtable; not registered", renderer);
                return 1;
            }
            using SetLayerFn = void(__fastcall*)(void* self, void*, void* layer, uint32_t number, uint32_t flags);
            reinterpret_cast<SetLayerFn>(fn)(reinterpret_cast<void*>(renderer), nullptr, &g_layer, kLayerNumber, 0);
            Log("AA: layer %u registered; Ctrl+Shift+A cycles off / FXAA / SMAA, Ctrl+Shift+D measures", kLayerNumber);
            return 0;
        }
        Sleep(500);
    }
    Log("AA: no renderer after 5 minutes; not registered");
    return 1;
}

}  // namespace

void SetAntiAliasing(int method)
{
    if (method < 0 || method >= kAACount)
        return;
    g_method = method;
    wchar_t v[4] = {wchar_t(L'0' + method), 0};
    WritePrivateProfileStringW(L"graphics", L"antialiasing", v, (HomeDir() + L"ribosome.ini").c_str());
    Log("AA: anti-aliasing %s", kMethodNames[method]);
}

void SetSharpening(int level)
{
    if (level < 0 || level >= kSharpenLevels)
        return;
    g_sharpen = level;
    wchar_t v[4] = {wchar_t(L'0' + level), 0};
    WritePrivateProfileStringW(L"graphics", L"sharpening", v, (HomeDir() + L"ribosome.ini").c_str());
    Log("AA: sharpening %d of %d", level, kSharpenLevels - 1);
}

int CurrentAntiAliasing() { return g_method; }
int CurrentSharpening() { return g_sharpen; }

void StartAntiAliasing(const GameBuild& build)
{
    if (strcmp(build.id, "spore-2024") != 0 && strcmp(build.id, "ga-2024") != 0) {
        Log("AA: unknown game build, not started");
        return;
    }
    InitializeCriticalSection(&g_lock);
    int method = Setting(L"antialiasing", Setting(L"fxaa", 0) ? kAAFxaa : kAAOff);  // fxaa=1: the old setting
    int sharpen = Setting(L"sharpening", 0);
    g_method = method >= 0 && method < kAACount ? method : kAAOff;
    g_sharpen = sharpen >= 0 && sharpen < kSharpenLevels ? sharpen : 0;
    Log("AA: anti-aliasing %s, sharpening %d of %d (ribosome.ini)", kMethodNames[g_method], g_sharpen, kSharpenLevels - 1);
    HANDLE t = CreateThread(nullptr, 0, Register, nullptr, 0, nullptr);
    if (t)
        CloseHandle(t);
}

}  // namespace ribosome

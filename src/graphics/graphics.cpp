// graphics.dll: supersampling (supersample.cpp), anti-aliasing and sharpening on Spore's 3D scene, a native plugin
// that ships with Ribosome (in ribosome\plugins\, on by default; delete the file to turn it all off). This file is
// the anti-aliasing and sharpening, and the plugin's start. They draw as render layer 29, after the 3D
// scene and before the UI (layer 30). Each pass copies the backbuffer into a texture and draws it back through a
// shader:
//   FXAA: one pass (shaders/fxaa_ps.hlsl)
//   SMAA: three (shaders/smaa.hlsl, from third_party/smaa): edges into one texture, blending weights into
//         another (with SMAA's precomputed area and search textures), then the blend into the backbuffer
//   Sharpening (RCAS, shaders/rcas_ps.hlsl): one pass after either, at one of three strengths
// Settings: ribosome.ini [graphics] antialiasing (0 off, 1 FXAA, 2 SMAA) and sharpening (0 off, 1-3), also two
// drop-downs on the options screen's Image quality tab, and <home>\capture.request saves the frame before and
// after the passes as BMPs. Debug hotkeys, only with [graphics] hotkeys=1 (off by default: for development, not
// for players): Ctrl+Shift+A cycles the method, Ctrl+Shift+D measures what the passes change, and Ctrl+Shift+X
// shows the picture without supersampling and the passes, and with them again.
//
// Everything it needs from the game comes through the plugin interface (include/ribosome_plugin.h, version 2):
// the render layer, the device reset, the settings, the keys, the choices and the supersampling exemption.
// RenderWare caches Direct3D state, so every state the passes change is restored with a state block (and the
// render target, which state blocks don't hold, by hand). Direct3D 9 refuses Device::Reset while default-pool
// resources or state blocks exist: the reset callback releases them first.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "graphics.h"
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

namespace graphics {

const RibosomeApi* api;

void Log(const char* fmt, ...)
{
    char line[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof line, fmt, args);
    va_end(args);
    api->log(api->plugin, line);
}

std::wstring Wide(const char* s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1)
        MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    return w;
}

namespace {

// Spore's UI is render layer 30 (registered by cSPUILayerManager::Init; the developers' enum calls 30
// "Swatches" and 29 "UI", but 29 is never registered). 29 runs after the 3D scene (0-26) and before the UI.
constexpr uint32_t kLayerNumber = 29;
enum AntiAliasing { kAAOff = 0, kAAFxaa = 1, kAASmaa = 2, kAACount = 3 };
constexpr int kSharpenLevels = 4;  // off, low, medium, high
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

std::wstring HomeDir() { return Wide(api->home); }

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

// Around IDirect3DDevice9::Reset: the default-pool resources and the state block go first.
void OnReset(void*, void*, int before)
{
    if (!before)
        return;
    EnterCriticalSection(&g_lock);
    ReleaseDeviceBound();
    LeaveCriticalSection(&g_lock);
}

bool Fail(const char* what, HRESULT hr)
{
    Log("%s failed (%#lx); anti-aliasing and sharpening stay off", what, hr);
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
    api->exempt_from_supersampling(1);
    HRESULT hr = dev->CreateTexture(rt.Width, rt.Height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &out, nullptr);
    api->exempt_from_supersampling(0);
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
        Log("working at %ux%u (format %u)", g_width, g_height, (unsigned)g_format);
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
        Log("inspect: could not read the frame back");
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
        Log("inspect: %llu of %llu pixels changed (%.2f%%); mean change %.1f, max %llu (sum over RGB, 0-765)",
            changed, total, 100.0 * changed / total, changed ? (double)sum / changed : 0.0, maxd);
        if (save) {
            SaveBmp(HomeDir() + L"capture_before.bmp", la);
            SaveBmp(HomeDir() + L"capture_after.bmp", lb);
            Log("inspect: saved capture_before.bmp and capture_after.bmp (%ux%u)", g_width, g_height);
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

volatile bool g_plainAsked = false, g_plain = false;  // the plain view (Ctrl+Shift+X): asked for; this frame's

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

volatile bool g_capture = false;  // ribosome\capture.request: save the next frame before and after the passes

const char* const kMethodNames[kAACount] = {"off", "FXAA", "SMAA"};

void SetAntiAliasing(int method)
{
    if (method < 0 || method >= kAACount)
        return;
    g_method = method;
    api->set_setting(api->plugin, "antialiasing", method);
    Log("anti-aliasing %s", kMethodNames[method]);
}

void SetSharpening(int level)
{
    if (level < 0 || level >= kSharpenLevels)
        return;
    g_sharpen = level;
    api->set_setting(api->plugin, "sharpening", level);
    Log("sharpening %d of %d", level, kSharpenLevels - 1);
}

void CycleKey(void*)
{
    SetAntiAliasing((g_method + 1) % kAACount);
    g_indicatorUntil = GetTickCount() + 2000;
}

void PlainKey(void*)
{
    g_plainAsked = !g_plainAsked;
    Log("plain view %s", g_plainAsked ? "on: 1x, no anti-aliasing or sharpening" : "off");
}

void MeasureKey(void*)
{
    g_measure = true;
    Log("measure requested (Ctrl+Shift+D)");
}

void PollCapture()
{
    static unsigned frames = 0;
    if (++frames % 30 == 0) {  // about once a second
        std::wstring req = HomeDir() + L"capture.request";
        if (GetFileAttributesW(req.c_str()) != INVALID_FILE_ATTRIBUTES) {
            DeleteFileW(req.c_str());
            g_capture = true;
            Log("capture requested (capture.request)");
        }
    }
}

// Render layer 29.
void Frame(void*, void* device)
{
    PollCapture();
    if (g_broken)
        return;
    IDirect3DDevice9* dev = static_cast<IDirect3DDevice9*>(device);
    EnterCriticalSection(&g_lock);
    if (dev != g_device) {
        ReleaseAll();
        g_device = dev;
    }
    const int method = g_plain ? (int)kAAOff : g_method, sharpen = g_plain ? 0 : g_sharpen;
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
                        Log("inspect: %s, sharpening %d", kMethodNames[method], sharpen);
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
    g_plain = g_plainAsked;  // from the next frame: this one's scene is drawn
    LeaveCriticalSection(&g_lock);
}

// ---- the Image quality tab's words, in the game's language (api->locale) ----
struct Words {
    const char* locale;
    const char* aa;       // "Anti-aliasing"
    const char* sharpen;  // "Sharpening"
    const char* off;      // "Off", as a choice
};
const Words kWords[] = {
    {"en-us", "Anti-aliasing", "Sharpening", "Off"},
    {"es-es", "Suavizado de bordes", "Nitidez", "Desactivado"},
    {"fr-fr", "Anticr\xc3\xa9nelage", "Nettet\xc3\xa9", "D\xc3\xa9sactiv\xc3\xa9"},
    {"de-de", "Kantengl\xc3\xa4ttung", "Sch\xc3\xa4rfe", "Aus"},
    {"it-it", "Anti-aliasing", "Nitidezza", "Disattivato"},
    {"nl-nl", "Anti-aliasing", "Verscherping", "Uit"},
    {"pt-pt", "Suaviza\xc3\xa7\xc3\xa3o de arestas", "Nitidez", "Desativado"},
    {"pl-pl", "Wyg\xc5\x82" "adzanie kraw\xc4\x99" "dzi", "Wyostrzanie", "Wy\xc5\x82."},
    {"ru-ru", "\xd0\xa1\xd0\xb3\xd0\xbb\xd0\xb0\xd0\xb6\xd0\xb8\xd0\xb2\xd0\xb0\xd0\xbd\xd0\xb8\xd0\xb5", "\xd0\xa0\xd0\xb5\xd0\xb7\xd0\xba\xd0\xbe\xd1\x81\xd1\x82\xd1\x8c", "\xd0\x92\xd1\x8b\xd0\xba\xd0\xbb."},
    {"cs-cz", "Vyhlazov\xc3\xa1n\xc3\xad hran", "Doost\xc5\x99" "en\xc3\xad", "Vypnuto"},
    {"hu-hu", "\xc3\x89lsim\xc3\xadt\xc3\xa1s", "\xc3\x89les\xc3\xadt\xc3\xa9s", "Ki"},
    {"da-dk", "Kantudj\xc3\xa6vning", "Skarphed", "Fra"},
    {"fi-fi", "Reunanpehmennys", "Ter\xc3\xa4v\xc3\xb6inti", "Pois"},
    {"no-no", "Kantutjevning", "Skarphet", "Av"},
    {"nb-no", "Kantutjevning", "Skarphet", "Av"},
    {"sv-se", "Kantutj\xc3\xa4mning", "Sk\xc3\xa4rpa", "Av"},
    {"el-gr", "\xce\x95\xce\xbe\xce\xbf\xce\xbc\xce\xac\xce\xbb\xcf\x85\xce\xbd\xcf\x83\xce\xb7 \xce\xb1\xce\xba\xce\xbc\xcf\x8e\xce\xbd", "\xce\x9f\xce\xbe\xcf\x8d\xcf\x84\xce\xb7\xcf\x84\xce\xb1", "\xce\x91\xce\xbd\xce\xb5\xce\xbd\xce\xb5\xcf\x81\xce\xb3\xcf\x8c"},
    {"ja-jp", "\xe3\x82\xa2\xe3\x83\xb3\xe3\x83\x81\xe3\x82\xa8\xe3\x82\xa4\xe3\x83\xaa\xe3\x82\xa2\xe3\x82\xb9", "\xe3\x82\xb7\xe3\x83\xa3\xe3\x83\xbc\xe3\x83\x97\xe3\x83\x8d\xe3\x82\xb9", "\xe3\x82\xaa\xe3\x83\x95"},
    {"ko-kr", "\xec\x95\x88\xed\x8b\xb0 \xec\x95\xa8\xeb\xa6\xac\xec\x96\xb4\xec\x8b\xb1", "\xec\x84\xa0\xeb\xaa\x85\xeb\x8f\x84", "\xeb\x81\x94"},
    {"zh-tw", "\xe5\x8f\x8d\xe9\x8b\xb8\xe9\xbd\x92", "\xe9\x8a\xb3\xe5\x88\xa9\xe5\x8c\x96", "\xe9\x97\x9c\xe9\x96\x89"},
    {"zh-cn", "\xe6\x8a\x97\xe9\x94\xaf\xe9\xbd\xbf", "\xe9\x94\x90\xe5\x8c\x96", "\xe5\x85\xb3\xe9\x97\xad"},
    {"th-th", "\xe0\xb8\x81\xe0\xb8\xb2\xe0\xb8\xa3\xe0\xb8\xa5\xe0\xb8\x94\xe0\xb8\xa3\xe0\xb8\xad\xe0\xb8\xa2\xe0\xb8\xab\xe0\xb8\xa2\xe0\xb8\xb1\xe0\xb8\x81", "\xe0\xb8\x84\xe0\xb8\xa7\xe0\xb8\xb2\xe0\xb8\xa1\xe0\xb8\x84\xe0\xb8\xa1\xe0\xb8\x8a\xe0\xb8\xb1\xe0\xb8\x94", "\xe0\xb8\x9b\xe0\xb8\xb4\xe0\xb8\x94"},
};

const Words& WordsFor(const char* locale)
{
    const size_t n = sizeof kWords / sizeof *kWords;
    for (const Words& w : kWords)  // the exact language and region
        if (strcmp(locale, w.locale) == 0)
            return w;
    for (const Words& w : kWords)  // the language (zh is told apart above: zh-tw / zh-cn)
        if (strlen(locale) >= 2 && strncmp(locale, w.locale, 2) == 0 && strncmp(w.locale, "zh", 2) != 0)
            return w;
    if (!strncmp(locale, "zh-hk", 5) || !strncmp(locale, "zh-mo", 5) || !strncmp(locale, "zh-hant", 7))
        return kWords[n - 3];  // zh-tw
    if (!strncmp(locale, "zh", 2))
        return kWords[n - 2];  // zh-cn
    return kWords[0];
}

void MethodChosen(void*, int value) { SetAntiAliasing(value); }
void SharpeningChosen(void*, int value) { SetSharpening(value); }

}  // namespace

bool PlainView() { return g_plain; }

}  // namespace graphics

using namespace graphics;

extern "C" __declspec(dllexport) int ribosome_plugin_init(const RibosomeApi* a)
{
    api = a;
    if (!RIBOSOME_API_HAS(a, backbuffer_size)) {
        a->log(a->plugin, "needs Ribosome's plugin interface version 2 or later; not started");
        return 1;
    }
    InitializeCriticalSection(&g_lock);
    // fxaa=1: the setting before SMAA
    int method = a->setting(a->plugin, "antialiasing", a->setting(a->plugin, "fxaa", 0) ? kAAFxaa : kAAOff);
    int sharpen = a->setting(a->plugin, "sharpening", 0);
    g_method = method >= 0 && method < kAACount ? method : kAAOff;
    g_sharpen = sharpen >= 0 && sharpen < kSharpenLevels ? sharpen : 0;
    if (a->add_render_layer(a->plugin, kLayerNumber, Frame, nullptr) != 0 || a->on_reset(a->plugin, OnReset, nullptr) != 0)
        return 1;
    if (a->setting(a->plugin, "hotkeys", 0) == 1) {  // debug keys: off for players
        a->add_hotkey(a->plugin, "Ctrl+Shift+A", "cycles anti-aliasing: off, FXAA, SMAA", CycleKey, nullptr);
        a->add_hotkey(a->plugin, "Ctrl+Shift+D", "measures what anti-aliasing changes", MeasureKey, nullptr);
        a->add_hotkey(a->plugin, "Ctrl+Shift+X", "shows the picture without supersampling, anti-aliasing and sharpening, or with them again", PlainKey, nullptr);
    }
    const Words& w = WordsFor(a->locale);
    const char* methods[] = {w.off, "FXAA", "SMAA"};
    const char* levels[] = {w.off, "#low", "#medium", "#high"};
    RibosomeChoice aa = {sizeof(RibosomeChoice), "antialiasing", w.aa, methods, kAACount, 0, kAAOff, MethodChosen, nullptr, nullptr};
    RibosomeChoice sh = {sizeof(RibosomeChoice), "sharpening", w.sharpen, levels, kSharpenLevels, 0, 0, SharpeningChosen, nullptr, nullptr};
    if (!StartSupersampling())  // first: its Render scale row goes above these
        return 1;
    a->add_choice(a->plugin, &aa);
    a->add_choice(a->plugin, &sh);
    StartBakeSize();
    graphics_start_borderless(a);
    Log("anti-aliasing %s, sharpening %d of %d (ribosome.ini); layer %u", kMethodNames[g_method], g_sharpen,
        kSharpenLevels - 1, kLayerNumber);
    return 0;
}

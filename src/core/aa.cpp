// FXAA on Spore's 3D scene: a render layer numbered after all of Spore's (so it runs after the scene and
// before the UI) that copies the backbuffer and draws it back through the FXAA shader.
//
// Facts from the decompilation (both 2024 executables):
//   cRenderer vtable +0x4c: SetLayer(cILayer*, layerNumber, flags); thiscall, takes the renderer's lock
//   cILayer vtable as cRenderer::Render calls it: AddRef +0x0, Release +0x4, (destructor) +0x8, DrawLayer +0xc
//   rw::graphics::ActiveState::m_d3d9Device at 0x016f89d0: the IDirect3DDevice9*
// RenderWare caches Direct3D state, so every state the pass changes is restored with a state block.
// Direct3D 9 refuses Device::Reset while default-pool resources or state blocks exist, so the device's Reset
// (vtable slot 16) is wrapped to release them first.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>

#include <cstdint>
#include <cstring>

#include "core.h"
#include "shaders/fullscreen_vs.h"
#include "shaders/fxaa_ps.h"

namespace ribosome {

namespace {

constexpr uintptr_t kD3D9Device = 0x016f89d0;
constexpr uint32_t kSetLayerOffset = 0x4c;
constexpr uint32_t kLayerNumber = 40;
constexpr int kResetSlot = 16;

CRITICAL_SECTION g_lock;
volatile bool g_enabled = true;
bool g_broken = false;  // a resource could not be created: stay out of the way from then on

IDirect3DDevice9* g_device = nullptr;  // the device the resources below belong to
IDirect3DTexture9* g_copy = nullptr;   // default pool: released before Reset
IDirect3DStateBlock9* g_state = nullptr;
UINT g_width = 0, g_height = 0;
D3DFORMAT g_format = D3DFMT_UNKNOWN;
IDirect3DVertexShader9* g_vs = nullptr;
IDirect3DPixelShader9* g_ps = nullptr;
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
    SafeRelease(g_state);
    g_width = g_height = 0;
}

void ReleaseAll()
{
    ReleaseDeviceBound();
    SafeRelease(g_vs);
    SafeRelease(g_ps);
    SafeRelease(g_decl);
}

HRESULT STDMETHODCALLTYPE HookedReset(IDirect3DDevice9* dev, D3DPRESENT_PARAMETERS* pp)
{
    EnterCriticalSection(&g_lock);
    ReleaseDeviceBound();
    LeaveCriticalSection(&g_lock);
    HRESULT hr = g_realReset(dev, pp);
    Log("FXAA: device Reset to %ux%u, result %#lx", pp ? pp->BackBufferWidth : 0, pp ? pp->BackBufferHeight : 0, hr);
    return hr;
}

void WrapReset(IDirect3DDevice9* dev)
{
    void** vtbl = *reinterpret_cast<void***>(dev);
    if (vtbl[kResetSlot] == reinterpret_cast<void*>(&HookedReset))
        return;
    DWORD old;
    if (!VirtualProtect(&vtbl[kResetSlot], sizeof(void*), PAGE_READWRITE, &old)) {
        Log("FXAA: cannot wrap Device::Reset (VirtualProtect failed), staying off");
        g_broken = true;
        return;
    }
    g_realReset = reinterpret_cast<ResetFn>(vtbl[kResetSlot]);
    vtbl[kResetSlot] = reinterpret_cast<void*>(&HookedReset);
    VirtualProtect(&vtbl[kResetSlot], sizeof(void*), old, &old);
}

bool Fail(const char* what, HRESULT hr)
{
    Log("FXAA: %s failed (%#lx); FXAA stays off", what, hr);
    g_broken = true;
    return false;
}

bool EnsureResources(IDirect3DDevice9* dev, const D3DSURFACE_DESC& rt)
{
    HRESULT hr;
    if (!g_vs && FAILED(hr = dev->CreateVertexShader(reinterpret_cast<const DWORD*>(g_fullscreen_vs), &g_vs)))
        return Fail("CreateVertexShader", hr);
    if (!g_ps && FAILED(hr = dev->CreatePixelShader(reinterpret_cast<const DWORD*>(g_fxaa_ps), &g_ps)))
        return Fail("CreatePixelShader", hr);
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
        SafeRelease(g_copy);
        if (FAILED(hr = dev->CreateTexture(rt.Width, rt.Height, 1, D3DUSAGE_RENDERTARGET, rt.Format, D3DPOOL_DEFAULT,
                                           &g_copy, nullptr)))
            return Fail("CreateTexture", hr);
        g_width = rt.Width;
        g_height = rt.Height;
        g_format = rt.Format;
        Log("FXAA: working at %ux%u (format %u)", g_width, g_height, (unsigned)g_format);
    }
    return true;
}

void Draw(IDirect3DDevice9* dev, IDirect3DSurface9* backbuffer)
{
    IDirect3DSurface9* copy = nullptr;
    if (FAILED(g_copy->GetSurfaceLevel(0, &copy)))
        return;
    HRESULT hr = dev->StretchRect(backbuffer, nullptr, copy, nullptr, D3DTEXF_NONE);
    copy->Release();
    if (FAILED(hr))
        return;

    g_state->Capture();
    const float w = (float)g_width, h = (float)g_height;
    const float halfPixel[4] = {-1.0f / w, 1.0f / h, 0, 0};
    const float rcpFrame[4] = {1.0f / w, 1.0f / h, 0, 0};
    D3DVIEWPORT9 vp = {0, 0, g_width, g_height, 0.0f, 1.0f};
    dev->SetViewport(&vp);
    dev->SetVertexShader(g_vs);
    dev->SetPixelShader(g_ps);
    dev->SetVertexDeclaration(g_decl);
    dev->SetVertexShaderConstantF(0, halfPixel, 1);
    dev->SetPixelShaderConstantF(0, rcpFrame, 1);
    dev->SetTexture(0, g_copy);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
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
    dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, tri, sizeof(Vertex));
    g_state->Apply();
}

void PollHotkey()
{
    static bool wasDown = false;
    bool down = (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000) &&
                (GetAsyncKeyState('A') & 0x8000);
    if (down && !wasDown) {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        if (pid == GetCurrentProcessId()) {
            g_enabled = !g_enabled;
            Log("FXAA %s (Ctrl+Shift+A)", g_enabled ? "on" : "off");
        }
    }
    wasDown = down;
}

void Frame()
{
    PollHotkey();
    if (!g_enabled || g_broken)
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
    if (!g_broken && dev->TestCooperativeLevel() == D3D_OK) {
        IDirect3DSurface9 *rt = nullptr, *bb = nullptr;
        dev->GetRenderTarget(0, &rt);
        dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb);
        D3DSURFACE_DESC desc;
        // only when the 3D scene is in the (non-multisampled) backbuffer, as it is in normal play
        if (rt && rt == bb && SUCCEEDED(rt->GetDesc(&desc)) && desc.MultiSampleType == D3DMULTISAMPLE_NONE &&
            EnsureResources(dev, desc))
            Draw(dev, rt);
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
                Log("FXAA: renderer %08x has no readable vtable; not registered", renderer);
                return 1;
            }
            using SetLayerFn = void(__fastcall*)(void* self, void*, void* layer, uint32_t number, uint32_t flags);
            reinterpret_cast<SetLayerFn>(fn)(reinterpret_cast<void*>(renderer), nullptr, &g_layer, kLayerNumber, 0);
            Log("FXAA: layer %u registered; Ctrl+Shift+A toggles it", kLayerNumber);
            return 0;
        }
        Sleep(500);
    }
    Log("FXAA: no renderer after 5 minutes; not registered");
    return 1;
}

}  // namespace

void StartAntiAliasing(const GameBuild& build)
{
    if (strcmp(build.id, "spore-2024") != 0 && strcmp(build.id, "ga-2024") != 0) {
        Log("FXAA: unknown game build, not started");
        return;
    }
    InitializeCriticalSection(&g_lock);
    HANDLE t = CreateThread(nullptr, 0, Register, nullptr, 0, nullptr);
    if (t)
        CloseHandle(t);
}

}  // namespace ribosome

// Diagnostic: log the renderer's layer table (SP::cRenderer's sorted list of cLayerInfo) whenever it
// changes. Only reads memory, never calls game code, so it is safe from Ribosome's own thread.
// Facts from the Spore decompilation:
//   SP::Renderer() returns the global at 0x015fd8c0 (both 2024 executables)
//   cRenderer + 0x8c: eastl::vector<cLayerInfo> {begin, end, capacity}
//   cLayerInfo (0x14 bytes): cILayer* layer, uint layerNumber, uint layerFlags, uint infoFlags, float timeMS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "core.h"

namespace ribosome {

namespace {

constexpr uintptr_t kImageBase = 0x400000;
constexpr uintptr_t kRendererGlobal = 0x015fd8c0;
constexpr uint32_t kLayerVector = 0x8c;

struct LayerInfo {
    uint32_t layer, number, layerFlags, infoFlags;
    float timeMS;
};

const char* const kLayerNames[] = {
    "ClearBuffer", "ShadowMapWorld", "ShadowMapUpdate", "Shadows", "CellBackground", "Background",
    "SolarBackground", "Planets", "TerrainRTT", "Terrain", "PlanetRibbons1", "TerrainModels", "BlobShadows",
    "PreMain", "Main", "PostMain", "CreatureAnim", "EffectsMask", "Effects", "ShadowEffects", "Clouds",
    "PostEffects", "FrameBufferEffects", "EmpireLines", "CellGameForeground", "PlanetRibbons2", "Overdraw",
    "Movie", "SporepediaShadows", "UI", "Swatches", "ForegroundEffects", "DebugDraw", "Profiler",
    "ShowTextures", "MovieRecord"};

bool Read(uintptr_t addr, void* out, size_t n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(addr), out, n, &got) && got == n;
}

// Rebase a link-time address (image base 0x400000) onto where the executable really loaded.
uintptr_t Live(uintptr_t va)
{
    return va - kImageBase + reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
}

std::string Snapshot(uintptr_t& rendererOut)
{
    uint32_t renderer = 0;
    if (!Read(Live(kRendererGlobal), &renderer, 4) || !renderer)
        return {};
    rendererOut = renderer;
    uint32_t vec[3];
    if (!Read(renderer + kLayerVector, vec, sizeof vec))
        return "unreadable layer vector";
    uint32_t bytes = vec[1] - vec[0];
    if (vec[1] < vec[0] || bytes % sizeof(LayerInfo) || bytes > 64 * sizeof(LayerInfo))
        return "layer vector does not look like one: begin " + std::to_string(vec[0]) + " end " + std::to_string(vec[1]);
    std::vector<LayerInfo> infos(bytes / sizeof(LayerInfo));
    if (!infos.empty() && !Read(vec[0], infos.data(), bytes))
        return "unreadable layer entries";
    uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    std::string s;
    char line[160];
    for (const LayerInfo& li : infos) {
        uint32_t vtbl = 0;
        Read(li.layer, &vtbl, 4);
        const char* name = li.number < sizeof kLayerNames / sizeof *kLayerNames ? kLayerNames[li.number] : "?";
        // vtable printed as a link-time address, so it can be looked up in the decompilation's tables
        snprintf(line, sizeof line, "\n    %2u %-20s layerFlags %#x infoFlags %#x layer %08x vtable %08x",
                 li.number, name, li.layerFlags, li.infoFlags, li.layer,
                 vtbl ? (unsigned)(vtbl - base + kImageBase) : 0u);
        s += line;
    }
    return s.empty() ? "(empty)" : s;
}

DWORD WINAPI Watch(void*)
{
    std::string last;
    for (int seconds = 0; seconds < 1800; ++seconds) {
        uintptr_t renderer = 0;
        std::string now = Snapshot(renderer);
        if (!now.empty() && now != last) {
            Log("layer table at %ds (renderer %08x):%s", seconds, (unsigned)renderer, now.c_str());
            last = now;
        }
        Sleep(1000);
    }
    Log("layer watch stopped after 30 minutes");
    return 0;
}


// ---- probe: Ribosome's own layer, number 40, after every Spore layer and before the UI ----
// cRenderer's vtable: SetLayer(cILayer*, layerNumber, flags) at +0x4c (thiscall, callee pops).
// cILayer's vtable as Render() uses it: AddRef +0x0, Release +0x4, (destructor) +0x8, DrawLayer +0xc.
// Calls into thiscall code go through __fastcall with a dummy edx argument: ecx = this, the stack
// arguments follow and the callee pops them, which is the same contract on MSVC and MinGW.
constexpr uint32_t kSetLayerOffset = 0x4c;
constexpr uint32_t kProbeLayerNumber = 40;

struct ProbeLayer;
using LayerFn0 = int(__fastcall*)(ProbeLayer*, void*);
using DrawFn = void(__fastcall*)(ProbeLayer*, void*, uint32_t flags, uint32_t layerNumber, void* viewers, void* stats);

struct ProbeLayer {
    const void* const* vtbl;
    volatile LONG refs;
    volatile LONG draws;
};

int __fastcall ProbeAddRef(ProbeLayer* self, void*) { return InterlockedIncrement(&self->refs); }
int __fastcall ProbeRelease(ProbeLayer* self, void*) { return InterlockedDecrement(&self->refs); }  // static object: never freed
int __fastcall ProbeDestroy(ProbeLayer*, void*) { return 0; }
// rw::graphics::ActiveState globals (same addresses in both 2024 executables)
constexpr uintptr_t kD3D9Device = 0x016f89d0;     // IDirect3DDevice9*
constexpr uintptr_t kPresentParams = 0x016f8b9c;  // D3DPRESENT_PARAMETERS

std::string SurfaceInfo(IDirect3DSurface9* s)
{
    if (!s)
        return "none";
    D3DSURFACE_DESC d;
    char buf[160];
    if (FAILED(s->GetDesc(&d)))
        return "no desc";
    snprintf(buf, sizeof buf, "%ux%u format %u usage %#lx pool %u multisample %u/%lu", d.Width, d.Height, (unsigned)d.Format,
             d.Usage, (unsigned)d.Pool, (unsigned)d.MultiSampleType, d.MultiSampleQuality);
    return buf;
}

// Read-only: what the frame looks like where Ribosome's layer runs. Logs when it changes.
void DescribeFrame()
{
    static std::string last;
    IDirect3DDevice9* dev = *reinterpret_cast<IDirect3DDevice9**>(Live(kD3D9Device));
    if (!dev)
        return;
    IDirect3DSurface9 *rt = nullptr, *bb = nullptr, *ds = nullptr;
    dev->GetRenderTarget(0, &rt);
    dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb);
    dev->GetDepthStencilSurface(&ds);
    D3DVIEWPORT9 vp = {};
    dev->GetViewport(&vp);
    const D3DPRESENT_PARAMETERS* pp = reinterpret_cast<const D3DPRESENT_PARAMETERS*>(Live(kPresentParams));
    char head[320];
    snprintf(head, sizeof head,
             "\n    present params: backbuffer %ux%u format %u count %u multisample %u/%lu swap %u windowed %d depth %d/%u interval %#x"
             "\n    viewport %lu,%lu %lux%lu z %.2f-%.2f; render target %s the backbuffer",
             pp->BackBufferWidth, pp->BackBufferHeight, (unsigned)pp->BackBufferFormat, pp->BackBufferCount,
             (unsigned)pp->MultiSampleType, pp->MultiSampleQuality, (unsigned)pp->SwapEffect, pp->Windowed,
             pp->EnableAutoDepthStencil, (unsigned)pp->AutoDepthStencilFormat, pp->PresentationInterval, vp.X, vp.Y,
             vp.Width, vp.Height, vp.MinZ, vp.MaxZ, rt == bb ? "IS" : "is NOT");
    std::string now = std::string(head) + "\n    render target: " + SurfaceInfo(rt) + "\n    backbuffer:    " +
                      SurfaceInfo(bb) + "\n    depth/stencil: " + SurfaceInfo(ds);
    if (rt) rt->Release();
    if (bb) bb->Release();
    if (ds) ds->Release();
    if (now != last) {
        Log("frame at layer 40 (device %p):%s", (void*)dev, now.c_str());
        last = now;
    }
}

void __fastcall ProbeDraw(ProbeLayer* self, void*, uint32_t flags, uint32_t layerNumber, void* viewers, void* stats)
{
    LONG n = InterlockedIncrement(&self->draws);
    if (n % 30 == 1)
        DescribeFrame();
    if (n <= 3 || n % 1800 == 0)
        Log("probe layer: DrawLayer call %ld on thread %lu (flags %#x, layer %u, viewers %p, stats %p)", n,
            GetCurrentThreadId(), flags, layerNumber, viewers, stats);
}

const void* const kProbeVtbl[] = {reinterpret_cast<const void*>(&ProbeAddRef), reinterpret_cast<const void*>(&ProbeRelease),
                                  reinterpret_cast<const void*>(&ProbeDestroy), reinterpret_cast<const void*>(&ProbeDraw)};
ProbeLayer g_probe = {kProbeVtbl, 1, 0};

DWORD WINAPI Probe(void*)
{
    for (int tries = 0; tries < 600; ++tries) {
        uint32_t renderer = 0;
        if (Read(Live(kRendererGlobal), &renderer, 4) && renderer) {
            uint32_t vtbl = 0, fn = 0;
            if (!Read(renderer, &vtbl, 4) || !Read(vtbl + kSetLayerOffset, &fn, 4)) {
                Log("probe layer: renderer %08x has no readable vtable", renderer);
                return 1;
            }
            using SetLayerFn = void(__fastcall*)(void* self, void*, void* layer, uint32_t number, uint32_t flags);
            Log("probe layer: renderer %08x, SetLayer at %08x; registering layer %u on thread %lu", renderer,
                (unsigned)(fn - reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + kImageBase),
                kProbeLayerNumber, GetCurrentThreadId());
            reinterpret_cast<SetLayerFn>(fn)(reinterpret_cast<void*>(renderer), nullptr, &g_probe, kProbeLayerNumber, 0);
            Log("probe layer: registered (refs now %ld)", g_probe.refs);
            return 0;
        }
        Sleep(500);
    }
    Log("probe layer: no renderer after 5 minutes");
    return 1;
}

}  // namespace

void StartLayerWatch(const GameBuild& build)
{
    if (strcmp(build.id, "spore-2024") != 0 && strcmp(build.id, "ga-2024") != 0) {
        Log("layer watch: unknown build, not started");
        return;
    }
    HANDLE t = CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr);
    if (t)
        CloseHandle(t);
    Log("layer watch started");
    t = CreateThread(nullptr, 0, Probe, nullptr, 0, nullptr);
    if (t)
        CloseHandle(t);
}

}  // namespace ribosome

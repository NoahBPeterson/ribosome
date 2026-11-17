// Spore's renderer, from the decompilation, and a diagnostic that logs its layer table.
//   SP::Renderer() returns the global at 0x015fd8c0 (both 2024 executables)
//   cRenderer + 0x8c: eastl::vector<cLayerInfo> {begin, end, capacity}, sorted by layer number
//   cLayerInfo (0x14 bytes): cILayer* layer, uint layerNumber, uint layerFlags, uint infoFlags, float timeMS
//   cRenderer::Render (0x00760450) draws pre-render jobs, then the layers in number order, then post-render
//   jobs. The UI is not a layer: a layer numbered above Spore's (0-35) runs after the 3D scene, before the UI.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "core.h"

namespace ribosome {

bool ReadMem(uintptr_t addr, void* out, size_t n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(addr), out, n, &got) && got == n;
}

uintptr_t Live(uintptr_t va)
{
    return va - kImageBase + reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
}

uint32_t Renderer()
{
    uint32_t r = 0;
    return ReadMem(Live(kRendererGlobal), &r, 4) ? r : 0;
}

namespace {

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

std::string Snapshot(uint32_t renderer)
{
    uint32_t vec[3];
    if (!ReadMem(renderer + kLayerVector, vec, sizeof vec))
        return "unreadable layer vector";
    uint32_t bytes = vec[1] - vec[0];
    if (vec[1] < vec[0] || bytes % sizeof(LayerInfo) || bytes > 64 * sizeof(LayerInfo))
        return "layer vector does not look like one";
    std::vector<LayerInfo> infos(bytes / sizeof(LayerInfo));
    if (!infos.empty() && !ReadMem(vec[0], infos.data(), bytes))
        return "unreadable layer entries";
    uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    std::string s;
    char line[160];
    for (const LayerInfo& li : infos) {
        uint32_t vtbl = 0;
        ReadMem(li.layer, &vtbl, 4);
        const char* name = li.number < sizeof kLayerNames / sizeof *kLayerNames ? kLayerNames[li.number] : "(Ribosome)";
        bool inImage = vtbl >= base && vtbl < base + 0x2000000;
        snprintf(line, sizeof line, "\n    %2u %-20s layerFlags %#x infoFlags %#x layer %08x vtable %08x", li.number, name,
                 li.layerFlags, li.infoFlags, li.layer, inImage ? (unsigned)(vtbl - base + kImageBase) : vtbl);
        s += line;
    }
    return s.empty() ? "(empty)" : s;
}

DWORD WINAPI Watch(void*)
{
    std::string last;
    for (int seconds = 0; seconds < 1800; ++seconds) {
        uint32_t renderer = Renderer();
        if (renderer) {
            std::string now = Snapshot(renderer);
            if (now != last) {
                Log("layer table at %ds (renderer %08x):%s", seconds, renderer, now.c_str());
                last = now;
            }
        }
        Sleep(1000);
    }
    Log("layer watch stopped after 30 minutes");
    return 0;
}

}  // namespace

void StartLayerWatch(const GameBuild& build)
{
    if (strcmp(build.id, "spore-2024") != 0 && strcmp(build.id, "ga-2024") != 0)
        return;
    HANDLE t = CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr);
    if (t)
        CloseHandle(t);
}

}  // namespace ribosome

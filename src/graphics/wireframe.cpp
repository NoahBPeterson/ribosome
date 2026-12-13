// Wireframe view, a debug key of graphics.dll (Ctrl+Shift+W, only with ribosome.ini [graphics] hotkeys=1): the
// creatures' triangles are drawn as their edges, to see how fine a creature's skin is, in the editor and in the
// game. Everything else stays solid: the terrain, plants, buildings, the sky, the full-screen passes and the UI.
// A creature is a skinned mesh: its vertex declaration has blend indices and blend weights (each vertex follows
// several bones, weighted). Static meshes have neither, and the swaying plants have blend indices alone (each
// vertex follows one bone): seen in creature stage, the creatures' declaration (position, normal, texture
// coordinates, tangent, blend indices, blend weights; 5000-12000 vertices) and the plants' (position, normal,
// texture coordinates, blend indices; 300-400). The editor's creature has blend weights too.
//
// Each draw call of the device (DrawPrimitive 81, DrawIndexedPrimitive 82, DrawPrimitiveUP 83,
// DrawIndexedPrimitiveUP 84) goes through a hook that, while the view is on and the renderer is drawing one of the
// scene's layers, draws it with D3DRS_FILLMODE set to D3DFILL_WIREFRAME and then sets it back to solid. RenderWare
// caches render states and believes the fill mode is solid, so it must be solid again after each call. The layer
// being drawn is the renderer's (SP::Renderer(), the global at 0x015fd8c0 in both 2024 executables) + 0x654, as
// src/core/layers.cpp reads it: the scene is layers 1 to kLastSceneLayer; 0 clears the buffers, and from
// kLastSceneLayer + 1 on the scene is composited onto the screen as full-screen quads (bloom, the frame-buffer
// effects), then the UI (30). Outside cRenderer::Render (the creation bakes, the editors' paint jobs) the number is
// still the last layer drawn, the UI's, so those stay solid. The hooks go in only with hotkeys=1.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>

#include <cstdint>
#include <cstring>

#include "graphics.h"

namespace graphics {
namespace {

constexpr uintptr_t kRendererGlobal = 0x015fd8c0;  // link-time address
constexpr uint32_t kCurrentLayer = 0x654;
constexpr uint32_t kLastSceneLayer = 21;  // 22 composites the scene onto the screen
constexpr int kDrawPrimitive = 81, kDrawIndexedPrimitive = 82, kDrawPrimitiveUP = 83, kDrawIndexedPrimitiveUP = 84;

volatile bool g_on = false;
uintptr_t g_rendererGlobal = 0;  // live
uint32_t g_counts[32][2];        // draws per scene layer (other, creature) in the first frame after turning it on, for the log
bool g_counting = false;
DWORD g_countUntil = 0;

using DrawPrimitiveFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
using DrawIndexedPrimitiveFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT,
                                                           UINT);
using DrawPrimitiveUPFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, const void*, UINT);
using DrawIndexedPrimitiveUPFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT, UINT,
                                                             const void*, D3DFORMAT, const void*, UINT);
DrawPrimitiveFn g_drawPrimitive = nullptr;
DrawIndexedPrimitiveFn g_drawIndexedPrimitive = nullptr;
DrawPrimitiveUPFn g_drawPrimitiveUP = nullptr;
DrawIndexedPrimitiveUPFn g_drawIndexedPrimitiveUP = nullptr;

uint32_t CurrentLayer()
{
    uint32_t renderer = 0, layer = ~0u;
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(g_rendererGlobal), &renderer, 4, &got) ||
        !renderer ||
        !ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(uintptr_t(renderer) + kCurrentLayer),
                           &layer, 4, &got))
        return ~0u;
    return layer;
}

// Whether the device's vertex declaration is a creature's (blend indices and blend weights). Remembered per
// declaration: the game makes its declarations once and keeps them.
bool Creature(IDirect3DDevice9* dev)
{
    IDirect3DVertexDeclaration9* decl = nullptr;
    if (FAILED(dev->GetVertexDeclaration(&decl)) || !decl)
        return false;
    static IDirect3DVertexDeclaration9* known[256];
    static bool skinned[256];
    static unsigned count = 0;
    bool result = false, found = false;
    for (unsigned i = 0; i < count && !found; ++i)
        if (known[i] == decl)
            result = skinned[i], found = true;
    if (!found) {
        D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH + 1];
        UINT n = MAXD3DDECLLENGTH + 1;
        bool indices = false, weights = false;
        if (SUCCEEDED(decl->GetDeclaration(elements, &n)))
            for (UINT i = 0; i < n && elements[i].Stream != 0xff; ++i) {
                indices = indices || elements[i].Usage == D3DDECLUSAGE_BLENDINDICES;
                weights = weights || elements[i].Usage == D3DDECLUSAGE_BLENDWEIGHT;
            }
        result = indices && weights;
        if (count < 256) {
            known[count] = decl;
            skinned[count++] = result;
        }
    }
    decl->Release();
    return result;
}

// Whether this draw is drawn as edges: the view is on, the scene is being drawn, and it is a creature.
bool Begin(IDirect3DDevice9* dev)
{
    if (!g_on)
        return false;
    uint32_t layer = CurrentLayer();
    if (layer == 0 || layer > kLastSceneLayer)
        return false;
    bool skinned = Creature(dev);
    if (g_counting && layer < 32)
        ++g_counts[layer][skinned];
    if (!skinned)
        return false;
    dev->SetRenderState(D3DRS_FILLMODE, D3DFILL_WIREFRAME);
    return true;
}

void End(IDirect3DDevice9* dev, bool wire)
{
    if (wire)
        dev->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
}

HRESULT STDMETHODCALLTYPE DrawPrimitive(IDirect3DDevice9* dev, D3DPRIMITIVETYPE type, UINT start, UINT count)
{
    bool wire = Begin(dev);
    HRESULT hr = g_drawPrimitive(dev, type, start, count);
    End(dev, wire);
    return hr;
}

HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(IDirect3DDevice9* dev, D3DPRIMITIVETYPE type, INT base, UINT minIndex,
                                               UINT vertices, UINT start, UINT count)
{
    bool wire = Begin(dev);
    HRESULT hr = g_drawIndexedPrimitive(dev, type, base, minIndex, vertices, start, count);
    End(dev, wire);
    return hr;
}

HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(IDirect3DDevice9* dev, D3DPRIMITIVETYPE type, UINT count, const void* data,
                                          UINT stride)
{
    bool wire = Begin(dev);
    HRESULT hr = g_drawPrimitiveUP(dev, type, count, data, stride);
    End(dev, wire);
    return hr;
}

HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(IDirect3DDevice9* dev, D3DPRIMITIVETYPE type, UINT minIndex,
                                                 UINT vertices, UINT count, const void* indices, D3DFORMAT format,
                                                 const void* data, UINT stride)
{
    bool wire = Begin(dev);
    HRESULT hr = g_drawIndexedPrimitiveUP(dev, type, minIndex, vertices, count, indices, format, data, stride);
    End(dev, wire);
    return hr;
}

void WireframeKey(void*)
{
    g_on = !g_on;
    if (g_on) {
        memset(g_counts, 0, sizeof g_counts);
        g_countUntil = GetTickCount() + 1000;
        g_counting = true;
    }
    Log("wireframe view %s", g_on ? "on (Ctrl+Shift+W)" : "off");
}

// Once a second of drawing has been counted: which layers drew what, for the log.
void Frame(void*, void*)
{
    if (!g_counting || (int)(GetTickCount() - g_countUntil) < 0)
        return;
    g_counting = false;
    char line[512];
    int n = 0;
    for (uint32_t i = 0; i < 32 && n < (int)sizeof line - 24; ++i)
        if (g_counts[i][0] || g_counts[i][1])
            n += snprintf(line + n, sizeof line - n, " %u:%u/%u", i, g_counts[i][1], g_counts[i][0]);
    Log("wireframe: creature/other draws per scene layer in its first second (the creatures as edges):%s",
        n ? line : " none");
}

}  // namespace

bool StartWireframe()
{
    g_rendererGlobal = api->live(kRendererGlobal);
    if (api->hook_device(api->plugin, kDrawPrimitive, (void*)DrawPrimitive, (void**)&g_drawPrimitive) != 0 ||
        api->hook_device(api->plugin, kDrawIndexedPrimitive, (void*)DrawIndexedPrimitive,
                         (void**)&g_drawIndexedPrimitive) != 0 ||
        api->hook_device(api->plugin, kDrawPrimitiveUP, (void*)DrawPrimitiveUP, (void**)&g_drawPrimitiveUP) != 0 ||
        api->hook_device(api->plugin, kDrawIndexedPrimitiveUP, (void*)DrawIndexedPrimitiveUP,
                         (void**)&g_drawIndexedPrimitiveUP) != 0)
        return false;
    api->on_frame(api->plugin, Frame, nullptr);
    return api->add_hotkey(api->plugin, "Ctrl+Shift+W", "shows the creatures as wireframe, or solid again", WireframeKey,
                           nullptr) == 0;
}

}  // namespace graphics

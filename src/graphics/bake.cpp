// Creation textures: the size of the textures Spore bakes for creations (creatures, buildings, vehicles, ships).
//
// The game paints each creation once into a set of square render targets (the baked diffuse, normal and
// specular maps, the bake buffers and a half-size copy) and draws it with them from then on. Their size is a
// field of SP::cGraphicsSystem (a uint16 at +0x170) that its constructor sets to 256; SetBakeTextureSize (vtable
// slot 64, 0x007a4a60 in Spore) changes it, and nothing in the game calls it. The render targets are made on
// first use, at the size then, so the size is set right after SP::CreateGraphicsSystem makes the system, before
// anything is baked; a change in the options takes effect at the next start.
//
// The painted skin, which the bake copies, has a size of its own: the app property skinpaintTextureSize
// (0xb8864eac), which SP::cSPEditorSkinManager::UpdatePaintedSkin and nSPSkinner::cPaintSystem::
// HandleUpdateMessage read through SP::cDirectPropertyList::GetIntProperty (and use at least 64 of). Its hook
// answers the chosen size for that property.
//
// Bigger textures cost memory: 1024 holds 16 times the pixels of 256 for each baked creation.
//
// Not finished, so not on the options screen yet: ribosome.ini [graphics] creation_textures (0 the game's, 1 512,
// 2 1024, 3 2048) sets both sizes, and the editor paints at it, but the bakes of the species a creature-stage game
// shows still come out 256 x 256 (tested 2026-12-07): they are painted by nSPSkinner::cPaintSystem::
// HandleUpdateMessage's second pipeline (its call at 0x0052244a in Spore), set up by 0x0051a9a0 with a size the
// bake request carries; that request's maker is the next thing to find.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>

#include "graphics.h"

namespace graphics {

namespace {

constexpr uint32_t kSizeOffset = 0x170;  // cGraphicsSystem::mBakeTextureSize
constexpr uint16_t kGameSize = 256;
const uint16_t kSizes[] = {256, 512, 1024, 2048};
constexpr int kSizeCount = sizeof kSizes / sizeof *kSizes;

constexpr uint32_t kSkinpaintTextureSize = 0xb8864eac;

int g_choice = 0;
using CreateFn = void*(__cdecl*)();
CreateFn g_create = nullptr;
using GetIntFn = int(__fastcall*)(void* list, void* edx, uint32_t id);
GetIntFn g_getInt = nullptr;
bool g_loggedPaint = false;

int __fastcall GetIntProperty(void* list, void* edx, uint32_t id)
{
    int v = g_getInt(list, edx, id);
    if (id != kSkinpaintTextureSize || g_choice <= 0)
        return v;
    int size = kSizes[g_choice];
    if (!g_loggedPaint) {
        g_loggedPaint = true;
        Log("creation textures: the painted skin %d x %d (the game's: %d)", size, size, v);
    }
    return v > size ? v : size;
}

void* __cdecl CreateGraphicsSystem()
{
    void* system = g_create();
    if (system && g_choice > 0) {
        uint16_t* size = reinterpret_cast<uint16_t*>(static_cast<char*>(system) + kSizeOffset);
        if (*size == kGameSize) {
            *size = kSizes[g_choice];
            Log("creation textures: %u x %u (the game's: %u)", unsigned(*size), unsigned(*size), unsigned(kGameSize));
        } else {
            Log("creation textures: the graphics system's bake size is %u, not %u: left alone (another build?)",
                unsigned(*size), unsigned(kGameSize));
        }
    }
    return system;
}

}  // namespace

bool StartBakeSize()
{
    int v = api->setting(api->plugin, "creation_textures", 0);
    g_choice = v >= 0 && v < kSizeCount ? v : 0;
    if (g_choice == 0)  // the game's sizes: nothing to hook
        return true;
    if (api->hook(api->plugin, "SP::CreateGraphicsSystem", nullptr, reinterpret_cast<void*>(&CreateGraphicsSystem),
                  reinterpret_cast<void**>(&g_create)) != 0) {
        Log("creation textures: SP::CreateGraphicsSystem not found; the game's size stays");
        return false;
    }
    if (api->hook(api->plugin, "SP::cDirectPropertyList::GetIntProperty", nullptr,
                  reinterpret_cast<void*>(&GetIntProperty), reinterpret_cast<void**>(&g_getInt)) != 0)
        Log("creation textures: SP::cDirectPropertyList::GetIntProperty not found; the painted skin keeps its size");
    return true;
}

}  // namespace graphics

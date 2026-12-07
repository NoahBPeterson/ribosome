// Creation textures: the size of the textures Spore bakes for creations (creatures, buildings, vehicles, ships).
//
// The game paints each creation once into a set of square render targets (the baked diffuse, normal and
// specular maps, the bake buffers and a half-size copy) and draws it with them from then on. Their size is a
// field of SP::cGraphicsSystem (a uint16 at +0x170) that its constructor sets to 256; SetBakeTextureSize (vtable
// slot 64, 0x007a4a60 in Spore) changes it, and nothing in the game calls it. The render targets are made on
// first use, at the size then, so the size is set right after SP::CreateGraphicsSystem makes the system, before
// anything is baked; a change in the options takes effect at the next start.
//
// Bigger textures cost memory: 1024 holds 16 times the pixels of 256 for each baked creation.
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

int g_choice = 0;
using CreateFn = void*(__cdecl*)();
CreateFn g_create = nullptr;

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

void Chosen(void*, int value)
{
    if (value >= 0 && value < kSizeCount && value != g_choice)
        Log("creation textures: %u from the next start", unsigned(kSizes[value]));
}

const char* const kItems[] = {"256 (Spore)", "512", "1024", "2048"};

}  // namespace

bool StartBakeSize()
{
    int v = api->setting(api->plugin, "creation_textures", 0);
    g_choice = v >= 0 && v < kSizeCount ? v : 0;
    if (api->hook(api->plugin, "SP::CreateGraphicsSystem", nullptr, reinterpret_cast<void*>(&CreateGraphicsSystem),
                  reinterpret_cast<void**>(&g_create)) != 0) {
        Log("creation textures: SP::CreateGraphicsSystem not found; the game's size stays");
        return false;
    }
    RibosomeChoice c = {sizeof(RibosomeChoice), "creation_textures", "Creation textures", kItems, kSizeCount, 0, 0,
                        Chosen, nullptr, nullptr};
    api->add_choice(api->plugin, &c);
    return true;
}

}  // namespace graphics

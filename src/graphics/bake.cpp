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
// Creation mesh: the skin of a baked creation is an implicit surface tessellated on a grid. The bakes a game
// queues (the species a planet shows, an editor's creation on leaving it) build it through SP::cBaker::
// BuildSkinMesh with the cell size of the creation type's editor setup (property 0x711306ce: 0.032 for
// creatures), which gives the 4,000 to 6,500 vertices of a game-baked creature. The options screen's
// "Creation skin" ([graphics] creation_skin: Spore's, 2x finer, 4x finer, Finest) starts those builds at 100%, 50%,
// 25% or 12% (the default) of the game's size; the
// tessellator refuses grids of 256 cells or more along an axis, so on a refusal the cells grow by 15% until it
// builds (at most the game's size): each creation gets the finest skin the game can make of it.
//
// The bakes a game queues are painted by nSPSkinner::cPaintSystem, one cPaintRequest at a time, at the request's
// own texture size (256 for a game's bakes); the paint system's update hook raises it (PaintUpdate below).
//
// Settings: [graphics] creation_textures (0 256, Spore's; 1 512; 2 1024, the default; 3 2048), on the options
// screen and read at start; creation_skin, on the options screen, for the next bake. Tested 2026-12-07 in a creature-stage game:
// the species it baked came out 1024 x 1024 with 10,900 to 14,300 vertices (the game's: 256 x 256, 4,000 to
// 6,000), each in about a quarter of a second.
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
constexpr int kDefaultChoice = 2;  // 1024
const char* const kItems[] = {"256 (Spore)", "512", "1024", "2048"};

constexpr uint32_t kSkinpaintTextureSize = 0xb8864eac;

int g_choice = 0;
// Creation skin: a queued bake's skin cell size, as a share of the game's (smaller cells: a finer skin). "Finest"
// starts at 12% (0.0038 for creatures); most creations then hit the tessellator's 256-cell limit and get a little
// less (BuildSkinMesh below).
const char* const kSkinItems[] = {"Spore's", "2x finer", "4x finer", "Finest"};
const float kSkinScales[] = {1.0f, 0.5f, 0.25f, 0.12f};
constexpr int kSkinCount = sizeof kSkinScales / sizeof *kSkinScales;
constexpr int kDefaultSkin = 3;  // Finest
volatile float g_meshScale = 1.0f;  // a queued bake's skin cell size, times the game's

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

using BuildMeshFn = bool(__fastcall*)(void* baker, void* edx, void* model, float cellSize, bool queued);
BuildMeshFn g_buildMesh = nullptr;
int g_loggedBuild = 0;

// A queued bake (the creations a game shows, and an editor's on leaving it) starts at the chosen fraction of the
// game's cell size. The tessellator refuses a grid of 256 or more cells along any axis (0x004f96a0, before any
// work), so a big creation can't go as fine as a small one: on a refusal the cells grow by 15% and the build is
// tried again, up to the game's own size. The editor's live skin (not queued) is left as the game makes it.
bool __fastcall BuildSkinMesh(void* baker, void* edx, void* model, float cellSize, bool queued)
{
    if (!queued || !(cellSize > 0) || g_meshScale >= 1.0f)
        return g_buildMesh(baker, edx, model, cellSize, queued);
    LARGE_INTEGER t0, t1, f;
    QueryPerformanceCounter(&t0);
    float size = cellSize * g_meshScale;
    int tries = 1;
    bool r = g_buildMesh(baker, edx, model, size, queued);
    while (!r && size < cellSize) {
        size = size * 1.15f < cellSize ? size * 1.15f : cellSize;
        ++tries;
        r = g_buildMesh(baker, edx, model, size, queued);
    }
    QueryPerformanceCounter(&t1);
    QueryPerformanceFrequency(&f);
    if (g_loggedBuild < 100) {
        ++g_loggedBuild;
        Log("creation mesh: skin cells %.4f (the game's %.4f; %d %s), %.0f ms%s", size, cellSize, tries,
            tries == 1 ? "try" : "tries", double(t1.QuadPart - t0.QuadPart) * 1000.0 / double(f.QuadPart),
            r ? "" : ", not built");
    }
    return r;
}

// nSPSkinner::cPaintSystem paints one cPaintRequest at a time (+0x1c), into three square buffers it makes at the
// request's mTextureSize (+0x5c) when it first needs them (cPaintSystem::Update, 0x00521c08), and compresses the
// result at that size (cSkinpaintTextureExtractor). The requests of a game's bakes ask for 256; each request is
// raised to the chosen size before the paint system's update reads it.
constexpr uint32_t kCurrentRequest = 0x1c;  // cPaintSystem: the request being painted
constexpr uint32_t kTextureSize = 0x5c;     // cPaintRequest::mTextureSize
using PaintUpdateFn = void(__fastcall*)(void* system, void* edx, int arg);
PaintUpdateFn g_paintUpdate = nullptr;
bool g_loggedRequest = false;

void __fastcall PaintUpdate(void* system, void* edx, int arg)
{
    char* request = *reinterpret_cast<char**>(static_cast<char*>(system) + kCurrentRequest);
    if (request) {
        int* size = reinterpret_cast<int*>(request + kTextureSize);
        int want = kSizes[g_choice];
        if (*size >= 64 && *size < want) {
            if (!g_loggedRequest) {
                g_loggedRequest = true;
                Log("creation textures: paint requests %d x %d (the game's: %d)", want, want, *size);
            }
            *size = want;
        }
    }
    g_paintUpdate(system, edx, arg);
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

// Applies at once: the next bake uses it.
void SkinChosen(void*, int value)
{
    if (value >= 0 && value < kSkinCount) {
        g_meshScale = kSkinScales[value];
        Log("creation skin: %s (cells %.0f%% of the game's) for the next bakes", kSkinItems[value],
            kSkinScales[value] * 100.0);
    }
}

void Chosen(void*, int value)
{
    if (value >= 0 && value < kSizeCount && value != g_choice)
        Log("creation textures: %u from the next start", unsigned(kSizes[value]));
}

}  // namespace

bool StartBakeSize()
{
    int skin = api->setting(api->plugin, "creation_skin", kDefaultSkin);
    g_meshScale = kSkinScales[skin >= 0 && skin < kSkinCount ? skin : kDefaultSkin];
    if (api->hook(api->plugin, "SP::cBaker::BuildSkinMesh", nullptr, reinterpret_cast<void*>(&BuildSkinMesh),
                  reinterpret_cast<void**>(&g_buildMesh)) != 0) {
        Log("creation skin: SP::cBaker::BuildSkinMesh not found; the game's detail stays");
    } else {
        static const char* items[kSkinCount];  // as the player sees them; kSkinItems stays English for the log
        const char* const keys[kSkinCount] = {"creation_skin.spore", "creation_skin.2x", "creation_skin.4x",
                                              "creation_skin.finest"};
        for (int i = 0; i < kSkinCount; ++i)
            items[i] = graphics_word(keys[i], kSkinItems[i]);
        RibosomeChoice m = {sizeof(RibosomeChoice), "creation_skin", graphics_word("creation_skin", "Creation skin"),
                            items, kSkinCount, 0,
                            kDefaultSkin, SkinChosen, nullptr, nullptr};
        api->add_choice(api->plugin, &m);
    }
    int v = api->setting(api->plugin, "creation_textures", kDefaultChoice);
    g_choice = v >= 0 && v < kSizeCount ? v : kDefaultChoice;
    static const char* sizes[kSizeCount];
    for (int i = 0; i < kSizeCount; ++i)
        sizes[i] = i == 0 ? graphics_word("creation_textures.spore", kItems[0]) : kItems[i];
    RibosomeChoice c = {sizeof(RibosomeChoice), "creation_textures", graphics_word("creation_textures", "Creation textures"),
                        sizes, kSizeCount, 0,
                        kDefaultChoice, Chosen, nullptr, nullptr};
    api->add_choice(api->plugin, &c);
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
    if (api->hook(api->plugin, "nSPSkinner::cPaintSystem::Update", nullptr, reinterpret_cast<void*>(&PaintUpdate),
                  reinterpret_cast<void**>(&g_paintUpdate)) != 0)
        Log("creation textures: nSPSkinner::cPaintSystem::Update not found; bakes keep the game's size");
    return true;
}

}  // namespace graphics

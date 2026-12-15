// planets: which plants and creatures the game puts on a planet it sets up for the creature stage.
//
//   planets.populate({ plants = "mine" | { id, ... }, creatures = "mine" | { id, ... } })
//   planets.populate(nil)      -- the game's own choice again
//   planets.mine()             -- { plants = { id, ... }, creatures = { id, ... } }: the player's own creations
//
// "mine": the player's own creations, the ones in their EditorSaves.package (%APPDATA%\Spore; Sporepedia
// downloads are in Pollination.package and aren't theirs). A list: those creations, by id (a creation's id is its
// key's instance, as creations.player gives it). Either way the game's choice is only changed where one of them
// fits, so a planet keeps every kind of plant and every role of creature it would have had.
//
// How the game chooses, seen in a creature-stage game (2026-12-13, Steam Spore) with probes on the functions below:
//
// Plants. As it sets a planet up for the creature stage, 0x00bad440 takes candidate plants (the planet preset's,
//   or else three of each size from the plant species manager, SP::PlantSpeciesManager(), which reads a plant
//   the template database knows, the player's too, when it's asked for it) and SP::PickPlanetPlants (0x00bac830, stdcall: in, perClass,
//   altCount, mode, flag, out) draws a random subset of each size into `out`, which becomes the planet record's
//   plants. The hook changes `out` after the draw: each plant of a size the wanted plants have is replaced by a
//   wanted one of that size (in a random order, each used once before any repeats). A plant's size: the species
//   the manager has for its key (0x00b90410, thiscall), whose profile (+0xa0) holds the plant type at +0x57c
//   (0xbcd73e89 small, 0xb8669ec9 medium, 0x37148141 large: the model types FloraSmall, FloraMedium, FloraLarge). Plant keys are (instance, 0x438f6347, 0x40666200).
//
// Creatures. Each role of the planet's ecosystem (a species archetype: diet, size, epic, ...) asks
//   SP::cSPEditorSpeciesManager::GetMatchingCreatureProfiles (0x004d2200, cdecl: out, record, maxCount, summary,
//   useAll, constraints) for maxCount species; it asks the template database (SP::ObjectTemplateDB(), vtable slot 9
//   GetMatchingKeys(keys, maxCount, constraints), or slot 15 GetMatchingKeysByTemplate(keys, maxCount, template,
//   constraints) with a template) for maxCount + 1 keys that fit the role, chosen at random, and takes the first
//   that have a profile and aren't the player's own species. 952 such asks in a new game, all within two seconds.
//   While the hook on 0x004d2200 runs, a hook on those two slots asks again for every key that fits (up to 4000)
//   and, when a wanted creature is among them, puts one (at random) before the game's own picks. The keys vector
//   is the caller's (eastl, with the game's allocator): the second ask fills it, so it has room for the result.
//
// Planets set up before a choice keep what they have: the game stores a planet's species when it first sets it up.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "lua.h"
#include "lualib.h"
#include "guard.h"

#include "core.h"

namespace ribosome {
namespace {

constexpr uint32_t kPlantGroup = 0x40666200, kPlantType = 0x438f6347;
constexpr uint32_t kCreatureGroup = 0x40626200;
constexpr uint32_t kSpeciesProfile = 0xa0, kPlantSize = 0x57c;
// the profile's fruit: a vector of transforms (0x38 bytes each: flags, count, place x y z, scale, rotation)
constexpr uint32_t kFruits = 0x6b8, kTransformSize = 0x38, kTransformZ = 0xc;
constexpr uint32_t kSmallPlant = 0xbcd73e89, kMediumPlant = 0xb8669ec9;
constexpr int kAllMatches = 4000;

struct Key {
    uint32_t instance, type, group;
};
struct KeyVec {  // eastl::vector<Key> with the game's allocator
    Key *begin, *end, *capacity;
};

// What populate asked for, and which mod asked.
struct Wanted {
    bool mine = false;
    bool anyFruit = false;   // plants: take ones creatures can't eat from too (populate's fruit = "any")
    std::set<uint32_t> ids;  // instances
    bool Any() const { return mine || !ids.empty(); }
};
CRITICAL_SECTION g_lock;
Wanted g_plants, g_creatures;
std::string g_owner;  // the mod that called populate

uint32_t g_seed = 0;
uint32_t Random(uint32_t n)
{
    if (!g_seed)
        g_seed = GetTickCount() | 1;
    g_seed ^= g_seed << 13;
    g_seed ^= g_seed >> 17;
    g_seed ^= g_seed << 5;
    return n ? g_seed % n : 0;
}

// The player's own creations of a group: the instances in EditorSaves.package.
std::vector<uint32_t> Mine(uint32_t group)
{
    wchar_t appData[MAX_PATH];
    std::vector<uint32_t> out;
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appData)))
        return out;
    std::set<uint32_t> seen;
    std::wstring path = std::wstring(appData) + L"\\Spore\\EditorSaves.package";
    std::vector<PackageKey> keys = PackageKeys(path);
    for (const PackageKey& k : keys)
        if (k.group == group && seen.insert(k.instance).second)
            out.push_back(k.instance);
    static int logged = 0;
    if (logged++ < 4)
        Log("planets: %s: %u keys, %u creations of group 0x%08x", Utf8(path).c_str(), unsigned(keys.size()),
            unsigned(out.size()), group);
    return out;
}

std::set<uint32_t> WantedIds(const Wanted& w, uint32_t group)
{
    std::set<uint32_t> ids = w.ids;
    if (w.mine)
        for (uint32_t id : Mine(group))
            ids.insert(id);
    return ids;
}

// ---- plants ----

using PlantManagerFn = void*(__cdecl*)();
PlantManagerFn g_plantManager = nullptr;
using LookupFn = void*(__fastcall*)(void* manager, void* edx, const Key* key);
LookupFn g_lookup = nullptr;

// A plant's species profile, or 0 when the plant species manager doesn't know it.
uint32_t PlantProfile(const Key& k)
{
    void* manager = g_plantManager ? g_plantManager() : nullptr;
    void* species = manager && g_lookup ? g_lookup(manager, nullptr, &k) : nullptr;
    uint32_t profile = 0;
    if (!species || !ReadMem(reinterpret_cast<uintptr_t>(species) + kSpeciesProfile, &profile, 4))
        return 0;
    return profile;
}

// A plant's size (its type's hash), or 0 when the plant species manager doesn't know it.
uint32_t PlantSize(const Key& k)
{
    uint32_t profile = PlantProfile(k), size = 0;
    return profile && ReadMem(profile + kPlantSize, &size, 4) ? size : 0;
}

// Whether creatures can eat from a plant: the editor's fruit rules (editor.cpp's FruitProblem, from Flora Editor
// Reconstruction): a small or medium plant has 3 fruit, a small plant's below 1.25 (within reach), none underground.
// Large plants need none.
bool CreaturesCanEat(const Key& k, int* fruitOut)
{
    uint32_t profile = PlantProfile(k), size = 0, b = 0, e = 0;
    if (!profile || !ReadMem(profile + kPlantSize, &size, 4) || !ReadMem(profile + kFruits, &b, 4) ||
        !ReadMem(profile + kFruits + 4, &e, 4) || e < b || (e - b) / kTransformSize > 1000)
        return false;
    int fruit = int((e - b) / kTransformSize), low = 0, underground = 0;
    for (uint32_t t = b; t < e; t += kTransformSize) {
        float z = 0;
        ReadMem(t + kTransformZ, &z, 4);
        low += z < 1.25f;
        underground += z < 0.2f;
    }
    if (fruitOut)
        *fruitOut = fruit;
    if (size != kSmallPlant && size != kMediumPlant)
        return true;
    return fruit >= 3 && (size != kSmallPlant || low >= 3) && !underground;
}

// ---- plants a planet has that no longer exist ----
//
// A planet keeps its plants' keys, so deleting a plant (the Sporepedia can: editor.fixPlantSporepedia) leaves planets
// that name it. The game's lookup (0x00b90410) then has nothing to give, and most of what asks doesn't check. A
// stand-in is given instead: one of the game's own plants creatures can eat from, of the size the deleted plant had
// (kept in <ribosome>\deleted-plants.txt as it's deleted), always the same one for a plant, and the planet's own
// record is left alone. (The idea is Flora Editor Reconstruction's, MIT; it replaces the plants in the record.)
constexpr uint32_t kManagerReady = 0x38;  // the plant species manager's: it looks up plants it hasn't read yet
constexpr uint32_t kBakedPlant = 0x1a99b06b;
constexpr uint32_t kLargePlant = 0x37148141;
bool g_standInsHooked = false;
std::map<uint32_t, Key> g_standIns;  // by the missing plant's id

std::wstring DeletedFile() { return HomeDir() + L"deleted-plants.txt"; }

uint32_t DeletedSize(uint32_t id)
{
    uint32_t size = 0;
    if (FILE* f = _wfopen(DeletedFile().c_str(), L"r")) {
        unsigned i, t;
        while (fscanf(f, "%x %x", &i, &t) == 2)
            if (i == id)
                size = t;
        fclose(f);
    }
    return size;
}

// The plants the game ships (153, 51 of each size), by id: the baked ones in Spore_Content.package.
const std::vector<uint32_t>& GamePlants()
{
    static std::vector<uint32_t> ids;
    static bool read = false;
    if (read)
        return ids;
    read = true;
    wchar_t exe[MAX_PATH];
    std::wstring data(exe, GetModuleFileNameW(nullptr, exe, MAX_PATH));
    for (int up = 0; up < 2; ++up)  // <Spore>\SporeBin\SporeApp.exe -> <Spore>\Data
        data.resize(data.find_last_of(L"\\/") == std::wstring::npos ? 0 : data.find_last_of(L"\\/"));
    std::set<uint32_t> seen;
    for (const PackageKey& k : PackageKeys(data + L"\\Data\\Spore_Content.package"))
        if (k.group == kPlantGroup && k.type == kBakedPlant)
            seen.insert(k.instance);
    ids.assign(seen.begin(), seen.end());
    if (ids.empty())
        Log("planets: the game's own plants weren't found; a deleted plant has no stand-in");
    return ids;
}

// The stand-in for a missing plant: the first that fits from a place in the list its id decides. (The plant species
// manager can't be asked for its plants: it reads most of them only when a planet needs them.)
bool FindStandIn(uint32_t id, uint32_t size, Key& out)
{
    const std::vector<uint32_t>& plants = GamePlants();
    for (size_t i = 0, start = plants.empty() ? 0 : (id * 2654435761u >> 8) % plants.size(); i < plants.size(); ++i) {
        Key k{plants[(start + i) % plants.size()], kPlantType, kPlantGroup};
        if ((!size || PlantSize(k) == size) && CreaturesCanEat(k, nullptr)) {
            out = k;
            return true;
        }
    }
    return false;
}

// ---- the player's plants' models ----
//
// The game's own plants ship with their models, and a property list (0x00b1b104) naming them. A player's plant has
// neither until the game bakes it, which nothing in the game asks for, and a planet sets its plants out once, as it
// loads: a plant without its models then never shows (seen 2026-12-15: a planet of nothing but such plants is bare,
// though the bakes finish a minute later; baked at the main menu first, they grow). So: BuildPlants queues the bakes
// ahead of time, and PickPlanetPlants takes only plants that have their models.
// The plant species manager fills a plant's entry (cPlantCargoInfo) from the list the first time it's asked and never
// again, so an entry made before the bake is filled in here (+0x7c..+0x88 the models of four levels of detail, +0x8c
// the see-through one, +0x90 the far picture's scale, +0x94 base radius, +0x98 canopy radius, +0x9c height).
// SP::Baker(): slot 7 bool IsBaked(const Key&, bool), slot 19 the queueing call (creations.cpp). (Baking the plants
// is Flora Editor Reconstruction's idea, MIT; it does it as the planet asks for them.)
constexpr uint32_t kEntryModels = 0x7c, kEntryScale = 0x90, kEntryRadii = 0x94;
constexpr DWORD kBuildTimeout = 180000;  // a bake neither done nor dropped by then is queued again, once
struct PlantBake { uint32_t id; uint16_t flags, priority; };
using SingletonFn = void*(__cdecl*)();
SingletonFn g_baker = nullptr, g_props = nullptr;
using FloatOfFn = const float*(__fastcall*)(void* property, void* edx);
FloatOfFn g_floatOf = nullptr;
struct Build { DWORD at; int tries; bool done; };
std::map<uint32_t, Build> g_builds;

void FindBaker()
{
    if (g_baker)
        return;
    g_baker = reinterpret_cast<SingletonFn>(FindFunction("SP::Baker"));
    g_props = reinterpret_cast<SingletonFn>(FindFunction("SP::PropertyManager"));
    g_floatOf = reinterpret_cast<FloatOfFn>(FindFunction("SP::GetPropertyAsFloat"));
}

// Whether a plant has its models; when not, they're queued. True too when this build's baker wasn't found.
bool PlantBuilt(uint32_t id)
{
    void* baker = g_baker ? g_baker() : nullptr;
    if (!baker)
        return !g_baker;
    void** v = *static_cast<void***>(baker);
    Key k{id, kPlantType, kPlantGroup};
    auto it = g_builds.find(id);
    if (reinterpret_cast<bool(__fastcall*)(void*, void*, const Key*, bool)>(v[7])(baker, nullptr, &k, false)) {
        if (it != g_builds.end() && !it->second.done) {
            it->second.done = true;
            Log("planets: plant 0x%08x has its models", id);
        }
        return true;
    }
    if (it != g_builds.end() && (it->second.tries >= 2 || GetTickCount() - it->second.at < kBuildTimeout))
        return false;
    Build& b = g_builds[id];
    b.at = GetTickCount();
    ++b.tries;
    Log("planets: plant 0x%08x has no models yet: the game is making them", id);
    PlantBake request{0x609b763, 0, 4};
    reinterpret_cast<void(__fastcall*)(void*, void*, const Key*, const PlantBake*)>(v[19])(baker, nullptr, &k, &request);
    return false;
}

bool ListFloat(void* list, uint32_t id, float& out)
{
    void* property = nullptr;
    void** v = *static_cast<void***>(list);
    if (!reinterpret_cast<bool(__fastcall*)(void*, void*, uint32_t, void**)>(v[9])(list, nullptr, id, &property) || !property)
        return false;
    uint16_t type = 0;
    if (!ReadMem(reinterpret_cast<uintptr_t>(property) + 0x12, &type, 2) || type != 0xd)
        return false;
    return ReadMem(reinterpret_cast<uintptr_t>(g_floatOf(property, nullptr)), &out, 4);
}

// Fills in an entry the manager made before the plant had its models.
void FillEntry(void* species, const Key& key)
{
    char* entry = static_cast<char*>(species);
    uint32_t model = 0;
    if (!ReadMem(reinterpret_cast<uintptr_t>(entry) + kEntryModels, &model, 4) || model || !g_baker || !g_props ||
        !g_floatOf || !PlantBuilt(key.instance))
        return;
    void* props = g_props();
    void* list = nullptr;
    if (!props || !reinterpret_cast<bool(__fastcall*)(void*, void*, uint32_t, uint32_t, void**)>(
                      (*static_cast<void***>(props))[11])(props, nullptr, key.instance, key.group, &list) || !list)
        return;
    float scale = 2.0f, r[3] = {};
    ListFloat(list, 0x04057881, scale);
    ListFloat(list, 0x0254cf89, r[0]);
    ListFloat(list, 0x0254cf8f, r[1]);
    ListFloat(list, 0x0254cf97, r[2]);
    for (int i = 0; i < 5; ++i)
        memcpy(entry + kEntryModels + i * 4, &key.instance, 4);
    memcpy(entry + kEntryScale, &scale, 4);
    memcpy(entry + kEntryRadii, r, sizeof r);
    Log("planets: plant 0x%08x's entry filled in (height %.2f, far scale %.2f)", key.instance, r[2], scale);
}

void* __fastcall LookupPlant(void* manager, void* edx, const Key* key)
{
    void* species = g_lookup(manager, edx, key);
    if (species && key && key->group == kPlantGroup && key->type == kPlantType)
        FillEntry(species, *key);
    if (species || !key || key->group != kPlantGroup || key->type != kPlantType || !key->instance ||
        !static_cast<char*>(manager)[kManagerReady])
        return species;
    EnterCriticalSection(&g_lock);
    auto it = g_standIns.find(key->instance);
    if (it == g_standIns.end()) {
        uint32_t size = DeletedSize(key->instance);
        Key k{};
        if (!FindStandIn(key->instance, size, k)) {
            LeaveCriticalSection(&g_lock);
            return nullptr;
        }
        it = g_standIns.emplace(key->instance, k).first;
        Log("planets: plant 0x%08x no longer exists; 0x%08x stands in for it (%s)", key->instance, k.instance,
            size == kSmallPlant ? "small" : size == kMediumPlant ? "medium" : size == kLargePlant ? "large" : "its size isn't known");
    }
    Key standIn = it->second;
    LeaveCriticalSection(&g_lock);
    return g_lookup(manager, edx, &standIn);
}

// The size from the editors' species manager: the plant species manager has no plants until a game is open, and the
// Sporepedia deletes from the galaxy screen too.
using SpeciesManagerFn = void*(__cdecl*)();
using PlantProfileFn = void*(__fastcall*)(void* manager, void* edx, const Key* key);
SpeciesManagerFn g_speciesManager = nullptr;
PlantProfileFn g_plantProfile = nullptr;

using BanFn = void(__fastcall*)(void* db, void* edx, const Key* key, bool permanent);
BanFn g_ban = nullptr;

void __fastcall BanAsset(void* db, void* edx, const Key* key, bool permanent)
{
    void* manager = key && key->group == kPlantGroup && g_speciesManager ? g_speciesManager() : nullptr;
    if (manager && g_plantProfile) {
        Key plant{key->instance, kPlantType, kPlantGroup};
        void* profile = g_plantProfile(manager, nullptr, &plant);
        uint32_t size = 0;
        if (profile && ReadMem(reinterpret_cast<uintptr_t>(profile) + kPlantSize, &size, 4) && size)
            if (FILE* f = _wfopen(DeletedFile().c_str(), L"a")) {
                fprintf(f, "%08x %08x\n", key->instance, size);
                fclose(f);
            }
    }
    g_ban(db, edx, key, permanent);
}

using PickFn = void(__stdcall*)(KeyVec* in, int perClass, int altCount, int mode, char flag, KeyVec* out);
PickFn g_pick = nullptr;

void __stdcall PickPlanetPlants(KeyVec* in, int perClass, int altCount, int mode, char flag, KeyVec* out)
{
    g_pick(in, perClass, altCount, mode, flag, out);
    EnterCriticalSection(&g_lock);
    Wanted wanted = g_plants;
    LeaveCriticalSection(&g_lock);
    if (!wanted.Any() || !out || !out->begin)
        return;
    // the wanted plants the game knows, by size, each in a random order
    std::vector<std::pair<uint32_t, std::vector<Key>>> bySize;
    int uneatable = 0, unbuilt = 0;
    FindBaker();
    for (uint32_t id : WantedIds(wanted, kPlantGroup)) {
        Key k{id, kPlantType, kPlantGroup};
        uint32_t size = PlantSize(k);
        if (!size)
            continue;
        int fruit = 0;
        if (!wanted.anyFruit && !CreaturesCanEat(k, &fruit)) {  // herbivores would find nothing to eat on it
            static std::set<uint32_t> told;
            if (told.insert(id).second)
                Log("planets: plant 0x%08x left out: creatures can't eat from it (%d fruit)", id, fruit);
            ++uneatable;
            continue;
        }
        if (!PlantBuilt(id)) {  // it wouldn't show on this planet: the game's plant stays
            ++unbuilt;
            continue;
        }
        auto it = std::find_if(bySize.begin(), bySize.end(), [&](auto& e) { return e.first == size; });
        if (it == bySize.end())
            bySize.push_back({size, {}}), it = bySize.end() - 1;
        it->second.push_back(k);
    }
    for (auto& [size, keys] : bySize)
        for (size_t i = keys.size(); i > 1; --i)
            std::swap(keys[i - 1], keys[Random(uint32_t(i))]);
    std::vector<size_t> used(bySize.size(), 0);
    int changed = 0, total = 0;
    for (Key* k = out->begin; k < out->end; ++k, ++total) {
        uint32_t size = PlantSize(*k);
        for (size_t s = 0; s < bySize.size(); ++s)
            if (bySize[s].first == size) {
                const std::vector<Key>& keys = bySize[s].second;
                *k = keys[used[s]++ % keys.size()];
                ++changed;
                break;
            }
    }
    size_t known = 0;
    for (auto& e : bySize)
        known += e.second.size();
    Log("planets: plants for a planet: %d of the game's %d replaced by %s (%u of them known to the game, %d left out "
        "for want of fruit, %d for want of models)",
        changed, total, wanted.mine ? "the player's own" : "the chosen ones", unsigned(known), uneatable, unbuilt);
}

// ---- creatures ----

using FindFn = void(__fastcall*)(void* db, void* edx, KeyVec* keys, int maxCount, void* constraints);
using FindByTemplateFn = void(__fastcall*)(void* db, void* edx, KeyVec* keys, int maxCount, const Key* templ,
                                           void* constraints);
FindFn g_find = nullptr;
FindByTemplateFn g_findByTemplate = nullptr;
using DbFn = void*(__cdecl*)();
DbFn g_db = nullptr;
bool g_dbHooked = false;
std::set<uint32_t> g_creatureIds;  // while a creature ask runs: the wanted ones
bool g_inCreatureAsk = false;
int g_preferred = 0, g_asks = 0;

// After the game's own ask filled `keys`: ask for everything that fits (`again`), and put a wanted one first.
template <typename Again>
void Prefer(KeyVec* keys, Again again)
{
    std::vector<Key> picked(keys->begin, keys->end);
    keys->end = keys->begin;
    again();
    std::vector<Key> wanted;
    for (Key* k = keys->begin; k < keys->end; ++k)
        if (g_creatureIds.count(k->instance))
            wanted.push_back(*k);
    std::vector<Key> result;
    if (!wanted.empty()) {
        result.push_back(wanted[Random(uint32_t(wanted.size()))]);
        ++g_preferred;
    }
    for (const Key& k : picked)
        if (result.empty() || k.instance != result[0].instance)
            result.push_back(k);
    size_t room = size_t(keys->capacity - keys->begin);
    if (result.size() > room)
        result.resize(room);
    std::copy(result.begin(), result.end(), keys->begin);
    keys->end = keys->begin + result.size();
}

void __fastcall Find(void* db, void* edx, KeyVec* keys, int maxCount, void* constraints)
{
    g_find(db, edx, keys, maxCount, constraints);
    if (g_inCreatureAsk && keys)
        Prefer(keys, [&] { g_find(db, edx, keys, kAllMatches, constraints); });
}

void __fastcall FindByTemplate(void* db, void* edx, KeyVec* keys, int maxCount, const Key* templ, void* constraints)
{
    g_findByTemplate(db, edx, keys, maxCount, templ, constraints);
    if (g_inCreatureAsk && keys)
        Prefer(keys, [&] { g_findByTemplate(db, edx, keys, kAllMatches, templ, constraints); });
}

// The template database's two asks, hooked in its vtable once it exists (on the main thread, from the first
// creature ask).
void HookDatabase()
{
    void* db = g_db ? g_db() : nullptr;
    if (g_dbHooked || !db)
        return;
    g_dbHooked = true;
    void** vtable = *static_cast<void***>(db);
    DWORD old = 0;
    if (!VirtualProtect(&vtable[9], 7 * sizeof(void*), PAGE_EXECUTE_READWRITE, &old)) {
        Log("planets: the template database's vtable can't be written; creatures stay the game's choice");
        return;
    }
    g_find = reinterpret_cast<FindFn>(vtable[9]);
    g_findByTemplate = reinterpret_cast<FindByTemplateFn>(vtable[15]);
    vtable[9] = reinterpret_cast<void*>(&Find);
    vtable[15] = reinterpret_cast<void*>(&FindByTemplate);
    VirtualProtect(&vtable[9], 7 * sizeof(void*), old, &old);
    Log("planets: the template database's asks hooked (vtable slots 9 and 15)");
}

using MatchFn = int(__cdecl*)(void* out, void* record, int maxCount, void* summary, unsigned char useAll,
                              void* constraints);
MatchFn g_match = nullptr;
DWORD g_lastAsk = 0;

int __cdecl GetMatchingCreatureProfiles(void* out, void* record, int maxCount, void* summary, unsigned char useAll,
                                        void* constraints)
{
    EnterCriticalSection(&g_lock);
    Wanted wanted = g_creatures;
    LeaveCriticalSection(&g_lock);
    if (!wanted.Any())
        return g_match(out, record, maxCount, summary, useAll, constraints);
    HookDatabase();
    DWORD now = GetTickCount();
    if (now - g_lastAsk > 5000) {  // a new burst of asks: the wanted ones read again, the counts start over
        g_creatureIds = WantedIds(wanted, kCreatureGroup);
        g_preferred = g_asks = 0;
    }
    g_lastAsk = now;
    g_inCreatureAsk = g_find != nullptr;
    int n = g_match(out, record, maxCount, summary, useAll, constraints);
    g_inCreatureAsk = false;
    ++g_asks;
    if (g_asks == 1 || g_asks % 200 == 0)
        Log("planets: creatures: %d of %d roles asked so far got %s", g_preferred, g_asks,
            wanted.mine ? "one of the player's own" : "a chosen one");
    return n;
}

void Install()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    InitializeCriticalSection(&g_lock);
    g_plantManager = reinterpret_cast<PlantManagerFn>(FindFunction("SP::PlantSpeciesManager"));
    g_lookup = reinterpret_cast<LookupFn>(FindFunction("@FUN_00b90410@12"));
    g_db = reinterpret_cast<DbFn>(FindFunction("SP::ObjectTemplateDB"));
    if (!g_plantManager || !g_lookup ||
        !HookFunction("planets", "SP::PickPlanetPlants", nullptr, reinterpret_cast<void*>(&PickPlanetPlants),
                      reinterpret_cast<void**>(&g_pick)))
        Log("planets: plants can't be chosen in this build (a function is missing)");
    if (!g_db || !HookFunction("planets", "SP::cSPEditorSpeciesManager::GetMatchingCreatureProfiles", nullptr,
                               reinterpret_cast<void*>(&GetMatchingCreatureProfiles),
                               reinterpret_cast<void**>(&g_match)))
        Log("planets: creatures can't be chosen in this build (a function is missing)");
}

// "mine", a list of ids, or nil, at index `at`: into `w`. False with a Lua error message on the stack otherwise.
bool ReadWanted(lua_State* L, int at, const char* what, Wanted& w)
{
    w = Wanted();
    if (lua_isnil(L, at))
        return true;
    if (lua_isstring(L, at) && !lua_isnumber(L, at)) {
        if (std::string(lua_tostring(L, at)) == "mine") {
            w.mine = true;
            return true;
        }
    } else if (lua_istable(L, at)) {
        int n = lua_objlen(L, at);
        for (int i = 1; i <= n; ++i) {
            lua_rawgeti(L, at, i);
            if (!lua_isnumber(L, -1)) {
                lua_pop(L, 1);
                lua_pushfstring(L, "planets.populate: %s[%d] isn't a creation id (a number)", what, i);
                return false;
            }
            w.ids.insert(uint32_t(lua_tonumber(L, -1)));
            lua_pop(L, 1);
        }
        return true;
    }
    lua_pushfstring(L, "planets.populate: %s must be \"mine\", a list of creation ids, or nil", what);
    return false;
}

std::string Describe(const Wanted& w)
{
    if (w.mine)
        return "the player's own";
    if (w.ids.empty())
        return "the game's choice";
    return std::to_string(w.ids.size()) + " chosen";
}

int PlanetsPopulate(lua_State* L)
{
    Wanted plants, creatures;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua_getfield(L, 1, "plants");
        bool ok = ReadWanted(L, lua_gettop(L), "plants", plants);
        if (!ok)
            lua_error(L);
        lua_pop(L, 1);
        lua_getfield(L, 1, "fruit");
        if (!lua_isnil(L, -1)) {
            const char* f = lua_tostring(L, -1);
            if (!f || (strcmp(f, "needed") != 0 && strcmp(f, "any") != 0))
                luaL_error(L, "planets.populate: fruit must be \"needed\" or \"any\"");
            plants.anyFruit = strcmp(f, "any") == 0;
        }
        lua_pop(L, 1);
        lua_getfield(L, 1, "creatures");
        ok = ReadWanted(L, lua_gettop(L), "creatures", creatures);
        if (!ok)
            lua_error(L);
        lua_pop(L, 1);
    }
    std::string mod = ScriptMod(L);
    EnterCriticalSection(&g_lock);
    g_plants = plants;
    g_creatures = creatures;
    g_owner = plants.Any() || creatures.Any() ? mod : "";
    LeaveCriticalSection(&g_lock);
    Log("planets: %s: plants: %s; creatures: %s (for planets set up from now on)", mod.c_str(),
        Describe(plants).c_str(), Describe(creatures).c_str());
    return 0;
}

void PushIds(lua_State* L, const std::vector<uint32_t>& ids)
{
    lua_createtable(L, int(ids.size()), 0);
    for (size_t i = 0; i < ids.size(); ++i) {
        lua_pushnumber(L, double(ids[i]));
        lua_rawseti(L, -2, int(i + 1));
    }
}

int PlanetsReplaceDeletedPlants(lua_State* L)
{
    if (!g_standInsHooked && g_lookup && g_plantManager) {
        g_standInsHooked = HookFunction("planets (deleted plants)", "@FUN_00b90410@12", nullptr,
                                        reinterpret_cast<void*>(&LookupPlant), reinterpret_cast<void**>(&g_lookup));
        FindBaker();
        g_speciesManager = reinterpret_cast<SpeciesManagerFn>(FindFunction("SP::EditorSpeciesManager"));
        g_plantProfile = reinterpret_cast<PlantProfileFn>(FindFunction("SP::cSPEditorSpeciesManager::GetPlantProfile"));
        if (!g_standInsHooked)
            Log("planets: a planet with a deleted plant can't be given another in this build");
        else if (!HookFunction("planets (deleted plants)", "SP::cSPObjectTemplateDB::BanAsset", nullptr,
                               reinterpret_cast<void*>(&BanAsset), reinterpret_cast<void**>(&g_ban)))
            Log("planets: a deleted plant's size can't be kept in this build; any size stands in for it");
    }
    lua_pushboolean(L, g_standInsHooked);
    return 1;
}

int PlanetsBuildPlants(lua_State* L)
{
    FindBaker();
    EnterCriticalSection(&g_lock);
    std::set<uint32_t> ids = g_plants.ids;
    LeaveCriticalSection(&g_lock);
    for (uint32_t id : Mine(kPlantGroup))
        ids.insert(id);
    int left = 0;
    for (uint32_t id : ids)
        left += !PlantBuilt(id);
    lua_pushnumber(L, left);
    return 1;
}

int PlanetsMine(lua_State* L)
{
    lua_createtable(L, 0, 2);
    PushIds(L, Mine(kPlantGroup));
    lua_setfield(L, -2, "plants");
    PushIds(L, Mine(kCreatureGroup));
    lua_setfield(L, -2, "creatures");
    return 1;
}

}  // namespace

void ForgetPopulate(const std::string& folder)
{
    EnterCriticalSection(&g_lock);
    bool mine = !g_owner.empty() && g_owner == folder;
    if (mine) {
        g_plants = Wanted();
        g_creatures = Wanted();
        g_owner.clear();
    }
    LeaveCriticalSection(&g_lock);
    if (mine)
        Log("planets: %s turned off: plants and creatures are the game's choice again", folder.c_str());
}

void RegisterPlanets(lua_State* L)
{
    Install();
    lua_newtable(L);
    lua_pushcfunction(L, PlanetsPopulate, "populate");
    lua_setfield(L, -2, "populate");
    lua_pushcfunction(L, PlanetsBuildPlants, "buildPlants");
    lua_setfield(L, -2, "buildPlants");
    lua_pushcfunction(L, PlanetsMine, "mine");
    lua_setfield(L, -2, "mine");
    lua_pushcfunction(L, PlanetsReplaceDeletedPlants, "replaceDeletedPlants");
    lua_setfield(L, -2, "replaceDeletedPlants");
    lua_setglobal(L, "planets");
}

}  // namespace ribosome

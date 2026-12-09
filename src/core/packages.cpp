// Packages: <ribosome>\packages\*.package and each mod's packages\*.package, registered with the game's resource
// manager above everything it has (the game's packages, the graphics cache, the player's saves), so what they
// hold replaces the game's resources with the same keys: models, textures, property lists.
//
// As the game opens a package (`anonymous namespace'::RegisterPackages, 0x006872f0): 0x388 bytes from
// EA::Allocator::ZoneObject::operator new, the EA::ResourceMan::DatabasePackedFile constructor (this, 0, 0), a
// reference (the interface at +4, its slot 0), then its slot 1 (initialise), slot 11 (+0x2c, the file's path) and
// slot 6 (+0x18, open: 1 to read, 6, 0). The manager's slot 20 (+0x50) is RegisterDatabase(add, database, priority);
// the game's save areas, the graphics cache among them, register at 1000.
//
// A package's priority isn't enough for what the game makes itself: a creation baked while it runs (the player's
// own species is rebaked as the creature stage starts) goes straight to whatever asked for it, and is written to
// the graphics cache with the manager's slot 8 (+0x20), WriteResource(resource, data, database, factory, key).
// So when the game writes a resource whose key (+8: instance, type, group) one of these packages holds, the same
// object is then reloaded in place with slot 6 (+0x18), ReloadResource(key, resource, data, database, factory),
// which reads the highest database: the package. Slot 27 (+0x6c), CacheResource(resource, bool), keeps resources
// in memory for later lookups; it doesn't keep the game's copy of a replaced key either.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "core.h"

namespace ribosome {

namespace {

constexpr uint32_t kPackageSize = 0x388;
constexpr int kPriority = 1000000;

template <class R, class... A> R Slot(void* obj, int slot, A... args)
{
    void** vtbl = *static_cast<void***>(obj);
    return reinterpret_cast<R(__fastcall*)(void*, void*, A...)>(vtbl[slot])(obj, nullptr, args...);
}

uintptr_t Checked(const char* name, const char* declaration = nullptr)
{
    uintptr_t a = FindFunction(name, declaration);
    return a && VerifyFunction(name, a) ? Live(a) : 0;
}

void Files(const std::wstring& dir, std::vector<std::wstring>& out)
{
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW((dir + L"*.package").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            out.push_back(dir + f.cFileName);
    } while (FindNextFileW(h, &f));
    FindClose(h);
}

using KeyTuple = std::tuple<uint32_t, uint32_t, uint32_t>;  // instance, type, group
std::set<KeyTuple> g_replaced;

// What the game bakes for a creation while it runs: its models, its textures and its skeleton. Only these need more
// than the package's priority; anything else (a creation's name, picture and summary) the game must be left to keep
// in memory, or it asks for it without end.
bool Baked(uint32_t type)
{
    return type == 0x00e6bce5 || type == 0x2f4e681c || type == 0x0f43029a;
}

// The keys in a DBPF 2.0 package's index (header: entries at 0x24, index offset at 0x40; the index starts with
// flags saying which of type, group and instance-high are the same for every entry, then those, then per entry
// the rest of type, group, instance-high, instance, then offset, sizes and flags, 16 bytes).
void ReadKeys(const std::wstring& path)
{
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f)
        return;
    uint32_t h[24] = {};
    if (fread(h, 4, 24, f) == 24 && h[0] == 0x46504244 /* DBPF */ && h[1] == 2) {
        uint32_t count = h[0x24 / 4], at = h[0x40 / 4];
        fseek(f, long(at), SEEK_SET);
        uint32_t flags = 0, fixed[3] = {};
        fread(&flags, 4, 1, f);
        for (int k = 0; k < 3; ++k)
            if (flags & (1u << k))
                fread(&fixed[k], 4, 1, f);
        for (uint32_t i = 0; i < count; ++i) {
            uint32_t v[3];
            for (int k = 0; k < 3; ++k)
                if (flags & (1u << k))
                    v[k] = fixed[k];
                else if (fread(&v[k], 4, 1, f) != 1)
                    break;
            uint32_t instance = 0, rest[4];
            if (fread(&instance, 4, 1, f) != 1 || fread(rest, 4, 4, f) != 4)
                break;
            if (Baked(v[0]))
                g_replaced.insert({instance, v[0], v[1]});
        }
    }
    fclose(f);
}

using CacheFn = bool(__fastcall*)(void* mgr, void* edx, void* resource, bool keep);
CacheFn g_cacheResource = nullptr;

bool __fastcall CacheResource(void* mgr, void* edx, void* resource, bool keep)
{
    if (resource) {
        const uint32_t* k = reinterpret_cast<const uint32_t*>(static_cast<char*>(resource) + 8);
        if (g_replaced.count({k[0], k[1], k[2]})) {
            static int logged = 0;
            if (logged++ < 20)
                Log("packages: the game's own 0x%08x!0x%08x.0x%08x isn't kept; a package replaces it", k[2], k[0], k[1]);
            return true;
        }
    }
    return g_cacheResource(mgr, edx, resource, keep);
}

using WriteFn = bool(__fastcall*)(void* mgr, void* edx, void* resource, void* data, void* db, void* factory,
                                  const void* key);
using ReloadFn = bool(__fastcall*)(void* mgr, void* edx, const void* key, void* resource, void* data, void* db,
                                   void* factory);
WriteFn g_writeResource = nullptr;

bool __fastcall WriteResource(void* mgr, void* edx, void* resource, void* data, void* db, void* factory, const void* key)
{
    bool ok = g_writeResource(mgr, edx, resource, data, db, factory, key);
    if (resource) {
        const uint32_t* k = reinterpret_cast<const uint32_t*>(static_cast<char*>(resource) + 8);
        if (g_replaced.count({k[0], k[1], k[2]})) {
            uint32_t copy[3] = {k[0], k[1], k[2]};
            auto reload = reinterpret_cast<ReloadFn>((*static_cast<void***>(mgr))[6]);
            bool again = reload(mgr, nullptr, copy, resource, nullptr, nullptr, nullptr);
            Log("packages: the game baked 0x%08x!0x%08x.0x%08x; %s", copy[2], copy[0], copy[1],
                again ? "reloaded from the package" : "the reload from the package failed");
        }
    }
    return ok;
}

bool PatchSlot(void** vtbl, int slot, void* hook, void** saveTo)
{
    if (vtbl[slot] == hook)
        return true;
    DWORD old;
    if (!VirtualProtect(&vtbl[slot], sizeof(void*), PAGE_READWRITE, &old))
        return false;
    *saveTo = vtbl[slot];
    vtbl[slot] = hook;
    VirtualProtect(&vtbl[slot], sizeof(void*), old, &old);
    return true;
}

void HookCache(void* mgr)
{
    void** vtbl = *static_cast<void***>(mgr);
    bool ok = PatchSlot(vtbl, 27, reinterpret_cast<void*>(&CacheResource), reinterpret_cast<void**>(&g_cacheResource)) &&
              PatchSlot(vtbl, 8, reinterpret_cast<void*>(&WriteResource), reinterpret_cast<void**>(&g_writeResource));
    Log("packages: %u keys replaced%s", unsigned(g_replaced.size()),
        ok ? "; the game's own bakes of them are replaced as they're written" : "; the manager couldn't be hooked");
}

void* g_manager = nullptr;
std::set<void*> g_reloaded;  // resources already reloaded from a package

}  // namespace

// Twice a second: each replaced key's resource that the manager has loaded (slot 5, GetLoadedResource(key, &res),
// with a reference the caller releases: Resource slot 1) and that isn't the package's yet is reloaded in place
// (slot 6). This is what catches the game's own bakes: they don't pass through slots 8 or 27.
void CheckPackages()
{
    static DWORD last = 0;
    DWORD now = GetTickCount();
    if (!g_manager || g_replaced.empty() || now - last < 500)
        return;
    last = now;
    void** vtbl = *static_cast<void***>(g_manager);
    using LoadedFn = bool(__fastcall*)(void*, void*, const void*, void**);
    auto loaded = reinterpret_cast<LoadedFn>(vtbl[5]);
    auto reload = reinterpret_cast<ReloadFn>(vtbl[6]);
    for (const KeyTuple& t : g_replaced) {
        uint32_t key[3] = {std::get<0>(t), std::get<1>(t), std::get<2>(t)};
        void* res = nullptr;
        if (!loaded(g_manager, nullptr, key, &res) || !res)
            continue;
        if (g_reloaded.insert(res).second) {
            bool ok = reload(g_manager, nullptr, key, res, nullptr, nullptr, nullptr);
            Log("packages: 0x%08x!0x%08x.0x%08x was loaded from elsewhere; %s", key[2], key[0], key[1],
                ok ? "reloaded from the package" : "the reload from the package failed");
        }
        Slot<int>(res, 1);  // Release: GetLoadedResource's reference
    }
}

void LoadPackages()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    std::vector<std::wstring> files;
    Files(HomeDir() + L"packages\\", files);
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW((HomeDir() + L"mods\\*").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != L'.')
                Files(HomeDir() + L"mods\\" + f.cFileName + L"\\packages\\", files);
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    if (files.empty())
        return;
    using NewFn = void*(__cdecl*)(uint32_t, const char*, int, int, const char*, int);
    using CtorFn = void*(__fastcall*)(void*, void*, int, int);
    using ManagerFn = void*(__cdecl*)();
    auto alloc = reinterpret_cast<NewFn>(Checked("EA::Allocator::ZoneObject::operator new",
        "public: static void * __cdecl EA::Allocator::ZoneObject::operator new(unsigned int, char const *, int, int, char const *, int)"));
    auto ctor = reinterpret_cast<CtorFn>(Checked("EA::ResourceMan::DatabasePackedFile::DatabasePackedFile"));
    auto manager = reinterpret_cast<ManagerFn>(Checked("EA::ResourceMan::GetManager"));
    if (!alloc || !ctor || !manager) {
        Log("packages: this build's package functions weren't found; %u packages not loaded", unsigned(files.size()));
        return;
    }
    void* mgr = manager();
    if (!mgr) {
        Log("packages: no resource manager yet; not loaded");
        return;
    }
    static const char kName[] = "Ribosome/DatabasePackedFile";
    for (const std::wstring& path : files) {
        void* db = alloc(kPackageSize, kName, 0, 0, nullptr, 0);
        if (!db)
            continue;
        ctor(db, nullptr, 0, 0);
        void* ref = static_cast<char*>(db) + 4;
        Slot<int>(ref, 0);  // our reference: the package stays for the game's lifetime
        Slot<int>(db, 1);
        Slot<int>(db, 11, path.c_str());
        if (!Slot<bool>(db, 6, 1, 6, 0)) {
            Log("packages: %s can't be opened", Utf8(path).c_str());
            Slot<int>(db, 2);
            continue;
        }
        bool registered = Slot<bool>(mgr, 20, true, db, kPriority);
        if (registered)
            ReadKeys(path);
        Log("packages: %s %s", Utf8(path).c_str(), registered ? "loaded, above the game's own resources" : "not taken by the resource manager");
    }
    if (!g_replaced.empty()) {
        HookCache(mgr);
        g_manager = mgr;
    }
}

}  // namespace ribosome

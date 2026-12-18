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
#include "flora_build.h"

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

void ReadKeys(const std::wstring& path)
{
    for (const PackageKey& k : PackageKeys(path))
        if (Baked(k.type))
            g_replaced.insert({k.instance, k.type, k.group});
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

// The flora editor's package (src/flora): built from the game's own packages when the flora-editor mod is installed,
// kept in <ribosome>\cache\, and built again when the game's packages or the build change. Nothing of the game's
// ships with Ribosome.
// Whether the mod in this folder of mods/ is loaded: a clean manifest, and turned on in settings.luau. The scripts
// have started by now (ribosome_start), so InstalledMods() is complete.
static bool ModOn(const std::wstring& folder)
{
    std::string name = Utf8(folder);
    for (const InstalledMod& m : InstalledMods())
        if (m.folder == name)
            return m.settings.enabled;
    return false;
}

static void AddFloraPackage(std::vector<std::wstring>& files)
{
    if (!ModOn(L"flora-editor"))
        return;
    wchar_t exe[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring data(exe, n);
    for (int up = 0; up < 2; ++up)  // <Spore>\SporeBin\SporeApp.exe -> <Spore>\Data
        data.resize(data.find_last_of(L"\\/") == std::wstring::npos ? 0 : data.find_last_of(L"\\/"));
    std::wstring adventures = data + L"\\DataEP1\\";  // Galactic Adventures'
    data += L"\\Data\\";
    auto wide = [](const char* s) { return std::wstring(s, s + strlen(s)); };
    char stamp[512];
    int len = snprintf(stamp, sizeof stamp, "flora build %d", flora::kBuildVersion);
    for (const char* name : {"PatchData.package", "Spore_Game.package", "Spore_Graphics.package", "Spore_Content.package"}) {
        WIN32_FILE_ATTRIBUTE_DATA a;
        if (!GetFileAttributesExW((data + wide(name)).c_str(), GetFileExInfoStandard, &a)) {
            Log("flora: the game's %s isn't in %s; the flora editor has no package", name, Utf8(data).c_str());
            return;
        }
        len += snprintf(stamp + len, sizeof stamp - len, "; %s %lu %lu %lu", name, a.nFileSizeLow,
                        a.ftLastWriteTime.dwHighDateTime, a.ftLastWriteTime.dwLowDateTime);
    }
    const char* const kAdventures = "Spore_EP1_Data.package";
    WIN32_FILE_ATTRIBUTE_DATA ep1;
    if (GetFileAttributesExW((adventures + wide(kAdventures)).c_str(), GetFileExInfoStandard, &ep1))
        len += snprintf(stamp + len, sizeof stamp - len, "; %s %lu %lu %lu", kAdventures, ep1.nFileSizeLow,
                        ep1.ftLastWriteTime.dwHighDateTime, ep1.ftLastWriteTime.dwLowDateTime);
    std::wstring dir = HomeDir() + L"cache\\", pkg = dir + L"flora.package", stampFile = dir + L"flora.stamp";
    CreateDirectoryW(dir.c_str(), nullptr);
    char old[512] = {};
    if (FILE* f = _wfopen(stampFile.c_str(), L"rb")) {
        fread(old, 1, sizeof old - 1, f);
        fclose(f);
    }
    if (!strcmp(old, stamp) && GetFileAttributesW(pkg.c_str()) != INVALID_FILE_ATTRIBUTES) {
        files.push_back(pkg);
        return;
    }
    DWORD t0 = GetTickCount();
    std::vector<uint8_t> bytes = flora::Build([&](const char* name) {
                                                  return _wfopen(((strcmp(name, kAdventures) ? data : adventures) + wide(name)).c_str(), L"rb");
                                              },
                                              [](const std::string& line) { Log("flora: %s", line.c_str()); });
    if (bytes.empty())
        return;
    std::wstring tmp = pkg + L".tmp";
    FILE* f = _wfopen(tmp.c_str(), L"wb");
    bool ok = f && fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    if (f)
        ok = fclose(f) == 0 && ok;
    if (!ok || !MoveFileExW(tmp.c_str(), pkg.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        Log("flora: %s couldn't be written", Utf8(pkg).c_str());
        DeleteFileW(tmp.c_str());
        return;
    }
    if (FILE* s = _wfopen(stampFile.c_str(), L"wb")) {
        fwrite(stamp, 1, strlen(stamp), s);
        fclose(s);
    }
    Log("flora: built %s from the game's packages (%u KB) in %lu ms", Utf8(pkg).c_str(), unsigned(bytes.size() / 1024),
        GetTickCount() - t0);
    files.push_back(pkg);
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
            if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != L'.') {
                std::wstring dir = HomeDir() + L"mods\\" + f.cFileName + L"\\packages\\";
                if (ModOn(f.cFileName))
                    Files(dir, files);
                else if (GetFileAttributesW(dir.c_str()) != INVALID_FILE_ATTRIBUTES)
                    Log("packages: %s is off or not loaded; its packages are not loaded", Utf8(f.cFileName).c_str());
            }
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    AddFloraPackage(files);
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

// The keys in a DBPF 2.0 or 3.0 package's index (the player's saves are 3.0, the same index; header: entries at 0x24, index offset at 0x40; the index starts with
// flags saying which of type, group and instance-high are the same for every entry, then those, then per entry
// the rest of type, group, instance-high, instance, then offset, sizes and flags, 16 bytes).
std::vector<PackageKey> PackageKeys(const std::wstring& path)
{
    // the game keeps its own packages open (EditorSaves.package for writing): opened sharing both
    std::vector<PackageKey> keys;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return keys;
    auto read = [&](void* out, DWORD n) {
        DWORD got = 0;
        return ReadFile(h, out, n, &got, nullptr) && got == n;
    };
    uint32_t head[24] = {};
    if (read(head, sizeof head) && head[0] == 0x46504244 /* DBPF */ && (head[1] == 2 || head[1] == 3)) {
        uint32_t count = head[0x24 / 4], at = head[0x40 / 4];
        SetFilePointer(h, LONG(at), nullptr, FILE_BEGIN);
        uint32_t flags = 0, fixed[3] = {};
        read(&flags, 4);
        for (int k = 0; k < 3; ++k)
            if (flags & (1u << k))
                read(&fixed[k], 4);
        for (uint32_t i = 0; i < count; ++i) {
            uint32_t v[3];
            bool ok = true;
            for (int k = 0; k < 3 && ok; ++k)
                if (flags & (1u << k))
                    v[k] = fixed[k];
                else
                    ok = read(&v[k], 4);
            uint32_t instance = 0, rest[4];
            if (!ok || !read(&instance, 4) || !read(rest, sizeof rest))
                break;
            keys.push_back({instance, v[0], v[1]});
        }
    }
    CloseHandle(h);
    return keys;
}

// RefPack, the packages' compression (tools/rig/dbpf.py). False when the data is damaged.
static bool RefPack(const std::vector<uint8_t>& d, std::vector<uint8_t>& out)
{
    if (d.size() < 5)
        return false;
    size_t o = 2;
    uint8_t flags = d[0];
    if (flags & 1)
        o += (flags & 0x80) ? 4 : 3;
    int n = (flags & 0x80) ? 4 : 3;
    if (o + n > d.size())
        return false;
    size_t size = 0;
    for (int k = 0; k < n; ++k)
        size = size << 8 | d[o + k];
    o += n;
    out.clear();
    out.reserve(size);
    for (;;) {
        if (o + 4 > d.size() + 3)
            return false;
        uint8_t b0 = d[o];
        size_t lit, cnt, dist;
        auto at = [&](size_t k) { return o + k < d.size() ? d[o + k] : uint8_t(0); };
        if (b0 < 0x80) {
            lit = b0 & 3, cnt = ((b0 >> 2) & 7) + 3, dist = ((b0 & 0x60) << 3) + at(1) + 1;
            o += 2;
        } else if (b0 < 0xc0) {
            lit = at(1) >> 6, cnt = (b0 & 0x3f) + 4, dist = ((at(1) & 0x3f) << 8) + at(2) + 1;
            o += 3;
        } else if (b0 < 0xe0) {
            lit = b0 & 3, cnt = ((b0 & 0x0c) << 6) + at(3) + 5, dist = ((b0 & 0x10) << 12) + (at(1) << 8) + at(2) + 1;
            o += 4;
        } else if (b0 < 0xfc) {
            lit = ((b0 & 0x1f) << 2) + 4, cnt = 0, dist = 0;
            o += 1;
        } else {
            o += 1;
            lit = b0 & 3;
            if (o + lit > d.size())
                return false;
            out.insert(out.end(), d.begin() + o, d.begin() + o + lit);
            break;
        }
        if (o + lit > d.size())
            return false;
        out.insert(out.end(), d.begin() + o, d.begin() + o + lit);
        o += lit;
        if (dist > out.size() || out.size() + cnt > size)
            return false;
        for (size_t k = 0; k < cnt; ++k)
            out.push_back(out[out.size() - dist]);
    }
    return out.size() == size;
}

bool ReadPackageFile(const std::wstring& path, uint32_t group, uint32_t instance, uint32_t type,
                     std::vector<uint8_t>& out, std::string& error)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return error = "can't open the package", false;
    auto read = [&](void* p, DWORD n) {
        DWORD got = 0;
        return ReadFile(h, p, n, &got, nullptr) && got == n;
    };
    uint32_t head[24] = {}, found[4] = {};  // offset, size (high bit: compressed or not), memory size, flags
    bool have = false;
    if (read(head, sizeof head) && head[0] == 0x46504244 /* DBPF */ && (head[1] == 2 || head[1] == 3)) {
        uint32_t count = head[0x24 / 4], at = head[0x40 / 4], flags = 0, fixed[3] = {};
        SetFilePointer(h, LONG(at), nullptr, FILE_BEGIN);
        read(&flags, 4);
        for (int k = 0; k < 3; ++k)
            if (flags & (1u << k))
                read(&fixed[k], 4);
        for (uint32_t i = 0; i < count && !have; ++i) {
            uint32_t v[3], inst = 0, rest[4];
            bool ok = true;
            for (int k = 0; k < 3 && ok; ++k)
                if (flags & (1u << k))
                    v[k] = fixed[k];
                else
                    ok = read(&v[k], 4);
            if (!ok || !read(&inst, 4) || !read(rest, sizeof rest))
                break;
            if (v[0] == type && v[1] == group && inst == instance) {
                memcpy(found, rest, sizeof found);
                have = true;
            }
        }
    }
    bool ok = false;
    uint32_t size = found[1] & 0x7fffffff;
    if (!have) {
        error = "the package doesn't have it";
    } else if (size > (64u << 20) || found[2] > (64u << 20)) {
        error = "it's too big";
    } else {
        std::vector<uint8_t> raw(size);
        SetFilePointer(h, LONG(found[0]), nullptr, FILE_BEGIN);
        if (!read(raw.data(), size))
            error = "it can't be read";
        else if ((found[3] & 0xffff) == 0xffff)
            ok = RefPack(raw, out) || (error = "its compressed data is damaged", false);
        else
            out.swap(raw), ok = true;
    }
    CloseHandle(h);
    return ok;
}

}  // namespace ribosome

// Packages: <ribosome>\packages\*.package and each mod's packages\*.package, registered with the game's resource
// manager above everything it has (the game's packages, the graphics cache, the player's saves), so what they
// hold replaces the game's resources with the same keys: models, textures, property lists.
//
// As the game opens a package (`anonymous namespace'::RegisterPackages, 0x006872f0): 0x388 bytes from
// EA::Allocator::ZoneObject::operator new, the EA::ResourceMan::DatabasePackedFile constructor (this, 0, 0), a
// reference (the interface at +4, its slot 0), then its slot 1 (initialise), slot 11 (+0x2c, the file's path) and
// slot 6 (+0x18, open: 1 to read, 6, 0). The manager's slot 20 (+0x50) is RegisterDatabase(add, database, priority);
// the game's save areas, the graphics cache among them, register at 1000.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>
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

}  // namespace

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
        Log("packages: %s %s", Utf8(path).c_str(), registered ? "loaded, above the game's own resources" : "not taken by the resource manager");
    }
}

}  // namespace ribosome

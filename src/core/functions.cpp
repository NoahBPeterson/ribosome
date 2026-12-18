// Game functions by name, and the shared hook service.
//
// The table (<home>\data\functions.tsv) is generated from the Spore decompilation by tools/gen_addresses.py:
// for each named function, its address in Spore and in Galactic Adventures, its size, and a fingerprint (the
// SHA-256 of its bytes with the address-holding bytes zeroed). Before Ribosome patches a function it checks that
// fingerprint against the bytes in memory, so a wrong address, a different build or another mod's patch is
// refused instead of crashing the game.
//
// Hooks: MinHook (third_party/minhook) patches each function once, to a small stub that jumps through a pointer.
// Hooks on the same function chain through that pointer: the newest runs first, and each hook's `original`
// is the next one down, ending at the game's own code. Hooks are not removed while the game runs.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>

#include <cstdio>
#include <cstring>
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "MinHook.h"
#include "core.h"

namespace ribosome {

namespace {

struct Row {
    std::string name, declaration, sha16, mask, source;
    uintptr_t address = 0;  // link-time, in this build
    uint32_t size = 0;
};

std::multimap<std::string, Row> g_table;
bool g_loaded = false;
// The same rows by address, for naming an address (crash reports): sorted once the table is loaded.
std::vector<const Row*> g_byAddress;

struct Target {
    uintptr_t live = 0;
    void* trampoline = nullptr;  // MinHook's: the game's code, moved
    void* volatile top = nullptr;  // the stub jumps here: the newest hook
    std::vector<std::string> owners;
};
std::map<uintptr_t, std::unique_ptr<Target>> g_targets;
CRITICAL_SECTION g_lock;
bool g_minhook = false;

struct Lock {
    Lock() { EnterCriticalSection(&g_lock); }
    ~Lock() { LeaveCriticalSection(&g_lock); }
};

std::vector<std::string> Split(const std::string& line, char sep)
{
    std::vector<std::string> out;
    size_t start = 0;
    for (;;) {
        size_t p = line.find(sep, start);
        out.push_back(line.substr(start, p == std::string::npos ? std::string::npos : p - start));
        if (p == std::string::npos)
            return out;
        start = p + 1;
    }
}

bool Sha256(const unsigned char* data, size_t n, unsigned char out[32])
{
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
              BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0 &&
              BCryptHashData(h, const_cast<PUCHAR>(data), (ULONG)n, 0) == 0 && BCryptFinishHash(h, out, 32, 0) == 0;
    if (h)
        BCryptDestroyHash(h);
    if (alg)
        BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

// 16 bytes of executable memory per hooked function: jmp dword ptr [&target->top]
void* MakeStub(Target* t)
{
    static unsigned char* page = nullptr;
    static size_t used = 4096;
    if (used + 16 > 4096) {
        page = static_cast<unsigned char*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!page)
            return nullptr;
        used = 0;
    }
    unsigned char* s = page + used;
    used += 16;
    s[0] = 0xFF;
    s[1] = 0x25;
    void* volatile* slot = &t->top;
    memcpy(s + 2, &slot, 4);
    FlushInstructionCache(GetCurrentProcess(), s, 16);
    return s;
}

const char* MhError(MH_STATUS s) { return MH_StatusToString(s); }

}  // namespace

bool LoadFunctionTable(const GameBuild& build)
{
    int column = strcmp(build.id, "spore-2024") == 0 ? 1 : strcmp(build.id, "ga-2024") == 0 ? 2 : 0;
    InitializeCriticalSection(&g_lock);
    if (!column) {
        Log("functions: no address table for build %s", build.id);
        return false;
    }
    std::wstring path = HomeDir() + L"data\\functions.tsv";
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) {
        Log("functions: %s is missing; hooks by name are off", Utf8(path).c_str());
        return false;
    }
    char buf[8192];
    unsigned rows = 0;
    while (fgets(buf, sizeof buf, f)) {
        if (buf[0] == '#')
            continue;
        std::string line(buf);
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
            line.pop_back();
        std::vector<std::string> c = Split(line, '\t');
        if (c.size() < 8 || c[column] == "-")
            continue;
        Row r;
        r.name = c[0];
        r.address = strtoul(c[column].c_str(), nullptr, 16);
        r.size = strtoul(c[3].c_str(), nullptr, 10);
        r.sha16 = c[4];
        r.mask = c[5];
        r.source = c[6];
        r.declaration = c[7] == "-" ? "" : c[7];
        g_table.emplace(r.name, std::move(r));
        ++rows;
    }
    fclose(f);
    for (const auto& kv : g_table)
        g_byAddress.push_back(&kv.second);
    std::sort(g_byAddress.begin(), g_byAddress.end(),
              [](const Row* a, const Row* b) { return a->address < b->address; });
    g_loaded = true;
    Log("functions: %u named functions for %s", rows, build.id);
    return true;
}

uintptr_t FindFunction(const char* name, const char* declaration)
{
    auto range = g_table.equal_range(name);
    const Row* found = nullptr;
    unsigned n = 0;
    for (auto it = range.first; it != range.second; ++it) {
        if (declaration && it->second.declaration != declaration)
            continue;
        found = &it->second;
        ++n;
    }
    if (n == 1)
        return found->address;
    if (n == 0)
        Log("functions: no function named %s%s%s", name, declaration ? " with declaration " : "", declaration ? declaration : "");
    else
        Log("functions: %u functions are named %s; give the declaration too", n, name);
    return 0;
}

uintptr_t FindFunctionOfSize(const char* name, uint32_t size)
{
    auto range = g_table.equal_range(name);
    const Row* found = nullptr;
    unsigned n = 0;
    for (auto it = range.first; it != range.second; ++it)
        if (it->second.size == size) {
            found = &it->second;
            ++n;
        }
    if (n == 1)
        return found->address;
    Log("functions: %u functions named %s are %u bytes long; one was wanted", n, name, unsigned(size));
    return 0;
}

bool VerifyFunction(const char* name, uintptr_t address, bool quiet)
{
    const Row* row = nullptr;
    auto range = g_table.equal_range(name);
    for (auto it = range.first; it != range.second; ++it)
        if (it->second.address == address)
            row = &it->second;
    if (!row) {
        Log("functions: %s at %08x is not in the table", name, (unsigned)address);
        return false;
    }
    std::vector<unsigned char> bytes(row->size);
    if (!ReadMem(Live(address), bytes.data(), bytes.size())) {
        Log("functions: %s at %08x can't be read", name, (unsigned)address);
        return false;
    }
    if (row->mask != "-")
        for (const std::string& run : Split(row->mask, ',')) {
            unsigned start = 0, len = 0;
            if (sscanf(run.c_str(), "%u+%u", &start, &len) == 2)
                for (unsigned i = start; i < start + len && i < bytes.size(); ++i)
                    bytes[i] = 0;
        }
    unsigned char digest[32];
    char hex[17];
    if (!Sha256(bytes.data(), bytes.size(), digest))
        return false;
    for (int i = 0; i < 8; ++i)
        snprintf(hex + 2 * i, 3, "%02x", digest[i]);
    if (row->sha16 != hex) {
        if (!quiet)
            Log("functions: %s at %08x does not have the expected bytes (fingerprint %s, found %s): a different build, "
            "or patched by another mod",
            name, (unsigned)address, row->sha16.c_str(), hex);
        return false;
    }
    return true;
}

void WaitForSteamStub()
{
    BYTE* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    IMAGE_NT_HEADERS* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    bool stub = false;
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        stub = stub || memcmp(sec[i].Name, ".bind", 6) == 0;
    if (!stub)
        return;
    // it decrypts from the lowest address up: the code is all there once the table's last function matches
    const char* probe = nullptr;
    uintptr_t address = 0;
    {
        Lock l;
        for (const auto& kv : g_table)
            if (kv.second.address > address) {
                address = kv.second.address;
                probe = kv.first.c_str();
            }
    }
    if (!probe)
        return;
    DWORD start = GetTickCount();
    while (!VerifyFunction(probe, address, true)) {
        if (GetTickCount() - start > 30000) {
            Log("SteamStub: the game's code is still encrypted after 30 s (%s at %08x); hooks will refuse it", probe,
                (unsigned)address);
            return;
        }
        Sleep(2);
    }
    // ... and once its pages are executable again: SteamStub writes the code into read-write pages and restores
    // their protection afterwards, and MinHook refuses to hook code on pages that aren't (MH_ERROR_NOT_EXECUTABLE;
    // seen 2026-12-03, three startup hooks lost)
    auto executable = [](uintptr_t linkTime) {
        MEMORY_BASIC_INFORMATION mbi;
        const DWORD exec = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
        return VirtualQuery(reinterpret_cast<void*>(Live(linkTime)), &mbi, sizeof mbi) && (mbi.Protect & exec);
    };
    DWORD decrypted = GetTickCount() - start;
    while (!executable(address) || !executable(kImageBase + 0x1000)) {
        if (GetTickCount() - start > 30000) {
            Log("SteamStub: the game's code is decrypted but not executable after 30 s; hooks will refuse it");
            return;
        }
        Sleep(2);
    }
    DWORD executableAfter = GetTickCount() - start - decrypted;
    if (executableAfter)
        Log("SteamStub: the game's code was decrypted after %lu ms, and executable %lu ms after that", decrypted,
            executableAfter);
    else
        Log("SteamStub: the game's code was decrypted and executable after %lu ms", decrypted);
}

const char* FunctionAt(uintptr_t address, uint32_t* offset, uintptr_t* start)
{
    auto it = std::upper_bound(g_byAddress.begin(), g_byAddress.end(), address,
                               [](uintptr_t a, const Row* r) { return a < r->address; });
    if (it == g_byAddress.begin())
        return nullptr;
    const Row* r = *(it - 1);
    if (address >= r->address + r->size)
        return nullptr;
    if (offset)
        *offset = uint32_t(address - r->address);
    if (start)
        *start = r->address;
    return r->name.c_str();
}

std::string HookOwners(uintptr_t address)
{
    if (!TryEnterCriticalSection(&g_lock))
        return "";
    std::string out;
    auto it = g_targets.find(address);
    if (it != g_targets.end())
        for (const std::string& o : it->second->owners)
            out += (out.empty() ? "" : ", ") + o;
    LeaveCriticalSection(&g_lock);
    return out;
}

bool FunctionHooked(uintptr_t address)
{
    Lock l;
    return g_targets.count(address) != 0;
}

bool HookFunction(const char* owner, const char* name, const char* declaration, void* detour, void** original)
{
    uintptr_t address = FindFunction(name, declaration);
    if (!address)
        return false;
    Lock l;
    auto it = g_targets.find(address);
    if (it == g_targets.end()) {
        if (!VerifyFunction(name, address))
            return false;
        if (!g_minhook) {
            MH_STATUS s = MH_Initialize();
            if (s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED) {
                Log("hooks: MinHook failed to start (%s)", MhError(s));
                return false;
            }
            g_minhook = true;
        }
        auto t = std::make_unique<Target>();
        t->live = Live(address);
        void* stub = MakeStub(t.get());
        if (!stub)
            return false;
        MH_STATUS s = MH_CreateHook(reinterpret_cast<void*>(t->live), stub, &t->trampoline);
        if (s != MH_OK) {
            Log("hooks: %s: MinHook can't hook it (%s)", name, MhError(s));
            return false;
        }
        t->top = t->trampoline;
        s = MH_EnableHook(reinterpret_cast<void*>(t->live));
        if (s != MH_OK) {
            Log("hooks: %s: MinHook can't enable the hook (%s)", name, MhError(s));
            MH_RemoveHook(reinterpret_cast<void*>(t->live));
            return false;
        }
        it = g_targets.emplace(address, std::move(t)).first;
    }
    Target& t = *it->second;
    *original = t.top;  // before publishing the detour, so it never runs without its original
    MemoryBarrier();
    t.top = detour;
    t.owners.push_back(owner);
    Log("hooks: %s (%08x) hooked by %s%s", name, (unsigned)address, owner,
        t.owners.size() > 1 ? ", ahead of the earlier hooks on it" : "");
    return true;
}

}  // namespace ribosome

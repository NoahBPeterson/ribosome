// version.dll proxy: the game loads this from its own folder instead of the system's version.dll.
// Every export forwards to the real system version.dll; on load it starts Ribosome's core
// (ribosome\ribosome.dll next to the game executable) on a thread of its own, so nothing heavy
// runs under the loader lock.
//
// One fix can't wait for that thread, because it must be in place before the game's entry point runs:
// the registry strings. The game reads Spore's install keys (DataDir, Locale, PlayerDir, ...) with
// RegQueryValueExW into a 0x402-wchar stack buffer, offering it 0x400 bytes, and then keeps "size - 1"
// characters where size is the byte count it got back: about twice the characters that were written,
// the rest whatever the stack held. When that tail holds a quote, the game's quote stripping cuts the drive
// letter off DataDir and the game stops with "Could not find the Data directory, we cannot run. [1004]".
// On Windows the stack there happens to be harmless; under Wine and CrossOver most launches die this way.
// So DllMain points the game's import of RegQueryValueExW at RegQueryValueExW_Padded, which after a
// successful string read zeroes the rest of the buffer the caller offered (never beyond it): the extra
// characters are then nulls, as Windows leaves them.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace {

HMODULE g_real = nullptr;

HMODULE Real()
{
    HMODULE h = g_real;
    if (!h) {
        wchar_t path[MAX_PATH];
        UINT n = GetSystemDirectoryW(path, MAX_PATH);
        if (n == 0 || n + 13 >= MAX_PATH)
            return nullptr;
        lstrcpyW(path + n, L"\\version.dll");
        h = LoadLibraryW(path);   // LoadLibrary is reference counted, so a race only adds a reference
        g_real = h;
    }
    return h;
}

FARPROC Fn(const char* name)
{
    HMODULE h = Real();
    return h ? GetProcAddress(h, name) : nullptr;
}

typedef LONG(WINAPI* RegQueryValueExWFn)(HKEY, LPCWSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
RegQueryValueExWFn g_regQuery = nullptr;
volatile LONG g_padded = 0;  // string reads padded, reported by the core (ribosome_registry_padded)

LONG WINAPI RegQueryValueExW_Padded(HKEY key, LPCWSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data,
                                    LPDWORD size)
{
    DWORD offered = (data && size) ? *size : 0;
    DWORD t = 0;
    LONG r = g_regQuery(key, name, reserved, type ? type : &t, data, size);
    DWORD got = (r == ERROR_SUCCESS && size) ? *size : 0;
    DWORD kind = type ? *type : t;
    if (r == ERROR_SUCCESS && data && (kind == REG_SZ || kind == REG_EXPAND_SZ) && got < offered) {
        ZeroMemory(data + got, offered - got);
        InterlockedIncrement(&g_padded);
    }
    return r;
}

// Points the game executable's import of advapi32!RegQueryValueExW at the wrapper. The imports are bound
// before any DLL's DllMain runs, so this is in place before the game's own code starts.
void PadRegistryStrings()
{
    BYTE* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    IMAGE_DOS_HEADER* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (!base || dos->e_magic != IMAGE_DOS_SIGNATURE)
        return;
    IMAGE_NT_HEADERS* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress)
        return;
    for (IMAGE_IMPORT_DESCRIPTOR* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress);
         d->Name; ++d) {
        if (lstrcmpiA(reinterpret_cast<const char*>(base + d->Name), "advapi32.dll") != 0 || !d->OriginalFirstThunk)
            continue;
        IMAGE_THUNK_DATA* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk);
        IMAGE_THUNK_DATA* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))
                continue;
            IMAGE_IMPORT_BY_NAME* n = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (lstrcmpA(reinterpret_cast<const char*>(n->Name), "RegQueryValueExW") != 0)
                continue;
            DWORD old;
            if (!VirtualProtect(&slots->u1.Function, sizeof slots->u1.Function, PAGE_READWRITE, &old))
                return;
            g_regQuery = reinterpret_cast<RegQueryValueExWFn>(slots->u1.Function);
            slots->u1.Function = reinterpret_cast<ULONG_PTR>(&RegQueryValueExW_Padded);
            VirtualProtect(&slots->u1.Function, sizeof slots->u1.Function, old, &old);
            return;
        }
    }
}

DWORD WINAPI StartCore(void*)
{
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return 1;
    while (n > 0 && path[n - 1] != L'\\' && path[n - 1] != L'/')
        --n;
    path[n] = 0;
    if (n + 22 >= MAX_PATH)
        return 1;
    lstrcatW(path, L"ribosome\\ribosome.dll");
    HMODULE core = LoadLibraryW(path);
    if (!core)
        return 2;
    typedef void (*StartFn)();
    StartFn start = reinterpret_cast<StartFn>(GetProcAddress(core, "ribosome_start"));
    if (start)
        start();
    return 0;
}

}  // namespace

extern "C" BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        PadRegistryStrings();
        HANDLE t = CreateThread(nullptr, 0, StartCore, nullptr, 0, nullptr);
        if (t)
            CloseHandle(t);
    }
    return TRUE;
}

// For the core's log: -1 when the game's RegQueryValueExW import wasn't found, else the string reads padded.
extern "C" __declspec(dllexport) LONG ribosome_registry_padded()
{
    return g_regQuery ? InterlockedCompareExchange(&g_padded, 0, 0) : -1;
}

// Forwarders. Named Proxy_* so they don't collide with <winver.h>; version.def exports them under
// the real names. Prototypes are the documented ones from winver.h.
#define FORWARD(ret, fail, name, params, args)                                              \
    extern "C" ret WINAPI Proxy_##name params                                               \
    {                                                                                       \
        typedef ret(WINAPI * RealFn) params;                                                \
        RealFn real_fn = reinterpret_cast<RealFn>(Fn(#name));                               \
        return real_fn ? real_fn args : (fail);                                             \
    }

FORWARD(BOOL, FALSE, GetFileVersionInfoA, (LPCSTR a, DWORD b, DWORD c, LPVOID d), (a, b, c, d))
FORWARD(BOOL, FALSE, GetFileVersionInfoW, (LPCWSTR a, DWORD b, DWORD c, LPVOID d), (a, b, c, d))
FORWARD(BOOL, FALSE, GetFileVersionInfoExA, (DWORD a, LPCSTR b, DWORD c, DWORD d, LPVOID e), (a, b, c, d, e))
FORWARD(BOOL, FALSE, GetFileVersionInfoExW, (DWORD a, LPCWSTR b, DWORD c, DWORD d, LPVOID e), (a, b, c, d, e))
FORWARD(DWORD, 0, GetFileVersionInfoSizeA, (LPCSTR a, LPDWORD b), (a, b))
FORWARD(DWORD, 0, GetFileVersionInfoSizeW, (LPCWSTR a, LPDWORD b), (a, b))
FORWARD(DWORD, 0, GetFileVersionInfoSizeExA, (DWORD a, LPCSTR b, LPDWORD c), (a, b, c))
FORWARD(DWORD, 0, GetFileVersionInfoSizeExW, (DWORD a, LPCWSTR b, LPDWORD c), (a, b, c))
FORWARD(DWORD, 0, VerFindFileA, (DWORD a, LPCSTR b, LPCSTR c, LPCSTR d, LPSTR e, PUINT f, LPSTR g, PUINT h), (a, b, c, d, e, f, g, h))
FORWARD(DWORD, 0, VerFindFileW, (DWORD a, LPCWSTR b, LPCWSTR c, LPCWSTR d, LPWSTR e, PUINT f, LPWSTR g, PUINT h), (a, b, c, d, e, f, g, h))
FORWARD(DWORD, 0, VerInstallFileA, (DWORD a, LPCSTR b, LPCSTR c, LPCSTR d, LPCSTR e, LPCSTR f, LPSTR g, PUINT h), (a, b, c, d, e, f, g, h))
FORWARD(DWORD, 0, VerInstallFileW, (DWORD a, LPCWSTR b, LPCWSTR c, LPCWSTR d, LPCWSTR e, LPCWSTR f, LPWSTR g, PUINT h), (a, b, c, d, e, f, g, h))
FORWARD(DWORD, 0, VerLanguageNameA, (DWORD a, LPSTR b, DWORD c), (a, b, c))
FORWARD(DWORD, 0, VerLanguageNameW, (DWORD a, LPWSTR b, DWORD c), (a, b, c))
FORWARD(BOOL, FALSE, VerQueryValueA, (LPCVOID a, LPCSTR b, LPVOID* c, PUINT d), (a, b, c, d))
FORWARD(BOOL, FALSE, VerQueryValueW, (LPCVOID a, LPCWSTR b, LPVOID* c, PUINT d), (a, b, c, d))

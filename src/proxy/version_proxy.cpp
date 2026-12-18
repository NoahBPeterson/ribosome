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
//
// The other: high-resolution screens. A program that doesn't declare itself DPI-aware is told the screen is 96 DPI
// and its window is stretched by the system (Windows at 200%, Wine with a 192 DPI desktop), which blurs it. Ribosome
// can draw the game at the real resolution (src/core/hidpi.cpp), but the declaration must come before the game's
// first window: the game's CreateWindowEx imports go through a wrapper that makes it, when the screen's DPI is a
// whole multiple of 96 of at least 192 and ribosome.ini [graphics] hidpi isn't 0, and only once.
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

// Points the game executable's import dll!name at fn; returns the original, or nullptr. The imports are bound before
// any DLL's DllMain runs, so this is in place before the game's own code starts.
void* PatchImport(const char* dll, const char* name, void* fn)
{
    BYTE* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    IMAGE_DOS_HEADER* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (!base || dos->e_magic != IMAGE_DOS_SIGNATURE)
        return nullptr;
    IMAGE_NT_HEADERS* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress)
        return nullptr;
    for (IMAGE_IMPORT_DESCRIPTOR* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress);
         d->Name; ++d) {
        if (lstrcmpiA(reinterpret_cast<const char*>(base + d->Name), dll) != 0 || !d->OriginalFirstThunk)
            continue;
        IMAGE_THUNK_DATA* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk);
        IMAGE_THUNK_DATA* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))
                continue;
            IMAGE_IMPORT_BY_NAME* n = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (lstrcmpA(reinterpret_cast<const char*>(n->Name), name) != 0)
                continue;
            DWORD old;
            if (!VirtualProtect(&slots->u1.Function, sizeof slots->u1.Function, PAGE_READWRITE, &old))
                return nullptr;
            void* was = reinterpret_cast<void*>(slots->u1.Function);
            slots->u1.Function = reinterpret_cast<ULONG_PTR>(fn);
            VirtualProtect(&slots->u1.Function, sizeof slots->u1.Function, old, &old);
            return was;
        }
    }
    return nullptr;
}

void PadRegistryStrings()
{
    g_regQuery = reinterpret_cast<RegQueryValueExWFn>(
        PatchImport("advapi32.dll", "RegQueryValueExW", reinterpret_cast<void*>(&RegQueryValueExW_Padded)));
}

// ---- DPI awareness, just before the game's first window ----
// The screen's DPI as the system is set (an unaware process is told 96 by every DPI function, so the settings are
// read): Windows 10 and 11 keep it in WindowMetrics\AppliedDPI, Wine in LogPixels.
DWORD ScreenDpi()
{
    const struct {
        const wchar_t* key;
        const wchar_t* value;
    } places[] = {{L"Control Panel\\Desktop\\WindowMetrics", L"AppliedDPI"}, {L"Control Panel\\Desktop", L"LogPixels"}};
    for (const auto& p : places) {
        HKEY k;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, p.key, 0, KEY_READ, &k) != ERROR_SUCCESS)
            continue;
        DWORD v = 0, size = sizeof v, type = 0;
        LONG r = RegQueryValueExW(k, p.value, nullptr, &type, reinterpret_cast<BYTE*>(&v), &size);
        RegCloseKey(k);
        if (r == ERROR_SUCCESS && type == REG_DWORD && v)
            return v;
    }
    return 96;
}

volatile LONG g_dpiDone = 0;
// What happened, for the core's log (ribosome_dpi): -1 no window yet, -2 the game's CreateWindowEx imports weren't
// found, 0 hidpi=0, otherwise the screen's DPI, negative-free; +100000 when the process was declared DPI-aware.
volatile LONG g_dpiState = -1;

void BecomeDpiAware()
{
    if (InterlockedExchange(&g_dpiDone, 1))
        return;
    wchar_t ini[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, ini, MAX_PATH);
    while (n > 0 && ini[n - 1] != L'\\' && ini[n - 1] != L'/')
        --n;
    ini[n] = 0;
    if (n + 22 >= MAX_PATH)
        return;
    lstrcatW(ini, L"ribosome\\ribosome.ini");
    if (GetPrivateProfileIntW(L"graphics", L"hidpi", -1, ini) == 0) {
        g_dpiState = 0;
        return;
    }
    DWORD dpi = ScreenDpi();
    g_dpiState = LONG(dpi);
    if (dpi < 192 || dpi % 96 != 0)
        return;  // 100%, or a scale the game can't be drawn at in whole pixels: the system's stretching stays
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    typedef BOOL(WINAPI * AwareFn)();
    AwareFn aware = user32 ? reinterpret_cast<AwareFn>(GetProcAddress(user32, "SetProcessDPIAware")) : nullptr;
    if (aware && aware())
        g_dpiState = LONG(dpi) + 100000;
}

typedef HWND(WINAPI* CreateWindowExWFn)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
typedef HWND(WINAPI* CreateWindowExAFn)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
CreateWindowExWFn g_createW = nullptr;
CreateWindowExAFn g_createA = nullptr;

HWND WINAPI CreateW(DWORD ex, LPCWSTR cls, LPCWSTR name, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu,
                    HINSTANCE inst, LPVOID param)
{
    BecomeDpiAware();
    return g_createW(ex, cls, name, style, x, y, w, h, parent, menu, inst, param);
}

HWND WINAPI CreateA(DWORD ex, LPCSTR cls, LPCSTR name, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu,
                    HINSTANCE inst, LPVOID param)
{
    BecomeDpiAware();
    return g_createA(ex, cls, name, style, x, y, w, h, parent, menu, inst, param);
}

void WatchFirstWindow()
{
    g_createW = reinterpret_cast<CreateWindowExWFn>(PatchImport("user32.dll", "CreateWindowExW", reinterpret_cast<void*>(&CreateW)));
    g_createA = reinterpret_cast<CreateWindowExAFn>(PatchImport("user32.dll", "CreateWindowExA", reinterpret_cast<void*>(&CreateA)));
    if (!g_createW && !g_createA)
        g_dpiState = -2;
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
        WatchFirstWindow();
        HANDLE t = CreateThread(nullptr, 0, StartCore, nullptr, 0, nullptr);
        if (t)
            CloseHandle(t);
    }
    return TRUE;
}

// For the core's log: -1 when the game's RegQueryValueExW import wasn't found, else the string reads padded.
extern "C" __declspec(dllexport) LONG ribosome_dpi() { return g_dpiState; }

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

// version.dll proxy: the game loads this from its own folder instead of the system's version.dll.
// Every export forwards to the real system version.dll; on load it starts Ribosome's core
// (ribosome\ribosome.dll next to the game executable) on a thread of its own, so nothing heavy
// runs under the loader lock.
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
        HANDLE t = CreateThread(nullptr, 0, StartCore, nullptr, 0, nullptr);
        if (t)
            CloseHandle(t);
    }
    return TRUE;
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

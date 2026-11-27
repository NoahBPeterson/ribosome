// Ribosome core entry point and shared services (paths, log).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdarg>
#include <cstdio>

#include "core.h"

namespace ribosome {

namespace {
CRITICAL_SECTION g_logLock;
FILE* g_log = nullptr;
}  // namespace

std::string Utf8(const std::wstring& w)
{
    if (w.empty())
        return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

std::wstring HomeDir()
{
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&HomeDir), &self);
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
    std::wstring p(path, n);
    size_t slash = p.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring() : p.substr(0, slash + 1);
}

int Setting(const wchar_t* key, int fallback)
{
    return (int)GetPrivateProfileIntW(L"graphics", key, fallback, (HomeDir() + L"ribosome.ini").c_str());
}

void LogOpen()
{
    InitializeCriticalSection(&g_logLock);
    std::wstring log = HomeDir() + L"ribosome.log";
    MoveFileExW(log.c_str(), (log + L".1").c_str(), MOVEFILE_REPLACE_EXISTING);  // the previous run's, kept once
    g_log = _wfopen(log.c_str(), L"wb");
}

void Log(const char* fmt, ...)
{
    if (!g_log)
        return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    EnterCriticalSection(&g_logLock);
    fprintf(g_log, "%02u:%02u:%02u.%03u  ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
    LeaveCriticalSection(&g_logLock);
}

}  // namespace ribosome

// Called by the version.dll proxy, on a thread of its own, once per process.
extern "C" __declspec(dllexport) void ribosome_start()
{
    using namespace ribosome;
    LogOpen();
    Log("Ribosome %s starting", kVersion);
    GameBuild b = DetectBuild();
    Log("game: %s (%s), build %s, sha256 %s", b.game, b.store, b.id, b.sha256.c_str());
    LoadFunctionTable(b);
    RunScripts(b);
    Log("startup scripts finished");
    StartCombatEvents(b);
    StartEditorEvents(b);
    StartLayerWatch(b);
    StartDeviceHooks(b);
    StartOptionsMenu(b);
    StartAntiAliasing(b);
}

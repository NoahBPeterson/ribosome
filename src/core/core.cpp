// Ribosome core entry point and shared services (paths, log).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <deque>
#include <string>

#include "core.h"

namespace ribosome {

namespace {
CRITICAL_SECTION g_logLock;
FILE* g_log = nullptr;
// The latest lines, numbered, for the test driver's waits (drive.cpp).
std::deque<std::string> g_recent;
uint64_t g_lines = 0;
constexpr size_t kRecent = 1024;
}  // namespace

uint64_t LogLineCount()
{
    EnterCriticalSection(&g_logLock);
    uint64_t n = g_lines;
    LeaveCriticalSection(&g_logLock);
    return n;
}

bool LogHasSince(uint64_t first, const char* text)
{
    bool found = false;
    EnterCriticalSection(&g_logLock);
    uint64_t number = g_lines - g_recent.size();  // the oldest line kept
    for (const std::string& line : g_recent) {
        if (number++ >= first && line.compare(0, 7, "drive: ") != 0 && line.find(text) != std::string::npos) {
            found = true;
            break;
        }
    }
    LeaveCriticalSection(&g_logLock);
    return found;
}

int IniInt(const wchar_t* section, const wchar_t* key, int fallback)
{
    return (int)GetPrivateProfileIntW(section, key, fallback, (HomeDir() + L"ribosome.ini").c_str());
}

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
    std::string text(256, '\0');
    va_list ap;
    va_start(ap, fmt);
    va_list again;
    va_copy(again, ap);
    int n = vsnprintf(&text[0], text.size(), fmt, ap);
    va_end(ap);
    if (n >= (int)text.size()) {
        text.resize(n + 1);
        vsnprintf(&text[0], text.size(), fmt, again);
    }
    va_end(again);
    text.resize(n < 0 ? 0 : n);
    fputs(text.c_str(), g_log);
    fputc('\n', g_log);
    g_recent.push_back(std::move(text));
    if (g_recent.size() > kRecent)
        g_recent.pop_front();
    ++g_lines;
    fflush(g_log);
    LeaveCriticalSection(&g_logLock);
}

void LogRegistryFix()
{
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring dir(path, n);
    size_t slash = dir.find_last_of(L"\\/");
    HMODULE proxy = GetModuleHandleW((dir.substr(0, slash + 1) + L"version.dll").c_str());
    using PaddedFn = LONG (*)();
    PaddedFn padded = proxy ? reinterpret_cast<PaddedFn>(GetProcAddress(proxy, "ribosome_registry_padded")) : nullptr;
    if (!padded)
        Log("registry strings: not padded (an older version.dll?)");
    else if (padded() < 0)
        Log("registry strings: not padded (the game's RegQueryValueExW import wasn't found)");
    else
        Log("registry strings: padded (%ld read so far; the [1004] Data directory fix)", padded());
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
    WaitForSteamStub();
    LogRegistryFix();
    StartAppModes(b);  // first: the opening movie starts early
    StartUiTree(b);    // before the scripts: ui.message uses the window tree
    LoadPlugins(b);    // before the scripts: their script functions go into the scripts' `plugins` table
    RunScripts(b);
    Log("startup scripts finished");
    StartCombatEvents(b);
    StartEditorEvents(b);
    StartLayerWatch(b);
    StartDeviceHooks(b);
    StartOptionsMenu(b);
    FixWineModifiers();  // before the drive patches the same import, so its answers chain to this
    StartDrive(b);
}

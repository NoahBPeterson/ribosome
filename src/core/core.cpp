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

namespace {
bool TryLock()
{
    for (int i = 0; i < 100; ++i) {
        if (TryEnterCriticalSection(&g_logLock))
            return true;
        Sleep(10);
    }
    return false;
}
}  // namespace

bool RecentLogLines(size_t n, std::vector<std::string>& out)
{
    if (!g_log || !TryLock())
        return false;
    size_t skip = g_recent.size() > n ? g_recent.size() - n : 0;
    for (size_t i = skip; i < g_recent.size(); ++i)
        out.push_back(g_recent[i]);
    LeaveCriticalSection(&g_logLock);
    return true;
}

bool TryLog(const char* text)
{
    if (!g_log || !TryLock())
        return false;
    LeaveCriticalSection(&g_logLock);
    Log("%s", text);
    return true;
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

// ribosome.ini, when there is none: every player setting with its default and a note, so the file is there to
// find and edit from the first start. Only written when absent (CREATE_NEW); the defaults match the code's.
void WriteDefaultIni()
{
    static const char kDefault[] =
        "; Ribosome's settings. Written with the defaults the first time Ribosome started; the options screen's\r\n"
        "; Image quality and Mods tabs change most of them (Settings, in the game). A setting removed from here goes back\r\n"
        "; to its default. Lines starting with ; are notes.\r\n"
        "\r\n"
        "[startup]\r\n"
        "; 1: the opening movie plays. 0: skipped, so the galaxy menu is up sooner.\r\n"
        "intro=1\r\n"
        "\r\n"
        "[plugins]\r\n"
        "; Native plugins in ribosome\\plugins\\, each on (1) or off (0), from the next start (also on the Mods tab).\r\n"
        "; graphics.dll is everything on the Image quality tab, and the borderless window.\r\n"
        "graphics=1\r\n"
        "\r\n"
        "[graphics]\r\n"
        "; Render scale (supersampling): 1 (off, Spore's), 2, 3 or 4 times the screen's resolution, then scaled down.\r\n"
        "supersample=1\r\n"
        "; Anti-aliasing: 0 off, 1 FXAA, 2 SMAA.\r\n"
        "antialiasing=0\r\n"
        "; Sharpening: 0 off, 1 low, 2 medium, 3 high.\r\n"
        "sharpening=0\r\n"
        "; Creation textures, the size the game bakes a creation's painted skin into:\r\n"
        "; 0 = 256 (Spore's), 1 = 512, 2 = 1024, 3 = 2048. From the next creation baked.\r\n"
        "creation_textures=2\r\n"
        "; Creation skin, how fine the mesh of a baked creation's body is:\r\n"
        "; 0 = Spore's, 1 = 2x finer, 2 = 4x finer, 3 = finest. From the next creation baked.\r\n"
        "creation_skin=3\r\n"
        "; Borderless (the Screen mode drop-down's Borderless): 0 off, 1 on, while the game is windowed.\r\n"
        "borderless=0\r\n"
        "; Borderless window size: screen (fills the screen) or window (stays the size it is).\r\n"
        "borderless_fill=screen\r\n"
        "; High-resolution screens, in a window: every pixel of the screen drawn, the menus at their usual size. Without\r\n"
        "; this line it is on at 200% or 300% display scale and in CrossOver's High Resolution Mode; hidpi=0 turns it off.\r\n"
        "; Debug keys for developers: 1 turns on Ctrl+Shift+A (cycle anti-aliasing), Ctrl+Shift+D (measure it),\r\n"
        "; Ctrl+Shift+X (the game's own picture, to compare) and Ctrl+Shift+W (wireframe).\r\n"
        "hotkeys=0\r\n";
    HANDLE f = CreateFileW((HomeDir() + L"ribosome.ini").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return;  // there is one already (or the folder can't be written: the defaults apply all the same)
    DWORD wrote = 0;
    WriteFile(f, kDefault, sizeof kDefault - 1, &wrote, nullptr);
    CloseHandle(f);
    Log("ribosome.ini written with the defaults (there was none)");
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
    WriteDefaultIni();
    GameBuild b = DetectBuild();
    Log("game: %s (%s), build %s, sha256 %s", b.game, b.store, b.id, b.sha256.c_str());
    LoadFunctionTable(b);
    StartCrashReports(b);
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
    StartHiDpi();
}

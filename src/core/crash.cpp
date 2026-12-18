// Crash reports: when the game crashes and nothing handles it, Ribosome writes what a developer needs to find
// the cause, before the game's own reporter runs.
//
// The game has its own reporter (EA's ExceptionHandler, installed in EAMain): "Exception Report ... exception.txt"
// and "... minidump.mdmp" next to SporeApp.exe. Its call stack is little use: the game's code keeps no frame
// pointers, so it shows the crashing address and not much else. This one:
// - names the crashing code: a game function from data\functions.tsv (the decompilation's names), or a DLL and the
//   nearest function it exports;
// - walks the crashing thread's stack and keeps only values that are return addresses (the bytes before them are
//   a call instruction), named the same way;
// - says when a function on the stack was patched by something other than Ribosome (another mod loader's hook),
//   and where its jump goes;
// - lists the mods, plugins and other DLLs in the game, and the last lines of ribosome.log;
// - writes a minidump with the memory the stack points to (the objects in use when it crashed), not just stacks.
// It leaves out the computer's and the player's names, and shortens paths in the player's own folders.
//
// Files: <home>\crashes\crash <date> <time>.txt and .dmp (the newest 10 kept), and a summary in ribosome.log.
// The work runs on a thread of its own (the crashing thread may be out of stack), at most 30 s, then the game's
// reporter runs as before.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "core.h"

namespace ribosome {

const char* GuardedCallOnThread(unsigned long thread);  // guard.cpp

namespace {

const GameBuild* g_build = nullptr;
GameBuild g_buildCopy;
LPTOP_LEVEL_EXCEPTION_FILTER g_next = nullptr;
volatile LONG g_reporting = 0;
bool g_framed = false;
volatile LONG g_crashNextFrame = 0;
ULONGLONG g_started = 0;

// The report, built in a fixed buffer (the heap may be what broke).
char g_text[96 * 1024];
size_t g_len = 0;

void Add(const char* fmt, ...)
{
    if (g_len >= sizeof g_text - 1)
        return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(g_text + g_len, sizeof g_text - g_len, fmt, ap);
    va_end(ap);
    if (n > 0)
        g_len = std::min(sizeof g_text - 1, g_len + size_t(n));
}

struct Crash {
    EXCEPTION_POINTERS* ep;
    DWORD thread;
    uintptr_t stackTop;  // the crashing thread's stack base (highest address)
    bool firstChance;    // seen as it happened (the vectored handler), before anything had a chance to catch it
};
uintptr_t g_reported[8];  // exception addresses already reported
volatile LONG g_reportCount = 0;

const char* CodeName(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return "access violation";
    case EXCEPTION_STACK_OVERFLOW: return "stack overflow";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "illegal instruction";
    case EXCEPTION_PRIV_INSTRUCTION: return "privileged instruction";
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return "integer division by zero";
    case EXCEPTION_INT_OVERFLOW: return "integer overflow";
    case EXCEPTION_FLT_DIVIDE_BY_ZERO: return "float division by zero";
    case EXCEPTION_FLT_INVALID_OPERATION: return "invalid float operation";
    case EXCEPTION_DATATYPE_MISALIGNMENT: return "misaligned data";
    case EXCEPTION_IN_PAGE_ERROR: return "page error";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "array bounds exceeded";
    case 0xC0000409: return "stack buffer overrun (/GS check or fast fail)";
    case 0xC0000374: return "heap corruption";
    case 0xE06D7363: return "C++ exception not caught";
    default: return "unknown exception";
    }
}

// Replaces the player's own folder (C:\Users\<name>\...) and their name in it.
std::string Shorten(std::string path)
{
    char profile[MAX_PATH];
    DWORD n = GetEnvironmentVariableA("USERPROFILE", profile, sizeof profile);
    if (n && n < sizeof profile) {
        std::string p(profile);
        if (path.size() >= p.size() && _strnicmp(path.c_str(), p.c_str(), p.size()) == 0)
            path = "%USERPROFILE%" + path.substr(p.size());
    }
    return path;
}

std::string ModulePath(HMODULE m)
{
    char path[MAX_PATH];
    DWORD n = GetModuleFileNameA(m, path, sizeof path);
    return Shorten(std::string(path, n));
}

std::string BaseName(const std::string& path)
{
    size_t slash = path.find_last_of("\\/");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

HMODULE ModuleOf(uintptr_t address)
{
    HMODULE m = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCSTR>(address), &m);
    return m;
}

bool Executable(uintptr_t address)
{
    MEMORY_BASIC_INFORMATION mbi;
    const DWORD exec = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    return VirtualQuery(reinterpret_cast<void*>(address), &mbi, sizeof mbi) && mbi.State == MEM_COMMIT &&
           (mbi.Protect & exec);
}

// The exported function of module `m` at or below `address` (the nearest), or "".
std::string NearestExport(HMODULE m, uintptr_t address, uint32_t& offset)
{
    uintptr_t base = reinterpret_cast<uintptr_t>(m);
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS32 nt;
    if (!ReadMem(base, &dos, sizeof dos) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
        !ReadMem(base + dos.e_lfanew, &nt, sizeof nt))
        return "";
    const IMAGE_DATA_DIRECTORY& dir = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    IMAGE_EXPORT_DIRECTORY ex;
    if (!dir.VirtualAddress || !ReadMem(base + dir.VirtualAddress, &ex, sizeof ex))
        return "";
    uintptr_t best = 0;
    std::string bestName;
    for (DWORD i = 0; i < ex.NumberOfNames && i < 20000; ++i) {
        DWORD nameRva = 0, funcRva = 0;
        WORD ordinal = 0;
        if (!ReadMem(base + ex.AddressOfNames + 4 * i, &nameRva, 4) ||
            !ReadMem(base + ex.AddressOfNameOrdinals + 2 * i, &ordinal, 2) ||
            !ReadMem(base + ex.AddressOfFunctions + 4 * ordinal, &funcRva, 4))
            continue;
        uintptr_t f = base + funcRva;
        if (f <= address && f > best) {
            char name[128] = {};
            ReadMem(base + nameRva, name, sizeof name - 1);
            best = f;
            bestName = name;
        }
    }
    if (!best || address - best > 0x10000)  // too far: some other, unexported function
        return "";
    offset = uint32_t(address - best);
    return bestName;
}

// "SP::cModelWorld::Update+0x18" for game code, "SporeModAPI.dll+0x3a50 (Export+0x10)" for a DLL, "0x..." else.
std::string Describe(uintptr_t address)
{
    char buf[512];
    HMODULE exe = GetModuleHandleW(nullptr);
    HMODULE m = ModuleOf(address);
    if (!m) {
        snprintf(buf, sizeof buf, "0x%08x (no module)", unsigned(address));
        return buf;
    }
    uintptr_t base = reinterpret_cast<uintptr_t>(m);
    if (m == exe) {
        uintptr_t link = address - base + kImageBase;
        uint32_t offset = 0;
        const char* name = FunctionAt(link, &offset);
        if (name)
            snprintf(buf, sizeof buf, "%s+0x%x  (game %08x)", name, offset, unsigned(link));
        else
            snprintf(buf, sizeof buf, "game %08x (a function the decompilation has no name for)", unsigned(link));
        return buf;
    }
    std::string mod = BaseName(ModulePath(m));
    uint32_t offset = 0;
    std::string ex = NearestExport(m, address, offset);
    if (!ex.empty())
        snprintf(buf, sizeof buf, "%s+0x%x  (%s+0x%x)", mod.c_str(), unsigned(address - base), ex.c_str(), offset);
    else
        snprintf(buf, sizeof buf, "%s+0x%x", mod.c_str(), unsigned(address - base));
    return buf;
}

// Whether the bytes before `ret` are a call: E8 rel32, FF /2 in its register, memory and displacement forms.
bool AfterCall(uintptr_t ret)
{
    unsigned char b[8];
    if (ret < 8 || !ReadMem(ret - 8, b, 8))
        return false;
    if (b[3] == 0xE8)
        return true;  // call rel32
    auto call = [](unsigned char modrm) { return ((modrm >> 3) & 7) == 2; };
    if (b[6] == 0xFF && call(b[7]) && (b[7] >> 6) == 3)
        return true;  // call reg
    if (b[6] == 0xFF && call(b[7]) && (b[7] >> 6) == 0 && (b[7] & 7) != 4 && (b[7] & 7) != 5)
        return true;  // call [reg]
    if (b[5] == 0xFF && call(b[6]) && (b[6] >> 6) == 1 && (b[6] & 7) != 4)
        return true;  // call [reg+disp8]
    if (b[4] == 0xFF && call(b[5]) && (b[5] >> 6) == 1 && (b[5] & 7) == 4)
        return true;  // call [sib+disp8]
    if (b[5] == 0xFF && call(b[6]) && (b[6] >> 6) == 0 && (b[6] & 7) == 4)
        return true;  // call [sib]
    if (b[2] == 0xFF && call(b[3]) && ((b[3] >> 6) == 2 || b[3] == 0x15) && (b[3] & 7) != 4)
        return true;  // call [reg+disp32], call [abs32]
    if (b[1] == 0xFF && call(b[2]) && (b[2] >> 6) == 2 && (b[2] & 7) == 4)
        return true;  // call [sib+disp32]
    if (b[1] == 0xFF && call(b[2]) && (b[2] >> 6) == 0 && (b[2] & 7) == 4 && (b[3] & 7) == 5)
        return true;  // call [index*scale+disp32]
    return false;
}

// For game code: when the function holding `address` was patched by someone other than Ribosome, a note saying so.
std::string PatchNote(uintptr_t address)
{
    HMODULE exe = GetModuleHandleW(nullptr);
    uintptr_t base = reinterpret_cast<uintptr_t>(exe);
    uintptr_t start = 0;
    if (ModuleOf(address) != exe || !FunctionAt(address - base + kImageBase, nullptr, &start))
        return "";
    std::string owners = HookOwners(start);
    std::string note;
    if (!owners.empty())
        note = "hooked through Ribosome by " + owners;
    unsigned char b[6];
    if (!ReadMem(start - kImageBase + base, b, sizeof b))
        return note;
    uintptr_t target = 0;
    if (b[0] == 0xE9) {
        int32_t rel;
        memcpy(&rel, b + 1, 4);
        target = start - kImageBase + base + 5 + rel;
    } else if (b[0] == 0xFF && b[1] == 0x25) {
        uint32_t slot;
        memcpy(&slot, b + 2, 4);
        uint32_t t = 0;
        if (ReadMem(slot, &t, 4))
            target = t;
    } else {
        return note;
    }
    HMODULE m = ModuleOf(target);
    if (owners.empty() || (m && m != GetModuleHandleW(L"ribosome.dll") && m != exe)) {
        std::string who = m ? BaseName(ModulePath(m)) : "memory outside any DLL (a hook's stub)";
        if (!note.empty())
            note += "; ";
        note += "patched: its first instruction jumps to " + who;
    }
    return note;
}

bool SystemModule(const std::string& path)
{
    char windir[MAX_PATH];
    UINT n = GetWindowsDirectoryA(windir, sizeof windir);
    return n && _strnicmp(path.c_str(), windir, n) == 0;
}

void WriteFileText(const std::wstring& path, const char* text, size_t n)
{
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return;
    DWORD wrote = 0;
    WriteFile(f, text, DWORD(n), &wrote, nullptr);
    CloseHandle(f);
}

bool WriteDump(const std::wstring& path, const Crash& c)
{
    HMODULE dbghelp = LoadLibraryW(L"dbghelp.dll");
    if (!dbghelp)
        return false;
    using WriteFn = BOOL(WINAPI*)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                  PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
    auto write = reinterpret_cast<WriteFn>(GetProcAddress(dbghelp, "MiniDumpWriteDump"));
    bool ok = false;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (write && f != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION info{c.thread, c.ep, FALSE};
        MINIDUMP_TYPE type = MINIDUMP_TYPE(MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithUnloadedModules |
                                           MiniDumpWithThreadInfo);
        ok = write(GetCurrentProcess(), GetCurrentProcessId(), f, type, &info, nullptr, nullptr);
    }
    if (f != INVALID_HANDLE_VALUE)
        CloseHandle(f);
    if (!ok)
        DeleteFileW(path.c_str());
    return ok;
}

// Keeps the newest `keep` reports (by name, which sorts by time).
void Prune(const std::wstring& dir, size_t keep)
{
    std::vector<std::wstring> names;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"crash *.txt").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do
        names.push_back(fd.cFileName);
    while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(names.begin(), names.end());
    for (size_t i = 0; i + keep < names.size(); ++i) {
        DeleteFileW((dir + names[i]).c_str());
        std::wstring dmp = names[i].substr(0, names[i].size() - 4) + L".dmp";
        DeleteFileW((dir + dmp).c_str());
    }
}

void Report(const Crash& c)
{
    const EXCEPTION_RECORD& r = *c.ep->ExceptionRecord;
    const CONTEXT& x = *c.ep->ContextRecord;
    SYSTEMTIME t;
    GetLocalTime(&t);
    HMODULE exe = GetModuleHandleW(nullptr);

    Add("Ribosome crash report\r\n");
    Add("This report has no computer or user names; paths in your own folders start with %%USERPROFILE%%.\r\n\r\n");
    Add("[Game]\r\n");
    Add("Ribosome %s, %s (%s), build %s\r\n", kVersion, g_build ? g_build->game : "?", g_build ? g_build->store : "?",
        g_build ? g_build->id : "?");
    Add("Executable loaded at 0x%08x (game addresses below are at the usual 0x00400000)\r\n", unsigned(uintptr_t(exe)));
    Add("Time: %04u-%02u-%02u %02u:%02u:%02u, %llu s after Ribosome started\r\n", t.wYear, t.wMonth, t.wDay,
        t.wHour, t.wMinute, t.wSecond, (unsigned long long)((GetTickCount64() - g_started) / 1000));
    const char* stage = CurrentStage();
    Add("Where: app mode %s%s%s\r\n", AppModeName(CurrentAppMode()).c_str(), stage ? ", stage " : "",
        stage ? stage : "");
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
    auto rtlGetVersion = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"));
    OSVERSIONINFOW v{};
    v.dwOSVersionInfoSize = sizeof v;
    if (rtlGetVersion && rtlGetVersion(&v) == 0)
        Add("Windows %lu.%lu build %lu", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber);
    using WineVersionFn = const char*(__cdecl*)();
    auto wine = reinterpret_cast<WineVersionFn>(GetProcAddress(ntdll, "wine_get_version"));
    if (wine)
        Add(", under Wine %s", wine());
    Add("\r\n\r\n");

    Add("[Crash]\r\n");
    if (c.firstChance)
        Add("Written the moment it happened. The game may still catch it and go on (it does for crashes inside a "
            "window message), possibly in a bad state; if it closed, this was the crash.\r\n");
    Add("%s (0x%08lx) at %s\r\n", CodeName(r.ExceptionCode), r.ExceptionCode,
        Describe(uintptr_t(r.ExceptionAddress)).c_str());
    if (r.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r.NumberParameters >= 2) {
        const char* what = r.ExceptionInformation[0] == 0 ? "reading" : r.ExceptionInformation[0] == 1 ? "writing"
                                                                                                        : "running code at";
        Add("It was %s address 0x%08x%s\r\n", what, unsigned(r.ExceptionInformation[1]),
            r.ExceptionInformation[1] < 0x10000 ? " (a null pointer, or one just past it)" : "");
    }
    if (uintptr_t(r.ExceptionAddress) < 0x10000)
        Add("The code jumped to a null address: the caller is the first entry of the call stack below.\r\n");
    std::string patch = PatchNote(uintptr_t(r.ExceptionAddress));
    if (!patch.empty())
        Add("That function is %s\r\n", patch.c_str());
    const char* guarded = GuardedCallOnThread(c.thread);
    if (guarded)
        Add("A script was in Ribosome's native function %s\r\n", guarded);
    Add("Thread %lu\r\n\r\n", c.thread);

    Add("[Registers]\r\n");
    Add("eip %08lx  esp %08lx  ebp %08lx  eflags %08lx\r\n", x.Eip, x.Esp, x.Ebp, x.EFlags);
    Add("eax %08lx  ebx %08lx  ecx %08lx  edx %08lx  esi %08lx  edi %08lx\r\n\r\n", x.Eax, x.Ebx, x.Ecx, x.Edx,
        x.Esi, x.Edi);

    Add("[Call stack] (return addresses found on the stack, innermost first)\r\n");
    Add("  0  %s\r\n", Describe(uintptr_t(r.ExceptionAddress)).c_str());
    std::vector<std::string> patched;
    int frames = 1;
    uintptr_t top = c.stackTop ? c.stackTop : x.Esp + 0x10000;
    for (uintptr_t a = x.Esp; a + 4 <= top && frames < 64; a += 4) {
        uint32_t value = 0;
        if (!ReadMem(a, &value, 4) || value < 0x10000 || !Executable(value) || !AfterCall(value))
            continue;
        Add("%3d  %s\r\n", frames++, Describe(value).c_str());
        std::string note = PatchNote(value);
        if (!note.empty() && note.find("patched") != std::string::npos) {
            uint32_t offset = 0;
            const char* name = FunctionAt(value - uintptr_t(exe) + kImageBase, &offset);
            std::string line = std::string(name ? name : "?") + ": " + note;
            if (std::find(patched.begin(), patched.end(), line) == patched.end())
                patched.push_back(line);
        }
    }
    Add("(Some entries may be left over from earlier calls; the first few are the surest.)\r\n\r\n");
    if (!patched.empty()) {
        Add("[Game functions on the stack that another program patched]\r\n");
        for (const std::string& p : patched)
            Add("  %s\r\n", p.c_str());
        Add("\r\n");
    }

    Add("[Mods]\r\n");
    for (const InstalledMod& m : InstalledMods())
        Add("  %s %s (%s)%s\r\n", m.manifest.id.c_str(), m.manifest.version.c_str(), m.folder.c_str(),
            m.settings.enabled ? "" : ", off");
    for (const PluginFile& p : PluginFiles())
        Add("  plugin %s%s\r\n", p.name.c_str(), p.loaded ? "" : " (not loaded)");
    Add("\r\n[Other DLLs in the game] (not part of Windows)\r\n");
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W me{};
        me.dwSize = sizeof me;
        for (BOOL ok = Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me)) {
            std::string path = ModulePath(me.hModule);
            if (me.hModule == exe || SystemModule(path))
                continue;
            Add("  0x%08x  %s\r\n", unsigned(uintptr_t(me.modBaseAddr)), path.c_str());
        }
        CloseHandle(snap);
    }

    std::vector<std::string> lines;
    if (RecentLogLines(40, lines)) {
        Add("\r\n[The last lines of ribosome.log]\r\n");
        for (const std::string& l : lines)
            Add("  %s\r\n", l.c_str());
    }

    std::wstring dir = HomeDir() + L"crashes\\";
    CreateDirectoryW(dir.c_str(), nullptr);
    wchar_t stamp[64];
    swprintf(stamp, 64, L"crash %04u-%02u-%02u %02u.%02u.%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
             t.wSecond);
    bool dumped = WriteDump(dir + stamp + L".dmp", c);
    Add("\r\n[Files]\r\n  %s.txt%s\r\n", Utf8(stamp).c_str(), dumped ? ", and the minidump (.dmp) beside it" : "");
    WriteFileText(dir + stamp + L".txt", g_text, g_len);
    Prune(dir, 10);

    char summary[1024];
    snprintf(summary, sizeof summary, "crash%s: %s at %s; report in crashes\\%s.txt",
             c.firstChance ? " (as it happened; the game may catch it)" : "", CodeName(r.ExceptionCode),
             Describe(uintptr_t(r.ExceptionAddress)).c_str(), Utf8(stamp).c_str());
    TryLog(summary);
}

DWORD WINAPI ReportThread(void* p)
{
    Report(*static_cast<Crash*>(p));
    return 0;
}

// Writes one report for this exception (on a thread of its own, at most 30 s); false when it was already reported.
bool ReportOnce(EXCEPTION_POINTERS* ep, bool firstChance)
{
    uintptr_t at = uintptr_t(ep->ExceptionRecord->ExceptionAddress);
    LONG n = g_reportCount;
    for (LONG i = 0; i < n && i < 8; ++i)
        if (g_reported[i] == at)
            return false;
    if (InterlockedExchange(&g_reporting, 1))
        return false;  // another report is being written
    LONG slot = InterlockedIncrement(&g_reportCount) - 1;
    if (slot < 8)
        g_reported[slot] = at;
    g_len = 0;
    Crash c{ep, GetCurrentThreadId(), reinterpret_cast<uintptr_t>(reinterpret_cast<NT_TIB*>(NtCurrentTeb())->StackBase),
            firstChance};
    HANDLE h = CreateThread(nullptr, 1 << 20, ReportThread, &c, 0, nullptr);
    if (h) {
        WaitForSingleObject(h, 30000);
        CloseHandle(h);
    }
    InterlockedExchange(&g_reporting, 0);
    return true;
}

bool Fatal(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
    case EXCEPTION_STACK_OVERFLOW:
    case EXCEPTION_ILLEGAL_INSTRUCTION:
    case EXCEPTION_PRIV_INSTRUCTION:
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
    case EXCEPTION_IN_PAGE_ERROR:
    case 0xC0000409:
    case 0xC0000374:
        return true;
    default:
        return false;
    }
}

// First chance: a fatal exception in the game's code or a mod's DLL (not Windows' own, which some programs fault in
// on purpose), on any thread. Ribosome's guard (guard.cpp) runs first and takes crashes in scripts' native calls.
LONG CALLBACK FirstChance(EXCEPTION_POINTERS* ep)
{
    const EXCEPTION_RECORD& r = *ep->ExceptionRecord;
    if (!Fatal(r.ExceptionCode) || g_reportCount >= 3)
        return EXCEPTION_CONTINUE_SEARCH;
    uintptr_t at = uintptr_t(r.ExceptionAddress);
    HMODULE m = ModuleOf(at);
    if (m && SystemModule(ModulePath(m)))
        return EXCEPTION_CONTINUE_SEARCH;
    ReportOnce(ep, true);
    return EXCEPTION_CONTINUE_SEARCH;
}

LONG WINAPI Filter(EXCEPTION_POINTERS* ep)
{
    if (!ReportOnce(ep, false))
        TryLog("crash: nothing caught it; the game closes (the report above is this crash)");
    return g_next && g_next != Filter ? g_next(ep) : EXCEPTION_CONTINUE_SEARCH;
}

void Install(const char* when)
{
    LPTOP_LEVEL_EXCEPTION_FILTER previous = SetUnhandledExceptionFilter(Filter);
    if (previous != Filter)
        g_next = previous;
    Log("crash reports: on (%s)%s", when, g_next ? "; the game's own reporter runs after" : "");
}

// A crash inside game code, outside any script and outside any window message (Windows and Wine swallow a crash
// in a window procedure, and Ribosome's frame work runs inside one): the next SP::cModelWorld::Update, the path a
// model-loading crash takes, calls SP::cPropertyList::HasProperty on an object at address 0x10.
using ModelWorldUpdateFn = void(__fastcall*)(void* self, void* edx, float dt, float highlightDt);
ModelWorldUpdateFn g_modelWorldUpdate = nullptr;
volatile LONG g_crashArmed = 0;

void __fastcall CrashingModelWorldUpdate(void* self, void* edx, float dt, float highlightDt)
{
    if (InterlockedExchange(&g_crashArmed, 0)) {
        Log("crash reports: crashing in game code on purpose ([debug] crash_test)");
        using HasPropertyFn = bool(__thiscall*)(void*, uint32_t);
        reinterpret_cast<HasPropertyFn>(Live(FindFunction("SP::cPropertyList::HasProperty")))(
            reinterpret_cast<void*>(0x10), 0x12345678);
    }
    g_modelWorldUpdate(self, edx, dt, highlightDt);
}

void CrashInGame()
{
    if (!g_modelWorldUpdate &&
        !HookFunction("crash test", "SP::cModelWorld::Update", nullptr, reinterpret_cast<void*>(CrashingModelWorldUpdate),
                      reinterpret_cast<void**>(&g_modelWorldUpdate)))
        return;
    InterlockedExchange(&g_crashArmed, 1);
}

}  // namespace

void StartCrashReports(const GameBuild& build)
{
    g_buildCopy = build;
    g_build = &g_buildCopy;
    g_started = GetTickCount64();
    if (IniInt(L"debug", L"crash_reports", 1) == 0) {
        Log("crash reports: off ([debug] crash_reports=0)");
        g_framed = true;
        return;
    }
    Install("at startup");
    AddVectoredExceptionHandler(0, FirstChance);  // after Ribosome's guard (registered first)
}

void CrashReportsFrame()
{
    if (!g_framed) {
        g_framed = true;
        Install("at the first frame, in front of the game's reporter");
    }
    if (InterlockedExchange(&g_crashNextFrame, 0))
        CrashInGame();
}

void CrashNextFrame() { InterlockedExchange(&g_crashNextFrame, 1); }

}  // namespace ribosome

// guard.h: crashes in native calls as Lua errors.
//
// Each guarded call records its lua_State, its name and its frame on a small stack (scripts run on the game's
// main thread only). A vectored exception handler, which runs before the game's own handlers, looks for the
// innermost guarded call still live on the crashing thread (its frame above the crash's stack pointer) and, when
// there is one, moves the thread to CrashToError on a fresh part of its stack: that raises the Lua error on the
// call's lua_State, and Luau's longjmp unwinds to the resume or pcall that ran the script. The game frames between
// are abandoned as an exception would abandon them, so the game may be left unsteady: the log says so.
// Only crashes inside a guarded call are touched; anything else goes on to the game's handlers as before.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#ifdef _MSC_VER
#include <intrin.h>
#endif

#include <cstdio>
#include <set>
#include <string>

#include "lualib.h"

#include "core.h"
#include "guard.h"

namespace ribosome {

namespace {

struct Entry {
    lua_State* L;
    const char* name;
    uintptr_t frame;
    DWORD thread;
};
constexpr int kMaxDepth = 64;
Entry g_stack[kMaxDepth];
volatile int g_depth = 0;

lua_State* g_crashL = nullptr;
char g_crashMessage[384];

const char* Describe(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return "access violation";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "illegal instruction";
    case EXCEPTION_PRIV_INSTRUCTION: return "privileged instruction";
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return "integer division by zero";
    case EXCEPTION_INT_OVERFLOW: return "integer overflow";
    case EXCEPTION_DATATYPE_MISALIGNMENT: return "misaligned data";
    case EXCEPTION_IN_PAGE_ERROR: return "page error";
    default: return nullptr;
    }
}

// Where an address is: "SporeApp.exe+0x123456", or the bare address.
void Where(uintptr_t address, char* out, size_t size)
{
    HMODULE module = nullptr;
    char path[MAX_PATH];
    if (address >= 0x10000 && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCSTR>(address), &module) &&
        GetModuleFileNameA(module, path, sizeof path)) {
        const char* base = strrchr(path, '\\');
        snprintf(out, size, "%s+0x%x", base ? base + 1 : path,
                 unsigned(address - reinterpret_cast<uintptr_t>(module)));
    } else {
        snprintf(out, size, "0x%08x", unsigned(address));
    }
}

// Runs in place of the crashed code, on the crashing thread: raises the error (never returns).
void CrashToError()
{
    lua_State* L = g_crashL;
    g_crashL = nullptr;
    Log("scripts: %s; the game may be unsteady from here", g_crashMessage);
    // The script's line that made the call: the first frame up from the native function that has one (a pcall or
    // another native function can sit between them).
    lua_Debug ar;
    for (int level = 1; lua_getinfo(L, level, "sl", &ar); ++level)
        if (ar.currentline > 0) {
            lua_pushfstring(L, "%s:%d: %s", ar.short_src, ar.currentline, g_crashMessage);
            lua_error(L);
        }
    lua_pushstring(L, g_crashMessage);
    lua_error(L);
}

LONG CALLBACK OnException(EXCEPTION_POINTERS* e)
{
    const char* what = Describe(e->ExceptionRecord->ExceptionCode);
    if (!what || g_crashL)
        return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT* c = e->ContextRecord;
    DWORD thread = GetCurrentThreadId();
    int depth = g_depth;
    while (depth > 0 && g_stack[depth - 1].frame <= c->Esp)  // returned, or left by a Lua error: not live
        --depth;
    if (depth == 0 || g_stack[depth - 1].thread != thread)
        return EXCEPTION_CONTINUE_SEARCH;
    const Entry& entry = g_stack[depth - 1];
    g_depth = depth - 1;
    char at[160];
    Where(uintptr_t(e->ExceptionRecord->ExceptionAddress), at, sizeof at);
    uintptr_t pc = uintptr_t(e->ExceptionRecord->ExceptionAddress);
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->NumberParameters >= 2 &&
        e->ExceptionRecord->ExceptionInformation[1] == pc) {
        snprintf(g_crashMessage, sizeof g_crashMessage, "%s crashed: it called address 0x%08x, where there is no code",
                 entry.name, unsigned(pc));
    } else if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION &&
               e->ExceptionRecord->NumberParameters >= 2) {
        ULONG_PTR kind = e->ExceptionRecord->ExceptionInformation[0];
        snprintf(g_crashMessage, sizeof g_crashMessage, "%s crashed: %s %s 0x%08x at %s", entry.name, what,
                 kind == 1 ? "writing" : kind == 8 ? "executing" : "reading",
                 unsigned(e->ExceptionRecord->ExceptionInformation[1]), at);
    } else {
        snprintf(g_crashMessage, sizeof g_crashMessage, "%s crashed: %s at %s", entry.name, what, at);
    }
    g_crashL = entry.L;
    DWORD sp = (c->Esp - 2048) & ~DWORD(15);
    sp -= 4;
    *reinterpret_cast<DWORD*>(sp) = 0;  // CrashToError's return address: it never returns
    c->Esp = sp;
    c->Eip = DWORD(reinterpret_cast<uintptr_t>(&CrashToError));
    c->EFlags &= ~DWORD(0x400);  // the direction flag, as a call expects it
    return EXCEPTION_CONTINUE_EXECUTION;
}

int Guarded(lua_State* L)
{
    auto f = reinterpret_cast<lua_CFunction>(lua_tolightuserdata(L, lua_upvalueindex(1)));
    auto name = static_cast<const char*>(lua_tolightuserdata(L, lua_upvalueindex(2)));
    return GuardedCall(L, f, name);
}

const char* Intern(const char* name)
{
    static std::set<std::string> names;
    return names.insert(name ? name : "a native function").first->c_str();
}

}  // namespace

int GuardedCall(lua_State* L, lua_CFunction f, const char* name)
{
#ifdef _MSC_VER
    uintptr_t frame = reinterpret_cast<uintptr_t>(_AddressOfReturnAddress());
#else
    uintptr_t frame = reinterpret_cast<uintptr_t>(__builtin_frame_address(0));
#endif
    DWORD thread = GetCurrentThreadId();
    int depth = g_depth;
    while (depth > 0 && g_stack[depth - 1].frame <= frame)  // calls a Lua error left: below this one, so gone
        --depth;
    int mine = depth;
    if (depth < kMaxDepth)
        g_stack[depth++] = {L, name, frame, thread};
    g_depth = depth;
    int results = f(L);
    g_depth = mine;
    return results;
}

void PushGuarded(lua_State* L, lua_CFunction f, const char* debugname)
{
    const char* name = Intern(debugname);
    lua_pushlightuserdata(L, reinterpret_cast<void*>(f));
    lua_pushlightuserdata(L, const_cast<char*>(name));
    lua_pushcclosurek(L, Guarded, name, 2, nullptr);
}

GuardScope::GuardScope() : depth_(g_depth) {}
GuardScope::~GuardScope() { g_depth = depth_; }

const char* GuardedCallOnThread(DWORD thread)
{
    for (int i = g_depth - 1; i >= 0; --i)
        if (g_stack[i].thread == thread)
            return g_stack[i].name;
    return nullptr;
}

void InstallGuard()
{
    static bool installed = false;
    if (!installed && AddVectoredExceptionHandler(1, OnException))
        installed = true;
}

}  // namespace ribosome

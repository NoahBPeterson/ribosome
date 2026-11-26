// Luau runtime: compile and run the startup scripts in a sandbox, and call their event handlers.
//
// The Luau state lives for the whole game. Scripts register handlers with ribosome.on(event, function) while
// they start; game hooks call them later, on the game's own threads, one at a time (g_vm).
//
// The scheduler (the `task` library, after Roblox's): task.wait(seconds) pauses the running task, and works at a
// script's top level and inside task.spawn / task.delay; task.spawn(fn, ...) runs fn now as a task;
// task.delay(seconds, fn, ...) runs it later. Event handlers can't wait (they run while the game waits for
// them); they can spawn a task that does. RunScheduler, called once per frame after Present, resumes the tasks
// whose time has come. Every run of script code has a time limit (kBudgetMs; kStartupBudgetMs for a script's
// first run): a script that runs longer without waiting is stopped with an error, so it can't freeze the game.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "lua.h"
#include "luacode.h"
#include "lualib.h"

#include "core.h"

namespace ribosome {

namespace {

// print(...) writes to ribosome.log, prefixed with the script's name.
int LuaPrint(lua_State* L)
{
    std::string line;
    int n = lua_gettop(L);
    for (int i = 1; i <= n; ++i) {
        size_t len;
        const char* s = luaL_tolstring(L, i, &len);
        if (i > 1)
            line += '\t';
        line.append(s, len);
        lua_pop(L, 1);
    }
    lua_Debug ar;
    const char* src = lua_getinfo(L, 1, "s", &ar) ? ar.short_src : "?";
    Log("[%s] %s", src, line.c_str());
    return 0;
}

lua_State* g_L = nullptr;
CRITICAL_SECTION g_vm;
std::map<std::string, std::vector<int>> g_handlers;  // event -> registry references of the handlers
volatile LONG g_handlerCount = 0;

const char* const kEvents[] = {"combat.beforeHit", "combat.afterHit"};

constexpr double kBudgetMs = 100, kStartupBudgetMs = 2000;
LARGE_INTEGER g_qpf;
double g_deadline = 0;  // ms on the Now() clock; 0 = no limit

double Now()
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) * 1000.0 / double(g_qpf.QuadPart);
}

void Interrupt(lua_State* L, int gc)
{
    if (gc >= 0 || g_deadline == 0 || Now() < g_deadline)
        return;
    g_deadline = 0;
    luaL_error(L, "ran for more than its time limit without waiting; stopped");
}

struct Task {
    int thread;     // registry reference
    double wakeAt;  // Now() ms
    int nargs;      // values left on the thread's stack for its first resume
};
std::vector<Task> g_tasks;

// Resume a task's thread; logs its error, and keeps a registry reference only while it is waiting.
void Resume(lua_State* T, int ref, int nargs, double budgetMs)
{
    g_deadline = Now() + budgetMs;
    int rc = lua_resume(T, nullptr, nargs);
    g_deadline = 0;
    if (rc == LUA_YIELD) {
        // task.wait queued it again under its own reference
    } else if (rc != LUA_OK) {
        Log("error: %s", lua_tostring(T, -1));
    }
    if (ref)
        lua_unref(T, ref);
}

int TaskWait(lua_State* L)
{
    double seconds = luaL_optnumber(L, 1, 0);
    if (!lua_isyieldable(L))
        luaL_error(L, "task.wait can't be used in an event handler; use task.spawn there");
    lua_pushthread(L);
    g_tasks.push_back({lua_ref(L, -1), Now() + seconds * 1000.0, 0});
    lua_pop(L, 1);
    return lua_yield(L, 0);
}

// A new task thread running the function at `fn`, with the arguments after it; returns its reference.
int NewTask(lua_State* L, int fn, double wakeAt)
{
    int top = lua_gettop(L);
    lua_State* T = lua_newthread(L);
    luaL_sandboxthread(T);
    int nargs = top - fn;
    for (int i = fn; i <= top; ++i)
        lua_pushvalue(L, i);
    lua_xmove(L, T, nargs + 1);
    int ref = lua_ref(L, -1);
    lua_pop(L, 1);
    g_tasks.push_back({ref, wakeAt, nargs});
    return ref;
}

int TaskSpawn(lua_State* L)
{
    luaL_checktype(L, 1, LUA_TFUNCTION);
    NewTask(L, 1, 0);  // due at once: resumed by the next RunScheduler
    return 0;
}

int TaskDelay(lua_State* L)
{
    double seconds = luaL_checknumber(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    NewTask(L, 2, Now() + seconds * 1000.0);
    return 0;
}

// ribosome.on(event, handler)
int LuaOn(lua_State* L)
{
    const char* event = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    bool known = false;
    for (const char* e : kEvents)
        known = known || strcmp(e, event) == 0;
    if (!known)
        luaL_error(L, "unknown event '%s'", event);
    lua_pushvalue(L, 2);
    g_handlers[event].push_back(lua_ref(L, -1));
    lua_pop(L, 1);
    InterlockedIncrement(&g_handlerCount);
    return 0;
}

bool ReadFile(const std::wstring& path, std::string& out)
{
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f)
        return false;
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0)
        out.append(buf, n);
    fclose(f);
    return true;
}

}  // namespace

void RunScripts(const GameBuild& build)
{
    std::wstring dir = HomeDir() + L"scripts\\";
    std::vector<std::wstring> names;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"*.luau").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                names.push_back(fd.cFileName);
        while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::sort(names.begin(), names.end());
    Log("%u script(s) in %s", (unsigned)names.size(), Utf8(dir).c_str());
    if (names.empty())
        return;

    InitializeCriticalSection(&g_vm);
    QueryPerformanceFrequency(&g_qpf);
    EnterCriticalSection(&g_vm);
    lua_State* L = luaL_newstate();
    lua_callbacks(L)->interrupt = Interrupt;
    luaL_openlibs(L);  // Luau's standard libraries hold no file, process or network access
    lua_pushcfunction(L, LuaPrint, "print");
    lua_setglobal(L, "print");
    lua_newtable(L);
    lua_pushstring(L, kVersion);
    lua_setfield(L, -2, "version");
    lua_pushstring(L, build.game);
    lua_setfield(L, -2, "game");
    lua_pushstring(L, build.store);
    lua_setfield(L, -2, "store");
    lua_pushstring(L, build.id);
    lua_setfield(L, -2, "build");
    lua_pushcfunction(L, LuaOn, "on");
    lua_setfield(L, -2, "on");
    lua_setglobal(L, "ribosome");
    RegisterHandles(L);
    lua_newtable(L);
    lua_pushcfunction(L, TaskWait, "wait");
    lua_setfield(L, -2, "wait");
    lua_pushcfunction(L, TaskSpawn, "spawn");
    lua_setfield(L, -2, "spawn");
    lua_pushcfunction(L, TaskDelay, "delay");
    lua_setfield(L, -2, "delay");
    lua_setglobal(L, "task");
    luaL_sandbox(L);  // globals and libraries become read-only

    for (const std::wstring& name : names) {
        std::string src;
        std::string chunk = "=" + Utf8(name);
        if (!ReadFile(dir + name, src)) {
            Log("[%s] cannot read the file", chunk.c_str() + 1);
            continue;
        }
        size_t size = 0;
        char* bytecode = luau_compile(src.data(), src.size(), nullptr, &size);
        lua_State* T = lua_newthread(L);  // each script gets its own thread and sandboxed environment
        luaL_sandboxthread(T);
        int rc = luau_load(T, chunk.c_str(), bytecode, size, 0);
        free(bytecode);
        if (rc != 0) {
            Log("[%s] error: %s", chunk.c_str() + 1, lua_tostring(T, -1));
        } else {
            lua_pushvalue(L, -1);  // the thread: referenced while it runs, released by Resume
            Resume(T, lua_ref(L, -1), 0, kStartupBudgetMs);
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    g_L = L;  // kept: the handlers live in it
    LeaveCriticalSection(&g_vm);
}

void RunScheduler()
{
    if (!g_L || g_tasks.empty())
        return;
    EnterCriticalSection(&g_vm);
    double now = Now();
    std::vector<Task> due;
    for (size_t i = 0; i < g_tasks.size();)
        if (g_tasks[i].wakeAt <= now) {
            due.push_back(g_tasks[i]);
            g_tasks.erase(g_tasks.begin() + i);
        } else {
            ++i;
        }
    for (const Task& t : due) {
        lua_getref(g_L, t.thread);
        lua_State* T = lua_tothread(g_L, -1);
        lua_pop(g_L, 1);  // still referenced until Resume releases it
        if (T)
            Resume(T, t.thread, t.nargs, kBudgetMs);
    }
    LeaveCriticalSection(&g_vm);
}

bool HasHandlers(const char* event)
{
    if (!g_handlerCount)
        return false;
    EnterCriticalSection(&g_vm);
    auto it = g_handlers.find(event);
    bool any = it != g_handlers.end() && !it->second.empty();
    LeaveCriticalSection(&g_vm);
    return any;
}

void EmitEvent(const char* event, const std::function<void(lua_State*)>& fill, const std::function<void(lua_State*)>& read)
{
    if (!g_L)
        return;
    EnterCriticalSection(&g_vm);
    auto it = g_handlers.find(event);
    if (it != g_handlers.end() && !it->second.empty()) {
        lua_State* L = g_L;
        int top = lua_gettop(L);
        lua_newtable(L);
        fill(L);
        std::vector<int> refs = it->second;  // a handler may register more
        for (int ref : refs) {
            lua_getref(L, ref);
            lua_pushvalue(L, top + 1);  // every handler gets the same table: changes pass along
            g_deadline = Now() + kBudgetMs;
            int rc = lua_pcall(L, 1, 0, 0);
            g_deadline = 0;
            if (rc != 0) {
                Log("[%s] error: %s", event, lua_tostring(L, -1));
                lua_pop(L, 1);
            }
        }
        if (read)
            read(L);
        lua_settop(L, top);
    }
    LeaveCriticalSection(&g_vm);
}

}  // namespace ribosome

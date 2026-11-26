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
#include "manifest.h"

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

// CPU time this thread has used, in ms. The limit counts this, not wall time: a frame where Windows takes the
// thread away (another program, a disk write that blocks, the GPU driver) is not the script's fault.
double ThreadCpuMs()
{
    FILETIME created, exited, kernel, user;
    if (!GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user))
        return 0;
    auto ms = [](const FILETIME& f) { return double((ULONGLONG(f.dwHighDateTime) << 32) | f.dwLowDateTime) / 10000.0; };
    return ms(kernel) + ms(user);
}
double g_budgetMs = 0, g_cpuStart = 0;  // the running limit, and the thread's CPU time when it started

void StartLimit(double budgetMs)
{
    g_budgetMs = budgetMs;
    g_cpuStart = ThreadCpuMs();
    g_deadline = Now() + budgetMs;
}

void Interrupt(lua_State* L, int gc)
{
    // Cheap test first (wall time); CPU time is read only once wall time is past the limit. CPU time can't run
    // ahead of wall time, so this never stops code that is within its limit.
    if (gc >= 0 || g_deadline == 0 || Now() < g_deadline)
        return;
    double used = ThreadCpuMs() - g_cpuStart;
    if (used < g_budgetMs) {
        g_deadline = Now() + (g_budgetMs - used);  // check again when the rest could have been used
        return;
    }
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
    StartLimit(budgetMs);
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

struct Mod {
    std::wstring folder;  // the mod's folder, with a trailing backslash
    std::string name;     // the folder's name, for messages
    Manifest manifest;
};

bool Exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

// Every mod folder whose manifest is clean, in load order (each after the mods it depends on).
std::vector<Mod> FindMods()
{
    std::wstring root = HomeDir() + L"mods\\";
    std::vector<Mod> found;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((root + L"*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring n = fd.cFileName;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && n != L"." && n != L"..")
                found.push_back({root + n + L"\\", Utf8(n), {}});
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::sort(found.begin(), found.end(), [](const Mod& a, const Mod& b) { return a.name < b.name; });

    std::vector<Mod> ok;
    std::map<std::string, size_t> byId;
    for (Mod& m : found) {
        std::string src;
        if (!ReadFile(m.folder + L"mod.luau", src)) {
            Log("mods: %s has no mod.luau, so it isn't a mod; skipped (docs/manifest.md says how to write one)", m.name.c_str());
            continue;
        }
        std::vector<std::string> errors;
        if (!ReadManifest(m.name + "/mod.luau", src, kVersion, m.manifest, errors)) {
            for (const std::string& e : errors)
                Log("mods: %s", e.c_str());
            Log("mods: %s not loaded: its manifest has %u error(s)", m.name.c_str(), (unsigned)errors.size());
            continue;
        }
        if (!Exists(m.folder + L"init.luau")) {
            Log("mods: %s not loaded: it has no init.luau (the mod's code)", m.name.c_str());
            continue;
        }
        auto dup = byId.find(m.manifest.id);
        if (dup != byId.end()) {
            Log("mods: %s not loaded: %s has the same id, \"%s\"", m.name.c_str(), ok[dup->second].name.c_str(),
                m.manifest.id.c_str());
            continue;
        }
        byId[m.manifest.id] = ok.size();
        ok.push_back(m);
    }

    // Load order: dependencies first. A mod whose dependency is missing, too old, cyclic or failed doesn't load.
    std::vector<int> state(ok.size(), 0);  // 0 new, 1 visiting, 2 placed, 3 failed
    std::vector<Mod> order;
    std::function<bool(size_t)> visit = [&](size_t i) -> bool {
        if (state[i] == 2)
            return true;
        if (state[i] == 3)
            return false;
        if (state[i] == 1) {
            Log("mods: %s is part of a dependency cycle; mods in a cycle don't load", ok[i].name.c_str());
            state[i] = 3;
            return false;
        }
        state[i] = 1;
        for (const auto& [dep, need] : ok[i].manifest.dependencies) {
            auto it = byId.find(dep);
            std::string why;
            if (it == byId.end())
                why = "it needs " + dep + ", which isn't installed (or didn't load)";
            else if (!VersionAtLeast(ok[it->second].manifest.version, need))
                why = "it needs " + dep + " " + need + " or newer, and " + ok[it->second].manifest.version + " is installed";
            else if (!visit(it->second))
                why = "it needs " + dep + ", which didn't load";
            if (!why.empty()) {
                if (state[i] != 3)
                    Log("mods: %s not loaded: %s", ok[i].name.c_str(), why.c_str());
                state[i] = 3;
                return false;
            }
        }
        state[i] = 2;
        order.push_back(ok[i]);
        return true;
    };
    for (size_t i = 0; i < ok.size(); ++i)
        visit(i);
    return order;
}

}  // namespace

void RunScripts(const GameBuild& build)
{
    if (Exists(HomeDir() + L"scripts")) {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((HomeDir() + L"scripts\\*.luau").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            FindClose(h);
            Log("scripts\\ is no longer read: each script is now a mod, a folder in mods\\ with mod.luau and init.luau "
                "(docs/manifest.md)");
        }
    }
    std::vector<Mod> mods = FindMods();
    std::string list;
    for (const Mod& m : mods)
        list += (list.empty() ? "" : ", ") + m.manifest.id + " " + m.manifest.version;
    Log("mods: %u to load%s%s", (unsigned)mods.size(), mods.empty() ? "" : ": ", list.c_str());
    if (mods.empty())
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

    for (const Mod& mod : mods) {
        std::string src;
        std::string chunk = "=" + mod.name + "/init.luau";
        if (!ReadFile(mod.folder + L"init.luau", src)) {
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
            StartLimit(kBudgetMs);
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

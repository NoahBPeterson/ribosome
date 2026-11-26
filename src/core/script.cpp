// Luau runtime: compile and run the startup scripts in a sandbox, and call their event handlers.
//
// The Luau state lives for the whole game. Scripts register handlers with ribosome.on(event, function) while
// they start; game hooks call them later, on the game's own threads, one at a time (g_vm).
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
    lua_State* L = luaL_newstate();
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
        if (rc == 0)
            rc = lua_pcall(T, 0, 0, 0);
        if (rc != 0)
            Log("[%s] error: %s", chunk.c_str() + 1, lua_tostring(T, -1));
        lua_pop(L, 1);
    }
    g_L = L;  // kept: the handlers live in it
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
            if (lua_pcall(L, 1, 0, 0) != 0) {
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

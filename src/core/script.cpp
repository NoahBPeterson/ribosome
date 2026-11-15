// Luau runtime: compile and run the startup scripts in a sandbox.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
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
    lua_setglobal(L, "ribosome");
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
    lua_close(L);
}

}  // namespace ribosome

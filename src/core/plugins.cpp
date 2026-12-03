// Native plugins: the DLLs in <home>\plugins\, loaded at startup through the C interface in
// include/ribosome_plugin.h. Each gets its own RibosomeApi (its name in `plugin`); the services behind it are the
// core's own: the hook service (HookFunction), the function table, the D3D9 hooks' frame and reset points, and
// the scripts' `plugins` table.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "lua.h"
#include "lualib.h"

#include "core.h"
#include "ribosome_plugin.h"

namespace ribosome {

namespace {

struct ScriptFunction {
    std::string name;
    RibosomeScriptFunction function;
    void* user;
};

struct Plugin {
    std::string name;
    HMODULE module = nullptr;
    RibosomeApi api = {};
    std::vector<std::unique_ptr<ScriptFunction>> functions;
};

struct FrameCallback {
    RibosomeFrameCallback callback;
    void* user;
};
struct ResetCallback {
    RibosomeResetCallback callback;
    void* user;
};

std::vector<std::unique_ptr<Plugin>> g_plugins;
std::vector<FrameCallback> g_frame;
std::vector<ResetCallback> g_reset;
GameBuild g_build;
Plugin* g_initializing = nullptr;  // the plugin inside ribosome_plugin_init

Plugin* Named(const char* name)
{
    for (auto& p : g_plugins)
        if (name && p->name == name)
            return p.get();
    return nullptr;
}

const char* Who(const char* plugin)
{
    Plugin* p = Named(plugin);
    return p ? p->name.c_str() : "an unknown plugin";
}

void ApiLog(const char* plugin, const char* message)
{
    Log("[%s] %s", Who(plugin), message ? message : "");
}

uintptr_t ApiFindFunction(const char* name, const char* declaration)
{
    uintptr_t address = name ? FindFunction(name, declaration) : 0;
    if (!address || (!FunctionHooked(address) && !VerifyFunction(name, address, true)))
        return 0;
    return Live(address);
}

uintptr_t ApiLive(uintptr_t linkTime)
{
    return Live(linkTime);
}

int ApiHook(const char* plugin, const char* name, const char* declaration, void* detour, void** original)
{
    Plugin* p = Named(plugin);
    if (!p || !name || !detour || !original) {
        Log("plugins: hook of %s refused: %s", name ? name : "(no name)",
            !p ? "the plugin name isn't a loaded plugin's (pass api->plugin)" : "no detour or no place for the original");
        return 1;
    }
    return HookFunction(p->name.c_str(), name, declaration, detour, original) ? 0 : 1;
}

void* ApiDevice()
{
    void* dev = nullptr;
    ReadMem(Live(kD3D9Device), &dev, sizeof dev);
    return dev;
}

int ApiOnFrame(const char* plugin, RibosomeFrameCallback callback, void* user)
{
    if (!Named(plugin) || !callback)
        return 1;
    g_frame.push_back({callback, user});  // startup only (before the first frame), so no lock
    return 0;
}

int ApiOnReset(const char* plugin, RibosomeResetCallback callback, void* user)
{
    if (!Named(plugin) || !callback)
        return 1;
    g_reset.push_back({callback, user});
    return 0;
}

int ApiAddScriptFunction(const char* plugin, const char* name, RibosomeScriptFunction function, void* user)
{
    Plugin* p = Named(plugin);
    if (!p || p != g_initializing || !name || !*name || !function) {
        Log("plugins: script function %s refused: %s", name ? name : "(no name)",
            p && p != g_initializing ? "only during ribosome_plugin_init" : "no plugin name, name or function");
        return 1;
    }
    for (auto& f : p->functions)
        if (f->name == name) {
            Log("[%s] script function %s added twice; the second is ignored", p->name.c_str(), name);
            return 1;
        }
    p->functions.push_back(std::make_unique<ScriptFunction>(ScriptFunction{name, function, user}));
    return 0;
}

// A script's call of a plugin function: the arguments become RibosomeValues, the result a Luau value.
int CallScriptFunction(lua_State* L)
{
    auto* f = static_cast<ScriptFunction*>(lua_touserdata(L, lua_upvalueindex(1)));
    int n = lua_gettop(L);
    std::vector<RibosomeValue> args(n);
    for (int i = 0; i < n; ++i) {
        RibosomeValue& v = args[i];
        switch (lua_type(L, i + 1)) {
        case LUA_TBOOLEAN:
            v.type = RIBOSOME_BOOLEAN;
            v.boolean = lua_toboolean(L, i + 1);
            break;
        case LUA_TNUMBER:
            v.type = RIBOSOME_NUMBER;
            v.number = lua_tonumber(L, i + 1);
            break;
        case LUA_TSTRING:
            v.type = RIBOSOME_STRING;
            v.string = lua_tolstring(L, i + 1, &v.length);
            break;
        default:
            v.type = RIBOSOME_NIL;
        }
    }
    RibosomeValue result = {};
    char error[512] = {};
    int failed = f->function(f->user, args.data(), n, &result, error, sizeof error);
    if (failed) {
        error[sizeof error - 1] = 0;
        luaL_error(L, "%s: %s", f->name.c_str(), error[0] ? error : "failed");
    }
    switch (result.type) {
    case RIBOSOME_BOOLEAN:
        lua_pushboolean(L, result.boolean);
        break;
    case RIBOSOME_NUMBER:
        lua_pushnumber(L, result.number);
        break;
    case RIBOSOME_STRING:
        if (result.string)
            lua_pushlstring(L, result.string, result.length ? result.length : strlen(result.string));
        else
            lua_pushnil(L);
        break;
    default:
        lua_pushnil(L);
    }
    return 1;
}

}  // namespace

void LoadPlugins(const GameBuild& build)
{
    g_build = build;
    std::wstring dir = HomeDir() + L"plugins\\";
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"*.dll").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::vector<std::wstring> files;
    do
        files.push_back(fd.cFileName);
    while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(files.begin(), files.end());  // the same order every time
    for (const std::wstring& file : files) {
        std::string name = Utf8(file.substr(0, file.size() - 4));
        if (Named(name.c_str())) {
            Log("plugins: %s twice; the second is skipped", name.c_str());
            continue;
        }
        HMODULE m = LoadLibraryW((dir + file).c_str());
        if (!m) {
            Log("plugins: %s didn't load (Windows error %lu)", name.c_str(), GetLastError());
            continue;
        }
        auto init = reinterpret_cast<RibosomePluginInit>(GetProcAddress(m, "ribosome_plugin_init"));
        if (!init) {
            Log("plugins: %s has no ribosome_plugin_init export; unloaded", name.c_str());
            FreeLibrary(m);
            continue;
        }
        auto p = std::make_unique<Plugin>();
        p->name = name;
        p->module = m;
        RibosomeApi& a = p->api;
        a.size = sizeof(RibosomeApi);
        a.version = RIBOSOME_API_VERSION;
        a.ribosome_version = kVersion;
        a.game = g_build.game;
        a.store = g_build.store;
        a.build = g_build.id;
        a.plugin = p->name.c_str();
        a.log = ApiLog;
        a.find_function = ApiFindFunction;
        a.live = ApiLive;
        a.hook = ApiHook;
        a.device = ApiDevice;
        a.on_frame = ApiOnFrame;
        a.on_reset = ApiOnReset;
        a.add_script_function = ApiAddScriptFunction;
        Plugin* raw = p.get();
        g_plugins.push_back(std::move(p));
        g_initializing = raw;
        size_t frames = g_frame.size(), resets = g_reset.size();
        int rc = init(&raw->api);
        g_initializing = nullptr;
        if (rc != 0) {
            // its callbacks and script functions go; the DLL stays mapped, as hooks it made can't be taken back
            g_frame.resize(frames);
            g_reset.resize(resets);
            Log("plugins: %s's ribosome_plugin_init returned %d; turned off", raw->name.c_str(), rc);
            g_plugins.pop_back();
            continue;
        }
        Log("plugins: %s loaded (%u script functions)", raw->name.c_str(), unsigned(raw->functions.size()));
    }
}

void RegisterPluginFunctions(lua_State* L)
{
    lua_newtable(L);
    for (auto& p : g_plugins) {
        lua_newtable(L);
        for (auto& f : p->functions) {
            lua_pushlightuserdata(L, f.get());
            lua_pushcclosure(L, CallScriptFunction, f->name.c_str(), 1);
            lua_setfield(L, -2, f->name.c_str());
        }
        lua_setfield(L, -2, p->name.c_str());
    }
    lua_setglobal(L, "plugins");
}

void RunPluginFrame(void* device)
{
    for (const FrameCallback& f : g_frame)
        f.callback(f.user, device);
}

void RunPluginReset(void* device, bool before)
{
    for (const ResetCallback& r : g_reset)
        r.callback(r.user, device, before ? 1 : 0);
}

}  // namespace ribosome

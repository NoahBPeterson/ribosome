// Native plugins: the DLLs in <home>\plugins\, loaded at startup through the C interface in
// include/ribosome_plugin.h. Each gets its own RibosomeApi (its name in `plugin`); the services behind it are the
// core's own: the hook service (HookFunction), the function table, the D3D9 hooks' frame and reset points, the
// scripts' `plugins` table, ribosome.ini, the options screen's Image quality tab (options.cpp reads the choices),
// hotkeys (polled after each Present, reserved against mods' bindings) and render layers.
//
// Render layers go into Spore's renderer like the game's own (facts from the decompilation, both 2024 executables):
//   cRenderer vtable +0x4c: SetLayer(cILayer*, layerNumber, flags); thiscall, takes the renderer's lock
//   cILayer vtable as cRenderer::Render calls it: AddRef +0x0, Release +0x4, (destructor) +0x8, DrawLayer +0xc
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "lua.h"
#include "lualib.h"
#include "guard.h"

#include "core.h"
#include "ribosome_plugin.h"

struct IDirect3DDevice9;
struct IDirect3DSurface9;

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

struct DeviceHook {
    std::string plugin;
    int slot;
    void* detour;
    void** original;
};
struct ShotTaker {
    std::string plugin;
    RibosomeScreenshotCallback callback;
    void* user;
};

struct PluginHotkey {
    KeyCombo key;
    std::string plugin, what;
    RibosomeHotkeyCallback callback;
    void* user;
    bool wasDown;
};

// A render layer as Spore's renderer sees it (a cILayer): calls from thiscall game code arrive through
// __fastcall with an unused edx argument.
struct RenderLayer {
    const void* const* vtbl;
    volatile LONG refs;
    uint32_t number;
    std::string plugin;
    RibosomeLayerCallback callback;
    void* user;
};
int __fastcall LayerAddRef(RenderLayer* self, void*) { return InterlockedIncrement(&self->refs); }
int __fastcall LayerRelease(RenderLayer* self, void*) { return InterlockedDecrement(&self->refs); }  // never freed
int __fastcall LayerDestroy(RenderLayer*, void*) { return 0; }
void __fastcall LayerDraw(RenderLayer* self, void*, uint32_t, uint32_t, void*, void*)
{
    void* dev = nullptr;
    ReadMem(Live(kD3D9Device), &dev, sizeof dev);
    if (dev)
        self->callback(self->user, dev);
}
const void* const kLayerVtbl[] = {reinterpret_cast<const void*>(&LayerAddRef), reinterpret_cast<const void*>(&LayerRelease),
                                  reinterpret_cast<const void*>(&LayerDestroy), reinterpret_cast<const void*>(&LayerDraw)};
constexpr uint32_t kSetLayerOffset = 0x4c;

std::vector<std::unique_ptr<Plugin>> g_plugins;
std::vector<FrameCallback> g_frame;
std::vector<ResetCallback> g_reset;
std::vector<PluginHotkey> g_hotkeys;
std::vector<std::unique_ptr<RenderLayer>> g_layers;
std::vector<PluginChoice> g_choices;
std::vector<DeviceHook> g_deviceHooks;
std::vector<FrameCallback> g_deviceReady;
std::vector<ShotTaker> g_shotTakers;
std::string g_home, g_locale;
GameBuild g_build;
Plugin* g_initializing = nullptr;  // the plugin inside ribosome_plugin_init

// The binary layout version 2 promises (32-bit): plugins built with MSVC or MinGW must agree with it.
static_assert(sizeof(void*) == 4, "Ribosome and its plugins are 32-bit");
static_assert(offsetof(RibosomeValue, number) == 8 && sizeof(RibosomeValue) == 24, "RibosomeValue's layout");
static_assert(offsetof(RibosomeChoice, key) == 4 && sizeof(RibosomeChoice) == 40, "RibosomeChoice's layout");
static_assert(offsetof(RibosomeApi, home) == 60 && offsetof(RibosomeApi, word) == 120, "RibosomeApi's version 2 layout");
static_assert(sizeof(RibosomeApi) == 124, "RibosomeApi's version 3 layout");
// A version 2 plugin's RibosomeChoice: everything up to `describe`.
constexpr uint32_t kChoiceV2Size = offsetof(RibosomeChoice, describe) + sizeof(void*);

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

const char* ApiWord(const char* plugin, const char* key, const char* english)
{
    return plugin && key ? Word(plugin, key, english ? english : "") : (english ? english : "");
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

// Only during ribosome_plugin_init: the services that shape what the player sees are fixed before scripts start.
Plugin* Initializing(const char* plugin, const char* what, const char* name)
{
    Plugin* p = Named(plugin);
    if (p && p == g_initializing)
        return p;
    Log("plugins: %s %s refused: %s", what, name ? name : "", p ? "only during ribosome_plugin_init" : "no plugin name");
    return nullptr;
}

int ApiOnFrame(const char* plugin, RibosomeFrameCallback callback, void* user)
{
    if (!Initializing(plugin, "frame callback", nullptr) || !callback)
        return 1;
    g_frame.push_back({callback, user});  // startup only (before the first frame), so no lock
    return 0;
}

int ApiOnReset(const char* plugin, RibosomeResetCallback callback, void* user)
{
    if (!Initializing(plugin, "reset callback", nullptr) || !callback)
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

std::wstring Wide(const char* s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1)
        MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    return w;
}

int ApiSetting(const char* plugin, const char* key, int fallback)
{
    Plugin* p = Named(plugin);
    if (!p || !key)
        return fallback;
    return IniInt(Wide(p->name.c_str()).c_str(), Wide(key).c_str(), fallback);
}

void ApiSetSetting(const char* plugin, const char* key, int value)
{
    Plugin* p = Named(plugin);
    if (!p || !key || !*key)
        return;
    WritePrivateProfileStringW(Wide(p->name.c_str()).c_str(), Wide(key).c_str(), std::to_wstring(value).c_str(),
                               (HomeDir() + L"ribosome.ini").c_str());
}

int ApiAddRenderLayer(const char* plugin, uint32_t number, RibosomeLayerCallback callback, void* user)
{
    char name[16];
    snprintf(name, sizeof name, "%u", number);
    Plugin* p = Initializing(plugin, "render layer", name);
    if (!p || !callback)
        return 1;
    for (auto& l : g_layers)
        if (l->number == number) {
            Log("[%s] render layer %u is already %s's; refused", p->name.c_str(), number, l->plugin.c_str());
            return 1;
        }
    g_layers.push_back(std::make_unique<RenderLayer>(RenderLayer{kLayerVtbl, 1, number, p->name, callback, user}));
    return 0;
}

int ApiAddHotkey(const char* plugin, const char* keys, const char* what, RibosomeHotkeyCallback callback, void* user)
{
    Plugin* p = Initializing(plugin, "hotkey", keys);
    if (!p || !keys || !callback)
        return 1;
    PluginHotkey h{{}, p->name, what && *what ? what : "a plugin's action", callback, user, false};
    std::string error;
    if (!ParseKeyName(keys, h.key, error)) {
        Log("[%s] hotkey \"%s\": %s", p->name.c_str(), keys, error.c_str());
        return 1;
    }
    std::string taken = ReservedKeyOwner(h.key.name);
    if (taken.empty())
        taken = PluginKeyOwner(h.key.name);
    if (!taken.empty()) {
        Log("[%s] hotkey %s is %s; refused", p->name.c_str(), h.key.name.c_str(), taken.c_str());
        return 1;
    }
    g_hotkeys.push_back(h);
    Log("[%s] %s %s", p->name.c_str(), h.key.name.c_str(), h.what.c_str());
    return 0;
}

int ApiAddChoice(const char* plugin, const RibosomeChoice* c)
{
    bool sized = c && c->size >= kChoiceV2Size;
    Plugin* p = Initializing(plugin, "choice", sized && c->key ? c->key : nullptr);
    if (!p)
        return 1;
    if (!sized) {
        Log("[%s] choice refused: set its size to sizeof(RibosomeChoice)", p->name.c_str());
        return 1;
    }
    if (!c->key || !*c->key || !c->label || !c->items || c->count < 1 || c->count > 16) {
        Log("[%s] choice %s refused: it needs a key, a label and 1 to 16 items", p->name.c_str(),
            c->key ? c->key : "(no key)");
        return 1;
    }
    PluginChoice pc{p->name, c->key, c->label, {}, c->first, c->fallback, c->changed, c->user, c->describe};
    for (int i = 0; i < c->count; ++i)
        pc.items.push_back(c->items[i] ? c->items[i] : "");
    g_choices.push_back(std::move(pc));
    return 0;
}

void ApiExempt(int exempt) { ExemptFromSupersampling(exempt != 0); }
int ApiExempted() { return ExemptedFromSupersampling() ? 1 : 0; }
void ApiRebuild() { RequestSceneRebuild(); }

int ApiHookDevice(const char* plugin, int slot, void* detour, void** original)
{
    char name[16];
    snprintf(name, sizeof name, "slot %d", slot);
    Plugin* p = Initializing(plugin, "device hook", name);
    if (!p || !detour || !original || slot < 3 || slot >= kDeviceSlots) {  // 0-2: IUnknown, never hooked
        if (p)
            Log("[%s] device hook on slot %d refused: slots 3 to %d, with a detour and a place for the original",
                p->name.c_str(), slot, kDeviceSlots - 1);
        return 1;
    }
    *original = nullptr;
    g_deviceHooks.push_back({p->name, slot, detour, original});
    return 0;
}

int ApiOnDeviceReady(const char* plugin, RibosomeFrameCallback callback, void* user)
{
    if (!Initializing(plugin, "device callback", nullptr) || !callback)
        return 1;
    g_deviceReady.push_back({callback, user});
    return 0;
}

int ApiOnScreenshot(const char* plugin, RibosomeScreenshotCallback callback, void* user)
{
    Plugin* p = Initializing(plugin, "screenshot callback", nullptr);
    if (!p || !callback)
        return 1;
    g_shotTakers.push_back({p->name, callback, user});
    return 0;
}

int ApiSaveRenderTarget(void* device, void* surface, const char* what)
{
    if (!device || !surface)
        return 1;
    return SaveRenderTarget(static_cast<IDirect3DDevice9*>(device), static_cast<IDirect3DSurface9*>(surface),
                            what ? what : "a plugin's picture")
               ? 0
               : 1;
}

int ApiBackbufferSize(unsigned* width, unsigned* height)
{
    unsigned w = 0, h = 0;
    bool known = BackbufferSize(w, h);
    if (width)
        *width = w;
    if (height)
        *height = h;
    return known ? 1 : 0;
}

// Puts the plugins' layers into Spore's renderer once it exists (it is made after Ribosome starts).
DWORD WINAPI RegisterLayers(void*)
{
    if (strcmp(g_build.id, "spore-2024") != 0 && strcmp(g_build.id, "ga-2024") != 0) {
        Log("plugins: render layers need a known game build (this is %s); not registered", g_build.id);
        return 1;
    }
    for (int tries = 0; tries < 600; ++tries) {
        uint32_t renderer = Renderer();
        if (renderer) {
            uint32_t vtbl = 0, fn = 0;
            if (!ReadMem(renderer, &vtbl, 4) || !ReadMem(vtbl + kSetLayerOffset, &fn, 4)) {
                Log("plugins: renderer %08x has no readable vtable; no render layers", renderer);
                return 1;
            }
            using SetLayerFn = void(__fastcall*)(void* self, void*, void* layer, uint32_t number, uint32_t flags);
            for (auto& l : g_layers) {
                reinterpret_cast<SetLayerFn>(fn)(reinterpret_cast<void*>(renderer), nullptr, l.get(), l->number, 0);
                Log("[%s] render layer %u registered", l->plugin.c_str(), l->number);
            }
            return 0;
        }
        Sleep(500);
    }
    Log("plugins: no renderer after 5 minutes; render layers not registered");
    return 1;
}

// A script's call of a plugin function: the arguments become RibosomeValues, the result a Luau value.
int CallScriptFunctionUnguarded(lua_State* L)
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

std::vector<PluginFile> PluginFiles()
{
    std::vector<PluginFile> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((HomeDir() + L"plugins\\*.dll").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return out;
    do {
        std::wstring file = fd.cFileName;
        std::wstring stem = file.substr(0, file.size() - 4);
        out.push_back({Utf8(stem), Named(Utf8(stem).c_str()) != nullptr, IniInt(L"plugins", stem.c_str(), 1) != 0});
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const PluginFile& a, const PluginFile& b) { return a.name < b.name; });
    return out;
}

void SetPluginEnabled(const std::string& name, bool on)
{
    WritePrivateProfileStringW(L"plugins", Wide(name.c_str()).c_str(), on ? L"1" : L"0",
                               (HomeDir() + L"ribosome.ini").c_str());
    Log("plugins: %s turned %s; it %s when Spore next starts", name.c_str(), on ? "on" : "off",
        on ? "loads" : "stays unloaded");
}

void LoadPlugins(const GameBuild& build)
{
    g_build = build;
    g_home = Utf8(HomeDir());
    g_locale = GameLocale();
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
        if (IniInt(L"plugins", Wide(name.c_str()).c_str(), 1) == 0) {
            Log("plugins: %s is turned off ([plugins] %s=0 in ribosome.ini, or the Mods tab)", name.c_str(), name.c_str());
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
        a.home = g_home.c_str();
        a.locale = g_locale.c_str();
        a.setting = ApiSetting;
        a.set_setting = ApiSetSetting;
        a.add_render_layer = ApiAddRenderLayer;
        a.add_hotkey = ApiAddHotkey;
        a.add_choice = ApiAddChoice;
        a.exempt_from_supersampling = ApiExempt;
        a.backbuffer_size = ApiBackbufferSize;
        a.hook_device = ApiHookDevice;
        a.on_device_ready = ApiOnDeviceReady;
        a.is_exempt_from_supersampling = ApiExempted;
        a.request_scene_rebuild = ApiRebuild;
        a.on_screenshot = ApiOnScreenshot;
        a.save_render_target = ApiSaveRenderTarget;
        a.word = ApiWord;
        Plugin* raw = p.get();
        g_plugins.push_back(std::move(p));
        g_initializing = raw;
        size_t frames = g_frame.size(), resets = g_reset.size(), keys = g_hotkeys.size(), layers = g_layers.size(),
               choices = g_choices.size(), deviceHooks = g_deviceHooks.size(), ready = g_deviceReady.size(),
               takers = g_shotTakers.size();
        int rc = init(&raw->api);
        g_initializing = nullptr;
        if (rc != 0) {
            // its callbacks and script functions go; the DLL stays mapped, as hooks it made can't be taken back
            g_frame.resize(frames);
            g_reset.resize(resets);
            g_hotkeys.resize(keys);
            g_layers.resize(layers);
            g_choices.resize(choices);
            g_deviceHooks.resize(deviceHooks);
            g_deviceReady.resize(ready);
            g_shotTakers.resize(takers);
            Log("plugins: %s's ribosome_plugin_init returned %d; turned off", raw->name.c_str(), rc);
            g_plugins.pop_back();
            continue;
        }
        Log("plugins: %s loaded (%u script functions)", raw->name.c_str(), unsigned(raw->functions.size()));
    }
    if (!g_layers.empty()) {
        HANDLE t = CreateThread(nullptr, 0, RegisterLayers, nullptr, 0, nullptr);
        if (t)
            CloseHandle(t);
    }
}

std::string PluginKeyOwner(const std::string& keys)
{
    for (const PluginHotkey& h : g_hotkeys)
        if (h.key.name == keys)
            return "the plugin " + h.plugin + "'s key (" + h.what + ")";
    return "";
}

const std::vector<PluginChoice>& PluginChoices() { return g_choices; }

void InstallPluginDeviceHooks(void* device)
{
    for (const FrameCallback& r : g_deviceReady)
        r.callback(r.user, device);
    for (const DeviceHook& h : g_deviceHooks) {
        if (ChainDeviceMethod(device, h.slot, h.detour, h.original))
            Log("[%s] device method %d hooked", h.plugin.c_str(), h.slot);
        else
            Log("[%s] device method %d could not be hooked", h.plugin.c_str(), h.slot);
    }
}

bool PluginTakesScreenshot(void* device)
{
    for (const ShotTaker& t : g_shotTakers)
        if (t.callback(t.user, device)) {
            Log("screenshot: %s takes it", t.plugin.c_str());
            return true;
        }
    return false;
}

int PluginChoiceItem(const PluginChoice& c)
{
    int i = ApiSetting(c.plugin.c_str(), c.key.c_str(), c.fallback) - c.first;
    if (i < 0 || i >= (int)c.items.size())
        i = c.fallback - c.first;
    return i >= 0 && i < (int)c.items.size() ? i : 0;
}

void ChoosePluginChoice(size_t index, int item)
{
    if (index >= g_choices.size())
        return;
    const PluginChoice& c = g_choices[index];
    if (item < 0 || item >= (int)c.items.size())
        return;
    ApiSetSetting(c.plugin.c_str(), c.key.c_str(), c.first + item);
    Log("options: %s's %s set to %d (%s)", c.plugin.c_str(), c.key.c_str(), c.first + item, c.items[item].c_str());
    if (c.changed)
        c.changed(c.user, c.first + item);
}

// A plugin's function, with the guard: a crash in the plugin is the call's Lua error.
int CallScriptFunction(lua_State* L)
{
    auto* f = static_cast<ScriptFunction*>(lua_touserdata(L, lua_upvalueindex(1)));
    return GuardedCall(L, CallScriptFunctionUnguarded, f->name.c_str());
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
    for (PluginHotkey& h : g_hotkeys) {
        // exact modifiers, as input.bind: Ctrl+A doesn't fire on Ctrl+Shift+A
        bool down = KeyHeld(h.key.vk) && KeyHeld(VK_CONTROL) == h.key.ctrl && KeyHeld(VK_SHIFT) == h.key.shift &&
                    KeyHeld(VK_MENU) == h.key.alt;
        bool edge = down && !h.wasDown;
        h.wasDown = down;
        if (edge && !HotkeysPaused() && GameInFront())
            h.callback(h.user);
    }
    for (const FrameCallback& f : g_frame)
        f.callback(f.user, device);
}

void RunPluginReset(void* device, bool before)
{
    for (const ResetCallback& r : g_reset)
        r.callback(r.user, device, before ? 1 : 0);
}

}  // namespace ribosome

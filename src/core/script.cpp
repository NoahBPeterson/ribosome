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
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "lua.h"
#include "guard.h"
#include "luacode.h"
#include "lualib.h"

#include "core.h"
#include "manifest.h"

namespace ribosome {

namespace {

std::string CallerMod(lua_State* L);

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
    Log("[%s/init.luau] %s", CallerMod(L).c_str(), line.c_str());
    return 0;
}

lua_State* g_L = nullptr;
CRITICAL_SECTION g_vm;
struct Handler {
    int ref;          // registry reference of the function
    std::string mod;  // the mod's folder: its handlers go when it is turned off, and run in load order
    uint64_t id;      // its connection's id (Connection:disconnect)
};
uint64_t g_nextConnection = 1;
std::map<std::string, std::vector<Handler>> g_handlers;  // event -> handlers, in load order
volatile LONG g_handlerCount = 0;
std::map<std::string, size_t> g_rank;  // loaded mod's folder -> its place in the load order

struct LoadedMod {
    Manifest manifest;
    ModSettings settings;
};
std::map<std::string, LoadedMod> g_loaded;  // folder name -> the mods that run, for settings.get

// The running script's mod: the nearest Lua function on the stack whose chunk is "<folder>/init.luau" (not
// just the caller, which is pcall when a script writes pcall(storage.set, ...)).
std::string CallerMod(lua_State* L)
{
    lua_Debug ar;
    for (int level = 1; lua_getinfo(L, level, "s", &ar); ++level) {
        std::string src = ar.short_src ? ar.short_src : "";
        size_t slash = src.find('/');
        if (slash != std::string::npos && src.compare(slash, std::string::npos, "/init.luau") == 0)
            return src.substr(0, slash);
    }
    return "?";
}

const char* const kConnection = "RibosomeConnection";

// A Connection for scripts: a userdata holding the id of a handler or hotkey (Disconnect, below).
void PushConnection(lua_State* L, uint64_t id)
{
    *static_cast<uint64_t*>(lua_newuserdata(L, sizeof(uint64_t))) = id;
    luaL_getmetatable(L, kConnection);
    lua_setmetatable(L, -2);
}

// Adds a handler and returns its Connection, on the stack.
int AddHandler(lua_State* L, const std::string& event, int fnIndex)
{
    lua_pushvalue(L, fnIndex);
    uint64_t id = g_nextConnection++;
    g_handlers[event].push_back({lua_ref(L, -1), CallerMod(L), id});
    lua_pop(L, 1);
    InterlockedIncrement(&g_handlerCount);
    PushConnection(L, id);
    return 1;
}

const char* const kEvents[] = {"combat.beforeHit", "combat.afterHit", "combat.death"};
// editor.on(name, handler): registered as "editor.<name>" (editor.cpp raises them)
const char* const kEditorEvents[] = {"enter", "leave", "partFromPalette"};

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

}  // namespace

std::string ScriptMod(lua_State* L)
{
    return CallerMod(L);
}

NativeWork::NativeWork() : cpu_(ThreadCpuMs()), wall_(Now()) {}

NativeWork::~NativeWork()
{
    if (g_deadline == 0)
        return;
    g_cpuStart += ThreadCpuMs() - cpu_;
    g_deadline += Now() - wall_;
}

namespace {

struct Task {
    int thread;       // registry reference
    double wakeAt;    // Now() ms
    int nargs;        // values left on the thread's stack for its first resume
    std::string mod;  // the mod's folder: its tasks stop when it is turned off
};
std::vector<Task> g_tasks;

// crashTest(kind): crashes as native code can ([debug] crash_test=1 only): "read" reads address 0, "call" calls
// it; "game" crashes the next frame inside game code, outside any script (the crash reporter's test).
int CrashTest(lua_State* L)
{
    std::string kind = luaL_optstring(L, 1, "read");
    if (kind == "game") {
        CrashNextFrame();
        lua_pushinteger(L, 0);
        return 1;
    }
    volatile int zero = 0;
    if (kind == "call")
        reinterpret_cast<void (*)()>(static_cast<uintptr_t>(zero))();
    else
        lua_pushinteger(L, *reinterpret_cast<volatile int*>(static_cast<uintptr_t>(zero)));
    return 1;
}

// Resume a task's thread; logs its error, and keeps a registry reference only while it is waiting.
void Resume(lua_State* T, int ref, int nargs, double budgetMs)
{
    StartLimit(budgetMs);
    GuardScope guard;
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
    g_tasks.push_back({lua_ref(L, -1), Now() + seconds * 1000.0, 0, CallerMod(L)});
    lua_pop(L, 1);
    return lua_yield(L, 0);
}

// A new task thread running the function at `fn`, with the arguments after it; returns its reference.
int NewTask(lua_State* L, int fn, double wakeAt, const std::string& mod)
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
    g_tasks.push_back({ref, wakeAt, nargs, mod});
    return ref;
}

int TaskSpawn(lua_State* L)
{
    luaL_checktype(L, 1, LUA_TFUNCTION);
    NewTask(L, 1, 0, CallerMod(L));  // due at once: resumed by the next RunScheduler
    return 0;
}

int TaskDelay(lua_State* L)
{
    double seconds = luaL_checknumber(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    NewTask(L, 2, Now() + seconds * 1000.0, CallerMod(L));
    return 0;
}

// input.bind(keys, handler): hotkeys. Polled once per frame in RunScheduler while Spore is the active window;
// a press (not a held key) starts the handler as a task. Modifiers must match exactly, so "Ctrl+H" doesn't fire
// on Ctrl+Shift+H. The game sees the key as well: a binding adds to what the key does, it can't take it away.
struct Hotkey {
    std::string keys;  // canonical, e.g. "Ctrl+Shift+H": what the player presses
    std::string own;   // the key as the mod bound it (canonical); `keys` differs when the player chose another
    std::string mod;   // the mod's folder, for conflict messages
    int vk;
    bool ctrl, shift, alt;
    int fn;  // registry reference
    bool wasDown;
    uint64_t id;  // its connection's id
};
std::vector<Hotkey> g_hotkeys;
bool g_hotkeysPaused = false;  // while the Mods tab waits for a new key (options.cpp)

// Removes the handler or hotkey with this connection id; false when it is already gone.
bool Disconnect(lua_State* L, uint64_t id, bool remove)
{
    for (auto& [event, hs] : g_handlers)
        for (size_t i = 0; i < hs.size(); ++i)
            if (hs[i].id == id) {
                if (remove) {
                    lua_unref(L, hs[i].ref);
                    hs.erase(hs.begin() + i);
                    InterlockedDecrement(&g_handlerCount);
                }
                return true;
            }
    for (size_t i = 0; i < g_hotkeys.size(); ++i)
        if (g_hotkeys[i].id == id) {
            if (remove) {
                lua_unref(L, g_hotkeys[i].fn);
                g_hotkeys.erase(g_hotkeys.begin() + i);
            }
            return true;
        }
    return false;
}

int ConnectionDisconnect(lua_State* L)
{
    Disconnect(L, *static_cast<uint64_t*>(luaL_checkudata(L, 1, kConnection)), true);
    return 0;
}

// connection.connected, connection:disconnect()
int ConnectionIndex(lua_State* L)
{
    uint64_t id = *static_cast<uint64_t*>(luaL_checkudata(L, 1, kConnection));
    const char* key = luaL_checkstring(L, 2);
    if (strcmp(key, "connected") == 0)
        lua_pushboolean(L, Disconnect(L, id, false));
    else if (strcmp(key, "disconnect") == 0)
        lua_pushcfunction(L, ConnectionDisconnect, "disconnect");
    else
        luaL_error(L, "a Connection has no field '%s' (it has connected and disconnect)", key);
    return 1;
}

int ConnectionToString(lua_State* L)
{
    uint64_t id = *static_cast<uint64_t*>(luaL_checkudata(L, 1, kConnection));
    lua_pushstring(L, Disconnect(L, id, false) ? "Connection (connected)" : "Connection (disconnected)");
    return 1;
}

const char* const kReservedKeys[][2] = {  // Ribosome's own (plugins' keys: PluginKeyOwner)
    {"Ctrl+Shift+S", "screenshots"},
};

const char kKeyNames[] = "A-Z, 0-9, F1-F12, Numpad0-Numpad9, Space, Enter, Tab, Escape, Backspace, Insert, Delete, "
                         "Home, End, PageUp, PageDown, Up, Down, Left, Right";

const struct { const char* name; int vk; } kNamed[] = {
    {"Space", VK_SPACE}, {"Enter", VK_RETURN}, {"Tab", VK_TAB}, {"Escape", VK_ESCAPE},
    {"Backspace", VK_BACK}, {"Insert", VK_INSERT}, {"Delete", VK_DELETE}, {"Home", VK_HOME}, {"End", VK_END},
    {"PageUp", VK_PRIOR}, {"PageDown", VK_NEXT}, {"Up", VK_UP}, {"Down", VK_DOWN}, {"Left", VK_LEFT},
    {"Right", VK_RIGHT},
};

bool SameText(const std::string& a, const char* b)
{
    return _stricmp(a.c_str(), b) == 0;
}

// "Ctrl+Shift+H" -> the key and modifiers, and the canonical spelling. On a bad name, `error` says why.
bool ParseKeys(const std::string& text, Hotkey& k, std::string& error)
{
    std::vector<std::string> parts;
    size_t start = 0;
    for (;;) {
        size_t plus = text.find('+', start);
        std::string part = text.substr(start, plus == std::string::npos ? std::string::npos : plus - start);
        while (!part.empty() && part.front() == ' ')
            part.erase(part.begin());
        while (!part.empty() && part.back() == ' ')
            part.pop_back();
        parts.push_back(part);
        if (plus == std::string::npos)
            break;
        start = plus + 1;
    }
    k.ctrl = k.shift = k.alt = false;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        bool* flag = SameText(parts[i], "Ctrl") ? &k.ctrl : SameText(parts[i], "Shift") ? &k.shift
                     : SameText(parts[i], "Alt") ? &k.alt : nullptr;
        if (!flag) {
            error = "\"" + parts[i] + "\" is not a modifier; the modifiers are Ctrl, Shift and Alt, written before the "
                    "key: \"Ctrl+Shift+H\"";
            return false;
        }
        if (*flag) {
            error = parts[i] + " is written twice";
            return false;
        }
        *flag = true;
    }
    const std::string& key = parts.back();
    std::string name;
    k.vk = 0;
    if (key.size() == 1 && isalnum((unsigned char)key[0])) {
        k.vk = toupper((unsigned char)key[0]);  // 'A'-'Z' and '0'-'9' are their own key codes
        name = std::string(1, (char)k.vk);
    } else if ((key[0] == 'F' || key[0] == 'f') && key.size() <= 3 && atoi(key.c_str() + 1) >= 1 &&
               atoi(key.c_str() + 1) <= 12 && std::to_string(atoi(key.c_str() + 1)) == key.substr(1)) {
        k.vk = VK_F1 + atoi(key.c_str() + 1) - 1;
        name = "F" + key.substr(1);
    } else if (key.size() == 7 && _strnicmp(key.c_str(), "Numpad", 6) == 0 && isdigit((unsigned char)key[6])) {
        k.vk = VK_NUMPAD0 + (key[6] - '0');
        name = "Numpad" + key.substr(6);
    } else {
        for (const auto& n : kNamed)
            if (SameText(key, n.name)) {
                k.vk = n.vk;
                name = n.name;
            }
    }
    if (!k.vk) {
        error = key.empty() ? std::string("there is no key after the last \"+\"")
                            : "\"" + key + "\" is not a key name; the keys are " + kKeyNames;
        return false;
    }
    k.keys = std::string(k.ctrl ? "Ctrl+" : "") + (k.shift ? "Shift+" : "") + (k.alt ? "Alt+" : "") + name;
    return true;
}

void RememberKey(const std::string& id, const std::string& keys);

int InputBind(lua_State* L)
{
    std::string text = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    Hotkey k;
    std::string error;
    if (!ParseKeys(text, k, error))
        luaL_error(L, "input.bind(\"%s\"): %s", text.c_str(), error.c_str());
    k.own = k.keys;
    k.mod = CallerMod(L);
    // the player's own key for it, from settings.luau's `keys` (an unknown key is listed there, as itself)
    auto lm = g_loaded.find(k.mod);
    bool remember = false;
    if (lm != g_loaded.end()) {
        std::string chosen, wrong;
        for (const auto& [from, to] : lm->second.settings.keys) {
            Hotkey f;
            if (ParseKeys(from, f, wrong) && f.keys == k.keys)
                chosen = to;
        }
        wrong.clear();
        if (chosen.empty()) {
            remember = true;  // once the binding is taken, below: a refused one gets no row in the Mods tab
        } else if (chosen != k.keys) {
            Hotkey c;
            if (ParseKeys(chosen, c, wrong)) {
                Log("[%s] input.bind: %s is %s, the player's choice (settings.luau)", k.mod.c_str(), k.keys.c_str(),
                    c.keys.c_str());
                k.keys = c.keys;
                k.vk = c.vk;
                k.ctrl = c.ctrl;
                k.shift = c.shift;
                k.alt = c.alt;
            } else {
                Log("settings: %s's key for %s, \"%s\": %s; the mod's own key is used", lm->second.manifest.id.c_str(),
                    k.keys.c_str(), chosen.c_str(), wrong.c_str());
            }
        }
    }
    for (const auto& r : kReservedKeys)
        if (k.keys == r[0]) {
            Log("[%s] input.bind: %s is Ribosome's key for %s; this binding is ignored", k.mod.c_str(), r[0], r[1]);
            lua_pushnil(L);
            return 1;
        }
    if (std::string owner = PluginKeyOwner(k.keys); !owner.empty()) {
        Log("[%s] input.bind: %s is %s; this binding is ignored", k.mod.c_str(), k.keys.c_str(), owner.c_str());
        lua_pushnil(L);
        return 1;
    }
    for (const Hotkey& h : g_hotkeys)
        if (h.keys == k.keys) {
            Log("[%s] input.bind: %s is already bound by %s; this binding is ignored", k.mod.c_str(),
                k.keys.c_str(), h.mod == k.mod ? "this mod" : ("the mod " + h.mod).c_str());
            lua_pushnil(L);
            return 1;
        }
    if (remember)
        RememberKey(lm->second.manifest.id, k.keys);
    lua_pushvalue(L, 2);
    k.fn = lua_ref(L, -1);
    lua_pop(L, 1);
    k.wasDown = true;  // a key already held when the binding is made doesn't count as a press
    k.id = g_nextConnection++;
    g_hotkeys.push_back(k);
    PushConnection(L, k.id);
    return 1;
}

// Once per frame: start the handlers of the hotkeys pressed since the last frame.
void PollHotkeys()
{
    if (g_hotkeys.empty())
        return;
    if (g_hotkeysPaused) {  // and a key still held afterwards doesn't count as a press
        for (Hotkey& h : g_hotkeys)
            h.wasDown = true;
        return;
    }
    bool active = GameInFront();
    auto held = [](int vk) { return KeyHeld(vk); };
    bool ctrl = held(VK_CONTROL), shift = held(VK_SHIFT), alt = held(VK_MENU);
    for (Hotkey& h : g_hotkeys) {
        bool down = active && held(h.vk) && h.ctrl == ctrl && h.shift == shift && h.alt == alt;
        if (down && !h.wasDown) {
            lua_getref(g_L, h.fn);
            NewTask(g_L, lua_gettop(g_L), 0, h.mod);
            lua_pop(g_L, 1);
        }
        h.wasDown = down;
    }
}

// settings.get(id): the value of one of the calling mod's options.
int SettingsGet(lua_State* L)
{
    std::string id = luaL_checkstring(L, 1);
    auto mod = g_loaded.find(CallerMod(L));
    if (mod == g_loaded.end())
        luaL_error(L, "settings.get: can't tell which mod is asking");
    const Manifest& m = mod->second.manifest;
    for (const Option& o : m.options)
        if (o.id == id) {
            OptionValue v = DefaultValue(o);
            auto it = mod->second.settings.values.find(id);
            if (it != mod->second.settings.values.end())
                v = it->second;
            if (v.isToggle)
                lua_pushboolean(L, v.on);
            else
                lua_pushstring(L, v.choice.c_str());
            return 1;
        }
    std::string list;
    for (const Option& o : m.options)
        list += (list.empty() ? "" : ", ") + o.id;
    luaL_error(L, "settings.get(\"%s\"): %s has no option \"%s\" (%s%s)", id.c_str(), m.id.c_str(), id.c_str(),
               list.empty() ? "it declares no options in mod.luau" : "its options: ", list.c_str());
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
    return AddHandler(L, event, 2);
}

// editor.createButton(id, handler, title?): a button a mod's layout adds to the galaxy screen's Create menu; the
// title shows in the middle of the menu while the pointer is on the button
int EditorCreateButton(lua_State* L)
{
    unsigned id = (unsigned)luaL_checknumber(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    if (!lua_isnoneornil(L, 3))
        SetCreateButtonTitle(id, luaL_checkstring(L, 3));
    char name[48];
    snprintf(name, sizeof name, "editor.createButton.%08x", id);
    WatchCreateButtons();
    return AddHandler(L, name, 2);
}

// editor.on(name, handler): its own entry point so each handler's argument has one type (an EditorEvent) for the checker
int EditorOn(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    bool known = false;
    for (const char* e : kEditorEvents)
        known = known || strcmp(e, name) == 0;
    if (!known)
        luaL_error(L, "unknown editor event '%s' (editor events: enter, leave, partFromPalette)", name);
    return AddHandler(L, std::string("editor.") + name, 2);
}

// game.mode(): the app mode's name ("galaxy", "creature", "editor", ...; "0x<id>" for one without a name), or nil
// before the first switch
int GameMode(lua_State* L)
{
    if (AppModeSwitches() == 0)
        lua_pushnil(L);
    else
        lua_pushstring(L, AppModeName(CurrentAppMode()).c_str());
    return 1;
}

// game.stage(): the current game's stage, or nil outside a game
int GameStage(lua_State* L)
{
    const char* stage = CurrentStage();
    if (stage)
        lua_pushstring(L, stage);
    else
        lua_pushnil(L);
    return 1;
}

// game.on(name, handler): "modeChanged" and "stageChanged", raised by appmode.cpp
int GameOn(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    if (strcmp(name, "modeChanged") != 0 && strcmp(name, "stageChanged") != 0)
        luaL_error(L, "unknown game event '%s' (game events: modeChanged, stageChanged)", name);
    return AddHandler(L, std::string("game.") + name, 2);
}

// settings.on("changed", handler): the mod's own options, changed in the Mods tab while the game runs
int SettingsOn(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    if (strcmp(name, "changed") != 0)
        luaL_error(L, "unknown settings event '%s' (settings events: changed)", name);
    return AddHandler(L, "settings.changed", 2);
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

// ---- storage: each mod's saved data, ribosome\storage\<mod id>.luau ----
// storage.get(key) / storage.set(key, value). Values are nil, booleans, finite numbers, strings and tables of
// them (keys strings or numbers, no cycles, at most 32 deep). get returns a copy, so a table changes only through
// set. The file is a Luau table literal Ribosome writes (sorted keys, so it diffs well) about a second after the
// last change, and reads back on the mod's first get or set with the scripts' time limit.
constexpr size_t kMaxStoredValue = 1u << 20, kMaxStore = 4u << 20;
constexpr int kMaxDepth = 32;
constexpr double kFlushDelayMs = 1000;

struct Store {
    int table = 0;                          // registry reference: key -> value
    std::map<std::string, size_t> sizes;    // key -> its value's size in the file
    bool dirty = false, broken = false;     // broken: the file didn't read; it is kept as .bak before a write
    double changedAt = 0;
};
std::map<std::string, Store> g_stores;  // mod id -> its store

std::wstring StorePath(const std::string& id)
{
    std::wstring w(id.begin(), id.end());  // ids are lowercase ASCII (ValidId)
    return HomeDir() + L"storage\\" + w + L".luau";
}

void Quote(std::string& out, const char* p, size_t n)
{
    out += '"';
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)p[i];
        if (c == '"' || c == '\\') {
            out += '\\';
            out += (char)c;
        } else if (c < 0x20 || c == 0x7f) {
            char e[8];
            snprintf(e, sizeof e, "\\x%02x", c);
            out += e;
        } else {
            out += (char)c;
        }
    }
    out += '"';
}

// The value at `idx` as Luau source, appended to `out`; false with `error` on something that can't be stored.
bool Serialize(lua_State* L, int idx, std::string& out, int depth, std::string& error)
{
    idx = lua_absindex(L, idx);
    switch (lua_type(L, idx)) {
    case LUA_TNIL:
        out += "nil";
        return true;
    case LUA_TBOOLEAN:
        out += lua_toboolean(L, idx) ? "true" : "false";
        return true;
    case LUA_TNUMBER: {
        double d = lua_tonumber(L, idx);
        if (!std::isfinite(d)) {
            error = "numbers must be finite (not NaN or infinity)";
            return false;
        }
        char b[40];
        snprintf(b, sizeof b, "%.17g", d);
        out += b;
        return true;
    }
    case LUA_TSTRING: {
        size_t n;
        const char* p = lua_tolstring(L, idx, &n);
        Quote(out, p, n);
        return true;
    }
    case LUA_TTABLE: {
        if (depth >= kMaxDepth) {
            error = "tables nest more than 32 deep (or contain themselves)";
            return false;
        }
        // keys sorted: numbers first, by value, then strings
        std::vector<std::pair<double, std::string>> numKeys;
        std::vector<std::string> strKeys;
        lua_pushnil(L);
        while (lua_next(L, idx)) {
            lua_pop(L, 1);
            if (lua_type(L, -1) == LUA_TNUMBER && std::isfinite(lua_tonumber(L, -1))) {
                numKeys.push_back({lua_tonumber(L, -1), ""});
            } else if (lua_type(L, -1) == LUA_TSTRING) {
                size_t n;
                const char* p = lua_tolstring(L, -1, &n);
                strKeys.emplace_back(p, n);
            } else {
                lua_pop(L, 1);
                error = "table keys must be strings or finite numbers";
                return false;
            }
        }
        std::sort(numKeys.begin(), numKeys.end());
        std::sort(strKeys.begin(), strKeys.end());
        out += "{";
        bool first = true;
        auto entry = [&](bool isNum, double d, const std::string& k) -> bool {
            out += first ? "" : ", ";
            first = false;
            out += "[";
            if (isNum) {
                char b[40];
                snprintf(b, sizeof b, "%.17g", d);
                out += b;
                lua_pushnumber(L, d);
            } else {
                Quote(out, k.data(), k.size());
                lua_pushlstring(L, k.data(), k.size());
            }
            out += "] = ";
            lua_rawget(L, idx);
            bool ok = Serialize(L, -1, out, depth + 1, error);
            lua_pop(L, 1);
            return ok;
        };
        for (const auto& k : numKeys)
            if (!entry(true, k.first, ""))
                return false;
        for (const std::string& k : strKeys)
            if (!entry(false, 0, k))
                return false;
        out += "}";
        return true;
    }
    default:
        error = std::string("a ") + luaL_typename(L, idx) + " can't be stored (only nil, booleans, numbers, strings and tables)";
        return false;
    }
}

// Loads `text` (Luau source of a value) into a fresh copy on the stack; false (and nothing pushed) on failure.
bool Deserialize(lua_State* L, const std::string& text, const std::string& name, std::string& error)
{
    std::string src = "return " + text;
    size_t size = 0;
    char* bytecode = luau_compile(src.data(), src.size(), nullptr, &size);
    lua_State* T = lua_newthread(L);
    luaL_sandboxthread(T);
    int rc = luau_load(T, ("=" + name).c_str(), bytecode, size, 0);
    free(bytecode);
    if (rc == 0) {
        StartLimit(kBudgetMs);
        GuardScope guard;
        rc = lua_pcall(T, 0, 1, 0);
        g_deadline = 0;
    }
    if (rc != 0) {
        error = lua_tostring(T, -1) ? lua_tostring(T, -1) : "unreadable";
        lua_pop(L, 1);
        return false;
    }
    lua_xmove(T, L, 1);
    lua_remove(L, -2);  // the thread
    return true;
}

Store& OpenStore(lua_State* L, const std::string& id)
{
    Store& st = g_stores[id];
    if (st.table)
        return st;
    std::string text, error;
    bool read = false;
    if (ReadFile(StorePath(id), text)) {
        // the file is "return <table>"; strip the comment and the "return"
        size_t at = text.find("return");
        bool pushed = at != std::string::npos && Deserialize(L, text.substr(at + 6), "storage/" + id + ".luau", error);
        if (pushed && lua_type(L, -1) == LUA_TTABLE) {
            read = true;
        } else {
            if (pushed)
                lua_pop(L, 1);
            if (at == std::string::npos)
                error = "it has no \"return\"";
            Log("storage: storage\\%s.luau can't be read (%s); %s starts empty, and the file is kept as .bak before "
                "it is next written", id.c_str(), error.empty() ? "it isn't a table" : error.c_str(), id.c_str());
            st.broken = true;
        }
    }
    if (!read)
        lua_newtable(L);
    int t = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, t)) {
        std::string out, err;
        Serialize(L, -1, out, 1, err);
        if (lua_type(L, -2) == LUA_TSTRING)
            st.sizes[lua_tostring(L, -2)] = out.size();
        lua_pop(L, 1);
    }
    st.table = lua_ref(L, t);
    lua_pop(L, 1);
    return st;
}

std::string CallerModId(lua_State* L, const char* fn)
{
    auto mod = g_loaded.find(CallerMod(L));
    if (mod == g_loaded.end())
        luaL_error(L, "%s: can't tell which mod is asking", fn);
    return mod->second.manifest.id;
}

int StorageGet(lua_State* L)
{
    std::string key = luaL_checkstring(L, 1);
    Store& st = OpenStore(L, CallerModId(L, "storage.get"));
    lua_getref(L, st.table);
    lua_getfield(L, -1, key.c_str());
    if (lua_type(L, -1) == LUA_TTABLE) {  // a copy: the stored table changes only through storage.set
        std::string text, error;
        Serialize(L, -1, text, 1, error);
        lua_pop(L, 2);
        if (!Deserialize(L, text, "storage", error))
            luaL_error(L, "storage.get(\"%s\"): %s", key.c_str(), error.c_str());
        return 1;
    }
    lua_remove(L, -2);
    return 1;
}

int StorageSet(lua_State* L)
{
    std::string key = luaL_checkstring(L, 1);
    luaL_checkany(L, 2);
    std::string id = CallerModId(L, "storage.set");
    std::string text, error;
    if (!Serialize(L, 2, text, 1, error))
        luaL_error(L, "storage.set(\"%s\"): %s", key.c_str(), error.c_str());
    if (text.size() > kMaxStoredValue)
        luaL_error(L, "storage.set(\"%s\"): the value is %u KB; one value can be at most 1024 KB", key.c_str(),
                   (unsigned)(text.size() / 1024));
    Store& st = OpenStore(L, id);
    size_t total = text.size();
    for (const auto& [k, n] : st.sizes)
        if (k != key)
            total += n;
    if (total > kMaxStore)
        luaL_error(L, "storage.set(\"%s\"): this mod's storage would be %u KB; it can be at most 4096 KB", key.c_str(),
                   (unsigned)(total / 1024));
    lua_getref(L, st.table);
    if (lua_isnil(L, 2)) {
        lua_pushnil(L);
        st.sizes.erase(key);
    } else {
        if (!Deserialize(L, text, "storage", error))  // a copy, so later changes to the script's table don't leak in
            luaL_error(L, "storage.set(\"%s\"): %s", key.c_str(), error.c_str());
        st.sizes[key] = text.size();
    }
    lua_setfield(L, -2, key.c_str());
    lua_pop(L, 1);
    st.dirty = true;
    st.changedAt = Now();
    return 0;
}

// Writes the stores changed at least a second ago (all of them when `all`).
void FlushStores(bool all)
{
    double now = Now();
    for (auto& [id, st] : g_stores) {
        if (!st.dirty || (!all && now - st.changedAt < kFlushDelayMs))
            continue;
        st.dirty = false;
        lua_getref(g_L, st.table);
        std::string text = "-- " + id + "'s saved data (storage.set). Ribosome rewrites this file; keep it as Luau.\nreturn ";
        std::string error;
        bool ok = Serialize(g_L, -1, text, 0, error);
        lua_pop(g_L, 1);
        if (!ok) {
            Log("storage: %s can't be saved: %s", id.c_str(), error.c_str());
            continue;
        }
        text += "\n";
        std::wstring dir = HomeDir() + L"storage", path = StorePath(id), temp = path + L".new";
        CreateDirectoryW(dir.c_str(), nullptr);
        if (st.broken) {
            CopyFileW(path.c_str(), (path + L".bak").c_str(), FALSE);
            st.broken = false;
        }
        FILE* f = _wfopen(temp.c_str(), L"wb");
        if (!f || fwrite(text.data(), 1, text.size(), f) != text.size()) {
            if (f)
                fclose(f);
            Log("storage: could not write storage\\%s.luau", id.c_str());
            continue;
        }
        fclose(f);
        if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            Log("storage: could not replace storage\\%s.luau (error %lu)", id.c_str(), GetLastError());
    }
}


struct Mod {
    std::wstring folder;  // the mod's folder, with a trailing backslash
    std::string name;     // the folder's name, for messages
    Manifest manifest;
    ModSettings settings;  // from settings.luau
};

std::vector<InstalledMod> g_installed;               // every mod with a clean manifest, by folder name
std::map<std::string, ModSettings> g_fileSettings;  // settings.luau's entries, installed mods or not
bool g_settingsClean = true;                         // false: the file has mistakes, so it isn't rewritten

bool WriteText(const std::wstring& path, const std::string& text)
{
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) {
        Log("settings: could not write %s", Utf8(path).c_str());
        return false;
    }
    fwrite(text.data(), 1, text.size(), f);
    fclose(f);
    return true;
}

// settings.luau: read it, check it against the installed mods, give each mod its settings, and write it back
// with every installed mod and option listed. A file with mistakes is left as it is, for the player to fix.
void ApplySettings(std::vector<Mod>& mods)
{
    std::wstring path = HomeDir() + L"settings.luau";
    std::map<std::string, const Manifest*> installed;
    for (const Mod& m : mods)
        installed[m.manifest.id] = &m.manifest;
    std::map<std::string, ModSettings> settings;
    std::string old;
    bool clean = true;
    if (ReadFile(path, old)) {
        std::vector<std::string> errors;
        clean = ReadSettings("settings.luau", old, installed, settings, errors);
        for (const std::string& e : errors)
            Log("settings: %s", e.c_str());
        if (!clean)
            Log("settings: settings.luau has %u mistake(s); those entries keep their defaults, and Ribosome won't "
                "rewrite the file until it is fixed", (unsigned)errors.size());
    }
    for (Mod& m : mods) {
        auto it = settings.find(m.manifest.id);
        if (it != settings.end())
            m.settings = it->second;
    }
    g_installed.clear();
    for (const Mod& m : mods)
        g_installed.push_back({m.manifest, m.settings, m.name});
    g_fileSettings = settings;
    g_settingsClean = clean;
    std::string text = WriteSettings(settings, installed);
    if (clean && text != old)
        WriteText(path, text);
}

}  // namespace

namespace {
bool g_keysAdded = false;  // a mod bound a key settings.luau doesn't list yet

// Lists a key a mod binds in settings.luau's `keys` (as itself, for the player to change), written once the
// mods have run (WriteNewKeys).
void RememberKey(const std::string& id, const std::string& keys)
{
    for (InstalledMod& m : g_installed)
        if (m.manifest.id == id)
            m.settings.keys[keys] = keys;
    for (auto& [folder, loaded] : g_loaded)
        if (loaded.manifest.id == id)
            loaded.settings.keys[keys] = keys;
    g_fileSettings[id].keys[keys] = keys;
    g_keysAdded = true;
}

void WriteNewKeys()
{
    if (!g_keysAdded || !g_settingsClean)
        return;
    g_keysAdded = false;
    std::map<std::string, const Manifest*> installed;
    for (const InstalledMod& m : g_installed)
        installed[m.manifest.id] = &m.manifest;
    WriteText(HomeDir() + L"settings.luau", WriteSettings(g_fileSettings, installed));
}
}  // namespace

std::vector<InstalledMod> InstalledMods() { return g_installed; }

namespace {
void Replan(bool startup);

// The mod's live hotkeys, to the keys `s` chooses for them (a key the player changed in the Mods tab).
void RebindKeys(const std::string& folder, const ModSettings& s)
{
    for (Hotkey& h : g_hotkeys) {
        if (h.mod != folder)
            continue;
        std::string want = h.own, wrong;
        for (const auto& [from, to] : s.keys) {
            Hotkey f;
            if (ParseKeys(from, f, wrong) && f.keys == h.own)
                want = to;
        }
        Hotkey c;
        if (!ParseKeys(want, c, wrong) || c.keys == h.keys)
            continue;
        if (c.keys == h.own)
            Log("[%s] input.bind: %s is back to the mod's own key (Mods tab)", folder.c_str(), h.own.c_str());
        else
            Log("[%s] input.bind: %s is now %s, the player's choice (Mods tab)", folder.c_str(), h.own.c_str(),
                c.keys.c_str());
        h.keys = c.keys;
        h.vk = c.vk;
        h.ctrl = c.ctrl;
        h.shift = c.shift;
        h.alt = c.alt;
        h.wasDown = true;
    }
}
void EmitTo(const char* event, const std::string* onlyMod, const std::function<void(lua_State*)>& fill,
            const std::function<void(lua_State*)>& read);

// A change from the Mods tab, applied while the game runs: turning a mod on or off loads or unloads it (and
// whatever depends on it, or was kept out by a claim it shares); a new option value reaches settings.get at once
// and the mod's settings.on("changed") handlers.
void ApplyLive(const std::string& id, const ModSettings& before, const ModSettings& after)
{
    if (!g_L)
        return;
    EnterCriticalSection(&g_vm);
    if (before.enabled != after.enabled) {
        Replan(false);
    } else {
        for (auto& [folder, loaded] : g_loaded) {
            if (loaded.manifest.id != id)
                continue;
            loaded.settings = after;
            RebindKeys(folder, after);
            for (const Option& o : loaded.manifest.options) {
                auto value = [&](const ModSettings& st) {
                    auto it = st.values.find(o.id);
                    return it != st.values.end() ? it->second : DefaultValue(o);
                };
                OptionValue was = value(before), now = value(after);
                if (was == now)
                    continue;
                std::string who = folder;
                EmitTo("settings.changed", &who, [&](lua_State* L) {
                    lua_pushstring(L, o.id.c_str());
                    lua_setfield(L, -2, "id");
                    if (now.isToggle)
                        lua_pushboolean(L, now.on);
                    else
                        lua_pushstring(L, now.choice.c_str());
                    lua_setfield(L, -2, "value");
                }, nullptr);
            }
        }
    }
    LeaveCriticalSection(&g_vm);
}
}  // namespace

bool SaveModSettings(const std::string& id, const ModSettings& s)
{
    std::map<std::string, const Manifest*> installed;
    ModSettings before = s;
    for (InstalledMod& m : g_installed) {
        if (m.manifest.id == id) {
            before = m.settings;
            m.settings = s;
        }
        installed[m.manifest.id] = &m.manifest;
    }
    g_fileSettings[id] = s;
    std::wstring path = HomeDir() + L"settings.luau";
    if (!g_settingsClean) {  // keep the player's file, mistakes and all, before replacing it
        CopyFileW(path.c_str(), (path + L".bak").c_str(), FALSE);
        Log("settings: settings.luau had mistakes; it is saved as settings.luau.bak, and the Mods tab rewrote it");
        g_settingsClean = true;
    }
    bool written = WriteText(path, WriteSettings(g_fileSettings, installed));
    ApplyLive(id, before, s);
    return written;
}

namespace {

bool Exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

// Every mod folder with a clean manifest and an init.luau, by folder name, with its settings.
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

    ApplySettings(ok);
    return ok;
}

std::vector<Mod> g_mods;  // FindMods: every mod that could load

// Runs a mod's init.luau as a new task, in its own sandboxed thread.
void RunInit(const Mod& mod)
{
    std::string src;
    std::string chunk = "=" + mod.name + "/init.luau";
    if (!ReadFile(mod.folder + L"init.luau", src)) {
        Log("[%s] cannot read the file", chunk.c_str() + 1);
        return;
    }
    size_t size = 0;
    char* bytecode = luau_compile(src.data(), src.size(), nullptr, &size);
    lua_State* T = lua_newthread(g_L);  // each script gets its own thread and sandboxed environment
    luaL_sandboxthread(T);
    int rc = luau_load(T, chunk.c_str(), bytecode, size, 0);
    free(bytecode);
    if (rc != 0) {
        Log("[%s] error: %s", chunk.c_str() + 1, lua_tostring(T, -1));
    } else {
        lua_pushvalue(g_L, -1);  // the thread: referenced while it runs, released by Resume
        Resume(T, lua_ref(g_L, -1), 0, kStartupBudgetMs);
        lua_pop(g_L, 1);
    }
    lua_pop(g_L, 1);
}

// Turns a mod off while the game runs: its handlers, tasks and hotkeys go. What it already changed in the game
// stays changed.
void Unload(const std::string& folder)
{
    for (auto& [event, hs] : g_handlers)
        for (size_t i = 0; i < hs.size();)
            if (hs[i].mod == folder) {
                lua_unref(g_L, hs[i].ref);
                hs.erase(hs.begin() + i);
                InterlockedDecrement(&g_handlerCount);
            } else {
                ++i;
            }
    for (size_t i = 0; i < g_tasks.size();)
        if (g_tasks[i].mod == folder) {
            lua_unref(g_L, g_tasks[i].thread);
            g_tasks.erase(g_tasks.begin() + i);
        } else {
            ++i;
        }
    for (size_t i = 0; i < g_hotkeys.size();)
        if (g_hotkeys[i].mod == folder) {
            lua_unref(g_L, g_hotkeys[i].fn);
            g_hotkeys.erase(g_hotkeys.begin() + i);
        } else {
            ++i;
        }
    g_loaded.erase(folder);
    g_rank.erase(folder);
    ForgetPopulate(folder);
    ForgetTuning(folder);
    ForgetWorld(folder);
    Log("mods: %s turned off; its handlers, tasks and hotkeys are gone", folder.c_str());
}

// Decides again which mods run (PlanLoad, from the current settings) and makes it so: mods that no longer load
// are unloaded, new ones run their init.luau, and every event's handlers are put in the new load order. At
// startup this loads everything. Holds the VM.
void Replan(bool startup)
{
    std::vector<const Manifest*> manifests;
    std::vector<std::string> names;
    std::vector<bool> off;
    for (Mod& m : g_mods) {
        for (const InstalledMod& im : g_installed)
            if (im.manifest.id == m.manifest.id)
                m.settings = im.settings;
        manifests.push_back(&m.manifest);
        names.push_back(m.name);
        off.push_back(!m.settings.enabled);
        if (startup && !m.settings.enabled)
            Log("mods: %s is turned off (settings.luau)", m.name.c_str());
    }
    std::vector<std::string> messages;
    std::vector<size_t> plan = PlanLoad(manifests, names, off, messages);  // manifest.cpp
    for (const std::string& m : messages)
        Log("mods: %s", m.c_str());

    std::map<std::string, size_t> rank;
    for (size_t k = 0; k < plan.size(); ++k)
        rank[g_mods[plan[k]].name] = k;
    std::vector<std::string> gone;
    for (const auto& [folder, loaded] : g_loaded)
        if (!rank.count(folder))
            gone.push_back(folder);
    for (const std::string& folder : gone)
        Unload(folder);
    g_rank = rank;
    std::vector<const Mod*> fresh;
    std::string list;
    for (size_t i : plan) {
        const Mod& m = g_mods[i];
        list += (list.empty() ? "" : ", ") + m.manifest.id + " " + m.manifest.version;
        if (!g_loaded.count(m.name)) {
            g_loaded[m.name] = {m.manifest, m.settings};
            fresh.push_back(&m);
        }
    }
    if (startup)
        Log("mods: %u to load%s%s", (unsigned)plan.size(), plan.empty() ? "" : ": ", list.c_str());
    for (const Mod* m : fresh) {
        if (!startup)
            Log("mods: %s turned on", m->name.c_str());
        RunInit(*m);
    }
    WriteNewKeys();
    for (auto& [event, hs] : g_handlers)
        std::stable_sort(hs.begin(), hs.end(), [](const Handler& a, const Handler& b) {
            auto ra = g_rank.find(a.mod), rb = g_rank.find(b.mod);
            return (ra == g_rank.end() ? ~size_t(0) : ra->second) < (rb == g_rank.end() ? ~size_t(0) : rb->second);
        });
}

void EmitTo(const char* event, const std::string* onlyMod, const std::function<void(lua_State*)>& fill,
            const std::function<void(lua_State*)>& read);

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
    g_mods = FindMods();  // the VM starts even with no mod on: one can be turned on in the Mods tab

    InitializeCriticalSection(&g_vm);
    QueryPerformanceFrequency(&g_qpf);
    EnterCriticalSection(&g_vm);
    lua_State* L = luaL_newstate();
    lua_callbacks(L)->interrupt = Interrupt;
    luaL_openlibs(L);  // Luau's standard libraries hold no file, process or network access
    InstallGuard();    // a crash in a native call: that call's Lua error (guard.cpp)
    if (IniInt(L"debug", L"crash_test", 0) == 1) {  // for examples/crash-test: a native function that crashes
        lua_pushcfunction(L, CrashTest, "crashTest");
        lua_setglobal(L, "crashTest");
    }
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
    RegisterHandles(L, build);  // makes the `game` table
    lua_getglobal(L, "game");
    lua_pushcfunction(L, GameMode, "mode");
    lua_setfield(L, -2, "mode");
    lua_pushcfunction(L, GameStage, "stage");
    lua_setfield(L, -2, "stage");
    lua_pushcfunction(L, GameOn, "on");
    lua_setfield(L, -2, "on");
    lua_pop(L, 1);
    RegisterUi(L);
    RegisterCreations(L);
    RegisterPlanets(L);
    RegisterTuning(L);
    RegisterWorld(L);
    lua_newtable(L);
    lua_pushcfunction(L, TaskWait, "wait");
    lua_setfield(L, -2, "wait");
    lua_pushcfunction(L, TaskSpawn, "spawn");
    lua_setfield(L, -2, "spawn");
    lua_pushcfunction(L, TaskDelay, "delay");
    lua_setfield(L, -2, "delay");
    lua_setglobal(L, "task");
    lua_newtable(L);
    lua_pushcfunction(L, InputBind, "bind");
    lua_setfield(L, -2, "bind");
    lua_setglobal(L, "input");
    lua_newtable(L);
    lua_pushcfunction(L, EditorOn, "on");
    lua_setfield(L, -2, "on");
    lua_pushcfunction(L, EditorOpen, "open");
    lua_setfield(L, -2, "open");
    lua_pushcfunction(L, EditorCreateButton, "createButton");
    lua_setfield(L, -2, "createButton");
    lua_pushcfunction(L, EditorFixFloraPaint, "fixFloraPaint");
    lua_setfield(L, -2, "fixFloraPaint");
    lua_pushcfunction(L, EditorFixPlantSporepedia, "fixPlantSporepedia");
    lua_setfield(L, -2, "fixPlantSporepedia");
    lua_pushcfunction(L, EditorNamePlants, "namePlants");
    lua_setfield(L, -2, "namePlants");
    lua_pushcfunction(L, EditorFixPlantLimbs, "fixPlantLimbs");
    lua_setfield(L, -2, "fixPlantLimbs");
    lua_pushcfunction(L, EditorCheckPlantFruit, "checkPlantFruit");
    lua_setfield(L, -2, "checkPlantFruit");
    lua_pushcfunction(L, EditorFixPlantSizes, "fixPlantSizes");
    lua_setfield(L, -2, "fixPlantSizes");
    lua_setglobal(L, "editor");
    lua_newtable(L);
    lua_pushcfunction(L, SettingsGet, "get");
    lua_setfield(L, -2, "get");
    lua_pushcfunction(L, SettingsOn, "on");
    lua_setfield(L, -2, "on");
    lua_setglobal(L, "settings");
    lua_newtable(L);
    lua_pushcfunction(L, StorageGet, "get");
    lua_setfield(L, -2, "get");
    lua_pushcfunction(L, StorageSet, "set");
    lua_setfield(L, -2, "set");
    lua_setglobal(L, "storage");
    RegisterPluginFunctions(L);
    luaL_newmetatable(L, kConnection);
    lua_pushcfunction(L, ConnectionIndex, "__index");
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, ConnectionToString, "__tostring");
    lua_setfield(L, -2, "__tostring");
    lua_pushstring(L, "Connection");
    lua_setfield(L, -2, "__type");
    lua_pop(L, 1);
    luaL_sandbox(L);  // globals and libraries become read-only

    g_L = L;  // kept: the handlers live in it
    Replan(true);
    LeaveCriticalSection(&g_vm);
}

void RunScheduler()
{
    if (!g_L)
        return;
    EnterCriticalSection(&g_vm);
    TuningFrame(g_L);  // first: changes asked for at startup are made before the tasks run
    WorldFrame();
    if (g_tasks.empty() && g_hotkeys.empty() && g_stores.empty()) {
        LeaveCriticalSection(&g_vm);
        return;
    }
    FlushStores(false);
    PollHotkeys();  // first, so a handler starts this frame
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

bool ScriptsRunningHere()
{
    return g_L && reinterpret_cast<DWORD>(g_vm.OwningThread) == GetCurrentThreadId();
}

int AddScriptHandler(lua_State* L, const std::string& event, int fnIndex)
{
    return AddHandler(L, event, fnIndex);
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
    EmitTo(event, nullptr, fill, read);
}

namespace {

// EmitEvent, to one mod's handlers only when `onlyMod` is given.
void EmitTo(const char* event, const std::string* onlyMod, const std::function<void(lua_State*)>& fill,
            const std::function<void(lua_State*)>& read)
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
        std::vector<Handler> hs = it->second;  // a handler may register more
        for (const Handler& h : hs) {
            if (onlyMod && h.mod != *onlyMod)
                continue;
            if (!Disconnect(L, h.id, false))  // disconnected by an earlier handler of this event
                continue;
            lua_getref(L, h.ref);
            lua_pushvalue(L, top + 1);  // every handler gets the same table: changes pass along
            StartLimit(kBudgetMs);
            GuardScope guard;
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

}  // namespace

}  // namespace ribosome

namespace ribosome {

void FlushStorage()
{
    if (!g_L)
        return;
    EnterCriticalSection(&g_vm);
    FlushStores(true);
    LeaveCriticalSection(&g_vm);
}

bool ParseKeyName(const std::string& text, KeyCombo& out, std::string& error)
{
    Hotkey k{};
    if (!ParseKeys(text, k, error))
        return false;
    out.vk = k.vk;
    out.ctrl = k.ctrl;
    out.shift = k.shift;
    out.alt = k.alt;
    out.name = k.keys;
    return true;
}

}  // namespace ribosome

namespace ribosome {

void PauseHotkeys(bool paused)
{
    EnterCriticalSection(&g_vm);
    g_hotkeysPaused = paused;
    LeaveCriticalSection(&g_vm);
}

bool HotkeysPaused() { return g_hotkeysPaused; }

std::string KeyName(int vk)
{
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
        return std::string(1, (char)vk);
    if (vk >= VK_F1 && vk <= VK_F12)
        return "F" + std::to_string(vk - VK_F1 + 1);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
        return "Numpad" + std::to_string(vk - VK_NUMPAD0);
    for (const auto& n : kNamed)
        if (n.vk == vk)
            return n.name;
    return "";
}

std::string ReservedKeyOwner(const std::string& keys)
{
    for (const auto& r : kReservedKeys)
        if (keys == r[0])
            return std::string("Ribosome's key for ") + r[1];
    return "";
}

std::string KeyTaken(const std::string& modId, const std::string& from, const std::string& keys)
{
    for (const auto& r : kReservedKeys)
        if (keys == r[0])
            return std::string("Ribosome's key for ") + r[1];
    if (std::string owner = PluginKeyOwner(keys); !owner.empty())
        return owner;
    std::string folder;
    for (const auto& [f, loaded] : g_loaded)
        if (loaded.manifest.id == modId)
            folder = f;
    std::string taken;
    EnterCriticalSection(&g_vm);
    for (const Hotkey& h : g_hotkeys)
        if (h.keys == keys && !(h.mod == folder && h.own == from))
            taken = h.mod == folder ? "this mod's key for " + h.own : "the mod " + h.mod + "'s key";
    LeaveCriticalSection(&g_vm);
    return taken;
}

}  // namespace ribosome

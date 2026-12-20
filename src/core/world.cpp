// The game's console, messages, clock, sounds, planet and empires, for scripts.
//
//   console.run("levels -unlock")         -- a line of the game's cheat console: true when it ran
//   messages.on(0x01622184, fn)           -- fn(id) each time the game sends that message
//   messages.send(id)                     -- send a message with no data
//   game.pause() / game.resume() / game.paused()
//   game.dayLength() / game.setDayLength(seconds)
//   audio.play(name, pos?) / audio.stop(id) / audio.stopAll() / audio.volume(group) / audio.setVolume(group, v)
//   audio.muted() / audio.mute(on)
//   planet.loaded() / planet.radiusAt(pos) / planet.heightAt(pos) / planet.waterDepth(pos) / planet.seaLevel()
//   planet.surface(dir) / planet.weather(on)
//   space.playerEmpire() / space.money(id?) / space.setMoney(n, id?) / space.addMoney(n, id?)
//   space.empires()
//   space.relationship(a, b) / space.atWar(a, b) / space.allied(a, b) / space.makePeace(a, b) / space.makeAlliance(a, b) / space.makeWar(a, b)
//   civ.money() / civ.spend(amount)
//
// Read from the shipped code (Spore addresses; Galactic Adventures' come from data/functions.tsv by name):
//   SP::CheatManager() 0x0067de20: the cheat manager; vtable slot 8 (0x0067efc0) bool RunCheat(const char* line)
//     hands the line to its ArgScript parser (slot 0x40) and prints a script error to the console.
//   SP::MessageServer() 0x0067dcc0: EA::Messaging::Server, vtable 0x01427920: +0x14 MessageSend(id, data, only)
//     (synchronous), +0x28 AddHandlerFunction(bool(__cdecl*)(id, data, ctx), ctx, id, refcounted, priority).
//   SP::GameTimeManager() 0x00b3d380: pause gates, each a count with the pause bits it applies (RegisterPauseGate,
//     Inc/DecPauseGate); the game is paused while +0x48 & 1 (the bits of the first held gate, in registration
//     order). Each mod gets a gate of its own ("ribosome:<mod>", bits 3 as the game's "gameplay" gate).
//   SP::cTimeOfDay::Instance() 0x00bc30b0 / SetDayLength 0x00bc2830 (length at +0x24): the space cheat's "day"
//     option, which calls it only with an active planet (SP::cSPLivingUniverse::GetActivePlanet).
//   SP::PatchSoundStart 0x00e82620: cdecl uint(const char* name, const float* xyz or null): plays a sound by name
//     (3D at a position, else 2D) and returns its id; PostSoundMessage 0x00572020 cdecl (id, flag) stops it.
//   SP::Audio::cAudioPreferences::GetVolume (stdcall bool(key, float*)), SetVolume (stdcall (key, float), also the
//     player's saved setting), IsMuted (cdecl bool()), Mute (stdcall (bool)). Keys: the settings window's sliders,
//     master 0xaded51d5, effects 0x3af239c4, music 0x8bdd39ec, voices 0x09a0474a (SPUISettings.cpp).
//   SP::PlanetModel() 0x00b3d350: cPlanetModel; GetIsPlanetLoaded, GetRadiusAt(const Vec3*) (centre to ground),
//     GetWaterHeight() (centre to sea level), GetWaterDepth(const Vec3*, bool clamp), DirectionToSurfacePosition
//     (Vec3* out, const Vec3* dir). Its terrain sphere at +0x20 holds the weather manager at +0x210
//     (SP::cWeatherManager::SetWeatherOn(bool), which only switches the weather effects world: off stops a storm,
//     on doesn't start one). GetWaterDepth reads the planet before its own check: it's called
//     only with a planet loaded and its sphere interface (+0x24) there.
//   Empires: SP::cSPLivingUniverse::GetPlayerEmpire() (cdecl), SP::StarManager()'s GetEmpireByID(id); an empire's
//     id at +0x84 and money (an int, 0 to 99,999,999) at +0xd0; DeltaEmpireMoney and SetEmpireMoney clamp it.
//     SP::GameRelationshipManager() (0x00b3d2c0): the relationship manager of the current game, or 0;
//     GetRelationship(idA, idB, 0) (a float, -10 to 10), IsAtWar and IsAllied (empire pointers), StartPeace (only
//     between empires at war), StartAlliance and StartWar (empire pointers, the second 0 for the player).
//   The player's city game: SP::NounManager()'s GetPlayerCivilization(); cCivilization::GetMoney (a float) and
//     SpendMoney(float).
// Nothing here is cached between calls but the functions' addresses: each call asks for the game's objects again.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "lua.h"
#include "lualib.h"
#include "guard.h"

#include "core.h"

namespace ribosome {

namespace {

struct Vec3 {
    float x, y, z;
};

// A game function's live address by name (checked against its fingerprint), 0 when this build lacks it.
uintptr_t Fn(const char* name, uint32_t size = 0)
{
    uintptr_t a = size ? FindFunctionOfSize(name, size) : FindFunction(name);
    return a && VerifyFunction(name, a, true) ? Live(a) : 0;
}

template <class F>
F Get(uintptr_t& cache, const char* name, uint32_t size = 0)
{
    if (!cache)
        cache = Fn(name, size);
    return reinterpret_cast<F>(cache);
}

template <class F>
F Slot(void* object, int slot)
{
    return reinterpret_cast<F>((*static_cast<void***>(object))[slot]);
}

void* Singleton(uintptr_t& cache, const char* name)
{
    auto f = Get<void*(__cdecl*)()>(cache, name);
    return f ? f() : nullptr;
}

void NeedGameThread(lua_State* L, const char* fn)
{
    if (!OnGameThread())
        luaL_error(L, "%s: not in a mod's first lines (the game is still starting): call it from a task or a handler", fn);
}

Vec3 CheckVec(lua_State* L, int index)
{
    const float* v = luaL_checkvector(L, index);
    return {v[0], v[1], v[2]};
}

// --- console ---------------------------------------------------------------------------------------------------

uintptr_t g_cheatManager = 0;

int ConsoleRun(lua_State* L)
{
    const char* line = luaL_checkstring(L, 1);
    NeedGameThread(L, "console.run");
    void* m = Singleton(g_cheatManager, "SP::CheatManager");
    bool ok = m && Slot<bool(__fastcall*)(void*, void*, const char*)>(m, 8)(m, nullptr, line);
    Log("console: %s: \"%s\"", ScriptMod(L).c_str(), line);
    lua_pushboolean(L, ok);
    return 1;
}

// --- messages --------------------------------------------------------------------------------------------------

uintptr_t g_messageServer = 0;
std::set<uint32_t> g_listening;
std::vector<uint32_t> g_queued;  // messages sent while the scripts were busy on this thread, or on another thread
CRITICAL_SECTION g_queueLock;
bool g_queueReady = false;

void* MessageServer()
{
    return Singleton(g_messageServer, "SP::MessageServer");
}

void QueueInit()
{
    if (!g_queueReady) {
        InitializeCriticalSection(&g_queueLock);
        g_queueReady = true;
    }
}

std::string MessageEvent(uint32_t id)
{
    char name[32];
    snprintf(name, sizeof name, "message.%08x", id);
    return name;
}

void Emit(uint32_t id)
{
    std::string event = MessageEvent(id);
    if (HasHandlers(event.c_str()))
        EmitEvent(event.c_str(), [&](lua_State* L) {
            lua_pushnumber(L, id);
            lua_setfield(L, -2, "id");
        }, nullptr);
}

bool __cdecl OnMessage(uint32_t id, void*, void*)
{
    if (OnGameThread() && !ScriptsRunningHere()) {
        Emit(id);
    } else {  // a script's own call sent it (or another thread did): handled at the next frame
        EnterCriticalSection(&g_queueLock);
        if (g_queued.size() < 10000)
            g_queued.push_back(id);
        LeaveCriticalSection(&g_queueLock);
    }
    return false;
}

std::vector<uint32_t> g_toListen;  // ids asked for before the game's thread could register them

// On the game's thread: the server calls OnMessage for this id from now on.
bool Listen(uint32_t id)
{
    if (g_listening.count(id))
        return true;
    void* s = MessageServer();
    if (!s)
        return false;
    using AddFn = void(__fastcall*)(void*, void*, bool(__cdecl*)(uint32_t, void*, void*), void*, uint32_t, bool, int);
    Slot<AddFn>(s, 10)(s, nullptr, OnMessage, nullptr, id, false, 0);
    g_listening.insert(id);
    return true;
}

int MessagesOn(lua_State* L)
{
    uint32_t id = uint32_t(int64_t(luaL_checknumber(L, 1)));
    luaL_checktype(L, 2, LUA_TFUNCTION);
    QueueInit();
    if (!OnGameThread() || !Listen(id))  // a mod's first lines: at the first frame
        g_toListen.push_back(id);
    return AddScriptHandler(L, MessageEvent(id), 2);
}

int MessagesSend(lua_State* L)
{
    uint32_t id = uint32_t(int64_t(luaL_checknumber(L, 1)));
    NeedGameThread(L, "messages.send");
    void* s = MessageServer();
    if (!s)
        luaL_error(L, "messages.send: the game's message server isn't there yet");
    Slot<void(__fastcall*)(void*, void*, uint32_t, void*, void*)>(s, 5)(s, nullptr, id, nullptr, nullptr);
    return 0;
}

// --- time ------------------------------------------------------------------------------------------------------

uintptr_t g_timeManager = 0, g_register = 0, g_inc = 0, g_dec = 0, g_timeOfDay = 0, g_setDayLength = 0,
          g_activePlanet = 0;
std::map<std::string, int> g_holds;          // a mod's pauses held
std::map<std::string, std::string> g_gates;  // a mod's gate name ("ribosome:<mod>"), kept: the game keeps the pointer

uint32_t Hash(const std::string& s)
{
    uint32_t h = 0x811c9dc5;
    for (char c : s) {
        h *= 0x01000193;
        h ^= uint8_t(tolower(uint8_t(c)));
    }
    return h;
}

void* TimeManager()
{
    return Singleton(g_timeManager, "SP::GameTimeManager");
}

// The mod's gate, registered the first time; 0 when the functions aren't in this build.
uint32_t Gate(const std::string& mod)
{
    void* t = TimeManager();
    auto reg = Get<void(__fastcall*)(void*, void*, uint32_t, uint32_t, const char*)>(g_register,
                                                                                   "SP::cGameTimeManager::RegisterPauseGate");
    if (!t || !reg)
        return 0;
    auto it = g_gates.find(mod);
    if (it == g_gates.end()) {
        it = g_gates.emplace(mod, "ribosome:" + mod).first;
        reg(t, nullptr, Hash(it->second), 3, it->second.c_str());
    }
    return Hash(it->second);
}

bool ChangePause(const std::string& mod, bool hold)
{
    void* t = TimeManager();
    uint32_t gate = Gate(mod);
    auto f = hold ? Get<int(__fastcall*)(void*, void*, uint32_t)>(g_inc, "SP::cGameTimeManager::IncPauseGate")
                  : Get<int(__fastcall*)(void*, void*, uint32_t)>(g_dec, "SP::cGameTimeManager::DecPauseGate");
    if (!t || !gate || !f)
        return false;
    f(t, nullptr, gate);
    return true;
}

int GamePause(lua_State* L)
{
    NeedGameThread(L, "game.pause");
    std::string mod = ScriptMod(L);
    bool ok = ChangePause(mod, true);
    if (ok)
        ++g_holds[mod];
    lua_pushboolean(L, ok);
    return 1;
}

int GameResume(lua_State* L)
{
    NeedGameThread(L, "game.resume");
    std::string mod = ScriptMod(L);
    auto it = g_holds.find(mod);
    if (it != g_holds.end() && it->second > 0 && ChangePause(mod, false))
        --it->second;
    return 0;
}

int GamePaused(lua_State* L)
{
    NeedGameThread(L, "game.paused");
    uint8_t state = 0;
    void* t = TimeManager();
    lua_pushboolean(L, t && ReadMem(reinterpret_cast<uintptr_t>(t) + 0x48, &state, 1) && (state & 1));
    return 1;
}

void* TimeOfDay()
{
    return Singleton(g_timeOfDay, "SP::cTimeOfDay::Instance");
}

int GameDayLength(lua_State* L)
{
    NeedGameThread(L, "game.dayLength");
    void* t = TimeOfDay();
    float v = 0;
    if (t && ReadMem(reinterpret_cast<uintptr_t>(t) + 0x24, &v, 4))
        lua_pushnumber(L, v);
    else
        lua_pushnil(L);
    return 1;
}

int GameSetDayLength(lua_State* L)
{
    double len = luaL_checknumber(L, 1);
    NeedGameThread(L, "game.setDayLength");
    if (!(len > 0) || !std::isfinite(len))
        luaL_error(L, "game.setDayLength: the length must be more than 0");
    void* planet = Singleton(g_activePlanet, "SP::cSPLivingUniverse::GetActivePlanet");
    auto set = Get<void(__fastcall*)(void*, void*, float)>(g_setDayLength, "SP::cTimeOfDay::SetDayLength");
    void* t = TimeOfDay();
    bool ok = planet && set && t;
    if (ok)
        set(t, nullptr, float(len));
    lua_pushboolean(L, ok);
    return 1;
}

// --- audio -----------------------------------------------------------------------------------------------------

uintptr_t g_soundStart = 0, g_soundMessage = 0, g_getVolume = 0, g_setVolume = 0, g_isMuted = 0, g_mute = 0;
std::map<std::string, std::vector<uint32_t>> g_sounds;  // the sounds each mod started
std::map<uint32_t, float> g_volumesBefore;                // the player's volumes before a mod changed them
std::map<uint32_t, std::string> g_volumeMod;
int g_mutedBefore = -1;
std::string g_muteMod;

uint32_t VolumeKey(lua_State* L, int index)
{
    static const char* const names[] = {"master", "effects", "music", "voices"};
    static const uint32_t keys[] = {0xaded51d5, 0x3af239c4, 0x8bdd39ec, 0x09a0474a};
    const char* g = luaL_checkstring(L, index);
    for (int i = 0; i < 4; ++i)
        if (strcmp(g, names[i]) == 0)
            return keys[i];
    luaL_error(L, "a volume is \"master\", \"effects\", \"music\" or \"voices\", not \"%s\"", g);
    return 0;
}

int AudioPlay(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    NeedGameThread(L, "audio.play");
    auto start = Get<uint32_t(__cdecl*)(const char*, const float*)>(g_soundStart, "SP::PatchSoundStart");
    if (!start) {
        lua_pushnil(L);
        return 1;
    }
    uint32_t id;
    if (lua_isnoneornil(L, 2)) {
        id = start(name, nullptr);
    } else {
        Vec3 p = CheckVec(L, 2);
        id = start(name, &p.x);
    }
    std::vector<uint32_t>& mine = g_sounds[ScriptMod(L)];
    if (mine.size() > 256)
        mine.erase(mine.begin());
    mine.push_back(id);
    lua_pushnumber(L, id);
    return 1;
}

void StopSound(uint32_t id)
{
    auto stop = Get<void(__cdecl*)(uint32_t, uint32_t)>(g_soundMessage, "PostSoundMessage");
    if (stop)
        stop(id, 0);
}

int AudioStop(lua_State* L)
{
    uint32_t id = uint32_t(int64_t(luaL_checknumber(L, 1)));
    NeedGameThread(L, "audio.stop");
    StopSound(id);
    return 0;
}

int AudioStopAll(lua_State* L)
{
    NeedGameThread(L, "audio.stopAll");
    std::vector<uint32_t> mine;
    mine.swap(g_sounds[ScriptMod(L)]);
    for (uint32_t id : mine)
        StopSound(id);
    return 0;
}

// --- effects -----------------------------------------------------------------------------------------------------
// SP::EffectsManager() (cdecl): its slot 0x2c creates an effect by id, (id, 0, IVisualEffect** out) -> bool, as the
// placed-effect loader does (0x00f0d8b0). It finds only effects in the directories loaded at startup: Galactic
// Adventures' (rain, snow, ash, aurora, fog and more) only when the registry names the expansion (see docs/install).
// An effect: +0x04 release, +0x08 start(0), +0x0c stop(0), +0x10 running,
// +0x14 set transform. The transform (0x38 bytes): flags
// (2: rotation set, 4: position set), a change count, position, scale, a 3x3 rotation.
struct EffectTransform {
    uint16_t flags, changes;
    float pos[3];
    float scale;
    float rot[9];
};
namespace fx {
// SP::EffectsManager's vtable: Create (slot 0x2c)
constexpr int kCreate = 0x2c / 4;
// an effect's vtable: Release (0x04), Start (0x08), Stop (0x0c), SetTransform (0x14, as CPlaceableEffect places
// its effect: Spore 0x00f0dedc)
constexpr int kRelease = 0x04 / 4, kStart = 0x08 / 4, kStop = 0x0c / 4, kSetTransform = 0x14 / 4;
// EffectTransform::flags
constexpr uint16_t kRotationSet = 2, kPositionSet = 4;
// the most effects one mod keeps; past it, its oldest stops
constexpr size_t kMaxPerMod = 256;
}  // namespace fx
uintptr_t g_effects = 0;
std::map<std::string, std::vector<void*>> g_effectsOf;  // the effects each mod started (one reference each)

void StopEffect(void* e)
{
    Slot<void(__fastcall*)(void*, void*, int)>(e, fx::kStop)(e, nullptr, 0);
    Slot<void(__fastcall*)(void*, void*)>(e, fx::kRelease)(e, nullptr);
}

// An effect's float parameters (cIVisualEffect::SetFloatParams, slot 17), by the names scripts use.
namespace fxparam {
constexpr int kSetFloatParams = 0x44 / 4;
struct Name {
    const char* name;
    int id;  // cIVisualEffect::tFloatParamType
};
constexpr Name kNames[] = {{"emit", 0}, {"size", 1}, {"life", 2}, {"rate", 3}, {"alpha", 4}};
constexpr int kCount = sizeof kNames / sizeof kNames[0];
struct Values {
    float v[kCount] = {};
    bool set[kCount] = {};
    bool any() const
    {
        for (bool b : set)
            if (b)
                return true;
        return false;
    }
};
// The table at index (fields emit, size, life, rate, alpha; each 0 to 100).
Values Check(lua_State* L, int index)
{
    luaL_checktype(L, index, LUA_TTABLE);
    Values out;
    for (int i = 0; i < kCount; ++i) {
        lua_getfield(L, index, kNames[i].name);
        if (!lua_isnil(L, -1)) {
            double v = luaL_checknumber(L, -1);
            if (!(v >= 0 && v <= 100))
                luaL_error(L, "effect parameter %s: from 0 to 100", kNames[i].name);
            out.v[i] = float(v);
            out.set[i] = true;
        }
        lua_pop(L, 1);
    }
    return out;
}
void Apply(void* e, const Values& p)
{
    for (int i = 0; i < kCount; ++i)
        if (p.set[i])
            Slot<bool(__fastcall*)(void*, void*, int, const float*, int)>(e, kSetFloatParams)(e, nullptr, kNames[i].id,
                                                                                              &p.v[i], 1);
}
}  // namespace fxparam

// Put an effect at a point, scaled, with up (its z) away from the planet's centre.
void PlaceEffect(void* e, Vec3 p, double scale)
{
    EffectTransform t = {};
    t.scale = float(scale);
    t.rot[0] = t.rot[4] = t.rot[8] = 1;
    t.flags = fx::kPositionSet | fx::kRotationSet;
    t.changes = 1;
    t.pos[0] = p.x, t.pos[1] = p.y, t.pos[2] = p.z;
    // up (the effect's z) away from the planet's centre; x and y any two directions square to it
    float n = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
    if (n > 0) {
        float u[3] = {p.x / n, p.y / n, p.z / n};
        float a[3] = {std::fabs(u[0]) < 0.9f ? 1.f : 0.f, std::fabs(u[0]) < 0.9f ? 0.f : 1.f, 0};
        float x[3] = {a[1] * u[2] - a[2] * u[1], a[2] * u[0] - a[0] * u[2], a[0] * u[1] - a[1] * u[0]};
        float xn = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
        for (float& c : x)
            c /= xn;
        float y[3] = {u[1] * x[2] - u[2] * x[1], u[2] * x[0] - u[0] * x[2], u[0] * x[1] - u[1] * x[0]};
        for (int i = 0; i < 3; ++i) {  // columns: the effect's x, y and z axes
            t.rot[i * 3 + 0] = x[i];
            t.rot[i * 3 + 1] = y[i];
            t.rot[i * 3 + 2] = u[i];
        }
    }
    Slot<void(__fastcall*)(void*, void*, const EffectTransform*)>(e, fx::kSetTransform)(e, nullptr, &t);
}

int EffectsPlay(lua_State* L)
{
    uint32_t id = lua_type(L, 1) == LUA_TSTRING ? Hash(lua_tostring(L, 1))
                                                : uint32_t(int64_t(luaL_checknumber(L, 1)));
    bool placed = !lua_isnoneornil(L, 2);
    Vec3 p = placed ? CheckVec(L, 2) : Vec3{0, 0, 0};
    double scale = luaL_optnumber(L, 3, 1);
    NeedGameThread(L, "effects.play");
    void* manager = Singleton(g_effects, "SP::EffectsManager");
    void* e = nullptr;
    if (!manager || !Slot<bool(__fastcall*)(void*, void*, uint32_t, uint32_t, void**)>(manager, fx::kCreate)(manager, nullptr,
                                                                                                      id, 0, &e) ||
        !e) {
        lua_pushnil(L);
        lua_pushfstring(L, "the game has no effect 0x%08x", id);
        return 2;
    }
    if (placed)
        PlaceEffect(e, p, scale);
    Slot<bool(__fastcall*)(void*, void*, int)>(e, fx::kStart)(e, nullptr, 0);
    std::vector<void*>& mine = g_effectsOf[ScriptMod(L)];
    if (mine.size() >= fx::kMaxPerMod) {
        StopEffect(mine.front());
        mine.erase(mine.begin());
    }
    mine.push_back(e);
    lua_pushnumber(L, double(reinterpret_cast<uintptr_t>(e)));
    return 1;
}

// effects.params(handle, {emit, size, life, rate, alpha}): only the mod's own effects
int EffectsParams(lua_State* L)
{
    uintptr_t h = uintptr_t(int64_t(luaL_checknumber(L, 1)));
    fxparam::Values p = fxparam::Check(L, 2);
    NeedGameThread(L, "effects.params");
    for (void* e : g_effectsOf[ScriptMod(L)])
        if (reinterpret_cast<uintptr_t>(e) == h) {
            fxparam::Apply(e, p);
            lua_pushboolean(L, 1);
            return 1;
        }
    lua_pushboolean(L, 0);
    return 1;
}

// effects.move(handle, position, scale): only the mod's own effects
int EffectsMove(lua_State* L)
{
    uintptr_t h = uintptr_t(int64_t(luaL_checknumber(L, 1)));
    Vec3 p = CheckVec(L, 2);
    double scale = luaL_optnumber(L, 3, 1);
    NeedGameThread(L, "effects.move");
    for (void* e : g_effectsOf[ScriptMod(L)])
        if (reinterpret_cast<uintptr_t>(e) == h) {
            PlaceEffect(e, p, scale);
            lua_pushboolean(L, 1);
            return 1;
        }
    lua_pushboolean(L, 0);
    return 1;
}

// effects.stop(handle): only the mod's own effects
int EffectsStop(lua_State* L)
{
    uintptr_t h = uintptr_t(int64_t(luaL_checknumber(L, 1)));
    NeedGameThread(L, "effects.stop");
    std::vector<void*>& mine = g_effectsOf[ScriptMod(L)];
    for (auto it = mine.begin(); it != mine.end(); ++it)
        if (reinterpret_cast<uintptr_t>(*it) == h) {
            StopEffect(*it);
            mine.erase(it);
            lua_pushboolean(L, 1);
            return 1;
        }
    lua_pushboolean(L, 0);
    return 1;
}

int AudioVolume(lua_State* L)
{
    uint32_t key = VolumeKey(L, 1);
    NeedGameThread(L, "audio.volume");
    auto get = Get<bool(__stdcall*)(uint32_t, float*)>(g_getVolume, "SP::Audio::cAudioPreferences::GetVolume");
    float v = 0;
    if (get && get(key, &v))
        lua_pushnumber(L, v);
    else
        lua_pushnil(L);
    return 1;
}

int AudioSetVolume(lua_State* L)
{
    uint32_t key = VolumeKey(L, 1);
    double v = luaL_checknumber(L, 2);
    NeedGameThread(L, "audio.setVolume");
    if (!(v >= 0 && v <= 1))
        luaL_error(L, "audio.setVolume: a volume is from 0 to 1");
    auto get = Get<bool(__stdcall*)(uint32_t, float*)>(g_getVolume, "SP::Audio::cAudioPreferences::GetVolume");
    auto set = Get<void(__stdcall*)(uint32_t, float)>(g_setVolume, "SP::Audio::cAudioPreferences::SetVolume");
    float before = 0;
    if (!get || !set || !get(key, &before)) {
        lua_pushboolean(L, false);
        return 1;
    }
    if (!g_volumesBefore.count(key))
        g_volumesBefore[key] = before;
    g_volumeMod[key] = ScriptMod(L);
    set(key, float(v));
    lua_pushboolean(L, true);
    return 1;
}

int AudioMuted(lua_State* L)
{
    NeedGameThread(L, "audio.muted");
    auto muted = Get<bool(__cdecl*)()>(g_isMuted, "SP::Audio::cAudioPreferences::IsMuted");
    lua_pushboolean(L, muted && muted());
    return 1;
}

int AudioMute(lua_State* L)
{
    bool on = lua_toboolean(L, 1) != 0;
    NeedGameThread(L, "audio.mute");
    auto muted = Get<bool(__cdecl*)()>(g_isMuted, "SP::Audio::cAudioPreferences::IsMuted");
    auto mute = Get<void(__stdcall*)(bool)>(g_mute, "SP::Audio::cAudioPreferences::Mute");
    if (!muted || !mute) {
        lua_pushboolean(L, false);
        return 1;
    }
    if (g_mutedBefore < 0)
        g_mutedBefore = muted() ? 1 : 0;
    g_muteMod = ScriptMod(L);
    mute(on);
    lua_pushboolean(L, true);
    return 1;
}

// --- planet ----------------------------------------------------------------------------------------------------

uintptr_t g_planetModel = 0, g_loaded = 0, g_radiusAt = 0, g_waterHeight = 0, g_waterDepth = 0, g_surface = 0,
          g_weatherOn = 0, g_rainEvent = 0, g_storm = 0;

// The planet model with a planet loaded, or nullptr.
void* Planet()
{
    void* p = Singleton(g_planetModel, "SP::PlanetModel");
    auto loaded = Get<bool(__fastcall*)(void*, void*)>(g_loaded, "SP::cPlanetModel::GetIsPlanetLoaded");
    uintptr_t sphere = 0, map = 0;
    if (!p || !loaded || !loaded(p, nullptr) || !ReadMem(reinterpret_cast<uintptr_t>(p) + 0x20, &sphere, 4) || !sphere ||
        !ReadMem(reinterpret_cast<uintptr_t>(p) + 0x24, &map, 4) || !map)
        return nullptr;
    return p;
}

int PlanetLoaded(lua_State* L)
{
    NeedGameThread(L, "planet.loaded");
    lua_pushboolean(L, Planet() != nullptr);
    return 1;
}

int PlanetRadiusAt(lua_State* L)
{
    Vec3 p = CheckVec(L, 1);
    NeedGameThread(L, "planet.radiusAt");
    void* planet = Planet();
    auto f = Get<float(__fastcall*)(void*, void*, const Vec3*)>(g_radiusAt, "SP::cPlanetModel::GetRadiusAt");
    if (planet && f)
        lua_pushnumber(L, f(planet, nullptr, &p));
    else
        lua_pushnil(L);
    return 1;
}

float SeaRadius(void* planet)
{
    auto f = Get<float(__fastcall*)(void*, void*)>(g_waterHeight, "SP::cPlanetModel::GetWaterHeight");
    return f ? f(planet, nullptr) : NAN;
}

int PlanetSeaLevel(lua_State* L)
{
    NeedGameThread(L, "planet.seaLevel");
    void* planet = Planet();
    float r = planet ? SeaRadius(planet) : NAN;
    if (std::isfinite(r))
        lua_pushnumber(L, r);
    else
        lua_pushnil(L);
    return 1;
}

int PlanetHeightAt(lua_State* L)
{
    Vec3 p = CheckVec(L, 1);
    NeedGameThread(L, "planet.heightAt");
    void* planet = Planet();
    auto f = Get<float(__fastcall*)(void*, void*, const Vec3*)>(g_radiusAt, "SP::cPlanetModel::GetRadiusAt");
    float sea = planet ? SeaRadius(planet) : NAN;
    if (planet && f && std::isfinite(sea))
        lua_pushnumber(L, f(planet, nullptr, &p) - sea);
    else
        lua_pushnil(L);
    return 1;
}

int PlanetWaterDepth(lua_State* L)
{
    Vec3 p = CheckVec(L, 1);
    NeedGameThread(L, "planet.waterDepth");
    void* planet = Planet();
    auto f = Get<float(__fastcall*)(void*, void*, const Vec3*, bool)>(g_waterDepth, "SP::cPlanetModel::GetWaterDepth");
    if (planet && f)
        lua_pushnumber(L, f(planet, nullptr, &p, true));
    else
        lua_pushnil(L);
    return 1;
}

int PlanetSurface(lua_State* L)
{
    Vec3 d = CheckVec(L, 1);
    NeedGameThread(L, "planet.surface");
    void* planet = Planet();
    auto f = Get<Vec3*(__fastcall*)(void*, void*, Vec3*, const Vec3*)>(g_surface,
                                                                       "SP::cPlanetModel::DirectionToSurfacePosition");
    if (!planet || !f || (d.x == 0 && d.y == 0 && d.z == 0)) {
        lua_pushnil(L);
        return 1;
    }
    Vec3 out{};
    f(planet, nullptr, &out, &d);
    lua_pushvector(L, out.x, out.y, out.z);
    return 1;
}

// The weather manager, as the game's rain event finds it: the planet model's terrain (+0x24), its slot 5
// (mov eax, [ecx+0x210]).
void* WeatherManager(void* planet)
{
    uintptr_t terrain = 0;
    if (!ReadMem(reinterpret_cast<uintptr_t>(planet) + 0x24, &terrain, 4) || !terrain)
        return nullptr;
    return Slot<void*(__fastcall*)(void*, void*)>(reinterpret_cast<void*>(terrain), 5)(reinterpret_cast<void*>(terrain),
                                                                                       nullptr);
}

// The weather manager's local thunderstorm (the dev build's cWeatherManager::StartLocalThunderStorm(cSPVector3,
// float)). It isn't in the function table: its only caller, the random rain event's TriggerEvent, calls it at +0xa2
// in both games (Spore 0x00fc6f00, Galactic Adventures 0x00fc6ec0), so it's read from that call once TriggerEvent's
// fingerprint has been checked. __thiscall: the position's three floats and the length by value.
using StormFn = void(__fastcall*)(void*, void*, float, float, float, float);
StormFn StormFunction()
{
    if (!g_storm) {
        uintptr_t event = Fn("SP::cRainStormEvent::TriggerEvent");
        uint8_t op = 0;
        int32_t rel = 0;
        if (event && ReadMem(event + 0xa2, &op, 1) && op == 0xe8 && ReadMem(event + 0xa3, &rel, 4))
            g_storm = event + 0xa7 + rel;
        else
            Log("planet.storm: the rain event's call to the storm isn't where it should be; storms are off");
    }
    return reinterpret_cast<StormFn>(g_storm);
}

// The storm starts only where the game allows storms: its count of them (+0x160) is 0 unless the effects setting is
// High (weather level 2) and the planet has an atmosphere.
int PlanetStorm(lua_State* L)
{
    Vec3 p = CheckVec(L, 1);
    double seconds = luaL_optnumber(L, 2, 90);
    if (!(seconds > 0) || seconds > 3600)
        luaL_error(L, "planet.storm: seconds from 0 to 3600");
    NeedGameThread(L, "planet.storm");
    void* planet = Planet();
    void* weather = planet ? WeatherManager(planet) : nullptr;
    StormFn start = StormFunction();
    int allowed = 0;
    const char* why = nullptr;
    if (!planet)
        why = "no planet is loaded";
    else if (!weather || !start)
        why = "the game's storms can't be reached in this build";
    else if (!ReadMem(reinterpret_cast<uintptr_t>(weather) + 0x160, &allowed, 4) || allowed <= 0)
        why = "this planet has no storms: the game shows them only with Effects set to High, on planets with an "
              "atmosphere";
    if (why) {
        lua_pushboolean(L, 0);
        lua_pushstring(L, why);
        return 2;
    }
    start(weather, nullptr, p.x, p.y, p.z, float(seconds));
    lua_pushboolean(L, 1);
    return 1;
}

int PlanetWeather(lua_State* L)
{
    bool on = lua_toboolean(L, 1) != 0;
    NeedGameThread(L, "planet.weather");
    void* planet = Planet();
    uintptr_t sphere = 0, weather = 0;
    auto f = Get<void(__fastcall*)(void*, void*, bool)>(g_weatherOn, "SP::cWeatherManager::SetWeatherOn");
    bool ok = planet && f && ReadMem(reinterpret_cast<uintptr_t>(planet) + 0x20, &sphere, 4) && sphere &&
              ReadMem(sphere + 0x210, &weather, 4) && weather;
    if (ok)
        f(reinterpret_cast<void*>(weather), nullptr, on);
    lua_pushboolean(L, ok);
    return 1;
}

// The weather manager's effects (SP::cWeatherManager, read in UpdateTerrainPhase 0x00fc3f30, UpdateEffects
// 0x00fc5f80, UpdateStormPhase 0x00fc6950 and UpdateMapsOnTick 0x00fc7430; the same in both games). Each kind
// has the id now in use and one per temperature phase, which UpdateTerrainPhase copies to the one in use whenever
// the temperature changes: so a change goes to all of them. The ids come from the weather property list
// (0x0243ad2b!0x12e95823) when a planet loads, except the warm ambient, which is built in.
namespace weather {
struct Kind {
    const char* name;
    uint32_t current;     // the id in use
    uint32_t phases[5];   // per temperature phase (0 where the kind has fewer)
    uint32_t running;     // the effect started from it, restarted on a change (0: none)
};
constexpr Kind kKinds[] = {
    // always on around the camera: ice, cold, warm, hot, lava
    {"ambient", 0x44, {0x60, 0x64, 0x68, 0x6c, 0x70}, 0x28},
    // around the camera while it's inside a storm (the rain): cold, warm, hot
    {"inStorm", 0x50, {0x54, 0x58, 0x5c}, 0x2c},
    // the storms that roam the planet: cold, warm, hot
    {"storm", 0x74, {0x78, 0x7c, 0x80}, 0},
    // the storm planet.storm and the game's rain event start: cold, warm, hot
    {"localStorm", 0x84, {0x88, 0x8c, 0x90}, 0},
};
constexpr uint32_t kFirst = 0x44, kLast = 0x94;  // the span saved to put back
struct Saved {
    uintptr_t manager = 0;
    std::string mod;
    uint32_t values[(kLast - kFirst) / 4] = {};
};
Saved g_saved;

uint32_t& At(uintptr_t manager, uint32_t offset)
{
    return *reinterpret_cast<uint32_t*>(manager + offset);
}

// Stop the effect started from a kind, so the manager starts the new id in its place.
void Restart(uintptr_t manager, const Kind& k)
{
    if (!k.running)
        return;
    void* e = reinterpret_cast<void*>(At(manager, k.running));
    if (!e)
        return;
    At(manager, k.running) = 0;
    StopEffect(e);
}

// A mod's parameters for the effect started from a kind (ambient, inStorm): applied each frame the effect is there,
// so they hold when the manager starts it again.
struct Held {
    fxparam::Values values;
    std::string mod;
    void* appliedTo = nullptr;  // the effect they were last given to: once per effect the game starts
};
std::map<int, Held> g_params;  // by index in kKinds

// The effects' app flag the manager turns on while the camera is inside a storm (UpdateStormPhase: [+0xd8] slot
// 0x98 with (0x16, 1), and (0x16, 0) on leaving; Swarm's -appFlag): effects draw their in-storm parts with it.
constexpr uint32_t kFlagsObject = 0xd8;
constexpr int kSetAppFlag = 0x98 / 4;
constexpr int kInStormFlag = 0x16;
std::string g_stormyMod;  // the mod holding the in-storm look on everywhere ("" none)

void SetInStormFlag(uintptr_t manager, bool on)
{
    void* flags = reinterpret_cast<void*>(At(manager, kFlagsObject));
    if (flags)
        Slot<void(__fastcall*)(void*, void*, int, int)>(flags, kSetAppFlag)(flags, nullptr, kInStormFlag, on);
}

// The temperature flags the manager sets in UpdateTerrainPhase (ice 0x17, cold 0x18, warm 0x19, hot 0x1a, lava 0x1b):
// effects draw their ice, cold, ... parts by them. A climate a mod holds is set every frame; letting go makes the
// manager work its own out again on the next tick, by forgetting the temperature it last saw (+0xec).
constexpr const char* kClimates[] = {"ice", "cold", "warm", "hot", "lava"};
constexpr int kFirstClimateFlag = 0x17;
constexpr uint32_t kSeenTemperature = 0xec;
int g_climate = -1;  // index in kClimates, -1: the planet's own
std::string g_climateMod;

void SetFlag(uintptr_t manager, int flag, bool on)
{
    void* flags = reinterpret_cast<void*>(At(manager, kFlagsObject));
    if (flags)
        Slot<void(__fastcall*)(void*, void*, int, int)>(flags, kSetAppFlag)(flags, nullptr, flag, on);
}

void ReleaseClimate()
{
    if (g_climate < 0)
        return;
    g_climate = -1;
    g_climateMod.clear();
    void* planet = Planet();
    if (uintptr_t manager = planet ? reinterpret_cast<uintptr_t>(WeatherManager(planet)) : 0)
        *reinterpret_cast<float*>(manager + kSeenTemperature) = -1;  // no real temperature: recomputed next tick
}

void ApplyParams()
{
    if (g_climate >= 0) {
        void* planet = Planet();
        if (uintptr_t manager = planet ? reinterpret_cast<uintptr_t>(WeatherManager(planet)) : 0)
            for (int i = 0; i < int(std::size(kClimates)); ++i)
                SetFlag(manager, kFirstClimateFlag + i, i == g_climate);
    }
    if (!g_stormyMod.empty()) {
        void* planet = Planet();
        if (uintptr_t manager = planet ? reinterpret_cast<uintptr_t>(WeatherManager(planet)) : 0)
            SetInStormFlag(manager, true);
    }
    if (g_params.empty())
        return;
    void* planet = Planet();
    uintptr_t manager = planet ? reinterpret_cast<uintptr_t>(WeatherManager(planet)) : 0;
    if (!manager)
        return;
    for (auto& [index, held] : g_params) {
        void* e = reinterpret_cast<void*>(At(manager, kKinds[index].running));
        if (e && e != held.appliedTo) {
            fxparam::Apply(e, held.values);
            held.appliedTo = e;
        }
    }
}

void PutBack()
{
    void* planet = Planet();
    uintptr_t manager = planet ? reinterpret_cast<uintptr_t>(WeatherManager(planet)) : 0;
    if (g_saved.manager && manager == g_saved.manager) {
        std::memcpy(reinterpret_cast<void*>(manager + kFirst), g_saved.values, sizeof g_saved.values);
        for (const Kind& k : kKinds)
            Restart(manager, k);
    }
    g_saved = {};
}
}  // namespace weather

// planet.weatherParams(kind, {emit, size, life, rate, alpha} or nil): the look of the weather's ambient or in-storm
// effect, held until changed, cleared (nil) or the mod is turned off; given to each effect the game starts there.
int PlanetWeatherParams(lua_State* L)
{
    const char* kind = luaL_checkstring(L, 1);
    int index = -1;
    for (int i = 0; i < int(std::size(weather::kKinds)); ++i)
        if (std::strcmp(weather::kKinds[i].name, kind) == 0 && weather::kKinds[i].running)
            index = i;
    if (index < 0)
        luaL_error(L, "planet.weatherParams: the kind is \"ambient\" or \"inStorm\"");
    NeedGameThread(L, "planet.weatherParams");
    if (lua_isnoneornil(L, 2)) {
        weather::g_params.erase(index);
        return 0;
    }
    fxparam::Values p = fxparam::Check(L, 2);
    weather::g_params[index] = {p, ScriptMod(L)};
    return 0;
}

// planet.climate(name or nil): the weather's effects look as on an ice, cold, warm, hot or lava planet; nil: the
// planet's own again.
int PlanetClimate(lua_State* L)
{
    int index = -1;
    if (!lua_isnoneornil(L, 1)) {
        const char* name = luaL_checkstring(L, 1);
        for (int i = 0; i < int(std::size(weather::kClimates)); ++i)
            if (std::strcmp(name, weather::kClimates[i]) == 0)
                index = i;
        if (index < 0)
            luaL_error(L, "planet.climate: \"ice\", \"cold\", \"warm\", \"hot\", \"lava\" or nil");
    }
    NeedGameThread(L, "planet.climate");
    std::string mod = ScriptMod(L);
    if (index >= 0) {
        weather::g_climate = index;
        weather::g_climateMod = mod;
    } else if (weather::g_climateMod == mod)
        weather::ReleaseClimate();
    return 0;
}

// planet.stormy(on): hold the in-storm look on everywhere (true), or give it back to the game (false).
int PlanetStormy(lua_State* L)
{
    bool on = lua_toboolean(L, 1) != 0;
    NeedGameThread(L, "planet.stormy");
    std::string mod = ScriptMod(L);
    if (on)
        weather::g_stormyMod = mod;
    else if (weather::g_stormyMod == mod) {
        weather::g_stormyMod.clear();
        void* planet = Planet();
        if (uintptr_t manager = planet ? reinterpret_cast<uintptr_t>(WeatherManager(planet)) : 0)
            weather::SetInStormFlag(manager, false);
    }
    return 0;
}

// planet.weatherEffects(): the ids in use; planet.weatherEffects({kind = id, ...}): use those from now on.
int PlanetWeatherEffects(lua_State* L)
{
    bool set = !lua_isnoneornil(L, 1);
    if (set)
        luaL_checktype(L, 1, LUA_TTABLE);
    NeedGameThread(L, "planet.weatherEffects");
    void* planet = Planet();
    uintptr_t manager = planet ? reinterpret_cast<uintptr_t>(WeatherManager(planet)) : 0;
    if (!manager) {
        lua_pushnil(L);
        lua_pushstring(L, "no planet is loaded");
        return 2;
    }
    if (set) {
        for (const weather::Kind& k : weather::kKinds) {
            lua_getfield(L, 1, k.name);
            if (!lua_isnil(L, -1)) {
                uint32_t id = lua_type(L, -1) == LUA_TSTRING ? Hash(lua_tostring(L, -1))
                                                             : uint32_t(int64_t(luaL_checknumber(L, -1)));
                if (weather::g_saved.manager != manager) {
                    weather::PutBack();
                    weather::g_saved.manager = manager;
                    weather::g_saved.mod = ScriptMod(L);
                    std::memcpy(weather::g_saved.values, reinterpret_cast<void*>(manager + weather::kFirst),
                                sizeof weather::g_saved.values);
                }
                weather::At(manager, k.current) = id;
                for (uint32_t phase : k.phases)
                    if (phase)
                        weather::At(manager, phase) = id;
                weather::Restart(manager, k);
            }
            lua_pop(L, 1);
        }
    }
    // { ambient = id, ..., phases = { ambient = {ice, cold, warm, hot, lava}, inStorm = {cold, warm, hot}, ... } }
    lua_createtable(L, 0, 5);
    lua_createtable(L, 0, 4);
    for (const weather::Kind& k : weather::kKinds) {
        lua_pushnumber(L, weather::At(manager, k.current));
        lua_setfield(L, -3, k.name);
        lua_createtable(L, 5, 0);
        int n = 0;
        for (uint32_t phase : k.phases)
            if (phase) {
                lua_pushnumber(L, weather::At(manager, phase));
                lua_rawseti(L, -2, ++n);
            }
        lua_setfield(L, -2, k.name);
    }
    lua_setfield(L, -2, "phases");
    return 1;
}

// --- empires ---------------------------------------------------------------------------------------------------

constexpr uintptr_t kEmpireId = 0x84, kEmpireMoney = 0xd0;
uintptr_t g_playerEmpire = 0, g_starManager = 0, g_empireById = 0, g_deltaMoney = 0, g_setMoney = 0,
          g_relationships = 0, g_getRelationship = 0, g_atWar = 0, g_allied = 0, g_peace = 0, g_alliance = 0, g_war = 0;

void* PlayerEmpire()
{
    return Singleton(g_playerEmpire, "SP::cSPLivingUniverse::GetPlayerEmpire");
}

// The empire with this id (nil or none: the player's), or nullptr.
void* Empire(lua_State* L, int index)
{
    if (lua_isnoneornil(L, index))
        return PlayerEmpire();
    uint32_t id = uint32_t(int64_t(luaL_checknumber(L, index)));
    void* stars = Singleton(g_starManager, "SP::StarManager");
    auto byId = Get<void*(__fastcall*)(void*, void*, uint32_t)>(g_empireById, "SP::cStarManager::GetEmpireByID");
    return stars && byId ? byId(stars, nullptr, id) : nullptr;
}

int SpacePlayerEmpire(lua_State* L)
{
    NeedGameThread(L, "space.playerEmpire");
    void* e = PlayerEmpire();
    uint32_t id = 0;
    if (e && ReadMem(reinterpret_cast<uintptr_t>(e) + kEmpireId, &id, 4))
        lua_pushnumber(L, id);
    else
        lua_pushnil(L);
    return 1;
}

// Every empire's id, from the star manager's map of them: an eastl::map<uint32_t, AutoRefCount<cEmpire>> at +0x150,
// its anchor node at +0x154 (root at +0x15c, size at +0x164); a node's key at +0x10 and empire at +0x14. The same
// offsets are in GetEmpireByID's shipped code in both games (lea ecx, [esi+0x150]; add esi, 0x154; [eax+0x14]), and
// using that function's address (checked by its fingerprint) ties them to the build. Each empire's own id (+0x84)
// must match its key.
int SpaceEmpires(lua_State* L)
{
    NeedGameThread(L, "space.empires");
    lua_newtable(L);
    void* stars = Singleton(g_starManager, "SP::StarManager");
    if (!stars || !Get<void*(__fastcall*)(void*, void*, uint32_t)>(g_empireById, "SP::cStarManager::GetEmpireByID"))
        return 1;
    uintptr_t base = reinterpret_cast<uintptr_t>(stars), anchor = base + 0x154, root = 0;
    uint32_t size = 0;
    if (!ReadMem(anchor + 8, &root, 4) || !ReadMem(anchor + 0x10, &size, 4) || size > 100000)
        return 1;
    std::vector<uintptr_t> stack;
    int n = 0;
    uintptr_t node = root;
    for (uint32_t steps = 0; (node && node != anchor) || !stack.empty(); ++steps) {
        if (steps > 2 * size + 2)  // a damaged tree: stop rather than loop
            break;
        if (node && node != anchor) {
            stack.push_back(node);
            if (!ReadMem(node + 4, &node, 4))  // left
                break;
            continue;
        }
        node = stack.back();
        stack.pop_back();
        uint32_t key = 0, id = 0;
        uintptr_t empire = 0;
        if (ReadMem(node + 0x10, &key, 4) && ReadMem(node + 0x14, &empire, 4) && empire &&
            ReadMem(empire + kEmpireId, &id, 4) && id == key) {
            lua_pushnumber(L, key);
            lua_rawseti(L, -2, ++n);
        }
        if (!ReadMem(node, &node, 4))  // right
            break;
    }
    return 1;
}

int SpaceMoney(lua_State* L)
{
    NeedGameThread(L, "space.money");
    void* e = Empire(L, 1);
    int32_t money = 0;
    if (e && ReadMem(reinterpret_cast<uintptr_t>(e) + kEmpireMoney, &money, 4))
        lua_pushnumber(L, money);
    else
        lua_pushnil(L);
    return 1;
}

int SpaceChangeMoney(lua_State* L, bool add)
{
    double n = luaL_checknumber(L, 1);
    NeedGameThread(L, add ? "space.addMoney" : "space.setMoney");
    if (n != std::floor(n) || std::fabs(n) > 99999999)
        luaL_error(L, "%s: a whole number of at most 99,999,999", add ? "space.addMoney" : "space.setMoney");
    void* e = Empire(L, 2);
    auto f = add ? Get<void(__fastcall*)(void*, void*, int)>(g_deltaMoney, "SP::cEmpire::DeltaEmpireMoney")
                 : Get<void(__fastcall*)(void*, void*, int)>(g_setMoney, "SP::cEmpire::SetEmpireMoney");
    bool ok = e && f;
    if (ok)
        f(e, nullptr, int(n));
    lua_pushboolean(L, ok);
    return 1;
}

int SpaceSetMoney(lua_State* L) { return SpaceChangeMoney(L, false); }
int SpaceAddMoney(lua_State* L) { return SpaceChangeMoney(L, true); }

void* Relationships()
{
    return Singleton(g_relationships, "SP::GameRelationshipManager");
}

bool TwoEmpires(lua_State* L, const char* fn, void*& a, void*& b)
{
    NeedGameThread(L, fn);
    luaL_checknumber(L, 1);
    luaL_checknumber(L, 2);
    a = Empire(L, 1);
    b = Empire(L, 2);
    return a && b && Relationships();
}

int SpaceRelationship(lua_State* L)
{
    void *a, *b;
    auto f = Get<float(__fastcall*)(void*, void*, uint32_t, uint32_t, int)>(g_getRelationship,
                                                                          "SP::cRelationshipManager::GetRelationship");
    if (!TwoEmpires(L, "space.relationship", a, b) || !f) {
        lua_pushnil(L);
        return 1;
    }
    uint32_t ia = 0, ib = 0;
    ReadMem(reinterpret_cast<uintptr_t>(a) + kEmpireId, &ia, 4);
    ReadMem(reinterpret_cast<uintptr_t>(b) + kEmpireId, &ib, 4);
    lua_pushnumber(L, f(Relationships(), nullptr, ia, ib, 0));
    return 1;
}

// IsAtWar and IsAllied: two overloads each; the one taking empires (not ids) is this size
int SpaceTest(lua_State* L, const char* fn, uintptr_t& cache, const char* name, uint32_t size)
{
    void *a, *b;
    auto f = Get<bool(__fastcall*)(void*, void*, void*, void*)>(cache, name, size);
    if (!TwoEmpires(L, fn, a, b) || !f) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushboolean(L, f(Relationships(), nullptr, a, b));
    return 1;
}

int SpaceAtWar(lua_State* L) { return SpaceTest(L, "space.atWar", g_atWar, "SP::cRelationshipManager::IsAtWar", 83); }
int SpaceAllied(lua_State* L) { return SpaceTest(L, "space.allied", g_allied, "SP::cRelationshipManager::IsAllied", 85); }

int SpaceMake(lua_State* L, const char* fn, uintptr_t& cache, const char* name)
{
    void *a, *b;
    auto f = Get<void(__fastcall*)(void*, void*, void*, void*)>(cache, name);
    bool ok = TwoEmpires(L, fn, a, b) && f && a != b;
    if (ok)
        f(Relationships(), nullptr, a, b);
    lua_pushboolean(L, ok);
    return 1;
}

int SpaceMakePeace(lua_State* L)
{
    return SpaceMake(L, "space.makePeace", g_peace, "SP::cRelationshipManager::StartPeace");
}

// StartWar(a, b): does nothing when they're already at war; a war with the player tells the player
int SpaceMakeWar(lua_State* L)
{
    return SpaceMake(L, "space.makeWar", g_war, "SP::cRelationshipManager::StartWar");
}

int SpaceMakeAlliance(lua_State* L)
{
    return SpaceMake(L, "space.makeAlliance", g_alliance, "SP::cRelationshipManager::StartAlliance");
}

// --- civilization ----------------------------------------------------------------------------------------------

uintptr_t g_nouns = 0, g_playerCiv = 0, g_civMoney = 0, g_civSpend = 0;

void* PlayerCiv()
{
    void* nouns = Singleton(g_nouns, "SP::NounManager");
    auto f = Get<void*(__fastcall*)(void*, void*)>(g_playerCiv, "SP::cGameNounManager::GetPlayerCivilization");
    // GetPlayerCivilization reads through the player's empire, so only with one
    if (!nouns || !f || !PlayerEmpire())
        return nullptr;
    return f(nouns, nullptr);
}

int CivMoney(lua_State* L)
{
    NeedGameThread(L, "civ.money");
    void* civ = PlayerCiv();
    auto f = Get<float(__fastcall*)(void*, void*)>(g_civMoney, "SP::cCivilization::GetMoney");
    if (civ && f)
        lua_pushnumber(L, f(civ, nullptr));
    else
        lua_pushnil(L);
    return 1;
}

int CivSpend(lua_State* L)
{
    double n = luaL_checknumber(L, 1);
    NeedGameThread(L, "civ.spend");
    if (!std::isfinite(n))
        luaL_error(L, "civ.spend: give a number");
    void* civ = PlayerCiv();
    auto f = Get<void(__fastcall*)(void*, void*, float)>(g_civSpend, "SP::cCivilization::SpendMoney");
    bool ok = civ && f;
    if (ok)
        f(civ, nullptr, float(n));
    lua_pushboolean(L, ok);
    return 1;
}

std::vector<std::string> g_forget;

void SetFields(lua_State* L, std::initializer_list<std::pair<const char*, lua_CFunction>> fns)
{
    for (auto& [name, fn] : fns) {
        lua_pushcfunction(L, fn, name);
        lua_setfield(L, -2, name);
    }
}

}  // namespace

// Each frame on the game's thread, holding the VM: messages queued since the last, and mods turned off.
void WorldFrame()
{
    if (!g_toListen.empty() && MessageServer()) {
        std::vector<uint32_t> ids;
        ids.swap(g_toListen);
        for (uint32_t id : ids)
            Listen(id);
    }
    if (g_queueReady) {
        std::vector<uint32_t> queued;
        EnterCriticalSection(&g_queueLock);
        queued.swap(g_queued);
        LeaveCriticalSection(&g_queueLock);
        for (uint32_t id : queued)
            Emit(id);
    }
    weather::ApplyParams();
    std::vector<std::string> forget;
    forget.swap(g_forget);
    for (const std::string& mod : forget) {
        auto h = g_holds.find(mod);
        for (int i = h == g_holds.end() ? 0 : h->second; i > 0; --i)
            ChangePause(mod, false);
        g_holds.erase(mod);
        if (weather::g_saved.manager && weather::g_saved.mod == mod)
            weather::PutBack();
        if (weather::g_stormyMod == mod)
            weather::g_stormyMod.clear();
        if (weather::g_climateMod == mod)
            weather::ReleaseClimate();
        for (auto it = weather::g_params.begin(); it != weather::g_params.end();)
            it = it->second.mod == mod ? weather::g_params.erase(it) : std::next(it);
        auto fx = g_effectsOf.find(mod);
        if (fx != g_effectsOf.end()) {
            for (void* e : fx->second)
                StopEffect(e);
            g_effectsOf.erase(fx);
        }
        auto s = g_sounds.find(mod);
        if (s != g_sounds.end()) {
            for (uint32_t id : s->second)
                StopSound(id);
            g_sounds.erase(s);
        }
        auto set = Get<void(__stdcall*)(uint32_t, float)>(g_setVolume, "SP::Audio::cAudioPreferences::SetVolume");
        for (auto it = g_volumeMod.begin(); it != g_volumeMod.end();)
            if (it->second == mod) {
                if (set && g_volumesBefore.count(it->first))
                    set(it->first, g_volumesBefore[it->first]);
                g_volumesBefore.erase(it->first);
                it = g_volumeMod.erase(it);
            } else {
                ++it;
            }
        auto mute = Get<void(__stdcall*)(bool)>(g_mute, "SP::Audio::cAudioPreferences::Mute");
        if (g_muteMod == mod && g_mutedBefore >= 0 && mute) {
            mute(g_mutedBefore != 0);
            g_mutedBefore = -1;
            g_muteMod.clear();
        }
    }
}

// A mod turned off (any thread, holding the VM): its pauses, sounds and volume changes are undone at the next frame.
void ForgetWorld(const std::string& folder)
{
    g_forget.push_back(folder);
}

void RegisterWorld(lua_State* L)
{
    lua_newtable(L);
    SetFields(L, {{"run", ConsoleRun}});
    lua_setglobal(L, "console");
    lua_newtable(L);
    SetFields(L, {{"on", MessagesOn}, {"send", MessagesSend}});
    lua_setglobal(L, "messages");
    lua_getglobal(L, "game");
    SetFields(L, {{"pause", GamePause}, {"resume", GameResume}, {"paused", GamePaused}, {"dayLength", GameDayLength},
                  {"setDayLength", GameSetDayLength}});
    lua_pop(L, 1);
    lua_newtable(L);
    SetFields(L, {{"play", AudioPlay}, {"stop", AudioStop}, {"stopAll", AudioStopAll}, {"volume", AudioVolume},
                  {"setVolume", AudioSetVolume}, {"muted", AudioMuted}, {"mute", AudioMute}});
    lua_setglobal(L, "audio");
    lua_newtable(L);
    SetFields(L, {{"loaded", PlanetLoaded}, {"radiusAt", PlanetRadiusAt}, {"heightAt", PlanetHeightAt},
                  {"waterDepth", PlanetWaterDepth}, {"seaLevel", PlanetSeaLevel}, {"surface", PlanetSurface},
                  {"weather", PlanetWeather}, {"storm", PlanetStorm},
                  {"weatherEffects", PlanetWeatherEffects},
                  {"weatherParams", PlanetWeatherParams},
                  {"stormy", PlanetStormy}, {"climate", PlanetClimate}});
    lua_setglobal(L, "planet");
    lua_newtable(L);
    SetFields(L, {{"playerEmpire", SpacePlayerEmpire}, {"empires", SpaceEmpires}, {"money", SpaceMoney}, {"setMoney", SpaceSetMoney},
                  {"addMoney", SpaceAddMoney}, {"relationship", SpaceRelationship}, {"atWar", SpaceAtWar},
                  {"allied", SpaceAllied}, {"makePeace", SpaceMakePeace}, {"makeAlliance", SpaceMakeAlliance},
                  {"makeWar", SpaceMakeWar}});
    lua_setglobal(L, "space");
    lua_newtable(L);
    SetFields(L, {{"money", CivMoney}, {"spend", CivSpend}});
    lua_setglobal(L, "civ");
    lua_newtable(L);
    SetFields(L, {{"play", EffectsPlay}, {"stop", EffectsStop}, {"params", EffectsParams}, {"move", EffectsMove}});
    lua_setglobal(L, "effects");
}

}  // namespace ribosome

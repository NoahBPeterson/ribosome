// Handles: game objects held by scripts.
//
// A handle keeps one reference to the object (the game's own reference counting), so the object's memory stays
// valid as long as a script holds the handle, and releases it when Luau collects the handle. The game may still
// destroy the object in the meantime (a creature dies and is removed): `destroyed` says so, and then the other
// fields read as nil and writes are ignored.
//
// The first kind is the combatant (SP::cCombatant, the part of a creature, vehicle or building that fights).
// Everything used here is from the shipped code, not from the decompilation's headers (which have other offsets):
//   vtable +0x60 AddRef, +0x64 Release     TakeHit's swap of the current target (AutoRefCount)
//   vtable +0x0c owner object; its vtable +0x2c "is destroyed"   TakeHit's check of the attacker
//   +0x34 damage state, +0x38 health       GetDamageState; TakeHit's subtraction
//   SP::NounManager() +0x54 the player's creature; its combatant at +0x5a8   GetAvatar; measured in a fight
//
// The second kind is the creature (SP::cCreatureAnimal), from a combatant whose owner (vtable +0x0c) is one: the
// player's combatant's owner is the player's creature itself (seen in the game), identified by its vtable:
// link-time 0x0146a080 in Galactic Adventures, 0x0146a0e0 in Spore (its 67 slots line up with Galactic Adventures'
// through spore-decomp's work/ga_map.json: 60 are the mapped functions, none differ, 7 are Galactic Adventures'
// own). Held through its combatant's reference.
//   +0xc0 the spatial part (SP::cSpatialObject): the creature vtable's thunks into it start with
//     `sub ecx, 0xc0`; its vtable (0x01469ec0) slot 11 is `lea eax, [ecx + 4]; ret` (the position) and slot 12
//     `lea eax, [ecx + 0x10]; ret` (the orientation), as the decompilation's header has them (mPosition +0x4,
//     mOrientation +0x10). Seen in the game: the position moved 10.9 units in 2.5 s of walking, 503.6 units
//     from the planet's centre, and +0x10 holds a unit quaternion.
//
//   local c = game.player().creature  -- a Creature, or nil
//   c.position (a vector), c.orientation ({x, y, z, w}), c.combatant, c.isPlayer, c.destroyed
//   local me = game.player()          -- a Combatant, or nil outside a game with a player creature
//   me.health, me.state, me.isPlayer, me.destroyed
//   me.health = 10                    -- set the health
//   hit.target, hit.attacker          -- Combatants in the combat events (attacker may be nil)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstring>

#include "lua.h"
#include "lualib.h"

#include "core.h"

namespace ribosome {

namespace {

constexpr const char* kCombatant = "Combatant";
constexpr uintptr_t kAddRef = 0x60, kRelease = 0x64, kOwner = 0x0c, kOwnerDestroyed = 0x2c;
constexpr uintptr_t kDamageState = 0x34, kHealth = 0x38, kAvatar = 0x54, kAvatarCombatant = 0x5a8;
constexpr const char* kCreature = "Creature";
constexpr uintptr_t kCreatureVtblGA = 0x0146a080;    // SP::cCreatureAnimal, Galactic Adventures (link-time)
constexpr uintptr_t kCreatureVtblSpore = 0x0146a0e0;  // the same, Spore (2024 Steam and GOG)
constexpr uintptr_t kSpatial = 0xc0, kPosition = 0x4, kOrientation = 0x10;
uintptr_t g_creatureVtbl = 0;  // live; 0 where unknown (an older build)
// Vehicles (SP::cVehicle, cVehicle::cVehicle): the combatant at +0x508, the vtable 0x01474c08 in Spore and
// 0x01474b90 in Galactic Adventures (the constructors' first vtable store).
constexpr uintptr_t kVehicleCombatant = 0x508, kVehicleVtblSpore = 0x01474c08, kVehicleVtblGA = 0x01474b90;
uintptr_t g_vehicleVtbl = 0;
// Any game object (SP::cGameData) answers AsInterface(type id) at vtable +0x0c with the part of it that has that
// type, or 0: cSpatialObject's id 0x01186577 (cSpatialObject::AsInterface) gives its place in the world, whatever
// the class (cVehicle::AsInterface asks its cLocomotiveObject, which asks its cSpatialObject). Position +0x4,
// orientation +0x10, as for creatures.
constexpr uintptr_t kAsInterface = 0x0c;
constexpr uint32_t kSpatialObjectId = 0x01186577;

uintptr_t g_nounManager = 0;  // SP::NounManager, live address; 0 until found and verified
bool g_nounManagerTried = false;

uintptr_t Virtual(void* obj, uintptr_t slot)
{
    uintptr_t vt = 0, fn = 0;
    if (!obj || !ReadMem(reinterpret_cast<uintptr_t>(obj), &vt, sizeof vt) || !ReadMem(vt + slot, &fn, sizeof fn))
        return 0;
    return fn;
}

// thiscall with no arguments, through the __fastcall convention (ecx = this, edx unused)
template <class R> R CallThis(void* obj, uintptr_t slot, R fallback)
{
    uintptr_t fn = Virtual(obj, slot);
    return fn ? reinterpret_cast<R(__fastcall*)(void*, void*)>(fn)(obj, nullptr) : fallback;
}

// The spatial part of the object a combatant belongs to, or 0.
uintptr_t SpatialOf(void* combatant)
{
    void* owner = CallThis<void*>(combatant, kOwner, nullptr);
    uintptr_t fn = owner ? Virtual(owner, kAsInterface) : 0;
    if (!fn)
        return 0;
    return reinterpret_cast<uintptr_t(__fastcall*)(void*, void*, uint32_t)>(fn)(owner, nullptr, kSpatialObjectId);
}

// "creature", "vehicle" or "other": what a combatant belongs to.
const char* KindOf(void* combatant)
{
    uintptr_t owner = reinterpret_cast<uintptr_t>(CallThis<void*>(combatant, kOwner, nullptr)), vt = 0;
    if (!owner || !ReadMem(owner, &vt, sizeof vt))
        return "other";
    uintptr_t c = reinterpret_cast<uintptr_t>(combatant);
    if (g_creatureVtbl && vt == g_creatureVtbl && owner + kAvatarCombatant == c)
        return "creature";
    if (g_vehicleVtbl && vt == g_vehicleVtbl && owner + kVehicleCombatant == c)
        return "vehicle";
    return "other";
}

void PushVector(lua_State* L, uintptr_t at)
{
    float p[3] = {};
    if (ReadMem(at, p, sizeof p))
        lua_pushvector(L, p[0], p[1], p[2]);
    else
        lua_pushnil(L);
}

void PushQuaternion(lua_State* L, uintptr_t at)
{
    float q[4] = {};
    if (!ReadMem(at, q, sizeof q)) {
        lua_pushnil(L);
        return;
    }
    lua_createtable(L, 0, 4);
    const char* names[4] = {"x", "y", "z", "w"};
    for (int i = 0; i < 4; ++i) {
        lua_pushnumber(L, q[i]);
        lua_setfield(L, -2, names[i]);
    }
}

struct Handle {
    void* object;  // the combatant; one reference held
};

bool Destroyed(void* combatant)
{
    void* owner = CallThis<void*>(combatant, kOwner, nullptr);
    if (!owner)
        return false;
    uintptr_t fn = Virtual(owner, kOwnerDestroyed);
    return fn && reinterpret_cast<bool(__fastcall*)(void*, void*)>(fn)(owner, nullptr);
}

void ReleaseHandle(lua_State*, void* p)
{
    Handle* h = static_cast<Handle*>(p);
    if (h->object)
        CallThis<int>(h->object, kRelease, 0);
    h->object = nullptr;
}

void PushCreature(lua_State* L, void* combatant);

Handle* Check(lua_State* L, int idx) { return static_cast<Handle*>(luaL_checkudata(L, idx, kCombatant)); }

int Index(lua_State* L)
{
    Handle* h = Check(L, 1);
    const char* key = luaL_checkstring(L, 2);
    bool destroyed = Destroyed(h->object);
    if (strcmp(key, "destroyed") == 0) {
        lua_pushboolean(L, destroyed);
    } else if (strcmp(key, "isPlayer") == 0) {
        uintptr_t player = PlayerCombatant();
        lua_pushboolean(L, player && player == reinterpret_cast<uintptr_t>(h->object));
    } else if (destroyed) {
        lua_pushnil(L);
    } else if (strcmp(key, "health") == 0) {
        float v = 0;
        ReadMem(reinterpret_cast<uintptr_t>(h->object) + kHealth, &v, sizeof v);
        lua_pushnumber(L, v);
    } else if (strcmp(key, "creature") == 0) {
        PushCreature(L, h->object);
    } else if (strcmp(key, "kind") == 0) {
        lua_pushstring(L, KindOf(h->object));
    } else if (strcmp(key, "position") == 0 || strcmp(key, "orientation") == 0) {
        uintptr_t spatial = SpatialOf(h->object);
        if (!spatial)
            lua_pushnil(L);
        else if (key[0] == 'p')
            PushVector(L, spatial + kPosition);
        else
            PushQuaternion(L, spatial + kOrientation);
    } else if (strcmp(key, "state") == 0) {
        int v = 0;
        ReadMem(reinterpret_cast<uintptr_t>(h->object) + kDamageState, &v, sizeof v);
        lua_pushinteger(L, v);
    } else {
        luaL_error(L, "a Combatant has no field '%s' (it has health, state, kind, position, orientation, creature, isPlayer and destroyed)", key);
    }
    return 1;
}

int NewIndex(lua_State* L)
{
    Handle* h = Check(L, 1);
    const char* key = luaL_checkstring(L, 2);
    if (strcmp(key, "health") != 0)
        luaL_error(L, "a Combatant's '%s' can't be set", key);
    float v = (float)luaL_checknumber(L, 3);
    if (!Destroyed(h->object))
        *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(h->object) + kHealth) = v;
    return 0;
}

int Eq(lua_State* L)
{
    Handle* a = static_cast<Handle*>(lua_touserdata(L, 1));
    Handle* b = static_cast<Handle*>(lua_touserdata(L, 2));
    lua_pushboolean(L, a && b && a->object == b->object);
    return 1;
}

int ToString(lua_State* L)
{
    Handle* h = Check(L, 1);
    lua_pushfstring(L, "Combatant(%p)", h->object);
    return 1;
}

// The creature a combatant belongs to, or 0 (a building, a vehicle, or a game without the creature's vtable).
uintptr_t CreatureOf(void* combatant)
{
    if (!g_creatureVtbl || !combatant)
        return 0;
    uintptr_t owner = reinterpret_cast<uintptr_t>(CallThis<void*>(combatant, kOwner, nullptr)), vt = 0;
    if (!owner || owner + kAvatarCombatant != reinterpret_cast<uintptr_t>(combatant) || !ReadMem(owner, &vt, 4) ||
        vt != g_creatureVtbl)
        return 0;
    return owner;
}

void PushCreature(lua_State* L, void* combatant)
{
    if (!CreatureOf(combatant)) {
        lua_pushnil(L);
        return;
    }
    Handle* h = static_cast<Handle*>(lua_newuserdatadtor(L, sizeof(Handle), ReleaseHandle));
    h->object = combatant;
    CallThis<int>(combatant, kAddRef, 0);
    luaL_getmetatable(L, kCreature);
    lua_setmetatable(L, -2);
}

int CreatureIndex(lua_State* L)
{
    Handle* h = static_cast<Handle*>(luaL_checkudata(L, 1, kCreature));
    const char* key = luaL_checkstring(L, 2);
    bool destroyed = Destroyed(h->object);
    if (strcmp(key, "destroyed") == 0) {
        lua_pushboolean(L, destroyed);
    } else if (strcmp(key, "isPlayer") == 0) {
        uintptr_t player = PlayerCombatant();
        lua_pushboolean(L, player && player == reinterpret_cast<uintptr_t>(h->object));
    } else if (strcmp(key, "combatant") == 0) {
        PushCombatant(L, h->object);
    } else if (destroyed) {
        lua_pushnil(L);
    } else if (strcmp(key, "position") == 0) {
        float p[3] = {};
        ReadMem(reinterpret_cast<uintptr_t>(h->object) - kAvatarCombatant + kSpatial + kPosition, p, sizeof p);
        lua_pushvector(L, p[0], p[1], p[2]);
    } else if (strcmp(key, "orientation") == 0) {  // a unit quaternion, x y z w as Math::Quaternion stores them
        float q[4] = {};
        ReadMem(reinterpret_cast<uintptr_t>(h->object) - kAvatarCombatant + kSpatial + kOrientation, q, sizeof q);
        lua_createtable(L, 0, 4);
        const char* names[4] = {"x", "y", "z", "w"};
        for (int i = 0; i < 4; ++i) {
            lua_pushnumber(L, q[i]);
            lua_setfield(L, -2, names[i]);
        }
    } else {
        luaL_error(L, "a Creature has no field '%s' (it has position, orientation, combatant, isPlayer and destroyed)",
                   key);
    }
    return 1;
}

int CreatureNewIndex(lua_State* L)
{
    luaL_checkudata(L, 1, kCreature);
    luaL_error(L, "a Creature's '%s' can't be set", luaL_checkstring(L, 2));
    return 0;
}

int CreatureToString(lua_State* L)
{
    Handle* h = static_cast<Handle*>(luaL_checkudata(L, 1, kCreature));
    lua_pushfstring(L, "Creature(%p)", reinterpret_cast<char*>(h->object) - kAvatarCombatant);
    return 1;
}

int GamePlayer(lua_State* L)
{
    PushCombatant(L, reinterpret_cast<void*>(PlayerCombatant()));
    return 1;
}

}  // namespace

uintptr_t PlayerCreature()
{
    if (!g_nounManagerTried) {  // on first use, on a game thread: the code is in place by then
        g_nounManagerTried = true;
        if (uintptr_t nm = FindFunction("SP::NounManager"))
            if (VerifyFunction("SP::NounManager", nm))
                g_nounManager = Live(nm);
    }
    if (!g_nounManager)
        return 0;
    uintptr_t nm = reinterpret_cast<uintptr_t(__cdecl*)()>(g_nounManager)();
    uintptr_t avatar = 0;
    if (!nm || !ReadMem(nm + kAvatar, &avatar, sizeof avatar))
        return 0;
    return avatar;
}

uintptr_t PlayerCombatant()
{
    uintptr_t avatar = PlayerCreature();
    return avatar ? avatar + kAvatarCombatant : 0;
}

void PushCombatant(lua_State* L, void* combatant)
{
    if (!combatant) {
        lua_pushnil(L);
        return;
    }
    Handle* h = static_cast<Handle*>(lua_newuserdatadtor(L, sizeof(Handle), ReleaseHandle));
    h->object = combatant;
    CallThis<int>(combatant, kAddRef, 0);
    luaL_getmetatable(L, kCombatant);
    lua_setmetatable(L, -2);
}

void RegisterHandles(lua_State* L, const GameBuild& build)
{
    if (strcmp(build.id, "ga-2024") == 0) {
        g_creatureVtbl = Live(kCreatureVtblGA);
        g_vehicleVtbl = Live(kVehicleVtblGA);
    } else if (strcmp(build.id, "spore-2024") == 0) {
        g_creatureVtbl = Live(kCreatureVtblSpore);
        g_vehicleVtbl = Live(kVehicleVtblSpore);
    }
    luaL_newmetatable(L, kCreature);
    lua_pushcfunction(L, CreatureIndex, "__index");
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, CreatureNewIndex, "__newindex");
    lua_setfield(L, -2, "__newindex");
    lua_pushcfunction(L, Eq, "__eq");
    lua_setfield(L, -2, "__eq");
    lua_pushcfunction(L, CreatureToString, "__tostring");
    lua_setfield(L, -2, "__tostring");
    lua_pushstring(L, kCreature);
    lua_setfield(L, -2, "__type");
    lua_pushstring(L, "locked");
    lua_setfield(L, -2, "__metatable");
    lua_pop(L, 1);

    luaL_newmetatable(L, kCombatant);
    lua_pushcfunction(L, Index, "__index");
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, NewIndex, "__newindex");
    lua_setfield(L, -2, "__newindex");
    lua_pushcfunction(L, Eq, "__eq");
    lua_setfield(L, -2, "__eq");
    lua_pushcfunction(L, ToString, "__tostring");
    lua_setfield(L, -2, "__tostring");
    lua_pushstring(L, kCombatant);
    lua_setfield(L, -2, "__type");
    lua_pushstring(L, "locked");
    lua_setfield(L, -2, "__metatable");
    lua_pop(L, 1);

    lua_newtable(L);
    lua_pushcfunction(L, GamePlayer, "player");
    lua_setfield(L, -2, "player");
    lua_setglobal(L, "game");
}

}  // namespace ribosome

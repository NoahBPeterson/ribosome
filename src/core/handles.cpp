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
    } else if (strcmp(key, "state") == 0) {
        int v = 0;
        ReadMem(reinterpret_cast<uintptr_t>(h->object) + kDamageState, &v, sizeof v);
        lua_pushinteger(L, v);
    } else {
        luaL_error(L, "a Combatant has no field '%s'", key);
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

void RegisterHandles(lua_State* L)
{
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

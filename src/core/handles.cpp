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
#include "guard.h"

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
// cCombatant +0x80: TakeHit (0x00bfcdd0) returns before any damage while it's set (the debug database's
// SetInvulnerability, not in the shipped game, writes it)
constexpr uintptr_t kInvulnerable = 0x80;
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
    } else if (strcmp(key, "invulnerable") == 0) {
        uint8_t v = 0;
        ReadMem(reinterpret_cast<uintptr_t>(h->object) + kInvulnerable, &v, sizeof v);
        lua_pushboolean(L, v != 0);
    } else {
        luaL_error(L, "a Combatant has no field '%s' (it has health, state, invulnerable, kind, position, orientation, creature, isPlayer and destroyed)", key);
    }
    return 1;
}

int NewIndex(lua_State* L)
{
    Handle* h = Check(L, 1);
    const char* key = luaL_checkstring(L, 2);
    if (strcmp(key, "invulnerable") == 0) {
        luaL_checktype(L, 3, LUA_TBOOLEAN);
        if (!Destroyed(h->object))
            *reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(h->object) + kInvulnerable) = lua_toboolean(L, 3) ? 1 : 0;
        return 0;
    }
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

// Creature actions (SP::cSPCreatureBase, thiscall on the creature; read in the shipped code):
//   PlayAnimation(id, bool stopCurrent, int slot) -> handle, 0 when missing or already playing; game code passes (id, 1, -1)
//   InterruptAnimation(id, int slot, char pause): plays it at once, cutting the current one; game code passes (id, -1, 0)
//   GetCurrentAnimationGUID() -> id; IsIdling() -> bool
//   MoveToPointAtSpeed(int speed, const Vec3* pos, float stop, float near): speed 0 still, 1 sneaking, 2 walking,
//     3 running; the creature stops `stop` from the point (game code passes about half its own size and that + 0.2)
//   SP::cLocomotiveObject::AddImpulse (0x00c446d0, on the creature's +0xc0): (const Vec3*, bool): queues an impulse
//     the creature's movement takes (tried 2026-12-18 in the creature stage: 200 along the up direction, flag 0, moved
//     the player's creature 22 units in 0.4 s, mostly along the ground; with flag 1, 2 units). cGonzagoPhysics::
//     ApplyImpulse (0x00b452f0) moves a creature by nothing: its movement sets where it is.
uintptr_t Game(const char* name, uint32_t size = 0)
{
    uintptr_t a = size ? FindFunctionOfSize(name, size) : FindFunction(name);
    return a && VerifyFunction(name, a, true) ? Live(a) : 0;
}

uintptr_t LiveCreature(lua_State* L, const char* fn)
{
    Handle* h = static_cast<Handle*>(luaL_checkudata(L, 1, kCreature));
    if (!OnGameThread())
        luaL_error(L, "%s: not in a mod's first lines (the game is still starting): call it from a task or a handler", fn);
    if (Destroyed(h->object))
        return 0;
    return reinterpret_cast<uintptr_t>(h->object) - kAvatarCombatant;
}

int CreaturePlay(lua_State* L, bool interrupt)
{
    uintptr_t c = LiveCreature(L, interrupt ? "interruptAnimation" : "playAnimation");
    uint32_t id = uint32_t(int64_t(luaL_checknumber(L, 2)));
    static uintptr_t play = Game("SP::cSPCreatureBase::PlayAnimation"),
                     cut = Game("SP::cSPCreatureBase::InterruptAnimation");
    bool ok = false;
    if (c && !interrupt && play)
        ok = reinterpret_cast<int(__fastcall*)(uintptr_t, void*, uint32_t, bool, int)>(play)(c, nullptr, id, true, -1) != 0;
    else if (c && interrupt && cut)
        ok = reinterpret_cast<uint32_t(__fastcall*)(uintptr_t, void*, uint32_t, int, char)>(cut)(c, nullptr, id, -1, 0) != 0;
    lua_pushboolean(L, ok);
    return 1;
}
int CreaturePlayAnimation(lua_State* L) { return CreaturePlay(L, false); }
int CreatureInterruptAnimation(lua_State* L) { return CreaturePlay(L, true); }

int CreatureMoveTo(lua_State* L)
{
    uintptr_t c = LiveCreature(L, "moveTo");
    const float* p = luaL_checkvector(L, 2);
    static const char* const speeds[] = {"still", "sneak", "walk", "run", nullptr};
    int speed = luaL_checkoption(L, 3, "walk", speeds);
    double stop = luaL_optnumber(L, 4, 1.0);
    if (!(stop >= 0))
        luaL_error(L, "moveTo: the distance to stop at is 0 or more");
    static uintptr_t move = Game("SP::cSPCreatureBase::MoveToPointAtSpeed");
    float v[3] = {p[0], p[1], p[2]};
    bool ok = c && move;
    if (ok)
        reinterpret_cast<void(__fastcall*)(uintptr_t, void*, int, const float*, float, float)>(move)(
            c, nullptr, speed, v, float(stop), float(stop) + 0.2f);
    lua_pushboolean(L, ok);
    return 1;
}

int CreaturePush(lua_State* L)
{
    uintptr_t c = LiveCreature(L, "push");
    const float* p = luaL_checkvector(L, 2);
    static uintptr_t add = Game("SP::cLocomotiveObject::AddImpulse");
    float v[3] = {p[0], p[1], p[2]};
    bool ok = c && add;
    if (ok)
        reinterpret_cast<void(__fastcall*)(uintptr_t, void*, const float*, bool)>(add)(c + kSpatial, nullptr, v, false);
    lua_pushboolean(L, ok);
    return 1;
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
    } else if (strcmp(key, "playAnimation") == 0) {
        lua_pushcfunction(L, CreaturePlayAnimation, "playAnimation");
    } else if (strcmp(key, "interruptAnimation") == 0) {
        lua_pushcfunction(L, CreatureInterruptAnimation, "interruptAnimation");
    } else if (strcmp(key, "moveTo") == 0) {
        lua_pushcfunction(L, CreatureMoveTo, "moveTo");
    } else if (strcmp(key, "push") == 0) {
        lua_pushcfunction(L, CreaturePush, "push");
    } else if (destroyed) {
        lua_pushnil(L);
    } else if (strcmp(key, "animation") == 0 || strcmp(key, "idle") == 0) {
        if (!OnGameThread())
            luaL_error(L, "a Creature's %s: not in a mod's first lines: call it from a task or a handler", key);
        uintptr_t c = reinterpret_cast<uintptr_t>(h->object) - kAvatarCombatant;
        static uintptr_t current = Game("SP::cSPCreatureBase::GetCurrentAnimationGUID"),
                         idling = Game("SP::cSPCreatureBase::IsIdling");
        if (key[0] == 'a') {
            uint32_t id = current ? reinterpret_cast<uint32_t(__fastcall*)(uintptr_t, void*)>(current)(c, nullptr) : 0;
            if (id)
                lua_pushnumber(L, id);
            else
                lua_pushnil(L);
        } else {
            lua_pushboolean(L, idling && reinterpret_cast<bool(__fastcall*)(uintptr_t, void*)>(idling)(c, nullptr));
        }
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
        luaL_error(L, "a Creature has no field '%s' (it has position, orientation, combatant, animation, idle, isPlayer, "
                   "destroyed, playAnimation, interruptAnimation, moveTo and push)", key);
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

// SP::NounManager(): the cGameNounManager, or 0 (outside a game, or the function not found).
uintptr_t NounManagerNow()
{
    if (!g_nounManagerTried) {  // on first use, on a game thread: the code is in place by then
        g_nounManagerTried = true;
        if (uintptr_t nm = FindFunction("SP::NounManager"))
            if (VerifyFunction("SP::NounManager", nm))
                g_nounManager = Live(nm);
    }
    return g_nounManager ? reinterpret_cast<uintptr_t(__cdecl*)()>(g_nounManager)() : 0;
}

uintptr_t PlayerCreature()
{
    uintptr_t nm = NounManagerNow();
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

namespace {

// ---- GameObject: any SP::cGameData, from game.objects() ----
// cGameData (the decompilation's header; slots and offsets checked against cVehicle's and cCreatureAnimal's
// vtables): vtable +0x00 AddRef, +0x04 Release, +0x0c AsInterface; +0x21 destroyed (the shipped getter at vtable
// +0x2c is `mov al, [ecx + 0x21]`; the header's +0x14 isn't it, seen 2026-12-03); +0x0c the node of the
// noun manager's list of every object (cGameNounManager::GetAllNouns: an eastl::intrusive_list at +0x78, whose
// nodes sit 0x0c into each object, as GetGameDataVector walks it).
constexpr const char* kGameObject = "GameObject";
constexpr uintptr_t kObjAddRef = 0x00, kObjRelease = 0x04, kObjDestroyed = 0x21, kAllNouns = 0x78, kNounNode = 0x0c;
constexpr uint32_t kCombatantId = 0x013f94d4;  // cCombatant::AsInterface
constexpr int kMaxObjects = 20000;            // a broken list ends the walk instead of hanging the game

struct ObjectHandle {
    void* object;  // the cGameData; one reference held
};

void* AsInterface(void* object, uint32_t id)
{
    uintptr_t fn = Virtual(object, kAsInterface);
    return fn ? reinterpret_cast<void*(__fastcall*)(void*, void*, uint32_t)>(fn)(object, nullptr, id) : nullptr;
}

const char* ObjectKind(void* object)
{
    uintptr_t vt = 0;
    if (!ReadMem(reinterpret_cast<uintptr_t>(object), &vt, sizeof vt))
        return "other";
    if (g_creatureVtbl && vt == g_creatureVtbl)
        return "creature";
    if (g_vehicleVtbl && vt == g_vehicleVtbl)
        return "vehicle";
    return "other";
}

bool ObjectDestroyed(void* object)
{
    unsigned char d = 1;
    ReadMem(reinterpret_cast<uintptr_t>(object) + kObjDestroyed, &d, sizeof d);
    return d != 0;
}

void ReleaseObject(lua_State*, void* p)
{
    ObjectHandle* h = static_cast<ObjectHandle*>(p);
    if (h->object)
        CallThis<int>(h->object, kObjRelease, 0);
    h->object = nullptr;
}

void PushObject(lua_State* L, void* object)
{
    ObjectHandle* h = static_cast<ObjectHandle*>(lua_newuserdatadtor(L, sizeof(ObjectHandle), ReleaseObject));
    h->object = object;
    CallThis<int>(object, kObjAddRef, 0);
    luaL_getmetatable(L, kGameObject);
    lua_setmetatable(L, -2);
}

int ObjectIndex(lua_State* L)
{
    ObjectHandle* h = static_cast<ObjectHandle*>(luaL_checkudata(L, 1, kGameObject));
    const char* key = luaL_checkstring(L, 2);
    bool destroyed = ObjectDestroyed(h->object);
    if (strcmp(key, "destroyed") == 0) {
        lua_pushboolean(L, destroyed);
    } else if (strcmp(key, "kind") == 0) {
        lua_pushstring(L, ObjectKind(h->object));
    } else if (strcmp(key, "isPlayer") == 0) {
        uintptr_t player = PlayerCreature();
        lua_pushboolean(L, player && player == reinterpret_cast<uintptr_t>(h->object));
    } else if (destroyed) {
        lua_pushnil(L);
    } else if (strcmp(key, "position") == 0 || strcmp(key, "orientation") == 0) {
        uintptr_t spatial = reinterpret_cast<uintptr_t>(AsInterface(h->object, kSpatialObjectId));
        if (!spatial)
            lua_pushnil(L);
        else if (key[0] == 'p')
            PushVector(L, spatial + kPosition);
        else
            PushQuaternion(L, spatial + kOrientation);
    } else if (strcmp(key, "combatant") == 0) {
        PushCombatant(L, AsInterface(h->object, kCombatantId));
    } else {
        luaL_error(L, "a GameObject has no field '%s' (it has kind, position, orientation, combatant, isPlayer and "
                      "destroyed)", key);
    }
    return 1;
}

int ObjectNewIndex(lua_State* L)
{
    luaL_checkudata(L, 1, kGameObject);
    luaL_error(L, "a GameObject's '%s' can't be set", luaL_checkstring(L, 2));
    return 0;
}

int ObjectEq(lua_State* L)
{
    auto* a = static_cast<ObjectHandle*>(lua_touserdata(L, 1));
    auto* b = static_cast<ObjectHandle*>(lua_touserdata(L, 2));
    lua_pushboolean(L, a && b && a->object == b->object);
    return 1;
}

int ObjectToString(lua_State* L)
{
    ObjectHandle* h = static_cast<ObjectHandle*>(luaL_checkudata(L, 1, kGameObject));
    lua_pushfstring(L, "GameObject(%s, %p)", ObjectKind(h->object), h->object);
    return 1;
}

// game.objects([kind]): every object in the game now (with a place in the world), or only those of one kind.
int GameObjects(lua_State* L)
{
    const char* only = luaL_optstring(L, 1, nullptr);
    if (only && strcmp(only, "creature") != 0 && strcmp(only, "vehicle") != 0 && strcmp(only, "other") != 0)
        luaL_error(L, "game.objects(\"%s\"): the kinds are \"creature\", \"vehicle\" and \"other\"", only);
    lua_newtable(L);
    uintptr_t nm = NounManagerNow();
    if (!nm)
        return 1;
    uintptr_t anchor = nm + kAllNouns, node = 0;
    if (!ReadMem(anchor, &node, sizeof node))
        return 1;
    int n = 0, walked = 0;
    while (node && node != anchor && walked++ < kMaxObjects) {
        void* object = reinterpret_cast<void*>(node - kNounNode);
        if (!ObjectDestroyed(object) && (!only || strcmp(ObjectKind(object), only) == 0) &&
            AsInterface(object, kSpatialObjectId)) {
            PushObject(L, object);
            lua_rawseti(L, -2, ++n);
        }
        if (!ReadMem(node, &node, sizeof node))
            break;
    }
    return 1;
}

}  // namespace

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

    luaL_newmetatable(L, kGameObject);
    lua_pushcfunction(L, ObjectIndex, "__index");
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, ObjectNewIndex, "__newindex");
    lua_setfield(L, -2, "__newindex");
    lua_pushcfunction(L, ObjectEq, "__eq");
    lua_setfield(L, -2, "__eq");
    lua_pushcfunction(L, ObjectToString, "__tostring");
    lua_setfield(L, -2, "__tostring");
    lua_pushstring(L, kGameObject);
    lua_setfield(L, -2, "__type");
    lua_pushstring(L, "locked");
    lua_setfield(L, -2, "__metatable");
    lua_pop(L, 1);

    lua_newtable(L);
    lua_pushcfunction(L, GamePlayer, "player");
    lua_setfield(L, -2, "player");
    lua_pushcfunction(L, GameObjects, "objects");
    lua_setfield(L, -2, "objects");
    lua_setglobal(L, "game");
}

}  // namespace ribosome

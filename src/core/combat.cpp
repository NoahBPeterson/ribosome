// Combat events for scripts: combat.beforeHit and combat.afterHit, from SP::cCombatant::TakeHit.
//
// TakeHit (Spore 0x00bfcdd0, Galactic Adventures 0x00bfcf10) is the virtual every combatant without its own
// override uses, creatures among them; vehicles, buildings, UFOs and a few others override it and don't raise
// these events yet. The signature is the developers' (debug database), checked against the shipped code: a
// thiscall that pops 0x14 bytes, the amount at the first argument (the code multiplies it), the attacker at
// the fifth (compared with the combatant's current target at +0x28).
//
//   ribosome.on("combat.beforeHit", function(hit)
//       -- hit.amount (number, may be changed), hit.type ("melee", ...), hit.typeId, hit.hasAttacker,
//       -- hit.health (the target's health: before the hit here, after it in afterHit), hit.state (0 undamaged,
//       -- 1 major damage, 2 incapacitated), hit.targetIsPlayer, hit.attackerIsPlayer,
//       -- hit.cancel (set it to true and the hit doesn't happen)
//   end)
//   ribosome.on("combat.afterHit", function(hit) ... end)   -- the same fields, after the hit; changes are ignored
//
// Fields, from the shipped code (the decompilation's cCombatant header has them at other offsets):
//   cCombatant +0x34 damage state (GetDamageState returns it; TakeHit sets 2), +0x38 health (TakeHit
//   subtracts the amount). SP::NounManager() returns the game-noun manager; its +0x54 is the player's creature
//   (GetAvatar's whole body). Game code reaches a combat interface of the player's creature at +0x5a8; that
//   this is its cCombatant is still a guess, so the first hits log the measured offsets.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "lua.h"
#include "lualib.h"

#include "core.h"

namespace ribosome {

namespace {

// SP::cCombatant::eDamageType; the shipped game also uses 13 to 16, which the debug database doesn't name.
const char* const kDamageTypes[] = {"explosive", "heat", "melee", "culture", "bribery", "starvation", "crushing",
                                    "damageOverTime", "collision", "drowning", "healing", "blackCloud", "advertising"};

using TakeHitFn = void(__fastcall*)(void* self, void* edx, float amount, unsigned arg2, int type, const void* dir,
                                    void* attacker);
TakeHitFn g_takeHit = nullptr;
uintptr_t g_nounManager = 0;  // SP::NounManager, live address
constexpr uintptr_t kAvatar = 0x54, kAvatarCombatant = 0x5a8, kDamageState = 0x34, kHealth = 0x38;
unsigned g_probes = 0;

uintptr_t Avatar()
{
    if (!g_nounManager)
        return 0;
    uintptr_t nm = reinterpret_cast<uintptr_t(__cdecl*)()>(g_nounManager)();
    uintptr_t avatar = 0;
    return nm && ReadMem(nm + kAvatar, &avatar, sizeof avatar) ? avatar : 0;
}

template <class T> T Field(const void* obj, uintptr_t off, T fallback)
{
    T v = fallback;
    if (obj)
        ReadMem(reinterpret_cast<uintptr_t>(obj) + off, &v, sizeof v);
    return v;
}

void FillHit(lua_State* L, void* self, float amount, int type, void* attacker)
{
    uintptr_t avatar = Avatar();
    bool targetIsPlayer = avatar && reinterpret_cast<uintptr_t>(self) == avatar + kAvatarCombatant;
    bool attackerIsPlayer = avatar && reinterpret_cast<uintptr_t>(attacker) == avatar + kAvatarCombatant;
    lua_pushnumber(L, Field<float>(self, kHealth, 0));
    lua_setfield(L, -2, "health");
    lua_pushinteger(L, Field<int>(self, kDamageState, -1));
    lua_setfield(L, -2, "state");
    lua_pushboolean(L, targetIsPlayer);
    lua_setfield(L, -2, "targetIsPlayer");
    lua_pushboolean(L, attackerIsPlayer);
    lua_setfield(L, -2, "attackerIsPlayer");
    lua_pushnumber(L, amount);
    lua_setfield(L, -2, "amount");
    if (type >= 0 && type < (int)(sizeof kDamageTypes / sizeof *kDamageTypes))
        lua_pushstring(L, kDamageTypes[type]);
    else
        lua_pushfstring(L, "type%d", type);
    lua_setfield(L, -2, "type");
    lua_pushinteger(L, type);
    lua_setfield(L, -2, "typeId");
    lua_pushboolean(L, attacker != nullptr);
    lua_setfield(L, -2, "hasAttacker");
    lua_pushboolean(L, false);
    lua_setfield(L, -2, "cancel");
}

void __fastcall TakeHit(void* self, void* edx, float amount, unsigned arg2, int type, const void* dir, void* attacker)
{
    bool cancel = false;
    if (g_probes < 12) {  // checking the guesses above against the running game
        ++g_probes;
        uintptr_t avatar = Avatar();
        Log("combat probe: target %p, attacker %p, player creature %08x (target - player %+ld, attacker - player %+ld); "
            "health %.2f, state %d",
            self, attacker, (unsigned)avatar, avatar ? (long)(reinterpret_cast<uintptr_t>(self) - avatar) : 0L,
            avatar && attacker ? (long)(reinterpret_cast<uintptr_t>(attacker) - avatar) : 0L, Field<float>(self, kHealth, -1),
            Field<int>(self, kDamageState, -1));
    }
    if (HasHandlers("combat.beforeHit"))
        EmitEvent(
            "combat.beforeHit", [&](lua_State* L) { FillHit(L, self, amount, type, attacker); },
            [&](lua_State* L) {
                lua_getfield(L, -1, "amount");
                if (lua_isnumber(L, -1))
                    amount = (float)lua_tonumber(L, -1);
                lua_getfield(L, -2, "cancel");
                cancel = lua_toboolean(L, -1) != 0;
                lua_pop(L, 2);
            });
    if (cancel)
        return;
    g_takeHit(self, edx, amount, arg2, type, dir, attacker);
    if (HasHandlers("combat.afterHit"))
        EmitEvent("combat.afterHit", [&](lua_State* L) { FillHit(L, self, amount, type, attacker); }, nullptr);
}

DWORD WINAPI Install(void*)
{
    // Hook once the game has started (its code is in place and the renderer exists), and only if a script wants it.
    for (int i = 0; i < 600 && !Renderer(); ++i)
        Sleep(1000);
    if (!HasHandlers("combat.beforeHit") && !HasHandlers("combat.afterHit")) {
        Log("combat: no script handles combat events; TakeHit left alone");
        return 0;
    }
    if (uintptr_t nm = FindFunction("SP::NounManager"))
        if (VerifyFunction("SP::NounManager", nm))
            g_nounManager = Live(nm);
    HookFunction("ribosome (combat events)", "SP::cCombatant::TakeHit", nullptr, reinterpret_cast<void*>(&TakeHit),
                 reinterpret_cast<void**>(&g_takeHit));
    return 0;
}

}  // namespace

void StartCombatEvents(const GameBuild&)
{
    HANDLE t = CreateThread(nullptr, 0, Install, nullptr, 0, nullptr);
    if (t)
        CloseHandle(t);
}

}  // namespace ribosome

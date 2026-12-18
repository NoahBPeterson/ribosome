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
//       -- hit.target, hit.attacker (Combatant handles, see handles.cpp; attacker may be nil),
//       -- hit.cancel (set it to true and the hit doesn't happen)
//   end)
//   ribosome.on("combat.afterHit", function(hit) ... end)   -- the same fields, after the hit; changes are ignored
//   ribosome.on("combat.death", function(hit) ... end)      -- after the hit that left the target incapacitated
//
// Fields, from the shipped code (the decompilation's cCombatant header has them at other offsets):
//   cCombatant +0x34 damage state (GetDamageState returns it; TakeHit sets 2), +0x38 health (TakeHit
//   subtracts the amount). SP::NounManager() returns the game-noun manager; its +0x54 is the player's creature
//   (GetAvatar's whole body). The player's creature's cCombatant is at +0x5a8 (game code reaches
//   it there; measured in a fight on 2026-11-26: every hit on or by the player was at +1448).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "lua.h"
#include "lualib.h"
#include "guard.h"

#include "core.h"

namespace ribosome {

namespace {

// SP::cCombatant::eDamageType; the shipped game also uses 13 to 16, which the debug database doesn't name.
const char* const kDamageTypes[] = {"explosive", "heat", "melee", "culture", "bribery", "starvation", "crushing",
                                    "damageOverTime", "collision", "drowning", "healing", "blackCloud", "advertising"};

using TakeHitFn = void(__fastcall*)(void* self, void* edx, float amount, unsigned arg2, int type, const void* dir,
                                    void* attacker);
TakeHitFn g_takeHit = nullptr;
constexpr uintptr_t kDamageState = 0x34, kHealth = 0x38;

template <class T> T Field(const void* obj, uintptr_t off, T fallback)
{
    T v = fallback;
    if (obj)
        ReadMem(reinterpret_cast<uintptr_t>(obj) + off, &v, sizeof v);
    return v;
}

void FillHit(lua_State* L, void* self, float amount, int type, void* attacker)
{
    uintptr_t player = PlayerCombatant();
    bool targetIsPlayer = player && reinterpret_cast<uintptr_t>(self) == player;
    bool attackerIsPlayer = player && reinterpret_cast<uintptr_t>(attacker) == player;
    PushCombatant(L, self);
    lua_setfield(L, -2, "target");
    PushCombatant(L, attacker);
    lua_setfield(L, -2, "attacker");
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
    static bool logged = false;
    if (!logged) {
        logged = true;
        Log("combat: first hit, on thread %lu", GetCurrentThreadId());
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
    int stateBefore = Field<int>(self, kDamageState, 0);
    g_takeHit(self, edx, amount, arg2, type, dir, attacker);
    if (HasHandlers("combat.afterHit"))
        EmitEvent("combat.afterHit", [&](lua_State* L) { FillHit(L, self, amount, type, attacker); }, nullptr);
    // The hit that leaves it incapacitated: TakeHit then also sends message 0x01622184 (damage state changed)
    if (stateBefore != 2 && Field<int>(self, kDamageState, 0) == 2 && HasHandlers("combat.death"))
        EmitEvent("combat.death", [&](lua_State* L) { FillHit(L, self, amount, type, attacker); }, nullptr);
}

DWORD WINAPI Install(void*)
{
    // Hook once the game has started (its code is in place and the renderer exists), and only once a script wants
    // it: a handler added later (from a task, say) installs the hook then.
    for (int i = 0; i < 600 && !Renderer(); ++i)
        Sleep(1000);
    if (!HasHandlers("combat.beforeHit") && !HasHandlers("combat.afterHit") && !HasHandlers("combat.death")) {
        Log("combat: no script handles combat events yet; TakeHit left alone until one does");
        while (!HasHandlers("combat.beforeHit") && !HasHandlers("combat.afterHit") && !HasHandlers("combat.death"))
            Sleep(250);
    }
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

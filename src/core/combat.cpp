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
//       -- hit.cancel (set it to true and the hit doesn't happen)
//   end)
//   ribosome.on("combat.afterHit", function(hit) ... end)   -- the same fields, after the hit; changes are ignored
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

void FillHit(lua_State* L, float amount, int type, void* attacker)
{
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
    if (HasHandlers("combat.beforeHit"))
        EmitEvent(
            "combat.beforeHit", [&](lua_State* L) { FillHit(L, amount, type, attacker); },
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
        EmitEvent("combat.afterHit", [&](lua_State* L) { FillHit(L, amount, type, attacker); }, nullptr);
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

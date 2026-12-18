// A crash in game code that a script reached through one of Ribosome's native functions becomes that call's Lua
// error, instead of ending the frame silently (the game's own handlers swallow it, so the task just never comes
// back). guard.cpp. Include this after lua.h in every file that gives scripts native functions:
// lua_pushcfunction then wraps the function in the guard.
#pragma once

#include "lua.h"

namespace ribosome {

// Calls f(L) with the guard: a crash inside it (access violation, illegal instruction, division by zero) is raised
// as a Lua error on L, "<name> crashed: ...", and logged.
int GuardedCall(lua_State* L, lua_CFunction f, const char* name);
// Pushes f wrapped in the guard (as lua_pushcfunction pushes it).
void PushGuarded(lua_State* L, lua_CFunction f, const char* debugname);
// Around each entry into scripts from outside (a task's resume, an event's handlers): native calls a Lua error
// left without returning are forgotten when it ends.
class GuardScope {
public:
    GuardScope();
    ~GuardScope();
    GuardScope(const GuardScope&) = delete;
    GuardScope& operator=(const GuardScope&) = delete;
private:
    int depth_;
};
// Installs the crash handler (once, before scripts run).
void InstallGuard();
// The innermost guarded native call running on this thread (its name), or nullptr: for crash reports.
const char* GuardedCallOnThread(unsigned long thread);

}  // namespace ribosome

#undef lua_pushcfunction
#define lua_pushcfunction(L, fn, debugname) ::ribosome::PushGuarded(L, fn, debugname)

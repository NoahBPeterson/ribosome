// ui.message: a line of text for the player, shown in the game's own event log (the notices at the edge of the
// screen in every stage).
//
// The game shows text of its own making the same way (SP::cSPMissionGenericPressure, the space-stage missions):
//   uint32_t id = SP::EventLog()->PostFeedbackEvent(0xcc0a183b, 0x131a9f54, 0, 0, 1, 0);
//   SP::EventLog()->ModifyEventText(id, text);
//   SP::EventLog()->EventDoNotAddToHistory(id, 1);
// From the shipped code (Spore addresses; Galactic Adventures' come from data/functions.tsv by name):
//   SP::EventLog 0x00b3d3e0: `mov eax, [0x0167eb24]; ret`, the cSPUIEventLog or 0 (no event log yet)
//   PostFeedbackEvent 0x00dd8640: thiscall, ret 0x18 (six arguments), returns the event's id
//   ModifyEventText 0x00dd6df0: thiscall (id, const wchar_t*), ret 8; returns false (al) when there is no such
//     event or its window has no text field
//   SetEventDuration 0x00dd6ac0: thiscall (id, float seconds), ret 8 (stores the float at the event's +0x34)
//   EventDoNotAddToHistory 0x00dd67d0: thiscall (id, int), ret 8
//
// The notices' layer comes in front of the stage's own windows (UiToFront, uitree.cpp): in the creature stage it is
// behind the minimap.
//
//   ui.message("Hello from my mod")       -- true when it was shown
//   ui.message("Five seconds", 5)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>

#include "lua.h"
#include "lualib.h"
#include "guard.h"

#include "core.h"

namespace ribosome {

namespace {

// The event the space-stage missions show their own text with; group 0x131a9f54.
constexpr uint32_t kMessageEvent = 0xcc0a183b, kMessageGroup = 0x131a9f54;
constexpr size_t kMaxText = 500;
// The notice's text window (its ID in the event's layout): the top-level window holding it is the notices' layer.
constexpr uint32_t kNoticeText = 0x047d4388;

using EventLogFn = void*(__cdecl*)();
using PostFn = uint32_t(__fastcall*)(void* log, void* edx, uint32_t a, uint32_t b, int c, int d, int e, int f);
using ModifyTextFn = bool(__fastcall*)(void* log, void* edx, uint32_t id, const wchar_t* text);
using DurationFn = void(__fastcall*)(void* log, void* edx, uint32_t id, float seconds);
using NoHistoryFn = void(__fastcall*)(void* log, void* edx, uint32_t id, int mode);

struct Functions {
    bool tried = false, ok = false;
    EventLogFn eventLog = nullptr;
    PostFn post = nullptr;
    ModifyTextFn modifyText = nullptr;
    DurationFn duration = nullptr;
    NoHistoryFn noHistory = nullptr;
} g;

uintptr_t Checked(const char* name)
{
    uintptr_t a = FindFunction(name);
    return a && VerifyFunction(name, a) ? Live(a) : 0;
}

bool Ready()
{
    if (!g.tried) {  // on first use, on the game's thread: the code is in place by then
        g.tried = true;
        g.eventLog = reinterpret_cast<EventLogFn>(Checked("SP::EventLog"));
        g.post = reinterpret_cast<PostFn>(Checked("SP::cSPUIEventLog::PostFeedbackEvent"));
        g.modifyText = reinterpret_cast<ModifyTextFn>(Checked("SP::cSPUIEventLog::ModifyEventText"));
        g.duration = reinterpret_cast<DurationFn>(Checked("SP::cSPUIEventLog::SetEventDuration"));
        g.noHistory = reinterpret_cast<NoHistoryFn>(Checked("SP::cSPUIEventLog::EventDoNotAddToHistory"));
        g.ok = g.eventLog && g.post && g.modifyText && g.duration && g.noHistory;
        if (!g.ok)
            Log("ui.message: the game's event log functions weren't all found in this build; messages are off");
    }
    return g.ok;
}

int UiMessage(lua_State* L)
{
    size_t n = 0;
    const char* text = luaL_checklstring(L, 1, &n);
    double seconds = luaL_optnumber(L, 2, 0);
    if (n > kMaxText)
        luaL_error(L, "ui.message: the text is %d bytes; at most %d", int(n), int(kMaxText));
    if (seconds < 0 || seconds > 60)
        luaL_error(L, "ui.message: seconds must be between 0 and 60 (0 or none: the game's own duration)");
    lua_pushboolean(L, ShowNotice(std::string(text, n), seconds));
    return 1;
}

}  // namespace

// On the game's thread: `text` (UTF-8) among the game's notices for `seconds` (0: the game's own duration). False
// when the game has no event log yet.
bool ShowNotice(const std::string& text, double seconds)
{
    void* log = Ready() ? g.eventLog() : nullptr;
    if (!log)
        return false;
    int n = int(text.size());
    std::wstring wide(n + 1, L'\0');
    int len = n ? MultiByteToWideChar(CP_UTF8, 0, text.data(), n, &wide[0], n) : 0;
    wide.resize(len);
    uint32_t id = g.post(log, nullptr, kMessageEvent, kMessageGroup, 0, 0, 1, 0);
    if (!id || !g.modifyText(log, nullptr, id, wide.c_str()))
        return false;
    g.noHistory(log, nullptr, id, 1);
    if (seconds > 0)
        g.duration(log, nullptr, id, float(seconds));
    // The notices' layer can be behind a stage's own interface (the creature stage's minimap covers them), so it
    // goes in front.
    UiToFront(kNoticeText);
    return true;
}

void RegisterUi(lua_State* L)
{
    lua_newtable(L);
    lua_pushcfunction(L, UiMessage, "message");
    lua_setfield(L, -2, "message");
    lua_setglobal(L, "ui");
}

}  // namespace ribosome

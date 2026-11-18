// The game's options screen: a "Render scale" row in the Graphics tab, beside the game's own quality rows.
// See docs/options-menu.md.
//
// When the game builds the Graphics tab, Ribosome loads a second copy of the tab's layout with the game's own
// loader, moves that copy's last quality row into the real tab below the others (making room by growing the
// panel and moving the panels under it down), relabels it and gives its buttons Ribosome's own radio group.
// The tab's message handler looks clicked radio buttons up by group ID among its options, so it ignores this
// row; Ribosome's wrapper of the handler takes those clicks and stores the choice in ribosome.ini
// ([graphics] supersample). The three columns (Low, Medium, High) mean 1x (off), 2x and 3x. It takes effect at
// the next start.
//
// Facts from the decompilation (base Spore addresses; Galactic Adventures' are in kGA: its code and data both
// moved, by different amounts, found in GA's executable by matching code and vtable contents):
//   SP::cGraphicsTab vtable 0x013fa3ec: 0 Init(const Key&, IWinProc*, uint32 tabWindowId), 1 Shutdown(),
//     2 DoMessageTab(IWindow*, const Message&)
//   cSettingsTab: cSPUILayout mLayout +0x8, uint32 mTabID +0x20
//   cSPUILayout (0x18 bytes: vtable, refcount, 12-byte key, object collection): Init(const Key&, bool, uint32)
//     0x008120d0, SetVisibility(bool) 0x00810590, FindWindowByID(uint32, bool) 0x008105b0, Shutdown(bool) 0x00811ad0
//   EA::UTFWin::IWindow vtable: AsInterface 3, GetParent 4, GetId 7, GetCommandId 8, GetFlags 10, GetArea 13,
//     GetText 15, SetId 20, SetArea 24, SetText 32, Invalidate 36, ChildBegin 51 / ChildEnd 52 (node list; the
//     window is at node + the offset stored at 0x01440aec), ChildAdd 54, ChildRemove 55, GetChild 60,
//     DebugGetClassName 70
//   EA::UTFWinControls::IWinButton (interface 0x8ed27e7a): GetButtonType 6 (3 = radio), SetButtonStateFlag 10
//     (4 = selected), GetButtonGroupID 16, SetButtonGroupID 17
//   Message: source window +0x0, type +0x8 (0x18 = button state changed), new state +0x14
//   The quality rows: group windows with the option ID as their ID, 22 units tall; the last is 0x4c0dd839.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>

#include "core.h"

namespace ribosome {

namespace {

struct Addresses {
    uintptr_t graphicsTabVtbl, graphicsTabInit, graphicsTabShutdown, graphicsTabDoMessage;
    uintptr_t layoutInit, layoutSetVisibility, layoutFind, layoutShutdown, windowNodeOffset;
};
const Addresses kSpore = {0x013fa3ec, 0x00604260, 0x005ff630, 0x006045c0,
                          0x008120d0, 0x00810590, 0x008105b0, 0x00811ad0, 0x01440aec};
const Addresses kGA = {0x013fa40c, 0x00604300, 0x005ff410, 0x00604660,
                       0x008121c0, 0x00810630, 0x00810650, 0x00811bc0, 0x01440cb4};
Addresses g_at;

constexpr uint32_t kLastRow = 0x4c0dd839;     // the game's "Depth of field" row: the one copied
constexpr uint32_t kRenderScaleId = 0x52b05e01;  // Ribosome's: the row's window ID and its buttons' radio group
constexpr uint32_t kButtonInterface = 0x8ed27e7a;
constexpr uint32_t kLayoutParam = 0x5b598fa;  // what the game passes to cSPUILayout::Init for settings tabs
constexpr float kRowHeight = 22.0f;

using InitFn = void(__fastcall*)(void* self, void*, const void* key, void* winProc, uint32_t id);
using ShutdownFn = void(__fastcall*)(void* self, void*);
using DoMessageFn = bool(__fastcall*)(void* self, void*, void* window, const void* msg);
InitFn g_realInit = nullptr;
ShutdownFn g_realShutdown = nullptr;
DoMessageFn g_realDoMessage = nullptr;

template <class R, class... A> R Virtual(void* obj, int slot, A... args)
{
    void** vtbl = *static_cast<void***>(obj);
    return reinterpret_cast<R(__fastcall*)(void*, void*, A...)>(vtbl[slot])(obj, nullptr, args...);
}
template <class R, class... A> R Method(uintptr_t fn, void* self, A... args)
{
    return reinterpret_cast<R(__fastcall*)(void*, void*, A...)>(Live(fn))(self, nullptr, args...);
}

struct Node {
    Node* next;
};
struct Rect {
    float left, top, right, bottom;
};
struct Message {
    void* source;
    uint32_t unknown04, type, unknown0c, unknown10;
    int state;
};

// Window helpers (IWindow slots)
void* Parent(void* w) { return Virtual<void*>(w, 4); }
uint32_t CommandId(void* w) { return Virtual<uint32_t>(w, 8); }
Rect Area(void* w) { return *Virtual<const Rect*>(w, 13); }
void SetArea(void* w, const Rect& r) { Virtual<void>(w, 24, &r); }
const wchar_t* Text(void* w) { return Virtual<const wchar_t*>(w, 15); }
void* Button(void* w) { return Virtual<void*>(w, 3, kButtonInterface); }

template <class F> void ForChildren(void* w, int32_t nodeOffset, F f)
{
    Node* cur = nullptr;
    Node* end = nullptr;
    Virtual<void*>(w, 51, &cur);
    Virtual<void*>(w, 52, &end);
    for (int guard = 0; cur && cur != end && guard < 200; ++guard) {
        Node* next = cur->next;  // f may move the window elsewhere
        f(reinterpret_cast<char*>(cur) + nodeOffset);
        cur = next;
    }
}

// ---- state of the current Graphics tab ----
alignas(8) uint8_t g_layout[0x18];  // the second copy of the tab's layout (never freed: static storage)
bool g_layoutLive = false;
void* g_row = nullptr;          // our row (one reference held)
void* g_rowHome = nullptr;      // its parent in the second layout
void* g_panel = nullptr;        // the quality panel it now lives in
bool g_building = false;        // while setting up: ignore our own button messages

int CurrentScale()
{
    int s = Setting(L"supersample", 2);
    return s < 1 ? 1 : s > 3 ? 3 : s;
}

void AddRow(void* self, const void* key)
{
    int32_t nodeOffset = 0;
    ReadMem(Live(g_at.windowNodeOffset), &nodeOffset, 4);
    uint32_t tabId = *reinterpret_cast<uint32_t*>(static_cast<char*>(self) + 0x20);
    void* layout = static_cast<char*>(self) + 0x8;
    void* root = Method<void*>(g_at.layoutFind, layout, tabId, true);
    void* last = root ? Virtual<void*>(root, 60, kLastRow, true) : nullptr;
    void* panel = last ? Parent(last) : nullptr;
    if (!panel || nodeOffset < -64 || nodeOffset > 64) {
        Log("options: Graphics tab not as expected (root %p, last row %p, panel %p); no Render scale row", root, last, panel);
        return;
    }

    // a second copy of the tab's layout, hidden, to take a row from
    memset(g_layout, 0, sizeof g_layout);
    memcpy(g_layout, layout, 4);                     // the cSPUILayout vtable
    *reinterpret_cast<int*>(g_layout + 4) = 1;       // reference count
    if (!Method<bool>(g_at.layoutInit, g_layout, key, false, kLayoutParam)) {
        Log("options: could not load a second copy of the Graphics tab layout; no Render scale row");
        return;
    }
    g_layoutLive = true;
    Method<bool>(g_at.layoutSetVisibility, g_layout, false);
    void* row = Method<void*>(g_at.layoutFind, g_layout, kLastRow, true);
    void* home = row ? Parent(row) : nullptr;
    if (!home) {
        Log("options: the layout copy has no row %#x; no Render scale row", kLastRow);
        return;
    }

    // make room: grow the panel by one row, move what is below it down
    Rect p = Area(panel);
    float below = p.bottom - 1.0f;
    ForChildren(root, nodeOffset, [&](void* w) {
        if (w == panel)
            return;
        Rect a = Area(w);
        if (a.top >= below) {
            a.top += kRowHeight;
            a.bottom += kRowHeight;
            SetArea(w, a);
        }
    });
    p.bottom += kRowHeight;
    SetArea(panel, p);

    // move the row over, under the last one
    Rect r = Area(last);
    r.top += kRowHeight;
    r.bottom += kRowHeight;
    Virtual<int>(row, 0);  // AddRef: ours until Shutdown
    Virtual<void>(home, 55, row);
    Virtual<bool>(panel, 54, row);
    Virtual<void>(row, 20, kRenderScaleId);
    SetArea(row, r);

    g_building = true;
    int scale = CurrentScale();
    ForChildren(row, nodeOffset, [&](void* w) {
        if (void* b = Button(w)) {
            Virtual<void>(b, 17, kRenderScaleId);  // our own radio group
            Virtual<void>(b, 10, 4u, CommandId(w) == (uint32_t)scale);
        } else if (const wchar_t* t = Text(w); t && *t) {
            Virtual<void>(w, 32, L"Render scale");
        }
    });
    g_building = false;
    Virtual<void>(root, 36);  // Invalidate
    g_row = row;
    g_rowHome = home;
    g_panel = panel;
    Log("options: Render scale row added (current %dx)", scale);
}

void RemoveRow()
{
    if (g_row) {  // give the row back to the copy it came from, so the copy's shutdown releases it
        Virtual<void>(g_panel, 55, g_row);
        Virtual<bool>(g_rowHome, 54, g_row);
        Virtual<int>(g_row, 1);
        g_row = g_rowHome = g_panel = nullptr;
    }
    if (g_layoutLive) {
        Method<void>(g_at.layoutShutdown, g_layout, true);
        g_layoutLive = false;
    }
}

void __fastcall HookedInit(void* self, void*, const void* key, void* winProc, uint32_t id)
{
    g_realInit(self, nullptr, key, winProc, id);
    RemoveRow();  // a tab built twice without a shutdown in between
    AddRow(self, key);
}

void __fastcall HookedShutdown(void* self, void*)
{
    RemoveRow();
    g_realShutdown(self, nullptr);
}

bool __fastcall HookedDoMessage(void* self, void*, void* window, const void* msg)
{
    const Message* m = static_cast<const Message*>(msg);
    if (g_row && m && m->type == 0x18 && m->source) {
        void* b = Button(m->source);
        if (b && Virtual<uint32_t>(b, 16) == kRenderScaleId) {
            if (m->state && !g_building) {
                uint32_t scale = CommandId(m->source);
                if (scale >= 1 && scale <= 3) {
                    wchar_t v[4] = {wchar_t(L'0' + scale), 0};
                    WritePrivateProfileStringW(L"graphics", L"supersample", v, (HomeDir() + L"ribosome.ini").c_str());
                    Log("options: Render scale set to %ux (takes effect at the next start)", scale);
                }
            }
            return true;
        }
    }
    return g_realDoMessage(self, nullptr, window, msg);
}

bool Hook(void** slot, uintptr_t expectedFn, void* hook, void** real, const char* what)
{
    void* expected = reinterpret_cast<void*>(Live(expectedFn));
    void* now = nullptr;
    if (!ReadMem(reinterpret_cast<uintptr_t>(slot), &now, 4) || now != expected) {
        Log("options: cGraphicsTab::%s is not where expected (%p, expected %p)", what, now, expected);
        return false;
    }
    *real = now;
    return true;
}

}  // namespace

void StartOptionsMenu(const GameBuild& build)
{
    if (strcmp(build.id, "spore-2024") == 0)
        g_at = kSpore;
    else if (strcmp(build.id, "ga-2024") == 0)
        g_at = kGA;
    else
        return;
    void** vtbl = reinterpret_cast<void**>(Live(g_at.graphicsTabVtbl));
    void *init, *shutdown, *doMessage;
    if (!Hook(&vtbl[0], g_at.graphicsTabInit, nullptr, &init, "Init") ||
        !Hook(&vtbl[1], g_at.graphicsTabShutdown, nullptr, &shutdown, "Shutdown") ||
        !Hook(&vtbl[2], g_at.graphicsTabDoMessage, nullptr, &doMessage, "DoMessageTab")) {
        Log("options: options menu not hooked");
        return;
    }
    DWORD old;
    if (!VirtualProtect(vtbl, 3 * sizeof(void*), PAGE_READWRITE, &old)) {
        Log("options: cannot hook the Graphics tab (VirtualProtect failed)");
        return;
    }
    g_realInit = reinterpret_cast<InitFn>(init);
    g_realShutdown = reinterpret_cast<ShutdownFn>(shutdown);
    g_realDoMessage = reinterpret_cast<DoMessageFn>(doMessage);
    vtbl[0] = reinterpret_cast<void*>(&HookedInit);
    vtbl[1] = reinterpret_cast<void*>(&HookedShutdown);
    vtbl[2] = reinterpret_cast<void*>(&HookedDoMessage);
    VirtualProtect(vtbl, 3 * sizeof(void*), old, &old);
    Log("options: Graphics tab hooked");
}

}  // namespace ribosome

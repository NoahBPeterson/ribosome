// The game's options screen: a "Render scale" row in the Graphics tab, beside the game's own quality rows.
// See docs/options-menu.md.
//
// When the game builds the Graphics tab, Ribosome loads a second copy of the tab's layout with the game's own
// loader and moves two windows from it into the real tab: the last quality row, below the others, relabelled
// "Render scale" with its buttons hidden; and the screen-resolution drop-down, into that row, refilled with
// 1x to 4x. Room comes from growing the quality panel by one row and moving the panels under it down (the gap
// above them shrinks, and the resolution panel's footer moves up, so nothing reaches the window's edge). The
// tab's handler stores any drop-down selection (message 0x4cab02d) as the screen resolution, whatever its
// source, so Ribosome's wrapper takes every message from its own drop-down first, and stores the choice in
// ribosome.ini ([graphics] supersample), and the scene is rebuilt at the new scale right away (through
// RenderWare's device reset; see d3dhooks.cpp).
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
//     window is at node + the offset stored at 0x01440aec), ChildAdd 54, ChildRemove 55, ChildToFront 58 (children draw in list order),
//     GetChild 60,
//     DebugGetClassName 70
//   EA::UTFWinControls::IWinButton (interface 0x8ed27e7a): GetButtonType 6 (3 = radio), SetButtonStateFlag 10
//     (4 = selected), GetButtonGroupID 16, SetButtonGroupID 17
//   Message: source window +0x0, type +0x8 (0x18 = button state changed, 0x4cab02d = drop-down selection),
//     selection +0x10, new button state +0x14
//   The drop-down (screen resolution, window 0x46170a1; popup-menu interface 0x4c058d5): Reset 0x0081cce0,
//     AddMenuItem3(const Key& itemLayout, int, const wchar_t*, bool) 0x0081b6a0, OnMenuItemSelected(parent menu
//     or null, item) 0x0081bef0 (copies the item's value, +0x888, and caption); items use the layout key {0xa10d844a, 0x510a95b, 0x40464100}
//   The quality rows: group windows with the option ID as their ID, 22 units tall; the last is 0x4c0dd839.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cctype>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>

#include "core.h"

namespace ribosome {

namespace {

struct Addresses {
    uintptr_t graphicsTabVtbl, graphicsTabInit, graphicsTabShutdown, graphicsTabDoMessage;
    uintptr_t layoutInit, layoutSetVisibility, layoutFind, layoutShutdown, windowNodeOffset;
    uintptr_t menuReset, menuAddItem, menuSelect;
};
const Addresses kSpore = {0x013fa3ec, 0x00604260, 0x005ff630, 0x006045c0, 0x008120d0, 0x00810590,
                          0x008105b0, 0x00811ad0, 0x01440aec, 0x0081cce0, 0x0081b6a0, 0x0081bef0};
const Addresses kGA = {0x013fa40c, 0x00604300, 0x005ff410, 0x00604660, 0x008121c0, 0x00810630,
                       0x00810650, 0x00811bc0, 0x01440cb4, 0x0081cda0, 0x0081b760, 0x0081bfb0};
Addresses g_at;

constexpr uint32_t kLastRow = 0x4c0dd839;     // the game's "Depth of field" row: the one copied
constexpr uint32_t kRenderScaleId = 0x52b05e01;  // Ribosome's: the row's window ID and its buttons' radio group
constexpr uint32_t kResolutionMenu = 0x46170a1;  // the game's screen-resolution drop-down: the one copied
constexpr uint32_t kRenderScaleMenu = 0x52b05e02;  // Ribosome's: the copied drop-down's window ID
constexpr uint32_t kMenuInterface = 0x4c058d5;
constexpr uint32_t kMenuSelection = 0x4cab02d;
constexpr int kMaxScale = 4;
constexpr float kPanelGap = 8.0f;    // taken from the gap between the quality panel and the panels below it
constexpr float kFooterLift = 14.0f;  // the resolution panel's footer moves up by this much: back where it was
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
void* g_menu = nullptr;         // our drop-down (one reference held)
void* g_menuHome = nullptr;     // its parent in the second layout
bool g_building = false;        // while setting up: ignore our own button messages

// ---- the row's words, in the game's language ----
struct Words {
    const char* locale;      // as Spore records it (language-region, lower case)
    const wchar_t* label;    // "Render scale"
    const wchar_t* off;      // for "1x (off)"
};
const Words kWords[] = {
    {"en-us", L"Render scale", L"off"},
    {"es-es", L"Escala de renderizado", L"desactivada"},
    {"fr-fr", L"\u00c9chelle de rendu", L"d\u00e9sactiv\u00e9e"},
    {"de-de", L"Renderskalierung", L"aus"},
    {"it-it", L"Scala di rendering", L"disattivata"},
    {"nl-nl", L"Renderschaal", L"uit"},
    {"pt-pt", L"Escala de renderiza\u00e7\u00e3o", L"desativada"},
    {"pl-pl", L"Skala renderowania", L"wy\u0142."},
    {"ru-ru", L"\u041c\u0430\u0441\u0448\u0442\u0430\u0431 \u0440\u0435\u043d\u0434\u0435\u0440\u0438\u043d\u0433\u0430",
     L"\u0432\u044b\u043a\u043b."},
    {"cs-cz", L"M\u011b\u0159\u00edtko vykreslov\u00e1n\u00ed", L"vypnuto"},
    {"hu-hu", L"Renderel\u00e9si m\u00e9retar\u00e1ny", L"ki"},
    {"da-dk", L"Renderingsskala", L"fra"},
    {"fi-fi", L"Render\u00f6intiskaala", L"pois"},
    {"no-no", L"Gjengivelsesskala", L"av"},
    {"nb-no", L"Gjengivelsesskala", L"av"},
    {"sv-se", L"Renderingsskala", L"av"},
    {"el-gr", L"\u039a\u03bb\u03af\u03bc\u03b1\u03ba\u03b1 \u03b1\u03c0\u03cc\u03b4\u03bf\u03c3\u03b7\u03c2",
     L"\u03b1\u03bd\u03b5\u03bd\u03b5\u03c1\u03b3\u03ae"},
    {"ja-jp", L"\u30ec\u30f3\u30c0\u30ea\u30f3\u30b0\u30b9\u30b1\u30fc\u30eb", L"\u30aa\u30d5"},
    {"ko-kr", L"\ub80c\ub354\ub9c1 \ubc30\uc728", L"\ub054"},
    {"zh-tw", L"\u6e32\u67d3\u6bd4\u4f8b", L"\u95dc\u9589"},
    {"zh-cn", L"\u6e32\u67d3\u6bd4\u4f8b", L"\u5173\u95ed"},
    {"th-th", L"\u0e2a\u0e40\u0e01\u0e25\u0e01\u0e32\u0e23\u0e40\u0e23\u0e19\u0e40\u0e14\u0e2d\u0e23\u0e4c",
     L"\u0e1b\u0e34\u0e14"},
};

// The game's language: Spore's own record (HKLM\SOFTWARE\Electronic Arts\spore, value locale, seen through
// the 32-bit registry view), else the Windows display language; lower case, e.g. "es-es".
std::string GameLocale()
{
    wchar_t buf[32] = {};
    DWORD size = sizeof buf;
    std::wstring w;
    for (const wchar_t* key : {L"SOFTWARE\\Electronic Arts\\spore", L"SOFTWARE\\Electronic Arts\\SPORE(TM)"}) {
        size = sizeof buf;
        if (RegGetValueW(HKEY_LOCAL_MACHINE, key, L"locale", RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS && buf[0]) {
            w = buf;
            break;
        }
    }
    if (w.empty() && GetUserDefaultLocaleName(buf, 32))
        w = buf;
    std::string s = Utf8(w);
    for (char& c : s)
        c = (c == '_') ? '-' : (char)tolower((unsigned char)c);
    return s;
}

const Words& WordsFor(const std::string& locale)
{
    for (const Words& w : kWords)  // the exact language and region
        if (locale == w.locale)
            return w;
    for (const Words& w : kWords)  // the language (zh is told apart above: zh-tw / zh-cn)
        if (locale.size() >= 2 && strncmp(locale.c_str(), w.locale, 2) == 0 && strncmp(w.locale, "zh", 2) != 0)
            return w;
    if (locale.rfind("zh-hk", 0) == 0 || locale.rfind("zh-mo", 0) == 0 || locale.rfind("zh-hant", 0) == 0)
        return kWords[sizeof kWords / sizeof *kWords - 3];  // zh-tw
    if (locale.rfind("zh", 0) == 0)
        return kWords[sizeof kWords / sizeof *kWords - 2];  // zh-cn
    return kWords[0];
}

int CurrentScale()
{
    int s = Setting(L"supersample", 2);
    return s < 1 ? 1 : s > kMaxScale ? kMaxScale : s;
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
    const float shift = kRowHeight - kPanelGap;
    ForChildren(root, nodeOffset, [&](void* w) {
        if (w == panel)
            return;
        Rect a = Area(w);
        if (a.top >= below) {
            a.top += shift;
            a.bottom += shift;
            SetArea(w, a);
        }
    });
    p.bottom += kRowHeight;
    SetArea(panel, p);
    Virtual<void>(root, 58, panel);  // ChildToFront: the drop-down's list opens over the panels below
    // the resolution panel's footer (a text window below its drop-down) moves up to keep clear of the edge
    if (void* res = Virtual<void*>(root, 60, kResolutionMenu, true))
        if (void* resPanel = Parent(res))
            ForChildren(resPanel, nodeOffset, [&](void* w) {
                Rect a = Area(w);
                Rect m = Area(res);
                if (a.top > m.bottom) {
                    a.top -= kFooterLift;
                    a.bottom -= kFooterLift;
                    SetArea(w, a);
                }
            });

    // move the row over, under the last one
    Rect r = Area(last);
    r.top += kRowHeight;
    r.bottom += kRowHeight;
    Virtual<int>(row, 0);  // AddRef: ours until Shutdown
    Virtual<void>(home, 55, row);
    Virtual<bool>(panel, 54, row);
    Virtual<void>(row, 20, kRenderScaleId);
    SetArea(row, r);

    g_row = row;
    g_rowHome = home;
    g_panel = panel;
    std::string locale = GameLocale();
    const Words& words = WordsFor(locale);
    g_building = true;
    float buttonsLeft = 1e9f;
    ForChildren(row, nodeOffset, [&](void* w) {
        if (void* b = Button(w)) {
            Virtual<void>(b, 17, kRenderScaleId);  // our own radio group, and hidden
            Virtual<void>(w, 31, 1u, false);
            buttonsLeft = Area(w).left < buttonsLeft ? Area(w).left : buttonsLeft;
        } else if (const wchar_t* t = Text(w); t && *t) {
            Virtual<void>(w, 32, words.label);
        }
    });

    // the drop-down, in the buttons' place
    void* menuWin = Method<void*>(g_at.layoutFind, g_layout, kResolutionMenu, true);
    void* menuHome = menuWin ? Parent(menuWin) : nullptr;
    void* menu = menuWin ? Virtual<void*>(menuWin, 3, kMenuInterface) : nullptr;
    if (!menu || !menuHome) {
        Log("options: the layout copy has no drop-down %#x; Render scale row without one", kResolutionMenu);
        g_building = false;
        return;
    }
    Virtual<int>(menuWin, 0);  // AddRef: ours until Shutdown
    Virtual<void>(menuHome, 55, menuWin);
    Virtual<bool>(row, 54, menuWin);
    Virtual<void>(menuWin, 20, kRenderScaleMenu);
    Rect m = Area(menuWin);
    Rect rowArea = Area(row);
    float height = m.bottom - m.top, left = buttonsLeft < 1e8f ? buttonsLeft - 10.0f : 230.0f;
    float top = ((rowArea.bottom - rowArea.top) - height) / 2.0f;
    SetArea(menuWin, Rect{left, top, rowArea.right - rowArea.left - 6.0f, top + height});
    g_menu = menuWin;
    g_menuHome = menuHome;

    int scale = CurrentScale();
    unsigned w = 0, h = 0;
    BackbufferSize(w, h);
    Method<void>(g_at.menuReset, menu);
    const uint32_t itemLayout[3] = {0xa10d844a, 0x510a95b, 0x40464100};
    for (int i = 1; i <= kMaxScale; ++i) {
        wchar_t text[64];
        if (i == 1)
            swprintf(text, 64, L"1x (%ls)", words.off);
        else if (w)
            swprintf(text, 64, L"%dx  (%u x %u)", i, w * i, h * i);
        else
            swprintf(text, 64, L"%dx", i);
        void* item = Method<void*>(g_at.menuAddItem, menu, itemLayout, 0, (const wchar_t*)text, true);
        if (item && i == scale)
            Method<void>(g_at.menuSelect, menu, (void*)nullptr, item);  // (parent menu, item)
    }
    g_building = false;
    Virtual<void>(root, 36);  // Invalidate
    Log("options: Render scale row added (current %dx; language %s, using %s)", scale, locale.c_str(), words.locale);
}

void RemoveRow()
{
    if (g_menu) {
        Virtual<void>(g_row, 55, g_menu);
        Virtual<bool>(g_menuHome, 54, g_menu);
        Virtual<int>(g_menu, 1);
        g_menu = g_menuHome = nullptr;
    }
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
    if (g_menu && m && m->type == kMenuSelection) {
        bool ours = false;  // from our drop-down or one of its items
        for (void* w = m->source; w && !ours; w = Parent(w))
            ours = w == g_menu;
        if (ours) {
            uint32_t pick = static_cast<const uint32_t*>(msg)[4];  // +0x10
            Log("options: Render scale drop-down selection %u%s", pick, g_building ? " (while filling it)" : "");
            if (!g_building && pick < (uint32_t)kMaxScale) {
                wchar_t v[4] = {wchar_t(L'1' + pick), 0};
                WritePrivateProfileStringW(L"graphics", L"supersample", v, (HomeDir() + L"ribosome.ini").c_str());
                Log("options: Render scale set to %ux; applying now", pick + 1);
                RequestSceneRebuild();
            }
            return true;  // never the game's: it would store it as the screen resolution
        }
    }
    if (g_row && m && m->type == 0x18 && m->source) {
        void* b = Button(m->source);
        if (b && Virtual<uint32_t>(b, 16) == kRenderScaleId) {
            if (m->state && !g_building) {
                uint32_t scale = CommandId(m->source);
                if (scale >= 1 && scale <= 3) {
                    wchar_t v[4] = {wchar_t(L'0' + scale), 0};
                    WritePrivateProfileStringW(L"graphics", L"supersample", v, (HomeDir() + L"ribosome.ini").c_str());
                    Log("options: Render scale set to %ux; applying now", scale);
                    RequestSceneRebuild();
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

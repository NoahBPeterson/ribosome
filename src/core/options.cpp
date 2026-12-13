// The game's options screen: an "Image quality" tab (render scale, then the plugins' choices; AddImageTab) and a
// "Mods" tab that turns mods on or off and sets their options (AddModsTab). See docs/options-menu.md.
//
// When the game builds the Graphics tab, Ribosome loads second copies of the tab's layout with the game's own
// loader and builds each tab from them (AddTab): a copy of the lowest tab button, a copy of the Graphics tab's
// root as the panel, and rows copied from the last quality row with the screen-resolution drop-down moved into
// them. The game's handlers would store any drop-down selection (message 0x4cab02d) as the screen resolution, so
// Ribosome's wrappers take every message from its own panels first. Image quality choices are saved in
// ribosome.ini (the render scale as [graphics] supersample, a plugin's choice in the plugin's section) and apply
// right away; a new render scale rebuilds the scene through RenderWare's device reset (see d3dhooks.cpp).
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

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

#include "core.h"

namespace ribosome {

namespace {

struct Addresses {
    uintptr_t graphicsTabVtbl, graphicsTabInit, graphicsTabShutdown, graphicsTabDoMessage;
    uintptr_t layoutInit, layoutSetVisibility, layoutFind, layoutShutdown, windowNodeOffset;
    uintptr_t menuReset, menuAddItem, menuSelect;
    uintptr_t settingsVtbl, settingsDoMessage;  // cSPUISettings's IWinProc vtable and its DoMessage (slot 6)
};
const Addresses kSpore = {0x013fa3ec, 0x00604260, 0x005ff630, 0x006045c0, 0x008120d0, 0x00810590,
                          0x008105b0, 0x00811ad0, 0x01440aec, 0x0081cce0, 0x0081b6a0, 0x0081bef0,
                          0x013fa46c, 0x00604d40};
const Addresses kGA = {0x013fa40c, 0x00604300, 0x005ff410, 0x00604660, 0x008121c0, 0x00810630,
                       0x00810650, 0x00811bc0, 0x01440cb4, 0x0081cda0, 0x0081b760, 0x0081bfb0,
                       0x013fa48c, 0x00604de0};
Addresses g_at;

constexpr uint32_t kLastRow = 0x4c0dd839;     // the game's "Depth of field" row: the one copied
constexpr uint32_t kResolutionMenu = 0x46170a1;  // the game's screen-resolution drop-down: the one copied
constexpr uint32_t kOurIds = 0x52b05e00;  // Ribosome's window IDs are 0x52b05e00 to 0x52b05eff
// Ribosome's window IDs on the Image quality tab: its drop-downs
constexpr uint32_t kChoiceMenu = 0x52b05e13;  // + the plugin choice's index (api->add_choice)
constexpr size_t kMaxChoices = 12;             // 0x52b05e13 to 0x52b05e1e
constexpr uint32_t kMenuInterface = 0x4c058d5;
constexpr uint32_t kMenuSelection = 0x4cab02d;
constexpr uint32_t kButtonInterface = 0x8ed27e7a;
constexpr uint32_t kLayoutParam = 0x5b598fa;  // what the game passes to cSPUILayout::Init for settings tabs
constexpr float kRowHeight = 30.0f;  // our tabs' rows: room for the drop-down (26) and the label, both centred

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

bool g_building = false;  // while filling our drop-downs: ignore their selection messages

// ---- the Image quality tab's words, in the game's language ----
struct Words {
    const char* locale;      // as Spore records it (language-region, lower case)
    const wchar_t* tab;      // "Image quality": the tab's name
};
const Words kWords[] = {
    {"en-us", L"Image quality"},
    {"es-es", L"Calidad de imagen"},
    {"fr-fr", L"Qualit\u00e9 d'image"},
    {"de-de", L"Bildqualit\u00e4t"},
    {"it-it", L"Qualit\u00e0 dell'immagine"},
    {"nl-nl", L"Beeldkwaliteit"},
    {"pt-pt", L"Qualidade de imagem"},
    {"pl-pl", L"Jako\u015b\u0107 obrazu"},
    {"ru-ru", L"\u041a\u0430\u0447\u0435\u0441\u0442\u0432\u043e \u0438\u0437\u043e\u0431\u0440\u0430\u0436\u0435\u043d\u0438\u044f"},
    {"cs-cz", L"Kvalita obrazu"},
    {"hu-hu", L"K\u00e9pmin\u0151s\u00e9g"},
    {"da-dk", L"Billedkvalitet"},
    {"fi-fi", L"Kuvanlaatu"},
    {"no-no", L"Bildekvalitet"},
    {"nb-no", L"Bildekvalitet"},
    {"sv-se", L"Bildkvalitet"},
    {"el-gr", L"\u03a0\u03bf\u03b9\u03cc\u03c4\u03b7\u03c4\u03b1 \u03b5\u03b9\u03ba\u03cc\u03bd\u03b1\u03c2"},
    {"ja-jp", L"\u753b\u8cea"},
    {"ko-kr", L"\ud654\uc9c8"},
    {"zh-tw", L"\u756b\u8cea"},
    {"zh-cn", L"\u753b\u8d28"},
    {"th-th", L"\u0e04\u0e38\u0e13\u0e20\u0e32\u0e1e\u0e02\u0e2d\u0e07\u0e20\u0e32\u0e1e"},
};

}  // namespace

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

namespace {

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

constexpr uint32_t kTabStrip = 0x43de590, kTabHost = 0x46967c0, kSettingsLayoutParam = 0x5b598f7;
constexpr uint32_t kModsButton = 0x52b05e10, kModsPanel = 0x52b05e11, kModsGroup = 0x52b05e12;
constexpr uint32_t kModsRow = 0x52b05e40, kModsMenu = 0x52b05ec0;  // + the row's index
constexpr int kMaxModRows = 64;
constexpr float kNoteExtra = 8.0f;

struct ModWords {
    const char* locale;
    const wchar_t *tab, *on, *off, *none;
    const wchar_t *key, *change, *waiting, *reset;  // key rows: "Hotkey F9", its drop-down's "Change...", ...
};
const ModWords kModWords[] = {
    {"en-us", L"Mods", L"On", L"Off", L"No mods are installed.",
     L"Hotkey", L"Change\u2026", L"Press a key\u2026", L"Default: "},
    {"es-es", L"Mods", L"Activado", L"Desactivado",
     L"No hay mods instalados.",
     L"Tecla", L"Cambiar\u2026", L"Pulsa una tecla\u2026", L"Predeterminada: "},
    {"fr-fr", L"Mods", L"Activ\u00e9", L"D\u00e9sactiv\u00e9",
     L"Aucun mod n'est install\u00e9.",
     L"Touche", L"Changer\u2026", L"Appuyez sur une touche\u2026", L"Par d\u00e9faut : "},
    {"de-de", L"Mods", L"An", L"Aus",
     L"Keine Mods installiert.",
     L"Taste", L"\u00c4ndern\u2026", L"Taste dr\u00fccken\u2026", L"Standard: "},
    {"it-it", L"Mod", L"Attivata", L"Disattivata",
     L"Nessuna mod installata.",
     L"Tasto", L"Cambia\u2026", L"Premi un tasto\u2026", L"Predefinito: "},
    {"nl-nl", L"Mods", L"Aan", L"Uit",
     L"Er zijn geen mods ge\u00efnstalleerd.",
     L"Toets", L"Wijzigen\u2026", L"Druk op een toets\u2026", L"Standaard: "},
    {"pt-pt", L"Mods", L"Ativado", L"Desativado",
     L"N\u00e3o h\u00e1 mods instalados.",
     L"Tecla", L"Alterar\u2026", L"Prima uma tecla\u2026", L"Predefinida: "},
    {"pl-pl", L"Mody", L"W\u0142.", L"Wy\u0142.",
     L"Brak zainstalowanych mod\u00f3w.",
     L"Klawisz", L"Zmie\u0144\u2026", L"Naci\u015bnij klawisz\u2026", L"Domy\u015blny: "},
    {"ru-ru", L"\u041c\u043e\u0434\u044b", L"\u0412\u043a\u043b.", L"\u0412\u044b\u043a\u043b.",
     L"\u041c\u043e\u0434\u044b \u043d\u0435 \u0443\u0441\u0442\u0430\u043d\u043e\u0432\u043b\u0435\u043d\u044b.",
     L"\u041a\u043b\u0430\u0432\u0438\u0448\u0430", L"\u0418\u0437\u043c\u0435\u043d\u0438\u0442\u044c\u2026", L"\u041d\u0430\u0436\u043c\u0438\u0442\u0435 \u043a\u043b\u0430\u0432\u0438\u0448\u0443\u2026", L"\u041f\u043e \u0443\u043c\u043e\u043b\u0447\u0430\u043d\u0438\u044e: "},
};
const ModWords& ModWordsFor(const std::string& locale)
{
    for (const ModWords& w : kModWords)
        if (locale.size() >= 2 && strncmp(locale.c_str(), w.locale, 2) == 0)
            return w;
    return kModWords[0];
}

std::wstring Wide(const std::string& s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

// Layout copies: allocated once and reused, never freed .
struct LayoutCopy {
    alignas(8) uint8_t bytes[0x18];
};
std::vector<LayoutCopy*> g_copies;
size_t g_copiesUsed = 0;

void* LoadCopy(const void* liveLayout, const void* key, uint32_t param)
{
    if (g_copiesUsed == g_copies.size())
        g_copies.push_back(new LayoutCopy);
    uint8_t* c = g_copies[g_copiesUsed]->bytes;
    memset(c, 0, 0x18);
    memcpy(c, liveLayout, 4);          // the cSPUILayout vtable
    *reinterpret_cast<int*>(c + 4) = 1;  // reference count
    if (!Method<bool>(g_at.layoutInit, c, key, false, param))
        return nullptr;
    ++g_copiesUsed;
    Method<bool>(g_at.layoutSetVisibility, c, false);
    return c;
}

// Windows moved out of a copy, to give back (so the copy's shutdown releases them).
struct Moved {
    void *win, *home, *now;
};
std::vector<Moved> g_moved;
bool MoveWindow(void* win, void* to)
{
    if (!win || !to)
        return false;
    void* home = Parent(win);  // none for a layout's top window: the game adds those as they are (AddTab)
    Virtual<int>(win, 0);      // AddRef: ours until given back
    if (home)
        Virtual<void>(home, 55, win);
    Virtual<bool>(to, 54, win);
    g_moved.push_back({win, home, to});
    return true;
}

void SetFlagOn(void* w, uint32_t flag, bool on) { Virtual<void>(w, 31, flag, on); }

enum class RowKind { Mod, Option, Key, Note };
struct ModRow {
    RowKind kind;
    size_t mod = 0, option = 0;
    std::string from;  // a key row: the key as the mod binds it (settings.luau's `keys`)
};
std::vector<ModRow> g_modRows;
std::vector<InstalledMod> g_tabMods;
void* g_modsPanel = nullptr;  // our panel's root window
void* g_modsRows = nullptr;   // the panel holding the rows
void* g_modsProc = nullptr;   // the cSPUISettings (as IWinProc) added to it
void* g_imagePanel = nullptr;  // the Image quality tab's root window
void* g_imageRows = nullptr;   // the panel holding its rows
void* g_imageProc = nullptr;   // the cSPUISettings added to it

// "Change...": the next key pressed (with Ctrl, Shift or Alt) becomes the row's key; Escape cancels. Polled each
// frame (PollOptions), as is refilling a drop-down: never inside its own selection message.
size_t g_capturing = ~size_t(0);  // the key row waiting for a key
bool g_captureFresh = false;      // the keys held when it started aren't presses
bool g_held[256] = {};
std::vector<size_t> g_refill;     // key rows whose drop-down shows something old

bool g_resume = false;            // hotkeys resume next frame: this frame's checks of Ribosome's keys come later

void StopCapture()
{
    if (g_capturing != ~size_t(0))
        g_resume = true;
    g_capturing = ~size_t(0);
}

// A window procedure (IWinProc: Object's AddRef 0, Release 1, Cast 2, then 3; GetPriority 4, GetEventFlags 5,
// HandleUIMessage 6) on each row and its drop-down: when the pointer enters one or presses it, that row goes to
// the front, so its list draws over the rows around it whether it opens up or down. Static: never freed.
constexpr uint32_t kMsgMouseDown = 0x06, kMsgMouseEnter = 0x1b;
int __fastcall RowProcRef(void*, void*) { return 2; }
void* __fastcall RowProcCast(void* self, void*, uint32_t type) { return type == 0x2f009dd0 ? self : nullptr; }
void __fastcall RowProcNothing(void*, void*) {}
int __fastcall RowProcPriority(void*, void*) { return 0; }
int __fastcall RowProcFlags(void*, void*) { return 0x01 | 0x40; }  // basic input; mouse enter and leave
bool __fastcall RowProcHandle(void*, void*, void* window, const void* msg)
{
    const Message* m = static_cast<const Message*>(msg);
    if (!m || (m->type != kMsgMouseDown && m->type != kMsgMouseEnter))
        return false;
    for (void* w = window; w; w = Parent(w))
        if (void* parent = Parent(w); parent && (parent == g_modsRows || parent == g_imageRows)) {
            Virtual<void>(parent, 58, w);  // ChildToFront
            break;
        }
    return false;  // never handled here: the drop-down still opens
}
const void* const kRowProcVtbl[] = {(void*)RowProcRef, (void*)RowProcRef, (void*)RowProcCast, (void*)RowProcNothing,
                                    (void*)RowProcPriority, (void*)RowProcFlags, (void*)RowProcHandle};
struct { const void* const* vtbl; } g_rowProc = {kRowProcVtbl};
const ModWords* g_modWords = &kModWords[0];

void DumpTree(void* w, int32_t nodeOffset, int depth, int& budget)
{
    if (!w || budget-- <= 0)
        return;
    Rect a = Area(w);
    const wchar_t* t = Text(w);
    Log("options: %*s%08x cmd %08x %s flags %#x area %.0f,%.0f-%.0f,%.0f%s%s%s", depth * 2, "", Virtual<uint32_t>(w, 7),
        CommandId(w), Virtual<const char*>(w, 70), Virtual<uint32_t>(w, 10), a.left, a.top, a.right, a.bottom,
        Button(w) ? " button" : "", t && *t ? " text " : "", t && *t ? Utf8(t).c_str() : "");
    if (depth < 3)
        ForChildren(w, nodeOffset, [&](void* c) { DumpTree(c, nodeOffset, depth + 1, budget); });
}

// Retitle the panel's heading: every text in the windows above the quality panel.
void Retitle(void* w, int32_t nodeOffset, const wchar_t* title, int depth)
{
    if (const wchar_t* t = Text(w); t && *t)
        Virtual<void>(w, 32, title);
    if (depth < 3)
        ForChildren(w, nodeOffset, [&](void* c) { Retitle(c, nodeOffset, title, depth + 1); });
}

OptionValue CurrentValue(const InstalledMod& m, const Option& o)
{
    auto it = m.settings.values.find(o.id);
    return it != m.settings.values.end() ? it->second : DefaultValue(o);
}

// One row: the Graphics tab's last row, from a copy of its own, relabelled, buttons hidden, with the copy's
// resolution drop-down in it holding `items` (none: a row of text).
void* AddMenu(void* copy, void* row, float left, float right, uint32_t menuId, const std::vector<std::wstring>& items,
              int selected);

bool AddMenuRow(void* live, const void* gfxKey, int32_t nodeOffset, void* qpanel, Rect at, uint32_t rowId,
                uint32_t menuId, const std::wstring& label, float indent, const std::vector<std::wstring>& items,
                int selected)
{
    void* copy = LoadCopy(live, gfxKey, kLayoutParam);
    void* row = copy ? Method<void*>(g_at.layoutFind, copy, kLastRow, true) : nullptr;
    if (!row || !MoveWindow(row, qpanel))
        return false;
    Virtual<void>(row, 20, rowId);
    Virtual<void>(row, 65, &g_rowProc);  // AddProc
    SetArea(row, at);
    SetFlagOn(row, 1, true);
    float buttonsLeft = 1e9f;
    ForChildren(row, nodeOffset, [&](void* w) {
        if (void* b = Button(w)) {
            Virtual<void>(b, 17, kModsGroup);
            SetFlagOn(w, 1, false);
            buttonsLeft = Area(w).left < buttonsLeft ? Area(w).left : buttonsLeft;
        } else if (const wchar_t* t = Text(w); t && *t) {
            Virtual<void>(w, 32, label.c_str());
            if (indent != 0 || items.empty()) {
                Rect a = Area(w);
                a.left += indent;
                if (items.empty()) {  // a note: the whole row's width, and the extra height
                    a.right = at.right - at.left - 6.0f;
                    a.bottom += kNoteExtra;
                }
                SetArea(w, a);
            }
        }
    });
    if (items.empty())
        return true;
    float left = buttonsLeft < 1e8f ? buttonsLeft - 10.0f : 230.0f;
    return AddMenu(copy, row, left, at.right - at.left - 6.0f, menuId, items, selected) != nullptr;
}

// A copy's resolution drop-down, moved into `row` between `left` and `right`, with ID `menuId`, holding
// `items`; returns its window.
void* AddMenu(void* copy, void* row, float left, float right, uint32_t menuId, const std::vector<std::wstring>& items,
              int selected)
{
    void* menuWin = Method<void*>(g_at.layoutFind, copy, kResolutionMenu, true);
    void* menu = menuWin ? Virtual<void*>(menuWin, 3, kMenuInterface) : nullptr;
    if (!menu || !MoveWindow(menuWin, row))
        return nullptr;
    Virtual<void>(menuWin, 20, menuId);
    Virtual<void>(menuWin, 65, &g_rowProc);
    Rect m = Area(menuWin), r = Area(row);
    float height = m.bottom - m.top;
    float top = ((r.bottom - r.top) - height) / 2.0f;
    SetArea(menuWin, Rect{left, top, right, top + height});
    Method<void>(g_at.menuReset, menu);
    const uint32_t itemLayout[3] = {0xa10d844a, 0x510a95b, 0x40464100};
    for (size_t i = 0; i < items.size(); ++i) {
        void* item = Method<void*>(g_at.menuAddItem, menu, itemLayout, 0, items[i].c_str(), true);
        if (item && (int)i == selected)
            Method<void>(g_at.menuSelect, menu, (void*)nullptr, item);
    }
    return menuWin;
}

bool AddModRow(void* live, const void* gfxKey, int32_t nodeOffset, void* qpanel, Rect at, uint32_t index,
               const std::wstring& label, float indent, const std::vector<std::wstring>& items, int selected)
{
    return AddMenuRow(live, gfxKey, nodeOffset, qpanel, at, kModsRow + index, kModsMenu + index, label, indent, items,
                      selected);
}

// Give back the windows moved, and shut down the layout copies loaded, since the marks (0, 0: all of them,
// the Graphics tab's Anti-aliasing and Sharpening rows too).
size_t g_modsMovedMark = 0, g_modsCopiesMark = 0;  // where the Mods tab's own start
void GiveBack(size_t movedMark, size_t copiesMark)
{
    for (size_t i = g_moved.size(); i-- > movedMark;) {
        Moved& m = g_moved[i];
        Virtual<void>(m.now, 55, m.win);
        if (m.home)
            Virtual<bool>(m.home, 54, m.win);
        Virtual<int>(m.win, 1);
    }
    g_moved.resize(movedMark < g_moved.size() ? movedMark : g_moved.size());
    for (size_t i = g_copiesUsed; i-- > copiesMark;)
        Method<void>(g_at.layoutShutdown, g_copies[i]->bytes, true);
    if (g_copiesUsed > copiesMark)
        g_copiesUsed = copiesMark;
}

void ForgetModsTab()
{
    StopCapture();
    g_refill.clear();
    if (g_modsPanel && g_modsProc)
        Virtual<void>(g_modsPanel, 66, g_modsProc);  // RemoveProc
    g_modRows.clear();
    g_modsPanel = g_modsProc = g_modsRows = nullptr;
}

// The Mods tab only (when building it fails).
void RemoveModsTabOnly()
{
    ForgetModsTab();
    GiveBack(g_modsMovedMark, g_modsCopiesMark);
}

// Everything built from layout copies: the Mods tab and the Graphics tab's extra rows.
void ForgetBorderless();

void RemoveModsTab()
{
    ForgetBorderless();
    if (g_imagePanel)
        Virtual<void>(g_imagePanel, 66, g_imageProc);  // RemoveProc
    g_imagePanel = g_imageRows = g_imageProc = nullptr;
    ForgetModsTab();
    GiveBack(0, 0);
}

// ---- Screen mode: one drop-down (Full Screen, Borderless Full Screen, Windowed) in place of the Graphics tab's
// "Full Screen Mode" checkbox ----
// The game's checkbox (window 0x05b591c0) sets option 0x46170a2 in the tab's copy of the settings, and the tab's
// SaveSettings writes it to the config manager when the player accepts. Ribosome hides the checkbox and its label
// and puts a copy of the tab's Screen Size drop-down in their box, holding the three modes; borderless is
// graphics.dll's (its choice "borderless", which then stays off the Image quality tab). A pick goes to the game as
// a click on its own checkbox (ticked for Full Screen, not for the other two), so the game saves its part as
// always; after SaveSettings, borderless is on when it was picked and the game is windowed.
constexpr uint32_t kFullScreenBox = 0x05b591c0, kFullScreenLabel = 0x0695b438;
constexpr uint32_t kOptionFullScreen = 0x46170a2;
constexpr uint32_t kScreenMenu = 0x52b05ef0;
enum ScreenMode { kModeFullScreen, kModeBorderless, kModeWindowed };
void* g_screenMenu = nullptr;     // ours, in the live tab
void* g_fullScreenBox = nullptr;  // the game's checkbox (hidden)
void* g_graphicsTab = nullptr;
int g_screenMode = kModeFullScreen;

void ForgetBorderless() { g_screenMenu = g_fullScreenBox = g_graphicsTab = nullptr; }
using SaveSettingsFn = void(__fastcall*)(void* self, void*);
SaveSettingsFn g_realSaveSettings = nullptr;

size_t BorderlessChoice()
{
    const std::vector<PluginChoice>& choices = PluginChoices();
    for (size_t i = 0; i < choices.size(); ++i)
        if (choices[i].plugin == "graphics" && choices[i].key == "borderless")
            return i;
    return ~size_t(0);
}

// The game's saved Full Screen Mode (SP::ConfigManager()->GetOption); true when it can't tell.
bool FullScreenSaved()
{
    static uintptr_t accessor = FindFunction("SP::ConfigManager");
    static uintptr_t getOption = FindFunction("SP::cConfigManager::GetOption");
    if (!accessor || !getOption)
        return true;
    void* config = reinterpret_cast<void*(__cdecl*)()>(Live(accessor))();
    return !config || Method<uint32_t>(getOption, config, kOptionFullScreen) != 0;
}

// "Windowed", in the game's language (the other two modes' names are the game's label and graphics.dll's).
const wchar_t* WindowedWord(const std::string& locale)
{
    static const struct {
        const char* locale;
        const wchar_t* word;
    } kWindowed[] = {
        {"en", L"Windowed"}, {"es", L"En ventana"}, {"fr", L"Fen\u00eatr\u00e9"}, {"de", L"Fenstermodus"},
        {"it", L"In finestra"}, {"nl", L"Venster"}, {"pt", L"Em janela"}, {"pl", L"W oknie"},
        {"ru", L"\u0412 \u043e\u043a\u043d\u0435"}, {"cs", L"V okn\u011b"}, {"hu", L"Ablakos"}, {"da", L"Vindue"},
        {"fi", L"Ikkunoitu"}, {"no", L"Vindu"}, {"nb", L"Vindu"}, {"sv", L"F\u00f6nster"},
        {"el", L"\u03a3\u03b5 \u03c0\u03b1\u03c1\u03ac\u03b8\u03c5\u03c1\u03bf"}, {"ja", L"\u30a6\u30a3\u30f3\u30c9\u30a6"},
        {"ko", L"\ucc3d \ubaa8\ub4dc"}, {"zh-tw", L"\u8996\u7a97\u6a21\u5f0f"}, {"zh", L"\u7a97\u53e3\u6a21\u5f0f"},
        {"th", L"\u0e2b\u0e19\u0e49\u0e32\u0e15\u0e48\u0e32\u0e07"},
    };
    for (const auto& w : kWindowed)
        if (locale.rfind(w.locale, 0) == 0)
            return w.word;
    return L"Windowed";
}

void AddScreenMenu(void* graphicsTab, const void* gfxKey)
{
    size_t choice = BorderlessChoice();
    if (choice == ~size_t(0) || !g_realSaveSettings)
        return;
    void* live = static_cast<char*>(graphicsTab) + 8;  // cSettingsTab::mLayout
    void* fs = Method<void*>(g_at.layoutFind, live, kFullScreenBox, true);
    void* fsLabel = Method<void*>(g_at.layoutFind, live, kFullScreenLabel, true);
    void* group = fs ? Parent(fs) : nullptr;
    void* copy = group && fsLabel ? LoadCopy(live, gfxKey, kLayoutParam) : nullptr;
    const wchar_t* fsText = fsLabel ? Text(fsLabel) : nullptr;
    std::vector<std::wstring> items = {fsText && *fsText ? fsText : L"Full Screen", Wide(PluginChoices()[choice].label),
                                       WindowedWord(GameLocale())};
    g_screenMode = FullScreenSaved() ? kModeFullScreen
                   : PluginChoiceItem(PluginChoices()[choice]) == 1 ? kModeBorderless : kModeWindowed;
    Rect g = group ? Area(group) : Rect{};
    bool was = g_building;
    g_building = true;  // the drop-down's own selection message isn't the player's
    void* menu = copy ? AddMenu(copy, group, 12.0f, g.right - g.left - 12.0f, kScreenMenu, items, g_screenMode) : nullptr;
    g_building = was;
    if (!menu) {
        Log("options: the Graphics tab's Full Screen Mode checkbox wasn't found; Borderless stays on the Image quality tab");
        return;
    }
    Rect at = Area(menu);  // level with the Screen Size drop-down beside it, which sits below that box's title
    at.top += 10.0f, at.bottom += 10.0f;
    SetArea(menu, at);
    SetFlagOn(fs, 1, false);
    SetFlagOn(fsLabel, 1, false);
    g_screenMenu = menu;
    g_fullScreenBox = fs;
    g_graphicsTab = graphicsTab;
    Log("options: screen mode drop-down in place of Full Screen Mode (%ls)", items[g_screenMode].c_str());
}

// A pick in the screen mode drop-down: true when the message was its.
bool ScreenMenuMessage(const Message* m)
{
    if (!g_screenMenu || !m || m->type != kMenuSelection || !m->source)
        return false;
    bool ours = false;
    for (void* w = m->source; w && !ours; w = Parent(w))
        ours = w == g_screenMenu;
    if (!ours)
        return false;
    if (g_building || m->unknown10 > kModeWindowed)
        return true;
    g_screenMode = (int)m->unknown10;
    if (g_fullScreenBox && g_graphicsTab) {  // the game's checkbox, as if the player clicked it
        Message click = {};
        click.source = g_fullScreenBox;
        click.type = 0x18;
        click.state = g_screenMode == kModeFullScreen ? 1 : 0;
        g_realDoMessage(g_graphicsTab, nullptr, g_fullScreenBox, &click);
    }
    return true;
}

void __fastcall HookedSaveSettings(void* self, void*)
{
    g_realSaveSettings(self, nullptr);
    size_t choice = BorderlessChoice();
    if (!g_screenMenu || choice == ~size_t(0))
        return;
    bool fullScreen = FullScreenSaved();
    int want = g_screenMode == kModeBorderless && !fullScreen ? 1 : 0;
    if (want != PluginChoiceItem(PluginChoices()[choice]))
        ChoosePluginChoice(choice, want);
    Log("options: screen mode saved: %s", fullScreen ? "full screen" : want ? "borderless full screen" : "windowed");
}

// A tab of Ribosome's in the settings screen: a button below the strip's lowest, and a panel built from a copy
// of the Graphics tab (its header retitled, its windows hidden but the quality panel, stretched to the bottom,
// with its rows hidden). The settings screen gets the panel's messages (AddProc; HookedSettingsDoMessage takes
// them first). False when something is not as expected; the caller gives back what was moved.
struct Tab {
    void* live = nullptr;    // the settings screen's layout
    void* root = nullptr;    // the panel's root
    void* rows = nullptr;    // the quality panel: the rows go in it
    int32_t nodeOffset = 0;
    float firstTop = 0;      // where the game's first row was
    Rect row{};              // a game row's area: left and right for ours
    float bottom = 0;        // the lowest a row may reach
};
bool AddTab(void* ui, const void* gfxKey, uint32_t gfxTabId, uint32_t buttonId, uint32_t panelId,
            const wchar_t* title, const char* what, Tab& tab)
{
    int32_t nodeOffset = 0;
    ReadMem(Live(g_at.windowNodeOffset), &nodeOffset, 4);
    void* live = nullptr;
    ReadMem(reinterpret_cast<uintptr_t>(ui) + 0x14, &live, 4);  // cSPUISettings::mpLayout
    void* strip = live ? Method<void*>(g_at.layoutFind, live, kTabStrip, true) : nullptr;
    void* host = live ? Method<void*>(g_at.layoutFind, live, kTabHost, true) : nullptr;
    if (!strip || !host || nodeOffset < -64 || nodeOffset > 64) {
        Log("options: settings screen not as expected (layout %p, tab strip %p, panel host %p); no %s tab", live, strip,
            host, what);
        return false;
    }
    static bool dumped = false;
    int budget = dumped ? 0 : 60;
    if (!dumped)
        Log("options: the tab strip, once for reference:");
    DumpTree(strip, nodeOffset, 0, budget);

    // the tab button: a copy of the strip's lowest button, one step below it
    // (the copy comes from the game's lowest button: a tab of ours added before isn't in the layout copy)
    void* lowest = nullptr;
    void* model = nullptr;
    float lowTop = -1e9f, prevTop = -1e9f, modelTop = -1e9f;
    ForChildren(strip, nodeOffset, [&](void* w) {
        const wchar_t* caption = Text(w);  // visible buttons with a caption: the hidden capture button is neither
        if (!Button(w) || !(Virtual<uint32_t>(w, 10) & 1) || !caption || !*caption)
            return;
        float t = Area(w).top;
        if ((Virtual<uint32_t>(w, 7) & 0xffffff00u) != (kOurIds & 0xffffff00u) && t > modelTop) {
            modelTop = t;
            model = w;
        }
        if (t > lowTop) {
            prevTop = lowTop;
            lowTop = t;
            lowest = w;
        } else if (t > prevTop) {
            prevTop = t;
        }
    });
    if (!lowest || !model || prevTop < -1e8f) {
        Log("options: the tab strip has fewer than two buttons; no %s tab", what);
        return false;
    }
    void* gs = LoadCopy(live, static_cast<char*>(live) + 8, kSettingsLayoutParam);
    void* button = gs ? Method<void*>(g_at.layoutFind, gs, Virtual<uint32_t>(model, 7), true) : nullptr;
    if (!button || !MoveWindow(button, strip)) {
        Log("options: could not copy a tab button (layout copy %p, button %p); no %s tab", gs, button, what);
        return false;
    }
    float step = lowTop - prevTop;
    Rect b = Area(lowest);
    b.top += step;
    b.bottom += step;
    Virtual<void>(button, 20, buttonId);
    Virtual<void>(button, 21, panelId);
    SetArea(button, b);
    if (void* bi = Button(button))
        Virtual<void>(bi, 10, 4u, false);  // not selected
    Retitle(button, nodeOffset, title, 0);

    // the panel: a copy of the Graphics tab, hidden until its button is pressed
    void* pc = LoadCopy(live, gfxKey, kLayoutParam);
    void* root = pc ? Method<void*>(g_at.layoutFind, pc, gfxTabId, true) : nullptr;
    void* last = root ? Virtual<void*>(root, 60, kLastRow, true) : nullptr;
    void* qpanel = last ? Parent(last) : nullptr;
    if (!qpanel || !MoveWindow(root, host)) {
        Log("options: could not copy the Graphics tab for a panel (root %p, rows %p); no %s tab", root, qpanel, what);
        return false;
    }
    if (!dumped) {
        Log("options: the Graphics tab, once for reference:");
        budget = 60;
        DumpTree(root, nodeOffset, 0, budget);
        dumped = true;
    }
    Virtual<void>(root, 20, panelId);
    Rect h = Area(host);
    float width = h.right - h.left, height = h.bottom - h.top;
    SetArea(root, Rect{0, 0, width, height});
    SetFlagOn(root, 1, false);
    SetFlagOn(root, 2, false);
    Virtual<void>(root, 65, ui);  // AddProc: the settings screen sees our messages (and the hook takes them)
    Rect q = Area(qpanel);
    ForChildren(root, nodeOffset, [&](void* w) {
        if (w == qpanel)
            return;
        if (Area(w).bottom <= q.top + 1.0f)
            Retitle(w, nodeOffset, title, 0);
        else
            SetFlagOn(w, 1, false);
    });
    float firstTop = 1e9f;
    Rect templ{};
    ForChildren(qpanel, nodeOffset, [&](void* w) {
        bool row = false;
        ForChildren(w, nodeOffset, [&](void* c) { row = row || Button(c) != nullptr; });
        if (row && Area(w).top < firstTop) {
            firstTop = Area(w).top;
            templ = Area(w);
        }
        SetFlagOn(w, 1, false);
    });
    if (firstTop > 1e8f) {
        Log("options: the Graphics tab's quality panel has no rows; no %s tab", what);
        return false;
    }
    float margin = q.left > 4.0f ? q.left : 8.0f;
    q.bottom = height - margin;
    SetArea(qpanel, q);
    tab.live = live;
    tab.root = root;
    tab.rows = qpanel;
    tab.nodeOffset = nodeOffset;
    tab.firstTop = firstTop;
    tab.row = templ;
    tab.bottom = q.bottom - q.top - 4.0f;
    return true;
}

// Rows go to the front in reverse order: the first draws last, so an open list covers the rows below it (the
// rows' own window procedure brings one forward when the pointer reaches it).
void RowsToFront(const Tab& tab, uint32_t firstId, size_t count)
{
    for (size_t i = count; i-- > 0;)
        if (void* w = Virtual<void*>(tab.rows, 60, firstId + (uint32_t)i, false))
            Virtual<void>(tab.rows, 58, w);
    Virtual<void>(tab.root, 58, tab.rows);  // and the rows over the panel's other (hidden) windows
    Virtual<void>(tab.root, 36);  // Invalidate
}

// The Image quality tab: the native plugins' choices (graphics.dll's render scale, anti-aliasing and sharpening),
// applied as they are chosen. Low / Medium / High are the game's own words, from the quality panel's header.
constexpr uint32_t kImageButton = 0x52b05e20, kImagePanel = 0x52b05e21, kImageRow = 0x52b05e28;
void AddImageTab(void* ui, const void* gfxKey, uint32_t gfxTabId)
{
    const size_t movedMark = g_moved.size(), copiesMark = g_copiesUsed;
    std::string locale = GameLocale();
    const Words& words = WordsFor(locale);
    Tab tab;
    if (!AddTab(ui, gfxKey, gfxTabId, kImageButton, kImagePanel, words.tab, "Image quality", tab)) {
        GiveBack(movedMark, copiesMark);
        return;
    }
    g_imagePanel = tab.root;
    g_imageProc = ui;
    g_building = true;

    std::vector<std::pair<float, std::wstring>> header;
    ForChildren(tab.rows, tab.nodeOffset, [&](void* w) {
        const wchar_t* t = Text(w);
        if (t && *t && Area(w).bottom <= tab.firstTop)
            header.push_back({Area(w).left, t});
    });
    std::sort(header.begin(), header.end());
    std::vector<std::wstring> levels = {L"Low", L"Medium", L"High"};
    if (header.size() == 3)
        levels = {header[0].second, header[1].second, header[2].second};
    struct Row {
        uint32_t menu;
        std::wstring label;
        std::vector<std::wstring> items;
        int selected;
    };
    std::vector<Row> rows;
    const std::vector<PluginChoice>& choices = PluginChoices();
    for (size_t i = 0; i < choices.size() && i < kMaxChoices; ++i) {
        const PluginChoice& c = choices[i];
        if (g_screenMenu && i == BorderlessChoice())
            continue;  // a checkbox under the Graphics tab's Full Screen Mode instead
        Row r{kChoiceMenu + (uint32_t)i, Wide(c.label), {}, PluginChoiceItem(c)};
        for (size_t j = 0; j < c.items.size(); ++j) {
            const std::string& item = c.items[j];
            char text[128] = {};
            if (c.describe && c.describe(c.user, (int)j, text, sizeof text - 1))
                r.items.push_back(Wide(text));
            else  // "#low": the game's own word for the quality level
                r.items.push_back(item == "#low" ? levels[0] : item == "#medium" ? levels[1] : item == "#high" ? levels[2] : Wide(item));
        }
        rows.push_back(std::move(r));
    }
    if (choices.size() > kMaxChoices)
        Log("options: %zu plugin choices; the Image quality tab shows the first %zu", choices.size(), kMaxChoices);
    size_t made = 0;
    for (auto& r : rows) {
        Rect at{tab.row.left, tab.firstTop + kRowHeight * made, tab.row.right,
                tab.firstTop + kRowHeight * (made + 1)};
        if (at.bottom > tab.bottom || !AddMenuRow(tab.live, gfxKey, tab.nodeOffset, tab.rows, at, kImageRow + (uint32_t)made,
                                                  r.menu, r.label.c_str(), 0, r.items, r.selected)) {
            Log("options: could not add the %ls row", r.label.c_str());
            break;
        }
        ++made;
    }
    RowsToFront(tab, kImageRow, made);
    g_imageRows = tab.rows;
    g_building = false;
    Log("options: Image quality tab added (%zu plugin rows; language %s, using %s)", made, locale.c_str(), words.locale);
}

// A key row's drop-down: the key now, "Change...", and "Default: <the mod's key>" once the player chose another.
std::string KeyNow(const InstalledMod& m, const std::string& from)
{
    auto it = m.settings.keys.find(from);
    return it != m.settings.keys.end() ? it->second : from;
}
std::vector<std::wstring> KeyItems(const InstalledMod& m, const std::string& from)
{
    std::vector<std::wstring> items = {Wide(KeyNow(m, from)), g_modWords->change};
    if (KeyNow(m, from) != from)
        items.push_back(g_modWords->reset + Wide(from));
    return items;
}

void AddModsTab(void* ui, const void* gfxKey, uint32_t gfxTabId)
{
    g_modsMovedMark = g_moved.size();
    g_modsCopiesMark = g_copiesUsed;
    const ModWords& words = ModWordsFor(GameLocale());
    g_modWords = &words;
    Tab tab;
    if (!AddTab(ui, gfxKey, gfxTabId, kModsButton, kModsPanel, words.tab, "Mods", tab)) {
        RemoveModsTabOnly();
        return;
    }
    g_modsPanel = tab.root;
    g_modsProc = ui;
    g_building = true;
    void* live = tab.live;
    void* qpanel = tab.rows;
    int32_t nodeOffset = tab.nodeOffset;
    float firstTop = tab.firstTop;
    Rect templ = tab.row;
    int maxRows = (int)((tab.bottom - firstTop - kNoteExtra) / kRowHeight);
    if (maxRows > kMaxModRows)
        maxRows = kMaxModRows;

    // the rows: each mod, then its options; a note last
    g_tabMods = InstalledMods();
    std::vector<ModRow> rows;
    for (size_t i = 0; i < g_tabMods.size(); ++i) {
        rows.push_back({RowKind::Mod, i, 0});
        for (size_t j = 0; j < g_tabMods[i].manifest.options.size(); ++j)
            rows.push_back({RowKind::Option, i, j});
        for (const auto& [from, to] : g_tabMods[i].settings.keys) {  // not a refused binding of Ribosome's or a plugin's key
            std::string taken = from == to ? KeyTaken(g_tabMods[i].manifest.id, from, to) : "";
            if (taken.rfind("Ribosome's", 0) != 0 && taken.rfind("the plugin ", 0) != 0)
                rows.push_back({RowKind::Key, i, 0, from});
        }
    }
    size_t hidden = 0;
    if ((int)rows.size() + 1 > maxRows) {
        hidden = rows.size() + 1 - maxRows;
        rows.resize(maxRows - 1);
    }
    if (g_tabMods.empty() || hidden)  // changes apply at once, so the note only says "no mods" or what didn't fit
        rows.push_back({RowKind::Note});
    std::vector<void*> made;
    for (size_t i = 0; i < rows.size(); ++i) {
        const ModRow& r = rows[i];
        Rect at{templ.left, firstTop + kRowHeight * i, templ.right, firstTop + kRowHeight * (i + 1)};
        if (r.kind == RowKind::Note)  // room below the text: a full row's height cut its descenders off
            at.bottom += kNoteExtra;
        std::wstring label;
        std::vector<std::wstring> items;
        int selected = 0;
        float indent = 0;
        if (r.kind == RowKind::Mod) {
            const InstalledMod& m = g_tabMods[r.mod];
            label = Wide(m.manifest.name + " " + m.manifest.version);
            items = {words.on, words.off};
            selected = m.settings.enabled ? 0 : 1;
        } else if (r.kind == RowKind::Option) {
            const InstalledMod& m = g_tabMods[r.mod];
            const Option& o = m.manifest.options[r.option];
            label = Wide(o.label);
            indent = 16.0f;
            OptionValue v = CurrentValue(m, o);
            if (o.kind == "toggle") {
                items = {words.on, words.off};
                selected = v.on ? 0 : 1;
            } else {
                for (size_t k = 0; k < o.choices.size(); ++k) {
                    items.push_back(Wide(o.choices[k]));
                    if (o.choices[k] == v.choice)
                        selected = (int)k;
                }
            }
        } else if (r.kind == RowKind::Key) {
            label = std::wstring(words.key) + L" " + Wide(r.from);
            indent = 16.0f;
            items = KeyItems(g_tabMods[r.mod], r.from);
        } else {
            label = words.none;
            if (hidden) {
                wchar_t more[96];
                swprintf(more, 96, L"(+%u: settings.luau)", (unsigned)hidden);
                label = more;
            }
        }
        if (!AddModRow(live, gfxKey, nodeOffset, qpanel, at, (uint32_t)i, label, indent, items, selected)) {
            Log("options: could not add Mods row %u; the tab stops there", (unsigned)i);
            rows.resize(i);
            break;
        }
    }
    RowsToFront(tab, kModsRow, rows.size());
    g_modsRows = qpanel;
    g_modRows = rows;
    g_building = false;
    Log("options: Mods tab added (%u mod(s), %u row(s)%s)", (unsigned)g_tabMods.size(), (unsigned)rows.size(),
        hidden ? ", some left out: no room" : "");
}

// Only for messages whose source is a window: a button's state (0x18) or a drop-down selection. Other messages
// keep other things there (reading one as a window crashed the game).
bool InPanel(const Message* m, void* panel)
{
    if (!panel || !m || (m->type != 0x18 && m->type != kMenuSelection))
        return false;
    void* w = m->source;
    uint32_t vtbl = 0, fn = 0;
    if (!w || !ReadMem(reinterpret_cast<uintptr_t>(w), &vtbl, 4) || !ReadMem(vtbl + 4 * 4, &fn, 4) || !fn)
        return false;
    for (int guard = 0; w && guard < 32; ++guard, w = Parent(w))
        if (w == panel)
            return true;
    return false;
}

// A choice on the Image quality tab: applied now, and stored in ribosome.ini.
void ImageSelection(const Message* m, uint32_t pick)
{
    uint32_t menu = 0;
    for (void* w = m->source; w && w != g_imagePanel && !menu; w = Parent(w)) {
        uint32_t id = Virtual<uint32_t>(w, 7);
        if (id >= kChoiceMenu && id < kChoiceMenu + kMaxChoices)
            menu = id;
    }
    if (g_building || !menu)
        return;
    ChoosePluginChoice(menu - kChoiceMenu, (int)pick);
}

// A key row's new key: saved to settings.luau and the mod's hotkey moves to it at once (script.cpp), unless
// another binding has it.
void SetKey(size_t index, const std::string& keys)
{
    const ModRow& r = g_modRows[index];
    InstalledMod& mod = g_tabMods[r.mod];
    if (KeyNow(mod, r.from) == keys) {
        Log("options: Mods tab: %s, key %s set to %s (it already was)", mod.manifest.id.c_str(), r.from.c_str(),
            keys.c_str());
        return;
    }
    std::string taken = KeyTaken(mod.manifest.id, r.from, keys);
    if (!taken.empty()) {
        Log("options: Mods tab: %s is %s; %s's %s stays %s", keys.c_str(), taken.c_str(), mod.manifest.id.c_str(),
            r.from.c_str(), KeyNow(mod, r.from).c_str());
        return;
    }
    ModSettings s = mod.settings;
    s.keys[r.from] = keys;
    mod.settings = s;
    Log("options: Mods tab: %s, key %s set to %s", mod.manifest.id.c_str(), r.from.c_str(), keys.c_str());
    SaveModSettings(mod.manifest.id, s);
}

void ModsSelection(const Message* m, uint32_t pick)
{
    uint32_t index = ~0u;
    for (void* w = m->source; w && w != g_modsPanel; w = Parent(w)) {
        uint32_t id = Virtual<uint32_t>(w, 7);
        if (id >= kModsMenu && id < kModsMenu + kMaxModRows) {
            index = id - kModsMenu;
            break;
        }
    }
    if (g_building || index >= g_modRows.size())
        return;
    const ModRow& r = g_modRows[index];
    if (r.kind == RowKind::Note || r.mod >= g_tabMods.size())
        return;
    InstalledMod& mod = g_tabMods[r.mod];
    ModSettings s = mod.settings;
    std::string what, value;
    if (r.kind == RowKind::Key) {
        if (pick == 1) {
            StopCapture();
            g_capturing = index;
            g_captureFresh = true;
            PauseHotkeys(true);
            Log("options: Mods tab: waiting for %s's new key for %s (Escape: cancel)", mod.manifest.id.c_str(),
                r.from.c_str());
        } else if (pick == 2) {
            SetKey(index, r.from);
        }
        g_refill.push_back(index);
        return;
    }
    if (r.kind == RowKind::Mod) {
        if (pick > 1 || s.enabled == (pick == 0))
            return;
        s.enabled = pick == 0;
        what = "the mod";
        value = s.enabled ? "on" : "off";
    } else {
        const Option& o = mod.manifest.options[r.option];
        OptionValue v = DefaultValue(o);
        if (o.kind == "toggle") {
            if (pick > 1)
                return;
            v.on = pick == 0;
            value = v.on ? "on" : "off";
        } else {
            if (pick >= o.choices.size())
                return;
            v.choice = o.choices[pick];
            value = "\"" + v.choice + "\"";
        }
        if (v == CurrentValue(mod, o))
            return;
        s.values[o.id] = v;
        what = o.id;
    }
    mod.settings = s;
    Log("options: Mods tab: %s, %s set to %s", mod.manifest.id.c_str(), what.c_str(), value.c_str());
    SaveModSettings(mod.manifest.id, s);  // and applied at once (script.cpp)
}

using SettingsDoMessageFn = bool(__fastcall*)(void* self, void*, void* window, const void* msg);
SettingsDoMessageFn g_realSettingsDoMessage = nullptr;

bool __fastcall HookedSettingsDoMessage(void* self, void*, void* window, const void* msg)
{
    const Message* m = static_cast<const Message*>(msg);
    if (ScreenMenuMessage(m))
        return true;  // never the tab's: it would take the pick for a screen resolution
    if (InPanel(m, g_modsPanel)) {
        if (m->type == kMenuSelection)
            ModsSelection(m, m->unknown10);
        return true;  // never the tabs': the Graphics tab would take our drop-downs for its own
    }
    if (InPanel(m, g_imagePanel)) {
        if (m->type == kMenuSelection)
            ImageSelection(m, m->unknown10);
        return true;
    }
    return g_realSettingsDoMessage(self, nullptr, window, msg);
}

void __fastcall HookedInit(void* self, void*, const void* key, void* winProc, uint32_t id)
{
    g_realInit(self, nullptr, key, winProc, id);
    RemoveModsTab();  // tabs built twice without a shutdown in between
    AddScreenMenu(self, key);
    if (!PluginChoices().empty())  // the tab holds the plugins' choices: none, no tab
        AddImageTab(winProc, key, id);
    AddModsTab(winProc, key, id);
}

void __fastcall HookedShutdown(void* self, void*)
{
    RemoveModsTab();
    g_realShutdown(self, nullptr);
}

bool __fastcall HookedDoMessage(void* self, void*, void* window, const void* msg)
{
    const Message* m = static_cast<const Message*>(msg);
    if (InPanel(m, g_modsPanel) || InPanel(m, g_imagePanel))
        return true;  // ours (HookedSettingsDoMessage takes them first; this is a second guard)
    if (ScreenMenuMessage(m))
        return true;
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

void PollOptions()
{
    if (g_resume && g_capturing == ~size_t(0)) {
        g_resume = false;
        PauseHotkeys(false);
    }
    if (g_capturing != ~size_t(0) && g_capturing < g_modRows.size()) {
        bool front = GameInFront();
        auto held = [](int vk) { return KeyHeld(vk); };
        int pressed = 0;
        for (int vk = 1; vk < 256; ++vk) {
            bool down = held(vk);
            if (down && !g_held[vk] && !g_captureFresh && (vk == VK_ESCAPE || !KeyName(vk).empty()) && !pressed)
                pressed = vk;
            g_held[vk] = down;
        }
        g_captureFresh = false;
        if (pressed && front) {
            size_t index = g_capturing;
            StopCapture();
            if (pressed == VK_ESCAPE) {
                Log("options: Mods tab: no new key (Escape)");
            } else {
                std::string keys = std::string(held(VK_CONTROL) ? "Ctrl+" : "") + (held(VK_SHIFT) ? "Shift+" : "") +
                                   (held(VK_MENU) ? "Alt+" : "") + KeyName(pressed);
                SetKey(index, keys);
            }
            g_refill.push_back(index);
        }
    }
    if (g_refill.empty() || !g_modsRows)
        return;
    std::vector<size_t> refill;
    refill.swap(g_refill);
    g_building = true;  // the drop-downs' own selection messages aren't the player's
    for (size_t index : refill) {
        if (index >= g_modRows.size() || g_modRows[index].kind != RowKind::Key)
            continue;
        void* row = Virtual<void*>(g_modsRows, 60, kModsRow + (uint32_t)index, false);
        void* menuWin = row ? Virtual<void*>(row, 60, kModsMenu + (uint32_t)index, false) : nullptr;
        void* menu = menuWin ? Virtual<void*>(menuWin, 3, kMenuInterface) : nullptr;
        if (!menu) {
            Log("options: Mods tab: key row %u's drop-down not found", (unsigned)index);
            continue;
        }
        std::vector<std::wstring> items = index == g_capturing ? std::vector<std::wstring>{g_modWords->waiting}
                                                               : KeyItems(g_tabMods[g_modRows[index].mod],
                                                                          g_modRows[index].from);
        Method<void>(g_at.menuReset, menu);
        const uint32_t itemLayout[3] = {0xa10d844a, 0x510a95b, 0x40464100};
        for (size_t i = 0; i < items.size(); ++i) {
            void* item = Method<void*>(g_at.menuAddItem, menu, itemLayout, 0, items[i].c_str(), true);
            if (item && i == 0)
                Method<void>(g_at.menuSelect, menu, (void*)nullptr, item);
        }
        Virtual<void>(menuWin, 36);  // Invalidate
    }
    g_building = false;
}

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
    if (!HookFunction("ribosome (options)", "SP::cGraphicsTab::SaveSettings", nullptr,
                      reinterpret_cast<void*>(&HookedSaveSettings), reinterpret_cast<void**>(&g_realSaveSettings)))
        Log("options: cGraphicsTab::SaveSettings not hooked; Borderless Full Screen can't be saved");

    // the settings screen's DoMessage, for the Mods tab's drop-downs
    void** svtbl = reinterpret_cast<void**>(Live(g_at.settingsVtbl));
    void* sdo = nullptr;
    void* expected = reinterpret_cast<void*>(Live(g_at.settingsDoMessage));
    if (!ReadMem(reinterpret_cast<uintptr_t>(&svtbl[6]), &sdo, 4) || sdo != expected ||
        !VirtualProtect(&svtbl[6], sizeof(void*), PAGE_READWRITE, &old)) {
        Log("options: cSPUISettings::DoMessage is not where expected (%p, expected %p); the Mods tab's choices won't be "
            "saved", sdo, expected);
        return;
    }
    g_realSettingsDoMessage = reinterpret_cast<SettingsDoMessageFn>(sdo);
    svtbl[6] = reinterpret_cast<void*>(&HookedSettingsDoMessage);
    VirtualProtect(&svtbl[6], sizeof(void*), old, &old);
}

}  // namespace ribosome

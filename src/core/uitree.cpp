// The game's UI windows. For test drives: find a visible window by its text or ID and say where it is on the
// screen, or log every visible window. Drives click what they mean ("click ui Angel Pod") instead of a place at a
// time, so a slow load or a busy machine changes nothing but how long the step waits.
//
// The window tree belongs to the game's main thread: the drive's thread asks (UiFind, UiDump), and the search runs
// right after the next Present (ServeUiQuery, from d3dhooks.cpp's AfterPresent), where nothing else changes it.
// ui.message (ui.cpp), already on the game's thread, brings the notices' layer to the front (UiToFront).
//
// From the shipped code (Spore addresses; Galactic Adventures' functions come by name from data/functions.tsv):
//   SP::WindowManager 0x0067caa0: `mov eax, [0x015fcc4c]; ret`, the IWindowManager
//   IWindowManager vtable slot 1, GetMainWindow (EA::UTFWin::WindowMgr::GetMainWindow 0x00957f50): the root
//     IWindow (SPUIHelpers::GetMainWindowArea calls it so and reads the root's area)
//   IWindow vtable (EA::UTFWin::Window's, 0x014431f8): 7 GetId (+0x7c), 10 GetFlags (+0x28; 1 = visible),
//     13 the area as declared (+0x94), 14 the area after layout (+0x84), both in the parent's coordinates (the
//     screen's is the sum down the tree; the Sporepedia's titles have slot 13 inverted), 15 GetText, 58 ChildToFront,
//     51/52 the children's node list (the window is at node + the offset stored at 0x01440aec), 70 the class name
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cwctype>
#include <cstring>
#include <functional>
#include <string>

#include "core.h"

namespace ribosome {

namespace {

struct Rect {
    float left, top, right, bottom;
};
struct Node {
    Node* next;
};

template <class R, class... A> R Virtual(void* obj, int slot, A... args)
{
    void** vtbl = *static_cast<void***>(obj);
    return reinterpret_cast<R(__fastcall*)(void*, void*, A...)>(vtbl[slot])(obj, nullptr, args...);
}

uintptr_t g_windowManager = 0;  // live SP::WindowManager
uintptr_t g_nodeOffsetAt = 0;   // link-time address of the children's node offset, per build
int32_t g_nodeOffset = 0;
bool g_ready = false, g_tried = false;

bool Ready()
{
    if (!g_tried) {
        g_tried = true;
        uintptr_t offsetAt = g_nodeOffsetAt;
        uintptr_t wm = FindFunction("SP::WindowManager");
        if (offsetAt && wm && VerifyFunction("SP::WindowManager", wm) && ReadMem(Live(offsetAt), &g_nodeOffset, 4)) {
            g_windowManager = Live(wm);
            g_ready = true;
        } else {
            Log("drive: the game's window manager wasn't found in this build; ui steps can't run");
        }
    }
    return g_ready;
}

void* MainWindow()
{
    void* wm = reinterpret_cast<void*(__cdecl*)()>(g_windowManager)();
    return wm ? Virtual<void*>(wm, 1) : nullptr;
}

template <class F> void ForChildren(void* w, F f)
{
    Node* cur = nullptr;
    Node* end = nullptr;
    Virtual<void*>(w, 51, &cur);
    Virtual<void*>(w, 52, &end);
    for (int guard = 0; cur && cur != end && guard < 2000; ++guard) {
        f(reinterpret_cast<char*>(cur) + g_nodeOffset);
        cur = cur->next;
    }
}

// A window's text, with every kind of space (the Sporepedia's titles use no-break spaces) as one plain space,
// and none at either end: drives write what they see.
std::string TextOf(void* w)
{
    const wchar_t* t = Virtual<const wchar_t*>(w, 15);
    if (!t || !*t)
        return std::string();
    std::wstring plain;
    for (; *t; ++t) {
        bool space = iswspace(*t) || *t == 0x00a0 || *t == 0x202f || (*t >= 0x2000 && *t <= 0x200b) || *t == 0x3000;
        if (space) {
            if (!plain.empty() && plain.back() != L' ')
                plain += L' ';
        } else {
            plain += *t;
        }
    }
    while (!plain.empty() && plain.back() == L' ')
        plain.pop_back();
    return plain.empty() ? std::string() : Utf8(plain);
}

bool SameText(const std::string& a, const std::string& b)  // b: the drive's, also without spaces at the ends
{
    return a.size() == b.size() && _strnicmp(a.c_str(), b.c_str(), a.size()) == 0;
}

// The query the drive's thread is waiting on.
enum class Ask { none, find, dump, dumpAll };
CRITICAL_SECTION g_lock;
bool g_lockReady = false;
Ask g_ask = Ask::none;
std::string g_target;
int g_nth = 1;
bool g_found = false;
float g_x = 0, g_y = 0;  // the found window's centre, as fractions of the main window
float g_w = 0, g_h = 0;  // the main window's size in UI units (for offsets in units)
HANDLE g_answered = nullptr;
bool g_lastAnswered = true;  // whether the last question got an answer (a frame came)

// A window's area on the screen: its laid-out area (slot 14) is in its parent's coordinates, so add the ancestors'
// corners. (Slot 13 is the area as declared, before layout: anchored windows have it inverted or negative.)
Rect ScreenArea(void* w, float ox, float oy)
{
    Rect r = *Virtual<const Rect*>(w, 14);
    return {r.left + ox, r.top + oy, r.right + ox, r.bottom + oy};
}

int g_visited = 0;           // windows the last search looked at
std::string g_near;          // texts the last search saw that share a word with the target (for the log)

void Near(const std::string& text)
{
    if (text.empty() || g_near.size() > 400)
        return;
    std::string a = text, b = g_target;
    for (auto& c : a) c = char(tolower((unsigned char)c));
    for (auto& c : b) c = char(tolower((unsigned char)c));
    size_t sp = b.find(' ');
    if (a.find(b.substr(0, sp)) != std::string::npos) {
        g_near += (g_near.empty() ? "\"" : ", \"") + text + "\"";
    }
}

void Find(void* w, uint32_t id, bool byId, int& seen, int depth, float ox, float oy)
{
    if (g_found || depth > 40 || !(Virtual<uint32_t>(w, 10) & 1))
        return;  // hidden: so is everything inside it
    ++g_visited;
    if (!byId)
        Near(TextOf(w));
    Rect r = ScreenArea(w, ox, oy);
    if (byId ? Virtual<uint32_t>(w, 7) == id : SameText(TextOf(w), g_target)) {
        if (++seen == g_nth) {
            g_found = r.right > r.left && r.bottom > r.top;
            g_x = (r.left + r.right) / 2, g_y = (r.top + r.bottom) / 2;
            return;
        }
    }
    ForChildren(w, [&](void* c) { Find(c, id, byId, seen, depth + 1, r.left, r.top); });
}

void Dump(void* w, int depth, int& budget, float ox, float oy, bool all)
{
    bool visible = Virtual<uint32_t>(w, 10) & 1;
    if (budget <= 0 || depth > 40 || (!visible && !all))
        return;
    --budget;
    Rect r = ScreenArea(w, ox, oy);
    std::string t = TextOf(w);
    Log("drive: ui %*s%08x %.0f,%.0f-%.0f,%.0f%s%s%s%s", depth * 2, "", Virtual<uint32_t>(w, 7), r.left, r.top,
        r.right, r.bottom, visible ? "" : " hidden", t.empty() ? "" : " \"", t.c_str(), t.empty() ? "" : "\"");
    ForChildren(w, [&](void* c) { Dump(c, depth + 1, budget, r.left, r.top, all); });
}

bool Contains(void* w, uint32_t id, int depth)
{
    if (Virtual<uint32_t>(w, 7) == id)
        return true;
    bool found = false;
    if (depth < 12)
        ForChildren(w, [&](void* c) { found = found || Contains(c, id, depth + 1); });
    return found;
}

}  // namespace

// On the game's thread: the main window's child that holds a window with this ID goes in front of its siblings
// (IWindow slot 58, ChildToFront: the head of the children's list, which is drawn last). False when there is none.
bool UiToFront(uint32_t id)
{
    void* root = Ready() ? MainWindow() : nullptr;
    if (!root)
        return false;
    void* holder = nullptr;
    ForChildren(root, [&](void* c) {
        if (!holder && Contains(c, id, 0))
            holder = c;
    });
    if (holder)
        Virtual<void>(root, 58, holder);
    return holder != nullptr;
}

// On the game's thread: the window with this ID nearest `from`: in from's own subtree, else its parent's, and so on
// up to the main window (menus reuse IDs: the Play and Create menus' titles are both 0x05b82168). Null when none.
void* UiWindowNear(void* from, uint32_t id)
{
    void* found = nullptr;
    std::function<void(void*, int)> walk = [&](void* w, int depth) {
        if (found)
            return;
        if (Virtual<uint32_t>(w, 7) == id) {
            found = w;
            return;
        }
        if (depth < 40)
            ForChildren(w, [&](void* c) { walk(c, depth + 1); });
    };
    if (!Ready())
        return nullptr;
    for (void* w = from; w && !found; w = Virtual<void*>(w, 4))
        walk(w, 0);
    return found;
}

void ServeUiQuery()
{
    if (!g_lockReady)
        return;
    EnterCriticalSection(&g_lock);
    Ask ask = g_ask;
    g_ask = Ask::none;
    LeaveCriticalSection(&g_lock);
    if (ask == Ask::none)
        return;
    g_found = false;
    void* root = Ready() ? MainWindow() : nullptr;
    if (root && ask == Ask::find) {
        Rect whole = ScreenArea(root, 0, 0);
        bool byId = g_target.size() > 2 && g_target[0] == '0' && (g_target[1] == 'x' || g_target[1] == 'X');
        uint32_t id = byId ? strtoul(g_target.c_str(), nullptr, 16) : 0;
        int seen = 0;
        g_visited = 0;
        g_near.clear();
        Find(root, id, byId, seen, 0, 0, 0);
        float w = whole.right - whole.left, h = whole.bottom - whole.top;
        g_w = w, g_h = h;
        if (g_found && w > 0 && h > 0)
            g_x = (g_x - whole.left) / w, g_y = (g_y - whole.top) / h;
        else
            g_found = false;
    } else if (root) {
        int budget = 6000;
        Dump(root, 0, budget, 0, 0, ask == Ask::dumpAll);
    }
    SetEvent(g_answered);
}

// At startup, before the scripts run.
void StartUiTree(const GameBuild& build)
{
    g_nodeOffsetAt = strcmp(build.id, "ga-2024") == 0 ? 0x01440cb4 : strcmp(build.id, "spore-2024") == 0 ? 0x01440aec : 0;
    InitializeCriticalSection(&g_lock);
    g_answered = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_lockReady = true;
}

// On the drive's thread: asks the main thread, and waits for its answer (false when no frame came within 5 s).
bool UiAsk(int dump, const std::string& target, int nth, float& x, float& y)
{
    ResetEvent(g_answered);
    EnterCriticalSection(&g_lock);
    g_target = target;
    g_nth = nth;
    g_ask = dump == 2 ? Ask::dumpAll : dump ? Ask::dump : Ask::find;
    LeaveCriticalSection(&g_lock);
    g_lastAnswered = WaitForSingleObject(g_answered, 5000) == WAIT_OBJECT_0;
    if (!g_lastAnswered)
        return false;
    x = g_x, y = g_y;
    return dump || g_found;
}

// Whether the last question was answered: false when no frame came within 5 s (a search that "found nothing" then
// says nothing about the screen).
bool UiAnswered()
{
    return g_lastAnswered;
}

// After a search that failed: say what it saw.
void UiMissing(const std::string& target)
{
    Log("drive: \"%s\" not among the %d visible windows of the last search%s%s", target.c_str(), g_visited,
        g_near.empty() ? "" : "; texts like it: ", g_near.c_str());
}

// The main window's size in UI units, as of the last search.
void UiSize(float& w, float& h)
{
    w = g_w, h = g_h;
}

}  // namespace ribosome

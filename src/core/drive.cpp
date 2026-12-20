// Test drives: <home>\drive.txt, when it exists, steers the game from inside, one step per line, so a test can
// go from launch to the screen it needs without anyone at the keyboard. tools/drive.sh writes the file, starts
// the game on the test machine, and collects ribosome.log and the screenshots afterwards; players never have
// the file, and the game behaves as usual without it.
//
//   # a comment
//   timeout 120            how many seconds each later wait may take (120 to start with)
//   sleep 2.5              wait that long
//   wait mode <name|0xid>  until the game is in that app mode (appmode.cpp logs each switch as "app mode: ...")
//   wait log <text>        until a log line written since the previous step began contains the text
//   wait ui <text|0xID>    until a visible UI window has that text (any case) or window ID; "Play #2" is the
//                          second match, in the window tree's order
//   click ui <text|0xID>   wait as `wait ui` does, and until the window has stayed in one place for 0.5 s (it may
//                          slide in), then click its centre, wherever it is: drives that click what they mean
//                          don't depend on timing or the window's size
//   click ui <target> offset <dx> <dy>  the same, that many UI units (screen pixels) from the window's centre: for
//                          buttons drawn inside a window without one of their own
//   dismiss ui <text|0xID> [s]  click it whenever it appears (and has settled) until it hasn't for s seconds (5):
//                          popups that follow one another
//   wait gone <text|0xID>  until no visible UI window has that text or ID (a popup closed)
//   dump ui [all]          log every visible window (all: hidden ones too): ID, place on the screen, text, to
//                          write drives
//   dump player <hex size> log the player creature's memory (research: finding fields)
//   absent <text>          fails if a log line written since the drive began contains the text
//   move <fx> <fy>         put the mouse there: fractions of the game window's inside, 0.5 0.5 is the centre
//   click <fx> <fy>        move there and click the left button
//   click ... until <wait> click, then again every 3 s until the wait's condition holds (mode, log, ui or gone, as
//                          for wait): "click ui 0x053f06ee until ui Choose Your Diet"
//   press, release         hold the left button where the mouse is, or let it go; moves between them drag
//   wheel <notches>        turn the mouse wheel where the mouse is: positive away from the player (zooms in)
//   key <keys> [ms]        press and release keys as input.bind names them ("F9", "Ctrl+F9"), held ms (80)
//   type <text>            type the text's characters (ASCII), as into a text field; Enter is "key Enter"
//   shot <name>            save the screen as <home>\drive\<name>.png, and wait until it is written
//   quit                   save the mods' storage and end the game
//   ini <section> <key> <value>  set in ribosome.ini by tools/drive.sh before the game starts (skipped here)
//   capture <vertices>     record the bone matrices of each draw of a mesh with that many vertices to
//                          <home>\bones.bin, as [debug] bone_capture does from the start (d3dhooks.cpp)
//   play                   only as the first line: someone plays. The game keeps the real mouse and keyboard
//                          (under Wine too); the drive's own keys still count as held, so it can press what the
//                          player can't (F11 is a macOS shortcut)
//
// Live requests: after its steps, a drive keeps going. Each <home>\drive.request that appears (checked twice a
// second) is read, deleted and run, step by step as drive.txt is; a failed step there is logged ("drive: request
// FAILED ...") and doesn't end the game. A game started once can so be steered for the rest of its run.
//
// While a drive runs, the game opens nothing outside itself: a click that lands on one of its links (Register,
// spore.com pages) would start the machine's web browser, so ShellExecuteW is refused and logged.
//
// Each step is logged ("drive: 3/9 click 0.5 0.62"). A wait that runs out logs "drive: FAILED ...", saves the
// screen as <home>\drive\failed.png and ends the game; the last line is "drive: done" or "drive: FAILED ...", which tools/drive.sh waits for. Input goes through
// SendInput, as if from the mouse and keyboard, so the game must be the foreground window in the signed-in
// session (tools/drive.sh starts it there). Under Wine (tools/drive-cx.sh on a Mac) SendInput moves the real
// cursor of whoever sits at the machine, so there the steps post mouse and key messages to the game's window
// instead: nothing else on the screen is touched, and the window needn't be in front. Keys a drive holds count
// as held for Ribosome's own hotkeys (KeyHeld, GameInFront), and the game's own polling of the cursor and keys
// answers from the drive (PatchWineInput).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "core.h"

namespace ribosome {

namespace {

struct Step {
    int line;
    std::string text, verb, rest;
};

double g_timeout = 120;
uint64_t g_driveFrom = 0;  // the log's line count when the drive began
uint64_t g_stepFrom = 0;  // the log's line count when the previous step began (its click may log at once)

struct FindWindow {
    HWND best = nullptr;
    long area = 0;
};

BOOL CALLBACK EachWindow(HWND w, LPARAM p)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    RECT r;
    if (pid != GetCurrentProcessId() || !IsWindowVisible(w) || !GetClientRect(w, &r))
        return TRUE;
    wchar_t cls[32] = L"";
    GetClassNameW(w, cls, 32);
    if (!wcscmp(cls, L"RibosomeBackdrop"))  // graphics.dll's borderless black screen
        return TRUE;
    auto* f = reinterpret_cast<FindWindow*>(p);
    long area = (r.right - r.left) * (r.bottom - r.top);
    if (area > f->area)
        f->best = w, f->area = area;
    return TRUE;
}

HWND GameWindow()
{
    FindWindow f;
    EnumWindows(EachWindow, reinterpret_cast<LPARAM>(&f));
    return f.best;
}

bool OnWine()
{
    static const bool wine = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != nullptr;
    return wine;
}

volatile LONG g_held[256];       // keys a drive holds down
volatile LONG g_heldCount = 0;
HWND g_inputWindow = nullptr;    // where posted input goes (Wine)
LPARAM g_mouseAt = 0;            // the last posted mouse position, in client coordinates
volatile LONG g_mouseDown = 0;   // the drive's left button (Wine)

bool Until(const std::function<bool()>& done)
{
    DWORD start = GetTickCount();
    while (!done()) {
        if (GetTickCount() - start > g_timeout * 1000)
            return false;
        Sleep(100);
    }
    return true;
}

void Foreground(HWND w)
{
    if (GetForegroundWindow() != w) {
        SetForegroundWindow(w);
        Sleep(100);
        if (GetForegroundWindow() != w)
            Log("drive: the game is not the foreground window; input may go elsewhere");
    }
}

bool MoveTo(HWND w, double fx, double fy)
{
    RECT r;
    if (!GetClientRect(w, &r))
        return false;
    POINT p = {LONG(r.left + fx * (r.right - r.left)), LONG(r.top + fy * (r.bottom - r.top))};
    if (OnWine()) {
        g_inputWindow = w;
        WPARAM held = g_mouseDown ? MK_LBUTTON : 0;  // a drag
        PostMessageW(w, WM_MOUSEMOVE, held, MAKELPARAM(p.x - 2, p.y - 2));
        Sleep(30);
        g_mouseAt = MAKELPARAM(p.x, p.y);
        PostMessageW(w, WM_MOUSEMOVE, held, g_mouseAt);
        Sleep(150);
        return true;
    }
    ClientToScreen(w, &p);
    Foreground(w);
    // two moves, so the game sees motion onto the spot (rollovers)
    SetCursorPos(p.x - 2, p.y - 2);
    Sleep(30);
    SetCursorPos(p.x, p.y);
    INPUT in = {};
    in.type = INPUT_MOUSE;
    in.mi.dx = LONG((p.x - GetSystemMetrics(SM_XVIRTUALSCREEN)) * 65535.0 / (GetSystemMetrics(SM_CXVIRTUALSCREEN) - 1));
    in.mi.dy = LONG((p.y - GetSystemMetrics(SM_YVIRTUALSCREEN)) * 65535.0 / (GetSystemMetrics(SM_CYVIRTUALSCREEN) - 1));
    in.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
    SendInput(1, &in, sizeof in);
    Sleep(150);
    return true;
}

void Button(DWORD flag)
{
    if (OnWine() && g_inputWindow) {
        bool down = flag == MOUSEEVENTF_LEFTDOWN;
        InterlockedExchange(&g_mouseDown, down ? 1 : 0);
        PostMessageW(g_inputWindow, down ? WM_LBUTTONDOWN : WM_LBUTTONUP, down ? MK_LBUTTON : 0, g_mouseAt);
        return;
    }
    INPUT in = {};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = flag;
    SendInput(1, &in, sizeof in);
}

void KeyEvent(int vk, bool up)
{
    if (OnWine()) {
        if (vk > 0 && vk < 256 && (InterlockedExchange(&g_held[vk], up ? 0 : 1) != 0) == up)
            InterlockedExchangeAdd(&g_heldCount, up ? -1 : 1);
        HWND w = g_inputWindow ? g_inputWindow : GameWindow();
        UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
        LPARAM lp = 1 | (scan << 16) | (up ? (3u << 30) : 0);
        bool sys = g_held[VK_MENU] || vk == VK_MENU;
        if (w)
            PostMessageW(w, up ? (sys ? WM_SYSKEYUP : WM_KEYUP) : (sys ? WM_SYSKEYDOWN : WM_KEYDOWN), vk, lp);
        return;
    }
    INPUT in = {};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = (WORD)vk;
    in.ki.wScan = (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    in.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
    SendInput(1, &in, sizeof in);
}

void Quit()
{
    FlushStorage();
    Log("drive: quitting the game");
    TerminateProcess(GetCurrentProcess(), 0);
}

// "Angel Pod #2": the text (or 0xID) and which match, counting visible windows in tree order (1: the first).
void SplitTarget(const std::string& arg, std::string& target, int& nth)
{
    target = arg;
    nth = 1;
    size_t hash = arg.rfind(" #");
    if (hash != std::string::npos && hash + 2 < arg.size() && isdigit((unsigned char)arg[hash + 2])) {
        target = arg.substr(0, hash);
        nth = atoi(arg.c_str() + hash + 2);
    }
}

// What a `wait` (or a click's `until`) waits for: mode <name|0xid>, log <text>, ui <text|0xID>[ #n] (a visible
// window), or gone <text|0xID> (no such visible window).
struct Condition {
    std::string what;  // for messages: "app mode game", "a visible window \"Play\"", ...
    std::function<bool()> met;
};

bool ParseCondition(const std::string& text, Condition& c, std::string& why)
{
    std::istringstream in(text);
    std::string kind, arg;
    in >> kind;
    std::getline(in >> std::ws, arg);
    if (arg.empty())
        return why = "a wait needs mode, log or ui and what to wait for", false;
    if (kind == "mode") {
        c.what = "app mode " + arg;
        c.met = [arg] {
            unsigned now = CurrentAppMode();
            return AppModeSwitches() > 0 && (AppModeName(now) == arg || strtoul(arg.c_str(), nullptr, 16) == now);
        };
        return true;
    }
    if (kind == "log") {
        c.what = "a log line with \"" + arg + "\"";
        c.met = [arg] { return LogHasSince(g_stepFrom, arg.c_str()); };
        return true;
    }
    if (kind == "ui") {
        std::string target;
        int nth = 1;
        SplitTarget(arg, target, nth);
        c.what = "a visible window \"" + arg + "\"";
        c.met = [target, nth] {
            float x, y;
            return UiAsk(0, target, nth, x, y);
        };
        return true;
    }
    if (kind == "gone") {  // gone <text|0xID>: no visible window like that (a popup closed)
        std::string target;
        int nth = 1;
        SplitTarget(arg, target, nth);
        c.what = "the window \"" + arg + "\" closing";
        c.met = [target, nth] {
            float x, y;
            return !UiAsk(0, target, nth, x, y) && UiAnswered();
        };
        return true;
    }
    return why = "a wait takes mode, log, ui or gone", false;
}

// Runs one step; false (and `why`) when it fails.
bool Run(const Step& s, std::string& why)
{
    std::istringstream in(s.rest);
    if (s.verb == "ini")
        return true;
    if (s.verb == "timeout") {
        if (!(in >> g_timeout) || g_timeout <= 0)
            return why = "timeout needs a number of seconds", false;
        return true;
    }
    if (s.verb == "sleep") {
        double sec = 0;
        if (!(in >> sec) || sec < 0)
            return why = "sleep needs a number of seconds", false;
        Sleep(DWORD(sec * 1000));
        return true;
    }
    if (s.verb == "wait") {
        Condition c;
        if (!ParseCondition(s.rest, c, why))
            return false;
        if (Until([&] { return c.met(); }))
            return true;
        if (s.rest.rfind("ui ", 0) == 0) {
            std::string target;
            int nth = 1;
            SplitTarget(s.rest.substr(3), target, nth);
            UiMissing(target);
        }
        return why = c.what + " didn't come within the timeout", false;
    }
    if (s.verb == "dump" && (s.rest == "ui" || s.rest == "ui all")) {
        float x, y;
        return UiAsk(s.rest == "ui" ? 1 : 2, "", 1, x, y) || (why = "no frame came to list the windows", false);
    }
    if (s.verb == "dump") {  // dump player <bytes>: research, the player creature's memory as hex and floats
        std::string what;
        unsigned size = 0;
        in >> what >> std::hex >> size;
        uintptr_t base = what == "player" ? PlayerCreature() : 0;
        if (!base || !size || size > 0x4000)
            return why = "dump player <hex size>: no player creature, or a bad size", false;
        uintptr_t combatant = PlayerCombatant(), cvt = 0, ownerFn = 0, owner = 0, ovt = 0;
        if (ReadMem(combatant, &cvt, 4) && ReadMem(cvt + 0x0c, &ownerFn, 4) && ownerFn)
            owner = reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t, void*)>(ownerFn)(combatant, nullptr);
        ReadMem(owner, &ovt, 4);
        Log("drive: dump of the player creature at %p, 0x%x bytes; its combatant %p (vtable %p) has the owner %p "
            "(vtable %p); the game is at %p (linked at 0x400000)", (void*)base, size, (void*)combatant, (void*)cvt,
            (void*)owner, (void*)ovt, (void*)GetModuleHandleW(nullptr));
        for (unsigned off = 0; off < size; off += 16) {
            uint32_t v[4] = {};
            ReadMem(base + off, v, sizeof v);
            float f[4];
            memcpy(f, v, sizeof f);
            Log("drive: +%04x  %08x %08x %08x %08x  %g %g %g %g", off, v[0], v[1], v[2], v[3], f[0], f[1], f[2], f[3]);
        }
        return true;
    }
    if (s.verb == "absent") {
        std::string text;
        std::getline(in >> std::ws, text);
        if (text.empty())
            return why = "absent needs text", false;
        if (LogHasSince(g_driveFrom, text.c_str()))
            return why = "a log line has \"" + text + "\"", false;
        return true;
    }
    if (s.verb == "dismiss" && s.rest.rfind("ui ", 0) == 0) {
        // dismiss ui <text|0xID> [seconds]: click it each time it appears (popups that follow one another) until it
        // hasn't appeared for that long (5 s)
        std::string arg = s.rest.substr(3), target;
        double quiet = 5;
        size_t sp = arg.rfind(' ');
        if (sp != std::string::npos && arg.find_first_not_of("0123456789.", sp + 1) == std::string::npos) {
            quiet = atof(arg.c_str() + sp + 1);
            arg = arg.substr(0, sp);
        }
        int nth = 1, clicks = 0;
        SplitTarget(arg, target, nth);
        DWORD start = GetTickCount();
        for (;;) {
            float x = 0, y = 0, px = -1, py = -1;
            DWORD seen = GetTickCount(), since = 0;
            bool found = false;
            while (GetTickCount() - seen < quiet * 1000) {  // wait for it, settled, or for the quiet time to pass
                if (UiAsk(0, target, nth, x, y)) {
                    seen = GetTickCount();
                    if (fabsf(x - px) > 0.001f || fabsf(y - py) > 0.001f)
                        px = x, py = y, since = GetTickCount();
                    if (GetTickCount() - since >= 500) {
                        found = true;
                        break;
                    }
                }
                Sleep(100);
            }
            if (!found) {
                Log("drive: dismissed \"%s\" %d time%s", target.c_str(), clicks, clicks == 1 ? "" : "s");
                return true;
            }
            if (GetTickCount() - start > g_timeout * 1000)
                return why = "\"" + arg + "\" kept coming back for the whole timeout", false;
            HWND w = GameWindow();
            if (!w || !MoveTo(w, x, y))
                return why = "no game window", false;
            Button(MOUSEEVENTF_LEFTDOWN);
            Sleep(60);
            Button(MOUSEEVENTF_LEFTUP);
            ++clicks;
            Sleep(500);
        }
    }
    if (s.verb == "click") {
        // click <fx> <fy> | click ui <text|0xID>[ #n][ offset <dx> <dy>], then optionally until <condition>: click
        // again every 3 s until it holds (a button that slides in, a load that eats the first click)
        std::string arg = s.rest;
        Condition until;
        size_t u = arg.find(" until ");
        if (u != std::string::npos) {
            if (!ParseCondition(arg.substr(u + 7), until, why))
                return false;
            arg = arg.substr(0, u);
        }
        bool byUi = arg.rfind("ui ", 0) == 0;
        std::string target;
        int nth = 1;
        double dx = 0, dy = 0, fx = -1, fy = -1;  // offset <dx> <dy>: UI units (screen pixels) from the centre
        if (byUi) {
            arg = arg.substr(3);
            size_t off = arg.rfind(" offset ");
            if (off != std::string::npos) {
                std::istringstream o(arg.substr(off + 8));
                if (!(o >> dx >> dy))
                    return why = "offset needs two numbers (UI units from the window's centre)", false;
                arg = arg.substr(0, off);
            }
            SplitTarget(arg, target, nth);
        } else {
            std::istringstream o(arg);
            if (!(o >> fx >> fy) || fx < 0 || fx > 1 || fy < 0 || fy > 1)
                return why = "click needs two fractions between 0 and 1, or ui <text|0xID>", false;
        }
        DWORD start = GetTickCount();
        for (;;) {
            float x = float(fx), y = float(fy);
            if (byUi) {
                // Found, and in the same place for half a second: windows slide in and lists lay themselves out
                // after they appear, and a click before they settle lands beside them.
                bool done = false;  // the click before this one worked after all (a slow load)
                float px = -1, py = -1;
                DWORD since = 0;
                bool ok = Until([&] {
                    if ((done = !until.what.empty() && until.met()))
                        return true;
                    if (!UiAsk(0, target, nth, x, y))
                        return px = -1, false;
                    if (fabsf(x - px) > 0.001f || fabsf(y - py) > 0.001f)
                        px = x, py = y, since = GetTickCount();
                    return GetTickCount() - since >= 500;
                });
                if (!ok)
                    return UiMissing(target), why = "no visible window \"" + arg + "\" within the timeout", false;
                if (done)
                    return true;
                float uw = 0, uh = 0;
                UiSize(uw, uh);
                if (uw > 0 && uh > 0)
                    x += float(dx / uw), y += float(dy / uh);
            }
            HWND w = GameWindow();
            if (!w || !MoveTo(w, x, y))
                return why = "no game window", false;
            if (byUi)
                Log("drive: clicking \"%s\" at %.3f %.3f", target.c_str(), x, y);
            Button(MOUSEEVENTF_LEFTDOWN);
            Sleep(60);
            Button(MOUSEEVENTF_LEFTUP);
            Sleep(100);
            if (until.what.empty())
                return true;
            for (int i = 0; i < 30; ++i) {
                if (until.met())
                    return true;
                Sleep(100);
            }
            if (GetTickCount() - start > g_timeout * 1000)
                return why = until.what + " didn't come after clicking, within the timeout", false;
            if (until.met())  // it came while the click's wait above was ending
                return true;
            Log("drive: %s not yet; clicking again", until.what.c_str());
        }
    }
    if (s.verb == "move") {
        double fx = -1, fy = -1;
        if (!(in >> fx >> fy) || fx < 0 || fx > 1 || fy < 0 || fy > 1)
            return why = s.verb + " needs two fractions between 0 and 1", false;
        HWND w = GameWindow();
        if (!w || !MoveTo(w, fx, fy))
            return why = "no game window", false;
        return true;
    }
    if (s.verb == "drag") {  // drag <fx> <fy> <tx> <ty>: press at the first point, move to the second, release
        double fx = -1, fy = -1, tx = -1, ty = -1;
        if (!(in >> fx >> fy >> tx >> ty) || fx < 0 || fx > 1 || fy < 0 || fy > 1 || tx < 0 || tx > 1 || ty < 0 || ty > 1)
            return why = s.verb + " needs four fractions between 0 and 1", false;
        HWND w = GameWindow();
        if (!w || !MoveTo(w, fx, fy))
            return why = "no game window", false;
        Button(MOUSEEVENTF_LEFTDOWN);
        Sleep(200);
        for (int i = 1; i <= 12; ++i) {  // over a few frames: a placed part starts moving only once the game sees it
            MoveTo(w, fx + (tx - fx) * i / 12, fy + (ty - fy) * i / 12);
            Sleep(30);
        }
        Sleep(200);
        Button(MOUSEEVENTF_LEFTUP);
        Sleep(100);
        return true;
    }
    if (s.verb == "press" || s.verb == "release") {  // hold the left button, or let it go: `move` between them drags
        Button(s.verb == "press" ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP);
        Sleep(200);
        return true;
    }
    if (s.verb == "wheel") {
        int notches = 0;
        if (!(in >> notches) || notches == 0 || notches < -50 || notches > 50)
            return why = s.verb + " needs a number of notches, -50 to 50, not 0", false;
        HWND w = GameWindow();
        if (!w)
            return why = "no game window", false;
        if (!OnWine())
            Foreground(w);
        for (int i = 0; i < (notches < 0 ? -notches : notches); ++i) {
            int delta = notches < 0 ? -WHEEL_DELTA : WHEEL_DELTA;
            if (OnWine()) {
                POINT p = {short(LOWORD(g_mouseAt)), short(HIWORD(g_mouseAt))};
                ClientToScreen(w, &p);
                PostMessageW(w, WM_MOUSEWHEEL, MAKEWPARAM(0, delta), MAKELPARAM(p.x, p.y));
            } else {
                INPUT in = {};
                in.type = INPUT_MOUSE;
                in.mi.dwFlags = MOUSEEVENTF_WHEEL;
                in.mi.mouseData = DWORD(delta);
                SendInput(1, &in, sizeof in);
            }
            Sleep(120);
        }
        return true;
    }
    if (s.verb == "key") {
        std::string keys;
        int hold = 80;
        in >> keys >> hold;
        KeyCombo k;
        std::string error;
        if (!ParseKeyName(keys, k, error))
            return why = error, false;
        HWND w = GameWindow();
        if (w && !OnWine())
            Foreground(w);
        g_inputWindow = w;
        if (k.ctrl)
            KeyEvent(VK_CONTROL, false);
        if (k.shift)
            KeyEvent(VK_SHIFT, false);
        if (k.alt)
            KeyEvent(VK_MENU, false);
        KeyEvent(k.vk, false);
        Sleep(hold);
        KeyEvent(k.vk, true);
        if (k.alt)
            KeyEvent(VK_MENU, true);
        if (k.shift)
            KeyEvent(VK_SHIFT, true);
        if (k.ctrl)
            KeyEvent(VK_CONTROL, true);
        Sleep(100);
        return true;
    }
    if (s.verb == "type") {  // type <text>: characters, as typed into a text field (the cheat console)
        HWND w = GameWindow();
        if (!w)
            return why = "no game window", false;
        if (!OnWine())
            Foreground(w);
        g_inputWindow = w;
        for (unsigned char c : s.rest) {
            if (OnWine()) {
                PostMessageW(w, WM_CHAR, c, 1);
            } else {
                INPUT in[2] = {};
                in[0].type = in[1].type = INPUT_KEYBOARD;
                in[0].ki.wScan = in[1].ki.wScan = c;
                in[0].ki.dwFlags = KEYEVENTF_UNICODE;
                in[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
                SendInput(2, in, sizeof in[0]);
            }
            Sleep(40);
        }
        Sleep(100);
        return true;
    }
    if (s.verb == "shot") {
        std::string name;
        in >> name;
        if (name.empty() || name.find_first_of("\\/:*?\"<>|") != std::string::npos)
            return why = "shot needs a plain file name", false;
        std::wstring dir = HomeDir() + L"drive";
        CreateDirectoryW(dir.c_str(), nullptr);
        int before = ShotsSaved();
        RequestScreenshot(dir + L"\\" + std::wstring(name.begin(), name.end()) + L".png");
        bool ok = Until([&] { return ShotsSaved() > before; });
        return ok || (why = "the screenshot wasn't saved within the timeout", false);
    }
    if (s.verb == "capture") {
        unsigned vertices = unsigned(strtoul(s.rest.c_str(), nullptr, 10));
        if (!vertices)
            return why = "capture needs a vertex count", false;
        return StartBoneCapture(vertices) || (why = "the device isn't hooked yet", false);
    }
    if (s.verb == "quit") {
        Log("drive: done");
        Quit();
        return true;
    }
    return why = "unknown step \"" + s.verb + "\"", false;
}

void ParseSteps(std::istream& f, std::vector<Step>& out)
{
    std::string line;
    int number = 0;
    while (std::getline(f, line)) {
        ++number;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos || line[start] == '#')
            continue;
        line = line.substr(start);
        Step s{number, line, "", ""};
        size_t space = line.find(' ');
        s.verb = line.substr(0, space);
        s.rest = space == std::string::npos ? "" : line.substr(space + 1);
        out.push_back(s);
    }
}

DWORD WINAPI Drive(void* p)
{
    std::vector<Step>* steps = static_cast<std::vector<Step>*>(p);
    while (!GameWindow() || !Renderer())
        Sleep(250);
    g_driveFrom = g_stepFrom = LogLineCount();
    for (size_t i = 0; i < steps->size(); ++i) {
        const Step& s = (*steps)[i];
        uint64_t began = LogLineCount();
        Log("drive: %u/%u %s", unsigned(i + 1), unsigned(steps->size()), s.text.c_str());
        std::string why;
        bool ok = Run(s, why);
        if (!ok) {
            Log("drive: FAILED at line %d (%s): %s", s.line, s.text.c_str(), why.c_str());
            g_timeout = 10;  // the screen as it was, for whoever reads the log
            std::string ignored;
            Run(Step{s.line, "shot failed", "shot", "failed"}, ignored);
            Quit();
            return 0;
        }
        g_stepFrom = began;
    }
    Log("drive: done");
    delete steps;
    // live requests, for the rest of the game's run
    std::wstring request = HomeDir() + L"drive.request";
    for (;;) {
        Sleep(500);
        if (GetFileAttributesW(request.c_str()) == INVALID_FILE_ATTRIBUTES)
            continue;
        Sleep(100);  // let whoever writes it finish
        std::vector<Step> more;
        {
            std::ifstream f(request.c_str());
            ParseSteps(f, more);
        }
        DeleteFileW(request.c_str());
        Log("drive: request of %u steps", unsigned(more.size()));
        g_stepFrom = LogLineCount();
        for (size_t i = 0; i < more.size(); ++i) {
            const Step& s = more[i];
            uint64_t began = LogLineCount();
            Log("drive: request %u/%u %s", unsigned(i + 1), unsigned(more.size()), s.text.c_str());
            std::string why;
            if (!Run(s, why)) {
                Log("drive: request FAILED at line %d (%s): %s", s.line, s.text.c_str(), why.c_str());
                break;
            }
            g_stepFrom = began;
        }
        Log("drive: request done");
    }
}

}  // namespace

// A drive under Wine sees only its own keys: there GetAsyncKeyState reads the Mac's keyboard, so a key someone
// holds in another app (Option comes through as Alt) would change which hotkeys match.
bool g_ownKeysOnly = false;

bool KeyHeld(int vk)
{
    bool driven = vk > 0 && vk < 256 && g_held[vk];
    return g_ownKeysOnly ? driven : (GetAsyncKeyState(vk) & 0x8000) != 0 || driven;
}

bool GameInFront()
{
    if (InterlockedCompareExchange(&g_heldCount, 0, 0) > 0)
        return true;  // a test drive is pressing keys in the game's window
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

// Under Wine the game also reads the mouse and keys by polling, not only from messages: the galaxy screen picks
// stars with GetCursorPos, and buttons and keys can be read with GetAsyncKeyState / GetKeyState. A drive there
// patches the game's imports of these, so they answer from the drive's posted input (its cursor, its held keys
// and button), says the game is the active window, and keeps the game's own SetCursorPos (camera drags) off
// the Mac's real cursor. Only for a drive under Wine: players never have drive.txt.
using GetCursorPosFn = BOOL(WINAPI*)(LPPOINT);
using KeyStateFn = SHORT(WINAPI*)(int);
using SetCursorPosFn = BOOL(WINAPI*)(int, int);
using WindowFn = HWND(WINAPI*)();
GetCursorPosFn g_getCursorPos;
KeyStateFn g_getAsyncKeyState, g_getKeyState;

bool DriveHolds(int vk)
{
    if (vk == VK_LBUTTON)
        return g_mouseDown != 0;
    return vk > 0 && vk < 256 && g_held[vk];
}

BOOL WINAPI DriveGetCursorPos(LPPOINT p)
{
    if (!p || !g_inputWindow)
        return g_getCursorPos(p);
    p->x = GET_X_LPARAM(g_mouseAt);
    p->y = GET_Y_LPARAM(g_mouseAt);
    ClientToScreen(g_inputWindow, p);
    return TRUE;
}

SHORT WINAPI DriveGetAsyncKeyState(int vk)
{
    return DriveHolds(vk) ? SHORT(0x8000) : g_getAsyncKeyState(vk);
}

SHORT WINAPI DriveGetKeyState(int vk)
{
    return DriveHolds(vk) ? SHORT(0x8000) : g_getKeyState(vk);
}

BOOL WINAPI DriveSetCursorPos(int, int)
{
    return TRUE;
}

HWND WINAPI DriveActiveWindow()
{
    return g_inputWindow ? g_inputWindow : GameWindow();
}

// Replace the exe's import of dll!name with fn; returns the original, or nullptr if it doesn't import it.
void* PatchImport(const char* dll, const char* name, void* fn)
{
    auto* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress)
        return nullptr;
    for (auto* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); d->Name; ++d) {
        if (lstrcmpiA(reinterpret_cast<const char*>(base + d->Name), dll) != 0 || !d->OriginalFirstThunk)
            continue;
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk);
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))
                continue;
            auto* by = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (strcmp(reinterpret_cast<const char*>(by->Name), name) != 0)
                continue;
            DWORD old;
            if (!VirtualProtect(&slots->u1.Function, sizeof slots->u1.Function, PAGE_READWRITE, &old))
                return nullptr;
            void* was = reinterpret_cast<void*>(slots->u1.Function);
            slots->u1.Function = reinterpret_cast<ULONG_PTR>(fn);
            VirtualProtect(&slots->u1.Function, sizeof slots->u1.Function, old, &old);
            return was;
        }
    }
    return nullptr;
}

void* PatchUser32Import(const char* name, void* fn)
{
    return PatchImport("user32.dll", name, fn);
}

// A drive clicks buttons by their place and ID, and a click that lands somewhere unexpected can hit one of the
// game's links (Register, the Sporepedia's pages on spore.com), which open a web browser on the machine. While a
// drive runs, the game opens nothing outside itself: ShellExecuteW is refused and logged.
HINSTANCE WINAPI DriveShellExecuteW(HWND, LPCWSTR, LPCWSTR file, LPCWSTR params, LPCWSTR, INT)
{
    char what[512];
    WideCharToMultiByte(CP_UTF8, 0, file ? file : L"", -1, what, sizeof what, nullptr, nullptr);
    char args[256];
    WideCharToMultiByte(CP_UTF8, 0, params ? params : L"", -1, args, sizeof args, nullptr, nullptr);
    Log("drive: refused to open \"%s\"%s%s: a drive opens nothing outside the game", what, *args ? " " : "", args);
    return reinterpret_cast<HINSTANCE>(5);  // SE_ERR_ACCESSDENIED
}

void PatchWineInput()
{
    int n = 0;
    auto patch = [&n](const char* name, void* fn) {
        void* was = PatchUser32Import(name, fn);
        n += was != nullptr;
        return was;
    };
    g_getCursorPos = reinterpret_cast<GetCursorPosFn>(patch("GetCursorPos", reinterpret_cast<void*>(DriveGetCursorPos)));
    g_getAsyncKeyState =
        reinterpret_cast<KeyStateFn>(patch("GetAsyncKeyState", reinterpret_cast<void*>(DriveGetAsyncKeyState)));
    g_getKeyState = reinterpret_cast<KeyStateFn>(patch("GetKeyState", reinterpret_cast<void*>(DriveGetKeyState)));
    patch("SetCursorPos", reinterpret_cast<void*>(DriveSetCursorPos));
    patch("GetForegroundWindow", reinterpret_cast<void*>(DriveActiveWindow));
    patch("GetActiveWindow", reinterpret_cast<void*>(DriveActiveWindow));
    if (!g_getCursorPos) g_getCursorPos = GetCursorPos;
    if (!g_getAsyncKeyState) g_getAsyncKeyState = GetAsyncKeyState;
    if (!g_getKeyState) g_getKeyState = GetKeyState;
    Log("drive: under Wine; %d of the game's cursor, key and window imports answer from the drive", n);
}

// Under Wine, GetAsyncKeyState reads the Mac's whole keyboard, and a modifier can stay "held" there long after it
// was let go (Command or Option, which arrive as Alt, down when focus left the game). Spore builds its input
// modifiers from it (0x008d2db0: Shift 1, Ctrl 2, Alt 4, Windows 0x10), and in its editors Alt is the copy key: a
// stuck Alt makes every drag copy the part, so parts can't be moved or removed. For every player under Wine, the
// game's asks about modifiers answer from its own key messages (GetKeyState, the state of the keys its window
// received), so only a modifier pressed in the game counts.
KeyStateFn g_realAsyncKeyState;
SHORT WINAPI GameModifierState(int vk)
{
    switch (vk) {
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
    case VK_MENU: case VK_LMENU: case VK_RMENU: case VK_LWIN: case VK_RWIN:
        return SHORT(GetKeyState(vk) & 0x8000);
    default:
        return g_realAsyncKeyState(vk);
    }
}

void FixWineModifiers()
{
    if (!OnWine())
        return;
    g_realAsyncKeyState = reinterpret_cast<KeyStateFn>(PatchUser32Import("GetAsyncKeyState", reinterpret_cast<void*>(GameModifierState)));
    if (!g_realAsyncKeyState) {
        g_realAsyncKeyState = GetAsyncKeyState;
        Log("input: the game doesn't import GetAsyncKeyState; modifiers left as Wine reports them");
    } else
        Log("input: under Wine, Shift, Ctrl, Alt and Windows count only when pressed in the game");
}

void StartDrive(const GameBuild& build)
{
    std::ifstream f((HomeDir() + L"drive.txt").c_str());
    if (!f)
        return;
    auto* steps = new std::vector<Step>;
    ParseSteps(f, *steps);
    bool play = !steps->empty() && (*steps)[0].verb == "play";
    if (play)
        steps->erase(steps->begin());
    Log("drive: %u steps from drive.txt%s", unsigned(steps->size()), play ? "; someone plays" : "");
    if (!PatchImport("shell32.dll", "ShellExecuteW", reinterpret_cast<void*>(DriveShellExecuteW)))
        Log("drive: the game doesn't import ShellExecuteW; links it opens aren't blocked");
    if (OnWine()) {
        if (play) {
            // the real keys stay, and the drive's count as held too; the mouse is the player's
            g_getAsyncKeyState = reinterpret_cast<KeyStateFn>(
                PatchUser32Import("GetAsyncKeyState", reinterpret_cast<void*>(DriveGetAsyncKeyState)));
            g_getKeyState =
                reinterpret_cast<KeyStateFn>(PatchUser32Import("GetKeyState", reinterpret_cast<void*>(DriveGetKeyState)));
            if (!g_getAsyncKeyState) g_getAsyncKeyState = GetAsyncKeyState;
            if (!g_getKeyState) g_getKeyState = GetKeyState;
        } else {
            PatchWineInput();
            g_ownKeysOnly = true;
        }
    }
    HANDLE t = CreateThread(nullptr, 0, Drive, steps, 0, nullptr);
    if (t)
        CloseHandle(t);
}

}  // namespace ribosome

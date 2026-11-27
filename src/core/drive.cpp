// Test drives: <home>\drive.txt, when it exists, steers the game from inside, one step per line, so a test can
// go from launch to the screen it needs without anyone at the keyboard. tools/drive.sh writes the file, starts
// the game on the test machine, and collects ribosome.log and the screenshots afterwards; players never have
// the file, and the game behaves as usual without it.
//
//   # a comment
//   timeout 120            how many seconds each later wait may take (120 to start with)
//   sleep 2.5              wait that long
//   wait mode <name|0xid>  until the game is in that app mode (appmode.cpp logs each switch as "app mode: ...")
//   wait log <text>        until a log line written after the previous step contains the text
//   move <fx> <fy>         put the mouse there: fractions of the game window's inside, 0.5 0.5 is the centre
//   click <fx> <fy>        move there and click the left button
//   key <keys> [ms]        press and release keys as input.bind names them ("F9", "Ctrl+F9"), held ms (80)
//   shot <name>            save the screen as <home>\drive\<name>.png, and wait until it is written
//   quit                   save the mods' storage and end the game
//   ini <section> <key> <value>  set in ribosome.ini by tools/drive.sh before the game starts (skipped here)
//
// Each step is logged ("drive: 3/9 click 0.5 0.62"). A wait that runs out logs "drive: FAILED ..." and ends the
// game; the last line is "drive: done" or "drive: FAILED ...", which tools/drive.sh waits for. Input goes through
// SendInput, as if from the mouse and keyboard, so the game must be the foreground window in the signed-in
// session (tools/drive.sh starts it there).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstdlib>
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
uint64_t g_stepFrom = 0;  // the log's line count when the previous step ended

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
    INPUT in = {};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = flag;
    SendInput(1, &in, sizeof in);
}

void KeyEvent(int vk, bool up)
{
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
        std::string what, arg;
        in >> what;
        std::getline(in >> std::ws, arg);
        if (what == "mode") {
            if (arg.empty())
                return why = "wait mode needs a mode", false;
            bool ok = Until([&] {
                unsigned now = CurrentAppMode();
                return AppModeSwitches() > 0 && (AppModeName(now) == arg || strtoul(arg.c_str(), nullptr, 16) == now);
            });
            return ok || (why = "app mode " + arg + " didn't come within the timeout", false);
        }
        if (what == "log") {
            if (arg.empty())
                return why = "wait log needs text", false;
            bool ok = Until([&] { return LogHasSince(g_stepFrom, arg.c_str()); });
            return ok || (why = "no log line with \"" + arg + "\" within the timeout", false);
        }
        return why = "wait takes mode or log", false;
    }
    if (s.verb == "move" || s.verb == "click") {
        double fx = -1, fy = -1;
        if (!(in >> fx >> fy) || fx < 0 || fx > 1 || fy < 0 || fy > 1)
            return why = s.verb + " needs two fractions between 0 and 1", false;
        HWND w = GameWindow();
        if (!w || !MoveTo(w, fx, fy))
            return why = "no game window", false;
        if (s.verb == "click") {
            Button(MOUSEEVENTF_LEFTDOWN);
            Sleep(60);
            Button(MOUSEEVENTF_LEFTUP);
            Sleep(100);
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
        if (w)
            Foreground(w);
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
    if (s.verb == "quit") {
        Log("drive: done");
        Quit();
        return true;
    }
    return why = "unknown step \"" + s.verb + "\"", false;
}

DWORD WINAPI Drive(void* p)
{
    std::vector<Step>* steps = static_cast<std::vector<Step>*>(p);
    while (!GameWindow() || !Renderer())
        Sleep(250);
    g_stepFrom = LogLineCount();
    for (size_t i = 0; i < steps->size(); ++i) {
        const Step& s = (*steps)[i];
        Log("drive: %u/%u %s", unsigned(i + 1), unsigned(steps->size()), s.text.c_str());
        std::string why;
        bool ok = Run(s, why);
        if (!ok) {
            Log("drive: FAILED at line %d (%s): %s", s.line, s.text.c_str(), why.c_str());
            Quit();
            return 0;
        }
        g_stepFrom = LogLineCount();
    }
    Log("drive: done");
    delete steps;
    return 0;
}

}  // namespace

void StartDrive(const GameBuild&)
{
    std::ifstream f((HomeDir() + L"drive.txt").c_str());
    if (!f)
        return;
    auto* steps = new std::vector<Step>;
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
        steps->push_back(s);
    }
    Log("drive: %u steps from drive.txt", unsigned(steps->size()));
    HANDLE t = CreateThread(nullptr, 0, Drive, steps, 0, nullptr);
    if (t)
        CloseHandle(t);
}

}  // namespace ribosome

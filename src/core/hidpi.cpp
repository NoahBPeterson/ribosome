// High-resolution screens: the game drawn at the screen's full resolution, its menus at their usual size.
//
// On a screen with more pixels than its layout size (a Mac's Retina screen; 4K at 200% on Windows), Spore draws
// a window of, say, 1168x730 pixels and the system enlarges it to twice that, which blurs everything. Here the
// window and the Direct3D backbuffer get the real number of pixels (Scale() times the game's), while the game is
// told its own numbers: everything the game asks Windows about the window, the screen and the mouse is divided by
// the scale, and what it sets is multiplied. Its viewports on the backbuffer are scaled by graphics.dll's
// supersampling, which treats the larger backbuffer as one of its enlarged targets (api->backbuffer_size gives the
// game's size), so the menus, drawn by vertex shaders in the game's pixels, come out at their usual size with
// twice the detail, and the 3D scene at the full resolution.
//
// Under Wine on a Mac this needs the Mac driver's RetinaMode (CrossOver's High Resolution Mode: HKCU\Software\Wine\
// Mac Driver, RetinaMode=y) for the whole bottle, and the bottle restarted after it is turned on: the desktop's size
// is set when the bottle starts (set for SporeApp.exe alone, the game's window gets real pixels but the screen it is
// told about stays in points). Without it a window pixel is a screen point and there is nothing to gain.
//
// On Windows, and under Wine with a desktop above 96 DPI, a program that isn't DPI-aware is stretched the same way.
// version.dll declares the game DPI-aware before its first window when the DPI is 192 or 288 (src/proxy); the scale is
// then the real DPI / 96.
//
// Setting: ribosome.ini [graphics] hidpi: absent (automatic: on in a window when the game is DPI-aware at 200% or
// 300%, or under Wine when the Mac driver's RetinaMode is on), 0 (off) or 2 (twice). Read at the start. Only the windowed game is scaled: in full
// screen the game picks one of the display's modes itself.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>

#include <cstring>
#include <string>
#include <utility>

#include "core.h"

namespace ribosome {

void* PatchUser32Import(const char* name, void* fn);  // drive.cpp

namespace {

int g_scale = 1;

// The game's window, if it is already there: this process's largest visible top-level window.
BOOL CALLBACK EachWindow(HWND w, LPARAM out)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    RECT r;
    if (pid != GetCurrentProcessId() || !IsWindowVisible(w) || !GetClientRect(w, &r))
        return TRUE;
    auto* best = reinterpret_cast<std::pair<HWND, LONG>*>(out);
    if (r.right * r.bottom > best->second)
        *best = {w, r.right * r.bottom};
    return TRUE;
}

HWND GameWindow()
{
    std::pair<HWND, LONG> best = {nullptr, 0};
    EnumWindows(EachWindow, reinterpret_cast<LPARAM>(&best));
    return best.first;
}
HWND g_window = nullptr;      // the game's window, once seen
WNDPROC g_gameProc = nullptr;  // its own window procedure

LONG Up(LONG v) { return v * g_scale; }
LONG Down(LONG v) { return v >= 0 ? v / g_scale : -((-v + g_scale - 1) / g_scale); }
void Down(RECT& r) { r = {Down(r.left), Down(r.top), Down(r.right), Down(r.bottom)}; }
void Down(POINT& p) { p = {Down(p.x), Down(p.y)}; }

// ---- the game's imports ----
using CreateWindowExWFn = HWND(WINAPI*)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
using CreateWindowExAFn = HWND(WINAPI*)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
CreateWindowExWFn g_createW;
CreateWindowExAFn g_createA;
decltype(&SetWindowPos) g_setWindowPos;
decltype(&MoveWindow) g_moveWindow;
decltype(&GetClientRect) g_getClientRect;
decltype(&GetWindowRect) g_getWindowRect;
decltype(&ClientToScreen) g_clientToScreen;
decltype(&ScreenToClient) g_screenToClient;
decltype(&GetCursorPos) g_getCursorPos;
decltype(&SetCursorPos) g_setCursorPos;
decltype(&AdjustWindowRectEx) g_adjust;
decltype(&GetSystemMetrics) g_metrics;
decltype(&GetMonitorInfoA) g_monitorInfo;
decltype(&SetWindowLongW) g_setLongW;
decltype(&SetWindowLongA) g_setLongA;

int Size(int v) { return v == CW_USEDEFAULT ? v : v * g_scale; }

LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM);

void Adopt(HWND w)
{
    if (!w || g_window)
        return;
    g_window = w;
    g_gameProc = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(w, GWLP_WNDPROC));
    SetWindowLongPtrW(w, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&WindowProc));
    Log("hidpi: the game's window %p adopted", (void*)w);
}

bool TopLevel(DWORD style, HWND parent) { return !parent && !(style & WS_CHILD); }

// The game's window is the top-level one it places and sizes (it is often made before these hooks go in, and the
// first top-level window made after them is a hidden helper).
void AdoptPlaced(HWND w)
{
    if (!g_window && w && !GetParent(w) && !(GetWindowLongW(w, GWL_STYLE) & WS_CHILD))
        Adopt(w);
}

HWND WINAPI MyCreateW(DWORD ex, LPCWSTR cls, LPCWSTR name, DWORD style, int x, int y, int w, int h, HWND parent,
                      HMENU menu, HINSTANCE inst, LPVOID param)
{
    bool top = TopLevel(style, parent);
    return g_createW(ex, cls, name, style, top ? Size(x) : x, top ? Size(y) : y, top ? Size(w) : w, top ? Size(h) : h,
                     parent, menu, inst, param);
}

HWND WINAPI MyCreateA(DWORD ex, LPCSTR cls, LPCSTR name, DWORD style, int x, int y, int w, int h, HWND parent,
                      HMENU menu, HINSTANCE inst, LPVOID param)
{
    bool top = TopLevel(style, parent);
    return g_createA(ex, cls, name, style, top ? Size(x) : x, top ? Size(y) : y, top ? Size(w) : w, top ? Size(h) : h,
                     parent, menu, inst, param);
}

BOOL WINAPI MySetWindowPos(HWND w, HWND after, int x, int y, int cx, int cy, UINT flags)
{
    if (!(flags & SWP_NOSIZE))
        AdoptPlaced(w);
    return g_setWindowPos(w, after, Up(x), Up(y), Up(cx), Up(cy), flags);
}

BOOL WINAPI MyMoveWindow(HWND w, int x, int y, int cx, int cy, BOOL repaint)
{
    AdoptPlaced(w);
    return g_moveWindow(w, Up(x), Up(y), Up(cx), Up(cy), repaint);
}

BOOL WINAPI MyGetClientRect(HWND w, LPRECT r)
{
    BOOL ok = g_getClientRect(w, r);
    if (ok && r)
        Down(*r);
    return ok;
}

BOOL WINAPI MyGetWindowRect(HWND w, LPRECT r)
{
    BOOL ok = g_getWindowRect(w, r);
    if (ok && r)
        Down(*r);
    return ok;
}

BOOL WINAPI MyClientToScreen(HWND w, LPPOINT p)
{
    if (!p)
        return g_clientToScreen(w, p);
    POINT q = {Up(p->x), Up(p->y)};
    BOOL ok = g_clientToScreen(w, &q);
    if (ok) {
        Down(q);
        *p = q;
    }
    return ok;
}

BOOL WINAPI MyScreenToClient(HWND w, LPPOINT p)
{
    if (!p)
        return g_screenToClient(w, p);
    POINT q = {Up(p->x), Up(p->y)};
    BOOL ok = g_screenToClient(w, &q);
    if (ok) {
        Down(q);
        *p = q;
    }
    return ok;
}

BOOL WINAPI MyGetCursorPos(LPPOINT p)
{
    BOOL ok = g_getCursorPos(p);
    if (ok && p)
        Down(*p);
    return ok;
}

BOOL WINAPI MySetCursorPos(int x, int y) { return g_setCursorPos(Up(x), Up(y)); }

// The game asks for the window that holds a client area of its size: the frame is the system's, in real pixels.
BOOL WINAPI MyAdjust(LPRECT r, DWORD style, BOOL menu, DWORD ex)
{
    if (!r)
        return g_adjust(r, style, menu, ex);
    RECT q = {Up(r->left), Up(r->top), Up(r->right), Up(r->bottom)};
    BOOL ok = g_adjust(&q, style, menu, ex);
    if (ok) {
        Down(q);
        *r = q;
    }
    return ok;
}

int WINAPI MyMetrics(int i)
{
    int v = g_metrics(i);
    switch (i) {
    case SM_CXSCREEN: case SM_CYSCREEN: case SM_CXVIRTUALSCREEN: case SM_CYVIRTUALSCREEN: case SM_XVIRTUALSCREEN:
    case SM_YVIRTUALSCREEN: case SM_CXFULLSCREEN: case SM_CYFULLSCREEN: case SM_CXMAXIMIZED: case SM_CYMAXIMIZED:
        return Down(v);
    default:
        return v;
    }
}

BOOL WINAPI MyMonitorInfo(HMONITOR m, LPMONITORINFO info)
{
    BOOL ok = g_monitorInfo(m, info);
    if (ok && info) {
        Down(info->rcMonitor);
        Down(info->rcWork);
    }
    return ok;
}

// The game replacing its window procedure: ours stays in front of the new one.
LONG WINAPI MySetLongW(HWND w, int index, LONG v)
{
    if (w == g_window && index == GWL_WNDPROC && g_window) {
        LONG was = reinterpret_cast<LONG>(g_gameProc);
        g_gameProc = reinterpret_cast<WNDPROC>(v);
        return was;
    }
    return g_setLongW(w, index, v);
}

LONG WINAPI MySetLongA(HWND w, int index, LONG v)
{
    if (w == g_window && index == GWL_WNDPROC && g_window) {
        LONG was = reinterpret_cast<LONG>(g_gameProc);
        g_gameProc = reinterpret_cast<WNDPROC>(v);
        return was;
    }
    return g_setLongA(w, index, v);
}

LPARAM DownPoint(LPARAM lp) { return MAKELPARAM(Down(GET_X_LPARAM(lp)), Down(GET_Y_LPARAM(lp))); }

// Messages carrying positions or sizes, in the game's units before its procedure sees them.
LRESULT CALLBACK WindowProc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK: case WM_RBUTTONDOWN:
    case WM_RBUTTONUP: case WM_RBUTTONDBLCLK: case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
    case WM_XBUTTONDOWN: case WM_XBUTTONUP: case WM_XBUTTONDBLCLK: case WM_MOUSEHOVER:
    case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL: case WM_SIZE: case WM_MOVE: case WM_CONTEXTMENU:
        lp = DownPoint(lp);
        break;
    case WM_NCHITTEST:  // the system's answer, from real coordinates
        return DefWindowProcW(w, msg, wp, lp);
    default:
        break;
    }
    return CallWindowProcW(g_gameProc, w, msg, wp, lp);
}

template <typename T>
void Patch(const char* name, void* mine, T& original)
{
    void* was = PatchUser32Import(name, mine);
    if (!was)
        Log("hidpi: the game doesn't import %s", name);
    if (!was)
        was = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), name));
    original = reinterpret_cast<T>(was);
}

// Wine's Mac driver in RetinaMode (CrossOver's High Resolution Mode): a window pixel is a screen pixel.
bool WineRetina()
{
    if (!GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version"))
        return false;
    wchar_t v[8] = {};
    DWORD size = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Wine\\Mac Driver", L"RetinaMode", RRF_RT_REG_SZ, nullptr, v, &size) !=
        ERROR_SUCCESS)
        return false;
    return v[0] == L'y' || v[0] == L'Y' || v[0] == L't' || v[0] == L'T' || v[0] == L'1';
}

// The game's own setting (Preferences.prop, "OptionFullScreen 1"): full screen.
bool FullScreen()
{
    wchar_t path[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"APPDATA", path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return false;
    HANDLE f = CreateFileW((std::wstring(path) + L"\\Spore\\Preferences\\Preferences.prop").c_str(), GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    char buf[4096] = {};
    DWORD got = 0;
    ReadFile(f, buf, sizeof buf - 1, &got, nullptr);
    CloseHandle(f);
    const char* at = strstr(buf, "OptionFullScreen ");
    return at && at[17] == '1';
}

}  // namespace

int DisplayScale() { return g_scale; }

void StartHiDpi()
{
    {
        using DpiFn = UINT(WINAPI*)();
        auto forSystem = reinterpret_cast<DpiFn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForSystem"));
        HDC dc = GetDC(nullptr);
        wchar_t path[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring dir(path, n);
        HMODULE proxy = GetModuleHandleW((dir.substr(0, dir.find_last_of(L"\\/") + 1) + L"version.dll").c_str());
        using StateFn = LONG (*)();
        auto state = proxy ? reinterpret_cast<StateFn>(GetProcAddress(proxy, "ribosome_dpi")) : nullptr;
        Log("hidpi: system DPI %u, screen DPI %d, process DPI-aware %d; version.dll: %ld", forSystem ? forSystem() : 0,
            GetDeviceCaps(dc, LOGPIXELSX), IsProcessDPIAware(), state ? state() : -3L);
        ReleaseDC(nullptr, dc);
    }
    // DPI-aware (version.dll declared it before the game's first window: Windows at 200% or 300%, or a Wine desktop
    // at 192 DPI): the screen's real DPI says the scale. Otherwise Wine's Mac driver in RetinaMode is 2x.
    using DpiFn = UINT(WINAPI*)();
    auto forSystem = reinterpret_cast<DpiFn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForSystem"));
    int want = IniInt(L"graphics", L"hidpi", -1);
    if (FullScreen())
        want = 0;  // full screen picks one of the display's own modes: DPI-aware, it is sharp as it is
    else if (want != 0 && IsProcessDPIAware() && forSystem && forSystem() >= 192)
        want = int(forSystem() / 96);
    else if (want < 0)
        want = WineRetina() ? 2 : 0;
    if (want < 2)
        return;
    g_scale = want > 4 ? 4 : want;
    Patch("CreateWindowExW", (void*)&MyCreateW, g_createW);
    Patch("CreateWindowExA", (void*)&MyCreateA, g_createA);
    Patch("SetWindowPos", (void*)&MySetWindowPos, g_setWindowPos);
    Patch("MoveWindow", (void*)&MyMoveWindow, g_moveWindow);
    Patch("GetClientRect", (void*)&MyGetClientRect, g_getClientRect);
    Patch("GetWindowRect", (void*)&MyGetWindowRect, g_getWindowRect);
    Patch("ClientToScreen", (void*)&MyClientToScreen, g_clientToScreen);
    Patch("ScreenToClient", (void*)&MyScreenToClient, g_screenToClient);
    Patch("GetCursorPos", (void*)&MyGetCursorPos, g_getCursorPos);
    Patch("SetCursorPos", (void*)&MySetCursorPos, g_setCursorPos);
    Patch("AdjustWindowRectEx", (void*)&MyAdjust, g_adjust);
    Patch("GetSystemMetrics", (void*)&MyMetrics, g_metrics);
    Patch("GetMonitorInfoA", (void*)&MyMonitorInfo, g_monitorInfo);
    Patch("SetWindowLongW", (void*)&MySetLongW, g_setLongW);
    Patch("SetWindowLongA", (void*)&MySetLongA, g_setLongA);
    // a window made before these went in: adopted, and enlarged to match
    if (HWND w = GameWindow()) {
        Adopt(w);
        RECT c;
        GetClientRect(w, &c);
        RECT wr = {0, 0, Up(c.right), Up(c.bottom)};
        AdjustWindowRectEx(&wr, GetWindowLongW(w, GWL_STYLE), FALSE, GetWindowLongW(w, GWL_EXSTYLE));
        g_setWindowPos(w, nullptr, 0, 0, wr.right - wr.left, wr.bottom - wr.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        Log("hidpi: the window was there already; its client area is now %ldx%ld", Up(c.right), Up(c.bottom));
    }
    Log("hidpi: the screen is %dx%d window pixels", g_metrics(SM_CXSCREEN), g_metrics(SM_CYSCREEN));
    Log("hidpi: %dx; the game is told sizes and positions %d times smaller than the window's", g_scale, g_scale);
}

}  // namespace ribosome

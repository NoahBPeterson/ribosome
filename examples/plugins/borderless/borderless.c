/* borderless: Spore in a borderless window that fills the screen it is on (the "borderless fullscreen" of other
   games), a port of the borderless-window mods for Spore as a Ribosome native plugin.

   Put borderless.dll in the game's ribosome\plugins\ and set Spore to windowed mode in its settings; for a sharp
   picture, also set its resolution to the screen's. Then the window loses its title bar and border and covers
   its screen, the taskbar too. Alt+Tab works as with any window, and the game never changes the display mode.

   ribosome.ini:
     [borderless]
     enabled=1      0 leaves the window as the game made it
     fill=screen    screen: cover the whole screen the window is on; window: only drop the border, in place

   The game sets its window's style when it starts and when its display settings change, so the plugin checks once
   a frame and puts the borderless style back when it is gone. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "ribosome_plugin.h"

static const RibosomeApi* api;
static HWND window;
static int fill_screen = 1;
static unsigned applied;

static void say(const char* fmt, ...)
{
    char line[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof line, fmt, args);
    va_end(args);
    api->log(api->plugin, line);
}

/* The game's main window: the largest visible top-level window of this process. */
static BOOL CALLBACK each_window(HWND w, LPARAM found)
{
    DWORD pid = 0;
    RECT r;
    GetWindowThreadProcessId(w, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER) || !GetWindowRect(w, &r))
        return TRUE;
    HWND* best = (HWND*)found;
    RECT b;
    if (!*best || (GetWindowRect(*best, &b) &&
                   (r.right - r.left) * (r.bottom - r.top) > (b.right - b.left) * (b.bottom - b.top)))
        *best = w;
    return TRUE;
}

static void make_borderless(void)
{
    LONG style = GetWindowLongW(window, GWL_STYLE);
    if (!(style & (WS_CAPTION | WS_THICKFRAME)) && applied)
        return;  /* still borderless */
    RECT target;
    if (fill_screen) {
        MONITORINFO mi = {sizeof mi};
        if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &mi))
            return;
        target = mi.rcMonitor;
    } else {  /* where the inside of the window is now */
        POINT origin = {0, 0};
        GetClientRect(window, &target);
        ClientToScreen(window, &origin);
        OffsetRect(&target, origin.x, origin.y);
    }
    SetWindowLongW(window, GWL_STYLE, (style & ~(WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX |
                                                 WS_MAXIMIZEBOX)) | WS_POPUP);
    SetWindowLongW(window, GWL_EXSTYLE, GetWindowLongW(window, GWL_EXSTYLE) &
                                            ~(WS_EX_DLGMODALFRAME | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE |
                                              WS_EX_WINDOWEDGE));
    SetWindowPos(window, NULL, target.left, target.top, target.right - target.left, target.bottom - target.top,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    ++applied;
    RECT now;
    GetWindowRect(window, &now);
    say("window %p borderless (%s), %ldx%ld at %ld,%ld; style %08lx (time %u)", (void*)window,
        fill_screen ? "the whole screen" : "in place", now.right - now.left, now.bottom - now.top, now.left, now.top,
        (unsigned long)GetWindowLongW(window, GWL_STYLE), applied);
}

static void on_frame(void* user, void* device)
{
    (void)user, (void)device;
    if (!window || !IsWindow(window)) {
        window = NULL;
        EnumWindows(each_window, (LPARAM)&window);
        if (!window)
            return;
    }
    make_borderless();
}

/* ribosome.ini, next to the plugins folder */
static void ini_path(wchar_t* out, DWORD size)
{
    HMODULE self = NULL;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCWSTR)(void*)&ini_path, &self);
    DWORD n = GetModuleFileNameW(self, out, size);
    int slashes = 0;
    while (n > 0 && slashes < 2)
        if (out[--n] == L'\\' && ++slashes == 2)
            break;
    out[n + 1] = 0;
    wcsncat(out, L"ribosome.ini", size - wcslen(out) - 1);
}

__declspec(dllexport) int ribosome_plugin_init(const RibosomeApi* ribosome)
{
    wchar_t ini[MAX_PATH], fill[16];
    api = ribosome;
    ini_path(ini, MAX_PATH);
    if (!GetPrivateProfileIntW(L"borderless", L"enabled", 1, ini)) {
        say("off (ribosome.ini [borderless] enabled=0)");
        return 1;
    }
    GetPrivateProfileStringW(L"borderless", L"fill", L"screen", fill, 16, ini);
    fill_screen = _wcsicmp(fill, L"window") != 0;
    api->on_frame(api->plugin, on_frame, NULL);
    say("on: the game's window becomes borderless (%s)", fill_screen ? "the whole screen" : "in place");
    return 0;
}

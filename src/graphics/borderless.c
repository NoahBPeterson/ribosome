/* Borderless window, part of graphics.dll: Spore in a borderless window that fills the screen it is on (the
   "borderless fullscreen" of other games), a port of the borderless-window mods for Spore.

   The player ticks "Borderless Full Screen" under the game's own "Full Screen Mode" in the options screen's
   Graphics tab (Ribosome's checkbox, src/core/options.cpp; ticking it unticks Full Screen Mode, so the game runs
   windowed) and accepts: the window loses its title bar and border and covers its screen, the taskbar too. Alt+Tab
   works as with any window, and the game never changes the display mode. For a sharp picture, set the game's
   resolution to the screen's. It acts only while the game is windowed (its swap chain says so), and turned off it
   gives the window back its border, place and size.

   ribosome.ini:
     [graphics]
     borderless=0          1 makes the window borderless (the checkbox; off unless the player ticks it)
     borderless_fill=screen
                           screen: cover the whole screen the window is on; window: only drop the border, in place;
                           16:9 (or any W:H): the largest picture of that shape, centred on a black screen (for
                           recording video on a screen of another shape; set Spore's resolution to that shape too)

   The game sets its window's style when it starts and when its display settings change, so the window is checked
   once a frame and gets the borderless style back when it is gone. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#define COBJMACROS
#include <d3d9.h>

#include "ribosome_plugin.h"

static const RibosomeApi* api;
static HWND window;
static int fill_screen = 1;
static int shape_w, shape_h;  /* fill=W:H */
static HWND backdrop;         /* the black screen behind it */
static unsigned applied;
static volatile int enabled;      /* the tab's row; read on the game's thread, once a frame */
static int restore;               /* the window's own look is saved below */
static LONG own_style, own_exstyle;
static RECT own_rect;

const char* graphics_word(const char* key, const char* english); /* graphics.h */

static void say(const char* fmt, ...)
{
    char line[256];
    va_list args;
    va_start(args, fmt);
    int n = snprintf(line, sizeof line, "borderless: ");
    vsnprintf(line + n, sizeof line - n, fmt, args);
    va_end(args);
    api->log(api->plugin, line);  /* "[graphics] borderless: ..." */
}

/* The game's main window: the largest visible top-level window of this process. */
static BOOL CALLBACK each_window(HWND w, LPARAM found)
{
    DWORD pid = 0;
    RECT r;
    GetWindowThreadProcessId(w, &pid);
    if (w == backdrop || pid != GetCurrentProcessId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER) || !GetWindowRect(w, &r))
        return TRUE;
    HWND* best = (HWND*)found;
    RECT b;
    if (!*best || (GetWindowRect(*best, &b) &&
                   (r.right - r.left) * (r.bottom - r.top) > (b.right - b.left) * (b.bottom - b.top)))
        *best = w;
    return TRUE;
}

/* A black window over the whole screen. It owns the game's window, so it stays right behind it. */
static void make_backdrop(const RECT* screen)
{
    if (!backdrop) {
        WNDCLASSW c = {0};
        c.lpfnWndProc = DefWindowProcW;
        c.hInstance = GetModuleHandleW(NULL);
        c.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        c.lpszClassName = L"RibosomeBackdrop";
        RegisterClassW(&c);
        backdrop = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, NULL,
                                   NULL, c.hInstance, NULL);
        if (!backdrop)
            return;
        SetWindowLongPtrW(window, GWLP_HWNDPARENT, (LONG_PTR)backdrop);
    }
    SetWindowPos(backdrop, window, screen->left, screen->top, screen->right - screen->left,
                 screen->bottom - screen->top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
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
        if (shape_w) {
            LONG w = target.right - target.left, h = target.bottom - target.top;
            LONG pw = w, ph = MulDiv(w, shape_h, shape_w);
            if (ph > h)
                ph = h, pw = MulDiv(h, shape_w, shape_h);
            make_backdrop(&mi.rcMonitor);
            target.left += (w - pw) / 2;
            target.top += (h - ph) / 2;
            target.right = target.left + pw;
            target.bottom = target.top + ph;
        }
    } else {  /* where the inside of the window is now */
        POINT origin = {0, 0};
        GetClientRect(window, &target);
        ClientToScreen(window, &origin);
        OffsetRect(&target, origin.x, origin.y);
    }
    if (style & (WS_CAPTION | WS_THICKFRAME)) {  /* the game's own look, to give back when turned off */
        own_style = style;
        own_exstyle = GetWindowLongW(window, GWL_EXSTYLE);
        GetWindowRect(window, &own_rect);
        restore = 1;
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

/* Turned off: the window's border, place and size as the game had them, and no black screen. */
static void give_back(void)
{
    if (backdrop) {
        SetWindowLongPtrW(window, GWLP_HWNDPARENT, 0);
        DestroyWindow(backdrop);
        backdrop = NULL;
    }
    if (restore) {
        SetWindowLongW(window, GWL_STYLE, own_style);
        SetWindowLongW(window, GWL_EXSTYLE, own_exstyle);
        SetWindowPos(window, NULL, own_rect.left, own_rect.top, own_rect.right - own_rect.left,
                     own_rect.bottom - own_rect.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        restore = 0;
    }
    applied = 0;
    say("off: the window has its border back");
}

/* Whether the game runs windowed now (exclusive full screen has no window to make borderless): its swap chain's
   present parameters, looked at every 30 frames. */
static int game_windowed(void* device)
{
    static int windowed = 1;
    static unsigned frames;
    if (device && frames++ % 30 == 0) {
        IDirect3DSwapChain9* chain = NULL;
        D3DPRESENT_PARAMETERS pp;
        if (SUCCEEDED(IDirect3DDevice9_GetSwapChain((IDirect3DDevice9*)device, 0, &chain)) && chain) {
            if (SUCCEEDED(IDirect3DSwapChain9_GetPresentParameters(chain, &pp)))
                windowed = pp.Windowed != 0;
            IDirect3DSwapChain9_Release(chain);
        }
    }
    return windowed;
}

static void on_frame(void* user, void* device)
{
    (void)user;
    if (!enabled || !game_windowed(device)) {
        if (applied && window && IsWindow(window))
            give_back();
        return;
    }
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

static void chosen(void* user, int value)
{
    (void)user;
    enabled = value;
    if (value)
        say("on (Borderless Full Screen)");
}

/* graphics.dll's start, after its other rows; the plugin interface is version 2 or later (graphics.cpp checks). */
int graphics_start_borderless(const RibosomeApi* ribosome)
{
    static const char* items[2];
    wchar_t ini[MAX_PATH], fill[16];
    api = ribosome;
    ini_path(ini, MAX_PATH);
    items[0] = graphics_word("borderless.off", "Off");
    items[1] = graphics_word("borderless.on", "On");
    {
        RibosomeChoice row = {sizeof(RibosomeChoice), "borderless", graphics_word("borderless", "Borderless"), items, 2, 0, 0, chosen, NULL, NULL};
        enabled = api->setting(api->plugin, "borderless", 0) != 0;
        api->add_choice(api->plugin, &row);
    }
    GetPrivateProfileStringW(L"graphics", L"borderless_fill", L"screen", fill, 16, ini);
    fill_screen = _wcsicmp(fill, L"window") != 0;
    if (swscanf(fill, L"%d:%d", &shape_w, &shape_h) != 2 || shape_w < 1 || shape_h < 1)
        shape_w = shape_h = 0;
    api->on_frame(api->plugin, on_frame, NULL);
    say("%s (%s)", enabled ? "on" : "off", fill_screen ? "the whole screen" : "in place");
    return 0;
}

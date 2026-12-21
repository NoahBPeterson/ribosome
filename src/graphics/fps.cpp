// The frame rate in the top-left corner, for development: [graphics] fps=1 in ribosome.ini shows it from the start,
// and Ctrl+Shift+F (with [graphics] hotkeys=1) shows or hides it. It draws on its own render layer after the UI's
// (30), with the device's Clear over small rectangles: a 3x5 pixel font, no shaders, textures or render states
// beyond the viewport and scissor test, which it puts back.
//
// The frame rate limit (Image quality: Frame rate limit): the game's own, or 30 to 240 frames a second, or
// unlimited (held at 500: above about 1000 the game's whole-millisecond frame time is 0 on some frames, and
// creature animation snaps its fades). Vsync is off (rw's present interval is IMMEDIATE unless -vSync), so the game's
// only limiter is in cSporeApp::Update (Spore 0x00f47930, Galactic Adventures 0x00f477d0): it sleeps to app
// property 44 (kFrameLimitMS) when that is above 0, and while background jobs run it holds frames to 45 ms
// (22 fps) unless the property is negative, -(k+1) then giving them k ms. With a limit chosen here the property is
// set to -(kJobsMs+1), and this plugin waits out the rest of each frame after Present as the game's limiter did:
// running the main thread's background jobs (the ends of asynchronous loads, creations' meshes, mipmaps: they
// run only on the main thread) with cAppSystem::RunJobs while the job manager has any ready, else Sleep(1), to
// within 2 ms of the deadline, then a spin. Without the jobs they would get only the 2 ms cAppSystem::Update gives
// them each frame, a quarter to a sixth of what the game's 33 ms frames gave them. The property is read through the app's property list ([[0x015fd918]+0x3c]+0xb0, the
// same in both games) and put back when the game's own limit is chosen again.
#include <windows.h>
#include <d3d9.h>

#include <cstdint>
#include <cstdio>

#include "graphics.h"

namespace graphics {
namespace {

constexpr uint32_t kFpsLayer = 31;     // after the UI (30)
constexpr double kUpdateSeconds = 0.5; // how often the numbers change
constexpr int kGlyphW = 3, kGlyphH = 5;
constexpr UINT kLinesPerFontPixel = 160;  // the text's size: one font pixel per this many screen lines
constexpr LONG kMinFontPixel = 3;

// 3x5 glyphs, one row per 3 bits (the high bit is the left pixel)
struct Glyph {
    char c;
    unsigned char rows[kGlyphH];
};
constexpr Glyph kFont[] = {
    {'0', {7, 5, 5, 5, 7}}, {'1', {2, 6, 2, 2, 7}}, {'2', {7, 1, 7, 4, 7}}, {'3', {7, 1, 7, 1, 7}},
    {'4', {5, 5, 7, 1, 1}}, {'5', {7, 4, 7, 1, 7}}, {'6', {7, 4, 7, 5, 7}}, {'7', {7, 1, 1, 1, 1}},
    {'8', {7, 5, 7, 5, 7}}, {'9', {7, 5, 7, 1, 7}}, {'.', {0, 0, 0, 0, 2}}, {'F', {7, 4, 6, 4, 4}},
    {'P', {7, 5, 7, 4, 4}}, {'S', {7, 4, 7, 1, 7}}, {'M', {5, 7, 7, 5, 5}}, {' ', {0, 0, 0, 0, 0}},
};

const Glyph* Find(char c)
{
    for (const Glyph& g : kFont)
        if (g.c == c)
            return &g;
    return nullptr;
}

bool g_shown = false;
LARGE_INTEGER g_freq = {}, g_windowStart = {}, g_last = {};
unsigned g_frames = 0;
double g_worstMs = 0;
char g_text[2][24] = {"", ""};  // "123 FPS", "8.1 MS" (the slowest frame of the last half second)

void Measure()
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!g_windowStart.QuadPart) {
        g_windowStart = g_last = now;
        return;
    }
    double ms = double(now.QuadPart - g_last.QuadPart) * 1000.0 / double(g_freq.QuadPart);
    g_last = now;
    ++g_frames;
    if (ms > g_worstMs)
        g_worstMs = ms;
    double seconds = double(now.QuadPart - g_windowStart.QuadPart) / double(g_freq.QuadPart);
    if (seconds >= kUpdateSeconds) {
        snprintf(g_text[0], sizeof g_text[0], "%.0f FPS", g_frames / seconds);
        snprintf(g_text[1], sizeof g_text[1], "%.1f MS", g_worstMs);
        g_frames = 0;
        g_worstMs = 0;
        g_windowStart = now;
    }
}

void DrawText(IDirect3DDevice9* dev, const char* text, LONG x, LONG y, LONG px, D3DCOLOR color)
{
    D3DRECT rects[64 * kGlyphW * kGlyphH / 2];
    DWORD n = 0;
    for (const char* c = text; *c; ++c, x += (kGlyphW + 1) * px) {
        const Glyph* g = Find(*c);
        if (!g)
            continue;
        for (int row = 0; row < kGlyphH; ++row)
            for (int col = 0; col < kGlyphW; ++col)
                if (g->rows[row] & (1 << (kGlyphW - 1 - col)) && n < sizeof rects / sizeof rects[0])
                    rects[n++] = {x + col * px, y + row * px, x + (col + 1) * px, y + (row + 1) * px};
    }
    if (n)
        dev->Clear(n, rects, D3DCLEAR_TARGET, color, 1.0f, 0);
}

void Layer(void*, void* device)
{
    Measure();
    if (!g_shown || !g_text[0][0])
        return;
    auto* dev = static_cast<IDirect3DDevice9*>(device);
    UINT width = 0, height = 0;
    if (!api->backbuffer_size(&width, &height) || !height)
        return;
    LONG px = LONG(height / kLinesPerFontPixel);  // 4 screen pixels per font pixel at 720 lines, 13 at 2160
    if (px < kMinFontPixel)
        px = kMinFontPixel;
    D3DVIEWPORT9 saved;
    DWORD scissor = FALSE;
    dev->GetViewport(&saved);
    dev->GetRenderState(D3DRS_SCISSORTESTENABLE, &scissor);
    D3DVIEWPORT9 full = {0, 0, width, height, 0.0f, 1.0f};
    SetViewportExactly(dev, full);
    dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    const LONG margin = 4 * px, line = (kGlyphH + 2) * px, chars = 8;
    D3DRECT box = {margin - px, margin - px, margin + chars * (kGlyphW + 1) * px, margin + 2 * line};
    dev->Clear(1, &box, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    DrawText(dev, g_text[0], margin, margin, px, D3DCOLOR_XRGB(255, 255, 255));
    DrawText(dev, g_text[1], margin, margin + line, px, D3DCOLOR_XRGB(200, 200, 200));
    dev->SetRenderState(D3DRS_SCISSORTESTENABLE, scissor);
    dev->SetViewport(&saved);
}

void ToggleKey(void*)
{
    g_shown = !g_shown;
    Log("frame rate counter %s", g_shown ? "shown" : "hidden");
}

// --- the limit ---------------------------------------------------------------------------------------------------

constexpr uintptr_t kAppProperties = 0x015fd918;  // the app's property list (both games)
constexpr uintptr_t kPropertyValues = 0x3c, kFrameLimitSlot = 0xb0;  // its values, property 44's int
constexpr int kJobsMs = 7;  // property 44 then -8: the game's own loading limit steps aside (its jobs run in Limit)
constexpr double kUnlimitedFps = 500;
constexpr double kSpinMs = 2;  // the last part of a wait is spun, not slept: Sleep(1) can take 2 ms
const int kLimits[] = {0, 30, 60, 120, 144, 240, -1};  // 0: the game's own; -1: unlimited
constexpr int kLimitCount = sizeof kLimits / sizeof kLimits[0];

// The main thread's background jobs: SP::AppSystem() (cIAppSystem*), its RunJobs(int ms) (thiscall, vtable +0x84,
// as cSporeApp::Update calls it), and the job manager's CanIdle(-1) (vtable +0x34: true while any job is ready or
// running, cJobManager 0x0068fed0).
constexpr int kRunJobsSlot = 0x84 / 4, kCanIdleSlot = 0x34 / 4;
using GetterFn = void*(__cdecl*)();
using RunJobsFn = void(__thiscall*)(void*, int);
using CanIdleFn = bool(__thiscall*)(void*, int);
GetterFn g_appSystem = nullptr, g_jobManager = nullptr;

template <typename F>
F Slot(void* object, int slot) { return reinterpret_cast<F>((*reinterpret_cast<void***>(object))[slot]); }

// Runs background jobs for up to `ms`; false when there were none to run.
bool RunJobs(int ms)
{
    if (!g_appSystem || !g_jobManager || ms < 1)
        return false;
    void* jobs = g_jobManager();
    void* app = g_appSystem();
    if (!jobs || !app || !Slot<CanIdleFn>(jobs, kCanIdleSlot)(jobs, -1))
        return false;
    Slot<RunJobsFn>(app, kRunJobsSlot)(app, ms);
    return true;
}

int g_limit = 0;              // frames a second, 0 the game's own, -1 unlimited
int32_t* g_frameLimitMs = nullptr;
int32_t g_gameFrameLimit = 0;  // property 44 before this plugin changed it
bool g_propertyRead = false, g_propertyChanged = false;
LARGE_INTEGER g_deadline = {};

bool ReadOwn(uintptr_t address, void* out, size_t n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), out, n, &got) && got == n;
}

// Property 44's value in the app's property list, once it exists (from the first frame).
int32_t* FrameLimitProperty()
{
    uintptr_t list = 0, values = 0;
    if (!ReadOwn(kAppProperties, &list, 4) || !list || !ReadOwn(list + kPropertyValues, &values, 4) || !values)
        return nullptr;
    int32_t v = 0;
    if (!ReadOwn(values + kFrameLimitSlot, &v, 4))
        return nullptr;
    return reinterpret_cast<int32_t*>(values + kFrameLimitSlot);
}

void ApplyProperty()
{
    if (!g_propertyRead) {
        g_frameLimitMs = FrameLimitProperty();
        if (!g_frameLimitMs)
            return;
        g_propertyRead = true;
        g_gameFrameLimit = *g_frameLimitMs;
        Log("the game's frame limit (app property 44, kFrameLimitMS): %d ms", g_gameFrameLimit);
    }
    if (g_limit != 0 && !g_propertyChanged) {
        *g_frameLimitMs = -(kJobsMs + 1);
        g_propertyChanged = true;
    } else if (g_limit == 0 && g_propertyChanged) {
        *g_frameLimitMs = g_gameFrameLimit;
        g_propertyChanged = false;
    }
}

// After each Present: wait out the rest of the frame.
void Limit(void*, void*)
{
    ApplyProperty();
    if (g_limit == 0)
        return;
    double fps = g_limit < 0 ? kUnlimitedFps : double(g_limit);
    LONGLONG period = LONGLONG(double(g_freq.QuadPart) / fps);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!g_deadline.QuadPart || now.QuadPart - g_deadline.QuadPart > period) {
        g_deadline.QuadPart = now.QuadPart + period;  // first frame, or late by more than a frame: start again
        return;
    }
    const LONGLONG spin = LONGLONG(kSpinMs * double(g_freq.QuadPart) / 1000.0);
    while (now.QuadPart < g_deadline.QuadPart - spin) {
        int ms = int((g_deadline.QuadPart - spin - now.QuadPart) * 1000 / g_freq.QuadPart);
        if (!RunJobs(ms))
            Sleep(1);
        QueryPerformanceCounter(&now);
    }
    while (now.QuadPart < g_deadline.QuadPart)
        QueryPerformanceCounter(&now);
    g_deadline.QuadPart += period;
}

void LimitChosen(void*, int index)
{
    if (index < 0 || index >= kLimitCount)
        return;
    g_limit = kLimits[index];
    g_deadline.QuadPart = 0;
    api->set_setting(api->plugin, "frame_limit", index);
    if (g_limit == 0)
        Log("frame rate limit: the game's own");
    else if (g_limit < 0)
        Log("frame rate limit: unlimited (held at %.0f)", kUnlimitedFps);
    else
        Log("frame rate limit: %d", g_limit);
}

}  // namespace

bool StartFpsCounter()
{
    QueryPerformanceFrequency(&g_freq);
    g_appSystem = reinterpret_cast<GetterFn>(api->find_function("SP::AppSystem", nullptr));
    g_jobManager = reinterpret_cast<GetterFn>(api->find_function("SP::GetJobManager", nullptr));
    if (!g_appSystem || !g_jobManager)
        Log("frame rate limit: the game's job functions were not found; background jobs get only 2 ms a frame");
    g_shown = api->setting(api->plugin, "fps", 0) == 1;
    if (api->add_render_layer(api->plugin, kFpsLayer, Layer, nullptr) != 0)
        return false;
    if (api->setting(api->plugin, "hotkeys", 0) == 1)
        api->add_hotkey(api->plugin, "Ctrl+Shift+F", "shows or hides the frame rate", ToggleKey, nullptr);
    if (api->on_frame(api->plugin, Limit, nullptr) != 0)
        return false;
    static const char* items[kLimitCount];
    static char numbers[kLimitCount][8];
    for (int i = 0; i < kLimitCount; ++i) {
        if (kLimits[i] == 0)
            items[i] = graphics_word("frame_limit.game", "Spore's");
        else if (kLimits[i] < 0)
            items[i] = graphics_word("frame_limit.unlimited", "Unlimited");
        else {
            snprintf(numbers[i], sizeof numbers[i], "%d", kLimits[i]);
            items[i] = numbers[i];
        }
    }
    RibosomeChoice limit = {sizeof(RibosomeChoice), "frame_limit", graphics_word("frame_limit", "Frame rate limit"),
                            items, kLimitCount, 0, 0, LimitChosen, nullptr, nullptr};
    api->add_choice(api->plugin, &limit);
    int saved = api->setting(api->plugin, "frame_limit", 0);
    LimitChosen(nullptr, saved >= 0 && saved < kLimitCount ? saved : 0);
    return true;
}

}  // namespace graphics

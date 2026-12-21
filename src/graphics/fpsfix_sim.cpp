// Frame-rate fixes: game code that runs once a frame and only behaves at Spore's own frame time, app property 44
// (kFrameLimitMS), 33 ms. With a frame rate limit above 30 chosen on the options screen (fps.cpp), frames are
// shorter, and two such places go wrong. Each is made to give, at any frame rate, what the game gives at 33 ms
// frames:
//
// Sprint recharge, SP::cSPCreatureBase::UpdateSprintStatus (Spore 0x00c1aad0, Galactic Adventures 0x00c1ac30).
// A creature's mSprintTime (+0xbb4) counts the milliseconds of sprint it has used. While it is not sprinting, each
// frame takes off the frame's milliseconds times its species profile's sprint recharge (+0x5cc, sprint time over
// recharge time, from SP::cSpeciesProfile::FillInProfileValues), truncated to a whole millisecond (an x87 fistp
// with chop rounding), and stops at 0. What is cut off is lost every frame: at 144 to 240 frames a second a
// creature recharges 20 to 25% slower, and at 500 a profile below 0.5 not at all. The hook keeps the cut-off part
// for each creature and pays it out once it reaches a whole millisecond, at the rate the game's 33 ms frames give,
// trunc(33 x recharge) per 33 ms. Sprinting itself adds the frame's whole milliseconds, which is exact, and is
// left alone.
//
// Damped-spring UI effects, EA::UTFWinControls::BiStateEffect::DoMessage (Spore 0x00963780, Galactic Adventures
// 0x009636a0), the base of the UI's fade, glide, inflate, modulate, rotate and perspective effects and of
// cSPUIRotateEffect. In damped-spring mode each tick takes the time since the last from the effect's stopwatch,
// holds it to 0.02 to 0.2 s and integrates the spring over it in steps of 0.02 s (Verlet, the velocity being the
// last step's movement), each step damped by a factor worked out from the whole tick's time. So every tick counts
// as at least 0.02 s (at 144 frames a second, 20 ms for every 7), and the damping and the step sizes follow the
// frame time as well: only ticks of the game's own 33 ms give the game's motion (at 60 frames a second springs
// already settle more slowly). Lowering the floor would not help for that reason. The hook lets a tick go by
// while the stopwatch shows less than a game frame: the stopwatch keeps running (only a tick or a change of state
// restarts it), so the next tick integrates all the time since the last one, about 33 ms, as at the game's frame
// rate. Spring effects then move 30 times a second, as they do in the game.
//
// Not changed: the space tools' Sporebucks cost per frame, in SP::cSPToolManager::UseToolStart (Spore 0x01050070,
// Galactic Adventures 0x01050080). A tool whose repeat time (+0x1c4, property 0x51191d96) is under a millisecond
// pays (int)(cost x frame ms x 0.001) each frame, which is 0 at high frame rates. No tool the games ship has both:
// the only one with a cost (property 0x10609edf), the Bribe tool, inherits a repeat time of -1 s and pays its cost
// once.
//
// Both fixes act only while the game's own limiter is off, property 44 at 0 or below (fps.cpp sets it to -8 while
// one of its limits is chosen); with the "Spore's" limit the game runs as shipped. The property is read once a
// frame. The hooks go in during ribosome_plugin_init.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <unordered_map>

#include "graphics.h"

namespace graphics {

namespace {

// The game's own frame time: app property 44, kFrameLimitMS, which the game sets to 33 (fps.cpp logs it).
constexpr uint32_t kGameFrameMs = 33;

template <typename T>
T& Field(void* object, uint32_t offset) { return *reinterpret_cast<T*>(static_cast<char*>(object) + offset); }

// --- whether the game's own limiter is off ------------------------------------------------------------------------

// Property 44 in the app's property list, read as fps.cpp reads it: [[0x015fd918]+0x3c]+0xb0, the same in both games.
constexpr uintptr_t kAppProperties = 0x015fd918;
constexpr uintptr_t kPropertyValues = 0x3c, kFrameLimitSlot = 0xb0;

int32_t* g_frameLimitMs = nullptr;
bool g_active = false;  // the fixes act: the game's frame limit is off

bool ReadOwn(uintptr_t address, void* out, size_t n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), out, n, &got) && got == n;
}

// Property 44's value, once the property list exists (from the first frame).
int32_t* FrameLimitProperty()
{
    uintptr_t list = 0, values = 0;
    int32_t v = 0;
    if (!ReadOwn(api->live(kAppProperties), &list, 4) || !list || !ReadOwn(list + kPropertyValues, &values, 4) ||
        !values || !ReadOwn(values + kFrameLimitSlot, &v, 4))
        return nullptr;
    return reinterpret_cast<int32_t*>(values + kFrameLimitSlot);
}

// --- sprint recharge ----------------------------------------------------------------------------------------------

// cSPCreatureBase (the same in both games, checked in UpdateSprintStatus's code).
constexpr uint32_t kProfile = 0xb20;        // mProfile, the species profile
constexpr uint32_t kGeneralFlags = 0xb58;   // mGeneralFlags: UpdateSprintStatus returns at once unless bit 8 or 9 is set
constexpr uint32_t kSprintFlags = (1u << 8) | (1u << 9);
constexpr uint32_t kSprinting = 0xbb0;      // mbSprinting
constexpr uint32_t kSprintTime = 0xbb4;     // mSprintTime: milliseconds of sprint used
constexpr uint32_t kSprintRecharge = 0x5cc;  // cSpeciesProfile: milliseconds recharged per millisecond (float)
// Creatures whose fractions are kept: each entry is a creature recharging now; more than this many would be
// creatures gone without recharging fully (their entries are dropped when the table is cleared, at most a
// millisecond of sprint each).
constexpr size_t kMaxCarried = 4096;

using SprintFn = void(__fastcall*)(void* creature, void* edx, uint32_t deltaMs);
SprintFn g_sprint = nullptr;
CRITICAL_SECTION g_carryLock;
std::unordered_map<const void*, double> g_carry;  // a creature's recharge not yet taken off, under 1 ms

void Forget(const void* creature)
{
    EnterCriticalSection(&g_carryLock);
    g_carry.erase(creature);
    LeaveCriticalSection(&g_carryLock);
}

void __fastcall UpdateSprintStatus(void* creature, void* edx, uint32_t deltaMs)
{
    if (!g_active) {
        g_sprint(creature, edx, deltaMs);
        return;
    }
    uint32_t& used = Field<uint32_t>(creature, kSprintTime);
    const uint32_t before = used;
    void* profile = nullptr;
    if ((Field<uint32_t>(creature, kGeneralFlags) & kSprintFlags) && !Field<uint8_t>(creature, kSprinting) && before > 0)
        profile = Field<void*>(creature, kProfile);
    const float recharge = profile ? Field<float>(profile, kSprintRecharge) : 0.0f;
    if (!(recharge > 0.0f) || !std::isfinite(recharge)) {
        Forget(creature);
        g_sprint(creature, edx, deltaMs);
        return;
    }
    g_sprint(creature, edx, deltaMs);
    if (Field<uint8_t>(creature, kSprinting) || used > before) {  // not the recharge step after all
        Forget(creature);
        return;
    }
    // What the game's 33 ms frames take off, per millisecond: the same product, truncated as the game's fistp does
    // (both are x87 multiplies on the game's thread, under the same precision control).
    const double perMs = std::trunc(double(kGameFrameMs) * double(recharge)) / double(kGameFrameMs);
    EnterCriticalSection(&g_carryLock);
    auto it = g_carry.find(creature);
    const double owed = double(deltaMs) * perMs + (it != g_carry.end() ? it->second : 0.0);
    const double whole = std::floor(owed);
    if (whole >= double(before)) {
        used = 0;  // fully recharged, as the game's own clamp would leave it
        if (it != g_carry.end())
            g_carry.erase(it);
    } else {
        used = before - uint32_t(whole);
        if (it != g_carry.end()) {
            it->second = owed - whole;
        } else {
            if (g_carry.size() >= kMaxCarried)
                g_carry.clear();
            g_carry.emplace(creature, owed - whole);
        }
    }
    LeaveCriticalSection(&g_carryLock);
}

// --- damped-spring UI effects -------------------------------------------------------------------------------------

// BiStateEffect (the same in both games, checked in DoMessage's code).
constexpr uint32_t kDuration = 0x10;       // float: the spring's period; below kSnapDuration the value jumps
constexpr uint32_t kStopwatch = 0x18;      // EA::Stopwatch: restarted by each tick and each change of state
constexpr uint32_t kInterpolation = 0x34;  // 2: damped spring (DoMessage's integrator); other modes step linearly
constexpr int32_t kDampedSpring = 2;
// The message: its type at +8; 0xc is the tick (DoMessage's jump table sends it to the spring, 0x00963a07 in Spore).
constexpr uint32_t kMessageType = 0x8;
constexpr uint32_t kMsgTick = 0xc;
// The double DoMessage compares the duration with (Spore 0x013f6560, Galactic Adventures 0x013f6598).
constexpr double kSnapDuration = 0.001;
// EA::Stopwatch: its start, in cycles (+0 and +4), is 0 while it is stopped (Stopwatch::Stop and
// GetElapsedTimeCycles test it so).
constexpr uint32_t kStopwatchStartLow = 0x0, kStopwatchStartHigh = 0x4;
// A tick runs once a game frame has gone by. The stopwatch measures real time, and frames the game's own limiter
// paces at 33 ms can measure a little less: this much short still counts.
constexpr double kFrameSlackSeconds = 0.001;
constexpr double kSpringTickSeconds = kGameFrameMs / 1000.0 - kFrameSlackSeconds;

using DoMessageFn = bool(__fastcall*)(void* effect, void* edx, void* window, void* message);
using ElapsedFn = float(__thiscall*)(void* stopwatch);
DoMessageFn g_doMessage = nullptr;
ElapsedFn g_elapsed = nullptr;

bool __fastcall EffectDoMessage(void* effect, void* edx, void* window, void* message)
{
    if (g_active && message && Field<uint32_t>(message, kMessageType) == kMsgTick &&
        Field<int32_t>(effect, kInterpolation) == kDampedSpring &&
        double(Field<float>(effect, kDuration)) >= kSnapDuration) {
        void* stopwatch = static_cast<char*>(effect) + kStopwatch;
        if ((Field<uint32_t>(stopwatch, kStopwatchStartLow) | Field<uint32_t>(stopwatch, kStopwatchStartHigh)) &&
            double(g_elapsed(stopwatch)) < kSpringTickSeconds)
            return false;  // as DoMessage returns for every message
    }
    return g_doMessage(effect, edx, window, message);
}

// --- each frame ---------------------------------------------------------------------------------------------------

void Watch(void*, void*)
{
    if (!g_frameLimitMs)
        g_frameLimitMs = FrameLimitProperty();
    bool active = g_frameLimitMs && *g_frameLimitMs <= 0;
    if (active == g_active)
        return;
    g_active = active;
    if (!active) {
        EnterCriticalSection(&g_carryLock);
        g_carry.clear();
        LeaveCriticalSection(&g_carryLock);
    }
    Log("frame-rate fixes (sprint recharge, UI springs): %s", active ? "on" : "off, the game's own frame limit is on");
}

}  // namespace

bool StartSimFixes()
{
    InitializeCriticalSection(&g_carryLock);
    if (api->on_frame(api->plugin, Watch, nullptr) != 0)
        return false;
    bool any = false;
    if (api->hook(api->plugin, "SP::cSPCreatureBase::UpdateSprintStatus", nullptr,
                  reinterpret_cast<void*>(&UpdateSprintStatus), reinterpret_cast<void**>(&g_sprint)) == 0)
        any = true;
    else
        Log("frame-rate fixes: SP::cSPCreatureBase::UpdateSprintStatus not found; sprint recharges as the game does");
    g_elapsed = reinterpret_cast<ElapsedFn>(api->find_function("EA::Stopwatch::GetElapsedTimeFloat", nullptr));
    if (g_elapsed && api->hook(api->plugin, "EA::UTFWinControls::BiStateEffect::DoMessage", nullptr,
                               reinterpret_cast<void*>(&EffectDoMessage), reinterpret_cast<void**>(&g_doMessage)) == 0)
        any = true;
    else
        Log("frame-rate fixes: BiStateEffect::DoMessage or Stopwatch::GetElapsedTimeFloat not found; UI springs keep "
            "the game's timing");
    return any;
}

}  // namespace graphics

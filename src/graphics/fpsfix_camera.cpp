// Camera controls at any frame rate: controls that move the camera a fixed amount each frame move it, at any frame
// rate, as far each second as they do at the game's own frame time of 33 ms (app property 44, kFrameLimitMS = 33:
// the game's normal 30 frames a second). At exactly 33 ms frames everything here is the game's own behaviour, to
// the bit: the scale below is then exactly 1, and the detours call the game's code unchanged.
//
// For graphics.h (during ribosome_plugin_init; false when none of the fixes could be placed):
//
//     // Camera controls per second, not per frame (fpsfix_camera.cpp).
//     bool StartCameraFixes();
//
// What is changed, with each frame's scale f = (the frame's time) / 33 ms:
//
// 1. The tribe and civilization camera (SP::cTerrainCameraController). cTerrainCameraController::MoveCamera
//    (0x00b148c0 in Spore, 0x00b14800 in Galactic Adventures; not in the function table) runs the camera's
//    Arithmetica program through RunCameraScript (0x00b0f270, 0x00b0f1d0) and then reads the program's results out
//    of the camera's variable map. Two of them are added to a target each frame, without the frame's time:
//    - keyboard_rotate (degrees) is added to the yaw's target (0x00b15278 in Spore). The RunCameraScript detour
//      multiplies it by f.
//    - distance: the zoom keys and the zoom buttons pass +-mZoomStep as the program's `direction` each frame, and
//      the program's distance becomes the distance's target (the program is given the target, +0x114). The detour
//      raises the frame's change to the power f: distance_before * (distance_after / distance_before)^f. Only for
//      f below 1: under 30 frames a second the zoom keys keep the game's speed, since the program's own limits on
//      the distance aren't known here and a larger step could pass them.
//    Only MoveCamera's frame call passes a frame time (from 0x00b5cfe0); the mouse wheel's calls (0x00b159e0,
//    0x00b15a80), 0x00efe444 and ReloadZoomProgram pass 0, and the detour leaves those alone.
//
//    The keyboard and held-button scroll (keyboard_scroll_x/y, and |nx| * nx * mouse_scroll_sensitivity) are left
//    alone on purpose. MoveCamera puts the anchor's target one step from the anchor's *current* direction
//    (GetAnchorDirection0, 0x00b10200, reads the current values at +0x28 and +0x54), and UpdateInterpolation
//    (0x00b119f0) then follows it along a Hermite curve that keeps its velocity, over about
//    min_interpolation_time (0.7 s unless the program sets it). A step s each frame settles at a speed of about
//    1.5 s / T a second, whatever the frame rate (within 3% from 30 to 240 frames a second at T = 0.5 s): the
//    scroll is already close to frame rate independent, and scaling its step by f would slow it by f at high
//    frame rates.
//
// 2. The editors' on-screen zoom and rotate buttons. SP::cSPEditorUI::Update (0x005de450, 0x005de490; thiscall,
//    the frame's milliseconds) calls Cam::ZoomBy(-+0.015) (0x005a2200, 0x005a21e0: the zoom is multiplied by
//    1 + x and clamped) and Cam::AddAngle(-+0.02) (0x005a2240, 0x005a2220: x * pi is added to the angle) each frame
//    while a button is held. Those four calls are pointed at this file's functions, which call the game's with
//    (1 + x)^f - 1 and x * f. The call instructions' targets are rewritten in place (the fingerprint masks them).
//
// 3. The creature stage's automatic camera swing. SP::cCreatureCamera::ManageAutoCameraMovement (0x00d22300 in both
//    games, thiscall, the frame's seconds) keeps sAutoThetaSpeed (0x0169de8c), the share of the angle to the
//    avatar's destination the camera turns each frame. Its goal, min(1, 8 * dt) * pctRotating, already follows
//    the frame time, but it moves toward it by at most +0.0012 or -0.009 a frame (0x015827dc, 0x015827e0), and the
//    turn is capped at 0.1 radians a frame (0x015827ac). The share itself is per frame, so it is about f times the
//    share at 33 ms; to move it toward its goal as fast each second, its steps are 0.0012 f^2 and 0.009 f^2, and
//    the cap is 0.1 f. The function's four reads of those constants are pointed at this file's own copies (the
//    fingerprint masks those operands), which a detour sets each call.
//
// Frames longer than 100 ms count as 100 ms, the most cTerrainCameraController::Update (0x00b13c50) gives its own
// frame. The addresses were checked in Spore and Galactic Adventures, GOG and Steam (Steam's code decrypted: the
// same bytes as GOG's, and both stores share the build ids "spore-2024" and "ga-2024"); every byte this file
// changes or relies on is checked again at start, and a fix whose bytes differ is logged and left out.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>

#include "graphics.h"

namespace graphics {

namespace {

// ---- the frame's scale --------------------------------------------------------------------------------------------

// The game's own frame time: app property 44 (kFrameLimitMS) is 33, cSporeApp::Update's limiter (0x00f47930,
// Galactic Adventures 0x00f477d0) sleeps to it.
constexpr int kGameFrameMs = 33;
constexpr float kGameFrameSeconds = 0.033f;
// The longest frame counted: cTerrainCameraController::Update (0x00b13c50) clamps its frame time to 0.1 s.
constexpr float kLongestFrameSeconds = 0.1f;
constexpr int kLongestFrameMs = 100;
// A scale this close to 1 is 1: the game's seconds are whole milliseconds times 0.001f, and 33 of them divided by
// 0.033f can be a rounding away from 1.
constexpr float kSameFrame = 1e-4f;

float Scale(float seconds)
{
    if (!(seconds > 0.0f))
        return 0.0f;
    float f = (seconds < kLongestFrameSeconds ? seconds : kLongestFrameSeconds) / kGameFrameSeconds;
    return std::fabs(f - 1.0f) < kSameFrame ? 1.0f : f;
}

float ScaleMs(int ms)
{
    if (ms <= 0)
        return 0.0f;
    if (ms == kGameFrameMs)
        return 1.0f;
    return float(ms < kLongestFrameMs ? ms : kLongestFrameMs) / float(kGameFrameMs);
}

// ---- checking and changing the game's code ------------------------------------------------------------------------

constexpr int kAny = -1;  // a byte a pattern doesn't check (a call's or a relocated operand)

bool Matches(uintptr_t at, std::initializer_list<int> pattern)
{
    const uint8_t* p = reinterpret_cast<const uint8_t*>(at);
    size_t i = 0;
    for (int b : pattern) {
        if (b != kAny && p[i] != uint8_t(b))
            return false;
        ++i;
    }
    return true;
}

bool Write32(uintptr_t at, uint32_t value)
{
    DWORD old;
    if (!VirtualProtect(reinterpret_cast<void*>(at), 4, PAGE_EXECUTE_READWRITE, &old))
        return false;
    memcpy(reinterpret_cast<void*>(at), &value, 4);
    VirtualProtect(reinterpret_cast<void*>(at), 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(at), 4);
    return true;
}

constexpr uint8_t kCall = 0xe8;  // call rel32
constexpr uintptr_t kCallLength = 5;

uintptr_t CallTarget(uintptr_t site)
{
    int32_t rel;
    memcpy(&rel, reinterpret_cast<const void*>(site + 1), 4);
    return site + kCallLength + uintptr_t(rel);
}

bool IsCallTo(uintptr_t site, uintptr_t target)
{
    return *reinterpret_cast<const uint8_t*>(site) == kCall && CallTarget(site) == target;
}

bool RedirectCall(uintptr_t site, const void* to)
{
    return Write32(site + 1, uint32_t(reinterpret_cast<uintptr_t>(to) - (site + kCallLength)));
}

bool IsSpore() { return strcmp(api->build, "spore-2024") == 0; }

// ---- 1. the terrain camera ----------------------------------------------------------------------------------------

// The camera's variable map, a VarMap (the same in both games: RunCameraScript's `mov ecx, 0x0167bc78`).
constexpr uintptr_t kCameraVarMap = 0x0167bc78;
// VarMap::GetVar(const char*) (thiscall, the float in st0): not in the function table. Spore 0x007f2590, Galactic
// Adventures 0x007f2650 (RunCameraScript's reads, 0x00b0f660 and 0x00b0f5c0).
constexpr uintptr_t kGetVarSpore = 0x007f2590, kGetVarGa = 0x007f2650;
// cTerrainCameraController: the distance's cInterpolationData<float> (+0xfc), its target (+0x18 in it), which
// RunCameraScript gives the program as "distance" (fld [esi+0x114] before its SetVar).
constexpr uintptr_t kDistanceTarget = 0x114;

using GetVarFn = float(__fastcall*)(void* map, void* edx, const char* name);
using SetVarFn = void(__fastcall*)(void* map, void* edx, const char* name, float value);
using RunScriptFn = void(__fastcall*)(void* camera, void* edx, float scrollX, float scrollY, float direction,
                                      float rotate, float seconds);
GetVarFn g_getVar = nullptr;
SetVarFn g_setVar = nullptr;
RunScriptFn g_runScript = nullptr;
void* g_varMap = nullptr;

void __fastcall RunCameraScript(void* camera, void* edx, float scrollX, float scrollY, float direction, float rotate,
                                float seconds)
{
    float distanceBefore = *reinterpret_cast<const float*>(static_cast<const char*>(camera) + kDistanceTarget);
    g_runScript(camera, edx, scrollX, scrollY, direction, rotate, seconds);
    float f = Scale(seconds);  // 0 for the calls without a frame (the wheel's, the zoom program's reload)
    if (f == 0.0f || f == 1.0f)
        return;
    float turn = g_getVar(g_varMap, nullptr, "keyboard_rotate");
    if (turn != 0.0f)
        g_setVar(g_varMap, nullptr, "keyboard_rotate", turn * f);
    if (direction != 0.0f && f < 1.0f) {
        float after = g_getVar(g_varMap, nullptr, "distance");
        if (distanceBefore > 0.0f && after > 0.0f && after != distanceBefore)
            g_setVar(g_varMap, nullptr, "distance", distanceBefore * std::pow(after / distanceBefore, f));
    }
}

bool StartTerrainCamera()
{
    uintptr_t getVar = api->live(IsSpore() ? kGetVarSpore : kGetVarGa);
    // VarMap::GetVar's 42 bytes (the call to the name's index, 0x007f2340 / 0x007f2400, not checked)
    if (!Matches(getVar, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x50, 0x8b, 0xf1, kCall, kAny, kAny, kAny, kAny, 0x8b, 0x4e,
                          0x30, 0x2b, 0x4e, 0x2c, 0xc1, 0xf9, 0x02, 0x3b, 0xc1, 0x77, 0x0a, 0x8b, 0x56, 0x2c, 0xd9,
                          0x04, 0x82, 0x5e, 0xc2, 0x04, 0x00, 0xd9, 0xee, 0x5e, 0xc2, 0x04, 0x00})) {
        Log("camera fixes: VarMap::GetVar is not at %08x; the tribe and civilization camera keeps its speeds",
            unsigned(getVar));
        return false;
    }
    g_getVar = reinterpret_cast<GetVarFn>(getVar);
    g_setVar = reinterpret_cast<SetVarFn>(api->find_function("VarMap::SetVar", nullptr));
    g_varMap = reinterpret_cast<void*>(api->live(kCameraVarMap));
    if (!g_setVar) {
        Log("camera fixes: VarMap::SetVar not found; the tribe and civilization camera keeps its speeds");
        return false;
    }
    if (api->hook(api->plugin, "SP::cTerrainCameraController::RunCameraScript", nullptr,
                  reinterpret_cast<void*>(&RunCameraScript), reinterpret_cast<void**>(&g_runScript)) != 0) {
        Log("camera fixes: SP::cTerrainCameraController::RunCameraScript not hooked; the tribe and civilization "
            "camera keeps its speeds");
        return false;
    }
    Log("camera fixes: the tribe and civilization camera's keyboard rotation and zoom keys go per second");
    return true;
}

// ---- 2. the editors' zoom and rotate buttons ----------------------------------------------------------------------

// Cam::ZoomBy(float) (thiscall): not in the function table. Spore 0x005a2200, Galactic Adventures 0x005a21e0.
constexpr uintptr_t kZoomBySpore = 0x005a2200, kZoomByGa = 0x005a21e0;
// The four calls in SP::cSPEditorUI::Update, from its start (the same in both games): ZoomBy(-0.015) and
// ZoomBy(0.015) (Spore 0x005de586, 0x005de5d0), AddAngle(-0.02) and AddAngle(0.02) (0x005de61a, 0x005de665).
constexpr uintptr_t kZoomCalls[] = {0x136, 0x180};
constexpr uintptr_t kAngleCalls[] = {0x1ca, 0x215};

using CamFn = void(__fastcall*)(void* cam, void* edx, float x);
using EditorUpdateFn = void(__fastcall*)(void* ui, void* edx, int ms);
CamFn g_zoomBy = nullptr, g_addAngle = nullptr;
EditorUpdateFn g_editorUpdate = nullptr;
float g_editorScale = 1.0f;  // this frame's, set by EditorUpdate

void __fastcall EditorUpdate(void* ui, void* edx, int ms)
{
    g_editorScale = ScaleMs(ms);
    g_editorUpdate(ui, edx, ms);
}

void __fastcall EditorZoomBy(void* cam, void* edx, float x)
{
    if (g_editorScale != 1.0f)
        x = std::pow(1.0f + x, g_editorScale) - 1.0f;
    g_zoomBy(cam, edx, x);
}

void __fastcall EditorAddAngle(void* cam, void* edx, float x)
{
    g_addAngle(cam, edx, x * g_editorScale);
}

bool StartEditorButtons()
{
    uintptr_t zoomBy = api->live(IsSpore() ? kZoomBySpore : kZoomByGa);
    // Cam::ZoomBy's 59 bytes (its 1.0f's address, 0x01485720 / 0x01453740, not checked)
    if (!Matches(zoomBy, {0xf3, 0x0f, 0x10, 0x44, 0x24, 0x04, 0xf3, 0x0f, 0x58, 0x05, kAny, kAny, kAny, kAny, 0xf3,
                          0x0f, 0x59, 0x41, 0x38, 0xf3, 0x0f, 0x10, 0x49, 0x5c, 0x0f, 0x2f, 0xc1, 0xf3, 0x0f, 0x11,
                          0x41, 0x38, 0x77, 0x0a, 0xf3, 0x0f, 0x10, 0x49, 0x58, 0x0f, 0x2f, 0xc8, 0x76, 0x05, 0xf3,
                          0x0f, 0x11, 0x49, 0x38, 0xc6, 0x81, 0x9c, 0x00, 0x00, 0x00, 0x01, 0xc2, 0x04, 0x00})) {
        Log("camera fixes: Cam::ZoomBy is not at %08x; the editors' buttons keep their speeds", unsigned(zoomBy));
        return false;
    }
    uintptr_t addAngle = api->find_function("Cam::AddAngle", nullptr);
    uintptr_t update = api->find_function("SP::cSPEditorUI::Update", nullptr);
    if (!addAngle || !update) {
        Log("camera fixes: Cam::AddAngle or SP::cSPEditorUI::Update not found; the editors' buttons keep their "
            "speeds");
        return false;
    }
    for (uintptr_t at : kZoomCalls)
        if (!IsCallTo(update + at, zoomBy)) {
            Log("camera fixes: SP::cSPEditorUI::Update+%x is not a call to Cam::ZoomBy; the editors' buttons keep "
                "their speeds", unsigned(at));
            return false;
        }
    for (uintptr_t at : kAngleCalls)
        if (!IsCallTo(update + at, addAngle)) {
            Log("camera fixes: SP::cSPEditorUI::Update+%x is not a call to Cam::AddAngle; the editors' buttons keep "
                "their speeds", unsigned(at));
            return false;
        }
    g_zoomBy = reinterpret_cast<CamFn>(zoomBy);
    g_addAngle = reinterpret_cast<CamFn>(addAngle);
    if (api->hook(api->plugin, "SP::cSPEditorUI::Update", nullptr, reinterpret_cast<void*>(&EditorUpdate),
                  reinterpret_cast<void**>(&g_editorUpdate)) != 0) {
        Log("camera fixes: SP::cSPEditorUI::Update not hooked; the editors' buttons keep their speeds");
        return false;
    }
    // The calls go to the functions' entries, through any hook on them. With the Update hook in place and the
    // scale at 1 until its first call, each redirected call does what the game's did until then.
    bool ok = true;
    for (uintptr_t at : kZoomCalls)
        ok = RedirectCall(update + at, reinterpret_cast<const void*>(&EditorZoomBy)) && ok;
    for (uintptr_t at : kAngleCalls)
        ok = RedirectCall(update + at, reinterpret_cast<const void*>(&EditorAddAngle)) && ok;
    if (!ok)
        Log("camera fixes: a call in SP::cSPEditorUI::Update could not be changed (VirtualProtect failed)");
    else
        Log("camera fixes: the editors' zoom and rotate buttons go per second");
    return ok;
}

// ---- 3. the creature stage's automatic swing ----------------------------------------------------------------------

// The constants ManageAutoCameraMovement reads (the same addresses and values in both games), and where in it the
// instructions that read them keep their addresses: an instruction's 4 opcode bytes, then the address.
constexpr uintptr_t kSwingRiseAddress = 0x015827dc;  // 0.0012f: sAutoThetaSpeed's most rise a frame
constexpr uintptr_t kSwingFallAddress = 0x015827e0;  // 0.009f: its most fall a frame
constexpr uintptr_t kSwingCapAddress = 0x015827ac;   // 0.1f: the most the camera turns a frame (radians)
constexpr float kSwingRise = 0.0012f, kSwingFall = 0.009f, kSwingCap = 0.1f;
struct ConstantRead {
    uintptr_t offset;      // of the address in ManageAutoCameraMovement (0x00d22300)
    uint8_t opcode[4];
    uintptr_t constant;
};
const ConstantRead kSwingReads[] = {
    {0x865, {0xf3, 0x0f, 0x10, 0x15}, kSwingRiseAddress},  // 0x00d22b61 movss xmm2, [rise]
    {0x871, {0xf3, 0x0f, 0x5c, 0x05}, kSwingFallAddress},  // 0x00d22b6d subss xmm0, [fall]
    {0xa38, {0xf3, 0x0f, 0x10, 0x0d}, kSwingCapAddress},   // 0x00d22d34 movss xmm1, [cap] (then negated)
    {0xa65, {0xf3, 0x0f, 0x5d, 0x05}, kSwingCapAddress},   // 0x00d22d61 minss xmm0, [cap]
};

using SwingFn = void(__fastcall*)(void* camera, void* edx, float seconds);
SwingFn g_swing = nullptr;
// The values the function reads instead of the game's constants: set each call, the game's own at 33 ms frames.
float g_swingRise = kSwingRise, g_swingFall = kSwingFall, g_swingCap = kSwingCap;

const float* SwingCopy(uintptr_t constant)
{
    return constant == kSwingRiseAddress ? &g_swingRise : constant == kSwingFallAddress ? &g_swingFall : &g_swingCap;
}

void __fastcall ManageAutoCameraMovement(void* camera, void* edx, float seconds)
{
    float f = Scale(seconds);
    g_swingRise = kSwingRise * f * f;
    g_swingFall = kSwingFall * f * f;
    g_swingCap = kSwingCap * f;
    g_swing(camera, edx, seconds);
}

bool StartCreatureSwing()
{
    uintptr_t fn = api->find_function("SP::cCreatureCamera::ManageAutoCameraMovement", nullptr);
    if (!fn) {
        Log("camera fixes: SP::cCreatureCamera::ManageAutoCameraMovement not found; the creature camera's swing "
            "keeps its speed");
        return false;
    }
    for (uintptr_t constant : {kSwingRiseAddress, kSwingFallAddress, kSwingCapAddress}) {
        float game = *reinterpret_cast<const float*>(api->live(constant));
        if (game != *SwingCopy(constant)) {
            Log("camera fixes: the constant at %08x is %g, not %g; the creature camera's swing keeps its speed",
                unsigned(constant), double(game), double(*SwingCopy(constant)));
            return false;
        }
    }
    for (const ConstantRead& r : kSwingReads) {
        uintptr_t at = fn + r.offset;
        uint32_t address;
        memcpy(&address, reinterpret_cast<const void*>(at), 4);
        if (memcmp(reinterpret_cast<const void*>(at - 4), r.opcode, 4) != 0 || address != api->live(r.constant)) {
            Log("camera fixes: ManageAutoCameraMovement+%x does not read %08x; the creature camera's swing keeps its "
                "speed", unsigned(r.offset), unsigned(r.constant));
            return false;
        }
    }
    if (api->hook(api->plugin, "SP::cCreatureCamera::ManageAutoCameraMovement", nullptr,
                  reinterpret_cast<void*>(&ManageAutoCameraMovement), reinterpret_cast<void**>(&g_swing)) != 0) {
        Log("camera fixes: ManageAutoCameraMovement not hooked; the creature camera's swing keeps its speed");
        return false;
    }
    bool ok = true;
    for (const ConstantRead& r : kSwingReads)
        ok = Write32(fn + r.offset, uint32_t(reinterpret_cast<uintptr_t>(SwingCopy(r.constant)))) && ok;
    if (!ok)
        Log("camera fixes: ManageAutoCameraMovement could not be changed (VirtualProtect failed)");
    else
        Log("camera fixes: the creature camera's automatic swing goes per second");
    return ok;
}

}  // namespace

bool StartCameraFixes()
{
    if (strcmp(api->build, "spore-2024") != 0 && strcmp(api->build, "ga-2024") != 0) {
        Log("camera fixes: no addresses for build %s; the camera keeps the game's speeds", api->build);
        return false;
    }
    bool terrain = StartTerrainCamera();
    bool editor = StartEditorButtons();
    bool swing = StartCreatureSwing();
    return terrain || editor || swing;
}

}  // namespace graphics

// Editor events for scripts, from SP::cAppModeEditorBase, the app mode every editor is (creature, cell, building,
// vehicle, ...). Scripts subscribe with editor.on (script.cpp registers them as "editor.<name>"):
//
//   editor.on("enter", function(e) print(e.config, e.mode) end)   -- after the editor has opened
//   editor.on("leave", function(e) ... end)                        -- before it closes
//   editor.on("partFromPalette", function(e) ... end)              -- a part picked from the palette, before it is
//                                                                   -- paid for
//   e.config: which editor ("creature", "cell", "building", "vehicleMilitaryLand", ... or "0x<id>"), e.configId (number),
//   e.mode: "parts", "paint", "play" (or "modeN")
//
// Hooks (thiscall; the debug database's signatures, checked against the shipped code's ret sizes):
//   Activate()                    bool, ret        vtable slot 6 of the cIAppMode interface
//   Deactivate()                  void, ret        vtable slot 7
//   PurchaseBlock(cSPEditorBlock*) void, ret 4     its only caller is HandlePaletteItemTriggerMessage
// Fields, each proven by a byte-exact function in the decompilation (the generated cAppModeEditorBase header is
// wrong past 0x150; see docs/creature-editor.md):
//   editor +0x1cc launch data (cEditorLaunchData*), launch data +0xc the editor config: SetCurrentConfig (0x00579720);
//     cleared before Deactivate, so leave reports the config remembered on Activate
//   editor +0x31c editor mode, 0 parts / 1 paint / 2 play: ShowTutorial (0x00572260) switches on it
// Not yet: parts removed, and parts added other than from the palette. They go through cSPEditorModel, whose
// functions the decompilation can't place yet.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "lua.h"
#include "lualib.h"
#include "guard.h"

#include "core.h"

namespace ribosome {

namespace {

struct ConfigName {
    unsigned id;
    const char* name;
};
// SP::Editor::eEditorConfig, from the debug database (the first name where two share a value).
const ConfigName kConfigs[] = {
    {0x3615a30bu, "cell"},
    {0x09cce4e3u, "cellLevel0"},
    {0x09cce4e2u, "cellLevel1"},
    {0x09cce4e1u, "cellLevel2"},
    {0x09cce4e0u, "cellLevel3"},
    {0xe46c381eu, "cellToCreature"},
    {0x465c50bau, "creature"},
    {0x312e9d6au, "creatureSmall"},
    {0x281f5960u, "creatureMedium"},
    {0x290adaceu, "creatureLarge"},
    {0x5bf8f774u, "creatureCSA"},
    {0xb7af8ff8u, "creatureInSpaceGame"},
    {0x156276d1u, "tribalAccessories"},
    {0x247e2615u, "tribalAccessoriesCSA"},
    {0x9adf00a9u, "civAccessories"},
    {0xd817cd63u, "building"},
    {0x99e92f05u, "buildingCityHall"},
    {0x4e3f7777u, "buildingHouse"},
    {0xbdd15f3du, "buildingFarm"},
    {0x8707be7du, "buildingFactory"},
    {0x72c49181u, "buildingEntertainment"},
    {0x99f87089u, "vehicle"},
    {0x7d433fadu, "vehicleMilitaryLand"},
    {0x8f963dcbu, "vehicleMilitaryWater"},
    {0x441cd3e6u, "vehicleMilitaryAir"},
    {0x9ad7d4aau, "vehicleCulturalLand"},
    {0x1f2a25b6u, "vehicleCulturalWater"},
    {0x449c040fu, "vehicleCulturalAir"},
    {0xf670aa43u, "vehicleEconomicLand"},
    {0x2a5147a9u, "vehicleEconomicWater"},
    {0x1a4e0708u, "vehicleEconomicAir"},
    {0xc0b74287u, "vehicleHarvester"},
    {0xbc1041e6u, "vehicleColonyLand"},
    {0xc15695dau, "vehicleColonyWater"},
    {0x2090a11bu, "vehicleColonyAir"},
    {0x37e82da1u, "spaceAccessories"},
    {0x96b24187u, "uFO"},
    {0x1c7eca95u, "flora"},
    {0x38f796adu, "playMode"},
    {0xffffffffu, "basedOnModelType"},
};
const char* const kModes[] = {"parts", "paint", "play"};

constexpr uintptr_t kLaunchData = 0x1cc, kLaunchConfig = 0xc, kEditorMode = 0x31c;

using ActivateFn = bool(__fastcall*)(void* self, void* edx);
using DeactivateFn = void(__fastcall*)(void* self, void* edx);
using PurchaseBlockFn = void(__fastcall*)(void* self, void* edx, void* block);
ActivateFn g_activate = nullptr;
DeactivateFn g_deactivate = nullptr;
PurchaseBlockFn g_purchaseBlock = nullptr;

template <class T> T Field(uintptr_t obj, uintptr_t off, T fallback)
{
    T v = fallback;
    if (obj)
        ReadMem(obj + off, &v, sizeof v);
    return v;
}

// The config seen while the editor was open: by Deactivate the game has already cleared the launch data (seen in
// the game: 0 on every leave), so leave reports the config the editor had.
void* g_openEditor = nullptr;
unsigned g_openConfig = 0;

void FillEditor(lua_State* L, void* self)
{
    uintptr_t editor = reinterpret_cast<uintptr_t>(self);
    uintptr_t launch = Field<uintptr_t>(editor, kLaunchData, 0);
    unsigned config = Field<unsigned>(launch, kLaunchConfig, 0);
    if (config && self)
        g_openEditor = self, g_openConfig = config;
    else if (!config && self == g_openEditor)
        config = g_openConfig;
    int mode = Field<int>(editor, kEditorMode, -1);
    const char* name = nullptr;
    for (const ConfigName& c : kConfigs)
        if (c.id == config) {
            name = c.name;
            break;
        }
    if (name)
        lua_pushstring(L, name);
    else
        lua_pushfstring(L, "0x%08x", config);
    lua_setfield(L, -2, "config");
    lua_pushnumber(L, config);
    lua_setfield(L, -2, "configId");
    if (mode >= 0 && mode < (int)(sizeof kModes / sizeof *kModes))
        lua_pushstring(L, kModes[mode]);
    else
        lua_pushfstring(L, "mode%d", mode);
    lua_setfield(L, -2, "mode");
}

bool __fastcall Activate(void* self, void* edx)
{
    bool ok = g_activate(self, edx);
    if (ok) {
        unsigned config = Field<unsigned>(Field<uintptr_t>(reinterpret_cast<uintptr_t>(self), kLaunchData, 0),
                                          kLaunchConfig, 0);
        if (config)
            g_openEditor = self, g_openConfig = config;
    }
    if (ok && HasHandlers("editor.enter"))
        EmitEvent("editor.enter", [&](lua_State* L) { FillEditor(L, self); }, nullptr);
    return ok;
}

void __fastcall Deactivate(void* self, void* edx)
{
    if (HasHandlers("editor.leave"))
        EmitEvent("editor.leave", [&](lua_State* L) { FillEditor(L, self); }, nullptr);
    g_deactivate(self, edx);
}

void __fastcall PurchaseBlock(void* self, void* edx, void* block)
{
    if (block && HasHandlers("editor.partFromPalette"))
        EmitEvent("editor.partFromPalette", [&](lua_State* L) { FillEditor(L, self); }, nullptr);
    g_purchaseBlock(self, edx, block);
}

DWORD WINAPI Install(void*)
{
    for (int i = 0; i < 600 && !Renderer(); ++i)
        Sleep(1000);
    // Hooked only once a script handles an editor event (a handler added later, from a task, installs them then);
    // all three together, since leave needs the config Activate remembers.
    auto wanted = [] {
        return HasHandlers("editor.enter") || HasHandlers("editor.leave") || HasHandlers("editor.partFromPalette");
    };
    if (!wanted()) {
        Log("editor: no script handles editor events yet; the editor left alone until one does");
        while (!wanted())
            Sleep(250);
    }
    HookFunction("ribosome (editor events)", "SP::cAppModeEditorBase::Activate", nullptr,
                 reinterpret_cast<void*>(&Activate), reinterpret_cast<void**>(&g_activate));
    HookFunction("ribosome (editor events)", "SP::cAppModeEditorBase::Deactivate", nullptr,
                 reinterpret_cast<void*>(&Deactivate), reinterpret_cast<void**>(&g_deactivate));
    HookFunction("ribosome (editor events)", "SP::cAppModeEditorBase::PurchaseBlock", nullptr,
                 reinterpret_cast<void*>(&PurchaseBlock), reinterpret_cast<void**>(&g_purchaseBlock));
    return 0;
}

}  // namespace

void StartEditorEvents(const GameBuild&)
{
    HANDLE t = CreateThread(nullptr, 0, Install, nullptr, 0, nullptr);
    if (t)
        CloseHandle(t);
}

}  // namespace ribosome

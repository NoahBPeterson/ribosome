// Editor events for scripts, from SP::cAppModeEditorBase, the app mode every editor is (creature, cell, building,
// vehicle, ...). Scripts subscribe with editor.on (script.cpp registers them as "editor.<name>"):
//
//   editor.on("enter", function(e) print(e.config, e.mode) end)   -- after the editor has opened
//   editor.on("leave", function(e) ... end)                        -- before it closes
//   editor.on("partFromPalette", function(e) ... end)              -- a part picked from the palette, before it is
//                                                                   -- paid for
//   editor.open("flora")                                            -- open an editor (a config name or id) on a new
//                                                                   -- creation: true, or false and why not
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

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>
#include <cstring>

#include "lua.h"
#include "lualib.h"
#include "guard.h"

#include "core.h"

// Where the function it is used in returns to.
#ifdef _MSC_VER
#include <intrin.h>
#define CALLED_FROM() reinterpret_cast<uintptr_t>(_ReturnAddress())
#else
#define CALLED_FROM() reinterpret_cast<uintptr_t>(__builtin_return_address(0))
#endif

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

template <class R, class... A> R Virtual(void* obj, int slot, A... args)
{
    void** vtbl = *static_cast<void***>(obj);
    return reinterpret_cast<R(__fastcall*)(void*, void*, A...)>(vtbl[slot])(obj, nullptr, args...);
}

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

// editor.open: SP::Editor::Launch(cEditorLaunchData*), the launcher every editor button goes through
// (src/game/SPBake/SPEditorLauncher.cpp in the decompilation). The launch data is the game's own object, made with
// its allocator and constructor; Launch posts it to the message server, which keeps a reference.
//   launch data: +0 IMessageRC vtable (1 AddRef, 2 Release), +0xc config, +0x10 model key (zero: a new creation),
//   +0x34 can switch editor, +0x36/+0x37/+0x38 Load/Save/New buttons, +0x3c/+0x3d, +0x64 (as the keyed Launch sets
//   them for an editor that can switch; 0x005a94d0)
constexpr uint32_t kLaunchDataSize = 0x9c, kOperatorNewSize = 42;
struct {
    bool tried = false;
    uintptr_t opNew = 0, ctor = 0, launch = 0;
} gl;

uintptr_t Checked(const char* name)
{
    uintptr_t a = FindFunction(name);
    return a && VerifyFunction(name, a) ? Live(a) : 0;
}


// The galaxy screen's Create menu: its UI messages go to SP::cGalaxyGameEntryImpl::HandleUIMessage (0x00de1ae0;
// tools/names.tsv), which acts on button clicks (message type 0x287259f6 at +8; the window at +0, its id from vtable
// slot 7) by the window's id and returns false for ids it doesn't know. A button a mod's layout adds there has such
// an id: its handlers run, and the message counts as handled.
using UIMessageFn = bool(__fastcall*)(void* self, void* edx, void* arg, void* msg);
UIMessageFn g_uiMessage = nullptr;
constexpr uint32_t kButtonClick = 0x287259f6;
// Titles for mods' Create menu buttons (editor.createButton's third argument): while the pointer is on one, the
// menu's own title ("Choose A Creator", window 0x05b82168, seen in a dump of the open menu) reads it instead.
constexpr uint32_t kMsgMouseEnter = 0x1b, kMsgMouseLeave = 0x1c, kMenuTitle = 0x05b82168;
std::map<unsigned, std::wstring> g_buttonTitles;
std::wstring g_menuTitle;  // the menu's own title while ours shows; empty otherwise

// The title near `button` shows `title`, or (null) its own again.
void ShowButtonTitle(void* button, const std::wstring* title)
{
    void* w = UiWindowNear(button, kMenuTitle);
    if (!w)
        return;
    if (title) {
        if (g_menuTitle.empty())
            if (const wchar_t* t = Virtual<const wchar_t*>(w, 15))
                g_menuTitle = t;
        Virtual<void>(w, 32, title->c_str());
    } else if (!g_menuTitle.empty()) {
        Virtual<void>(w, 32, g_menuTitle.c_str());
        g_menuTitle.clear();
    }
}

bool __fastcall UIMessage(void* self, void* edx, void* arg, void* msg)
{
    uint32_t type = 0;
    void* window = nullptr;
    if (msg) {
        ReadMem(reinterpret_cast<uintptr_t>(msg) + 8, &type, sizeof type);
        ReadMem(reinterpret_cast<uintptr_t>(msg), &window, sizeof window);
    }
    // only these messages' first field is the window (asking another message's first field for an ID stopped the
    // click from opening the editor)
    if (window && !g_buttonTitles.empty() && (type == kMsgMouseEnter || type == kMsgMouseLeave || type == kButtonClick)) {
        auto it = g_buttonTitles.find(Virtual<unsigned>(window, 7));
        if (it != g_buttonTitles.end() && type == kMsgMouseEnter)
            ShowButtonTitle(window, &it->second);
        else if (it != g_buttonTitles.end())
            ShowButtonTitle(window, nullptr);  // left, or clicked: the menu's own title again
    }
    if (type == kButtonClick && window) {
        unsigned id = Virtual<unsigned>(window, 7);
        char name[48];
        snprintf(name, sizeof name, "editor.createButton.%08x", id);
        if (HasHandlers(name)) {
            EmitEvent(name, [&](lua_State* L) { lua_pushnumber(L, id); lua_setfield(L, -2, "id"); }, nullptr);
            return true;
        }
    }
    return g_uiMessage(self, edx, arg, msg);
}

}  // namespace

// editor.fixFloraPaint: three places where the game paints a plant (type 0x438f6347) its own way, with parts of
// the plant pipeline that never shipped or that wash its paint out. Each patch goes to the creature's way; the
// function is checked against its fingerprint and the bytes against the expected instruction first.
//   SP::cSPEditorSkinManager::UpdatePaintedSkin +0x6e   `mov byte ptr [ebp-5], 5`: paint tag 5, whose shaders
//     never shipped (a painted plant draws black); 7, the creature's.
//   nSPSkinner::cPaintSystem::HandleUpdateMessage +0x1c3 and nSPSkinner::cPaintAmbOccJob::Render +0x1d5
//     `jne` after `cmp eax, 0x438f6347`: plants take ambient-occlusion settings 0xf01f7f52 (40200100) that leave
//     the plant unpainted outside paint mode; the `jne` becomes `jmp`, so they take the creature's (0xf1cf8a9d).
struct CodePatch {
    const char* function;
    uintptr_t offset;
    unsigned char expect[4];
    int length;       // bytes to compare
    int at;           // which compared byte to change
    unsigned char value;
};
const CodePatch kFloraPaint[] = {
    {"SP::cSPEditorSkinManager::UpdatePaintedSkin", 0x6e, {0xc6, 0x45, 0xfb, 0x05}, 4, 3, 0x07},
    {"nSPSkinner::cPaintSystem::HandleUpdateMessage", 0x1c3, {0x75, 0x07}, 2, 0, 0xeb},
    {"nSPSkinner::cPaintAmbOccJob::Render", 0x1d5, {0x75, 0x0d}, 2, 0, 0xeb},
};

int EditorFixFloraPaint(lua_State* L)
{
    static int done = -1;
    if (done < 0) {
        int applied = 0;
        unsigned char* sites[3] = {};
        for (int i = 0; i < 3; ++i) {     // check all three before changing any
            const CodePatch& c = kFloraPaint[i];
            uintptr_t f = FindFunction(c.function);
            unsigned char* p = f && VerifyFunction(c.function, f) ? reinterpret_cast<unsigned char*>(Live(f) + c.offset) : nullptr;
            if (p && memcmp(p, c.expect, c.length) == 0)
                sites[i] = p;
            else
                Log("editor: %s isn't as expected; plants keep the game's own paint", c.function);
        }
        bool all = sites[0] && sites[1] && sites[2];
        for (int i = 0; all && i < 3; ++i) {
            const CodePatch& c = kFloraPaint[i];
            unsigned char* p = sites[i] + c.at;
            DWORD old;
            if (VirtualProtect(p, 1, PAGE_EXECUTE_READWRITE, &old)) {
                *p = c.value;
                VirtualProtect(p, 1, old, &old);
                FlushInstructionCache(GetCurrentProcess(), p, 1);
                ++applied;
            }
        }
        done = applied == 3 ? 1 : 0;
        if (done)
            Log("editor: plants paint the creature's way (paint tag, ambient occlusion)");
    }
    lua_pushboolean(L, done == 1);
    return 1;
}

void SetCreateButtonTitle(unsigned id, const char* title)
{
    const char* utf8 = Word("ribosome", title, title);  // one of Ribosome's words, in the game's language; or as is
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1)
        MultiByteToWideChar(CP_UTF8, 0, utf8, -1, &w[0], n);
    g_buttonTitles[id] = w;
}

void WatchCreateButtons()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    HookFunction("ribosome (Create menu buttons)", "SP::cGalaxyGameEntryImpl::HandleUIMessage", nullptr,
                 reinterpret_cast<void*>(&UIMessage), reinterpret_cast<void**>(&g_uiMessage));
}


int EditorOpen(lua_State* L)
{
    unsigned config = 0;
    if (lua_type(L, 1) == LUA_TNUMBER)
        config = (unsigned)luaL_checknumber(L, 1);
    else {
        const char* name = luaL_checkstring(L, 1);
        for (const ConfigName& c : kConfigs)
            if (_stricmp(c.name, name) == 0) {
                config = c.id;
                break;
            }
        if (!config)
            luaL_error(L, "unknown editor '%s' (a name like \"creature\" or \"flora\", or a config id)", name);
    }
    uint32_t key[3] = {0, 0, 0};  // instance, type, group: the creation to open (none: a new one)
    if (!lua_isnoneornil(L, 2)) {
        const char* k = luaL_checkstring(L, 2);
        unsigned g = 0, i = 0, t = 0;
        if (sscanf(k, "%x!%x.%x", &g, &i, &t) != 3)
            luaL_error(L, "model key '%s' isn't GROUP!INSTANCE.TYPE in hex", k);
        key[0] = i, key[1] = t, key[2] = g;
    }
    auto fail = [&](const char* why) {
        Log("editor: not opened: %s", why);
        lua_pushboolean(L, false);
        lua_pushstring(L, why);
        return 2;
    };
    if (!gl.tried) {
        gl.tried = true;
        uintptr_t n = FindFunctionOfSize("operator new", kOperatorNewSize);
        gl.opNew = n && VerifyFunction("operator new", n) ? Live(n) : 0;
        gl.ctor = Checked("SP::Editor::cEditorLaunchData::cEditorLaunchData");
        gl.launch = Checked("SP::Editor::Launch");
    }
    if (!gl.opNew || !gl.ctor || !gl.launch)
        return fail("the game's editor launcher wasn't found in this build");
    using NewFn = void*(__cdecl*)(uint32_t, const char*, int, int, int, int);
    using CtorFn = void*(__fastcall*)(void*, void*);
    using LaunchFn = bool(__cdecl*)(void*);
    using RefFn = int(__fastcall*)(void*, void*);
    static const char kAllocName[] = "Ribosome";
    char* data = static_cast<char*>(reinterpret_cast<NewFn>(gl.opNew)(kLaunchDataSize, kAllocName, 0, 0, 0, 0));
    if (!data)
        return fail("out of memory");
    reinterpret_cast<CtorFn>(gl.ctor)(data, nullptr);
    void** vt = *reinterpret_cast<void***>(data);
    reinterpret_cast<RefFn>(vt[1])(data, nullptr);  // our reference
    *reinterpret_cast<uint32_t*>(data + 0xc) = config;
    memcpy(data + 0x10, key, 12);
    data[0x34] = 1;
    data[0x36] = data[0x37] = data[0x38] = 1;
    data[0x3c] = data[0x3d] = 0;
    data[0x64] = 1;
    bool ok = reinterpret_cast<LaunchFn>(gl.launch)(data);
    reinterpret_cast<RefFn>(vt[2])(data, nullptr);
    if (!ok)
        return fail("the game refused to launch it");
    Log("editor: opening 0x%08x on %08x!%08x.%08x", config, key[2], key[0], key[1]);
    lua_pushboolean(L, true);
    return 1;
}


// editor.fixPlantSizes: the plant editor's size list (small, medium, large), as Maxis left it. SP::cSPEditorUI::Init
// fills a list box (window 0xd0353720, grid 0x503517b0) with the editor's model types when it has more than one
// (only the plant editor's setup has: FloraSmall, FloraMedium, FloraLarge), each row's value its type. The game
// sets the model's type from a clicked row (seen in the game, 2026-12-14: a plant saved after clicking the third
// row was large), but nothing in the editor changes, the rows read "FloraSmall", and opening a medium or large
// plant scrolls the list so that only its row shows, under a scroll bar. Ribosome gives the rows words (each row's
// value set again after: new text clears it, and a plant saved with a cleared row has no type at all) and,
// once the list has scrolled, scrolls it back to show all three. The type decides where a plant grows (a planet
// takes plants of each size) and how big it is drawn there.
// From the shipped code (both builds: the fields by the functions that use them, the functions by name):
//   SP::cSPEditorUI::Init(app, int, uint, int) thiscall, ret 0x10: ui +0x5c the editor, +0x74 the IWinGrid
//   SP::cSPEditorUI::Shutdown() thiscall, ret
//   editor +0x334/+0x338 the model types (vector of uint32; Init lists them), +0x98 the model, model +0x58 its
//     type (cAppModeEditorBase gives a model of type 0 the first of the list)
//   IWinGrid (EA::UTFWinControls::WinGrid vtable 0x01442bd0): 5 Refresh(), 30 ScrollCellsVertically(rows),
//     105 SetCellTextValue(col, row, text, 0, 1, 0) and 112 SetCellExtraData(col, row, value) as Init calls them
namespace {

using UiInitFn = bool(__fastcall*)(void* self, void* edx, void* app, int a2, unsigned a3, int a4);
using UiShutdownFn = void(__fastcall*)(void* self, void* edx);
UiInitFn g_uiInit = nullptr;
UiShutdownFn g_uiShutdown = nullptr;
void* volatile g_sizeUi = nullptr;  // the editor UI whose list is a plant's sizes, while it is up
volatile DWORD g_sizeUiClosed = 0;  // when it last went down
int g_sizeRow = -2;                 // the row last seen selected; -2: not yet synced with the model

constexpr uintptr_t kUiEditor = 0x5c, kUiGrid = 0x74, kEditorModel = 0x98, kModelType = 0x58;
constexpr uintptr_t kTypesBegin = 0x334, kTypesEnd = 0x338;
constexpr uint32_t kPlantSizes[3] = {0xbcd73e89, 0xb8669ec9, 0x37148141};  // FloraSmall, Medium, Large

std::wstring WideWord(const char* key, const char* english)
{
    const char* s = Word("ribosome", key, english);
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1)
        MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n);
    return w;
}

// The editor's model types, when they are the plant sizes; empty otherwise.
std::vector<uint32_t> SizeTypes(uintptr_t editor)
{
    std::vector<uint32_t> types;
    uintptr_t b = Field<uintptr_t>(editor, kTypesBegin, 0), e = Field<uintptr_t>(editor, kTypesEnd, 0);
    if (!b || e < b || e - b > 16 * 4)
        return {};
    for (uintptr_t p = b; p < e; p += 4)
        types.push_back(Field<uint32_t>(p, 0, 0));
    bool plants = types.size() > 1;
    for (uint32_t t : types)
        plants = plants && std::find(std::begin(kPlantSizes), std::end(kPlantSizes), t) != std::end(kPlantSizes);
    return plants ? types : std::vector<uint32_t>{};
}

bool __fastcall UiInit(void* self, void* edx, void* app, int a2, unsigned a3, int a4)
{
    bool ok = g_uiInit(self, edx, app, a2, a3, a4);
    uintptr_t ui = reinterpret_cast<uintptr_t>(self);
    void* grid = Field<void*>(ui, kUiGrid, nullptr);
    std::vector<uint32_t> types = SizeTypes(Field<uintptr_t>(ui, kUiEditor, 0));
    if (ok && grid && !types.empty()) {
        static const char* const keys[3] = {"editor.plant_small", "editor.plant_medium", "editor.plant_large"};
        static const char* const english[3] = {"Small plant", "Medium plant", "Large plant"};
        for (size_t row = 0; row < types.size(); ++row) {
            int i = int(std::find(std::begin(kPlantSizes), std::end(kPlantSizes), types[row]) - std::begin(kPlantSizes));
            std::wstring text = WideWord(keys[i], english[i]);
            Virtual<void>(grid, 105, 0, int(row), text.c_str(), 0, 1, 0);
            Virtual<void>(grid, 112, 0, int(row), reinterpret_cast<void*>(uintptr_t(types[row])));  // new text, new cell
        }
        g_sizeRow = -2;
        g_sizeUi = self;
    }
    return ok;
}

void __fastcall UiShutdown(void* self, void* edx)
{
    if (self == g_sizeUi)
        g_sizeUiClosed = GetTickCount(), g_sizeUi = nullptr;
    g_uiShutdown(self, edx);
}

}  // namespace

// Each frame, on the game's thread (d3dhooks.cpp's AfterPresent): a second after the editor has given the model its
// type (by then the list has scrolled to the plant's row), scroll the list back to its first row; then log the size
// the player picks.
// A plant's fruit: the parts with the fruit capability (0xd00f0ffb; the game's seven fruit parts have it), from the
// editor's model. Layouts (cross-checked with the model and size fields above): model +0x18 the parts, a vector of
// pointers; a part's place +0x48 (x, y, z: z is height above the ground), its capabilities +0xc0c (a vector of
// 0x14-byte entries whose first field is the capability's property id).
struct FruitCount {
    int parts = 0, fruit = 0, low = 0, underground = 0;  // low: below 1.25 (a small plant's, in creatures' reach)
};
constexpr uintptr_t kModelParts = 0x18, kPartPlace = 0x48, kPartCaps = 0xc0c;
constexpr uint32_t kFruitCapability = 0xd00f0ffb;

bool CountFruit(uintptr_t model, FruitCount& out)
{
    uintptr_t b = Field<uintptr_t>(model, kModelParts, 0), e = Field<uintptr_t>(model, kModelParts + 4, 0);
    if (!b || e < b || (e - b) / 4 > 4096)
        return false;
    for (uintptr_t q = b; q < e; q += 4) {
        uintptr_t part = Field<uintptr_t>(q, 0, 0);
        if (!part)
            continue;
        ++out.parts;
        uintptr_t cb = Field<uintptr_t>(part, kPartCaps, 0), ce = Field<uintptr_t>(part, kPartCaps + 4, 0);
        if (!cb || ce < cb || (ce - cb) / 0x14 > 64)
            continue;
        for (uintptr_t c = cb; c < ce; c += 0x14)
            if (Field<uint32_t>(c, 0, 0) == kFruitCapability) {
                float z = Field<float>(part, kPartPlace + 8, 0.0f);
                ++out.fruit;
                out.low += z < 1.25f;
                out.underground += z < 0.2f;
                break;
            }
    }
    return true;
}

// What keeps creatures from eating a plant's fruit, as one of Ribosome's words; null when nothing does. Small and
// medium plants need 3 fruit (a small plant's within creatures' reach, below 1.25), and none underground; large
// plants (trees) need none. These rules are Flora Editor Reconstruction's (MIT; see mods/flora-editor/LICENSE-FER).
const char* FruitProblem(uint32_t size, const FruitCount& f)
{
    bool small = size == kPlantSizes[0], medium = size == kPlantSizes[1];
    if (!(small || medium) || f.parts < 3)
        return nullptr;
    if (f.fruit < 3)
        return "editor.fruit_few";
    if (small && f.low < 3)
        return "editor.fruit_high";
    if (f.underground)
        return "editor.fruit_underground";
    return nullptr;
}

std::string FruitText(uint32_t size, const FruitCount& f, bool saving)
{
    char head[96];
    snprintf(head, sizeof head, Word("ribosome", "editor.fruit", "Fruit: %d"), f.fruit);
    std::string out = head;
    if (const char* p = FruitProblem(size, f)) {
        out += ". ";
        out += Word("ribosome", p, p);
        if (saving)
            out += std::string(". ") + Word("ribosome", "editor.fruit_planets", "editor.fruit_planets");
    }
    return out;
}

bool g_fruitOn = false;  // editor.checkPlantFruit

// Each frame: a notice when the plant's fruit (or what's wrong with it) has changed and stayed so for half a second,
// with no part being dragged.
void FruitFrame(uintptr_t editor, uintptr_t model, uint32_t size)
{
    constexpr uintptr_t kMovingPart = 0xd0;  // the part the player is dragging, if any
    if (Field<uintptr_t>(editor, kMovingPart, 0))
        return;  // mid-drag: the part isn't where it will be
    static uintptr_t lastModel = 0;
    static std::string shown, pending;
    static DWORD since = 0;
    FruitCount f;
    if (!g_fruitOn || !CountFruit(model, f))
        return;
    if (model != lastModel)
        lastModel = model, shown.clear(), pending.clear();
    std::string text = FruitText(size, f, false);
    if (text != pending)
        pending = text, since = GetTickCount();
    if (pending != shown && GetTickCount() - since > 500) {
        bool first = shown.empty();
        shown = pending;
        if (!first || FruitProblem(size, f))  // on opening, only when something is wrong
            ShowNotice(shown, 6);
    }
}

// SP::cSPEditorModelValidity::TestBounds (0x004ef190, cdecl: the creation's resource, flags): no part above the
// setup's highest (0x2704959d), below its lowest (0x44c7f29f) or further from the middle than half its width
// (0x700db77d), unless the part's own list lets it (0x538a895). What fails it the game calls "The creation cannot be
// loaded", on Save; for a plant, Ribosome says which it was.
using BoundsFn = bool(__cdecl*)(void* resource, uint32_t* flags);
BoundsFn g_testBounds = nullptr;
const char* g_boundsProblem = nullptr;  // one of Ribosome's words, from the last test of a plant
const char* g_boundsEnglish = "";

bool __cdecl TestBounds(void* resource, uint32_t* flags)
{
    bool ok = g_testBounds(resource, flags);
    uintptr_t r = reinterpret_cast<uintptr_t>(resource);
    if (!r || std::find(std::begin(kPlantSizes), std::end(kPlantSizes), Field<uint32_t>(r, 0x18, 0)) == std::end(kPlantSizes))
        return ok;
    const char* before = g_boundsProblem;
    g_boundsProblem = nullptr;
    if (ok)
        return ok;
    float high = 0, low = 0, far2 = 0;
    for (uintptr_t b = Field<uintptr_t>(r, 0x98, 0), e = Field<uintptr_t>(r, 0x9c, 0); b && b < e; b += 0x1d8) {
        float x = Field<float>(b, 0x14, 0.0f), y = Field<float>(b, 0x18, 0.0f), z = Field<float>(b, 0x1c, 0.0f);
        high = (std::max)(high, z), low = (std::min)(low, z), far2 = (std::max)(far2, x * x + y * y);
    }
    if (low < -1.9f)  // the lowest and highest as in flora_build.cpp's Setup
        g_boundsProblem = "editor.bounds_low", g_boundsEnglish = "This plant can't be saved: a part is too far below the ground";
    else if (high > 24.0f)
        g_boundsProblem = "editor.bounds_high", g_boundsEnglish = "This plant can't be saved: a part is too high";
    else
        g_boundsProblem = "editor.bounds_far", g_boundsEnglish = "This plant can't be saved: a part is too far out from the middle";
    if (g_boundsProblem != before)
        Log("editor: the plant is out of bounds (%s): parts from %.2f to %.2f high, up to %.2f from the middle",
            g_boundsProblem, low, high, sqrtf(far2));
    return ok;
}

using DoCommandFn = bool(__fastcall*)(void* self, void* edx, int command);
DoCommandFn g_doCommand = nullptr;
constexpr int kCommandSave = 257, kCommandSaveAndQuit = 258;

// SP::cSPEditorUI::DoCommand: the first Save of a plant creatures can't eat from shows why and stays in the editor
// (the editor's Save also leaves it, which would take the warning away at once); Save again within 20 seconds, with
// the plant unchanged, saves it. Commands other than Save, and other editors, go straight through.
bool __fastcall DoCommand(void* self, void* edx, int command)
{
    static std::string warned;  // the warning last shown, for this plant as it was
    static DWORD warnedAt = 0;
    if (g_fruitOn && self && self == g_sizeUi && (command == kCommandSave || command == kCommandSaveAndQuit)) {
        uintptr_t editor = Field<uintptr_t>(reinterpret_cast<uintptr_t>(self), kUiEditor, 0);
        uintptr_t model = Field<uintptr_t>(editor, kEditorModel, 0);
        uint32_t size = Field<uint32_t>(model, kModelType, 0);
        FruitCount f;
        if (model && CountFruit(model, f) && FruitProblem(size, f)) {
            std::string text = FruitText(size, f, true);
            // one click can send two commands (Save, then Save and Quit) at once: a click is again only after a second
            DWORD since = GetTickCount() - warnedAt;
            bool same = text == warned && since < 20000, again = same && since > 1000;
            if (!again) {
                if (!same) {
                    warned = text, warnedAt = GetTickCount();
                    ShowNotice(text + ". " + Word("ribosome", "editor.fruit_again", "editor.fruit_again"), 15);
                    Log("editor: Save held back once: %s", text.c_str());
                }
                return g_doCommand(self, edx, 0);  // kCommandNone, as Flora Editor Reconstruction does
            }
            warned.clear();
            Log("editor: saving a plant creatures can't eat from, as asked: %s", text.c_str());
        }
    }
    bool did = g_doCommand(self, edx, command);
    if (self && self == g_sizeUi && (command == kCommandSave || command == kCommandSaveAndQuit) && g_boundsProblem)
        ShowNotice(Word("ribosome", g_boundsProblem, g_boundsEnglish), 10);
    return did;
}

// SP::cAppModeEditorBase::OnMouseUp (0x0058b650): on release the editor selects the pressed part through
// SetSelectedBlock, which turns away a limb (attribute 10) with a plant root or vertebra among its parents
// (0x00435d40), so no branch of a plant can be selected and none shows its length handles. In the plant editor
// Ribosome selects the limb itself first (the fix is Flora Editor Reconstruction's, MIT; mods/flora-editor/LICENSE-FER).
constexpr uintptr_t kPressedPart = 0xd0, kSelectedPart = 0xd4, kPartAttributes = 0xdc8;
constexpr uintptr_t kBoneHandles = 0x471;  // the setup's "show bone length handles"
constexpr uint32_t kLimbAttribute = 1u << 10;
using MouseUpFn = bool(__fastcall*)(void* self, void* edx, unsigned button, float x, float y, unsigned state);
MouseUpFn g_mouseUp = nullptr;
bool g_limbsOn = false;  // editor.fixPlantLimbs
using BlockSelectedFn = void(__fastcall*)(void* block, void* edx, unsigned char selected, unsigned char flag);
using BlockHandlesFn = void(__fastcall*)(void* block, void* edx);
BlockSelectedFn g_blockSelected = nullptr;  // SP::cSPEditorBlock::SetIsSelected
BlockHandlesFn g_blockHandles = nullptr;    // SP::cSPEditorBlock::AnimateOnHandles

bool IsLimb(uintptr_t part)
{
    return part && (Field<uint32_t>(part, kPartAttributes, 0) & kLimbAttribute);
}

// Puts `part` in one of the editor's part slots, with the slot's reference counts kept.
void SetPartSlot(uintptr_t editor, uintptr_t slot, uintptr_t part)
{
    uintptr_t* at = reinterpret_cast<uintptr_t*>(editor + slot);
    uintptr_t old = *at;
    if (old == part)
        return;
    if (part)
        Virtual<void>(reinterpret_cast<void*>(part), 1);  // AddRef
    *at = part;
    if (old)
        Virtual<void>(reinterpret_cast<void*>(old), 2);  // Release
}

// A press on a limb's ball (kept by Pick, below), and the limb that ball bends: the ball's part is the joint at the
// limb's end, or a limb put on it, and either has the limb as its parent (+0x33c). A click on a ball selects its limb,
// so that Delete or Backspace takes the limb off even where balls cover most of it, as on a small claw. Not the trunk,
// whose parent is the plant's root: that would take the whole plant off.
constexpr unsigned kLeftButton = 0x3e8;
constexpr uintptr_t kPartParent = 0x33c;
constexpr uint32_t kRootAttribute = 1u << 8;
uintptr_t g_pressedBall = 0;
float g_pressedAt[2] = {};

uintptr_t LimbOfBall(uintptr_t editor, uintptr_t part)
{
    uintptr_t model = Field<uintptr_t>(editor, kEditorModel, 0);
    uintptr_t b = Field<uintptr_t>(model, kModelParts, 0), e = Field<uintptr_t>(model, kModelParts + 4, 0);
    if (!b || e < b || (e - b) / 4 > 4096)
        return 0;
    for (uintptr_t q = b; q < e; q += 4)
        if (Field<uintptr_t>(q, 0, 0) == part) {  // still there
            uintptr_t limb = Field<uintptr_t>(part, kPartParent, 0), under = Field<uintptr_t>(limb, kPartParent, 0);
            bool trunk = !under || (Field<uint32_t>(under, kPartAttributes, 0) & kRootAttribute);
            return IsLimb(limb) && !trunk ? limb : 0;
        }
    return 0;
}

bool __fastcall OnMouseUp(void* self, void* edx, unsigned button, float x, float y, unsigned state)
{
    uintptr_t editor = reinterpret_cast<uintptr_t>(self);
    if (g_limbsOn && editor && Field<int>(editor, kEditorMode, -1) == 0 && Field<unsigned char>(editor, kBoneHandles, 0) &&
        !SizeTypes(editor).empty()) {
        uintptr_t pressed = Field<uintptr_t>(editor, kPressedPart, 0);
        uintptr_t before = Field<uintptr_t>(editor, kSelectedPart, 0);
        if (IsLimb(pressed) && pressed != before && g_blockSelected && g_blockHandles) {
            if (before)
                g_blockSelected(reinterpret_cast<void*>(before), nullptr, 0, 1);
            SetPartSlot(editor, kSelectedPart, pressed);
            g_blockSelected(reinterpret_cast<void*>(pressed), nullptr, 1, 1);  // as SetSelectedBlock does
            g_blockHandles(reinterpret_cast<void*>(pressed), nullptr);
        }
    }
    bool did = g_mouseUp(self, edx, button, x, y, state);
    if (button == kLeftButton && g_pressedBall) {
        uintptr_t limb = fabsf(x - g_pressedAt[0]) + fabsf(y - g_pressedAt[1]) < 4 ? LimbOfBall(editor, g_pressedBall) : 0;
        uintptr_t before = Field<uintptr_t>(editor, kSelectedPart, 0);
        g_pressedBall = 0;
        if (limb && limb != before && g_blockSelected && g_blockHandles) {
            if (before)
                g_blockSelected(reinterpret_cast<void*>(before), nullptr, 0, 1);
            SetPartSlot(editor, kSelectedPart, limb);
            g_blockSelected(reinterpret_cast<void*>(limb), nullptr, 1, 1);
            g_blockHandles(reinterpret_cast<void*>(limb), nullptr);
        }
    }
    return did;
}

// SP::cAppModeEditorBase::IsManipulatorEnabled (0x005740e0): whether the editor's setup lists a tool. The plant
// editor's leaves out the limb tool, which pulls a limb about by the ball at its end, so every limb stood straight up
// and a plant had no branches. OnMouseDown asks for that tool twice: at +0x944 for a limb under the mouse, where it
// would also take new limbs from the palette and then drop them, as they aren't joined to anything yet; and at
// +0x1210 for a limb's end ball. In the plant editor Ribosome says yes to the second only.
constexpr uint32_t kLimbTool = 0x8665f54d;  // SP::cSPEditorManipulationLimb
constexpr uintptr_t kAfterBallCheck = 0x1215;  // in OnMouseDown, where the second question returns to
using ToolEnabledFn = bool(__fastcall*)(void* self, void* edx, uint32_t tool);
ToolEnabledFn g_toolEnabled = nullptr;
uintptr_t g_mouseDown = 0;  // SP::cAppModeEditorBase::OnMouseDown

bool __fastcall ToolEnabled(void* self, void* edx, uint32_t tool)
{
    if (tool == kLimbTool && g_limbsOn && g_mouseDown &&
        CALLED_FROM() == g_mouseDown + kAfterBallCheck &&
        !SizeTypes(reinterpret_cast<uintptr_t>(self)).empty())
        return true;
    return g_toolEnabled(self, edx, tool);
}

// The balls at the ends of a plant's limbs (SP::cSPEditorHandleBallConnector), which bend them. The game sizes a ball
// by its limb's thickness, so a twig's is a speck, and shows it only while the mouse is over that limb, so the ball of
// a limb hidden inside another (as a new one is, on a joint that has one) could never be reached. In build mode
// Ribosome shows them all, at one size on the screen. From the shipped code:
//   part +0x3ec its ball; handle (IUnknown32 vtable) slot 8 SetScale(float), slot 12 SetState(state, at once);
//   handle +0x1c its state (1 hidden, 3 shown), +0x14 its model (+0x18 the model's scale), +0x4c its own scale
//   EditorUtils::GetScreenPosition(const float* place, float* x, float* y) cdecl, in the units of
//   SPUIHelpers::GetMainWindowArea(float[4]: left, top, right, bottom) cdecl
constexpr uintptr_t kPartBall = 0x3ec, kHandleState = 0x1c, kHandleModel = 0x14, kHandleScale = 0x4c, kModelScale = 0x18;
constexpr uintptr_t kEditorTool = 0x148;  // the tool at work on a part, while one is being dragged
constexpr float kBallRadius = 0.3f;  // of the ball's model at scale 1
constexpr int kBallHidden = 1, kBallShown = 3;
constexpr float kBallPixels = 9.0f;  // a ball's radius, in a window 730 high
using ScreenPositionFn = void(__cdecl*)(const float* place, float* x, float* y);
using WindowAreaFn = void*(__cdecl*)(float* leftTopRightBottom);
ScreenPositionFn g_screenPosition = nullptr;
WindowAreaFn g_windowArea = nullptr;

// How many pixels a length of 1 at `place` covers.
float PixelsPerUnit(const float* place)
{
    float x0 = 0, y0 = 0, sum = 0;
    g_screenPosition(place, &x0, &y0);
    for (int axis = 0; axis < 3; ++axis) {
        float p[3] = {place[0], place[1], place[2]}, x = 0, y = 0;
        p[axis] += 0.1f;
        g_screenPosition(p, &x, &y);
        sum += (x - x0) * (x - x0) + (y - y0) * (y - y0);
    }
    return sqrtf(sum / 2) * 10;  // of three axes at right angles, the lengths seen squared add up to 2
}

void BallsFrame(uintptr_t editor, uintptr_t model)
{
    float area[4] = {};
    if (!g_limbsOn || !g_screenPosition || !g_windowArea)
        return;
    g_windowArea(area);
    uintptr_t b = Field<uintptr_t>(model, kModelParts, 0), e = Field<uintptr_t>(model, kModelParts + 4, 0);
    if (!b || e < b || (e - b) / 4 > 4096)
        return;
    static bool shown = false;
    bool show = Field<int>(editor, kEditorMode, -1) == 0;
    if (!show && !shown)
        return;
    bool busy = Field<uintptr_t>(editor, kEditorTool, 0) != 0;
    for (uintptr_t q = b; q < e; q += 4) {
        uintptr_t part = Field<uintptr_t>(q, 0, 0), ball = part ? Field<uintptr_t>(part, kPartBall, 0) : 0;
        if (!ball || (Field<uint32_t>(part, kPartAttributes, 0) & kRootAttribute))
            continue;
        void* handle = reinterpret_cast<void*>(ball);
        int state = Field<int>(ball, kHandleState, 0);
        if (!show) {
            if (state != kBallHidden)
                Virtual<void>(handle, 12, kBallHidden, 1);
            continue;
        }
        if (state == kBallHidden && !busy)
            Virtual<void>(handle, 12, kBallShown, 1);
        uintptr_t drawn = Field<uintptr_t>(ball, kHandleModel, 0);
        float own = Field<float>(ball, kHandleScale, 0.0f), now = Field<float>(drawn, kModelScale, 0.0f);
        float perUnit = PixelsPerUnit(reinterpret_cast<const float*>(part + kPartPlace));
        if (!drawn || own <= 0 || !(perUnit > 0.01f) || !(area[3] > 0))
            continue;
        float want = kBallPixels * area[3] / 730 / perUnit / kBallRadius;
        if (fabsf(want - now) > 0.02f * want)
            Virtual<void>(handle, 8, want / own);
    }
    shown = show;
}

// SP::cAppModeEditorBase::Pick (0x0057af00): what is under the mouse, a part or a handle's model. A selected limb's
// length arrow is drawn over the ball at its end, and a limb in front can hide a ball, so in build mode a limb's ball
// wins wherever the mouse is on it, unless what was picked is a part of another kind (a leaf, a fruit). Where balls
// lie on each other, as on limbs put on the same joint, the newest limb's wins. (A ball belongs to the joint at a
// limb's end, a part of its own that isn't drawn.)
struct PickResult {
    uintptr_t part, model;
    float at[3];
    unsigned char skin;
    int hit;
};
using PickFn = PickResult*(__fastcall*)(void* self, void* edx, PickResult* out, float x, float y, int partsOnly);
PickFn g_pick = nullptr;
constexpr uintptr_t kAfterPick = 0x588a0f - 0x588570;  // where OnMouseDown's call returns

PickResult* __fastcall Pick(void* self, void* edx, PickResult* out, float x, float y, int partsOnly)
{
    PickResult* r = g_pick(self, edx, out, x, y, partsOnly);
    uintptr_t editor = reinterpret_cast<uintptr_t>(self), model = Field<uintptr_t>(editor, kEditorModel, 0);
    if (!g_limbsOn || !g_screenPosition || !g_windowArea || !r || (partsOnly & 0xff) || !model ||
        Field<int>(editor, kEditorMode, -1) != 0 || (r->part && !IsLimb(r->part) && !Field<uintptr_t>(r->part, kPartBall, 0)) || SizeTypes(editor).empty())
        return r;
    uintptr_t b = Field<uintptr_t>(model, kModelParts, 0), e = Field<uintptr_t>(model, kModelParts + 4, 0);
    if (!b || e < b || (e - b) / 4 > 4096)
        return r;
    float area[4] = {};
    g_windowArea(area);
    float reach = (kBallPixels + 2) * area[3] / 730, best = reach * reach;
    uintptr_t part = 0, ball = 0;
    for (uintptr_t q = b; q < e; q += 4) {
        uintptr_t p = Field<uintptr_t>(q, 0, 0), h = p ? Field<uintptr_t>(p, kPartBall, 0) : 0;
        if (!h || (Field<uint32_t>(p, kPartAttributes, 0) & kRootAttribute) ||
            Field<int>(h, kHandleState, kBallHidden) == kBallHidden || !Field<uintptr_t>(h, kHandleModel, 0))
            continue;
        float sx = 0, sy = 0;
        g_screenPosition(reinterpret_cast<const float*>(p + kPartPlace), &sx, &sy);
        float d = (sx - x) * (sx - x) + (sy - y) * (sy - y);
        if (d <= best)
            best = d, part = p, ball = h;
    }
    if (CALLED_FROM() == g_mouseDown + kAfterPick)
        g_pressedBall = part, g_pressedAt[0] = x, g_pressedAt[1] = y;
    if (part) {
        r->part = 0;
        r->model = Field<uintptr_t>(ball, kHandleModel, 0);
        memcpy(r->at, reinterpret_cast<const void*>(part + kPartPlace), sizeof r->at);
        r->skin = 0;
    }
    return r;
}

// SP::cAppModeEditorBase::OnMouseWheel (0x005858f0): in build mode the editor keeps every turn of the wheel, to scale
// parts, even with no part under the mouse, so the camera (which has its own wheel code) never zooms. For a plant,
// a turn with no part or handle under the mouse, and none being dragged, goes on to the camera.
constexpr size_t kMovingPart = 0xd0, kActivePart = 0xcc, kActiveHandle = 0xe4;
using MouseWheelFn = bool(__fastcall*)(void* self, void* edx, int delta, float x, float y, unsigned state, int again);
MouseWheelFn g_mouseWheel = nullptr;

bool __fastcall OnMouseWheel(void* self, void* edx, int delta, float x, float y, unsigned state, int again)
{
    uintptr_t editor = reinterpret_cast<uintptr_t>(self);
    if (g_limbsOn && editor && !SizeTypes(editor).empty()) {
        int mode = Field<int>(editor, kEditorMode, -1);  // 0 build, 1 paint (where the wheel does nothing)
        if (mode == 1 || (mode == 0 && !Field<uintptr_t>(editor, kActivePart, 0) &&
                          !Field<uintptr_t>(editor, kMovingPart, 0) && !Field<uintptr_t>(editor, kActiveHandle, 0)))
            return false;
    }
    return g_mouseWheel(self, edx, delta, x, y, state, again);
}

// SP::cBaker::BuildSkinMesh (0x004142e0): the tessellator refuses a grid of 256 or more cells along any axis, and
// the editor then keeps the skin it had. A stalk drawn out to its full length is that tall at the editor's cell
// size (0.028), so it kept a short skin (seen 2026-12-15). A refused skin is tried again with larger cells,
// by the game's own step and limit for the builds it does retry. The same goes for a bake, which the game gives up:
// so tall a plant had no models for planets.
using BuildSkinFn = bool(__fastcall*)(void* baker, void* edx, void* model, float cellSize, bool queued);
BuildSkinFn g_buildSkin = nullptr;

bool __fastcall BuildTallSkin(void* baker, void* edx, void* model, float cellSize, bool queued)
{
    bool built = g_buildSkin(baker, edx, model, cellSize, queued);
    if (g_limbsOn && cellSize > 0)
        while (!built && cellSize < 0.5f)
            built = g_buildSkin(baker, edx, model, cellSize *= 1.2f, queued);
    return built;
}

// editor.namePlants: the random-name button beside a creation's name (SP::cSPEditorNaming). The panel is given a kind
// of name when the editor opens and shows the button only for a kind that isn't 0; a click asks
// SP::cSPNameGenerator::GetName for a name of that kind. It knows stars, black holes, planets, creatures, tribes,
// cities, vehicles and buildings, and the plant editor gives none. Ribosome gives a plant's panel a kind of its own
// and makes those names: each language's name data has a list of plants (real ones: Abelia, Abies, ...), which the
// game uses only among others, for stars in some languages. New names are spelled the way the list's are, each letter
// drawn from those that follow the two before it, as the game makes its own.
// From the shipped code (spore-decomp's SPNameGenerator.cpp and SPEditorNaming.cpp):
//   GetName(wstring* out, uint kind) thiscall, ret 8, constructs out; returns it
//   LoadFileForLexicon(const Key*, vector<wstring>*, bool lower) thiscall, ret 0xc: one word a line; only the key's
//     instance is read; leaves the vector alone when there is no such file (other languages' aren't loaded)
//   generator +0x3a4: vector<wstring>, lower case, what no name may contain
//   editor +0x358 the naming panel, panel +0x20 its kind
namespace {

constexpr uintptr_t kEditorNaming = 0x358, kNamingKind = 0x20, kBannedParts = 0x3a4;
constexpr uint32_t kPlantName = 0xf10a0031, kCreatureName = 0x51aa76bb;
constexpr size_t kShortestName = 4, kLongestName = 11;
// the list of plants of each language (group 0461227d, type 024a0e52)
constexpr uint32_t kPlantWords[] = {
    0x93d938e5 /* en */, 0x4f3dcaca /* cs */, 0x503dcc2d /* da */, 0x503dcc29 /* de */, 0x513dcdac /* es */,
    0x523dcf1b /* fi */, 0x523dcf00 /* fr */, 0x543dd2ed /* hu */, 0x553dd45f /* it */, 0x5a3ddc66 /* nl */,
    0x5a3ddc65 /* no */, 0x5c3ddf5c /* pl */, 0x5c3ddf44 /* pt */, 0x5e3de223 /* ru */, 0x5f3de39f /* sv */};

struct GameString { wchar_t *begin, *end, *cap; uint32_t alloc; };
struct GameStrings { GameString *begin, *end, *cap; uint32_t alloc[2]; };
using GetNameFn = GameString*(__fastcall*)(void* self, void* edx, GameString* out, uint32_t kind);
using LoadWordsFn = void(__fastcall*)(void* self, void* edx, const uint32_t* key, GameStrings* out, bool lower);
using GameNewFn = void*(__cdecl*)(uint32_t, const char*, int, int, int, int);
GetNameFn g_getName = nullptr;
LoadWordsFn g_loadWords = nullptr;
GameNewFn g_gameNew = nullptr;
bool g_namesOn = false;

std::wstring Lower(std::wstring s)
{
    if (!s.empty())
        CharLowerBuffW(&s[0], DWORD(s.size()));
    return s;
}

std::vector<std::wstring> Words(const GameStrings& v)
{
    std::vector<std::wstring> words;
    for (GameString* s = v.begin; s && s != v.end; ++s)
        if (s->begin && s->end > s->begin)
            words.push_back(Lower(std::wstring(s->begin, s->end)));
    return words;
}

// A new plant name, or empty when the game's list of plants isn't there.
std::wstring PlantName(void* generator)
{
    static std::set<std::wstring> taken;  // the list's own words, and the names already given
    static std::map<std::pair<wchar_t, wchar_t>, std::wstring> next;
    static std::mt19937 rng(GetTickCount());
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        for (uint32_t file : kPlantWords) {
            uint32_t key[3] = {file, 0, 0};
            GameStrings list = {};  // the game's memory, kept
            g_loadWords(generator, nullptr, key, &list, false);
            std::vector<std::wstring> words = Words(list);
            if (words.empty())
                continue;
            for (const std::wstring& w : words) {
                wchar_t a = L'^', b = L'^';
                for (wchar_t c : w + L'$')
                    next[{a, b}] += c, a = b, b = c;
                taken.insert(w);
            }
            Log("editor: plant names are made from the game's list %08x (%u plants)", file, unsigned(words.size()));
            break;
        }
        if (next.empty())
            Log("editor: the game's list of plants wasn't found; plants get creatures' names");
    }
    if (next.empty())
        return {};
    std::vector<std::wstring> banned = Words(*reinterpret_cast<GameStrings*>(static_cast<char*>(generator) + kBannedParts));
    for (int tries = 0; tries < 5000; ++tries) {
        std::wstring name;
        wchar_t a = L'^', b = L'^';
        while (name.size() <= kLongestName) {
            const std::wstring& from = next[{a, b}];
            wchar_t c = from[rng() % from.size()];
            if (c == L'$')
                break;
            name += c, a = b, b = c;
        }
        if (name.size() < kShortestName || name.size() > kLongestName || taken.count(name) ||
            std::any_of(banned.begin(), banned.end(), [&](const std::wstring& x) { return name.find(x) != name.npos; }))
            continue;
        taken.insert(name);
        CharUpperBuffW(&name[0], 1);
        return name;
    }
    return {};
}

GameString* __fastcall GetName(void* self, void* edx, GameString* out, uint32_t kind)
{
    if (kind != kPlantName)
        return g_getName(self, edx, out, kind);
    std::wstring name = PlantName(self);
    uint32_t bytes = uint32_t((name.size() + 1) * sizeof(wchar_t));
    wchar_t* text = name.empty() ? nullptr : static_cast<wchar_t*>(g_gameNew(bytes, "Ribosome", 0, 0, 0, 0));
    if (!text)
        return g_getName(self, edx, out, kCreatureName);
    memcpy(text, name.c_str(), bytes);
    out->begin = text;
    out->end = text + name.size();
    out->cap = text + name.size() + 1;
    return out;
}

// The plant editor's naming panel, once it is there.
void NameFrame(uintptr_t editor)
{
    uintptr_t panel = g_namesOn ? Field<uintptr_t>(editor, kEditorNaming, 0) : 0;
    if (panel && Field<uint32_t>(panel, kNamingKind, kPlantName) == 0) {
        *reinterpret_cast<uint32_t*>(panel + kNamingKind) = kPlantName;
        Log("editor: the random-name button makes plant names");
    }
}

}  // namespace

void EditorFrame()
{
    void* self = g_sizeUi;
    if (!self)
        return;
    uintptr_t ui = reinterpret_cast<uintptr_t>(self), editor = Field<uintptr_t>(ui, kUiEditor, 0);
    void* grid = Field<void*>(ui, kUiGrid, nullptr);
    uintptr_t model = Field<uintptr_t>(editor, kEditorModel, 0);
    std::vector<uint32_t> types = SizeTypes(editor);
    uint32_t type = Field<uint32_t>(model, kModelType, 0);
    if (!grid || !model || types.empty() || !type)
        return;  // not yet: the editor gives the model its type after the UI is up
    FruitFrame(editor, model, type);
    NameFrame(editor);
    BallsFrame(editor, model);
    static const char* const kNames[3] = {"small", "medium", "large"};
    int own = int(std::find(types.begin(), types.end(), type) - types.begin());
    if (own >= int(types.size()) || own == g_sizeRow)
        return;
    static DWORD since = 0;
    if (g_sizeRow == -2 && since == 0)
        since = GetTickCount();
    if (g_sizeRow == -2 && GetTickCount() - since < 1000)
        return;
    since = 0;
    int i = int(std::find(std::begin(kPlantSizes), std::end(kPlantSizes), type) - std::begin(kPlantSizes));
    if (g_sizeRow == -2) {
        Virtual<bool>(grid, 30, -16);  // ScrollCellsVertically: back to the first row
        Virtual<bool>(grid, 5);        // Refresh
        Log("editor: the plant's size list shows all three sizes (this plant is %s)", kNames[i]);
    } else {
        Log("editor: the plant is now %s", kNames[i]);
    }
    g_sizeRow = own;
}

bool PlantEditorUp()
{
    return g_sizeUi || (g_sizeUiClosed && GetTickCount() - g_sizeUiClosed < 15000);
}

int EditorFixPlantSizes(lua_State* L)
{
    static int done = -1;
    if (done < 0) {
        bool a = HookFunction("ribosome (plant sizes)", "SP::cSPEditorUI::Init", nullptr, reinterpret_cast<void*>(&UiInit),
                              reinterpret_cast<void**>(&g_uiInit));
        bool b = a && HookFunction("ribosome (plant sizes)", "SP::cSPEditorUI::Shutdown", nullptr,
                                   reinterpret_cast<void*>(&UiShutdown), reinterpret_cast<void**>(&g_uiShutdown));
        done = a && b ? 1 : 0;
        if (!done)
            Log("editor: the editor's UI functions weren't found in this build; plants stay small");
    }
    lua_pushboolean(L, done == 1);
    return 1;
}

int EditorCheckPlantFruit(lua_State* L)
{
    static int done = -1;
    if (done < 0) {
        done = HookFunction("ribosome (plant fruit)", "SP::cSPEditorUI::DoCommand", nullptr, reinterpret_cast<void*>(&DoCommand),
                            reinterpret_cast<void**>(&g_doCommand))
                   ? 1
                   : 0;
        if (!done)
            Log("editor: the editor's command function wasn't found in this build; no fruit check");
        else
            HookFunction("ribosome (plant bounds)", "SP::cSPEditorModelValidity::TestBounds", nullptr,
                         reinterpret_cast<void*>(&TestBounds), reinterpret_cast<void**>(&g_testBounds));
    }
    g_fruitOn = done == 1;
    lua_pushboolean(L, done == 1);
    return 1;
}

int EditorFixPlantLimbs(lua_State* L)
{
    static int done = -1;
    if (done < 0) {
        g_blockSelected = reinterpret_cast<BlockSelectedFn>(Checked("SP::cSPEditorBlock::SetIsSelected"));
        g_blockHandles = reinterpret_cast<BlockHandlesFn>(Checked("SP::cSPEditorBlock::AnimateOnHandles"));
        done = g_blockSelected && g_blockHandles &&
               HookFunction("ribosome (plant limbs)", "SP::cAppModeEditorBase::OnMouseUp", nullptr,
                            reinterpret_cast<void*>(&OnMouseUp), reinterpret_cast<void**>(&g_mouseUp))
                   ? 1
                   : 0;
        if (done && !HookFunction("ribosome (tall plants' skin)", "SP::cBaker::BuildSkinMesh", nullptr,
                                  reinterpret_cast<void*>(&BuildTallSkin), reinterpret_cast<void**>(&g_buildSkin)))
            Log("editor: the skin builder wasn't found in this build; a very tall plant may show a shorter skin");
        if (done && !HookFunction("ribosome (plant zoom)", "SP::cAppModeEditorBase::OnMouseWheel", nullptr,
                                  reinterpret_cast<void*>(&OnMouseWheel), reinterpret_cast<void**>(&g_mouseWheel)))
            Log("editor: the editor's wheel function wasn't found in this build; the wheel won't zoom a plant");
        g_screenPosition = reinterpret_cast<ScreenPositionFn>(Checked("SP::EditorUtils::GetScreenPosition"));
        g_windowArea = reinterpret_cast<WindowAreaFn>(Checked("SPUIHelpers::GetMainWindowArea"));
        g_mouseDown = Checked("SP::cAppModeEditorBase::OnMouseDown");
        if (done && (!g_mouseDown ||
                     !HookFunction("ribosome (plant branches)", "SP::cAppModeEditorBase::IsManipulatorEnabled", nullptr,
                                   reinterpret_cast<void*>(&ToolEnabled), reinterpret_cast<void**>(&g_toolEnabled))))
            Log("editor: the editor's tool check wasn't found in this build; a plant's limbs can't be bent");
        if (done && (!g_screenPosition || !g_windowArea ||
                     !HookFunction("ribosome (limb balls)", "SP::cAppModeEditorBase::Pick", nullptr,
                                   reinterpret_cast<void*>(&Pick), reinterpret_cast<void**>(&g_pick))))
            Log("editor: the editor's picker wasn't found in this build; a limb's ball can be hard to click");
        if (!done)
            Log("editor: the editor's mouse function wasn't found in this build; a plant's branches can't be selected");
    }
    g_limbsOn = done == 1;
    lua_pushboolean(L, done == 1);
    return 1;
}

// SP::cSPObjectTemplateDB::GetGroupSaveArea (0x00563370): which of the player's save files a creation's group is kept
// in. Deleting a creation (BanAsset, its one caller) does nothing for a group it doesn't know, and it doesn't know
// plants, though the game has a save area for them (SP::CreateDefaultSaveAreas, "Plants"). Only records in the
// player's own save areas are ever deleted. (The fix is Flora Editor Reconstruction's, MIT.)
constexpr uint32_t kPlantCreations = 0x40666200, kPlantSaveArea = 0x90368ea0;
using SaveAreaFn = uint32_t(__fastcall*)(void* db, void* edx, uint32_t group);
SaveAreaFn g_saveArea = nullptr;

uint32_t __fastcall GroupSaveArea(void* db, void* edx, uint32_t group)
{
    uint32_t area = g_saveArea(db, edx, group);
    return area || group != kPlantCreations ? area : kPlantSaveArea;
}

// SP::cSPAssetDataOTDB::IsEditable (0x00641410): the Sporepedia's Edit button. It answers no for the three plant
// types, whatever the creation's own flags say; a plant is now editable when it can be seen and played, as Flora
// Editor Reconstruction has it (MIT).
constexpr uintptr_t kAssetPlayable = 0x24, kAssetViewable = 0x25;
using EditableFn = bool(__fastcall*)(void* asset, void* edx);
EditableFn g_editable = nullptr;

bool __fastcall AssetEditable(void* asset, void* edx)
{
    if (g_editable(asset, edx))
        return true;
    uint32_t type = Virtual<uint32_t>(asset, 9);  // GetAssetSubtype
    if (std::find(std::begin(kPlantSizes), std::end(kPlantSizes), type) == std::end(kPlantSizes))
        return false;
    uintptr_t a = reinterpret_cast<uintptr_t>(asset);
    return Field<unsigned char>(a, kAssetPlayable, 0) && Field<unsigned char>(a, kAssetViewable, 0);
}

int EditorNamePlants(lua_State* L)
{
    static int done = -1;
    if (done < 0) {
        uintptr_t n = FindFunctionOfSize("operator new", kOperatorNewSize);
        g_gameNew = reinterpret_cast<GameNewFn>(n && VerifyFunction("operator new", n) ? Live(n) : 0);
        g_loadWords = reinterpret_cast<LoadWordsFn>(Checked("SP::cSPNameGenerator::LoadFileForLexicon"));
        done = g_gameNew && g_loadWords &&
               HookFunction("ribosome (plant names)", "SP::cSPNameGenerator::GetName", nullptr,
                            reinterpret_cast<void*>(&GetName), reinterpret_cast<void**>(&g_getName))
                   ? 1
                   : 0;
        if (!done)
            Log("editor: the game's name generator wasn't found in this build; no random names for plants");
    }
    g_namesOn = done == 1;
    lua_pushboolean(L, done == 1);
    return 1;
}

int EditorFixPlantSporepedia(lua_State* L)
{
    static int done = -1;
    if (done < 0) {
        done = HookFunction("ribosome (deleting plants)", "SP::cSPObjectTemplateDB::GetGroupSaveArea", nullptr,
                            reinterpret_cast<void*>(&GroupSaveArea), reinterpret_cast<void**>(&g_saveArea))
                   ? 1
                   : 0;
        if (!HookFunction("ribosome (editing plants)", "SP::cSPAssetDataOTDB::IsEditable", nullptr,
                          reinterpret_cast<void*>(&AssetEditable), reinterpret_cast<void**>(&g_editable)))
            done = 0, Log("editor: the Sporepedia's edit check wasn't found in this build; it can't open plants to edit");
        if (!g_saveArea)
            Log("editor: the creations' save areas weren't found in this build; the Sporepedia can't delete plants");
    }
    lua_pushboolean(L, done == 1);
    return 1;
}

void StartEditorEvents(const GameBuild&)
{
    HANDLE t = CreateThread(nullptr, 0, Install, nullptr, 0, nullptr);
    if (t)
        CloseHandle(t);
}

}  // namespace ribosome

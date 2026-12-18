// Ribosome core: shared declarations.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "manifest.h"

struct IDirect3DDevice9;
struct lua_State;
struct IDirect3DSurface9;

namespace ribosome {

constexpr const char* kVersion = "0.1.3";

// Folder of ribosome.dll (the game's <bin>\ribosome\), with a trailing backslash.
std::wstring HomeDir();

// Log file: <home>\ribosome.log. Thread-safe; every line gets a timestamp.
void LogOpen();
void Log(const char* fmt, ...);

// The game executable this process is running, identified by the SHA-256 of its file.
struct GameBuild {
    const char* game;    // "Spore" or "Galactic Adventures"; "unknown" if not recognised
    const char* store;   // "Steam", "GOG"; "unknown" if not recognised
    const char* id;      // short stable name used in address tables, e.g. "spore-2024-steam"
    std::string sha256;  // lowercase hex of the executable file
};
GameBuild DetectBuild();

// Runs every <home>\scripts\*.luau once, in name order, each in its own sandboxed thread.
void RunScripts(const GameBuild& build);

std::string Utf8(const std::wstring& w);

// An integer from <home>\ribosome.ini, section [graphics]; `fallback` when absent.
int Setting(const wchar_t* key, int fallback);

// ---- the running game (link-time addresses use image base 0x400000; the game loads elsewhere) ----
constexpr uintptr_t kImageBase = 0x400000;
constexpr uintptr_t kRendererGlobal = 0x015fd8c0;  // SP::Renderer()'s global, both 2024 executables
constexpr uintptr_t kD3D9Device = 0x016f89d0;      // rw::graphics::ActiveState::m_d3d9Device (IDirect3DDevice9*)
constexpr uintptr_t kPresentParams = 0x016f8b9c;   // rw::graphics::ActiveState::m_presentParams
uintptr_t Live(uintptr_t linkTimeAddress);          // where that address is in this process
bool ReadMem(uintptr_t addr, void* out, size_t n);  // false instead of a crash on unreadable memory
uint32_t Renderer();                                // the SP::cRenderer, or 0 before it exists

// ---- game functions by name (functions.cpp; the table is data\functions.tsv, from the decompilation) ----
bool LoadFunctionTable(const GameBuild& build);
// The link-time address of the function with this name (and declaration, when overloads share the name), or 0.
uintptr_t FindFunction(const char* name, const char* declaration = nullptr);
// The same, for overloads the table gives no declarations: the one of this size in bytes.
uintptr_t FindFunctionOfSize(const char* name, uint32_t size);
// True when the bytes in memory match the decompilation's fingerprint of the function.
bool VerifyFunction(const char* name, uintptr_t address, bool quiet = false);
// The Steam executables are wrapped in SteamStub, which decrypts the game's code just before the game starts: waits
// (at most 30 s) until it has, so nothing reads or hooks encrypted code. Returns at once for the GOG ones.
void WaitForSteamStub();
// Whether a key is held: as the player holds it (GetAsyncKeyState), or as a test drive holds it (drive.cpp).
bool KeyHeld(int vk);
// Whether key presses are meant for the game: its window is in front, or a test drive is pressing keys in it.
bool GameInFront();
// Logs whether the version.dll proxy pads the game's registry string reads, and how many it has.
void LogRegistryFix();
// Hook a game function by name: verified first, chained with other hooks on it (the newest runs first).
// `*original` receives what the detour must call to go on. `owner` names the hook in the log.
bool HookFunction(const char* owner, const char* name, const char* declaration, void* detour, void** original);
// Whether Ribosome's hook service has a hook on the function at this link-time address (its first bytes are then
// MinHook's jump, so VerifyFunction no longer matches it).
bool FunctionHooked(uintptr_t address);
// The named function holding this link-time address (its name; *offset into it, *start its first byte), or nullptr.
// Lock-free: for crash reports.
const char* FunctionAt(uintptr_t address, uint32_t* offset = nullptr, uintptr_t* start = nullptr);
// Who hooked the function at this link-time address through Ribosome ("graphics, staff-of-life-fix"), or "".
std::string HookOwners(uintptr_t address);

// ---- crash reports (crash.cpp) ----
// Puts Ribosome's crash reporter in front of the game's own (now, and again at the first frame, since the game
// installs its reporter after Ribosome starts). A crash the game doesn't handle writes <home>\crashes\crash <date>
// <time>.txt and .dmp, and a summary in ribosome.log; then the game's reporter runs as before.
void StartCrashReports(const GameBuild& build);
void CrashReportsFrame();  // each frame, after Present: the first one re-installs the reporter on top
// [debug] crash_test=1: the next frame crashes in game code, outside any script (crashTest("game")).
void CrashNextFrame();
// The newest `n` log lines, oldest first; false when the log is busy for more than a second (crash reports).
bool RecentLogLines(size_t n, std::vector<std::string>& out);
// Log without waiting on a busy log (crash reports): false when the log stayed busy for a second.
bool TryLog(const char* text);

// ---- installed mods (script.cpp), for the Mods tab of the options screen ----
struct InstalledMod {
    Manifest manifest;
    ModSettings settings;  // what settings.luau says now
    std::string folder;    // its folder in mods/
};
// Every mod with a clean manifest, turned off or not, by folder name. Empty before the scripts start.
std::vector<InstalledMod> InstalledMods();
// Stores one mod's settings and rewrites settings.luau. A file with mistakes is first copied to
// settings.luau.bak. The change applies at once: a mod turned on or off is loaded or unloaded, and a new
// option value reaches the mod (settings.on "changed"). Game thread.
bool SaveModSettings(const std::string& id, const ModSettings& settings);

// ---- script events (script.cpp) ----
// While one exists, the running script's time limit doesn't count the time: a native function that does a long
// piece of work the script asked for (creations.export) holds one around it.
class NativeWork {
public:
    NativeWork();
    ~NativeWork();
    NativeWork(const NativeWork&) = delete;
    NativeWork& operator=(const NativeWork&) = delete;
private:
    double cpu_, wall_;
};
bool HasHandlers(const char* event);
// Resume the script tasks whose time has come (task.wait / task.delay); once per frame, on the game's thread.
void RunScheduler();
// Calls every handler of `event` with one table, filled by `fill`; `read` then sees that table at the stack top.
void EmitEvent(const char* event, const std::function<void(lua_State*)>& fill,
               const std::function<void(lua_State*)>& read);
// Handles (handles.cpp): the `game` table and the Combatant type, registered before the sandbox is sealed.
void RegisterHandles(lua_State* L, const GameBuild& build);
void RegisterUi(lua_State* L);  // ui.message (ui.cpp)
void RegisterCreations(lua_State* L);  // creations.list, creations.export (creations.cpp)
void RegisterPlanets(lua_State* L);    // planets.populate, planets.mine (planets.cpp)
// A mod was turned off: what it asked planets.populate for is forgotten (planets.cpp).
void ForgetPopulate(const std::string& folder);
void RegisterTuning(lua_State* L);  // ribosome.key, ribosome.nameOf, tuning (tuning.cpp)
void TuningFrame(lua_State* L);     // each frame, holding the VM: changes asked for before now
void ForgetTuning(const std::string& folder);  // a mod turned off: its changes are undone
bool OnGameThread();  // the game's main thread (known from the first frame on)
void RegisterWorld(lua_State* L);  // console, messages, game.pause..., audio, planet, space, civ (world.cpp)
void WorldFrame();                 // each frame, holding the VM: queued messages, mods turned off
void ForgetWorld(const std::string& folder);
bool ScriptsRunningHere();  // this thread holds the script VM (a script's call is under way)
int AddScriptHandler(lua_State* L, const std::string& event, int fnIndex);  // a handler of a named event: its Connection
// The running script's mod (its folder name), from the Lua stack (script.cpp).
std::string ScriptMod(lua_State* L);
// A key in a package's index.
struct PackageKey {
    uint32_t instance, type, group;
};
// One resource's bytes from a package file on disk, decompressed (packages.cpp); false and why when it can't be.
bool ReadPackageFile(const std::wstring& path, uint32_t group, uint32_t instance, uint32_t type,
                     std::vector<uint8_t>& out, std::string& error);
// The keys in a DBPF 2.0 or 3.0 package's index (packages.cpp); none when it can't be read.
std::vector<PackageKey> PackageKeys(const std::wstring& path);
// Pushes a Combatant handle (holding one reference), or nil for nullptr. Game thread, inside an event.
void PushCombatant(lua_State* L, void* combatant);
// The player creature's combatant (live address), or 0.
uintptr_t PlayerCombatant();
// combat.beforeHit and combat.afterHit (combat.cpp)
void StartCombatEvents(const GameBuild& build);
// editor.on events: enter, leave, partFromPalette (editor.cpp)
void StartEditorEvents(const GameBuild& build);
int EditorOpen(lua_State* L);  // editor.open (editor.cpp)
void WatchCreateButtons();
void SetCreateButtonTitle(unsigned id, const char* utf8);  // editor.createButton's title (editor.cpp)
int EditorFixPlantSizes(lua_State* L);  // editor.fixPlantSizes (editor.cpp)
void EditorFrame();  // each frame: the plant editor's size list and fruit count (editor.cpp)
bool PlantEditorUp();  // the plant editor is open, or closed in the last 15 s (it may still be saving) (editor.cpp)
int EditorFixPlantSporepedia(lua_State* L);  // editor.fixPlantSporepedia (editor.cpp)
int EditorNamePlants(lua_State* L);  // editor.namePlants (editor.cpp)
int EditorFixPlantLimbs(lua_State* L);  // editor.fixPlantLimbs (editor.cpp)
int EditorCheckPlantFruit(lua_State* L);  // editor.checkPlantFruit (editor.cpp)
int EditorFixFloraPaint(lua_State* L);  // editor.fixFloraPaint (editor.cpp)     // editor.createButton: hooks the Create menu's button handler once (editor.cpp)

// Diagnostic: log SP::cRenderer's layer table whenever it changes (reads memory only).
void StartLayerWatch(const GameBuild& build);

// Direct3D 9 device hooks; <home>\trace.request writes one frame's render-target traffic to trace.txt.
void StartDeviceHooks(const GameBuild& build);
// While set on this thread, render-target textures created keep the size asked for: a plugin that supersamples
// (graphics.dll) leaves them alone (ExemptedFromSupersampling tells it).
void ExemptFromSupersampling(bool exempt);
bool ExemptedFromSupersampling();
// Reset the device through RenderWare's reset-and-restore right after the next Present: the game recreates its
// render targets (at the size a supersampling plugin gives them now).
void RequestSceneRebuild();
// IDirect3DDevice9's vtable has this many slots (Release is 2, Present 17, the last is CreateQuery, 118).
constexpr int kDeviceSlots = 119;
// Put `detour` on a device method: inside Ribosome's own hook when there is one (chained through its call to the
// original), else in the vtable. *original receives what the detour calls to go on.
bool ChainDeviceMethod(void* device, int slot, void* detour, void** original);
// The backbuffer's size, once the device exists (false before).
bool BackbufferSize(unsigned& width, unsigned& height);

// A key as scripts write it ("Ctrl+F9"), parsed the way input.bind parses it (script.cpp).
struct KeyCombo {
    int vk = 0;
    bool ctrl = false, shift = false, alt = false;
    std::string name;  // canonical spelling
};
bool ParseKeyName(const std::string& text, KeyCombo& out, std::string& error);
// The name input.bind uses for a key code ("F9", "Numpad3", "Space"), or "" for a key it doesn't take.
std::string KeyName(int vk);
// Who already has `keys` ("the mod x's key", "Ribosome's key for screenshots"), or "" when the mod `modId` may
// move its key `from` there.
std::string KeyTaken(const std::string& modId, const std::string& from, const std::string& keys);
// "Ribosome's key for screenshots" when `keys` is one of Ribosome's own keys, else "". Any time (no lock).
std::string ReservedKeyOwner(const std::string& keys);
// While true, no hotkey fires (the Mods tab is waiting for the player's new key).
void PauseHotkeys(bool paused);  // Ribosome's own keys too (HotkeysPaused)
bool HotkeysPaused();
// Once per frame on the game's thread (d3dhooks.cpp): the Mods tab's key rows (options.cpp).
void PollOptions();
// Writes every mod's changed storage now (script.cpp), e.g. before the process ends.
void FlushStorage();
// The player's creature (SP::NounManager()->avatar), or 0 (handles.cpp).
uintptr_t PlayerCreature();
// Registers <home>\packages\*.package and mods\<mod>\packages\*.package above the game's own resources (packages.cpp).
// Once, on the game's thread, after the resource manager exists (the first frame).
void LoadPackages();
void CheckPackages();  // each frame: replaced resources loaded from elsewhere are reloaded from the package

// ---- native plugins (plugins.cpp; the interface is include/ribosome_plugin.h) ----
// Loads <home>\plugins\*.dll and runs each one's ribosome_plugin_init; before the scripts start.
void LoadPlugins(const GameBuild& build);
// The DLLs in <home>\plugins: each one's name (no .dll), whether it loaded, and whether ribosome.ini lets it load
// ([plugins] <name>=0 turns it off; it takes effect when Spore next starts, since a plugin's hooks can't be undone).
struct PluginFile {
    std::string name;
    bool loaded, enabled;
};
std::vector<PluginFile> PluginFiles();
void SetPluginEnabled(const std::string& name, bool on);
// The scripts' `plugins` table: plugins["<name>"].<function>, before the sandbox is sealed.
void RegisterPluginFunctions(lua_State* L);
// The plugins' frame callbacks (after each Present) and reset callbacks (around IDirect3DDevice9::Reset).
void RunPluginFrame(void* device);  // and the plugins' hotkeys
void RunPluginReset(void* device, bool before);
// Who has `keys` among the plugins' hotkeys ("the plugin graphics's key (cycles anti-aliasing)"), or "".
std::string PluginKeyOwner(const std::string& keys);
// The plugins' drop-downs for the Image quality tab, in load order (api->add_choice).
struct PluginChoice {
    std::string plugin, key, label;
    std::vector<std::string> items;
    int first, fallback;  // the first item's value; the value while ribosome.ini has none
    void (*changed)(void* user, int value);
    void* user;
    int (*describe)(void* user, int index, char* text, size_t size);
};
const std::vector<PluginChoice>& PluginChoices();
int PluginChoiceItem(const PluginChoice& choice);  // the index of its stored value's item
// The player picked item `item` of choice `index`: its value stored, then the plugin told.
void ChoosePluginChoice(size_t index, int item);
// Once the device exists (d3dhooks.cpp, after its own hooks): the plugins' device callbacks, then their device
// method hooks (ChainDeviceMethod).
void InstallPluginDeviceHooks(void* device);
// A screenshot was requested: true when a plugin takes it (it saves the picture itself).
bool PluginTakesScreenshot(void* device);
// The game's language, lower case ("en-us"), as the options screen picks its words (options.cpp).
std::string GameLocale();
// A word Ribosome or a plugin shows the player, in the game's language: `key` from <home>\lang\<locale>\<file>.txt
// (UTF-8, `key = text`; lang.cpp), else `english`. The text stays good for the life of the process. Any thread.
const char* Word(const std::string& file, const char* key, const char* english);

// ---- the game's app modes (appmode.cpp): the galaxy screen, each editor, space, ... ----
// Hooks SP::cApp::SwitchMode (each switch is logged as "app mode: ...") and the movie system: with
// ribosome.ini [startup] intro=0 the opening movies are skipped.
void StartAppModes(const GameBuild& build);
// The current app mode's id (0 before the first switch), and how many switches there have been.
unsigned CurrentAppMode();
int AppModeSwitches();
// The current game's stage ("cell", "creature", "tribe", "civilization", "space"; kept in its editors), or
// nullptr outside a game.
const char* CurrentStage();
// A name for an app mode id ("galaxy", "editor", ...) or "0x<id>".
std::string AppModeName(unsigned id);

// ---- test drives (drive.cpp): <home>\drive.txt, when present, steers the game (see the file's header) ----
void StartDrive(const GameBuild& build);
void FixWineModifiers();  // drive.cpp: under Wine, modifier keys count only when pressed in the game
// Start recording bone matrices of draws of meshes with this many vertices (d3dhooks.cpp); false before the
// device is hooked.
bool StartBoneCapture(unsigned vertices);
// The game's UI windows, for drives (uitree.cpp): ServeUiQuery runs after each Present; UiAsk, on the drive's
// thread, finds the nth visible window with that text or ID (0x...) and gives its centre as fractions of the
// screen, or (dump) logs every visible window (2: hidden ones too, marked).
void StartUiTree(const GameBuild& build);
bool UiToFront(uint32_t id);
bool ShowNotice(const std::string& text, double seconds);  // game thread: one of the game's notices (ui.cpp)
void* UiWindowNear(void* from, uint32_t id);  // game thread: the window with this ID nearest `from` (uitree.cpp)  // game thread: the top-level window holding window `id` goes in front
void ServeUiQuery();
bool UiAsk(int dump, const std::string& target, int nth, float& x, float& y);  // dump: 1 visible, 2 all
void UiSize(float& w, float& h);
void UiMissing(const std::string& target);  // log what the last failed search saw
bool UiAnswered();                          // the last UiAsk got an answer (a frame came)
// Every log line gets a number; the driver waits for lines after a step began.
uint64_t LogLineCount();
bool LogHasSince(uint64_t first, const char* text);  // a line numbered >= first (not the driver's own) has text
// Screenshots: the next one goes to `path` (instead of Pictures\Spore); ShotsSaved counts finished ones.
void RequestScreenshot(const std::wstring& path);
int ShotsSaved();

// High-resolution screens (hidpi.cpp): with [graphics] hidpi=2 the window and backbuffer have twice the game's
// pixels and the game is told its own sizes. StartHiDpi after StartDrive (its cursor answers chain to the drive's).
void StartHiDpi();
int DisplayScale();  // 1, or how many real pixels a game pixel is across

// An integer from <home>\ribosome.ini, any section.
int IniInt(const wchar_t* section, const wchar_t* key, int fallback);

// Ctrl+Shift+<key>, edge-triggered (wasDown keeps the state between calls), only while the game has focus.
bool HotkeyPressed(int key, bool& wasDown);

// Save a render target (A8R8G8B8 or X8R8G8B8) as <Pictures>\Spore\Spore <date> <time> <w>x<h>.png;
// `what` names it in the log. Render thread only.
bool SaveRenderTarget(IDirect3DDevice9* dev, IDirect3DSurface9* rt, const char* what);

// The game's options screen: a Render scale row in the Graphics tab (stored in ribosome.ini).
void StartOptionsMenu(const GameBuild& build);


}  // namespace ribosome

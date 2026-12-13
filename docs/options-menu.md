# Spore's graphics options: how they work, and how Ribosome adds its own

Research notes from the spore-decomp decompilation (both 2024 executables). Addresses use image base 0x400000.

## How the game does it

**Options** belong to `SP::cConfigManager` (vtable 0x01411a60). An option is a 32-bit ID with a default and a
current setting (`SP::cOption`: `mID` +0x0, `mDefaultSetting` +0x4, `mCurrentSetting` +0x8), plus one property
list per setting that `ApplyOption` (0x007c8940) applies. The vtable gives `SetOption` (slot 8),
`GetOption` (slot 9), `GetOptionDefault` (slot 10), `GetOptionIDs` (slot 11), `SavePreferences` (slot 12) and
the screen-mode list (slots 14, 15).

**Defaults** come from a loose script, `<Data|DataEP1>\Config\ConfigManager.txt`, which picks levels from the
video card, CPU and memory (`setOption OptionShadows $High`, ...). GOG's install also ships quality presets in
`presets\ConfigManager_<low|medium|high|ultra>.txt`.

**The Graphics tab** is `SP::cGraphicsTab` (vtable 0x013fa3ec), one of the tabs of `SP::cSPUISettings`
(at +0xa4). Its window layout is a UI file loaded by `cSettingsTab::Init` (slot 0, 0x00604260).
- Each Low/Medium/High row is a window whose **ID is the option ID**; its buttons' window IDs are the
  **setting values**. `init_lmh_control` (0x00603920) checks the button whose ID equals the current value.
- `DoMessageTab` (slot 2, 0x006045c0): a click on a button in a row stores the button's ID as that option's
  value in `mData` (+0x24, a vector_map of option ID -> value), then `on_data_changed` (0x00603a10) refreshes
  every row. Resolution is a drop-down filled from the config manager's screen modes (message 0x4cab02d).
- The tab edits a copy: `mData` is filled for the option IDs in a zero-terminated table at **0x0151d5b4**
  (13 entries), and `SaveSettings` (0x00603de0) writes them back with `SetOption`. Some options set
  `mbRestartRequired` (+0x54).

**Windows** are `EA::UTFWin::Window` objects; the developers' debug database names the whole vtable (81 slots)
with retail addresses, among them `GetParent` (4), `GetId` (7), `GetArea` (13), `SetId` (20), `SetArea` (24),
`SetFlag` (31), `ChildBegin`/`ChildEnd` (51/52), `ChildAdd` (54), `GetChild` (60) and `AddProc` (65).

## Two ways to add "Render scale"

1. **The game's way (data):** a package that overrides the Graphics tab's layout with an extra row, plus an
   option registered with the config manager and added to the save table. Every mod that touches that layout
   overrides the same file, so two of them conflict (issue #1), and the save table can't grow in place.
2. **At run time (recommended):** Ribosome hooks `cGraphicsTab::Init` and, after the game builds the tab,
   clones an existing Low/Medium/High row (window tree, buttons, label), gives it Ribosome's own IDs, relabels
   it and places it below the last row. A window procedure added with `AddProc` handles its clicks, and the
   value lives in `ribosome.ini`, not in the game's preferences. No game file is replaced, so it composes with
   layout mods, and the same code later serves any Ribosome option (the shared-services idea of issue #1).

Applying a new render scale needs the scene textures recreated: at first on the next start (the row says so,
as the game's own restart-required options do), later through the game's device-reset path.

## Next steps

1. Hook `cGraphicsTab::Init` and log the tab's window tree (IDs, areas, captions): the row to clone and the
   layout to extend, from the running game.
2. Clone a row, relabel it ("Render scale": Off, 2x, 3x, 4x), handle its clicks, persist to `ribosome.ini`.
3. Restart notice; then live apply through a device reset.

## The Mods tab

A seventh tab, "Mods", in the settings screen (`AddModsTab` in `src/core/options.cpp`), built from copies of the game's own layouts, with no game file replaced.

- **The tab button** is a copy of the lowest visible tab button, one step below it, with Ribosome's IDs; its
  command ID names the Mods panel, so the screen's own tab switching shows and hides it.
- **The panel** is a copy of the Graphics tab's root, its rows hidden, in the screen's panel host. Each row is a
  copy of the Graphics tab's last row with the resolution drop-down in it: first each native plugin in
  `plugins\` ("Plugin graphics.dll"), then a mod (On/Off), each of its options (On/Off, or the choices) and each
  of its hotkeys indented below it; a note only when there are no mods or more rows than fit.
- **Plugin rows** turn a plugin on or off from the next start (`[plugins] <name>` in `ribosome.ini`, read by
  `LoadPlugins`): a plugin's hooks can't be taken out while the game runs. The item that differs from how the
  plugin runs now says so: "Off after a restart" while it is loaded, "On after a restart" while it isn't. Labels come in the game's language, from the language files (below).
- **Selections** (message 0x4cab02d) reach a hook on the settings screen's `DoMessage` (vtable slot 6), which
  takes every message from the Mods panel before the game's handlers can, and saves through `SaveModSettings`
  to `settings.luau`. A `settings.luau` with mistakes is copied to `settings.luau.bak` before it is rewritten. The change applies at once (`ApplyLive` in `script.cpp`): the mod is loaded or unloaded, or its
  `settings.on("changed")` handlers hear the new value.
- **Hotkey rows** ("Hotkey F9", one per key in the mod's `keys` in `settings.luau`): the drop-down shows the
  key now, "Change...", and "Default: F9" once the player chose another. "Change..." shows "Press a key..." and
  pauses every hotkey, Ribosome's own too; the next key pressed, with the Ctrl, Shift and Alt held, becomes the
  key (`PollOptions`, once per frame), unless Ribosome or another binding has it (the log says whose). Escape
  cancels, and the game closes the settings screen as usual. The mod's hotkey moves at once (`RebindKeys` in
  `script.cpp`). A drop-down is refilled in the next frame, never inside its own selection message.
- **Open lists draw in window order:** a drop-down's list is drawn with its row, not as an overlay, and it
  opens centered on the current choice, so it can reach up over the row above or down over the row below. A
  small window procedure on each row and drop-down moves the row to the front when the pointer enters or
  presses it. Drop-downs send no "button selected" message (0x18), so that can't be the trigger.

## The Image quality tab

Ribosome's graphics settings have their own tab, "Image quality", above Mods (`AddImageTab`), because the
Graphics tab has no room: its quality panel has 12 units spare and the panels below it fill the dialog. Both tabs
come from one builder (`AddTab`): the tab button and panel as above, and rows made the same way as the Mods rows.

The tab holds the native plugins' drop-downs (`add_choice` in `include/ribosome_plugin.h`), in load order, at
most 12; each is saved in the plugin's own `ribosome.ini` section and the plugin is told. With no plugin that
adds one, there is no tab. `graphics.dll` adds four:

- **Render scale**: 1x (off), then 2x to 4x with the resolution each gives (the choice's `describe`). Saved as
  `[graphics] supersample`; the scene is rebuilt at the new scale right away (RenderWare's device reset, asked
  for with `request_scene_rebuild`).
  - **Anti-aliasing**: off, FXAA, SMAA (`[graphics] antialiasing`).
  - **Sharpening**: off, then the game's own words for low, medium and high (`[graphics] sharpening`). Any
    plugin's item `#low`, `#medium` or `#high` shows those words, read from the Graphics tab's column headers.
- **Creation textures**: 256 (Spore), 512, 1024 (the default), 2048: the size of the textures the game bakes
  for creations (`[graphics] creation_textures`, read at start, so it applies from the next one).
- **Creation skin**: Spore's, 2x finer, 4x finer, Finest (the default): the grid the game's tessellator builds a
  baked creation's skin on, its cells 100%, 50%, 25% or 12% of the game's size (`[graphics] creation_skin`; the
  next bake uses it). A creation too big for the tessellator's 256-cell limit gets the finest skin that fits.

Every change applies immediately. In the game's own Graphics tab, Ribosome changes one thing: the Full Screen
Mode checkbox becomes a drop-down of Full Screen, Borderless and Windowed (a copy of the tab's Screen Size
drop-down). Full Screen and Windowed reach the game as clicks on its own checkbox, so it saves them as always;
Borderless is graphics.dll's borderless window (`[graphics] borderless`) on top of Windowed. Like the game's
own settings, the choice applies when the player accepts.

## Languages

The words Ribosome and graphics.dll show on the options screen are not in the code but in language files,
`ribosome\lang\<locale>\<file>.txt`: UTF-8 text, one `key = text` per line, `#` for comments. `<file>` is
`ribosome` for Ribosome's own words (the tab names, the Mods tab, "Windowed") and a plugin's name for a plugin's
(`graphics.txt`). The game's language picks the folder (`en-us`, `fr-fr`, `zh-tw`, ...; from Spore's registry
record, else Windows's). Each word is looked up in that folder, then in the first folder of the same language
(`fr-ca` reads `fr-fr`; Chinese goes to `zh-tw` or `zh-cn`), then in `en-us`, and last the code's own English. To
add a language, or fix a word, edit or add a file: no build needed. A plugin reads its file through `api->word`
(plugin API version 3). The repository's `lang/` holds 22 languages; "Creation skin" and "Creation textures" are
English only so far.

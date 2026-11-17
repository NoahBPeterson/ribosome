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

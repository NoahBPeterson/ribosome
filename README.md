# Ribosome

**A script extender for Spore.** Mods are [Luau](https://luau.org) scripts that run in a sandbox inside
the game. Ribosome loads from the game's folder and changes no game files: delete it and the game is
back to normal.

Ribosome is an independent project. It is not affiliated with or endorsed by Electronic Arts, which owns
Spore. It is built with the help of AI tools.

## Status

Version 0.1, a developer preview: for modders who want to try it and say what they need next.

- **Scripts:** mods in `ribosome/mods/` run in a sandbox, and can react to hits in combat (and change the
  damage), the editors, the stage and app mode, and hotkeys; read creatures and other objects in the world;
  show the player messages; keep saved data; and offer options in a Mods tab of the game's own settings
  screen, where players also turn mods on and off. [`docs/api.md`](docs/api.md) lists all of it.
- **Native plugins:** for what scripts can't do yet (below).
- **Graphics:** `graphics.dll`, a plugin that ships with Ribosome, adds supersampled anti-aliasing (2x to 4x)
  with a Render scale setting in the game's options screen, high-resolution screenshots, FXAA, SMAA and
  sharpening, and sharper baked creations: 1024 x 1024 textures instead of 256, and skins with 2 to 3 times the
  triangles, and borderless full screen: the Graphics tab's Full Screen Mode checkbox becomes a drop-down of
  Full Screen, Borderless and Windowed.
  Each of these has its own setting (below); the Mods tab turns the whole plugin off.

- **Flora editor:** Spore's unreleased plant editor, from Small, Medium and Large Plant buttons in the Create menu (`mods/flora-editor`).
  Its parts' models are built from your copy of the game the first time it starts with the mod. Parts of it come from
  [Flora Editor Reconstruction](https://github.com/A-xesey/Flora-Editor-Reconstruction) (see License below).
- **Planet species:** your own plants and creatures on the planets the creature stage sets up, instead of leaving
  it to chance: "Mine first" for plants and creatures on the Mods tab (`mods/planet-species`), or an exact list
  of creations from a script (`planets.populate`).
- **Exporter:** Ctrl+Shift+E saves a creation as a 3D model (glTF `.glb`, for Blender and other 3D programs) in
  `Documents/My Spore Creations/Exports`: in the creature or plant editor, what it shows; elsewhere, the player's creature (`mods/exporter`).
  Spaceships don't export yet.

[`docs/ROADMAP.md`](docs/ROADMAP.md) lists everything planned and what is done.

Tested: Spore and Galactic Adventures (Steam) under CrossOver 26.3 on macOS, Galactic Adventures (GOG) on
Windows 11 and Spore (GOG) under Wine 11.16 on macOS (the earlier milestones). Supported executables (the 2024 PC release, Steam or GOG):
`SporeBin/SporeApp.exe` (Spore) and `SporebinEP1/SporeApp.exe` (Galactic Adventures).

## Install

Unzip the release into the folder with the `SporeApp.exe` you play: `version.dll` goes next to the game, and
`ribosome/` beside it. Each game needs its own copy:

- **Spore:** `SporeBin`.
- **Galactic Adventures on Steam:** Steam installs it as a separate game, with its own full copy of Spore, in
  `steamapps/common/spore 24720/SporebinEP1` (right-click Galactic Adventures in the library → Manage → Browse
  local files). Installing into Spore's own folder does nothing for Galactic Adventures.
- **Galactic Adventures on GOG:** `SporebinEP1`, beside `SporeBin`.

Start the game as usual; `ribosome/ribosome.log` says what loaded. On a Mac or Linux, see "Running under Wine, CrossOver or Proton"
below first. Ribosome changes no game files: delete `version.dll` and `ribosome/` to uninstall it.

## What's included

Everything is in the `ribosome/` folder beside the game's `SporeApp.exe`:

| Where | What | How to turn it off |
| --- | --- | --- |
| `ribosome.dll`, `../version.dll` | Ribosome itself (`version.dll` only loads it) | delete both |
| `plugins/graphics.dll` | the graphics settings below | Mods tab: "Plugin graphics.dll" (from the next start), or `[plugins] graphics=0` |
| `mods/exporter/` | Ctrl+Shift+E saves a creation as a 3D model | Mods tab, or delete the folder |
| `mods/flora-editor/` | the plant buttons in the Create menu | Mods tab, or delete the folder |
| `mods/planet-species/` | puts your own plants and creatures on creature-stage planets ("Mine first" on the Mods tab; off by default) | its two choices on the Mods tab, or delete the folder |
| `mods/hello/` | an example mod for modders: two lines in `ribosome.log` | Mods tab, or delete the folder |
| `lang/` | the words on the options screen, in the game's 22 languages | |
| `ribosome.ini` | the settings, written with the defaults at the first start, each with a note | |
| `ribosome.log` | what loaded and what happened, for bug reports | |

`graphics.dll`'s parts are separate settings, on the options screen's **Image quality** tab (Settings, in the
game) and in `ribosome.ini`'s `[graphics]` section. Each one has a setting that is the game's own behaviour:

| Setting (`ribosome.ini`) | What it changes | The game's own |
| --- | --- | --- |
| Render scale (`supersample`) | supersampling: the scene drawn at 2x to 4x the resolution, then scaled down | 1x |
| Anti-aliasing (`antialiasing`) | FXAA or SMAA on the edges | Off |
| Sharpening (`sharpening`) | sharpening after anti-aliasing | Off |
| Creation textures (`creation_textures`) | the size of a baked creation's painted skin: 256 to 2048 | 256 |
| Creation skin (`creation_skin`) | how fine a baked creation's body mesh is | Spore's |
| Screen mode, on the Graphics tab (`borderless`) | adds Borderless to Full Screen and Windowed | Full Screen or Windowed |
| High-resolution screens (`hidpi`) | in a window on a screen at 200% or 300% (Windows display scale, or a Mac's Retina screen, see "Running under Wine"): every screen pixel drawn, the menus at their usual size | the system stretches the game |

With `[graphics] hotkeys=1`, debug keys for modders: Ctrl+Shift+W shows the creatures as wireframe (to see how
fine their skin is), Ctrl+Shift+X the game's own picture, Ctrl+Shift+A cycles anti-aliasing and Ctrl+Shift+D
measures what it changes.

## Design

Three tiers:

1. **Scripts (Luau).** The normal way to mod. Sandboxed: no file, process or network access (later, a mod's
   manifest will be able to ask for some, and the player to allow it). Portable to the native ports of the game that the
   [Spore decompilation](https://github.com/NoahBPeterson/spore-decomp) is working towards.
2. **Native plugins.** For mods scripts can't express. A C interface: shared hooks on game functions by name,
   address lookup per game build, new functions for scripts to call, chained hooks on the Direct3D device, render
   layers, hotkeys, settings, drop-downs on the options screen and screenshots. Not sandboxed. [`include/ribosome_plugin.h`](include/ribosome_plugin.h) is
   the interface, and [`examples/plugins/hello-native`](examples/plugins/hello-native/hello_native.c) shows it:
   build a 32-bit DLL with `ribosome_plugin_init` and put it in `ribosome/plugins/`. Version 2 of the interface
   is frozen: later versions only add to it.
   [`src/graphics`](src/graphics/), the graphics plugin, uses the rendering services.
3. **Source changes.** Once the game is rebuilt from source, the largest changes belong in the source.

Game facts (function addresses, class layouts) come from the Spore decompilation, which verifies them
against the shipped game.

## Writing a mod

**New to it? [`docs/first-mod.md`](docs/first-mod.md) goes from the release zip to a mod of your own, step by
step.**

A mod is a folder in `ribosome/mods/` with two files: `mod.luau`, the manifest, and `init.luau`, the mod's code.
The manifest is Luau too; [`docs/manifest.md`](docs/manifest.md) describes it, and `mods/hello/` is a minimal
mod. [`docs/api.md`](docs/api.md) lists everything scripts can use. Both pages are generated from
[`types/ribosome.d.luau`](types/ribosome.d.luau), which describes the API and the manifest as Luau types:

- **In an editor:** install [luau-lsp](https://github.com/JohnnyMorganz/luau-lsp) and add
  `types/ribosome.d.luau` to its `luau-lsp.types.definitionFiles` setting, for completion, descriptions and errors
  as you type.
- **From the command line:** `ribosome-check types/ribosome.d.luau mods/<mod>/mod.luau mods/<mod>/init.luau`
  runs Luau's type checker on the code and the game's own checks on the manifest. Build it with
  `cmake -S tools/check -B build/check && cmake --build build/check` (on macOS, Linux or Windows).

## Building

Ribosome is a 32-bit Windows DLL, like the game.

```sh
git clone --recursive <this repository>    # or: git submodule update --init
# macOS or Linux, with MinGW-w64 (brew install mingw-w64):
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake -DCMAKE_BUILD_TYPE=Release
# Windows, with Visual Studio 2022:
cmake -S . -B build -A Win32
cmake --build build --config Release
cmake --install build --config Release --prefix "<Spore>/SporeBin"
```

This installs `version.dll` next to `SporeApp.exe`, and `ribosome/` (the extender and its scripts) beside it.

## Running under Wine, CrossOver or Proton

Wine prefers its own built-in `version.dll`. Tell it to load the one in the game folder:
`WINEDLLOVERRIDES="version=n,b"` (in CrossOver: Wine configuration → Libraries → add `version`, set it to
"native, then builtin"). CrossOver ignores `WINEDLLOVERRIDES`; to set it for Spore alone from a terminal:
`wine --bottle <bottle> reg add 'HKCU\Software\Wine\AppDefaults\SporeApp.exe\DllOverrides' /v version /d native,builtin /f`.

The Steam executables need the Steam client running and signed in in the same bottle or prefix.

On a Mac's Retina screen, Wine gives the game a window of half the screen's pixels and macOS stretches it, so
the game looks soft. Turn on CrossOver's High Resolution Mode for the bottle (the bottle's settings, or
`wine --bottle <bottle> reg add 'HKCU\Software\Wine\Mac Driver' /v RetinaMode /d y /f`) and restart the bottle
(quit Steam and every program in it): the desktop's size is set when the bottle starts. Ribosome then draws the
windowed game at the screen's full resolution with its menus at their usual size (`[graphics] hidpi`, on by itself
in High Resolution Mode; `hidpi=0` turns it off). Without Ribosome, High Resolution Mode makes Spore's window half
its size. Full screen is not changed.

Under Wine, unmodded Spore often stops at start with "Could not find the Data directory, we cannot run.
[1004]": the game reads its registry strings with a length bug that Windows happens to survive. Ribosome fixes
it as it loads (the game's registry reads are padded with nulls, as Windows leaves them), so with Ribosome
installed that error is gone.

## License

MIT; see [`LICENSE`](LICENSE). Luau (`third_party/luau`) is MIT as well, and MinHook (`third_party/minhook`) is
BSD 2-clause (its notice is in `third_party/minhook/LICENSE.txt`). SMAA (`third_party/smaa`) is MIT. A release has these licenses in
`ribosome/3rdPartyLicenses`.

The flora editor's fruit check, branch selection and Sporepedia fixes are adapted from the code of
[Flora Editor Reconstruction](https://github.com/A-xesey/Flora-Editor-Reconstruction) (MIT, Copyright (c) 2026 A-xesey),
and some of its ideas come from there too. That mod is by A-xesey, Valla-chan, Splitwirez, 0KepOnline and Delta Unit. Its license, what came from it, and everyone it credits are in
[`mods/flora-editor/LICENSE-FER`](mods/flora-editor/LICENSE-FER).

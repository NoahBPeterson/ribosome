# Changelog

What each release of Ribosome changes, newest first. Add a line under "Unreleased" with each change players or
modders will notice; at a release, "Unreleased" becomes the version. The release workflow publishes a version's
section as its release notes, and refuses to publish a tag that has none.

## Unreleased

**For players**
- **Crash reports:** when the game crashes, `ribosome/crashes/` gets a report naming the game function that crashed and the calls that led there. It also lists the installed mods, plugins and other DLLs, and the last lines of `ribosome.log`. A minidump beside it holds the memory the game was working on. It has no computer or user names. The report is written the moment the crash happens, so it also covers crashes the game swallows and survives. See `docs/crashes.md`.
- **Galactic Adventures under CrossOver:** `docs/install.md` says how to add the registry key Steam sometimes doesn't write, without which the game runs without its adventures and their effects.
- **Frame rate:** Spore holds itself to about 30 frames a second. Image quality's new Frame rate limit lifts that: 60, 120, 144, 240 or Unlimited. `[graphics] fps=1` shows the frame rate in the top-left corner (Ctrl+Shift+R with the debug keys on). Above 30, the camera keys, the editors' zoom and rotate buttons, the creature camera's automatic swing, sprint recharge and the menus' spring effects keep the speed they have at 30, and background loading keeps its time.

**For modders**
- **Tuning:** `tuning.get`, `set`, `reset` and `list` read and change the game's numbers in its property lists (the app properties, or any `.prop` list as `"GROUP!INSTANCE"`) while it runs, with no package. A mod's changes are undone when it's turned off. Changes made in a mod's first lines are applied before the main menu. `ribosome.key(name)` gives the id the game hashes a name to, and `ribosome.nameOf(id)` the name the game has for an id.
- **Property names:** tuning and `ribosome.nameOf` now know the names of all the game's properties (over 4,000), read from the game's own definitions; before, only the 63 it registers worked, and other names gave wrong ids. `tuning.property.` completes them in an editor, and for 347 of them shows what they do, where the game's code clearly shows it.
- **Console:** `console.run(line)` runs a line of the game's cheat console, as typed there.
- **Messages:** `messages.on(id, handler)` runs a handler each time the game sends a message (its own events), and `messages.send(id)` sends one.
- **Deaths:** `ribosome.on("combat.death", handler)` runs after a hit that leaves its target incapacitated.
- **Pause and time:** `game.pause()` holds a pause for the mod until `game.resume()`, whatever the player clicks; `game.paused()`. `game.dayLength()` and `game.setDayLength(seconds)`.
- **Creatures:** `creature:moveTo(position, speed, stop)` walks or runs a creature to a point, `creature:push(vector)` pushes it, `creature:playAnimation(id)` and `interruptAnimation(id)` play animations, `creature.animation` and `creature.idle` say what it's doing, and `combatant.invulnerable` makes hits do no harm.
- **Sounds:** `audio.play(name, position)` plays one of the game's sounds, `audio.stop`, `audio.stopAll`, and the game's volumes and mute (`audio.volume`, `setVolume`, `muted`, `mute`; a mod's changes are undone when it's turned off).
- **Planets:** `planet.heightAt`, `radiusAt`, `waterDepth`, `seaLevel` and `surface` say where the ground and the sea are, `planet.storm(position, seconds)` starts the game's thunderstorm there (with Effects on High), and `planet.weather(false)` stops the weather's effects. `planet.weatherEffects` reads and changes the weather's effects (the always-on one, the one inside storms, and the storms themselves), for every temperature, so a warm planet can snow; `planet.weatherParams` makes them heavier or lighter, `planet.stormy(true)` keeps the in-storm look on everywhere, and `planet.climate("ice")` makes the weather's effects look as on an ice (or cold, warm, hot, lava) planet. A mod's weather changes are undone when it's turned off.
- **Effects:** `effects.play(effect, position, scale)` starts one of the game's effects at a point, by id or name, `effects.stop(handle)` ends it, `effects.move` moves it (to keep weather with the player), and `effects.params` changes how many particles it emits, their size, life and opacity; a mod's effects stop when it's turned off. In Galactic Adventures that includes the adventure creator's placed weather (rainfall, snowfall, ash storm, aurora, lightning, fog and more), in any stage.
- **Empires:** `space.empires()` lists every empire's id; `space.money`, `setMoney` and `addMoney` for any empire, `space.relationship`, `atWar`, `allied`, `makeAlliance`, `makeWar` and `makePeace`; `civ.money()` and `civ.spend(amount)` in the civilization stage.
- `tools/crash/read_crash.py` reads a crash minidump, the game's own or Ribosome's, and names the call stack from the decompilation. It also works for crashes without Ribosome installed.
- `docs/research/`: what the decompiled game code shows mods could read, change or react to, area by area (every stage, animation, editors, planets, interface, engine, audio, cheats), with each function's address in Spore and Galactic Adventures and a ranked list of the script APIs to build next. Read from the code, not yet tried in the game.

## 0.1.3

Branches for the Flora Editor, and a sharp picture on high-resolution screens. Plants can now grow sideways: drag the ball at the end of a stalk to bend it. On a Mac's Retina screen, or a Windows display at 200% or 300%, the game is drawn with every pixel of the screen while its menus keep their usual size. Download `ribosome-0.1.3.zip` to play, and `ribosome-sdk-0.1.3.zip` to write mods.

### Install

Unzip `ribosome-0.1.3.zip` into the folder with the `SporeApp.exe` you play, over an older version if there is one: `version.dll` goes next to the game, and the `ribosome` folder goes beside it.

- **Spore:** `SporeBin`
- **Galactic Adventures on Steam:** `steamapps/common/spore 24720/SporebinEP1`. Steam installs it as a separate game, so installing into Spore's own folder does nothing for Galactic Adventures.
- **Galactic Adventures on GOG:** `SporebinEP1`, beside `SporeBin`

`ribosome/ribosome.log` says what loaded. To uninstall, delete `version.dll` and the `ribosome` folder; no game files are changed.

**On a Mac with CrossOver:** for the sharp picture, turn on High Resolution Mode in the bottle's settings, then quit Steam and everything else in the bottle and start it again. The desktop's size is only set when the bottle starts. Setting the bottle's DPI to 192 as well keeps Steam and other programs in it at their usual size. Without Ribosome, High Resolution Mode makes Spore's window half its size, so install this version in every copy of Spore in that bottle.

### Credits

Parts of the Flora Editor come from **[Flora Editor Reconstruction](https://github.com/A-xesey/Flora-Editor-Reconstruction)** (MIT License, Copyright (c) 2026 A-xesey), by [A-xesey](https://github.com/A-xesey), [Valla-chan](https://github.com/Valla-chan), [Splitwirez](https://github.com/Splitwirez), [0KepOnline](https://github.com/0KepOnline) and [Delta Unit](https://github.com/TheDeltaUnit), with thanks in its readme to [emd4600](https://github.com/emd4600), [Auntie Owl](https://github.com/plencka), [Liskomato](https://github.com/Tenderi4), [Gemini-HUN](https://github.com/Gemini-HUN), [VanillaCold](https://github.com/VanillaCold) and Luis Trigueros.

The fruit check, branch selection and the Sporepedia's Edit and Delete for plants are adapted from its code; this release's new Flora Editor features are Ribosome's own. None of the mod's files or artwork are included. The license is in `ribosome/3rdPartyLicenses`, with those of the other projects Ribosome uses (Luau, Lua, MinHook and SMAA).

### Known problems

- This release's new features have been tested on a Mac under CrossOver, not yet on a Windows PC. The Windows way of drawing at 200% was tried there with Wine set up like Windows at 200%.
- A stalk dropped where another already starts is hidden inside it until its ball is dragged away.
- At 150% or 175% display scale, and in full screen, the game is still stretched as before.
- In the editor, some leaves show as a solid shape without their gaps. The saved picture and the finished plant have the right shape.
- The game once closed or froze while opening a test plant whose first stalk was 4.5 long. The cause isn't known, so save before making a stalk very long.
- The Exporter doesn't export spaceships yet. Buildings and vehicles are untested.

### What's new

**Graphics**
- Sharp on high-resolution screens: the game is drawn with every pixel of the screen and its menus stay their usual size. Before, the system stretched a picture of half the width and height to fill the window, which made everything soft, anti-aliasing most of all. It turns itself on in a window on a Mac's Retina screen when CrossOver's High Resolution Mode is on for the bottle, and on Windows (or Wine) when the display is set to 200% or 300%; `[graphics] hidpi=0` turns it off. Other scales such as 150%, and full screen, are unchanged. Windows itself is untested: the Windows way was tried under CrossOver with the desktop at 192 DPI.
- The small red square at the top of the screen no longer stays there once the computer has been on for 25 days. It is meant to show for two seconds after Ctrl+Shift+A.

**Flora editor**
- Plants can have branches: drag the ball at the end of a stalk to bend it any way, and what grows from it follows. Before, every stalk stood straight up, so one added to another only made it taller. Drop several stalks on one end and pull them apart for a fork.
- The balls that bend a plant's limbs always show while building, at one size on the screen however thin the limb is, and the mouse finds a ball before anything drawn over it. Before, a thin limb's ball was a speck, and a limb hidden inside another couldn't be reached.
- A click on a ball selects its limb, so Delete or Backspace takes that limb off with everything on it.
- The 25 ready-made roots and branches whose squares in the parts list were empty have pictures.
- Random names for plants: the dice button beside a creation's name, which the other editors have, is there for plants too. The names are new ones, spelled like the real plants in the game's own list for its language (in English: Hophaera, Cybila, Nysandia).

**For modders**
- `editor.fixPlantLimbs()` also lets a plant's limbs be bent by the ball at their end, and keeps those balls in view.
- `editor.namePlants()` turns on the plant editor's random-name button.

## 0.1.2

The Flora Editor release: Spore's unreleased plant editor can now make, paint, save, edit and delete plants of every size, and they grow on planets. Download `ribosome-0.1.2.zip` to play with it, and `ribosome-sdk-0.1.2.zip` to write mods.

### Install

Unzip `ribosome-0.1.2.zip` into the folder with the `SporeApp.exe` you play, over an older version if there is one: `version.dll` goes next to the game, and the `ribosome` folder goes beside it.

- **Spore:** `SporeBin`
- **Galactic Adventures on Steam:** `steamapps/common/spore 24720/SporebinEP1`. Steam installs it as a separate game, so installing into Spore's own folder does nothing for Galactic Adventures.
- **Galactic Adventures on GOG:** `SporebinEP1`, beside `SporeBin`

`ribosome/ribosome.log` says what loaded. To uninstall, delete `version.dll` and the `ribosome` folder; no game files are changed.

### Credits

Parts of the Flora Editor come from **[Flora Editor Reconstruction](https://github.com/A-xesey/Flora-Editor-Reconstruction)** (MIT License, Copyright (c) 2026 A-xesey), by [A-xesey](https://github.com/A-xesey), [Valla-chan](https://github.com/Valla-chan), [Splitwirez](https://github.com/Splitwirez), [0KepOnline](https://github.com/0KepOnline) and [Delta Unit](https://github.com/TheDeltaUnit), with thanks in its readme to [emd4600](https://github.com/emd4600), [Auntie Owl](https://github.com/plencka), [Liskomato](https://github.com/Tenderi4), [Gemini-HUN](https://github.com/Gemini-HUN), [VanillaCold](https://github.com/VanillaCold) and Luis Trigueros.

The fruit check, branch selection and the Sporepedia's Edit and Delete for plants are adapted from its code. The ideas of choosing a plant's size first, making the models planets need, and replacing a deleted plant also come from it, done with Ribosome's own code. None of the mod's files or artwork are included. The license is in `ribosome/3rdPartyLicenses`, with those of the other projects Ribosome uses (Luau, Lua, MinHook and SMAA).

### Known problems

- The new Flora Editor features have been tested on a Mac under CrossOver, not yet on a Windows PC.
- In the editor, some leaves show as a solid shape without their gaps. The saved picture and the finished plant have the right shape.
- The game once closed or froze while opening a test plant whose first stalk was 4.5 long. The cause isn't known, so save before making a stalk very long.
- The Exporter doesn't export spaceships yet. Buildings and vehicles are untested.

### What's new

**Flora editor**
- Pick the plant's size before the editor opens: the Create menu has Small Plant, Medium Plant and Large Plant buttons in place of the one Plant button, each starting a plant of that size, with its name shown while the pointer is on it. Ctrl+Shift+F still opens a small plant. The idea of choosing the size first comes from Flora Editor Reconstruction (see Credits).
- Fruit: creatures eat from a small or medium plant only when it has at least 3 fruit (on a small plant, 3 low enough to reach) and none underground. The editor now says how much fruit the plant has as it changes, with what's missing, and the first Save of a plant creatures can't eat from stays in the editor to say why; Save again to keep it anyway. These rules come from Flora Editor Reconstruction (see Credits).
- Branches can be made longer or shorter: click a stalk and drag the arrow that shows on it. The game never let a plant's branches be selected, so its length handles never showed. This fix comes from Flora Editor Reconstruction (see Credits).
- A tall plant's skin follows it to its full height. Past a certain height the game refused to build the skin and kept showing the shorter one.
- Plants can be as big as the game's own trees: parts up to 24 high (it was 8) and 17 from the middle (it was 5), and a little below the ground, as most of Maxis's plants have. A bigger plant couldn't be saved: the game said "The creation cannot be loaded". If a plant still goes past the limits, the editor says which way, in each of the game's languages.
- Paint patterns: 107 of the plant patterns the game names never shipped, so some swatches painted nothing and Maxis's plants opened in paint mode with only their base colour. Each is now made from the creature pattern of the same name, or the nearest one (28 of them). The paint themes show the patterns they're named for.
- The paint swatches have colours: 115 of the 118 had none, so they showed grey. Each now has the colours of one of Maxis's own plants, one with the same pattern where there is one, and a picture to match, tinted from the game's own on your computer. The three that stay plain grey paint nothing visible: the two "blank" ones take a layer off.
- A plant's picture (in the Sporepedia and in My Spore Creations) shows the stalk behind a leaf: the gaps in a leaf used to cut a hole in whatever was behind it. Plants saved before this keep their old picture until they're saved again.
- Medium and large plants start with a longer stalk (1.5 and 2 times a small one's).
- Paint mode's tabs (Theme, Base, Coat, Detail) are there: their picture never shipped, so they had no width. The pictures are Ribosome's own. The swatches now fit their panel; they ran off the bottom.
- The mouse wheel zooms when the pointer isn't on a part (and anywhere in paint mode), and the view goes far enough out for a tall tree. The game kept the wheel for scaling parts, even with none under the pointer.
- Your plants are in the Sporepedia: My Creations lists them, with a plants button beside the creatures', buildings' and vehicles'. Before, it left them out. They can be deleted there too; the game's delete did nothing for a plant.
- The Sporepedia's Edit button works on plants, yours and Maxis's: open any of the game's own plants in the editor and make it your own. The edit and delete fixes come from Flora Editor Reconstruction (see Credits).
- Your own plants now show up on planets. The game never made the 3D models planets need, so with "Mine first" they left bare spots. They're now made in the background at the main menu (about a minute for seven plants, once), very tall plants included; until a plant is ready, the planet keeps the game's own. This applies to planets started from now on. The idea comes from Flora Editor Reconstruction (see Credits).
- A planet that has a plant you deleted grows one of the game's own plants of the same size in its place; otherwise nothing would grow there. The planet's save isn't changed. The idea comes from Flora Editor Reconstruction (see Credits).
- The size list (bottom left) now reads Small plant, Medium plant and Large plant, and opening a medium or large plant shows all three sizes with the plant's own selected; before, it scrolled so only one row showed. The size is where a plant grows on a planet and how big it's drawn there: a large plant grows as a tree.

**Planet Species**
- With "Mine first", your small and medium plants that creatures can't eat from (see Fruit above) are left out, and the game's own plants keep their places. A new choice, "Plants without fruit: Use them too", puts them in anyway. Of the game's own 102 small and medium plants, all but one have enough fruit (small ones have 3, medium 5).

**For modders**
- `editor.checkPlantFruit()` turns on the editor's fruit count and Save check; `planets.populate` takes `fruit = "needed"` (the default) or `"any"`.
- `editor.fixPlantSporepedia()` lets the Sporepedia edit and delete plants.
- `planets.buildPlants()` has the game make the models of the player's plants that have none, and returns how many are left.
- `tools/flora/extract_icons.py` writes out the game's editor icons and a spec for drawing new Flora Editor icons, and packs new ones.
- `planets.replaceDeletedPlants()` turns on the stand-ins for deleted plants.
- `editor.fixPlantLimbs()` lets a plant's branches be selected in the plant editor, for their length handles, and the mouse wheel zoom when it isn't on a part.
- `editor.createButton(id, handler, title)` takes an optional title, shown in the middle of the Create menu while the pointer is on the button. The key of one of Ribosome's words (such as `"editor.plant_small"`) shows that word in the game's language.
- The release's `licenses` folder is now `3rdPartyLicenses`, with Ribosome's own license beside it as `LICENSE.txt`.

## 0.1.1

A developer preview of Ribosome, a script extender for Spore. Download `ribosome-0.1.1.zip` to play with it, and `ribosome-sdk-0.1.1.zip` to write mods.

### Install

Unzip `ribosome-0.1.1.zip` into the folder with the `SporeApp.exe` you play: `version.dll` goes next to the game, and the `ribosome` folder goes beside it.

- **Spore:** `SporeBin`
- **Galactic Adventures on Steam:** `steamapps/common/spore 24720/SporebinEP1`. Steam installs it as a separate game, so installing into Spore's own folder does nothing for Galactic Adventures.
- **Galactic Adventures on GOG:** `SporebinEP1`, beside `SporeBin`

`ribosome/ribosome.log` says what loaded. To uninstall, delete `version.dll` and the `ribosome` folder; no game files are changed.

### New since the last test build

**Planets**
- **Planet Species** (new mod, Mods tab): set Plants or Creatures to "Mine first" to put your own creations on the planets the creature stage sets up. Each plant the game picks becomes one of yours of the same size, and each creature role that one of your creatures fits gets it. It's off by default, and planets already set up keep their species.
- Scripts can pick exact species with `planets.populate`, and list your own creations with `planets.mine()`.

**Settings screen**
- **Screen mode drop-down:** the Graphics tab's Full Screen Mode checkbox is now a drop-down: Full Screen, Borderless or Windowed.
- **Image quality tab:** a new Creation skin setting controls how fine a baked creation's mesh is.
- **Mods tab:** a new "Plugin graphics.dll" row turns all of Ribosome's graphics changes on or off. The change takes effect at the next start.
- **Languages:** the settings screen's words now come from UTF-8 language files in `ribosome/lang/`, in 22 languages, so translations can be fixed without rebuilding.

**Settings file**
- `ribosome.ini` is now created the first time Ribosome starts, with every setting, its default and a short note.

**Exporter** (new mod, part of 0.1)
- Ctrl+Shift+E saves a creation as a `.glb` 3D model for Blender and other programs. In an editor it saves what the editor shows, plants included; in a game it saves your creature.
- Exports go to `Documents/My Spore Creations/Exports`.

**Flora editor**
- Spore's unreleased plant editor, opened from a Plant button in the Create menu.
- Its parts are built from your own copy of the game the first time it starts with the mod, so none of the game's files ship with Ribosome.

**For modders**
- **Wireframe view:** with `hotkeys=1` in `ribosome.ini`, Ctrl+Shift+W shows creatures as wireframe, to see how fine their mesh is.
- **Readme:** a new "What's included" section lists each file and setting, and how to turn each one off.

**Fixes**
- Galactic Adventures on Steam: tested, and the install instructions now name the correct folder.
- The SteamStub line in `ribosome.log` no longer prints the same time twice.

### Tested

- Spore and Galactic Adventures (Steam) under CrossOver on macOS.
- Planet Species and the wireframe view were tested in Spore only.
- Galactic Adventures (GOG) on Windows 11 was tested with earlier builds.

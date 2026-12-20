# Ribosome roadmap

What Ribosome is meant to become, and how far it has got. Update this file in the same commit as the work.

- `[x]` done and seen working in the running game
- `[~]` built, but untested or incomplete (the note says which)
- `[ ]` not started

Tested so far on: Galactic Adventures (GOG) on Windows 11 (milestone 1), Spore (GOG) under Wine 11.16 on macOS
(milestone 1), and Spore (Steam) under CrossOver 26.3 on macOS (everything since; test drives in
`tools/drive/scripts/mac-*.txt`).

## The design in one paragraph

Three tiers. **Scripts** (Luau, sandboxed) are the normal way to mod, and are meant to carry over unchanged
to the native ports the [Spore decompilation](https://github.com/NoahBPeterson/spore-decomp) is working
towards. **Native plugins** (a C interface, not sandboxed) cover what scripts can't. **Source changes** come
once the game is rebuilt from source. Ribosome has an upper half (Luau runtime, events, handles, manifests,
plugin services) and a lower half, the backend, which today hooks the shipped game by address and in a port
would call the game's source directly. Scripts only see the upper half. Game facts (addresses, class
layouts, behaviour) come from the decompilation, which verifies them against the shipped game; Ribosome's
needs in turn tell the decompilation which classes to verify first.

## Milestone 1: load into the game and run a script (done)

- [x] `version.dll` proxy in the game folder; passes every real call through to the system's `version.dll`
- [x] Build detection by SHA-256: Spore and Galactic Adventures, 2024 release, Steam and GOG
- [x] Steam executables: they're wrapped in SteamStub, which decrypts the game's code just before it starts;
      Ribosome waits for that before it verifies or hooks anything (seen working 2026-11-28, Spore under CrossOver)
- [x] Luau 0.743 (git submodule), each script in its own sandboxed thread; no file, process or network access
- [x] `ribosome.log` with timestamps
- [x] `ribosome.version`, `.game`, `.store`, `.build`, and `print` for scripts
- [x] Windows 11 (GOG Galactic Adventures), Wine 11.16 (GOG Spore)
- [x] CrossOver 26.3 (Steam Spore, 2026-11-28): boots to the galaxy menu with every hook, the Image quality and
      Mods tabs, hotkeys, clicks. The game's own "[1004] Data directory" failure under Wine is fixed by the proxy
      (registry strings padded before the game starts)
- [ ] Proton
- [ ] Install instructions tested by someone else

## Graphics: the first mod (native, built into Ribosome for now)

Spore has no anti-aliasing setting at all; this track adds it, and on the way built the frame map and the
Direct3D 9 hooks the rest of Ribosome will reuse.

- [x] Frame map: the 3D scene is drawn into screen-sized render-target textures (layer 3), composited with
      bloom onto the screen (layer 22), and the UI is layer 30. A layer-table watch logs the layers.
- [x] Direct3D 9 device hooks (23 methods, the swap chain's Present, and `SetTexture` patched in place)
- [x] One-frame tracer (`trace.request` writes `trace.txt`)
- [x] FXAA as render layer 29, before the UI; too weak to matter, kept as the cheap choice
- [x] Supersampling 2x to 4x: enlarged scene targets and depth buffer, scaled viewports, box-filter resolve
- [x] Render scale applies immediately, through RenderWare's device reset
- [x] Graphics options: an "Image quality" tab in the settings screen (render scale 1x to 4x, anti-aliasing,
      sharpening), in 22 languages, saved in `ribosome.ini`. Built at run time; no game file replaced
- [x] High-resolution screenshot: Ctrl+Shift+S saves the 3D scene at the render scale (6880x3868 at 4x) to
      `Pictures\Spore`
- [~] Frame-timing line in the log every 10 s. The "time in Present" figure is misleading (Spore waits for the
      GPU elsewhere); replace it with a GPU timestamp measurement
- [~] Crash after switching away from the game and back: a crash dump showed the frame tracer reading a
      render target the device reset had freed; fixed (2b05bac), not yet retested in the game
- [ ] Recommend a render scale per GPU (the 90 C at 4x seen on the test laptop was its broken fan)
- [ ] Screenshots with bloom (render layer 22's composite at full size for the shot)
- [ ] Screenshots with the UI, optionally
- [x] SMAA 1x (high preset), from the reference shaders (`third_party/smaa`, MIT). `antialiasing=0/1/2` (off,
      FXAA, SMAA); with the debug keys on (`hotkeys=1`), Ctrl+Shift+A cycles them
- [x] Sharpening with FSR 1's RCAS filter, after anti-aliasing: off, low, medium, high (`sharpening=0..3`)
- [x] High-resolution screens (2026-12-17, `src/core/hidpi.cpp`): in CrossOver's High Resolution Mode the window
      and backbuffer get twice the game's pixels while the game is told its own sizes (its window, screen and
      mouse imports and messages halved, what it sets doubled), and supersampling treats the larger backbuffer as
      one more enlarged target, so the menus, drawn by vertex shaders in the game's pixels, keep their size. The
      scene's scale is rounded up to a multiple of the screen's (3x on a 2x screen is 4x), and the resolve makes a
      copy at whichever size the target reading it has. Seen in Galactic Adventures and Spore on a MacBook's
      Retina screen: galaxy screen, menus, plant editor with clicks and drags, 4x with SMAA at the same frame
      rate. Windows at 200% or 300%: `version.dll` wraps the game's CreateWindowEx imports and declares the
      process DPI-aware just before its first window when the display's DPI (AppliedDPI, or Wine's LogPixels) is
      a whole multiple of 96; the core then takes the scale from the real DPI. Seen under CrossOver with the
      desktop at 192 DPI (Wine stretches unaware programs as Windows does): same result, clicks and drags work.
      Not done: tested on Windows itself, 150% and 175% (no whole-pixel scale), full screen, the mode chosen
      on the Image quality tab
- [x] Base Spore (`SporeBin`): played into the cell stage (Steam, CrossOver) with 4x supersampling, SMAA and
      sharpening 3 switched on in the game, 2026-11-28

## Milestone 2: hooks by name

- [~] Check the bytes before patching: done by hand for each hook so far (vtable slots, hot-patch area)
- [x] Shared hook service on game functions (MinHook): hooks on one function chain, newest first
- [x] Ordering rules between mods (issue #1): `loadAfter` / `loadBefore` in the manifest (soft: fine when the other
      mod isn't installed), dependencies always first, otherwise by id, so the same mods always load in the same
      order; event handlers run in load order. Rules that form a cycle are set aside with a message.
      `ribosome-check --order <mod.luau>...` prints the order the game would use. Seen in the game (2026-11-27,
      `examples/order-test`): loaded before Hello against id order, and its editor handler added 5 s after start
      installed the hooks and fired
- [x] Exclusive claims: `claims = { "combat.damage" }`; two mods that would load with the same claim both stay out,
      and the log names both, until the player turns one off
- [x] Event hooks install when the first handler appears, also when it is added after startup (from a task)
- [ ] Ownership of game hooks between mods: mods can't patch the game themselves (Ribosome owns every hook and mods
      register handlers); a patch registry for native plugins waits for milestone 4
- [x] Address tables per build, generated from the decompilation: `tools/gen_addresses.py` writes
      `data/functions.tsv` (17,641 named functions, 17,551 with a Galactic Adventures address); every fingerprint
      checked against both GOG executables
- [x] Look up game functions by name, per build, with the fingerprint checked in memory before hooking
- [x] First script events: `combat.beforeHit` and `combat.afterHit` from `SP::cCombatant::TakeHit` (amount,
      damage type, cancel); `ribosome.on(event, handler)`. Example: `examples/combat_test.luau`. Seen working
      in a creature-stage fight (2026-11-26). Each hit also carries the target's health and damage state, and whether
      the player hit or was hit (all checked in a fight). Handles to the creatures themselves wait for milestone 3

## Milestone 3: the mod system

- [x] A mod is a folder in `mods\`: `mod.luau` (the manifest, written in Luau as a typed table) and `init.luau`.
      The manifest's fields are described once, in `types/ribosome.d.luau`; `tools/gen_manifest.py` makes the
      loader's field table and `docs/manifest.md` from it. Unknown fields, missing ones, wrong types and bad
      formats are errors with the file, line and fix ("did you mean `dependencies`?"); a mod with any error
      doesn't load. Dependencies load first (missing, too old or cyclic ones stop the mod). Seen in the game
      (2026-11-26): every test mod's error came out as written, and the rest loaded in dependency order
- [x] `ribosome-check` (tools/check): Luau's type checker with Ribosome's definitions, plus the game's manifest
      checks, for authors and CI
- [x] Editor support through luau-lsp and `types/ribosome.d.luau` (checked with ribosome-check, which uses the
      same checker; not yet tried in an editor)
- [ ] Permissions: a mod asks, the player allows (files, network, ...)
- [x] Storage: `storage.get(key)` / `storage.set(key, value)`, each mod's saved data in
      `ribosome\storage\<mod id>.luau` (a Luau table literal, written about a second after a change; a file that
      doesn't read is kept as .bak). Data only (no functions), 1 MB per value, 4 MB per mod. No permission needed:
      it can only reach its own file. Seen in the game (2026-11-27, `examples/storage-test`): a start count and the
      editors opened survived a restart
- [x] Object handles, first kind: `Combatant` (health, which scripts can set; damage state; `isPlayer`;
      `destroyed`), from `game.player()` and the combat events' `hit.target` / `hit.attacker`. A handle holds a
      game reference, so it is always safe to use. Seen working: health set, creatures held, deaths seen
- [x] `destroyed` turns true in the game: two held creatures (one dead, one alive) reported removed on exit to the
      main menu, with no crash. Corpses stay in the world until the planet is left, so killing one is not enough
- [~] Creature handles: `combatant.creature` (and `creature.combatant`), with `position`, a vector from the
      planet's centre, from the creature's spatial part (+0xc0; the shipped getter `lea eax, [ecx + 4]`), and
      `orientation`, a unit quaternion {x, y, z, w} (+0x10). Seen in the game: Galactic Adventures
      (2026-11-27, `examples/creature-test`): the player's creature walked 13 units, at 503.6 from the planet's
      centre, and +0x10 held a unit quaternion; Spore (2026-12-03, Steam under CrossOver,
      `tools/drive/scripts/mac-creature.txt`): `isPlayer` true, the same combatant as `game.player()`, 504.3 from
      the centre, followed through 35 units of the opening walk, orientation of length 1.000. The creature's vtable
      is 0x0146a080 in Galactic Adventures and 0x0146a0e0 in Spore (its 67 slots match Galactic Adventures' through
      spore-decomp's address map). Not yet seen: creatures other than the player's (the combat events'
      `hit.target`; the code is the same)
- [~] Any combatant's object: `combatant.kind` ("creature", "vehicle", "other"), `combatant.position` and
      `combatant.orientation`, through the object's AsInterface (vtable +0x0c) with cSpatialObject's type id
      0x01186577, so every game object with a place in the world answers, whatever its class (buildings, ships).
      Vehicles by their vtable (cVehicle's constructor: 0x01474c08 in Spore, 0x01474b90 in Galactic Adventures;
      combatant at +0x508). Seen in base Spore's creature stage (2026-12-03): the player's combatant said
      "creature" and the same place as `creature.position` at every sample; vehicles through `game.objects` below
- [~] `game.objects([kind])`: every game object with a place in the world, as `GameObject` handles (kind,
      position, orientation, combatant, isPlayer, destroyed), from the noun manager's list of all objects
      (cGameNounManager::GetAllNouns, +0x78; each object's node at +0x0c). Destroyed is the byte at +0x21 (the
      shipped getter); the header's +0x14 isn't it. Seen in base Spore's creature stage (2026-12-03,
      `examples/objects-test`): 101 creatures among 831 objects, the player's object with the player's combatant
      and place, other creatures' health read; in the civilization stage (`tools/drive/scripts/mac-civ.txt`) 413 objects,
      294 that fight, and a vehicle (kind from its vtable) on the surface, 504.0 from the centre, health 313.6. Not
      yet: a "building" kind (buildings are "other" for now) and vehicles seen moving (the tutorial pauses the game)
- [ ] More kinds of handles: planets, cities, tribes
- [x] Editor events: `editor.on("enter" | "leave" | "partFromPalette", fn)`, each with the editor (`config`:
      "creature", "cell", "building", ...) and its mode (parts, paint, play), from `cAppModeEditorBase::Activate`,
      `Deactivate` and `PurchaseBlock`; fields only where byte-exact decompiled code proves them
      (`docs/creature-editor.md`). Seen in the creature editor (2026-11-27, `examples/editor-test`): enter, seven
      parts, leave. Not covered: the Adventure editor (`cCommunityEditor` has its own Activate), parts added other
      than from the palette, parts removed
- [x] Scheduler: `task.wait`, `task.spawn`, `task.delay` (Roblox's names); script top levels are tasks; run once
      per frame after Present, on the game's main thread (the same thread as combat, checked in the log)
- [x] Time limit on every run of script code (100 ms; 2 s for a script's first run), counted in the thread's CPU
      time. Wall time stopped one-line handlers during slow frames (17 times in a 35-minute fight); CPU time
      stopped none in the next fight. `examples/limit-test` loops forever in a task, a spawned task and a top
      level: each was stopped after 100 ms with its file and line, and the game and other tasks carried on
- [x] Events API: `on` (ribosome, editor, settings) and `input.bind` return a `Connection` with `disconnect()` and
      `connected`; handlers run in load order (milestone 2). Seen working 2026-11-27 (hotkey-test's F10
      disconnects itself after three presses)
- [x] Settings API: folded into the Mods tab, which shows each mod's options (`options` in mod.luau) and
      hotkeys; a mod doesn't build rows of its own
- [x] Hotkeys: `input.bind("Ctrl+Shift+H", fn)`; the handler runs as a task. Exact modifiers, Spore must be the
      active window, Ribosome's own keys are reserved, a second binding of a taken combination is refused with
      the owner's name, and a bad key name is an error that says what the names are (`examples/hotkey-test`,
      all seen working 2026-11-26). Unbinding: the returned Connection. The player changes a mod's keys in
      settings.luau's `keys` (each key a mod binds is listed there, as itself, the first time); seen working
      2026-11-27 (F9 mapped to Ctrl+F9 by a test drive). The Mods tab changes them too: a row per key, "Change..."
      then the new key; it works at once, a taken key is refused with its owner, "Default" puts the mod's key
      back (seen working 2026-11-27, `tools/drive/scripts/keys.txt`)
- [x] "Mod options" page in the options menu: a "Mods" tab in the settings screen turns each mod on or off and
      sets each mod's own options, saved to settings.luau (seen working 2026-11-27)
- [x] Mods tab changes apply at once: a mod turned off is unloaded (its handlers, tasks and hotkeys), one turned on
      runs its init.luau, both through the same load plan as startup (dependencies, order, claims); new option
      values reach `settings.get` and `settings.on("changed", fn)`. Seen in the game (2026-11-27): an option change
      reached "Never die" at once, Hotkey test turned off, Editor test turned on and its handler ran before Order
      test's (load order kept for a mod loaded later)
- [x] Tuning: `tuning.get`, `set`, `reset`, `list` on the app properties or any `.prop` list
      (`"GROUP!INSTANCE"`), undone when the mod is turned off; changes in a mod's first lines apply before the main
      menu. Names from the game's own definition files (4,263, read from `Data\PatchData.package` on disk), so
      names map to the right ids; `tuning.property.` completes them in an editor, with descriptions for 347 from
      `data/property-docs.tsv`. `ribosome.key` and `ribosome.nameOf`. Seen in Spore and Galactic Adventures
      (2026-12-19)
- [x] Console and messages: `console.run(line)`, `messages.on(id, fn)`, `messages.send(id)`
- [x] Pause and time: `game.pause`, `resume`, `paused`, `dayLength`, `setDayLength`
- [x] Creature control: `creature:moveTo`, `push`, `playAnimation`, `interruptAnimation`, `animation`, `idle`;
      `combatant.invulnerable`
- [x] Civilization money: `civ.money`, `civ.spend` (2026-12-20: 3000, spend 25, then 2975)
- [x] Volumes and mute: `audio.volume`, `setVolume`, `muted`, `mute`, `stopAll`
- [x] Planet queries: `planet.heightAt`, `radiusAt`, `waterDepth`, `seaLevel`, `surface`
- [x] Deaths: `ribosome.on("combat.death", fn)`. Seen 2026-12-20: the player's creature, killed by another
      creature, took 20 hits of 0.5 from 9.5 health; the last left it incapacitated (state 2) and the event ran
- [x] Sounds: `audio.play(name, position)`, `audio.stop`. Heard 2026-12-20: `ui_mission_complete` (as the game
      plays it), and cut short by `audio.stop` after 0.4 s. A name is only hashed, so any name gives an id; the
      game plays nothing for one it doesn't have
- [x] Storms: `planet.storm(position, seconds)`, the thunderstorm of the game's random rain event (its
      StartLocalThunderStorm, read from the event's call at +0xa2, the same in both games). Only with Effects on High,
      on planets with an atmosphere (the weather manager's storm count, +0x160). Seen 2026-12-20: rain around the
      player 12 s and 24 s after the call. `planet.weather(false)` stopped it at once; `planet.weather(true)` lets
      the weather's effects run again but brought no rain back (SetWeatherOn only switches the effects world)
- [x] Effects: `effects.play(id, position, scale)` starts any of the game's effects by id or name, at a point with
      up away from the planet's centre (EffectsManager slot 0x2c; SetTransform 0x14, as CPlaceableEffect places
      its own), and `effects.stop`. Galactic Adventures' placed weather (rainfall, snowfall, ash storm, aurora,
      dust devils, lightning, fog, rainbow) is in its effect directory, which the game loads at startup in every
      mode: but only when the registry names the expansion (`SPORE_EP1`, see install.md). Seen 2026-12-20 in
      Galactic Adventures' creature stage: rainfall around the player 3 s and 20 s after the call; snowfall
      started, not judged on screen; a made-up id is refused
- [x] Weather's effects (2026-12-20): `planet.weatherEffects` reads and sets the weather manager's effect ids (the
      always-on ambient, the in-storm loop box, roaming and local storms; the id in use and each temperature's),
      restarting the ambient and in-storm ones; `planet.weatherParams` holds float parameters (emit, size, life,
      rate, alpha: SetFloatParams, slot 17) on them; `planet.stormy` holds app flag 0x16 (in a storm) on. Seen in
      Galactic Adventures' creature stage on a warm planet: the cold in-storm snow as ambient and in-storm effect,
      3x emit, 1.5x size, flag held, five cold storms: snow falling and landing 22 s and 52 s in. Emit 8 with rate 8
      closed the game at once (no report). The planet had no roaming storms (their id 0); setting one is
      untested on screen. `planet.climate` holds the temperature app flags (0x17 ice to 0x1b lava) and on release
      clears the manager's last-seen temperature (+0xec) so it works its own out again; `effects.move` re-places a
      mod's effect. Galactic Adventures' snowfall and snowflurry following the player: played by hand
      2026-12-20, "it works". The game's own weather snow stays light even with the ice climate
- [x] Empires: `space.empires()` (every empire's id, from the star manager's map at +0x150), `space.money`,
      `setMoney`, `addMoney`; `space.relationship`, `atWar`, `allied`, `makeAlliance`, `makeWar`, `makePeace`. Seen
      in a new space-stage game (2026-12-20): 2,120 empires; with one of them, alliance (allied), war (at war, the
      alliance ended, relationship -5) and peace (no longer at war). Between two AI empires, `makeWar` set their
      relationship to -5 but `atWar` still said false: how the game keeps wars between AI empires isn't known yet
- [ ] "Won't work without Ribosome" mark on saves made with mods that change them
- [~] Conflict handling between mods (issue #1): ordering and claims done (milestone 2); shared services and a
      patch registry wait for native plugins

## Milestone 4: native plugins

- [x] A C interface (`include/ribosome_plugin.h`, version 1): DLLs in `ribosome\plugins\` export
      `ribosome_plugin_init(const RibosomeApi*)`; the API has the log, game functions by name (checked) and
      link-time to live addresses, hooks through Ribosome's hook service (chained, the newest first), the D3D9
      device with frame and reset callbacks, and script functions (`plugins["<plugin>"].<name>(...)`; nil,
      booleans, numbers and strings, and errors raised in the script). Seen in the game (2026-12-03, Steam Spore on
      the Mac, `examples/plugins/hello-native` with `examples/plugin-test`): the hook chained ahead of Ribosome's
      on SP::cApp::SwitchMode, frames and a device reset counted, `add(2, 3)` = 5 and its error reached the script
- [x] Version 2 of the interface, the services a graphics plugin needs: render layers in Spore's renderer, the
      player's keys (reserved against mods' `input.bind`, which is told whose key it is), settings in
      ribosome.ini (the plugin's own section), drop-downs on the Image quality tab (`#low`/`#medium`/`#high`
      show the game's own words), the supersampling exemption, the backbuffer size, the game's language and the
      ribosome folder
- [x] FXAA, SMAA and sharpening moved out of the core into `graphics.dll` (`src/graphics`, installed into
      `plugins\`), the first native plugin; same settings (`[graphics]`), keys and tab rows as before. Seen in
      the game (2026-12-03, Steam Spore on the Mac, `tools/drive/scripts/mac-graphics.txt`): layer 29 drawn,
      Ctrl+Shift+A and Ctrl+Shift+D, both rows on the tab and SMAA picked there, a mod's Ctrl+Shift+A refused
- [x] Supersampling and the scene screenshot into `graphics.dll` too (`src/graphics/supersample.cpp`), on
      more version 2 services: chained hooks on the Direct3D device's methods (`hook_device`, inside the core's
      tracing hooks; `on_device_ready`), screenshot requests (`on_screenshot`, `save_render_target`), the
      scene rebuild, and choices whose items describe themselves (the resolution of each scale). The core keeps
      the device hooks' tracer, frame timing, the frame and reset points and the screen screenshot. Seen in the
      game (2026-12-03, `tools/drive/scripts/mac-supersample.txt`): 2x on the galaxy screen with its 2336x1460
      scene screenshot, 1x and then 3x picked on the tab with the scene rebuilt each time, the cell stage at 4x
      with SMAA (the composed frame captured); without graphics.dll, no Image quality tab and screen screenshots.
      Found on the way: at 4x the cell stage's scene screenshot holds only the background (an older bug, issue #4)
- [x] Version 2 reviewed and frozen (2026-12-06, issue #9): every function says which thread may call it and
      when; frame and reset callbacks only during `ribosome_plugin_init` like the other registrations (a later
      call raced the frame loop); `RibosomeChoice` starts with its `size`, so it can grow; the getter is
      `is_exempt_from_supersampling`; the 32-bit layout is checked when Ribosome compiles
- [ ] Plugins in the Mods tab (on or off; for now every DLL in `plugins\` loads)

## Milestone 5: tooling

- [x] Test drives: `ribosome\drive.txt` steers the game from inside (wait for an app mode or a log line, click,
      press keys, save screenshots, quit; src/core/drive.cpp), and `tools/drive.sh` deploys, runs a drive on the
      test machine and collects the log and screenshots. Every app mode switch is logged. On the test
      laptop (2026-11-27) `tools/drive/scripts/creature.txt` goes from launch to the creature stage of the saved
      game in about 45 s, and `hotkeys.txt` runs the hotkey test there, `keys.txt` the Mods tab's key rows. A failed
      step saves `failed.png`; `absent <text>` checks that something didn't happen. `tools/drive-cx.sh` runs the same
      drives on this Mac, in the Steam copy of Spore in a CrossOver bottle (`mac-menu.txt`, `mac-options.txt`,
      `mac-keys.txt`; 2026-11-28; `mac-creature.txt` starts a new creature-stage game through the console's
      `levels -unlock`, which opens every stage for new games, 2026-12-03). Shots while supersampling hold only the 3D scene (that is the high-resolution
      screenshot), so drives that look at the interface set `ini graphics supersample 1`.
- [x] Drives that wait for the game instead of the clock (2026-12-04): `wait ui` / `click ui <text|0xID>` find the
      game's own UI windows (src/core/uitree.cpp, on the main thread after Present) and click a window once it has
      stayed in place for 0.5 s; `click ... until <mode|log|ui|gone ...>` clicks again until the result shows;
      `dismiss ui` clicks away popups that follow one another; `dump ui [all]` lists the windows to write drives
      from. `mac-creature.txt` was rewritten with them: from the galaxy menu to a walking creature with no fixed
      sleeps (the old one failed on a loaded Mac when the creature picker filled in late)
- [x] `ribosome.ini` `[startup] intro=0` stops the opening movie as it starts, so the galaxy menu is up about 10 s
      sooner (src/core/appmode.cpp). Seen working 2026-11-27.
- [x] CI on GitHub Actions (`.github/workflows/build.yml`): on every push and pull request, the DLLs built with
      MinGW-w64 (kept as the run's artifact) and with MSVC, `ribosome-check` on every example mod, and the
      manifest's generated files checked; all green 2026-11-27
- [x] CI check of every shipped address against the decompilation's fingerprints (`tools/check_addresses.py`,
      spore-decomp's `tools/ci/fingerprints.jsonl` on GitHub): size, mask and hash of each row's Spore address.
      Its first run found 91 stale rows (functions whose bounds the decompilation has since corrected); the table
      was regenerated (21,878 functions). Galactic Adventures' addresses are checked in the game only (their map
      isn't public)
- [x] Generated script API documentation: `docs/api.md`, from `types/ribosome.d.luau` by `tools/gen_api_docs.py`
      (CI fails when it is out of date)
- [x] Drives open nothing outside the game: while one runs, the game's `ShellExecuteW` is refused and logged, so a
      click that lands on a link (Register, spore.com pages) can't start the machine's web browser (2026-12-20,
      after a drive opened spore.com)
- [ ] Example mods

## Milestone 6: ports of existing mods

- [~] Borderless window, part of `graphics.dll` (`src/graphics/borderless.c`; a separate example plugin until
      2026-12-12): in windowed mode the window loses its border and covers its screen
      (`[graphics] borderless_fill=screen`, the default) or stays in place (`window`), and gets the style back each
      frame if the game resets it. Chosen in the Graphics tab, where Ribosome replaces the game's Full Screen Mode
      checkbox with a drop-down (Full Screen, Borderless, Windowed; the game's own option underneath), applied
      when the player accepts. Seen under CrossOver (2026-12-13): picking Borderless and accepting covered the
      screen. Not yet seen filling a Windows screen
- [~] Flora editor (`mods/flora-editor`): Spore's unreleased plant editor, opened from Small, Medium and Large Plant
      buttons Ribosome adds to the galaxy screen's Create menu (`editor.createButton`, with hover titles), with its paint fixed (`editor.fixFloraPaint`).
      Maxis shipped none of its parts' models; Ribosome builds them, their textures, a start plant of each size and the menu
      from the game's own packages the first time the game starts with the mod (`src/flora`, 2.5 s under
      CrossOver, then cached in `ribosome/cache/`), so nothing of the game's ships with it. Seen under CrossOver
      (2026-12-12): parts placed and removed, painted, tinted in build mode, saved and reopened. The size list
      (small, medium, large; `editor.fixPlantSizes`) reads in words and shows all three sizes when a plant opens;
      seen (2026-12-14): a plant saved as large, reopened as large, and grown at tree size on a new creature-stage
      planet in a large plant's place. Fruit (`editor.checkPlantFruit`, rules from Flora Editor Reconstruction):
      seen (2026-12-15): the count read from the editor's parts as fruit went on (0, 1, 2, 3), the first Save of a
      2-fruit small plant held back with the reason, a 3-fruit one saved at once; Planet Species left the player's
      7 fruitless plants out and took a 3-fruit one, while the game's own picks (3, 5 and 8 fruit) pass
      (of all 153 shipped plants only the small 0xf800327f has too few, 2).
      Branches (`editor.fixPlantLimbs`, the selection fix from Flora Editor Reconstruction): seen (2026-12-15): a
      stalk clicked, its length arrow dragged up to the limb's limit and back down, undone, and a leaf put on the
      drawn-out part; the skin now reaches full height (builds over the tessellator's 256 cells were refused, so
      it stayed short), in the editor and in the saved picture. A
      saved plant's picture shows the stalk behind a leaf's gaps (`PlantPictureCut` in d3dhooks.cpp). Known: in the
      editor itself a leaf shows as its whole flat outline, without its gaps.
      Bending: the plant editor's setup leaves out the creature editor's limb tool, so every limb stood straight up.
      Listing the tool there made limbs bend but new ones couldn't be attached, and the game froze once; Ribosome
      turns it on only for a limb's end ball (`ToolEnabled` in editor.cpp). Seen (2026-12-15, Galactic Adventures):
      two stalks on one end pulled apart into a fork, the trunk bent with its branches following, a twig grown
      from a branch's end along it and drawn out, a leaf on it, undo and redo, a limb pulled off, and the plant
      saved with its branch to the side. Not tried: regular Spore.
      The balls (2026-12-16, Galactic Adventures): shown all the time in build mode at one size, gone in paint mode
      and in the saved picture; picked before the length arrow or a limb over them (`Pick`); a click on one selects
      its limb. Seen: two stalks on one joint pulled apart by their balls, a claw's finger and a stalk taken off with
      Backspace and undone, a saved plant with branches opened again as it was. Several limbs put on one joint still
      start in the same place, hidden in each other, until pulled apart.
      Size and zoom: seen (2026-12-15) in Spore and Galactic Adventures: Maxis's Lingulus (parts from -0.38 to 17.3
      high) opened, seen whole, zoomed with the wheel, renamed and saved. The notice for a plant past
      the limits shows on Save (seen with the limits set low for the test), and a 14.7-high plant of the player's grows
      as the trees of a new creature-stage planet. Medium and large plants start with a longer stalk. Known: a start
      stalk of 4.5 (one of Maxis's has it) left the game closed or stuck as the editor opened, once; 3.3 is fine.
      Random names (`editor.namePlants`): seen (2026-12-15) in Spore and Galactic Adventures in English: the dice gives
      a new name each time, and the plant is saved under it. The other 14 languages' lists are in the game's files,
      but haven't been seen in the game.
      Sporepedia (`editor.fixPlantSporepedia`, and filter lists built into the package; from Flora Editor
      Reconstruction): seen (2026-12-15): the player's 7 plants in My Creations, a saved plant reopened with Edit as
      it was saved, deleted (its 5 records gone from EditorSaves.package, the other 45 kept, still gone after a
      restart), and Maxis's Alorge opened for editing as a large plant. Galactic Adventures' lists keep their
      adventures (checked in the built package, not in the game).
      Deleted plants (`planets.replaceDeletedPlants`): seen (2026-12-15) on new creature-stage planets: without it, a
      planet with 5 of its 9 plants missing loads, with nothing in their place; with it, a missing plant of each size
      gets a stand-in of that size, and a plant really deleted in the Sporepedia gets one of its own size. Not yet:
      the later stages (several of the game's uses of a plant there don't check for a missing one), Windows, Galactic Adventures.
      Curls: seen (2026-12-15) to bend by the balls along them, and to lengthen by a piece's arrow after a click
      between the balls (the rest of the spiral straightens); Ctrl+Z undoes it.
      Paint: seen (2026-12-15) in Spore and Galactic Adventures: the four tabs (own pictures, `draw_tabs.py`), each
      painting its layer; a 14.7-high plant painted by a swatch whose pattern never shipped; and in Spore, Maxis's
      Lingulus in its three colours in paint mode (build mode shows only the base colour). Swatches: colours from
      Maxis's plants and tinted pictures for the 115 that had none (`SwatchColors`, `SwatchPictures`); seen in all four tabs
- [~] Planet species (`mods/planet-species`, `planets.populate` in `src/core/planets.cpp`): the player's own plants
      and creatures, or a list of creations, on the planets the creature stage sets up, where they fit (a plant
      size the game picked; a creature role). Seen under CrossOver (2026-12-13, a new creature-stage game): the
      player's 7 plants (in EditorSaves.package, a DBPF 3.0 file) found, the planet's 3 small plants replaced by
      them (all 7 are small), and two chosen creatures given the roles they fit. But the plants
      had no models and didn't show (found 2026-12-15): `planets.buildPlants` has them made at the main menu, and a
      plant without models is passed over. Seen: the player's plants growing on new creature-stage planets, the
      7-unit-tall one too; the models kept after a normal exit; the game's plants kept when none were ready. Not yet: Galactic Adventures, Windows, a save
      reloaded, the space stage's planets
- [ ] Autosave
- [ ] Others, with credit, where their licenses allow

## The script API

What scripts can use today ([`api.md`](api.md) has every function), and what is planned. What modders ask for
should decide the order of the rest. [`research/`](research/README.md) lists what the decompiled code makes possible,
with a ranked list of APIs to build next.

| Namespace | What scripts get | Status |
|---|---|---|
| `ribosome` | version, game, store, build; `ribosome.on("combat.beforeHit" \| "combat.afterHit")`, with the hit's damage changeable or cancelled | done |
| `game` | `game.mode()`, `game.stage()` and their change events; `game.player()`; `game.objects()` with positions and orientations | done |
| handles | `Combatant` (health, state), `Creature`, `GameObject`: safe references that go stale, not dangling, when the object is destroyed | done |
| `task` | `wait`, `spawn`, `delay`; a CPU budget per call | done |
| `input` | `input.bind("Ctrl+Shift+H", fn)`: hotkeys the player can rebind in the Mods tab | done |
| `ui` | `ui.message`: a notice for the player | done; more of the interface planned |
| `editor` | `editor.on("enter" \| "leave" \| "partFromPalette")`, `editor.open`, buttons | done; editor rules, costs and part events next |
| `settings` | the mod's options from the Mods tab, `settings.on("changed")` | done |
| `storage` | per-mod saved data: `storage.get` / `storage.set` | done |
| `plugins` | functions native plugins add for scripts | done |
| `planets` | `planets.populate`: the plants and creatures planets get in the creature stage; `planets.mine()` | done |
| `tuning` | the game's property lists by name or id, with names and descriptions in an editor | done |
| `console`, `messages` | cheat console lines; the game's messages, received and sent | done |
| `game` (time) | `pause`, `resume`, `paused`, `dayLength`, `setDayLength` | done |
| `audio` | `play`, `stop`, `stopAll`, volumes and mute | done |
| `planet` | ground, sea and surface queries; storms, and switching the weather's effects off | done |
| `space`, `civ` | the list of empires, their money, relationships, war, peace and alliances; civilization money | done; wars between AI empires not read yet |
| `creations` | the player's creations: list, export, bake | done |
| more of the game | missions, game options, Cell stage, cameras, lighting, UFO, packs; tribes and cities | planned ([research](research/README.md) ranks them) |

## Work this needs from the decompilation

- [ ] Correct the `cCombatant` header: the shipped code keeps the damage state at +0x34 and health at +0x38
      (the header says +0x10 and +0x14), and a creature's `cCombatant` is at +0x5a8 (the header says +0x4c8).
      Found from the shipped code and measured in the game for Ribosome's combat events
- [ ] Publish the base-to-Galactic-Adventures address map (`ga_map.json`, addresses and hashes only)
- [ ] Fix the `SP::Renderer` misname at 0x0080d710

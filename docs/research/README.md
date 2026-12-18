# What Spore's decompiled code lets mods do

Research from 2026-12-17, made from the spore-decomp source at that date. How it was made: every function of the game's gameplay, animation, terrain, effects, editor, baking, engine, interface and audio code was listed with its address in Spore and Galactic Adventures and its match status, and split into 54 batches. Haiku agents went through each batch for anything a mod could use (1,975 findings), a script checked that every cited address exists (all 7,222 did), Sonnet reviewers then read the code behind the high-value findings and a third or more of the rest, keeping, correcting or dropping each, and Sonnet writers wrote one chapter per area. [`findings.tsv`](findings.tsv) has every kept finding in one table. One file was not covered: `SPEngine/SPGraphicsMeshBuilder.cpp` (engine mesh building).

None of it was tried in the game. A finding is what the code shows; Ribosome's own APIs have needed a few tries in the game each time (field offsets in the decompilation's headers were wrong in places), so treat offsets and meanings as leads.

This research covers the parts of Spore (2008) and Galactic Adventures that a script extender can reach: the gameplay code (SPGonzago: cell, creature, tribe, civilization and space stages, missions, adventures), creature animation (SPCreatureAnim), planets and terrain, the Swarm effects system, the editors and creation baking, the engine (rendering, lighting, physics, resources, saves), the interface and cameras, and audio. About 31,700 decompiled functions were triaged in 54 batches for anything a mod could use, and every finding was then reviewed against the decompiled source. In the chapters, "verified in code" means a reviewer opened the cited function body and confirmed the claim; "name-only" means the claim rests on function names and signatures; "unchecked" means the first-pass reading was kept without opening the source. Nothing was tried in the running game, so every field offset, message id and property meaning still needs a check in the game, even when the code was read. Addresses in the chapters are given for Spore and for Galactic Adventures.

## The best APIs to build next

Ranked by value for the cost: the first items are small, verified functions or plain fields; later items need a hook with a callback, an object pointer Ribosome does not hold yet, or more decoding.

1. **Pause gates**: `game.time.pauseGate(reason)`, `pause`, `resume` (game-wide). The game already counts named pause reasons and resumes only when all are released, so a mod can hold a pause without fighting the game.
2. **Invulnerability**: `creature.invulnerable = true` (creature). One byte at combatant +0x80 that `TakeHit` tests before any damage; works for creatures and buildings and pairs with the existing hit events.
3. **Death events**: `creature.onDeath` from message 0x01622184 (creature) and `cell.onDeath` from `sDeath_Start` (cell). One listener or hook gives every death, the base for kill counters and quests; the creature one needs no new hook.
4. **Run existing commands and cheats by string**: `ribosome.commands.run("...")` through `ExecuteCommandFormatted` (game-wide). The command server already executes formatted strings, which opens all the shipped cheats (see Surprises) to scripts.
5. **Tuning properties by name or id**: `ribosome.tuning.get/set` and `prop`-style access (game-wide). Nearly every cost, rate, limit and timer is in property lists; the game's own `prop` cheat already reads and writes them.
6. **Names and keys**: `ribosome.key(name)`, `ribosome.nameOf(key)` plus SPID hashing and debug names (game-wide, editors). Pure functions, easy, and useful in every other API and in logs.
7. **Play a sound at a position**: `audio.play(name, pos)` via `Start3dSoundByName` (audio). Plays any existing game sound; the message layout is confirmed by the receiving function.
8. **Volumes and mute**: `audio.volume(group)`, `audio.stopAll()` (audio). Static functions on a global list, no object pointer needed; good for cutscenes and menus.
9. **Civilization money**: `game.civ.money`, `addMoney`, `spend` (civ). Two small exact functions; the base for economy and sandbox mods.
10. **Empire money in space**: `game.empire(id).money` (space). An int at empire +0xd0 with clamped add and set helpers (0 to 99,999,999).
11. **Ground and water queries**: `planet.heightAt(pos)`, `planet.waterDepth(pos)`, `planet.surfaceFromDirection(dir)` (planets). Verified and easy; the base for placing anything on a planet.
12. **Play creature animations**: `creature:playAnimation(id)`, `interruptAnimation`, `currentAnimation`, `isIdling` (animation). Checked against the source; drives a creature in the stage from one call.
13. **Move creatures**: `creature:moveTo(pos, speed, facing)` via `MoveToPointAtSpeed` (animation). One wrapper gives escorts, cutscenes and test tools.
14. **Mission events**: `missions.onStateChange`, `onAccept`, `onRemoved` (missions). `SetState` is small and exact and `RemoveMission` already posts message 0x038cf2ff.
15. **Day length**: `game.time.setDayLength(seconds)` (game-wide). One verified call with fixed day-phase fractions; players notice it at once.
16. **Game options**: `config.get/set(id)` (game-wide). One option table feeds the settings window: difficulty, tutorials, hints, photo and movie resolution.
17. **Physics impulse**: `object:applyImpulse(vec)` via `ApplyImpulse` (engine, animation). Verified knockback and launching, a natural follow-up to combat hit events.
18. **Editor validity rules**: `editor.onValidate(fn)` on `CalculateValidity` (editors). One function with 29 named reason bits decides whether a creation is allowed, so one hook relaxes or tightens every editor rule.
19. **Editor costs**: `editor.onCanAfford(fn)` on `CanAffordWithReason`, plus complexity limits from the editor config (editors). Free parts, custom "cannot afford" text, higher limits.
20. **Editor part events**: `editor.onPart(fn(kind))` for attached, detached, stacked, resized, rotated, moved (editors). Extends the existing editor events with what the player actually builds.
21. **Cell combat and food**: `cell.onDamage` on `sGetDamageAmount`, `cell.isFood` on `sCellIsFoodForPlayer` (cell). Small functions that rebalance the whole Cell stage.
22. **Species on existing planets**: `planet:addPlantSpecies(key)`, `planet:replaceAnimalSpecies(old, new)` (planets). Goes beyond `planets.populate`, which only affects planets set up later.
23. **Weather switch**: `planet.weather(on)` via `cWeatherManager::SetWeatherOn` (planets). One verified call.
24. **UFO and travel tuning**: `space.ufo.maxHealth`, `maxEnergy`, `travel.onCost` (space). One hook point each for durability, energy cap and travel reach and cost.
25. **Relationships**: `game.relationship(a, b)`, `game.empires.startPeace` (game-wide, ui-camera). Read and shift how empires feel; peace and alliance were read in code.
26. **Cameras**: `camera.use(name)` and terrain camera tuning (ui-camera). Switching among existing controllers is exact in both builds; the `camera` cheat already lists them.
27. **Lighting state by message**: `lighting.setState(key)` by posting message 0x00f62def (engine). Ribosome can already post messages, so this needs almost no native code.
28. **Installed packs**: `game.packs.installed()` (game-wide). Easy, read from code, lets a mod require or adapt to Galactic Adventures.

## Test in the game first

These findings depend on offsets, partial lifts or guessed meanings. Each should be tried in the running game before an API is built on it.

- **Cell health and the death veto** (cell): health as the int at cell +0x244 (0 to 6) is agreed by several functions, but the god-mode veto depends on gCellGame+0x5169 and modes 3 and 5, and most other cell offsets come from reading function bodies.
- **Cell interaction stream** (cell): `sDoEnd` delivers eat, damage, zap, grow, break and expel, but the chapter calls it fragile; the loot table entry layout in `sDropLoot` also needs a game check.
- **Combatant invulnerability byte and empire money** (creature, space): +0x80 and +0xd0 come from function bodies, not trusted headers; the money write path names (`DeltaEmpireMoney`, `SetEmpireMoney`) are inferred.
- **Editor part event ids** (editors): the meaning of each release event was checked only for stacking.
- **Marking species as scanned** (planets): the lifted `SetSpeciesAsScanned` only finds and returns the flag and does not visibly write it; adding species follows a checked path that stops at 9 species.
- **Starting a war** (game-wide): the cited `StartWar` address is an empty stub in the source, so only peace and alliance are confirmed.
- **Ray and sphere sweeps** (engine): `SweepSphereVsTerrain` is wanted by script authors, but its result structs are unverified.
- **Vehicle lifecycle and damage** (civ): `vehicle.created` and `vehicle.destroyed` are named by function name only, `DestroyVehicle` is an empty stub in the decomp, and the overlap of `vehicle.takeHit` with the existing combat hit events needs checking.
- **Tribe stage start and load hooks** (tribe): tribe mode init, load and registration were not checked in code; 65 of the 91 tribe findings were not checked beyond the first pass.
- **Mission and adventure fields** (missions): struct offsets drawn from headers are not reliable, and writes may not be re-read until a mission refreshes.
- **Engine object pointers** (engine): effect instances, the lighting world and the physics instance are verified functions with no known way to get the pointer; which mode `DisableCreatureCollisions` affects at runtime is unknown.
- **Animation events and play-mode buttons** (animation, creature): animation event id meanings are not decoded, and editor play-mode button and emotion ids are inferred from code shape only.
- **Audio callbacks** (audio): sound start hooks run on the audio thread, so any Luau callback must be queued across threads; this should be proven before offering a veto API.

## Surprises

- **A large cheat console ships in the game.** The cheat manager registers `help`, `history` and `clear`, an in-game debug console, and commands across every system: `prop` and `listProps` (read and set any app property), `option`, `mode` and `state` (switch app modes and states, with `-list`, `-next`, `-reload`), `camera`, `missionlog`, `highresTextureLevel`, `baker`, effects, renderer and GPU buffer dumps, and terrain debug draws (game-wide, ui-camera, engine, editors).
- **Space cheats.** The space game registers `space`, `badge`, `mission`, `forceplanet`, `ari`, `egs`, `commui` and a `raid` cheat. `space` takes flags such as `energy`, `money`, `addCargo`, `findAllRares`, `setRelationship`, `startEvent`, `lategame` and `testTravel`; `badge` grants any badge by name; `raid` starts or tests raids (space, missions).
- **Terraform debug command.** It fills the inventory with 50 of each plant and animal species (`abduct`), shows biome colours, sets atmosphere, temperature and water, floods or kills plants, and moves the UFO (space). A separate `weather` cheat exists (planets).
- **Level unlock switches.** A "Level Cheats" group has `-unlock` (all game levels) and `-unlockAdventures` (all Maxis adventures) (space).
- **Command-line switches.** Startup reads `dev`, `devDirs`, `safe`, `noPlugins`, `w`, `f`, `r WxH`, `mce` (a server cheat flag), `noMP`, `demo`, `jobThreads` and `dumptelemetry`, among others (space).
- **The game loads plugin DLLs.** Unless `-noPlugins` or `-safe` is given, Spore scans a plugins directory and loads every DLL in it, with no visible error reporting (space).
- **City-mode debug input.** Thirteen input commands set citizen motives, max out vehicles, show id colours and the path graph, plus cheats to show vehicle paths, swap vehicle weapons and make trade routes, and a debug vehicle tooltip ("Goal Blocked", "Waiting for Path") (civ). The tribe stage has a motive cheat and a debug tribe tooltip (tribe).
- **A live property editor.** A `PropertyEditor` window lists and edits every property of any property list, toggled by message 0x015bbbf3 (ui-camera).
- **Free camera.** A debug toggle prints "Free Camera ON" and "Free Camera OFF" (space).
- **Editor rules switched off in the shipped build.** Three validity tests (vehicle weight or stats, floating parts, intersecting end effectors) return true at once, with the original logic left as dead code (editors).
- **Developer tools without a shipped caller.** An `EditorTest` command, a creature animation viewer app mode with its own cheat, a species query cheat "used to test species queries to the OTDB", a mission debug overlay, a city music note editor with load and save dialogs, a telemetry system that can dump to `telemetry.dat`, and creation import from PNG with a folder scanner that is a skeleton in the decompile (editors, animation, creature, missions, audio, game-wide).
- **Unfinished behaviour.** Posse and avatar-party ticks are empty bodies, the civ culture-attack behaviour is a stub, relationship event decay is an empty stub, the superweapon cooldown arc is multiplied by 0.0 so it never shows, a badge requirement check is empty, and `SaveScenario` returns 0 as decompiled (creature, civ, game-wide, space, tribe, missions).
- **Bless-gated packages.** Some data packages load only when a `Bless` record matches a registry value `BlessID` (game-wide).
- **Hidden cinematic trigger.** The Cell stage end posts a `goldies_demise` trigger through the trigger manager (cell).

## Chapters

- [01-cell.md](01-cell.md): Cell stage deaths, damage, eating, loot, spawning, AI, species stats, HUD and the fluid world.
- [02-creature.md](02-creature.md): Creature stage health and damage, abilities, speed, scale, camera, drama manager and UFO, social and posse behaviours, editor play mode.
- [03-animation.md](03-animation.md): Playing and querying animations, movement commands, bones, gaits, animation events and animation tuning.
- [04-tribe.md](04-tribe.md): Tribe tuning, peons, huts and tools, tribe-wide stimuli, planner and NPC tribes, badges.
- [05-civ.md](05-civ.md): City game money, cities, buildings, diplomacy, vehicles and their orders, superweapons and city-mode cheats.
- [06-space.md](06-space.md): Empires and money, UFO flight and combat, travel, galaxy events, raids, embassies, inventory, terraforming, startup switches and space cheats.
- [07-missions.md](07-missions.md): Mission manager states, generation, rewards and durations, stage missions, adventure goals and results.
- [08-planets.md](08-planets.md): Terrain height and water queries, planet species, tech level, terraform tuning, weather and artifacts.
- [09-editors.md](09-editors.md): Editor launch and part events, validity and cost rules, palettes, creation files, baking, the asset database and Sporepedia online code.
- [10-ui-camera.md](10-ui-camera.md): Cameras, input, cursors, HUD, tooltips, dialogs, hints, property editor and the debug console.
- [11-engine.md](11-engine.md): Swarm effects, lighting and shadows, textures, renderer layers and Gonzago physics.
- [12-audio.md](12-audio.md): Sounds by name, volumes and mute, sound start hooks, listener, ambience, EAPD patch events and city music.
- [13-game-wide.md](13-game-wide.md): Pause and time, app modes, options and properties, saves and resources, console and cheats, localization, inventory and relationships.

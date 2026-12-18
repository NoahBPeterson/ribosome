## Missions and adventures

Spore keeps missions in a manager (`cSPMissionManager`) that creates mission objects from property-file definitions, tracks their state, pays rewards and shows them as cards, a tracker and star map markers. The creature and tribe stages have their own species, nest and tribe-to-tribe missions, and Galactic Adventures adds a scenario play mode with goals, win and lose states, results and a large attribute schema. A mod could react to missions starting, ending or changing state, gate or reshape them (cost, duration, rewards, raid sizes, targets, weights), force or create missions, and read adventure results and goals. Ribosome could offer most of this as events on a handful of small functions plus read calls over the manager's lookups.

Notes on reading this chapter: addresses are Spore (first) and Galactic Adventures (second). "Verified in code" means a reviewer read the function body; "name-only" means judged from names and signatures; "unchecked" means the first-pass text was kept without being opened. Struct offsets drawn from headers are not reliable and every field offset needs a check in the game. None of this was tried in the game.

### Best first

- **Mission state change event** (`SetState`, 0x00c47cc0): a small exact function that gives one event for every mission, and the state-3 message is already posted by the game.
- **Mission accepted** (`OnAccept`, 0x00c47a10): the review calls it the best hook for acceptance, and it is also where the on-accept cost and items are applied.
- **Mission removed** (`RemoveMission`, 0x00fedca0): sends message 0x038cf2ff, so an end-of-mission signal exists already.
- **Mission generation and weights** (`GenerateMission` 0x00feed30, `GetMissionWeightForColony` 0x00fed430): force the next mission or bias colony missions.
- **Mission duration** (`CalculateDuration`, 0x00c45a10): one hook rescales every mission timer.
- **Raid sizes** (0x00c5b510 and 0x00c5b530): two tiny functions that set how many pirates or bombers attack.
- **Creature mission completed** (0x00c2f690): the clean completion point for creature-stage missions, with relationship levels.
- **Scenario won or lost and results** (`SetState` 0x00f1aae0, `RecordResults` 0x00f16580): adventure end state and 21 stat counters in two verified functions.
- **Accept gate** (`Validate`, 0x00c484e0): lets a script refuse a mission under its own rules.
- **Mission lookups** (0x00fee480 and neighbours): read-only and easy, and they make every other mission feature usable from Luau.


### Mission lifecycle events

Hooks on the points where a mission changes state, is accepted, ends or is removed. These are small functions, most of them read to the body, and they give a script the same information the mission log has.

**Mission state changes**

- What the game does: `cSPMission::SetState` ignores a repeated state. On a change it clears two cached label strings, and when the new state is 3 it posts a `cMissionUpdateMessage` through the message server. `TriggerUIUpdate` posts the same message without a condition. The base `Update` is empty; subclasses (Biosphere, Eradicate, Explore) carry the per-tick logic.
- What a mod could do: React when any mission changes state, and refresh the mission UI afterwards.
- Luau API: `ribosome.on('mission.stateChanged', function(mission, state) end)`
- Value / difficulty: Value high, difficulty easy.
- Trust: Verified in code (bodies read). Only states 0, 1, 2, 3 and 5 appear in this code and none is named. The message id of `cMissionUpdateMessage` was not resolved. The war mission keeps a separate state at +0x1f0 (1 rewards, 2 city destroyed, 3 timer expired), so the state set by `SetState` (field +0x84) and that one are different fields. Struct offsets from headers are not reliable and need a check in the game. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMission::SetState` | 0x00c47cc0 | 0x00c47e20 | exact | `src/game/SPGonzago/SPMission.cpp:1373` |
| `SP::cSPMission::TriggerUIUpdate` | 0x00c47d80 | 0x00c47ee0 | exact | `src/game/SPGonzago/SPMission.cpp:1390` |
| `SP::cSPMission::Update` | 0x00c478b0 | 0x00c47a10 | equivalent | `src/game/SPGonzago/SPMission.cpp:1333` |

**Mission accepted**

- What the game does: `cSPMission::OnAccept` registers the mission with the mission manager, starts its timer, writes a 12-integer guild record (slot 5 of the space game) with the mission fields and the timer, gives the on-accept items, and sets the planet record flag when a planet is attached. When the mission has a count (field 184) it calls a player-manager method with the negative count, which looks like a charge against the player.
- What a mod could do: Track mission acceptances, change the on-accept cost, or grant items on accept. The review calls this the best hook for a mission-accepted event.
- Luau API: `ribosome.on('mission.accepted', fn)` and `ribosome.missions.setAcceptCost(id, n)`
- Value / difficulty: Value high, difficulty medium.
- Trust: Verified in code. That the negative count is a charge, and what resource it charges, is a guess from the sign and the manager name. The guild record field meanings are partly guessed. Calling `Accept` alone is not the same as the player accepting, because `OnAccept` does the manager registration. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMission::OnAccept` | 0x00c47a10 | 0x00c47b70 | exact | `src/game/SPGonzago/SPMission.cpp:1341` |
| `SP::cSPMission::GiveOnAcceptItems` | 0x00c46e20 | 0x00c46f80 | equivalent | `src/game/SPGonzago/SPMission.cpp:1028` |
| `SP::cSPMission::PickGiveOnAcceptItems` | 0x00c4a980 | 0x00c4aaf0 | complete-not-exact | `src/game/SPGonzago/SPMission.cpp:2561` |

**Mission removed or ended**

- What the game does: `cSPMissionManager::RemoveMission` adds the mission to the recent list when it has no parent, calls the internal removal, then sends message 0x038cf2ff with the mission, which is a usable removal signal. `AddToRecentMissionsList`, `UpdateRecentMissionsList`, `InitForGame` and `PostLoad` manage the recent list and manager setup. `SweepDeadMissions` (creature stage manager) walks every mission noun and drops those whose check function returns zero, erasing them from both hash maps.
- What a mod could do: Get a notice when a mission ends and leaves the list, read the recent-missions list for a recently offered view, or veto a removal.
- Luau API: `ribosome.on('mission.removed', fn(mission))`, `ribosome.on('mission.added', fn)`
- Value / difficulty: Value medium, difficulty medium (low for the sweep, which is internal cleanup).
- Trust: `RemoveMission` and `SweepDeadMissions` read in code. The other manager functions were not read. Hooks on the manager run inside save and load paths too and need care. The sweep check `FUN_00c2e780` is unnamed, so what counts as dead is a guess. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionManager::RemoveMission` | 0x00fedca0 | 0x00fedb30 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2462` |
| `SP::cSPMissionManager::AddToRecentMissionsList` | 0x00fed890 | 0x00fed720 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2297` |
| `SP::cSPMissionManager::UpdateRecentMissionsList` | 0x00fec4e0 | 0x00fec370 | exact | `src/game/SPGonzago/SPMissionManager.cpp:1594` |
| `SP::cSPMissionManager::InitForGame` | 0x00fedb50 | 0x00fed9e0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2396` |
| `SP::cSPMissionManager::PostLoad` | 0x00fee310 | 0x00fee1a0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2732` |
| `(unnamed)` | 0x00feda00 | 0x00fed890 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2359` |
| `(unnamed)` | 0x00d38530 | 0x00d38530 | complete-not-exact | `src/game/SPGonzago/_at_00d30000.cpp:316` |

**Creature-stage mission completed**

- What the game does: The creature mission `Update` (0x00c2e520) only checks a 3000 ms timer and, when state is 5, calls the listener and notifies. The completion logic is in `FUN_00c2ed20`: a social goal fires when counter +0x8c reaches +0xbc and the goal resolve at +0xa0 is 6, a combat goal when +0x90 reaches +0xb0 and the resolve is 5. It sets the reward at +0x9c, adds trait progress to the player (`AddTraitProgress`) and sends a telemetry property update. The function at 0x00c2f690 sets state (+0x7c) to 5 and classifies the relationship; it returns 0 when the state is already 5.
- What a mod could do: React to a creature mission finishing, or grant extra trait progress. Hooking 0x00c2f690 is the cleanest completion event.
- Luau API: `ribosome.on('mission.completed', function(mission) end)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Verified in code; the review corrected the first description, which attached the goal logic to `Update`. Recorder event 0x0c871d6e may be a game message and not a function call, so mapping it to a Ribosome event needs a check. Offsets are consistent between bodies but unconfirmed in the game. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPCreatureMission::Update` | 0x00c2e520 | 0x00c2e680 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:475` |
| `SP::cSPCreatureMission::StartCompletedFeedbackTimer` | 0x00c2e5a0 | 0x00c2e700 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:502` |
| `(unnamed)` | 0x00c2f690 | 0x00c2f7f0 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1082` |

**Reject and fail**

- What the game does: `cSPMission::OnReject` records a relationship event (0x0526e51d) for another empire's mission, using the absolute value of a punishment relation, then recalculates the relation and adds the reward tools from property 0x1625a62e to the player inventory. `OnFail` records a different event, 0x0526e51c, and also calls `UpdateHints`. `GetPunishmentRelation` supplies the value.
- What a mod could do: Change what rejecting or failing a mission costs in relations, or add a reward on rejection.
- Luau API: `ribosome.relations.recordEvent(empireA, empireB, eventId, amount)`, `ribosome.on('mission.rejected', fn)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Verified in code. The tool-granting block sits inside `OnReject` outside the owner-empire branch, which may be a decompile misplacement. The event ids are unnamed hashes. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMission::OnReject` | 0x00c468b0 | 0x00c46a10 | equivalent | `src/game/SPGonzago/SPMission.cpp:909` |
| `SP::cSPMission::OnFail` | 0x00c469f0 | 0x00c46b50 | exact | `src/game/SPGonzago/SPMission.cpp:963` |
| `SP::cSPMission::GetPunishmentRelation` | 0x00c45920 | 0x00c45a80 | exact | `match/synth/vcall_float_record_type13.cpp` |

**Accept gating (Validate and CanAccept)**

- What the game does: `cSPMission::Validate` checks the mission data. It sets state 1 and returns false when the owner or target empire is missing, when planet records fail a check, or when a virtual check fails, and posts feedback event 0x7bac9736 in one branch. An unnamed function at 0x00c46840 is listed with it as the `CanAccept` check.
- What a mod could do: Block a mission from being accepted under custom conditions.
- Luau API: `ribosome.on('mission.canAccept', function(mission) return true end)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: `Validate` read in code; `CanAccept` was not read. Validation rules are not fully traced. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMission::Validate` | 0x00c484e0 | 0x00c48640 | exact | `src/game/SPGonzago/SPMission.cpp:1430` |
| `(unnamed)` | 0x00c46840 | 0x00c469a0 | exact | `src/game/SPGonzago/SPMission.cpp:890` |

**Mission message handling**

- What the game does: `cSPMission::HandleMessage` reacts to four message ids: 0x035ec3de (for an active mission, checks a creature component and a property key, then looks up a target and applies it to the creature data), 0x0248975f (when the mission belongs to the current planet, marks it with flag 0x40 and calls the manager), 0x02489760 (clears the manager's current mission if it is this one) and 0x04249453 (forwards to a virtual method). The mission framework also registers and unregisters message handlers when an event changes, validates progress events (`ValidateProgressEvent`) and posts feedback to the event log with ids 0xcc0a183b and 0x131a9f54.
- What a mod could do: Listen for the same messages the missions use, post feedback lines to the event log, or redirect a mission to a new target planet.
- Luau API: `ribosome.on('message:0x248975f', fn)`, `ribosome.on('mission.complete', fn(mission))`, `game.missions.postFeedback(text)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: The message handler is unchecked and the framework finding is name-only. What each message means in game terms is inferred. The message ids are hashes without names. Review level of the source findings: name-only, unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMission::HandleMessage` | 0x00c4a6b0 | 0x00c4a820 | equivalent | `src/game/SPGonzago/SPMission.cpp:2487` |
| `SP::cSPMission::ValidateProgressEvent` | 0x00c44f20 | 0x00c45080 | exact | `src/game/SPGonzago/_at_00c44f20.cpp:23` |
| `(unnamed)` | 0x00c5b130 | 0x00c5b2d0 | exact | `src/game/SPGonzago/_at_00c50000.cpp:993` |
| `(unnamed)` | 0x00c5b150 | 0x00c5b2f0 | exact | `src/game/SPGonzago/_at_00c50000.cpp:1006` |
| `(unnamed)` | 0x00c5b020 | 0x00c5b1c0 | exact | `src/game/SPGonzago/_at_00c50000.cpp:956` |
| `(unnamed)` | 0x00c5b0b0 | 0x00c5b250 | exact | `src/game/SPGonzago/_at_00c50000.cpp:972` |
| `(unnamed)` | 0x00c568d0 | 0x00c56a20 | exact | `src/game/SPGonzago/_at_00c50000.cpp:783` |

**Mission ticker, timers and strategy cleanup**

- What the game does: `cTimerList` holds timed events for missions. The manager's `OnTick` and `CleanupArchive` run per tick and for archive cleanup. The base manager's `Shutdown` and destructor clean the registry, `OnStrategyGone` runs when a strategy goes away, `AddTutorialMission` adds a tutorial entry, `InitMissionAttributes` builds the attribute table and the ticker notifies listeners each step.
- What a mod could do: Schedule a mission event after a delay, hook the ticker, or clean up mod state when a strategy or empire goes away.
- Luau API: `game.missions.after(ms, fn)`, `ribosome.on('strategy.gone', fn)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Unchecked. `OnTick` and `FUN_00fec430` were not traced in full, so their roles are inferred from names and the delta argument. `OnStrategyGone`'s body was not traced. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00fecb20 | 0x00fec9b0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:1800` |
| `(unnamed)` | 0x00fecfc0 | 0x00fece50 | exact | `src/game/SPGonzago/SPMissionManager.cpp:1984` |
| `SP::cSPMissionManager::OnTick` | 0x00fef3b0 | 0x00fef240 | exact | `src/game/SPGonzago/SPMissionManager.cpp:3346` |
| `SP::cSPMissionManager::CleanupArchive` | 0x00fef140 | 0x00feefd0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:3251` |
| `(unnamed)` | 0x00fec430 | 0x00fec2c0 | equivalent | `src/game/SPGonzago/SPMissionManager.cpp:1555` |
| `(unnamed)` | 0x00b70070 | 0x00b70170 | exact | `src/game/SPGonzago/SPMissionManagerBase.cpp:825` |
| `(unnamed)` | 0x00b700f0 | 0x00b701f0 | equivalent | `src/game/SPGonzago/SPMissionManagerBase.cpp:845` |
| `(unnamed)` | 0x00b705a0 | 0x00b706a0 | exact | `src/game/SPGonzago/SPMissionManagerBase.cpp:905` |
| `$E209` | 0x01321080 | 0x01321080 | exact | `src/game/SPGonzago/SPMissionManagerBase.cpp:971` |
| `SP::cSPMissionManagerBase::GetMissionByID` | 0x00b6fa60 | 0x00b6fb60 | exact | `src/game/SPGonzago/SPMissionManagerBase.cpp:610` |


### Finding and reading missions

Lookups and field reads that let a script ask what the mission system currently holds.

**Mission lookups by planet, empire, id or target**

- What the game does: The manager has lookups: `GetMissionByID` (scans the game-data vector 0x02aa5ada comparing the mission id), `GetActiveMissionForEmpireAndPlanet` (owner match, optional planet, accepts states 3 or 5), `FindMissionByTargetPlanet`, `IsPlanetARaidTarget`, `HasMissionConversationWithEmpireAndPlanet`, `IsMissionTracked`, `IsNPCMissionAvailable`, `GetMissionList` and the counts `GetNumNonEventMissions` and `GetNumEventMissions`. The scan helpers `ForEachActiveSetTargetPlanet`, `AnyActiveMatchA` and `AnyActiveMatchB` search the active missions.
- What a mod could do: Ask whether a planet is already under a mission, whether a raid targets a planet, how many event missions run, and whether an NPC has a mission available.
- Luau API: `game.missions.getActive(planet)`, `game.missions.isRaidTarget(planet)`, `game.missions.count('event')`
- Value / difficulty: Value medium, difficulty easy.
- Trust: Verified in code for `GetMissionByID` and `GetActiveMissionForEmpireAndPlanet`; the rest follow the same pattern. Several lookups take raw planet and empire pointers and need wrapping to Ribosome handles. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionManager::GetMissionByID` | 0x00fee480 | 0x00fee310 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2785` |
| `SP::cSPMissionManager::GetActiveMissionForEmpireAndPlanet` | 0x00fee4f0 | 0x00fee380 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2803` |
| `SP::cSPMissionManager::IsPlanetARaidTarget` | 0x00fee590 | 0x00fee420 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2826` |
| `SP::cSPMissionManager::HasMissionConversationWithEmpireAndPlanet` | 0x00fee6b0 | 0x00fee540 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2858` |
| `SP::cSPMissionManager::GetNumNonEventMissions` | 0x00fedd80 | 0x00fedc10 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2502` |
| `SP::cSPMissionManager::GetNumEventMissions` | 0x00feddf0 | 0x00fedc80 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2526` |
| `SP::cSPMissionManager::GetMissionList` | 0x00fedd50 | 0x00fedbe0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2493` |
| `SP::cSPMissionManager::IsMissionTracked` | 0x00febe50 | 0x00febce0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:1409` |
| `(unnamed)` | 0x00fee220 | 0x00fee0b0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2689` |
| `(unnamed)` | 0x00fee0a0 | 0x00fedf30 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2642` |
| `(unnamed)` | 0x00fee820 | 0x00fee6b0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2919` |
| `(unnamed)` | 0x00fee110 | 0x00fedfa0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2657` |
| `(unnamed)` | 0x00fee190 | 0x00fee020 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2673` |
| `(unnamed)` | 0x00fedf20 | 0x00feddb0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2586` |

**Mission state and owner**

- What the game does: `cSPMission::IsActive` tests state == `kMissionInProgress`, `Accept` calls `SetState(kMissionAccepted)`, and `GetOwnerEmpire` looks the owner up by id from the star manager and caches it (0xffffffff means none). The mission also returns its target and source planets and its id.
- What a mod could do: Check whether a mission is active and read which empire owns it.
- Luau API: `game.mission.isActive(missionId)`, `game.mission.ownerEmpire(missionId)`, `game.mission.accept(missionId)`
- Value / difficulty: Value medium, difficulty easy.
- Trust: Verified in code. `Accept` sets only the state; manager registration happens in `OnAccept`, so calling `Accept` alone is not the same as the player accepting. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMission::IsActive` | 0x00c44c80 | 0x00c44de0 | exact | `src/game/SPGonzago/SPClassGetters.cpp:355` |
| `SP::cSPMission::Accept` | 0x00c485b0 | 0x00c48710 | exact | `src/game/SPGonzago/SPClassGetters.cpp:361` |
| `SP::cSPMission::GetOwnerEmpire` | 0x00c451e0 | 0x00c45340 | exact | `src/game/SPGonzago/SPClassGetters.cpp:446` |

**Mission data export (target planet and species)**

- What the game does: `DataExportOnInit`, `ExportPlanet` and `ExportSpecies` write the mission planet and species into the mission property list when it starts, so other game code can read them.
- What a mod could do: Read which planet and species a mission is about, or write one into a custom mission.
- Luau API: `game.missions.get(id).targetPlanet`
- Value / difficulty: Value medium, difficulty easy.
- Trust: Unchecked; the finding was not opened by the reviewer. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMission::DataExportOnInit` | 0x00c483d0 | 0x00c48530 | exact | `src/game/SPGonzago/SPMission.cpp:1401` |
| `SP::cSPMission::ExportPlanet` | 0x00c47350 | 0x00c474b0 | exact | `src/game/SPGonzago/SPMission.cpp:1173` |
| `SP::cSPMission::ExportSpecies` | 0x00c473f0 | 0x00c47550 | exact | `src/game/SPGonzago/SPMission.cpp:1199` |

**Target selection properties and range readers**

- What the game does: Target planet type comes from property 0x1f7aaaaa, target animal species from 0x1f7aaaab and a closest-star flag from 0x1f707857. `GetPlanetRecordFromTargetType` and `GetAnimalSpeciesFromType` resolve them, and `PickPlanet` finds a planet by search kind. `ReadMinRange` (0x17706bf8, float), `ReadMaxRange` (0x1f707856, float) and `ReadNumJumps` (0x1f707858, int) give the reach of a mission. `SetTargetPlanet` writes the target planet reference at +0x1e8. `Complete` and `RemoveEventLogOnCompletion` are small completion helpers.
- What a mod could do: Point an existing mission at a different planet type or species, force the nearest star, read how far a mission reaches, or set a mission's target planet.
- Luau API: `ribosome.missions.setTarget(id, {planetType=..., species=...})`, `mission.maxRange()`, `mission.setTarget(planet)`
- Value / difficulty: Value medium for target selection, low for the range readers; difficulty medium.
- Trust: The three target property readers and the range readers were read in code. `PickPlanet` has no source line. The claim that `Complete` calls a routine with code 5 is not confirmed; the neighbouring function at 0x00c485d0 calls `SetState(7)`. The range getters sit in the multi-delivery struct. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMission::ReadTargetPlanetType` | 0x00c45b40 | 0x00c45ca0 | exact | `src/game/SPGonzago/SPMission.cpp:432` |
| `SP::cSPMission::ReadTargetAnimalSpeciesType` | 0x00c45b60 | 0x00c45cc0 | exact | `src/game/SPGonzago/SPMission.cpp:440` |
| `SP::cSPMission::ReadPickClosestStar` | 0x00c45c60 | 0x00c45dc0 | exact | `src/game/SPGonzago/SPMission.cpp:448` |
| `SP::cSPMission::PickPlanet` | 0x00c47e20 | 0x00c47f80 | complete-not-exact | - |
| `SP::cSPMission::GetPlanetRecordFromTargetType` | 0x00c474b0 | 0x00c47610 | exact | `src/game/SPGonzago/SPMission.cpp:1237` |
| `SP::cSPMission::GetAnimalSpeciesFromType` | 0x00c47610 | 0x00c47770 | exact | `src/game/SPGonzago/SPMission.cpp:1317` |
| `SP::cSPMission::ReadMinRange` | 0x00c45b80 | 0x00c45ce0 | exact | `src/game/SPGonzago/SmallFunctions.cpp:3054` |
| `SP::cSPMission::ReadMaxRange` | 0x00c45bd0 | 0x00c45d30 | exact | `src/game/SPGonzago/SmallFunctions.cpp:3059` |
| `SP::cSPMission::ReadNumJumps` | 0x00c45c20 | 0x00c45d80 | exact | `src/game/SPGonzago/SmallFunctions.cpp:3064` |
| `SP::cSPMission::SetTargetPlanet` | 0x00c45cf0 | 0x00c45e50 | exact | `src/game/SPGonzago/SmallFunctions.cpp:3074` |
| `SP::cSPMission::Complete` | 0x00c485e0 | 0x00c48740 | exact | `src/game/SPGonzago/SmallFunctions.cpp:3087` |
| `SP::cSPMission::RemoveEventLogOnCompletion` | 0x00c48e50 | 0x00c48fb0 | exact | `src/game/SPGonzago/SmallFunctions.cpp:3091` |

**Travel cost and distance**

- What the game does: `cSPMission::GetTotalTravelCost` returns twice the UFO simulator's travel cost between the origin star and the target star (float and integer variants) and 0 when either planet is missing. The delivery mission versions (`GetTotalTravelCost`, `GetTotalTravelDistance`) sum twice the simulator value from the active planet's star to every item planet (12-byte records) and every buyer planet (20-byte records).
- What a mod could do: Show or change the price of a trip, or compute a reward from distance.
- Luau API: `game.missions.travelCost(missionId) -> number`, `game.missions.delivery(id).travelCost()`
- Value / difficulty: Value medium, difficulty easy.
- Trust: The delivery versions were read in code (the 12 and 20 byte sizes come from the division in the body). The base-mission version is unchecked. The unit of the value and the simulator's cost formula are not named. Review level of the source findings: code, unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionMultiDelivery::GetTotalTravelCost` | 0x00c57320 | 0x00c574b0 | exact | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:1461` |
| `SP::cSPMissionMultiDelivery::GetTotalTravelDistance` | 0x00c57420 | 0x00c575b0 | exact | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:1492` |
| `SP::cSPMission::GetTotalTravelCost` | 0x00c45510 | 0x00c45670 | exact | `src/game/SPGonzago/SPMission.cpp:318` |
| `(unnamed)` | 0x00c45560 | 0x00c456c0 | exact | `src/game/SPGonzago/SPMission.cpp:333` |

**Active-mission glow and diseased-creature lookup**

- What the game does: `cSPUISpace::UpdateMissionRollover` walks the mission list and, for each active mission whose flag at +0x17c is zero, drives a glow effect (up to 3 glows, glow window key 0x01c22446). `sGetClosestDiseasedCreature` walks the active missions for an Eradicate mission (class 0x02f9998c) and a Biosphere mission (class 0x0437443d) whose target planet is the active planet.
- What a mod could do: List the active missions, or add a mission type to the diseased-creature lookup.
- Luau API: `game.missions.active()`, `game.missions.activeOfKind('eradicate')`
- Value / difficulty: Value low, difficulty medium.
- Trust: Both read in code. The meaning of flag +0x17c is unknown. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPUISpace::UpdateMissionRollover` | 0x0106a0a0 | 0x0106a0c0 | equivalent | `src/game/SPGonzago/SPUISpace.cpp:8541` |
| SP::`anonymous namespace'::sGetClosestDiseasedCreature | 0x00e98ae0 | 0x00e98ac0 | exact | `src/game/SPGonzago/SPViewObjectUFO.cpp:2223` |


### Creating, forcing and weighting missions

How the game decides which mission a planet gets and how a mission object is built from an id.

**Mission generation, forced mission and colony weights**

- What the game does: `GenerateMission` (0x00feed30) first checks the planet is valid for the empire. On the player's home planet it uses `GetNextAvailableTutorialMission` or `mForcedMission` (then clears it). For a colony the weight is the availability flag (`FUN_00febd30`) times the list weight (`FUN_00fedfe0`) times `GetMissionWeightForColony`, and `FUN_00fec010` picks by weight; a failed creation zeroes that id and retries. `GetMissionWeightForColony` and `GetMissionWeightForEmpire` read a property list (0x1254b050, instance 0x02ae1a8e) and a key array (property 0x03f3fa37).
- What a mod could do: Force a specific mission on the next planet, bias which missions appear on colonies, or skip generation on a planet. The weights live in a property file, so a mod could also change them through data; a hook gives scripts dynamic control.
- Luau API: `game.missions.forceNext(missionId)`, `game.missions.setWeight(missionId, w)`, `game.missions.weights()`
- Value / difficulty: Value medium, difficulty medium for forcing, easy for weights.
- Trust: Verified in code (the review corrected the helper name to `FUN_00fedfe0`). The final random pick was not fully traced. `mForcedMission` is set elsewhere (cheat or tutorial). Property semantics are inferred from the code shape, not from the data files. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionManager::GenerateMission` | 0x00feed30 | 0x00feebc0 | equivalent | `src/game/SPGonzago/SPMissionManager.cpp:3114` |
| `(unnamed)` | 0x00fee3d0 | 0x00fee260 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2758` |
| `(unnamed)` | 0x00fedfe0 | 0x00fede70 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2614` |
| `(unnamed)` | 0x00fedf20 | 0x00feddb0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2586` |
| `SP::cSPMissionManager::GetMissionWeightForColony` | 0x00fed430 | 0x00fed2c0 | equivalent | `src/game/SPGonzago/SPMissionManager.cpp:2077` |
| `SP::cSPMissionManager::GetMissionWeightForEmpire` | 0x00fed640 | 0x00fed4d0 | equivalent | `src/game/SPGonzago/SPMissionManager.cpp:2180` |
| `SP::cSPMissionManager::CacheProperties` | 0x00fed0b0 | 0x00fecf40 | equivalent | `src/game/SPGonzago/SPMissionManager.cpp:1999` |

**Mission type dispatch and class registry**

- What the game does: `CreateMissionFromID` reads a mission definition from property list instance 0x02ae1a8e, takes its type key (property 0x874b25b6) and switches over about 25 type keys to a `Create*` factory (find aliens 0x9bdd8110, raid 0xa4b0a2df, multi-delivery 0xa6b569f0, generic pressure 0xa7c92499, story 201 0xb05a389f, multi-step 0xf8d26ebe, fetch, war, terraform, flight 101 and others). It sets the mission id and three argument fields and removes the noun if the validity check fails. Separately, each mission class has a `CreateNoun<T>` factory that looks up a 32-bit class id (for example Biosphere 0x0437444b, Fetch 0x02afd284, Explore 0x032a12f1, Colonize 0x02ba2a0e, MultiDelivery 0x035ed8f6) and returns an allocator slot.
- What a mod could do: Know which class a mission id produces, create a mission by id from a script, or swap or add mission classes by hooking `CreateMissionFromID`.
- Luau API: `game.missions.create(missionId, args)`, `game.missions.typeOf(missionId)`, `game.missions.create('Explore')`
- Value / difficulty: Value medium; difficulty medium for create by id, hard for create by class hash.
- Trust: Dispatch verified in code; the factories were read and are a useful list of class ids but need the mission manager to produce a working mission. Several cases call unnamed helpers, so the whole table is not verified. Creating a mission outside the generator may skip state the generator sets. Whether each hash resolves to a registered class at runtime is not tested. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionManager::CreateMissionFromID` | 0x00fec590 | 0x00fec420 | equivalent | `src/game/SPGonzago/SPMissionManager.cpp:1627` |
| `SP::cGameNounManager::CreateNoun<SP::cSPMissionBiosphere>` | 0x00fec0a0 | 0x00febf30 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:2377` |
| `SP::cGameNounManager::CreateNoun<SP::cSPMissionFetch>` | 0x00fec0c0 | 0x00febf50 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:2384` |
| `SP::cGameNounManager::CreateNoun<SP::cSPMissionExplore>` | 0x00fec120 | 0x00febfb0 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:2405` |
| `SP::cGameNounManager::CreateNoun<SP::cSPMissionColonize>` | 0x00fec140 | 0x00febfd0 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:2412` |
| `SP::cGameNounManager::CreateNoun<SP::cSPMissionMultiDelivery>` | 0x00fec200 | 0x00fec090 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:2454` |
| `SP::cGameNounManager::CreateNoun<SP::cSPMissionFlight101>` | 0x00fec2c0 | 0x00fec150 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:2496` |
| `SP::cGameNounManager::CreateNoun<SP::cSPMissionTrade>` | 0x00fec320 | 0x00fec1b0 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:2517` |
| `SP::cGameNounManager::CreateNoun<SP::cSPMissionTradeRoute>` | 0x00fec340 | 0x00fec1d0 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:2524` |
| `(unnamed)` | 0x00fec360 | 0x00fec1f0 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:2531` |
| `SP::cGameNounManager::CreateNoun<SP::cCulturalProjectile>` | 0x00cb6ea0 | 0x00cb7030 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:2066` |
| `SP::cGameNounManager::CreateNoun<SP::cRotationRing>` | 0x00d0a610 | 0x00d0a650 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:2152` |

**Tutorial mission chain**

- What the game does: `AddTutorialMission` adds an entry, `GetNextAvailableTutorialMission` returns the next whose state allows it, and three setters move a tutorial mission between accepted, not-available and a third state (not named in the source). The creature tutorial returns the next mission from property 0x1d99aa90, so its chain is data driven. `HintClear` looks up a strategy by id, steps it, and when the result is a tutorial mission (type check 0xd4066db3) queues the next one. The creature tutorial mission loads property 0x5267de50 in `Init`; `TRG_TotemPole_Conquer` is a trigger string in that file. Flight 101 creates herds for its eradicate and herd sub-missions (`CreateHerds`, `ValidateHerds`) and runs accept, reject and complete flows with `OnSubMissionComplete`.
- What a mod could do: Change tutorial order, skip or unlock a step, add a tutorial id, change the first tutorial's herds, or react when Flight 101 completes or is rejected.
- Luau API: `game.missions.tutorial.next()`, `game.missions.tutorial.setAccepted(id)`, `ribosome.missions.clearHint(id)`, `ribosome.on('tutorial.flight101.complete', fn)`
- Value / difficulty: Value low to medium, difficulty easy to medium.
- Trust: `HintClear` was read in code; the other tutorial findings are unchecked. Which hint ids exist is not listed. Whether `TRG_TotemPole_Conquer` is fired from this file is not confirmed. Review level of the source findings: code, unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionManager::GetNextAvailableTutorialMission` | 0x00feea60 | 0x00fee8f0 | equivalent | `src/game/SPGonzago/SPMissionManager.cpp:3021` |
| `SP::cSPMissionManager::SetTutorialMissionAsAccepted` | 0x00fede40 | 0x00fedcd0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2545` |
| `SP::cSPMissionManager::SetTutorialMissionAsNotAvailable` | 0x00fede60 | 0x00fedcf0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2553` |
| `(unnamed)` | 0x00fede80 | 0x00fedd10 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2561` |
| `SP::cSPMissionManagerBase::AddTutorialMission` | 0x00b706a0 | 0x00b707a0 | equivalent | `src/game/SPGonzago/SPMissionManagerBase.cpp:933` |
| `(unnamed)` | 0x00feebb0 | 0x00feea40 | exact | `src/game/SPGonzago/SPMissionManager.cpp:3063` |
| `SP::cSPMissionMultiDelivery::GetMinNumItems` | 0x00c57ff0 | 0x00c58180 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:1874` |
| `SP::cSPMissionMultiDelivery::GetMaxNumItems` | 0x00c58030 | 0x00c581c0 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:1884` |
| `SP::cSPCreatureTutorialMission::GetNextMission` | 0x00c2f430 | 0x00c2f590 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:1703` |
| `(unnamed)` | 0x00b707a0 | 0x00b708a0 | exact | `src/game/SPGonzago/_at_00b70000.cpp:2526` |
| `SP::cSPCreatureTutorialMission::Init` | 0x00c2fd20 | 0x00c2fe80 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1353` |
| `SP::cSPCreatureTutorialMission::PostDataLoad` | 0x00c2fdd0 | 0x00c2ff30 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1386` |
| `SP::cSPCreatureTutorialMission::FillInTokens` | 0x00c2fde0 | 0x00c2ff40 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1395` |
| `SP::cSPMissionFlight101::CreateHerds` | 0x00c55810 | 0x00c55960 | exact | `src/game/SPGonzago/SPMissionFlight101.cpp:382` |
| `SP::cSPMissionFlight101::ValidateHerds` | 0x00c55ca0 | 0x00c55df0 | exact | `src/game/SPGonzago/SPMissionFlight101.cpp:534` |
| `SP::cSPMissionFlight101::OnComplete` | 0x00c558f0 | 0x00c55a40 | exact | `src/game/SPGonzago/SPMissionFlight101.cpp:400` |
| `SP::cSPMissionFlight101::OnReject` | 0x00c55970 | 0x00c55ac0 | exact | `src/game/SPGonzago/SPMissionFlight101.cpp:423` |
| `SP::cSPMissionFlight101::OnSubMissionComplete` | 0x00c56170 | 0x00c562c0 | exact | `src/game/SPGonzago/SPMissionFlight101.cpp:704` |
| `SP::cSPMissionFlight101::HandleMessage` | 0x00c560c0 | 0x00c56210 | equivalent | `src/game/SPGonzago/SPMissionFlight101.cpp:683` |
| `SP::cSPMissionFlight101::Update` | 0x00c55d90 | 0x00c55ee0 | exact | `src/game/SPGonzago/SPMissionFlight101.cpp:576` |

**Adding a mission record to the galaxy**

- What the game does: `CSporeSim::AddMission` (0x0100a7c0) appends a small record (name string, id, flag, value) to a vector at this+0xc8. It refuses when the trigger manager state is 1 or 2 and the flag is 0, or when the star id is already in the terrain sphere's hash table. The review corrected the first reading: it does not create a `cSPMission` through the mission manager. `UpdateMissions`, `SyncEmbassy` and `LoadEmbassyList` were not read.
- What a mod could do: Add a record to the simulator's mission list at a chosen star; sync a custom embassy.
- Luau API: `game.missions.add(name, starId, value)`, `ribosome.on('mission.start', fn)`
- Value / difficulty: Value low, difficulty medium.
- Trust: `AddMission` verified in code; the rest not. The type table and flag meanings were not traced. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x0100a7c0 | 0x0100a660 | equivalent | `src/game/SPGonzago/SPSimulatorSpaceGame.cpp:4661` |
| `(unnamed)` | 0x0100b0a0 | 0x0100af40 | equivalent | `src/game/SPGonzago/SPSimulatorSpaceGame.cpp:5002` |
| `(unnamed)` | 0x0100aec0 | 0x0100ad60 | equivalent | `src/game/SPGonzago/SPSimulatorSpaceGame.cpp:4920` |
| `(unnamed)` | 0x0100a640 | 0x0100a4e0 | exact | `src/game/SPGonzago/SPSimulatorSpaceGame.cpp:4611` |

**Starting a mission from a planet, spice and trade routes**

- What the game does: `SP::TryMission` (the review notes the body is named `StartMission`) resolves the planet part, creates a mission with `CreateMissionFromID` or finds an existing one, and posts a comm event whose key depends on whether a mission exists (mission key 0xbbae6b99, comm keys 0xc8fbf7d7, 0x8b756f4b, 0x303878af, 0x8053662e). `TryCollectSpice` adds spice to cargo and posts a comm event. `ClearTradeRoute` grants reward 0x19 equal to the negated route delta, only when the delta is above 0.
- What a mod could do: Start missions from a planet, react to a mission starting, add a custom spice source, or change route rewards.
- Luau API: `ribosome.space.startMission(planet, id)`, `ribosome.on('space.missionStarted', fn(planet, missionId))`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Verified in code. `TryMission` is equivalent, not exact. Function names in the finding differ from the code. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::TryMission` | 0x0102c9e0 | 0x0102c9f0 | equivalent | `src/game/SPGonzago/SPSpaceCommActions.cpp:696` |
| `SP::TryCollectSpice` | 0x0102caa0 | 0x0102cab0 | exact | `src/game/SPGonzago/SPSpaceCommActions.cpp:725` |
| `(unnamed)` | 0x0102c980 | 0x0102c990 | exact | `src/game/SPGonzago/SPSpaceCommActions.cpp:687` |

**Galactic Adventures asset pick and reroll**

- What the game does: `PickAdventureAsset` and `RerollAdventureAsset` on the adventure mission base call `PickRandomAsset` on the star manager; reroll updates planet data. `InitAdventure` initializes the adventure.
- What a mod could do: Choose or reroll the asset for a scripted adventure.
- Luau API: `game.adventure.pickAsset()`, `game.adventure.reroll()`
- Value / difficulty: Value low, difficulty medium.
- Trust: Verified in code for pick and reroll. Whether Galactic Adventures uses the same path is not checked; run both games before relying on it. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00c4b220 | 0x00c4b390 | exact | `src/game/SPGonzago/_at_00c40000.cpp:636` |
| `(unnamed)` | 0x00c4b250 | 0x00c4b3c0 | exact | `src/game/SPGonzago/_at_00c40000.cpp:643` |

**Mission requisites**

- What the game does: A requisite list is a vector of `cReqElem` records of 0x38 bytes with insert and copy helpers. The dev name `FillList` is on 0x00fef9f0 but the visible body is a free vector helper, so the parse logic was not confirmed.
- What a mod could do: Read a mission's prerequisites or add one to a custom mission.
- Luau API: `game.missions.requisites(missionId)`
- Value / difficulty: Value low, difficulty hard.
- Trust: Unchecked. The meaning of each requisite record is not named. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cMissionRequisitesParser::FillList` | 0x00fef9f0 | 0x00fef8a0 | complete-not-exact | `src/game/SPGonzago/SPMissionRequisiteParser.cpp:174` |
| `(unnamed)` | 0x00fef870 | 0x00fef720 | exact | `src/game/SPGonzago/SPMissionRequisiteParser.cpp:133` |


### Rewards, duration and raid sizes

Numbers that most affect how a mission plays and pays, reachable as properties or through small functions.

**Mission duration and reward relation**

- What the game does: `CalculateDuration` takes a float from property 0xd71a8119, multiplies it by a terrain-sphere value (key 0x77174715) and the global `g_missionTimeScale`, and stores it as the mission timer. A carry flag (0xd71a811a) sets bit 0x20 in `mFlags130`. `GetRewardRelation` reads a reward-relation float, using a per-tier key (0x5cf5e5e0, 0xaef74c9a, 0xe3833365) when the owner empire's relation is 1 to 3 and the default 0x6fa6f0f4 otherwise (also when the alternate key is absent).
- What a mod could do: Make missions last longer or shorter, or change what a relationship with a giving empire is worth. Hooking `CalculateDuration` rescales mission time.
- Luau API: `ribosome.missions.setDurationScale(id, factor)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Verified in code. Property keys are hashes without names. Mission property lists are data files, so the tuning may already be reachable as data. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMission::CalculateDuration` | 0x00c45a10 | 0x00c45b70 | equivalent | `src/game/SPGonzago/SPMission.cpp:393` |
| `SP::cSPMission::GetRewardRelation` | 0x00c45860 | 0x00c459c0 | exact | `src/game/SPGonzago/SPMission.cpp:367` |
| `SP::cSPMission::GetRewardProfit` | 0x00c453b0 | 0x00c45510 | exact | `match/slices/s00c453b0/s00c453b0.cpp` |

**Reward picking (money, tools, clues)**

- What the game does: `PickRewards` rolls a profit and a tool: with profit above 0 there is a 50% or 100% chance of a money reward, and a separate roll for a tool when the picked tool differs from the default key at 0x0168e844; results are stored at +0xa0 and +0xa4 to +0xac. `PickRewardUnlockTools` chooses a tag by the owner empire's group (default 0x7895f232, alternates 0xefc800f5, 0x00b1fc43, 0xb3fef39a for groups 1 to 3). `PickStarClue` and `PickPlanetClue` choose clues. `GetRewardsNames` builds the reward text.
- What a mod could do: Change the reward pool, swap unlock tools for a faction, or add a clue type.
- Luau API: `ribosome.missions.onPickRewards(fn)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: `PickRewards` verified in code; the group-tag selection was not read. Tags are unnamed hashes and the group meaning is inferred. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMission::PickRewards` | 0x00c4a0c0 | 0x00c4a230 | equivalent | `src/game/SPGonzago/SPMission.cpp:2331` |
| `SP::cSPMission::PickRewardTool` | 0x00c45760 | 0x00c458c0 | exact | `match/slices/s00c45760/s00c45760.cpp` |
| `SP::cSPMission::PickRewardUnlockTools` | 0x00c495c0 | 0x00c49730 | equivalent | `src/game/SPGonzago/SPMission.cpp:1975` |
| `SP::cSPMission::PickStarClue` | 0x00c4a220 | 0x00c4a390 | equivalent | `src/game/SPGonzago/SPMission.cpp:2384` |
| `SP::cSPMission::PickPlanetClue` | 0x00c48600 | 0x00c48760 | exact | `src/game/SPGonzago/SPMission.cpp:1464` |
| `SP::cSPMission::GetRewardsNames` | 0x00c48c20 | 0x00c48d80 | exact | `src/game/SPGonzago/SPMission.cpp:1701` |

**Raid pirate and bomber counts**

- What the game does: `cSPRaidPlunderEvent::GeneratePirateCount` reads a pair of properties (0x0398db08, 0x0398db09) and `cSPRaidEvent::GenerateBomberCount` another pair (0x02fd1ef6, 0x02fd1efa); `FUN_0102b010` turns each pair into a number (a min and max pick).
- What a mod could do: Set how many pirates or bombers a raid sends by hooking these two small functions or editing the properties.
- Luau API: `game.raids.bomberCount(missionId)` with a tuning override
- Value / difficulty: Value medium, difficulty easy.
- Trust: Verified in code. That the pair is a min and max range is inferred. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPRaidPlunderEvent::GeneratePirateCount` | 0x00c5b510 | 0x00c5b6b0 | exact | `src/game/SPGonzago/SPMissionRaid.cpp:1578` |
| `SP::cSPRaidEvent::GenerateBomberCount` | 0x00c5b530 | 0x00c5b6d0 | exact | `src/game/SPGonzago/SPMissionRaid.cpp:1585` |


### Mission types

Per-type behaviour. Most of these are mission-specific, so each is worth exposing only if a mod targets that mission.

**War mission**

- What the game does: `cSPMissionWar::VerifyTargetPlanet` scores a candidate planet: the base score from `FUN_00c44d00` must be positive, and it returns 0 for the player's own empire or the sentinel empire, for a relationship above 0 (the target must be hostile or neutral), for the special key 0xb19b8de3 when the empire has any city, and when the empire has more than one city on the planet. `FailureCityDestroyed`, `OnTimerExpire` and `ReturnForRewards` run only while the war state at +0x1f0 is 0, call a virtual slot (0x70 or 0x6c), set the state to 2 (city destroyed), 3 (timer expired) or 1 (rewards) and post a UI update. `Update` calls `ReturnForRewards` when no city object of the target has a positive count.
- What a mod could do: Change how war targets are scored, set a different failure rule, or react to a war mission ending.
- Luau API: `ribosome.on('war.failed', fn)`, `game.war.scoreTarget(empire)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Verified in code (the review corrected the first description). Several calls are raw addresses (0x00b3d2c0 relationship manager, 0x00ba9370 empire lookup, 0x00c317a0 city count), so helper meanings are inferred. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionWar::VerifyTargetPlanet` | 0x00c62ff0 | 0x00c63180 | equivalent | `src/game/SPGonzago/SPMissionWar.cpp:87` |
| `SP::cSPMissionWar::Update` | 0x00c631f0 | 0x00c63380 | equivalent | `src/game/SPGonzago/SPMissionWar.cpp:174` |
| `SP::cSPMissionWar::FailureCityDestroyed` | 0x00c63130 | 0x00c632c0 | exact | `src/game/SPGonzago/SPMissionWar.cpp:135` |
| `SP::cSPMissionWar::OnTimerExpire` | 0x00c63170 | 0x00c63300 | exact | `src/game/SPGonzago/SPMissionWar.cpp:148` |
| `SP::cSPMissionWar::ReturnForRewards` | 0x00c631b0 | 0x00c63340 | exact | `src/game/SPGonzago/SPMissionWar.cpp:161` |
| `SP::cSPMissionWar::Init` | 0x00c63380 | 0x00c63510 | equivalent | `src/game/SPGonzago/SPMissionWar.cpp:224` |
| `SP::cSPMissionWar::GetNumCities` | 0x00c635c0 | 0x00c63750 | equivalent | `src/game/SPGonzago/SPMissionWar.cpp:332` |

**Raid and badge cheat commands**

- What the game does: `cCommandRaidCheat::Execute` handles the flags start, test, brad, plunder, repair and turrets. `cCommandBadgeCheat::Execute` grants badges by name (colonize, rare, eco, alliance, terraform, explore, empire, war, fetch, eradicate, foodweb, mission, trade, defeatgrob, allygrob, flight101, archetype, defend, level). `cCommandMission::VerifyMission` and `Execute` check and run a mission for testing.
- What a mod could do: Grant a badge, start a raid to test combat, or copy the raid flags into a test harness.
- Luau API: `ribosome.cheat.badge(name)`
- Value / difficulty: Value low, difficulty easy.
- Trust: Verified in code for the start of `cCommandRaidCheat::Execute` (start, test, brad parsed as claimed). These are developer commands in the console command table. Not tried in the game. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::nSpaceCheats::cCommandRaidCheat::Execute` | 0x010251e0 | 0x01025200 | equivalent | `src/game/SPGonzago/SPSpaceCheats.cpp:2155` |
| `SP::nSpaceCheats::cCommandBadgeCheat::Execute` | 0x010249f0 | 0x01024a10 | equivalent | `src/game/SPGonzago/SPSpaceCheats.cpp:2025` |
| `SP::nSpaceCheats::cCommandMission::VerifyMission` | 0x01022fd0 | 0x01022ee0 | exact | `match/slices/s01022fd0/s01022fd0.cpp` |
| `SP::nSpaceCheats::cCommandMission::Execute` | 0x01023fc0 | 0x01023fe0 | equivalent | - |

**Delivery missions**

- What the game does: Multi-delivery picks item-source planets (`PickItemPlanets`, within a min and max range and a number of jumps from the UFO simulator's travel distance, star-type mask 0x1ff1 and solar-tech mask 0x3e) and buyer planets (`PickBuyerPlanets`, partial). `DeliverItemsToBuyer` subtracts up to count units from a planet's request and reports how many were delivered, returning true when that item's request is complete. `DeliveredToAllBuyers`, `GetNumItemsNotDeliveredToBuyer`, `IsItemPickedUpInPlanet`, `IsInBuyerPlanetList`, `GetItemInfoForPlanet`, `GetItemPlanetNameList`, `GetFetchItemName`, `GetDynamicResponseID` and `HasConversationWith` report progress and conversation state. `GetMinNumItems` and `GetMaxNumItems` read properties 0x480e0110 and 0x0cbf6b46 (ints).
- What a mod could do: Read delivery progress, force a delivery to count, change the delivery radius, jump count and item counts, or add a delivery reward.
- Luau API: `game.missions.delivery(id).remaining(planet)`, `game.missions.delivery(id).deliver(planet, n)`, `missions.multiDelivery.limits()`
- Value / difficulty: Value medium, difficulty medium (easy for the item-count limits).
- Trust: The delivery finding is name-only (item records are 12 bytes, buyer records 20 bytes). The limits finding is unchecked. Delivery itself is driven by pickup events elsewhere that these findings do not show. Review level of the source findings: name-only, unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionMultiDelivery::DeliverItemsToBuyer` | 0x00c571d0 | 0x00c57360 | equivalent | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:1409` |
| `SP::cSPMissionMultiDelivery::DeliveredToAllBuyers` | 0x00c57270 | 0x00c57400 | exact | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:1430` |
| `SP::cSPMissionMultiDelivery::GetNumItemsNotDeliveredToBuyer` | 0x00c572c0 | 0x00c57450 | exact | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:1443` |
| `SP::cSPMissionMultiDelivery::IsItemPickedUpInPlanet` | 0x00c57180 | 0x00c57310 | exact | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:1395` |
| `SP::cSPMissionMultiDelivery::PickItemPlanets` | 0x00c59240 | 0x00c593e0 | equivalent | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:2498` |
| `SP::cSPMissionMultiDelivery::PickBuyerPlanets` | 0x00c59540 | 0x00c596e0 | partial | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:2589` |
| `SP::cSPMissionMultiDelivery::IsInBuyerPlanetList` | 0x00c570e0 | 0x00c57270 | exact | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:1366` |
| `SP::cSPMissionMultiDelivery::GetItemInfoForPlanet` | 0x00c57130 | 0x00c572c0 | exact | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:1383` |
| `SP::cSPMissionMultiDelivery::GetItemPlanetNameList` | 0x00c58920 | 0x00c58ab0 | equivalent | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:2281` |
| `SP::cSPMissionMultiDelivery::GetFetchItemName` | 0x00c58260 | 0x00c583f0 | exact | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:2133` |
| `SP::cSPMissionMultiDelivery::GetDynamicResponseID` | 0x00c57d00 | 0x00c57e90 | exact | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:1924` |
| `SP::cSPMissionMultiDelivery::HasConversationWith` | 0x00c57e50 | 0x00c57fe0 | exact | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:2004` |
| `SP::cSPMissionMultiDelivery::GetMinNumItems` | 0x00c57ff0 | 0x00c58180 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:1874` |
| `SP::cSPMissionMultiDelivery::GetMaxNumItems` | 0x00c58030 | 0x00c581c0 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:1884` |
| `SP::cSPCreatureTutorialMission::GetNextMission` | 0x00c2f430 | 0x00c2f590 | exact | `src/game/SPGonzago/MoreSmallFunctions.cpp:1703` |

**Fetch missions**

- What the game does: A fetch mission keeps a sample plate and a fetch type, picks a fetch item (plant, animal, commodity or artifact), checks its species against the mission's species key (`ValidateSpecies`), can require a drop-off planet within a distance (`ReadDropOffFields`) and computes a reward factor (`VerifyTargetPlanet`, whose body is the reward factor). `Fulfill` advances it and `ReturnForRewards` hands out rewards. The module init (`FUN_01342770`) registers the attribute list so the save system can read and write the fields: mFetchMissionState 0x0385389d (+0x1f0), mTypeOfFetch 0x0385389e (+0x1f4), mFetchArtifactCargoItemID 0x0385389f (+0x1f8), mFetchPlantSpeciesKey 0x03f69492 (+0x210), mFetchAnimalSpeciesKey 0x03f69497 (+0x21c), mFetchCommodityKey 0x03f69498 (+0x228), mSamplerPlate 0x038538a3 (+0x234), mDropOffRequired 0x03f69499 (+0x248), mDropOffDistance 0x03f69500 (+0x24c).
- What a mod could do: Change which species or commodities a fetch mission asks for, the drop-off distance, or the reward factor.
- Luau API: `game.missions.fetch(id).setSpecies(key)`, `game.missions.fetch(id).reward()`
- Value / difficulty: Value medium (the attribute table alone is low), difficulty medium.
- Trust: Name-only for the fetch behaviour: the reviewer did not open it and treats the offsets from the attribute table as unverified. The dev name `VerifyTargetPlanet` sits on the reward-factor function, so the description follows the body. `PickFetchItem`, `Update`, `Fulfill` and `GetFetchItemName` are partial matches. Review level of the source findings: name-only, unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionFetch::ValidateSpecies` | 0x00c54110 | 0x00c54230 | equivalent | `src/game/SPGonzago/SPMissionFetch.cpp:1463` |
| `SP::cSPMissionFetch::ReadDropOffFields` | 0x00c52580 | 0x00c526a0 | exact | `src/game/SPGonzago/SPMissionFetch.cpp:891` |
| `SP::cSPMissionFetch::VerifyTargetPlanet` | 0x00c52280 | 0x00c523a0 | exact | `src/game/SPGonzago/SPMissionFetch.cpp:843` |
| `SP::cSPMissionFetch::PickFetchItem` | 0x00c53bc0 | 0x00c53ce0 | partial | `src/game/SPGonzago/SPMissionFetch.cpp:1331` |
| `SP::cSPMissionFetch::Fulfill` | 0x00c532d0 | 0x00c533f0 | partial | `src/game/SPGonzago/SPMissionFetch.cpp:1090` |
| `SP::cSPMissionFetch::ReturnForRewards` | 0x00c52ea0 | 0x00c52fc0 | exact | `src/game/SPGonzago/SPMissionFetch.cpp:973` |
| `SP::cSPMissionFetch::Update` | 0x00c53180 | 0x00c532a0 | partial | `src/game/SPGonzago/SPMissionFetch.cpp:1039` |
| `SP::cSPMissionFetch::GetFetchItemName` | 0x00c53800 | 0x00c53920 | partial | `src/game/SPGonzago/SPMissionFetch.cpp:1223` |
| `(unnamed)` | 0x00c53a50 | 0x00c53b70 | exact | `src/game/SPGonzago/SPMissionFetch.cpp:1284` |
| `$E488` | 0x01342770 | 0x01342770 | equivalent | `src/game/SPGonzago/SPMissionFetch.cpp:1908` |

**Trade offer attributes**

- What the game does: `InitTradeOfferAttributes` builds the attribute table of a trade-offer mission; the only named field is mTradeState (0xf38538ad, +0x1f0).
- What a mod could do: Read or write a trade offer's state, or know which trade fields exist.
- Luau API: (none suggested; reference only)
- Value / difficulty: Value low, difficulty easy.
- Trust: Unchecked. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `$E207` | 0x0134b6b0 | 0x0134b6b0 | exact | `src/game/SPGonzago/SPMissionTrade.cpp:178` |

**Multi-step missions**

- What the game does: A multi-step mission holds an ordered list of sub-missions (`GetCurrSubMission` indexes `mCurrSub` with a bounds check). `AcceptCurrentStep` and `CompleteCurrentStep` drive the state, `Fulfill` runs the final step and `Init` sets up the list. Save: `Write` and `Read` store the step list: reward range at +0x208, schedule range at +0x21c, target id at +0x230.
- What a mod could do: Build a chain of missions from a script, read which step a player is on, or react to each step completing.
- Luau API: `ribosome.on('mission.step.completed', fn)`, `game.missions.step(id).current()`, `game.missions.get(id).targetId`
- Value / difficulty: Value medium, difficulty medium (low for the save fields).
- Trust: Step accessors verified in code in outline; the step functions are unnamed `FUN_` stubs and the ordering in `UpdateActiveStep` was not traced to the end. The save finding is name-only; its offsets are from the decompile. Review level of the source findings: code, name-only.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cMissionMultiStep::GetCurrSubMission` | 0x00c59d90 | 0x00c59f30 | exact | `src/game/SPGonzago/SPMissionMultiStep.cpp:248` |
| `SP::cMissionMultiStep::AcceptCurrentStep` | 0x00c59eb0 | 0x00c5a050 | exact | `src/game/SPGonzago/SPMissionMultiStep.cpp:289` |
| `SP::cMissionMultiStep::CompleteCurrentStep` | 0x00c59f00 | 0x00c5a0a0 | exact | `src/game/SPGonzago/SPMissionMultiStep.cpp:297` |
| `SP::cMissionMultiStep::Fulfill` | 0x00c5a0b0 | 0x00c5a250 | exact | `src/game/SPGonzago/SPMissionMultiStep.cpp:368` |
| `(unnamed)` | 0x00c5a580 | 0x00c5a720 | exact | `src/game/SPGonzago/SPMissionMultiStep.cpp:534` |
| `(unnamed)` | 0x00c5a610 | 0x00c5a7b0 | equivalent | `src/game/SPGonzago/SPMissionMultiStep.cpp:572` |
| `SP::cMissionMultiStep::OnAccept` | 0x00c5a790 | 0x00c5a930 | exact | `src/game/SPGonzago/SPMissionMultiStep.cpp:579` |
| `SP::cMissionMultiStep::Init` | 0x00c5a990 | 0x00c5ab30 | equivalent | `src/game/SPGonzago/SPMissionMultiStep.cpp:612` |
| `SP::cMissionMultiStep::GetUILongDescriptionSoFar` | 0x00c5ac60 | 0x00c5ae00 | exact | `src/game/SPGonzago/SPMissionMultiStep.cpp:683` |
| `(unnamed)` | 0x00c5ae30 | 0x00c5afd0 | exact | `src/game/SPGonzago/_at_00c50000.cpp:885` |
| `(unnamed)` | 0x00c5aea0 | 0x00c5b040 | exact | `src/game/SPGonzago/_at_00c50000.cpp:898` |

**Eradicate missions**

- What the game does: The eradicate mission tracks how many animals of a species carry a disease. `GetDiseaseEffectID` reads property 0x7a2db2dd; `Init` reads the kill count and the minimum and maximum diseased animals per herd through virtual getters and seeds herds; `ValidateHerds` adds infected animals to a random herd when there are too few; `DestroyHerds` removes herds. `OnCombatantKilled` counts kills of the target species on the target planet (infected kills lower the infected count; for mission type 0x001e8763 the kill reduces the city's count through creature component 0x4f176642). `OnAbduction` (mission type 0x389683f8) posts an event-log line and ejects the abducted animal in a random direction. `OnCityDestroyed`, `OnTimerExpire`, `PostAlertEvent`, `PostWarningEvent`, `ValidateWarningEvent`, `UpdateEventLog`, `OnPlanetActivate`, `OnPlanetDeactivate`, `GetClosestDiseasedAnimal`, `ReturnForRewards` and `HandleMessage` cover warnings, entering the planet and rewards. `AddInfectedAnimalsToHerd` adds a count of infected animals to a herd.
- What a mod could do: Change how many animals must be cured, how many are infected per herd or which disease effect applies; react to kills, abductions and warnings; seed a herd with infected animals.
- Luau API: `ribosome.missions.eradicate.setKillsNeeded(id, n)`, `ribosome.on('mission.animalKilled', fn)`, `ribosome.on('mission.animalAbducted', fn)`, `ribosome.on('mission.warning', fn)`, `game.herds(h).addInfected(count)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: The kill handler was read in code (it counts only when the active planet is the target; counters at +0x204, +0x208, +0x20c, +0x210; log 0xcc0a183b), but the abduction and city-destroyed parts were not read. The config and timer findings are unchecked; the herd and setup finding is name-only. `OnCombatantKilled` and `Init` are partial matches. The meaning of the two extra arguments of `AddInfectedAnimalsToHerd` is not named. Ribosome's combat hit events already cover creature damage but not mission kill counting. Review level of the source findings: code, name-only, unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionEradicate::GetDiseaseEffectID` | 0x00c4bd60 | 0x00c4be90 | exact | `src/game/SPGonzago/SPMissionEradicate.cpp:418` |
| `SP::cSPMissionEradicate::Init` | 0x00c4f4e0 | 0x00c4f610 | partial | `src/game/SPGonzago/SPMissionEradicate.cpp:688` |
| `(unnamed)` | 0x00c4f320 | 0x00c4f450 | exact | `src/game/SPGonzago/SPMissionEradicate.cpp:668` |
| `SP::cSPMissionEradicate::ValidateHerds` | 0x00c4f220 | 0x00c4f350 | exact | `src/game/SPGonzago/SPMissionEradicate.cpp:637` |
| `SP::cSPMissionEradicate::DestroyHerds` | 0x00c504a0 | 0x00c505d0 | exact | `src/game/SPGonzago/SPMissionEradicate.cpp:1210` |
| `SP::cSPMissionEradicate::GetNumKillsNeeded` | 0x00c4f420 | 0x00c4f550 | exact | `match/synth/qi_vcall_type_check_global.cpp` |
| `SP::cSPMissionEradicate::GetMinDiseasedPerHerd` | 0x00c4f460 | 0x00c4f590 | exact | `match/synth/qi_vcall_type_check_global.cpp` |
| `SP::cSPMissionEradicate::GetMaxDiseasedPerHerd` | 0x00c4f4a0 | 0x00c4f5d0 | exact | `match/synth/qi_vcall_type_check_global.cpp` |
| `SP::cSPMissionEradicate::OnCombatantKilled` | 0x00c4fe60 | 0x00c4ff90 | partial | `src/game/SPGonzago/SPMissionEradicate.cpp:961` |
| `SP::cSPMissionEradicate::OnAbduction` | 0x00c4fc00 | 0x00c4fd30 | equivalent | `src/game/SPGonzago/SPMissionEradicate.cpp:897` |
| `SP::cSPMissionEradicate::OnCityDestroyed` | 0x00c50190 | 0x00c502c0 | exact | `src/game/SPGonzago/SPMissionEradicate.cpp:1074` |
| `SP::cSPMissionEradicate::OnTimerExpire` | 0x00c50460 | 0x00c50590 | exact | `src/game/SPGonzago/SPMissionEradicate.cpp:1182` |
| `SP::cSPMissionEradicate::PostAlertEvent` | 0x00c4f960 | 0x00c4fa90 | exact | `src/game/SPGonzago/SPMissionEradicate.cpp:816` |
| `SP::cSPMissionEradicate::PostWarningEvent` | 0x00c4f9d0 | 0x00c4fb00 | exact | `src/game/SPGonzago/SPMissionEradicate.cpp:825` |
| `SP::cSPMissionEradicate::ValidateWarningEvent` | 0x00c4ed20 | 0x00c4ee50 | exact | `src/game/SPGonzago/SPMissionEradicate.cpp:467` |
| `SP::cSPMissionEradicate::UpdateEventLog` | 0x00c4fa40 | 0x00c4fb70 | equivalent | `src/game/SPGonzago/SPMissionEradicate.cpp:834` |
| `SP::cSPMissionEradicate::OnPlanetDeactivate` | 0x00c505a0 | 0x00c506d0 | exact | `src/game/SPGonzago/SPMissionEradicate.cpp:1244` |
| `SP::cSPMissionEradicate::OnPlanetActivate` | 0x00c50600 | 0x00c50730 | equivalent | `src/game/SPGonzago/SPMissionEradicate.cpp:1263` |
| `SP::cSPMissionEradicate::GetClosestDiseasedAnimal` | 0x00c50300 | 0x00c50430 | equivalent | `src/game/SPGonzago/SPMissionEradicate.cpp:1128` |
| `SP::cSPMissionEradicate::ReturnForRewards` | 0x00c4f160 | 0x00c4f290 | exact | `src/game/SPGonzago/SPMissionEradicate.cpp:612` |
| `SP::cSPMissionEradicate::HandleMessage` | 0x00c50740 | 0x00c50870 | equivalent | `src/game/SPGonzago/SPMissionEradicate.cpp:1307` |
| `SP::AddInfectedAnimalsToHerd` | 0x00fefbb0 | 0x00fefa60 | exact | `src/game/SPGonzago/SPMissionUtilities.cpp:58` |
| SP::`anonymous namespace'::sGetClosestDiseasedCreature | 0x00e98ae0 | 0x00e98ac0 | exact | `src/game/SPGonzago/SPViewObjectUFO.cpp:2223` |

**Biosphere missions**

- What the game does: Each tick the biosphere mission applies the `placebiostabilizer` key to the target planet's ecology model. If the planet value (`FUN_00c70fb0`) is below the threshold (+0x1f4) it logs and returns the failure path; otherwise it runs the state switch, where state 2 gives badge 9 to the player tribe and sends event 0xf46092d9. `FailCurrentPhase` fails the phase and `OnPlanetDeactivate` runs when the player leaves. `OnCombatantKilled` checks the killed creature's species and planet: an infected creature has its effect cleared and counts toward the infected goal (+0x204, count +0x208) and healthy kills toward the kill goal (+0x20c, count +0x210), with log lines when 1 to 3 kills remain. The mission maps 8 event ids to message handlers (`ReportEventLate` adds, `ReportEventEarly` removes), and `TriggerHerbivoreBonus` awards badge 0x1e, achievement 0x4a559e78, a space-trading step and a planet event.
- What a mod could do: Change the ecology goal, the threshold or the reward, count infected or healthy creatures differently, or react to a kill or the herbivore bonus.
- Luau API: `ribosome.missions.biosphere.setThreshold(id, n)`, `ribosome.on('mission.biosphere.kill', fn)`, `ribosome.on('biosphere.herbivoreBonus', fn)`, `game.achievements.grant(...)`
- Value / difficulty: Value medium (low for the herbivore bonus), difficulty medium (easy for the kill hook).
- Trust: Update state machine verified in code, with the review correcting the threshold direction (below the threshold fails). The event-to-message mapping was read; the herbivore bonus functions were not. The kill and event-log finding is unchecked. Badge 9 meaning is inferred. Review level of the source findings: code, unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionBiosphere::Update` | 0x00c4d150 | 0x00c4d280 | equivalent | `src/game/SPGonzago/SPMissionBiosphere.cpp:1061` |
| `SP::cSPMissionBiosphere::FailCurrentPhase` | 0x00c4ccd0 | 0x00c4ce00 | equivalent | `src/game/SPGonzago/SPMissionBiosphere.cpp:945` |
| `SP::cSPMissionBiosphere::OnPlanetDeactivate` | 0x00c4d050 | 0x00c4d180 | exact | `src/game/SPGonzago/SPMissionBiosphere.cpp:1025` |
| `SP::cSPMissionBiosphere::OnAccept` | 0x00c4c910 | 0x00c4ca40 | equivalent | `src/game/SPGonzago/SPMissionBiosphere.cpp:900` |
| `SP::cSPMissionBiosphere::GetPlanetCount` | 0x00c4bf80 | 0x00c4c0b0 | equivalent | `src/game/SPGonzago/SPMissionBiosphere.cpp:687` |
| `anonymous namespace'::sHighestRowThatHasAnimals | 0x00c4b8f0 | 0x00c4ba20 | partial | `src/game/SPGonzago/SPMissionBiosphere.cpp:561` |
| `SP::cSPMissionBiosphere::OnCombatantKilled` | 0x00c4c690 | 0x00c4c7c0 | exact | `src/game/SPGonzago/SPMissionBiosphere.cpp:829` |
| `SP::cSPMissionBiosphere::UpdateEventLog` | 0x00c4c4b0 | 0x00c4c5e0 | exact | `src/game/SPGonzago/SPMissionBiosphere.cpp:798` |
| `(unnamed)` | 0x00c4d830 | 0x00c4d960 | exact | `src/game/SPGonzago/_at_00c40000.cpp:696` |
| `(unnamed)` | 0x00c4d920 | 0x00c4da50 | exact | `src/game/SPGonzago/_at_00c40000.cpp:712` |
| `(unnamed)` | 0x00c4db40 | 0x00c4dc70 | exact | `src/game/SPGonzago/_at_00c40000.cpp:765` |
| `(unnamed)` | 0x00c4da10 | 0x00c4db40 | exact | `src/game/SPGonzago/_at_00c40000.cpp:728` |

**Explore missions**

- What the game does: Explore sends the player to visit a number of cities within a radius. Each visit updates a per-city record, `MarkCityVisitedInMiniMap` changes that city's minimap icon (colour and height), `RevertMiniMapIcons` undoes it, and `InitCityEffects` and `DestroyCityEffects` set up and remove city effects. Attributes: mExploreMissionState (+0x1f0), mVisitCities (+0x1f4), mVisitRadius (+0x1f8), mEffectHeight (+0x1fc), mNumCitiesToVisit (+0x204), mNumVisitedCities (+0x208), mExploreType (+0x20c), mCityVisitInfosInitialized (+0x210), mCityVisitInfos (+0x214).
- What a mod could do: Change how many cities must be visited, the visit radius or the minimap icon colours.
- Luau API: `ribosome.missions.explore.setCityGoal(id, n, radius)`
- Value / difficulty: Value medium, difficulty easy.
- Trust: Unchecked. `Update` and `InitCityEffects` come from slice files with no source line and no dev name for some; attribute names are from the save table. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionExplore::MarkCityVisitedInMiniMap` | 0x00c50c30 | 0x00c50d60 | exact | `src/game/SPGonzago/SPMissionExplore.cpp:240` |
| `SP::cSPMissionExplore::Init` | 0x00c51010 | 0x00c51130 | exact | `match/slices/s00c50f00/s00c50f00.cpp` |
| `SP::cSPMissionExplore::OnAccept` | 0x00c51a10 | 0x00c51b30 | exact | `match/slices/s00c50f00/s00c50f00.cpp` |
| `SP::cSPMissionExplore::Update` | 0x00c51bb0 | 0x00c51cd0 | equivalent | - |
| `SP::cSPMissionExplore::InitCityEffects` | 0x00c51740 | 0x00c51860 | equivalent | - |
| `SP::cSPMissionExplore::RevertMiniMapIcons` | 0x00c51900 | 0x00c51a20 | exact | `match/slices/s00c51900/s00c51900.cpp` |
| `SP::cSPMissionExplore::HandleMessage` | 0x00c51b10 | 0x00c51c30 | exact | `match/slices/s00c50f00/s00c50f00.cpp` |

**Colonize, find-aliens and balance missions**

- What the game does: `cSPMissionColonize::ReadPlanetNeedsFullRow` reads a bool (0x36758b07) and a uint (0x1f707861). The find-aliens helper `FUN_00c4e1a0` sets colonize flags on the mission planet (`SPG_ColonizeMissionPlanet`, 0xb1a88fd1) or the solar system (`SPG_ColonizeMissionSolar`, 0x45a6efc2); `Update`, `ReturnForRewards` and `HandleMessage` drive the rest. `cMissionBalance::Init` reads an int property (0xf924ebf8) for type 9 and, with no target planet, searches for a planet of kind 0x20 before setting the target.
- What a mod could do: Change whether a colonize mission needs a full row of colonists, switch colonize flags on or off for a planet or system, react when find-aliens returns rewards, or set a balance mission's target planet from data.
- Luau API: `ribosome.missions.colonize.setNeedsFullRow(id, bool)`, `game.planets(p).setColonizeFlag(on)`
- Value / difficulty: Value low to medium, difficulty easy.
- Trust: All unchecked. The meaning of the colonize uint is not confirmed; the flag function `FUN_01041c50` was not read, so the planet effect is inferred from its name string. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionColonize::ReadPlanetNeedsFullRow` | 0x00c4e390 | 0x00c4e4c0 | exact | `src/game/SPGonzago/SPMissionColonize.cpp:46` |
| `SP::cSPMissionColonize::Init` | 0x00c4e440 | 0x00c4e570 | equivalent | `src/game/SPGonzago/SPMissionColonize.cpp:76` |
| `(unnamed)` | 0x00c4e1a0 | 0x00c4e2d0 | exact | `src/game/SPGonzago/SPMissionFindAliens.cpp:194` |
| `SP::cMissionFindAliens::Update` | 0x00c55390 | 0x00c554e0 | equivalent | `src/game/SPGonzago/SPMissionFindAliens.cpp:268` |
| `SP::cMissionFindAliens::ReturnForRewards` | 0x00c55500 | 0x00c55650 | exact | `src/game/SPGonzago/SPMissionFindAliens.cpp:322` |
| `SP::cMissionFindAliens::HandleMessage` | 0x00c555d0 | 0x00c55720 | exact | `src/game/SPGonzago/SPMissionFindAliens.cpp:361` |
| `SP::cMissionFindAliens::Init` | 0x00c55540 | 0x00c55690 | exact | `match/slices/s00c55540/s00c55540.cpp` |
| `SP::cMissionBalance::Init` | 0x00c4b7f0 | 0x00c4b920 | exact | `src/game/SPGonzago/SPMissionBalance.cpp:277` |

**Use-tool missions and tool-mission planet scoring**

- What the game does: `M_InitUseTool` reads a list of tool keys from property 0xc924ebff into a vector at +0x1f4; the init at 0x00c62b30 sets up the target list and calls a pick routine (`FUN_00c47e20`) when there is no target. `cToolScore` scores a candidate planet: it rejects planets that fail a base score, are owned by a non-player noun, or have the wrong kind, checks a min and max range (`ReadMinRange`, `ReadMaxRange`), and flips the result when the invert flag (+0x1f4) is set; its selector returns the best candidate in range.
- What a mod could do: Change which tools a use-tool mission accepts, force a target, change which planet a tool mission picks, or add custom scoring.
- Luau API: `game.missions.useTool(id).setTools(keys)`, `ribosome.on('mission.planetScore', fn(planet, base))`
- Value / difficulty: Value low, difficulty easy for tools, medium for scoring.
- Trust: Tool-key finding unchecked. The scoring function was read in code; the selector was not. Review level of the source findings: code, unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionUseTool::Init` | 0x00c62a80 | 0x00c62c10 | equivalent | `src/game/SPGonzago/SPMissionUseTool.cpp:72` |
| `(unnamed)` | 0x00c62b30 | 0x00c62cc0 | equivalent | `src/game/SPGonzago/SPMissionUseTool.cpp:98` |
| `(unnamed)` | 0x00c4e280 | 0x00c4e3b0 | exact | `src/game/SPGonzago/_at_00c40000.cpp:982` |
| `(unnamed)` | 0x00c4e570 | 0x00c4e6a0 | equivalent | `src/game/SPGonzago/_at_00c40000.cpp:1005` |

**Terraform missions**

- What the game does: The terraform mission tracks a stage in `mTerraformState` (0, 1, 2) at +0x1f0. `HasAnyRequiredTool` loops over the mission's tool-id list and returns true if the player owns any with stack count above 0. `GetTargetTerraformScore` reads property 0xe51c23d2 (default 3) and `GetTargetPlanetScore` reads 0xd7a6baad (-1 if absent). `IsStageOneComplete` checks three tool keys (0x6d60a1cc, 0x029c388a, 0x3a8be428) against terraforming-manager level queries and the inventory; `IsStageTwoComplete` uses interface 0x30fc270b on inventory entries. The mission registers terrain-sphere messages: step 0x0248975f, sub-steps 0x02489766 and 0x0248976a, artifact 0xf46093da, action 0x06441936 and two more (0x043f2583, 0x0490d429). `OnTerraformSphereChange` acts only for parameter 1, requires an active mission on the active planet, and sets sphere flag 0x06626789 once, posting UI event 0x3a90f931.
- What a mod could do: Read terraform progress, change tool thresholds or the stage target, or react to terraform steps.
- Luau API: `game.missions.terraform(id).stage()`, `ribosome.on('mission.stageChanged', fn)`, `ribosome.on('terraform.step', fn(step))`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Both verified in code, with caveats. As decompiled, `IsStageOneComplete` returns true when any of the three tools is missing, and `IsStageTwoComplete` returns false when its thresholds are met; both look inverted or misnamed, so test in the game before relying on them. The tool-count thresholds (2 and 1) may be tuned elsewhere. The step message ids are hashes; step meaning comes from constant names. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00c609d0 | 0x00c60b60 | exact | `src/game/SPGonzago/SPMissionTerraform.cpp:274` |
| `(unnamed)` | 0x00c60a70 | 0x00c60c00 | exact | `src/game/SPGonzago/SPMissionTerraform.cpp:294` |
| `SP::cSPMissionTerraform::GetTargetTerraformScore` | 0x00c60ab0 | 0x00c60c40 | exact | `src/game/SPGonzago/SPMissionTerraform.cpp:307` |
| `(unnamed)` | 0x00c60af0 | 0x00c60c80 | exact | `src/game/SPGonzago/SPMissionTerraform.cpp:320` |
| `(unnamed)` | 0x00c60cc0 | 0x00c60e50 | partial | `src/game/SPGonzago/SPMissionTerraform.cpp:368` |
| `SP::cSPMissionTerraform::Init` | 0x00c60e90 | 0x00c61020 | exact | `src/game/SPGonzago/SPMissionTerraform.cpp:403` |
| `(unnamed)` | 0x00c60fa0 | 0x00c61120 | partial | `src/game/SPGonzago/SPMissionTerraform.cpp:444` |
| `(unnamed)` | 0x00c615c0 | 0x00c61740 | equivalent | `src/game/SPGonzago/SPMissionTerraform.cpp:479` |
| `(unnamed)` | 0x00c60850 | 0x00c609e0 | exact | `src/game/SPGonzago/_at_00c60000.cpp:1671` |
| `(unnamed)` | 0x00c608d0 | 0x00c60a60 | exact | `src/game/SPGonzago/_at_00c60000.cpp:1693` |
| `(unnamed)` | 0x00c60930 | 0x00c60ac0 | exact | `src/game/SPGonzago/_at_00c60000.cpp:1704` |
| `(unnamed)` | 0x00c61070 | 0x00c611f0 | exact | `src/game/SPGonzago/_at_00c60000.cpp:1715` |

**Story 201 (UFO wreck and ruin)**

- What the game does: `PickUFOWreckPlanet` picks the first planet in the system whose +0x13c record differs from a null key and whose `FUN_00c70fb0` value is above 0. `PickRuinPlanet` chooses the ruin planet. `OnArtifactScanned` is an empty body. `HandleMessage` reacts to the terraform step message: for the scanned planet it spawns an ornament (style model 0x0611a05f, ornament noun 0x018c88e4) on planets of type hash 0x9597ce64; for the target planet it spawns another (0x0611a05e) on types 0xba6596d0 or 0xba6596d3. The scan trigger string is `SPG_Story201ScannedRuin`.
- What a mod could do: Change which planet is picked for the wreck or ruin, hook the terraform reaction, or react to the artifact scan trigger.
- Luau API: `ribosome.on('story201.terraformStep', fn)`, `game.story201.scannedPlanet()`
- Value / difficulty: Value low, difficulty medium.
- Trust: Verified in code for `PickUFOWreckPlanet`; `HandleMessage` is only partly read and `PickRuinPlanet` is a partial match. The scan trigger is a string constant, not a function call. Story 201 only, so little general use. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionStory201::PickUFOWreckPlanet` | 0x00c5f530 | 0x00c5f6c0 | exact | `src/game/SPGonzago/SPMissionStory201.cpp:839` |
| `SP::cSPMissionStory201::PickRuinPlanet` | 0x00c5f770 | 0x00c5f900 | partial | `src/game/SPGonzago/SPMissionStory201.cpp:898` |
| `SP::cSPMissionStory201::OnArtifactScanned` | 0x00c60120 | 0x00c602b0 | exact | `src/game/SPGonzago/SPMissionStory201.cpp:951` |
| `SP::cSPMissionStory201::HandleMessage` | 0x00c602b0 | 0x00c60440 | partial | `src/game/SPGonzago/SPMissionStory201.cpp:955` |
| `SP::cSPMissionStory201::Init` | 0x00c5fcf0 | 0x00c5fe80 | exact | `src/game/SPGonzago/SPMissionStory201.cpp:902` |

**Happiness event**

- What the game does: `cSPMissionHappinessEvent::OnAccept` raises the target planet's pending event count and, when the owner is the player or an ally, posts a communication with the owner empire's key (0x8b756f4b). `Update` checks every city of the first civ on the target star: while any city's happiness is at or below `g_cityHappinessThreshold` it stays in state 3, otherwise it moves to state 5.
- What a mod could do: Change the happiness threshold, react to the event being accepted, or post a custom comm line.
- Luau API: `ribosome.on('happiness.accepted', fn)`, `game.cities.happiness(city)`
- Value / difficulty: Value medium, difficulty easy.
- Trust: Unchecked. The threshold value is in a global not resolved. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionHappinessEvent::OnAccept` | 0x00c56760 | 0x00c568b0 | exact | `src/game/SPGonzago/SPMissionHappiness.cpp:287` |
| `SP::cSPMissionHappinessEvent::Update` | 0x00c56850 | 0x00c569a0 | exact | `src/game/SPGonzago/SPMissionHappiness.cpp:311` |

**Generic pressure event**

- What the game does: `cSPGenericPressureEvent::Update` counts elapsed time. When the seconds exceed the pressure target (scaled up when the planet has a loyalty booster building) it removes the old event log entry, posts a feedback event with text key 0x40951cd1 (types 0x5e40fcb9 and 0x131a9f54) and calls `FUN_00ff0370` with 0.0 on every object in each planet group; then the target is set to -1. While the player is in space at the active planet the update returns 5.
- What a mod could do: Change the pressure target (`mPressureTarget`, in seconds), react when a pressure event fires, or post custom feedback text.
- Luau API: `ribosome.on('pressure.fired', fn)`, `game.planets(planet).pressure(seconds)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Unchecked. The booster effect is inferred from a global named `g_placeloyaltyBooster` fed by another module. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPGenericPressureEvent::Update` | 0x00c56490 | 0x00c565e0 | equivalent | `src/game/SPGonzago/SPMissionGenericPressure.cpp:490` |
| `SP::cSPGenericPressureEvent::Init` | 0x00c56360 | 0x00c564b0 | exact | `match/slices/s00c56360/s00c56360.cpp` |
| `SP::cSPGenericPressureEvent::OnComplete` | 0x00c562b0 | 0x00c56400 | exact | `src/game/SPGonzago/SPMissionGenericPressure.cpp:446` |
| `(unnamed)` | 0x00c56260 | 0x00c563b0 | exact | `src/game/SPGonzago/SPMissionGenericPressure.cpp:434` |

**Make-ally mission**

- What the game does: `cMsgHandler::HandleMessage` reacts to message 0x05fa2448 by marking alliance as possible (`mbAlliancePossible`). When the terrain sphere does not already carry the flag it posts `SPG_FirstAlliancePossible` (text id 0x05fa31f4) and refreshes the mission UI. `cMissionMakeAlly::Construct` sets up the empire id (`mAllyEmpireID`).
- What a mod could do: Trigger alliance availability from a script, or change the first-alliance message text.
- Luau API: `ribosome.post(0x5fa2448)`, `ribosome.on('alliance.possible', fn)`
- Value / difficulty: Value low, difficulty easy.
- Trust: Verified in code. The text shown to players is not verified. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00c56b20 | 0x00c56c70 | exact | `src/game/SPGonzago/_at_00c50000.cpp:826` |
| `(unnamed)` | 0x00c56970 | 0x00c56ac0 | exact | `src/game/SPGonzago/_at_00c50000.cpp:800` |
| `(unnamed)` | 0x00c56ac0 | 0x00c56c10 | exact | `src/game/SPGonzago/_at_00c50000.cpp:815` |


### Mission text, cards and the mission UI

The mission log, cards, tracker and star map. Mostly presentation; the card and tracker calls would let a script manage what the player sees.

**Mission text, titles and conversations**

- What the game does: Each mission class builds its title, body, summary, reward and status strings (`GetTitleText`, `GetBodyText`, `GetSummaryText`, `GetRewardText`, `GetStatusText`, species `GetSubTitleText`, `GetProgressText`, `GetImage`, `GetProgressIconLayout`), and `FillInTokens` fills text tokens. The base manager provides `GetUIShortDescription`, `GetUIMediumDescription`, `GetUILongDescription`, `GetProgressDisplayText` and `GetTagString` from localization keys (for example 0xd79a86a8, 0x81128ae1, 0xbb0eec72, 0xa6f2b74a for war short, 0x1ec90679 for war long). `RefreshAll`, `RefreshCards`, `NotifyAll` and `NotifyTicker` refresh the cards. `cSPMission::GetText` and `GetUITitle` produce the shown strings, `QueueConversation` and `GetConversationFileID` select and queue a conversation, and `GetDynamicResponseID` returns -1 or a fixed id (0xb6a7851e) depending on bit 1 of `mFlags130`.
- What a mod could do: Replace mission text for a mod's own species or missions, queue a custom conversation when a mission starts, or add progress text to the log.
- Luau API: `ribosome.on('mission.describe', fn)` returning a replacement string, `ribosome.missions.setText(id, key, value)`, `ui.missionText(missionId)`
- Value / difficulty: Value low to medium, difficulty medium.
- Trust: The creature text finding and the description finding are unchecked, and the conversation finding is name-only. Strings come from resources not visible in the decompile, and several description functions are only partly read. Text keys were not enumerated. Review level of the source findings: name-only, unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPCreatureSpeciesMission::GetSubTitleText` | 0x00c30630 | 0x00c30790 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1717` |
| `SP::cSPCreatureSpeciesMission::GetProgressText` | 0x00c30780 | 0x00c308e0 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1763` |
| `SP::cSPCreatureMission::GetTitleText` | 0x00c303f0 | 0x00c30550 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1633` |
| `SP::cSPCreatureMission::GetBodyText` | 0x00c30460 | 0x00c305c0 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1648` |
| `SP::cSPCreatureMission::GetSummaryText` | 0x00c304d0 | 0x00c30630 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1663` |
| `SP::cSPCreatureMission::GetRewardText` | 0x00c30540 | 0x00c306a0 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1678` |
| `SP::cSPCreatureMission::GetStatusText` | 0x00c305b0 | 0x00c30710 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1693` |
| `SP::cSPCreatureSpeciesMission::GetImage` | 0x00c2e7b0 | 0x00c2e910 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:552` |
| `SP::cSPCreatureMission::GetProgressIconLayout` | 0x00c2e4f0 | 0x00c2e650 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:457` |
| `(unnamed)` | 0x00b6f650 | 0x00b6f750 | equivalent | `src/game/SPGonzago/SPMissionManagerBase.cpp:463` |
| `(unnamed)` | 0x00b6f760 | 0x00b6f860 | exact | `src/game/SPGonzago/SPMissionManagerBase.cpp:527` |
| `(unnamed)` | 0x00b6f7d0 | 0x00b6f8d0 | exact | `src/game/SPGonzago/SPMissionManagerBase.cpp:540` |
| `(unnamed)` | 0x00b6f4c0 | 0x00b6f5c0 | exact | `src/game/SPGonzago/SPMissionManagerBase.cpp:417` |
| `SP::cSPMissionWar::GetUIMediumDescription` | 0x00c62ed0 | 0x00c63060 | exact | `src/game/SPGonzago/SPMissionWar.cpp:63` |
| `SP::cSPMissionWar::GetUILongDescription` | 0x00c62f60 | 0x00c630f0 | exact | `src/game/SPGonzago/SPMissionWar.cpp:75` |
| `SP::cSPMissionWar::GetProgressDisplayText` | 0x00c63570 | 0x00c63700 | exact | `src/game/SPGonzago/SPMissionWar.cpp:324` |
| `SP::cSPMissionWar::GetTagString` | 0x00c63740 | 0x00c638d0 | exact | `src/game/SPGonzago/SPMissionWar.cpp:388` |
| `SP::cSPMissionStory201::GetTagString` | 0x00c5f640 | 0x00c5f7d0 | exact | `src/game/SPGonzago/SPMissionStory201.cpp:884` |
| `(unnamed)` | 0x00c61300 | 0x00c61480 | exact | `src/game/SPGonzago/SPMissionTerraform.cpp:463` |
| `SP::cSPMissionMultiDelivery::GetTagString` | 0x00c58ad0 | 0x00c58c60 | exact | `src/game/SPGonzago/SPMissionMultiDelivery.cpp:2321` |
| `SP::cSPMission::GetText` | 0x00c487d0 | 0x00c48930 | equivalent | `src/game/SPGonzago/SPMission.cpp:1549` |
| `SP::cSPMission::GetUITitle` | 0x00c48d40 | 0x00c48ea0 | equivalent | `src/game/SPGonzago/SPMission.cpp:1728` |
| `SP::cSPMission::QueueConversation` | 0x00c46800 | 0x00c46960 | exact | `src/game/SPGonzago/SPMission.cpp:874` |
| `SP::cSPMission::GetConversationFileID` | 0x00c47040 | 0x00c471a0 | exact | `src/game/SPGonzago/SPMission.cpp:1033` |
| `SP::cSPMission::GetDynamicResponseID` | 0x00c45740 | 0x00c458a0 | exact | `src/game/SPGonzago/SPMission.cpp:359` |
| `SP::cSPMission::GetTagString` | 0x00c491c0 | 0x00c49330 | exact | `src/game/SPGonzago/SPMission.cpp:1886` |

**Mission cards and the accept button**

- What the game does: `cUIMissionsHandler::DoMessage` handles message 0x287259f6 from the mission buttons. Button 0x03c4925e sets a fixed mode and recolours the panel; button 0x051d2fb8 takes the current mission, calls `FUN_00febe00` and `FUN_00fec960` on it and, if they succeed, adds a mission card (`AddMissionCard`). `ExpandMissionCard` expands the card for a mission id. `CollapseMissionCard`, `CollapseOtherMissionCards`, `HasMissionCard` and `RemoveBadgeCard` (by badge id) manage cards; all iterate the cards, query slot interface 0x334c6eec and compare `mpMission`, and collapse through virtual slot 0x2c. `cUICard::InitForCreature` lays out a creature card (mode 0x01654c10).
- What a mod could do: Expand, collapse or remove a mission card from a script, check whether a mission has a card, or change the accept logic.
- Luau API: `ribosome.missions.collapseCard(mission)`, `missions.hasCard(mission)`, `missions.removeBadge(id)`, `missions.expand(missionId)`, `missions.accept(missionId)`
- Value / difficulty: Value medium, difficulty easy for the card calls, medium for the accept button.
- Trust: The card functions are verified in code (collapse and lookup). The accept-button finding is unchecked and `FUN_00febe00` and `FUN_00fec960` are unnamed, so the accept check is unknown. Card ids are inferred. Review level of the source findings: code, unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00e1d7a0 | 0x00e1d780 | complete-not-exact | `src/game/SPGonzago/SPUIMissions.cpp:6643` |
| `SP::cUIMissionCardPanel::ExpandMissionCard` | 0x00e15b90 | 0x00e15b70 | exact | `src/game/SPGonzago/SPUIMissions.cpp:4074` |
| `SP::cUIMissionCard::InitForCreature` | 0x00e133b0 | 0x00e13390 | equivalent | `src/game/SPGonzago/SPUIMissions.cpp:3073` |
| `SP::cUIMissionCard::Init` | 0x00e17f40 | 0x00e17f20 | exact | `src/game/SPGonzago/SPUIMissions.cpp:4746` |
| `SP::cUIMissionCardPanel::AddMissionCard` | 0x00e18200 | 0x00e18220 | equivalent | `src/game/SPGonzago/SPUIMissions.cpp:4869` |
| `SP::cUIMissionCardPanel::RemoveMissionCard` | 0x00e17fb0 | 0x00e17f90 | exact | `src/game/SPGonzago/SPUIMissions.cpp:4770` |
| `SP::cUIMissionCardPanel::CollapseMissionCard` | 0x00e15c00 | 0x00e15be0 | exact | `src/game/SPGonzago/_at_00e15c00.cpp:158` |
| `SP::cUIMissionCardPanel::CollapseOtherMissionCards` | 0x00e15c70 | 0x00e15c50 | exact | `src/game/SPGonzago/_at_00e15c00.cpp:176` |
| `SP::cUIMissionCardPanel::HasMissionCard` | 0x00e15cd0 | 0x00e15cb0 | exact | `src/game/SPGonzago/_at_00e15c00.cpp:193` |
| `SP::cUIMissionCardPanel::RemoveBadgeCard` | 0x00e15d30 | 0x00e15d10 | exact | `src/game/SPGonzago/_at_00e15c00.cpp:210` |
| `(unnamed)` | 0x00e18b10 | 0x00e18af0 | exact | `src/game/SPGonzago/_at_00e10000.cpp:846` |
| `(unnamed)` | 0x00e18c70 | 0x00e18c50 | exact | `src/game/SPGonzago/_at_00e10000.cpp:914` |

**Mission list order, tracker and tracking**

- What the game does: `cSortMissionsByMode` picks an ordering by game mode (0x01654c01, 0x01654c02, 0x01654c04, 0x01654c05); `cSortMissions::operator()` orders by index in the manager's list; `CompareMissionsByDistanceToReference` sorts by squared distance from the source planet; `FUN_00e19c70` maps each mode to a feed-list key. `UpdateMissionFieldsCreature` (`FUN_00e16090`) calls `OnShown`, writes the status line (a placeholder when the kind is 5 or the fill is 0, otherwise `GetStatusText`) and fills the count window 0x740ea83e and the icon and title windows 0x055d3e68 and 0x052350c8. `cUIMissionButton::SetTracked` marks a mission as tracked and updates the related windows.
- What a mod could do: Change how missions are ordered or sorted by distance, show custom status text or counts in the tracker, or set or react to the tracked mission.
- Luau API: `missions.list()`, `missions.sortBy(fn)`, `missions.setStatusText(id, text)`, `missions.setTracked(missionId)`, `ribosome.on('mission.tracked', fn)`
- Value / difficulty: Value low to medium, difficulty medium.
- Trust: Sorting is unchecked. The tracker function is verified in code and the review calls it pure UI text. `SetTracked` is name-only and a complete-not-exact match, so the written behaviour may differ slightly from the shipped code. Review level of the source findings: code, name-only, unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::SortMissionsByReverseAssignmentOrder::operator()` | 0x00e19dd0 | 0x00e19db0 | exact | `src/game/SPGonzago/SPUIMissions.cpp:5056` |
| `SP::SortMissionsByAssignmentOrder::operator()` | 0x00e19d30 | 0x00e19d10 | exact | `src/game/SPGonzago/SPUIMissions.cpp:5036` |
| `(unnamed)` | 0x00e1a040 | 0x00e1a020 | exact | `src/game/SPGonzago/SPUIMissions.cpp:5138` |
| `(unnamed)` | 0x00e19c70 | 0x00e19c50 | exact | `src/game/SPGonzago/SPUIMissions.cpp:5015` |
| `(unnamed)` | 0x00e1a1a0 | 0x00e1a180 | exact | `src/game/SPGonzago/SPUIMissions.cpp:5158` |
| `SP::cSPUIMissions::UpdateMissionFieldsCreature` | 0x00e16090 | 0x00e16070 | equivalent | `src/game/SPGonzago/SPUIMissions.cpp:4092` |
| `SP::cUIMissionButton::SetTracked` | 0x00e1bbc0 | 0x00e1bba0 | complete-not-exact | `src/game/SPGonzago/SPUIMissions.cpp:5649` |

**Star map markers and hints**

- What the game does: `CreateStarMapEffects` and `RefreshStarMapEffect` build the star map markers of a mission; `ShowStarMapDestinationIndicator` and `ShowStarMapStarClues` draw the destination and clue indicators; `cSPBadgeManager::UpdateHints` posts badge hints.
- What a mod could do: Add or move star map markers for custom missions or trigger a hint badge.
- Luau API: `ribosome.ui.starMap.mark(starId, kind)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Unchecked. The visual details of the markers were not traced. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMission::CreateStarMapEffects` | 0x00c47240 | 0x00c473a0 | exact | `src/game/SPGonzago/SPMission.cpp:1131` |
| `SP::cSPMission::ShowStarMapDestinationIndicator` | 0x00c498e0 | 0x00c49a50 | equivalent | `src/game/SPGonzago/SPMission.cpp:2103` |
| `SP::cSPMission::ShowStarMapStarClues` | 0x00c49d10 | 0x00c49e80 | equivalent | `src/game/SPGonzago/SPMission.cpp:2213` |
| `SP::cSPBadgeManager::UpdateHints` | 0x00c45f90 | 0x00c460f0 | exact | `src/game/SPGonzago/SPMission.cpp:568` |

**Planet status text**

- What the game does: `FUN_00e2eba0` returns a status string for a sim noun by record type: type 1 (planet) gives busy when `FUN_00b8d9b0` is nonzero, otherwise, with terraforming active, locked when bit 0x800 of `mn2c` is set, terraforming when the pointers at `mpd0` and `mpd4` differ, or unknown; type 2 gives terraformed, 4 probe, 5 other, anything else none. `UpdateProgessIcons` is the neighbouring icon update.
- What a mod could do: Read whether a planet is busy, locked or terraforming from a script, or show custom status.
- Luau API: `planets.status(id) -> 'busy'|'locked'|'terraforming'|'terraformed'|'probe'|'other'|'none'`
- Value / difficulty: Value medium, difficulty easy.
- Trust: Unchecked. The meaning of bit 0x800 and of `mpd0` and `mpd4` is inferred from the comparison. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00e2eba0 | 0x00e2eb70 | exact | `src/game/SPGonzago/SPUIMissions.cpp:6837` |
| SP::`anonymous namespace'::UpdateProgessIcons | 0x00e2e790 | 0x00e2e760 | exact | `src/game/SPGonzago/SPUIMissions.cpp:6702` |

**Mission debug overlay**

- What the game does: `cSPMissionManager::ToggleDebugDraw` flips a flag and `DebugDraw` draws mission target overlays while it is on.
- What a mod could do: A developer overlay for mission targets and states in space.
- Luau API: `game.debug.missionOverlay(true)`
- Value / difficulty: Value low, difficulty easy.
- Trust: Unchecked. The draw path may need a debug build or key to be reachable. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionManager::ToggleDebugDraw` | 0x00feba50 | 0x00feb8e0 | exact | `src/game/SPGonzago/SPMissionManager.cpp:1294` |
| `SP::cSPMissionManager::DebugDraw` | 0x00fee8d0 | 0x00fee760 | exact | `src/game/SPGonzago/SPMissionManager.cpp:2946` |


### Save data

How missions are written to a save. Useful for reading state; changing the format would break saves.

**Mission save and load**

- What the game does: The manager writes its mission map, recent list and tutorial state in `Write` (0x00febb90); the base manager writes and reads its hash maps (0x00b6f570, `FUN_00b6fc90` and others); each mission has `Read` and `Write` for its own fields (for example `cSPMissionFetch` and `cSPMissionMultiDelivery`). The attribute tables carry name hashes and offsets, for instance the fetch fields above. The creature mission manager writes the key 0x1406729e, then the base state, then its mission list through a var-list serializer; `GetStatString` builds the stat text.
- What a mod could do: Read a save's mission state for stats or debugging, add fields to a mission's save record, or store extra mod data next to the save (only if the serializer can be hooked).
- Luau API: `game.missions.get(id).field('mFetchMissionState')`, `ribosome.on('save.write', fn)`
- Value / difficulty: Value medium to low, difficulty medium to hard.
- Trust: Both unchecked. Offsets come from the decompiled attribute table; they are reliable as data layout but field meanings come from names. Save format changes would break saves. Mod storage already exists in Ribosome and is the safer route. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPMissionManager::Write` | 0x00febb90 | 0x00feba20 | exact | `src/game/SPGonzago/SPMissionManager.cpp:1302` |
| `SP::cSPMissionManagerBase::Write` | 0x00b6f570 | 0x00b6f670 | exact | `src/game/SPGonzago/SPMissionManagerBase.cpp:450` |
| `(unnamed)` | 0x00b6fc90 | 0x00b6fd90 | exact | `src/game/SPGonzago/SPMissionManagerBase.cpp:685` |
| `SP::cSPMissionFetch::Write` | 0x00c51eb0 | 0x00c51fd0 | exact | `match/synth/serializable_read_xml.cpp` |
| `SP::cSPMissionFetch::Read` | 0x00c51f10 | 0x00c52030 | exact | `match/synth/serializable_read_xml.cpp` |
| `SP::cSPMissionMultiDelivery::Write` | 0x00c56c70 | 0x00c56dc0 | exact | `match/synth/serializable_read_xml.cpp` |
| `SP::cSPMissionMultiDelivery::Read` | 0x00c56cd0 | 0x00c56e20 | exact | `match/synth/serializable_read_xml.cpp` |
| `SP::cSPCreatureMissionManager::Write` | 0x00d37d80 | 0x00d37d80 | exact | `src/game/SPGonzago/SPCreatureMissionManager.cpp:151` |
| `SP::cSPCreatureMissionManager::Read` | 0x00d37e10 | 0x00d37e10 | exact | `src/game/SPGonzago/SPCreatureMissionManager.cpp:166` |
| `SP::cSPCreatureMissionManager::GetStatString` | 0x00d37cd0 | 0x00d37cd0 | exact | `match/slices/s00d37cd0/s00d37cd0.cpp` |


### Creature-stage and tribe missions

Missions in the creature and tribe stages: befriend or kill a species, tribe-to-tribe goals, the nest and tutorial missions, and brain upgrades.

**Relationship level of a species or tribe**

- What the game does: Species and tribe-to-tribe missions look up the relationship between the target and the player's political id in the relationship book (`RelBook::GetRel`, `GetRelLevel`). The tribe version reads `GetRel` for the player's empire. A befriended state is level 4 for a tribe and goal resolve value 6 for a species. The function at 0x00c2f690 sets state 5, calls virtual slots 0xbc and 0x6c, and classifies the level (4 gives code 2, otherwise code 1 with a tribe-mode follow-up). The review notes this is the tribe-stage flow.
- What a mod could do: Read whether the player has befriended or made an enemy of a species or tribe, or gate a custom mission on a relationship level.
- Luau API: `game.relationship(tribeA, 'player') -> level`, `game.missions.isBefriended(speciesKey)`
- Value / difficulty: Value medium, difficulty easy.
- Trust: Verified in code for the 0x00c2f690 body. Level numbers are inferred from comparisons and the enum names are not recovered. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPCreatureSpeciesMission::GetRelationship` | 0x00c2e820 | 0x00c2e980 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:564` |
| `SP::cSPTribeToTribeMission::GetRelationship` | 0x00c2f650 | 0x00c2f7b0 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1072` |
| `(unnamed)` | 0x00c2f690 | 0x00c2f7f0 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1082` |

**Evo point rewards for social and combat missions**

- What the game does: `GetRewardValue` returns the stored reward when the mission is already complete (state 5; the first description said 0, which the review corrected). For social missions it returns 0 when the relationship is 5 or 6, otherwise the social evo point reward (0x94) scaled by a reward-level factor; for combat missions it scales the combat reward (0x98); other types return 0.
- What a mod could do: Change how many evo points a mission pays, stop social missions paying at a given relationship, or compute the reward for UI.
- Luau API: `game.missions.rewardFor(missionId)`
- Value / difficulty: Value medium, difficulty easy.
- Trust: Verified in code. The scale function `FUN_00c03440` is not named, so the exact curve is unknown. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPCreatureSpeciesMission::GetRewardValue` | 0x00c2f240 | 0x00c2f3a0 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:891` |

**Species mission record fields**

- What the game does: The species mission record is registered through a REC222 table with fixed field ids and offsets 0x80 to 0xc4: mSpeciesKey 0x540ff31f, mNumBefriended 0x140ff31e, mNumKilled 0x140ff320, mNumToKillForFearful 0x940ff321, mNumToKillForExtinction 0xd40ff322, mNumToImpressForCurious 0xf42532e2, mNumToImpressForFriendly 0x942532e3, mNumToImpressForBestFriends 0x942532e4, mSocialEvoPointReward 0xb4111890, mCombatEvoPointReward 0x54113b0f, mbMiniBoss 0xb52f62df, mFoodChainLevel 0x061dc170, mRelationship 0x943c7a58.
- What a mod could do: Read a mission's targets and rewards, change thresholds and rewards to make a species mission harder or easier, or build a custom mission with the same record shape.
- Luau API: `game.missions.species(id).targets.befriended`, `game.missions.setSpeciesReward(id, 'social', n)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Unchecked. Names come from the dev build table; offsets from the decompiled struct. Writes may not be re-read until the mission refreshes. Check offsets in the game. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPCreatureSpeciesMission::Read` | 0x00c2e6c0 | 0x00c2e820 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:529` |
| `SP::cSPCreatureSpeciesMission::Init` | 0x00c301c0 | 0x00c30320 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1561` |
| `SP::cSPCreatureSpeciesMission::Write` | 0x00c2e660 | 0x00c2e7c0 | exact | `match/synth/serializable_read_xml.cpp` |
| `SP::cSPCreatureSpeciesMission::GetFieldValues` | 0x00c2e740 | 0x00c2e8a0 | exact | `match/slices/s00c2e740/s00c2e740.cpp` |

**Creature mission manager (nest and species missions)**

- What the game does: `cSPCreatureMissionManager` holds one species mission and one nest mission. `SetupNestMissionCard` puts the nest card on the mission panel, `ReleaseNestMission` clears it, and `IsTracked` checks whether an object is the nest mission or tracked by the base manager. The destructor releases both. The review downgraded this: it is class-holder code with no hookable gameplay event.
- What a mod could do: Read or create species and nest missions, or react when the nest mission card shows.
- Luau API: `ribosome.missions.nest()`, `ribosome.on('mission.nestShown', fn)`
- Value / difficulty: Value low, difficulty medium.
- Trust: Name-only. Field names are from the decompile. Review level of the source findings: code, name-only.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00d37ea0 | 0x00d37ea0 | exact | `src/game/SPGonzago/_at_00d30000.cpp:184` |
| `(unnamed)` | 0x00d37ed0 | 0x00d37ed0 | exact | `src/game/SPGonzago/_at_00d30000.cpp:193` |
| `(unnamed)` | 0x00d37ef0 | 0x00d37ef0 | exact | `src/game/SPGonzago/_at_00d30000.cpp:205` |
| `(unnamed)` | 0x00d37f50 | 0x00d37f50 | exact | `src/game/SPGonzago/_at_00d30000.cpp:213` |
| `(unnamed)` | 0x00d38530 | 0x00d38530 | complete-not-exact | `src/game/SPGonzago/_at_00d30000.cpp:316` |

**Brain upgrade (creature level-up) scenario**

- What the game does: The creature level-up scenario maps event numbers 1 to 4 to the triggers `CRG_BrainUpgrade1` to `CRG_BrainUpgrade4` (`EvaluateEvent`). `HasBrainUpgrade` checks the scenario state against a sentinel, and `Evaluate` decides when an upgrade fires.
- What a mod could do: Read brain upgrade progress or trigger a brain upgrade.
- Luau API: `game.creature.brainLevel()`, `ribosome.on('creature.brain_upgrade', fn(level))`
- Value / difficulty: Value medium, difficulty easy.
- Trust: Unchecked. `Evaluate` is a partial match and its gating condition is not fully known. The `HasBrainUpgrade` address comes from a source comment and is not in the batch table. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::cCreatureLevelUpScenario::EvaluateEvent | 0x00d38800 | 0x00d38800 | exact | `src/game/SPGonzago/SPCreatureModeStrategy.cpp:4432` |
| `anonymous namespace'::cCreatureLevelUpScenario::Evaluate | 0x00d41560 | 0x00d41510 | partial | `src/game/SPGonzago/SPCreatureModeStrategy.cpp:6891` |
| `(unnamed)` | 0x00d38880 | 0x00d38880 | exact | `src/game/SPGonzago/SPCreatureModeStrategy.cpp:4446` |

**Tribe mission manager and tribe-to-tribe missions**

- What the game does: The tribe mission manager keeps creature and species mission maps, a tribe-to-tribe mission and a displayed species or tutorial mission, notifies when a new target appears (`NotifyNewTarget`) and builds stat strings (`GetStatString`). A tribe-to-tribe mission reads a relationship against another tribe (political ids from `cGameNounManager::GetPlayerPoliticalID`) and refreshes its mission properties (`RefreshCurrentMissionProps`). It shares the mission base code with species and nest missions.
- What a mod could do: Read the active tribe mission, add cards, react to a new target, or read a tribe-to-tribe relationship.
- Luau API: `game.tribe.mission.current()`, `ribosome.on('tribe.mission.newTarget', fn)`, `game.missions.tribeToTribe(a, b).relationship`
- Value / difficulty: Value medium (tribe manager) and low (tribe-to-tribe), difficulty medium.
- Trust: Both name-only; the map key meanings are not confirmed. Review level of the source findings: name-only.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cSPTribeMissionManager::NotifyNewTarget` | 0x00cd1960 | 0x00cd1ae0 | equivalent | - |
| `SP::cSPTribeMissionManager::GetStatString` | 0x00cd3460 | 0x00cd35e0 | exact | `match/slices/s00cd3460/s00cd3460.cpp` |
| `(unnamed)` | 0x00cd3920 | 0x00cd3aa0 | exact | `src/game/SPGonzago/SPTribeMissionManager.cpp:404` |
| `SP::cSPTribeToTribeMission::RefreshCurrentMissionProps` | 0x00c2fea0 | 0x00c30000 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1418` |
| `SP::cSPTribeToTribeMission::GetRelationship` | 0x00c2f650 | 0x00c2f7b0 | exact | `src/game/SPGonzago/SPCreatureMissions.cpp:1072` |


### Galactic Adventures scenarios and the scenario editor

The adventure play mode: goals, win and lose state, results, placement and the data schema of adventure files. The findings are mostly in the scenario editor and play-mode code, not in the space-stage mission code.

**Scenario play state (paused, won, lost)**

- What the game does: `SetState` keeps `mCurrentPlayModeState` (0 to 6). Entering state 4 is ignored when the old state is 5 or 6. State 4 takes the pause gate 0x04bf38a7. State 5 stops sprinting, silences a pending sound and, from state 3, closes tutorials, restarts the stopwatch and records event 0xd8329acc. State 6 does similar work and, from state 3, 1 (or 0 in non-play types), records 0x789b782e (or 0xf7f59104 when `field_B0` is set); from state 4 it shows the end cinematic. Fields: `mCurrentEndCinematicState`, `mStopwatch`.
- What a mod could do: React when a scenario is won or lost, pause or resume from script, or log the time of each state change.
- Luau API: `ribosome.on('scenario.stateChanged', fn)`, `game.scenario.state()`, `game.scenario.pause(true)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Verified in code (the review corrected which transition is blocked). That states 3, 5 and 6 mean won or lost is inferred from transitions and recorder events. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00f1aae0 | 0x00f1a9c0 | exact | `src/game/SPGonzago/_at_00f10000.cpp:7012` |
| `(unnamed)` | 0x00f1c690 | 0x00f1c570 | equivalent | `src/game/SPGonzago/_at_00f10000.cpp:7897` |

**Scenario results, score and stats**

- What the game does: `RecordResults` writes points (property 0xcf837237) and a level (`FindFirstGE`, property 0x5888ef41) into the player properties. When the level first reaches 10 it awards achievement 0x8b16db09 and posts message 0x07ca274b. It then adds 21 counters from the play summary (goals completed 0x5ff28470, creatures killed 0xfbec5f0c, buildings 0x02e88517, vehicles 0xb77e5335, barrels 0xf27fefd1, befriended 0x76134ba7, collected 0xa55c05aa, talked to 0x547fecc1, defended 0x9d8493b2, deaths 0xdbcffa7d, posse lost 0x384fb43e, damage dealt 0xf469cdc3, damage received 0xad4e4ce0, jetpack 0xceb2889b, sprint 0xc5ff81b3, health regained 0xebed2519, energy 0x42abfeab, plays 0x99a62668, wins 0x0db76cb8, losses 0x59df6558, seconds 0x86a6dced). When finished and the state is 5 it also calls `RecordPlayedAdventure`.
- What a mod could do: Read the score and stats after a scenario ends, award a custom achievement, or add a custom counter.
- Luau API: `ribosome.on('scenario.resultsRecorded', fn)`, `game.scenario.results()`
- Value / difficulty: Value medium, difficulty easy.
- Trust: Verified in code (the review corrected the count to 21). Level thresholds are in data not read. Stat id names follow the call order only. The finished flag parameter makes it easy to hook. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00f16580 | 0x00f16460 | equivalent | `src/game/SPGonzago/_at_00f10000.cpp:5411` |

**Scenario goals**

- What the game does: Goals are a list of `cScenarioPlayModeGoal` records with a type, target id and completed flag (`mCurrentGoalsBegin`, `mCurrentGoalsEnd`, `mGoal.mType`, `mGoal.mTargetID`, `mIsCompleted`). `FUN_00f1a7a0` returns true when an uncompleted goal of a type matches the target's class id. `FUN_00f1a7f0` finds the goal matching a target id and completes it (types 7 and 8 observed). `FUN_00f1a320` finds the posse member matching a type 9 goal. `FUN_00f1a970` reads a time limit from the scenario data for play types 1 and 2.
- What a mod could do: Know which goals remain, check whether a creature or object satisfies a goal, or complete a goal from a mod.
- Luau API: `game.scenario.goals() -> {type, target, completed}`, `game.scenario.completeGoal(i)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Verified in code for the two matching functions. Goal type numbering is partly inferred, and the meaning of type 9 is a guess. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00f1a7a0 | 0x00f1a680 | exact | `src/game/SPGonzago/_at_00f10000.cpp:6869` |
| `(unnamed)` | 0x00f1a7f0 | 0x00f1a6d0 | exact | `src/game/SPGonzago/_at_00f10000.cpp:6884` |
| `(unnamed)` | 0x00f1a320 | 0x00f1a200 | equivalent | `src/game/SPGonzago/_at_00f10000.cpp:6673` |
| `(unnamed)` | 0x00f1a970 | 0x00f1a850 | exact | `src/game/SPGonzago/_at_00f10000.cpp:6958` |

**Scenario progress bars and goal scan**

- What the game does: `Bar::Init` reads its config (`ReadConfig` reads terrain properties by id, including 0xc4331ecc) and subscribes to message ids. `Bar::Scans` walks every creature base, every creature except the active one and the space inventory and gives each to the goal evaluation. The noun vector type ids are 0x00cd7d10, 0x00d3d420, 0x00ae72d0, 0x00ace0f0 and 0x00b5f990.
- What a mod could do: Change the progress bar thresholds from terrain properties, or hook the scan to count custom objects.
- Luau API: `ribosome.on('scenario.progressScan', fn)`, `game.scenario.setProgressTuning(name, v)`
- Value / difficulty: Value low, difficulty medium.
- Trust: Verified in code for `Bar::Init` and the start of `Scans`; `ReadConfig` was not read and the purpose of each property id is not named. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00f1e620 | 0x00f1e500 | exact | `src/game/SPGonzago/_at_00f10000.cpp:8407` |
| `(unnamed)` | 0x00f1e6a0 | 0x00f1e580 | exact | `src/game/SPGonzago/_at_00f10000.cpp:8429` |
| `(unnamed)` | 0x00f1e020 | 0x00f1df00 | equivalent | `src/game/SPGonzago/_at_00f10000.cpp:8283` |
| `(unnamed)` | 0x00f18a00 | 0x00f188e0 | exact | `src/game/SPGonzago/_at_00f10000.cpp:6039` |

**Scenario start, tuning load and tick loop**

- What the game does: The scenario start function (`FUN_00ef25a0`) resets the trigger manager, runs a settings step, sets effects manager mode 8, sets the game time scale to 1.0, increments pause gate 0x04bf38a7 and sets up the scene (`FUN_00ef1ca0`). The init (`FUN_00ef1e00`) calls `SP::LoadCreatureGameplayTuning` with key 0x2980610e and registers scenario sub-objects by class name (tutorials, a YouTube sub-object, edit-mode input and display strategies). The play-mode tick (`FUN_00ef2e90`) skips when the game time manager's pause state has bit 0 set; otherwise it snapshots the noun list (data vector 0x018eb45e), calls virtual slot 0x60 with the frame delta on every noun whose flag at +0x135 is set, then slot 0x04 on every noun. `TickFull` also runs `FUN_00ef2c70` and the species relationship manager before it.
- What a mod could do: Run mod code at the exact point a scenario begins, apply tuning edits right after the creature tuning reloads, or run per-frame logic for every object in scenario play while respecting pause.
- Luau API: `ribosome.on('scenario.start', fn)`, `ribosome.on('scenario.stop', fn)`, `ribosome.on('tuning.creatureLoaded', fn)`, `ribosome.on('scenario.tick', function(ms) end)`, `game.time.pausePush(id)`
- Value / difficulty: Value medium, difficulty easy for start, medium for tuning and tick.
- Trust: All three verified in code. Scenario start and stop are inferred from setup order, not from callers. The pause gate is incremented and never decremented in that function, so the pause effect is a guess. Swapping the tuning key would need a patch. The meaning of flag +0x135 and the two virtual slots is inferred; the callback runs on the game's main thread and must not block. Whether `cScenarioYouTube` is an active feature is unknown. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00ef25a0 | 0x00ef24c0 | exact | `src/game/SPEditors/_at_00ef0000.cpp:4861` |
| `(unnamed)` | 0x00ef1ca0 | 0x00ef1bc0 | exact | `src/game/SPEditors/_at_00ef0000.cpp:4664` |
| `(unnamed)` | 0x00ef1e00 | 0x00ef1d20 | exact | `src/game/SPEditors/_at_00ef0000.cpp:4731` |
| `(unnamed)` | 0x00ef2e90 | 0x00ef2db0 | equivalent | `src/game/SPEditors/_at_00ef0000.cpp:5114` |
| `(unnamed)` | 0x00ef2f70 | 0x00ef2e90 | exact | `src/game/SPEditors/_at_00ef0000.cpp:5140` |
| `(unnamed)` | 0x00ef2f90 | 0x00ef2eb0 | exact | `src/game/SPEditors/_at_00ef0000.cpp:5147` |

**Scenario value tier limit**

- What the game does: `IsScenarioValueWithinLimit` (0x00f0a640) reads a scenario value for an object (`GetScenarioValue` at 0x00f0a5a0, not read). A value of -1 means no value and fails the check; otherwise the tier is value / 1000 - 1 and the object is within the limit when the tier is at or below the simulator's limit field (+0xb8 through the limits struct at +0x78). An object with no definition fails.
- What a mod could do: Find out whether an object fits the scenario's tier limit, warn or block a placement, or apply a mod's own rule.
- Luau API: `ribosome.scenario.withinLimit(obj) -> bool`, `ribosome.on('scenario.limitCheck', fn(obj))`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Verified in code. The +0x78 and +0xb8 offsets are header-derived and unreliable, the value encoding is read from one division, and the limit name is a guess. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00f0a640 | 0x00f0a520 | exact | `src/game/SPEditors/_at_00f00000.cpp:2653` |

**Scenario state counter and coordinates**

- What the game does: `UpdateScenarioState` (0x00f08630) keeps a state integer: from 0 it jumps to 1000, otherwise it increments and, while state % 1000 is 5 or more, calls `AdvanceScenarioState` (0x00f085b0, not read). The stage is state / 1000. `SetScenarioCoordinates` (0x00f088c0) converts a float pair through the object's window (virtual slot 0x31) and sets the position through slot 0x19.
- What a mod could do: Read the current stage from the counter or advance it, or move a placed scenario object to a coordinate.
- Luau API: `ribosome.scenario.stage() -> int`, `ribosome.scenario.setPosition(obj, x, y)`
- Value / difficulty: Value low, difficulty medium.
- Trust: Both verified in code. Stage meaning is inferred from the arithmetic. The coordinate space goes through a window transform and is not plain world space; confirm before use. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00f08630 | 0x00f08510 | exact | `src/game/SPEditors/_at_00f00000.cpp:2628` |
| `(unnamed)` | 0x00f088c0 | 0x00f087a0 | exact | `src/game/SPEditors/_at_00f00000.cpp:2671` |

**Scenario placement and palette**

- What the game does: `UI::AddObject` (0x00f01090) takes no object argument: it starts placement of the object in `this->p10`, checking `F326D0` and posting message 0x078c406b on failure, otherwise entering placement input mode. `DragObjectToSurface` projects the placed object onto the terrain (query mode 2). `UpdatePlacement`, `CommitPlacement`, `ApplyPlacement`, `ApplyPlacementEx`, `SyncPlacement`, `Teardown` and `BuildScene` drive placement. `SimPalette::Launch` reads a resource's type (virtual slot 0x28) and picks a hash by type (0xe34e8a60, 0x6031c03a, 0x7998ce71, default), deciding what a launched palette item becomes.
- What a mod could do: Place objects from a mod, read where an object was dropped, or substitute a different resource when a palette item launches.
- Luau API: `ribosome.scenario.placeObject(kind, x, z)`, `ribosome.on('scenario.objectPlaced', fn(handle, pos))`, `ribosome.on('palette.launch', function(res) end)`
- Value / difficulty: Value medium, difficulty hard for placement, medium for palette launch.
- Trust: Placement verified in code, with the review correcting that `AddObject` does not add an object by itself; class and member names are local stand-ins. Palette launch is name-only and only part of the switch was read. Placement is a hot path and a hook must not allocate per frame. Ribosome already has an editor `partFromPalette` event; palette launch here would be the scenario editor's counterpart. Review level of the source findings: code, name-only.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00f01090 | 0x00f00f70 | exact | `src/game/SPEditors/_at_00f00000.cpp:1330` |
| `(unnamed)` | 0x00f015b0 | 0x00f01490 | equivalent | `src/game/SPEditors/_at_00f00000.cpp:1467` |
| `(unnamed)` | 0x00f00e50 | 0x00f00d30 | exact | `src/game/SPEditors/_at_00f00000.cpp:1255` |
| `(unnamed)` | 0x00f00bd0 | 0x00f00ab0 | equivalent | `src/game/SPEditors/_at_00f00000.cpp:1156` |
| `(unnamed)` | 0x00f00790 | 0x00f00670 | equivalent | `src/game/SPEditors/_at_00f00000.cpp:1020` |
| `(unnamed)` | 0x00f00850 | 0x00f00730 | equivalent | `src/game/SPEditors/_at_00f00000.cpp:1044` |
| `(unnamed)` | 0x00f00610 | 0x00f004f0 | equivalent | `src/game/SPEditors/_at_00f00000.cpp:986` |
| `(unnamed)` | 0x00f00d10 | 0x00f00bf0 | exact | `src/game/SPEditors/_at_00f00000.cpp:1192` |
| `(unnamed)` | 0x00f011b0 | 0x00f01090 | exact | `src/game/SPEditors/_at_00f00000.cpp:1364` |
| `(unnamed)` | 0x00f00f80 | 0x00f00e60 | exact | `src/game/SPEditors/_at_00f00000.cpp:1292` |
| `(unnamed)` | 0x00f02a10 | 0x00f028f0 | equivalent | `src/game/SPEditors/_at_00f00000.cpp:1780` |
| `(unnamed)` | 0x00f02160 | 0x00f02040 | exact | `src/game/SPEditors/_at_00f00000.cpp:1601` |
| `(unnamed)` | 0x00f02670 | 0x00f02550 | exact | `src/game/SPEditors/_at_00f00000.cpp:1712` |
| `(unnamed)` | 0x00ed2600 | 0x00ed2510 | exact | `src/game/SPEditors/_at_00ed0000.cpp:1635` |

**Scenario triggers and editor behaviour UI**

- What the game does: `InputStrategy::ToggleTriggerConfig` reads a trigger resource (type 0x31e56741, group 0x00b1b104) and its property list; with an event id (property 0xb6878619) it sets a global property, takes the listener position from the audio system, logs the event and records a position (properties 0x66ef9aba, 0xe4dd1818, 0x0cd928a9). `cScenarioEditModeBehaviorUI::HandleUIMessage` handles behaviour selection; helper functions handle value and image updates and creature-field setters. `FUN_00ed8950` applies an effect to every noun belonging to an id. `FUN_00ed9040` returns the component of the noun of a class id nearest to a position; `FUN_00ed9150` fills an output from two positions and a float.
- What a mod could do: Learn which trigger was toggled and where the listener was, react to behaviour selection, apply an effect to every object of a kind, or find the nearest object of a scenario class.
- Luau API: `ribosome.on('scenario.trigger.toggled', fn)`, `ribosome.on('scenario.behaviour.select', fn)`, `game.objects.byId(id):applyEffect(effect)`, `game.scenario.tutorial(i).targetPosition()`
- Value / difficulty: Value medium for triggers and behaviour, low for the effect and nearest-object helpers; difficulty medium.
- Trust: Trigger, behaviour and effect findings are name-only (behaviour helper names are placeholders and the effect id meaning was not traced). The nearest-object function was read in code and does not compute a tutorial step target, as the first description claimed. Review level of the source findings: code, name-only.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00edab50 | 0x00edaa50 | exact | `match/slices/s00ed9f10/s00ed9f10.cpp` |
| `(unnamed)` | 0x00edae80 | 0x00edad80 | exact | `match/slices/s00ed9f10/s00ed9f10.cpp` |
| `(unnamed)` | 0x00ed9f10 | 0x00ed9e10 | partial | `src/game/SPEditors/_at_00ed0000.cpp:3158` |
| `(unnamed)` | 0x00ee4390 | 0x00ee4290 | equivalent | `src/game/SPEditors/_at_00ee0000.cpp:4307` |
| `(unnamed)` | 0x00ee3540 | 0x00ee3440 | exact | `src/game/SPEditors/_at_00ee0000.cpp:3920` |
| `(unnamed)` | 0x00ee3940 | 0x00ee3840 | exact | `src/game/SPEditors/_at_00ee0000.cpp:4074` |
| `(unnamed)` | 0x00ee3f60 | 0x00ee3e60 | exact | `src/game/SPEditors/_at_00ee0000.cpp:4221` |
| `(unnamed)` | 0x00ed8950 | 0x00ed8850 | exact | `src/game/SPEditors/_at_00ed0000.cpp:2772` |
| `(unnamed)` | 0x00ed9040 | 0x00ed8f40 | exact | `src/game/SPEditors/_at_00ed0000.cpp:2799` |
| `(unnamed)` | 0x00ed9150 | 0x00ed9050 | equivalent | `src/game/SPEditors/_at_00ed0000.cpp:2836` |

**Scenario editor enter and leave, and editor input** (Ribosome already has this in part)

- What the game does: `FUN_00ef0a70` (enter) increments an enter count, runs input setup, activates the panel, refreshes tooltips and resets input; `FUN_00ef0c80` (leave) tears them down; `FUN_00ef0b80` resets input, cursor and focus. `FUN_00ef16a0` receives key-down events only while the game mode is 4 (scenario), passes them to the input state, then the game input manager, then the verb tray (keys 0x10 to 0x12); keys 0x48 (H), 0x42 (B) and 0xbf open a tooltip when a target is set. Other functions route mouse, wheel and focus.
- What a mod could do: Run mod code when the player enters or leaves the scenario editor, restore cursor or input state, bind scenario-only hotkeys, and avoid keys the game already uses.
- Luau API: `ribosome.on('editor.enter', 'scenario', fn)`, `ribosome.hotkey(key, fn, {mode='scenario'})`
- Value / difficulty: Value low, difficulty easy.
- Trust: Verified in code. Overlaps with existing Ribosome editor enter and leave events and hotkeys; the new part is the scenario-specific entry point and a mode gate. The key name mapping is inferred from the code. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00ef0a70 | 0x00ef0990 | exact | `src/game/SPEditors/_at_00ef0000.cpp:3912` |
| `(unnamed)` | 0x00ef0c80 | 0x00ef0ba0 | exact | `src/game/SPEditors/_at_00ef0000.cpp:3969` |
| `(unnamed)` | 0x00ef0b80 | 0x00ef0aa0 | exact | `src/game/SPEditors/_at_00ef0000.cpp:3941` |
| `(unnamed)` | 0x00ef02f0 | 0x00ef0210 | equivalent | `src/game/SPEditors/_at_00ef0000.cpp:3699` |
| `(unnamed)` | 0x00ef0400 | 0x00ef0320 | exact | `src/game/SPEditors/_at_00ef0000.cpp:3745` |
| `(unnamed)` | 0x00ef16a0 | 0x00ef15c0 | exact | `src/game/SPEditors/_at_00ef0000.cpp:4448` |
| `(unnamed)` | 0x00ef0670 | 0x00ef0590 | exact | `src/game/SPEditors/_at_00ef0000.cpp:3812` |
| `(unnamed)` | 0x00ef0730 | 0x00ef0650 | exact | `src/game/SPEditors/_at_00ef0000.cpp:3827` |
| `(unnamed)` | 0x00ef0900 | 0x00ef0820 | exact | `src/game/SPEditors/_at_00ef0000.cpp:3879` |
| `(unnamed)` | 0x00ef09f0 | 0x00ef0910 | exact | `src/game/SPEditors/_at_00ef0000.cpp:3902` |
| `(unnamed)` | 0x00ef07d0 | 0x00ef06f0 | exact | `src/game/SPEditors/_at_00ef0000.cpp:3842` |

**Scenario planet loading**

- What the game does: `PlanetFlow::AdvanceStage` runs a four-stage machine each frame. Stage 0 waits until a counter reaches a tuning-controlled threshold (or 30 ticks), reading a flag from the scenario node (key 0x07eaf739), then fills pending data and updates transforms. Stage 1 waits while an object reports busy. Stage 2 waits until a check passes and rebuilds the global noun cache. Stage 3 rebuilds models, resets input, sends a completion call to the scenario node and shows or hides the cursor. `RebuildModels` (0x00ef26c0) runs only in scene mode 2 with bool property 0x050caab1 set.
- What a mod could do: Know when a scenario's planet has finished loading, to place mod objects or start a camera after the planet is ready.
- Luau API: `ribosome.on('scenario.planetReady', fn)`
- Value / difficulty: Value low, difficulty medium.
- Trust: Name-only. Stage meanings are inferred from calls and the flag 0x07eaf739 is not confirmed. Review level of the source findings: name-only.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00ef2a10 | 0x00ef2930 | exact | `src/game/SPEditors/_at_00ef0000.cpp:5001` |
| `(unnamed)` | 0x00ef26c0 | 0x00ef25e0 | exact | `src/game/SPEditors/_at_00ef0000.cpp:4879` |
| `(unnamed)` | 0x00ef2940 | 0x00ef2860 | exact | `src/game/SPEditors/_at_00ef0000.cpp:4972` |
| `(unnamed)` | 0x00ef0220 | 0x00ef0140 | exact | `src/game/SPEditors/_at_00ef0000.cpp:3657` |
| `(unnamed)` | 0x00ef02a0 | 0x00ef01c0 | exact | `src/game/SPEditors/_at_00ef0000.cpp:3680` |

**Scenario and Galactic Adventures attribute schema**

- What the game does: The init functions build the attribute tables that scenario files are read and written with. `InitScenarioClassActAttributes` defines fields including teamBehavior, stanceBehavior, pickupBehavior, giveBehavior, movementBehavior, awareness, damageMultiplier (0x07cc8d8a), speedMultiplier (0x07cc8d8f), health, healthMultiplier (0x07cf7330), damageTuning, radiusTuning, jumpTuning, spawnDelay_, invulnerable (0x075f7aa0), isDead, visible, dialogs_chatter, dialogs_inspect and customBehavior. The mode UI and resource table add avatarPosition, avatarHealthMultiplier, avatarIsInvulnerable, avatarScale, initialPosseMembers, numAllowedPosseMembers, classes, acts, markers, winText (0x07102e70), loseText (0x07102e71), introText, bIsMission, mAvatarAsset, cameraTarget and cameraDistance. Further tables define class fields (type, targetClassIndex, requiredCount, visibility, dialog, flags), simulator fields (acts, castName, mAsset, isDeepEditEnabled, gameplayObjectGfxOverrideAsset), patrol fields (wanderRadius 0x076dc170, patrolPath, patrolStyle), sensor tags and server ids.
- What a mod could do: Know every field a scenario class or resource can carry, read or write them at runtime, or build scenario data from a script.
- Luau API: `game.scenario.attr(obj, 'damageMultiplier')`, `game.scenario.setAttr(obj, 'healthMultiplier', 2)`
- Value / difficulty: Value medium, difficulty hard.
- Trust: Verified in code for `InitScenarioClassActAttributes` (names and offsets exist as stated). Reading or writing at runtime is not demonstrated, and the read and write functions differ per group. The addresses are not in the batch table and come from source comments (the table below lists the seven init functions at identical Spore and Galactic Adventures addresses). How the game applies each field in play was not verified. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x0138a710 | 0x0138a710 | exact | `src/game/SPGonzago/_at_01380000.cpp:554` |
| `(unnamed)` | 0x0138b190 | 0x0138b190 | exact | `src/game/SPGonzago/_at_01380000.cpp:584` |
| `(unnamed)` | 0x0138b560 | 0x0138b560 | exact | `src/game/SPGonzago/_at_01380000.cpp:596` |
| `(unnamed)` | 0x0138be20 | 0x0138be20 | exact | `src/game/SPGonzago/_at_01380000.cpp:778` |
| `(unnamed)` | 0x0138a400 | 0x0138a400 | exact | `src/game/SPGonzago/_at_01380000.cpp:541` |
| `(unnamed)` | 0x0138a250 | 0x0138a250 | exact | `src/game/SPGonzago/_at_01380000.cpp:532` |
| `(unnamed)` | 0x0138bc70 | 0x0138bc70 | exact | `src/game/SPGonzago/_at_01380000.cpp:716` |

**Scenario save and load**

- What the game does: `cGameEditModeStrategy::LoadScenario` clears the scenario's current noun (slot +0x1a4) through the noun manager, then loads. `SaveScenario` returns 0 and does nothing: the save path is not implemented in this build. The edit-mode `HandleSimulationUpdate` walks the game-data vector (key 0x036be27e) each tick.
- What a mod could do: Load a scenario from a script. Saving would need a new implementation.
- Luau API: `ribosome.editor.loadScenario(path)`
- Value / difficulty: Value medium, difficulty hard.
- Trust: Unchecked. `SaveScenario` is a partial match; that it returns 0 is the code as decompiled, which looks unfinished. Review level of the source findings: unchecked.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `SP::cGameEditModeStrategy::LoadScenario` | 0x00b931c0 | 0x00b93310 | equivalent | `src/game/SPGonzago/SPGameEditModeStrategy.cpp:518` |
| `SP::cGameEditModeStrategy::SaveScenario` | 0x00d1cb00 | 0x00d1cb00 | partial | `src/game/SPGonzago/SPGameEditModeStrategy.cpp:852` |
| `SP::cGameEditModeStrategy::HandleSimulationUpdate` | 0x00d1cdf0 | 0x00d1cdf0 | equivalent | `src/game/SPGonzago/SPGameEditModeStrategy.cpp:858` |

**Scenario unlock and reward screens**

- What the game does: `cScenarioUnlockItemUI::Init` builds a palette item for an unlock with a window and a shutdown counterpart. The reward UI handles messages (`FUN_00f13330`, the handler at 0x00f133d0) and runs a reward step (`FUN_00f139f0`). `PaletteScreen::FUN_00f12de0` refreshes the palette screen.
- What a mod could do: Show a custom reward or unlock screen, or react when an unlock item is shown.
- Luau API: `ribosome.on('ui.unlockShown', fn)`
- Value / difficulty: Value medium, difficulty medium.
- Trust: Name-only. Only the flow was read, not layout or content. Review level of the source findings: name-only.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00f12140 | 0x00f12020 | exact | `src/game/SPGonzago/_at_00f10000.cpp:3664` |
| `(unnamed)` | 0x00f139f0 | 0x00f138d0 | exact | `src/game/SPGonzago/_at_00f10000.cpp:4494` |
| `(unnamed)` | 0x00f12de0 | 0x00f12cc0 | exact | `src/game/SPGonzago/_at_00f10000.cpp:4082` |

**Galaxy game entry for Galactic Adventures**

- What the game does: `cGalaxyGameEntryImpl::SetGameToEnter` is a message handler. For message 0x04b719d4 it takes a planet pointer from arg+8, loads it with `TerrainMgr::Fn1` and places it in the model world. Message 0x01a0219e dispatches on arg+8 (3 or 4) to virtual slots 0x54 or 0x58. Message 0x030c11c7 builds a local message with id 0x3047cb34 but does not post it as decompiled; the 0x3047cb34 branch reads three fields and discards them.
- What a mod could do: Intercept or change how a Galactic Adventures entry is set up, for example to load a custom planet before a game starts.
- Luau API: `ribosome.on('galaxy.enterGame', fn)`, `ribosome.postMessage(0x4b719d4, planetRef)`
- Value / difficulty: Value low, difficulty hard.
- Trust: Verified in code, with the review noting the value was overstated: only 0x04b719d4 and 0x01a0219e do anything. Message names are unknown and some arg fields are only partly understood. Both listed functions are equivalent, not exact. Review level of the source findings: code.

| Function | Spore | Galactic Adventures | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b36690 | 0x00b367a0 | equivalent | `src/game/SPGonzago/_at_00b30000.cpp:1589` |
| `(unnamed)` | 0x00b36820 | 0x00b36930 | equivalent | `src/game/SPGonzago/_at_00b30000.cpp:1638` |

### Not useful for mods

- Nest missions (claim or hold a nest): The cited Init (00c30100) just stores an id and loads property 0x5267de50; it is the same generic setup as the tutorial mission, so the 'nest mission' reading is not supported. Low value anyway.
- Mission hash table and misc helpers: Container helpers (hash erase/insert); nothing a modder can use.
- Player trait progress base: Self-declared duplicate of another finding; no content of its own.
- Mission card selection: Trivial UI list getter; no modding use.
- Debug and unfinished paths in the mission code: Only an empty stub body (OnArtifactScanned); nothing to hook or change.
- Mission lists by planet and empire: merged into 'Find active missions by planet, empire, id or target'.
- Delivery read-outs for a UI or script: merged into 'Multi-delivery item and buyer flow'.
- Asset browser item glue and object launch: asset browser glue, nothing usable.
- Scenario behaviour UI helpers: UI helper glue, nothing concrete.
- Scenario display strategy: UI glue only.
- Palette categories and item updates: palette UI glue, vague; the existing editor palette events cover it.
- Script UI helpers: script UI helper plumbing.
- Scenario script UI and acts bar: acts bar UI glue.
- Tutorial teardown: tutorial UI teardown, no mod use.
- Tutorial panel refresh: tutorial panel refresh, vague.
- Math and vector helpers used by placement: math helpers, finding itself says plumbing.
- Scenario-mode message filter for four reserved ids: reserved message filter, no mod use.
- Player inventory read for the editor: FUN_00ef84b0 is a bool check against an allocator, not an inventory read; claim wrong.
- Secondary per-frame noun pass with a float delta: unclear secondary noun pass, not checked.
- Scenario action cost table and action dispatch: cost table, finding says little use.
- Eradicate, find-aliens and fetch missions: description does not match code (first function reads a property key, second finds nearest vector).
- Raid and plunder events: only constructors, vague.
- Use-tool and war mission constructors: constructors, vague.

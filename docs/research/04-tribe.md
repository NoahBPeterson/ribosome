## Tribe stage

The tribe stage is the second stage of Spore. The player leads a tribe of peons around one planet region, with a hut, a chieftain, tools, food, tribe-to-tribe relations and a set of NPC tribes that raid, steal, gift and trade. Almost all of this runs in the tribe mode code (SPTribe, the tribe behaviour trees, the planner and the citizen behaviour functions), and much of it is driven by property lists and formula resources that load at start.

A mod could read tribe state (population, food, tools, chieftain, relationships), react to events such as a citizen dying or a hut being hit, change tuning that sets how strong and how fast tribes are, and trigger behaviour such as tribe-wide stimuli or new peons. Several findings are tuning loaders, where the cheapest route is replacing property data and not hooking code.

Every finding below carries a value and difficulty rating from the first pass and a trust note from the review. Of 91 findings, 26 were verified against code and 65 were not checked beyond the first pass. Nothing was tested in the running game. Offsets and tool or ability numbers are the game's own values and need checking in the game before use. Function names in tables are the dev name where one is known, else the source name.

### Best first

- **Tribe tuning data (cTribeTuningData::Init): combat, chieftain, movement, social, food, population, speed**: The tribe tuning loader names chieftain, speed, food, baby growth and eating values in one place; high value and easy.
- **Tribe mode init, registration and loading hooks**: Tribe mode init, load and registration functions are likely hook points for 'tribe stage started' and 'tribe loaded' events (not checked in code).
- **Citizen death handler (tribe side)**: The citizen death handler is a single, code-verified hook for 'a tribe member died'.
- **Create, add and remove tribe members (peons)**: Creating, adding and removing peons is code-verified and lets a script spawn or remove tribe members.
- **Tribe hut hit and destruction**: Hut hits are code-verified (damage times 20 in space mode, hit event 0x0530cf04), which allows changing hut toughness and reacting to hut attacks.
- **Tribe tool damage, hits and repair**: Tool hits and destruction are code-verified, with hit events 0x0530cf04 and 0x0530cf05 and tuning keys confirmed.
- **Broadcast a stimulus to every tribe member's behaviour tree**: One broadcast function sends a stimulus to every tribe member, so a script could make a whole tribe flee, panic or celebrate.
- **Ability gating by tool ownership and nearby tool object**: Ability gating by owned tool is code-verified and is the place to add or change what tools unlock.
- **Tribe plan configuration (tuning per plan)**: Per-plan tuning (check time, population and relationship limits, tools, adults) is code-verified and changes how often tribes raid, steal, gift and hunt.
- **Badge (achievement) system**: The badge manager can be driven (unlock, status, track), though a requirement check is an empty stub in the source (not checked in code).

### Mode lifecycle, tutorial pacing and creating tribes

These findings cover the start and end of tribe mode, the phase timer that paces the tribe stage, how tribes are placed and created, and the NPC tribe controller.

**Tribe mode init, registration and loading hooks (Ribosome already has this, in part)**

- What the game does: Init and RegisterTribe set up the tribe-mode controller and register the player tribe; ContinueLoading finishes a load; RegisterSimulatorsAndObjects creates the tribe simulator singletons and UnregisterTribeSimulators tears them down; RegisterAppMode_SPcTribeModeStrategy (synth) registers the app mode. Pre/post game-mode transition functions run around mode changes.
- What a mod could do: React when the tribe stage starts or ends; read the registered tribe; run code after a tribe game is loaded.
- Suggested Luau API: `ribosome.on('app.mode.enter', fn) filtered to tribe mode; ribosome.on('tribe.registered', fn)`
- Access: hook, event. Value / difficulty: high / medium.
- Trust: not checked in code by the review (taken from the first pass). Read from code only; not tried in game. Transition timing relative to load is not verified.
- Review note: Not opened; kept as given.
- Ribosome: Ribosome already has app mode and stage change events, so entering the tribe stage can already be detected. The extra hooks here (registration, load completion) are new.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeModeStrategy::Init | 0x00cd4c70 | 0x00cd4df0 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:5229 |
| SP::cTribeModeStrategy::RegisterTribe | 0x00cd4d90 | 0x00cd4f10 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:5272 |
| SP::cTribeModeStrategy::ContinueLoading | 0x00cd5f70 | 0x00cd60f0 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:5839 |
| SP::cTribeModeStrategy::RegisterSimulatorsAndObjects | 0x00cdbb10 | 0x00cdbc90 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:7508 |
| SP::cTribeModeStrategy::UnregisterTribeSimulators | 0x00cdba90 | 0x00cdbc10 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:7481 |
| RegisterAppMode_SPcTribeModeStrategy | 0x00cdb360 | 0x00cdb4e0 | exact | match/synth/eastl_new_then_vcall_register.cpp |
| SP::cTribeModeStrategy::PreGameModeTransition | 0x00cdd500 | 0x00cdd680 | equivalent | src/game/SPGonzago/SPTribeModeStrategy.cpp:7819 |
| SP::cTribeModeStrategy::PostGameModeTransition | 0x00cdec80 | 0x00cdee00 | equivalent | src/game/SPGonzago/SPTribeModeStrategy.cpp:8447 |
| SP::cTribeModeStrategy::StartCvgTransitionCinematic | 0x00cdcf70 | 0x00cdd0f0 | complete-not-exact | - |

**NPC tribe mode and timer switching**

- What the game does: OnTick runs each frame unless the trigger manager is in mode 1 or 2 or the game timer is paused. It decreases a global scale by dt and, when it goes below zero, checks the tribe count index (0 to 4). Index 0 starts two timers (mTimer10 and mTimer30) with limits from properties (default kDefaultFeedbackTimerLimit) and sets the active mode to 0 and posts tutorial mission 0xdcdf2f2f when a terrain key or a config flag allows it. Index 1 compares a tool price (property 0x4c87e711, default 100) with the tool price and leaves the mode alone or sets it to 0. Indexes 2 and 3 set the mode to 0. Index 4 sets the mode to 0 once there are at least three entries in a list.
- What a mod could do: Change how fast the tribe phase ends, change tutorial triggers, or read which step of the tribe phase the player is on.
- Suggested Luau API: `game.tribes.setPhase(n); ribosome.on('tribe.phaseChanged', fn)`
- Access: tuning, write-field, event, call. Value / difficulty: medium / medium.
- Trust: verified in code by the review. Code read only, not tested in game. OnTick is marked complete-not-exact in the batch, and the index-to-phase mapping is inferred from the switch.
- Review note: Read OnTick. Switch logic matches. Note the case-0 booleans are inverted-looking (timer10 true while elapsed < limit, timer30 true once elapsed > limit); it only fires the tutorial mode switch. It is mostly tutorial pacing, so value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cNpcTribeController::OnTick | 0x00cc6910 | 0x00cc6a90 | complete-not-exact | src/game/SPGonzago/SPNpcTribeController.cpp:1889 |
| - | 0x00cc6fc0 | 0x00cc7140 | exact | match/slices/s00cc6f50/s00cc6f50.cpp |

**NPC tribe spawn near a herd (growth sim)**

- What the game does: DoTribeGrowthSim sets the tribe scale to 1. It loads the tribe list and a per-tribe table of two words from a property (mTribePropId); it returns if the table is too short or the resource is still loading. It picks the herd of kind 0x57f09e5e nearest the player, creates a tribe there (CreateTribe) with the table's values (species record, two numbers), validates its herd locations, and sets its growth parameter. If this is the first tribe and the tribe UI exists, it posts feedback 0xd82d8a26, plays an action, and fires the trigger TRG_PRE_FirstTribeAppears. It then removes the herd noun, removes nearby nouns inside the tribe radius, and hands the rest to FUN_00cd4770 with the tribe, and calls planet model functions (FUN_00b83c40, FUN_00b81020) around the tribe (purpose not traced).
- What a mod could do: Change which species the first and later tribes use, change the spawn herd kind, react to the first tribe appearing, or change the radius that clears nearby nouns.
- Suggested Luau API: `ribosome.on('tribe.spawned', fn); game.tribes.spawnNear(herd)`
- Access: tuning, event, write-field, call, message. Value / difficulty: high / medium.
- Trust: verified in code by the review. Code read only, not tested in game. The meaning of the three default floats is inferred from the planet effect calls. The table layout is inferred from the index arithmetic.
- Review note: Read DoTribeGrowthSim neighbourhood and OnTick; kept. Table layout still inferred.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cNpcTribeController::DoTribeGrowthSim | 0x00cc62c0 | 0x00cc6440 | equivalent | src/game/SPGonzago/SPNpcTribeController.cpp:1742 |
| - | 0x00cc5f80 | 0x00cc6100 | exact | src/game/SPGonzago/SPNpcTribeController.cpp:1613 |
| SP::ValidateHerdLocationsForTribe | 0x00cc5850 | 0x00cc59d0 | partial | src/game/SPGonzago/SPNpcTribeController.cpp:1412 |
| - | 0x00cc5fe0 | 0x00cc6160 | complete-not-exact | src/game/SPGonzago/SPNpcTribeController.cpp:1628 |

**Tribe spawns placed near water with spacing and slope limits**

- What the game does: FUN_00b9bed0 places tribe spawns on a planet. It reads num_tribes_near_water, min_dist_to_neighbor_tribe, max_dist_to_neighbor_tribe and max_tribe_location_slope from the Arithmetica program, then tries up to 500 random points per tribe, testing validity, slope and distance to other tribes (FUN_00b94420 or FUN_00b94670). Spawns that never find a valid point are removed.
- What a mod could do: Change how many tribes spawn near water, how far apart they sit, or how steep a tribe site may be, for custom planet layouts.
- Suggested Luau API: `game.planet.placeTribes({nearWater = 3, minDist = 40}) or a hook on the placement step`
- Access: tuning, call. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Trial count (500) and the fallback rules are read from code; the real effect on layouts was not seen in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00b9bed0 | 0x00b9c020 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:4914 |

**Create the player tribe and other tribes**

- What the game does: CreatePlayerTribe makes a tribe noun, attaches it to the noun manager, sets its empire to the player empire, sets its species profile (or the avatar profile if none is passed), and places it at a position. CreateTribe (slice-backed) and CreateTribeForSPG (partial) make tribes for planets and the SPG path.
- What a mod could do: Spawn an extra tribe for a planet; set its species or empire; create an AI tribe for a planet.
- Suggested Luau API: `game.createTribe(planet, species, empire)`
- Access: call. Value / difficulty: high / hard.
- Trust: verified in code by the review. CreateTribeForSPG is partial. Tribe placement math not fully read. Not tested.
- Review note: Read CreatePlayerTribe. Matches; also calls PromoteChieftain(0), InitDomesticatedAnimalsHerd and SetupTotemPole, and moves the hut.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CreatePlayerTribe | 0x00c99dc0 | 0x00c99f50 | equivalent | src/game/SPGonzago/SPTribe.cpp:7750 |
| SP::CreateTribe | 0x00c93160 | 0x00c932f0 | exact | match/slices/s00c93160/s00c93160.cpp |
| SP::CreateTribeForSPG | 0x00c932a0 | 0x00c93430 | partial | - |

**NPC tribe controller singleton**

- What the game does: cGonzagoSimulatorSingletonT<cNpcTribeController>::Instance returns the global NPC tribe controller, created lazily with a new call. This is the entry point to the NPC tribes (the non-player tribes the game runs).
- What a mod could do: Get the NPC tribe controller from a script; list NPC tribes; read their state.
- Suggested Luau API: `game.npcTribes.all()`
- Access: call, read-field. Value / difficulty: medium / easy.
- Trust: not checked in code by the review (taken from the first pass). Only the accessor is read; the controller's own members are not in this batch.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGonzagoSimulatorSingletonT<SP::cNpcTribeController>::Instance | 0x00cc8b10 | 0x00cc8c90 | exact | match/synth/singleton_lazy_new_eastl.cpp |

**Tribe reset and resource keys**

- What the game does: cNpcTribeController::Reset clears the tribe controller. CollectResourceKeys gathers the resource keys the tribe needs so they can be loaded. cWorldMapReset resets the planet model for the world map. ValidateAllTribes runs herd-location validation for every tribe. GetStatString (in the match slice) provides stat text.
- What a mod could do: Force a tribe reset for a test, list the resources a tribe needs, or hook the world map reset.
- Suggested Luau API: `game.tribes.reset()`
- Access: call, hook. Value / difficulty: low / easy.
- Trust: not checked in code by the review (taken from the first pass). Code read only, not tested in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00cc5b50 | 0x00cc5cd0 | exact | src/game/SPGonzago/SPNpcTribeController.cpp:1509 |
| - | 0x00cc5bc0 | 0x00cc5d40 | exact | src/game/SPGonzago/SPNpcTribeController.cpp:1519 |
| - | 0x00cc5290 | 0x00cc5410 | exact | src/game/SPGonzago/SPNpcTribeController.cpp:1297 |
| - | 0x00cc5f80 | 0x00cc6100 | exact | src/game/SPGonzago/SPNpcTribeController.cpp:1613 |
| SP::cNpcTribeController::GetStatString | 0x00cc6f50 | 0x00cc70d0 | exact | match/slices/s00cc6f50/s00cc6f50.cpp |

**Tribe growth gating**

- What the game does: GrowthState::ShouldGrow returns true at once when the trigger manager mode is 1 or 2. Otherwise, if the growth flags b48 or b49 are set, it asks the player tribe for its stage and returns true only while the stage is below 2; once the stage reaches 2 it clears both flags. With neither flag set it returns false.
- What a mod could do: Know when a tribe is allowed to grow, or force growth from script by setting the trigger mode.
- Suggested Luau API: `game.tribe.canGrow() ; game.tribe.setGrowthMode(n)`
- Access: read-field, write-field, call. Value / difficulty: low / medium.
- Trust: verified in code by the review. The mode 1 and 2 meaning is inferred. Not tested in game.
- Review note: Read ShouldGrow. Logic matches, but it fetches the player tribe through SP_SpaceGameGet and compares GetStage() < 2, so it may be a space-stage growth flag rather than tribe growth. Value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00fe8990 | 0x00fe8820 | equivalent | src/game/SPGonzago/_at_00fe0000.cpp:1594 |

**Robo (AI-run) tribes**

- What the game does: UpdateRoboTribeness turns a tribe into a robo tribe unless the current game mode is in the 0x1654c01 to 0x1654c02 range (an editor or special mode). It records the current member count as mRoboPopulationCount and sets the robo flag mbRoboTribe. A robo tribe creates no citizen objects unless it is visualized (mbVisualized).
- What a mod could do: Make a tribe an AI-only tribe that exists without visible peons; read the robo population count.
- Suggested Luau API: `game.tribe.setRobo(true)`
- Access: read-field, write-field, call. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Mode range values are not named. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::UpdateRoboTribeness | 0x00c8fbb0 | 0x00c8fd40 | exact | src/game/SPGonzago/SPTribe.cpp:4915 |
| SP::cTribe::~cTribe | 0x00c97de0 | 0x00c97f70 | equivalent | src/game/SPGonzago/SPTribe.cpp:7344 |

**Food tutorial trigger**

- What the game does: CheckFoodTutorialComplete, on the player tribe only, reads the tribe's food amount and compares it to a tutorial tool price (looked up by key 0xb79e0065 with index 0x28). If food is at least that price and the tribe-mode terrain does not already have the event key 0x14363974, it signals the tribe event 0x14363974 to the mode strategy.
- What a mod could do: Hook when the food tutorial completes; change the food threshold by reading the tutorial price table; trigger the same tutorial signal from a mod.
- Suggested Luau API: `ribosome.on('tribe.tutorial.food_complete', fn)`
- Access: call, event, message. Value / difficulty: low / easy.
- Trust: not checked in code by the review (taken from the first pass). Food amount source (vA4) not fully named. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::CheckFoodTutorialComplete | 0x00c91970 | 0x00c91b00 | exact | src/game/SPGonzago/SPTribe.cpp:5494 |

**Tribe snapshot and defaults**

- What the game does: The tribe data type has three constructors: from a live tribe (copies political ID, position, adult population, food), from explicit population and food (political ID from the current empire), and a default one using the default position.
- What a mod could do: Read a tribe's population and food, or create tribe records with given numbers.
- Suggested Luau API: `game.tribe(id).population() ; game.tribe.create(pop, food)`
- Access: read-field, write-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Tribe-level logic is not in this file. Not tried in the game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeData::cTribeData | 0x00ff0610 | 0x00ff04c0 | exact | src/game/SPGonzago/SPPlanetSim.cpp:2299 |
| SP::cTribeData::cTribeData | 0x00ff06a0 | 0x00ff0550 | exact | src/game/SPGonzago/SPPlanetSim.cpp:2316 |
| SP::cTribeData::cTribeData | 0x00ff0700 | 0x00ff05b0 | exact | src/game/SPGonzago/SPPlanetSim.cpp:2328 |

### Tuning data, archetypes, formulas and tables

These are values the game loads from property lists or formula resources. A mod that ships replacement data may reach many of them without hooking code. Several load once at start, so changes may need a restart.

**Tribe tuning data (cTribeTuningData::Init): combat, chieftain, movement, social, food, population, speed**

- What the game does: The same loader reads chieftain scale, damage, health, defend distances and respawn time; jump and glide limits; hover/jump/attack/combat/target-check intervals; fishing, foraging and sprint-catchup distances; tool reaction time; domestication cap; minimap zoom; camera return timing; ballistic camera distance; score contributions for tools, creatures, accessories and the chieftain; social score thresholds and improvement; relationship badness caps; and tree smack yields. It also reads: cTribeTuningData::Init reads the tribe tuning property list. Fields include newTribeFood (0x0375418a), tribeMaxFood (0xb565559b), tribePopulationStart (0x01ba3d4f), tribeSpeed1-4 (0x01fb1887-8a), tribeGotoWaitTime (0x02ae25ab), timeBeforeBabyGrowsUp (0x70adc7c2), babyGrowthBoost (0x70adc7c3), eatFoodPerSecond (0x284e0a58), eatHungerBoostPerFood (0x520d1066), eatHealthBoostPerFood (0xe7523441), carry bundle maxima (0x04ee9169 and per-food 0x6933849b, 0x17258636, 0xdbe20fa1, 0xa818aa65), giftFoodAmount (0xfd444753), sizeLimits (0xaee4eaa6), tribeCreatureScaleMultiplier (0xf463852c).
- What a mod could do: Tune tribe combat and chieftain strength, movement limits, the social system and score without touching code.
- Suggested Luau API: `tribe.tuning.get(key) ; ribosome.tuning.setOnLoad(...)`
- Access: tuning. Value / difficulty: high / easy.
- Trust: verified in code by the review. Key-to-meaning comes from the property name comments in the loader (names from the original build). Several fields (mTuning0e8..174) have no name and are not described. Not tried in game.
- Review note: Read cTribeTuningData::Init; keys confirmed (chieftain, movement, score, social, repair, health, newTribeFood, speed1-4, babyGrowth). Merged with 'food, population and speed' (same function 00ce6af0). Values load at init, so mod via property override.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeTuningData::Init | 0x00ce6af0 | 0x00ce6c70 | equivalent | src/game/SPGonzago/SPTribeTuningData.cpp:330 |

**Tribe archetype data loaded from property groups**

- What the game does: LoadTribeArchetypeData reads three property groups (IDs 0xab83a874, 0x27adfe33, 0xf29db649), each up to 32 slots, and fills gTribeArchetypes with a property-list reference and several u32 fields (for example 0x2857b21e and 0x80fe0f1b). Slots are keyed by a property 0x64aaf64e of type 10. It runs once and sets gTribeArchetypesLoaded.
- What a mod could do: Add or edit tribe archetypes (population, food, ability presets) by adding property lists in these groups; read archetype values for a given tribe.
- Suggested Luau API: `game.tribe.archetype(i) returns a table; mods ship property lists in these groups`
- Access: tuning, read-field. Value / difficulty: high / medium.
- Trust: verified in code by the review. Only part of the loader is read; other LoadU32 fields are not named. Loader runs once, so changes need a restart unless a reload path exists (not checked). Not tested.
- Review note: Read start of LoadTribeArchetypeData: group ids and 32-slot arrays confirmed. The 0x550 offset comes from the field name mPopSlot_550 in the code, not a header; unverified against raw code.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::LoadTribeArchetypeData | 0x00c97220 | 0x00c973b0 | exact | src/game/SPGonzago/SPTribe.cpp:7076 |
| SP::cTribe::GetTribeArchetypeData | 0x00c8ea70 | 0x00c8ec00 | exact | src/game/SPGonzago/SPTribe.cpp:4322 |

**Tribe population cap per terrain and slot**

- What the game does: cTribe::GetMaxPopulation returns a per-terrain table value for the tribe's population slot (slot 1 to 31, table indexed by the current terrain sphere sub-index with 0xb8-byte records). Helper F8ea70 returns the matching archetype record (per-terrain table with 0x1700-byte blocks). The table is filled from property groups in LoadTribeArchetypeData.
- What a mod could do: Raise or lower how many peons a tribe can hold on a given terrain; make a mod tribe hold more members; read the cap to show in UI.
- Suggested Luau API: `game.tribe().maxPopulation(); game.tribe().setMaxPopulation(n)`
- Access: read-field, write-field, tuning. Value / difficulty: high / medium.
- Trust: verified in code by the review. Table layout inferred from pointer arithmetic in decompiled code; the per-terrain sub-index comes from the current terrain sphere. Not tested in game.
- Review note: Read both functions. Matches: slot 1-31 index table stride 0xb8 per slot, 0x20 slots per terrain; falls back to FUN_00c00ad0(population id) when the slot is out of range. mPopSlot_550 offset comes from the name only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::GetMaxPopulation | 0x00c8eae0 | 0x00c8ec70 | exact | src/game/SPGonzago/SPTribe.cpp:4333 |
| SP::cTribe::GetTribeArchetypeData | 0x00c8ea70 | 0x00c8ec00 | exact | src/game/SPGonzago/SPTribe.cpp:4322 |

**Tribe plan configuration (tuning per plan)**

- What the game does: LoadTuning reads, for each tribe plan, the check interval (default 30 s), an initial delay, time between executions, frequency, min/max target population, min/max relationship to target, food rate and required/desired food, required and desired tool sets (bitmasks), required and desired adult counts, and an exclude-chieftain flag. GetTribePlanConfiguration looks up the per-tribe config by tribe ID.
- What a mod could do: Change how often tribes raid, steal, gift or hunt; set population or relationship limits for an attack; require tools; exclude the chieftain from a plan.
- Suggested Luau API: `tribe.plan.config(tribeId, 'raid').checkTime = 20 ; tribe.plan.config(...).maxTargetPopulation`
- Access: tuning, read-field, write-field. Value / difficulty: high / medium.
- Trust: verified in code by the review. Property IDs are hashes; the plan name for each ID set is inferred from the loader. Writing live plan config (not via property lists) is untested. Not tried in game.
- Review note: Read LoadTuning. Defaults match (CheckTime 30, MaxTargetPopulation 100, FoodRate 0.1, relationships -1). Tools are read as an array of tool ids turned into a bitmask (1<<id), not a stored bitmask property; required/desired adults default 1; InitialCheckTimeDelay and TimeBetweenExecution default 0, Frequency defaults to 0xffffffff. Plan config is a data-only way to tune plans (property lists), so scripts need property override, not hooks.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribePlanConfiguration::LoadTuning | 0x00ce0150 | 0x00ce02d0 | equivalent | src/game/SPGonzago/SPTribePlanner.cpp:1262 |
| SP::GetTribePlanConfiguration | 0x00ce2d20 | 0x00ce2ea0 | equivalent | src/game/SPGonzago/SPTribePlanner.cpp:2222 |
| SP::cTribePlanData::GetConfiguration | 0x00ce2ee0 | 0x00ce3060 | exact | src/game/SPGonzago/SPTribePlanner.cpp:2289 |

**Arithmetica formula programs for tribe recruit, raid and food odds**

- What the game does: Arithmetica is a small formula language: a variable map (VarMap::GetTokenIndex), compile to bytecode, and write as a resource. SPCityGameFormulas loads named formula resources by hash: tribe chance to recruit (0x76a22983), player recruit success (0xacb97b49), tribe chance to raid (0x58eee579), player raid success (0xe0fc6df9), tribe food (0x12a50d5f), recruit from tribe (0x3d7b29fa). In this source, LoadArithmeticaFile returns false and CompileToByteCode returns null, so the real formula behavior is in the game's resources.
- What a mod could do: Change tribe AI rates and recruit or raid odds by replacing the formula resources, if they can be decoded. Read formula variable names to document tribe rules.
- Suggested Luau API: `tribe.formulas.get('recruitChance') (read only at first)`
- Access: read-field, write-field, tuning. Value / difficulty: high / hard.
- Trust: not checked in code by the review (taken from the first pass). Source load and compile are stubs. partial.txt notes the load equivalence was refuted, so do not trust the stub as the real behavior. The formula semantics come from the binary resources and SPCityGameFormulas, which is outside this batch. Nothing here has been tested in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| LoadArithmeticaFile | 0x007f2240 | 0x007f2300 | equivalent | src/game/SPEngine/SPArithmetica.cpp:438 |
| cArithmeticaProgram::CompileToByteCode | 0x007f1630 | 0x007f16f0 | equivalent | src/game/SPEngine/SPArithmetica.cpp:222 |
| cArithmeticaFactory::WriteResource | 0x007f1820 | 0x007f18e0 | equivalent | src/game/SPEngine/SPArithmetica.cpp:229 |
| - | 0x007f2340 | 0x007f2400 | equivalent | src/game/SPEngine/SPArithmetica.cpp:446 |

**Tribal tool timers, prices and nearby-object selection**

- What the game does: cTribeTool::bcc230 runs while the tool is in states 2 to 4: it adds elapsed time to two timers and compares them with prices from GetTutorialToolPrice (keys 0xbbcb85bc with default 120, and 0xbe3ce72d with default 30, each times 1000). When the first timer passes, state becomes 4 and the trap updates. When the second passes, bcc010 runs. In state 5 it removes the tool after a third price (key 0x42729a8, default 5). bcc010 picks up to a tuned count (key 0x1070c664, default 5) of nearby objects within a tuned distance (key 0xe17636cf) and creates an effect for each.
- What a mod could do: Change the tutorial tool costs or time limits, the selection count and radius, or hook when the tool changes state.
- Suggested Luau API: `game.tuning.get('tribal.tool.price') ; ribosome.on('tribal.tool.state', fn)`
- Access: tuning, read-field, write-field, event. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Timer units are guessed as milliseconds because of the times 1000 factor. The effect created and the object type it hits were not read in full.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00bcc230 | 0x00bcc3a0 | exact | src/game/SPGonzago/_at_00bc0000.cpp:7239 |
| - | 0x00bcc010 | 0x00bcc180 | equivalent | src/game/SPGonzago/_at_00bc0000.cpp:7171 |

**Tribe food and tool tables**

- What the game does: The tribe food material has a setup for its model keys: the altar model 'trg_sacrifice_altar1' and the 'TribalTools' group. FUN_00c9cec0 returns a tool value from a table gTribeTools indexed 1 to 10, with index 0 as fallback. cTribeHut::Cast handles interfaces for the hut.
- What a mod could do: Swap the altar model, change tribal tool values, or add a tribal object type.
- Suggested Luau API: `game.tribe.toolValue(i); game.tribe.setAltarModel(name)`
- Access: read-field, hook, write-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Model names come from string literals; the table values are not dumped here.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00c9ba80 | 0x00c9bc10 | exact | src/game/SPGonzago/_at_00c90000.cpp:394 |
| - | 0x00c9cec0 | 0x00c9d050 | exact | src/game/SPGonzago/_at_00c90000.cpp:475 |
| - | 0x00c9bdf0 | 0x00c9bf80 | exact | src/game/SPGonzago/_at_00c90000.cpp:456 |

**Terrain tier base heights**

- What the game does: GetTierBaseHeight returns the current terrain sphere's height minus a stack of constants: tier 1 subtracts kTier0Height, tier 2 subtracts kTier1Height plus kTier0Height, tier 3 subtracts the sum of three tier heights. Tier 0 returns the raw height.
- What a mod could do: Read the height band of each tier, or change the tier layout by hooking the function.
- Suggested Luau API: `ribosome.terrain.tierBaseHeight(tier)`
- Access: read-field, hook. Value / difficulty: low / easy.
- Trust: verified in code by the review. Constant values not confirmed. Not tested in game.
- Review note: Read GetTierBaseHeight. Matches; low value (constants only).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00d2e410 | 0x00d2e410 | exact | src/game/SPGonzago/_at_00d20000.cpp:332 |

**Tribe zoning radius and build grid**

- What the game does: GetZoningRadius returns the zoning radius the tribe uses to decide where it may build. The tribe keeps a reservation grid (mpGrid) with counters that FUN_00c8e850 and FUN_00c8e870 read to decide whether structure slots are free. ReserveToolsSlots reserves tool placement positions.
- What a mod could do: Make tribes build further from the hut; read how much room is free.
- Suggested Luau API: `game.tribe.zoningRadius(); game.tribe.setZoningRadius(r)`
- Access: read-field, write-field, tuning. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Grid counter meanings inferred from field offsets. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::GetZoningRadius | 0x00c8e7f0 | 0x00c8e980 | exact | match/synth/thiscall_float_getter.cpp |
| SP::cTribe::ReserveToolsSlots | 0x00c998c0 | 0x00c99a50 | equivalent | src/game/SPGonzago/SPTribe.cpp:7586 |

### Members, chieftain and citizens

The peons, the chieftain and the per-citizen behaviour that decides what each one does.

**Create, add and remove tribe members (peons)**

- What the game does: Tribe_CreateCreature makes a creature noun, initialises it for the tribe, and for non-zero args gives it a model from the tribe's model factory. AddCreature and AddExistingCreatureInternal put a creature in the tribe's member and selectable lists. RemoveCreature and RemoveFromSelectableObjects take it out. PickAPeon returns the first non-leader peon, or the first peon if all are leaders. The tribe also creates missing citizens up to its population count when it refreshes.
- What a mod could do: Spawn extra peons into the player tribe; remove a peon on an event; choose which peon to select or follow; hook member count changes.
- Suggested Luau API: `game.tribe.addPeon(pos); game.tribe.removePeon(c); ribosome.on('tribe.member_added', fn)`
- Access: call, hook, event, write-field. Value / difficulty: high / medium.
- Trust: verified in code by the review. The TSV name for 00c98230 (AddCreature) does not match its body, which reads as AllocateRegion. Verify the function identity before hooking by address. Peon creation also needs the behaviour manager registration. Not tested in game.
- Review note: Read CreateCreature and PickAPeon. Matches; peon list (mppPeon) is separate from the member lists. Class offsets in the first listing are inferred.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::CreateCreature | 0x00c8e5a0 | 0x00c8e730 | equivalent | src/game/SPGonzago/SPTribe.cpp:4139 |
| SP::cTribe::PickAPeon | 0x00c8f310 | 0x00c8f4a0 | equivalent | src/game/SPGonzago/SPTribe.cpp:4616 |
| SP::cTribe::GetAdultPopulation | 0x00c8f370 | 0x00c8f500 | exact | src/game/SPGonzago/SPTribe.cpp:4633 |
| SP::cTribe::AddCreature | 0x00c98230 | 0x00c983c0 | exact | src/game/SPGonzago/SPTribe.cpp:7436 |
| SP::cTribe::AddExistingCreatureInternal | 0x00c95d70 | 0x00c95f00 | complete-not-exact | src/game/SPGonzago/SPTribe.cpp:6783 |
| SP::cTribe::RemoveCreature | 0x00c95ee0 | 0x00c96070 | complete-not-exact | src/game/SPGonzago/SPTribe.cpp:6811 |
| SP::cTribe::RemoveFromSelectableObjects | 0x00c950f0 | 0x00c95280 | exact | src/game/SPGonzago/SPTribe.cpp:6505 |

**Spawn tribesmen with candidates and slot range**

- What the game does: sSpawnTribesmen gathers spawn candidates from the noun manager with the spawn tuning, shuffles them, then loops until enough are spawned, picking a random count within the given slot range each pass and placing each one with the tool and behaviour ids and the target list.
- What a mod could do: Spawn a group of tribesmen on demand from script, with a chosen behaviour and tool.
- Suggested Luau API: `game.tribe.spawn{owner=..., count=..., minSlot=..., maxSlot=..., tool=..., behaviour=...}`
- Access: call, hook. Value / difficulty: medium / medium.
- Trust: verified in code by the review. Spawn placement details and the target vector contents were not read. Not tested in game.
- Review note: Read sSpawnTribesmen. Matches, but it draws from existing candidate nouns (with an IsParkedAtCityCentre check) and pushes them to the target list; it does not obviously create new tribesmen from nothing. Lowered to medium; the target-list semantics are unknown.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00feff80 | 0x00fefe30 | equivalent | src/game/SPGonzago/_at_00fe0000.cpp:1712 |

**Population slot and adult count**

- What the game does: GetAdultPopulation returns the stored robo count if the tribe is robo and not visualized; otherwise it counts the member list at +0x354. FUN_00c8f3a0 counts agents.
- What a mod could do: Count peons from a mod; read the adult count for a tribe.
- Suggested Luau API: `game.tribe.adultCount()`
- Access: read-field, call. Value / difficulty: medium / easy.
- Trust: verified in code by the review. Adult versus baby split is not confirmed here. Not tested.
- Review note: Corrected: GetAdultPopulation returns mnField338 when mbField334 && !mbField33C, otherwise the count of the list at +0x354..+0x358 (the selectable members list), not +0x340.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::GetAdultPopulation | 0x00c8f370 | 0x00c8f500 | exact | src/game/SPGonzago/SPTribe.cpp:4633 |

**Chieftain lookup, promotion and respawn timer**

- What the game does: GetChieftain and GetPoliticalCenter find the chieftain and the political centre of the tribe. PromoteChieftain (slice-backed, exact) makes a new leader. The tribe has a chieftain respawn timer attribute (mChieftainRespawnTimer at 0x2c8) and a gift relationship decay timer (mGiftRelationshipDecayTimer at 0x2cc).
- What a mod could do: Find who the chieftain is; force a new chieftain; react to the chieftain dying; change how long a chieftain takes to respawn.
- Suggested Luau API: `game.tribe.chieftain(); game.tribe.promoteChieftain(peon); ribosome.on('tribe.chieftain_died', fn)`
- Access: call, read-field, write-field, event. Value / difficulty: high / medium.
- Trust: verified in code by the review. Death event itself is not in this batch (it is in the creature code). Respawn timing semantics not fully read. Not tested.
- Review note: Read GetChieftain: it calls GetLeader() and QueryInterface(0x4f176642). Timer attribute offsets 0x2c8 and 0x2cc not checked.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::GetChieftain | 0x00c8fd30 | 0x00c8fec0 | exact | src/game/SPGonzago/SPTribe.cpp:4985 |
| SP::cTribe::PromoteChieftain | 0x00c8fd50 | 0x00c8fee0 | exact | match/slices/s00c8fbb0/s00c8fbb0.cpp |
| SP::cTribe::GetPoliticalCenter | 0x00c8fcf0 | 0x00c8fe80 | exact | src/game/SPGonzago/SPTribe.cpp:4968 |

**Group leader pick**

- What the game does: PickLeader chooses the leader of a herd or tribe group among citizens and writes the choice into the leader-choice struct.
- What a mod could do: Force or inspect which citizen leads a group; change leadership rules.
- Suggested Luau API: `game.tribe.leader(tribe) / game.tribe.setLeader(tribe, citizen)`
- Access: hook, write-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the leader-choice struct layout is partly guessed.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGroupMovement::PickLeader | 0x00d9e460 | 0x00d9e3c0 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:6409 |

**Citizen death handler (tribe side)**

- What the game does: When a tribe citizen dies, this activate function clears its mortality flag, removes it from its tribe, releases any UI icon in the strategy for the tribe mode, and posts a feedback event (0xee0e963f) when the citizen was not on a tribe-gameplay path. It sets the death-animation output values (scale and timers).
- What a mod could do: React to a tribe citizen dying; cancel or alter the death presentation; count deaths per tribe.
- Suggested Luau API: `ribosome.on('tribe.citizen.died', fn(citizen, tribe)) or hook the activate function by address`
- Access: hook, event. Value / difficulty: high / medium.
- Trust: verified in code by the review. Static reading only; not run in game. The TribeDeath tick (00db4f60) body lives in a match slice, so its exact behavior is less certain.
- Review note: Read FUN_00da7970. Matches: clears the mortality flag, removes the creature from its tribe (FUN_00c950f0), and posts feedback 0xee0e963f/0x182cd6ce only when FUN_00c0b760()==0 and the object is player-related (V_58). Good hook point for 'tribe member died'.
- Ribosome: Ribosome already has creature and combatant handles with health; a tribe-side death hook would add the tribe and citizen pair.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::TRIBE_DEATH_Activate | 0x00da7970 | 0x00da78c0 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:7119 |
| SP::TRIBE_DEATH_Tick | 0x00db4f60 | 0x00db4ef0 | equivalent | - |

**Citizen pulled back to its tribe**

- What the game does: FUN_00d77400 checks whether a citizen is inside its tribe's radius (tribe radius read from a virtual slot 0x60). If so it sets flag 0x10 on the citizen and calls a tribe routine. FUN_00d77360 clears a flag on a creature and calls a tribe routine unless a pending order of type 0xb exists. FUN_00d773c0 tests whether two creatures are adult members of the same tribe.
- What a mod could do: Detect when a citizen returns to a tribe, or change the return radius.
- Suggested Luau API: `ribosome.on('citizen.returnedToTribe', fn)`
- Access: hook, read-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Function names are placeholders; semantics from the code shape. Not tested in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00d77400 | 0x00d77370 | exact | src/game/SPGonzago/_at_00d70000.cpp:676 |
| - | 0x00d77360 | 0x00d772d0 | exact | src/game/SPGonzago/_at_00d70000.cpp:652 |
| - | 0x00d773c0 | 0x00d77330 | exact | src/game/SPGonzago/_at_00d70000.cpp:665 |
| - | 0x00d78ad0 | 0x00d78a50 | equivalent | src/game/SPGonzago/_at_00d70000.cpp:703 |

**Random specialised tool for new citizens**

- What the game does: SeedCitizenTool gives a citizen a random specialised tool, index 1 to 3, using the game's random generator. It also resets the citizen's grid queue and adds a stimulus with infinite range.
- What a mod could do: Set a specific tool on a new citizen, or react when a citizen is seeded.
- Suggested Luau API: `ribosome.on('citizen.seeded', fn(citizen)); citizen.setTool(n)`
- Access: hook, write-field, read-field. Value / difficulty: medium / easy.
- Trust: verified in code by the review. Stimulus meaning inferred from the ID only. Not tested in game.
- Review note: Read SeedCitizenTool. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00d576d0 | 0x00d57680 | exact | src/game/SPGonzago/_at_00d50000.cpp:193 |
| - | 0x00d576b0 | 0x00d57660 | exact | src/game/SPGonzago/_at_00d50000.cpp:187 |

**Tribe selection, hut tracking and mouse wheel**

- What the game does: Tribe mode keeps a selected-creature set (SetSelectedCreature, IsSelected, ClearSelectedCreatures, GetSelectedCreatureCount, GetSelectedCreatureSet). OnMouseWheel handles zoom in the tribe view. SetTrackHut and TrackTribeMember make the camera track a hut or a tribe member. FindClosestNPCHut finds the nearest NPC hut; FindClosest picks the nearest tribe.
- What a mod could do: Read or set the selected tribe members; find the closest NPC hut or tribe to a position; drive the camera to follow a tribe member.
- Suggested Luau API: `tribe.selection.get() ; tribe.selection.clear() ; tribe.findClosestHut(pos) ; tribe.track(member)`
- Access: read-field, write-field, call. Value / difficulty: medium / easy.
- Trust: not checked in code by the review (taken from the first pass). Selection set type details are from the rewrite, not the original header. Not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeModeStrategy::SetSelectedCreature | 0x00cd40f0 | 0x00cd4270 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:4877 |
| SP::cTribeModeStrategy::IsSelected | 0x00cd4160 | 0x00cd42e0 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:4892 |
| SP::cTribeModeStrategy::ClearSelectedCreatures | 0x00cd4f90 | 0x00cd5110 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:5328 |
| SP::cTribeModeStrategy::GetSelectedCreatureCount | 0x00cd91b0 | 0x00cd9330 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:6716 |
| SP::cTribeModeStrategy::GetSelectedCreatureSet | 0x00cd9ce0 | 0x00cd9e60 | equivalent | src/game/SPGonzago/SPTribeModeStrategy.cpp:6983 |
| SP::cTribeModeStrategy::OnMouseWheel | 0x00cd41d0 | 0x00cd4350 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:4908 |
| SP::cTribeModeStrategy::SetTrackHut | 0x00cd4bc0 | 0x00cd4d40 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:5207 |
| SP::cTribeModeStrategy::TrackTribeMember | 0x00cd50b0 | 0x00cd5230 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:5378 |
| SP::cTribeModeStrategy::FindClosestNPCHut | 0x00cdbcc0 | 0x00cdbe40 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:7572 |
| SP::FindClosest<eastl::vector<EA::AutoRefCount<SP::cTribe>,eastl::sp_vector_allocator>,bool (__cdecl*)(SP::cTribe *)> | 0x00cd5810 | 0x00cd5990 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:5616 |

**Per-creature feedback timers (baby growth progress)**

- What the game does: A creature-keyed timer map (cGonzagoTimer per creature) holds timers. GetElapsedRatio (dev name GetBabyGrowthProgress) returns 1 minus remaining time over the time limit, so it rises from 0 to 1 as the timer runs. RunEvent adds a fixed time bonus (gTimeBonus) to the timer for an event. GetRemainingTime reads the time left. Timers are serialized with SerializeTimerMap and purged at save.
- What a mod could do: Read a baby's growth progress for a UI or a script. Add time to a creature's timer to speed up its growth or a feedback timer.
- Suggested Luau API: `game.creatures(c).growthProgress(); game.creatures(c).addGrowthTime(ms)`
- Access: read-field, write-field, call, event. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Code read only, not tested in game. The dev name says baby growth progress, and the body is a generic elapsed ratio, so the mapping to babies is from the name.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cNpcTribeController::GetBabyGrowthProgress | 0x00cc5100 | 0x00cc5280 | exact | src/game/SPGonzago/SPNpcTribeController.cpp:1268 |
| - | 0x00cc5170 | 0x00cc52f0 | exact | src/game/SPGonzago/SPNpcTribeController.cpp:1283 |
| - | 0x00cc5070 | 0x00cc51f0 | exact | src/game/SPGonzago/SPNpcTribeController.cpp:1246 |
| - | 0x00cc4fa0 | 0x00cc5120 | exact | src/game/SPGonzago/SPNpcTribeController.cpp:1212 |
| SP::WriteSTLMapT<eastl::map<SP::cSPCreatureBase *,SP::cGonzagoTimer,eastl::less<SP::cSPCreatureBase *>,eastl::allocator>,SP::cSPCreatureBase *> | 0x00cc54f0 | 0x00cc5670 | exact | src/game/SPGonzago/SPNpcTribeController.cpp:1363 |
| eastl::map<SP::cSPCreatureBase *,SP::cGonzagoTimer,eastl::less<SP::cSPCreatureBase *>,eastl::allocator>::erase | 0x00cc5340 | 0x00cc54c0 | exact | src/game/SPGonzago/SPNpcTribeController.cpp:1328 |

**Citizen idle activity selection**

- What the game does: IdleBlock::PickNewActivity picks a random idle animation. With a tribe-specific flag set it uses animation IDs 0x02c39001 plus 0 to 2 (with a repeat count of 2 to 3), otherwise it picks from base 0x02fc3661 plus 0 to 4. The chosen animation is played and a timer is set from a scale.
- What a mod could do: Add or replace idle animations for citizens, or read what a citizen is doing.
- Suggested Luau API: `ribosome.citizen.setIdleAnimation(id) / ribosome.on('citizen.idlePicked', fn)`
- Access: write-field, hook, call. Value / difficulty: medium / easy.
- Trust: verified in code by the review. Flag meanings not confirmed. Not tested in game.
- Review note: Read PickNewActivity. IDs 0x2c39001+0..2 (count 2-3) and 0x2fc3661+0..4 match. Added: when the creature holds a tool, an animation from the tool record (field +0x28) overrides it with count 1.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00da7cc0 | 0x00da7c10 | exact | src/game/SPGonzago/_at_00da0000.cpp:1095 |
| - | 0x00da7d90 | 0x00da7ce0 | exact | src/game/SPGonzago/_at_00da0000.cpp:1123 |
| - | 0x00da7af0 | 0x00da7a40 | exact | src/game/SPGonzago/_at_00da0000.cpp:1042 |

**Citizen scoring functions**

- What the game does: A group of small functions (FUN_00da6470 through FUN_00da6880, and FUN_00da5cf0, FUN_00da5d60) each return a float score for a citizen given stimuli. They are used by the citizen behaviour tree to rank activities.
- What a mod could do: Read or change how citizens score activities, which would change how they choose what to do.
- Suggested Luau API: `ribosome.on('citizen.score', fn(c, activity) -> number)`
- Access: hook, tuning. Value / difficulty: medium / hard.
- Trust: not checked in code by the review (taken from the first pass). What each score means is not confirmed; names are placeholders. Not tested in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00da6470 | 0x00da63d0 | exact | src/game/SPGonzago/_at_00da0000.cpp:878 |
| - | 0x00da5cf0 | 0x00da5c50 | exact | src/game/SPGonzago/_at_00da0000.cpp:768 |
| - | 0x00da6630 | 0x00da6590 | exact | src/game/SPGonzago/_at_00da0000.cpp:942 |

**Tribe-based stimulus clearing**

- What the game does: FUN_00da62d0 clears a citizen's stimulus block when its current target belongs to the same tribe. It checks three nested target sources (IDs 0x0116d858, 0x00ee02c7, 0x4f396a66) and, when matched, pops the pending entry from the behaviour tree.
- What a mod could do: Stop citizens reacting to their own tribe, or hook the pending-entry pop.
- Suggested Luau API: `ribosome.on('citizen.stimulus', fn)`
- Access: write-field, hook. Value / difficulty: medium / medium.
- Trust: verified in code by the review. Stimulus meaning from IDs only. Not tested in game.
- Review note: Read FUN_00da62d0. Matches: it also clears when the target is directly the tribe or a tribe-holding resource.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00da62d0 | 0x00da6230 | exact | src/game/SPGonzago/_at_00da0000.cpp:849 |

### Tribe AI: plans, raids, stealing and stimuli

The planner decides when a tribe raids, steals, gifts, hunts or gathers. Stimuli are the messages that push a citizen's behaviour tree.

**Plan worker filter and plan lifecycle**

- What the game does: IsValidWorker filters citizens (creature citizens) eligible for a plan; WorkerIter walks workers with the filter. GetPlanData finds a plan's state for a plan type and index. Shutdown and Init bring the planner up and down. DeactivatePlan ends a plan and optionally releases its workers.
- What a mod could do: Pick which citizens a plan uses; end a plan early and release its workers.
- Suggested Luau API: `tribe.planner.stat(type) ; tribe.plan.release(planId)`
- Access: read-field, call. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Stat string type values not enumerated. Not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::IsValidWorker::operator() | 0x00cdfea0 | 0x00ce0020 | equivalent | src/game/SPGonzago/SPTribePlanner.cpp:1200 |
| SP::cTribePlanner::GetPlanData | 0x00ce0e60 | 0x00ce0fe0 | exact | src/game/SPGonzago/SPTribePlanner.cpp:1437 |
| SP::cTribePlanner::Shutdown | 0x00ce0a20 | 0x00ce0ba0 | equivalent | src/game/SPGonzago/SPTribePlanner.cpp:1320 |
| SP::cTribePlanner::Init | 0x00ce6260 | 0x00ce63e0 | equivalent | - |
| SP::SetNewTask | 0x00ce0ff0 | 0x00ce1170 | exact | match/slices/s00ce0ff0/s00ce0ff0.cpp |
| SP::cTribePlanner::GetStatString | 0x00ce23b0 | 0x00ce2530 | exact | src/game/SPGonzago/SPTribePlanner.cpp:1975 |

**Hunting and gathering plan timers**

- What the game does: PLANNER_HUNTING_Tick counts down a timer (mTimer minus dt) and returns true while it runs; hunting activates through its own Activate function. PLANNER_GATHERING_Tick and PLANNER_WATERING_Tick follow the same pattern for gathering and watering plans. Filters choose which workers take part.
- What a mod could do: Change how long a hunt or gather plan runs; add a custom plan that runs on a timer.
- Suggested Luau API: `tribe.plan.setTimer(planId, seconds)`
- Access: tuning, read-field, write-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Only the Tick's timer logic was read in detail. Activate bodies not read. Not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::PLANNER_HUNTING_Tick | 0x00ce1c90 | 0x00ce1e10 | equivalent | src/game/SPGonzago/SPTribePlanner.cpp:1878 |
| SP::PLANNER_HUNTING_Activate | 0x00ce1a90 | 0x00ce1c10 | equivalent | - |
| SP::PLANNER_GATHERING_Activate | 0x00ce1f60 | 0x00ce20e0 | equivalent | - |

**Tribe members assemble to attack and equip tools**

- What the game does: PLANNER_ASSEMBLE_WORKERS_Tick (OrderNearbyCitizensToAttack) gathers nearby citizens within a range fRange and steps fStep to attack. PLANNER_EQUIP_WORKERS_Activate equips a tool on a citizen. These are the mechanisms behind a tribe mobilising against a target.
- What a mod could do: Call the tribe to a point and order an attack; give a member a specific tool.
- Suggested Luau API: `tribe.order.attackNear(pos, range) ; tribe.citizen.equip(citizen, toolId)`
- Access: call, write-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Order semantics come from names and the call graph; not verified by running. Not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::PLANNER_ASSEMBLE_WORKERS_Tick | 0x00ce3eb0 | 0x00ce4030 | equivalent | src/game/SPGonzago/SPTribePlanner.cpp:2539 |
| SP::PLANNER_EQUIP_WORKERS_Activate | 0x00ce4380 | 0x00ce4500 | equivalent | src/game/SPGonzago/SPTribePlanner.cpp:2615 |
| SP::DeactivatePlan | 0x00ce3020 | 0x00ce31a0 | exact | src/game/SPGonzago/SPTribePlanner.cpp:2335 |

**Raid plan: activation, timeout and notification**

- What the game does: PLANNER_RAIDING_Activate takes the first pending order, marks its plan as active (state 4), notifies every worker's order manager that a raid is on, and posts a feedback event (0x166b09f6) at the raid position. PLANNER_RAIDING_Tick runs the raid until a timeout (fTimeout) or a duration (fDuration) runs out. Audio is played via the system audio hooks.
- What a mod could do: Detect when a tribe starts raiding and where; end or extend a raid; play custom raid audio; spawn reinforcements at the raid site.
- Suggested Luau API: `ribosome.on('tribe.raid.start', fn) ; ribosome.on('tribe.raid.end', fn)`
- Access: hook, event, read-field. Value / difficulty: high / medium.
- Trust: verified in code by the review. The raid-start hook point is the activate function; the end event is not confirmed in the Tick code read. Not tried in game.
- Review note: Read Activate and Tick. State 4, feedback 0x166b09f6/0x182cd6ce and sounds 0x3fb22e3b and 0x0ad1a17d confirmed. Workers are notified only if they pass a filter. Tick decrements pKey->mTimeout by fDuration and re-arms it to 2.0 s, checking whether any member is alive and a certain tool type; end condition not fully read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::PLANNER_RAIDING_Activate | 0x00ce1190 | 0x00ce1310 | exact | src/game/SPGonzago/SPTribePlanner.cpp:1601 |
| SP::PLANNER_RAIDING_Tick | 0x00ce5190 | 0x00ce5310 | equivalent | src/game/SPGonzago/SPTribePlanner.cpp:3018 |
| SP::WorkersStillWorking | 0x00ce0b60 | 0x00ce0ce0 | exact | src/game/SPGonzago/SPTribePlanner.cpp:1369 |

**Steal food, steal congregation, steal baby and gift plans**

- What the game does: STEALING_FOOD_Activate starts a food-stealing plan; STEAL_CONGREGATE_Activate and Tick run a steal-from-congregation plan with a worker filter; the function named STEALING_BABY in the dev list is actually PLANNER_GIFTING_Activate (the code is gift state). Posts feedback event 0xb87901de for one of these plans.
- What a mod could do: Trigger or react to a tribe stealing food or a baby; decide which tribe gifts food; add a custom steal plan by copying this pattern.
- Suggested Luau API: `ribosome.on('tribe.plan.start', fn) with plan name filter`
- Access: hook, event, read-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Dev name and body disagree for 00ce18f0; body wins. Not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::PLANNER_STEALING_FOOD_Activate | 0x00ce1690 | 0x00ce1810 | exact | src/game/SPGonzago/SPTribePlanner.cpp:1736 |
| SP::PLANNER_STEALING_BABY_Activate | 0x00ce18f0 | 0x00ce1a70 | exact | src/game/SPGonzago/SPTribePlanner.cpp:1817 |
| SP::PLANNER_STEAL_CONGREGATE_Activate | 0x00ce1390 | 0x00ce1510 | equivalent | src/game/SPGonzago/SPTribePlanner.cpp:1652 |
| SP::PLANNER_STEAL_CONGREGATE_Tick | 0x00ce1510 | 0x00ce1690 | equivalent | src/game/SPGonzago/SPTribePlanner.cpp:1693 |

**Banner grouping of civs by threshold**

- What the game does: BannerList::Match and FUN_00ba6e80 group civilization entries into up to a set number of banner groups, testing each against a threshold, using FUN_00ba6b40 and FUN_00ba6dc0 to read a per-entry kind. Match short-circuits while a match is active.
- What a mod could do: Read which civs are grouped under the same banner, or test a group rule for a scripted event.
- Suggested Luau API: `game.banners(empire) returns the group id`
- Access: call, read-field. Value / difficulty: medium / hard.
- Trust: not checked in code by the review (taken from the first pass). What a banner represents in game terms (alliance, faction, or trade group) was not confirmed from the code alone.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00ba6e00 | 0x00ba6f50 | exact | src/game/SPGonzago/_at_00ba0000.cpp:3292 |
| - | 0x00ba6e80 | 0x00ba6fd0 | exact | src/game/SPGonzago/_at_00ba0000.cpp:3311 |
| - | 0x00ba6dc0 | 0x00ba6f10 | exact | src/game/SPGonzago/_at_00ba6750_b.cpp:40 |

**Tribe combat behavior**

- What the game does: RunCombatBehavior and the function at 00d9cf70 run the tribe combat behavior tree for a citizen, using the tribe group state and a totem-pole social target.
- What a mod could do: Replace or wrap the combat decision for tribe citizens.
- Suggested Luau API: `game.tribe.combat.onTick(fn)`
- Access: hook, call. Value / difficulty: medium / hard.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the internal flow is only partly understood from the decompile.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00d9dce0 | 0x00d9dc40 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:6316 |
| - | 0x00d9cf70 | 0x00d9ced0 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:6280 |

**Scheduled hunt decision**

- What the game does: Decides whether a tribe's hunt order fires: it checks the strategy is not already busy, gets the tribe community and its leader, and sends a 10.0 radius stimulus to the members and the self object, then posts a social target (TRG_TotemPole_Social) and a target-change message.
- What a mod could do: Trigger or suppress hunts; change the hunt radius; redirect a tribe to a target.
- Suggested Luau API: `game.tribe.hunt.trigger(tribe, target) or ribosome.on('tribe.hunt.scheduled', fn)`
- Access: hook, tuning, message. Value / difficulty: high / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the decompile is heavy with placeholder vtable calls; the exact target and key meanings are inferred from names.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::TRIBE_SCHEDULED_HUNT_Decide | 0x00da9c10 | 0x00da9ba0 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:7524 |
| - | 0x00da9db0 | 0x00da9d40 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:7584 |

**Hut-in-danger decision**

- What the game does: Returns 1.0 when a citizen is being attacked by a nearby citizen or is the target of an attack-stimulus, using the behavior stimulus slots 0x24000 and 0x200000. The companion (00da69e0) returns 1.0 when the attacker is a citizen that is not already the citizen's own kind, or when a second stimulus check passes. These drive how a tribe reacts when its hut is threatened.
- What a mod could do: Tune how panicked a tribe becomes; make citizens respond to threats differently.
- Suggested Luau API: `ribosome.on('tribe.hut.threatened', fn) or game.tribe.setDangerSensitivity(v)`
- Access: hook, tuning. Value / difficulty: medium / hard.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the stimulus slot semantics are inferred from the code path, not confirmed in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::HUT_IN_DANGER_Decide | 0x00da6920 | 0x00da6880 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:6536 |
| - | 0x00da69e0 | 0x00da6940 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:6556 |
| SP::IN_HUT_IN_DANGER_Decide | 0x00da9020 | 0x00da8fb0 | equivalent | - |

**Broadcast a stimulus to every tribe member's behaviour tree**

- What the game does: cTribe::SetStimuli plays a stimulus (type, id, strength, payload) into the behaviour tree stimulus player of each tribe member. If the type is 0 and the id is 0x4000, it also reads a value owner from the payload, scales the first child value by a float, and posts a result through a cResultOwner. TriggerIdleMemberBehavior does a similar broadcast to members who are idle, and an area stimulus variant (comment 0x00c8f540, SPTribe.cpp:4705) exists for radius-based stimuli.
- What a mod could do: Make the whole tribe flee, gather, panic, celebrate or react to an event by sending a stimulus; create custom tribe-wide AI triggers; scale reactions by strength.
- Suggested Luau API: `game.tribe.stimulus(kind, id, strength, payload); tribe.broadcast('panic', 0.8)`
- Access: call, message. Value / difficulty: high / medium.
- Trust: verified in code by the review. Stimulus ids and what each one does live in behaviour tree data, not in this file; this file only shows the broadcast. The area stimulus variant at SPTribe.cpp:4705 (comment 0x00c8f540) is not fully read. Not tested in game.
- Review note: Read SetStimuli (00c8f470) and 00c8f3d0. SetStimuli loops over GetAgents() calling mStimuli.Play(id, param, value, extra) with no null check on the behaviour tree; 00c8f3d0 skips creatures without a tree and fills position data. Signatures differ: (int,int,float,void*) for SetStimuli.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::SetStimuli | 0x00c8f470 | 0x00c8f600 | exact | src/game/SPGonzago/SPTribe.cpp:4672 |
| SP::cTribe::TriggerIdleMemberBehavior | 0x00c8f3d0 | 0x00c8f560 | exact | src/game/SPGonzago/SPTribe.cpp:4652 |
| SP::cTribe::HasTool | 0x00c8f730 | 0x00c8f8c0 | exact | src/game/SPGonzago/SPTribe.cpp:4767 |

**Awareness attack and greet**

- What the game does: AWARENESS_ATTACK_Tick and the GREET activate and tick functions drive how citizens notice and react to nearby creatures: an attack when provoked, a greeting when not.
- What a mod could do: Change aggression or greeting rules; add a custom greeting; react to a citizen being awakened.
- Suggested Luau API: `ribosome.on('tribe.awareness.attack', fn)`
- Access: hook, event. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::AWARENESS_ATTACK_Tick | 0x00dadce0 | 0x00dadc70 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:9104 |
| SP::AWARENESS_GREET_Activate | 0x00daddd0 | 0x00dadd60 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:9136 |
| SP::AWARENESS_GREET_Tick | 0x00daded0 | 0x00dade60 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:9175 |

**Panic bubbles for the player tribe**

- What the game does: AddPanicBubble adds a panic bubble (position and amount) to the tribe's bubble list, but only if the empire ID is the player's. Panic bubbles are what peons react to in the tribe view.
- What a mod could do: Create a panic area for the player tribe to make peons run; read the panic bubble list.
- Suggested Luau API: `game.tribe.panic(pos, amount)`
- Access: call. Value / difficulty: low / easy.
- Trust: not checked in code by the review (taken from the first pass). Bubble effect on creatures depends on the behaviour tree. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::AddPanicBubble | 0x00c95540 | 0x00c956d0 | exact | src/game/SPGonzago/SPTribe.cpp:6574 |
| SP::CreatePanicBubbleForTool | 0x01059170 | 0x01059140 | equivalent | src/game/SPGonzago/SPToolStrategies.cpp:4520 |

**Idle and tribe vignette behaviors**

- What the game does: Idle vignettes are short staged animations that citizens play when idle; the activate and deactivate functions create and tear down the vignette node. The decide functions choose when one runs, skipping the probability roll for citizens already ordered around. The timeout for a vignette is 10.0 (global 0x01473c70).
- What a mod could do: Add custom idle vignettes; change how often citizens idle-animate; change vignette timeout.
- Suggested Luau API: `game.tribe.vignette.add(def) / tuning.set('vignette.timeout', 10)`
- Access: hook, tuning. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the vignette node builder is in a separate function, not checked.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::IDLE_VIGNETTE_Activate | 0x00dad0c0 | 0x00dad050 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:8878 |
| SP::IDLE_VIGNETTE_Deactivate | 0x00dad260 | 0x00dad1f0 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:8920 |
| SP::IDLE_VIGNETTE_Decide | 0x00db65a0 | 0x00db6530 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:12426 |
| SP::TRIBE_VIGNETTE_Activate | 0x00dae2a0 | 0x00dae230 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:9282 |
| SP::TRIBE_VIGNETTE_Decide | 0x00db6130 | 0x00db60c0 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:12242 |

### Tools, abilities and tool damage

Tribal tools (torch, axe, spear, horns, firepit and others), the abilities they unlock, and how tools take damage.

**Tribe tool types, names and classes**

- What the game does: GetToolTypeAsCharStar returns the display name by tool type: 1 Torch, 2 Axe, 3 Spear, 4 Recruiting Horn, 5 Recruiting Shakable Percussion Instrument, 6 Recruiting Didgeridoo, 7 Gather, 8 Fish, 9 Heal, 10 Firepit (throw party). GetToolIconKey returns the icon key. GetTimeSinceCreation reports tool age.
- What a mod could do: List or describe the tool types; add a new tool type to a tribe; read tool age for effects.
- Suggested Luau API: `tribe.tool.type(tool) ; tribe.tool.typeName(n) ; tribe.tool.create(type, pos)`
- Access: read-field, write-field, call. Value / difficulty: high / easy.
- Trust: verified in code by the review. Type numbers are the game's own; some may be unused. Not tried in game.
- Review note: Read GetToolTypeAsCharStar. Names confirmed. The tool type is read from the field named mDamageMdP2 (+0x1fc in the comment), so the offset follows a questionable field name; GetToolType() is the safer accessor.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeTool::GetToolTypeAsCharStar | 0x00c9d090 | 0x00c9d220 | exact | src/game/SPGonzago/SPTribeTool.cpp:864 |
| SP::cTribeTool::GetToolClass | 0x00c9d110 | 0x00c9d2a0 | exact | src/game/SPGonzago/SPTribeTool.cpp:882 |
| SP::cTribeTool::GetTimeSinceCreation | 0x00c9d160 | 0x00c9d2f0 | exact | src/game/SPGonzago/SPTribeTool.cpp:894 |
| SP::cTribeTool::SetToolType | 0x00c9d070 | 0x00c9d200 | exact | match/synth/thiscall_field_setter.cpp |
| SP::cTribeTool::GetToolType | 0x00c9d080 | 0x00c9d210 | exact | match/synth/thiscall_field_getter.cpp |

**Tribe tool lookup, tool slots and tool placement**

- What the game does: GetToolOfType returns the first tool of a given type; HasTool checks a tool id; ResetDefaultToolPlacement places a default tool if the tribe has none of that type; RefreshToolPositions and UpdateToolPositions re-place the tool props; ResetToolLayout reflows the tool layout; GetBackupTool finds a fallback tool.
- What a mod could do: Find the tribe's tool of a type (for example the spear or the hut tool); force tool placement; add a tool to the tribe.
- Suggested Luau API: `game.tribe.tools(); game.tribe.hasTool(id); game.tribe.placeDefaultTool(type)`
- Access: call, read-field, write-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). UpdateToolPositions is partial. Tool-type numbers are not named here. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::GetToolOfType | 0x00c8f6e0 | 0x00c8f870 | exact | src/game/SPGonzago/SPTribe.cpp:4753 |
| SP::cTribe::HasTool | 0x00c8f730 | 0x00c8f8c0 | exact | src/game/SPGonzago/SPTribe.cpp:4767 |
| SP::cTribe::ResetDefaultToolPlacement | 0x00c8f770 | 0x00c8f900 | exact | src/game/SPGonzago/SPTribe.cpp:4779 |
| SP::cTribe::UpdateToolPositions | 0x00c91250 | 0x00c913e0 | partial | src/game/SPGonzago/SPTribe.cpp:5375 |
| SP::cTribe::GetBackupTool | 0x00c96150 | 0x00c962e0 | equivalent | src/game/SPGonzago/SPTribe.cpp:6867 |
| SP::cTribe::ResetToolLayout | 0x00c951d0 | 0x00c95360 | equivalent | src/game/SPGonzago/SPTribe.cpp:6528 |
| SP::cTribe::GetToolVector | 0x00c8e700 | 0x00c8e890 | exact | match/synth/thiscall_field_addr_getter.cpp |

**Tribe tool data, ownership and save**

- What the game does: Init sets up a tool from its definition; LoadTribeToolData loads the global tool table and creates each tool's ability (creature ability). GetIsPlayerOwned reports whether the player owns the tool. SetLocalExtents sets the tool's local box. Write and Read save an owner reference and the tool data. GetTutorialToolPrice reads a tutorial-tool price from a property holder (the tool price is a property).
- What a mod could do: Read whether a tool is the player's; change a tool's price in tutorial; add abilities to a tool; read tool positions and extents.
- Suggested Luau API: `tribe.tool.isPlayerOwned(tool) ; tribe.tool.tutorialPrice(key, default)`
- Access: read-field, write-field, call. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Ownership semantics inferred from the name and the owner ref. Not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeTool::Init | 0x00c9d440 | 0x00c9d5d0 | exact | src/game/SPGonzago/SPTribeTool.cpp:969 |
| SP::cTribeTool::LoadTribeToolData | 0x00c9de50 | 0x00c9dfe0 | equivalent | src/game/SPGonzago/SPTribeTool.cpp:1223 |
| SP::cTribeTool::GetIsPlayerOwned | 0x00c9d9c0 | 0x00c9db50 | exact | src/game/SPGonzago/SPTribeTool.cpp:1112 |
| SP::cTribeTool::SetLocalExtents | 0x00c9d570 | 0x00c9d700 | exact | src/game/SPGonzago/SPTribeTool.cpp:1038 |
| SP::cTribeTool::Write | 0x00c9da20 | 0x00c9dbb0 | exact | src/game/SPGonzago/SPTribeTool.cpp:1127 |
| SP::cTribeTool::Read | 0x00c9db70 | 0x00c9dd00 | exact | src/game/SPGonzago/SPTribeTool.cpp:1160 |
| SP::cTribeTool::GetTutorialToolPrice | 0x004e1c30 | 0x004e1ca0 | exact | src/game/SPGonzago/SPTribeTool.cpp:789 |

**Tool removal, tool inspect and repair**

- What the game does: TRIBE_TOOL_REMOVED_Activate handles a tribe tool being taken away. CHIEFTAIN_TOOL_INSPECT_Tick makes the chieftain inspect a tool. TRIBE_REPAIR_Tick repairs a damaged tool; it checks health percent (below 1.0) on tools and creatures. GET_TOOL and REPAIR share the tool health test.
- What a mod could do: Hook tool loss; change repair rules; react to tool damage.
- Suggested Luau API: `ribosome.on('tribe.tool.removed', fn)`
- Access: hook, event, read-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::TRIBE_TOOL_REMOVED_Activate | 0x00da7640 | 0x00da7590 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:6972 |
| SP::CHIEFTAIN_TOOL_INSPECT_Tick | 0x00dace20 | 0x00dacdb0 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:8819 |
| SP::TRIBE_REPAIR_Tick | 0x00db24c0 | 0x00db2450 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:10891 |

**Tribe tool damage, hits and repair**

- What the game does: Tool TakeHit (00c9d670) applies damage to the tool's combatant; in tribe mode it posts hit event 0x530cf04 to the owner while the tool survives and 0x530cf05 when it is destroyed. A separate function (00c9d5b0) plays a destroy effect chosen by tool type (0x498ef2b for types 4,5,6,9, otherwise 0x498ef2a). Repair restores a tool at a tuned rate after a delay. UpdateDamageState on the view shows a damage effect (0x4a6b8058).
- What a mod could do: Change how much damage tools and huts take; repair tools on demand; react to a tool being hit; set damage visuals.
- Suggested Luau API: `tribe.tool.repair(tool) ; ribosome.on('tribe.tool.hit', fn)`
- Access: tuning, hook, write-field, call. Value / difficulty: high / medium.
- Trust: verified in code by the review. TakeHit and Repair are partial: the code is complete enough to read but not proven byte-exact. Damage formula not fully checked. Not tried in game.
- Review note: Corrected. 00c9d670 is the tool TakeHit: it forwards to the combatant, then (tribe mode only) posts hit event 0x530cf04 to the owner when still alive, or 0x530cf05 when destroyed. 00c9d5b0 is not the hit; it plays a one-shot effect when the tool is destroyed, tag 0x498ef2b for tool types 4,5,6,9 else 0x498ef2a. Tuning keys 0x03a26421-4, 0x51697a01 and 0x04acac4d confirmed in cTribeTuningData::Init.
- Ribosome: Ribosome already has combat hit events with changeable damage. Whether a tool hit passes through that path is not confirmed by the review.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeTool::TakeHit | 0x00c9d670 | 0x00c9d800 | partial | src/game/SPGonzago/SPTribeTool.cpp:1066 |
| SP::cTribeTool::Repair | 0x00c9d5b0 | 0x00c9d740 | partial | src/game/SPGonzago/SPTribeTool.cpp:1046 |
| SP::cTribeToolView::HandleSimulationUpdate | 0x00e934f0 | 0x00e934d0 | partial | src/game/SPGonzago/SPTribeToolView.cpp:506 |

**Ability gating by tool ownership and nearby tool object**

- What the game does: In tribe mode, F_d201f0 decides whether an ability can be used. Ability types 5, 6 and 7 need the player tribe to own tool 4, 5 or 6; types 43, 58 and 59 need tool 1, 2 or 3. Then the terrain cursor is scanned for a nearby creature object whose tool type matches. Outside tribe mode, or when mFieldC is 4, it returns allowed; any other ability type is blocked in tribe mode.
- What a mod could do: Add a custom ability and tie it to a tool, change which tool unlocks an ability, or remove the nearby-tool requirement.
- Suggested Luau API: `ribosome.on('ability.check', fn(ability) -> allowed)`
- Access: hook, read-field. Value / difficulty: high / medium.
- Trust: verified in code by the review. Ability type numbers are the game's own enum values, not named. Not tested in game.
- Review note: Corrected. The switch is on (mType - 5): ability types 5,6,7 need tools 4,5,6 and types 43,58,59 (cases 38,53,54) need tools 1,2,3; the original text wrongly listed 38/53/54. Outside tribe mode it returns 1 (allowed), and mFieldC==4 also returns 1; any other type returns 0 (blocked) in tribe mode. The player tribe must own the tool, then a terrain-cursor creature (cast 0x4f176642) must hold a matching tool type.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00d201f0 | 0x00d201f0 | equivalent | src/game/SPGonzago/_at_00d20000.cpp:277 |
| - | 0x00d48b00 | 0x00d48ab0 | exact | src/game/SPGonzago/_at_00d40000.cpp:138 |

**Tribe tool model and rotation sound**

- What the game does: UpdateModel refreshes the tool's visual model. UpdateRotationSound plays or stops the sound while the tool rotates. MakeView creates the view object for a tool's game data and attaches it.
- What a mod could do: Swap or resize the tool model; change tool sounds.
- Suggested Luau API: `tribe.toolView.setScale(tool, ratio)`
- Access: tuning, hook. Value / difficulty: low / easy.
- Trust: not checked in code by the review (taken from the first pass). Partial function (MakeView). Visual-only; not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeToolView::UpdateModel | 0x00c91a40 | 0x00c91bd0 | exact | src/game/SPGonzago/SPTribeToolView.cpp:411 |
| SP::cTribeToolView::UpdateRotationSound | 0x00d0c170 | 0x00d0c1b0 | equivalent | src/game/SPGonzago/SPTribeToolView.cpp:448 |
| SP::cTribeToolView::MakeView | 0x00e93380 | 0x00e93360 | partial | src/game/SPGonzago/SPTribeToolView.cpp:456 |

### Huts, spears and combat

Hit handling for the hut and thrown spears, plus fear behaviour.

**Tribe hut hit and destruction**

- What the game does: cTribeHut::TakeHit applies a hit to the hut's combatant. In space mode the damage is multiplied by 20.0. If the hut survives, it logs the hit (FUN_00c8e720), has the hut's noun handle the hit with event id 0x530cf04, records a relationship event, and stimulates nearby citizens that are not already engaged (scaled by probe radius). If the hut is destroyed, it posts message 0x4b3370f and removes its noun.
- What a mod could do: Change hut toughness per mode; react to a hut being hit or destroyed; change which citizens respond.
- Suggested Luau API: `ribosome.on('tribe.hut.hit', fn(hut, dmg)) / ribosome.on('tribe.hut.destroyed', fn) / tuning.get('hut.damage.*')`
- Access: hook, event, write-field, tuning. Value / difficulty: high / medium.
- Trust: verified in code by the review. TakeHit is partial: the destroyed branch and the citizen stimulation loop are only partly read. The row for 00c9bf30 is named NoteTerrainChange in the batch TSV, but the decompile comment reads as an empire-color update; confirm before exposing. Not run in game.
- Review note: Read TakeHit. Matches (x20 in space mode, 0x530cf04 hit event, stimulates citizens). Note the 00c9c680 RefreshModelProps body (hut damage property keys) is a cTribeTool method per the source, not hut. Destroy message 0x4b3370f not found in the lines read.
- Ribosome: Ribosome already has combat hit events with changeable damage. Whether a hut hit passes through that path is not confirmed by the review.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeHut::TakeHit | 0x00c9c8a0 | 0x00c9ca30 | partial | src/game/SPGonzago/SPTribeHut.cpp:1126 |
| SP::cTribeHut::RefreshModelProps | 0x00c9c680 | 0x00c9c810 | equivalent | src/game/SPGonzago/SPTribeHut.cpp:1090 |
| SP::cTribeHut::SetPosition | 0x00c9c500 | 0x00c9c690 | exact | src/game/SPGonzago/SPTribeHut.cpp:1049 |
| SP::cTribeHut::NoteTerrainChange | 0x00c9bf30 | 0x00c9c0c0 | exact | src/game/SPGonzago/SPTribeHut.cpp:920 |

**Hut location, upgrade level and hut model**

- What the game does: GetHutLocation finds where the tribe hut sits. UpgradeHut (slice-backed) raises the hut's upgrade level (mUpgradeLevel) and changes the hut. ChooseNewHutModel picks the model for a new hut. UpdateGridAndHutArea recomputes the build grid around the hut.
- What a mod could do: Force a hut upgrade; read hut position for a camera or marker; change which hut model a tribe uses.
- Suggested Luau API: `game.tribe.hut(); game.tribe.upgradeHut(); ribosome.on('tribe.hut_upgraded', fn)`
- Access: call, read-field, write-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Upgrade path depends on tool and food checks not fully read. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::GetHutLocation | 0x00c91190 | 0x00c91320 | equivalent | src/game/SPGonzago/SPTribe.cpp:5336 |
| SP::cTribe::UpgradeHut | 0x00c919e0 | 0x00c91b70 | exact | match/slices/s00c90b40/s00c90b40.cpp |
| SP::cTribe::ChooseNewHutModel | 0x00c99c30 | 0x00c99dc0 | equivalent | src/game/SPGonzago/SPTribe.cpp:7691 |
| SP::cTribe::UpdateGridAndHutArea | 0x00c99550 | 0x00c996e0 | equivalent | src/game/SPGonzago/SPTribe.cpp:7474 |

**Thrown spear hits and damage**

- What the game does: cSpear::Update moves a spear projectile along its last movement segment. It runs a combat line test from the last position along the movement direction (using the spear's footprint radius). If it hits a combatant it is damaged; if it hits nothing and the test returns the terrain or miss case, it spawns a splash or notifies the owner tribe. The thrower is a creature citizen whose tribe gets the result.
- What a mod could do: Change spear reach or hit behaviour; react when a spear hits a creature or terrain; add custom projectile hits for tribe creatures.
- Suggested Luau API: `ribosome.on('spear.hit', fn)`
- Access: hook, call. Value / difficulty: medium / hard.
- Trust: not checked in code by the review (taken from the first pass). Damage amount is not fully read (only the hit path is in view). Not tested.
- Review note: Not opened; kept as given.
- Ribosome: Ribosome already has combat hit events with changeable damage. Whether a thrown spear hit passes through that path is not confirmed by the review.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSpear::Update | 0x00c91ca0 | 0x00c91e30 | equivalent | src/game/SPGonzago/SPTribe.cpp:5557 |

**Flee and cower behaviors**

- What the game does: TRIBE_FLEE_Tick runs a flee behavior: a citizen moves away from a threat. TRIBE_COWER_Activate starts a cower animation state. These are triggered from the danger stimuli.
- What a mod could do: Tune fleeing and cowering for tribe citizens; make a species cower or flee.
- Suggested Luau API: `game.tribe.flee.setSpeed(v)`
- Access: hook, tuning. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::TRIBE_FLEE_Tick | 0x00daf2e0 | 0x00daf270 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:9744 |
| SP::TRIBE_COWER_Activate | 0x00daf620 | 0x00daf5b0 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:9827 |
| SP::TRIBE_HELD_PANIC_Activate | 0x00db1c10 | 0x00db1ba0 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:10608 |

### Food, gathering, fishing, animals, healing and social behaviour

The food economy and the social behaviours of tribe citizens.

**Food amount and food mat**

- What the game does: The tribe holds food in a food mat (mpFoodMat, 0x260). Tribe_GetFood-style reads take the food count, and the Init path seeds food from the species (g_Species.GetFood()) when the amount is the default 0x29a. The bundle manager receives food bundles: 85% of the food goes to a bundle with a 1000 radius and 15% goes to a second bundle, then a tribe message is posted.
- What a mod could do: Change the starting food for a tribe; add or remove food from the food mat; react to food bundles.
- Suggested Luau API: `game.tribe.food(); game.tribe.addFood(n); ribosome.on('message', fn)`
- Access: read-field, write-field, message, call. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). The message-post at SPTribe.cpp:7984 is inside a long Init body; the owning function is inferred from line ranges (no comment marker found between 7900 and 7984). Message ID is a runtime value. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::Init | 0x00c9a100 | 0x00c9a290 | equivalent | src/game/SPGonzago/SPTribe.cpp:7857 |

**Tribe eat and get-tool behaviors**

- What the game does: TRIBE_EAT_Tick chooses a food tool from the tribe inventory when the current target is missing or invalid, swaps it in, and runs the eat sequence (checks the tool's stock and hunger). TRIBE_GET_TOOL_Tick and its deactivate handle picking up a tool. TRIBE_EAT_Activate (in a match slice) starts the eat.
- What a mod could do: Change what citizens eat and how they pick food; alter hunger rules; add a food source.
- Suggested Luau API: `ribosome.on('tribe.eat', fn(citizen, food))`
- Access: hook, read-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the food-selection test is partly inferred.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::TRIBE_EAT_Tick | 0x00dabdf0 | 0x00dabd80 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:8202 |
| SP::TRIBE_GET_TOOL_Tick | 0x00dab1f0 | 0x00dab4a0 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:8083 |
| SP::TRIBE_GET_TOOL_Deactivate | 0x00dafd90 | 0x00dafd20 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:10032 |
| SP::TRIBE_EAT_Activate | 0x00db0b80 | 0x00db0b10 | exact | match/slices/s00db0b80/s00db0b80.cpp |

**Gather fruit and fruit trees**

- What the game does: GetClosestGroundFruit searches for fruit within 5.0 (kFive) of the gatherer. PickFruitTarget picks a ground fruit first, then a nearby fruit tree, then a bound node. SP_BindFruitNode attaches a fruit node to a gatherer. TRIBE_GATHER_Tick carries gathered fruit to the bundle, failing when the gather count passes a limit (property 0x78f4963a), and goes idle when the bundle is full; it also applies tool order 0x30000 and reacts to hunger below a threshold.
- What a mod could do: Change gather radius and fruit choice; add a fruit source; tune how much a tribe can gather.
- Suggested Luau API: `tuning.get('tribe.gather.count') / game.tribe.gather.nearestFruit(citizen)`
- Access: hook, tuning, read-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the drop and heal states inside the gather tick are only partly traced.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetClosestGroundFruit | 0x00d75e00 | 0x00d75d70 | exact | src/game/SPGonzago/SPTribeGameBehaviorGather.cpp:866 |
| SP::PickFruitTarget | 0x00d75f40 | 0x00d75eb0 | exact | src/game/SPGonzago/SPTribeGameBehaviorGather.cpp:912 |
| SP::SetTreeTarget | 0x00d754b0 | 0x00d75420 | exact | src/game/SPGonzago/SPTribeGameBehaviorGather.cpp:461 |
| SP::PickNearbyFruitTree | 0x00d75c40 | 0x00d75bb0 | equivalent | src/game/SPGonzago/SPTribeGameBehaviorGather.cpp:774 |
| SP::TRIBE_GATHER_Tick | 0x00d76000 | 0x00d75f70 | equivalent | src/game/SPGonzago/SPTribeGameBehaviorGather.cpp:949 |
| SP::TRIBE_GATHER_Deactivate | 0x00d755b0 | 0x00d75520 | exact | src/game/SPGonzago/SPTribeGameBehaviorGather.cpp:528 |

**Fishing hot spots near water**

- What the game does: Tribe-level fishing: static hot-spot list, timer and end time (sFishHotSpots, sFishTimer, sFishEndTime). FishingHotSpot::SetupArea (partial) creates a splash effect and an interactable at a water position when in tribe mode. HotSpotsUpdate and HotSpotDeltaFish keep the spots updated as water changes. GetClosestWater finds the nearest water to the tribe.
- What a mod could do: Add fishing spots at a chosen position; read fish hot spot timers; react to a fish catch or a spot being set up.
- Suggested Luau API: `game.tribe.addFishingSpot(pos); game.fishing.endTime()`
- Access: call, read-field, write-field, event. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Not every fishing path is read; SetupArea is partial. The TSV name for 00c9b6d0 says FishingRegister but the body is a fish-target refresh. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cFishingHotSpot::SetupArea | 0x00c91030 | 0x00c911c0 | partial | src/game/SPGonzago/SPTribe.cpp:5284 |
| SP::cTribe::SetupHotSpot | 0x00c9afb0 | 0x00c9b140 | equivalent | src/game/SPGonzago/SPTribe.cpp:8020 |
| SP::cTribe::HotSpotsUpdate | 0x00c9b740 | 0x00c9b8d0 | equivalent | - |
| SP::cTribe::HotSpotDeltaFish | 0x00c9ae30 | 0x00c9afc0 | exact | match/slices/s00c9ae30/s00c9ae30.cpp |
| SP::cTribe::GetClosestWater | 0x00c8fe20 | 0x00c8ffb0 | equivalent | src/game/SPGonzago/SPTribe.cpp:5024 |
| SP::cTribe::FishingRegister | 0x00c9b6d0 | 0x00c9b860 | exact | src/game/SPGonzago/SPTribe.cpp:8117 |

**Fishing spot and fish interaction**

- What the game does: FindSpot picks a fishing spot for a tribe; cTribeGameBehaviorFish manages agents, AddAgent and RemoveAgent, CanJoin, and Action. Constants kFishA, kFishB, kFishC are tuning values. The eat boost of 0.07 (0x013ec4bc) raises a fish's eating effect.
- What a mod could do: Move or add fishing spots; change fish catch rules; read which creature is fishing.
- Suggested Luau API: `game.tribe.fishing.spots() / tuning.set('fish.eatBoost', 0.07)`
- Access: hook, tuning, read-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the fish constants have no names in the decompile.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::FindSpot | 0x00c98750 | 0x00c988e0 | exact | src/game/SPGonzago/SPTribeGameBehaviorFish.cpp:782 |
| SP::cTribeGameBehaviorFish::CanJoin | 0x00d72c30 | 0x00d72ba0 | equivalent | src/game/SPGonzago/SPTribeGameBehaviorFish.cpp:914 |
| SP::cTribeGameBehaviorFish::AddAgent | 0x00d73ca0 | 0x00d73c10 | exact | match/slices/s00d73090/s00d73090.cpp |
| SP::cTribeGameBehaviorFish::RemoveAgent | 0x00d73ec0 | 0x00d73e30 | exact | match/slices/s00d73090/s00d73090.cpp |
| SP::cTribeGameBehaviorFish::Action | 0x00d74060 | 0x00d73fd0 | equivalent | src/game/SPGonzago/SPTribeGameBehaviorFish.cpp:1041 |
| SP::cTribeGameBehaviorFish::CalledByStimulus | 0x00d75400 | 0x00d75370 | exact | src/game/SPGonzago/SPTribeGameBehaviorFish.cpp:1534 |

**Domesticate animal and herd check**

- What the game does: DomesticateAnimal checks whether a creature can join a tribe's herd: it walks the herd list, counts eligible members, and compares a per-creature float field to decide if the animal is accepted. TribeSlotValidation runs the same herd logic for slot validation. The domesticate activate, tick and deactivate functions run the behavior around it.
- What a mod could do: Allow or block domestication of an animal; change how many animals a tribe can keep; change the tame stimulus.
- Suggested Luau API: `game.tribe.canDomesticate(animal) / ribosome.on('animal.domesticated', fn)`
- Access: hook, call, tuning. Value / difficulty: high / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; herd-count limit is inferred from the loop, not confirmed against a tuning value.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::DomesticateAnimal | 0x00db5e80 | 0x00db5e10 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:12114 |
| SP::TribeSlotValidationFunc | 0x00db4a60 | 0x00db49f0 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:12023 |
| SP::TRIBE_DOMESTICATE_Tick | 0x00dad390 | 0x00dad320 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:8959 |
| SP::TRIBE_DOMESTICATE_Activate | 0x00db1e70 | 0x00db1e00 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:10650 |
| SP::TRIBE_DOMESTICATE_Deactivate | 0x00db1fb0 | 0x00db1f40 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:10688 |

**Domesticated animal herd and pen**

- What the game does: InitDomesticatedAnimalsHerd sets up the herd of tamed animals for the tribe. GetDomesticatedAnimalsPen returns the pen. The egg pen food value (mEggPenFoodValue) says how much food an egg pen gives.
- What a mod could do: Give a tribe a herd at start; change the food value of eggs in the pen; read how many animals are penned.
- Suggested Luau API: `game.tribe.herd(); game.tribe.eggPenFoodValue(v)`
- Access: read-field, write-field, call. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Herd content and spawn rules are not read. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::InitDomesticatedAnimalsHerd | 0x00c8fef0 | 0x00c90080 | equivalent | src/game/SPGonzago/SPTribe.cpp:5049 |
| SP::cTribe::GetDomesticatedAnimalsPen | 0x00c8fed0 | 0x00c90060 | exact | match/synth/thiscall_field_getter.cpp |

**Collect eggs and baby behavior**

- What the game does: TRIBE_COLLECT_EGGS_Tick gathers eggs when a threshold property (0xd2078a9b, default 10.0) is met. TRIBE_BABY_FEAR_Activate and Tick (in BabyPlay) make babies flee and cry when afraid; TRIBE_BABY_FOOD_CRY_Tick makes them cry for food; EAT_EGG_Tick (SPEatEgg.obj) handles eating an egg.
- What a mod could do: Change egg-collecting threshold; add baby reactions; hook egg eating.
- Suggested Luau API: `ribosome.on('tribe.egg.eaten', fn) / tuning.get('tribe.eggs.threshold')`
- Access: hook, tuning, event. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the egg-eating tick is in a separate object file.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::TRIBE_COLLECT_EGGS_Tick | 0x00db1790 | 0x00db1720 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:10535 |
| SP::TRIBE_BABY_FEAR_Activate | 0x00d71eb0 | 0x00d71e20 | exact | src/game/SPGonzago/SPTribeGameBehaviorBabyPlay.cpp:602 |
| SP::TRIBE_BABY_FEAR_Tick | 0x00d72100 | 0x00d72070 | equivalent | src/game/SPGonzago/SPTribeGameBehaviorBabyPlay.cpp:538 |
| SP::TRIBE_BABY_FOOD_CRY_Tick | 0x00d71fa0 | 0x00d71f10 | equivalent | src/game/SPGonzago/SPTribeGameBehaviorBabyPlay.cpp:505 |
| SP::EAT_EGG_Tick | 0x00d71780 | 0x00d716f0 | equivalent | src/game/SPGonzago/SPTribeGameBehaviorBabyPlay.cpp:627 |

**Heal self and heal other**

- What the game does: TRIBE_HEAL_OTHER_Tick heals another citizen, reading heal amount from a property (0x83028513, default 60) and a range vector (0x1e6bcc1d, default 1 to 5). TRIBE_HEAL_SELF_Tick heals the citizen itself, and TRIBE_HEAL_OTHER_Deactivate tears down the heal.
- What a mod could do: Change heal strength through property edits; add a heal reaction; read heals as events.
- Suggested Luau API: `tuning.get('tribe.heal.amount') / game.tribe.heal(citizen, amount)`
- Access: tuning, read-field, write-field. Value / difficulty: medium / easy.
- Trust: not checked in code by the review (taken from the first pass). Static reading only. Heal self is complete-not-exact, so its body may differ from the retail build in small ways.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::TRIBE_HEAL_OTHER_Tick | 0x00db9b30 | 0x00db9ac0 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:13470 |
| SP::TRIBE_HEAL_SELF_Tick | 0x00daf820 | 0x00daf7b0 | complete-not-exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:9916 |
| SP::TRIBE_HEAL_OTHER_Deactivate | 0x00daf780 | 0x00daf710 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:9889 |

**NPC gift giving**

- What the game does: TRIBE_NPC_GIFT_Activate starts a gift: it draws a gift action circle effect (Simulator/GiftActionCircle), gets a tribe reference, and TRIBE_NPC_GIFT_Tick runs the walk to the goal and gift effect. Timing uses properties 0xc492c89f, 0x191dcad8, and 0x84f97568.
- What a mod could do: Change gift timing; swap gift visuals; add a gift reaction.
- Suggested Luau API: `game.tribe.gift.on(fn) / tuning.set('gift.*')`
- Access: hook, tuning, event. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the property meanings are inferred from the calls.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::TRIBE_NPC_GIFT_Activate | 0x00db0130 | 0x00db00c0 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:10053 |
| SP::TRIBE_NPC_GIFT_Tick | 0x00db33d0 | 0x00db3360 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:11341 |

**Mate order**

- What the game does: TRIBE_MATE_Activate inserts or finds a Mate node in the order manager with the name Mate, marks the citizen as interacting, plays its mate tool effect, and locks locomotion. TRIBE_MATE_Tick is complete-not-exact; TribeStealBabyTick in the same file returns 1 (decompile stub, meaning unknown).
- What a mod could do: Hook when two citizens mate; change mate rules; note the baby-steal stub as a disabled feature.
- Suggested Luau API: `ribosome.on('tribe.mate.start', fn(a, b))`
- Access: hook, event. Value / difficulty: medium / easy.
- Trust: verified in code by the review. Static reading only; TribeStealBabyTick returns 1 in the decompile, which may be an unfinished stub.
- Review note: Read Activate. Matches. Removed the claim that baby stealing is turned off: TribeStealBabyTick returning 1 is just a decompile stub of unknown meaning.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::TRIBE_MATE_Activate | 0x00d77510 | 0x00d77480 | exact | src/game/SPGonzago/SPTribeGameBehaviorMate.cpp:96 |
| SP::TRIBE_MATE_Tick | 0x00d77680 | 0x00d77600 | complete-not-exact | src/game/SPGonzago/SPTribeGameBehaviorMate.cpp:141 |

**Party (dance) interaction**

- What the game does: cTribeGameBehaviorParty runs a party: CanJoin checks whether an agent (a creature or a party target) may join; PreAction and PostAction set up and clean up the party; AddAgent and RemoveAgent manage the attendee map; Action moves attendees to the party spot. Dance moves are a fixed table of seven animation ids.
- What a mod could do: Add or change dance moves; change who can join a party; hook party start and end.
- Suggested Luau API: `ribosome.on('tribe.party.start', fn) / game.tribe.party.danceMoves = {...}`
- Access: hook, write-field, tuning. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). RemoveAgent is partial, so its cleanup path is less certain. The dance table holds raw ids; adding a move needs a new animation id that exists in the game data.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeGameBehaviorParty::CanJoin | 0x00d78e90 | 0x00d78e10 | exact | src/game/SPGonzago/SPTribeGameBehaviorParty.cpp:746 |
| SP::cTribeGameBehaviorParty::PreAction | 0x00d78f50 | 0x00d78ed0 | exact | src/game/SPGonzago/SPTribeGameBehaviorParty.cpp:778 |
| SP::cTribeGameBehaviorParty::PostAction | 0x00d79000 | 0x00d78f80 | exact | src/game/SPGonzago/SPTribeGameBehaviorParty.cpp:819 |
| SP::cTribeGameBehaviorParty::AddAgent | 0x00d793e0 | 0x00d79360 | exact | src/game/SPGonzago/SPTribeGameBehaviorParty.cpp:952 |
| SP::cTribeGameBehaviorParty::RemoveAgent | 0x00d79270 | 0x00d791f0 | partial | src/game/SPGonzago/SPTribeGameBehaviorParty.cpp:902 |
| SP::cTribeGameBehaviorParty::Action | 0x00d79470 | 0x00d793f0 | equivalent | src/game/SPGonzago/SPTribeGameBehaviorParty.cpp:973 |

**Worship a planetary artifact**

- What the game does: WORSHIP_ARTIFACT_Decide picks an artifact to worship: it bails if a worship stimulus is already playing (slot 0x40000), otherwise it looks at tribe members and the planetary artifact, using a worship stimulus value of 60.0 (0x013ebc4c).
- What a mod could do: Make tribes worship a custom artifact; tune worship priority.
- Suggested Luau API: `game.tribe.worship.target(artifact)`
- Access: hook, tuning. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the artifact-selection branch is not fully traced.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::WORSHIP_ARTIFACT_Decide | 0x00dae420 | 0x00dae3b0 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:9336 |

**Social action and call interaction**

- What the game does: CALL_INTERACTION_Activate starts a call interaction, reads a tuning value (0x9c37dc, default not checked) and uses the order manager. The social query used for interactions is configured with SocialPower.
- What a mod could do: Tune social call range; create custom social actions.
- Suggested Luau API: `tuning.get('tribe.call.range')`
- Access: tuning, call. Value / difficulty: low / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the default value is not verified.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CALL_INTERACTION_Activate | 0x00daeee0 | 0x00daee70 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:9681 |

**Group movement goals and herd update**

- What the game does: cGroupMovement manages a herd of citizens: AddEntity, UpdateGoals, and UpdateMovementGroups run each frame to set destinations for the group; ChooseDestinationPoint picks an idle wander spot around a tool position, with a random spot when no hint exists; the MOVE activate and deactivate functions start and stop movement.
- What a mod could do: Redirect a whole herd; read herd membership; change wander spread.
- Suggested Luau API: `game.tribe.herd(citizen).setGoal(pos) or tuning.set('herd.maxSpeed', 0.6)`
- Access: hook, write-field, tuning. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Speed globals come from decompile globals; their real use in the game has not been checked in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGroupMovement::UpdateGoals | 0x00db86a0 | 0x00db8630 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:12945 |
| SP::UpdateMovementGroups | 0x00db90c0 | 0x00db9050 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:13148 |
| SP::cGroupMovement::AddEntity | 0x00db6ef0 | 0x00db6e80 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:12732 |
| SP::MOVE_Deactivate | 0x00db7050 | 0x00db6fe0 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:12767 |
| SP::IDLE_memory_block::ChooseDestinationPoint | 0x00db7d60 | 0x00db7cf0 | exact | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:12854 |
| SP::MOVE_Tick | 0x00db7190 | 0x00db7120 | equivalent | - |
| SP::cGroupMovement::cGroupMovement | 0x00db6c50 | 0x00db6be0 | equivalent | src/game/SPGonzago/SPTribeBehaviorTrees.cpp:12642 |

### Badges, goals and relationships

Progress systems and the tribe to player relationship.

**Badge (achievement) system**

- What the game does: The badge manager holds each badge's status (0 locked, 1 unlocked), a stage counter (incremented per master badge part), and a prerequisite chain. UnlockBadge sets status, records a telemetry item, clears the prerequisite, and removes the badge card from the mission card panel if it is current. OnTick runs each game tick unless a comm screen, a UI, a pause or an avatar state blocks it. For each badge in the 'requires' state it checks a requirement list: when all requirements are met it unlocks the badge (unless suppressed). TrackEvent adds to an event count (the hint map). Badge images change with the event count.
- What a mod could do: Unlock or lock badges from a mod, react to a badge unlock, read progress, or add badges that follow the same requirement list.
- Suggested Luau API: `game.badges.unlock(id); game.badges.status(id); ribosome.on('badge.unlocked', fn(id)); game.badges.track(id, count)`
- Access: write-field, read-field, event, call. Value / difficulty: high / medium.
- Trust: not checked in code by the review (taken from the first pass). TestRequirement in this decompile always returns 0 and has no body, so badges with a requirement need >0 never pass that check through this path. Check that before relying on requirement-based unlocks; it may be how the shipped game behaves. The badge name and description keys are resolved through the property list. Not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPBadgeManager::UnlockBadge | 0x00fe5a20 | 0x00fe58b0 | equivalent | src/game/SPGonzago/SPBadgeManager.cpp:1215 |
| SP::cSPBadgeManager::OnTick | 0x00fe6490 | 0x00fe6320 | equivalent | src/game/SPGonzago/SPBadgeManager.cpp:1423 |
| SP::cSPBadgeManager::TrackEvent | 0x00fe5430 | 0x00fe52c0 | exact | src/game/SPGonzago/SPBadgeManager.cpp:1141 |
| SP::cSPBadgeManager::TestRequirement | 0x00fe55b0 | 0x00fe5440 | exact | src/game/SPGonzago/SPBadgeManager.cpp:1206 |
| SP::cSPBadgeManager::GetBadgeImageKey | 0x00fe5520 | 0x00fe53b0 | exact | src/game/SPGonzago/SPBadgeManager.cpp:1181 |
| SP::cSPBadgeManager::GetBadgeName | 0x00fe4710 | 0x00fe4700 | exact | src/game/SPGonzago/SPBadgeManager.cpp:1029 |
| SP::cSPBadgeManager::GetBadgeDescription | 0x00fe47a0 | 0x00fe4790 | exact | src/game/SPGonzago/SPBadgeManager.cpp:1046 |

**Badge save format and event map**

- What the game does: The badge manager saves its maps with WriteSTLMap helpers: badge status, stage and event counts, with the event map keyed by an event-type enum (eBadgeEventType). Read reloads them. A EventMap computes a score per ID, a rounded score and a weighted total, and formats scores for display.
- What a mod could do: Read or write badge progress, or compute the weighted score for a mod's own display.
- Suggested Luau API: `game.badges.progress(id)`
- Access: read-field, write-field. Value / difficulty: medium / easy.
- Trust: not checked in code by the review (taken from the first pass). Score weighting is from the decompile only. Not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::WriteSTLMapT<eastl::map<enum SP::cSPBadgeManager::eBadgeEventType,int,eastl::less<enum SP::cSPBadgeManager::eBadgeEventType>,eastl::allocator>,enum SP::cSPBadgeManager::eBadgeEventType> | 0x00fe3fd0 | 0x00fe3fc0 | exact | src/game/SPGonzago/SPBadgeManager.cpp:827 |
| - | 0x00fe3d30 | 0x00fe3d20 | exact | src/game/SPGonzago/SPBadgeManager.cpp:721 |

**Tribe goal progress and tribe upgrade tier**

- What the game does: IncrementGoalProgress is called from HandleSimulationUpdate every 60 s of timer A (it also posts message 0x445f729); it marks the last record in the goal history done. UpgradePlayerTribe picks the first tier index whose property-array value is <= the float at sphere+0x10F0, then sets three flags (0x575E6E1..3).
- What a mod could do: Read goal progress; force a tribe upgrade tier; add a goal-driven reward; detect a goal completing.
- Suggested Luau API: `tribe.goals.progress() ; tribe.upgrade(tier) ; ribosome.on('tribe.goal.progress', fn)`
- Access: read-field, write-field, event. Value / difficulty: medium / medium.
- Trust: verified in code by the review. UpgradePlayerTribe and IncrementGoalProgress are complete but not byte-exact; the tier meaning of the flags is a guess. Goal enum values are not listed. Not tried in game.
- Review note: Corrected. UpgradePlayerTribe picks the first index i whose property-array value is <= the float at sphere+0x10F0 (offset used in the function body), then unconditionally sets the three flags if the sphere and game data exist. IncrementGoalProgress fires from HandleSimulationUpdate when timer A passes 60000 ms (it also posts message 0x445f729) and marks the last history record done. Tier meaning is a guess; value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeModeStrategy::IncrementGoalProgress | 0x00cdab10 | 0x00cdac90 | complete-not-exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:7092 |
| SP::cTribeModeStrategy::UpgradePlayerTribe | 0x00cda370 | 0x00cda4f0 | complete-not-exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:7060 |
| SP::cTribeModeStrategy::HandleSimulationUpdate | 0x00cdef00 | 0x00cdf080 | equivalent | src/game/SPGonzago/SPTribeModeStrategy.cpp:8542 |
| SP::WriteSTLSequenceT<eastl::vector<enum SP::tTribeGoalType,eastl::sp_vector_allocator> > | 0x00cd58d0 | 0x00cd5a50 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:5641 |

**Tribe to player relationship setup and relationship events**

- What the game does: InitRelationships registers the tribe with the noun manager (if its class id is 2 or lower) and creates its terrain link if none exists. The debug tooltip (GetDebugToolTip) pulls relationship values and events from the relationship manager, and CalculateRelationshipEvent computes an event's value per pair of tribe and player.
- What a mod could do: Read the current tribe to player relationship; seed relationships; react when relationship events are computed.
- Suggested Luau API: `game.tribe.relationship(player) -> number`
- Access: read-field, write-field, call. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Relationship math lives in the relationship manager, not read here. Debug tooltip strings are debug-only text. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::InitRelationships | 0x00c8e4f0 | 0x00c8e680 | exact | src/game/SPGonzago/SPTribe.cpp:4116 |
| SP::cTribe::GetDebugToolTip | 0x00c94470 | 0x00c94600 | equivalent | src/game/SPGonzago/SPTribe.cpp:6281 |

### UI, input, effects, text and saves

Selection, panels, map icons, effects, text tokens, debug helpers and save data.

**Tribe selection and cursor input**

- What the game does: SetTribeMode switches the tribe input mode with a target and extra data. Init sets up the input owner. The HandleMessage path picks what the cursor is over by noun kind (tribe, citizen, hut, tool, nest) and shows the selection radius (ShowSelection, default gather radius 10.0). A tutorial tool price is read through GetTutorialToolPrice. A property threshold 0xfd444753 gates some selections.
- What a mod could do: Change what a player can select in tribe mode; add a selection radius; read the selected noun; price a tutorial tool.
- Suggested Luau API: `ribosome.on('tribe.select', fn(noun)) / game.tribe.setMode(mode, target)`
- Access: hook, message, tuning, read-field. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; the mode numbers and the message meanings are inferred.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00cd07c0 | 0x00cd0940 | exact | src/game/SPGonzago/SPTribeInputStrategy.cpp:520 |
| SP::cTribeInputStrategy::Init | 0x00cd0aa0 | 0x00cd0c20 | equivalent | src/game/SPGonzago/SPTribeInputStrategy.cpp:581 |
| SP::cTribeInputStrategy::HandleMessage | 0x00cd1be0 | 0x00cd1d60 | equivalent | - |
| - | 0x00cd16a0 | 0x00cd1820 | exact | src/game/SPGonzago/SPTribeInputStrategy.cpp:948 |

**Tribe chat areas and selection**

- What the game does: SetupChatAreas builds chat areas around the tribe when its tool list exists. NotifyToolSelection, the selectable-object vector (GetSelectableObjectVector) and the member vector let the UI know which peons can be selected.
- What a mod could do: Read which peons are selectable; trigger chat or speech areas.
- Suggested Luau API: `game.tribe.selectable()`
- Access: read-field, call. Value / difficulty: low / medium.
- Trust: not checked in code by the review (taken from the first pass). Complete but not byte-exact. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::SetupChatAreas | 0x00c95af0 | 0x00c95c80 | complete-not-exact | src/game/SPGonzago/SPTribe.cpp:6704 |
| SP::cTribe::GetSelectableObjectVector | 0x00c8e590 | 0x00c8e720 | exact | match/synth/thiscall_field_addr_getter.cpp |

**Posse panel and item sorting**

- What the game does: cPosseSet keeps the posse (group) UI items: AddItem and RemoveItem add or drop a citizen from the panel, GetPosseSortIndex orders them, and SetItemIconFromProfile sets an item icon from the species profile. UpdatePosition and SetPosseActivity move and highlight them. SetInstancesVisible and SetGlobalUIVisibility toggle the panel.
- What a mod could do: Add a custom posse icon from a species profile; read which citizens are in the posse; hide or show the tribe UI.
- Suggested Luau API: `game.ui.posse.items() / game.ui.posse.setVisible(bool)`
- Access: read-field, write-field, call. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; UI-window ownership is inferred.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPosseSet::AddItem | 0x00cc8ed0 | 0x00cc9050 | exact | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:1269 |
| SP::cPosseSet::RemoveItem | 0x00cc9040 | 0x00cc91c0 | exact | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:1319 |
| SP::GetPosseSortIndex | 0x00cc8830 | 0x00cc89b0 | exact | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:1150 |
| SP::cTribeDisplayStrategy::SetItemIconFromProfile | 0x00cc8a30 | 0x00cc8bb0 | exact | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:1230 |
| SP::cTribeDisplayStrategy::SetGlobalUIVisibility | 0x00cc93b0 | 0x00cc9530 | exact | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:1456 |
| SP::cTribeDisplayStrategy::SetPosseActivity | 0x00cca5b0 | 0x00cca730 | equivalent | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:2151 |

**Spears, targeted effects and selection messages**

- What the game does: UpdateSpears and SetGroundSpearTransform place spear markers for tribe defense. UpdateTargetedNPCEffects and UpdateTargetedTreeEffects draw effects on the current target. SendSelectMessage and MaintainSelectionState post select messages and keep selection state. NoteTribeMemberAdded and NoteTribeMemberDestroyed keep the UI in step with membership changes.
- What a mod could do: React to tribe selection; change spear or target visuals; react to a member joining or dying in the UI.
- Suggested Luau API: `ribosome.on('tribe.select', fn) / ribosome.on('tribe.member.added', fn)`
- Access: hook, event, call. Value / difficulty: low / medium.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; partial and complete-not-exact entries may differ from retail.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeDisplayStrategy::UpdateSpears | 0x00cc9cd0 | 0x00cc9e50 | exact | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:1779 |
| SP::cTribeDisplayStrategy::SetGroundSpearTransform | 0x00cca9e0 | 0x00ccab60 | equivalent | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:2289 |
| SP::cTribeDisplayStrategy::SendSelectMessage | 0x00ccaff0 | 0x00ccb170 | exact | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:2486 |
| SP::cTribeDisplayStrategy::NoteTribeMemberAdded | 0x00ccc400 | 0x00ccc580 | complete-not-exact | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:3095 |
| SP::cTribeDisplayStrategy::UpdateTargetedNPCEffects | 0x00ccc640 | 0x00ccc7c0 | complete-not-exact | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:3174 |
| SP::cTribeDisplayStrategy::UpdateTargetedTreeEffects | 0x00ccd3a0 | 0x00ccd520 | partial | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:3698 |

**Minimap, resource and nest icons**

- What the game does: SetNestIcon and SetResourceIcon show a nest or resource marker on the tribe map; MakeTribeIcon makes the tribe's icon; UpdateUI refreshes the tribe UI each tick. The minimap uses attack and comm icons with scale and damped periodic animations (CivMinimap/AttackAnimation); the setup code is near SPTribeBehaviorTrees.cpp:3606 and has no TSV row.
- What a mod could do: Add map markers for custom resources; change minimap icon animation; show a custom attack marker.
- Suggested Luau API: `game.ui.minimap.addIcon(entity, kind)`
- Access: write-field, call, hook. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). The minimap icon code is in BehaviorTrees near line 3606 and is not traced to its caller; not verified in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeDisplayStrategy::SetNestIcon | 0x00cc9640 | 0x00cc97c0 | exact | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:1531 |
| SP::cTribeDisplayStrategy::SetResourceIcon | 0x00cc9740 | 0x00cc98c0 | exact | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:1569 |
| SP::cTribeDisplayStrategy::MakeTribeIcon | 0x00cc9460 | 0x00cc95e0 | equivalent | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:1495 |
| SP::cTribeDisplayStrategy::UpdateUI | 0x00cc99b0 | 0x00cc9b30 | equivalent | src/game/SPGonzago/SPTribeDisplayStrategy.cpp:1683 |

**Tribe highlight, damage and mating effects**

- What the game does: UpdateHighlight shows a highlight effect on the tribe's objects in civ mode (when selected and no cursor on terrain) and creates effect 0x50b2c616 while the tribe is active, destroying it otherwise. UpdateDamageState and UpdateMatingEffect set effect ids (0x50b2c615, 0x50b2c617) and animations running on the tribe view, based on damage state and the mating flags. HandleSimulationUpdate routes simulation updates to the view.
- What a mod could do: Add a custom highlight or damage effect to tribe members, or turn the mating animation on and off from a script.
- Suggested Luau API: `game.tribe(id).setEffect(kind, on)`
- Access: call, write-field, event. Value / difficulty: low / medium.
- Trust: not checked in code by the review (taken from the first pass). Partial status on three of four functions. Read from code only; not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeView::UpdateHighlight | 0x00e93e10 | 0x00e93df0 | partial | src/game/SPGonzago/SPCityGameTribeView.cpp:424 |
| SP::cTribeView::UpdateDamageState | 0x00e93f50 | 0x00e93f30 | partial | src/game/SPGonzago/SPCityGameTribeView.cpp:484 |
| SP::cTribeView::UpdateMatingEffect | 0x00e94450 | 0x00e94430 | partial | src/game/SPGonzago/SPCityGameTribeView.cpp:673 |
| SP::cTribeView::HandleSimulationUpdate | 0x00e946b0 | 0x00e94690 | exact | src/game/SPGonzago/SPCityGameTribeView.cpp:728 |

**Tribe UI text tokens**

- What the game does: TranslateToken hashes a token with FNV1 and maps it to text: it inserts the current avatar name, species, a number (value) or a localised string (gTokenText). Unknown tokens pass to the generic token translator.
- What a mod could do: Use custom tokens in mission or event text so names and numbers fill in automatically; localise mod text.
- Suggested Luau API: `text.registerToken(name, fn)`
- Access: call. Value / difficulty: low / easy.
- Trust: not checked in code by the review (taken from the first pass). Token strings are not recovered; only hashes. Not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeTokenTranslator::TranslateToken | 0x00ce6660 | 0x00ce67e0 | exact | src/game/SPGonzago/SPTribeTokenTranslator.cpp:81 |

**Motive cheat and debug tooltip**

- What the game does: CheatMotives (guarded by the attribute mbMotiveCheatOn at 0x264) resets the hot-spot value on each peon and sets the combatant value. The tribe debug tooltip prints the tribe name, population, food, relationship events and each relationship with the player.
- What a mod could do: Turn the motive cheat on or off; read the debug text for logging.
- Suggested Luau API: `game.cheats.motives(on)`
- Access: call, read-field, write-field. Value / difficulty: low / easy.
- Trust: not checked in code by the review (taken from the first pass). Debug-only. Not tested.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::CheatMotives | 0x00c8fb50 | 0x00c8fce0 | exact | src/game/SPGonzago/SPTribe.cpp:4899 |
| SP::cTribe::GetDebugToolTip | 0x00c94470 | 0x00c94600 | equivalent | src/game/SPGonzago/SPTribe.cpp:6281 |

**Tribe mode save and load**

- What the game does: Write serializes the tribe-mode state (tribe telemetry, goal progress, posse info, etc.) into the save stream; ContinueLoading and the STL sequence writers restore it. TribeTelemetry_Add appends a telemetry record with three floats.
- What a mod could do: Add custom values to the tribe save; read the telemetry log for analytics or to trigger on milestones.
- Suggested Luau API: `tribe.telemetry.read() ; ribosome.on('save.write', fn)`
- Access: read-field, write-field. Value / difficulty: low / hard.
- Trust: not checked in code by the review (taken from the first pass). Save format is an object-database stream; a mod writing to it risks corrupting saves. Read-only use is safer. Not tried in game.
- Review note: Not opened; kept as given.
- Ribosome: Ribosome already has per-mod storage, which is a safer place for custom values than the game's save stream.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeModeStrategy::Write | 0x00cd5570 | 0x00cd56f0 | equivalent | src/game/SPGonzago/SPTribeModeStrategy.cpp:5542 |
| SP::cTribeModeStrategy::TribeTelemetry_Add | 0x00cd52e0 | 0x00cd5460 | equivalent | src/game/SPGonzago/SPTribeModeStrategy.cpp:5448 |
| SP::cTribeModeStrategy::ContinueLoading | 0x00cd5f70 | 0x00cd60f0 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:5839 |

**Tribe hut and tribe tool save/load**

- What the game does: cTribeHut Write and Read serialize the hut state; cTribeTool Serialize_Write and Serialize_Read write a version word (0xee02c7), the combatant and spatial state, and a var-list; the hut uses a serializer key 0x1a80d26.
- What a mod could do: Read or add custom tribe state to saves; version-gate new fields.
- Suggested Luau API: `ribosome.on('save.write', fn) (read-only extension point)`
- Access: read-field, write-field. Value / difficulty: medium / hard.
- Trust: not checked in code by the review (taken from the first pass). Static reading only; changing the save format is risky and needs testing.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeHut::Write | 0x00c9c310 | 0x00c9c4a0 | exact | src/game/SPGonzago/SPTribeHut.cpp:1008 |
| SP::cTribeHut::Read | 0x00c9c3c0 | 0x00c9c550 | exact | src/game/SPGonzago/SPTribeHut.cpp:1027 |
| SP::cSPTribeMissionManager::Write | 0x00cd3480 | 0x00cd3600 | exact | src/game/SPGonzago/SPTribeMissionManager.cpp:188 |

**Tribe save and load (Ribosome already has this)**

- What the game does: cTribe::Read deserialises tribe state from a stream (sub-object reads, then several resets and a scale value). Write serialises the tribe. These drive tribe state in saved games.
- What a mod could do: Store custom tribe state in a save; reading the save format to add fields.
- Suggested Luau API: `ribosome.storage.set(...) for custom data`
- Access: event, read-field. Value / difficulty: low / hard.
- Trust: not checked in code by the review (taken from the first pass). Read is partial; save format changes need careful testing. Not tested.
- Review note: Not opened; kept as given.
- Ribosome: Ribosome already has per-mod storage; custom tribe data can be kept there without touching the game's save stream (Ribosome already has this).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::Read | 0x00c96410 | 0x00c965a0 | partial | src/game/SPGonzago/SPTribe.cpp:6915 |
| SP::cTribe::Write | 0x00c8f820 | 0x00c8f9b0 | equivalent | src/game/SPGonzago/SPTribe.cpp:4802 |

### State accessors outside the tribe stage

These findings were filed under the tribe area but read City, planet, star, empire or colour state.

**City state accessors (City stage): happiness, creature count, disease, civic object, routes**

- What the game does: City getters read happiness (float at +0x304), creature count (+0x64c), number diseased (+0x2f4), civic object (+0x308), building routes (+0x684), cultural target (array at +0x62c) and low-LOD representation (+0x2f0). A setter sets city data (+0x2f0). The getter and setter names match their bodies here.
- What a mod could do: Show live city happiness or disease counts in a mod UI; react when a city's creature count changes; read a city's routes.
- Suggested Luau API: `city.happiness(); city.creatureCount(); city.diseased()`
- Access: read-field. Value / difficulty: medium / easy.
- Trust: verified in code by the review. Read from source only; not tested in game. Offsets are for this build.
- Review note: Read SmallFunctions.cpp:2370-2470. Offsets match the accessor bodies (0x304, 0x64c, 0x2f4, 0x308, 0x684 address-of, 0x62c array, 0x2f0 shared by Set/GetLowLODRep). These are cCity functions, i.e. City stage, not Tribe stage; value lowered. GetBuildingLinkInfo/GetCivicObject return the address of the field, not its value.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCity::GetHappiness | 0x00bd7d00 | 0x00bd7e50 | exact | src/game/SPGonzago/SmallFunctions.cpp:2370 |
| SP::cCity::GetCreatureCount | 0x00bd8120 | 0x00bd8270 | exact | src/game/SPGonzago/SmallFunctions.cpp:2393 |
| SP::cCity::GetNumDiseased | 0x00bd8160 | 0x00bd82b0 | exact | src/game/SPGonzago/SmallFunctions.cpp:2405 |
| SP::cCity::GetCivicObject | 0x00bd8130 | 0x00bd8280 | exact | src/game/SPGonzago/SmallFunctions.cpp:2399 |
| SP::cCity::GetBuildingLinkInfo | 0x00bd8230 | 0x00bd8380 | exact | src/game/SPGonzago/SmallFunctions.cpp:2442 |
| SP::cCity::GetCulturalTarget | 0x00bd8d60 | 0x00bd8eb0 | exact | src/game/SPGonzago/SmallFunctions.cpp:2467 |
| SP::cCity::SetLowLODRep | 0x00bd81e0 | 0x00bd8330 | exact | src/game/SPGonzago/SmallFunctions.cpp:2429 |
| SP::cCity::GetLowLODRep | 0x00bd81f0 | 0x00bd8340 | exact | src/game/SPGonzago/SmallFunctions.cpp:2435 |

**Tribe, planet, star and empire state accessors**

- What the game does: Tribe: party flag (+0x554), low-LOD representation (+0x2d8), domesticated animals herd (+0x19cc), totem pole food state (+0x19d0). Planet: loaded flag (+0x154 via LowLODPlanetSimIsActivated), parent (+0x1c0), civs list (+0x15c), name via the avatar name object, terrain key, tech level setter. Star: type. Empire: open-to-trades and star-graph update flags in the flags word at +0x50, needs-update read, military check, and a has-contact check comparing two list pointers.
- What a mod could do: Read a planet's parent and civs; read whether a tribe has domesticated animals; read whether an empire has contact with another; set a planet tech level from a mod.
- Suggested Luau API: `planet.parent(); planet.civs(); empire.setOpenToTrades(bool)`
- Access: read-field, write-field. Value / difficulty: medium / easy.
- Trust: not checked in code by the review (taken from the first pass). Read from source only; not tested in game. Labels disagree with bodies: 00c8e7d0 body is SetParty, not SetPitInUse. The military check (IsMilitaryEmpire, 00c313c0) reads bit 0x4 of the same flags word that SetOpenToTrades writes, so one of the two names is probably wrong. GetPlanetVisibility (00c6ff90) reads a body-component state, not visibility.
- Review note: Not opened; kept as given.
- Ribosome: Ribosome already has game.player() and game.objects(); the planet and empire reads here would be additions.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribe::SetPitInUse | 0x00c8e7d0 | 0x00c8e960 | exact | src/game/SPGonzago/SmallFunctions.cpp:3417 |
| SP::cTribe::GetDomesticatedAnimalsHerd | 0x00c8fee0 | 0x00c90070 | exact | src/game/SPGonzago/SmallFunctions.cpp:3448 |
| SP::cTribe::GetTotemPole | 0x00c90460 | 0x00c905f0 | exact | src/game/SPGonzago/SmallFunctions.cpp:3454 |
| SP::cPlanet::LowLODPlanetSimIsActivated | 0x00c70c00 | 0x00c70da0 | exact | src/game/SPGonzago/SmallFunctions.cpp:3216 |
| SP::cPlanet::SetTechLevel | 0x00c70de0 | 0x00c70f80 | exact | src/game/SPGonzago/SmallFunctions.cpp:3222 |
| SP::cPlanet::GetCivs | 0x00c71000 | 0x00c711a0 | exact | src/game/SPGonzago/SmallFunctions.cpp:3232 |
| SP::cPlanet::GetParent | 0x00c71530 | 0x00c716d0 | exact | src/game/SPGonzago/SmallFunctions.cpp:3272 |
| SP::cEmpire::SetOpenToTrades | 0x00c313a0 | 0x00c31500 | exact | src/game/SPGonzago/SmallFunctions.cpp:2847 |
| SP::cEmpire::SetStarGraphUpdate | 0x00c31c30 | 0x00c31d90 | exact | src/game/SPGonzago/SmallFunctions.cpp:2857 |
| SP::cEmpire::NeedToUpdateStarGraph | 0x00c31c50 | 0x00c31db0 | exact | src/game/SPGonzago/SmallFunctions.cpp:2861 |
| SP::cStar::GetType | 0x00c8b550 | 0x00c8b6e0 | exact | src/game/SPGonzago/SmallFunctions.cpp:3408 |

**Move a vehicle to a diplomacy point or a proposal point**

- What the game does: MoveVehicleToDiplomacyPoint sends a vehicle to a city or a point. MoveVehicleToDiplomacyPointForProposal does the same for a proposal, with a slight variant. Both rely on the vehicle's path.
- What a mod could do: Send an envoy unit to a city for diplomacy from script.
- Suggested Luau API: `vehicle.moveToDiplomacyPoint(city)`
- Access: call. Value / difficulty: low / medium.
- Trust: not checked in code by the review (taken from the first pass). The proposal variant is not byte-exact. Code reading only; not tried in game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::VehicleTree::MoveVehicleToDiplomacyPoint | 0x00dc5050 | 0x00dc4fe0 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:2738 |
| SP::VehicleTree::MoveVehicleToDiplomacyPointForProposal | 0x00dc51c0 | 0x00dc5150 | complete-not-exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:2762 |

**Identity colors and automatic color adjustment**

- What the game does: AdjustColor takes an RGB color and tweaks it so near-grey colors are pushed to be distinct, for example brightening a dominant channel and dimming the others, with minimum saturation and lightness limits. GetIDColor returns the color for an identity key from the color manager, and LoadColorNames loads localized color names (strings '!!!Color Name' and '!!!Entity Name') into the translator.
- What a mod could do: Read or set the color used for a tribe or species so UI and creature tints stay distinct, or add color names.
- Suggested Luau API: `game.color.get(identityId) and game.color.set(identityId, r, g, b)`
- Access: read-field, write-field, call. Value / difficulty: medium / medium.
- Trust: not checked in code by the review (taken from the first pass). GetIDColor was not read beyond its signature. The color table layout is inferred. Not tried in the game.
- Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| - | 0x00b6e4b0 | 0x00b6e5b0 | equivalent | src/game/SPGonzago/_at_00b60000.cpp:6019 |
| - | 0x00b6f0c0 | 0x00b6f1c0 | exact | src/game/SPGonzago/_at_00b60000.cpp:6239 |
| - | 0x00b6ec50 | 0x00b6ed50 | exact | src/game/SPGonzago/_at_00b60000.cpp:6141 |

### Not useful for mods

- Tribe token mass computation: ComputeMass reads as a physics-style mass formula on an argument struct; no stated link to anything a modder could change or observe, and the finding only guesses at 'token size'.
- Debug plan that adds tribe members (CHEAT_MEMBERS): Judged from the function name only; body never read and no source cited. Nothing verifiable.
- Avatar activation hook: Wrong: WARN_AVATAR_Activate (00d703a0) is a creature behaviour that finds an animal from a stimulus and assigns an interactor/combat target; it is not an avatar activation hook.
- Creature mode event sink: Vague: queue of unknown values with no traced producer or consumer; nothing a modder could use.
- Badge-related strings and the master badge trigger: No function address; only a trigger string. Folded into the badge system finding.
- Hidden debug and cheat hooks in tribe code: States that nothing was found.
- Stub and disabled behaviors: Based on TribeStealBabyTick returning 1, which is a decompile stub of unknown meaning; the claim that baby stealing is disabled is unsupported. Duplicates the Mate finding.
- Low-value kept findings (terrain tier heights, tool model and rotation sound, UI text tokens, debug cheat and tooltip, social call range, diplomacy vehicle moves, hut and tool save format) are listed above with a low rating and are of limited use.

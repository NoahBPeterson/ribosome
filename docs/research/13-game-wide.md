## Game-wide systems: data, time, saves, cheats and more

This part of Spore is the machinery under every stage: the pause and clock system, the application mode and state machine, the option and property tables that hold nearly every tuning number, the save and resource systems, the console and cheat commands, localization, the item and tool inventory, and relationships between empires. None of it belongs to one stage, so a hook or call here works in every stage.

A mod could pause the game with a named reason, change tuning numbers and options at runtime, change the day length, unlock items and tools, read or change how empires feel about each other, look up game assets by readable name, mount its own package directory, and call the cheat and debug commands that already ship in the game. Most findings come from the decompiled source at /Users/noahpeterson/Documents/Projects/spore-decomp; each says below how far it was checked. Addresses are given for Spore and for Galactic Adventures (GA).


### Best first

- Pause gates (`game.time.pauseGate`, `pause`, `resume`): high value and easy; a mod holds the game paused under a named reason and it resumes only when every reason is released (code read).
- Reading and changing tuning properties by name or id (`ribosome.tuning`): high value, medium difficulty; costs, rates, limits and timers become scriptable without patching files (code read).
- Game options by id (`config.get`, `config.set`, difficulty, photo and movie resolution, tutorials, hints): high value, easy to medium; one table feeds the settings window (code read).
- Relationship score, events and war or peace (`game.relationship`, `game.empires.startPeace`): high value; a mission script can read, shift or force how empires feel about each other, though starting a war is not confirmed (code read).
- Collectable item and unlock-point calls (`unlocks.unlock`, `unlocks.addPoints`): high value, medium difficulty; unlock parts as rewards (code read).
- Inventory add and tool set loading (`game.inventory.add`): high value, medium difficulty; give or block tools (code read, equivalent but not exact).
- Name to resource key and back (`ribosome.key`, `ribosome.nameOf`): high value and easy; scripts can refer to assets by readable names (code read).
- Raycast and sphere or box queries against models (`game.models.raycast`, `inSphere`): high value, medium difficulty; basis for area effects and selection tools (code read).
- Day length and day-phase thresholds (`game.time.setDayLength`): easy and read from code; a one-call change that players notice.
- Installed expansion detection (`game.packs.installed`): easy and read from code; lets a mod require or adapt to Galactic Adventures or add-on packs.


### Time, pause and the clock

Pausing, the simulation clock, day length and the universe timeline.

**Pause gates (named pause reasons)**

- What the game does: Pause gates are registered by id with a bit mask. IncPauseGate and DecPauseGate add or remove a reason; UpdatePauseState recomputes the active bits from the gates that are held. Bit 0 stops the base stopwatch and posts a message (0x03867294, value 1 or 0). Bit 2 posts message 0x0546bbb8. Bit 1 calls an app-system method at vtable slot 0x2c or 0x30 (meaning not named). ClearPauseGates releases all gates. GetTimeAtStartOfFrame returns the time at the frame start.
- What a mod could do: Pause the game from a script with a named reason, so that it only resumes when every reason is released. Listen for pause changes.
- Luau API it suggests: `local h = game.time.pauseGate('myMod') ; game.time.pause(h) ; game.time.resume(h)`
- Value / difficulty: high / easy. Access: call, event, message, write-field.
- Data: Messages 0x03867294 (base clock paused or resumed, value 1 or 0), 0x0546bbb8 (bit 2 change); gate table mPauseGates and index map mPauseGateIndexMap; base stopwatch sBaseTimer
- Trust: verified in code (function bodies read). Caveats: Bit 1's app-system call is not named, so its effect (likely audio or input suspend) is a guess. Dev name on 00b32250 is wrong; body checked. Review note: Read RegisterPauseGate, IncPauseGate, DecPauseGate, UpdatePauseState, ClearPauseGates. Corrected: UpdatePauseState takes the bits of the FIRST gate with count>0 (it breaks), it does not OR all held gates. Gates must be registered with RegisterPauseGate(id, bits) first; Inc/DecPauseGate index the map with operator[], so an unregistered id silently inserts index 0 and touches the wrong gate. Messages 0x03867294 (bit 0 change) and 0x0546bbb8 (bit 2 change) and the vtable 0x2c/0x30 calls on bit 1 match. Count can go negative on extra Dec.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGameTimeManager::RegisterPauseGate | 0x00b32190 | 0x00b322a0 | exact | src/game/SPGonzago/SPGameTimeManager.cpp:294 |
| SP::cGameTimeManager::IncPauseGate | 0x00b32220 | 0x00b32330 | exact | src/game/SPGonzago/SPGameTimeManager.cpp:309 |
| SP::cGameTimeManager::DecPauseGate (dev name says SP::StateManager; body is DecPauseGate) | 0x00b32250 | 0x00b32360 | exact | src/game/SPGonzago/SPGameTimeManager.cpp:369 |
| SP::cGameTimeManager::UpdatePauseState | 0x00b31fa0 | 0x00b320b0 | equivalent | src/game/SPGonzago/SPGameTimeManager.cpp:241 |
| SP::cGameTimeManager::ClearPauseGates | 0x00b32110 | 0x00b32220 | exact | src/game/SPGonzago/SPGameTimeManager.cpp:280 |
| SP::cGameTimeManager::GetTimeAtStartOfFrame | 0x00b316c0 | 0x00b31800 | exact | src/game/SPGonzago/SPGameTimeManager.cpp:378 |

**Scaled time ceiling and pause-gate counts**

- What the game does: CeilScaledTime returns 0 while the cached pause state is set, otherwise caps the input at 100 and returns ceil(input * mTimeFlowRate). GetPauseGateCount looks up a pause gate by id in an ordered map and returns its count (0 if absent). The header describes more gate operations (register, inc, dec, toggle, set flow rate, flow settings) that are not in this batch.
- What a mod could do: Read how many systems are holding the game paused; convert a per-frame tick count into scaled ticks for custom timers; detect when the game is paused for a mod's own animation or UI.
- Luau API it suggests: `game.time.scaled(ticks) ; game.time.pauseGateCount(id) ; game.time.flowRate()`
- Value / difficulty: medium / easy. Access: read-field, call.
- Data: cGameTimeManager fields: mTimeFlowRates[4] at +0x1c, mTimeFlowRate float at +0x40, mTimeFlowSetting at +0x44, mCachedPauseState at +0x48, mPauseGateIndexMap at +0x4c (ordered map id to index), mPauseGates vector of {int count; unsigned bits} at +0x68. Cap value 100 in CeilScaledTime.
- Trust: verified in code (function bodies read). Caveats: Pause-gate ids are hashes. Header comments give IncPauseGate 00b32220, DecPauseGate 00b32250 and TogglePauseGate 00b32280, but they are not separately confirmed here (no function bodies read). Field offsets come from the header and are unchecked. Cap of 100 in CeilScaledTime meaning unknown. Not tried in game. Review note: Read CeilScaledTime and GetPauseGateCount. Matches. Field offsets come from the header; the function bodies do not show offsets, so they are unchecked.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cGameTimeManager::CeilScaledTime | 0x00b31c60 | 0x00b31da0 | exact | src/game/SPGonzago/_at_00b318d0_b.cpp:54 |
| cGameTimeManager::GetPauseGateCount | 0x00b320d0 | 0x00b321e0 | exact | src/game/SPGonzago/_at_00b318d0_b.cpp:66 |

**Day length and day-phase thresholds**

- What the game does: cTimeOfDay::SetDayLength stores the day length and sets four phase thresholds at fixed fractions of it: 0.208, 0.297, 0.708 and 0.792 (globals g_thr0 to g_thr3). The day scale is kept at 1.0 and a helper (FUN_00bc2670) is called with the new length. FUN_00bc28c0 rescales the day when the scale changes.
- What a mod could do: Make the day longer or shorter; read the current phase; react to dawn or dusk thresholds.
- Luau API it suggests: `game.time.setDayLength(seconds)`
- Value / difficulty: medium / easy. Access: write-field, call.
- Data: Globals g_thr0 (0.208), g_thr1 (0.297), g_thr2 (0.708), g_thr3 (0.792); g_dayScale; day length at offset 0x24.
- Trust: verified in code (function bodies read). Caveats: The phase names (dawn, dusk and so on) are inferred from fractions. Line 84 is the comment marker line for SetDayLength. Not tested in game. Review note: Read SetDayLength: thresholds 0.208/0.297/0.708/0.792 of length. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cTimeOfDay::SetDayLength | 0x00bc2830 | 0x00bc29a0 | exact | src/game/SPGonzago/SPTimeOfDay.cpp:84 |
| cTimeOfDay::FUN_00bc28c0 (rescale day) | 0x00bc28c0 | 0x00bc2a30 | exact | src/game/SPGonzago/SPTimeOfDay.cpp:96 |

**Universe timeline value across stages**

- What the game does: GetTimelineTime turns the current camera controller state and per-stage keyframe values into one 64-bit time. It sums stage durations scaled by per-stage multipliers (100,000,000, 1,000,000, 10,000, 100 units) and rounds to the stage unit. SetTimelineTime clamps the value to at most 999,999,999,999 and stores the low and high words. The current mode is found from a hash of the game mode.
- What a mod could do: Read the universe time for a clock or time-based mission, or set the timeline position.
- Luau API it suggests: `game.time.universe(); game.time.set(value)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Data: Stage mode hashes 0xa426730b, 0xad56080c, 0xf71fa311, 0xbeb528cb, 0x2db6dad3; max time lo 0xd4a50fff hi 0xe8; stage time globals gStageTime0..4, gStageT40..T70, gStageKeys.
- Trust: verified in code (function bodies read). Caveats: Meaning of the stage keys and the units is inferred from the arithmetic, not from strings. Partial reading of the stage cases. Code reading only; not tried in game. Review note: Read start of GetTimelineTime: stage mode switch; matches in outline.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUITimeline::GetTimelineTime | 0x00e36ff0 | 0x00e36fa0 | equivalent | src/game/SPGonzago/SPUITimeline.cpp:3124 |
| SP::cSPUITimeline::SetTimelineTime | 0x00e372b0 | 0x00e37260 | equivalent | src/game/SPGonzago/SPUITimeline.cpp:3229 |
| GetGameModeHash | 0x00e36c80 | 0x00e36c30 | exact | src/game/SPGonzago/SPUITimeline.cpp:3024 |
| SP::cSPUITimeline::GetGameLevel | 0x00e36ed0 | 0x00e36e80 | exact | src/game/SPGonzago/SPUITimeline.cpp:3064 |
| GetGameModeIndex | 0x00e36f50 | 0x00e36f00 | exact | src/game/SPGonzago/SPUITimeline.cpp:3086 |

**Timeline playback and show or hide of the timeline view**

- What the game does: StartPlayback resets the clip, sets the running state and timer fields, and marks the mode. ShowNextPlayItem reveals the next play item and updates playback. Show swaps world visibility for the timeline view and back. BeginCloseTimeline plays a close sound and stops all sounds.
- What a mod could do: Start or step through a timeline clip from a mod, or react to the timeline opening and closing.
- Luau API it suggests: `game.timeline.play(clip); ribosome.on('timeline.closed', fn)`
- Value / difficulty: low / medium. Access: call, event.
- Data: World visibility IDs 0x8c509d6c, 0x5b598f6, 0x5b598f7; close sound tag 0x3475365, param 0x9694e9ca.
- Trust: not checked in this review (kept as first written). Caveats: Clip contents and the play item type are not read. Code reading only; not tried in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUITimeline::StartPlayback | 0x00e3b0f0 | 0x00e3b0a0 | exact | src/game/SPGonzago/SPUITimeline.cpp:4640 |
| cSPUITimeline::ShowNextPlayItem | 0x00e3b0b0 | 0x00e3b060 | exact | src/game/SPGonzago/SPUITimeline.cpp:4626 |
| SP::cSPUITimeline::Show | 0x00e44200 | 0x00e44200 | equivalent | src/game/SPGonzago/SPUITimeline.cpp:6324 |
| SP::cSPUITimeline::BeginCloseTimeline | 0x00e37970 | 0x00e37920 | exact | src/game/SPGonzago/SPUITimeline.cpp:3427 |

**Timeline force flag and config choice**

- What the game does: cSPUITimeline::HandleTimelineMessage handles message 0x06256b62 (show timeline with game level from the payload; shows in mode 1 or 2 depending on config choice 0x04ea96cb, when the debug global gForceTimelineMode is set or the payload kind is 1). Message 0x06123dbe calls a renderer notification (0x16, 2).
- What a mod could do: Force the timeline to show from Luau, read the timeline mode, or hook the show message.
- Luau API it suggests: `ribosome.on('timeline.show', fn(level)); ribosome.debug.forceTimeline(true)`
- Value / difficulty: medium / easy. Access: message, read-field, write-field, tuning.
- Data: Message IDs 0x06256b62, 0x06123dbe; config choice 0x04ea96cb; debug global gForceTimelineMode at 0x016acdf0.
- Trust: verified in code (function bodies read). Caveats: gForceTimelineMode is a debug-style global; its use in shipped builds is not confirmed. Not tested in game. Review note: Read HandleTimelineMessage: matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUITimeline::HandleTimelineMessage | 0x00e449b0 | 0x00e449b0 | exact | src/game/SPGonzago/_at_00e40000.cpp:1704 |

**Deferred callback queue for UI timers**

- What the game does: A pooled queue of entries holding an object, an interval, an elapsed time and a callback. FUN_00f20350 schedules a new entry. FUN_00f203c0 updates the interval of an existing entry with the same object and callback, or schedules one. FUN_00f204c0(dt) adds dt to each entry and fires the callback when elapsed exceeds the interval, then releases the entry. FUN_00f20440 fires and clears all entries.
- What a mod could do: Run a callback after a delay from script, or reuse this queue as a general timer service.
- Luau API it suggests: `ribosome.after(seconds, fn) ; ribosome.every(seconds, fn)`
- Value / difficulty: low / easy. Access: call, hook.
- Data: Pool g_WinProcMgr; entry fields obj, interval, elapsed, callback
- Trust: verified in code (function bodies read). Caveats: Lives in the UI window-process manager; using it from scripts needs thread and lifetime checks. Review note: Read all four functions. Entries are one-shot: when elapsed exceeds interval the callback fires and the entry is freed (00f204c0), and 00f20440 fires and clears all. The worker did not say entries are one-shot. Scripts have their own timers; value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00f20350 (schedule) | 0x00f20350 | 0x00f20220 | exact | src/game/SPGonzago/_at_00f20000.cpp:1036 |
| FUN_00f203c0 (schedule or reset) | 0x00f203c0 | 0x00f20290 | exact | src/game/SPGonzago/_at_00f20000.cpp:1057 |
| FUN_00f204c0 (tick dt) | 0x00f204c0 | 0x00f20390 | exact | src/game/SPGonzago/_at_00f20000.cpp:1091 |
| FUN_00f20440 (flush all) | 0x00f20440 | 0x00f20310 | exact | src/game/SPGonzago/_at_00f20000.cpp:1073 |


### Application modes, states and stages

How the game switches between modes, states and stages. Ribosome already reports app mode and stage changes; these findings are the calls and messages behind them.

**Current game mode, mode transitions and script ids (Ribosome already has this, in part: app mode and stage change events)**

- What the game does: GetCurrentGameMode returns the game mode from the mode manager (or -1). PreGameModeTransition and PostGameModeTransition bracket mode changes, and CheckGonzagoSubsystemInitState checks the subsystem is ready. GetScriptId maps the mode manager's current mode index to a script id (0x3a8be428, 0x029c388a, 0x6d60a1cc, else 0).
- What a mod could do: Read the mode, or run code before and after a transition. Script ids tie a mode to its script.
- Luau API it suggests: `ribosome.on('mode.pre', fn) / game.mode()`
- Value / difficulty: low / easy. Access: call, hook, event.
- Data: Mode ids 0x1654c01 and others; script ids 0x3a8be428, 0x029c388a, 0x6d60a1cc
- Trust: verified in code (function bodies read). Caveats: Ribosome already exposes app mode and stage events; these are the underlying calls and may match them. Review note: Read GetCurrentGameMode and the transition helpers: correct. Ribosome already exposes stage and app mode, so likely a duplicate; value lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetCurrentGameMode | 0x00b5b800 | 0x00b5b910 | exact | src/game/SPGonzago/SPGonzagoSubsystem.cpp:33 |
| SP::cGonzagoSubsystem::CheckGonzagoSubsystemInitState | 0x00b5b840 | 0x00b5b950 | exact | src/game/SPGonzago/SPGonzagoSubsystem.cpp:51 |
| SP::cGonzagoSubsystem::PreGameModeTransition | 0x00b5b930 | 0x00b5ba40 | exact | src/game/SPGonzago/SPGonzagoSubsystem.cpp:99 |
| SP::cGonzagoSubsystem::PostGameModeTransition | 0x00b5b900 | 0x00b5ba10 | exact | src/game/SPGonzago/SPGonzagoSubsystem.cpp:89 |
| cGameModeManager::GetScriptId | 0x00b72320 | 0x00b72430 | exact | src/game/SPGonzago/SPGameModeManager.cpp:40 |

**Switch the app between registered modes by id, index or name**

- What the game does: SP::cApp keeps an ordered list of app modes, each with an id, a name and a mode object. SetAppMode, SetAppModeByIndex and SetAppModeByName find one and call ApplyAppMode, which runs OnExit on the old mode and OnEnter on the new one. SwitchMode posts mode-change messages 0x212d3e7 and 0x22d1adc. AddAppMode and RemoveAppMode edit the list. A message handler accepts three switch messages.
- What a mod could do: Register a custom app mode, jump to a mode from a mod, or react to every mode change with a message listener.
- Luau API it suggests: `game.modes.set(id|name|index), game.modes.add(name, id, object), game.modes.remove(id), game.on('mode.changed', fn) keyed on 0x212d3e7`
- Value / difficulty: medium / medium. Access: call, message, event.
- Data: Switch messages: 0xd3c602 (by index, payload mModeIndex), 0xe11332 (by id, payload mModeID), 0xe11333 (by name, payload mpModeName). Mode-change messages posted from SwitchMode: 0x212d3e7 and 0x22d1adc (payload carries the new mode id).
- Trust: verified in code (function bodies read). Caveats: Read from code only; not run in game. Ribosome already exposes app mode change events, so the new value is the set and remove calls and the switch messages. The message struct layout beyond the mode id is partly inferred. Review note: Read SetAppMode, SetAppModeByIndex, HandleMessage, SwitchMode and ApplyAppMode. Correct. Note: SwitchMode only runs OnExit and posts 0x212d3e7/0x22d1adc and sets index -1; ApplyAppMode is the one that runs OnExit/OnEnter and posts the change messages. The switch messages 0xd3c602, 0xe11332, 0xe11333 are the easiest way to switch without hooking. Value lowered to medium since mode ids are not catalogued.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cApp::SetAppMode | 0x007d8c30 | 0x007d8cf0 | exact | src/game/SPEngine/SPAppMode.cpp:619 |
| SP::cApp::SetAppModeByIndex | 0x007d8c80 | 0x007d8d40 | exact | src/game/SPEngine/SPAppMode.cpp:636 |
| SP::cApp::SetAppModeByName | 0x007d8360 | 0x007d8420 | equivalent | src/game/SPEngine/SPAppMode.cpp:407 |
| SP::cApp::SwitchMode | 0x007d85b0 | 0x007d8670 | equivalent | src/game/SPEngine/SPAppMode.cpp:494 |
| SP::cApp::SwitchMode | 0x007d8470 | 0x007d8530 | equivalent | src/game/SPEngine/SPAppMode.cpp:457 |
| SP::cApp::AddAppMode | 0x007d9260 | 0x007d9320 | exact | src/game/SPEngine/SPAppMode.cpp:789 |
| SP::cApp::RemoveAppMode | 0x007d8ff0 | 0x007d90b0 | exact | src/game/SPEngine/SPAppMode.cpp:729 |
| SP::cApp::HandleMessage | 0x007d8180 | 0x007d8240 | exact | src/game/SPEngine/SPAppMode.cpp:322 |

**Mode and state console cheats**

- What the game does: The mode cheat lists modes, prints the current one and switches to a named one. The state cheat shows the current state, switches to a named state, or takes -list, -next, -prev and -reload. At startup the state is chosen from the command line (-preload, -state, default Main). Merged from two findings.
- What a mod could do: Debugging aid: list and jump between modes from the console.
- Luau API it suggests: `Covered by game.modes.list() and game.modes.current()`
- Value / difficulty: low / easy. Access: call.
- Data: Output strings: 'Current mode: %s', 'list'.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Read from code only. Review note: Merged the mode cheat and state manager cheat findings; only names and descriptions were judged.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::cAppModeCheat::Execute | 0x007d8ab0 | 0x007d8b70 | equivalent | src/game/SPEngine/SPAppMode.cpp:576 |
| SP::cApp::Init | 0x007d8060 | 0x007d8120 | exact | src/game/SPEngine/SPAppMode.cpp:262 |
| SP::cApp::InitAppModes | 0x007d8230 | 0x007d82f0 | exact | src/game/SPEngine/SPAppMode.cpp:353 |
| SP::cAppStateCheat::cAppStateCheat | 0x007e4e90 | 0x007e4f40 | exact | src/game/SPEngine/SPAppStateManager.cpp:1553 |
| cAppStateManagerOps::GetStateNames | 0x007e4e00 | 0x007e4eb0 | exact | src/game/SPEngine/SPAppStateManager.cpp:1519 |
| SP::cAppStateManager::LoadConfigFile | 0x007e20a0 | 0x007e2150 | exact | src/game/SPEngine/SPAppStateManager.cpp:713 |

**State machine: switch states with transitions, actions and change messages**

- What the game does: cAppStateManager keeps a current state id and a list of previous states. SwitchToState ignores a switch to the current state, optionally posts a before-change message, runs LeaveState, runs the transition handler DoStateTransition, runs any actions registered for the new state, optionally posts an after-change message, pushes the old state onto the history and sets the new one. Transitions and actions are defined in state scripts; the state manager refuses nested states and unknown from/to states.
- What a mod could do: Read the current game state and its history, switch states from a mod, or hook the change messages. A mod can add states or transitions by script if the state loader can be reached.
- Luau API it suggests: `game.states.current(), game.states.previous(), game.states.switch(name), game.on('state.changing'|'state.changed', fn) keyed on 0x2319914/0x2319915`
- Value / difficulty: medium / medium. Access: read-field, call, event, message.
- Data: Change messages posted by PostStateChange: 0x2319914 (before the change) and 0x2319915 (after). Payload fields: previous state, next state, owner pointer. Posted with Post or Send depending on mDispatchMethod. Flag bit 'onExit' on the transition args.
- Trust: verified in code (function bodies read). Caveats: Offsets of mCurrentState, mNextState and the previous-state list come from the header and were not checked against the body beyond the source. State ids are FNV1 hashes of state names (see the state script command). Change messages are 0x2319914 (before) and 0x2319915 (after), posted only if mSendTransitionMessages is set. Review note: Read SwitchToState: order matches the finding. Added the message ids 0x2319914/0x2319915 and that ids are name hashes. Value lowered to medium (listening is the main use).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppStateManager::SwitchToState | 0x007e3b40 | 0x007e3bf0 | equivalent | src/game/SPEngine/SPAppStateManager.cpp:1185 |
| SP::cAppStateManager::DoStateTransition | 0x007e30a0 | 0x007e3150 | exact | src/game/SPEngine/SPAppStateManager.cpp:1010 |
| SP::cAppStateManager::PerformActions | 0x007e2ce0 | 0x007e2d90 | equivalent | src/game/SPEngine/SPAppStateManager.cpp:868 |
| SP::cAppStateManager::CurrentStateName | 0x007e2450 | 0x007e2500 | exact | src/game/SPEngine/SPAppStateManager.cpp:759 |
| SP::cAppStateManager::StateOccurredPreviously | 0x007e1710 | 0x007e17e0 | exact | src/game/SPEngine/SPAppStateManager.cpp:563 |
| SP::cAppStateManager::Shutdown | 0x007e1650 | 0x007e1720 | exact | src/game/SPEngine/SPAppStateManager.cpp:533 |
| SP::cAppStateManager::Update | 0x007e5c40 | 0x007e5cf0 | equivalent | src/game/SPEngine/SPAppStateManager.cpp:1759 |

**State and transition script commands**

- What the game does: State scripts use ArgScript commands (state, transition, action, message and flag helpers). cStateCommand::Execute refuses nested states, takes the state id from an id option or else the FNV1 hash of the state name, and errors if the id already exists. cStateCommand, cTransitionCommand and cSetStateCommand build the tables that SwitchToState reads. cAppStateManager::cActions (ctor 0x007e2600) is the per-state record holding messages sent on entering, messages sent on exiting, flag settings, a description and the next state (default 0xffffffff). Merged with the 'App state entry and exit actions' finding.
- What a mod could do: Define new states and what happens when entering or leaving them, from a script a mod ships.
- Luau API it suggests: `A script-level API could be exposed through game.states.define(...) with the same rules`
- Value / difficulty: low / hard. Access: hook, tuning.
- Data: Error strings: 'can't nest states or transitions', 'unknown from state', 'unknown to state', 'A state with this ID already exists'. Flags: onExit, noStop, softStop.
- Trust: verified in code (function bodies read). Caveats: Read from code only; the state script file contents are not in this batch. Review note: Read cStateCommand::Execute: correct, and state ids are FNV hashes of the state name. Merged the cActions record finding (functions combined). Value lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::cStateCommand::Execute | 0x007e3f00 | 0x007e3fb0 | equivalent | src/game/SPEngine/SPAppStateManager.cpp:1272 |
| `anonymous namespace'::cTransitionCommand::Execute | 0x007e34f0 | 0x007e35a0 | exact | src/game/SPEngine/SPAppStateManager.cpp:1111 |
| cSetStateCommand::Execute | 0x007e1a10 | 0x007e1ae0 | exact | src/game/SPEngine/SPAppStateManager.cpp:681 |
| SP::cAppStateManager::LoadConfigFile | 0x007e20a0 | 0x007e2150 | exact | src/game/SPEngine/SPAppStateManager.cpp:713 |
| cAppStateManager::cActions::cActions | 0x007e2600 | 0x007e26b0 | exact | src/game/SPEngine/_at_007e2600.cpp:75 |

**Quit command with exit code and a crash flag**

- What the game does: The quit command reads an optional integer exit code. It also honours a crash flag that deliberately writes to address zero. Otherwise it allocates a message object holding the code and sends it through the message server with ID 0x153c326.
- What a mod could do: game.quit(code) from a script. A mod can listen to message 0x153c326 to run cleanup before exit, for example to save its own state.
- Luau API it suggests: `game.quit(code); ribosome.on('app.quitRequested', fn)`
- Value / difficulty: low / easy. Access: call, message.
- Data: Message 0x153c326 (quit request, payload holds integer code). Description string 'Quit game'. Argument flag 'crash'.
- Trust: verified in code (function bodies read). Caveats: The console name the quit command is registered under is not in this batch. The crash flag causes a deliberate crash, so never expose it to mods without a guard. The consumer of 0x153c326 is not in this batch. Review note: Read QuitCheat::Execute: correct. Sending message 0x153c326 with a code quits the game; the crash flag really writes to address 0. Value lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::cQuitCheat::Execute | 0x007e72d0 | 0x007e7380 | exact | src/game/SPEngine/SPAppSystem.cpp:1375 |
| `anonymous namespace'::cQuitCheat::Description | 0x007e6460 | 0x007e6510 | exact | match/slices/s007e6460/s007e6460.cpp |

**Application message handler (resource request, pause reset)**

- What the game does: HandleMessage handles three messages. 0x255abf5 sets a flag from the payload. 0xf62add is a resource request: it finds the resource manager and record for a key, tries up to 10 loads with 250 ms sleeps between tries, then posts reply 0xf62ade back with the same payload. 0x212d3e7 clears two game-info pause fields. 0xae1cfe73 is accepted and does nothing.
- What a mod could do: Mods can send resource requests through the same message path, and can listen for the 0xf62ade reply to learn when a load finished.
- Luau API it suggests: `ribosome.messages.send(0xf62add, payload); ribosome.on(0xf62ade, fn)`
- Value / difficulty: low / easy. Access: message.
- Data: Message IDs 0x255abf5, 0xf62add, 0xf62ade, 0x212d3e7, 0xae1cfe73. Retry count 10, sleep 250 ms.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Payload layout is only partly known (ResourceRequestMsg fields f08, f10, f18, f20, f28). The meaning of 0x255abf5 is unknown. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppSystem::HandleMessage | 0x007e70b0 | 0x007e7160 | equivalent | src/game/SPEngine/SPAppSystem.cpp:1322 |

**Open a web address from the game**

- What the game does: OpenURL queues a wide-string URL in a list. If the app is locked, it posts message 0x462dde3 so the queued URL is handled later.
- What a mod could do: Open a web page from a mod, for example a help or mod page.
- Luau API it suggests: `ribosome.app.openUrl(url)`
- Value / difficulty: low / easy. Access: call.
- Data: Message 0x462dde3; queue mURLsToOpen.
- Trust: verified in code (function bodies read). Caveats: Where the queue is drained is not in this batch. Opening arbitrary URLs from mods should be restricted by the host. Review note: Read OpenURL: queues the URL and, when the app is locked, posts 0x462dde3; matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppSystem::OpenURL | 0x007e9d00 | 0x007e9dd0 | exact | src/game/SPEngine/SPAppSystem.cpp:1876 |

**Focus loss, fullscreen and display toggles, input lock**

- What the game does: DeactivateApp sets a minimize flag. While the app is locked (LockToDevice, a count), a low-level keyboard hook swallows Ctrl+Esc, Alt+Tab and Alt+Esc. ToggleFullscreen and ToggleDisplay set deferred flags, and when locked they post message 0x462dde3 to wake the loop. When the window is not foreground, a sleep (property 0x4b, milliseconds) is applied. LockToSingleCore pins the process to CPU 0.
- What a mod could do: Pause or mute mods when the game is minimized. Request fullscreen or display changes from a script. Hook the focus-change moment.
- Luau API it suggests: `ribosome.app.onFocusChanged(fn); game.toggleFullscreen(); game.toggleDisplay()`
- Value / difficulty: low / medium. Access: call, event, hook.
- Data: Message 0x462dde3 (wake or re-check after lock change or toggle). Property 0x4b (sleep ms when unfocused). Low-level keyboard hook type 0xd. Virtual slot v54 on canvas and v60 on app system are used by the hook.
- Trust: verified in code (function bodies read). Caveats: The consumer of message 0x462dde3 is not in this batch. The meaning of the lock count in terms of which screens lock it is unknown. Do not let mods install their own global keyboard hooks while the game locks input. Needs a check in game. Review note: Read DeactivateApp, ToggleFullscreen, ToggleDisplay, SuppressAppSwitchProc: matches. The keyboard hook swallows Ctrl+Esc, Alt+Tab and Alt+Esc only while locked.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppSystem::DeactivateApp | 0x007e5ed0 | 0x007e5f80 | exact | src/game/SPEngine/SPAppSystem.cpp:921 |
| SP::cAppSystem::ToggleFullscreen | 0x007e5f00 | 0x007e5fb0 | exact | src/game/SPEngine/SPAppSystem.cpp:929 |
| SP::cAppSystem::ToggleDisplay | 0x007e5f30 | 0x007e5fe0 | exact | src/game/SPEngine/SPAppSystem.cpp:938 |
| `anonymous namespace'::SuppressAppSwitchProc | 0x007e5f60 | 0x007e6010 | equivalent | src/game/SPEngine/SPAppSystem.cpp:947 |
| SP::cAppSystem::LockToDevice | 0x007e5fd0 | 0x007e6080 | exact | src/game/SPEngine/SPAppSystem.cpp:963 |
| SP::cAppSystem::UnlockFromDevice | 0x007e6020 | 0x007e60d0 | exact | src/game/SPEngine/SPAppSystem.cpp:973 |
| `anonymous namespace'::LockToSingleCore | 0x007e5d90 | 0x007e5e40 | exact | src/game/SPEngine/SPAppSystem.cpp:886 |
| FUN_007e5e10 (unfocused sleep) | 0x007e5e10 | 0x007e5ec0 | exact | src/game/SPEngine/SPAppSystem.cpp:899 |

**Switch between editor and game modes by name**

- What the game does: ChangeEnvironmentMode maps a from-mode and to-mode (hash IDs) to a named transition through the play-mode facade. Examples: 'CellEditor', 'CreatureEditor', 'HutEditor', 'BuildingEditor', 'PlanetEditor' when entering an editor, and 'CellGameFromLevelEditor', 'CreatureGameFromLevelEditor', 'TribeGameFromLevelEditor', 'CivilisationGameFromLevelEditor', 'SpaceGameFromLevelEditor' and 'LoadGame' for the way back. ChangeEnvironment runs the chosen transition and InitiateChangeEnviroment starts it.
- What a mod could do: A mod could start an editor or a game mode directly by name, or chain one editor into another. This is a concrete hook for scripted flows (for example, go to the creature editor with a preset creature). Must go through the facade so the game's own state is set up.
- Luau API it suggests: `ribosome.app.enterMode('CreatureEditor') ; ribosome.app.enterMode('LoadGame')`
- Value / difficulty: high / medium. Access: call, event.
- Data: Mode IDs: 0x01654c00 (cell), 0x01654c01 (creature), 0x01654c02 (tribe/hut), 0x01654c04 (civilisation/building), 0x01654c05 (space/planet), 0x01654c06 (level editor), 0x00dbdba1 (editor), 0x01654c08 (load game). Strings as listed.
- Trust: verified in code (function bodies read). Caveats: The facade method s14 takes a string; its exact signature and what it needs set up are not checked. Mode hash IDs are not all named. Not tried in game. Review note: Read ChangeEnvironmentMode: it takes two int mode ids (not strings) and calls GetPlayModeFacade()->s14(name) with a literal. Mode ids and strings match the finding. It also builds "XGame" and "XGameFromYGame" names for game-to-game transitions, and "LevelEditorFromXGame" for the level editor, which the finding left out. The facade call, what state it needs, and the other four listed functions (0062f5c0 slice, 0062f340 BG hilite, 0062f9f0, 0062fc90 BG manager Init) were not shown to be part of this: 0062f340 and 0062fc90 are play-mode background (UI) code, unrelated. Only 00b1e0c0 is the mode-switch function.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModeBGMgr::ChangeEnvironment | 0x0062f5c0 | 0x0062f5f0 | exact | match/slices/s0062e7e0/s0062e7e0.cpp |
| SP::cSPPlayModeBGMgr::InitiateChangeEnviroment | 0x00b1e0c0 | 0x00b1e000 | exact | src/game/SPEditors/SPPlayModeBGMgr.cpp:739 |
| SP::cSPPlayModeBGMgr::SetBGHilite | 0x0062f340 | 0x0062f370 | exact | src/game/SPEditors/SPPlayModeBGMgr.cpp:410 |
| SP::cSPPlayModeBGMgr::LoadBackground | 0x0062f9f0 | 0x0062fa20 | exact | src/game/SPEditors/SPPlayModeBGMgr.cpp:628 |
| SP::cSPPlayModeBGMgr::Init | 0x0062fc90 | 0x0062fcc0 | exact | src/game/SPEditors/SPPlayModeBGMgr.cpp:710 |

**Pre and post game mode transition hooks**

- What the game does: cGonzagoSubsystem::PreGameModeTransition2 and PostGameModeTransition2 wrap the mode transition. When the target is -1 and the source is not, they clear a flag at +0x21c, then call the base transition routine.
- What a mod could do: Run code before and after a mode switch (for example, entering or leaving space), with both mode ids available.
- Luau API it suggests: `ribosome.on('mode.pre', fn(from, to)) and ribosome.on('mode.post', fn(from, to))`
- Value / difficulty: low / easy. Access: hook, event.
- Data: Arguments a and b are mode ids; flag at this+0x21c
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Ribosome already has app mode change events; this adds pre-transition timing and the two-argument form. Not tested in game. Review note: Ribosome already has app mode change events; only adds pre-transition timing. Not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cGonzagoSubsystem::PostGameModeTransition2 | 0x00ba63d0 | 0x00ba6520 | exact | match/slices/s00ba5650/s00ba5650.cpp |
| cGonzagoSubsystem::PreGameModeTransition2 | 0x00ba6400 | 0x00ba6550 | exact | match/slices/s00ba5650/s00ba5650.cpp |

**Stage change dispatch runs per-stage setup (Ribosome already has this, in part: stage change events)**

- What the game does: StageChangeHandler maps a stage id (0x1654c01 to 0x1654c05, 0x1654c10 and others) to a spot setup (SetupPlanetSpots with a per-stage tuning block) and a stage start routine (space, tribe, and others). SimCtxStageHandler does the same from a sim context for stages 2, 4 and 5.
- What a mod could do: React to a stage being set up and run code before its spots or spawns are built.
- Luau API it suggests: `ribosome.on('stage.setup', function(stage) ... end)`
- Value / difficulty: medium / easy. Access: hook, event.
- Data: Stage ids 0x1654c01, 0x1654c02, 0x1654c04, 0x1654c05, 0x1654c10; spot tuning blocks DAT_01654c01 to DAT_01654c05
- Trust: not checked in this review (kept as first written). Caveats: Source is a symbol slice, so names come from the exported symbol. Ribosome already exposes stage change events, so this adds the setup step as a separate point. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| StageChangeHandler | 0x00ba1c60 | 0x00ba1db0 | exact | match/slices/s00ba1590/s00ba1590.cpp |
| SimCtxStageHandler | 0x00ba1ce0 | 0x00ba1e30 | exact | match/slices/s00ba1590/s00ba1590.cpp |

**Shutdown and remove-enabled callbacks on the sim singleton**

- What the game does: SimSingleton::ShutdownEntries and RemoveEnabledEntries walk a linked list of entries. For each enabled entry, the second one calls the object's virtual slot 0x0c with null, then calls the entry's callback function if set. The enabled check is a virtual call on the object (slot 0x10).
- What a mod could do: Find out when the sim's registered entries are shut down or removed; add a mod entry that gets cleaned up correctly.
- Luau API it suggests: `ribosome.on('sim.shutdown', fn)`
- Value / difficulty: low / medium. Access: hook, event.
- Data: Entry records with an object pointer and a callback pointer; virtual slots 0x10 (enabled test) and 0x0c (detach).
- Trust: not checked in this review (kept as first written). Caveats: What registers entries is outside this batch. Callback meaning is inferred. Not tried in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SimSingleton::ShutdownEntries | 0x00ae5930 | 0x00ae58b0 | exact | src/game/SPGonzago/_at_00ae4fd0.cpp:114 |
| SimSingleton::RemoveEnabledEntries | 0x00ae59a0 | 0x00ae5920 | exact | src/game/SPGonzago/_at_00ae4fd0_b.cpp:114 |


### Options, configuration and preferences

The option table, config files and saved preferences.

**Read, set, default, apply and save game options by id**

- What the game does: cConfigManager holds the game's option table keyed by uint32 option id. GetOption and GetOptionDefault return the current and default setting; SetOption stores a setting; ApplyOption and ApplyAllOptions push settings into the engine; ResetToDefaults and SavePreferences restore or persist them. GetOptionIDs lists every id.
- What a mod could do: Read the player's graphics or gameplay option values, change them at runtime, reset them, or offer a mod-controlled option that feeds into the same table.
- Luau API it suggests: `config.get(optionId) / config.default(optionId) / config.set(optionId, value) / config.apply() / config.save() / config.ids()`
- Value / difficulty: high / medium. Access: call.
- Data: Option ids are uint32 hashes. Settings are saved to Options.txt and ConfigManager.txt in the config path (see the next finding). String literals in the file include 'Spore', '1.0.0', 'Release', 'Unknown'.
- Trust: verified in code (function bodies read). Caveats: SetOption ignores a setting number that is not below the count of the option's value list, and writes the setting to the app preferences object but does not write a file; SavePreferences does that. cOptionView field offsets come from a header and were not checked. Option ids are not catalogued here. Not tried in game. Review note: Read GetOption, GetOptionDefault, SetOption, ResetToDefaults: correct; added the range check and no file write.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cConfigManager::GetOption | 0x007c7c40 | 0x007c7ce0 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1306 |
| SP::cConfigManager::GetOptionDefault | 0x007c7c70 | 0x007c7d10 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1319 |
| SP::cConfigManager::SetOption | 0x007c94f0 | 0x007c95a0 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1829 |
| SP::cConfigManager::ApplyOption | 0x007c8940 | 0x007c89f0 | partial | src/game/SPEngine/SPAppConfigManager.cpp:1592 |
| SP::cConfigManager::ApplyAllOptions | 0x007c9680 | 0x007c9730 | equivalent | src/game/SPEngine/SPAppConfigManager.cpp:1864 |
| SP::cConfigManager::ResetToDefaults | 0x007c95d0 | 0x007c9680 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1850 |
| SP::cConfigManager::SavePreferences | 0x007c7a10 | 0x007c7ab0 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1236 |
| SP::cConfigManager::GetOptionIDs | 0x007ca150 | 0x007ca200 | exact | src/game/SPEngine/SPAppConfigManager.cpp:2192 |

**Read and write game options through the config manager**

- What the game does: The settings window stores game options as ConfigManager values keyed by hashed IDs. Graphics options (photo and movie resolution, difficulty) are loaded from the config into a map and saved back. Game-tab and online-tab options (tutorials, hints, online login) are read on open and written on save. The IDs seen are: 0x473b8cb (game difficulty), 0x473b8cc (photo resolution), 0x4ea96cb (tutorials), 0x5b5bb5e (show hints), 0x636ec26 (movie resolution), 0x5de7b4a (online login flag).
- What a mod could do: Change game difficulty, photo or movie resolution, tutorial or hint flags from a script. Read the current values to adapt a mod. Restore defaults.
- Luau API it suggests: `config.get(0x473b8cb) / config.set(id, value); or named wrappers such as game.difficulty()`
- Value / difficulty: high / easy. Access: read-field, write-field, tuning.
- Data: ConfigManager IDs 0x473b8cb, 0x473b8cc, 0x4ea96cb, 0x5b5bb5e, 0x636ec26, 0x5de7b4a; other unnamed IDs 0x5664a8b, 0x5de7b4a, 0x626f940, 0x626f958, 0x626f9c0, 0x685a785, 0x685a821, 0x685a63c. IDs are hashes of names, so the names are not recovered.
- Trust: verified in code (function bodies read). Caveats: Hashed IDs must be mapped to names by hand. Values must be written before save. Not tested in game. Review note: Read DoMessageTab and RestoreSettingsFromEntry: ConfigManager()->SetValue with the cited IDs (0x473b8cb difficulty, 0x473b8cc photo resolution). Matches. ConfigManager accessor VA is not among the functions listed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGraphicsTab::load_config_options | 0x00603820 | 0x006038c0 | exact | src/game/SPEditors/SPUISettings.cpp:3283 |
| SP::cGameTab::DoMessageTab | 0x005ff370 | 0x005ff420 | exact | src/game/SPEditors/SPUISettings.cpp:2187 |
| SP::cGameTab::RestoreSettingsFromEntry | 0x005ff460 | 0x005ff510 | exact | src/game/SPEditors/SPUISettings.cpp:2203 |
| SP::cSPUISettings::SaveAllSettings | 0x00604860 | 0x00604900 | exact | src/game/SPEditors/SPUISettings.cpp:3723 |
| SP::cGraphicsTab::init_profile_data | 0x00603650 | 0x006036f0 | exact | src/game/SPEditors/SPUISettings.cpp:3089 |

**The 'option' console cheat lists, sets and saves options**

- What the game does: An 'option' command is registered with the cheat manager at startup. With no arguments it lists options; with a name it prints one; with a name and value it sets it; -reset restores defaults and -save writes preferences. The description text is built by cOptionCheat::Description and output by ConfigStateView::DumpAll.
- What a mod could do: A debug or power-user path to set any option from the console. A mod could call the same handler, or add its own cheat next to it.
- Luau API it suggests: `cheats.register('option', fn) (exists in the engine; Ribosome could expose a wrapper)`
- Value / difficulty: low / easy. Access: call.
- Data: Cheat name 'option'. Usage text: 'no arguments lists all options', '[option]', '[option value]', '-reset', '-save'.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Read from code only; not exercised in game. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::cOptionCheat::Description | 0x007c7aa0 | 0x007c7b40 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1245 |
| ConfigStateView::DumpAll | 0x007c7b30 | 0x007c7bd0 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1267 |
| ConfigStateView::SetOptionDefault | 0x007c7ac0 | 0x007c7b60 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1254 |

**Screen resolution list and the setResolution script command**

- What the game does: The config manager keeps a list of screen resolutions and reports each one's width, height and related values. The SetResolution script command and its Execute method apply a chosen resolution.
- What a mod could do: List the resolutions the game offers and set one from script or a mod menu.
- Luau API it suggests: `game.display.resolutionCount(), game.display.resolution(i), game.display.setResolution(w, h)`
- Value / difficulty: medium / easy. Access: call.
- Data: ArgScript command 'SetResolution'.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Read from code only; the exact arguments of SetResolution are not recovered here. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cConfigManager::GetNumScreenResolutions | 0x007c7ca0 | 0x007c7d40 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1332 |
| SP::cConfigManager::GetScreenResolutionInfo | 0x007c7cd0 | 0x007c7d70 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1345 |
| `anonymous namespace'::cSetResolutionCommand::Execute | 0x007c7ec0 | 0x007c7f70 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1443 |

**Options.txt and ConfigManager.txt are ArgScript files with registered config commands**

- What the game does: cConfigManager.Initialize builds two paths, Options.txt and ConfigManager.txt under the config path, and loads them through an ArgScript file parser. RegisterConfigScriptCommands registers the commands those files can use: Card, Vendor, OptionBlock, OptionSetting, OptionProperties, SetOption, SetVariables, Alert, SetResolution, and the property commands BoolProperty, IntProperty, FloatProperty, KeyProperty (plus a second set of property keys). The OptionBlock and Vendor commands have their own OnRegister methods.
- What a mod could do: Define new option blocks and their property defaults in script, add vendor/card specific tweaks, or show configuration alerts from script. A mod could ship a ConfigManager-style script if the loader can be pointed at it.
- Luau API it suggests: `config.registerCommand(name, handler) for a Luau-side option block, or config.loadScript(path)`
- Value / difficulty: medium / hard. Access: hook, call.
- Data: Script file names: Options.txt (parser slot 4) and ConfigManager.txt (slot 5). Command keys include 'ArgScript/OptionSetting', 'ArgScript/OptionBoolProperty', 'ArgScript/OptionIntProperty', 'ArgScript/OptionFloatProperty', 'ArgScript/OptionKeyProperty', 'ArgScript/OptionProperties', 'ArgScript/Card', 'ArgScript/OptionBlock', 'ArgScript/Vendor', 'ArgScript/SetVariables', 'ArgScript/SetOption', 'ArgScript/Alert', 'ArgScript/SetResolution', 'ArgScript/BoolProperty', 'ArgScript/IntProperty', 'ArgScript/FloatProperty', 'ArgScript/KeyProperty'.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Read from code only. The file-loading path and whether a mod folder can be added are not confirmed here. Function 007ca1c0 is named Initialize in the header but the batch name is SaveOptionSetup; the code sets the two script paths. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::RegisterConfigScriptCommands | 0x007c8530 | 0x007c85e0 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1540 |
| `anonymous namespace'::cOptionBlockCommand::OnRegister | 0x007c8270 | 0x007c8320 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1511 |
| SP::cConfigManager::SetScriptPath | 0x007c8880 | 0x007c8930 | exact | src/game/SPEngine/SPAppConfigManager.cpp:1566 |
| SP::cConfigManager::SaveOptionSetup | 0x007ca1c0 | 0x007ca270 | equivalent | src/game/SPEngine/SPAppConfigManager.cpp:2203 |

**Saved preferences restore and user directory names**

- What the game does: Init reads the Preferences resource from the save area (save-area ID 0x11ac192, key instance 0xd9bd3ca1, type 0xb1b104) and makes it the live preferences unless safe mode is set. SetUserDirNames stores the public and private user dir names with a trailing separator.
- What a mod could do: A mod can read the game's preferences (resolution, options) and write its own preference record next to them.
- Luau API it suggests: `ribosome.prefs.get(key); ribosome.prefs.set(key, value)`
- Value / difficulty: medium / medium. Access: read-field, write-field.
- Data: Save area 0x11ac192; key instance 0xd9bd3ca1; resource type 0xb1b104 (prop); mPreferences; mPublicDirName and mPrivateDirName.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: The contents of the preferences record are not decoded in this batch. Writing preferences needs the save path (SP_SaveNamedResource in the same file), which is not reviewed here. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppSystem::Init | 0x007e67a0 | 0x007e6850 | exact | src/game/SPEngine/SPAppSystem.cpp:1126 |
| SP::cAppSystem::SetUserDirNames | 0x007e93d0 | 0x007e94a0 | exact | src/game/SPEngine/SPAppSystem.cpp:1846 |

**Config flags used by the civ stage**

- What the game does: The civ stage reads config values by hash (for example 0x4ea96cb) to decide whether a new city message or a tutorial step should run. ConfigManager GetConfig is the reader.
- What a mod could do: Find which config flags gate civ-stage behaviour; set them from a mod to test a path.
- Luau API it suggests: `game.config.get(key)`
- Value / difficulty: low / easy. Access: read-field.
- Data: Config key 0x4ea96cb.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: The config's meaning is not named. Not tested in game. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCivModeStrategy::HandleMessage | 0x00cfd3a0 | 0x00cfd500 | equivalent | src/game/SPGonzago/SPCityModeStrategy.cpp:2642 |

**Data directory name and file locations**

- What the game does: cDataDirectory::GetDirectoryName returns 'data' for index 0. GetArchiveFolder returns an Archive folder under a special folder (created if missing).
- What a mod could do: Know where to put mod data, or find the archive folder.
- Luau API it suggests: `game.paths.archive() ; game.paths.data()`
- Value / difficulty: low / easy. Access: call.
- Data: Archive path 'Archive/' built from a string ID 0x19f76d11 with 0x6244eb0. Special-folder ID 0xa0214b.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Only the archive path is checked. Not tested in game. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cDataDirectory::GetDirectoryName | 0x005d6170 | 0x005d6220 | exact | src/game/SPEditors/_at_005d0000.cpp:341 |
| GetArchiveFolder | 0x00606790 | 0x00606800 | exact | src/game/SPEditors/_at_00600000.cpp:1015 |

**Installed expansion and add-on pack detection**

- What the game does: ProfEnableAffinityMasks enumerates a registry subkey under the machine root for installed packs. For each subkey it reads AddOnID (must be 1 to 998, or 1 for the base pack check), PackID, DataDir and ProductKey, and marks the pack as enabled in the entry table. It checks the pack names 'spore_bp', 'spore creepy and cute parts pack', 'spore(tm) creepy & cute parts pack', 'spore bp', 'spore_ep' and 'test'.
- What a mod could do: Find out which expansions and add-ons are installed, and where their data lives, so a mod can require or adapt to them.
- Luau API it suggests: `game.packs.installed() -> list of {addOnId, packId, dataDir, productKey}`
- Value / difficulty: medium / easy. Access: read-field, call.
- Data: Registry values AddOnID, PackID, DataDir, ProductKey. Entry table g_entryVec (Entry40 with fields b, a3, name, other). Pack name strings listed above. Max add-on ID 1000 (ids < 1000 accepted).
- Trust: verified in code (function bodies read). Caveats: The function name ProfEnableAffinityMasks does not match what it does here (pack enumeration), and the name is a guess from the code's structure. Whether the 'banned' and 'required' lists in the code are enforced was not confirmed. The pack-name check order is taken from the source as written. Review note: Read start of ProfEnableAffinityMasks: the pack-name lists are vectors named vBanned/vRequired, so the names are tested as a banned list, not simply 'detected packs'. Text corrected.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::ProfEnableAffinityMasks | 0x00687c20 | 0x00687bd0 | equivalent | src/game/SPEngine/SPProfileInternal.cpp:124 |

**Available pack list, sorted by sequence**

- What the game does: cPackManager.Init asks the property manager for records that match a filter id, reads each one's property list, and builds a PackInfo with the pack id, name key, sequence number, layout id and button icon key. Packs are inserted into a list sorted by sequence number.
- What a mod could do: List the packs the game knows about, with their names and order, from a mod.
- Luau API it suggests: `content.packs() -> list of {id, name, sequence, layout, icon}`
- Value / difficulty: medium / easy. Access: read-field, call.
- Data: Filter id 0xb1b104. Property ids: 0xfe1e2bc2 (name text), 0x5d1a718 (sequence number, type 9), 0x5dfef47 (layout id), 0x5e4de4e (icon key), 0x5dfef48 (name key).
- Trust: verified in code (function bodies read). Caveats: Read from code only. What a 'pack' is in this build (expansion, content set or unlock group) is not confirmed from this batch. Review note: Read cPackManager::Init: matches (filter 0xb1b104, sorted insert by sequence).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPackManager::Init | 0x007db650 | 0x007db710 | equivalent | src/game/SPEngine/SPAppPackManager.cpp:147 |


### Properties and tuning values

Property lists, property names and the tuning numbers the game reads. Ribosome already reads properties, so these findings are about writing and about the many tuning blocks.

**Read and write tuning properties by name or ID**

- What the game does: Game values are stored as property lists (cPropertyList) keyed by 32-bit property IDs, which are hashes of the property names. A list can have a parent, so lookups fall back up the chain. Typed values (bool, int, float, vectors, colors, keys, text, string, and arrays of these) live in EA::Variant slots. cDirectPropertyList holds a second, indexed form with direct get and set for int, float and bool. Set and Get always resolve through the parent chain.
- What a mod could do: Read any tuning number the game uses (costs, rates, limits, timers) and overwrite it at runtime, then watch the effect in play. A mod could also create a child list that overrides a few values for one session without touching the base files.
- Luau API it suggests: `local v = game.props.get(list, 'name') ; game.props.set(list, 'name', value) ; game.props.child(list) ; game.props.has(list, 'name')`
- Value / difficulty: high / medium. Access: call, read-field, write-field, tuning.
- Data: Property ID = 32-bit hash of the property name (FNV, see cHashFunction and FNVHash). Parent chain via mParent. Variant type codes: 0x01 bool, 0x09 int32, 0x0a uint32, 0x0d float, 0x12 string8, 0x20 key, 0x22 text, 0x30 vector2, 0x31 vector3, 0x33 vector4, 0x32 colorRGB, 0x34 colorRGBA, 0x35-0x37 matrix, 0x38 transform, 0x39 bbox; array flag 0x10 in mFlags.
- Trust: verified in code (function bodies read). Caveats: Shows the code path only; whether a given property is read every frame or cached once at load is not established. Setting a value in a parent list may or may not be seen by lists already copied. Needs testing in game for which values actually take effect after a change. Review note: Read cPropertyList::GetProperty: map lookup then parent chain, null variant if missing. Matches. Setter body not read (source_checked '-').

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPropertyList::GetProperty | 0x006a24d0 | 0x006a24d0 | exact | src/game/SPEngine/SPPropertyList.cpp:1325 |
| SP::cPropertyList::GetProperty | 0x006a2530 | 0x006a2530 | exact | src/game/SPEngine/SPPropertyList.cpp:1335 |
| SP::cPropertyList::HasProperty | 0x006a2470 | 0x006a2470 | exact | src/game/SPEngine/SPPropertyList.cpp:1269 |
| SP::cPropertyList::SetProperty | 0x006a2e20 | 0x006a2e20 | equivalent | - |
| SP::cDirectPropertyList::GetProperty | 0x006a1e50 | 0x006a1e50 | exact | src/game/SPEngine/SPPropertyList.cpp:1135 |
| SP::cDirectPropertyList::GetIntProperty | 0x006a2660 | 0x006a2660 | exact | src/game/SPEngine/SPPropertyList.cpp:1364 |
| SP::cDirectPropertyList::GetFloatProperty | 0x006a2710 | 0x006a2710 | exact | src/game/SPEngine/SPPropertyList.cpp:1380 |
| SP::cDirectPropertyList::GetBoolProperty | 0x006a84f0 | 0x006a8520 | exact | match/slices/s006a7e40/s006a7e40.cpp |
| SP::cDirectPropertyList::SetIntProperty | 0x006a1880 | 0x006a1880 | exact | match/slices/s006a11b0/s006a11b0.cpp |
| SP::cDirectPropertyList::SetFloatProperty | 0x006a1910 | 0x006a1910 | exact | match/slices/s006a11b0/s006a11b0.cpp |
| SP::cDirectPropertyList::SetBoolProperty | 0x006a17e0 | 0x006a17e0 | exact | match/slices/s006a11b0/s006a11b0.cpp |
| SP::cDirectPropertyList::SetProperty | 0x006a30c0 | 0x006a30c0 | exact | match/slices/s006a30c0/s006a30c0.cpp |
| SP::cPropertyList::DeepCopy | 0x006a14d0 | 0x006a14d0 | exact | src/game/SPEngine/SPPropertyList.cpp:986 |
| SP::cDirectPropertyList::Copy | 0x006a2ad0 | 0x006a2ad0 | exact | src/game/SPEngine/SPPropertyList.cpp:1463 |

**Property name registry and the property file format**

- What the game does: Property files are text resources (type 0x00b1b104) with propertyList/endList blocks and property lines. ParseAndAddProperty strips comments, reads each line, and adds values to the open list. The 'property' ArgScript command registers a name, its ID, and a type from an enum table (g_propTypeEnumTable). RegisterPropertyName records name-to-ID, and GetIDFromNameLocal resolves a name to its ID. Preloading walks every property resource of that type and keeps those with a special key.
- What a mod could do: Look up a property by its readable name, see every name and type the game knows, and register new property names so a mod can add its own values to property files. A mod could ship a property file that is loaded through the same path as the game's own.
- Luau API it suggests: `local id = game.props.idOf('name') ; game.props.registerName('myValue', id, 'float') ; game.props.loadFile(resourceKey)`
- Value / difficulty: high / medium. Access: call, read-field, tuning.
- Data: Property resource type 0x00b1b104 (sAppProperties uses instance 0x8ea246b, group 0 as the base app property list). Preload key is the same type. Property file tokens: 'propertyList <name>', 'endList', 'end'. Type-name strings include bool, char8, int8..int64, uint8..uint64, float, double, string8, string16, key, flags, text, vector2..vector4, colorRGB, colorRGBA, matrix2..4, transform, bbox, and array suffix. Message-server handler registered with ID 0xf62ade. Type enum table: g_propTypeEnumTable.
- Trust: verified in code (function bodies read). Caveats: The meaning of the 0xf62ade message handler is not established here. Whether property files load before or after the game starts reading each value is not shown in this batch. Review note: Read RegisterPropertyName: stores lowercase name to ID and ID to name maps. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPropertyManager::RegisterPropertyName | 0x006aa3f0 | 0x006aa420 | exact | src/game/SPEngine/SPPropertyManager.cpp:3102 |
| SP::cPropertyManager::RegisterPropertyNameLocal | 0x006aa5e0 | 0x006aa610 | exact | src/game/SPEngine/SPPropertyManager.cpp:3157 |
| SP::cPropertyManager::GetIDFromNameLocal | 0x006a6240 | 0x006a6270 | exact | src/game/SPEngine/SPPropertyManager.cpp:1941 |
| SP::cPropertyManager::ParseAndAddProperty | 0x006aaa10 | 0x006aaa40 | exact | src/game/SPEngine/SPPropertyManager.cpp:3331 |
| `anonymous namespace'::cPropertyCommand::Execute | 0x006aa640 | 0x006aa670 | exact | src/game/SPEngine/SPPropertyManager.cpp:3166 |
| `anonymous namespace'::cAppPropsCommand::Execute | 0x006a3ce0 | 0x006a3cf0 | exact | src/game/SPEngine/SPPropertyManager.cpp:1228 |
| `anonymous namespace'::cPropertyListCommand::Execute | 0x006a3ac0 | 0x006a3ad0 | equivalent | src/game/SPEngine/SPPropertyManager.cpp:1198 |
| `anonymous namespace'::cPropertyListCommand::OnEndParse | 0x006a3c30 | 0x006a3c40 | exact | src/game/SPEngine/SPPropertyManager.cpp:1213 |
| EA::ArgScript::cCommandStateT<SP::cPropertyManager,EA::ArgScript::cMetaCommandBase>::OnRegister | 0x006a38c0 | 0x006a38c0 | exact | src/game/SPEngine/SPPropertyManager.cpp:1107 |
| `anonymous namespace'::ParseVariantValue | 0x006a6340 | 0x006a6370 | exact | src/game/SPEngine/SPPropertyManager.cpp:1976 |
| `anonymous namespace'::InitVariantValue | 0x006a4990 | 0x006a49c0 | exact | src/game/SPEngine/SPPropertyManager.cpp:1596 |
| `anonymous namespace'::GetVariantTypeDescription | 0x006a5690 | 0x006a56c0 | exact | src/game/SPEngine/SPPropertyManager.cpp:1657 |
| `anonymous namespace'::GetVariantValueDescription | 0x006a8610 | 0x006a8640 | exact | src/game/SPEngine/SPPropertyManager.cpp:2478 |

**Typed property getters (list, key, default)**

- What the game does: The property list (cPropertyList) is read through typed getters: GetPropertyAsUint32, GetPropertyT<int> (GetFloatProperty name in the file), GetPropertyT<float> (GetPropertyFloat), GetPropertyAsIntArray, GetPropertyAsFloatArray and GetPropertyAsVector3Array. Each takes a list, a property key and an optional default and returns a success flag and the value. Attribute-table setup in the file (InitMainAttributes, InitVisualizedTribeAttributes) registers the tribe and main attributes.
- What a mod could do: Read any tuning or property by key from Luau, and write mod tuning using the same keys.
- Luau API it suggests: `game.prop.get_float(list, key, default); game.prop.get_int_array(list, key); game.prop.modification_count(list)`
- Value / difficulty: medium / easy. Access: read-field, write-field, call.
- Data: Property key hashes (see the city music config and building attribute entries). GetModificationCount lets a caller detect changes.
- Trust: verified in code (function bodies read). Caveats: The getters in this file are exact, but their TSV dev names and their file contain unrelated code too, so check each VA before use. Not tried in game. Review note: Merged with 'Typed property getters' (SPPropertyHelpers). Read GetPropertyAsUint32 and GetPropertyFloat: null-list and type checks, default fallback. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetPropertyAsUint32 | 0x004af210 | 0x004af730 | exact | src/game/SPGonzago/SPCastingManager.cpp:1061 |
| SP::GetPropertyT<float> | 0x004e1c70 | 0x004e1ce0 | exact | src/game/SPGonzago/SPCastingManager.cpp:1011 |
| SP::GetPropertyT<int> | 0x0040cf10 | 0x0040cf10 | exact | src/game/SPGonzago/SPCastingManager.cpp:651 |
| SP::GetPropertyAsIntArray | 0x006a07d0 | 0x006a07d0 | exact | src/game/SPGonzago/SPCastingManager.cpp:1109 |
| SP::GetPropertyAsFloatArray | 0x006a08b0 | 0x006a08b0 | exact | src/game/SPGonzago/SPCastingManager.cpp:1079 |
| SP::GetPropertyAsVector3Array | 0x006a0990 | 0x006a0990 | exact | src/game/SPGonzago/SPCastingManager.cpp:1094 |
| SP::cPropertyList::GetModificationCount | 0x006237a0 | 0x006237d0 | exact | src/game/SPGonzago/SPCastingManager.cpp:1027 |
| $E245 | 0x01313370 | 0x01313370 | exact | src/game/SPGonzago/SPCastingManager.cpp:1034 |
| $E257 | 0x01313880 | 0x01313880 | exact | src/game/SPGonzago/SPCastingManager.cpp:1052 |
| SP::GetPropertyAsVector2 | 0x006a10c0 | 0x006a10c0 | exact | src/game/SPEngine/SPPropertyHelpers.cpp:52 |
| SP::GetPropertyAsVector3 | 0x006a1110 | 0x006a1110 | exact | src/game/SPEngine/SPPropertyHelpers.cpp:66 |
| SP::GetPropertyAsVector4 | 0x006a1160 | 0x006a1160 | exact | src/game/SPEngine/SPPropertyHelpers.cpp:80 |
| SP::GetPropertyAsColorRGB | 0x006a11b0 | 0x006a11b0 | exact | src/game/SPEngine/SPPropertyHelpers.cpp:94 |
| SP::GetPropertyAsColorRGBA | 0x006a1200 | 0x006a1200 | exact | src/game/SPEngine/SPPropertyHelpers.cpp:109 |
| SP::GetPropertyAsKey | 0x006a1250 | 0x006a1250 | exact | src/game/SPEngine/SPPropertyHelpers.cpp:124 |
| SP::GetPropertyAsKeyInstance | 0x006a12a0 | 0x006a12a0 | exact | src/game/SPEngine/SPPropertyHelpers.cpp:139 |
| SP::GetPropertyAsKeyGroup | 0x006a12e0 | 0x006a12e0 | exact | src/game/SPEngine/SPPropertyHelpers.cpp:154 |
| SP::GetPropertyAsKeyArray | 0x0041e920 | 0x0041e8e0 | exact | match/slices/s0041e730/s0041e730.cpp |
| SP::GetPropertyAsText | 0x006a1360 | 0x006a1360 | exact | src/game/SPEngine/SPPropertyHelpers.cpp:184 |
| SP::GetPropertyAsString8 | 0x006a13b0 | 0x006a13b0 | exact | src/game/SPEngine/SPPropertyHelpers.cpp:199 |
| SP::GetPropertyAsUint32Array | 0x006a0840 | 0x006a0840 | exact | match/synth/vcall24_type_flags_query.cpp |
| SP::GetPropertyAsString16Array | 0x006a0bc0 | 0x006a0bc0 | exact | match/synth/vcall24_type_flags_query.cpp |
| SP::GetPropertyAsVector2Array | 0x006a0920 | 0x006a0920 | exact | src/game/SPEngine/SPPropertyHelpers.cpp:37 |

**Built-in 'prop' and listProps debug cheats**

- What the game does: At init the property manager registers two cheat commands. cPropCheat ('prop') takes a property name and an optional value and reads or sets it on the app property list, failing with 'no such property' for unknown names. cListPropsCheat lists properties, optionally by wildcard, list name, or ID, and can show descriptions, printing 'name = value (type) suffix' lines through the parser output.
- What a mod could do: Reuse the existing 'prop' console command as a model for an in-game property inspector. A mod can enumerate the same data for a debug overlay.
- Luau API it suggests: `game.cheats.run('prop', 'name', value) (only if the cheat manager is exposed)`
- Value / difficulty: medium / easy. Access: call, hook.
- Data: Cheat name 'prop' (registered via CheatManager AddCheat). listProps options: --list, --ids, --desc, and a wildcard argument.
- Trust: verified in code (function bodies read). Caveats: The cListPropsCheat command name string was not confirmed in this batch; the 'listProps' name is inferred from the class name. Cheats are enabled only when the cheat manager exists. Review note: Merged with 'Property manager message handler ID' (same VA 006a9b60, Init). Read Init: registers factory, app-property key. Cheat registration not read in the lines inspected.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPropertyManager::Init | 0x006a9b60 | 0x006a9b90 | equivalent | src/game/SPEngine/SPPropertyManager.cpp:2900 |
| `anonymous namespace'::cPropCheat::Execute | 0x006a9790 | 0x006a97c0 | equivalent | src/game/SPEngine/SPPropertyManager.cpp:2831 |
| `anonymous namespace'::cListPropsCheat::Execute | 0x006a9470 | 0x006a94a0 | exact | src/game/SPEngine/SPPropertyManager.cpp:2738 |
| `anonymous namespace'::cListPropsCheat::Description | 0x006a3950 | 0x006a3950 | exact | match/synth/stdcall_switch2_str_else_null.cpp |

**Game mode tuning floats from the mode property list**

- What the game does: cModeTuning::UpdateFromGameMode fetches the current game mode's property list and sets eight float tuning values. Each has a default. If a property (hashed ids 0x4d04a47, 0x27b6c6e, 0x27b6d2a, and more) is present with float type, it overrides the default.
- What a mod could do: Change per-mode numbers (for example how fast things run in a mode) from the mode's property list.
- Luau API it suggests: `ribosome.tuning.mode(name) once ids are named`
- Value / difficulty: low / medium. Access: tuning.
- Data: property ids 0x4d04a47, 0x27b6c6e, 0x27b6d2a (others not read); defaults in globals gTune_0156b390 to 0156b3a8 and gVec_016880d4
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Only the first three of eight property ids were read; the meaning of each float is not known. Not tried in the game. Review note: Only three of eight property ids known and no meaning for any; not usable yet.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cModeTuning::UpdateFromGameMode | 0x00b72640 | 0x00b72750 | exact | src/game/SPGonzago/_at_00b70000.cpp:3178 |

**Motive tuning block load**

- What the game does: cMotiveTuning::Init loads a tuning instance by id. If the id is 0 it uses the default id 0xf71fa311. The block holds about 50 float fields and a few words, but their names are not in the source (f00 through fc8 are placeholders).
- What a mod could do: Find and override the motive tuning instance when the field names are mapped.
- Luau API it suggests: `game.tuning.motives(id)`
- Value / difficulty: low / hard. Access: tuning.
- Data: Default tuning instance id 0xf71fa311; the struct has float fields f00 to fc8 and word fields u68, u70, u78, u80, u88
- Trust: not checked in this review (kept as first written). Caveats: Code read only, not tested in game. Field meanings are unknown, so the tuning values cannot be named yet. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cMotiveTuning::Init | 0x00b71480 | 0x00b71580 | exact | src/game/SPGonzago/SPMotives.cpp:30 |

**Read-only tuning factors for loyalty, bio-stabilizers, uber turret protection and home-planet targeting**

- What the game does: cUniverseSimulatorTuning holds five values read from a property list: a loyalty booster time bonus factor, two bio-stabilizer time bonus factors (infection and collapse), an uber turret protection factor (floats) and an int count of buildings needed for targeting the home planet. UpdateTuning reads them by property ID. HandleMessage re-reads them only when message 0xf62def arrives with type 0x3e9793b5.
- What a mod could do: A mod could rewrite these five numbers to rebalance loyalty, bio-stabilizers, uber turret protection and the home-planet targeting rule. Writing the property list and posting the reload message would make the change take effect without restart.
- Luau API it suggests: `game.tuning.set('loyaltyBoosterTimeBonus', 1.5); game.tuning.reload(); ribosome.on('tuning.changed', fn)`
- Value / difficulty: medium / easy. Access: tuning, write-field, message.
- Data: Property IDs: 0x4f8e875 float loyalty booster time bonus; 0x4f8e87b float bio stabilizer infection time bonus; 0x4f8e88b float bio stabilizer collapse time bonus; 0x4f8e892 float uber turret protection factor; 0x52f0f6a int buildings for targeting home planet (type 9). Reload message: 0xf62def with message type 0x3e9793b5. Field offsets +0x1c..+0x2c in cUniverseSimulatorTuning.
- Trust: verified in code (function bodies read). Caveats: Property IDs are hashes; the friendly names are guesses from the field names, not strings in the binary. Meaning of the home-planet building count is inferred from its name only. Only values with the expected type code are applied. Code reading only; not tried in game. Review note: Read UpdateTuning and HandleMessage: matches (property IDs 0x4f8e875, 0x4f8e87b, 0x4f8e88b, 0x4f8e892, 0x52f0f6a). Value lowered to medium: five niche factors.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cUniverseSimulatorTuning::UpdateTuning | 0x0107bd40 | 0x0107bd70 | exact | src/game/SPGonzago/SPUniverseSimulatorTuning.cpp:103 |
| cUniverseSimulatorTuning::HandleMessage | 0x0107bea0 | 0x0107bed0 | exact | src/game/SPGonzago/SPUniverseSimulatorTuning.cpp:135 |
| SP::cUniverseSimulatorTuning::`scalar deleting destructor' | 0x0107be40 | 0x0107be70 | exact | match/slices/s0107be40/s0107be40.cpp |

**Planet species cap and other hard limits**

- What the game does: Several limits are hard-coded in these files: at most nine plant species per planet (AddPlantSpecies), one set of ten health and ten energy upgrade rungs, and eleven travel-range rungs. They are not in the tuning data.
- What a mod could do: Raise the species cap or the upgrade ladders by patching the limit, or by a mod that bypasses AddPlantSpecies and writes the list directly (riskier).
- Luau API it suggests: `game.planet.maxPlantSpecies (read-only unless patched)`
- Value / difficulty: medium / hard. Access: write-field, tuning.
- Data: Cap constant 9 in AddPlantSpecies; ten health and ten energy item IDs; eleven travel item IDs.
- Trust: verified in code (function bodies read). Caveats: Source only. Changing these numbers risks save and UI mismatches. Not tested. Review note: Read AddPlantSpecies: it rejects duplicates and returns false when the list already holds 9 or more species (count >= 9), matching the cap. CalcMaxTravelDistance searches travel items. Ribosome already controls planet species with planets.populate; this would be a byte patch of the constant.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSimPlanetLowLOD::AddPlantSpecies | 0x00c809d0 | 0x00c80b70 | exact | src/game/SPGonzago/SPSimPlanetLowLOD.cpp:1741 |
| SP::cSPSimulatorPlayerUFO::CalcMaxTravelDistance | 0x00ffc6d0 | 0x00ffc580 | exact | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:1623 |

**Generic field lookup for game data objects**

- What the game does: cGameData::GetFieldValues returns a game object's named field values through the serializer tables. The base type's Init, Write and cGameData constructor set up the attribute table, which includes mpGameDataOwner, mIsDestroyed, mPoliticalID, mDefinitionID and mID.
- What a mod could do: Read any game object field by name for a generic inspector, or read political ID and destroyed state for a quick check.
- Luau API it suggests: `game.object.fields(handle) and game.object.politicalId(handle)`
- Value / difficulty: medium / easy. Access: read-field, call.
- Data: Attribute names and IDs: mpGameDataOwner 0x240e421, mIsDestroyed 0x240e422, mPoliticalID 0x240e423, mDefinitionID 0x2e9efd3, mID 0x3cdd54b. Serializer table gVarTable and tag 0x1a80d26.
- Trust: verified in code (function bodies read). Caveats: Attribute table is from source lines 616 to 620; field offsets are listed in the Attribute constructors. Not tested in game. Review note: Read cGameData Init/Write/ctor and InitGameDataAttributes. The attribute table has exactly five entries (names and ids match). Corrected: the attribute offsets are mpGameDataOwner +0x2c, mIsDestroyed +0x21, mPoliticalID +0x30, mDefinitionID +0x28, mID +0x24 (from the Attribute constructors; header offsets not checked against bodies of getters). The listed GetFieldValues function (00b18420) was not found in the source file and its behaviour was not confirmed, so "read any field by name" is overstated: this is a five-field base table; derived classes add their own tables. Value lowered to medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGameData::GetFieldValues | 0x00b18420 | 0x00b18360 | exact | match/slices/s00b18420/s00b18420.cpp |
| SP::cGameData::Init | 0x00b18400 | 0x00b18340 | exact | src/game/SPGonzago/SPGameData.cpp:493 |
| SP::cGameData::Write | 0x00b18590 | 0x00b184d0 | exact | src/game/SPGonzago/SPGameData.cpp:565 |
| SP::cGameData::cGameData | 0x00b18660 | 0x00b185a0 | exact | src/game/SPGonzago/SPGameData.cpp:593 |
| $E210 | 0x013194a0 | 0x013194a0 | exact | src/game/SPGonzago/SPGameData.cpp:612 |

**Name to id hash (FNV) used for property and message names**

- What the game does: SPIDFromName returns the FNV hash of a name string with the standard offset basis 0x811c9dc5 and a flag argument of 1. The game uses numeric ids for properties, messages and tuning, and this function is the bridge from a readable name to the id.
- What a mod could do: Turn a readable property or message name into the id the game uses, so a mod can refer to things by name.
- Luau API it suggests: `ribosome.id('space.colony.max_spice') returns the 32-bit id`
- Value / difficulty: medium / easy. Access: call.
- Data: FNV offset 0x811c9dc5; third argument 1 (not named in the source).
- Trust: verified in code (function bodies read). Caveats: The third argument of FNV1_String8 is named charCase in one header and 'lower' in another, so it most likely lowercases the string first; the finding that it is 'not named' is therefore resolved to 'probably lowercases'. Matches the state-name id use. Ribosome can implement this hash in Luau itself without calling the game. Review note: Read SPIDFromName: exactly FNV1_String8(name, 0x811c9dc5, 1). Value lowered to medium because the hash can be written in script directly; no hook is needed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SPIDFromName | 0x00571cf0 | 0x00571cf0 | exact | src/game/SPGonzago/SPAdjectives.cpp:11 |

**Cell level kind to block table and clamped level add**

- What the game does: FUN_00e52910_00e52910 picks which table in a cell slot to use from the cell game's level kind (kind 0 uses slot +0x248, 1 uses +0xe0, 2 uses +0x194, other uses +0xe0, falling back when the table entry is -1). FUN_00e52a40 adds two values and clamps the result to the range 0..19 (0x13).
- What a mod could do: Read or change which block table a cell level uses, or change the level cap (19) when a level is added.
- Luau API it suggests: `ribosome.cell.levelCap() / ribosome.cell.blockTable(level)`
- Value / difficulty: low / easy. Access: read-field, tuning.
- Data: Cell game pointer gCellGame_16b3c04; level kind at +0x7c; offsets +0x248, +0xe0, +0x194; cap 0x13.
- Trust: not checked in this review (kept as first written). Caveats: Cap of 19 is the clamp in code; the level meaning is inferred from the SPCellGame call site (sLevelAdd). Not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00e52910_00e52910 (level kind to block table) | 0x00e52910 | 0x00e528f0 | exact | src/game/SPGonzago/_at_00e52910.cpp:14 |
| SP::sLevelAdd | 0x00e52a40 | 0x00e52a20 | exact | src/game/SPGonzago/_at_00e52a40.cpp:5 |


### Save data and persistence

Save areas, save formats and what is written to a save.

**Named save areas and their directories**

- What the game does: SP::CreateDefaultSaveAreas registers named save areas keyed by 32-bit IDs: Pictures, Movies, Animations, Games/Game0, Preferences, and a graphics package. Each one is a directory or package save created by CreateDirectorySave, CreateCachedDirectorySave, CreatePackageSave, or CreateLocationSave and stored with RegisterSaveArea. GetSaveArea and IsSaveArea look them up. SaveResource and SaveNamedResource route a resource to a save area, through the property manager for one special type (0x00b1b104) and through the registry otherwise.
- What a mod could do: Redirect or read the game's output locations (screenshots, movies, saved creatures, preferences). A mod could add its own save area in the same style for exported content.
- Luau API it suggests: `game.saves.area('Pictures') ; game.saves.saveResource(res, area) ; game.saves.flushAll()`
- Value / difficulty: medium / medium. Access: call, read-field.
- Data: Save area keys include 0x11ac196 (Pictures), 0x11ac197 (Movies), 0x11ac198 (Animations), 0x4729a47 (Games/Game0), 0x11ac192 (Preferences), 0x11ac1ac (graphics package). Directory roots come from a directory key (0xa0214b, 0xa02151). Property-typed resources use type 0x00b1b104.
- Trust: verified in code (function bodies read). Caveats: The directory-key to path mapping (0xa0214b, 0xa02151) was not resolved. CreateLocationSave and CreatePackageSave are marked equivalent, not exact. Review note: Read SP_CreateDefaultSaveAreas: Pictures 0x11ac196, Movies 0x11ac197, Animations 0x11ac198. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CreateDefaultSaveAreas | 0x006b37d0 | 0x006b3760 | equivalent | src/game/SPEngine/SPSaveAreas.cpp:1077 |
| SP::RegisterSaveArea | 0x006b3760 | 0x006b36f0 | exact | src/game/SPEngine/SPSaveAreas.cpp:1071 |
| SP::CreateDirectorySave | 0x006b2620 | 0x006b25b0 | equivalent | src/game/SPEngine/SPSaveAreas.cpp:736 |
| SP::CreateCachedDirectorySave | 0x006b2dc0 | 0x006b2d50 | equivalent | src/game/SPEngine/SPSaveAreas.cpp:905 |
| SP::CreatePackageSave | 0x006b3240 | 0x006b31d0 | equivalent | src/game/SPEngine/SPSaveAreas.cpp:987 |
| SP::CreateLocationSave | 0x006b3430 | 0x006b33c0 | equivalent | src/game/SPEngine/SPSaveAreas.cpp:1019 |
| SP::GetSaveArea | 0x006b1f90 | 0x006b1f20 | exact | src/game/SPEngine/SPSaveAreas.cpp:555 |
| SP::IsSaveArea | 0x006b1f60 | 0x006b1ef0 | exact | src/game/SPEngine/SPSaveAreas.cpp:540 |
| SP::FlushAllSaveAreas | 0x006b1fc0 | 0x006b1f50 | exact | src/game/SPEngine/SPSaveAreas.cpp:566 |
| SP::SaveResource | 0x006b1d50 | 0x006b1ce0 | exact | src/game/SPEngine/SPSaveAreas.cpp:482 |
| SP::SaveNamedResource | 0x006b4010 | 0x006b3fa0 | equivalent | src/game/SPEngine/SPSaveAreas.cpp:1193 |
| SP::UpdateSaveAreas | 0x006b22a0 | 0x006b2230 | exact | src/game/SPEngine/SPSaveAreas.cpp:677 |

**Package and extension-mapping lookup for mods**

- What the game does: OpenPreCommitFile opens a packed-file database from a directory under a directory key, sets a hole-use flag, wraps it in an LRU cache, starts it (Start(3,6,0)) and registers it with the resource manager as database 1 with priority 1000, returning server and cache references. cDirectoriesCheat_Execute does the same for a packed file without the cache. ReadExtensionMappingsFromPropFile reads file-extension mappings from a property file.
- What a mod could do: Mount a mod's package directory as a resource database with a chosen priority, so its files override base content. Read extension mappings the game uses for file types.
- Luau API it suggests: `game.packages.mount(directory, priority) ; game.packages.unmount(handle)`
- Value / difficulty: high / hard. Access: call, write-field.
- Data: Database priority 1000 and database kind 1 (cDirectoriesCheat_Execute). Hole-use id 0x12 for packed-file holes. Property section keys 0x4334f33 (mapping list) and file 0x1c7ac81.
- Trust: verified in code (function bodies read). Caveats: cDirectoriesCheat_Execute is registered as a debug cheat, so its normal use from the game may differ. Mounting a package at runtime, and the effect of the priority, were not tested. Mounting needs care with caching and with the 'Start' handshake (DbService::Start(3, 6, 0)). Review note: Read OpenPreCommitFile and cDirectoriesCheat_Execute: both open a DatabasePackedFile, call Start(3,6,0) and RegisterDatabase(1, srv, 1000). OpenPreCommitFile also does so (not only the cheat). Text corrected.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| OpenPreCommitFile | 0x006b2b30 | 0x006b2ac0 | equivalent | src/game/SPEngine/SPSaveAreas.cpp:855 |
| cDirectoriesCheat_Execute | 0x006b3050 | 0x006b2fe0 | equivalent | src/game/SPEngine/SPSaveAreas.cpp:955 |
| ReadExtensionMappingsFromPropFile | 0x006b2110 | 0x006b20a0 | equivalent | src/game/SPEngine/SPSaveAreas.cpp:621 |

**Async save jobs**

- What the game does: Saves run as jobs. AsyncSave holds a target, a provider and a key, and Finish completes it. cAsyncStream::SerializeJob runs a serialize step as a job, and FlushAll waits for pending saves to complete. Job6B and JobHolder6 manage the job state.
- What a mod could do: Know when a save has finished writing, and flush pending saves before quitting or before reading a file a mod just wrote.
- Luau API it suggests: `game.saves.onFlushed(fn) ; game.saves.flushAll()`
- Value / difficulty: low / medium. Access: event, call.
- Data: Stream name tag 'UTF/MemoryStream' used for the in-memory stream.
- Trust: not checked in this review (kept as first written). Caveats: Async completion ordering and threading are not verified by reading alone. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAsyncStream::SerializeJob | 0x006b47a0 | 0x006b4730 | exact | src/game/SPEngine/SPSaveAsync.cpp:481 |
| SP::cAsyncStream::FlushAll | 0x006b4840 | 0x006b47d0 | exact | src/game/SPEngine/SPSaveAsync.cpp:498 |
| AsyncSave::AsyncSave | 0x006b48d0 | 0x006b4860 | exact | src/game/SPEngine/SPSaveAsync.cpp:510 |
| AsyncSave::Finish | 0x006b4a10 | 0x006b49a0 | exact | src/game/SPEngine/SPSaveAsync.cpp:531 |
| FUN_006b4b60 (save-to-provider helper) | 0x006b4b60 | 0x006b4af0 | equivalent | src/game/SPEngine/SPSaveAsync.cpp:564 |
| JobBaseB::Complete | 0x006b4ce0 | 0x006b4c70 | equivalent | src/game/SPEngine/SPSaveAsync.cpp:605 |

**Planet record save view and database load hooks**

- What the game does: SimSaveGame sets up the save-game view with version-like constants and reads or writes per-planet records. LoadDatabaseFromSave (00ba9d60) loads the database from a save and brackets it with the dbreadinitiated and dbreadcompleted names. SimSelf::FUN_00bbf2b0 writes a planet record (partial).
- What a mod could do: Run code when a save finishes loading (after dbreadcompleted), or read the planet record fields that get saved.
- Luau API it suggests: `ribosome.on('save.loaded', fn) ; game.planet.record(id).flags`
- Value / difficulty: medium / hard. Access: event, read-field.
- Data: Strings dbreadinitiated (0x0145fc38) and dbreadcompleted (0x0145fc18); per-planet record fields such as flags at +0x2c
- Trust: not checked in this review (kept as first written). Caveats: The write routine is only partly matched. Save format details were not checked against a real save file. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SimSaveGame::FUN_00bbf1f0 (save view setup) | 0x00bbf1f0 | 0x00bbf360 | exact | src/game/SPGonzago/_at_00bb0000.cpp:1501 |
| SimSelf::FUN_00bbf2b0 (planet record write) | 0x00bbf2b0 | 0x00bbf420 | partial | src/game/SPGonzago/_at_00bb0000.cpp:1540 |
| LoadDatabaseFromSave | 0x00ba9d60 | 0x00ba9ef0 | equivalent | src/game/SPGonzago/_at_00ba0000.cpp:4437 |

**Save snapshot attribute table**

- What the game does: The snapshot table lists the save fields: mFileVersionMajor, mFileVersionMinor, mObjectCountMap, mTimeStamp, mGameMode, mbSnapshot and mCurrentPlanetKey. Each entry has its own read and write routine.
- What a mod could do: Read the save file version, time stamp, mode and current planet from a save, or add a custom field.
- Luau API it suggests: `ribosome.save.header()`
- Value / difficulty: medium / medium. Access: read-field, write-field.
- Data: Fields mFileVersionMajor (0x4162d88), mFileVersionMinor (0x4162d89), mObjectCountMap (0x4162d8a), mTimeStamp (0x4162d8b), mbSnapshot (0x64bc1cf), mCurrentPlanetKey (0x64be534)
- Trust: verified in code (function bodies read). Caveats: Attribute hash names are not expanded; the table is in the file at the lines given. Review note: Read InitGameSnapshotAttributes: matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E247 | 0x0131b210 | 0x0131b210 | exact | src/game/SPGonzago/SPGamePersistenceManager.cpp:393 |

**Named-field serializer for save and object records**

- What the game does: cVarListSerializer walks a list of serializable variables (with a signature), writes a header, then writes each field as a tagged value; typed writers turn ints, floats, vec2 and hex into strings. Tag output looks like <name>value</name>, and the static field name is 'field_name'.
- What a mod could do: Understand the save layout; read or write named values into a mod's own save record in the same style.
- Luau API it suggests: `ribosome.save.writeFields(record, {score=3})`
- Value / difficulty: medium / hard. Access: read-field, write-field, call.
- Data: field name 'field_name' (SPLoadSaveHelp.cpp:232); float formats '%f,%f,%f'; hex format '0x%08x,0x%08x,0x%08x'; tag format '<%s>%s</%s>'
- Trust: not checked in this review (kept as first written). Caveats: Serialize is only partly read (the header and the first loop). The save container and where a mod's record goes are not read. Not tried in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVarListSerializer::Init | 0x00692880 | 0x00692840 | exact | src/game/SPEngine/SPLoadSaveHelp.cpp:415 |
| SP::cVarListSerializer::Serialize | 0x00692900 | 0x006928c0 | exact | src/game/SPEngine/SPLoadSaveHelp.cpp:439 |
| SP::cVarListSerializer::cVarListSerializer | 0x00692f90 | 0x00692f50 | exact | src/game/SPEngine/SPLoadSaveHelp.cpp:622 |
| SP::cVarListSerializer::GetFields | 0x00695960 | 0x00695940 | equivalent | src/game/SPEngine/SPLoadSaveHelp.cpp:1456 |
| SP::WriteVariant | 0x00693390 | 0x00693360 | equivalent | src/game/SPEngine/SPLoadSaveHelp.cpp:738 |
| SP::cTypedValueToStringT<__int64>::Write | 0x00694ec0 | 0x00694e90 | exact | src/game/SPEngine/SPLoadSaveHelp.cpp:1258 |
| SP::cTypedValueToStringT<cSPVector2>::Write | 0x00694fe0 | 0x00694fb0 | exact | src/game/SPEngine/SPLoadSaveHelp.cpp:1294 |

**Serialization helpers define the save format for simulator fields**

- What the game does: SPSimulatorSerialization holds the read and write helpers for each field type: 32-bit ints, keys, game time, timers, object pointers (by ID or by lookup), and XML dumps for the editor and debugging. These are the building blocks used by the Write and Read functions above.
- What a mod could do: Use the XML dump helpers as a reference to inspect simulator state; build a field reader for a mod's own save data with the same helpers.
- Luau API it suggests: `(reference for save-format work; not a direct API)`
- Value / difficulty: low / hard. Access: read-field.
- Data: Field type helpers: ReadInt32, ReadInt32x3, ReadInt32x4, ReadUint64, ReadUint8, ReadKey, ReadGameTime, ReadTimer, ReadObjectPtr variants, matching Write functions and ToXml variants.
- Trust: not checked in this review (kept as first written). Caveats: Source only. Not run; the object-pointer variants depend on a per-object ID lookup not traced here. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ReadGameTime | 0x00b26970 | 0x00b26950 | exact | src/game/SPGonzago/SPSimulatorSerialization.cpp:277 |
| ReadTimer | 0x00ae3470 | 0x00ae33f0 | exact | src/game/SPGonzago/SPSimulatorSerialization.cpp:284 |
| ToXmlFloat | 0x00acbb80 | 0x00acbac0 | exact | src/game/SPGonzago/SPSimulatorSerialization.cpp:535 |
| ToXmlKeyList | 0x00ae5700 | 0x00ae5680 | exact | src/game/SPGonzago/SPSimulatorSerialization.cpp:553 |

**Inventory read and serializer**

- What the game does: Read restores the space inventory from a stream using the inventory serializer list (kSpaceInventorySerializerList).
- What a mod could do: Know how the inventory is saved, for save tools.
- Luau API it suggests: no API was sketched in the findings
- Value / difficulty: low / hard. Access: read-field.
- Data: Serializer list kSpaceInventorySerializerList at 0x01579ed8.
- Trust: not checked in this review (kept as first written). Caveats: Save format. Not tried in the game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayerInventory::Read | 0x00ff50f0 | 0x00ff4fa0 | exact | src/game/SPGonzago/SPPlayerInventory.cpp:1168 |

**Galactic Adventures profile and play-history attributes**

- What the game does: init_15a38b8 registers profile attributes such as mLevelsToUnlockOnActivateOrShutdown, mLastSavedGame, mNumCaptainsBroughtToLevel10, mNumAdventuresQuickplayed, mNumAdventuresCreated, mGGEScenarioTerrainDB, mScenarioToTerrain, mScenarioToScript, mTerrainToScenario, and mCompletedImpostors. init_15a3a60 registers the remaining ones at the next address.
- What a mod could do: Read a player's Galactic Adventures stats or completion data, or patch a profile count.
- Luau API it suggests: `game.profile.get('mNumAdventuresCreated')`
- Value / difficulty: medium / medium. Access: read-field, write-field.
- Data: Attribute names listed above; each attribute has a hash, a size, and read, write, text and validate functions
- Trust: verified in code (function bodies read). Caveats: Addresses are not in the batch TSV; taken from source comments. Not tested in game. Review note: Read init_15a38b8: attribute names/hashes; matches. mLocation offsets (e.g. 0x254) are attribute offsets in the data struct.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| init_15a38b8 (profile attributes) | 0x0136da30 | 0x0136da30 | exact | src/game/SPGonzago/_at_01360000.cpp:209 |
| init_15a3a60 | 0x0136dcb0 | 0x0136dcb0 | exact | src/game/SPGonzago/_at_01360000.cpp:299 |

**zlib stream wrappers used by the save and resource code**

- What the game does: The EA zlib stream classes compress and decompress data through a stream interface, with settable buffer size, compression hint and compressed format. Callers choose the format.
- What a mod could do: A mod that reads or writes compressed save or resource data could reuse the same format settings.
- Luau API it suggests: `saves.compressStream(...) (only if a save format is needed)`
- Value / difficulty: low / medium. Access: call.
- Data: Buffer size and compression hint are settable on the stream objects.
- Trust: not checked in this review (kept as first written). Caveats: Generic library code. The save file format itself is not in this batch. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::IO::StreamCompressionZLib::SetCompressionHint | 0x0067d2e0 | 0x0067d2a0 | exact | src/game/SPEngine/EACompressionStreamZLib.cpp:266 |
| EA::IO::StreamCompressionZLib::Close | 0x0067d720 | 0x0067d6e0 | exact | src/game/SPEngine/EACompressionStreamZLib.cpp:485 |
| EA::IO::StreamDecompressionZLib::~StreamDecompressionZLib | 0x0067dbc0 | 0x0067db80 | exact | src/game/SPEngine/EACompressionStreamZLib.cpp:645 |

**Save and load unlocked item state**

- What the game does: The item state is written to and read from the save serialiser as an item list and an item flag map.
- What a mod could do: Read the unlock state for a backup, or migrate it. Add mod items into the save.
- Luau API it suggests: `save.itemState() / save.setItemState(state)`
- Value / difficulty: medium / hard. Access: read-field, write-field.
- Data: Serialiser calls: ReadItemList, WriteItemList, WriteItemFlagMap, ReadItemFlagMap. Item flag map is a hashtable of ID to bool.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Save format is inferred from the code. Changing it could corrupt saves. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCollectableItems::Write | 0x00593890 | 0x00593890 | exact | match/slices/s00593840/s00593840.cpp |
| SP::ReadItemList | 0x00594c70 | 0x00594c70 | exact | match/slices/s00593840/s00593840.cpp |
| SP::WriteItemList | 0x005957d0 | 0x005957d0 | exact | match/slices/s00595320/s00595320.cpp |

**Civ-stage event records in saves**

- What the game does: FUN_00cf7710 writes three civ-event records to a save with version 3; FUN_00cf7770 reads them back when the save version is recent enough and the version matches 3. These save the civ tutorial and event flags.
- What a mod could do: Read the civ tutorial and event flags from a save; keep mod flags in the same record set.
- Luau API it suggests: `not needed unless a save API exists`
- Value / difficulty: low / hard. Access: read-field.
- Data: Save version 3; minimum version check 0x1c0007; three records in g_168caf0.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Record layout not read. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivModeStrategy save writer (FUN_00cf7710) | 0x00cf7710 | 0x00cf7870 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1429 |
| cCivModeStrategy save reader (FUN_00cf7770) | 0x00cf7770 | 0x00cf78d0 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1442 |

**Behavior data serialization for a game object**

- What the game does: GO_00bc9a80::Serialize builds a local serializer over a name table with id 0x1a80d26 and writes the object's behavior data to a stream.
- What a mod could do: Know what behavior state is saved with a creature; add a custom saved value if the table can be extended.
- Luau API it suggests: no API was sketched in the findings
- Value / difficulty: low / hard. Access: read-field, call.
- Data: Serializer id 0x1a80d26; name table DAT_156d500.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Read from source only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cBehaviorTreeData::Write | 0x00bc9a80 | 0x00bc9bf0 | exact | match/slices/s00bc9a80/s00bc9a80.cpp |

**Serializable object graph by class ID**

- What the game does: cCOMSerializer maps class IDs to class info, keeps the ID-to-object pairs, and writes a class-object table with SaveClassObjects. ReadSerializableObject reads an object ID and a class ID from the stream, creates the object, and loads it when deep is set. onSetSPSerializable registers a new class ID the first time it is seen. GetCRC hashes an indexed entry.
- What a mod could do: Read a save's object graph for analysis, or add a new serializable class so a mod's objects persist in saves.
- Luau API it suggests: `game.saves.readObjects(path) ; game.saves.registerClass(classId, ctor)`
- Value / difficulty: medium / hard. Access: call, read-field, hook.
- Data: Class-ID map (RB tree keyed by uint32 class ID, entries hold read and instance counters). Stream key type tag kStreamTypeTag. Index limit 0xf4240 in GetCRC.
- Trust: not checked in this review (kept as first written). Caveats: The stream format and the meaning of each class ID were not mapped to game object types in this batch. Writing or changing objects in an existing save is risky. Needs testing in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCOMSerializer::ReadSerializableObject | 0x006a06a0 | 0x006a06a0 | exact | src/game/SPEngine/SPObjectDatabase.cpp:1618 |
| SP::cCOMSerializer::onSetSPSerializable | 0x006a0110 | 0x006a0110 | equivalent | src/game/SPEngine/SPObjectDatabase.cpp:1511 |
| SP::cCOMSerializer::loadSingleObject | 0x006a0360 | 0x006a0360 | equivalent | src/game/SPEngine/SPObjectDatabase.cpp:1548 |
| SP::cCOMSerializer::SaveClassObjects | 0x0069fb90 | 0x0069fb90 | equivalent | src/game/SPEngine/SPObjectDatabase.cpp:1410 |
| SP::cCOMSerializer::LoadClassObjects | 0x0069f1d0 | 0x0069f1d0 | equivalent | - |
| SP::cCOMSerializer::GetCRC | 0x0069ec20 | 0x0069ec20 | exact | src/game/SPEngine/SPObjectDatabase.cpp:1194 |
| SP::cObjectDatabase::OpenIStream | 0x0069e3a0 | 0x0069e3a0 | exact | match/slices/s0069e3a0/s0069e3a0.cpp |
| SP::cObjectDatabase::OpenOStream | 0x0069e470 | 0x0069e470 | exact | match/slices/s0069e3a0/s0069e3a0.cpp |
| SP::cObjectDatabase::HasKey | 0x0069e5d0 | 0x0069e5d0 | exact | match/slices/s0069e3a0/s0069e3a0.cpp |
| SP::cObjectDatabaseIStream::ReadVariant | 0x0069d540 | 0x0069d540 | equivalent | src/game/SPEngine/SPObjectDatabase.cpp:787 |
| SP::cObjectDatabaseOStream::WriteVariant | 0x0069d9d0 | 0x0069d9d0 | equivalent | src/game/SPEngine/SPObjectDatabase.cpp:906 |

**Interaction agent attributes for serialization**

- What the game does: A table of attribute descriptors (name, key, offset, default and read/write callbacks) lists the interaction agent's serialized fields: mType, mTimeStamp, mOriginalTargetPos, mbHasTarget, mUserData1 to mUserData4, mpTarget. Keys are 0x4bfec52 to 0x4bfec59 and 0x57a4efc.
- What a mod could do: Read a saved interaction agent's state; add a user data slot for a mod to keep its own state across saves.
- Luau API it suggests: `interaction.userData(n) and setUserData(n, v) that survive a save`
- Value / difficulty: medium / medium. Access: read-field, write-field.
- Data: Attribute names mType, mTimeStamp, mOriginalTargetPos, mbHasTarget, mUserData1, mUserData2, mUserData3, mUserData4, mpTarget; keys 0x4bfec52 to 0x4bfec59, 0x57a4efc.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Read from source only; not tested in game. The attribute table is named 'g_156d2a8' in the source; the offsets in it are relative to the agent object.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E205 | 0x01329420 | 0x01329420 | equivalent | src/game/SPGonzago/SPAIHelpers.cpp:110 |

**Achievement save data**

- What the game does: CVarList::Serialize and FUN_00676540 write and read the achievement values (a U32 vector per record, through the Stream and Writer interfaces). Container::Process, ModifyBool and Update change records in response to events. Shutdown tears the container down.
- What a mod could do: Read or edit saved achievement progress; reset progress from a mod; copy progress to a custom save slot.
- Luau API it suggests: `game.achievements.save.read(); game.achievements.save.reset(id)`
- Value / difficulty: medium / hard. Access: read-field, write-field, tuning.
- Data: Record bit fields f0, f1, f8; values and thresholds; stream interface vtables.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Read from source only; not tried in the game. Save format details are not confirmed; writing saves was not tried. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CVarList::Serialize | 0x00675260 | 0x00675220 | exact | src/game/SPEditors/SPAchievements.cpp:594 |
| FUN_00676540 (U32 vector writer) | 0x00676540 | 0x00676500 | exact | src/game/SPEditors/SPAchievements.cpp:716 |
| Container::Process | 0x00679e50 | 0x00679e10 | exact | src/game/SPEditors/SPAchievements.cpp:1114 |
| Container::ModifyBool | 0x00679630 | 0x006795f0 | exact | src/game/SPEditors/SPAchievements.cpp:833 |
| SP::Achievements::Controller::Shutdown | 0x0067a090 | 0x0067a050 | exact | src/game/SPEditors/SPAchievements.cpp:1181 |

**Relationship tables are written and read with the save**

- What the game does: WriteVarMap and RelWriter::A14e0 write the relationship tree (mRelationships, mEmpiresToDecayPending members) into the save stream. Member descriptors name the fields with hashed IDs.
- What a mod could do: Read the relationship table from a save for analysis; keep custom relationship fields across saves.
- Luau API it suggests: `game.save.readRelationships(save) (read-only)`
- Value / difficulty: low / medium. Access: read-field.
- Data: Member names mRelationships (hash 0x56920ba) and mEmpiresToDecayPending (hash 0x6538767), member offset 0x24 and 0x60.
- Trust: not checked in this review (kept as first written). Caveats: Source only; the save layout was not checked against a real save file. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| WriteVarMap | 0x00d00ff0 | 0x00d01150 | exact | src/game/SPGonzago/SPRelationshipSimulator.cpp:673 |
| RelWriter::A14e0 | 0x00d014e0 | 0x00d01640 | exact | src/game/SPGonzago/SPRelationshipSimulator.cpp:704 |

**Interactable object type, save and definition**

- What the game does: RetailInteractableObject::cInteractableObject::Write writes a type tag (0x398420d) followed by the spatial and noun data and its serializer list; Read is the matching read. InitFromDefinition sets up the object from a definition record.
- What a mod could do: Create an interactable object type with its own save data and definition, for missions or scenarios.
- Luau API it suggests: no API was sketched in the findings
- Value / difficulty: medium / hard. Access: read-field, write-field, call.
- Data: Type tag 0x398420d; serializer lists at 0x01573ee8 and 0x0157a1f8; version 0x1a80d26
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: InitFromDefinition body not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cInteractableObject::Write | 0x00c3fb00 | 0x00c3fc60 | exact | src/game/SPGonzago/SPInteractableObject.cpp:567 |
| SP::cInteractableObject::Read | 0x00c3fba0 | 0x00c3fd00 | exact | src/game/SPGonzago/SPInteractableObject.cpp:587 |
| SP::cInteractableObject::InitFromDefinition | 0x00c3fc80 | 0x00c3fde0 | equivalent | - |


### Resources, packages and asset keys

Loading, caching, naming and replacing game assets.

**Name to resource key and back**

- What the game does: SPKeyFromName turns a readable name into a resource key (type, group, instance): '!' forces group -1, '@' forces group 0, the text after the last '_' is the name part, a hex instance is parsed with strtoul, and '.ext' sets the type. SPNameFromKey does the reverse, using the resource manager to get the type name.
- What a mod could do: Refer to game assets by readable names in Luau; build a key for an asset the mod ships; print a key as a readable name for logs.
- Luau API it suggests: `local key = ribosome.key('creature_name.0x12345678'); ribosome.nameOf(key)`
- Value / difficulty: high / easy. Access: call.
- Data: name grammar: '!0x<instance>' group override (group 0xffffffff), '@' group 0, '_' separates name from instance, '.' starts the type extension, '0x%08x' hex formats for group, instance and type; default group passed by the caller
- Trust: verified in code (function bodies read). Caveats: The grammar is inferred from the branches of the decompiled code. The source has a comment noting a memchr miss where the original folds the delimiter onto name, so edge cases may differ. Not tried in game. Review note: Read SPKeyFromName and SPNameFromKeyA/W. Corrected: group defaults to the caller argument, "!" forces group 0xffffffff, "@" forces group 0; the instance part is parsed with strtoul only if it is an explicit hex id, otherwise the name is hashed (FUN_0068C680, hash not read). NameFromKey writes group as 0x%08x, then _name, then !0x<instance>.<type name or 0x type>, which does not round-trip the parse grammar exactly. Two of the five listed functions (0068d840, 0068c6d0) have no source and were not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SPKeyFromName | 0x0068d5a0 | 0x0068d590 | equivalent | src/game/SPEngine/SPID.cpp:951 |
| SPKeyFromName | 0x0068d840 | 0x0068d830 | equivalent | - |
| SPNameFromKey | 0x0068d0d0 | 0x0068d0c0 | exact | src/game/SPEngine/SPID.cpp:848 |
| SPNameFromKey | 0x0068d290 | 0x0068d280 | exact | src/game/SPEngine/SPID.cpp:898 |
| SP::SetKeyKind | 0x0068c6d0 | 0x0068c6c0 | equivalent | - |

**Create new resource IDs in a group**

- What the game does: cIDGenerator::CreateKeyWithGroup makes a new resource key in a given group, using the ID generator.
- What a mod could do: Allocate fresh IDs for mod-added assets or textures without clashing with game IDs.
- Luau API it suggests: `local key = ribosome.newKey(group)`
- Value / difficulty: low / medium. Access: call.
- Data: ID generator allocator tag 'Editor'; texture type 0x2f4e681c; group argument 0x22 used by RegisterGameTexture
- Trust: not checked in this review (kept as first written). Caveats: Generator state and collision rules are not read. Not tried in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cIDGenerator::CreateKeyWithGroup | 0x005f8e40 | 0x005f8ed0 | exact | src/game/SPEngine/SPIDGenerator.cpp:328 |
| SP::cTextureManager::RegisterGameTexture | 0x007a9540 | 0x007a95f0 | exact | src/game/SPEngine/SPGraphicsTextureManager.cpp:754 |

**Async resource requests**

- What the game does: cAsyncResourceManager tracks outstanding requests in a tree keyed by resource Key. GetRequest finds an existing request, AllocateRequest creates one, and IsComplete reports whether it has finished. RequestComplete marks it done. The request holds its data through an intrusive pointer.
- What a mod could do: Ask for a resource in the background and poll for completion, or react when a request finishes, without blocking the frame.
- Luau API it suggests: `local req = game.resources.requestAsync(key) ; req:isComplete() ; game.resources.onComplete(key, fn)`
- Value / difficulty: medium / medium. Access: call, event.
- Data: Requests keyed by EA::ResourceMan::Key; fixed-size tree node pool (32 nodes, 64 entries).
- Trust: not checked in this review (kept as first written). Caveats: The completion path runs on job threads; callbacks would need to be marshalled to the script thread. Several functions in this file are only partly identified (e.g. FUN_006aee60 and FUN_006af080 are equivalent, not exact). Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAsyncResourceManager::GetRequest | 0x006ae3f0 | 0x006ae3f0 | exact | src/game/SPEngine/SPResourceAsync.cpp:307 |
| SP::cAsyncResourceManager::AllocateRequest | 0x006af150 | 0x006af0f0 | exact | src/game/SPEngine/SPResourceAsync.cpp:631 |
| SP::cAsyncResourceRequest::IsComplete | 0x006ae280 | 0x006ae280 | exact | src/game/SPEngine/SPResourceAsync.cpp:229 |
| SP::cAsyncResourceManager::RequestComplete | 0x006ae880 | 0x006ae820 | equivalent | src/game/SPEngine/SPResourceAsync.cpp:433 |
| SP::cAsyncResourceManager::cAsyncResourceManager | 0x006aedc0 | 0x006aed60 | exact | src/game/SPEngine/SPResourceAsync.cpp:517 |

**Cache type selection and LRU cache sizing**

- What the game does: SetCachingType picks how a resource is cached: none (type 0), manual explicit (1), null cache (2), or one of eleven LRU caches (types 3 through 0x0d). SetLRUCacheSize resizes one of those caches, and InitCacheSystem and FlushCache set up and empty them.
- What a mod could do: Give a mod's own resources a longer or shorter cache lifetime, or flush the cache when a mod swaps assets, so stale copies do not persist.
- Luau API it suggests: `game.cache.setType(resource, 'lru3') ; game.cache.setSize('lru3', bytes) ; game.cache.flush()`
- Value / difficulty: medium / medium. Access: call, write-field.
- Data: Cache type values: 0 (default), 1 (manual explicit), 2 (null), 3 to 0x0c (LRU cache index = type minus 3). Each LRU cache is 0x150 bytes in g_caches.
- Trust: verified in code (function bodies read). Caveats: FUN_006adc90 (InitCacheSystem) is marked partial in the TSV and its body is only a comment, so cache initialization is not fully recovered. The meaning of each LRU index and its size is not established. Review note: Read SetCachingType: types 1, 2, 3-0xd. Note (type-3)<=0xa means 3 to 0xd (11 LRU caches), not 3 to 0x0c; text corrected.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::SetCachingType | 0x006ac040 | 0x006ac060 | exact | src/game/SPEngine/SPResource.cpp:298 |
| SP::SetLRUCacheSize | 0x006adc60 | 0x006adc80 | exact | src/game/SPEngine/SPResource.cpp:1159 |
| SP::InitCacheSystem | 0x006adc90 | 0x006adcb0 | exact | src/game/SPEngine/SPResource.cpp:1166 |
| SP::FlushCache | 0x006ad7c0 | 0x006ad7e0 | exact | src/game/SPEngine/SPResource.cpp:1026 |
| SP::cRegistry::GetCacheType | 0x006abef0 | 0x006abf20 | exact | match/synth/return_const.cpp |

**Write game models, arenas and PNGs back to disk**

- What the game does: WriteResourceGameMeshes, WriteResourceArena, WriteResourcePNGAsync, WriteResourceRaster and WriteResource serialise graphics resources to a stream. ReadResourcePCAWeights reads PCA weights from a resource. So the factory can both read and write the asset formats.
- What a mod could do: Export a game model, mesh or texture from a running game to a file, for a mod author to inspect or edit, and reimport it. Useful for asset tooling.
- Luau API it suggests: `game.assets.exportModel(key, path); game.assets.exportTexture(key, path)`
- Value / difficulty: medium / medium. Access: call.
- Data: Arena and stream formats; PNG write callback.
- Trust: verified in code (function bodies read). Caveats: Export format details and which keys have writers are not established here. Writing to the game's own data folder may violate the game's file assumptions. Not tried in game. Review note: Read WriteResourceGameMeshesImpl: writes a version, count and mesh records plus materials to a stream. Matches. Value lowered: only serialisation to a stream, no obvious modder use.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGraphicsResourceFactory::WriteResourceGameMeshes | 0x00764f60 | 0x00765030 | exact | src/game/SPEngine/SPGraphicsResourceFactory.cpp:2162 |
| SP::cGraphicsResourceFactory::WriteResourceArena | 0x00763a80 | 0x00763b50 | exact | src/game/SPEngine/SPGraphicsResourceFactory.cpp:1736 |
| SP::cGraphicsResourceFactory::WriteResourcePNGAsync | 0x00767590 | 0x00767600 | equivalent | src/game/SPEngine/SPGraphicsResourceFactory.cpp:2991 |
| SP::cGraphicsResourceFactory::ReadResourcePCAWeights | 0x00763950 | 0x00763a20 | exact | src/game/SPEngine/SPGraphicsResourceFactory.cpp:1705 |
| SP::cGraphicsResourceFactory::WriteResource | 0x00769200 | 0x00769270 | exact | src/game/SPEngine/SPGraphicsResourceFactory.cpp:3249 |

**Creature resource factory: types and conversion**

- What the game does: The factory's Init registers the resource type. GetSupportedTypes and CanConvert say which types it handles. CreateResource builds a resource from a stream and type hash (typeHash 0xf43029a path). Used by the resource manager to load and save creature files.
- What a mod could do: Know which resource types the creature editor can load and save. Hook loading to substitute a model.
- Luau API it suggests: `ribosome.on('resource.load', fn) filtered by type`
- Value / difficulty: medium / medium. Access: hook, call.
- Data: Type hashes 0xf43029a and 0x1a99b06b.
- Trust: not checked in this review (kept as first written). Caveats: Supported-type list was not read. Code-read only; not tested in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorResourceFactory::Init | 0x004bc080 | 0x004bc5c0 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:1006 |
| SP::cSPEditorResourceFactory::GetSupportedTypes | 0x004bc210 | 0x004bc750 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:1040 |
| SP::cSPEditorResourceFactory::CanConvert | 0x004bc290 | 0x004bc7d0 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:1059 |

**Resource key remapping table**

- What the game does: cKeyMappingTable holds two maps: a name-to-Key table (wide-string names) and a Key-to-Key remap table. GetRemappedKey looks a key up in the remap table and returns the substitute, or false if there is none. A sibling GetMappedKey (005f8a70, outside this batch) resolves the key map.
- What a mod could do: Substitute one game asset for another by key, so a mod can replace a model, texture, or other resource everywhere the game asks for the original key.
- Luau API it suggests: `game.assets.remap(fromKey, toKey) ; game.assets.resolve(key)`
- Value / difficulty: medium / medium. Access: hook, read-field.
- Data: Key type: EA::ResourceMan::Key_s005f_7da0 (instance, type, group). Map fields at +0x04 (name map), +0x48 (key map), +0x68 (remap map).
- Trust: verified in code (function bodies read). Caveats: The function is the lookup only; the code that fills the remap table was not read in this batch. Whether the remap is consulted for every asset load or only some was not verified. Not tested in game. Review note: Read GetRemappedKey: simple map lookup. Matches. Value lowered to medium: lookup only, fill path not found.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cKeyMappingTable::GetRemappedKey | 0x005f8a10 | 0x005f8aa0 | exact | src/game/SPEngine/_at_005f0000.cpp:331 |

**Asynchronous resource loading (game models, rasters, arenas)**

- What the game does: CreateResourceAsync starts a load for a resource key, through an async request that runs a chain of jobs (LoadSimple, GameModelLoad). CreateResource builds the resource object once data is in, and ReadResourceGameModel_Main reads a game model. CanConvert says whether a source type can be converted to the wanted one. These are the paths every asset takes into the game.
- What a mod could do: Load a model or texture by key from a script, asynchronously, and get a callback when it is ready.
- Luau API it suggests: `game.resources.loadAsync(key, function(res) ... end)`
- Value / difficulty: medium / hard. Access: call, hook.
- Data: Resource key (instance, type, group); request state union; stream sources.
- Trust: not checked in this review (kept as first written). Caveats: Async completion runs on a job thread, so the callback must be marshalled to the script thread. Not tried in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGraphicsResourceFactory::CreateResourceAsync | 0x0076ac30 | 0x0076aca0 | exact | src/game/SPEngine/SPGraphicsResourceFactory.cpp:3931 |
| SP::cGraphicsResourceFactory::CreateResource | 0x00766ed0 | 0x00766f40 | equivalent | src/game/SPEngine/SPGraphicsResourceFactory.cpp:2815 |
| SP::cGraphicsResourceFactory::ReadResourceGameModel_Main | 0x00769310 | 0x00769380 | equivalent | src/game/SPEngine/SPGraphicsResourceFactory.cpp:3291 |
| SP::cGraphicsResourceFactory::cGraphicsResourceAsyncRequest::GameModelLoad | 0x00769cb0 | 0x00769d20 | exact | src/game/SPEngine/SPGraphicsResourceFactory.cpp:3532 |
| SP::cGraphicsResourceFactory::cGraphicsResourceAsyncRequest::LoadSimple | 0x0076a300 | 0x0076a370 | exact | src/game/SPEngine/SPGraphicsResourceFactory.cpp:3678 |
| SP::cGraphicsResourceFactory::CanConvert | 0x0076a720 | 0x0076a790 | equivalent | src/game/SPEngine/SPGraphicsResourceFactory.cpp:3791 |

**Package and loose-record loading from the data folder, with Bless gating**

- What the game does: SetupResources registers the Locale folder, Preload.package, every *.package in the data folder (RegisterPackages), and loose property records from the config folder (directory 0xa0214f) and the DDF lists folder. Packages open as DatabasePackedFile objects and are read as property lists. Some packages are gated by a Bless record (type 0xb1b104, group 0x40004000, instance from the name Bless): the record's hashed name and seed must match the registry value BlessID, or the code falls back to a flag. The exact check is not fully understood.
- What a mod could do: Override or add game resources by dropping .package or loose .prop files into the data folder, and list what the game loads. Do not assume the Bless check can be bypassed; treat it as a gate.
- Luau API it suggests: `ribosome.resources.addPackage(path); ribosome.resources.list()`
- Value / difficulty: high / medium. Access: read-field, event, call.
- Data: Package names *.package and Preload.package; loose type 0xb1b104 with name prop; RegisterPackages flags 0 or 100 and load levels 1 or 0x65 (dev versus shipped); Bless type 0xb1b104, group 0x40004000, property IDs 0x6ef59e8, 0x6ef59e9, 0x6ef59ea; registry key BlessID.
- Trust: verified in code (function bodies read). Caveats: The ReadPropRecords function that holds the Bless check has no VA marker in the batch, so its address is not cited. The meaning of the Bless gate and of the flags is partly guessed. Load order and override precedence are not fully resolved. Not tested in game. Review note: Read start of SetupResources: Locale, Preload.package, RegisterPackages, directory 0xa0214f. Matches. Bless check body not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::SetupResources | 0x00687610 | 0x006875d0 | equivalent | src/game/SPEngine/SPDataHelpers.cpp:746 |
| `anonymous namespace'::RegisterPackages | 0x006872f0 | 0x006872b0 | equivalent | src/game/SPEngine/SPDataHelpers.cpp:675 |
| OpenPackageRecord | 0x00686d90 | 0x00686d50 | equivalent | src/game/SPEngine/SPDataHelpers.cpp:603 |
| SP::OpenRecordAsStream | 0x00686490 | 0x00686450 | equivalent | src/game/SPEngine/SPDataHelpers.cpp:542 |

**Resource registry by key, with registration callbacks**

- What the game does: Every resource object is registered under its EA ResourceMan Key (instance, type, group). RegisterResource stores the key on the resource and inserts it into the global registry; Unregister, Lookup, Enumerate and ClearAll work on the same table. AddRegistrationCallback appends a callback to a list under a 32-bit key; RemoveRegistrationCallback removes one. The code read does not show where callbacks are invoked.
- What a mod could do: Hook the moment a specific resource type or key is registered, for example to swap or inspect creature models, property lists or textures. Enumerate the registry to list everything currently loaded.
- Luau API it suggests: `game.resources.onRegister(typeId, function(key, res) ... end) ; game.resources.lookup(key) ; game.resources.enumerate(filter)`
- Value / difficulty: medium / medium. Access: hook, event, call.
- Data: EA::ResourceMan::Key fields: instance, type, group (Key3 in some views). Callback table: unsigned key to vector of function pointers (signature void(bool, cResourceBase*)). Global registry pointer g_pRegistry at 0x01603118.
- Trust: verified in code (function bodies read). Caveats: The callback key is a 32-bit value whose meaning (type, group, or hash) is not established in this batch. Registration may happen on a worker thread, so a script callback needs marshalling. Not tested in game. Review note: Read RegisterResource and AddRegistrationCallback: Register stores key and inserts in registry; AddRegistrationCallback only appends the callback to a vector in a map keyed by a 32-bit value. The code does NOT show callbacks being run on registration. Text corrected; value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::RegisterResource | 0x006acfe0 | 0x006ad000 | exact | src/game/SPEngine/SPResource.cpp:820 |
| SP::AddRegistrationCallback | 0x006adfe0 | 0x006ae000 | exact | src/game/SPEngine/SPResource.cpp:1230 |
| SP::RemoveRegistrationCallback | 0x006ad070 | 0x006ad090 | equivalent | src/game/SPEngine/SPResource.cpp:853 |
| Registry::Lookup | 0x006ac840 | 0x006ac860 | equivalent | src/game/SPEngine/SPResource.cpp:558 |
| Registry::Enumerate | 0x006ac8d0 | 0x006ac8f0 | equivalent | src/game/SPEngine/SPResource.cpp:574 |
| Registry::Register | 0x006acc60 | 0x006acc80 | equivalent | src/game/SPEngine/SPResource.cpp:716 |
| Registry::Unregister | 0x006ace70 | 0x006ace90 | equivalent | src/game/SPEngine/SPResource.cpp:779 |
| Registry::ClearAll | 0x006ac7d0 | 0x006ac7f0 | equivalent | src/game/SPEngine/SPResource.cpp:535 |

**Editor category to resource type mapping**

- What the game does: GetTypeForCategory maps a one-byte editor category code to a resource type ID: 0x61 to 0x3d97a8e4, 0x62 to 0x2b978c46 (creature), 0x63 to 0x2399be55, 0x64 to 0x24682294, 0x65 to 0x476a98c7, 0x66 to 0x438f6347 (plant), 0xc0 to 0x04f684a4. Category 0x8a with the special flag maps to 0x366a930d. Unknown codes return -1. Species and plant GetResType functions return the creature and plant type IDs.
- What a mod could do: Map a creature, plant or building category to its resource type so a script can create or find resources of that type.
- Luau API it suggests: `game.resources.typeForCategory(code)`
- Value / difficulty: medium / easy. Access: call.
- Data: Category codes 0x61 to 0x66, 0xc0, 0x8a. Type IDs 0x2b978c46 (creature), 0x438f6347 (plant), 0x3d97a8e4, 0x2399be55, 0x24682294, 0x476a98c7, 0x04f684a4, 0x366a930d.
- Trust: not checked in this review (kept as first written). Caveats: The category names for each code are not in this batch. The TSV signature for 00526430 (GetResourceTypeFromModelType) does not match its body (it shows VectorU32::empty), so that row is unreliable. Code-read only; not tested in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::EditorEntityToResourceType | 0x004bbd20 | 0x004bc260 | exact | src/game/SPBake/SPEditorResource.cpp:26 |
| SP::cPlantSummarizer::GetResType | 0x004dc740 | 0x004dc7a0 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4682 |
| SP::cSpeciesSummarizer::GetResType | 0x005bf080 | 0x005bf180 | exact | match/slices/s005beaf0/s005beaf0.cpp |


### Console, cheats and debug commands

Cheat and debug commands that already exist in the game and the command server behind them.

**Named command server with parameter schemas and string execution**

- What the game does: The command server keeps commands in a tree keyed by 32-bit ID. Each command has a name and a parameter description. Commands can be executed from a parameter set or from a formatted string. String generators convert between command text and command objects, and each generator is registered with the server. Commands can be enumerated and their info read back.
- What a mod could do: Add named commands that any script, console or message sender can call with typed arguments. Expose mod features as commands without touching game code.
- Luau API it suggests: `ribosome.commands.register(name, schema, fn); ribosome.commands.run('name arg ...'); ribosome.commands.list()`
- Value / difficulty: high / hard. Access: call, message.
- Data: Command IDs are 32-bit; parameter sets hold typed values in an EA::Variant map; name strings are wide; the ID-to-name relation is probably a hash, not verified.
- Trust: verified in code (function bodies read). Caveats: RegisterCommand takes (id, wide name, p3) where p3 is a native command object, so Luau needs a native handler object to register a command. Executing existing commands by string (ExecuteCommandFormatted) is the easier part, but command ids and names are not catalogued here. Not tried in game. Review note: Read RegisterCommand, UnregisterCommand and ExecuteCommandFormatted: the server stores id, name and a handler. Registering commands needs a native handler, so difficulty raised to hard.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetCommandServer | 0x006895b0 | 0x006895a0 | exact | src/game/SPEngine/SPGameCommand.cpp:1724 |
| SP::cCommandServer::RegisterCommand | 0x0068bda0 | 0x0068bd90 | equivalent | src/game/SPEngine/SPGameCommand.cpp:1571 |
| SP::cCommandServer::UnregisterCommand | 0x0068bec0 | 0x0068beb0 | exact | src/game/SPEngine/SPGameCommand.cpp:1600 |
| SP::cCommandServer::RegisterCommandParameterInfo | 0x0068a970 | 0x0068a960 | exact | src/game/SPEngine/SPGameCommand.cpp:1091 |
| SP::cCommandServer::RegisterCommandGenerator | 0x0068aae0 | 0x0068aad0 | equivalent | src/game/SPEngine/SPGameCommand.cpp:1124 |
| SP::cCommandServer::ExecuteCommand | 0x00689b40 | 0x00689b30 | exact | src/game/SPEngine/SPGameCommand.cpp:815 |
| SP::cCommandServer::ExecuteCommandFormatted | 0x0068ac60 | 0x0068ac50 | exact | src/game/SPEngine/SPGameCommand.cpp:1170 |
| SP::cStringCommandGenerator::ConvertStringToArgumentString | 0x0068a320 | 0x0068a310 | exact | src/game/SPEngine/SPGameCommand.cpp:975 |
| SP::cStringCommandGenerator::ConvertCommandToString | 0x0068b150 | 0x0068b140 | exact | src/game/SPEngine/SPGameCommand.cpp:1358 |
| SP::cCommandServer::GetCommandInfo | 0x0068a3f0 | 0x0068a3e0 | exact | src/game/SPEngine/SPGameCommand.cpp:989 |
| SP::cCommandServer::EnumerateCommands | 0x0068b900 | 0x0068b8f0 | exact | src/game/SPEngine/SPGameCommand.cpp:1491 |
| SP::cCommandParameterSet::SetParameter | 0x0068c020 | 0x0068c010 | exact | src/game/SPEngine/SPGameCommand.cpp:1644 |
| SP::cCommandServer::Shutdown | 0x0068bcf0 | 0x0068bce0 | exact | src/game/SPEngine/SPGameCommand.cpp:1536 |

**Debug console commands, sinks and broadcast**

- What the game does: CheatMgr::Init creates an ArgScript parser, registers help, history and clear, installs an app cheat handler, and registers an AppConsole sink with the trace server with a 100-line buffer. help takes full and html flags. history lists the last n commands. clear empties the debug console. Broadcast functions forward visibility, update and write calls to every console, and logging only goes on when mbLogEnabled is set. ActivateConsole shows a console.
- What a mod could do: Register mod-defined console commands with help text. Write mod logs to the in-game console. Show or hide the console from a script.
- Luau API it suggests: `ribosome.console.register(name, fn, helpText); ribosome.console.show(bool)`
- Value / difficulty: medium / medium. Access: call, hook.
- Data: Console name AppConsole; buffer size 100; built-in names help, history, clear; flags full and html; trace-server registration.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Only the built-in commands are visible in this batch. Gameplay cheats are registered elsewhere. The TSV row 011bc410 is labelled cAppCheat::Execute, but its slice file shows it is OpenSSL tls1_change_cipher_state, so no cheat body is in that row. Needs a check in game. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CheatMgr::Init | 0x0067ed00 | 0x0067ecc0 | equivalent | src/game/SPEngine/SPCheatManager.cpp:848 |
| SP::cCheatManager::AddBuiltInCheats | 0x0067e480 | 0x0067e440 | exact | src/game/SPEngine/SPCheatManager.cpp:644 |
| SP::cCheatManager::ActivateConsole | 0x0067e7f0 | 0x0067e7b0 | exact | src/game/SPEngine/SPCheatManager.cpp:730 |
| cCheatManager::BroadcastVisible | 0x0067e6f0 | 0x0067e6b0 | exact | src/game/SPEngine/SPCheatManager.cpp:682 |
| cCheatManager::BroadcastHidden | 0x0067e730 | 0x0067e6f0 | exact | src/game/SPEngine/SPCheatManager.cpp:695 |
| cCheatManager::BroadcastUpdate | 0x0067e770 | 0x0067e730 | exact | src/game/SPEngine/SPCheatManager.cpp:706 |
| cCheatManager::BroadcastWrite | 0x0067e7b0 | 0x0067e770 | exact | src/game/SPEngine/SPCheatManager.cpp:719 |
| CheatMgr::Shutdown | 0x0067f390 | 0x0067f350 | exact | src/game/SPEngine/SPCheatManager.cpp:1017 |
| `anonymous namespace'::cCheatHelpCommand::Execute | 0x0067eae0 | 0x0067eaa0 | equivalent | src/game/SPEngine/SPCheatManager.cpp:791 |
| `anonymous namespace'::cCheatHistoryCommand::Execute | 0x0067ec70 | 0x0067ec30 | exact | src/game/SPEngine/SPCheatManager.cpp:826 |
| `anonymous namespace'::cClearConsoleCommand::cClearConsoleCommand | 0x0067e3f0 | 0x0067e3b0 | exact | src/game/SPEngine/SPCheatManager.cpp:628 |

**Console argument parser (ArgScript-style cArguments)**

- What the game does: cArguments splits a command line into main arguments and option arguments, with flags. Advance drops one main argument; HasArgument does a case-insensitive search for an option name. Other members (in the header, not in this batch's bodies) parse main and option argument lists with min and max counts, and HasFlag tests a label. The console and cheat commands use this parser.
- What a mod could do: Register new console commands that accept options and flags in the same style as the game's own commands, so a mod's console commands behave like built-in ones.
- Luau API it suggests: `ribosome.console.register('mycmd', function(args) ... end) with args.main, args:hasFlag('x'), args:option('load', 1, 3)`
- Value / difficulty: medium / easy. Access: call.
- Data: Option table entries cOptionArgInfo {name, first argument index, count, processed flag}. Members named in the header: MainArguments, OptionArguments, HasFlag, GatherUnprocessed.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Only two member bodies are in this batch; the other parse functions are declared in the header with addresses but not reviewed here. The command registration path is in other batches. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cArguments::HasArgument | 0x00837ee0 | 0x00837fc0 | exact | src/game/Spui/_at_00837820.cpp:94 |
| cArguments::Advance | 0x00837ed0 | 0x00837fb0 | exact | src/game/Spui/_at_00837820.cpp:86 |

**Mission log cheat command and cheat-command object**

- What the game does: cPanel::FUN_00e19780 sends the cheat command string 'missionlog' to SP::CheatManager when the manager exists, then tears down the mission window manager. cPanel::FUN_00e19850 creates a cheat-command object (vtable and a name string) when the cheat manager exists, as part of a mode switch that also sets a mission slot to -0xe.
- What a mod could do: Run the mission-log cheat from a script, or add a new cheat command object in the same way.
- Luau API it suggests: `ribosome.cheat('missionlog')`
- Value / difficulty: medium / easy. Access: call.
- Data: Cheat string 'missionlog'; cheat manager via SP::CheatManager(); cheat vtable slot 0x1c.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Only the 'missionlog' string is confirmed in these functions; other cheat names are not read. Not tested in game. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cPanel::FUN_00e19780 (missionlog cheat) | 0x00e19780 | 0x00e19760 | exact | src/game/SPGonzago/_at_00e10000.cpp:1314 |
| cPanel::FUN_00e19850 (mode switch with cheat object) | 0x00e19850 | 0x00e19830 | equivalent | src/game/SPGonzago/_at_00e10000.cpp:1366 |

**Tool, ari and empire-growth cheats**

- What the game does: cCommandToolCheat and cCommandAri execute tool-related cheats. cCommandEmpireGrowthSim and cCommandForcePlanet have their own descriptions (the Execute bodies are not in this batch). Each Description function returns a fixed string.
- What a mod could do: Force a planet to an empire, or run the empire growth simulation from a mod.
- Luau API it suggests: `ribosome.cheat.tool(name)`
- Value / difficulty: low / easy. Access: call.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Not tried in game. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::nSpaceCheats::cCommandToolCheat::Execute | 0x010234a0 | 0x010234d0 | complete-not-exact | - |
| SP::nSpaceCheats::cCommandAri::Execute | 0x01023be0 | 0x01023c10 | equivalent | - |
| SP::nSpaceCheats::cCommandToolCheat::Description | 0x01022a90 | 0x01022980 | exact | match/synth/stdcall_select_str_if_one.cpp |
| SP::nSpaceCheats::cCommandForcePlanet::Description | 0x01022b30 | 0x01022a20 | exact | match/synth/stdcall_select_str_if_one.cpp |

**highresTextureLevel cheat and render-pass name lookups**

- What the game does: B::Setup constructs a cSuperHighLODCheat and registers it with the cheat manager under the name highresTextureLevel. It also looks up five named indices in a model manager (Mask, PostEffects, BackgroundEffects, NoShadowCast, overdraw), which look like render-pass or overdraw settings.
- What a mod could do: Use the existing cheat from a mod, or register a new cheat by the same pattern.
- Luau API it suggests: `ribosome.cheats.register(name, fn) ; render.passIndex('overdraw')`
- Value / difficulty: medium / easy. Access: call, message.
- Data: Cheat name highresTextureLevel. Lookup names Mask (0x31e5f0f), PostEffects (0x420b420), BackgroundEffects (0x64ac354), NoShadowCast (0x6669387), overdraw (0x7aa969b).
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Complete but not byte-exact. The overdraw lookup is probably a debug view. Not tried in game. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| B::Setup (cheat registration and render-pass lookups) | 0x00b3ac20 | 0x00b3ad20 | complete-not-exact | src/game/SPGonzago/_at_00b30000.cpp:2092 |

**Graphics and engine debug dump commands**

- What the game does: Debug commands that dump GPU vertex and index buffer lists, list and dump render-target textures (-list, -dump), and a gme command with dump, views on|off and updates on|off subcommands. Merged from three findings.
- What a mod could do: Dump GPU buffer use from a script while testing a mesh a mod created, to see how many buffers exist.
- Luau API it suggests: `game.debug.dumpBuffers('vertex'|'index')`
- Value / difficulty: low / easy. Access: call.
- Data: Flag 'used'. Global lists gVertexBufferListHead and gIndexBufferListHead. Cheat names are in data slots (PTR_DAT_01532db0, PTR_DAT_01532dac), not resolved here.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Output format and the cheat names are not resolved. Visiting buffers through a raw virtual call is a threading risk while the renderer is busy. Review note: Merged three low-value debug dump findings.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CommandDumpVertex | 0x006e1040 | 0x006e10b0 | exact | src/game/SPEngine/_at_006e0000.cpp:70 |
| CommandDumpIndex | 0x006e1070 | 0x006e10e0 | exact | src/game/SPEngine/_at_006e0000.cpp:77 |
| VisitCharts | 0x006e0f90 | 0x006e1000 | exact | src/game/SPEngine/_at_006e0000.cpp:37 |
| VisitIndexBuffers | 0x006e0fd0 | 0x006e1040 | exact | src/game/SPEngine/_at_006e0000.cpp:49 |
| RegisterBufferCheats | 0x006e1010 | 0x006e1080 | exact | src/game/SPEngine/_at_006e0000.cpp:61 |
| CreateBufferCheats | 0x006e10a0 | 0x006e1110 | exact | src/game/SPEngine/_at_006e0000.cpp:84 |
| `anonymous namespace'::cRTTCheat::cRTTCheat | 0x0076ea60 | 0x0076ead0 | exact | src/game/SPEngine/SPGraphicsRTTManager.cpp:908 |
| `anonymous namespace'::cRTTCheat::Execute | 0x0076eb00 | 0x0076eb70 | equivalent | src/game/SPEngine/SPGraphicsRTTManager.cpp:920 |
| cEditorRes destructor (same slice as the gme command) | 0x00b37440 | 0x00b37550 | exact | match/slices/s00b37210/s00b37210.cpp |

**Terrain debug draws and debug commands**

- What the game does: A distribution debug command ('TDDebug') turns on drawing of heights, types and active cells on the distribution grid. A debug draw function (dev name DebugDrawGrid at 00f48aa0) draws the grid. A distribute debug command also takes showLevels.
- What a mod could do: Turn on the terrain distribution overlay from a script to inspect where scattered items go on a planet.
- Luau API it suggests: `game.terrain.debugDistribute({heights=true, types=true, active=true})`
- Value / difficulty: low / easy. Access: call, tuning.
- Data: Options heights, types, active, showLevels. Argument parser tag 'ArgScript/TDDebug'.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Read from source only; not run in game. The TSV dev name for 00f48aa0 may not match the body shown in _at_00f40000.cpp (that body is the active terrain sphere accessor), so the name is uncertain.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::cTDDebugCommand::Execute | 0x00f631f0 | 0x00f631b0 | exact | src/game/SPTerrain/SPTerrainDistributeDescription.cpp:436 |
| SP::cDistGrid::DebugDrawGrid (TSV dev name) | 0x00f48aa0 | 0x00f48a60 | exact | src/game/SPTerrain/_at_00f40000.cpp:820 |

**Interaction stack debug text and display toggle**

- What the game does: GetInteractionStackDebugString writes a header 'Interaction Stack:' followed by up to three entries (their debug descriptions, from the top of the stack) and then an ellipsis if there are more. ToggleDebugDisplayStatus flips a flag through SetDebugDisplayStatus.
- What a mod could do: Show what a creature is doing on screen for mod debugging, or read the interaction stack as text.
- Luau API it suggests: `creature.interactions.debugText() ; creature.interactions.setDebugDisplay(true)`
- Value / difficulty: medium / easy. Access: call, read-field, write-field.
- Data: Strings g_szStackHeader = 'Interaction Stack:' and a per-entry format through FUN_005f9450. Debug flag mbDisplayDebugInfo.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: This is a developer overlay built into retail; whether it draws in retail builds is not confirmed. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cInteractionAgent::GetInteractionStackDebugString | 0x00abfbe0 | 0x00abfb30 | equivalent | src/game/SPGonzago/_at_00ab0000.cpp:256 |
| cInteractionAgent::ToggleDebugDisplayStatus | 0x00abf6f0 | 0x00abf640 | exact | src/game/SPGonzago/_at_00ab0000.cpp:57 |
| cInteractionAgent::SetDebugDisplayStatus | 0x00abfee0 | 0x00abfe30 | exact | src/game/SPGonzago/_at_00ab0000.cpp:383 |

**SporeAlert message box**

- What the game does: SporeAlert takes a message and a line number, formats them as 'msg [line]', and shows a Windows message box with a title of 'Alert'. The type argument picks the icon and button set (0 gives one set, 1 another, 2 a third, and anything else the default).
- What a mod could do: Hook it to capture the text of every assert or error the game shows, for logging or a crash report. A mod can also call it to show a message box with the game's style.
- Luau API it suggests: `ribosome.onAlert(function(msg, line, kind) ... end)`
- Value / difficulty: low / easy. Access: hook, call, event.
- Data: Message box flags 0x52000 (default), 0x52040, 0x52030, 0x52010. Title 'Alert'.
- Trust: verified in code (function bodies read). Caveats: Calling it from script is blocking (modal). The hook needs the exact calling convention (__cdecl in source). Review note: Read SporeAlert: matches (MessageBoxA, flags 0x52040 for type 0, 0x52030 for 1, 0x52010 for 2, 0x52000 else; title 'Alert'). ui.message already exists; value lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::SporeAlert | 0x006baff0 | 0x006bafa0 | exact | src/game/SPEngine/SPUtilities.cpp:77 |

**City-stage keyboard handler**

- What the game does: OnKeyDown is the civ-mode keyboard handler. It runs for key presses while the civ stage is active.
- What a mod could do: Hook civ-stage key presses; add a mod hotkey inside the civ stage.
- Luau API it suggests: `ribosome.on('civ.keyDown', fn)`
- Value / difficulty: low / easy. Access: hook.
- Data: Key codes (not read here).
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Key-to-action mapping not traced. Not tested in game. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCivModeStrategy::OnKeyDown | 0x00cf84a0 | 0x00cf8600 | exact | match/slices/s00cf7dc0/s00cf7dc0.cpp |

**Persistent global containers**

- What the game does: InitGonzagoSystems registers named global containers (planet key, avatar species, view manager, planet model, animal species manager, fruit manager, obstacle manager, plant species manager, input manager, A-star, behaviour manager and more) in a table with hashed names, so they are saved and found by name.
- What a mod could do: Know which global holds what, when a mod reaches into save state or shared systems.
- Luau API it suggests: no API was sketched in the findings
- Value / difficulty: low / easy. Access: read-field.
- Data: Names sPlanetKey (0x56e4a8b), sAvatarSpecies (0x56e4a9b), sGameViewManagerContainer (0x56e361d), sPlanetModelContainer (0x56e361f), sAnimalSpeciesManagerContainer (0x56e3621), sFruitManagerContainer (0x56e3622), sObstacleManagerContainer (0x56e3624), sPlantSpeciesManagerContainer (0x56e3626), sGameInputManagerContainer (0x56e3628), sAStarContainer (0x56e3629), sGameBehaviorManagerContainer (0x56e362b)
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Reference only. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E649 | 0x0131ea90 | 0x0131ea90 | exact | src/game/SPGonzago/SPGonzagoSystem.cpp:207 |


### Text, localization and help

Language tables, string tokens and the Spore Guide.

**Language change broadcast**

- What the game does: When the locale changes, cLocaleManager::BroadcastLocaleChange tells the event sink (OnLocaleChanged), clears the string manager's cached strings, and sends App::cLocaleChangeMessage (carrying the locale id) on the message server.
- What a mod could do: Refresh a mod's own UI text when the language changes; reload mod-provided strings; log the active language.
- Luau API it suggests: `ribosome.on('locale.changed', function(localeId) ... end)`
- Value / difficulty: medium / easy. Access: event, message.
- Data: message id 0x2800a7f sent with App::cLocaleChangeMessage(mLocaleId); string manager cleared via ClearStrings
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: SetLocale is partial: its decompiled body is a stub that returns true, so the path that actually switches languages is not confirmed from this batch. The broadcast body is read from code only. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cLocaleManager::BroadcastLocaleChange (dev name NotifyLocaleChange) | 0x00697650 | 0x00697650 | exact | src/game/SPEngine/SPLocaleManager.cpp:875 |
| SP::cLocaleManager::SetLocale | 0x00697710 | 0x00697710 | partial | src/game/SPEngine/SPLocaleManager.cpp:766 |

**Locale package loading**

- What the game does: cLocaleManager::Load scans the locale directory for *.package files (DirectoryIteratorRead with the pattern *.package), opens each as a LocalePackageDB, and builds lists of them.
- What a mod could do: Ship a .package file with replacement or extra strings for a language, if the package format is understood; a mod could add a language pack.
- Luau API it suggests: `ribosome.locale.loadPackage(path) (only if the package format is understood)`
- Value / difficulty: medium / hard. Access: call.
- Data: directory hash 0x045962cc and 0x6cbed3a (GetDirString), pattern L'*.package', list heads mList50 and mList60
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: The package file format and the directory hashes are not decoded here. Whether the game re-scans after startup is not shown. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cLocaleManager::Load | 0x00696c80 | 0x00696c80 | equivalent | src/game/SPEngine/SPLocaleManager.cpp:774 |

**Locale table, matching and default language**

- What the game does: A fixed table of 24 locales (g_localeTable at 0x0152d6c8) is matched against the requested locale id with a common-prefix score; FindMatchingLocale looks up the display name; GetDefaultLanguage checks for en-us and falls back to locale packages.
- What a mod could do: Read the current language name; list supported languages; pick a locale for a mod's own text by language.
- Luau API it suggests: `game.locale.current() returns a string such as en-us; game.locale.list()`
- Value / difficulty: low / easy. Access: call, read-field.
- Data: g_localeTable[24] at 0x0152d6c8 (pairs of locale code and display name); default code en-us; locale id is a FixedString16
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Table entries were not dumped, only the count and the matching logic. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cLocaleManager::SetFromMatch | 0x006968f0 | 0x006968f0 | equivalent | src/game/SPEngine/SPLocaleManager.cpp:706 |
| cLocaleManager::FindMatchingLocale (dev name GetGameLanguage) | 0x006969b0 | 0x006969b0 | exact | src/game/SPEngine/SPLocaleManager.cpp:722 |
| cLocaleManager::GetDefaultLanguage (dev name HasLocaleResources) | 0x00696a60 | 0x00696a60 | equivalent | src/game/SPEngine/SPLocaleManager.cpp:736 |
| SP::cLocaleManager::Init | 0x006964c0 | 0x006964a0 | equivalent | src/game/SPEngine/SPLocaleManager.cpp:697 |

**Localized string tables and cString lookup**

- What the game does: cString is a handle to one localized text entry, found by table ID and instance ID with fallback text. The string-table resource factory reads a table resource (type 0x2fac0b6) into a character buffer plus an ID map, and WriteResource writes it back. cString::Load takes (tableID, instanceID, fallback), and LoadFromTextProperty reads text from a property.
- What a mod could do: Replace or add UI text by table and instance ID, so a mod can translate the game or change labels and tooltips without editing the executable.
- Luau API it suggests: `game.text.get(tableId, instanceId, fallback) ; game.text.override(tableId, instanceId, text)`
- Value / difficulty: high / medium. Access: call, hook, read-field.
- Data: String table resource type 0x2fac0b6. Table/instance ID pairs as arguments to Load (for example 0x19f76d11 with 0x5ca8d99 for 'Pictures' in the save-area code). Fallback text is wide-character.
- Trust: verified in code (function bodies read). Caveats: The fallback path and the override order (a mod table over the base table) are not established. Needs testing in game for which strings are reloaded at runtime. Review note: Read cString::Load: loads a table resource (type 0x2fac0b6, group 0x2fabf01) by table ID, with fallback text. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cString::Load | 0x006b54b0 | 0x006b5440 | exact | src/game/SPEngine/SPString.cpp:329 |
| SP::LoadFromTextProperty | 0x006b56d0 | 0x006b5660 | exact | src/game/SPEngine/SPString.cpp:396 |
| SP::cString::SetColorLocalized | 0x006b5030 | 0x006b4fc0 | exact | src/game/SPEngine/SPString.cpp:228 |
| SP::cString::set_source_string | 0x006b5310 | 0x006b52a0 | exact | match/slices/s006b47a0/s006b47a0.cpp |
| SP::cString::operator= | 0x006b5430 | 0x006b53c0 | exact | src/game/SPEngine/SPString.cpp:306 |
| SP::cString::c_str | 0x006b55c0 | 0x006b5550 | exact | src/game/SPEngine/SPString.cpp:378 |
| SP::cStringTableResourceFactory::ReadResource | 0x006b7430 | 0x006b73e0 | equivalent | src/game/SPEngine/SPStringManager.cpp:695 |
| SP::cStringTableResourceFactory::GetSupportedTypes | 0x006b6540 | 0x006b64d0 | exact | src/game/SPEngine/SPStringManager.cpp:315 |
| SP::cStringTableResourceFactory::WriteResource | 0x006b7880 | 0x006b7830 | equivalent | - |

**Display-string token translation (line breaks, custom tokens)**

- What the game does: cStringDetokenizer scans a display string for tokens. The built-in tokens are <br> (newline), <p> (paragraph break), <hs> (a space fill of 0xa0), 'blank text' (empty), and hash-matched generic tokens. Other tokens go to a list of translators (ITokenTranslator) that can be added and removed at runtime, and the first one to answer wins.
- What a mod could do: Register a custom token translator so a mod can put dynamic text (names, counts, values) into any displayed string.
- Luau API it suggests: `game.text.addToken(name, function(args) return '...' end)`
- Value / difficulty: medium / medium. Access: hook, call.
- Data: Token names: 'br', 'p', 'hs', 'blank text'; the rest are FNV-1 hashed (0x52194810 is one). Translator list is a vector of intrusive pointers.
- Trust: not checked in this review (kept as first written). Caveats: The hashed token set is only partly listed; the translator call signature is not fully recovered (func14h is partial). Needs testing in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cStringDetokenizer::Detokenize | 0x006b5bd0 | 0x006b5b60 | exact | src/game/SPEngine/SPStringDetokenizer.cpp:378 |
| SP::cStringDetokenizer::performDetokenize | 0x006b5d20 | 0x006b5cb0 | equivalent | src/game/SPEngine/SPStringDetokenizer.cpp:405 |
| SP::cStringDetokenizer::TranslateToken | 0x006b6160 | 0x006b60f0 | exact | src/game/SPEngine/SPStringDetokenizer.cpp:508 |
| cStringDetokenizer::FindTokenTranslation | 0x006b5880 | 0x006b5810 | exact | src/game/SPEngine/SPStringDetokenizer.cpp:278 |
| cStringDetokenizer::AddTranslator | 0x006b6080 | 0x006b6010 | exact | src/game/SPEngine/SPStringDetokenizer.cpp:483 |
| cStringDetokenizer::RemoveTranslator | 0x006b5b80 | 0x006b5b10 | exact | src/game/SPEngine/SPStringDetokenizer.cpp:353 |
| App::ITokenTranslator::func14h | 0x006b5840 | 0x006b57d0 | exact | src/game/SPEngine/_at_006b0000.cpp:612 |

**Space text token translator**

- What the game does: cSpaceTokenTranslator::TranslateToken hashes a token name with FNV-1 (16-bit wide string) and switches on the hash to produce the replacement text. Tokens cover the star timer (7777 default), star time (0x22b8 default), non-event mission count, tool names and costs, planet and UFO names, species names, empire city lists, building names, home planet names, mission city counts, planet tech index (0x270f default), empire counts, animal species counts, relationship values, trade and peace offer prices, cargo types and badge and tool requirement sentences.
- What a mod could do: Add a new token to mission or UI text; show a live value (for example a tool cost or a relationship value) in text from a mod.
- Luau API it suggests: `game.text.registerToken('my_token', fn)`
- Value / difficulty: medium / medium. Access: call, hook.
- Data: Token hashes via EA::Hash::FNV1_String16 with seed 0x811c9dc5, for example 0x702299b5 (star timer), 0x5683c9f5 (tool use cost), 0x45454c4c (relationship value at +0x7c), 0x39be76f5 (plant cargo), 0xd696f412 (animal cargo).
- Trust: not checked in this review (kept as first written). Caveats: The token name strings are not in this file, only hashes. Some cases are unresolved. Not tested. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSpaceTokenTranslator::TranslateToken | 0x0104a320 | 0x0104a330 | equivalent | src/game/SPGonzago/SPTokenTranslator.cpp:331 |

**Upload content type and cookie name**

- What the game does: The HTTP multipart stream reports a fixed content-type constant (0x055eb78e) and the cookie handler returns a fixed cookie name from a global. Both are used when talking to online services.
- What a mod could do: Know what the game sends for uploads; read the cookie name for debugging or a mod's own service calls.
- Luau API it suggests: `game.net.contentType()`
- Value / difficulty: low / easy. Access: read-field.
- Data: Constant 0x055eb78e; global g_013fb1d4.
- Trust: not checked in this review (kept as first written). Caveats: Read from source only; not tried in the game. Online services are not reachable from this sandbox; not tested. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Internet::HTTPMultipartRelatedPostBodyStream::GetType | 0x0060c630 | 0x0060c950 | exact | src/game/SPEditors/SmallFunctions.cpp:760 |
| SP::Pollen::CookieHandler::GetName | 0x0060a710 | 0x0060a930 | exact | src/game/SPEditors/MoreSmallFunctions.cpp:184 |

**Spore Guide pages: XHTML loader and token substitution**

- What the game does: The Spore Guide shows help pages as XHTML. A detokenizer replaces tokens in the page text before it is shown. Tokens handled in TranslateToken: br, p, save_path (the default is My Spore Creations), mac_save_append (a suffix), and text and value tokens in a second path.
- What a mod could do: Add guide pages from a mod, or change the token values. Insert the mod's own save-path wording.
- Luau API it suggests: `guide.addPage(xhtml) ; guide.setToken('save_path', name)`
- Value / difficulty: medium / medium. Access: call, hook, write-field.
- Data: Tokens: br, p, save_path, mac_save_append, text, value. String IDs 0x19f76d11 with 0x5ca8d97 and 0x61b68c1. Frame-set ID 0x58c80f8. Cursor IDs 0x1002, 0x1006, 0x1003, 0x1024.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: LoadSporeGuidePage's body in the source is empty, so either the decompile is incomplete or the function really does nothing here. Verify before relying on it. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISporeGuidePage::Init | 0x00672480 | 0x00672440 | exact | src/game/SPEditors/SPUISporeGuide.cpp:370 |
| `anonymous namespace'::cBuildXHTMLDetokenizer::detokenize | 0x006729d0 | 0x00672990 | exact | src/game/SPEditors/SPUISporeGuide.cpp:444 |
| `anonymous namespace'::cBuildXHTMLDetokenizer::Detokenize | 0x00674d30 | 0x00674cf0 | exact | src/game/SPEditors/SPUISporeGuide.cpp:815 |
| `anonymous namespace'::cBuildXHTMLDetokenizer::TranslateToken | 0x00674640 | 0x00674600 | equivalent | src/game/SPEditors/SPUISporeGuide.cpp:697 |
| `anonymous namespace'::cBuildXHTMLDetokenizer::token_action_copy | 0x00672b50 | 0x00672b10 | exact | src/game/SPEditors/SPUISporeGuide.cpp:495 |
| SP::cSPUISporeGuidePage::LoadSporeGuidePage | 0x00675080 | 0x00675040 | exact | src/game/SPEditors/SPUISporeGuide.cpp:834 |


### Achievements, unlocks, inventory and tutorials

Collectable items, unlock points, tools, achievements, tutorials and credits.

**Achievement awarding, progress and callout**

- What the game does: The achievements controller holds records with a flag bit, a value and a threshold; the comparison op (0-5: >=, >, ==, <, <=, !=) is in bits 8-10 of the record. AutoTest(id, n) returns early if the controller's disabled flag (offset 0x24 by the source's layout) is set; otherwise it adds n to the record's value and, if the record's flag f0 is set and the threshold test passes, calls AwardAchievement. The callout box (UI/CalloutMessageBox) and the RecordEvent2 call (0x2c1b3216) are in Container::Update, the UI side that reacts to a changed record, not inside AwardAchievement itself. ParsePropFiles reads definitions from property files.
- What a mod could do: Award achievements or progress them from a mod; listen for unlocks; add custom achievements through the property files; disable achievements; test with the cheat.
- Luau API it suggests: `game.achievements.award(id); game.achievements.progress(id, n); ribosome.on('achievement.unlocked', fn); ribosome.tuning.achievements(id)`
- Value / difficulty: medium / medium. Access: call, hook, event, tuning, read-field, write-field.
- Data: Property key 0x5befd27 (sent through the property manager on change); 0x615a45e (uint32 property); 0x64bd9ca (string16 property); event 0x2c1b3216; callout strings 0x15112d6 and 0x15112d2; record flag bits f0 and f8; controller flag at +0x24.
- Trust: verified in code (function bodies read). Caveats: Checked AutoTest, the threshold test and Container::Update. AwardAchievement has no source file ('-'), so what it does beyond the call is name-only. The disabled flag offset comes from a header struct and is unconfirmed. Not tried in game. Review note: Corrected: callout is in Container::Update, not AwardAchievement; threshold ops listed. Value lowered to medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Achievements::GetController | 0x00675250 | 0x00675210 | exact | src/game/SPEditors/SPAchievements.cpp:1433 |
| SP::Achievements::Controller::AutoTest | 0x00676e90 | 0x00676e50 | exact | src/game/SPEditors/SPAchievements.cpp:766 |
| SP::Achievements::Controller::TestTrigger | 0x006751c0 | 0x00675180 | exact | src/game/SPEditors/SPAchievements.cpp:560 |
| SP::Achievements::Controller::AwardAchievement | 0x00676710 | 0x006766d0 | equivalent | - |
| Container::Update (callout and RecordEvent2) | 0x0067a1b0 | 0x0067a170 | exact | src/game/SPEditors/SPAchievements.cpp:1237 |
| SP::Achievements::Controller::ParsePropFiles | 0x00676a20 | 0x006769e0 | exact | match/slices/s00676660/s00676660.cpp |
| SP::Achievements::Controller::Init | 0x00676c80 | 0x00676c40 | exact | match/slices/s00676660/s00676660.cpp |
| SP::Achievements::Controller::DecrementAccumulatorValue | 0x00676f20 | 0x00676ee0 | exact | match/slices/s00676660/s00676660.cpp |
| SP::Achievements::`anonymous namespace'::cAchievementsTestCheat::Execute | 0x00676fc0 | 0x00676f80 | exact | match/slices/s00676660/s00676660.cpp |
| cAchievementsController::IsDisabled | 0x005c0dd0 | 0x005c0ec0 | exact | src/game/SPEditors/SmallFunctions.cpp:510 |

**Collectable items: lock, unlock and reset with an unlock-points cost**

- What the game does: cCollectableItems keeps a status byte per item. UnlockItem checks the unlock points, subtracts the cost (free if the cost is zero) and sets the unlocked and new bits. LockItem sets the locked state. ResetItem clears the unlocked and new bits. AddUnlockPoints adds points to the balance.
- What a mod could do: Unlock a part or item when a mission is met, or charge points. Lock items again. Grant unlock points as a reward.
- Luau API it suggests: `unlocks.unlock(itemId, cost) ; unlocks.lock(itemId) ; unlocks.addPoints(n) ; unlocks.points()`
- Value / difficulty: high / medium. Access: call, write-field, read-field, event.
- Data: ItemId is a 64-bit value: high 32 bits then low 32 bits. Status bits: unlock = bits |= 3, lock = bit state 4. Field mUnlockPoints. Unlock fails if points would go below zero (cost is not zero).
- Trust: verified in code (function bodies read). Caveats: ItemId packing is inferred from MakeItemId/SplitItemId. Cost semantics are taken from the code and not tested in game. Review note: Read LockItem, UnlockItem, ResetItem. UnlockItem returns false if the item is already unlocked; if cost is nonzero and points-cost < 0 it fails; else sets mUnlockPoints, status |= 3 and pushes to mNewItems. LockItem sets the status byte to 4 (assignment, not or) and removes from mNewItems; ResetItem clears bits 3. Matches; ItemId is uint64. Unlock points belong to the editor part progression, which is what modders want to grant.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCollectableItems::UnlockItem | 0x00596da0 | 0x00596da0 | exact | src/game/SPEditors/_at_005962e0.cpp:790 |
| SP::cCollectableItems::LockItem | 0x00596d70 | 0x00596d70 | exact | src/game/SPEditors/_at_005962e0.cpp:783 |
| SP::cCollectableItems::ResetItem | 0x00596e10 | 0x00596e10 | exact | src/game/SPEditors/_at_005962e0.cpp:805 |
| SP::cCollectableItems::AddUnlockPoints | 0x005939b0 | 0x005939b0 | exact | match/slices/s00593840/s00593840.cpp |
| SP::MakeItemId | 0x00593980 | 0x00593980 | exact | match/slices/s00593840/s00593840.cpp |
| SP::SplitItemId | 0x00593960 | 0x00593960 | exact | match/slices/s00593840/s00593840.cpp |

**Collectable item sets: queries and bulk unlock**

- What the game does: Queries report whether an item is visible, new or known, count the unlocked items, check whether all items are unlocked or hidden, and report the state of a set. Bulk operations unlock the first item in a set and unlock items by row type.
- What a mod could do: Read unlock progress for a mod's UI, or unlock a whole set or row at once.
- Luau API it suggests: `unlocks.count() ; unlocks.isNew(id) ; unlocks.unlockSet(setId)`
- Value / difficulty: medium / medium. Access: read-field, call, write-field.
- Data: Set/row/level arguments as int; items returned as sp_vector of 64-bit IDs.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Several of these are symbol-only rows (no body in this batch) so their exact logic is not fully checked. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCollectableItems::CountUnlocked | 0x005943b0 | 0x005943b0 | exact | match/slices/s00593840/s00593840.cpp |
| SP::cCollectableItems::AreAllUnlockedHidden | 0x00594330 | 0x00594330 | exact | match/slices/s00593840/s00593840.cpp |
| SP::cCollectableItems::IsItemVisible | 0x005950c0 | 0x005950c0 | exact | match/slices/s00593840/s00593840.cpp |
| SP::cCollectableItems::IsItemNew | 0x00595190 | 0x00595190 | exact | match/slices/s00593840/s00593840.cpp |
| SP::cCollectableItems::IsKnownItem | 0x005951f0 | 0x005951f0 | exact | match/slices/s00593840/s00593840.cpp |
| SP::cCollectableItems::GetItems | 0x00596900 | 0x00596900 | exact | match/slices/s005962e0/s005962e0.cpp |
| SP::cCollectableItems::IsSetInState | 0x00596b70 | 0x00596b70 | exact | match/slices/s005962e0/s005962e0.cpp |
| SP::cCollectableItems::GetItemFlags | 0x00596e40 | 0x00596e40 | exact | match/slices/s005962e0/s005962e0.cpp |
| SP::cCollectableItems::AreAllSetsLocked | 0x00597060 | 0x00597060 | exact | match/slices/s005962e0/s005962e0.cpp |
| SP::cCollectableItems::UnlockFirstItemInSet | 0x005973a0 | 0x005973a0 | exact | match/slices/s00597230/s00597230.cpp |
| SP::cCollectableItems::UnlockItemFromRowType | 0x00597910 | 0x00597910 | exact | match/slices/s00597230/s00597230.cpp |

**Add a collectable item and set its unlock state**

- What the game does: AddCollectableItemInfo looks up an item's property list by two keys and reads an int (property 0x3a289ac) and a float (0x3a289c3), plus a lookup ID (0xd3bcdc94). It registers the item and, if the global unlock check passes or the float is at least one, marks it unlocked (bit 1 of its status) and adds it to the unlocked list. Status bit 4 blocks the change. EnsureBaseUnlocksForEditor reads pairs of category and wanted values from a property (0x57e9439) and unlocks the base items the editor needs.
- What a mod could do: Register new collectable items from a mod, read which items are unlocked, and unlock items for testing or as a reward.
- Luau API it suggests: `game.collectables.add(typeKey, instanceKey); game.collectables.isUnlocked(key)`
- Value / difficulty: medium / medium. Access: write-field, read-field, call, tuning.
- Data: Property IDs: 0x3a289ac (int), 0x3a289c3 (float), 0xd3bcdc94 (lookup key), 0x57e9439 (category and wanted pairs), group gEditorUnlockGroup. Status bits: 1 unlocked, 4 locked out.
- Trust: verified in code (function bodies read). Caveats: AddCollectableItemInfo takes 7 ints; the class is named with a slice suffix, so the layout is unconfirmed. Items are read from property lists, so new items are best added via property files, not code. The check is the global flag at (*(g_ptr15fd918+0x3c)+0x118) being nonzero, or the float >= gF1; status bit 4 blocks the unlock. Not tested in game. Review note: Read AddCollectableItemInfo: matches. Value lowered to medium since a modder adds items through property files and the call takes opaque args.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCollectableItems::AddCollectableItemInfo | 0x00598e90 | 0x00598e90 | exact | src/game/SPEditors/SPCollectableItems.cpp:2015 |
| SP::cCollectableItems::EnsureBaseUnlocksForEditor | 0x00598540 | 0x00598540 | equivalent | src/game/SPEditors/SPCollectableItems.cpp:1774 |

**Item and bundle attribute table**

- What the game does: InitItemAttributes builds the attribute table for items and bundles: mAmountInBundle (offset 0x134), mpContainer (0x128), mType (0x12c), mDisplayType (0x130) and mLoose (0x124), each with read, write, text and XML functions.
- What a mod could do: Read or change how many items are in a bundle, what container holds it, and whether it is loose; use the type fields to find item kinds.
- Luau API it suggests: `game.bundle.amount(h) / game.bundle.setAmount(h, n)`
- Value / difficulty: medium / easy. Access: read-field, write-field.
- Data: Attribute IDs 0x22553f2 (mAmountInBundle), 0x22553f3 (mpContainer), 0x22553f4 (mType), 0x22553f5 (mDisplayType), 0x6c3d90d (mLoose).
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Field meanings from attribute names; not verified in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E225 | 0x01337610 | 0x01337610 | exact | src/game/SPGonzago/SPGameBundle.cpp:200 |

**Add an item to the inventory**

- What the game does: AddToInventory adds an item. If the item is a tool, it reads the tool's key and compares it with a fixed key; if it differs, it looks up an existing tool with that key and refuses the add when none is found. Otherwise it passes the item to the base inventory add with a flag and returns its result.
- What a mod could do: Give items or tools to the player, or block certain tools.
- Luau API it suggests: `game.inventory.add(item) ; ribosome.hook('inventory.add', fn)`
- Value / difficulty: high / medium. Access: call, write-field.
- Data: Tool type ID 0x707459f0. Global gToolKey.
- Trust: verified in code (function bodies read). Caveats: Equivalent, not exact. Not tried in the game. Review note: Read AddToInventory. Matches in outline: tools are identified by cast to 0x707459f0; if its key differs from gToolKey it looks up an existing tool and returns 0 if none. It then calls AddToInventoryBase, and with flag posts messages 0x635ae73 or 0x5e793a6 (item added) and 0x57f3749. Space-stage inventory only; items need a valid cInvItem object, not an id. Difficulty raised to hard in practice, kept medium as hooking is simple.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayerInventory::AddToInventory | 0x00ff48d0 | 0x00ff4780 | equivalent | src/game/SPGonzago/SPPlayerInventory.cpp:942 |

**Look up a tool by ID**

- What the game does: GetToolFromToolID searches the inventory list and then the second list for an item whose ID matches the key, and returns its tool object (cast by type ID 0x707459f0), or null.
- What a mod could do: Find whether the player owns a tool, and read it.
- Luau API it suggests: `game.inventory.tool(toolId)`
- Value / difficulty: medium / easy. Access: read-field, call.
- Data: Tool type ID 0x707459f0.
- Trust: verified in code (function bodies read). Caveats: Not tried in the game. Review note: Read GetToolFromToolID: scans the lists at +0x34 and +0x4C (not named in the finding) and casts matches to type 0x707459f0. Matches. Space-stage inventory. Value lowered to medium: it is a lookup only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayerInventory::GetToolFromToolID | 0x00ff3d40 | 0x00ff3bf0 | exact | src/game/SPGonzago/SPPlayerInventory.cpp:539 |

**Load a tool set**

- What the game does: UseToolSet reads a property (group 0x59252ee9, id 0x30608f0b), checks that the set exists, clears the inventory list, resets the tool manager, and then fills the inventory from the chosen set's entries.
- What a mod could do: Give the player a preset loadout by set ID.
- Luau API it suggests: `game.inventory.useToolSet(setId)`
- Value / difficulty: high / medium. Access: call, tuning, write-field.
- Data: Property group 0x59252ee9, id 0x30608f0b. Clears the inventory items list.
- Trust: verified in code (function bodies read). Caveats: Equivalent, not exact. Not tried in the game. Review note: Read UseToolSet: reads property 0x59252ee9/0x30608f0b, returns if the set id is not present (prop->p1c), clears mInventoryItems, calls w94(10), resets tool manager, then fills from the set. Matches the finding. Space-stage inventory only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayerInventory::UseToolSet | 0x00ff4b90 | 0x00ff4a40 | equivalent | src/game/SPGonzago/SPPlayerInventory.cpp:1025 |

**Set the active tool**

- What the game does: SetActiveTool clears the current active tool (and its flag), and if a tool is set, sends a message with ID 0x61dae65 through the message server with the tool, then releases the tool.
- What a mod could do: Switch the player's active tool from script, or hook the message to react to the change.
- Luau API it suggests: `game.inventory.setActive(tool) ; ribosome.onMessage(0x61dae65, fn)`
- Value / difficulty: low / easy. Access: call, message, hook.
- Data: Message ID 0x61dae65.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Equivalent, not exact. Not tried in the game. Review note: Judged from the description; sends one message on tool change. Not a lever a modder needs.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayerInventory::SetActiveTool | 0x00ff3e80 | 0x00ff3d30 | equivalent | src/game/SPGonzago/SPPlayerInventory.cpp:579 |

**Load tool data from the property system**

- What the game does: LoadToolData reads a property list and, if a gate property (0xf0609ec3) is set, fills three lists from sub-lists: inventory items (0x63aa10b), the tool set (0x2c08e1e), and transition rewards (0x4ed333f).
- What a mod could do: Change the starting inventory, tool set or rewards from tuning data.
- Luau API it suggests: `tuning.set('inventory.start', list)`
- Value / difficulty: high / medium. Access: tuning, write-field.
- Data: Property group 0x59252ee9, gate 0xf0609ec3, sub-lists 0x63aa10b, 0x2c08e1e, 0x4ed333f.
- Trust: verified in code (function bodies read). Caveats: Equivalent, not exact. Not tried in the game. Review note: Read LoadToolData. Corrected: the property list is group 0x59252ee9, id 0x30608f0b (same list as UseToolSet), gate property 0xf0609ec3, and it appends to mInventoryItems, mToolSet and mTransitionRewards via AppendToolsFor. This is the space-stage player inventory (cSPPlayerInventory), not a general inventory. The values come from a game property file, so a mod changes it by overriding that property file, not by calling the function. access should read tuning (data) rather than write-field.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayerInventory::LoadToolData | 0x00ff4d50 | 0x00ff4c00 | equivalent | src/game/SPGonzago/SPPlayerInventory.cpp:1144 |

**Refresh tool counts (name suggests meaning-of-life rewards)**

- What the game does: The function named UnlockMeaningOfLifeRewards iterates a list of inventory items, gets the tool for each, and for tools with a count above zero sets the stored count (when the tool has a flag) and calls the add path with that tool. Its body does not show a meaning-of-life unlock directly.
- What a mod could do: Sync tool counts into the inventory after a change.
- Luau API it suggests: no API was sketched in the findings
- Value / difficulty: low / medium. Access: call, write-field.
- Data: Tool count field m7C.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: The dev name does not match the body. Not tried in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayerInventory::UnlockMeaningOfLifeRewards | 0x00ff3df0 | 0x00ff3ca0 | exact | src/game/SPGonzago/SPPlayerInventory.cpp:557 |

**Tool availability lookup from inventory, trading and tool properties**

- What the game does: GetToolAvailability reads a tool's type id and tries, in order: an inventory lookup (category 3, with an availability value if the item check passes), an inventory check (category 3), a flag property 0x588ba0e (category 0), and a trade check (category 1 or 2). PopulateSelected uses it to decide whether a selected tool is available. SelectToolFromProperties finds a tool in the player inventory by a key in a property list.
- What a mod could do: Check whether the player can use a tool, unlock a tool from script by setting the same flags, or find a tool from a property list.
- Luau API it suggests: `game.tools.isAvailable(toolId); game.tools.select(toolId)`
- Value / difficulty: high / medium. Access: read-field, call, write-field.
- Data: Property key 0x30608f0b (tool info by tool type id); property key 0x588ba0e (flag); property key g_propKeyToolSlot; availability -1 means unset; category values 0, 1, 3.
- Trust: verified in code (function bodies read). Caveats: Category values 0-3 are as written by the code; their meanings are inferred. Helper functions FUN_0104cbc0, FUN_00ff3d10, FUN_0103bef0 are unnamed. PopulateSelected is partial. Not tried in game. Review note: Read GetToolAvailability: category values written are 3 (inventory), 0 (flag property) and 1 or 2 (trade check, (r?1:0)+1), so four values 0-3, not 0, 1, 3. Text corrected.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUITools::GetToolAvailability | 0x0107b120 | 0x0107b150 | exact | src/game/SPGonzago/SPUITools.cpp:1248 |
| SP::cSPUITools::PopulateSelected | 0x0107b260 | 0x0107b290 | partial | src/game/SPGonzago/SPUITools.cpp:1304 |
| SP::SelectToolFromProperties | 0x010701e0 | 0x01070210 | exact | src/game/SPGonzago/SPUISpace.cpp:10164 |

**Create and inspect animal or species cargo items**

- What the game does: ThiscallStub::FUN_00ac0bb0 clones a cargo item (cAnimalCargoInfo) and copies its species profile. FUN_00ac0cb0 looks up a species profile by key and builds a new 0x80-byte cargo item with item type 1 (or 6 when count is non-zero), a count of at least 1, and a species property list. FUN_00ac0c30 and FUN_00ac0c50 return whether the species profile has a non-zero count at offsets 0x60c and 0x608.
- What a mod could do: Give a creature or player a species cargo item, or check whether a species can be carried or eaten.
- Luau API it suggests: `species.makeCargo(speciesKey, count) ; species.canCarry(key) ; species.canEat(key)`
- Value / difficulty: medium / medium. Access: call, read-field.
- Data: Cargo record size 0x80, allocation name Simulator/cAnimalCargoInfo, item types 1 and 6, species profile fields mf60c and mf608 (meaning guessed as carry or eat counts).
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: The meanings of 0x60c and 0x608 are guesses. The item-type values are read from one branch only. Not tried in game. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CargoItem factory by species key (FUN_00ac0cb0) | 0x00ac0cb0 | 0x00ac0c00 | exact | src/game/SPGonzago/_at_00ac0000.cpp:1293 |
| CargoItem clone | 0x00ac0bb0 | 0x00ac0b00 | exact | src/game/SPGonzago/_at_00ac0000.cpp:1260 |
| CargoItem species check at 0x60c (FUN_00ac0c30) | 0x00ac0c30 | 0x00ac0b80 | exact | src/game/SPGonzago/_at_00ac0000.cpp:1275 |
| CargoItem species check at 0x608 (FUN_00ac0c50) | 0x00ac0c50 | 0x00ac0ba0 | exact | src/game/SPGonzago/_at_00ac0000.cpp:1284 |

**Tutorial completion saved to preferences**

- What the game does: cScenarioTutorials::SavePrefs (00ef8dc0) stops the step handler, writes the completed-group count for lesson 0 and lesson 1 into the app preferences as uint32 values under keys 0x7abf095 and 0x7abf09d, and saves the preferences resource. FUN_00ef8ed0 (00ef8ed0) reads the tutorial state on enable and shows or hides tutorial pages; it reads a config bool 0x4ea96cb to decide whether the first page is visible.
- What a mod could do: Read or reset tutorial progress saved in the player's preferences, or force a tutorial page on or off.
- Luau API it suggests: `ribosome.prefs.get(0x7abf095); ribosome.tutorial.setVisible(page, bool)`
- Value / difficulty: medium / easy. Access: read-field, write-field, tuning.
- Data: prefs keys 0x7abf095 (lesson 0 count), 0x7abf09d (lesson 1 count); save area id 0x11ac192; config bool 0x4ea96cb
- Trust: verified in code (function bodies read). Caveats: Keys are hashed names; their meaning follows from the code, not from a string. Writing them directly could corrupt the save if the counts do not match the table. Not tested in game. Review note: Read SavePrefs: writes the two counts at keys 0x7abf095 and 0x7abf09d, saves prefs in area 0x11ac192. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cScenarioTutorials::SavePrefs | 0x00ef8dc0 | 0x00ef8cc0 | exact | src/game/SPEditors/_at_00ef0000.cpp:7491 |
| FUN_00ef8ed0 (tutorial enable) | 0x00ef8ed0 | 0x00ef8dd0 | exact | src/game/SPEditors/_at_00ef0000.cpp:7512 |

**Tutorial step completion (group ranges) and lesson progress**

- What the game does: cScenarioTutorials::OnStepDone takes a step id, records it in a seen-set, and then checks each group of the current lesson. A lesson has 12 groups in lesson 0 and 5 in lesson 1. Each group is a step range [lo, hi] from a static table. When every step in a range has been seen, the group is marked done: the checklist row is ticked, the next row is shown, and the lesson's current-step state is reset. GetCompletedCount (00ef8940) counts how many groups in a lesson are done by comparing hash-set buckets against a reference.
- What a mod could do: React to a tutorial step or group being finished (for example, unlock a mod's own tutorial page), and read how many tutorial groups are complete. A mod could add its own tutorial lesson table if the table is found to be data-driven.
- Luau API it suggests: `ribosome.on('tutorial.stepDone', fn(step)); ribosome.tutorial.completed(lesson) -> count`
- Value / difficulty: medium / medium. Access: event, read-field, hook.
- Data: step table gStepInfo0 at 0x0148b450 (12 entries of lo/hi); gStepInfo1 at 0x0148b510 (5 entries); lesson counters are mCurLesson/mCurStep
- Trust: verified in code (function bodies read). Caveats: The step ids and the groups they form are read from the static tables, not from the game's data files. Whether the tables can be replaced at runtime is unknown. Not tested in game. Review note: Read OnStepDone: 12 groups lesson 0, 5 in lesson 1, step ranges from static tables; matches. Value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cScenarioTutorials::OnStepDone | 0x00ef9af0 | 0x00ef99f0 | equivalent | src/game/SPEditors/_at_00ef0000.cpp:7699 |
| CEditor_s00ef_7d90::FUN_00ef8940 (GetCompletedCount) | 0x00ef8940 | 0x00ef8840 | equivalent | src/game/SPEditors/_at_00ef0000.cpp:7375 |
| cScenarioTutorials::cScenarioTutorials (ctor) | 0x00ef9d90 | 0x00ef9c90 | exact | src/game/SPEditors/_at_00ef0000.cpp:7767 |
| cScenarioTutorials::Reset | 0x00ef9e40 | 0x00ef9d40 | equivalent | src/game/SPEditors/_at_00ef0000.cpp:7776 |
| cScenarioTutorials::UpdateAll | 0x00efa040 | 0x00ef9f40 | exact | src/game/SPEditors/_at_00ef0000.cpp:7834 |

**Credits roll driven by properties**

- What the game does: LoadNamesFromProp reads the credits property list: the names array, scroll speed, line spacing, fade time, background and music keys, and title. It then fills the roll from those values.
- What a mod could do: Add mod credits, or change the credits roll's speed, music, background, and title, through properties.
- Luau API it suggests: `game.credits.setNames({...}) / game.credits.setSpeed(n)`
- Value / difficulty: medium / easy. Access: tuning, write-field.
- Data: Credits list property id 0x9a76ea1a (via mPropertyID); scroll speed 0x77384c4; line spacing 0x7bfe364; fade 0x7bfe376; background key 0x774b42e; music key 0x7a2cc3d; title text 0x7a55691; names array 0x463d294
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Code read only, not tried in game. The property holder that owns the credits list is not traced here. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUICredits::LoadNamesFromProp | 0x005fe340 | 0x005fe3d0 | exact | src/game/SPEditors/SPUICredits.cpp:175 |


### Relationships, war and diplomacy

Relationship scores, events and war and peace between empires.

**Read the relationship score and attitude level between two empires or nouns**

- What the game does: RelBook::GetRel computes an absolute relationship value for an ordered pair of IDs with a flag, then clamps it to the global minimum and maximum. GetRelLevel clamps to -10..10 and maps the value onto five buckets (0 hated, 1 disliked, 2 neutral, 3 liked, 4 friendly) using four threshold floats stored in the RelBook.
- What a mod could do: Show an empire's attitude toward the player in a mod UI; gate a mission or trade on a friendly relationship; log how relationships change over time.
- Luau API it suggests: `game.relationship(a, b) -> score; game.attitude(a, b) -> 0..4; ribosome.on('relationship.changed', fn)`
- Value / difficulty: high / easy. Access: call, read-field.
- Data: Threshold fields mHatedThreshold, mDislikedThreshold, mLikedThreshold, mFriendlyThreshold at RelBook+0x10..0x1c; clamp range -10..10 for the level; min/max constants kRelationshipMinimum (0x01478d5c) and kRelationshipMaximum (0x01478d60) not read.
- Trust: verified in code (function bodies read). Caveats: Source only; not run in game. The same file also has a stub named CalculateRelationshipAbsolute at 00d05a20 that returns 0, while the header comment attaches 0x00d05a20 to CalculateAbsolute, so the live score path is not fully confirmed. Which argument is the flag is unclear. Review note: Read GetRel and GetRelLevel: clamps to global min/max, then bucket thresholds. Matches. CalculateAbsolute at 00d05a20 is only a declaration at line 253; body not confirmed. Threshold fields are on RelBook; their offsets were not checked.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cRelationshipManager::GetRelationship | 0x00d00a10 | 0x00d00950 | exact | src/game/SPGonzago/SPRelationshipSimulator.cpp:1616 |
| SP::cRelationshipManager::GetAttitude | 0x00d00a70 | 0x00d00bd0 | exact | src/game/SPGonzago/SPRelationshipSimulator.cpp:1625 |

**Record a relationship event between two parties**

- What the game does: RecordEvent(first ID, second ID, event enum, float amount) forwards to RecordEventInTree after looking up the pair's entry (A1ab0). The first two parameters are named 'event' and 'a2' in the source but are the pair of IDs. FlushEvents and ClearEvents drop pending or per-pair events. Other code paths (war, alliance, city proximity, nemesis) feed the same store.
- What a mod could do: Inject a custom like or dislike event between two empires when a mod-defined thing happens (a trade, a rescue, a mission outcome); clear a grudge after a scripted reconciliation.
- Luau API it suggests: `game.relationship.recordEvent(a, b, eventKind, amount); game.relationship.clearEvents(a, b)`
- Value / difficulty: high / medium. Access: call, write-field, message.
- Data: eRelationshipEvents enum (values not enumerated in this batch); event tree per pair, RelBook::mBegin/mEnd records at +0x9c/+0xa0; event IDs are hashed keys.
- Trust: verified in code (function bodies read). Caveats: Source only. The enum values and the meaning of the float amount were not mapped. Writing events directly may bypass the decay and feedback logic. Not tested in game. Review note: Read RecordEvent: it forwards to RecordEventInTree with a lookup on (event, a2). The first two parameters are the pair of IDs despite the name 'event'; the third is the event enum, the fourth the amount. Text corrected.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cRelationshipManager::RecordEvent | 0x00d06240 | 0x00d06280 | exact | src/game/SPGonzago/SPRelationshipSimulator.cpp:1253 |
| SP::cRelationshipManager::FlushEvents | 0x00d05830 | 0x00d05870 | exact | src/game/SPGonzago/SPRelationshipSimulator.cpp:1517 |

**Query and start war, peace and alliance between empires**

- What the game does: IsAtWar and IsAllied answer pairwise state from flag bits in the pair's relationship records (bit 1 war, bit 2 alliance). StartPeace and EndAlliance clear those bits for both orderings, drop enemies from the empires' caches and notify the nouns. StartAlliance first calls StartPeace. The cited StartWar address maps to an empty stub in the source, so how war is started is not confirmed.
- What a mod could do: Force a peace or a war between two civilizations from a mission script; react to an alliance forming; block an alliance based on custom rules.
- Luau API it suggests: `game.empires.isAtWar(a, b); game.empires.startWar(a, b); game.empires.startPeace(a, b); game.empires.startAlliance(a, b)`
- Value / difficulty: high / medium. Access: call, hook.
- Data: Empire pointers cEmpire* a, b; relationship tree keyed by the pair of IDs.
- Trust: verified in code (function bodies read). Caveats: Source only; not run. StartWar's source entry is an empty stub, so hook StartAlliance/StartPeace/EndAlliance first. Side effects in the galaxy simulation not traced. Review note: Read StartPeace and EndAlliance: they clear flag bits (1 war, 2 alliance) in the pair's relationship records and notify nouns; they do not write relationship events as claimed. The source at the cited StartWar VA (00d065a0) is an EMPTY stub (FUN_00d065a0), so the StartWar entry is not confirmed. Text corrected.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cRelationshipManager::IsAtWar | 0x00d01f50 | 0x00d01f90 | exact | src/game/SPGonzago/SPRelationshipSimulator.cpp:813 |
| SP::cRelationshipManager::StartPeace | 0x00d038e0 | 0x00d03920 | exact | src/game/SPGonzago/SPRelationshipSimulator.cpp:1071 |
| SP::cRelationshipManager::StartWar | 0x00d065a0 | 0x00d065e0 | equivalent | src/game/SPGonzago/SPRelationshipSimulator.cpp:1374 |
| SP::cRelationshipManager::StartAlliance | 0x00d06920 | 0x00d06960 | equivalent | src/game/SPGonzago/SPRelationshipSimulator.cpp:1401 |
| SP::cRelationshipManager::EndAlliance | 0x00d01e30 | 0x00d01e70 | exact | src/game/SPGonzago/SPRelationshipSimulator.cpp:770 |

**Personality-driven relationship tuning, per-empire property lists and event formulas**

- What the game does: Relationship changes are not fixed numbers. CalculateRelationshipPersonality combines two relationship records with a personality, GetPropertyListForPersonality loads the tuning list for a personality ID, and ReloadTuning refreshes that tuning. Separate calculators handle nemesis, shared cities, city proximity and general events; each feeds the total.
- What a mod could do: Give a custom species or civilization a different personality tuning, or change how fast two civilizations warm up near each other, by editing the tuning property lists rather than code.
- Luau API it suggests: `game.relationship.tuning(personalityId) read/write; game.relationship.reload()`
- Value / difficulty: medium / medium. Access: tuning, read-field, call.
- Data: Personality ID -> property list (GetPropertyListForPersonality); tuning Tuning struct {base, scale, lo, hi, asym} per relationship term; FindRelFeedback keys by event key.
- Trust: not checked in this review (kept as first written). Caveats: Source only. The exact numeric formulas per term were not traced end to end. Tuning IDs and their names were not resolved to readable names. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cRelationshipManager::CalculateRelationshipPersonality | 0x00d02050 | 0x00d02090 | equivalent | src/game/SPGonzago/SPRelationshipSimulator.cpp:871 |
| SP::GetPropertyListForPersonality | 0x00d03b80 | 0x00d03bc0 | exact | src/game/SPGonzago/SPRelationshipSimulator.cpp:1123 |
| SP::cRelationshipManager::ReloadTuning | 0x00d03c40 | 0x00d03c80 | equivalent | - |
| SP::cRelationshipManager::CalculateRelationshipEvent | 0x00d03d70 | 0x00d03db0 | exact | match/slices/s00d03d70/s00d03d70.cpp |
| SP::cRelationshipManager::CalculateRelationshipCities | 0x00d007f0 | 0x00d009b0 | exact | match/slices/s00cffd50/s00cffd50.cpp |
| SP::cRelationshipManager::CalculateRelationshipNemesis | 0x00d00b40 | 0x00d00ca0 | exact | match/slices/s00cffd50/s00cffd50.cpp |
| SP::cRelationshipManager::CalculateRelationshipCityProximity | 0x00d04320 | 0x00d04360 | equivalent | - |

**Relationship strip icon states**

- What the game does: cSPUIRelationshipStrip::FUN_00e2ef80 takes a relationship amount and asks RelationshipManager::Classify(amount) for a state. It resets six slot icons, shows the one that matches, and sets the matching slot's state (case 0 shows slot 0x4b47d06 and so on). FUN_00e2ed70 sets the strip state. Init builds the strip from its layout.
- What a mod could do: Read or change the icon shown for a relationship amount. Add custom relationship states.
- Luau API it suggests: `ui.relationshipStrip.setState(amount) / game.relationships.classify(amount)`
- Value / difficulty: medium / easy. Access: call, read-field.
- Data: Slot IDs 0x4b47d01 to 0x4b47d06 (six slots). Icon child ID 0x0105a93d. Layout name UI/cSPUIRelationshipStripLayout.
- Trust: not checked in this review (kept as first written). Caveats: Read from the decompiled C++ only; not tested in the game. Classify thresholds are inside RelationshipManager and are not in this batch. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUIRelationshipStrip::SetRelationship | 0x00e2ef80 | 0x00e2ef50 | exact | src/game/SPGonzago/SPUIShared.cpp:472 |
| SP::cSPUIRelationshipStrip::SetRelationship | 0x00e2ed70 | 0x00e2ed40 | equivalent | src/game/SPGonzago/SPUIShared.cpp:412 |
| SP::cSPUIRelationshipStrip::Init | 0x00e2ec60 | 0x00e2ec30 | exact | src/game/SPGonzago/SPUIShared.cpp:364 |

**Convert a city to a civilization's culture**

- What the game does: cCulturalConvertCityOrder sets up a convert-city order. ConvertCityOrder_Tick and OnTick run it each step. It ends with '(6.5) Convert city order complete', or errors such as '(7) No culture target when rescanning', '(8) bad city' and '(9) bad culture target'. ShutdownHologram tears down the city preview.
- What a mod could do: Change how fast cities convert, or react when conversion finishes.
- Luau API it suggests: `ribosome.on('city.converted', fn(city, culture)); city.startConversion(culture)`
- Value / difficulty: medium / hard. Access: hook.
- Data: Messages (6.5), (7), (8), (9), (10)
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Conversion rates are not read here. Code reading only; not tried in game. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCulturalConvertCityOrder::Init | 0x00dc7e00 | 0x00dc7d90 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3557 |
| SP::cCulturalConvertCityOrder::OnTick | 0x00dc7eb0 | 0x00dc7e40 | equivalent | - |
| SP::VehicleTree::ConvertCityOrder_Tick | 0x00dcdac0 | 0x00dcda50 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4428 |
| SP::VehicleTree::ConvertCityOrder_Activate | 0x00dcd930 | 0x00dcd8c0 | equivalent | - |
| SP::cCulturalConvertCityOrder::ShutdownHologram | 0x00dc6530 | 0x00dc64c0 | exact | match/slices/s00dc57a0/s00dc57a0_b.cpp |

**Military and cultural city orders, order registry**

- What the game does: cMilitaryAttackCityOrder and cCulturalConvertCityOrder are order objects that tribes can give (attack a city, convert a city culturally). cOrderRegistry registers an order's name against its id. These are the AI and player command types for cities.
- What a mod could do: Add a new order type, or read and change which orders an empire has queued.
- Luau API it suggests: `ribosome.orders.register(name, id)`
- Value / difficulty: medium / hard. Access: call, hook.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Order semantics beyond creation are in other files. Dev names are missing for two of these.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cMilitaryAttackCityOrder::FUN_00b23260 | 0x00b23260 | 0x00b23240 | exact | src/game/SPGonzago/SPGameNounManager.cpp:3177 |
| FUN_00b23770 (cCulturalConvertCityOrder) | 0x00b23770 | 0x00b23750 | exact | src/game/SPGonzago/SPGameNounManager.cpp:3373 |
| cOrderRegistry::FUN_00b23c60 | 0x00b23c60 | 0x00b23c40 | complete-not-exact | src/game/SPGonzago/SPGameNounManager.cpp:3552 |


### Game objects, spatial queries and views

Creating and removing game objects, finding objects in space, and the view classes that draw them.

**Create, remove and iterate game objects (nouns)**

- What the game does: CreateNoun builds a noun from a class id through the noun factory, gives it an instance id, links it into the noun list and the per-type vector map. CreateAndInitNoun creates and initialises one from a descriptor. RemoveNoun, RemoveAllClassNouns (by class), RemoveAllPlanetaryContextNouns (for a planet), ClearPosseMembers and OnIdle (which binds pending data to the model context each frame) manage the set of living objects.
- What a mod could do: Spawn a game object of a known class, remove all objects of one class, or clear a planet's objects when the player leaves.
- Luau API it suggests: `game.spawn(classId, pos) / game.removeAll(classId)`
- Value / difficulty: high / hard. Access: call, write-field.
- Data: Noun list anchor mNouns (save attribute, +0x78); instance id generator sInstanceIDGenerator; pending-data list
- Trust: verified in code (function bodies read). Caveats: Spawning needs a noun factory and a valid class id; the factory is not in this batch. Removing objects mid-frame needs care (threading and ownership). Review note: Read CreateNoun, RemoveNoun, RemoveNounsOfType, OnIdle. CreateNoun takes a class id, creates through the factory (0x00920090 object, vtable +0x20), assigns mID from a global counter and links the object into the pending list and mNouns. RemoveNoun marks the object, pushes it to mTempNouns and unlinks it. RemoveNounsOfType(type) exists (00b22650, the finding called it RemoveAllClassNouns). Spawning a usable object needs the right class id and later initialisation, so difficulty raised to hard.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGameNounManager::CreateNoun | 0x00b20c60 | 0x00b20bf0 | exact | src/game/SPGonzago/SPGameNounManager.cpp:2670 |
| SP::cGameNounManager::CreateAndInitNoun | 0x00b23650 | 0x00b23630 | exact | src/game/SPGonzago/SPGameNounManager.cpp:3358 |
| SP::cGameNounManager::RemoveNoun | 0x00b225d0 | 0x00b22560 | equivalent | src/game/SPGonzago/SPGameNounManager.cpp:2925 |
| SP::cGameNounManager::RemoveAllClassNouns | 0x00b22650 | 0x00b225e0 | equivalent | src/game/SPGonzago/SPGameNounManager.cpp:2940 |
| SP::cGameNounManager::RemoveAllPlanetaryContextNouns | 0x00b25fe0 | 0x00b25fc0 | equivalent | src/game/SPGonzago/SPGameNounManager.cpp:3975 |
| SP::cGameNounManager::ClearPosseMembers | 0x00b234c0 | 0x00b234a0 | exact | src/game/SPGonzago/SPGameNounManager.cpp:3292 |
| SP::cGameNounManager::OnIdle | 0x00b22960 | 0x00b228f0 | equivalent | src/game/SPGonzago/SPGameNounManager.cpp:2978 |

**Noun class and type registry**

- What the game does: RegisterNounType records a noun type's name and id (and flags) in two lookup tables, so a name maps to an id and the reverse. ClassifyById classifies a feedback object by id: returns 0 if unknown, 5 if it is an empire id, else the class of the feedback record. Note the TSV dev name for ClassifyById is GetTechLevel, which does not match the body.
- What a mod could do: Look up a noun class by name, or register a new noun type for a mod.
- Luau API it suggests: `game.nounType(name) -> id`
- Value / difficulty: medium / medium. Access: call.
- Data: Noun-type tables gNounTypeRegistry and gNounTypeTable
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: The dev name and the body disagree; the body is the reliable one. RegisterNounType has no address in the batch.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGameNounManager::GetTechLevel (dev name; body is FeedbackMgr::ClassifyById) | 0x00b20790 | 0x00b206e0 | exact | src/game/SPGonzago/SPGameNounManager.cpp:2516 |

**Global manager and service accessors (singletons)**

- What the game does: The accessor table returns each major manager from a global struct: game view manager, input manager, behaviour manager, active camera, path manager, star manager, bundle manager, noun manager, physics, mode manager, sim ticker, persistence, planet model, impostor and blob shadow managers, time manager, plant, obstacle, space trading, event log, mission UI, tool manager, the Gonzago system, plant and animal species, terraforming, fruit, living universe, space graphics, casting, comm, species relationships, cinematics, vignettes, relationships, and the model world.
- What a mod could do: Reach any subsystem from a script by name (a manager directory), instead of one hook per feature.
- Luau API it suggests: `ribosome.managers.get('RelationshipManager')`
- Value / difficulty: medium / easy. Access: call.
- Data: Accessor VAs 00b3d250 to 00b3d520 (about 45 accessors, all listed in the batch TSV with dev names)
- Trust: verified in code (function bodies read). Caveats: Accessors return interface pointers; calling methods on them from Luau needs per-manager wrappers. Full list in the TSV rows for SPGonzagoAccessor.cpp. Review note: Merged with finding 22 (same idea, two files). Read SPGonzagoAccessor.cpp and SPAccessor.cpp bodies: each returns a global pointer (gGonzagoSystems.mpX or gpX). Removed 00959640 from the list: it is WM::SendMsgFull, not an accessor. Dev-name mismatches (CreatureAnimManager returns ShadowWorld) were flagged by the original worker and not rechecked. This is infrastructure for Ribosome native code, not something a Luau modder calls; value lowered to medium. The invented ribosome.managers.get API would need per-manager wrappers.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GameInputManager | 0x00b3d250 | 0x00b3d350 | exact | src/game/SPGonzago/SPGonzagoAccessor.cpp:565 |
| SP::BehaviorManager | 0x00b3d260 | 0x00b3d360 | exact | src/game/SPGonzago/SPGonzagoAccessor.cpp:571 |
| SP::GameModeManager | 0x00b3d320 | 0x00b3d420 | exact | src/game/SPGonzago/SPGonzagoAccessor.cpp:619 |
| SP::SimTicker | 0x00b3d330 | 0x00b3d430 | exact | src/game/SPGonzago/SPGonzagoAccessor.cpp:625 |
| SP::GamePersistenceManager | 0x00b3d340 | 0x00b3d440 | exact | src/game/SPGonzago/SPGonzagoAccessor.cpp:631 |
| SP::GameTimeManager | 0x00b3d380 | 0x00b3d480 | exact | src/game/SPGonzago/SPGonzagoAccessor.cpp:655 |
| SP::NounManager | 0x00b3d300 | 0x00b3d400 | exact | src/game/SPGonzago/SPGonzagoAccessor.cpp:607 |
| SP::GonzagoSystem | 0x00b3d410 | 0x00b3d510 | exact | src/game/SPGonzago/SPGonzagoAccessor.cpp:721 |
| SP::LivingUniverse | 0x00b3d460 | 0x00b3d560 | exact | src/game/SPGonzago/SPGonzagoAccessor.cpp:697 |
| SP::RelationshipManager | 0x00b3d4f0 | 0x00b3d5f0 | exact | src/game/SPGonzago/SPGonzagoAccessor.cpp:781 |
| SP::GonzagoModelWorld | 0x00b3d520 | 0x00b3d620 | exact | src/game/SPGonzago/SPGonzagoAccessor.cpp:398 |
| SP::MessageServer | 0x0067dcc0 | 0x0067dc80 | exact | src/game/SPEngine/SPAccessor.cpp:234 |
| SP::AppSystem | 0x0067dd00 | 0x0067dcc0 | exact | src/game/SPEngine/SPAccessor.cpp:246 |
| SP::App | 0x0067dd10 | 0x0067dcd0 | exact | src/game/SPEngine/SPAccessor.cpp:252 |
| SP::ConfigManager | 0x0067dd30 | 0x0067dcf0 | exact | src/game/SPEngine/SPAccessor.cpp:264 |
| SP::Renderer | 0x0067dd50 | 0x0067dd10 | exact | src/game/SPEngine/SPAccessor.cpp:355 |
| SP::MaterialManager | 0x0067dd70 | 0x0067dd30 | exact | src/game/SPEngine/SPAccessor.cpp:270 |
| SP::ModelManager | 0x0067dd80 | 0x0067dd40 | exact | src/game/SPEngine/SPAccessor.cpp:276 |
| SP::LightingManager | 0x0067dd90 | 0x0067dd50 | exact | src/game/SPEngine/SPAccessor.cpp:282 |
| SP::EffectsManager | 0x0067ddd0 | 0x0067dd90 | exact | src/game/SPEngine/SPAccessor.cpp:288 |
| SP::EffectsRenderer | 0x0067de00 | 0x0067ddc0 | exact | src/game/SPEngine/SPAccessor.cpp:384 |
| SP::CheatManager | 0x0067de20 | 0x0067dde0 | exact | src/game/SPEngine/SPAccessor.cpp:294 |
| SP::PropertyManager | 0x0067de30 | 0x0067ddf0 | exact | src/game/SPEngine/SPAccessor.cpp:300 |
| SP::IDGenerator | 0x0067de60 | 0x0067de20 | exact | src/game/SPEngine/SPAccessor.cpp:402 |
| SP::InputManager | 0x0067dce0 | 0x0067dca0 | exact | src/game/SPEngine/SmallFunctions.cpp:98 |
| SP::WindowManager | 0x0067caa0 | 0x0067ca60 | exact | src/game/SPEngine/SPAccessor.cpp:216 |
| SP::AudioSystem | 0x0067cb00 | 0x0067cac0 | exact | src/game/SPEngine/SPAccessor.cpp:222 |
| SP::MovieSystem | 0x0067cb10 | 0x0067cad0 | exact | src/game/SPEngine/SPAccessor.cpp:228 |
| SP::CreatureAnimManager | 0x0067cb20 | 0x0067cae0 | exact | src/game/SPEngine/SPAccessor.cpp:327 |
| SP::ObjectTemplateDB | 0x0067cb40 | 0x0067cb00 | exact | src/game/SPEngine/SPAccessor.cpp:346 |
| SP::ShadowWorld | 0x0067ddc0 | 0x0067dd80 | exact | src/game/SPEngine/SPAccessor.cpp:374 |
| SP::ResourceManager | 0x004da3a0 | 0x004da400 | exact | src/game/SPEngine/SPAccessor.cpp:87 |
| EA::ResourceMan::GetManager | 0x0067dcd0 | 0x0067dc90 | exact | src/game/SPEngine/SPAccessor.cpp:240 |
| SP::cStringManager::StringDetokenizer | 0x0067de50 | 0x0067de10 | exact | src/game/SPEngine/MoreSmallFunctions.cpp:95 |

**Raycast and sphere or box queries against models**

- What the game does: The model world can raycast all models (RayCastModels), collect models in a shape, a sphere or a box (FindModelsInShape, FindModelsInSphere, FindModelsInBox, CollectModels), and find the closest model to a point (FindClosest). Each instance can do a line pick (PickLine, PickLineWithHit), a ray cast with a hit record (RayCast) and a bounding-sphere test (IntersectsSphere). The frustum and sphere filters are used by the renderer's culling.
- What a mod could do: Find what a mouse ray or a blast radius touches: the creature under the cursor, every building within 20 units of an explosion, everything in a camera frustum. Good basis for area effects and selection tools.
- Luau API it suggests: `game.models.raycast(origin, dir, maxLen) -> hits; game.models.inSphere(pos, r) -> models`
- Value / difficulty: high / medium. Access: call.
- Data: Filter structs passed by pointer (sphere: position and radius; frustum; line: origin, length, flags such as first-hit).
- Trust: verified in code (function bodies read). Caveats: FindClosest's source entry is marked partial. The filters use the model's own bounding data and may not match the game's collision, so results may be coarse. Not tried in game. Review note: Read RayCastModels (0074e2b0): takes start, end, hit vector, filter, radius; uses a hierarchical grid when available. Matches. Hook/call as thiscall on cModelWorld; instance pointer not located here.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cModelWorld::RayCastModels | 0x0074e2b0 | 0x0074e320 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:7115 |
| SP::cModelWorld::FindModelsInSphere | 0x0074ed00 | 0x0074ed70 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:7236 |
| SP::cModelWorld::FindModelsInShape | 0x0074eb70 | 0x0074ebe0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:7206 |
| SP::cModelWorld::FindModelsInBox | 0x0074ee80 | 0x0074eef0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:7266 |
| SP::cModelWorld::CollectModels | 0x0074d870 | 0x0074d8e0 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:7091 |
| FindClosest (cModelWorld_s0074_8800::FindClosest) | 0x00748c30 | 0x00748ca0 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:5751 |
| SP::cModelInstanceRetail::RayCast | 0x0073e410 | 0x0073e490 | exact | src/game/SPEngine/SPGraphicsModelInstance.cpp:2842 |
| SP::cModelInstance::PickLine | 0x0073f540 | 0x0073f5c0 | exact | src/game/SPEngine/SPGraphicsModelInstance.cpp:3338 |
| SP::cModelInstanceRetail::PickLineWithHit | 0x0073e080 | 0x0073e100 | equivalent | src/game/SPEngine/SPGraphicsModelInstance.cpp:2771 |
| SP::cModelInstance::IntersectsSphere | 0x0073f910 | 0x0073f990 | exact | src/game/SPEngine/SPGraphicsModelInstance.cpp:3459 |

**Sphere-tree insert and sphere or cylinder collection**

- What the game does: A sphere-tree (EffTree and EffRec records) stores spheres with a radius. FUN_00e86880 inserts a sphere at a position with a radius and data. collectSphere returns records that a segment (a to b) touches, using a pending list, and collectCylinder returns records touching a cylinder between two radii. These are used as broad-phase hit tests.
- What a mod could do: Query what is near a point or along a segment (for example a shot line), to implement custom hit or proximity checks.
- Luau API it suggests: `game.physics.sphereQuery(pos, radius) ; game.physics.segmentQuery(a, b, r)`
- Value / difficulty: medium / hard. Access: call.
- Data: EffTree mpPending, mpToRemove; EffRec records with capacity at +0x14
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Which game system owns this tree (effects or creatures) was not confirmed. Thread safety is unknown.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00e86880 (sphere insert) | 0x00e86880 | 0x00e86830 | exact | src/game/SPGonzago/_at_00e80000.cpp:475 |
| collectSphere | 0x00e87200 | 0x00e871b0 | exact | src/game/SPGonzago/_at_00e80000.cpp:826 |
| collectCylinder | 0x00e87360 | 0x00e87310 | equivalent | src/game/SPGonzago/_at_00e80000.cpp:879 |

**Ground-contact proxy: ray then sphere sweep against terrain**

- What the game does: cContactProxy tracks a contact point for an entity. Update either uses a radial ray (through FUN_00b665c0) against the planet model, or takes a supplied direction. It then runs a sphere sweep against the mesh (FUN_00b669b0) with the proxy's radius plus an extra amount, and stores the hit point as a contact record. SetEntity and SetFromSource fill it from a contact record. ReleaseSource drops a source.
- What a mod could do: Find the ground point under a creature or object from a mod script; test whether something would hit terrain along a direction.
- Luau API it suggests: `physics.groundPoint(object, dir, radius)`
- Value / difficulty: low / medium. Access: call.
- Data: Contact record fields: mType (source type or hit flag), mPoint (hit point), owner and entity pointers.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Read from source only; not tested in game. The sweep helper and ray helper are not traced, so the exact hit rules are not confirmed. Review note: Judged from names; value lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cContactProxy::Update | 0x00af8a10 | 0x00af8990 | exact | src/game/SPGonzago/ContactProxy.cpp:644 |
| cContactProxy::SetEntity | 0x00af8840 | 0x00af87c0 | exact | src/game/SPGonzago/ContactProxy.cpp:552 |
| cContactProxy::SetFromSource | 0x00af8920 | 0x00af88a0 | exact | src/game/SPGonzago/ContactProxy.cpp:598 |
| cContactProxy::UpdateClosestPoint | 0x00af8540 | 0x00af84c0 | exact | src/game/SPGonzago/ContactProxy.cpp:449 |
| cContactProxy::ReleaseSource | 0x00af84f0 | 0x00af8470 | exact | src/game/SPGonzago/ContactProxy.cpp:439 |

**Radius search for gameplay markers**

- What the game does: cGameplayMarkerView::FindMarkerNear walks a linked list of markers and returns the first one within the given radius of a position (squared distance compare). ReleaseMarkerNode releases a marker node.
- What a mod could do: Find the closest marker (for example a scripted spot or mission point) to a creature or the cursor.
- Luau API it suggests: `markers.nearest(pos, radius)`
- Value / difficulty: low / easy. Access: call, read-field.
- Data: Marker node layout: list at this+list head, marker position at +0x8.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: What the markers represent is not confirmed (could be UI rollovers or gameplay points). Not tried in game. Review note: Purpose of the markers unconfirmed; not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cGameplayMarkerView::FindMarkerNear | 0x00ae41b0 | 0x00ae4130 | exact | src/game/SPGonzago/_at_00ae3ed0_b.cpp:342 |
| tMarkerNode::ReleaseMarkerNode | 0x00ae42a0 | 0x00ae4220 | exact | src/game/SPGonzago/_at_00ae3ed0.cpp:342 |

**Visible-object priority set and selected-object set**

- What the game does: Match slice s00b3bef0 refreshes the set of on-screen game objects that get a priority-sorted visible-object entry, and a shared selected-object set. SmallSort sorts entries with a scratch buffer.
- What a mod could do: Read the list of objects on screen, or the current selection, from a mod.
- Luau API it suggests: `game.visibleObjects() ; game.selection()`
- Value / difficulty: medium / medium. Access: read-field, call.
- Data: Global selected set g_sel (per the slice header).
- Trust: not checked in this review (kept as first written). Caveats: Only the header comment and the ModeValue helpers were read; the refresh function itself is in the slice but not in this batch's rows. Not tried in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ModeValue | 0x00b3ce80 | 0x00b3cf80 | exact | match/slices/s00b3bef0/s00b3bef0.cpp |

**Registry of view classes per noun type**

- What the game does: Simulator::RegisterViewPrototypes creates one prototype view per game-data noun type (creature view, spatial object view, turret, UFO graphics, and others) and stores it in a global ordered map keyed by a uint32 id. Some entries use a generic allocation name.
- What a mod could do: Replace or add a visual class for a noun type, or list which view class a noun uses.
- Luau API it suggests: `ribosome.views.replace('UFO', classFactory)`
- Value / difficulty: medium / hard. Access: hook, read-field, write-field.
- Data: Global view map at 0x0167ea3c; OrderedMapFindOrInsert at 0x00f41aa0 (other slice).
- Trust: verified in code (function bodies read). Caveats: Relies on the slice's own description of view classes, not on a verified list. Replacing a prototype is not tested. Not tried in game. Review note: Read slice header: matches (global ordered map 0x0167ea3c). Value lowered; replacing a prototype class is hard.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Simulator::RegisterViewPrototypes | 0x00b39b70 | 0x00b39c70 | exact | match/slices/s00b39b70/s00b39b70.cpp |

**Bundle and creature view: model key, effects and interaction flags**

- What the game does: cBundleView's constructor, MakeView, and GetBundleModelKey set up the visual for a bundle or creature, choosing a model key. HandleSimulationUpdate runs each frame. Effect flags (bits for interactable, bit 14, bit 18, and bit 11 for needs name effect) control what effects show.
- What a mod could do: Change the model key for a bundle, show or hide the name effect, or mark an object interactable.
- Luau API it suggests: `game.bundle.setModelKey(h, key)`
- Value / difficulty: low / medium. Access: write-field, read-field, hook.
- Data: Effect state flags at +0x50 (creature +0x110), bit 11 for name effect, bits 14 and 18 for effects.
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Bit meanings partly inferred from comments in the source. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cBundleView::cBundleView | 0x00e8cc90 | 0x00e8cc70 | exact | src/game/SPGonzago/SPGameBundleView.cpp:254 |
| SP::cBundleView::MakeView | 0x00e8cec0 | 0x00e8cea0 | exact | src/game/SPGonzago/SPGameBundleView.cpp:328 |
| SP::cBundleView::GetBundleModelKey | 0x00e8cd30 | 0x00e8cd10 | equivalent | src/game/SPGonzago/SPGameBundleView.cpp:272 |
| SP::cBundleView::HandleSimulationUpdate | 0x00e8cf50 | 0x00e8cf30 | equivalent | src/game/SPGonzago/SPGameBundleView.cpp:351 |

**Ornament and tribe food view**

- What the game does: cOrnamentView::MakeView and HandleSimulationUpdate create and update ornament views. cTribeFoodMatView::BuildKey picks the model key for the food mat and Update refreshes it. GetOrnamentModelKey maps an ornament object to its model key.
- What a mod could do: Swap an ornament's model by its object, or change the food mat display.
- Luau API it suggests: `game.ornaments(o).modelKey()`
- Value / difficulty: low / easy. Access: call, read-field.
- Trust: not checked in this review (kept as first written). Caveats: Code read only, not tested in game. Presentation only. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cOrnamentView::MakeView | 0x00e8fa00 | 0x00e8f9e0 | exact | match/slices/s00e8f0b0/s00e8f0b0.cpp |
| SP::cOrnamentView::HandleSimulationUpdate | 0x00e8fae0 | 0x00e8fac0 | exact | src/game/SPGonzago/SPOrnamentView.cpp:1141 |
| GetOrnamentModelKey | 0x00e8eb90 | 0x00e8eb70 | exact | src/game/SPGonzago/SPOrnamentView.cpp:707 |
| cTribeFoodMatView::BuildKey | 0x00e8f550 | 0x00e8f530 | exact | src/game/SPGonzago/SPOrnamentView.cpp:995 |
| cTribeFoodMatView::Update | 0x00e8f6b0 | 0x00e8f690 | exact | src/game/SPGonzago/SPOrnamentView.cpp:1026 |

**Identity colour and name map**

- What the game does: Identity records hold a colour id (mIDColorID), a cached colour, and a map from an id to a wide-string name. The map operator[] inserts or finds entries.
- What a mod could do: Give a species, tribe or creature a display name or colour from a script.
- Luau API it suggests: no API was sketched in the findings
- Value / difficulty: low / medium. Access: read-field, write-field.
- Data: Attributes mIDColorID (0x5594700), mCachedColor (0x6cf7f50)
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Which object the names belong to is not traced.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| eastl::map<unsigned int,eastl::basic_string<wchar_t,eastl::allocator>,eastl::less<unsigned int>,eastl::allocator>::operator[] | 0x00688ad0 | 0x00688ac0 | equivalent | src/game/SPGonzago/SPIdentity.cpp:336 |
| $E220 | 0x01320f20 | 0x01320f20 | exact | src/game/SPGonzago/SPIdentity.cpp:386 |

**Resolve stimulus targets to creature, animal and noun handles**

- What the game does: Creature AI turns a stimulus (a memory block handle) into a creature or animal object through lookups (GetAnimalFromStimulus, WatchMemoryBlock, Find), and GetCreatureFromStimulus does the same for the creature stimulus type. The noun manager returns the avatar and the planet model. These are how the AI finds its targets.
- What a mod could do: Resolve a stimulus handle to the creature it refers to, for example to find which animal triggered a state; the same route could let a mod look up creatures from its own handles.
- Luau API it suggests: `game.creatureFromHandle(handle)`
- Value / difficulty: medium / medium. Access: call, read-field.
- Data: Stimulus handles are memory block handles; avatar comes from the noun manager.
- Trust: not checked in this review (kept as first written). Caveats: Read from source only; not tested in game. Handle format is not traced in full. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetCreatureFromStimulus | 0x00c032a0 | 0x00c03400 | exact | src/game/SPGonzago/SmallFunctions.cpp:2691 |
| SP::GREET_AVATAR_Activate | 0x00d7c1f0 | 0x00d7c170 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:8505 |
| SP::LOCATING_CALL_Activate | 0x00d8f7a0 | 0x00d8f710 | complete-not-exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:15484 |

**Entity-ID listener sets**

- What the game does: cEntityListener keeps a set of entity ids to watch: AddId and RemoveId add and remove ids, and Destroy clears the set. cListenerHolder::Detach removes the holder from its listener.
- What a mod could do: Watch a chosen set of objects for changes from a mod, without scanning all objects.
- Luau API it suggests: `local w = game.watch(id); w:onChange(fn)`
- Value / difficulty: low / medium. Access: event, call.
- Data: Entity ids as unsigned ints.
- Trust: verified in code (function bodies read). Caveats: Read from source only; not tested in game. What events the listener receives is not traced. Review note: Read AddId/RemoveId: matches (a vector of ids).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cEntityListener::AddId | 0x00af9ac0 | 0x00af9a40 | exact | src/game/SPGonzago/ContactProxy.cpp:699 |
| SP::cEntityListener::RemoveId | 0x00af9b00 | 0x00af9a80 | exact | src/game/SPGonzago/ContactProxy.cpp:705 |
| SP::cEntityListener::Destroy | 0x00af9ca0 | 0x00af9c20 | exact | src/game/SPGonzago/ContactProxy.cpp:753 |
| SP::cListenerHolder::Detach | 0x00af9aa0 | 0x00af9a20 | exact | src/game/SPGonzago/ContactProxy.cpp:693 |

**Planet ID allocation and packing**

- What the game does: PlanetObj::AllocID returns the next planet id from a counter and sets the high bit when a flag is passed. FUN_00ba6650 returns that high bit. FUN_00ba6440 masks an id to its low 24 bits, keeping 0xffffffff as is.
- What a mod could do: Understand the packed id format when reading planet or object ids from scripts.
- Luau API it suggests: `game.ids.pack(id, flag) ; game.ids.low24(id)`
- Value / difficulty: low / easy. Access: call.
- Data: High bit flag 0x80000000; low 24 bits id; sentinel 0xffffffff
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Helper use is clear from the code, but the caller's meaning of the flag was not checked. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| PlanetObj::AllocID | 0x00ba6630 | 0x00ba6780 | exact | src/game/SPGonzago/_at_00ba5650.cpp:56 |
| FUN_00ba6650 (high bit) | 0x00ba6650 | 0x00ba67a0 | exact | src/game/SPGonzago/_at_00ba5650.cpp:65 |
| FUN_00ba6440 (24-bit mask) | 0x00ba6440 | 0x00ba6590 | exact | src/game/SPGonzago/_at_00ba5650.cpp:46 |

**Orientation and geometry helpers**

- What the game does: Helpers build a quaternion or 3x3 matrix from a from/to direction pair, from a facing and up vector, or align a position to a canonical orientation; others find an orthogonal vector, orthonormalize a matrix, and test line, ray, box and cylinder intersections; plus distance, closest-point, tangent-to-sphere and angle helpers.
- What a mod could do: Orient placed objects to a surface normal or a direction; compute picks against a box or cylinder; compute angles in radians.
- Luau API it suggests: `game.math.quatFromDirections(from, to); game.math.rayHitsBox(origin, dir, box)`
- Value / difficulty: medium / easy. Access: call.
- Data: RwVector3, RwQuaternion, RwMatrix33 types
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Argument conventions (which vector is the from direction, radians) are read from names and signatures, not checked with tests. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::QuaternionFromDirections | 0x00698180 | 0x00698180 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:143 |
| SP::Matrix3FromDirections | 0x0069b1c0 | 0x0069b1c0 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:741 |
| SP::Matrix3FromFacingAndUp | 0x0069b440 | 0x0069b440 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:781 |
| SP::QuaternionFromFacingAndUp | 0x0069b600 | 0x0069b600 | exact | src/game/SPEngine/SPMathUtilities.cpp:795 |
| SP::PositionToCanonicalOrientation | 0x006983a0 | 0x006983a0 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:190 |
| SP::FindOrthoVector | 0x006985b0 | 0x006985b0 | exact | src/game/SPEngine/SPMathUtilities.cpp:229 |
| SP::OrthonormalizeMatrix | 0x00698650 | 0x00698650 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:253 |
| SP::LineIntersectsBox | 0x006989d0 | 0x006989d0 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:349 |
| SP::RayIntersectsCylinder | 0x00698fa0 | 0x00698fa0 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:412 |
| SP::DistanceToLine | 0x00698b30 | 0x00698b30 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:383 |
| SP::ClosestPointOnLine | 0x00698e00 | 0x00698e00 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:403 |
| SP::TangentToSphere | 0x00699800 | 0x00699800 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:461 |
| SP::AngleBetweenNormalizedVectors | 0x006994a0 | 0x006994a0 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:422 |
| SP::DifferenceBetweenAnglesRad | 0x00699730 | 0x00699730 | equivalent | src/game/SPEngine/SPMathUtilities.cpp:452 |

**Movable destructible ornament**

- What the game does: cMovableDestructibleOrnament is a derived ornament class with its own constructor and destructor. COrn::Ef30 is a helper keyed by an id.
- What a mod could do: Create a prop that the player can move and destroy, if the game exposes a spawn path for it.
- Luau API it suggests: no API was sketched in the findings
- Value / difficulty: low / hard. Access: call.
- Trust: not checked in this review (kept as first written). Caveats: Code read only, not tested in game. Little of the class behavior is in this batch. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cMovableDestructibleOrnament::cMovableDestructibleOrnament | 0x00c68e30 | 0x00c68fd0 | exact | src/game/SPGonzago/SPOrnament.cpp:1000 |
| COrn::Ef30 | 0x00c68f30 | 0x00c690d0 | exact | src/game/SPGonzago/SPOrnament.cpp:1022 |

**Interactive ornament lifetime and destruction**

- What the game does: SetLifetime clamps a number of seconds to a maximum (g_146cb48), converts it to a lifetime count, and sets a flag when it is above zero. If keepModel is 0 it marks the model to be removed and calls the model's Notify_16c with 1, otherwise it clears that flag. It sets the model's alpha to a constant. SetNextDestructedState sets the next state of the object when destroyed. Update runs each frame.
- What a mod could do: Spawn a temporary decoration or prop that disappears after N seconds, or make a destroyed ornament show a different state.
- Luau API it suggests: `game.ornaments.spawn(model, seconds) with auto-despawn`
- Value / difficulty: medium / easy. Access: write-field, call, event.
- Data: Lifetime field mLifetime_240 (ms, scaled by g_13ec5b4); flags at 0x238 (bit 2 = lifetime active, bit 4 = remove model); max seconds g_146cb48
- Trust: not checked in this review (kept as first written). Caveats: Code read only, not tested in game. Units of the scale factor g_13ec5b4 are not named in the source, so 'ms' is an inference. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cInteractiveOrnament::SetLifetime | 0x00c40830 | 0x00c40990 | equivalent | src/game/SPGonzago/SPOrnament.cpp:923 |
| SP::cInteractiveOrnament::Update | 0x00c408f0 | 0x00c40a50 | equivalent | src/game/SPGonzago/SPOrnament.cpp:946 |
| SP::cInteractiveOrnament::SetNextDestructedState | 0x00c40200 | 0x00c40360 | equivalent | src/game/SPGonzago/SPOrnament.cpp:809 |
| SP::cInteractiveOrnament::Write | 0x00c40270 | 0x00c403d0 | exact | src/game/SPGonzago/SPOrnament.cpp:834 |
| SP::cInteractiveOrnament::InitFromDefinition | 0x00c40ab0 | 0x00c40c10 | exact | match/slices/s00c40ab0/s00c40ab0.cpp |
| cInteractiveOrnament::LoadModel | 0x00c407d0 | 0x00c40930 | exact | src/game/SPGonzago/SPOrnament.cpp:904 |

**Totem pole segments and colors**

- What the game does: cTotemPole builds its model per segment (CreateModelForSegment), adds segments with a mode and color (TP_AddSegment), resizes its color vector, and runs PostDataLoad after data loads. SetLocalExtents sets the bounds. Read and Write save the segment list.
- What a mod could do: Build or recolor a totem pole in a script, or change its segment count.
- Luau API it suggests: `game.totemPole(p).addSegment(mode, color)`
- Value / difficulty: low / medium. Access: call, write-field.
- Data: Segment colors as cSPColorRGB vector
- Trust: not checked in this review (kept as first written). Caveats: Code read only, not tested in game. Segment mode meaning is not named. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTotemPole::CreateModelForSegment | 0x00c8d6c0 | 0x00c8d850 | exact | src/game/SPGonzago/SPOrnament.cpp:1092 |
| TP_AddSegment | 0x00c8dc10 | 0x00c8dda0 | equivalent | src/game/SPGonzago/SPOrnament.cpp:1192 |
| SP::cTotemPole::PostDataLoad | 0x00c8df10 | 0x00c8e0a0 | exact | src/game/SPGonzago/SPOrnament.cpp:1314 |
| SP::cTotemPole::SetLocalExtents | 0x00c8d460 | 0x00c8d5f0 | equivalent | src/game/SPGonzago/SPOrnament.cpp:1063 |
| SP::cTotemPole::Read | 0x00c8d3d0 | 0x00c8d560 | exact | match/synth/stream_read_scope_big_local.cpp |
| SP::cTotemPole::Write | 0x00c8d330 | 0x00c8d4c0 | exact | src/game/SPGonzago/SPOrnament.cpp:1039 |


### Interactions, timed state and AI

Behaviour call stacks, timed orders, stimuli and obstacles.

**Interaction objects: agents, targets and the notify loop**

- What the game does: An interaction holds slot vectors of agents (creatures) and targets (objects). AddAgent, AddTarget and SetTarget add them and attach the interaction to the target. HasAgent and HasTarget test membership. IsAgentDefault is true when an agent's state is 0 and its sleep timeout is 0. IsAgentActive is a predicate that filters agents by state. AgentBackFromInterruption returns an agent to work after an interruption. The interaction stack's NotifyAll loops over all interactions, sends each one the agents that match a filter, and calls a virtual on each.
- What a mod could do: List which creatures are using which object; detect when an agent is interrupted and returns; hook the notify loop to react to every interaction tick.
- Luau API it suggests: `interaction.agents(); ribosome.on('interaction.agent_back', fn(agent, flags))`
- Value / difficulty: medium / hard. Access: read-field, hook, event.
- Data: Agent state word and sleep timeout per agent in the interaction's agent map; interaction stack list.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Read from source only; not tested in game. The meaning of the agent state values and the flags passed to AgentBackFromInterruption is not traced. Threading is not checked.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cInteraction::AddAgent | 0x00abf640 | 0x00abf590 | exact | src/game/SPGonzago/Interaction.cpp:997 |
| SP::cInteraction::AddTarget | 0x00abf6a0 | 0x00abf5f0 | exact | src/game/SPGonzago/Interaction.cpp:1016 |
| SP::cInteraction::SetTarget | 0x00abed40 | 0x00abec90 | equivalent | src/game/SPGonzago/Interaction.cpp:742 |
| SP::cInteraction::HasAgent | 0x00abee20 | 0x00abed70 | equivalent | src/game/SPGonzago/Interaction.cpp:771 |
| SP::cInteraction::HasTarget | 0x00abeeb0 | 0x00abee00 | equivalent | src/game/SPGonzago/Interaction.cpp:786 |
| cInteraction::IsAgentDefault | 0x00abea40 | 0x00abe990 | exact | src/game/SPGonzago/Interaction.cpp:627 |
| IsAgentActive::evaluate | 0x00abea90 | 0x00abe9e0 | exact | src/game/SPGonzago/Interaction.cpp:637 |
| SP::cInteraction::AgentBackFromInterruption | 0x00abf240 | 0x00abf190 | exact | src/game/SPGonzago/Interaction.cpp:906 |
| cInteractionStack::NotifyAll | 0x00abfac0 | 0x00abfa10 | equivalent | src/game/SPGonzago/Interaction.cpp:1031 |
| SP::cInteractionTarget::~cInteractionTarget | 0x00ac0520 | 0x00ac0470 | exact | src/game/SPGonzago/InteractionTarget.cpp:154 |

**Start, sub-call and join interactions on an agent**

- What the game does: cInteractionAgent forwards CallInteraction and CallSubInteraction to the behavior manager (vtable slots 0x20 and 0x24), so an agent can start a named interaction on a target. JoinLiveInteraction adds the agent to an existing interaction. IsInteracting is true when the stack is non-empty, and GetActiveInteractionID and GetPrimaryInteractionID return the id of the top or bottom interaction (0 if none). SetEngaged swaps and returns a flag.
- What a mod could do: Make a creature start a custom interaction (for example a scripted greeting or attack) and check which interaction it is doing now.
- Luau API it suggests: `creature.interactions.start(interactionId, target) ; creature.interactions.active() ; creature.interactions.isBusy()`
- Value / difficulty: medium / hard. Access: call, read-field, write-field.
- Data: Behavior manager vtable slots 0x20 (CallInteraction), 0x24 (CallSubInteraction), 0x3c (remove agent). cInteraction::GetInteractionID returns the id used by ids in this API. Agent fields: mbEngaged, mbDisplayDebugInfo, interaction deques.
- Trust: verified in code (function bodies read). Caveats: Interaction ids are hashes and their names need mapping; start/join semantics beyond the stack are not read. Target type handling via cInteractionTarget not verified. Not tried in game. Review note: Read 00abf760 to 00abf890 region. CallInteraction/CallSubInteraction forward to behavior manager vtable v20/v24 with (interaction, agent, target, type), so a caller needs a cInteraction pointer, not an id: the finding "start by interactionId" is wrong. JoinLiveInteraction calls pInteraction->AddAgent(this). Active/Primary ID functions confirmed (0 if none); primary is the oldest interaction with no dependency. The stack is a deque named mDebugInteractionDeque. Difficulty raised to hard because an interaction object must be obtained first; value lowered to medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cInteractionAgent::CallInteraction | 0x00abf760 | 0x00abf6b0 | exact | src/game/SPGonzago/_at_00ab0000.cpp:71 |
| cInteractionAgent::CallSubInteraction | 0x00abf790 | 0x00abf6e0 | exact | src/game/SPGonzago/_at_00ab0000.cpp:77 |
| cInteractionAgent::JoinLiveInteraction | 0x00abf7c0 | 0x00abf710 | exact | src/game/SPGonzago/_at_00ab0000.cpp:83 |
| cInteractionAgent::GetActiveInteractionID | 0x00abf7e0 | 0x00abf730 | exact | src/game/SPGonzago/_at_00ab0000.cpp:89 |
| cInteractionAgent::GetPrimaryInteractionID | 0x00abf800 | 0x00abf750 | exact | src/game/SPGonzago/_at_00ab0000.cpp:98 |
| cInteractionAgent::IsInteracting | 0x00abf820 | 0x00abf770 | exact | src/game/SPGonzago/_at_00ab0000.cpp:107 |
| cInteractionAgent::SetEngaged | 0x00abf850 | 0x00abf7a0 | exact | src/game/SPGonzago/_at_00ab0000.cpp:113 |
| cInteractionAgent::GetPrimaryInteraction | 0x00abf890 | 0x00abf7e0 | exact | src/game/SPGonzago/_at_00ab0000.cpp:145 |
| cInteractionAgent::GetActiveInteraction | 0x00abfbb0 | 0x00abfb00 | exact | src/game/SPGonzago/_at_00ab0000.cpp:248 |
| cInteractionAgent::GetNumStackedInteractions | 0x00abf860 | 0x00abf7b0 | exact | src/game/SPGonzago/_at_00ab0000.cpp:121 |

**Pop an interaction and resume the one below it**

- What the game does: cInteractionStack::Remove pops the given interaction only if it is on top. It calls the popped interaction's hook (v04), pops it, then resumes the new top by writing mVarMap[this].mState = 0 and calling its v38 resume hook.
- What a mod could do: Interrupt and resume creature behaviour from a mod, or know when an interaction has been finished.
- Luau API it suggests: `ribosome.on('interaction.popped', fn)`
- Value / difficulty: medium / hard. Access: hook, write-field.
- Data: Interaction variable map mVarMap keyed by the stack address, state field mState.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Virtual slot meanings (v04, v38) are guessed from call sites. Equivalent status, not byte-exact. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cInteractionStack::Remove | 0x00ac00a0 | 0x00abfff0 | equivalent | src/game/SPGonzago/_at_00ac0000.cpp:963 |

**Timed state entries and stimuli that expire**

- What the game does: State1c and State44 hold timed entries with a duration, an id, an object reference and an optional action callback. Update subtracts dt and releases entries when their duration runs out. Stimuli::UpdateStimuli does the same for eight stimulus slots, clearing the id and mask bits when a slot expires.
- What a mod could do: Apply and track temporary states (buffs, stuns, alerts) with a known duration, or read which stimuli are active.
- Luau API it suggests: `game.state.add(obj, id, seconds) ; game.stimuli.active()`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Data: Stimulus slot count 8; duration float per entry; mask words mMask0 and mMask1
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: What the stimulus ids mean is not named here. Owners of these tables were not traced.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| State1c::Update | 0x00bc9cc0 | 0x00bc9e30 | exact | src/game/SPGonzago/_at_00bc0000.cpp:5830 |
| State1c::Add | 0x00bc9d40 | 0x00bc9eb0 | exact | src/game/SPGonzago/_at_00bc0000.cpp:5861 |
| Stimuli::UpdateStimuli | 0x00bc9980 | 0x00bc9af0 | exact | src/game/SPGonzago/_at_00bc0000.cpp:5693 |
| State44::SetupAction | 0x00bc9e30 | 0x00bc9fa0 | exact | src/game/SPGonzago/_at_00bc0000.cpp:5920 |
| State44::ClearAll | 0x00bc9fe0 | 0x00bca150 | exact | src/game/SPGonzago/_at_00bc0000.cpp:5981 |

**Timed agent order queue with eight slots**

- What the game does: cAgentOrderManager holds up to eight active orders, each with a template, a timer and an optional callback. Activate picks a free slot or the one with the smallest time left, deactivates the old order and copies the template in. Tick subtracts the frame time from each active timer, calls the callback, and deactivates orders whose timer runs out or whose callback returns false. PushBack, FirstPending and FindSlot give access to the queue.
- What a mod could do: Add timed orders for AI or scripted behaviour, read pending orders, or cancel one when its condition changes.
- Luau API it suggests: `game.orders.add(template, seconds, callback) ; game.orders.list()`
- Value / difficulty: medium / hard. Access: call, hook, read-field.
- Data: Slot stride 0x44; slot mask in the manager; order fields at +0x18 (handle) and +0x38 (callback)
- Trust: verified in code (function bodies read). Caveats: Equivalent, not exact, for Activate and Tick. The callback signature (self, dt) is read from code. Review note: Read Tick, Activate, FirstPending. Corrected: in Tick the slot stride is 0x44, handle is u16 at slot+0x20, time-left float at +0x2c, callback at +0x38 (callback is bool(*)(slotBase, dt)); the earlier +0x18 handle offset does not match the body. Tick order: subtract dt, deactivate if time < 0, otherwise call callback and deactivate when it returns false. Activate copies from an existing template table mTemplates[type][index], so a script cannot invent templates; callers pass type and index. Value lowered: it is an internal AI order queue, no evidence it is what creature AI uses.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cAgentOrderManager::Activate | 0x00bca810 | 0x00bca980 | equivalent | src/game/SPGonzago/_at_00bc0000.cpp:6324 |
| cAgentOrderManager::Tick | 0x00bca350 | 0x00bca4c0 | equivalent | src/game/SPGonzago/_at_00bc0000.cpp:6138 |
| cAgentOrderManager::PushBack | 0x00bcaf70 | 0x00bcb0e0 | exact | src/game/SPGonzago/_at_00bc0000.cpp:6687 |
| cAgentOrderManager::DeactivateSlot | 0x00bca040 | 0x00bca1b0 | equivalent | src/game/SPGonzago/_at_00bc0000.cpp:6010 |
| cAgentOrderManager::FirstPending | 0x00bca2c0 | 0x00bca430 | exact | src/game/SPGonzago/_at_00bc0000.cpp:6127 |

**Obstacle records and ordering for pathing**

- What the game does: cObstacle Reset0, Reset1 and SetFlag clear and set the state of an obstacle record. ObstacleMgr::Lookup finds an obstacle by key. SortObstacleHeap orders obstacle points by a position, used for avoidance.
- What a mod could do: Add or inspect obstacles that creatures avoid, for scripted blockers.
- Luau API it suggests: `ribosome.ai.addObstacle(x, y, z, radius) (later)`
- Value / difficulty: low / hard. Access: call, write-field.
- Data: obstacle flag set via SetFlag(bool)
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Only the signatures and short bodies were read; the avoidance logic that uses these was not traced. Not tried in the game. Review note: Judged from the first-pass text and function names; not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cObstacle::Reset0 | 0x00b73bc0 | 0x00b73cd0 | exact | src/game/SPGonzago/_at_00b70000.cpp:3629 |
| cObstacle::Reset1 | 0x00b73cd0 | 0x00b73de0 | equivalent | src/game/SPGonzago/_at_00b70000.cpp:3651 |
| cObstacle::SetFlag | 0x00b73de0 | 0x00b73ef0 | equivalent | src/game/SPGonzago/_at_00b70000.cpp:3672 |
| ObstacleMgr::Lookup | 0x00b74f40 | 0x00b75090 | exact | src/game/SPGonzago/_at_00b70000.cpp:4245 |

**Behavior-tree stimuli: set, clear, reset**

- What the game does: Stimuli are behavior-tree inputs held in 8 slots per stimuli set. Each slot has two uint32 values (id and mask, stored as 'a' and 'b'), a float (named duration, passed as 'c'), and a ref-counted target object. SetStimulus ORs a and b into the set's two running masks and fills the slot, then calls a global callback if set. ClearStimulus removes the slot's bits from the masks and zeroes the slot and releases the target. ResetStimuli clears all 8 slots. Add picks a matching or empty or lowest-value slot.
- What a mod could do: Inject a stimulus into a creature or character AI (for example a fear or hunger signal), or clear a stimulus to change a creature's behavior.
- Luau API it suggests: `game.ai.stimulus.add(creature, type_a, type_b, value, duration); game.ai.stimulus.clear(creature, type_a, type_b)`
- Value / difficulty: medium / hard. Access: call, write-field, read-field.
- Data: Stimulus fields: type pair (a, b), float value, object pointer, duration.
- Trust: verified in code (function bodies read). Caveats: Checked SetStimulus, ClearStimulus, ResetStimuli (8 slots, mask OR/AND-NOT). The two ids are used as bitmasks (ORed into mMask0/mMask1), so they are not plain hash ids. Meanings of the bits are not in these files, and where the Stimuli set lives inside a creature is not shown. Not tried in game. Review note: Read the code: matches, but ids are bit masks and the slot count is 8; api_sketch needs a way to find the creature's Stimuli object, which is unknown. Value lowered to medium, difficulty to hard.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Stimuli::SetStimulus | 0x00bc9700 | 0x00bc9870 | exact | src/game/SPGonzago/SPBehaviorTreeHelpers.cpp:24 |
| Stimuli::ClearStimulus | 0x00bc9770 | 0x00bc98e0 | exact | src/game/SPGonzago/SPBehaviorTreeHelpers.cpp:46 |
| Stimuli::ResetStimuli | 0x00bc97b0 | 0x00bc9920 | exact | src/game/SPGonzago/SPBehaviorTreeHelpers.cpp:66 |
| Stimuli::Add | 0x00bc97f0 | 0x00bc9960 | exact | src/game/SPGonzago/SPBehaviorTreeHelpers.cpp:86 |
| nSPBehaviorTree::behavior_stimuli::ClearAll | 0x00bc98f0 | 0x00bc9a60 | equivalent | src/game/SPGonzago/SPBehaviorTreeHelpers.cpp:133 |
| nSPBehaviorTree::behavior_stimuli::GetAny | 0x00d997e0 | 0x00d99740 | exact | src/game/SPGonzago/SPBehaviorTreeHelpers.cpp:160 |

**Message listener registration**

- What the game does: cMessageListener::Register gets the messaging server, stores the owner and an id table (gMessageIds, eight entries), and walks the table to subscribe the listener to each message id at its offset.
- What a mod could do: Shows where game messages are subscribed; a mod wanting to listen to a new message would need a similar subscription.
- Luau API it suggests: `ribosome.messages.subscribe(id, fn)`
- Value / difficulty: medium / hard. Access: message.
- Data: gMessageIds table with 8 entries; EA messaging server
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: The eight message ids in gMessageIds were not listed. Not tried in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cMessageListener::Register | 0x00b72370 | 0x00b72480 | exact | src/game/SPGonzago/_at_00b70000.cpp:3088 |

**Property-change listener fan-out**

- What the game does: PropChangeNotifier::Notify compares a property list's modification counts, including the parent list's. If the combined version has changed, it stores the new version and calls OnPropertiesLoaded on every registered listener. Returns whether anything changed.
- What a mod could do: Reload a mod's tuning when the game's properties change, or hook a property list reload.
- Luau API it suggests: `ribosome.on('properties.loaded', fn)`
- Value / difficulty: medium / medium. Access: event, hook.
- Data: Modification counter on the property list and its parent.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Dev name in the batch file is for a different function; the body is the notifier. Not tried in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| eastl::copy_impl<0,std::random_access_iterator_tag>::do_copy<cSPColorRGB *,cSPColorRGB *> | 0x006237d0 | 0x00623800 | exact | src/game/SPGonzago/SPProcLevelGen.cpp:30 |

**Message listener set**

- What the game does: cListenerSet keeps a set of 32-bit keys (listener IDs). contains checks membership, insertKey adds one, and HandleMessage takes a message. It is the set of listeners the engine checks when a message is posted.
- What a mod could do: Check whether a given listener is registered, or hook HandleMessage to see messages posted to a set of listeners.
- Luau API it suggests: `game.messages.isListening(key) ; game.messages.onPost(fn)`
- Value / difficulty: medium / medium. Access: call, hook, message.
- Data: Set of uint32 keys (eastl hashtable).
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: HandleMessage and insertKey are declared but their bodies are not in this batch's rows. The keys' meanings are not known from this file alone.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cListenerSet::contains | 0x00613860 | 0x00613b90 | exact | src/game/SPEngine/_at_00613240.cpp:349 |


### Cinematics, photos, play mode and movies

Cinematics, photo taking, the Play mode screens and on-foot mode.

**Cinematic key input and skip**

- What the game does: cGameCinematicsAppMode::OnKeyDown: key 0x4d ('M') with value 2 sends message 0x2b7a0311 to the state manager; key 0x1b (Esc) with value 0 calls the simulation's goExit and a persistence-manager routine, ending the cinematic. HandleSimulationUpdate steps triggers and the minimap.
- What a mod could do: Add a custom skip key or hook keypresses during scenes.
- Luau API it suggests: `game.hotkeys.onKey(fn) (already exists) scoped to cinematic mode`
- Value / difficulty: low / easy. Access: hook, event.
- Trust: verified in code (function bodies read). Review note: Corrected the description; the original only said it handles keys. The original claim of a custom skip key is unsupported. Value stays low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGameCinematicsAppMode::OnKeyDown | 0x00eb2370 | 0x00eb2340 | exact | src/game/SPGonzago/SPGameCinematics.cpp:120 |

**Cinematic manager command vocabulary and queue clear**

- What the game does: cCinematicManager holds a table of 33 command-name strings (letterbox, startCamera, pathCamera, stopCamera, text, textUpper, textFromCode, scrollingText, startEffect, stopEffect, sendMessage, stateDuration, wait, nextState, nextStateIf, pauseGame, unpauseGame, letAIRun, startSound, stopSound, mixEvent, showTimeline, disableEscExit, enableEscExit, setExitState, disableDuringDemo, preserveCinematicCamView, showUI, clearAreaAroundObject, blackScreen, alphaObstacles, stopCinematic, switchToExitState) and command classes registered by InitCinematicActions (0xad6f40). The only function covered here is SetEnabled, which when set to false drains the action queue, calling RemoveAction for each queued item.
- What a mod could do: Write new cinematics or custom cutscene steps by sending verbs; react to a cinematic starting or ending; pause the game or letterbox the screen for a mod scene.
- Luau API it suggests: `game.cinematic.setEnabled(false) (cancels queued cinematic actions); a verb enqueue is not supported by anything read here`
- Value / difficulty: medium / hard. Access: call, message, event.
- Data: Verb strings at _at_00ade8b0.cpp lines 64-96 (for example kStartCamera="startCamera", kSendMessage="sendMessage", kPauseGame="pauseGame", kBlackScreen="blackScreen"). Queue is CinematicQueue with 32-entry blocks.
- Trust: verified in code (function bodies read). Caveats: Only SetEnabled was verified in code. The verb dispatcher and how a cinematic script is parsed were not read, so sending verbs from a mod is speculation. Not tried in game. Review note: Checked SetEnabled and the verb list. The original value high and the enqueue sketch had no support in the code read; lowered to medium/hard and removed the enqueue claim.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCinematicManager::SetEnabled | 0x00adf390 | 0x00adf310 | exact | src/game/SPGonzago/_at_00ade8b0.cpp:433 |

**Stop current cinematic and switch to exit state**

- What the game does: Sim::goStop and Sim::goExit each ask a state object (through a vtable call, slot 0x38) for a state id named stopCurrentCinematic or switchToExitState, store the result, and set two flags so the state machine picks it up on the next update.
- What a mod could do: Force a cutscene to end early; send the game to an exit state after a mod sequence.
- Luau API it suggests: `game.sim.stopCinematic() ; game.sim.exitToState()`
- Value / difficulty: low / medium. Access: call, message.
- Data: Strings S_stopCurrent="stopCurrentCinematic" (0x0145b338) and S_switchExit="switchToExitState" (0x0145b004). Sim fields f140 (state object), f150 (result), f15d and f3d (flags).
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: Who owns the Sim object and when the flags are consumed is not confirmed from this batch. Not tried in game. Review note: Judged from names; value lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Sim::goStop | 0x00ad7dc0 | 0x00ad7d40 | exact | src/game/SPGonzago/_at_00ad79d0.cpp:184 |
| Sim::goExit | 0x00ad7df0 | 0x00ad7d70 | exact | src/game/SPGonzago/_at_00ad79d0.cpp:195 |

**Photo browser and send-as-postcard**

- What the game does: The photo browser pages through saved photos (NextPage, PrevPhoto) and handles its buttons (HandleButton). SendPhoto and SendEmailInfoToServer prepare a photo to send to a friend: the email fields and the image go into a multipart post (see the Pollen snapshot upload). CloseSendPhotoWindow and ShowErrorDialog manage the send UI. WriteImageAsync runs the image write on a background job.
- What a mod could do: Read the list of saved photos, send or export photos from a mod, or hook the send flow.
- Luau API it suggests: `game.photos.list() / ribosome.on('photo.sent', fn)`
- Value / difficulty: low / medium. Access: call, hook, read-field.
- Data: Postcard fields locale, myEmail, destEmail, msgTxt and image name postcard.tmp (see Pollen snapshot upload in SPPollinatorTransactions.cpp:4313)
- Trust: not checked in this review (kept as first written). Caveats: The email/postcard path depends on the Pollen server, which is no longer reachable. Partial functions are reconstructions. Not tested in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModeSubModePhoto::HandleButton | 0x006404f0 | 0x006404e0 | equivalent | src/game/SPEditors/SPSubModePhoto.cpp:1106 |
| SP::cSPPlayModeSubModePhoto::SendPhoto | 0x0063fd20 | 0x0063fd10 | exact | src/game/SPEditors/SPSubModePhoto.cpp:1088 |
| SP::cSPPlayModeSubModePhoto::SendEmailInfoToServer | 0x0063fa40 | 0x0063fa30 | complete-not-exact | src/game/SPEditors/SPSubModePhoto.cpp:1084 |
| SP::cSPPlayModeSubModePhoto::HandleMessage | 0x0063fda0 | 0x0063fd90 | partial | src/game/SPEditors/SPSubModePhoto.cpp:1102 |
| SP::cSPPlayModeSubModePhoto::WriteImageAsync | 0x00640fa0 | 0x00640f90 | equivalent | src/game/SPEditors/SPSubModePhoto.cpp:1346 |
| SP::cSPPlayModeSubModePhoto::CloseSendPhotoWindow | 0x0063ec10 | 0x0063ec10 | exact | src/game/SPEditors/SPSubModePhoto.cpp:852 |
| SP::cSPPlayModeSubModePhoto::ShowErrorDialog | 0x0063eb30 | 0x0063eb30 | exact | src/game/SPEditors/SPSubModePhoto.cpp:822 |

**Photo capture, save and camera flash**

- What the game does: SavePhoto asks the ID generator for a new photo key (one of two type IDs, chosen by a state check), builds a photo message with a 640-pixel width (0x280), sets a file name from the play-mode name (characters '!' and '@' become '_'), and dispatches it to the message dispatcher. A pending-write counter tracks writes. StartCameraFlash plays the flash effect, and HandleKey maps a key to the take-picture action. PostScreenShotSetup prepares the capture and CaptureImageDone finishes it.
- What a mod could do: Get a callback when a photo is taken or saved, change the default photo width, rename photos, or trigger a capture from code.
- Luau API it suggests: `ribosome.on('photo.saved', fn(photoId, name)) / game.play.takePhoto() / ribosome.setPhotoWidth(n)`
- Value / difficulty: medium / medium. Access: event, hook, call, read-field.
- Data: Photo key type IDs 0x46194d0 and 0x65ea4ec (chosen by W628940 check); photo message type 0x3eaed50; width 0x280; file name separators '!' and '@'; flash timing in Update; ID generator IDGenerator_0067de60
- Trust: not checked in this review (kept as first written). Caveats: WritePhotoWithComment is partial. The width and type values are read from one function and not checked against the file format. Not tested in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModeSubModePhoto::CaptureScreenshot | 0x0063f420 | 0x0063f410 | exact | src/game/SPEditors/SPSubModePhoto.cpp:1020 |
| SP::cSPPlayModeSubModePhoto::PostScreenShotSetup | 0x0063f5c0 | 0x0063f5b0 | exact | src/game/SPEditors/SPSubModePhoto.cpp:1052 |
| SP::cSPPlayModeSubModePhoto::CaptureImageDone | 0x006411b0 | 0x006411a0 | exact | src/game/SPEditors/SPSubModePhoto.cpp:1350 |
| SP::cSPPlayModeSubModePhoto::StartCameraFlash | 0x0063ef70 | 0x0063ef80 | exact | src/game/SPEditors/SPSubModePhoto.cpp:950 |
| SP::cSPPlayModeSubModePhoto::OnKeyDown | 0x0063ef30 | 0x0063ef40 | exact | src/game/SPEditors/SPSubModePhoto.cpp:937 |
| SP::cSPPlayModeSubModePhoto::Update | 0x0063e880 | 0x0063e880 | exact | src/game/SPEditors/SPSubModePhoto.cpp:759 |
| SP::cSPPlayModeSubModePhoto::IsPhotosWriting | 0x0063eb90 | 0x0063eb90 | exact | src/game/SPEditors/SPSubModePhoto.cpp:839 |
| SP::cSPPlayModeSubModePhoto::WritePhotoWithComment | 0x0063f740 | 0x0063f730 | partial | src/game/SPEditors/SPSubModePhoto.cpp:1080 |

**Photo and play-mode UI actions**

- What the game does: FlashPhotoIcon in the play mode photo sub-mode flashes the photo icon when a photo is taken. Play-mode helpers also reset flags and refresh UI (for example clearing a flag at +81 in SPPlayMode).
- What a mod could do: React to a photo being taken; flash UI from a script.
- Luau API it suggests: `ribosome.on('playmode.photo', fn)`
- Value / difficulty: low / easy. Access: hook, call.
- Data: Photo flag at offset 81 of play mode (FUN_00628890 clears it).
- Trust: not checked in this review (kept as first written). Caveats: Read from source only; not tried in the game. Photo event hook point is inferred from the function name. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModeSubModePhoto::FlashPhotoIcon | 0x0063ece0 | 0x0063ece0 | exact | src/game/SPEditors/SmallFunctions.cpp:793 |

**Dance sub-mode**

- What the game does: cSPPlayModeSubModeDance has a constructor at 0063b5a0 in the play-mode dance area. The play-mode token translator is constructed at 006345b0.
- What a mod could do: Look at how play-mode dance is set up before adding a custom dance or sub-mode.
- Luau API it suggests: no API was sketched in the findings
- Value / difficulty: low / hard. Access: call.
- Trust: not checked in this review (kept as first written). Caveats: Constructors only. Dance logic is not in this batch. Not tried in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPPlayModeSubModeDance::cSPPlayModeSubModeDance | 0x0063b5a0 | 0x0063b590 | exact | src/game/SPEditors/_at_00630000.cpp:161 |
| cPlayModeTokenTranslator::cPlayModeTokenTranslator | 0x006345b0 | 0x006345a0 | exact | src/game/SPEditors/_at_00630000.cpp:133 |

**Link message handler and XHTML appearance**

- What the game does: HandleLinkMessage handles link messages from XHTML windows (the Pollen-style browser), and cXHTMLControlAppearance::Apply and SetGlobalAppearance apply the shared appearance to controls.
- What a mod could do: React when the user clicks a link in an in-game web panel, or restyle the panel appearance.
- Luau API it suggests: `ribosome.on('ui.link.clicked', fn)`
- Value / difficulty: low / easy. Access: hook.
- Trust: not checked in this review (kept as first written). Caveats: Body of the link handler not read. Not tried in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| HandleLinkMessage | 0x00622f40 | 0x00622f70 | exact | src/game/SPEditors/_at_00620000.cpp:631 |
| cXHTMLControlAppearance::Apply | 0x00621bf0 | 0x00621c20 | exact | src/game/SPEditors/_at_00620000.cpp:601 |
| SetGlobalAppearance | 0x00621c80 | 0x00621cb0 | exact | src/game/SPEditors/_at_00620000.cpp:611 |

**Photo browser send window visibility**

- What the game does: cSPPlayModePhotoBrowser::IsSendPhotoWinVisible looks up the send-photo window by id and returns whether it is visible.
- What a mod could do: Know when the send-photo dialog is open, for example to pause a mod's own behaviour while the user is sending a photo.
- Luau API it suggests: `ui.photo.sendWindowVisible()`
- Value / difficulty: low / easy. Access: read-field.
- Data: window id 0x3f67620
- Trust: not checked in this review (kept as first written). Caveats: Read-only. Not tried in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPPlayModePhotoBrowser::IsSendPhotoWinVisible | 0x0062fd60 | 0x0062fd90 | exact | src/game/SPEditors/_at_00620000.cpp:1018 |

**Movie recording state and status text in Play mode**

- What the game does: The movie submode shows a recording indicator (blinking toggle), sets status text for the recording, posts a recording-done message when a recording ends, and runs a state machine from the button handler and message handler (states set through mState, for example 0 to idle, 8 for not-logged-in).
- What a mod could do: Know when a movie recording starts and stops, read the state, or show a custom status line.
- Luau API it suggests: `ribosome.on('movie.recordingDone', fn) / ribosome.on('movie.stateChanged', fn(state))`
- Value / difficulty: medium / medium. Access: message, event, read-field, hook.
- Data: Button IDs 0x5107b17, 0x5107b19, 0x5107b1a (dialog results); message IDs 0x5493aeb, 0x44db12e, 0x55e5212, 0x5b96086, 0x55e8be4, 0x5b98f52, 0x5d2c5c0, 0x5bd6378, 0x5dd52c7, 0x62ff413 seen in the message handler; mState values
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: Message ID meanings are not named in source; state numbers are inferred from assignments. Update is taken from a match slice file. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModeSubModeMovie::ShowRecordingIndicator | 0x0063b760 | 0x0063b750 | exact | src/game/SPEditors/SPSubModeMovie.cpp:2542 |
| SP::cSPPlayModeSubModeMovie::ToggleRecordingIndicator | 0x0063d910 | 0x0063d910 | exact | src/game/SPEditors/SPSubModeMovie.cpp:3333 |
| SP::cSPPlayModeSubModeMovie::SetRecordingMsg | 0x0063c590 | 0x0063c580 | exact | src/game/SPEditors/SPSubModeMovie.cpp:2848 |
| SP::cSPPlayModeSubModeMovie::PostRecordingDone | 0x00f05ee0 | 0x00f05dc0 | exact | src/game/SPEditors/SPSubModeMovie.cpp:4338 |
| SP::cSPPlayModeSubModeMovie::Update | 0x00f067b0 | 0x00f06690 | exact | match/slices/s00f05ee0/s00f05ee0.cpp |
| SP::cSPPlayModeSubModeMovie::HandleMessage | 0x0063d2f0 | 0x0063d2f0 | exact | src/game/SPEditors/SPSubModeMovie.cpp:3117 |
| SP::cSPPlayModeSubModeMovie::HandleButton | 0x0063e100 | 0x0063e100 | exact | src/game/SPEditors/SPSubModeMovie.cpp:3517 |

**Casual creature path grid**

- What the game does: cSPCasual_Path builds a 64 by 64 grid of path nodes. BlockCircle marks nodes inside a circle as blocked or passable. StartPath begins a path only if one was found, and GetNextPathPoint returns the next point and whether the goal has been reached.
- What a mod could do: Block or open areas of the casual creature walking grid, for example to keep creatures out of a region or to route them around an obstacle added by a mod.
- Luau API it suggests: `game.playmode.path.blockCircle(x, y, radius, blocked)`
- Value / difficulty: medium / medium. Access: call.
- Data: grid size 64 by 64; node passable values 1 (blocked) and 2 (passable)
- Trust: verified in code (function bodies read). Caveats: Grid resolution and origin are from the code, not verified in game. Not tried in game. Review note: Read BlockCircle: marks 64x64 grid, 1 blocked / 2 passable. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPCasual_Path::BlockCircle | 0x0062dce0 | 0x0062dd10 | equivalent | src/game/SPEditors/_at_00620000.cpp:949 |
| cSPCasual_Path::StartPath | 0x0062dbf0 | 0x0062dc20 | exact | src/game/SPEditors/_at_00620000.cpp:941 |
| cSPCasual_Path::GetNextPathPoint | 0x0062de30 | 0x0062de60 | equivalent | src/game/SPEditors/_at_00620000.cpp:979 |
| GridTable::Build | 0x0062d8a0 | 0x0062d8d0 | exact | src/game/SPEditors/_at_00620000.cpp:889 |

**On-foot mode: enter and leave the UFO, beaming, and the plant cache**

- What the game does: InitForGame and ShutdownForGame set up and tear down the on-foot mode. GetInUFO and GetOutOfUFO switch between the UFO and walking. UpdateBeaming runs the beam-in and beam-out. SetHighLODPlant, ClearOldestPlant and RemoveHighLODPlant keep a cache of detailed plants, dropping the oldest when full.
- What a mod could do: React when the player gets out of the UFO; change the beam effect; raise or lower the detailed-plant cache.
- Luau API it suggests: `ribosome.on('walk.enter', fn); ribosome.on('walk.exit', fn)`
- Value / difficulty: medium / medium. Access: hook, event, call.
- Trust: not checked in this review (kept as first written). Caveats: Source only. OnTick is partial. Not tested in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorWalkAround::InitForGame | 0x01015f50 | 0x01015df0 | exact | match/slices/s010154f0/s010154f0.cpp |
| SP::cSPSimulatorWalkAround::ShutdownForGame | 0x010168c0 | 0x01016760 | exact | src/game/SPGonzago/SPSimulatorWalkAround.cpp:326 |
| SP::cSPSimulatorWalkAround::GetInUFO | 0x01016950 | 0x010167f0 | exact | src/game/SPGonzago/SPSimulatorWalkAround.cpp:359 |
| SP::cSPSimulatorWalkAround::GetOutOfUFO | 0x01016070 | 0x01015f10 | equivalent | - |
| SP::cSPSimulatorWalkAround::UpdateBeaming | 0x01016ad0 | 0x01016970 | equivalent | src/game/SPGonzago/SPSimulatorWalkAround.cpp:416 |
| SP::cSPSimulatorWalkAround::SetHighLODPlant | 0x010166c0 | 0x01016560 | equivalent | src/game/SPGonzago/SPSimulatorWalkAround.cpp:265 |
| SP::cSPSimulatorWalkAround::ClearOldestPlant | 0x01016630 | 0x010164d0 | equivalent | src/game/SPGonzago/SPSimulatorWalkAround.cpp:237 |
| SP::cSPSimulatorWalkAround::RemoveHighLODPlant | 0x01016540 | 0x010163e0 | exact | src/game/SPGonzago/SPSimulatorWalkAround.cpp:192 |
| SP::cSPSimulatorWalkAround::OnTick | 0x01016e50 | 0x01016cf0 | partial | src/game/SPGonzago/SPSimulatorWalkAround.cpp:521 |


### Graphics, post-processing and the device

Screen filters, clouds, time-of-day values and device events.

**Screen filter chain: colourise, strength, custom material passes**

- What the game does: cFilterChain runs a list of screen-space filters over the frame: a colourise pass, a strength pass, and a custom-material pass. ApplyFilters walks a FilterDesc array; each element names a destination and source texture keys, and dispatches to the filter object. RenderFilter drives a single filter by mode.
- What a mod could do: Add a screen effect (tint, vignette, strength boost, custom shader pass) for a mood, a damage flash, or a mini-game, by adding a filter description or a material to the chain.
- Luau API it suggests: `render.addScreenFilter{material=matKey, dest=..., src=...} ; ribosome.on('render.frame', fn)`
- Value / difficulty: medium / hard. Access: hook, call, write-field.
- Data: FilterDesc / FilterElem: mDest, mSourceLo, mSourceHi, plus a filter index in p5. Keys are 64-bit resource keys.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: The filter description layout and the meaning of the mode values are only partly mapped. Dispatch goes through vtable slots that are not all named. Needs a test in game before exposing.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cFilterChain::ApplyColorizeFilter | 0x006f71f0 | 0x006f7260 | equivalent | src/game/SPEngine/SPGraphicsFilterChain.cpp:1134 |
| SP::cFilterChain::ApplyStrengthFilter | 0x006f7f70 | 0x006f8000 | exact | src/game/SPEngine/SPGraphicsFilterChain.cpp:1266 |
| SP::cFilterChain::ApplyCustomMaterialFilter | 0x006f79a0 | 0x006f7a10 | equivalent | src/game/SPEngine/SPGraphicsFilterChain.cpp:1213 |
| SP::cFilterChain::RenderFrameBufferEffectsLayer | 0x006f8380 | 0x006f8410 | exact | src/game/SPEngine/SPGraphicsFilterChain.cpp:1291 |
| SP::cFilterChain::RenderFilter | 0x006f54a0 | 0x006f5510 | equivalent | src/game/SPEngine/SPGraphicsFilterChain.cpp:823 |

**Time-of-day, camera motion and camera height values**

- What the game does: cFilterChain computes three per-frame values from the camera and light position: a normalised time-of-day (from the angle between the camera direction and the sun), a camera-motion factor (how much the camera moved, with a clamped falloff), and camera height (distance of the camera from the origin).
- What a mod could do: Read a 0..1 time-of-day, how fast the camera is moving, or camera height to drive HUD, audio or effect logic, or to drive custom post-process settings.
- Luau API it suggests: `local t = render.timeOfDay(); local m = render.cameraMotion(); local h = render.cameraHeight()`
- Value / difficulty: medium / easy. Access: call, read-field.
- Data: Camera_FetchPositions supplies camera position and light vector. GetCameraMotion keeps state (mPrevCamPos, mPrevCamMotion) and writes it each call.
- Trust: marked verified in the review file without a code or name-only grade; source read only, not tried in the game. Caveats: GetCameraMotion mutates its previous-position state, so calling it from mod code will change the game's value for that frame. Read-only variants would be needed. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cFilterChain::GetTimeOfDayNormalized | 0x006f4580 | 0x006f45f0 | equivalent | src/game/SPEngine/SPGraphicsFilterChain.cpp:763 |
| SP::cFilterChain::GetCameraMotion | 0x006f46f0 | 0x006f4760 | equivalent | src/game/SPEngine/SPGraphicsFilterChain.cpp:779 |
| SP::cFilterChain::GetCameraHeight | 0x006f4930 | 0x006f49a0 | equivalent | src/game/SPEngine/SPGraphicsFilterChain.cpp:815 |

**Global cloud parameter table**

- What the game does: SetCloudGlobal (0x00f58230) writes one int into a global table (DAT_015b0c00) by index. This is the cloud parameter store; the readers are in other batches.
- What a mod could do: Change cloud parameters at runtime (density or tint, once the index meanings are known), for sky mods.
- Luau API it suggests: `game.sky.setCloud(index, value)`
- Value / difficulty: low / easy. Access: write-field, call.
- Data: DAT_015b0c00 (int array, index meaning unknown).
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: The index meanings are not identified in this batch, so a mod cannot yet choose which index to set. Needs testing in game. Review note: Index meanings unknown (as the finding says), so unusable. Not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SetCloudGlobal | 0x00f58230 | 0x00f58200 | exact | src/game/SPEngine/_at_00f57590_b.cpp:72 |

**Device lost, release and init events**

- What the game does: The renderer posts three message-server events: 0x44edd9a when the device is lost (DeviceLost), 0x44edd9b when it is released (DeviceRelease, which also frees the device global), and 0x44edd9c when the paint system is initialised (PaintSystemInit). Other code can react to these.
- What a mod could do: Rebuild a custom overlay or texture after a display mode change or a device reset, instead of crashing on a lost device.
- Luau API it suggests: `ribosome.on('render.deviceLost', fn); ribosome.on('render.deviceReset', fn)`
- Value / difficulty: medium / easy. Access: message, event.
- Data: Message ids 0x44edd9a, 0x44edd9b, 0x44edd9c, posted with two zero arguments.
- Trust: verified in code (function bodies read). Caveats: Message ids are from the decompiled post calls; the names given are inferred from the function names. Ribosome's D3D hook may already see the device loss directly. Not tried in game. Review note: Read DeviceLost/DeviceRelease: Post 0x44edd9a / 0x44edd9b. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| DeviceLost | 0x0075d930 | 0x0075d9b0 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:589 |
| `anonymous namespace'::DeviceRelease | 0x0075d950 | 0x0075d9d0 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:595 |
| PaintSystemInit | 0x0075d990 | 0x0075da10 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:606 |


### Weapons and projectiles

Views and classification of weapons.

**Per-frame updates for projectile and area views**

- What the game does: cCulturalProjectileView::HandleSimulationUpdate (partial) runs the base update, then in civ mode toggles an in-game flag on the effect and sets a fade value from a float constant at 0x13f999c. cResourceProjectileView and the deep-space, AoE, beam and cultural views each have their own per-frame simulation updates that feed effects.
- What a mod could do: Hook each projectile's per-frame update to change its effect over its lifetime.
- Luau API it suggests: `ribosome.on('projectile.update', fn)`
- Value / difficulty: medium / hard. Access: hook.
- Data: Float at 0x13f999c used as a fade scale; civ-mode strategy calls CivModeStrategy, FUN_00cf74f0, FUN_00cf1540.
- Trust: not checked in this review (kept as first written). Caveats: Partial status on the cultural update. Per-frame cost of hooks not measured. Not tried in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCulturalProjectileView::HandleSimulationUpdate | 0x00cc3220 | 0x00cc33a0 | partial | src/game/SPGonzago/SPWeaponsView.cpp:926 |
| SP::cResourceProjectileView::HandleSimulationUpdate | 0x00cc3490 | 0x00cc3610 | exact | src/game/SPGonzago/SPWeaponsView.cpp:998 |
| SP::cDeepSpaceProjectileView::HandleSimulationUpdate | 0x00cc3c30 | 0x00cc3db0 | equivalent | src/game/SPGonzago/SPWeaponsView.cpp:1230 |
| SP::cDefaultAoEAreaView::HandleSimulationUpdate | 0x00cc3f40 | 0x00cc40c0 | equivalent | src/game/SPGonzago/SPWeaponsView.cpp:1306 |
| SP::cDefaultBeamProjectileView::HandleSimulationUpdate | 0x00cc4270 | 0x00cc43f0 | equivalent | src/game/SPGonzago/SPWeaponsView.cpp:1372 |

**Factories for projectile and weapon visuals**

- What the game does: Each MakeView factory allocates a view object for a projectile or area type, attaches an effect to it, and sets the effect's parameters. The tool projectile uses effect 0x500f162 and picks a scale for two projectile kinds. The resource projectile uses effect 0x4aad8baf, or 0xf95108a3 when a ship-type check passes, and sets the owner's colour from its civilization noun. Cultural projectile views exist for civ mode. Beam, AoE, deep space, space defense missile, and artillery views have their own factories.
- What a mod could do: Replace a projectile's look by changing its effect id or colour, or add a custom weapon view.
- Luau API it suggests: `ribosome.views.onMake('ArtilleryProjectile', fn) ; effect.setId(...)`
- Value / difficulty: medium / medium. Access: hook, call, write-field.
- Data: Effect ids 0x500f162 (tool), 0x6565ae1 (param), 0x203c5a15, 0x992387ae, 0x79c7d671, 0xe8d95fb4 (tool kinds), 0x4aad8baf and 0xf95108a3 (resource effects), 0x5776a28 query id, 0x24270c4 view source query id, 0x4f76f08 object id. Effect parameter index 5 for colour.
- Trust: verified in code (function bodies read). Caveats: Effect ids are hashes whose meanings are inferred from the branch. Equivalent status on most factories. The cultural view's partial update path was not fully read. Not tried in game. Review note: Read MakeDefaultToolProjectileView: effect 0x500f162, two scale values, second effect 0x6565ae1. Matches broadly. Value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cDefaultToolProjectileView::MakeView | 0x00cc2980 | 0x00cc2b00 | equivalent | src/game/SPGonzago/SPWeaponsView.cpp:666 |
| MakeDeepSpaceProjectileView | 0x00cc2b60 | 0x00cc2ce0 | equivalent | src/game/SPGonzago/SPWeaponsView.cpp:719 |
| SP::cDefaultBeamProjectileView::MakeView | 0x00cc2d70 | 0x00cc2ef0 | equivalent | src/game/SPGonzago/SPWeaponsView.cpp:792 |
| SP::cDefaultAoEAreaView::MakeView | 0x00cc3000 | 0x00cc3180 | equivalent | src/game/SPGonzago/SPWeaponsView.cpp:857 |
| SP::cCulturalProjectileView::MakeView | 0x00cc3140 | 0x00cc32c0 | exact | src/game/SPGonzago/SPWeaponsView.cpp:895 |
| SP::cResourceProjectileView::MakeView | 0x00cc3380 | 0x00cc3500 | exact | src/game/SPGonzago/SPWeaponsView.cpp:963 |
| SP::cSpaceDefenseMissileView::MakeView | 0x00cc3570 | 0x00cc36f0 | equivalent | src/game/SPGonzago/SPWeaponsView.cpp:1026 |
| SP::cArtilleryProjectileView::MakeView | 0x00cc3730 | 0x00cc38b0 | equivalent | src/game/SPGonzago/SPWeaponsView.cpp:1093 |

**Map weapon hashes to a weapon class and slot**

- What the game does: WeaponClassFromHash maps a set of tool-type hashes to classes 0 to 2. WeaponSlotFromHash maps hashes to slots 0 to 3, with a game-mode check that returns 0 either way.
- What a mod could do: Know which weapon slot a tool occupies, or add a new tool hash to a class or slot.
- Luau API it suggests: `game.weaponSlot(toolHash) -> int`
- Value / difficulty: low / easy. Access: call.
- Data: Hash constants such as 0x9ad7d4aa, 0x8f963dcb, 0x1a4e0708, 0xc0b74287 (tool/weapon type hashes)
- Trust: not checked in this review (kept as first written). Caveats: Hash-to-name mapping not resolved in this batch. Dev-name column does not match the body. Code reading only; not tried in game. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| WeaponClassFromHash (dev name GetLocomotionFromModelType) | 0x00c9ed00 | 0x00c9ee90 | equivalent | src/game/SPGonzago/SPVehicle.cpp:3394 |
| WeaponSlotFromHash | 0x00c9ed80 | 0x00c9ef10 | equivalent | src/game/SPGonzago/SPVehicle.cpp:3408 |


### Telemetry, Pure Data, random numbers and other internals

Internal systems that are readable but rarely useful.

**Gameplay and app stats with telemetry.dat dump and flush message**

- What the game does: cTelemetry keeps stats in a hash map keyed by category ID 0 to 6 (0xffffffff means all). Each item stores a timestamp in seconds (int64), a category, a type, and an array of 32-bit ints. Flush serializes the chosen categories into a memory stream, optionally appends them to telemetry.dat in the base folder with a per-session prefix, then sends message 0x46d05ee. Reset clears one category or all. Read restores stats from a save, with version checks at 0x1c0012 and 0x1c0013.
- What a mod could do: Record mod-specific stats into the same pipeline, or read what the game records each session, for example to build a stats overlay.
- Luau API it suggests: `ribosome.telemetry.record(category, type, {ints}); ribosome.telemetry.onFlush(fn)`
- Value / difficulty: medium / medium. Access: read-field, write-field, event, message.
- Data: Category IDs 0-6 and 0xffffffff; file telemetry.dat with session prefix format %u-; flush message 0x46d05ee; switch dumptelemetry; version checks 0x1c0012 and 0x1c0013; dump-file flag mbFileDump.
- Trust: not checked in this review (kept as first written). Caveats: The meaning of categories and types is unknown. The file dump writes locally. This file does not show any network send; the consumer of message 0x46d05ee is not in this batch, so whether stats leave the machine is unverified. That matters for privacy, so check before advertising the feature. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTelemetry::Init | 0x007ebf20 | 0x007ebff0 | exact | src/game/SPEngine/SPAppTelemetry.cpp:1063 |
| SP::cTelemetry::Read | 0x007ec220 | 0x007ec2f0 | exact | src/game/SPEngine/SPAppTelemetry.cpp:1180 |
| SP::cTelemetry::Flush | 0x007ebce0 | 0x007ebdb0 | exact | src/game/SPEngine/SPAppTelemetry.cpp:1031 |
| SP::cTelemetry::PrepareFlush | 0x007ebba0 | 0x007ebc70 | equivalent | src/game/SPEngine/SPAppTelemetry.cpp:994 |
| SP::cTelemetry::FileDump | 0x007eb600 | 0x007eb6d0 | exact | src/game/SPEngine/SPAppTelemetry.cpp:868 |
| SP::cTelemetry::Reset | 0x007ebb60 | 0x007ebc30 | exact | src/game/SPEngine/SPAppTelemetry.cpp:982 |
| SP::cTelemetryItem::SetDataSize | 0x007eb820 | 0x007eb8f0 | exact | src/game/SPEngine/SPAppTelemetry.cpp:905 |

**Embedded Pure Data (Pd) runtime: object classes and patch loading**

- What the game does: The batch contains an embedded Pure Data (Pd) runtime under the Eapd namespace: class_new and method registration, binbuf text parsing and evaluation, canvas loading and the window list, and a symbol table (gensym). Setup functions register a set of DSP objects: mtof, ftom, powtodb, rmstodb, dbtopow and dbtorms (acoustics), and pow, max, min, mod, div, clip, sin, cos, tan, atan, atan2, sqrt, log, exp and abs (arithmetic).
- What a mod could do: Write audio DSP patches in Pd text that the engine can load, or add new Pd objects for custom audio processing, if a loading path is exposed.
- Luau API it suggests: `ribosome.audio.pd.load('mymod/effect.pd') / ribosome.audio.pd.registerObject(name, fn)`
- Value / difficulty: medium / hard. Access: call.
- Data: Object names as strings: mtof, ftom, powtodb, rmstodb, dbtopow, dbtorms, pow, max, min, mod, div, clip, sin, cos, tan, atan, atan2, sqrt, log, exp, abs; control names control, set, use, reset; the help patch acoustics.pd.
- Trust: not checked in this review (kept as first written). Caveats: Read from source only, not tried in game. Whether the game loads .pd files at run time, and from where, is NOT shown in this batch and needs checking. The class registrations are read from the setup functions; the setup functions' call sites were not traced. Review note: Not opened; taken as given from the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EA::Audio::Eapd::x_arithmetic_setup | 0x00a569c0 | 0x00a56a10 | exact | src/game/SPAudio/eapdarithmetic.cpp:969 |
| EA::Audio::Eapd::x_acoustics_setup | 0x00a52570 | 0x00a52540 | equivalent | src/game/SPAudio/eapdacoustics.cpp:192 |
| EA::Audio::Eapd::binbuf_text | 0x00a46cb0 | 0x00a46c80 | equivalent | src/game/SPAudio/eapdbinbuf.cpp:319 |
| EA::Audio::Eapd::binbuf_eval | 0x00a478b0 | 0x00a47880 | complete-not-exact | src/game/SPAudio/eapdbinbuf.cpp:786 |
| EA::Audio::Eapd::class_addmethod | 0x00a47e70 | 0x00a47e40 | equivalent | src/game/SPAudio/eapdclass.cpp:273 |
| EA::Audio::Eapd::class_addcreator | 0x00a48980 | 0x00a48950 | equivalent | src/game/SPAudio/eapdclass.cpp:610 |
| EA::Audio::Eapd::pd_vmess | 0x00a487f0 | 0x00a487c0 | equivalent | src/game/SPAudio/eapdclass.cpp:519 |
| EA::Audio::Eapd::canvas_updatewindowlist | 0x00a4a320 | 0x00a4a2f0 | exact | src/game/SPAudio/eapdcanvas.cpp:247 |

**Background job scheduler**

- What the game does: cJobManager schedules jobs by thread affinity (ScheduleJob fails the job if its affinity is not valid), runs them (Run, RunJob, RunUnderLock), handles dependencies (AddJobDependency), resume, continuation, cancel and failure (CancelJob, FailJob).
- What a mod could do: Run long non-render work (file reads, parsing) off the main thread and get a callback when done.
- Luau API it suggests: `ribosome.jobs.run(fn, {affinity='worker'}) (no game-state access from the job)`
- Value / difficulty: low / hard. Access: call.
- Data: job status constants (kJobStatusRunning etc.), mValidAffinities and mThreadAffinity bitmasks, job callback pointer mpCallback
- Trust: name-only (judged from names and short bodies; not read in detail). Caveats: CreateJobThread (00690da0) is a stub that returns 0 in the decompile, so the thread setup path is not confirmed. Calling Luau from a job thread would be unsafe. Not tried in game. Review note: Judged from names; value lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cJobManager::ScheduleJob | 0x00690540 | 0x00690500 | exact | src/game/SPEngine/SPJobManager.cpp:983 |
| SP::cJobManager::Run | 0x006925c0 | 0x00692580 | equivalent | src/game/SPEngine/SPJobManager.cpp:1612 |
| SP::cJobManager::RunJob | 0x00691d30 | 0x00691cf0 | exact | src/game/SPEngine/SPJobManager.cpp:1354 |
| SP::cJobManager::AddJobDependency | 0x00691260 | 0x00691220 | exact | src/game/SPEngine/SPJobManager.cpp:1247 |
| SP::cJob::Resume | 0x006909b0 | 0x00690970 | exact | src/game/SPEngine/SPJobManager.cpp:1138 |
| SP::cJob::Continuation | 0x0068f9f0 | 0x0068f9b0 | exact | src/game/SPEngine/SPJobManager.cpp:663 |
| SP::cJobManager::CancelJob | 0x00692330 | 0x006922f0 | exact | src/game/SPEngine/SPJobManager.cpp:1524 |
| SP::cJobManager::FailJob | 0x00690f60 | 0x00690f20 | exact | src/game/SPEngine/SPJobManager.cpp:1204 |
| SP::GetJobManager | 0x0068f4d0 | 0x0068f490 | exact | match/synth/return_global.cpp |

**Named deterministic random streams and the effects seed**

- What the game does: GetRandom returns a shared random generator after seeding it with a hash (FNV) of a name, so the same name gives the same sequence. SetEffectSeed seeds the effects generator and discards three values; a seed of 0 or -1 becomes 0xdeadbeef.
- What a mod could do: Get repeatable random results for a named effect or mod feature, or fix the effects seed for a reproducible test.
- Luau API it suggests: `random.named(name) ; effects.setSeed(n)`
- Value / difficulty: low / easy. Access: call.
- Data: Default effects seed 0xdeadbeef. Name hashing: FNV1 over the string with offset basis 0x811c9dc5.
- Trust: not checked in this review (kept as first written). Caveats: Read from code only. The generator in GetRandom is shared, so calls can interleave. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| GetRandom | 0x007c7870 | 0x007c7910 | exact | src/game/SPEngine/SPAppCertStore.cpp:94 |
| cRandom::Seed | 0x007c77e0 | 0x007c7880 | equivalent | src/game/SPEngine/SPAppCertStore.cpp:70 |
| SP::SetEffectSeed | 0x007dade0 | 0x007daea0 | exact | src/game/SPEngine/SPAppOfflineEffectUtilities.cpp:17 |


### Not useful for mods

- Online registration code and form submission: Online registration form: no modder use, and it talks to EA servers.
- Disc detection (copy protection); not recommended to expose: Disc detection is copy protection; exposing or bypassing it is not wanted.
- Embedded OpenSSL 0.9.8g (TLS and crypto code in the telemetry file): Embedded OpenSSL library code; nothing a mod would call.
- AES encrypted stream for Pollen data: Encrypted stream for cached online data (Pollen); niche and the online service is gone.
- Leftover mesh test draw routine: Leftover test draw routine; no use.
- Shape overlap test (unidentified): Unidentified shape overlap test; nothing to build on.
- Fixed hash ids returned by generated functions: Constant-returning generated functions; no use.
- EA variant bool assignment: Trivial variant bool assignment; no use.
- Debug message object: Debug message object; no use.
- Effect timing and profiling print: Effect timing print; debug only.
- Replace the global job manager pointer: Replacing the job manager pointer is dangerous and has no modder use.
- Factory and map serialization helpers: Internal factory and map serialization helpers; no use.
- Built-in debug materials and fallback messages: Debug materials and fallback messages; no use.
- Developer grid import and refresh: Developer grid import for an editor dev UI; not usable.
- XML text reader with an allocator: Generic XML reader; modders have their own parsers.
- Run the job queue for a time slice: Runs the job queue per frame; calling it from a mod would only break the game.
- Event display: One-line event display show; no stated behaviour a modder could use.
- Audio filesystem debug channel: Audio debug channel name only; nothing to enable from a mod.
- Generic property readers used by editors: Reference only; Ribosome already reads properties.
- Scenario overrides key: Only a static key initializer; no reader found, so nothing usable.
- Cheat message dispatch and position/state commands: Cheat dispatch internals; command names not identified, nothing a mod could call.
- Cheat value routine: set or scale a value by percent: Cheat value routine with unknown targets; unusable.
- Model-world cheat walks the terrain sphere and sets an empire flag: Debug world pass with unknown triggering command and effects; unusable.
- Loader pause and the frame update (partial): Frame update is not reconstructed in source; the finding itself says not to use it.
- Typed value and container writers for save data: Save-data writers of low use and hard to call safely.
- Debug label and developer audio flags in the space view: Debug label strings; no modder value.
- Content patch manager and installer state machine: Patch manager loads a library; unclear purpose and a risk surface.
- Gaussian and matrix helpers used by cities and cinematics: Math helper; no modder use.
- Generic container and copy helpers in the terrain batch: Generic container helpers; no modder use.
- Ray, plane and cylinder intersection for picking: Picking math helpers; no modder use.
- Camera texture for screen filters: Camera texture for filters; hard and unchecked, no concrete use.
- Property readers for colour and transform arrays: Property array readers; nothing a script would call.
- Keyed registry with enable and disable flags: Internal keyed registry; no clear modder use.
- SSL CA store file name: SSL CA store file name; irrelevant to mods.
- Shape-matching and Jacobi helpers: Physics math helpers; no modder use.
- Spatial heap and sorted-key helpers in the space stage: Internal heap helpers; no modder use.
- Stage teardown and shutdown: Stage teardown; Ribosome already has stage and mode change events.
- ArithSubmitObj::Submit stub: Stub function; does nothing.
- Hardware and system information snapshot: Telemetry-style system info snapshot; no modder use.
- Host and system info collection: Host info collection (telemetry); no modder use.
- Per-object telemetry records keyed by coordinates and game clock: Telemetry records; no modder use.
- Stubs and partial functions to avoid: A list of stubs to avoid is not a feature; duplicates the locale stub in finding 0.
- Find a directory by walking up from a path: Path helper; no modder use.
- AppResolution and BuddyMode headers sent to web views: HTTP headers for web views; no modder use.
- Gonzago elapsed-time timer: Elapsed-time timer; Luau already has time sources.
- Editor camera offset hooks that do nothing: Hooks that do nothing.
- UFO nose-tilt tuning getter: Single tuning getter, low use.
- Cancel a job: Job cancel; no concrete modder use, name-only.
- Saved-movie and YouTube upload dialogs, error text: Dialog and error text for the YouTube upload, a dead service.
- YouTube login, registration check and video upload: YouTube upload; the service is gone, nothing a modder can use.
- Container, string and Variant helpers: Container helpers; no modder use.
- Player difficulty level getter (unverified): Unverified getter with no stated meaning; low value.
- Event decay looks unfinished in the source: The cited function (00d06030) is an empty stub in the source; no decay logic to use.
- Register, toggle and count pause gates (header-level): The only cited function (00b32140) is the cGameTimeManager scalar deleting destructor, not any pause-gate function; the pause-gate addresses appear only in header comments. Their useful content is noted in the pause-gate counts finding.
- Stubbed or empty entry points in this batch: Lists stubbed or empty functions; nothing a modder can use.
- Typed property getters: Merged into 'Typed property getters used across the game'.
- Property manager message handler ID: Merged into 'Built-in 'prop' and listProps debug cheats'.

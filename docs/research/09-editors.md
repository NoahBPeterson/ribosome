## Editors, creations and the Sporepedia

This part of Spore covers the creature, cell, vehicle, building, flora and level editors, the palettes and costs inside them, the creation files they save, the asset database behind the Sporepedia, and the Sporepedia browser itself. The decompiled source shows that much of it is driven by property files (palettes, limits, ability tables) and by messages with fixed ids, which makes it a good target for event hooks and for read-only queries. A mod could watch what the player builds, change what is allowed and what it costs, add or hide parts, and read or search the asset database. The original online services (Pollen, Pollinator, the Sporepedia web feeds) are gone, so most of the online code is only interesting for switching it off or redirecting it.

Each capability below lists the game behaviour, what a mod could do, a suggested Luau API, value and difficulty, how far the finding can be trusted, and its functions. Addresses are Spore (first column) and Galactic Adventures (GA). The status column is the checked match status against the decompiled source. Trust levels: "verified in code" means a reviewer read the cited source; "checked by name only" means names and signatures were matched; "not verified" means the source was not opened. Field offsets and property meanings still need a check in the running game for all of them, since none were tested in game.

### Best first

- Editor launch message and launch data (0xb03bc30c, 0xe11332): one place that fires for every creature, flora, vehicle and building editor, and carries the model key and config; verified in code; also lets a script open an editor.
- Editor tools post an event when the player lets go of a part: attached, detached, stacked, resized, rotated, moved. Easy to hook and covers most of what a mod would want to count or react to; the meaning of each id was checked for stacking only.
- Model validity pass (`CalculateValidity` and `IsValid`): one function that decides whether a creature, vehicle or building is allowed, with 29 named reason bits and an app property that turns it off. A hook relaxes or tightens every editor rule.
- Complexity limit test: caps come from the editor config property list of each model type, so a script can read the live number and change the limits.
- Editor affordability check with reason text (`CanAffordWithReason`): a hook can make parts free or give a custom "cannot afford" reason.
- Object cost and sell-back refund rules in the community editors: price and refund changes in one function.
- Palette item properties (hidden flag, priority, swatch colour) and palette definitions: data-driven and verified, so parts can be hidden or reordered through property files with little or no native code.
- Unknown parts and paints list for a model: shows which parts a shared creature needs that the player lacks; easy and verified.
- SPID hashing and debug names: pure functions, easy, and useful in every other part of the API for naming ids in logs.
- Pollen URL table: the single place the online endpoints are looked up, so redirecting it to a mirror is the one route to Sporepedia online features; verified in code.

### Opening, leaving and the editor message hub

Every editor runs through a launch call, a mode switch and a message handler. These are the natural places to react to the player entering or leaving an editor, and to open an editor from a script.

**Editor activate, deactivate and shutdown, and the message hub (Ribosome already has the editor enter and leave events; the rest is new)**

- What the game does: Activate and Deactivate enter and leave the community editor. Shutdown releases the editor's resources. HandleMessage is the editor message hub: the edit-model message (0x53850bae) launches the editor on a model, the palette select message (0x30c11c7) records the recently edited model, and a set of palette messages is routed to HandlePaletteMessage. DoMessage and HandleSimulationUpdate run each simulation tick.
- What a mod could do: React to the editor opening or closing, or to a model being picked for editing.
- Luau API it suggests: `ribosome.on('editor.enter', fn(community) end); ribosome.on('editor.editModel', fn(modelKey) end)`
- Value / difficulty: medium / easy. Access: event, message, hook.
- Data: Messages 0x53850bae (edit model), 0x30c11c7 (palette select), 0x287259f6 (ignored), and a list of palette messages (0x71d4dfc3 to 0x332a303b). Editor launch data object cEditorLaunchData.
- Trust: Verified in code: the reviewer read the cited source. Editor enter and leave events already exist in Ribosome, so the new part is the edit-model message and palette select. DoMessage and HandleSimulationUpdate are only partly read. Needs testing in game. Review: Checked HandleMessage (SPCommunityEditor.cpp:7655-7700). 0x30c11c7 stores the selected model type, key and palette instance as the recently edited model; 0x53850bae builds a cEditorLaunchData from the message (key, config), sets show-load/save/new false, confirm-on-exit false, publish button true, then launches. A set of 14 palette messages goes to HandlePaletteMessage. Good hook points since they carry the model key. Lower than high because editor enter/leave events exist already.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommunityEditor::Activate` | 0x00d0e170 | 0x00d0e170 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:6084 |
| `SP::cCommunityEditor::Deactivate` | 0x00d100b0 | 0x00d100b0 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:6563 |
| `SP::cCommunityEditor::Shutdown` | 0x00d12fc0 | 0x00d12fc0 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:7599 |
| `SP::cCommunityEditor::HandleMessage` | 0x00d130d0 | 0x00d130d0 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:7651 |
| `SP::cCommunityEditor::DoMessage` | 0x00d12d00 | 0x00d12d00 | partial | src/game/SPGonzago/SPCommunityEditor.cpp:7511 |
| `SP::cCommunityEditor::HandleSimulationUpdate` | 0x00d124e0 | 0x00d124e0 | partial | src/game/SPGonzago/SPCommunityEditor.cpp:7215 |

**Editor enter, leave, new, load and mode change (Ribosome already has the editor enter and leave events; the rest is new)**

- What the game does: OnEnter (cAppModeEditorBase_s0057_3520::OnEnter) registers the editor message handler (kEditorMessageIds, 0x68cd252). Deactivate runs when the editor is left. SetMode changes the editor mode with an int and an override flag. NewModel and LoadModel start a new or existing model (LoadModel takes a mode and two ints). PrepareAppForNewModel prepares the app for a new model. SetName sets the model name. GetEditorName and GetDefaultModelName read them. Undo takes a post-message flag and a redo flag.
- What a mod could do: React to the player starting, switching or leaving a creation; load a model from a mod; read or set the name of the current creation; add behavior to undo and redo.
- Luau API it suggests: `ribosome.on('editor.enter', fn); ribosome.on('editor.mode', fn); game.editor.newModel(); game.editor.loadModel(key); game.editor.name()`
- Value / difficulty: medium / medium. Access: hook, event, call, read-field.
- Data: Message ID 0x68cd252 (editor message registration); mode int in SetMode.
- Trust: Verified in code: the reviewer read the cited source. Read from source only; not tried in the game. Editor enter and leave events already exist in Ribosome. This adds lower-level events for the mode, model load, and undo. Review: Checked OnEnter (registers message handler, PostModelChanged, hides palette, restarts stopwatch; returns early if the Pollen auth manager is active) and SetMode(int mode, char force) (returns false if unchanged unless forced or if busy state not 0 or 6). SetMode body uses raw offsets (0x31c mode, 0x38c busy, 0x98 model) from M() casts; treat those offsets as unverified. Editor enter/leave already exist in Ribosome; value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cAppModeEditorBase_s0057_3520::OnEnter` | 0x00573fb0 | 0x00573fb0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8948 |
| `SP::cAppModeEditorBase::Deactivate` | 0x00587a20 | 0x00587a20 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:13653 |
| `SP::cAppModeEditorBase::SetMode` | 0x00587270 | 0x00587270 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:13442 |
| `SP::cAppModeEditorBase::NewModel` | 0x0058d1c0 | 0x0058d1c0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:14758 |
| `SP::cAppModeEditorBase::ExitEditor` | 0x0058a350 | 0x0058a350 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:13985 |
| `SP::cAppModeEditorBase::PrepareAppForNewModel` | 0x00586b00 | 0x00586b00 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:13202 |
| `cAppModeEditorBase::SetName` | 0x0057ed00 | 0x0057ed00 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:11577 |
| `SP::cAppModeEditorBase::GetEditorName` | 0x005805e0 | 0x005805e0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:11956 |
| `SP::cAppModeEditorBase::GetDefaultModelName` | 0x00580670 | 0x00580670 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:11978 |
| `SP::cAppModeEditorBase::Undo` | 0x0058a5a0 | 0x0058a5a0 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:14063 |

**Editor launch message and launch data**

- What the game does: Launch() stamps the calling app mode, fills in the default validation level and, if no config is set, picks the editor config from the model key. It then posts message 0xb03bc30c carrying the launch data, and posts a cEditorLaunchMessage (id 0xe11332, type 0xdbdba1). Launch data (cEditorLaunchData) carries the model key, config, validation level, calling app mode, and flags for load, save and new buttons, confirm-on-exit (default true), publish-on-exit (default false), can-switch-editor and first-time-in-editor.
- What a mod could do: React when any creature, flora, vehicle or building editor opens (log which editor, which model, which mode it came from). Open an editor for a given model key with chosen buttons and exit behaviour. Force a specific editor config.
- Luau API it suggests: `ribosome.on('editor.launch', function(e) ... end); game.editor.open({model=key, config=..., publishOnExit=false})`
- Value / difficulty: high / medium. Access: event, message, call, read-field.
- Data: Messages: 0xb03bc30c (launch data post), 0xe11332 (cEditorLaunchMessage, type field 0xdbdba1). Launch data fields: mConfig (default -1), mModelKey, mEditorValidationLevel, mCallingAppModeID, mCallerID, mShowLoadButton, mShowSaveButton, mShowNewButton, mConfirmOnExit, mPublishOnExit, mCanSwitchEditor, mUseAlternateName, mIsFirstTimeInEditor.
- Trust: Verified in code: the reviewer read the cited source. Message handlers in other files were not read, so the consumers of 0xb03bc30c and 0xe11332 are not confirmed. The launch-data struct layout comes from the constructor only. Code-read only; not tested in game. Review: Checked Launch and the constructor. Launch stamps mCallingAppModeID, fills default validation level if none, picks config from GetEditorConfigForModel if config is -1, posts 0xb03bc30c with the launch data, then posts a cEditorLaunchMessage (id 0xe11332, type 0xdbdba1) and sets cursor 0x1003. It also sets a tutorial flag by editor config. Constructor defaults confirm confirm-on-exit true and publish-on-exit false. Field offsets not used; named members are as in the source. Note a second overload Launch(config, key, callerID, ...) at 005a94d0 exists. Note the GA address of the main Launch is 005a92c0.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::Editor::Launch` | 0x005a9200 | 0x005a92c0 | equivalent | src/game/SPBake/SPEditorLauncher.cpp:585 |
| `SP::Editor::cEditorLaunchData::cEditorLaunchData` | 0x005a9080 | 0x005a9140 | exact | src/game/SPBake/SPEditorLauncher.cpp:566 |

**Editor property-list registry**

- What the game does: At startup RegisterAllEditorPropertyLists scans two property-list groups (0xdd91ac58 and 0x1b68db4). Any property list with a key-array property 0x1b7dd74 is filed under each editor instance key it names, so the editor can later find which property lists belong to a given model. GetEditorPropertyList returns that set.
- What a mod could do: Find every property list (editor config or part list) tied to a model instance. Register extra editor property lists for a model at runtime.
- Luau API it suggests: `game.editor.propertyListsFor(instanceId)`
- Value / difficulty: low / medium. Access: read-field, call.
- Data: Groups 0xdd91ac58 and 0x1b68db4; key-array property 0x1b7dd74 (type 0x20).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. GetEditorPropertyList body was only partly read. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `RegisterAllEditorPropertyLists` | 0x005a9b60 | 0x005a9c20 | exact | src/game/SPBake/SPEditorLauncher.cpp:683 |
| `RegisterEditorPropertyLists` | 0x005a9a00 | 0x005a9ac0 | exact | src/game/SPBake/SPEditorLauncher.cpp:663 |
| `SP::Editor::GetEditorPropertyList` | 0x005a8ed0 | 0x005a8f90 | exact | src/game/SPBake/SPEditorLauncher.cpp:534 |

**Model type to editor config mapping**

- What the game does: GetConfigFromModelType maps a model type ID to an editor config ID (a property-list key). Creature type 0x9ea3031a switches between two configs depending on settings flag 0x46 (0x5bf8f774 when set, 0x465c50ba otherwise). Most vehicle, building and other types map to a config equal to their own type ID. Unknown types return -1. GetEditorConfigForModel falls back to a per-resource-type table (0x2b978c46 creature, 0x24682294, 0x2399be55, 0x3d97a8e4, 0x476a98c7, 0x438f6347 plant) when the resource has no property 0x3c609f8.
- What a mod could do: Decide which editor UI or part set a model type uses. Add a new model type to an existing editor config. Read whether a creature is being edited with the alternate config.
- Luau API it suggests: `game.editor.configForModelType(typeId) (read-only); a hook on 00432f10 could redirect a type to another config`
- Value / difficulty: medium / medium. Access: read-field, tuning, hook.
- Data: Model type IDs such as 0xdfad9f51, 0x9ea3031a, 0x372e2c04, 0xccc35c46, 0x47c10953, 0x98e03c0d, 0xbcd73e89, 0xb8669ec9, 0x37148141 (several map to 0x1c7eca95). Settings flag 0x46 (g_settings). Resource property 0x3c609f8 (model type).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The meaning of individual config IDs is not known from this code. The decompile says the function is built without optimisation. The table shown is the retail switch; the settings-flag key name is unknown. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::Editor::GetConfigFromModelType` | 0x00432f10 | 0x004333e0 | exact | src/game/SPBake/SPEditorLauncher.cpp:692 |
| `GetEditorConfigForModel` | 0x005a8f80 | 0x005a9040 | exact | src/game/SPBake/SPEditorLauncher.cpp:544 |

**Launch the cell editor and unlock collectable verbs**

- What the game does: FUN_00e84600 builds a 0x9c-byte editor launch record (flags, layout key, scale, id) and calls SP::Editor::Launch, then waits on its result. FUN_00e83430 unlocks a collectable item for a verb (verb base and world id) through the star manager's verb manager. The creature editor unlock loop walks a table of 25 verb ids (gVerbTable) and unlocks each collectable pair, then flushes the collectables list.
- What a mod could do: Open a creature or cell editor from a script, or unlock verbs (collectables) for a test or a mod that adds a verb.
- Luau API it suggests: `game.editor.open('cell', key) ; game.collectables.unlock(verbId)`
- Value / difficulty: medium / medium. Access: call, write-field.
- Data: Verb table gVerbTable (25 entries, pairs of ids) and gVerbScale = 2.5f; editor launch record size 0x9c; SP::Editor::Launch at 0x005a9200.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. FUN_00e84600 is partial in this file and its launch-record fields are not all named. The verb table meaning is inferred from names. Read from code only; not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `FUN_00e84600 (cell editor launch)` | 0x00e84600 | 0x00e84600 | equivalent | src/game/SPGonzago/SPCellSlowCompile.cpp:1352 |
| `FUN_00e83430 (verb collectable unlock)` | 0x00e83430 | 0x00e83430 | exact | src/game/SPGonzago/SPCellSlowCompile.cpp:850 |

**Editor system init, pre-init, update and shutdown**

- What the game does: PreInit registers the editor command handler with the command server, installs skin-paint commands and sets up Havok. Update ticks the swatch manager, asset browser and Spore Guide every frame. PreShutdown and Shutdown tear them down.
- What a mod could do: Hook the per-frame editor update to run mod logic only while the editor is active, or to add commands to the command server.
- Luau API it suggests: `ribosome.on('editor.update', fn) ; ribosome.on('editor.leave', fn)`
- Value / difficulty: medium / easy. Access: hook, event.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Update runs every frame; a hook there costs frame time. The editor enter/leave events already exist in Ribosome, so this may be a duplicate source. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cEditorSystem::PreInit` | 0x005d6f90 | 0x005d7020 | exact | src/game/SPEditors/SPEditorSystem.cpp:1338 |
| `SP::cEditorSystem::Update` | 0x005d65d0 | 0x005d6680 | exact | src/game/SPEditors/SPEditorSystem.cpp:1193 |
| `SP::cEditorSystem::PreShutdown` | 0x005d6190 | 0x005d6240 | exact | src/game/SPEditors/SPEditorSystem.cpp:1049 |
| `SP::cEditorSystem::Shutdown` | 0x005d61b0 | 0x005d6260 | exact | src/game/SPEditors/SPEditorSystem.cpp:1059 |

**Editor UI init, update, and save-and-exit**

- What the game does: EditorUI::Init builds the editor window, camera controls and palette; Update runs each frame; EditorUI2::DoSaveAndExit saves and leaves the editor.
- What a mod could do: Hook editor UI init for adding custom windows or buttons; hook DoSaveAndExit to run mod code on leaving the editor.
- Luau API it suggests: `ribosome.on('editor.ui.init', fn)`
- Value / difficulty: medium / medium. Access: hook, event.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Init is a large function; hooking it is easy but adding windows inside it is harder. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorUI::Init` | 0x005ddd60 | 0x005ddda0 | exact | src/game/SPEditors/SPEditorUI.cpp:2203 |
| `SP::cSPEditorUI::DoSaveAndExit` | 0x005dfb40 | 0x005dfb80 | exact | src/game/SPEditors/SPEditorUI.cpp:2910 |

**Editor UI message dispatch**

- What the game does: cSPEditorUI::DoMessage forwards every message to a forward handler, then switches on the ID. It handles load-dialog results (0x30c11c7), save requests (0x238de9c), asset browser close (0x44db12e), show-global-UI (0x4519b5f), publish open (0x4fd2bce) and the 0x4fd2bd3 case.
- What a mod could do: Subscribe to save, load and publish requests through the editor message bus.
- Luau API it suggests: `ribosome.on('editor.message', fn) with id filter`
- Value / difficulty: medium / easy. Access: message, event.
- Data: message IDs 0x30c11c7, 0x238de9c, 0x44db12e, 0x4519b5f, 0x4fd2bce, 0x4fd2bd3.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Message IDs are hashes with no known names. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorUI::DoMessage` | 0x00de8ad0 | 0x00de8a80 | exact | src/game/SPEditors/SPEditorUI.cpp:2936 |

**Editor system message handler: asset browser and cookie cache**

- What the game does: cEditorSystem::HandleMessage reacts to 0xF40F8FE4 by launching the asset browser (mode 0x915F2C32 or 0x578C04FA depending on a app flag, with a parameter from the message) unless a modal window is open. Message 0x05FF8006 clears the cookie handler, and 0x044DB12E clears it when a payload is present.
- What a mod could do: Fire the asset browser open from a script, or clear the cookie cache when a mod needs fresh data.
- Luau API it suggests: `game.message.post(0xF40F8FE4, {param = id})`
- Value / difficulty: medium / easy. Access: message, event.
- Data: message IDs 0xF40F8FE4, 0x05FF8006, 0x044DB12E; asset browser launch IDs 0x915F2C32, 0x578C04FA.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Message IDs are hashes; the names of the messages are unknown. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cEditorSystem::HandleMessage` | 0x005d6510 | 0x005d65c0 | exact | src/game/SPEditors/SPEditorSystem.cpp:1166 |

**Editor message handler: state, config and input messages**

- What the game does: HandleMessage on the editor dispatches hashed message IDs: 0x0052f180 saves state (SaveStateChanged), 0x01c94703 and 0x01c94708 flag left and right mouse drags, 0x022d308b sets the current config from a message, and 0x024ce123 is a config message gated by a dev flag. The editor also posts done (0x73e46f6) and model-changed messages and a behavior message through SendBehaviorMessage.
- What a mod could do: Post the editor's own messages to change its config; listen for model-changed and done messages; drive the editor from a script.
- Luau API it suggests: `ribosome.on_message(0x022d308b, fn); ribosome.post_message(id, payload)`
- Value / difficulty: medium / easy. Access: message, event, hook.
- Data: Message IDs: 0x0052f180, 0x01c94703, 0x01c94708, 0x022d308b, 0x024ce123, 0x68cd252; posted: 0x73e46f6 (done/model changed), 0x22d308b.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Read from source only; not tried in the game. Some IDs are hashes whose names are not known here. Message payload types are guessed from the cast.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cAppModeEditorBase::HandleMessage` | 0x00591fa0 | 0x00591fa0 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:15002 |
| `SP::cAppModeEditorBase::SendAppSwitchMessage` | 0x0057a710 | 0x0057a710 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:10335 |
| `SendEditorStateChanged` | 0x0057c440 | 0x0057c440 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:10923 |

**Big editor change messages and game mode assignment**

- What the game does: cBigEditorObject::OnChange takes change messages for three vector-valued fields, one state value, and three mode-setting messages. Each mode message sets the editor's game mode if it is unset (creature, tribe or the 0x1654c05 mode), and the state fields record values.
- What a mod could do: React to big-editor value changes, or set the editor mode when a value changes.
- Luau API it suggests: `ribosome.on('editor.bigChanged', fn)`
- Value / difficulty: low / medium. Access: message, event, write-field.
- Data: Change message IDs 0xaaf6aaac, 0xdca976d0, 0x99f0d1da (vector field 3); 0x9f792b4c (mode 0x1654c05); 0xade76cce (mode 0x1654c01); 0x279c4e55 (mode 0x1654c02).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Meaning of the fields and messages is inferred from the code only. Code reading only; not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cBigEditorObject::OnChange` | 0x00e3a270 | 0x00e3a220 | exact | src/game/SPGonzago/SPUITimeline.cpp:4366 |
| `cBigEditorObject::GetDrawPriority` | 0x00e3a230 | 0x00e3a1e0 | exact | src/game/SPGonzago/SPUITimeline.cpp:4360 |

**Editor event poster for model changes**

- What the game does: PostEditorEvent posts a notification through the global notifier with a fixed event code 0x245801e, passing the given ids and a flag. The dev name in the batch TSV for this address is GenerateAmbientOcclusion, but the source body at the cited line is PostEditorEvent, so the name is uncertain.
- What a mod could do: If the event code can be tied to an editor action, a mod could react to editor changes to models, for example to refresh a preview.
- Luau API it suggests: `ribosome.on('editor.modelEvent', fn)`
- Value / difficulty: low / medium. Access: message, event.
- Data: Event code 0x245801e; arguments a, b, c and d are passed through.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The dev name and the body disagree, so the function's real purpose is unconfirmed. Who listens to 0x245801e is outside this batch. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::GenerateAmbientOcclusion` | 0x004303e0 | 0x004308b0 | exact | src/game/SPEngine/SPGraphicsModelUtilities.cpp:1522 |

**Editor mode switching and paint mode**

- What the game does: SetMode changes the editor's mode (0, 1 or 2) after checking the app allows it. Mode 2 flushes the part factory first. Old mode panels are hidden and new ones shown. SetPaintMode turns paint mode on or off.
- What a mod could do: Know when the player switches between build, paint and other modes, or switch modes from a script.
- Luau API it suggests: `editor.setMode('paint')`
- Value / difficulty: medium / easy. Access: event, call.
- Data: mode 0, 1, 2 (meaning inferred: 1 is paint, 2 is the build-part mode).
- Trust: Verified in code: the reviewer read the cited source. Mode meanings are inferred from the panels they show and hide. Not tested in game. Review: Checked SetMode: refuses mode 2 if FlushFactory(0) fails, no-op if the same mode, calls app SetMode(mode,false), kills a seti effect and leaves paint mode. Modes 0/1/2 as stated.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorUI::SetMode` | 0x005dda30 | 0x005dda70 | exact | src/game/SPEditors/SPEditorUI.cpp:2118 |
| `SP::cSPEditorUI::SetPaintMode` | 0x005dd610 | 0x005dd650 | exact | src/game/SPEditors/SPEditorUI.cpp:2039 |

**Find the editor property lists registered under an id**

- What the game does: FindEditorPropertyLists(id) looks id up in a global std-map-like table (sEditorPropLists at 0x0151102C) and returns a pointer to the matching vector of property lists, or null.
- What a mod could do: Read the editor's own property lists for a part or tool, such as the defaults the editor uses for a part, without re-parsing its files.
- Luau API it suggests: `editor.propertyLists(id) -> list of property tables`
- Value / difficulty: low / easy. Access: call, read-field.
- Data: Global map sEditorPropLists at 0x0151102C; key is uint32 id; value is a vector of ref-counted cPropertyList.
- Trust: Verified in code: the reviewer read the cited source. Which ids are registered is unknown. Not tested in game. Review: Read the function; correct. Value lowered: it is a plain lookup with unknown ids.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `FindEditorPropertyLists` | 0x005a9050 | 0x005a9110 | exact | src/game/SPBake/_at_005a0000.cpp:249 |

**Editor service accessors**

- What the game does: Accessors return singletons for the asset browser, Spore Guide, editor effects, tactility manager, editor tuning, species manager and name generator. Each is a one-line lookup.
- What a mod could do: Reach the editor's tuning values, asset browser or species manager from script. Tuning is the most useful: a mod could read or change editor tuning numbers.
- Luau API it suggests: `ribosome.editor.tuning() returns the editor tuning object`
- Value / difficulty: medium / easy. Access: call, tuning.
- Trust: Verified in code: the reviewer read the cited source. Tuning fields are not listed in this batch. Not run in game. Review: Checked: one-line global getters. The list includes AssetBrowser, SporeGuide, EditorEffects, EditorTactilityManager, EditorTuning, GetSpeciesManagerInstance and NameGenerator, plus a swatch manager accessor. Exact. Useful only for hook plumbing.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorTuning` | 0x00401070 | 0x00401070 | exact | src/game/SPBake/SPEditorAccessor.cpp:53 |
| `SP::AssetBrowser` | 0x00401030 | 0x00401030 | exact | src/game/SPBake/SPEditorAccessor.cpp:29 |
| `SP::SporeGuide` | 0x00401040 | 0x00401040 | exact | src/game/SPBake/SPEditorAccessor.cpp:35 |
| `SP::EditorEffects` | 0x00401050 | 0x00401050 | exact | src/game/SPBake/SPEditorAccessor.cpp:41 |
| `SP::EditorTactilityManager` | 0x00401060 | 0x00401060 | exact | src/game/SPBake/SPEditorAccessor.cpp:47 |
| `SP::GetSpeciesManagerInstance` | 0x00401090 | 0x00401090 | exact | src/game/SPBake/SPEditorAccessor.cpp:59 |
| `NameGenerator` | 0x004010a0 | 0x004010a0 | exact | src/game/SPBake/SPEditorAccessor.cpp:65 |

**Editor token translator and model names**

- What the game does: cEditorsTokenTranslator::SetOldModelName stores the old model name for token replacement in editor text. Tokens in editor strings are replaced with names.
- What a mod could do: Change how model names are shown in editor text.
- Luau API it suggests: `game.editor.tokens.set('oldModel', name)`
- Value / difficulty: low / easy. Access: write-field.
- Data: String member at offset 12.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Read from source only; not tried in the game. Token names are not listed in this batch.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cEditorsTokenTranslator::SetOldModelName` | 0x005d6090 | 0x005d6140 | exact | src/game/SPEditors/SmallFunctions.cpp:636 |

**Save and publish dialog tokens**

- What the game does: TranslateToken maps text tokens for save and publish dialogs (old model name, new model name, month, year, day, time) by FNV-1 hash to the stored strings.
- What a mod could do: Customise the text of a save or publish dialog, or add tokens a mod can fill in.
- Luau API it suggests: `editor.tokens.set('new_model_name', name)`
- Value / difficulty: low / easy. Access: call.
- Data: FNV-1 token hashes (for example 0x37f56d0a old name, 0xda3ea6ed new name, 0xe736e65 month, 0xc534734a year).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Only the first six token hashes were read. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cEditorsTokenTranslator::TranslateToken` | 0x005d5ef0 | 0x005d5fa0 | exact | src/game/SPEditors/SPEditorsTokenTranslator.cpp:79 |

**Editor command server commands: EditorTest, PlayAudio, GetDirectory**

- What the game does: EditorCommandHandler answers three named commands on the editor command server. EditorTest returns true, PlayAudio records an audio event (with an id from args or an audio system), and GetDirectory returns a directory string for an id. Other names are not handled.
- What a mod could do: Call PlayAudio from a mod to play a game sound through the editor's audio system, or ask GetDirectory for a game folder path.
- Luau API it suggests: `editor.command('PlayAudio', id)`
- Value / difficulty: low / easy. Access: call, message.
- Data: command strings EditorTest, PlayAudio, GetDirectory.
- Trust: Verified in code: the reviewer read the cited source. Only three commands are handled here; the command server may have other handlers. Argument layout inferred from the calling code. Not tested in game. Review: Checked: EditorCommandHandler matches EditorTest (returns true), PlayAudio and GetDirectory; Exact. It is the external plugin command channel, low value.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorCommandHandler` | 0x005cbb70 | 0x005cbc60 | exact | src/game/SPEditors/SPEditorPluginCommands.cpp:50 |

**Editor local state, snapshots and undo**

- What the game does: GetLocalState (GetState) fills a cEditorState from the editor; SetLocalState restores one. cEditorSnapshot holds a copy of the model for undo, and InitializeUndoList sets up the list. Undo is the reverse step. The data is a per-editor state record, so a mod can read and restore it.
- What a mod could do: Save and restore creation state from a mod; build custom undo; read the current selection or view state.
- Luau API it suggests: `game.editor.getState(); game.editor.setState(s); game.editor.undo()`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Data: cEditorState and cSPEditorLocalState records (field layouts not decoded here).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Read from source only; not tried in the game. The record layouts are not decoded in this batch.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cAppModeEditorBase::GetLocalState` | 0x00574080 | 0x00574080 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8961 |
| `SP::cAppModeEditorBase::SetLocalState` | 0x0057c2f0 | 0x0057c2f0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:10887 |
| `SP::cAppModeEditorBase::InitializeUndoList` | 0x00586690 | 0x00586690 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:13047 |
| `SP::cAppModeEditorBase::Undo` | 0x0058a5a0 | 0x0058a5a0 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:14063 |
| `cEditorSnapshot::operator=` | 0x00576900 | 0x00576900 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:9627 |

### Saving, publishing and naming

The save, publish and naming paths in the editors post messages that carry the model and its name.

**Save, publish and load dialog flow**

- What the game does: ShowSaveDialog opens the save dialog; OnSaveRequested handles a save request; HandleRequestedPostSaveAction runs the action after a save; UpdateUIBasedOnModelSaveability greys out buttons depending on whether the model can be saved; SetShowSave, SetShowPublish and SetShowLoad toggle buttons; OnLoginResult handles login success or failure.
- What a mod could do: Run mod logic when a save is requested or completed, check whether a model is saveable, or hide publish for a mod-only build.
- Luau API it suggests: `ribosome.on('editor.save.requested', fn); ribosome.on('editor.save.done', fn)`
- Value / difficulty: medium / medium. Access: event, hook, read-field.
- Data: save message 0x238de9c (save requested); dialog IDs via kDialogSaveA and kDialogSaveB.
- Trust: Verified in code: the reviewer read the cited source. Save requests and results are events the modder would want; the exact completion event is not yet confirmed. Not tested in game. Review: Checked. OnSaveRequested: if GetEditorSaveability()==3, a logged-in user gets state reset and update, else ShowSaveDialog; ShowSaveDialog picks one of two dialogs by creator type. OnLoginResult shows the save dialog on success when command 0x10a is pending. No dedicated completion event confirmed. Value medium: hooks only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorUI::OnSaveRequested` | 0x005dd300 | 0x005dd340 | exact | src/game/SPEditors/SPEditorUI.cpp:1963 |
| `SP::cSPEditorUI::ShowSaveDialog` | 0x005dd250 | 0x005dd290 | exact | src/game/SPEditors/SPEditorUI.cpp:1944 |
| `SP::cAppModeEditorBase::HandleRequestedPostSaveAction` | 0x005dc4d0 | 0x005dc510 | exact | src/game/SPEditors/SPEditorUI.cpp:1636 |
| `SP::cSPEditorUI::UpdateUIBasedOnModelSaveability` | 0x005dd7a0 | 0x005dd7e0 | exact | src/game/SPEditors/SPEditorUI.cpp:2066 |
| `SP::cSPEditorUI::OnLoginResult` | 0x005dd360 | 0x005dd3a0 | exact | src/game/SPEditors/SPEditorUI.cpp:1980 |

**Publish gate**

- What the game does: CanPublish returns 1 when mUnk4b0 is set and either mUnk4b7 is set or the model's creator type is not zero (EditorUtils::GetCreatorType). It is a simple gate; the other fields are unnamed.
- What a mod could do: Allow or block publishing for specific creations; read the creator type to tag mod-made creatures.
- Luau API it suggests: `ribosome.on('editor.can_publish', fn) returning bool override`
- Value / difficulty: medium / medium. Access: read-field, hook.
- Data: Fields mUnk4b0 and mUnk4b7 (unnamed); creator type via EditorUtils::GetCreatorType on the save model key.
- Trust: Verified in code: the reviewer read the cited source. Read from source only; not tried in the game. Field names are unknown, so the meaning of the two flags is a guess. Review: Read CanPublish: true when flag +0x4b0 is set and (+0x4b7 is set or the creator type of the save model's key is 0). Offsets come from the header and may be wrong.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cAppModeEditorBase::CanPublish` | 0x00574d60 | 0x00574d60 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:9271 |

**Editor save writes model and thumbnail**

- What the game does: SaveSomething writes the editor model as a resource: it saves the model with cMWModel, gives the new ResKey3 a fixed secondary ID 0x1a99b06b, writes it through the resource manager, then flushes a factory and creates a ThumbRes with secondary ID 0xf43029a and writes it too. If either write fails, it releases and returns.
- What a mod could do: Observe or change saved models and thumbnails; add extra resources to every save; copy custom metadata into saves.
- Luau API it suggests: `ribosome.on('editor.save', fn(modelKey)); ribosome.on('editor.thumbnail', fn)`
- Value / difficulty: medium / medium. Access: hook, event, write-field.
- Data: Secondary IDs 0x1a99b06b (model) and 0xf43029a (thumbnail).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Read from source only; not tried in the game. The function name is a placeholder, and this batch row's status is complete-not-exact.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `'anonymous namespace'::cEditorCheat::Execute` | 0x00577650 | 0x00577650 | complete-not-exact | src/game/SPEditors/SPAppModeEditorBase.cpp:9972 |

**Editor model rename and description events**

- What the game does: SetName stores the model name and a filesystem-safe 'clean' name (invalid characters replaced, '!' turned to '_'), then posts message 0x7aa519dc with the model and name. SetDescription stores the description and posts 0x14418c3f with the model and text. SetChanged sets the changed flag.
- What a mod could do: Track and react to renames and description edits of the creature being edited. Read the clean filename of a model. Set the description of a creature from a script.
- Luau API it suggests: `ribosome.on('editor.modelRenamed', fn); ribosome.on('editor.descriptionChanged', fn); game.editor.setName(model, name)`
- Value / difficulty: medium / easy. Access: event, write-field, message.
- Data: Messages 0x7aa519dc (rename: arg0 model, arg1 name) and 0x14418c3f (description: arg0 model, arg1 text).
- Trust: Verified in code: the reviewer read the cited source. SaveResource (004af260) is stubbed in this decompile (returns false), so the save path is not visible here. SetChanged's effect was not traced. Code-read only; not tested in game. Review: Checked. SetName stores name, makes a clean name via MakeFileNameValid (flag 4) and replaces '!' with '_', then posts 0x7aa519dc with (model, name). SetDescription posts 0x14418c3f with (model, text). The naming UI listens to 0x14418c3f for description text (see name-entry finding).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorModel::SetName` | 0x004add60 | 0x004ae280 | exact | src/game/SPBake/SPEditorModel.cpp:275 |
| `SP::cSPEditorModel::SetDescription` | 0x004adf20 | 0x004ae440 | exact | src/game/SPBake/SPEditorModel.cpp:291 |
| `SP::cSPEditorModel::SetChanged` | 0x004adfc0 | 0x004ae4e0 | exact | match/synth/thiscall_byte_setter_od.cpp |

**Name entry filter and name-guard message handling**

- What the game does: cResourceFilter::IsValid returns true for resources in group 5 that pass a check (FUN_004f56f0 on the key's 16-bit field), which filters which resource keys the naming UI shows. The naming handler reacts to a name message (0x14418c3f) by matching the provider and setting the display text (a placeholder prompt is used when the text is empty). The naming DoMessage decides whether to accept editor messages (kind 1 with a name guard, kind 0x17 with name edit allowed or certain keys).
- What a mod could do: Change which assets are offered for naming, or react to names being set (for example to reject names, or to log custom parts).
- Luau API it suggests: `ribosome.hook('editor.nameFilter', fn); ribosome.on('editor.nameSet', fn)`
- Value / difficulty: low / medium. Access: hook, message, event.
- Data: Message IDs: 0x14418c3f (name message), kinds 1 and 0x17 in DoMessage, keys -0xe and 0x447060a. Resource group 5.
- Trust: Verified in code: the reviewer read the cited source. DoMessage is marked partial: the source says it is an approximate reconstruction of a large hash switch. The name guard's job is not named. Not tested in game. Review: Checked. cResourceFilter::IsValid is as described. But message 0x14418c3f is the DESCRIPTION message (posted by SetDescription), not a name message; the handler writes to window 0xaddc11ef, so the finding's 'name message' is wrong. Name message is 0x7aa519dc. DoMessage was not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cResourceFilter::IsValid` | 0x005bf8c0 | 0x005bf9c0 | exact | src/game/SPEditors/SPEditorNaming.cpp:502 |
| `SP::cSPEditorNaming::HandleMessage` | 0x005bf9d0 | 0x005bfad0 | exact | src/game/SPEditors/SPEditorNaming.cpp:527 |
| `SP::cSPEditorNaming::DoMessage` | 0x0064dbd0 | 0x0064db40 | partial | src/game/SPEditors/SPEditorNaming.cpp:862 |

**Random name generator with lexicons, length limits and digit rules**

- What the game does: cSPNameGenerator::Init loads the name lexicons from property lists. LoadStringList and LoadProperty read word lists (lower-cased on request). CreateRandomName picks words and joins them with format patterns (space, hyphen, digit suffix), and CreateRandomCompoundName builds compound names. GetName returns a name for a key.
- What a mod could do: Add a lexicon for a mod's new species, planet or tribe names, or hook GetName to supply custom names.
- Luau API it suggests: `names.addLexicon(kind, words); ribosome.hook(0x005ecf80, fn)`
- Value / difficulty: medium / medium. Access: tuning, hook, call.
- Data: name generator property group 0x0fd9c1e3 / 0x0461227d; lexicon property IDs 0x026efc90, 0x026efc89, 0x026efc92, 0x1204a915, 0x042c9060, 0x042c9065, 0x05527d05, 0x05527d06, 0x046a3e66, 0x046a3e56, 0x046a4abf, 0x046a3e75, 0x046a3e84, 0x05529c6a, 0x05529c6b, 0x04691528; string list resource type 0x24a0e52; flags 0x6664a3f and 0x6664a52.
- Trust: Verified in code: the reviewer read the cited source. The lexicon kinds (which property ID is for creatures, planets, or tribes) are not confirmed. Not tested in game. Review: Merged with the name generator limits finding (same Init function). Checked Init: it reads one property list (instance 0x0fd9c1e3, group 0x0461227d) and loads eight name lexicons (lists of words by property keys 0x026efc90, 0x026efc89, ...) plus a length range (0x0553c23a / 0x0553c24b, default 0 and 100), exactly-one-of characters (0x059346d9), duplicate suffixes (0x05944e2e) and an enable bool (0x0302842a). Because it is all property-list driven, a mod can change lexicons by overriding data files; no hook needed. Which lexicon is which kind is still unknown.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPNameGenerator::Init` | 0x005ec7c0 | 0x005ec840 | equivalent | src/game/SPEditors/SPNameGenerator.cpp:1863 |
| `cSPNameGenerator::CreateRandomName` | 0x005ebb00 | 0x005ebb80 | exact | src/game/SPEditors/SPNameGenerator.cpp:1417 |
| `SP::cSPNameGenerator::CreateRandomCompoundName` | 0x005eb540 | 0x005eb5c0 | equivalent | src/game/SPEditors/SPNameGenerator.cpp:1311 |
| `SP::cSPNameGenerator::CreateRandomName` | 0x005ec370 | 0x005ec3f0 | equivalent | src/game/SPEditors/SPNameGenerator.cpp:1725 |
| `SP::cSPNameGenerator::GetName` | 0x005ecf80 | 0x005ed000 | exact | src/game/SPEditors/SPNameGenerator.cpp:1957 |
| `SP::cSPNameGenerator::LoadFileForLexicon` | 0x005eb160 | 0x005eb1e0 | equivalent | src/game/SPEditors/SPNameGenerator.cpp:1220 |
| `SP::cSPNameGenerator::LoadLexicon` | 0x005ebe90 | 0x005ebf10 | equivalent | src/game/SPEditors/SPNameGenerator.cpp:1551 |

### Validity, complexity and limits

The editors decide whether a creation is allowed with a fixed list of tests that set bits in a validity set. Most limits come from property data of the editor configuration.

**Creature/building editor part rules and validity bits**

- What the game does: BuildPartMask (dev name CalculateModelValidity) computes a 128-bit validity mask. If app property 0x55d7ca1 is set (the editor limits cheat) it returns all zeros. Otherwise it starts from GetMask/GetDefaultMask and, per model, sets or clears bit 0x40000 (required-parts property 0x7a926123 fails CheckRequiredParts), bit 0x20 (property 0xf5cbe065 fails CheckBlockParts), bit 0x800 (byte at +0x4b1 nonzero and +0x4b2 zero), and for editor kinds 0x2b978c46 / 0x3d97a8e4 bit 0x400 when no block in the critical list is tagged 0xb00f0fec or 0x11b79301. GetEditorSaveability returns 0 ok, 1 or 2 (mask fails default or main mask), 3 or 4 depending on the +0x4b3/+0x4b4 flags, only when the cheat property is not set. HandleRects maps masks to a UI hint via ClassifyRects.
- What a mod could do: Read the current validity mask and the editor's save code; add custom part rules; show a custom hint for a failed rule; block saving of models that break a mod's rules.
- Luau API it suggests: `ribosome.editor.validity() -> bitset; ribosome.on('editor.validity_changed', fn); ribosome.editor.setRule(...) (hard)`
- Value / difficulty: high / medium. Access: read-field, hook, tuning.
- Data: Property IDs: 0x7a926123 (required parts), 0xf5cbe065 (block parts), 0x55d7ca1 (bool in app properties that disables checks, read by both BuildPartMask and GetEditorSaveability). Validity bits: 0x400, 0x800, 0x20, 0x40000. Hint dispatch: ClassifyRects result, UI hint via FUN_004f3c40.
- Trust: Verified in code: the reviewer read the cited source. Fields +0x2a8 (kind), +0x98, +0x24, +0x4b1-0x4b4 are used as raw offsets in the function body; they come from the header and may be wrong. Bit meanings inferred. Saveability return codes unnamed. Not tested in game. Review: Read BuildPartMask and GetEditorSaveability; corrected bit 0x800 condition, added the cheat-property early exit and that 3/4 depend on +0x4b3/+0x4b4.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cAppModeEditorBase::CalculateModelValidity` | 0x0057ac00 | 0x0057ac00 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:10467 |
| `SP::cAppModeEditorBase::GetEditorSaveability` | 0x0057aaa0 | 0x0057aaa0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:10447 |
| `SP::cAppModeEditorBase::GetModelValidity` | 0x00572190 | 0x005721a0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8210 |
| `cAppModeEditorValidityView::GetDefaultValidity` | 0x00572160 | 0x00572170 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8204 |
| `HandleRects` | 0x005721b0 | 0x005721c0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8216 |

**Model validity pass: whole-model check and reason codes**

- What the game does: CalculateValidity runs a fixed sequence of model tests (missing packs, unloadable blocks and textures, symmetry, limbs, scales, parts, paint, name, bounds, size, complexity, budget, stats, floating parts, end effectors) and sets bits in a 128-bit validity set; bStopOnFirstFailure can end early. The whole pass is skipped when app property 0x055d7ca1 is true. IsValid ANDs the set against a mask and returns true when no failing bit is left.
- What a mod could do: Read or force the list of reasons a creature/vehicle/building fails the editor, skip validation for testing, or report custom reasons in a mod editor build.
- Luau API it suggests: `ribosome.editor.validity(model) -> {reasons...}; ribosome.editor.set_validation_enabled(bool); ribosome.on('editor.validity', fn)`
- Value / difficulty: high / medium. Access: read-field,call,hook.
- Data: App property 0x055d7ca1 (bool, disables validation). Validity bit indices 0..28: TooComplex 0, OverBudget 1, Incomplete 2, UnloadableTextures 3, InvalidName 4, InvalidParts 5, InvalidParents 6, InvalidScales 7, OutOfBounds 8, TooSmall 9, NoMouth 10, NotPainted 11, StatsOutOfRange 12, HasFloatingParts 13, UnloadableBlocks 14, InvalidSymmetry 15, MissingPacks 16, HasZeroBlocks 17, InvalidPaint 18, IntersectingEndEffectors 19, BlankName 20, BadCharacters 21, TooSmallX/Y/Z/AbsoluteZ 22-25, FailedLoad 26, InvalidLimb 27, NoReason 28.
- Trust: Verified in code: the reviewer read the cited source. Bit meanings come from the enum in the decomp. Which callers read the bits through IsValid alone is not traced. The 0x055d7ca1 check returns an empty (all clear) set. Nothing tested in game. Review: Read CalculateValidity, IsValid and the bit enum (source lines 1158-1186): the enum indices match the finding. App property 0x055d7ca1 skip confirmed. IsValid ANDs two 128-bit sets (four 32-bit words) and returns true when no bit is left. Extra detail: bits 5 and 18 read a parts key (0xf5cbe065) and a paint key (0x7a926123) from the editor config; a missing config sets the bit. Tests run in a fixed order and stop early only when bStopOnFirstFailure is set. In the shipped build some tests are stubs (see the disabled-tests finding). Kept high: a hook on IsValid or CalculateValidity is a direct way to relax or tighten editor rules.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorModelValidity::CalculateValidity` | 0x004f3de0 | 0x004f3e00 | exact | src/game/SPBake/SPEditorValidity.cpp:3595 |
| `SP::cSPEditorModelValidity::IsValid` | 0x004f3d60 | 0x004f3d80 | exact | src/game/SPBake/SPEditorValidity.cpp:3586 |

**Complexity limit test**

- What the game does: TestComplexity sums per-block values over the model (cost from the model manager's GetComplexity, bone count, and three integer totals read from block properties) and compares them against limits in the model type's editor config property list: float cost cap 0x066f72ae (checked only when > 0), bone cap 0x0684a675, and three integer limits (0x9187aee3, 0x047c1d1b, 0x04dbc51f). Any overrun sets validity bit 0 (TooComplex). Blocks with property 0x02437197 set are skipped. Symmetric copies count double when 0x300dd020 is set. A missing config list or block property list fails the test with TooComplex.
- What a mod could do: Raise or lower creature/vehicle complexity caps, or report the live complexity number to a UI.
- Luau API it suggests: `ribosome.editor.complexity(model) ; ribosome.editor.set_complexity_limit(model_type, value)`
- Value / difficulty: high / medium. Access: read-field,tuning.
- Data: Properties 0x066f72ae (max cost, float), 0x300dd020 (symmetric counts double, bool); validity bit 0.
- Trust: Verified in code: the reviewer read the cited source. Property types read from the code's casts, not from game data. Local variable names in the decomp are placeholders (mid, t30, p), and which integer limit pairs with which total is not certain. Not tested in game. Review: Read TestComplexity. Correct: a missing editor config list, or a missing per-block property list, sets bit 0 and fails. The test is not just one cap: it checks several integer limits (0x9187aee3, 0x047c1d1b, 0x04dbc51f), the float cost cap 0x066f72ae (only when > 0), and a bone cap 0x0684a675, summing per-block values (blocks flagged 0x02437197 are skipped). Symmetric copies double only when 0x300dd020 is set and the block is not already a symmetric copy and has no 0xafff3a14 flag. Variable names in the decomp are placeholders and the pairing of limit vs total in the int checks looks scrambled, so which int limit guards which total is uncertain. Limits live in property data (editor config for the model type), so a tuning mod can also edit them through the property system; a hook on the function itself is the script route.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorModelValidity::TestComplexity` | 0x004f1350 | 0x004f1370 | exact | src/game/SPBake/SPEditorValidity.cpp:3023 |

**Disabled validity tests (shipped stubs)**

- What the game does: Three tests return true straight away in the shipped code. The original logic follows as dead code: vehicle stats in range (004f2610, bit 12), floating parts (004f3650, bit 13) and intersecting end effectors (004f31c0, bit 19). Since the game never sets these bits, models that break those rules pass.
- What a mod could do: Turn the checks back on with a hook or a patch, or use the dead-code logic as a reference for stricter custom validation.
- Luau API it suggests: `ribosome.editor.enable_test('floating_parts', true)`
- Value / difficulty: low / hard. Access: hook,write-field.
- Data: Validity bits 12, 13, 19; the dead code uses the vehicle weight property sums.
- Trust: Verified in code: the reviewer read the cited source. The source comments say these return true early in the shipped build. The dead code was not run, so the original rules are unverified. Review: Confirmed in source: FUN_004f2610 (called Vehicle weight test) returns true at the top; 004f3650 and 004f31c0 clear bits 13 and 19 and return true, with the old logic as dead code. Source calls 004f2610 a vehicle weight test (bit 12); finding said vehicle stats, close enough. Lowered to low: re-enabling needs rewriting the dead logic by hand, and the rules are unverified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorModelValidity::TestVehicleStatsInRange` | 0x004f2610 | 0x004f2630 | exact | src/game/SPBake/SPEditorValidity.cpp:3231 |
| `SP::cSPEditorModelValidity::TestFloatingParts` | 0x004f3650 | 0x004f3670 | complete-not-exact | src/game/SPBake/SPEditorValidity.cpp:3465 |
| `SP::cSPEditorModelValidity::TestEndEffectors` | 0x004f31c0 | 0x004f31e0 | complete-not-exact | src/game/SPBake/SPEditorValidity.cpp:3414 |

**Limb, parent and bounds tests**

- What the game does: TestParents (004ed320), TestLimbs (004ee9b0) and TestBounds (004ef190) check parent links, limb structure and the model's bounding box against the editor's limits and set InvalidParents, InvalidLimb and OutOfBounds. TestSymmetry, TestUnloadableBlocks and TestUnloadableTextures are dispatched by the same pass (addresses from the declarations at source lines 1192-1196).
- What a mod could do: Find out why a model is rejected, add extra limb rules, or check that a custom part stays in its box.
- Luau API it suggests: `ribosome.editor.validity_detail(model, 'bounds')`
- Value / difficulty: low / medium. Access: read-field,hook.
- Data: Validity bits 6, 8, 27; the model's block list and parent indices.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Test bodies not read. In CalculateValidity both the InvalidParents bit and the InvalidLimb bit run TestLimbs, so the exact bit each function sets was not confirmed. Not tested in game. Review: Only names and bit mapping read, not the test bodies. Note CalculateValidity calls TestLimbs for both the InvalidParents and the InvalidLimb bits, so TestParents (004ed320) is not the one behind bit 6 in that pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorModelValidity::TestParents` | 0x004ed320 | 0x004ed340 | exact | src/game/SPBake/SPEditorValidity.cpp:2426 |
| `SP::cSPEditorModelValidity::TestLimbs` | 0x004ee9b0 | 0x004ee9d0 | equivalent | src/game/SPBake/SPEditorValidity.cpp:2668 |
| `SP::cSPEditorModelValidity::TestBounds` | 0x004ef190 | 0x004ef1b0 | equivalent | src/game/SPBake/SPEditorValidity.cpp:2756 |

**Per-model budget test (gated list of model types)**

- What the game does: FUN_004f2210 is the budget check. Only 19 model type IDs are gated. For those types it reads the type's editor config property list, takes int property 0xb1b76a19 as the budget and compares it with a metric from FUN_004f21e0. Over budget sets bit 1 (OverBudget). Other types are never budget-checked.
- What a mod could do: Change or read per-type part/poly budgets, add budgets to new model types, or show the budget number in a UI.
- Luau API it suggests: `ribosome.editor.budget(model_type) ; ribosome.editor.set_budget(model_type, n)`
- Value / difficulty: medium / medium. Access: read-field,tuning,hook.
- Data: Property 0xb1b76a19 (int) in the editor config list for the model type; gated type IDs include 0x1a4e0708, 0xbc1041e6, 0x99e92f05, 0x8f963dcb and 15 more (see source line 3187).
- Trust: Verified in code: the reviewer read the cited source. The metric function FUN_004f21e0 is not in this batch and was not read. Budget values come from property data, which is not in the decomp source. Review: Read FUN_004f2210. Confirmed: 19 gated type ids (finding says 4 + 15 more, correct), budget is int property 0xb1b76a19 on the editor config list (type 9 check), compared by FUN_004f21e0(model, value); failing sets bit 1. Ungated types clear bit 1 and pass. Lowered to medium: budgets are property data anyway, and the metric function was not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorModelValidity::TestBudget` | 0x004f2210 | 0x004f2230 | equivalent | src/game/SPBake/SPEditorValidity.cpp:3184 |

**Size and scale limits**

- What the game does: TestSize checks the model's bounding box in X, Y, Z and absolute Z against minimums (default kMinSizeDefault, overridable per model type through the editor config list), setting TooSmall and per-axis bits. TestScales checks each entry's scale against a min and max read from property 0xf023ed73 (float) on the part list and sets InvalidScales.
- What a mod could do: Change minimum creature size or per-axis rules, or expose the size and scale checks as a mod hook.
- Luau API it suggests: `ribosome.editor.size(model) ; ribosome.editor.set_min_size(model_type, axis, value)`
- Value / difficulty: low / medium. Access: read-field,tuning.
- Data: Properties 0xf023ed73 (float scale limit); validity bits 7 and 9, 22-25; kMinSizeDefault (0x013f106c) default minimum.
- Trust: Verified in code: the reviewer read the cited source. kMinSizeDefault is FLT_MIN, a placeholder; real limits come from properties (0x538b032 and others). Max-scale branch of TestScales was not read. Not verified in game. Review: Read TestSize and part of TestScales (FUN_004ee560). TestScales reads 0xf023ed73 as a float from each entry-part property list and compares entry scale with a tolerance of about 1.5e-5; it fails the model when the part list is missing. kMinSizeDefault is FLT_MIN (0x013f106c) as stated, so per-axis minimums come from editor config properties (first read 0x538b032). Max-scale half not read. Lowered to low: same property-data route, nothing a script gains over editing properties.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorModelValidity::TestSize` | 0x004f01f0 | 0x004f0210 | exact | src/game/SPBake/SPEditorValidity.cpp:2924 |
| `SP::cSPEditorModelValidity::TestScales` | 0x004ee560 | 0x004ee580 | exact | src/game/SPBake/SPEditorValidity.cpp:2613 |

**Unknown parts and paints list for a model**

- What the game does: GetListOfUnknownPartsAndPaints takes a model key, loads the model and fills two output vectors with the parts and paints it uses that the editor's lists do not know. The editor's missing-expansion-pack page (ShowMissingExpansionPacks, 00671840) calls it and builds a store URL (?assetid=, ?blocks=, ?paints=) when online; offline it does nothing.
- What a mod could do: Find which mod parts or paints a shared creature needs, show a 'missing content' list, or auto-add missing packs.
- Luau API it suggests: `ribosome.editor.missing_content(model_key) -> {parts = {...}, paints = {...}}`
- Value / difficulty: high / easy. Access: call,hook.
- Data: Key vectors for parts and paints (EA::ResourceMan::Key).
- Trust: Verified in code: the reviewer read the cited source. Needs a loaded model key. Not tested in game. Review: Source read: GetListOfUnknownPartsAndPaints(const Key* modelKey, KeyVec* parts, KeyVec* paints) loads the model and fills two vectors; signature matches. Merged with the store-URL finding (ShowMissingExpansionPacks uses the same list). Bodies after the helper structs not read in full.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorModelValidity::GetListOfUnknownPartsAndPaints` | 0x004f5c60 | 0x004f5c80 | exact | src/game/SPBake/SPEditorValidity.cpp:3828 |
| `SP::cSPUIMissingExpansionPackPage::ShowMissingExpansionPacks` | 0x00671840 | 0x00671810 | equivalent | src/game/SPEditors/SPUIMissingExpansionPackPage.cpp:196 |

**Part validation warning selection**

- What the game does: GetWarning picks one of four warning IDs (0xf207647f, 0x7b355311, 0xb129f37e, 0xa1520d7f) from two flag sets. It returns the first whose warning check passes, keyed by a resource key (0xb1b104, 0x490f6945). CheckWarnings runs the check.
- What a mod could do: Show a custom warning for a mod's rule (for example a part limit), or read which warning the player would see.
- Luau API it suggests: `editor.warning(flags)`
- Value / difficulty: low / medium. Access: read-field, hook.
- Data: warning IDs 0xf207647f, 0x7b355311, 0xb129f37e, 0xa1520d7f; resource key 0xb1b104 / 0x490f6945; flags from GetPartFlags.
- Trust: Verified in code: the reviewer read the cited source. CheckWarnings (called by GetWarning) was not located or read, so the actual warning rules are not confirmed. Not tested in game. Review: Checked GetWarning: picks id by two flag masks (four ids as stated) and returns it if CheckWarnings passes for key (id, 0xb1b104, 0x490f6945). Matches the finding; it returns one id, not 'first whose check passes'.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorUI::GetWarning` | 0x005dd860 | 0x005dd8a0 | equivalent | src/game/SPEditors/SPEditorUI.cpp:2099 |

**Planar interpenetration and invalid-block cleanup**

- What the game does: DoOnMouseMove casts a ray from the mouse into the world, takes the dragged block's position, and checks it against the model within a maximum length of 6.0 and a tolerance of 2.0 to decide whether the block is outside. OnMouseUp sets the symmetry sign of blocks with no socket to -2 and deletes invalid blocks from the pile.
- What a mod could do: Change how far a part can interpenetrate or be placed, or hook the invalid-block check to forbid or allow certain placements.
- Luau API it suggests: `ribosome.hook('editor.canPlaceBlock', fn)`
- Value / difficulty: medium / medium. Access: hook, tuning.
- Data: Constants: max length 6.0, tolerance 2.0 (in code). Symmetry sign set to -2. Message 0x16d0daed.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Constants are hard-coded here, not from tuning. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `PlanarInter::DoOnMouseMove` | 0x005b4340 | 0x005b4440 | equivalent | src/game/SPEditors/SPEditorManipulationPlanarInterpenetration.cpp:288 |
| `PlanarInter::OnMouseUp` | 0x005b4170 | 0x005b4270 | exact | src/game/SPEditors/SPEditorManipulationPlanarInterpenetration.cpp:253 |

**Content validation summary per block**

- What the game does: cContentValidationSummarizer keeps a linked tree of validation summaries (Attach, RefreshLinks, Detach) and finds entries by a type code (0x16, 0x17, 0x1A, 0x1B, 0x1C, 0x1D, 0x2B, 0x35) in one of several vectors. The summary keys are built from the owner's key and the type.
- What a mod could do: Read which validation problems the editor reports for a creature, or add a custom check that uses the same summary.
- Luau API it suggests: `creature.validationProblems(key)`
- Value / difficulty: medium / medium. Access: read-field, call.
- Data: validation type codes 0x16, 0x17, 0x1A, 0x1B, 0x1C, 0x1D, 0x2B, 0x35.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Name conflict: 0x00438f20 is GetKey in the code but GetModelForSymmetrySign in the TSV, so the mapping is unresolved. The type code meanings are inferred from the switch. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cContentValidationSummarizer::Attach` | 0x004388b0 | 0x00438d70 | exact | src/game/SPBake/SPEditorBlock.cpp:4999 |
| `SP::cSPEditorBlock::GetModelForSymmetrySign` | 0x00438f20 | 0x004393e0 | exact | src/game/SPBake/SPEditorBlock.cpp:5125 |

**Mark invalid blocks**

- What the game does: EditorUtils::MarkInvalidBlocks (004a6d20) walks blocks and flags the invalid ones for the editor's warnings.
- What a mod could do: Find and mark bad blocks in a model from script, for example after a mod part is loaded.
- Luau API it suggests: `ribosome.editor.mark_invalid_blocks(model)`
- Value / difficulty: low / easy. Access: call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The exact criteria are in the function body and were not traced fully.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorUtils::MarkInvalidBlocks` | 0x004a6d20 | 0x004a7230 | exact | src/game/SPBake/_at_004a6d20.cpp:8 |

**Editor complexity fraction of a block list**

- What the game does: GetComplexityFraction(blocks) sums, over all entries of all blocks, mBakeCost and mCost; it returns max(bakeSum*0.001, costSum*0.0002). The editor uses the result as its complexity meter value (the limits cheat text says creations that break the limits are not pollinated).
- What a mod could do: Read the complexity score of a creature in the editor and enforce or display a custom limit.
- Luau API it suggests: `editor.complexityFraction(blocks) ; ribosome.on('editor.complexity', fn)`
- Value / difficulty: medium / medium. Access: call, read-field.
- Data: Argument is BlockPtrVector. SSE, fast-float build flags in the comment.
- Trust: Verified in code: the reviewer read the cited source. The body is in SPAppModeEditorBase.cpp:8395, not at the cited declaration line. The meaning of mBakeCost/mCost entries is not decoded. Not tested in game. Review: Found and read the body (cited line is only a declaration); replaced the guess with the real formula. Value lowered to medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `GetComplexityFraction` | 0x00572b30 | 0x00572b30 | exact | src/game/SPGonzago/_at_00572580_b.cpp:223 |

**Complexity meter value and display**

- What the game does: The complexity meter takes a percentage (clamped 0 to 1 and shown as 0 to 100) and sets it on a bar. Update pulses the bar's color for the highlight using the highlight RGB and step time when the highlight is on, then restores the base color. The complexity value itself comes from the ComplexityManager (used by CanAffordWithReason).
- What a mod could do: Read or set the complexity percent shown to the player; show a custom warning when complexity is high; restyle the meter.
- Luau API it suggests: `game.editor.complexity() / game.editor.setComplexityDisplay(0.75)`
- Value / difficulty: low / medium. Access: read-field, write-field, call.
- Data: Bar window ID 0x10edf11; rollover message 0x522f9cd (show) and 0x522f9ce (hide); rollover target ID 0x31e56741; globals g_stepTime and g_highlightRGB.
- Trust: Verified in code: the reviewer read the cited source. Does not state where the true complexity value comes from (ComplexityManager). The HandleMessage message IDs are read from the code, not from names. Not tested in game. Review: Checked SetComplexityPercent: clamps to 0..1, stores it and resizes a bar rect. Value computed elsewhere. Value low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorComplexityMeter::SetComplexityPercent` | 0x005a7410 | 0x005a74d0 | exact | src/game/SPEditors/SPEditorComplexityMeter.cpp:416 |
| `SP::cSPEditorComplexityMeter::Update` | 0x005a7220 | 0x005a72e0 | equivalent | src/game/SPEditors/SPEditorComplexityMeter.cpp:343 |
| `cEditorPanel::HandleMessage` | 0x005a7380 | 0x005a7440 | exact | src/game/SPEditors/SPEditorComplexityMeter.cpp:393 |

**Editor complexity limits and per-tool model allowance**

- What the game does: cEditor::IsLimitAllowed returns the limits object's mbAllow flag (true when no limits object exists). IsOverLimit reads mbOverLimit. CanUseModel decides whether a model type may be used in the current editor configuration, by switching on GetEditorConfig() (for example config 0xa56567f7 allows a fixed list of model type IDs, which is an exception list). The 'limits' cheat (cEditorLimitsCheat) is documented in its description string as toggling complexity limits on or off, and warns that creations which break them will not be pollinated.
- What a mod could do: Turn limits off for testing; list or change the allowed model types per editor; warn or refuse on over-limit creations; log over-limit events.
- Luau API it suggests: `game.editor.limits.allowed(); game.editor.limits.set(false); ribosome.on('editor.over_limit', fn)`
- Value / difficulty: medium / easy. Access: read-field, write-field, tuning, hook.
- Data: Config ID 0xa56567f7 and its model type exception list (0x9ea3031a, 0x372e2c04, 0xccc35c46, 0x65672ade, 0x4178b8e8). Fields mpLimits->mbAllow and mpLimits->mbOverLimit. Cheat description: '[on | off]'. The cheat's registered name is not in this batch.
- Trust: Verified in code: the reviewer read the cited source. Read from source only; not tried in the game. Name of the limits cheat was not found in these files. mbAllow may control more than the complexity limit. Review: Checked. IsLimitAllowed returns mpLimits->mbAllow (true with no limits). CanUseModel is not a plain 'allowed' test: it sets result true when the model's remapped type differs from the editor config, sets it false for listed exception types per config, then if bypass or !result it returns IsSpecialKey(...) of the keys. Return meaning is therefore unclear and the finding's 'allows a fixed list' reading may be reversed. Limits cheat description string is real (line 8425). Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cEditor::IsLimitAllowed` | 0x00573050 | 0x00573050 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8492 |
| `cEditor::CanUseModel` | 0x00573070 | 0x00573070 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:8500 |
| `cAppModeEditorBase::IsOverLimit` | 0x00573950 | 0x00573950 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8744 |
| `cEditorLimitsCheat::GetDescription` | 0x00572cd0 | 0x00572cd0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8422 |
| `cEditor::GetEditorConfig` | 0x005723d0 | 0x005723e0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8267 |

**Editor limit meter and limit modes**

- What the game does: UpdateLimitMeter picks a limit mode from the game mode and from whether the community has a city: 3 or 4 in space mode, 2 in the city-style modes, and 1 otherwise. When the mode changes it releases the old sellback rollover and sets up the new meter.
- What a mod could do: Read or change the editor's object limit mode, or show the limit differently.
- Luau API it suggests: `game.editor.limitMode(); ribosome.on('editor.limit', fn(mode) end)`
- Value / difficulty: medium / medium. Access: read-field, write-field, hook.
- Data: Community slot property 0xee9b2232 (city). Limit mode values 1 to 4. Sellback rollover field mpSellback_7c.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Meaning of each mode number is inferred. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommunityEditor::UpdateLimitMeter` | 0x00d0a1e0 | 0x00d0a220 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:5016 |

**Building limit meter**

- What the game does: cBuildingLimitMeter::Init sets up the meter widget that shows how many buildings a city is allowed, attached to a parent window. The limit values are from elsewhere.
- What a mod could do: Change the meter's text or position from a mod UI.
- Luau API it suggests: `game.ui.building_limit_meter()`
- Value / difficulty: low / easy. Access: call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The limit data source is in another file. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `$E207` | 0x00d070f0 | 0x00d07130 | exact | src/game/SPGonzago/SPBuildingLimitMeter.cpp:52 |

**Cast panel row limits in the Adventure Creator palette**

- What the game does: Scn::Setup builds the Adventure Creator cast panel (CastPanel and its palette UI), then walks the palette categories: the first seven are padded to 6 rows each, category 7 to 48 (0x30) rows, later categories are skipped. The limits are constants in code.
- What a mod could do: Know or patch how many rows the Adventure Creator cast palette shows per category.
- Luau API it suggests: `game.sporepedia.feedLimits() (read only, or a tuning override)`
- Value / difficulty: low / medium. Access: read-field, tuning.
- Data: Category index threshold 7; limits 6 and 0x30.
- Trust: Verified in code: the reviewer read the cited source. Name comes from the decomp file, which is misleading: the code is the scenario cast panel. Limits are constants, so changing them needs a patch. Not tried in game. Review: Read Scn::Setup (SPUIFeedEdit.cpp:3891). Correction: despite the file it is the Adventure Creator cast-panel setup (CastPanel/PaletteUI under Simulator/Scenario), not the feed editor. The loop pads the first 7 palette categories to 6 rows and category 7 to 0x30 rows (rows, not items); later ones are skipped.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `Scn::Setup (feed editor palette region)` | 0x00ed3c00 | 0x00ed3b10 | equivalent | src/game/SPEditors/SPUIFeedEdit.cpp:3891 |

**Cell upgrade parts auto-fill (max 15)**

- What the game does: EditorValidity::AddCellUpgradeParts looks at the cell key. Head, body, limb and creature cells each collect their current upgrade slots, then add parts from the object template database until the cell has 15 parts (kMaxUpgradeParts). It repeats a few rounds with extra constraints per cell kind. EditorValidity::Tick is a timed state machine that runs the upgrade step, fades, and shows validity.
- What a mod could do: Change the part limit (15), add a cell kind, or hook the auto-fill to add custom parts or check validity.
- Luau API it suggests: `ribosome.on('editor.upgradeParts', fn(cell, parts) -> parts) / ribosome.editor.maxParts`
- Value / difficulty: medium / hard. Access: hook, tuning, write-field.
- Data: Cell keys kCellUpgradeHead 0x1654c00 and alt, body, limb, creature; kMaxUpgradeParts 15; constraint IDs 0x02dc9d1e, 0x02dd90af, 0x03cc89b1; state machine fields mState, mField450, mCancelled.
- Trust: Verified in code: the reviewer read the cited source. Status complete-not-exact; the reconstruction is smaller than the original. Constraint ids' meanings are inferred. kMaxUpgradeParts is a constant in code (not a property), so changing it needs a code patch or hook. Not tested in game. Review: Read AddCellUpgradeParts and Tick. Confirmed: per cell kind (head, head-alt, body, limb, creature) it collects current slots, then adds template-DB parts for 1 to 3 rounds (head 1, body 2, limb/creature 3) until kMaxUpgradeParts. Correction: it does not guarantee reaching 15; rounds are capped and limited by missing count. Cell kinds are game-mode style ids (kCellUpgradeHead 0x1654c00). Lowered to medium. The max 15 is a compile-time constant, so changing it needs a patch, not a property.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EditorValidity::AddCellUpgradeParts` | 0x00e44d20 | 0x00e44d20 | complete-not-exact | src/game/SPGonzago/_at_00e40000.cpp:1847 |
| `EditorValidity::Tick` | 0x00e45460 | 0x00e45460 | exact | src/game/SPGonzago/_at_00e40000.cpp:1922 |

**Population needed to unlock buildings in the colony editor**

- What the game does: In Activate, for a civilization-stage city (not in space, not a tribe) the editor reads the city's creature count (city->GetCreatureCount) and compares it with three tuning values in the 'CommunityEditor' property list: RequiredPopulationForFactory (default 30), RequiredPopulationForTurret (default 40) and RequiredPopulationForEntertainment (default 50). Building types below their threshold (ids 0x51fbb249, 0x9f6db313, 0x36f60725) are put in a list passed to UnlockItems for palette 0xdcc387f5, so they appear locked. Colony/space cities use a different fixed list.
- What a mod could do: Change the population needed for each building type, or add unlock rules.
- Luau API it suggests: `game.editor.requiredPopulation('turret')`
- Value / difficulty: medium / easy. Access: tuning, read-field.
- Data: Tuning IDs RequiredPopulationForTurret (default 40), RequiredPopulationForFactory (30), RequiredPopulationForEntertainment (50). Palette tuning PaletteIDColony, PaletteIDCityMilitary, PaletteIDCityCultural, PaletteIDCityEconomic, PaletteIDTribeHerbivore, PaletteIDTribeCarnivore (defaults 0x44, 0x41, 0x42, 0x43, 0x41, 0x41). Buildings ColonyLand, ColonyAir, House, Space_Turret, Turret.
- Trust: Verified in code: the reviewer read the cited source. Applies only to civ-stage cities, not tribes or space colonies. The thresholds are tuning data, so a data mod can already change them; a script hook is only needed for new rules. Not tested in game. Review: Read Activate; confirmed 30/40/50 defaults and tuning keys, found it is city-only and non-space. Value lowered since the thresholds are plain tuning data.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommunityEditor::Activate` | 0x00d0e170 | 0x00d0e170 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:6084 |

**Resource ownership check (creator metadata)**

- What the game does: GetCreatorType looks up a resource's metadata with type 0x30bdee3 and reads a 64-bit field from it, returning true when the field is set (not -1). The meaning of the field was not established.
- What a mod could do: Possibly detect whether a creature was made by a particular creator type. Unclear until traced.
- Luau API it suggests: `none suggested`
- Value / difficulty: low / medium. Access: read-field, call.
- Data: Metadata type 0x30bdee3.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The returned field is not identified. The function name suggests a creator type, but the body only tests a 64-bit value. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorUtils::GetCreatorType` | 0x00641900 | 0x006418f0 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:12935 |

### DNA, costs and the editor economy

Parts cost DNA or other resources, and placed objects in the community editors have a cost and a refund. These functions are where a mod could change prices, refunds and affordability.

**Editor affordability check for a part, with reason text**

- What the game does: CanAffordWithReason(key, reason*) reads the part's property list and runs resource checks through CanAfford(type, amount). Type 1 uses int property 0x3c652302 times 2 and type 2 uses 0x51fa9dfa times 2; both are enforced only when the 'limited' flag is set (limited = app property 0x677d3ea is false). Type 3 amount is count*2, where count comes from property 0x4dbcdd2 when kind property 0x2196ad5 equals 0xc9db779b, else 1 (0 if property 0x4460b63 >= 2); it is NOT gated by 'limited'. Type 5 is a fixed 2, also not gated. Type 4 is ceil(complexity*2) from ComplexityManager, gated by 'limited'. Each of these failures fills the 'cant afford' title/text/image and returns 3. Finally type 0 uses uint property 0x2166464 as a direct cost; failure returns 2 with a blocking flag. Success returns 1.
- What a mod could do: Remove or change part costs and complexity limits, let mods show a custom reason, or make a part free in the editor. A hook could return a different affordability result for a given part key.
- Luau API it suggests: `ribosome.hook('editor.canAfford', function(partKey, reason) ... return 1 end) or game.editor.setCostScale(...)`
- Value / difficulty: high / medium. Access: hook, tuning.
- Data: Property IDs: 0x3c652302, 0x51fa9dfa (int costs), 0x2196ad5 (type key), 0xc9db779b (type value), 0x4dbcdd2 (count), 0x4460b63 (n >= 2 gives count 0), 0x2166464 (uint cost). 'limited' = sAppProperties BoolProp 0x677d3ea. Reason text via string table IDs 0x496bfb26 with 0x101/0x102/0x201/0x202, image 0x22c4855f. Return codes 1 ok, 2 blocking, 3 limited.
- Trust: Verified in code: the reviewer read the cited source. The original text said types 1-4 are gated; in code types 1, 2 and 4 are gated and 3 and 5 are not. The meaning of types 0-5 is inferred. Not tested in game. Review: Read function body; corrected which checks are gated by 'limited', the type 3 count rule and the return codes (1 ok, 2 blocking cost, 3 otherwise).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorAppEconomy::CanAffordWithReason` | 0x0059e580 | 0x0059e580 | exact | src/game/SPEditors/SPEditorAppEconomy.cpp:279 |

**Object cost and sellback refund rules**

- What the game does: GetObjectCost(obj, bRefund, typeKey) returns a price for a placed object. It looks up four component kinds on the object (slots keyed 0x436f315, 0xe9cb8ba, 0x116d858, 0x137e8e0). For the first two, a refund of an object in damage state 2 is 0; otherwise the cost is the component's cost, and for a refund of a flagged object it is multiplied by a factor from FUN_00cf74c0()/GetTerrainEditModeHeight (name looks misassigned). The third kind looks the cost up from a table by id and, on refund, scales it. The fourth kind uses the tuning value CommunityEditor/CivicObjectCost (default 10). EndObjectPlacement uses it for sell-back.
- What a mod could do: Change refund amounts when a player sells a building back, or make refunds free for certain objects.
- Luau API it suggests: `ribosome.on('editor.refund', fn(obj, amount) return amount end)`
- Value / difficulty: high / medium. Access: hook, read-field.
- Data: Damage state value 2. Sellback rollover. Refund flag bRefund.
- Trust: Verified in code: the reviewer read the cited source. Refund factor function name is probably wrong (GetTerrainEditModeHeight). Third-kind branch has a self-cancelling double assignment from decompiler output. Not tested in game. Review: Read the first branches and the civic cost branch; refund-at-damage-2 claim confirmed, added the four kinds and the CivicObjectCost tuning key.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommunityEditor::GetObjectCost` | 0x00d0abd0 | 0x00d0ac10 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:5314 |
| `cCommunityEditor::GetSelectedCost` | 0x00d0a3f0 | 0x00d0a430 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:5093 |

**DNA budget and block purchase**

- What the game does: PurchaseBlock checks block price (mPrice > 0), reads two editor config properties (0xb3a88b0b and 0xd3a86350, the second read as a key instance), and then calls mBudget->PurchaseBlock(block, 0). The DNA budget lives in the cSPEditorBudget object. Two cheats add 150 DNA to the budget: cEditorBudgetCheat::ParseLine and cEditorAddDNACheat::Execute (which calls AddDNA on the editor). The cheat names 'addDNA', 'toggleeditorbackground' and 'colladaexport' are removed in Shutdown.
- What a mod could do: Give the player DNA from a mod or a challenge; change block prices; reward purchases; read the remaining DNA budget.
- Luau API it suggests: `game.editor.budget.addDNA(n); game.editor.budget.fraction(); game.editor.purchase(block)`
- Value / difficulty: medium / medium. Access: call, read-field, write-field, message.
- Data: Cheat 'addDNA' adds 150 DNA through AddDNA(0, 150). Property 0xb3a88b0b, 0xd3a86350 (config instance). Shutdown removes cheats 'addDNA', 'toggleeditorbackground', 'colladaexport'.
- Trust: Verified in code: the reviewer read the cited source. Read from source only; not tried in the game. Budget logic is inside cSPEditorBudget, which is outside this batch, so the real DNA math is not confirmed here. Review: Checked. PurchaseBlock reads two config properties but the result is not used afterwards (dead reads); it only calls mBudget->PurchaseBlock(block, 0) when block exists. cEditorBudgetCheat::ParseLine calls mBudget->AddDNA(0,150) only if the editor is active; cEditorAddDNACheat::Execute calls mpEditor->AddDNA() with no amount shown, so the 150 figure belongs to the budget cheat only. Shutdown removes cheats addDNA, toggleeditorbackground and colladaexport. DNA math is in cSPEditorBudget.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cAppModeEditorBase::PurchaseBlock` | 0x00574850 | 0x00574850 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:9151 |
| `cEditorBudgetCheat::ParseLine` | 0x00576bb0 | 0x00576bb0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:9682 |
| `'anonymous namespace'::cEditorAddDNACheat::Execute` | 0x00576c10 | 0x00576c10 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:9695 |
| `SP::cAppModeEditorBase::Shutdown` | 0x00576c50 | 0x00576c50 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:9706 |
| `cAppModeEditorBase::GetBudgetFraction` | 0x005745c0 | 0x005745c0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:9104 |
| `SP::cAppModeEditorBase::RestartEffects` | 0x005744b0 | 0x005744b0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:9068 |

**Editor economy changed message**

- What the game does: SendChangedMessage posts message 0x3150c27 to the message server, owned by the editor economy object. Nothing in this file says what changed; it is a notification.
- What a mod could do: React when the editor's economy state changes, for example to update a custom HUD or log part budget changes.
- Luau API it suggests: `ribosome.on('editor.economyChanged', fn)`
- Value / difficulty: low / easy. Access: event, message.
- Data: Message ID 0x3150c27 (posted via PostMessage with a payload struct whose owner is the economy object).
- Trust: Verified in code: the reviewer read the cited source. Payload layout is partly unknown (f8, v0, v1 fields). Only the post is seen here; the receivers were not checked. Not tested in game. Review: Checked: SendChangedMessage posts 0x3150c27 with the economy as owner; the budget handler listens to it and refreshes wealth. Value lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorEconomy::SendChangedMessage` | 0x005a7840 | 0x005a7900 | exact | src/game/SPEditors/SPEditorEconomy.cpp:30 |

**Editor wealth HUD and per-part affordability flag**

- What the game does: cSPEditorBudget.Init builds a budget widget from a layout, registers handlers for three messages, and keeps a short history of wealth values. On a wealth-change message it updates the difference from the start value. On an affordability message it looks up a part, asks the economy whether it can be afforded, and sets or clears an internal flag. A third message clears that flag.
- What a mod could do: Show a custom budget, or disable or highlight parts that cost more than the current wealth. Could also read the wealth history for a chart.
- Luau API it suggests: `ribosome.on('editor.wealthChanged', fn) and ribosome.editor.canAfford(partKey)`
- Value / difficulty: medium / medium. Access: message, read-field, event.
- Data: message ids 0x3150c27 (wealth changed), 0x522f9cd (check part affordability), 0x522f9ce (clear flag); currency is a char in the widget; wealth history array at +0x58; affordability flag at +0x70.
- Trust: Verified in code: the reviewer read the cited source. Message meanings are inferred from the handler bodies. Affordability returns a reason code where 2 means affordable, inferred from the comparison. Not run in game. Review: Checked HandleMessage and Init. 0x3150c27 (economy changed, if owner matches) updates the actual wealth and a difference float; 0x522f9cd looks up a part and sets flag at +0x70 when CanAffordWithReason == 2; 0x522f9ce clears it. Offsets (+0x58, +0x70, +0x10) come from raw casts in the decompile; not verified against the class header.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorBudget::Init` | 0x00457af0 | 0x00457fc0 | exact | src/game/SPBake/SPEditorBudget.cpp:252 |
| `cSPEditorBudget::HandleMessage` | 0x004579a0 | 0x00457e70 | exact | src/game/SPBake/SPEditorBudget.cpp:205 |
| `SP::cSPEditorBudget::Update` | 0x004582b0 | 0x00458780 | equivalent | - |
| `SP::cSPEditorBudget::Shutdown` | 0x004581d0 | 0x004586a0 | exact | src/game/SPBake/SPEditorBudget.cpp:328 |
| `SP::cSPEditorBudget::AsInterface` | 0x00457950 | 0x00457e20 | exact | src/game/SPBake/SPEditorBudget.cpp:187 |

**Part prices shown in the editor palette**

- What the game does: The palette item rollover reads a price from the item's property list (property 0x2166464), formats it with the currency symbol, and shows it only when the item is locked or unlocked and the price is above zero. SetItem passes the item's unlock state and economy info to the rollover.
- What a mod could do: Set or show prices for mod parts through the property list. Read the price a part shows.
- Luau API it suggests: `editor.partPrice(itemKey) ; editor.setPartPrice(itemKey, n)`
- Value / difficulty: medium / easy. Access: read-field, write-field.
- Data: Price property 0x2166464 (int). Currency symbol from the palette info. Economy object cSPEditorEconomy.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The rollover only displays the price. Charging is in the unlock call (cost), so the two may disagree. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPPaletteItemRollover::Show` | 0x005ed750 | 0x005ed7d0 | equivalent | src/game/SPEditors/_at_005e0000.cpp:2010 |
| `SP::cSPUIPropertyLayout::SetItem` | 0x005ee480 | 0x005ee500 | exact | src/game/SPEditors/_at_005e0000.cpp:2223 |
| `SP::cSPEditorVerbIconData::GetIconDescription` | 0x005e5d40 | 0x005e5d70 | exact | src/game/SPEditors/_at_005e0000.cpp:1976 |

**ZCorp creature score**

- What the game does: ScoreCreatureForZCorp computes a 0-255 score for the model in the editor. It takes the model's bounding box, finds the largest extent, and scales by a property (0x542ed1b, default 1.0). For each block it uses the paint score (flag 7), part scale factor (flag 11), or cost divided by a per-part property (0xfba614, default 1.0). The score is the minimum of these, times 100, clamped to 255.
- What a mod could do: Change how creatures are scored for the ZCorp award or similar; read the score for a mod's leaderboard.
- Luau API it suggests: `game.editor.scoreForZCorp(); ribosome.tuning.set('zcorp.scale', v)`
- Value / difficulty: medium / easy. Access: read-field, tuning, call.
- Data: Property 0x542ed1b (scale, default 1.0); property 0xfba614 (per-part divisor, default 1.0); flags 7 and 11 on blocks.
- Trust: Verified in code: the reviewer read the cited source. Read from source only; not tried in the game. What ZCorp refers to in the game is not confirmed from these files. Review: Read ScoreCreatureForZCorp: the minimum per-block score, 100 at most, scaled by model size, returned as min*100 capped at 255. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cAppModeEditorBase::ScoreCreatureForZCorp` | 0x00574b40 | 0x00574b40 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:9235 |

**Editor menu commands for buying and leaving**

- What the game does: DeclareMenuCommands registers seven named commands with the game input manager: CommunityEditorDeactivate, CommunityEditorBuyBuilding, CommunityEditorBuyAnchor, CommunityEditorBuyOrnament, CommunityEditorBuyTribeTool, CommunityEditorBuyVehicle, and CommunityEditorExited. Each has its own numeric ID. SetupShoppingUI builds the shopping window.
- What a mod could do: Bind a key or menu entry to a buy action, or trigger a purchase, through these commands.
- Luau API it suggests: `ribosome.hotkey('CommunityEditorBuyVehicle', fn() end)`
- Value / difficulty: low / easy. Access: message, call, hotkeys.
- Data: Command IDs 0x3e80 (Deactivate), 0x3e81 (BuyAnchor), 0x3e82 (BuyBuilding), 0x3e83 (BuyOrnament), 0x3e84 (BuyTribeTool), 0x3e85 (BuyVehicle), 0x3e86 (Exited).
- Trust: Verified in code: the reviewer read the cited source. Whether the commands are bound by default or only exposed needs checking in the input manager. Needs testing in game. Review: Checked: the seven strings are registered with the game input manager with ids 0x3e80..0x3e86 (0x3e80 Deactivate, 0x3e82 BuyBuilding, 0x3e81 BuyAnchor, 0x3e83 BuyOrnament, 0x3e84 BuyTribeTool, 0x3e85 BuyVehicle, 0x3e86 Exited). Only registration seen, so binding a key is plausible but not demonstrated. Value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommunityEditor::DeclareMenuCommands` | 0x00d08930 | 0x00d08970 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:4399 |
| `SP::cCommunityEditor::SetupShoppingUI` | 0x00d08b50 | 0x00d08b90 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:4478 |

**Sell-back price rollover for attached and detached parts**

- What the game does: Show writes a text and a price (with the currency symbol) into the rollover and shows it. The detached version does the same for parts not on the model. A no-funds background is used when the player cannot afford the sale.
- What a mod could do: Read the price shown when a part is sold back, or change the text shown for a custom part.
- Luau API it suggests: `ribosome.on('editor.sellback.show', fn) with price`
- Value / difficulty: low / easy. Access: hook, read-field.
- Data: currency char; price passed as int; fonts from the layout.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Partial function reads. Where the price comes from is in another file. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorSellBackRollover::Show` | 0x005cc750 | 0x005cc800 | partial | src/game/SPEditors/SPEditorSellBackRollover.cpp:92 |
| `SP::cSPEditorSellBackDetachedRollover::Show` | 0x005cc120 | 0x005cc210 | partial | src/game/SPEditors/SPEditorSellBackDetachedRollover.cpp:153 |
| `SP::cSPEditorSellBackRollover::Init` | 0x005cc5a0 | 0x005cc690 | exact | src/game/SPEditors/SPEditorSellBackRollover.cpp:42 |

**Delete invalid parts and cost message**

- What the game does: DeleteInvalidBlocks marks invalid blocks, plus the symmetric partners of any marked block, for deletion, removes them from the model (temporarily turning symmetry off), and if anything was deleted it sends message 0xf058b0f2 with the total cost of the removed parts and the centre of the removed set.
- What a mod could do: Show how much a cleanup cost, or where it happened. Hook the delete to log removed parts or adjust cost. Run the cleanup from a script.
- Luau API it suggests: `ribosome.on('editor.partsRemoved', fn) with {cost, center}; game.editor.deleteInvalidParts(model)`
- Value / difficulty: medium / medium. Access: event, message, call, hook.
- Data: Message 0xf058b0f2 with params: [0] total cost (int), [1..3] centre x, y, z (float).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Which parts count as invalid is decided by code outside this batch (the validity module). Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorUtils::DeleteInvalidBlocks` | 0x004a6f10 | 0x004a7420 | equivalent | src/game/SPBake/SPEditorManipulationUtilities.cpp:11646 |

**Palette planner: cost display, lock level and New/Edit/Load buttons**

- What the game does: UpdateButtonStatus enables the New/Edit buttons only when the planner is editable, not locked and an image is chosen; the Load button is enabled whenever editable and unlocked. It shows the cost window unless an economy exists and either no model is chosen or the economy's IsItemAvailable is false. UpdateCost checks the economy's CanAfford against the item cost. The lock level and rollover parts were not opened.
- What a mod could do: Change what a palette item costs or when it is locked, make a new part look locked or free, or read whether the player can afford an item.
- Luau API it suggests: `ribosome.on('palette.itemOpened', fn(item)) / game.economy.canAfford(itemKey) / ribosome.setPaletteLockLevel(itemKey, level)`
- Value / difficulty: medium / medium. Access: read-field, write-field, hook, tuning.
- Data: Window IDs 0x4a1cb6b (new), 0x4a1cb6c (edit), 0x4a1cb6d (load), 0x6443438 (cost window); money strings kSwatchMaterialCost, kSwatchMaterialLocked (0x0151c414, 0x0151c418); properties read: ShowCost (bool) and LockedLevel (int); economy calls IsItemAvailable and CanAfford.
- Trust: Verified in code: the reviewer read the cited source. UpdateButtonStatus only hides the cost window; it does not change prices. What the economy charges is in the economy classes. Not tested in game. Review: Read UpdateButtonStatus; button and cost-window logic confirmed, but price changes would need the economy functions (see CanAffordWithReason). Value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPSwatchPlanner::UpdateButtonStatus` | 0x005f1110 | 0x005f1190 | exact | src/game/SPEditors/SPSwatchPlanner.cpp:1068 |
| `SP::cSPSwatchPlanner::Init` | 0x005f1960 | 0x005f19e0 | equivalent | src/game/SPEditors/SPSwatchPlanner.cpp:1329 |
| `SP::cSPSwatchPlanner::DoMessage` | 0x005f16d0 | 0x005f1750 | equivalent | src/game/SPEditors/SPSwatchPlanner.cpp:1258 |
| `SP::cSPSwatchPlanner::OnRollover` | 0x005f1240 | 0x005f12c0 | equivalent | src/game/SPEditors/SPSwatchPlanner.cpp:1101 |
| `SP::cSPSwatchPlanner::OffRollover` | 0x005f1430 | 0x005f14b0 | exact | src/game/SPEditors/SPSwatchPlanner.cpp:1148 |
| `SP::cSPSwatchPlanner::SetImage` | 0x005f1500 | 0x005f1580 | exact | src/game/SPEditors/SPSwatchPlanner.cpp:1191 |
| `SP::cSPSwatchPlanner::Shutdown` | 0x005f0ef0 | 0x005f0f70 | exact | src/game/SPEditors/SPSwatchPlanner.cpp:1013 |

**Palette item status and drag-to-buy**

- What the game does: The old palette item drag-and-buy object exposes an interface query and an init. GetItemStatus (virtual, +0x10 on the swatch) returns an item's status from the economy, and that status drives the locked and cost display. The strategy object holds an economy pointer and a flag that says whether the model key is used for cost.
- What a mod could do: Hook what the palette thinks an item costs or whether it is available, or read the drag-and-buy interface.
- Luau API it suggests: `ribosome.on('palette.itemStatus', fn(key, status)) / ribosome.economy.setItemStatus(key, status)`
- Value / difficulty: medium / medium. Access: hook, read-field.
- Data: Economy pointer mEconomy; flag mUseModelKeyForCost; GetItemStatus virtual at +0x10 (not traced to a VA in this batch)
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. GetItemStatus implementation is not in this batch's VA list, so the economy rules are unconfirmed here. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPOLDPaletteItemUIDragAndBuy::AsInterface` | 0x005f22a0 | 0x005f2320 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:3784 |
| `SP::cSPOLDPaletteItemUIDragAndBuy::Init` | 0x005f4310 | 0x005f43a0 | equivalent | src/game/SPEditors/SPSwatchStrategies.cpp:4628 |
| `SP::cSPSwatch::Init` | 0x005f5000 | 0x005f5090 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:4946 |

**Palette pack counting and paint-by-number flag**

- What the game does: GetNumPages counts palette packs but skips duplicates (same description, key, and name). IsPackUnique returns whether a pack at an index is the first of its kind. IsPaintByNumber returns a flag from the category data.
- What a mod could do: Count or list the palette packs a mod installs, check for duplicate packs, or switch a category to paint-by-number.
- Luau API it suggests: `game.palettes.packCount(); game.palettes.isPaintByNumber(categoryKey)`
- Value / difficulty: low / easy. Access: read-field.
- Data: Pack description fields: mKey (instance, type, group) and mName.
- Trust: Verified in code: the reviewer read the cited source. Read-only functions. Not tested in game. Review: Read GetNumPages, IsPackUnique, IsPaintByNumber: counting is by pairwise comparison of description, key and name; GetNumPages decrements for each later duplicate; IsPackUnique(index) returns true for index 0 and false when index equals the pack count. Accurate. Lowered to low: read-only counters.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPPaletteCategoryUI::GetNumPages` | 0x005c2aa0 | 0x005c2b90 | exact | src/game/SPEditors/SPEditorPaletteCategoryUI.cpp:2000 |
| `SP::cSPPaletteCategoryUI::IsPackUnique` | 0x005c2bc0 | 0x005c2cb0 | exact | src/game/SPEditors/SPEditorPaletteCategoryUI.cpp:2019 |
| `SP::cSPPaletteCategoryUI::IsPaintByNumber` | 0x005c2cd0 | 0x005c2dc0 | exact | src/game/SPEditors/SPEditorPaletteCategoryUI.cpp:2038 |

### Palettes

Palettes are largely data: property files list categories, pages and items. Some palette behaviour is also reachable through code.

**Palette definition: categories, pages, items**

- What the game does: cSPPalette::Init loads a palette from a resource key and its definition parts. AddCategory adds a category; FindCategory looks one up by id; CountItems and AllItemsListed walk the pages to count or check items.
- What a mod could do: Add custom categories or parts to the editor palette, or read the full palette to list every available part.
- Luau API it suggests: `editor.palette.categories(); editor.palette.addItem(category, key)`
- Value / difficulty: high / medium. Access: data (property files).
- Data: palette resource key; category id; page and item counts.
- Trust: Verified in code: the reviewer read the cited source. Adding items needs valid resources, and the palette is loaded at init, so a mod would reload it. Not tested in game. Review: Checked Init: loads the palette property list by key, reads theme index 0x332b28b, palette group 0x2233661 and image group 0xc46ec042, then lists every property file (type 0xb1b104) in group (instance low byte | 0x406b6b00) and loads each as a definition part. AddCategory inserts sorted by sort key; FindCategory also searches subcategories. So palettes are data: a mod adds parts by adding property files in that group, no code hook needed. Difficulty easy.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPPalette::Init` | 0x005c6340 | 0x005c6430 | exact | src/game/SPEditors/SPEditorPaletteData.cpp:513 |
| `cSPPalette::AddCategory` | 0x005c5f00 | 0x005c5ff0 | exact | src/game/SPEditors/SPEditorPaletteData.cpp:493 |
| `cSPPalette::FindCategory` | 0x005c5df0 | 0x005c5ee0 | exact | src/game/SPEditors/SPEditorPaletteData.cpp:454 |
| `cSPPalette::CountItems` | 0x005c5c50 | 0x005c5d40 | exact | src/game/SPEditors/SPEditorPaletteData.cpp:391 |
| `cSPPalette::AllItemsListed` | 0x005c5cc0 | 0x005c5db0 | exact | src/game/SPEditors/SPEditorPaletteData.cpp:413 |

**Palette item properties: type, priority, swatch, hidden**

- What the game does: cSPPaletteItem::Init reads each item's property list. The item kind is a block (0xa2e50993), baked model (0x674ab27) or swatch (0x2c7c0887). It reads the item type (0x2196ad5), priority (0x65f9e78), two swatch keys (0x65f9e79, 0x65f9e7b), swatch colour (0x65f9e7a) and a hidden flag (0x6626a29).
- What a mod could do: Hide a part from the palette, change its priority or swatch colour, or add a new item of an existing kind.
- Luau API it suggests: `editor.palette.item(key).setHidden(true)`
- Value / difficulty: high / easy. Access: tuning, read-field.
- Data: item kinds 0xa2e50993, 0x674ab27, 0x2c7c0887; property IDs 0x2196ad5, 0x65f9e78, 0x65f9e79, 0x65f9e7a, 0x65f9e7b, 0x6626a29; thumbnail type 0x2f7d0004.
- Trust: Verified in code: the reviewer read the cited source. Property IDs are hashes; the names of the fields are guesses from the code. Not tested in game. Review: Checked Init. Item kind values 0xa2e50993, 0x674ab27, 0x2c7c0887 are enumerators kBlock, kBakedModel, kSwatch defined in the palette headers; the kind is only read from property 0x2196ad5 for block items (resource type 0xb1b104). Baked-model kind is assigned from the item's resource type (0x24682294, 0x2399be55, 0x2b978c46, 0x476a98c7, ...) and swatch kind from type 0x2f7d0004, not from a property. Priority 0x65f9e78, swatch key 0x65f9e79 and second swatch key 0x65f9e7b (types forced to 0x510a95b), swatch colour 0x65f9e7a, hidden bool 0x6626a29 confirmed. All data-driven, so mods can hide or reprioritise parts through property files.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPPaletteItem::Init` | 0x005c6810 | 0x005c6900 | exact | src/game/SPEditors/SPEditorPaletteItem.cpp:149 |

**Editor palette and UI visibility flags**

- What the game does: Several small accessors return palette and UI state: IsPartsPaletteActive and IsPaintPaletteActive (cSPEditorUI), IsActive on the palette UI, IsHidden on a palette item, IsDisabled on the achievements controller, GetUIEnabled on the editor UI.
- What a mod could do: Read which palette is open; hide or show a palette item; check whether the UI is in an editable state.
- Luau API it suggests: `game.ui.palette.isPartsOpen()`
- Value / difficulty: low / easy. Access: read-field.
- Data: Fields at offsets 0x100, 0x105, 0xa1, 0x4c, 0x24 in their objects.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Read from source only; not tried in the game. Offsets come from the structs. Names are approximate.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSPEditorUI::IsPartsPaletteActive` | 0x005dc2e0 | 0x005dc320 | exact | src/game/SPEditors/SmallFunctions.cpp:656 |
| `cSPEditorUI::IsPaintPaletteActive` | 0x005dc2f0 | 0x005dc330 | exact | src/game/SPEditors/SmallFunctions.cpp:660 |
| `SP::cSPEditorUI::GetUIEnabled` | 0x005dc450 | 0x005dc490 | exact | src/game/SPEditors/SmallFunctions.cpp:664 |
| `cSPPaletteItem::IsHidden` | 0x005c6620 | 0x005c6710 | exact | src/game/SPEditors/SmallFunctions.cpp:533 |
| `cAchievementsController::IsDisabled` | 0x005c0dd0 | 0x005c0ec0 | exact | src/game/SPEditors/SmallFunctions.cpp:510 |
| `SP::cSPEditorUI::GetUIEnabled` | 0x005dc450 | 0x005dc490 | exact | src/game/SPEditors/SmallFunctions.cpp:664 |

**Palette categories, model keys and swatches**

- What the game does: SetKeyForModelType and GetKeyForModelType map a model type to a palette key (type, group and instance IDs). SetActivePaletteCategoryIndex and GetActivePaletteCategoryIndex read and set which palette category is open. UpdateSwatchForModelType refreshes a swatch, and OnAssetBrowserSelection handles a selection from the asset browser. HandleSwatchRolloverOn and HandleSwatchRolloverOff show and hide the swatch tooltip.
- What a mod could do: Add an object to a palette by key, read the palette category, or react to an asset browser selection.
- Luau API it suggests: `game.editor.setPaletteKey(modelType, key); game.editor.paletteCategory()`
- Value / difficulty: medium / medium. Access: read-field, write-field, call, hook.
- Data: Palette key fields typeID, groupID, instanceID. Default swatch id SwatchDefault.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Some functions are only partly read. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommunityEditor::SetKeyForModelType` | 0x00d09560 | 0x00d095a0 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:4666 |
| `SP::cCommunityEditor::GetKeyForModelType` | 0x00d09600 | 0x00d09640 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:4687 |
| `SP::cCommunityEditor::GetActivePaletteCategoryIndex` | 0x00d09670 | 0x00d096b0 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:4699 |
| `SP::cCommunityEditor::SetActivePaletteCategoryIndex` | 0x00d09690 | 0x00d096d0 | exact | match/synth/thiscall_ptr_member_tailcall_if_nonnull_args.cpp |
| `SP::cCommunityEditor::UpdateSwatchForModelType` | 0x00d0c820 | 0x00d0c860 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:5795 |
| `SP::cCommunityEditor::OnAssetBrowserSelection` | 0x00d0cc00 | 0x00d0cc00 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:5905 |
| `cCommunityEditor::HandleSwatchRolloverOn` | 0x00d0e0c0 | 0x00d0e0c0 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:6055 |

**Palette parts placed into the world**

- What the game does: LoadPaletteBlockIntoWorld places a block from the palette (by resource key) at a screen position, optionally as an assembled part. SetTorsoIsSelected sets the torso selection. StartMouseScaling starts scaling a block with the mouse.
- What a mod could do: Place parts programmatically from a mod; add custom palette entries; scale a placed part from a script.
- Luau API it suggests: `game.editor.placePart(key, x, y); game.editor.scalePart(block, value)`
- Value / difficulty: medium / medium. Access: call, write-field.
- Data: Resource key argument; property list lookups 0x3a3b9d21, 0x0f48eb09, 0x18c1dbe0 (center, right, left keys) in the palette loader.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Read from source only; not tried in the game. Argument meaning is inferred from names in the signature.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cAppModeEditorBase::LoadPaletteBlockIntoWorld` | 0x0057d710 | 0x0057d710 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:11084 |
| `SP::cAppModeEditorBase::SetTorsoIsSelected` | 0x0057e160 | 0x0057e160 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:11215 |
| `SP::cAppModeEditorBase::StartMouseScaling` | 0x0057e220 | 0x0057e220 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:11240 |

**Palette category selection, expand and paging**

- What the game does: The palette UI tracks the current category, expand/collapse and visible chunk of items. SetCurrentCategoryIndex, SetExpanded and ToggleExpanded change them. UpdateCategories, SetVisibleChunk and SetButtonPositions relayout the buttons. Expanding or collapsing sends 0x7d11fe1 or 0x7d11fe0; changing category sends 0x44ef2b8 and records a UI event.
- What a mod could do: Open or switch a palette category from a script, or react to a category change.
- Luau API it suggests: `ribosome.on('editor.palette.categoryChanged', fn)`
- Value / difficulty: medium / easy. Access: event, message, call.
- Data: message IDs 0x7d11fe1, 0x7d11fe0, 0x44ef2b8, 0x287259f6 (event type); event IDs 0x5aec4b8, 0x5aec4b9, 0x7bce6e8; record event 0x1d6253c0.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Message IDs are hashes with no known names. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPPaletteUI::SetCurrentCategoryIndex` | 0x005cb240 | 0x005cb330 | exact | src/game/SPEditors/SPEditorPaletteUI.cpp:905 |
| `SP::cSPPaletteUI::SetExpanded` | 0x005cb060 | 0x005cb150 | exact | src/game/SPEditors/SPEditorPaletteUI.cpp:851 |
| `SP::cSPPaletteUI::DoMessage` | 0x005cb4a0 | 0x005cb590 | exact | src/game/SPEditors/SPEditorPaletteUI.cpp:959 |
| `SP::cSPPaletteUI::UpdateCategories` | 0x005ca980 | 0x005caa70 | exact | src/game/SPEditors/SPEditorPaletteUI.cpp:704 |

**Palette item rollover and click messages**

- What the game does: cSPPaletteItemUI handles rollover (OnRollover, OffRollover), trigger (Trigger) and DoMessage for each palette item. Selectable items have their own init and message handler.
- What a mod could do: Show a tooltip or preview when a part is hovered, or react to a part being chosen.
- Luau API it suggests: `ribosome.on('editor.palette.hover', fn)`
- Value / difficulty: medium / easy. Access: event, hook.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Hover and selection events fire from the window system, so hooks should be cheap. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPPaletteItemUI::DoMessage` | 0x005c6d70 | 0x005c6e60 | exact | src/game/SPEditors/SPEditorPaletteItemUI.cpp:819 |
| `SP::cSPPaletteItemUI::OnRollover` | 0x005c6f00 | 0x005c6ff0 | exact | src/game/SPEditors/SPEditorPaletteItemUI.cpp:858 |
| `SP::cSPPaletteItemUI::Trigger` | 0x005c73d0 | 0x005c74c0 | exact | src/game/SPEditors/SPEditorPaletteItemUI.cpp:970 |

**Palette page accept and swatch flags**

- What the game does: cSPPalettePageUI::Accept and SetSwatchFlag control whether a page accepts a choice and whether it shows swatches. Init sets up the page window.
- What a mod could do: Stop a page accepting a part, or force swatch view for a custom palette page.
- Luau API it suggests: `editor.palettePage(id).accept(item)`
- Value / difficulty: low / easy. Access: call, write-field.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Accept semantics are inferred from the name and the caller. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPPalettePageUI::Accept` | 0x005c8d30 | 0x005c8e20 | exact | src/game/SPEditors/SPEditorPalettePageUI.cpp:265 |
| `SP::cSPPalettePageUI::SetSwatchFlag` | 0x005c8bf0 | 0x005c8ce0 | exact | src/game/SPEditors/SPEditorPalettePageUI.cpp:235 |
| `SP::cSPPalettePageUI::Init` | 0x005c9230 | 0x005c9320 | equivalent | src/game/SPEditors/SPEditorPalettePageUI.cpp:463 |

**Palette page layout from its property list**

- What the game does: cSPPalettePage::ProcessPagePart reads the page's key instance, key array, row and column arrays and a count from the page's property list. The page init sets a layout instance ID.
- What a mod could do: Change how many rows and columns a palette page shows, or which parts it holds.
- Luau API it suggests: `editor.palettePage(id).setLayout(rows, cols)`
- Value / difficulty: medium / medium. Access: tuning, read-field.
- Data: property IDs 0x1f7d3cf3 (key instance), 0xeeead734 (key array), 0xf8e99c4f (row count array), 0x22c47931 (column count array), 0x5383435 (uint); layout instance 0xd8006607.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Property meanings are inferred from the reader code. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPPalettePage::ProcessPagePart` | 0x005c7ff0 | 0x005c80e0 | equivalent | src/game/SPEditors/SPEditorPalettePage.cpp:312 |
| `SP::cSPPalettePage::Init` | 0x005c8ad0 | 0x005c8bc0 | equivalent | src/game/SPEditors/SPEditorPalettePage.cpp:406 |

**Editor palette categories, paging and selection**

- What the game does: The palette keeps categories with pages and sub-categories. HasItem checks membership, CountPagesInCategory counts pages, and FindSubCategory finds sub-categories. Sub-category UI animates the buttons each frame, and palette items track selection.
- What a mod could do: Count or check items in a palette category from a script, or select an item.
- Luau API it suggests: `palette.itemsIn(category) ; palette.select(itemKey)`
- Value / difficulty: medium / hard. Access: read-field, call.
- Data: Category IDs are 32-bit values.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The palette classes have many suffixed names (s005c_...), so some class ownership is inferred. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPPaletteCategory::CountPagesInCategory` | 0x005c1d10 | 0x005c1e00 | exact | src/game/SPEditors/_at_005c0000.cpp:731 |
| `SP::cSPPaletteCategory::HasItem` | 0x005c1d40 | 0x005c1e30 | exact | src/game/SPEditors/_at_005c0000.cpp:746 |
| `SP::cSPPaletteCategory::FindSubCategory` | 0x005c1d70 | 0x005c1e60 | exact | src/game/SPEditors/_at_005c0000.cpp:756 |
| `SP::cSPPaletteSubCategoryUI::Update` | 0x005c98a0 | 0x005c9990 | exact | src/game/SPEditors/_at_005c0000.cpp:820 |
| `SP::cSPPaletteItemUISelectable::SetIsSelected` | 0x005c6ad0 | 0x005c6bc0 | exact | src/game/SPEditors/_at_005c0000.cpp:791 |

**Editor palette contents per model type**

- What the game does: FUN_004e9fc0(modelType, out, kind) creates a palette (cSPPalette) for the model type, walks its nodes, and for each node collects keys into a list (kind 0 via the block-model collector, kind 1 via AddPaintKeys). Other functions in the finding build palette ids and special/upgrade lists per model type.
- What a mod could do: Add or hide parts, paints and cell upgrades for a model type without a new package, or list everything a type can use.
- Luau API it suggests: `ribosome.editor.palette(model_type) -> keys ; ribosome.editor.add_palette_item(model_type, key)`
- Value / difficulty: medium / hard. Access: read-field,call,hook.
- Data: Property 0xf5cbe065 and 0x7a926123 hold the palette/upgrade list IDs; 0x3a3b9d21, 0x18c1dbe0 and 0xf45f59d7 name the part keys an upgrade adds.
- Trust: Verified in code: the reviewer read the cited source. The names AddPaletteItems etc. are not the original names; only the palette-walking function was read. The palette contents come from palette files, so adding parts is mainly a data change. Not tested in game. Review: Read FUN_004e9fc0 only; the other functions not opened. Value lowered because palette contents are data driven.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorValidity::AddPaletteItems` | 0x004e9fc0 | 0x004e9fe0 | equivalent | src/game/SPBake/SPEditorValidity.cpp:1966 |
| `SP::EditorValidity::AddBlockModelKeys` | 0x004e9950 | 0x004e9970 | exact | src/game/SPBake/SPEditorValidity.cpp:1781 |
| `SP::EditorValidity::AddPaintKeys` | 0x004e9b40 | 0x004e9b60 | exact | src/game/SPBake/SPEditorValidity.cpp:1822 |
| `SP::EditorValidity::AddSpecialPaints` | 0x004ea310 | 0x004ea330 | exact | src/game/SPBake/SPEditorValidity.cpp:2040 |
| `SP::EditorValidity::AddCellUpgradeParts` | 0x004e9ca0 | 0x004e9cc0 | exact | src/game/SPBake/SPEditorValidity.cpp:1900 |
| `SP::EditorValidity::AddCellUpgradeForBlockPropList` | 0x004e9c40 | 0x004e9c60 | exact | src/game/SPBake/SPEditorValidity.cpp:1857 |
| `SP::EditorValidity::GetPalettesForType` | 0x004ea780 | 0x004ea7a0 | exact | src/game/SPBake/SPEditorValidity.cpp:2094 |
| `SP::EditorValidity::InitializeValidityData` | 0x004ebe20 | 0x004ebe40 | exact | src/game/SPBake/SPEditorValidity.cpp:2244 |

**Palette and key files: read, write, dump**

- What the game does: ReadKeysFromFile (004eb270) and WriteKeysToFile (004ea920) move the palette key lists to and from a file. DumpPaletteInfo (004eb980) writes palette info for every editor model type (27 types, with a special case for one type 0x9ea3031a). These look like developer tools, and the caller in the shipped code was not found in this batch.
- What a mod could do: Dump the full palette and validity data for a mod or a wiki, or load a custom palette list from a text file.
- Luau API it suggests: `ribosome.editor.dump_palettes(path)`
- Value / difficulty: medium / easy. Access: call.
- Data: Model type IDs (kEditorModelTypes, 27 entries); a special type 0x9ea3031a with two extra tags 0x5bf8f774 and 0xe46c381e.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Whether the shipped game calls these dumps, or they are dev-only, is not shown here. ReadKeysFromFile has no line in the batch TSV.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorValidity::WriteKeysToFile` | 0x004ea920 | 0x004ea940 | exact | src/game/SPBake/SPEditorValidity.cpp:2141 |
| `SP::EditorValidity::DumpPaletteInfo` | 0x004eb980 | 0x004eb9a0 | exact | src/game/SPBake/SPEditorValidity.cpp:2216 |
| `SP::EditorValidity::ReadKeysFromFile` | 0x004eb270 | 0x004eb290 | equivalent | - |

**Palette meshes and editor part holders**

- What the game does: FUN_0072f9b0 (0x0072f9b0) fills a list of palette meshes from a RWResource. Editor resources (CEditorRes) and PartHolder objects are created here for each part of a model, and matrix palettes are built for skinned parts (MatrixPalette(skin->mCount)). This is the bridge between a creature or building part and its mesh list.
- What a mod could do: Enumerate the parts of a model from script (for an editor-side part list), or check how many meshes a part has.
- Luau API it suggests: `game.editor.parts(model) -> list of { meshCount, ... }`
- Value / difficulty: medium / medium. Access: read-field, call.
- Data: palette::RWResource, palette::Mesh list, PartHolder, CEditorRes, MatrixPalette.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Editor-side resource types only. Some of the part-holder layout is inferred. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `palette mesh list fill (FUN_0072f9b0)` | 0x0072f9b0 | 0x0072f9f0 | equivalent | src/game/SPEngine/_at_00720000.cpp:548 |
| `FUN_0072f830` | 0x0072f830 | 0x0072f870 | exact | src/game/SPEngine/_at_00720000.cpp:519 |

**Editor-part colour palettes**

- What the game does: BuildPalettes (avatar/city editor) rebuilds the colour palettes shown in the editor: the avatar profile's own colour first, then the specialty colour tables and the colours of loaded city or noun data (in a debug path), or the current terrain sphere's two colours and two of the three tables.
- What a mod could do: Add or change the colours offered in a mod's creature or city editor; read the palettes the editor shows.
- Luau API it suggests: `game.editor.palettes() read; game.editor.addColour(table, rgb)`
- Value / difficulty: low / medium. Access: read-field, write-field, call.
- Data: Specialty colour tables accessed via global tables; 12-byte colour records (three 32-bit components).
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Table contents and debug path behaviour not read. Not tested in game. Review: Names only, the table contents were not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cEditorAvatarColors::BuildPalettes` | 0x00cfb890 | 0x00cfb9f0 | exact | match/slices/s00cfb890/s00cfb890.cpp |

**Paint-theme and planner-edit messages from the palette**

- What the game does: The one-click paint palette item sends message 0x5090434 (a paint-theme message) with the palette item's instance and the paint group when a paint theme is picked. The planner-edit palette item sends message 0x53850bae with the model key, the editor it belongs to, and the slot ID when its swatch is pressed.
- What a mod could do: Listen for a player painting or planner-editing an item, to log it, reward it, or update a mod's own UI.
- Luau API it suggests: `ribosome.on('editor.paint', fn); ribosome.on('editor.planner_edit', fn)`
- Value / difficulty: medium / easy. Access: event, message.
- Data: Messages: 0x5090434 (paint theme), 0x53850bae (planner edit). Event type 0x287259f6 and control 0x5384f7b5 identify the swatch press.
- Trust: Verified in code: the reviewer read the cited source. Paint message payload (PaintMessageData) is partly named. The planner-edit message was not confirmed in the code read. Not tried in game. Review: Read SendPaintMessage: message 0x5090434 carries the paint id (item key instance) and mPaintGroupId. The planner-edit message 0x53850bae was not found in the Init body that was read. So only the paint theme half is verified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPPaletteItemUIOneClickPaint::SendPaintMessage` | 0x005ef130 | 0x005ef1b0 | exact | src/game/SPEditors/SPPaletteItemUIOneClickPaint.cpp:684 |
| `SP::cSPPaletteItemUIOneClickPaint::Trigger` | 0x005ee740 | 0x005ee7c0 | exact | src/game/SPEditors/SPPaletteItemUIOneClickPaint.cpp:466 |
| `SP::cSPPaletteItemUIPlannerEdit::DoMessage` | 0x005efcb0 | 0x005efd30 | exact | src/game/SPEditors/SPPaletteItemUIPlannerEdit.cpp:1165 |
| `SP::cSPPaletteItemUIPlannerEdit::Init` | 0x005ef850 | 0x005ef8d0 | exact | src/game/SPEditors/SPPaletteItemUIPlannerEdit.cpp:1085 |

**3D swatch models: load, show, rotate and frame**

- What the game does: Each palette swatch holds a 3D model view. The swatch loads its model from a resource key (LoadModel, SetModel, SetModelKey, OnModelLoad), can hide or show the 3D model (Show3DModel, Hide3DModel), rotates it (RotateModel), frames it to fit (FrameModel), and sets default deforms (SetDefaultDeforms). AddModel and AddCreature add models to a swatch's view. Effects come from fixed effect IDs (default and creature). Baking is handled in UpdateBakingTransform and OnBakingIsDone.
- What a mod could do: Show a custom model in a palette swatch, change the rotation or framing, or hook model load to replace the thumbnail model.
- Luau API it suggests: `ribosome.on('swatch.modelLoaded', fn(key)) / ribosome.swatch.setModel(key, model)`
- Value / difficulty: medium / medium. Access: hook, call, write-field, read-field.
- Data: Effect IDs kSwatchEffectDefault 0xb37b55b2, kSwatchEffectCreature 0xa502dc0b; material strings kSwatchMaterialNormal (0x0151c41c), kSwatchParamsBlink (0x0151c420), kSwatchParamsDefault (0x0151c424); Show/Hide and locked state fields.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Many entries are equivalent, not exact. Deform and rotate behaviour not checked in game. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPSwatch::LoadModel` | 0x005f5b40 | 0x005f5bd0 | equivalent | src/game/SPEditors/SPSwatchStrategies.cpp:5088 |
| `SP::cSPSwatch::SetModel` | 0x005f5f20 | 0x005f5fb0 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:5111 |
| `SP::cSPSwatch::SetModelKey` | 0x005f4080 | 0x005f4110 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:4551 |
| `SP::cSPSwatch::OnModelLoad` | 0x005f69a0 | 0x005f6a30 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:5472 |
| `SP::cSPSwatch::Show3DModel` | 0x005f2e00 | 0x005f2e80 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:4086 |
| `SP::cSPSwatch::Hide3DModel` | 0x005f2eb0 | 0x005f2f30 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:4108 |
| `SP::cSPSwatch::RotateModel` | 0x005f55e0 | 0x005f5670 | equivalent | src/game/SPEditors/SPSwatchStrategies.cpp:4969 |
| `SP::cSPSwatch::FrameModel` | 0x005f3cf0 | 0x005f3d80 | equivalent | src/game/SPEditors/SPSwatchStrategies.cpp:4519 |
| `SP::cSPSwatch::SetDefaultDeforms` | 0x005f5080 | 0x005f5110 | equivalent | src/game/SPEditors/SPSwatchStrategies.cpp:4963 |
| `SP::cSwatch3DView::AddModel` | 0x005f59b0 | 0x005f5a40 | equivalent | src/game/SPEditors/SPSwatchStrategies.cpp:5011 |
| `SP::cSwatch3DView::AddCreature` | 0x005f3930 | 0x005f39c0 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:4424 |
| `SP::cSPSwatch::FrameBakedModelForEditorCamera` | 0x005f40b0 | 0x005f4140 | equivalent | src/game/SPEditors/SPSwatchStrategies.cpp:4560 |
| `SP::cSPSwatch::OnBakingIsDone` | 0x005f42d0 | 0x005f4360 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:4613 |
| `SP::cSwatch3DView::RemoveModel` | 0x005f4eb0 | 0x005f4f40 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:4912 |
| `SP::cSwatch3DView::RemoveAllModels` | 0x005f5aa0 | 0x005f5b30 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:5056 |

**Thumbnail camera choice and swatch zoom**

- What the game does: GetThumbnailCameraID maps a model type to one of several thumbnail camera IDs; a model type of 0 and one specific type use a default camera. SizeViewportToWindowAndRemainOnScreen sizes the swatch viewport to its window and keeps it on screen. UpdateSwatchPosition moves the swatch each frame. SetEditorCameraController turns the editor camera controller on or off. GetViewportMaxScale gives the maximum zoom scale.
- What a mod could do: Choose a different camera framing for a model type (for example for a custom creature), or change how far the palette thumbnail can zoom.
- Luau API it suggests: `ribosome.on('swatch.camera', fn(modelType)) / ribosome.setThumbnailCamera(modelType, cameraId)`
- Value / difficulty: medium / easy. Access: tuning, hook, call.
- Data: Model-type to camera ID switch in GetThumbnailCameraID (cases 0x2399be55, 0x24682294, 0x2b978c46, 0x2f4e681b, 0x3d97a8e4, 0x438f6347 and others); default camera 0xff4641e7; camera ID 0x99e92f05 and others.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Only part of the switch was read. Camera IDs are not named. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::GetThumbnailCameraID` | 0x005f36d0 | 0x005f3760 | equivalent | src/game/SPEditors/SPSwatchStrategies.cpp:4347 |
| `SP::SizeViewportToWindowAndRemainOnScreen` | 0x005f2390 | 0x005f2410 | equivalent | src/game/SPEditors/SPSwatchStrategies.cpp:3823 |
| `SP::cSPSwatch::UpdateSwatchPosition` | 0x005f2bf0 | 0x005f2c70 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:4028 |
| `SP::cSPSwatch::SetEditorCameraController` | 0x005f6500 | 0x005f6590 | equivalent | src/game/SPEditors/SPSwatchStrategies.cpp:5309 |
| `SP::cSPSwatch::GetViewportMaxScale` | 0x00f0d3f0 | 0x00f0d2d0 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:6118 |
| `SP::cSwatch3DView::Init` | 0x005f24e0 | 0x005f2560 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:3864 |
| `SP::cSwatch3DView::Shutdown` | 0x005f67d0 | 0x005f6860 | exact | src/game/SPEditors/SPSwatchStrategies.cpp:5420 |

**Casting manager resources and editor blocks**

- What the game does: This file also holds editor block orientation (cSPEditorBlock::A494b0 returns a rotation matrix from a direction), normalized_safe for vector normalization, QuaternionFromMatrix33 for quaternion conversion, and the reference-count methods of cResourceBase (AddRef, Release). Most of the rest is string and container code.
- What a mod could do: Use the vector and quaternion helpers from Luau or build a matrix from a direction for placed editor blocks.
- Luau API it suggests: `game.math.normalize(v); game.math.quat_from_matrix(m)`
- Value / difficulty: low / easy. Access: call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Utility functions. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::normalized_safe` | 0x00449c20 | 0x0044a0f0 | exact | src/game/SPGonzago/SPCastingManager.cpp:741 |
| `rw::math::fpu::QuaternionFromMatrix33<float,0>` | 0x00472b80 | 0x00473080 | equivalent | src/game/SPGonzago/SPCastingManager.cpp:756 |
| `cSPEditorBlock::A494b0 (direction to matrix)` | 0x004494b0 | 0x00449980 | equivalent | src/game/SPGonzago/SPCastingManager.cpp:691 |
| `SP::cResourceBase::AddRef` | 0x00432be0 | 0x004330b0 | exact | src/game/SPGonzago/SPCastingManager.cpp:678 |
| `SP::cResourceBase::Release` | 0x00432b50 | 0x00433020 | exact | src/game/SPGonzago/SPCastingManager.cpp:665 |

**Colour swatch lifetime and creation**

- What the game does: The swatch manager creates swatches with IDs, stores a timeout for each (default 1e12 meaning never), and updates them each frame. SetSwatchTimeout sets a timeout for one swatch. Init sets up a swatch's values.
- What a mod could do: Give a swatch a finite timeout, or create a swatch from a script.
- Luau API it suggests: `swatches.create() ; swatches.setTimeout(s, seconds)`
- Value / difficulty: low / easy. Access: call, write-field.
- Data: Swatch IDs are assigned from a running counter (mCurrentID). Default timeout 1.0e12 seconds.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The timeout semantics are inferred from the default value. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPSwatchManager::CreateSwatch` | 0x005f0ca0 | 0x005f0d20 | exact | src/game/SPEditors/_at_005f0000.cpp:616 |
| `SP::cSPSwatchManager::SetSwatchTimeout` | 0x005f0c60 | 0x005f0ce0 | exact | src/game/SPEditors/_at_005f0000.cpp:607 |
| `SP::cSPSwatchManager::Update` | 0x005f0940 | 0x005f09c0 | exact | src/game/SPEditors/_at_005f0000.cpp:558 |
| `SP::cSPSwatch::Init` | 0x005f4f80 | 0x005f5010 | exact | src/game/SPEditors/_at_005f4f80.cpp:17 |

**Colour picker visibility**

- What the game does: cSPEditorColorPicker::SetVisibility shows or hides the colour picker window.
- What a mod could do: Open or close the colour picker from a script.
- Luau API it suggests: `editor.colorPicker.show(bool)`
- Value / difficulty: low / easy. Access: call.
- Data: Visibility flag.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Simple wrapper. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorColorPicker::SetVisibility` | 0x005a4200 | 0x005a41f0 | exact | src/game/SPEditors/_at_005a33c0.cpp:50 |

**Colour gradient editor**

- What the game does: The s00ee9840 and s00eea7c0 slices hold a draggable control point and a colour gradient or curve view. Their message handler drives the control points.
- What a mod could do: Read or set colour gradient points in an editor, for example to fix a palette of colours.
- Luau API it suggests: `none suggested`
- Value / difficulty: low / hard. Access: call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Colour gradient only. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `Entry::TrackPoint` | 0x00ee9f10 | 0x00ee9e10 | exact | match/slices/s00ee9840/s00ee9840.cpp |
| `View::ShutdownView` | 0x00eeae70 | 0x00eead70 | exact | match/slices/s00eea7c0/s00eea7c0.cpp |

### Creature editor: blocks, symmetry and limbs

In the creature editor the body is a tree of blocks with positions, scales, symmetry and limb joints.

**Add, remove, split and clone body parts**

- What the game does: AddChild and RemoveChild change a block's child list. Clone creates a copy of a block subtree and CloneHelper copies the children with their paint and handle state.
- What a mod could do: Duplicate a limb or build a creature from a template by script.
- Luau API it suggests: `block.clone(), block.addChild(child), block.removeChild(child)`
- Value / difficulty: low / medium. Access: call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Tree invariants (flags, parent links) are maintained elsewhere; calling these directly could leave the editor inconsistent. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorBlock::AddChild` | 0x0044ede0 | 0x0044f2b0 | exact | match/slices/s0044ede0/s0044ede0.cpp |
| `SP::cSPEditorBlock::RemoveChild` | 0x00438a40 | 0x00438f00 | exact | src/game/SPBake/SPEditorBlock.cpp:5022 |
| `SP::cSPEditorBlock::Clone` | 0x0044f420 | 0x0044f8f0 | exact | src/game/SPBake/SPEditorBlock.cpp:9018 |
| `SP::cSPEditorBlock::CloneHelper` | 0x0044f7c0 | 0x0044fc90 | equivalent | src/game/SPBake/SPEditorBlock.cpp:9080 |

**Block build, physics shape and rebuild**

- What the game does: BuildBlock creates a block's model in a model world and optionally a helper. BuildNewPhysicsShape creates the physics shape, RebuildPhysics rebuilds it, and ReleasePhysics frees it. InitializeHandleData loads the handle data for a block from its property list.
- What a mod could do: Rebuild a custom part's collision or handles after editing its geometry from script.
- Luau API it suggests: `block.rebuildPhysics()`
- Value / difficulty: low / medium. Access: call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Physics object lifetime is tied to the editor model; not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorBlock::BuildBlock` | 0x00441440 | 0x00441910 | equivalent | src/game/SPBake/SPEditorBlock.cpp:6777 |
| `SP::cSPEditorBlock::BuildNewPhysicsShape` | 0x00452080 | 0x00452550 | exact | match/slices/s00452080/s00452080.cpp |
| `cSPEditorBlock::RebuildPhysics` | 0x00452040 | 0x00452510 | exact | src/game/SPBake/SPEditorBlock.cpp:9520 |
| `cSPEditorBlock::ReleasePhysics` | 0x00451fe0 | 0x004524b0 | exact | src/game/SPBake/SPEditorBlock.cpp:9508 |
| `SP::cSPEditorBlock::InitializeHandleData` | 0x00447150 | 0x00447620 | exact | src/game/SPBake/SPEditorBlock.cpp:7561 |

**Block placement, orientation and snapping**

- What the game does: SetPosition and SetUserOrientation move a block in its parent frame and record the user orientation. CalculateSnapAxes and SetSnapType decide which axes a block snaps to when dragged.
- What a mod could do: Place limbs by script, or change which axes the editor snaps to for custom parts.
- Luau API it suggests: `block.setPosition(vec, absolute)`
- Value / difficulty: medium / medium. Access: call, write-field.
- Data: snap type stored in block; position uses the absolute flag.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. 0x0043eb50 name conflicts with the header (see scale finding). Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorBlock::SetPosition` | 0x0043eb50 | 0x0043f010 | exact | src/game/SPBake/SPEditorBlock.cpp:6204 |
| `SP::cSPEditorBlock::SetUserOrientation` | 0x0043ffa0 | 0x00440460 | exact | src/game/SPBake/SPEditorBlock.cpp:6458 |
| `SP::cSPEditorBlock::CalculateSnapAxes` | 0x0044c690 | 0x0044cb60 | equivalent | - |
| `SP::cSPEditorBlock::SetSnapType` | 0x0044e7c0 | 0x0044ec90 | exact | match/synth/thiscall_field_setter_od.cpp |

**Block scale, muscle scale and scale type**

- What the game does: GetDefaultScale reads a block's default scale from its property list. SetMuscleScale sets the muscle scale value. SetScaleType chooses a scale mode from two flag bits (0xa and 0xb) and falls back to modes 2 and 3 otherwise.
- What a mod could do: Change how far a limb's muscle or scale responds, or read the default scale to size custom parts.
- Luau API it suggests: `block.defaultScale(), block.setMuscleScale(v), block.setScaleType(t)`
- Value / difficulty: medium / easy. Access: read-field, write-field, call.
- Data: block flag bits 0xa and 0xb; scale type values 2 and 3 are fallbacks.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Header declarations give a different name for 0x0043eb50 (SetBaseMuscleScale), so the names at neighbouring addresses should be checked before wrapping. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorBlock::GetDefaultScale` | 0x0044b5c0 | 0x0044ba90 | exact | src/game/SPBake/SPEditorBlock.cpp:8313 |
| `SP::cSPEditorBlock::SetMuscleScale` | 0x0043eae0 | 0x0043efa0 | exact | src/game/SPBake/SPEditorBlock.cpp:6196 |
| `cSPEditorBlock::SetScaleType` | 0x0044f130 | 0x0044f600 | exact | src/game/SPBake/SPEditorBlock.cpp:8966 |

**Block selection and handle visibility**

- What the game does: SetIsSelected marks a block selected, and the show/hide family (ShowAllHandles, HideAllHandles, HideHiddenHandles, AnimateOnHandles) controls which handles are visible and animates them. GetSkinIdentifierForPicking and GetIndexForHandle map a picked skin or handle to a block and handle index. Editor options for hidden handles and bone length handles live on the editor model.
- What a mod could do: Track the selected limb, or show and hide handles for a tutorial or screenshot.
- Luau API it suggests: `editor.selectedBlock(), editor.onSelect(fn)`
- Value / difficulty: low / medium. Access: call, event.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Selection state is per block; a select event is not confirmed in this batch. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorBlock::SetIsSelected` | 0x0043a9a0 | 0x0043ae60 | exact | src/game/SPBake/SPEditorBlock.cpp:5480 |
| `SP::cSPEditorBlock::ShowAllHandles` | 0x0043cad0 | 0x0043cf90 | equivalent | src/game/SPBake/SPEditorBlock.cpp:5779 |
| `SP::cSPEditorBlock::HideAllHandles` | 0x0043cfc0 | 0x0043d480 | equivalent | src/game/SPBake/SPEditorBlock.cpp:5876 |
| `SP::cSPEditorBlock::HideHiddenHandles` | 0x0043ce40 | 0x0043d300 | exact | src/game/SPBake/SPEditorBlock.cpp:5851 |
| `SP::cSPEditorBlock::AnimateOnHandles` | 0x0043c710 | 0x0043cbd0 | exact | src/game/SPBake/SPEditorBlock.cpp:5745 |
| `SP::cSPEditorBlock::GetIndexForHandle` | 0x0043c3d0 | 0x0043c890 | exact | src/game/SPBake/SPEditorBlock.cpp:5707 |
| `SP::cSPEditorBlock::GetSkinIdentifierForPicking` | 0x0043a870 | 0x0043ad30 | exact | src/game/SPBake/SPEditorBlock.cpp:5449 |

**Symmetry sign and mirrored parts**

- What the game does: Each block has a symmetry sign, computed by CalculateSymmetrySign from socket connector flags, the two neighbour counts and a property flag (hash 0x7bd0ca3e) that can force -1. GetModelSign and CanDistinguishModelSign report which mirror model a block uses, and SetSymmetrySign and SetModelBasedOnSymmetrySign pick the mirrored model. GetMirroredKey returns the key for the opposite side.
- What a mod could do: Read a body part's left or right sign, or force mirroring on custom limbs. A mod could build a left-right symmetric creature from one side.
- Luau API it suggests: `block.symmetrySign(), block.setSymmetrySign(n)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Data: property hash 0x7bd0ca3e (forces sign -1); block type property keys 0x3a3b9d21 and 0xf48eb09.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Name conflict: the marker at 0x00438f20 in SPEditorBlock.cpp is cContentValidationSummarizer::GetKey, not a symmetry function, so the TSV name is unconfirmed. Sign values and the -1 meaning are inferred from the code.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorBlock::CalculateSymmetrySign` | 0x0044f240 | 0x0044f710 | exact | match/slices/s0044f240/s0044f240.cpp |
| `SP::cSPEditorBlock::SetSymmetrySign` | 0x0044f220 | 0x0044f6f0 | exact | match/synth/thiscall_field_getter_od.cpp |
| `SP::cSPEditorBlock::SetModelBasedOnSymmetrySign` | 0x00439110 | 0x004395d0 | equivalent | src/game/SPBake/SPEditorBlock.cpp:5165 |
| `SP::cSPEditorBlock::CanDistinguishModelSign` | 0x0044c5a0 | 0x0044ca70 | exact | src/game/SPBake/SPEditorBlock.cpp:8551 |
| `SP::cSPEditorBlock::GetModelSign` | 0x0044e830 | 0x0044ed00 | exact | src/game/SPBake/SPEditorBlock.cpp:8806 |
| `SP::cSPEditorBlock::GetModelForSymmetrySign` | 0x00438f20 | 0x004393e0 | exact | src/game/SPBake/SPEditorBlock.cpp:5125 |

**Block and creature bounding boxes**

- What the game does: GetBBox returns a block's bounding box for a mode and two flags, and Scale adjusts it. GetBoundingBoxFromResource reads a creature or building bounds from its resource, and AddInitialBoundInfo fills initial bound data for export.
- What a mod could do: Read the size of a custom creature for camera framing, collision, or a size-based mod rule.
- Luau API it suggests: `creature.bounds(key) returns min and max`
- Value / difficulty: medium / easy. Access: read-field, call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Bounds mode values are not decoded. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorBlock::GetBBox` | 0x0044ae00 | 0x0044b2d0 | exact | src/game/SPBake/SPEditorBlock.cpp:8212 |
| `SP::EditorUtils::GetBoundingBoxFromResource` | 0x00471ec0 | 0x00472390 | exact | src/game/SPBake/SPEditorExportUtilities.cpp:5592 |
| `SP::EditorUtils::AddInitialBoundInfo` | 0x00471000 | 0x004714d0 | exact | src/game/SPBake/SPEditorExportUtilities.cpp:5451 |

**Editor model display flags**

- What the game does: The editor model holds flags for showing hidden handles and bone length handles, and a flag for using bounds when deleting a part. Each has a getter and setter.
- What a mod could do: Turn on bone length handles or hidden handles from script, for example for a debug or rigging tool.
- Luau API it suggests: `editor.model.showBoneLengthHandles(true)`
- Value / difficulty: low / easy. Access: read-field, write-field.
- Data: byte flags at model offsets 76 and 77 (from accessor shells)
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Offsets come from the accessor structs in the file. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorModel::SetUseBoundsForDelete` | 0x004adb60 | 0x004ae080 | exact | src/game/SPBake/SmallFunctions.cpp:229 |
| `SP::cSPEditorModel::ShouldShowHiddenHandles` | 0x004adb80 | 0x004ae0a0 | exact | src/game/SPBake/SmallFunctions.cpp:235 |
| `SP::cSPEditorModel::SetShouldShowHiddenHandles` | 0x004adba0 | 0x004ae0c0 | exact | src/game/SPBake/SmallFunctions.cpp:239 |
| `SP::cSPEditorModel::ShouldShowBoneLengthHandles` | 0x004adbc0 | 0x004ae0e0 | exact | src/game/SPBake/SmallFunctions.cpp:245 |
| `SP::cSPEditorModel::SetShouldShowBoneLengthHandles` | 0x004adbe0 | 0x004ae100 | exact | src/game/SPBake/SmallFunctions.cpp:249 |

**Editor block scale and orientation setters**

- What the game does: SetTargetUniformScale (00440020) sets the target scale of an editor block and, if the block has a linked child at +992 that is flagged, applies the same change to it. SetOrientation (00440090) sets orientation through a helper at 00440420 and the block's flags.
- What a mod could do: Scale or rotate creature parts from script inside the editor, for example for presets or mirrored limbs.
- Luau API it suggests: `ribosome.editor.block(id):set_scale(s)`
- Value / difficulty: medium / medium. Access: call,write-field.
- Data: Block offsets +40 (flag holder) and +992 (linked child).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Field meanings are guessed from offsets. The helper at 00440420 is not in the batch.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorBlock::SetTargetUniformScale` | 0x00440020 | 0x004404e0 | exact | src/game/SPBake/_at_00440020.cpp:12 |
| `SP::cSPEditorBlock::SetOrientation` | 0x00440090 | 0x00440550 | exact | src/game/SPBake/_at_00440090.cpp:12 |

**Bone lookup for a handle**

- What the game does: GetBoneForHandle maps an editor handle to the bone it controls.
- What a mod could do: Find which bone a handle drives, for a rigging or pose tool.
- Luau API it suggests: `none suggested`
- Value / difficulty: low / easy. Access: call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Input is an interface pointer; the lookup body was not read in full. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorUtils::GetBoneForHandle` | 0x004aa030 | 0x004aa550 | exact | src/game/SPBake/SmallFunctions.cpp:201 |

**Paint a block's skin**

- What the game does: SetPaint applies paint data to a block. CopyPaintFrom, used in cloning, copies paint from a source block.
- What a mod could do: Set or copy paint regions on custom parts from script.
- Luau API it suggests: `block.setPaint(data)`
- Value / difficulty: low / hard. Access: call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Paint data format not decoded in this batch. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorBlock::SetPaint` | 0x00440f60 | 0x00441420 | exact | match/slices/s00440f60/s00440f60.cpp |

**Editor slot map activation and emptiness**

- What the game does: EditorSlotMap holds editor slots. AllEmpty reports whether all slots are empty. ActivateFirstNonEmpty and ProcessFirstNonEmpty act on the first slot that has something in it. ResetAll clears; TotalSize returns the count; SetA and SetB write a slot record at an index; IterAt and IterFirst give iterators.
- What a mod could do: Read which editor slots are filled (for example which parts are placed) and react when the first part is activated.
- Luau API it suggests: `editor.slots.count() ; editor.slots.set(index, record) ; editor.slots.allEmpty()`
- Value / difficulty: medium / medium. Access: call, read-field, write-field.
- Data: Record type EditorSlotRecord; slot map header SP/EditorSlotMap.h.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Meaning of a slot (part, tool, or palette item) is inferred from names. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EditorSlotMap::ResetAll` | 0x00420440 | 0x00420400 | exact | src/game/SPGonzago/_at_00420000.cpp:891 |
| `EditorSlotMap::TotalSize` | 0x00420480 | 0x00420440 | exact | src/game/SPGonzago/_at_00420000.cpp:898 |
| `EditorSlotMap::SetA` | 0x004204d0 | 0x00420490 | exact | src/game/SPGonzago/_at_00420000.cpp:907 |
| `EditorSlotMap::SetB` | 0x004204f0 | 0x004204b0 | exact | src/game/SPGonzago/_at_00420000.cpp:913 |
| `EditorSlotMap::AllEmpty` | 0x00420510 | 0x004204d0 | exact | src/game/SPGonzago/_at_00420000.cpp:919 |
| `EditorSlotMap::ActivateFirstNonEmpty` | 0x00420560 | 0x00420520 | exact | src/game/SPGonzago/_at_00420000.cpp:929 |
| `EditorSlotMap::ProcessFirstNonEmpty` | 0x004205b0 | 0x00420570 | exact | src/game/SPGonzago/_at_00420000.cpp:940 |
| `EditorSlotMap::IterAt` | 0x00420120 | 0x004200e0 | exact | src/game/SPGonzago/_at_00420000.cpp:831 |

**Mouth body index lookup**

- What the game does: cSpeciesProfile::GetMouthBodyIdxs returns the body indices of the mouth for a species profile, via a small tracker that checks for relevant points. The validity test uses 'NoMouth' (bit 10) for creatures without one.
- What a mod could do: Find which body part is the mouth for a creature, for example to attach effects or tell which creatures can eat.
- Luau API it suggests: `ribosome.creature.mouth_bones(creature)`
- Value / difficulty: medium / easy. Access: call,read-field.
- Data: Validity bit 10 (NoMouth).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The tracker helper HasRelevantPoints (004d8f10) is not in this batch.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSpeciesProfile::GetMouthBodyIdxs` | 0x004d9030 | 0x004d9090 | exact | src/game/SPBake/_at_004d9030.cpp:2 |

**Part capabilities (cap) registration and remap**

- What the game does: cAddCapabilityCommand adds a named capability to a global list, packs its four-character code, and inserts it into a hash map from the name hash to (code, index). cRemapCommand remaps a capability name to another and reports an error string when the name does not exist. InitializePartCaps registers the deform and cap commands with the parser.
- What a mod could do: Add a new capability to a creature part so the editor or game can see it, or remap one part's capability to another.
- Luau API it suggests: `ribosome.creature.addCapability('name', 'fourcc')`
- Value / difficulty: medium / medium. Access: call, write-field, message.
- Data: Capability fourcc, capability name map (FNV1 hash of the name), command strings 'deform' and 'ArgScript/Deform', error text 'remap capability "%s" doesn't exist'.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The command table entries are partly inferred from vtable names. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `nSPCreatureAnim::'anonymous namespace'::cCapCommand::Execute` | 0x009fe390 | 0x009fe2d0 | exact | src/game/SPCreatureAnim/parts_caps.cpp:956 |
| `nSPCreatureAnim::'anonymous namespace'::cRemapCommand::Execute` | 0x009fdec0 | 0x009fde00 | equivalent | src/game/SPCreatureAnim/parts_caps.cpp:781 |
| `nSPCreatureAnim::InitializePartCaps` | 0x009feb30 | 0x009fea70 | exact | src/game/SPCreatureAnim/parts_caps.cpp:984 |

**Reload per-muscle data from resources**

- What the game does: Owner::Rebuild walks every resource in the creature resource group, reads an array of sub-entries from each, and for each sub-resource reads a position array, an index array and a value array of matching length (at least three entries). It stores these as entries and offsets for the editor.
- What a mod could do: Read or edit muscle positions and weights that drive creature deformation. A mod could load custom muscle sets from resources.
- Luau API it suggests: `ribosome.creature.muscles(key) returns positions and values`
- Value / difficulty: medium / medium. Access: read-field, write-field.
- Data: property ids 0xf05faa79 (sub-entry array), 0x105f5302 (indices), 0x105f5303 (positions), 0x105f5304 (values); group = g_ResourceGroup.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Property meanings are inferred from the call pattern. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cEditorBaker::ReloadMuscleData` | 0x004124b0 | 0x004124a0 | exact | src/game/SPBake/SPEditorBaker.cpp:10456 |
| `SP::cEditorBaker::AddLimbMetaballs` | 0x00412900 | 0x004128f0 | exact | src/game/SPBake/SPEditorBaker.cpp:10498 |

**Hand placement and limb debug drawing**

- What the game does: cSPEditorLimbStructure::PlaceAllHandsAboveGround (0048bbb0) moves hand end effectors above the ground plane. DebugDrawLimb (0048bf40) draws a limb for debugging.
- What a mod could do: Automate ground clearance for creatures with new hands, or draw limbs in an editor overlay.
- Luau API it suggests: `ribosome.editor.limbs(model):place_hands_above_ground()`
- Value / difficulty: low / medium. Access: call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. These come from the slice file, not from a readable source, so they are less exact.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorLimbStructure::PlaceAllHandsAboveGround` | 0x0048bbb0 | 0x0048c0b0 | exact | match/slices/s0048b370/s0048b370.cpp |
| `SP::cSPEditorLimbStructure::DebugDrawLimb` | 0x0048bf40 | 0x0048c440 | exact | match/slices/s0048b370/s0048b370.cpp |

**Plane-of-symmetry and joint resolution**

- What the game does: cSPEditorLimbJoint::CheckAndBumpJointAgainstPlaneOfSymmetry (00486e70) and GetTargetSymmetrySign (004874c0) decide whether a joint is on the mirror plane and which side it mirrors to. cSPEditorLimbStructure::CheckAndResolvePlaneOfSymmetryOnTargets (0048b120) applies that to all targets. Together they keep paired limbs (arms, legs) mirrored in the editor.
- What a mod could do: Build mirrored or radially symmetric creatures from script, or check symmetry the way the game does.
- Luau API it suggests: `ribosome.editor.limbs(model):resolve_symmetry()`
- Value / difficulty: medium / medium. Access: call,hook.
- Data: Validity bit 15 (InvalidSymmetry) is set by TestSymmetry, which is not in this batch.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Not traced in full. Limb rules are spread across helpers in the same file.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorLimbJoint::CheckAndBumpJointAgainstPlaneOfSymmetry` | 0x00486e70 | 0x00487370 | exact | src/game/SPBake/_at_00480000.cpp:1269 |
| `SP::cSPEditorLimbJoint::GetTargetSymmetrySign` | 0x004874c0 | 0x004879c0 | equivalent | src/game/SPBake/_at_00480000.cpp:1383 |
| `SP::cSPEditorLimbStructure::CheckAndResolvePlaneOfSymmetryOnTargets` | 0x0048b120 | 0x0048b620 | exact | src/game/SPBake/_at_00480000.cpp:1762 |

**Limb-joint placement scoring (badness) and its tuning**

- What the game does: CalculateBadness scores a limb-joint placement as a weighted sum of about twelve terms (arm angle change, camera angle, invalid length, symmetry plane alignment, distance from the camera plane, limb changes, and others). Each term has a tuning value. A joint flagged with bit 15 uses a different axis projection. Lower is better, and it returns a large value when there is no joint.
- What a mod could do: Adjust how the editor places creature limbs by changing the tuning weights. Add a term for a mod's rig.
- Luau API it suggests: `editor.tuning.set('armAngleChange', w)`
- Value / difficulty: medium / medium. Access: tuning, write-field.
- Data: Tuning fields: mArmAngleChangeTuning (+0x3c), mCameraAngleTuning (+0x38), mInvalidLengthTuning (+0x34), mPlaneOfSymmetryAlignmentTuning (+0x30), mChangeInDistanceFromSymmetryPlaneTuning (+0x2c), mArmAngleTuning (+0x28), mChangeInDistanceFromParallelPlaneTuning (+0x24), mDistanceFromCameraPlaneTuning (+0x20), mChangeInLowerLimbTuning (+0x14), mChangeInUpperLimbTuning (+0x10), mDistanceFromOriginalPositionTuning (+0xc). Limb lengths: mUpperLimbLengthTuning (+0x18), mLowerLimbLengthTuning (+0x1c). Penalty for no joint: 100000.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The tuning values come from the editor tuning object at runtime. Their source file is not in this batch. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorGeneralBadnessCalculator::CalculateBadness` | 0x005a83d0 | 0x005a8490 | equivalent | src/game/SPEditors/_at_005a0000.cpp:489 |
| `SP::cSPEditorGeneralBadnessCalculator::cSPEditorGeneralBadnessCalculator` | 0x005a7900 | 0x005a79c0 | exact | src/game/SPEditors/_at_005a0000.cpp:483 |

**Spine dragging and stacking in the creature editor**

- What the game does: Spine manipulation starts on a mouse down (Init, DoOnMouseDown), follows the mouse (DoOnMouseMove) and ends on mouse up. Stacking manipulation searches for a rigid-body target (FindStackingTarget) and moves the block to snap onto it.
- What a mod could do: Change snapping or drag behaviour in the editor, or read which block a part is being stacked onto.
- Luau API it suggests: `editor.onStack(fn) ; editor.onDrag(fn)`
- Value / difficulty: medium / hard. Access: hook, read-field.
- Data: Modifier flags and button numbers from the mouse message. Target is an hkRigidBody.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Physics targets use the Havok rigid body. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorManipulationSpine::Init` | 0x005b7460 | 0x005b7560 | exact | src/game/SPEditors/_at_005b0000.cpp:1343 |
| `SP::cSPEditorManipulationSpine::DoOnMouseDown` | 0x005b75e0 | 0x005b76d0 | exact | src/game/SPEditors/_at_005b0000.cpp:1376 |
| `SP::cSPEditorManipulationSpine::DoOnMouseMove` | 0x005b7720 | 0x005b7810 | exact | src/game/SPEditors/_at_005b0000.cpp:1395 |
| `SP::cSPEditorManipulationSpine::OnMouseUp` | 0x005b74f0 | 0x005b75e0 | exact | src/game/SPEditors/_at_005b0000.cpp:1361 |
| `SP::cSPEditorManipulationStacking::FindStackingTarget` | 0x005ba320 | 0x005ba3e0 | equivalent | src/game/SPEditors/_at_005b0000.cpp:1412 |
| `SP::cSPEditorManipulationStacking::DoOnMouseMove` | 0x005bc0f0 | 0x005bc1b0 | equivalent | src/game/SPEditors/_at_005b0000.cpp:1583 |
| `CSpEditorManip::init` | 0x005bdca0 | 0x005bdd60 | equivalent | src/game/SPEditors/_at_005b0000.cpp:1683 |

**Symmetry classification, mirroring and symmetric partners**

- What the game does: ClassifyAgainstSymmetryPlane sorts a point against the symmetry plane (within a width and z range). ShouldFlip and AdjacentDir decide whether a mirrored part should flip based on which side it is on. GetMirrorRotation gives the mirrored rotation. MirrorTargets (limb structure) mirrors limb targets. FindSymmetricFoot and GetFirstFootBlock find foot blocks and their mirror. BreakSymmetricReferences breaks symmetric links. IsAncestorSnappedToSymmetry and SetSymmetricBlocksUIState report and set symmetric state.
- What a mod could do: Read whether a part is symmetric and which part is its mirror. Build tools that place parts in mirrored pairs. Read the first foot part of a creature.
- Luau API it suggests: `game.editor.mirrorOf(part) ; game.editor.isSymmetric(model)`
- Value / difficulty: medium / medium. Access: call, read-field, write-field.
- Data: Flag bits used as indices (for example 7 for the symmetric spine, 0x2d for foot).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Flag bit meanings were inferred from names and use. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `ClassifyAgainstSymmetryPlane` | 0x00493640 | 0x00493af0 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:7877 |
| `SP::EditorUtils::ShouldFlip` | 0x004a7ea0 | 0x004a83b0 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:11810 |
| `SP::EditorUtils::GetMirrorRotation` | 0x004a8e10 | 0x004a9330 | exact | match/slices/s004a8e10/s004a8e10.cpp |
| `cSPEditorLimbStructure::MirrorTargets` | 0x00489530 | 0x00489a30 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:6489 |
| `SP::EditorUtils::GetFirstFootBlock` | 0x004a9840 | 0x004a9d60 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:12153 |
| `FindSymmetricFoot` | 0x004a9920 | 0x004a9e40 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:12168 |
| `SP::EditorUtils::IsAncestorSnappedToSymmetry` | 0x004a7e60 | 0x004a8370 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:11797 |
| `SP::EditorUtils::SetSymmetricBlocksUIState` | 0x004a7f30 | 0x004a8440 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:11824 |
| `SP::EditorUtils::BreakSymmetricReferences` | 0x004adc40 | 0x004ae160 | exact | match/synth/getter_u8_od.cpp |

**Tactile feedback animation for editor values**

- What the game does: The tactility manager animates editor values on a schedule. Types include colour channels, position X/Y/Z, uniform scale, animation, float, light direction, shadow darkness, cursor default/cross and transform. Easing is linear, spring or overshoot. Targets are set per block, per window or per model, then LerpBlockValue, LerpBlockTransform and LerpCursor move them over time.
- What a mod could do: Drive an editor value (for example a part's colour or scale) from a mod by setting a target and an easing style, to give custom feedback.
- Luau API it suggests: `editor.tactile.lerp(block, 'color_red', 1.0, 0.3, 'spring')`
- Value / difficulty: low / medium. Access: call, write-field.
- Data: eEditorTactileType enum 1 to 17 (ColorRed to Transform); eEditorTactileLerp 0 (linear), 1 (from history), 2 (spring), 3 (sine spring from history).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Enum values are read from the source, and the names are my guesses from the Tactile type names. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorTactilityManager::Init` | 0x005d87a0 | 0x005d8830 | exact | src/game/SPEditors/SPEditorTactilityManager.cpp:952 |
| `SP::cSPEditorTactilityManager::LerpCursor` | 0x005d88b0 | 0x005d8940 | exact | src/game/SPEditors/SPEditorTactilityManager.cpp:991 |
| `cSPEditorTactilityManager::LerpBlockValue` | 0x005db270 | 0x005db2b0 | equivalent | src/game/SPEditors/SPEditorTactilityManager.cpp:1197 |
| `cSPEditorTactilityManager::SetTargetValue` | 0x005db150 | 0x005db190 | equivalent | src/game/SPEditors/SPEditorTactilityManager.cpp:1173 |
| `SP::cSPEditorTactilityManager::LerpBlockTransform` | 0x005db390 | 0x005db3d0 | equivalent | src/game/SPEditors/SPEditorTactilityManager.cpp:1224 |
| `SP::cSPEditorTactilityManager::InitComponent` | 0x005d8c20 | 0x005d8cb0 | exact | src/game/SPEditors/SPEditorTactilityManager.cpp:1058 |

### Placing, picking and moving parts

Placement, snapping, picking and the events posted when the player lets go of a part.

**Editor tools post animation events when a manipulation ends**

- What the game does: Several manipulation tools fire an animated event when the player releases the mouse: stacking, pinning, spine resize, rotation, translate creature, and cell pinning. The event IDs show what the tool did: 0xda95baa5 (attached to a parent), 0x428e920 (detached or unparented), 0x8e04ce1a (stacked off a parent), 0x503b1435 (spine resize), 0xd77440ff (translate creature), 0x211685f7 (rotation), 0x0428e920 (pinning). Spine resize unpins the block first. Pinning also calls the repin helper and fires two other messages.
- What a mod could do: React to a player attaching, detaching, stacking, resizing, rotating, or moving parts in the editor. Good for achievements, part-count logs, or custom checks on the finished creature.
- Luau API it suggests: `ribosome.on('editor.partAttached', fn); ribosome.on('editor.partDetached', fn)`
- Value / difficulty: high / easy. Access: event, hook, message.
- Data: Event IDs: 0xda95baa5, 0x428e920, 0x8e04ce1a, 0x503b1435, 0xd77440ff, 0x211685f7, 0x03f1bf5d and 0x03f1bf5e (repin messages), 0x16d0daed (removed on release).
- Trust: Verified in code: the reviewer read the cited source. The meaning of each event ID is inferred from the tool that posts it. Not tested in game. Review: Checked StackingSimple::OnMouseUp: event 0xda95baa5 when a block keeps a parent after drag and had one before; 0x428e920 when it had a parent and now has none; 0x8e04ce1a when it had none and gained one. So the meanings given in the finding are partly swapped: 0xda95baa5 is re-attached/moved on a parent, 0x428e920 is detached, 0x8e04ce1a is newly attached. 0x428e920 and 0x0428e920 are the same id. The other tools were not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorManipulationStackingSimple::OnMouseUp` | 0x005bc630 | 0x005bc6f0 | exact | src/game/SPEditors/SPEditorManipulationStackingSimple.cpp:415 |
| `SP::cSPEditorManipulationPinning::OnMouseUp` | 0x005b1e30 | 0x005b1f30 | equivalent | src/game/SPEditors/SPEditorManipulationPinning.cpp:756 |
| `SP::cSPEditorManipulationSpineResize::OnMouseUp` | 0x005b7920 | 0x005b79e0 | exact | src/game/SPEditors/SPEditorManipulationSpineResize.cpp:872 |
| `SP::cSPEditorManipulationRotationHandle::OnMouseUp` | 0x005b4fa0 | 0x005b50a0 | exact | src/game/SPEditors/SPEditorManipulationRotationHandle.cpp:779 |
| `SP::cSPEditorManipulationTranslateCreature::OnMouseUp` | 0x005bd650 | 0x005bd710 | exact | src/game/SPEditors/SPEditorManipulationTranslateCreature.cpp:621 |
| `SP::cSPEditorManipulationCellPinning::OnMouseUp` | 0x005aada0 | 0x005aae60 | equivalent | src/game/SPEditors/SPEditorManipulationCellPinning.cpp:993 |
| `PlanarInter::OnMouseUp` | 0x005b4170 | 0x005b4270 | exact | src/game/SPEditors/SPEditorManipulationPlanarInterpenetration.cpp:253 |

**Connector snapping and replace-part flow**

- What the game does: SnapConnectors, FillEmptySocketsWillNullGraspers and GetAllLimbs handle joining connector and socket sets. SnapReplaceBlock, DoSnapReplace, UnsnapReplaceBlock and SetReplacePartDisplacement implement the 'replace a part with another' behaviour: a replacement is snapped into place, its displacement stored, and it can be unsnapped and put back.
- What a mod could do: Script part swaps (replace a leg, a mouth, a limb) and inspect which sockets are empty. Enumerate all limb blocks of a creature.
- Luau API it suggests: `game.editor.replacePart(part, socket, newPartKey); game.editor.limbs(part)`
- Value / difficulty: medium / hard. Access: call, hook, read-field.
- Data: Block flags are tested as bit indices (for example 0x2d for foot blocks).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Bodies of SnapConnectors and FillEmptySocketsWillNullGraspers were only partly read. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorUtils::SnapReplaceBlock` | 0x004a1a70 | 0x004a1f80 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:10648 |
| `SP::EditorUtils::DoSnapReplace` | 0x004a2350 | 0x004a2860 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:10795 |
| `SP::EditorUtils::UnsnapReplaceBlock` | 0x004a1e10 | 0x004a2320 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:10711 |
| `SP::cSPEditorBlock::SetReplacePartDisplacement` | 0x004a1d60 | 0x004a2270 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:10700 |
| `SP::EditorUtils::SnapConnectors` | 0x004a0900 | 0x004a0e10 | equivalent | src/game/SPBake/SPEditorManipulationUtilities.cpp:10406 |
| `SP::EditorUtils::FillEmptySocketsWillNullGraspers` | 0x004a0bf0 | 0x004a1100 | equivalent | src/game/SPBake/SPEditorManipulationUtilities.cpp:10462 |
| `SP::EditorUtils::GetAllLimbs` | 0x004a0020 | 0x004a0530 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:10247 |

**Snap a part to a socket**

- What the game does: SnapBlockToSocket(block, unused, target) snaps a part onto a socket block. If the target has a socket and any child is flagged as needing a scale list, it sends message 0x48e5911 with block, target and a float computed from CountSnapBlocks. The listener (SPAppModeEditorBase.cpp:15086) treats that message as MsgReplaceRollover and shows a 'Replace for N' price rollover, so the float is a price, not a vertex count as first claimed. It then pins the block to the target, sets attributes and repins the block to the torso with symmetry handling.
- What a mod could do: Trigger or react to snapping parts in the creature editor. Read the number of vertices affected when a scaled part snaps.
- Luau API it suggests: `ribosome.on('editor.partSnapped', fn) with {part, socket, vertexCount}; game.editor.snapPart(part, socket)`
- Value / difficulty: medium / hard. Access: event, message, call.
- Data: Message 0x48e5911 (args: block, target, vertex count as float).
- Trust: Verified in code: the reviewer read the cited source. Field offsets in the editor block header are unreliable. The float's exact meaning (named 'verts' in the source) is doubtful because the receiver displays it as a cost. Not tested in game. Review: Read the sender and the listener; the message is the replace-price rollover, so the 'vertex count' claim was corrected. Value lowered: hooking it only helps with the replace-price popup.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorUtils::SnapBlockToSocket` | 0x004a29a0 | 0x004a2eb0 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:10935 |

**Pick blocks and pinning picks**

- What the game does: PickBlocks and PickBlockForPinning select which parts a pointer or ray hits, for the editor's selection and pinning.
- What a mod could do: Find which parts a screen position or ray would select. Build custom selection tools.
- Luau API it suggests: `game.editor.pickParts(screenX, screenY) -> list of parts`
- Value / difficulty: medium / medium. Access: call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Only the names and signatures were read, not the bodies. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorUtils::PickBlocks` | 0x004a4840 | 0x004a4d50 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:11231 |
| `SP::EditorUtils::PickBlockForPinning` | 0x004a4d60 | 0x004a5270 | exact | match/slices/s004a4d60/s004a4d60.cpp |

**Alignment, stacking and pinning position math**

- What the game does: GetAlignmentPosition, GetLateralAlignmentPosition and GetLateralAlignmentToParent compute where a part should go to line up with its neighbours or parent. GetMissStackingPosition finds a spot when a placement misses, by stacking against floor and piles through a physics floor filter. RepinBlockToTorso re-pins a part to the torso surface. GetSnapPoint and GetLookAtRotation compute snap points and facing. MoveBlockOrientToSurfaces (0x0049a2a0) orients a part to surfaces and sends messages 0x3f1bf58 (block) and 0x3f1bf59 (transform) when the pin changes.
- What a mod could do: Compute where a part would land for a given camera ray or surface. Listen to placement or re-pin events. Build scripted placement tools.
- Luau API it suggests: `game.editor.placementFor(part, ray) ; ribosome.on('editor.partPinned', fn)`
- Value / difficulty: medium / hard. Access: call, event, message.
- Data: Messages 0x3f1bf58 (block-level pin change) and 0x3f1bf59 (transform change; carries origin position and orientation).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The math is complex and was only skimmed. GetScreenPosition (004a3760) is a stub in this decompile and is not used. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorUtils::GetAlignmentPosition` | 0x00490a70 | 0x00490f20 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:7472 |
| `SP::EditorUtils::GetLateralAlignmentPosition` | 0x0048ef30 | 0x0048f3e0 | equivalent | src/game/SPBake/SPEditorManipulationUtilities.cpp:7100 |
| `SP::EditorUtils::GetLateralAlignmentToParent` | 0x00492e70 | 0x00493320 | equivalent | src/game/SPBake/SPEditorManipulationUtilities.cpp:7779 |
| `SP::EditorUtils::GetMissStackingPosition` | 0x0048dcd0 | 0x0048e180 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:6944 |
| `SP::EditorUtils::RepinBlockToTorso` | 0x0049fbd0 | 0x004a00e0 | equivalent | src/game/SPBake/SPEditorManipulationUtilities.cpp:10196 |
| `SP::EditorUtils::GetLookAtRotation` | 0x004a89e0 | 0x004a8f00 | equivalent | src/game/SPBake/SPEditorManipulationUtilities.cpp:11997 |
| `MoveBlockOrientToSurfaces` | 0x0049a2a0 | 0x0049a7a0 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:9128 |

**Placing, moving, swapping and removing objects in a community**

- What the game does: The community editor's placement flow: StartObjectPlacement(obj) clears the manipulated object, noun and slot state and rejects objects that are not placeable; EndObjectPlacement(window, message) is a UI message handler that commits a placement or, when the object is flagged invalid (dropped on nothing), removes it from the community and sells it back through GetObjectCost(obj, 1, -1), refunding to the budget window. HandleSwapObject, RemoveObjectFromCommunity, SetManipulatedObject, snap-point helpers and vehicle placement exist around them.
- What a mod could do: Place or remove buildings and vehicles from script, snap a placed object to a point, or react when the player places or removes something.
- Luau API it suggests: `game.editor.place(modelKey, pos); game.editor.remove(obj); ribosome.on('editor.placed', fn(obj, modelType) end)`
- Value / difficulty: medium / hard. Access: call, hook, event, write-field.
- Data: Noun IDs managed through cGameNounManager RemoveNoun. Slot indices slotA, slotB, curSlotIndex. Snap distance tuning SnapDistanceZoomFactor, DisplacementLiftFactor.
- Trust: Verified in code: the reviewer read the cited source. These are UI event handlers that depend on editor state (selected object, swap object, budget window), not clean 'place object X at Y' calls. Scripted placement would need to drive them or replicate their state; overstated in the first pass. Not tested in game. Review: Read StartObjectPlacement and EndObjectPlacement; they are UI/message-driven, so 'place or remove from script' was an overstatement. Rating lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommunityEditor::StartObjectPlacement` | 0x00d0fcc0 | 0x00d0fcc0 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:6466 |
| `SP::cCommunityEditor::UpdateObjectPlacement` | 0x00d10840 | 0x00d10840 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:6782 |
| `SP::cCommunityEditor::EndObjectPlacement` | 0x00d10f90 | 0x00d10f90 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:6891 |
| `SP::cCommunityEditor::HandleSwapObject` | 0x00d10720 | 0x00d10720 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:6757 |
| `SP::cCommunityEditor::RemoveObjectFromCommunity` | 0x00d09d30 | 0x00d09d70 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:4884 |
| `SP::cCommunityEditor::SnapPointToPlanetIfNecessary` | 0x00d09f00 | 0x00d09f40 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:4918 |
| `SP::cCommunityEditor::GetIndexOfClosestSnapPoint` | 0x00d0b710 | 0x00d0b750 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:5564 |
| `SP::cCommunityEditor::StartSnapAttractorEffects` | 0x00afab70 | 0x00afaaf0 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:4174 |
| `SP::cCommunityEditor::CreateVehicleFromModelType` | 0x00bf4b10 | 0x00bf4c50 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:4220 |
| `cCommunityEditor::UpdateVehiclePlacement` | 0x00d0ae50 | 0x00d0ae90 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:5368 |
| `cCommunityEditor::EndVehiclePlacement` | 0x00d11730 | 0x00d11730 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:7045 |

**Translate and move a part with its snapped children**

- What the game does: TranslateModel shifts the whole model by a vector, with symmetry turned off during the move and each block then repositioned. MoveBlockAndTranslateSnappedBlocks moves one block and drags along the blocks snapped to it.
- What a mod could do: Move a whole creature, or one part with its attached sub-parts, from a script (for example to re-centre a model).
- Luau API it suggests: `game.editor.translateModel(model, dx, dy, dz)`
- Value / difficulty: medium / medium. Access: call.
- Data: None beyond the symmetry flag.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Bodies were only partly read. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::EditorUtils::TranslateModel` | 0x004934d0 | 0x00493980 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:7846 |
| `SP::EditorUtils::MoveBlockAndTranslateSnappedBlocks` | 0x00493ce0 | 0x00494190 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:7962 |

**Editor mouse, keyboard and picking**

- What the game does: OnMouseMove and OnKeyDown/OnKeyUp handle editor input. Pick returns an EditorPickResult from a screen point (and a blocks-only flag). SetActiveBlock and SetRolloverHandle set the block or handle under the cursor. OnBlockWheel handles the wheel over a block. These feed the rollover and hint system.
- What a mod could do: React to clicks on a part; add custom picking rules; change what the cursor highlights; add shortcuts.
- Luau API it suggests: `ribosome.on('editor.pick', fn); ribosome.on('editor.mouse_move', fn)`
- Value / difficulty: medium / medium. Access: hook, event, read-field.
- Data: None specific beyond these functions.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Read from source only; not tried in the game. Hotkeys already exist in Ribosome. This is about picking and rollover, which may be more useful.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cAppModeEditorBase::Pick` | 0x0057af00 | 0x0057af00 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:10571 |
| `SP::cAppModeEditorBase::OnMouseMove` | 0x005737d0 | 0x005737d0 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8704 |
| `cAppModeEditorBase::OnKeyDown` | 0x00585830 | 0x00585830 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:12950 |
| `cAppModeEditorBase::OnKeyUp` | 0x00585860 | 0x00585860 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:12957 |
| `SP::cAppModeEditorBase::SetRolloverBlock` | 0x00573c00 | 0x00573c00 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8814 |
| `SP::cAppModeEditorBase::SetRolloverHandle` | 0x00573d70 | 0x00573d70 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8861 |
| `SP::cAppModeEditorBase::ScaleBlock` | 0x00582250 | 0x00582250 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:12265 |

**Pick a placed object under the cursor and find the nearest**

- What the game does: Owner::Pick casts a pick through the Gonzago model world (falling back to a second world w1) with a filter built from a type byte and an id, then, if the hit has a component, queries it for the id 0x17f243b and returns that ref plus the hit point. Owner::FindNearest does a radius search from a position. PickSegment tests a segment against an object. GetNounOffset returns a noun's offset vector by id, and CanSelect says whether an object may be selected.
- What a mod could do: Let a mod make selection tools, add rules for what can be picked, or read the hit point under the mouse.
- Luau API it suggests: `game.pick(x, y, filter) ; game.findNearest(pos, radius) ; game.canSelect(obj)`
- Value / difficulty: medium / medium. Access: call.
- Data: Component query id 0x17f243b; filter struct with type byte and field e.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Meaning of the filter fields is inferred. The component id name is unknown. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `Owner::Pick` | 0x00b35ec0 | 0x00b35fd0 | exact | src/game/SPGonzago/_at_00b30000.cpp:1349 |
| `Owner::FindNearest` | 0x00b35d30 | 0x00b35e40 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:1304 |
| `PickSegment` | 0x00b35bf0 | 0x00b35d00 | exact | src/game/SPGonzago/_at_00b30000.cpp:1268 |
| `GetNounOffset` | 0x00b35b80 | 0x00b35c90 | exact | src/game/SPGonzago/_at_00b30000.cpp:1259 |
| `CanSelect` | 0x00b36030 | 0x00b36140 | exact | src/game/SPGonzago/_at_00b30000.cpp:1389 |
| `GetEditorFloat` | 0x00b35fa0 | 0x00b360b0 | exact | src/game/SPGonzago/_at_00b30000.cpp:1376 |

### Handles, camera, tooltips and effects in the editors

Visual aids of the editors: handles, cameras, rollovers and one-shot effects.

**Handle styling properties per state**

- What the game does: Handles are styled by state (0 to 3). LoadProps reads the handle property list: animate-in and animate-out times, fade-in and fade-out times, a default scale, default model and overdraw keys, and an overdraw flag. Alpha and colour for each state come from fixed property ids, separately for the handle and its overdraw pass.
- What a mod could do: Recolour or re-fade editor handles by editing the property list, for accessibility or a custom editor theme.
- Luau API it suggests: `editor.handleStyle(state) returns colour and alpha`
- Value / difficulty: low / easy. Access: read-field, write-field, tuning.
- Data: props 0x050fc37a to 0x050fc37d (animate and fade times), 0x050fc24d (default scale), 0x050fc326 and 0x050fc327 (default model and overdraw keys), 0x050fc33e (overdraw flag); alpha 0x050fc1d0, 0x050fc1d2, 0x050fc1d4 and overdraw 0x050fc1d1, 0x050fc1d3, 0x050fc1d5; colour 0x050fc187, 0x050fc189, 0x050fc18b and overdraw 0x050fc188, 0x050fc18a, 0x050fc18c; state 1 is fully transparent.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. State numbering (0 to 3) and the state meaning are inferred from the switch cases. LoadProps is equivalent, not byte-exact. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorHandle::LoadProps` | 0x0047d950 | 0x0047de50 | equivalent | src/game/SPBake/SPEditorHandle.cpp:295 |
| `cSPEditorHandle::Init` | 0x0047db30 | 0x0047e030 | exact | src/game/SPBake/SPEditorHandle.cpp:334 |
| `SP::cSPEditorHandle::GetHandleAlphaForState` | 0x0047e6e0 | 0x0047ebe0 | exact | src/game/SPBake/SPEditorHandle.cpp:507 |
| `SP::cSPEditorHandle::GetOverdrawHandleAlphaForState` | 0x0047e830 | 0x0047ed30 | exact | src/game/SPBake/SPEditorHandle.cpp:522 |
| `SP::cSPEditorHandle::GetHandleColorForState` | 0x0047e980 | 0x0047ee80 | exact | src/game/SPBake/SPEditorHandle.cpp:537 |
| `SP::cSPEditorHandle::GetOverdrawHandleColorForState` | 0x0047eaa0 | 0x0047efa0 | exact | src/game/SPBake/SPEditorHandle.cpp:558 |
| `SP::cSPEditorHandle::Shutdown` | 0x0047e2c0 | 0x0047e7c0 | exact | src/game/SPBake/SPEditorHandle.cpp:463 |

**Deform and rotation ball handles**

- What the game does: The deform handle (cSPEditorHandleDeform) sets its model data, copies it, updates its direction, and attaches to a block; its ring and rotation handle sub-types compute their position and orientation. The rotation ball computes its offset and is initialised from a block.
- What a mod could do: Hard to use. Only relevant to a custom editor tool that wants to place handles.
- Luau API it suggests: `none suggested`
- Value / difficulty: low / hard. Access: call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Editor UI plumbing. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorHandleDeform::SetData` | 0x0047fd30 | 0x00480230 | exact | src/game/SPBake/SPEditorHandleDeform.cpp:398 |
| `SP::cSPEditorHandleDeform::UpdateDirection` | 0x0047fe20 | 0x00480320 | exact | src/game/SPBake/SPEditorHandleDeform.cpp:422 |
| `SP::cSPEditorHandleRotationBall::CalculateBallOffset` | 0x00483140 | 0x00483640 | exact | src/game/SPBake/SPEditorHandleRotationBall.cpp:61 |
| `SP::cSPEditorHandleRotationBall::Init` | 0x00483350 | 0x00483850 | exact | src/game/SPBake/SPEditorHandleRotationBall.cpp:77 |

**Rotation ring handle: radius, animation and state**

- What the game does: The rotation ring handle computes its radius (from the bounding box or set directly), its ball offset, and its direction and time. AnimateOn queues the ring's animation on the animation manager (type 3) and starts it (state 4) at a time from its animate-in timer. SetState and SetModelScale change its state and scale. Shutdown and Destroy release it.
- What a mod could do: Read the editor handle radius. Hook the ring's animation to react when the rotation handle appears.
- Luau API it suggests: `ribosome.on('editor.handleShown', fn)`
- Value / difficulty: low / easy. Access: read-field, call, hook.
- Data: Animation type 3 (queue) and 4 (start) on the animation manager.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Editor UI only. The SetState row (0047ec40, RetailEditorHandle::SetState) is a different name in the same file. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorHandleRotationRing::SetRadius` | 0x00485200 | 0x00485700 | exact | src/game/SPBake/SPEditorHandleRotationRing.cpp:752 |
| `RetailRotationRing::GetRadius` | 0x00485110 | 0x00485610 | exact | src/game/SPBake/SPEditorHandleRotationRing.cpp:737 |
| `SP::cSPEditorHandleRotationRing::AnimateOn` | 0x004856d0 | 0x00485bd0 | exact | src/game/SPBake/SPEditorHandleRotationRing.cpp:842 |
| `SP::cSPEditorHandleRotationRing::SetState` | 0x00485690 | 0x00485b90 | exact | src/game/SPBake/SPEditorHandleRotationRing.cpp:832 |
| `RetailRotationRing::SetModelScale` | 0x00485850 | 0x00485d50 | exact | src/game/SPBake/SPEditorHandleRotationRing.cpp:862 |
| `SP::cSPEditorHandleRotationRing::GetHandleRadiusBasedOnBoundingBox` | 0x00484640 | 0x00484b40 | exact | src/game/SPBake/SPEditorHandleRotationRing.cpp:567 |
| `SP::cSPEditorHandleRotationRing::Shutdown` | 0x004858b0 | 0x00485db0 | exact | src/game/SPBake/SPEditorHandleRotationRing.cpp:871 |

**Rotation ball and ring manipulators**

- What the game does: cRotationBall and cRotationRing are the editor's rotation handles. They have init, read and write, set model, world position, radius and flag functions. The ring has a name and a highlighted-manipulator query.
- What a mod could do: Read the handle state while a part is rotated, or change the handle model.
- Luau API it suggests: `ribosome.editor.rotationHandle()`
- Value / difficulty: low / medium. Access: read-field, call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Editor gizmo; not important to most modders. FUN_00d15090 calls v078 on every noun in the game data vector when a global flag is set, which could be a refresh pass, but its purpose is unconfirmed. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cRotationBall::InitBall` | 0x00d1d810 | 0x00d1d810 | equivalent | src/game/SPGonzago/_at_00d10000.cpp:430 |
| `cRotationRing::InitRing` | 0x00d1dc20 | 0x00d1dc20 | equivalent | src/game/SPGonzago/_at_00d10000.cpp:554 |
| `FUN_00d15090 (refresh all nouns)` | 0x00d15090 | 0x00d15090 | exact | src/game/SPGonzago/_at_00d10000.cpp:308 |

**Rotation ring handles for cities and tribes: size, offset, colour and pop timing**

- What the game does: cRotationRingView draws the rotation handle ring around a city or tribe in the community editor. It reads handle radius, ring scale, ring offset, colours and pop time from the CommunityEditor property group, with separate values for city and tribe.
- What a mod could do: Restyle the rotation handles or change their size in a mod without touching the editor code.
- Luau API it suggests: `game.tuning.get('CommunityEditor', 'CityRotationRingScaleFactor') (already reachable through property access)`
- Value / difficulty: low / easy. Access: tuning, read-field.
- Data: CommunityEditor property group; IDs by name: CityRotationRingScaleFactor, CityRotationRingOffset, TribeRotationRingScaleFactor, TribeRotationRingOffset, CityRotationHandleRadiusScaleFactor, TribeRotationHandleRadiusScaleFactor, RotationHandleRadiusDefault, HandleColorDefault, HandleColorRollover, RotationHandlePopTimeMS (200 default).
- Trust: Verified in code: the reviewer read the cited source. Only the radius function was read. Colours and pop time unchecked. All values are property data in the CommunityEditor group. Not tried in game. Review: Read GetRingAnimationPercentage (00e91ce0). It reads CommunityEditor properties: RotationHandleRadiusDefault, CityRotationHandleRadiusScaleFactor and TribeRotationHandleRadiusScaleFactor (tribe when the object type check 0x4f396a66 is true). It is named GetRingAnimationPercentage in the source, but the body computes a radius scale. Colours and pop time were not read in the first function; the other three functions were not checked. Values are property data, so no script is needed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cRotationRingView::GetRingAnimationPercentage` | 0x00e91ce0 | 0x00e91cc0 | equivalent | src/game/SPGonzago/SPRotationRingView.cpp:524 |
| `SP::cRotationRingView::HandleSimulationUpdate` | 0x00e91e40 | 0x00e91e20 | equivalent | src/game/SPGonzago/SPRotationRingView.cpp:557 |
| `SP::cRotationRingView::SetIsVisible` | 0x00e91bd0 | 0x00e91bb0 | exact | src/game/SPGonzago/SPRotationRingView.cpp:451 |
| `SP::cRotationRingView::MakeView` | 0x00e923b0 | 0x00e92390 | equivalent | src/game/SPGonzago/SPRotationRingView.cpp:677 |

**Creature editor camera: zoom, angle and pitch**

- What the game does: The editor camera (Cam) moves toward a target, zooms with bounds (zoom factor clamped between two limits), changes yaw by AddAngle, and keeps a pitch value (UpdatePitch). Key and mouse handlers drive it.
- What a mod could do: Set the editor camera from a script, or give a cinematic framing. Limit zoom for a mod's own creature editor.
- Luau API it suggests: `editor.camera.zoom(f) ; editor.camera.setTarget(v, immediate)`
- Value / difficulty: medium / medium. Access: write-field, read-field, hook.
- Data: Camera fields: m38 (zoom), m58 and m5c (zoom minimum and maximum), m74 and m80 (position and target), m9c (dirty flag).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Field names are offsets. The zoom limit meaning is inferred from ZoomBy. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `Cam::SetSomething` | 0x005a2010 | 0x005a1ff0 | exact | src/game/SPEditors/_at_005a0000.cpp:391 |
| `Cam::ZoomBy` | 0x005a2200 | 0x005a21e0 | exact | src/game/SPEditors/_at_005a0000.cpp:431 |
| `Cam::AddAngle` | 0x005a2240 | 0x005a2220 | exact | src/game/SPEditors/_at_005a0000.cpp:447 |
| `Cam::UpdatePitch` | 0x005a22d0 | 0x005a22b0 | exact | src/game/SPEditors/_at_005a0000.cpp:466 |
| `Cam::OnKeyDown` | 0x005a2080 | 0x005a2060 | exact | src/game/SPEditors/_at_005a0000.cpp:399 |
| `Cam::OnMouseUp` | 0x005a21c0 | 0x005a21a0 | exact | src/game/SPEditors/_at_005a0000.cpp:423 |

**Community editor camera distances, zoom and bounds**

- What the game does: The editor camera takes its max distance from the centre by community size (small city, large city, tribe), with defaults 155, 30 and 15 for max distance. Default zoom is set by size too (small city 155, tribe 100). Camera phi defaults to 0.8. SetDefaultCamera applies these. Pre-rotation uses CameraPreRotateX and CameraPreRotateZ. Positions are checked against the community bounds, and a mouse-track function moves the camera.
- What a mod could do: Change how far the player can zoom in the colony or tribe editor, or change the default camera angle.
- Luau API it suggests: `game.editor.setCameraLimit('tribe', dist); ribosome.on('editor.camera', fn(cam) end)`
- Value / difficulty: medium / easy. Access: tuning, write-field, hook.
- Data: Tuning IDs CameraMaxDistanceFromCenterSmallCity, CameraMaxDistanceFromCenterLargeCity, CameraMaxDistanceFromCenterTribe, CameraDefaultZoomSmallCity, CameraDefaultZoomLargeCity, CameraDefaultZoomTribe, CameraDefaultPhi, CameraPreRotateX, CameraPreRotateZ, SnapDistanceZoomFactor (group CommunityEditor).
- Trust: Verified in code: the reviewer read the cited source. Default values in the code are the fallbacks used when tuning is missing. Needs testing in game. Review: Checked. Distances are read from a config lookup under the 'CommunityEditor' property list (FUN_00bcea30), so these are tunable data, not only hard-coded. Actual defaults: max camera anchor distance 30 (small city), 45 (large city), 15 (tribe); 155 is only the fallback when there is no community. Default zoom: small city 155, large city 190, tribe 100. Phi default 0.8. Large vs small city is decided by the city's mode value (not 0 and not 2 is large). Mod: override those property keys (CameraMaxDistanceFromCenterSmallCity/LargeCity/Tribe, CameraDefaultZoom*, CameraDefaultPhi) if the lookup reads the game's property files; not confirmed which file.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommunityEditor::GetMaxCameraAnchorDistanceFromCommunityCenter` | 0x00d0b090 | 0x00d0b0d0 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:5440 |
| `SP::cCommunityEditor::GetDefaultCameraDistance` | 0x00d0b220 | 0x00d0b260 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:5471 |
| `SP::cCommunityEditor::SetDefaultCamera` | 0x00d0b3b0 | 0x00d0b3f0 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:5502 |
| `SP::cCommunityEditor::GetCameraZoomProgramID` | 0x00d098b0 | 0x00d098f0 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:4774 |
| `SP::cCommunityEditor::CameraTrackMouse` | 0x00d099c0 | 0x00d09a00 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:4814 |
| `SP::cCommunityEditor::IsPositionInsideCommunityBounds` | 0x00d0b4d0 | 0x00d0b510 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:5525 |
| `SP::cCommunityEditor::BoundPositionInsideCommunity` | 0x00d0b540 | 0x00d0b580 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:5536 |

**Editor tooltips and rollover windows**

- What the game does: CanShowPreview decides whether a preview can be shown. RefreshTooltip and ShowRolloverWindows update the tooltip and the rollover windows. GetSelectedCost returns the cost shown for the selected object.
- What a mod could do: Change which tooltip or preview shows for an object.
- Luau API it suggests: `ribosome.on('editor.tooltip', fn(obj, text) return text end)`
- Value / difficulty: low / medium. Access: hook, read-field.
- Data: Rollover window IDs passed as arguments.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Partial text strings only. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cCommunityEditor::CanShowPreview` | 0x00d0a160 | 0x00d0a1a0 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:4989 |
| `cCommunityEditor::RefreshTooltip` | 0x00d0a390 | 0x00d0a3d0 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:5076 |
| `cCommunityEditor::ShowRolloverWindows` | 0x00d0a470 | 0x00d0a4b0 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:5112 |

**Paint-like-this rollover**

- What the game does: OnRollover and OffRollover handle the mouse entering and leaving the paint-like-this control.
- What a mod could do: Show custom text when the player hovers a paint control.
- Luau API it suggests: `ribosome.hook('editor.paintRollover', fn)`
- Value / difficulty: low / easy. Access: hook.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Only the rollover entry point was read. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorPaintLikeThis::OnRollover` | 0x005c0c80 | 0x005c0d70 | exact | src/game/SPEditors/SPEditorPaintLikeThis.cpp:567 |

**Building link effects and one-shot editor effects**

- What the game does: UpdateBuildingLinkEffects and RefreshOrCreateBuildingLinkEffect draw the visual links between buildings, creating them as needed. CreateOneShotEffect plays a one-time effect in the editor. PostEditorBehaviorMessage1, 2 and 3 post editor behaviour messages.
- What a mod could do: Change how buildings are linked visually, or play a one-shot effect in the editor.
- Luau API it suggests: `game.editor.oneShotEffect(effectId, pos)`
- Value / difficulty: low / medium. Access: call, event.
- Data: Editor behaviour message classes cEditorBehaviorMessage1, 2, 3.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Message meanings are not decoded. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommunityEditor::UpdateBuildingLinkEffects` | 0x00d11f80 | 0x00d11f80 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:7116 |
| `SP::cCommunityEditor::RefreshOrCreateBuildingLinkEffect` | 0x00d11950 | 0x00d11950 | equivalent | - |
| `SP::cCommunityEditor::CreateOneShotEffect` | 0x00d0ba80 | 0x00d0bac0 | complete-not-exact | src/game/SPGonzago/SPCommunityEditor.cpp:5618 |
| `PostEditorBehaviorMessage1` | 0x00d0bdd0 | 0x00d0be10 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:5698 |
| `PostEditorBehaviorMessage2` | 0x00d0be60 | 0x00d0bea0 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:5710 |
| `PostEditorBehaviorMessage3` | 0x00d0bef0 | 0x00d0bf30 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:5722 |

**Visual effect at a part socket**

- What the game does: PostXformEffect creates a visual effect by id through the effects manager, then sets its transform from a source block's position and matrix (flags 4 and 2) and returns the handle. KillSeti is the matching cleanup helper nearby.
- What a mod could do: Play a named visual effect at a part or socket from a script, for feedback in the editor.
- Luau API it suggests: `game.effects.playAt(effectId, part)`
- Value / difficulty: low / easy. Access: call.
- Data: Effect id is a 64-bit key passed to CreateVisualEffect.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The effect IDs used by the editor were not listed. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `PostXformEffect` | 0x004a88f0 | 0x004a8e00 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:11925 |
| `KillSeti` | 0x004a88d0 | 0x004a8de0 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:11917 |

**Editor tuning values for spine handles, vertebra colours and tuning keys**

- What the game does: LoadTuningValues reads editor tuning properties by property ID: spine handle colour, size, alpha, overdraw alpha and distance; vertebra rollover, selected, highlight and unselected colours; vertebra fade time; and several tuning keys for rotation ring, rotation ball, deform and ball connector handles.
- What a mod could do: Restyle the spine handles and vertebra colours by overriding tuning properties, or point the handles at different tuning keys.
- Luau API it suggests: `tuning.set('editor.spine_handle.size', 1.2)`
- Value / difficulty: low / easy. Access: tuning.
- Data: property IDs 0x04DC44CB to 0x04DC44CF (handle colour, size, alpha, overdraw alpha, distance); 0x04FE1603 to 0x04FE1607 (vertebra colours and fade time); 0x050FC283 to 0x050FC287 and 0xB8E88BEC, 0x3042E156 (tuning keys).
- Trust: Verified in code: the reviewer read the cited source. Two of the tuning keys are named unknownKeyA8 and unknownKey9C in the source, so their purpose is unknown. Not tested in game. Review: Read LoadTuningValues: it reads fixed tuning property ids into spine handle and vertebra colour fields. These are tuning data, so a data mod can set them. Value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorTuning::LoadTuningValues` | 0x005dbd20 | 0x005dbd60 | exact | src/game/SPEditors/SPEditorTuning.cpp:94 |

**Volume-effect script command and volume description**

- What the game does: Effects scripts get a volume command with sub-commands alpha, color, slicespacing, material and volumeset. A corner sub-command takes eight corner positions and normals, default box -1 to 1. Defaults are slice spacing 0.25, alpha 1, white colour, and a default resource ID 0x554771e5. VolumeRead loads the binary form of a volume description.
- What a mod could do: Tune or replace volumetric effects such as smoke or fire by editing effect scripts, or by writing volume descriptions with new corners and colours.
- Luau API it suggests: `effects.volume.set(name, {alpha=..., color=..., slicespacing=...})`
- Value / difficulty: low / medium. Access: tuning, write-field.
- Data: Sub-commands alpha, color, slicespacing, material, volumeset, corner; effect ID 0x2cf2626; default resource 0x554771e5; 8 corners with position and normal; ParseEnum token corner.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Visual result not checked in game. Exact meaning of each corner index is inferred from bit masks. The material sub-command is not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `'anonymous namespace'::VolumeAddCommands` | 0x007ef120 | 0x007ef1e0 | exact | src/game/SPEngine/SPAppVolumeDescription.cpp:487 |
| `'anonymous namespace'::cVolumeEffectCommand::OnRegister` | 0x007eea90 | 0x007eeb50 | exact | src/game/SPEngine/SPAppVolumeDescription.cpp:315 |
| `'anonymous namespace'::cVolumeEffectCommand::OnEndBlock` | 0x007eec80 | 0x007eed40 | exact | src/game/SPEngine/SPAppVolumeDescription.cpp:331 |
| `'anonymous namespace'::cVolumeSetCommand::Execute` | 0x007eed10 | 0x007eedd0 | equivalent | src/game/SPEngine/SPAppVolumeDescription.cpp:342 |
| `VolumeCmd::Alpha` | 0x007ee700 | 0x007ee7c0 | exact | src/game/SPEngine/SPAppVolumeDescription.cpp:255 |
| `SP::cVolumeDescription::cVolumeDescription` | 0x007ee540 | 0x007ee600 | equivalent | src/game/SPEngine/SPAppVolumeDescription.cpp:214 |
| `SP::VolumeRead` | 0x007ee630 | 0x007ee6f0 | exact | match/slices/s007ee630/s007ee630.cpp |

**Community centre, community bounds and object-specific data**

- What the game does: GetCommunityCenter returns the centre of the community. SetObjectSpecificData attaches data to an object placed in the community, and SetSelectedObject sets the selected object.
- What a mod could do: Find the centre of a community or planet build area, or read and set per-object data.
- Luau API it suggests: `game.community.center(community); game.editor.selected()`
- Value / difficulty: medium / easy. Access: read-field, write-field.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommunityEditor::GetCommunityCenter` | 0x00d09960 | 0x00d099a0 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:4798 |
| `SP::cCommunityEditor::SetObjectSpecificData` | 0x00d09ad0 | 0x00d09b10 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:4839 |
| `cCommunityEditor::SetSelectedObject` | 0x00d0bcf0 | 0x00d0bd30 | exact | src/game/SPGonzago/SPCommunityEditor.cpp:5652 |

**Vehicle placement and attractor effects in the community editor**

- What the game does: StartVehicleAttractorEffects starts visual attractor effects for vehicles being placed. EndVehiclePlacement drops the manipulated noun and retargets the editor. UpdateBuildingLinkEffect updates a link effect for buildings. Several functions are only partly recovered.
- What a mod could do: React to a vehicle being placed in the community editor, or hook the placement end to validate the placed vehicle.
- Luau API it suggests: `ribosome.on('community.vehiclePlaced', fn)`
- Value / difficulty: medium / medium. Access: hook, event.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Partial recovery for three of the four functions. Event meaning from the function name only. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommunityEditor::StartVehicleAttractorEffects` | 0x00d0ddc0 | 0x00d0ddc0 | equivalent | src/game/SPGonzago/_at_00d0d0e0_b.cpp:91 |
| `SP::cCommunityEditor::EndVehiclePlacement` | 0x00d0d570 | 0x00d0d570 | partial | src/game/SPGonzago/_at_00d0d0e0_b.cpp:95 |
| `SP::cCommunityEditor::cCommunityEditor` | 0x00d0d200 | 0x00d0d200 | partial | src/game/SPGonzago/_at_00d0d0e0_b.cpp:94 |
| `SP::cCommunityEditor::UpdateBuildingLinkEffect` | 0x00d0d880 | 0x00d0d880 | partial | src/game/SPGonzago/_at_00d0d0e0_b.cpp:97 |

**Colony editor cursor attachment**

- What the game does: cPlaceholderColonyEditorCursorAttachment is the colony editor cursor. MakeView builds its view, and HandleSimulationUpdate_c40 handles the simulation update. A cursor key (ColonyCursorKey) identifies the instance by type and group.
- What a mod could do: Hook the colony cursor update, or read the cursor type and group.
- Luau API it suggests: `ribosome.on('editor.colonyCursorUpdate', fn)`
- Value / difficulty: low / medium. Access: hook, read-field.
- Data: ColonyCursorKey fields type, group, instance.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Placeholder class name suggests this path may not be used by the shipped game; not confirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cPlaceholderColonyEditorCursorAttachment::HandleSimulationUpdate_c40` | 0x00e90c40 | 0x00e90c20 | exact | src/game/SPGonzago/_at_00e90000.cpp:215 |
| `SP::cPlaceholderColonyEditorCursorAttachment::MakeView` | 0x00e90be0 | 0x00e90bc0 | exact | src/game/SPGonzago/_at_00e90000.cpp:194 |

### Creature abilities

Ability icons, levels and the tables that map an ability to its property.

**Map creature abilities to property ids by level**

- What the game does: GetPropIDForAbility takes an ability hash and a level (1 to 5) and returns the property id for that ability at that level. The table covers the carnivore, herbivore and proboscis abilities and the Adventurer powers (missiles, energy blade, holo charm, lightning sword, pulse gun, armour, shield, regeneration, summon swarm, mind meld, poison blade, freeze, dances and songs, hover, stealth field, jump jet, energy storage). Levels beyond the table use the top level, and the Adventurer powers with several tiers fall back to tier 1.
- What a mod could do: Add or rebalance creature powers: a mod could map a new ability to an existing property, or change which tier a level uses. Another use is listing every ability a creature can carry.
- Luau API it suggests: `ribosome.abilities.propFor(abilityHash, level), ribosome.hook(0x00459370, fn)`
- Value / difficulty: medium / easy. Access: hook, tuning.
- Data: ability hashes such as 0x31c3e5b2, 0x022e7847, 0x022e785c, 0x04d18972, 0x073ce5dd, 0x075f5bab; the Adventurer names used include Adventurer_Missile1 to 3, Adventurer_EnergyBlade1 to 3, Adventurer_HoloCharm1 to 3, Adventurer_LightningSword1 to 3, Adventurer_PulseGun1 to 3, Adventurer_HealthRegen, Adventurer_SummonSwarm1, Adventurer_MindMeld1, Adventurer_PoisonBlade1, Adventurer_Freeze1, Adventurer_Hover1, Adventurer_StealthField1, Adventurer_JumpJet1, Adventurer_InspiringSong1 to 3, Adventurer_StunningDance1 to 3, Adventurer_ConfettiPose1 to 3, Adventurer_EnergyStorage1; carnivore and herbivore names CL_Herbivore_Carnivore, CL_Herbivore_Proboscis, CL_Carnivore_Proboscis, CL_Herbivore_Carnivore_Proboscis.
- Trust: Verified in code: the reviewer read the cited source. Hashes are the game's own; the names are the PropHash inputs in the source, so a mod needs the hash values, not names. Mapping is data in code, so a mod would need a hook or a patch to change it. Not run in game. Review: Checked the table in GetPropIDForAbility. Switch on ability hash returns a property id, with five tiers for most abilities and a single id for some (e.g. 0x31c3e5b2, 0x04d18972). Default for level over 5 is the top tier. The claim that Adventurer powers fall back to tier 1 is not what the code shows; the tiers simply return their own ids. Pure function, so hook with a replacement; value medium since it only changes editor ability property lookup.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::CapabilityManager::GetPropIDForAbility` | 0x00459370 | 0x00459840 | exact | src/game/SPBake/SPEditorCapabilityManager.cpp:144 |
| `SP::CapabilityManager::InitNonDeformAnimations` | 0x00458f60 | 0x00459430 | exact | src/game/SPBake/SPEditorCapabilityManager.cpp:89 |

**Ability level shown on a verb icon, read from creature stats**

- What the game does: GetLevelForType maps an ability key hash (for example glide 0xb0f439a4, stealth 0xad68447a) to a creature stat field at a fixed offset, and returns -1 for keys it does not map. The icon's level is capped by a max level property (default 5). cSPCreatureVerbIconData::Init fills these in from the creature's stats.
- What a mod could do: Read a creature's ability levels for a mod's UI, or adjust the level cap for a mod's power system.
- Luau API it suggests: `creature.abilityLevel(id, 'glide')`
- Value / difficulty: medium / easy. Access: read-field, call.
- Data: ability key hashes 0x93a8cfc8, 0x99f85c5b, 0x9e3f42cb, 0xa09e2868, 0xb0f439a4 (glide), 0xad68447a (stealth), 0xbe1409e9, 0xb3ed313f, 0xc1e9f31c, 0xcfa9bdb5, 0xcaaf9176, 0xc3d98d60; stat offsets 0x5f4 to 0x690 and 0x640 (float); max level property 0x6678640.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Offsets and the meaning of each key are inferred from the switch; only glide and stealth have comments. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::GetLevelForType` | 0x005e4db0 | 0x005e4de0 | equivalent | src/game/SPEditors/SPEditorVerbIconData.cpp:223 |
| `SP::cSPCreatureVerbIconData::Init` | 0x005e5950 | 0x005e5980 | exact | src/game/SPEditors/SPEditorVerbIconData.cpp:391 |
| `SP::cSPEditorVerbIconData::Init` | 0x005e5470 | 0x005e54a0 | exact | src/game/SPEditors/SPEditorVerbIconData.cpp:297 |

**Verb icon charge, level and layout**

- What the game does: Each verb icon has a charge state (IsChargeReady, EndCharge, with an interpolation value that animates toward a target), a level (SetLevel, GetLevel), flashing (EndFlashing) and a layout area (SetArea, LayoutInit).
- What a mod could do: Read whether an ability is ready to use, or set its level to show a custom state.
- Luau API it suggests: `editor.verbIcon(id).isReady()`
- Value / difficulty: low / easy. Access: read-field, write-field, call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Readiness depends on window flags; flag meanings are not confirmed. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorVerbIcon::IsChargeReady` | 0x005e2be0 | 0x005e2c10 | exact | src/game/SPEditors/SPEditorVerbIcon.cpp:1390 |
| `SP::cSPEditorVerbIcon::SetLevel` | 0x005e2ec0 | 0x005e2ef0 | exact | src/game/SPEditors/SPEditorVerbIcon.cpp:1487 |
| `SP::cSPEditorVerbIcon::cVerbIconInterpolationValue::Init` | 0x005e1c80 | 0x005e1cc0 | exact | src/game/SPEditors/SPEditorVerbIcon.cpp:1119 |

**Verb icon click and toggle messages**

- What the game does: OnClick posts a VerbIconClickMessage. If the icon is toggled it sends 0x4aca143, otherwise 0xd418db2d. The message carries the icon's data and collection ID.
- What a mod could do: React to a player clicking a creature ability or power in the editor, for example to run a custom effect or show a tooltip.
- Luau API it suggests: `ribosome.on('editor.verb.click', fn) with {ability, collection}`
- Value / difficulty: medium / easy. Access: event, message.
- Data: message IDs 0x4aca143 (toggle) and 0xd418db2d (click); VerbIconClickMessage(icon data, collection ID).
- Trust: Verified in code: the reviewer read the cited source. The message struct layout is read from the calls. Not tested in game. Review: Checked OnClick: toggled sends 0x4aca143, else 0xd418db2d, both with a VerbIconClickMessage(iconData, collectionID). Exact.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorVerbIcon::OnClick` | 0x005e2c30 | 0x005e2c60 | exact | src/game/SPEditors/SPEditorVerbIcon.cpp:1400 |

**Verb icon tray layout and base stat**

- What the game does: Init sets up a tray of verb icons from a layout key and properties. LayoutTray places the icons, SetBaseStat sets the base value the tray shows, SetVerbIconSize and SetMaxArea size them, and RemoveVerbIconInternal removes an icon.
- What a mod could do: Add or resize the ability tray for a mod power set, or change the base stat shown on it.
- Luau API it suggests: `editor.verbTray.setBaseStat(12)`
- Value / difficulty: low / medium. Access: call, write-field.
- Data: tray name and description property IDs 0x4acedf4 and 0x4acedf9; layout group 0x40464100.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Tray name and description IDs are read from the source; I did not look up their strings. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorVerbIconTray::Init` | 0x005e7830 | 0x005e7860 | exact | src/game/SPEditors/SPEditorVerbIconTray.cpp:1450 |
| `SP::cSPEditorVerbIconTray::SetBaseStat` | 0x005e75c0 | 0x005e75f0 | exact | src/game/SPEditors/SPEditorVerbIconTray.cpp:1388 |
| `SP::cSPEditorVerbIconTray::LayoutTray` | 0x005e6400 | 0x005e6430 | equivalent | src/game/SPEditors/SPEditorVerbIconTray.cpp:1034 |

**Creature ability sets loaded from property-set tables**

- What the game does: FUN_00d1f2a0 fills five global arrays of creature ability objects by calling FUN_00d1f160(groupId, keys, count, array): for group 0xdd91ac58 with 3, 2 and (only if FUN_00685520(2)) 2 key ids, and for group 0xc85c1f8b with 6 and 6 key ids. For each key it asks the PropertyManager for a property list and, if found, allocates a 0x13c-byte cCreatureAbility ('Simulator/cCreatureAbility') and initialises it. FUN_00d1f3c0 releases them.
- What a mod could do: Swap in extra ability entries, or read which abilities a creature has. A mod could list the ability slots of a creature from Luau.
- Luau API it suggests: `ribosome.abilities.list(creature), ribosome.on('creature.abilitiesLoaded', fn)`
- Value / difficulty: medium / hard. Access: read-field, write-field, hook.
- Data: Set keys 0xdd91ac58 and 0xc85c1f8b; group key tuples e.g. 0x6282938f, 0xe10f1680, 0x042592a5; global slot arrays g_169de30, g_169de3c, g_169de44, g_169de4c, g_169de64.
- Trust: Verified in code: the reviewer read the cited source. Keys and groups are hard-coded here. Which abilities they are is unconfirmed. Not tested in game. Review: Read both functions; the structure matches. Value lowered because extra abilities would come from adding property files, not from patching this table.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `FUN_00d1f2a0 (ability set init)` | 0x00d1f2a0 | 0x00d1f2a0 | exact | src/game/SPGonzago/_at_00d10000.cpp:759 |
| `FUN_00d1f160 (ability loader)` | 0x00d1f160 | 0x00d1f160 | equivalent | src/game/SPGonzago/_at_00d10000.cpp:699 |

**Creature ability verb icons and levels**

- What the game does: A builder for verb icon data (cSPEditorVerbIconData) gets a property list for each ability ID through CapabilityManager::GetPropIDForAbility, then sets mLevel and mMaxLevel (both 3.0 for the first icon). Different ability IDs are picked from the model's flags. The verb icon list is what the creature editor shows for abilities.
- What a mod could do: Show creature ability levels in a mod UI, or add new ability icons.
- Luau API it suggests: `ribosome.editor.ability_icons(model)`
- Value / difficulty: medium / medium. Access: read-field,call.
- Data: Ability IDs used: 0x4d18efd, 0x4d192a14, 0x4d192a2, 0x4d192a1, 0x177209ee; property group 0x1b68db4.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Which function is the builder is inferred from the call sites in the slice. Not verified in the TSV source.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `Editor verb icon builder (creature abilities)` | 0x004e6c60 | 0x004e6cd0 | exact | match/slices/s004e6c60/s004e6c60.cpp |

**Species summarizer parameters**

- What the game does: cCellSpeciesSummarizer::ExtractParameters fills a list of declared parameters for a cell key using the species summarizer params, reserving two entries. The declared parameters feed the species summary.
- What a mod could do: Read or add the parameters a species summary reports for a creature.
- Luau API it suggests: `game.species.summaryParams(key)`
- Value / difficulty: low / medium. Access: call.
- Data: Parameter list of DeclareParam entries.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Only two parameters are declared in this function. Read from code only; not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCellSpeciesSummarizer::ExtractParameters` | 0x00e84b20 | 0x00e84ad0 | exact | src/game/SPGonzago/SPCellSlowCompile.cpp:1585 |

### Creature paint and skins

The skin paint system builds a creature's skin from paint scripts, particles and render passes.

**Paint themes: extract, apply and region colour**

- What the game does: cSPEditorPaintThemeRetail can extract a theme from a model (ExtractFromModel), read one from a property (ReadFromProp, ReadSkinThemeFromProp), and apply it to a model: for skin-paint model types it sets each of three skin effects and colours (with seed) when the effect is non-zero, and it can apply to a single block. It also finds the most frequent paint for a region, the closest regions, sets a region colour, and extracts region paint data from a palette.
- What a mod could do: Save and load creature paint presets. Recolour a creature by region. Copy one creature's paint onto another.
- Luau API it suggests: `game.creature.paint.extract(model) -> theme ; game.creature.paint.apply(model, theme)`
- Value / difficulty: medium / medium. Access: call, read-field, write-field.
- Data: Skin effects (three, with seeds) and skin colours (three). Region paint types checked by IsSkinPaintType and IsRegionPaintType.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Region tables and palette structure were not traced. The TSV name for 004bbe90 (ExtractSkinPaintData) disagrees with the body at its line, so that row was not used. Code-read only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorPaintThemeRetail::Apply (model)` | 0x004b2f80 | 0x004b34a0 | exact | src/game/SPBake/SPEditorPaintTheme.cpp:1216 |
| `SP::cSPEditorPaintThemeRetail::Apply (block)` | 0x004b3190 | 0x004b36b0 | exact | src/game/SPBake/SPEditorPaintTheme.cpp:1249 |
| `SP::cSPEditorPaintThemeRetail::ExtractFromModel` | 0x004b2800 | 0x004b2d20 | exact | src/game/SPBake/SPEditorPaintTheme.cpp:947 |
| `SP::cSPEditorPaintThemeRetail::ReadSkinThemeFromProp` | 0x004b29b0 | 0x004b2ed0 | exact | src/game/SPBake/SPEditorPaintTheme.cpp:1024 |
| `SP::cSPEditorPaintTheme::ReadFromProp` | 0x004b2bb0 | 0x004b30d0 | exact | src/game/SPBake/SPEditorPaintTheme.cpp:1139 |
| `SP::cSPEditorPaintThemeRetail::GetMostFrequentPaintForRegion` | 0x004b3660 | 0x004b3b80 | exact | src/game/SPBake/SPEditorPaintTheme.cpp:1438 |
| `SP::cSPEditorPaintThemeRetail::GetClosestRegions` | 0x004b3b20 | 0x004b4040 | exact | src/game/SPBake/SPEditorPaintTheme.cpp:1580 |
| `SP::cSPEditorPaintTheme::SetRegionColor` | 0x004b3c70 | 0x004b4190 | exact | src/game/SPBake/SPEditorPaintTheme.cpp:1680 |
| `SP::cSPEditorPaintTheme::ExtractRegionPaintData` | 0x004b4930 | 0x004b4e50 | exact | src/game/SPBake/SPEditorPaintTheme.cpp:1965 |

**Effect dispatch and RTT draw**

- What the game does: cRTTBuffer is a render-to-texture buffer that draws quads for the skin paint. EffectsDispatch (005291f0) sets the global transform type and copies a 4x4 matrix into it. DrawQuad, PrepareState, BeginDraw and the constructor set up the target.
- What a mod could do: Hook the paint's render-to-texture step for custom effects.
- Luau API it suggests: `ribosome.d3d.on_rtt_draw(fn)`
- Value / difficulty: low / hard. Access: hook.
- Data: Global soft-state flags and transform type (g_transformType); a 4x4 matrix copy.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Global state is shared, so hooks would need care. Not tested.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cEffectsModel::Dispatch` | 0x005291f0 | 0x005291f0 | equivalent | src/game/SPBake/SPSkinnerRTT_SporeApp.cpp:291 |
| `nSPSkinner::cRTTBuffer::DrawQuad` | 0x00528e90 | 0x00528e90 | equivalent | src/game/SPBake/SPSkinnerRTT_SporeApp.cpp:253 |
| `nSPSkinner::cRTTBuffer::PrepareState` | 0x005293a0 | 0x005293a0 | exact | src/game/SPBake/SPSkinnerRTT_SporeApp.cpp:326 |
| `nSPSkinner::cRTTBuffer::cRTTBuffer` | 0x005288f0 | 0x00528900 | equivalent | src/game/SPBake/SPSkinnerRTT_SporeApp.cpp:190 |

**Skin mesh build and block error messages**

- What the game does: BuildMeshJobCallback (00524a50) builds the paint mesh for the skin in a job. The paint system validates each block and reports errors with ReportBlockError: invalid mesh, out-of-bounds texture coordinates, format without tangents (the message asks for Maya material tangents), or no texture coordinates / a missing texture coordinate at every vertex. HACK_BuildZPRMesh (00525360) builds a special mesh.
- What a mod could do: Find which creature block failed to build a paint mesh, or make a custom skin mesh that passes the checks.
- Luau API it suggests: `ribosome.paint.on_mesh_error(fn)`
- Value / difficulty: medium / medium. Access: read-field,hook.
- Data: Error strings: 'contains an invalid mesh', 'contains out-of-bounds texture coordinates', 'is not in a recognized format -- please make sure the maya material exports tangents', 'does not have any texture coordinates', 'does not have a texture coordinate at every vertex'.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. HACK_BuildZPRMesh is named HACK in the source, so it may be a special case. Not tested.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `nSPSkinner::cPaintSystem::BuildMeshJobCallback` | 0x00524a50 | 0x00524a60 | exact | src/game/SPBake/SPSkinnerPaintSystem.cpp:2074 |
| `nSPSkinner::cPaintSystem::HACK_BuildZPRMesh` | 0x00525360 | 0x00525370 | exact | src/game/SPBake/SPSkinnerPaintSystem.cpp:2182 |

**Paint render jobs (ambient occlusion, splat, dilate, differentiate)**

- What the game does: The paint is rendered by a chain of jobs: a render job runs the pipeline, an ambient-occlusion job bakes shadows onto the mesh, a splat job draws the paint marks, a splat-alpha job draws alpha marks, a dilate job spreads texels to fill seams, a differentiate job and a copy-identity job set the result. A texture preload step loads textures first.
- What a mod could do: Change the look of painted creatures (AO strength, seam fill, marks), or add a render pass.
- Luau API it suggests: `ribosome.paint.on_render_pass(name, fn)`
- Value / difficulty: low / hard. Access: read-field,hook.
- Data: Job class names are the data; render target sizes come from the paint request.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Rendering internals; hooking GPU passes is a Direct3D topic. Not tested.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `nSPSkinner::cPaintRenderJob::RenderInternal` | 0x00517430 | 0x00517450 | equivalent | src/game/SPBake/SPSkinnerPaintRender.cpp:1402 |
| `nSPSkinner::cPaintAmbOccJob::Render` | 0x00518f10 | 0x00518f20 | exact | src/game/SPBake/SPSkinnerPaintRender.cpp:2000 |
| `nSPSkinner::cPaintSplatJob::Render` | 0x00519640 | 0x00519650 | exact | src/game/SPBake/SPSkinnerPaintRender.cpp:2176 |
| `nSPSkinner::cPaintSplatAlphaJob::Render` | 0x0051a350 | 0x0051a360 | exact | src/game/SPBake/SPSkinnerPaintRender.cpp:2332 |
| `nSPSkinner::cPaintDilateJob::Render` | 0x005183c0 | 0x005183e0 | exact | src/game/SPBake/SPSkinnerPaintRender.cpp:1699 |
| `nSPSkinner::cPaintDifferentiateJob::Render` | 0x00518cf0 | 0x00518d10 | exact | src/game/SPBake/SPSkinnerPaintRender.cpp:1875 |
| `nSPSkinner::cPaintCopyIdentityJob::Render` | 0x00518bf0 | 0x00518c10 | exact | src/game/SPBake/SPSkinnerPaintRender.cpp:1802 |
| `nSPSkinner::cPaintRenderer::PreloadTextures` | 0x0051ab50 | 0x0051ab60 | exact | src/game/SPBake/SPSkinnerPaintRender.cpp:2546 |

**Paint particles hitting the skin**

- What the game does: Each paint particle moves over the baked mesh. ProcessHit reads the particle's hit point and normal, runs the brush's parameter functions with a fraction of its lifetime, sets its distance and kill switch, and when the brush has hashes, computes a direction from the chosen alignment (target, motion, block rotation or cross product). Results are written into the texture that the paint is drawn to.
- What a mod could do: Change how paint lands (direction, spread, fade by age), or read the paint hit list for effects.
- Luau API it suggests: `ribosome.paint.on_particle_hit(fn)`
- Value / difficulty: medium / hard. Access: read-field,hook.
- Data: Particle fields: mSeed, mPos (triangle index), mTicksSpent, mTicksTotal, mDistToHit, mKillSwitch, mDirection. Alignment codes 0..6.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Field names are inferred from usage. Hit results are per particle, not per frame.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `nSPSkinner::cPaintSystem::ProcessHit` | 0x0051f0b0 | 0x0051f0c0 | exact | src/game/SPBake/SPSkinnerPaintSystem.cpp:756 |
| `nSPSkinner::cPaintSystem::ParticleTickJobCallback` | 0x005248a0 | 0x005248b0 | exact | src/game/SPBake/SPSkinnerPaintSystem.cpp:2023 |

**Paint system: set creature skin, run, abort**

- What the game does: cPaintSystem::SetCreatureSkin takes a skin object and either keeps or clones its mesh. It resets the output textures, makes a baked mesh, and builds bone and chain data from the skin. Update runs each frame while a paint request is active. HandleUpdateMessage drives the update tick and ambient-occlusion capture. Abort stops a running paint. QueueScript keeps the scripts to run next.
- What a mod could do: Apply a paint effect to a creature from script, read whether painting is busy, or abort a long paint.
- Luau API it suggests: `ribosome.paint.apply(creature, request) ; ribosome.paint.busy() ; ribosome.paint.abort(); ribosome.on('paint.done', fn)`
- Value / difficulty: low / hard. Access: call,message,read-field,write-field.
- Data: Message IDs handled: 0x247ca7b (AO captured), 0x44edd9c (abort/reset). Sends 0x46d485d. App properties 0xb8864eac (AO bake res, min 0x40), 0x75cd84e9 (a float scale), 0x2853e342 (AO enabled). Shaders 0xf1cf8a9d and 0xf01f7f52. Both handlers are removed in Shutdown.
- Trust: Verified in code: the reviewer read the cited source. Threading: updates run from the game's message loop and jobs. Calling into it off-thread would be unsafe. Not tested in game. Review: Checked SetCreatureSkin(skinObj, keepMesh): it stores the skin, either takes over its mesh (keepMesh) or clones it, and builds bone info (vertebra and bone blocks) from the skin resource. Update/Abort/HandleUpdateMessage not read in full. It takes a cSkinObject (internal editor skin), so scripts cannot easily call it, and nothing in the code exposes a 'busy' query. Lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `nSPSkinner::cPaintSystem::SetCreatureSkin` | 0x00522b40 | 0x00522b50 | exact | src/game/SPBake/SPSkinnerPaintSystem.cpp:1520 |
| `nSPSkinner::cPaintSystem::Update` | 0x00521ba0 | 0x00521bb0 | exact | match/slices/s00521ba0/s00521ba0.cpp |
| `nSPSkinner::cPaintSystem::HandleUpdateMessage` | 0x00521d70 | 0x00521d80 | exact | src/game/SPBake/SPSkinnerPaintSystem.cpp:1188 |
| `nSPSkinner::cPaintSystem::Init` | 0x0051e5b0 | 0x0051e5c0 | equivalent | - |
| `nSPSkinner::cPaintSystem::Shutdown` | 0x0051ec70 | 0x0051ec80 | exact | src/game/SPBake/SPSkinnerPaintSystem.cpp:725 |

**Paint brush ArgScript language (distribute, particle, flood, clear)**

- What the game does: Skin paint effects are written in a small ArgScript language. The commands and their keywords are: particle blocks (spSkinPaint particle, with align options inherit, move, dir, attract, restrict, initDir, life, delay, curve, diffuseColor, specularColor, bumpColor, inherit, brush, and compareNormal / comparePosition modifiers), distribute (particle, particleSelect, spacing, limit, region, effect, inline) with flags all, cover, ordered, torso, back, random, and the flood and clear commands spSkinPaintClear and spSkinPaintSettings. The commands are registered at load and parse into description objects that the paint system runs.
- What a mod could do: Write new creature paint effects (scatter patterns, drips, glow, trails) as data scripts, or run a paint script on a creature from a mod.
- Luau API it suggests: `ribosome.paint.run(creature, script_text) ; ribosome.paint.on_done(fn)`
- Value / difficulty: medium / hard. Access: read-field,write-field,message,call.
- Data: Keywords: particle, particleSelect, spacing, limit, region, effect, inline, spSkinPaintClear, spSkinPaintSettings; align values inherit, move, dir; flags all, cover, ordered, torso, back, random; inherit mask names kInheritNames (19); compareNormal, comparePosition, modifier.
- Trust: Verified in code: the reviewer read the cited source. The language is clear from the command names and code, but paint runs in background jobs. Whether a mod can call it safely from a Lua thread is not known. Not tested in game. Review: Checked: the registered keywords are real: compareNormal, comparePosition, inherit/move/dir/attract, diffuseColor, and distribute flags all/cover/ordered/torso and options back/effect/spacing/limit; spSkinPaintClear and spSkinPaintSettings are real names. 'inline' not seen. The language is data, so mods can write new paint effects without any hook; running a script at will from Lua is not shown. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SWARM_SPSkinPaintParticleAddCommands` | 0x00539ed0 | 0x00539ef0 | exact | match/slices/s00539ed0/s00539ed0.cpp |
| `'anonymous namespace'::cSPSkinPaintParticlealignCommand::Execute` | 0x005391c0 | 0x00539210 | exact | src/game/SPBake/SPSkinPaintParticleDescription.cpp:448 |
| `'anonymous namespace'::cSPSkinPaintParticleinitDirCommand::Execute` | 0x005394e0 | 0x00539530 | exact | src/game/SPBake/SPSkinPaintParticleDescription.cpp:506 |
| `'anonymous namespace'::cSPSkinPaintParticleattractCommand::Execute` | 0x00539720 | 0x00539770 | exact | src/game/SPBake/SPSkinPaintParticleDescription.cpp:568 |
| `'anonymous namespace'::cSPSkinPaintParticlerestrictCommand::Execute` | 0x00539980 | 0x005399d0 | exact | src/game/SPBake/SPSkinPaintParticleDescription.cpp:602 |
| `SWARM_SPSkinPaintDistributeAddCommands` | 0x0052f6b0 | 0x0052f680 | exact | src/game/SPBake/SPSkinPaintDistributeDescription.cpp:517 |
| `'anonymous namespace'::cSPSkinPaintDistributeParticlesCommand::Execute` | 0x0052efc0 | 0x0052ef60 | exact | src/game/SPBake/SPSkinPaintDistributeDescription.cpp:413 |
| `'anonymous namespace'::cSPSkinPaintDistributeSpacingCommand::Execute` | 0x0052f330 | 0x0052f2d0 | exact | src/game/SPBake/SPSkinPaintDistributeDescription.cpp:470 |
| `'anonymous namespace'::cSPSkinPaintDistributeRegionCommand::Execute` | 0x0052f3f0 | 0x0052f390 | exact | src/game/SPBake/SPSkinPaintDistributeDescription.cpp:486 |
| `'anonymous namespace'::cSPSkinPaintClearCommand::Execute` | 0x0052d460 | 0x0052d460 | exact | match/slices/s0052d460/s0052d460.cpp |
| `SWARM_SPSkinPaintFloodAddCommands` | 0x00535720 | 0x00535720 | exact | match/slices/s00534cf0/s00534cf0.cpp |

**Extract a skin's texture to a raster**

- What the game does: cSkinpaintTextureExtractor starts an async texture extract on a source raster, listens for the completion message IDs, and sets mComplete. Its destructor releases the mip data.
- What a mod could do: Read a creature's current skin texture as pixels for an export or a thumbnail.
- Luau API it suggests: `ribosome.texture.extract(skin) -> raster`
- Value / difficulty: medium / medium. Access: call,message.
- Data: Message ID list kTextureExtractorMessageIDs.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Only the HandleMessage entry is in the batch. The Start method is at 0051c640+ and not separately addressed here.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSkinpaintTextureExtractor::HandleMessage` | 0x0051c640 | 0x0051c650 | exact | src/game/SPBake/SPSkinnerPaintRender.cpp:2695 |

**Skin weights: skinner mesh load, bone weight accumulation and skin-paint weight build**

- What the game does: LoadSkinnerMesh loads a mesh and its triangles and normals for the skinner. SkinBoneWeights accumulates per-vertex bone weights from triangle data. SkinPaintBuild takes joints, segments, a remap table, a weight source, points, the skeleton, a number of passes and a bias distance, and writes the per-vertex weight rows. BoneWeightList Accum, Normalize and CopyTop manage the per-vertex lists.
- What a mod could do: Read or recompute creature skin weights for a mesh, for example to check a painted creature or to set weights from a mod tool.
- Luau API it suggests: `creature.recomputeSkinWeights(creature, passes, biasDist)`
- Value / difficulty: medium / hard. Access: call.
- Data: SkinPaintBuild parameters: joints, segments, unused4, remap, weight source, points, skeleton, passes (int), biasDist (float).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Read from code only. Some functions in this file are unnamed and the parameter meanings are from usage. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `LoadSkinnerMesh` | 0x0052a700 | 0x0052a700 | exact | src/game/SPBake/_at_00520000.cpp:1317 |
| `SkinBoneWeights` | 0x0052aeb0 | 0x0052aeb0 | exact | src/game/SPBake/_at_00520000.cpp:1499 |
| `SkinPaintBuild` | 0x0052b340 | 0x0052b340 | exact | src/game/SPBake/_at_00520000.cpp:1614 |
| `BoneWeightList::Accum` | 0x0052b060 | 0x0052b060 | exact | src/game/SPBake/_at_00520000.cpp:1540 |
| `BoneWeightList::Normalize` | 0x0052b170 | 0x0052b170 | exact | src/game/SPBake/_at_00520000.cpp:1566 |
| `BoneWeightList::CopyTop` | 0x0052b220 | 0x0052b220 | exact | src/game/SPBake/_at_00520000.cpp:1578 |

**Creature skin effect and seed per skin slot**

- What the game does: cSPEditorModel stores three skin slots, each with a color, an effect ID and an effect seed. Getters and setters let the paint theme copy these from one model to another. The paint theme's Apply sets them back on the target model.
- What a mod could do: Read or set a creature's skin effect and seed for each of three slots, for example to copy a look between creatures.
- Luau API it suggests: `ribosome.editor.model(m):skin_effect(slot)`
- Value / difficulty: medium / easy. Access: read-field,write-field.
- Data: Three skin slots (index 0..2). Fields are offsets inside the model object.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Effect IDs are opaque in this code. Meaning of each effect is in the skin data.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorModel::GetSkinEffect` | 0x004adc60 | 0x004ae180 | exact | src/game/SPBake/_at_004a0000.cpp:1019 |
| `SP::cSPEditorModel::GetSkinEffectSeed` | 0x004adc80 | 0x004ae1a0 | exact | src/game/SPBake/_at_004a0000.cpp:1027 |
| `SP::cSPEditorModel::SetSkinEffect` | 0x004adcf0 | 0x004ae210 | exact | src/game/SPBake/_at_004a0000.cpp:1043 |
| `SP::cSPEditorModel::SetSkinEffectSeed` | 0x004add10 | 0x004ae230 | exact | src/game/SPBake/_at_004a0000.cpp:1051 |

**Skin manager: pick a skin and find the block under a point**

- What the game does: cSPEditorSkinManager::GetModel and GetSkinPart return the model or skin part for a skin identifier. PickSkin casts a ray from a position and direction on a LOD and returns the hit position and normal. GetBlockOnSkin returns the block under a point. SetDefaultMaterial and SetDefaultMaterialToDetachedLimb set the default material for a skin or a detached limb.
- What a mod could do: Pick the block a player clicks on the creature skin, or change the default material of a creature.
- Luau API it suggests: `ribosome.editor.skin_pick(which, pos, dir) -> {pos, normal, block}`
- Value / difficulty: medium / medium. Access: call,write-field.
- Data: Skin identifier enum (eSkinIdentifier); LOD and direction arguments.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Each skin part (torso, complete, detached limbs) answers its own pick. The matching .cpp for the manager (SPEditorSkinManager.cpp) is outside this batch.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorSkinManager::GetModel` | 0x004c45d0 | 0x004c4640 | exact | src/game/SPBake/_at_004c0000.cpp:1542 |
| `SP::cSPEditorSkinManager::GetSkinPart` | 0x004c49e0 | 0x004c4a50 | exact | src/game/SPBake/_at_004c0000.cpp:1558 |
| `SP::cSPEditorSkinManager::PickSkin` | 0x004c4a30 | 0x004c4aa0 | equivalent | src/game/SPBake/_at_004c0000.cpp:1577 |
| `SP::cSPEditorSkinManager::GetBlockOnSkin` | 0x004c4d30 | 0x004c4da0 | equivalent | src/game/SPBake/_at_004c0000.cpp:1621 |
| `SP::cSPEditorSkinManager::SetDefaultMaterial` | 0x004c4f60 | 0x004c4fd0 | exact | src/game/SPBake/_at_004c0000.cpp:1667 |

**Skin paint theme: copy and apply per model kind**

- What the game does: cSPEditorPaintTheme decides whether a model kind is a skin-paint type or a region-paint type (IsSkinPaintType, IsRegionPaintType). For skin types it copies three colors, effects and seeds from a model. For region types it copies blocks and a region mask property. Apply writes these back to a model.
- What a mod could do: Build paint themes (color and effect presets) that apply to whole creatures or regions, from a mod.
- Luau API it suggests: `ribosome.editor.paint_theme(kind):apply(model)`
- Value / difficulty: medium / medium. Access: call,read-field,write-field.
- Data: Region mask property group (regionMaskPropId, gRegionMaskGroupId); three skin colors and effect slots.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Only one helper from this file is in the batch. The main methods are in SPEditorPaintTheme.cpp, which is not in this batch file list (see that file's entry).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPEditorPaintTheme helper` | 0x004b5570 | 0x004b5a90 | exact | src/game/SPBake/_at_004b5570.cpp:19 |

### Baking, export, import and thumbnails

Baking turns an edited creation into its final form, creations can be exported as PNG files, and thumbnails are captured by a separate path.

**Creature final-build threaded jobs**

- What the game does: Creature baking is split into jobs: a final job that initialises models and runs the build loop, and a skin job. Each is created through a Create factory and holds a reference to the editor model and resources.
- What a mod could do: Understanding the build order helps a mod hook the right step, for example to change a creature's final models after build. Only reference value unless a hook is added.
- Luau API it suggests: `ribosome.hook(0x00419780, fn) to observe the per-creature build loop`
- Value / difficulty: low / hard. Access: hook.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Internal job objects with threading; hooking them from Luau risks races. Read from source only, not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `'anonymous namespace'::cCreatureFinalJob::Create` | 0x004186c0 | 0x004186b0 | exact | src/game/SPBake/SPEditorBaker.cpp:11679 |
| `'anonymous namespace'::cCreatureSkinJob::Create` | 0x00418ae0 | 0x00418ad0 | exact | src/game/SPBake/SPEditorBaker.cpp:11724 |
| `'anonymous namespace'::cCreatureFinalJob::DoInitModels` | 0x00419000 | 0x00418ff0 | exact | src/game/SPBake/SPEditorBaker.cpp:11786 |
| `'anonymous namespace'::cCreatureFinalJob::DoBuildCreatureLoop` | 0x00419780 | 0x00419770 | exact | src/game/SPBake/SPEditorBaker.cpp:12074 |

**Bake job lifecycle messages and editor mode switch**

- What the game does: The baker handles messages through HandleMessage, and a bake job's destructor posts message 0x29d3c4c when the job did not finish. The cheat can post a ViewModel message (0x4051e54) and switch the game into the model viewer mode (0xb44a3f) to show the result.
- What a mod could do: React when a bake finishes or is abandoned, or open the model viewer on a given creature from script.
- Luau API it suggests: `ribosome.on('bake.abandoned', fn) and ribosome.app.setMode('modelViewer')`
- Value / difficulty: medium / medium. Access: event, message.
- Data: message ids 0x29d3c4c (job not done on destruction), 0x4051e54 (ViewModel message); mode ids 0xdbdba1 (editor), 0xb44a3f (model viewer)
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Names of 0x0040f110 differ between the TSV (HandleMessage) and the marker comment in the file (EditorPartList::Rescan); the body needs reading to settle which it is. Message semantics are inferred from the send sites, not from a running game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cEditorBaker::HandleMessage` | 0x0040f110 | 0x0040f110 | exact | src/game/SPBake/SPEditorBaker.cpp:10140 |
| `BakeJobDtor::~BakeJobDtor` | 0x00410d70 | 0x00410d60 | exact | src/game/SPBake/SPEditorBaker.cpp:10180 |
| `EditorHost::OnUpdate` | 0x00410dd0 | 0x00410dc0 | exact | src/game/SPBake/SPEditorBaker.cpp:10192 |

**Queue and run creature, building and vehicle bakes from code**

- What the game does: QueueBake takes a resource key and a BakeRequest (id, flags, priority). BakeModelInternal, BakeCreature and CreateInitialBakedModel turn an edited model into a baked resource; Update drives the bake queue each frame. Bake work runs as jobs, and the baker keeps a queue that can be paused through the processQueue option.
- What a mod could do: Scripted bulk baking of custom creatures for a mod's content, or a bake-on-save step. Could also pause the queue during a modder's own editor automation.
- Luau API it suggests: `ribosome.editor.bake(key, opts) and ribosome.hook(0x0040e5b0, fn) to observe bakes`
- Value / difficulty: medium / medium. Access: call, hook.
- Data: BakeRequest fields mID, mFlags, mPriority; queue flag bits 0x10, 0x20, 0x40, 0x100.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Update is complete-not-exact. Bake jobs are threaded, so calls from Luau must marshal onto the game thread. Needs testing in game before anyone relies on it.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cEditorBaker::BakeModelInternal` | 0x0040e5b0 | 0x0040e5b0 | exact | src/game/SPBake/SPEditorBaker.cpp:9971 |
| `SP::cEditorBaker::BakeCreature` | 0x004157d0 | 0x004157c0 | exact | src/game/SPBake/SPEditorBaker.cpp:11044 |
| `SP::cEditorBaker::CreateInitialBakedModel` | 0x00407280 | 0x00407280 | exact | src/game/SPBake/SPEditorBaker.cpp:8040 |
| `SP::cEditorBaker::Update` | 0x00411e50 | 0x00411e40 | complete-not-exact | src/game/SPBake/SPEditorBaker.cpp:10385 |
| `SP::cEditorBaker::Init` | 0x00403af0 | 0x00403b20 | exact | src/game/SPBake/SPEditorBaker.cpp:7567 |

**Baker cheat command with bake, promote, show and dump options**

- What the game does: Registers a cheat named 'baker' whose Execute parses options and then either queues bakes for the given key filter or for the model currently open in the creature editor. Options control forcing a full bake, high-LOD bake, promotion to Data, showing the result in the model viewer, flushing resman, dumping RTT lists and profiles, describing blocks, and a fast dev mode. Bake queue requests carry a priority of 4 and flag bits for these options.
- What a mod could do: A mod could expose the same bake operations as a button or hotkey, or wrap the cheat to bake a creature after it is saved. Could also read the cheat's option table to document the baker for players.
- Luau API it suggests: `game.cheats.run('baker -bake Creature_Key -toData'), or ribosome.bake.creature(key, {force=true})`
- Value / difficulty: medium / easy. Access: call, message.
- Data: cheat name 'baker'; options -bake, -toData, -show, -force, -hires, -flush, -rtts, -limit, -describeBlocks, -filter, -processQueue, -dumpProfs, -fastDevMode; bake request id 0x2ea8fb98 with flags 0x10, 0x20, 0x40, 0x100; editor mode id 0xdbdba1; model viewer mode id 0xb44a3f.
- Trust: Verified in code: the reviewer read the cited source. Read from source only; not run in game. Option letters and flag bit meanings are inferred from the Execute body and the cheat help strings. Review: Checked the baker cheat constructor: options -bake, -toData, -show, -force, -hires, -flush, -rtts, -limit, -describeBlocks, -filter, -processQueue, -dumpProfs, -fastDevMode as stated. Cheat name 'baker' is not in these lines. Dev tool; value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `'anonymous namespace'::cBakerCheat::cBakerCheat` | 0x00404500 | 0x00404500 | exact | src/game/SPBake/SPEditorBaker.cpp:7671 |
| `'anonymous namespace'::cBakerCheat::Execute` | 0x00404660 | 0x00404660 | exact | src/game/SPBake/SPEditorBaker.cpp:7702 |

**Dump rig block descriptions to text**

- What the game does: DumpBlockDescriptions writes text descriptions of every rig block (optionally filtered by group and instance) under the user data Debug folder. The baker cheat triggers it with -describeBlocks and the -filter options.
- What a mod could do: Produce a reference of a creature rig's blocks for a mod's documentation or for checking a custom rig.
- Luau API it suggests: `game.cheats.run('baker -describeBlocks -filter G I')`
- Value / difficulty: medium / easy. Access: call.
- Data: output path UserData/Debug/BlockDescriptions; cheat options -describeBlocks and -filter <group> <instance>.
- Trust: Verified in code: the reviewer read the cited source. Output path comes from the cheat help text; not confirmed by running. Review: Checked start of DumpBlockDescriptions: reads property 0x53878d0 key array and set; writes text elsewhere. Output path claim from cheat help text ('basePath or UserData/Debug/BlockDescriptions'). Low use.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `'anonymous namespace'::DumpBlockDescriptions` | 0x0041c1d0 | 0x0041c1c0 | exact | src/game/SPBake/SPEditorBaker.cpp:12477 |

**Promote baked resources to shipped Data**

- What the game does: Panel::Apply takes a resource key, maps its group category to a name (Cell, Creature, Building, Vehicle, UFO, Flora, Palette), loads the resource and its sub-resource, sets a property flag to true, and runs a follow-up step. Creature keys with a zero flag also get the flag 1 variant.
- What a mod could do: Mod tools could run the same promotion for custom content so a mod ships baked assets without the dev build.
- Luau API it suggests: `ribosome.editor.promoteToData(key)`
- Value / difficulty: low / medium. Access: call, write-field.
- Data: category names Cell, Creature, Building, Vehicle, UFO, Flora, Palette; property 0x66fadbd set to true.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Writes resource state in the game's Data area. Not run in game; behaviour beyond the flag write is not verified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cEditorBaker::PromoteToData` | 0x00417600 | 0x004175f0 | exact | src/game/SPBake/SPEditorBaker.cpp:11525 |

**Editor debug cheats in the batch**

- What the game does: Editor cheats are registered through the cheat manager and removed in Shutdown. Names found in this code: 'addDNA' (adds 150 DNA), 'toggleeditorbackground', and 'colladaexport'. cEditorCheat::Execute takes a 'load' subcommand with a filename: it resolves a resource key through SPKeyFromName and loads it into the editor. Usage errors are printed through the ArgScript output.
- What a mod could do: Use the existing cheats for testing; load a creation by filename from a script; expose these cheats through Ribosome.
- Luau API it suggests: `game.cheat.run('editor load <file>')`
- Value / difficulty: medium / easy. Access: call, hook.
- Data: Cheat strings: addDNA, toggleeditorbackground, colladaexport, the limits toggle (name not found here), and the 'load' subcommand.
- Trust: Verified in code: the reviewer read the cited source. Read from source only; not tried in the game. toggleeditorbackground and colladaexport are only removed here; their handlers are elsewhere. Running cheats was not tried in the game. Review: Checked Shutdown: it removes cheats addDNA, toggleeditorbackground and colladaexport. The finding's claim that addDNA adds 150 is wrong: 150 DNA is given by cEditorBudgetCheat (AddDNA(0,150)); the addDNA cheat calls editor->AddDNA() with no argument seen. The 'load' subcommand was not checked.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cAppModeEditorBase::Shutdown` | 0x00576c50 | 0x00576c50 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:9706 |
| `cEditorCheat::Execute` | 0x0058d430 | 0x0058d430 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:14817 |

**Export a creation as a PNG with its data embedded**

- What the game does: WriteAssetDataToImage writes into a memory stream: the text 'spore', version '%04d'=6, the key parts as 8-digit hex, an 8-digit hex field, 16-digit hex values (asset ids and parent/server id), then name strings each preceded by a hex length (2 or 3 digits), the asset key, and a comma-joined list. It is the payload hidden inside a creation PNG. SetupExportFolderPath and numbered file names are separate helpers.
- What a mod could do: Read or write creation metadata from a PNG, make a tool that converts PNG creations to another format, or hook when a creation is exported.
- Luau API it suggests: `game.creation.exportPng(key, path) / ribosome.on('creation.exported', fn(path, key)) / ribosome.readCreationPng(path)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call, hook.
- Data: Magic 'spore'; header version 0x6 (written as %04d); fields written as hex: key parts (%08x), parent ID (%016llx), asset key (%016llx), name lengths (%02x), Z and Y values; folder 'Thumbnails/' and 'Default Folder Thumb' text; file name pattern '%s%s.png' and '%s%s (%d).png'.
- Trust: Verified in code: the reviewer read the cited source. CreateExportThumb is only partially reproduced. Header field names are inferred from the order of the format strings. Not tested in game. Review: Read WriteAssetDataToImage; the field list matches. Value lowered because tools can already read the format outside the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::Thumbnail::cImportExport::WriteAssetDataToImage` | 0x005f9920 | 0x005f99b0 | exact | src/game/SPEditors/SPThumbnailImportExport.cpp:2651 |
| `SP::Thumbnail::cImportExport::SetupExportFolderPath` | 0x005f9310 | 0x005f93a0 | exact | src/game/SPEditors/SPThumbnailImportExport.cpp:2506 |
| `eastl::basic_string<char,eastl::allocator>::append_sprintf` | 0x005f9450 | 0x005f94e0 | exact | src/game/SPEditors/SPThumbnailImportExport.cpp:2529 |
| `SP::Thumbnail::cImportExport::UpdateExportThumb` | 0x005fb430 | 0x005fb4c0 | equivalent | src/game/SPEditors/SPThumbnailImportExport.cpp:3028 |
| `SP::Thumbnail::cImportExport::CreateExportThumb` | 0x005fa8d0 | 0x005fa960 | partial | src/game/SPEditors/SPThumbnailImportExport.cpp:2944 |
| `SP::Thumbnail::cImportExport::Shutdown` | 0x005fae40 | 0x005faed0 | exact | src/game/SPEditors/SPThumbnailImportExport.cpp:2971 |

**Import creations from PNG and scan folders**

- What the game does: ImportNewAsset opens a file, reads its creation info (CreateKey), maps the asset GUID to a resource key through a GUID map, and returns the new key. ImportAssets (HandleMessage) takes a list of files. The Init call chooses whether to use the first match. ScanForImports is meant to scan eight folder paths but is a skeleton in this decompile and returns 0, and ScanFolder returns false, so automatic scanning is not confirmed.
- What a mod could do: Import creations from a folder a mod controls, pick up PNGs dropped into a folder, or map imported GUIDs to keys.
- Luau API it suggests: `game.creation.import(path) / ribosome.on('creation.imported', fn(key))`
- Value / difficulty: medium / medium. Access: call, hook, read-field, message.
- Data: GUID map mGuidToKeyMap; import table restored by RestoreImportTable; message listener registration (AddListener) on the message server 0x67dcc0 area.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. ScanForImports and ScanFolder are skeletons in this decompile, so folder auto-import behaviour is not confirmed. HandleMessage is partial. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::Thumbnail::cImportExport::ImportNewAsset` | 0x005fc330 | 0x005fc3c0 | equivalent | src/game/SPEditors/SPThumbnailImportExport.cpp:3355 |
| `SP::Thumbnail::cImportExport::HandleMessage` | 0x005fd260 | 0x005fd2f0 | partial | src/game/SPEditors/SPThumbnailImportExport.cpp:3552 |
| `SP::Thumbnail::cImportExport::Init` | 0x005fd880 | 0x005fd910 | exact | src/game/SPEditors/SPThumbnailImportExport.cpp:3504 |
| `SP::Thumbnail::CreateImporterExporter` | 0x005fd850 | 0x005fd8e0 | exact | match/synth/eastl_new_factory.cpp |
| `SP::Thumbnail::cImportExport::ScanForImports` | 0x005fd0a0 | 0x005fd130 | equivalent | src/game/SPEditors/SPThumbnailImportExport.cpp:3478 |
| `SP::Thumbnail::cImportExport::ScanFolder` | 0x005fc9f0 | 0x005fca80 | equivalent | src/game/SPEditors/SPThumbnailImportExport.cpp:3462 |
| `SP::Thumbnail::cImportExport::RestoreImportTable` | 0x005fa290 | 0x005fa320 | equivalent | src/game/SPEditors/SPThumbnailImportExport.cpp:2833 |

**Restore an asset's import dependency table**

- What the game does: RestoreImportTable rebuilds the table of assets a creation imports (its dependencies) from the metadata when a creation is loaded or imported. Equivalent to the game's own code, not checked in game.
- What a mod could do: Read which other assets a creation depends on, to check that a creation has all its parts before sharing.
- Luau API it suggests: `game.creation.dependencies(key)`
- Value / difficulty: low / medium. Access: read-field, call.
- Data: Import table in the asset metadata.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Equivalent, not exact. Depends on metadata layout that is only partly read. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::Thumbnail::cImportExport::RestoreImportTable` | 0x005fa290 | 0x005fa320 | equivalent | src/game/SPEditors/SPThumbnailImportExport.cpp:2833 |

**Thumbnail and photo capture entry points**

- What the game does: cThumbnailManager renders images for palette thumbnails, game thumbnails, palette images and CSA photos. Each capture function sets up render targets (SetupThumbnailRTTs with the request's width) and a post-process effect, then finishes through a job. CaptureCSAPhotos (007bedb0) scales the requested width down by an integer step so that it is at most 1024. 007bf300 is SetupCSARTTs, the render-target setup for CSA. Framing helpers (FrameBBoxes, FrameTry, FrameBoundingBoxThumbnail and FrameBoundingBoxPalette) choose a camera that fits an object's bounding boxes.
- What a mod could do: Capture a creature or building image at a chosen size; produce a custom thumbnail for a mod's object; export a photo.
- Luau API it suggests: `game.capture.thumbnail(object, {size=512}) (async, completion event below)`
- Value / difficulty: medium / hard. Access: call.
- Data: request structs CSARequest (width at +0x08, height at +0x0c), cPaletteRequest; 0x400 (1024) width clamp; RTT names CSALargeRTT, CSASmallRTT; 0x15 RTT format flag.
- Trust: Verified in code: the reviewer read the cited source. Request struct fields are inferred from offsets; the meaning of CSA, BE and palette is guessed from names. The address 007bf300 is SetupCSARTTs, not a Capture function. Not tried in game. Review: Read the sources. Corrections: 007bf300 is SetupCSARTTs (sets up the CSA render targets and a post-process effect chain), not CaptureGameThumbnail as the name says. CaptureCSAPhotos (007bedb0) does not clamp to exactly 1024: for widths over 0x400 it divides the width by an integer step (ceil(w/1024)) so the result is at most 1024. CapturePaletteThumbnail (007be430) takes a request with width at +0x08 (SetupThumbnailRTTs(req->m08)). Merged the auto-framing finding. Lowered to medium: needs request structs and a capture context scripts cannot build yet.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cThumbnailManager::CaptureGameThumbnail` | 0x007bf300 | 0x007bf3d0 | equivalent | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:7011 |
| `SP::cThumbnailManager::CapturePaletteThumbnail` | 0x007be430 | 0x007be500 | equivalent | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:6756 |
| `SP::cThumbnailManager::CaptureEditorsThumbnail` | 0x007bea00 | 0x007bead0 | equivalent | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:6850 |
| `SP::cThumbnailManager::CaptureCSAPhotos` | 0x007bedb0 | 0x007bee80 | equivalent | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:6913 |
| `SP::cThumbnailManager::CaptureBESplatter` | 0x007c1c10 | 0x007c1ce0 | equivalent | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:7763 |
| `SP::cThumbnailManager::SetupThumbnailRTTs` | 0x007b26a0 | 0x007b2760 | exact | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:4173 |
| `SP::cThumbnailManager::FrameBBoxes` | 0x007b7270 | 0x007b7340 | equivalent | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:5066 |
| `SP::cThumbnailManager::FrameTry` | 0x007b6d50 | 0x007b6e20 | equivalent | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:5002 |
| `SP::cThumbnailManager::FrameBoundingBoxThumbnail` | 0x007b55f0 | 0x007b56a0 | equivalent | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:4591 |
| `SP::cThumbnailManager::FrameBoundingBoxPalette` | 0x007b5320 | 0x007b53d0 | equivalent | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:4587 |

**Thumbnail completion events**

- What the game does: cThumbnailManager::HandleMessage dispatches thumbnail-job messages by numeric id: thumbnail done (0x1c913db), splatter done (0x1c91270), AO done (0x212c1ee), dilate start (0x21d7528), dilate without AO done (0x21d752f), dilate start NL (0x31e09b4), palette job shutdown (0x5221305), timeline job done (0x50b834d), and others (0x5fadac4, 0x5fc2c38, 0x7b240a0).
- What a mod could do: Know when a thumbnail or photo is ready and react to it (for example, to upload or show it).
- Luau API it suggests: `ribosome.on('thumbnail.done', fn)`
- Value / difficulty: low / medium. Access: message, event.
- Data: message ids 0x1c913db, 0x1c91270, 0x212c1ee, 0x21d7528, 0x21d752f, 0x31e09b4, 0x5221305, 0x50b834d, 0x5fadac4, 0x5fc2c38, 0x7b240a0 (the handler is IHandlerRC::HandleMessage in the same file); the last two route to unnamed functions 007b2970 and 007b77a0.
- Trust: Verified in code: the reviewer read the cited source. The message ids are numeric; their names are not in this batch, so mapping to human names needs the message table. Not tried in game. Review: Read IHandlerRC::HandleMessage: the dispatch table of message ids (0x1c913db thumbnail done, 0x1c91270, 0x212c1ee AO done, 0x21d7528 dilate start, 0x21d752f, 0x31e09b4, 0x5221305, 0x50b834d, 0x5fadac4, 0x5fc2c38, 0x7b240a0) matches, so a listener on 0x1c913db would be a thumbnail-done event. Names of ids other than done/AO/dilate are guessed. Source cited is at the handler.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cThumbnailManager::HandleMessage` | 0x007c1170 | 0x007c1240 | exact | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:7644 |
| `SP::cThumbnailManager::ThumbnailDone` | 0x007bf610 | 0x007bf6e0 | equivalent | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:7070 |
| `SP::cThumbnailManager::SplatterDone` | 0x007bf720 | 0x007bf7f0 | equivalent | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:7099 |
| `SP::cThumbnailManager::AmbOccDone` | 0x007bbde0 | 0x007bbeb0 | complete-not-exact | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:6206 |
| `SP::cThumbnailManager::TimelineJobDone` | 0x007b29a0 | 0x007b2a60 | exact | src/game/SPEngine/SPGraphicsThumbnailManager.cpp:4219 |

**App data compile and text-field parser**

- What the game does: sAppDataCompile compiles the app's data layout into catalog files, writing a version line and a line per variable (name and value). sIsUpToDate checks whether compiled files are current, sAppendData and sParseField append and parse fields, and sCellResourceCompileAll compiles all cell resources. cMyMagicCommand is a parser that uses a type and field table: Command finds a field by its FNV hash, and Execute, OnEndBlock and Description drive it. sStringToData converts strings to data and sFileInfo and sFormatCatalogLine describe files.
- What a mod could do: Build data files with the game's own compiler, or write a parser for a mod's text data using the same field hashes.
- Luau API it suggests: `game.data.compile(); game.data.is_up_to_date(); game.data.parse_field(name)`
- Value / difficulty: medium / medium. Access: call, read-field.
- Data: Catalog file name (szCatalogTxt), version line, data directory (szDataDir). Field hash FNV1 with seed 0x811c9dc5. Field record size 0x28.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Writing to the data directory could alter game data; keep to read-only use. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sAppDataCompile` | 0x00e4c060 | 0x00e4c010 | equivalent | src/game/SPGonzago/SPAppData.cpp:1499 |
| `SP::sCellResourceCompileAll` | 0x00e4c440 | 0x00e4c3f0 | equivalent | src/game/SPGonzago/SPAppData.cpp:1599 |
| `SP::sIsUpToDate` | 0x00e4c370 | 0x00e4c320 | equivalent | src/game/SPGonzago/SPAppData.cpp:1576 |
| `SP::sParseField` | 0x00e4c670 | 0x00e4c620 | equivalent | src/game/SPGonzago/SPAppData.cpp:1657 |
| `SP::cMyMagicCommand::Execute` | 0x00e4c730 | 0x00e4c6e0 | equivalent | src/game/SPGonzago/SPAppData.cpp:1691 |
| `SP::cMyMagicCommand::Command` | 0x00e4ba40 | 0x00e4b9f0 | exact | src/game/SPGonzago/SPAppData.cpp:1269 |
| `SP::cMyMagicCommand::OnEndBlock` | 0x00e4b9f0 | 0x00e4b9a0 | exact | src/game/SPGonzago/SPAppData.cpp:1253 |
| `SP::sStringToData` | 0x00e4aad0 | 0x00e4aad0 | exact | src/game/SPGonzago/SPAppData.cpp:910 |

**Serialized type definitions for runtime objects**

- What the game does: cTypeDef records a type's name, a hash, a size, a type kind and a field list (cFieldDef). The type table is searched by hash (the rbtree find in SPAppData). Each type can carry callbacks used when its data is loaded. This is the runtime description the save and editor code walks.
- What a mod could do: Look up a type by name or hash to read its fields, or add a type for mod data.
- Luau API it suggests: `game.types.lookup('cCreature')`
- Value / difficulty: low / medium. Access: read-field, call.
- Data: Type fields: name, fields array, type hash, size, kind.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Type records are loaded at runtime from many classes; this file only shows the constructor and lookup. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cTypeDef::cTypeDef` | 0x00e4a7d0 | 0x00e4a7d0 | exact | src/game/SPGonzago/SPAppData.cpp:785 |
| `eastl::rbtree<int,eastl::pair<int const ,eastl::basic_string<char,eastl::allocator> >,eastl::less<int>,eastl::allocator,eastl::use_first<eastl::pair<int const ,eastl::basic_string<char,eastl::allocator> > >,1,1>::find` | 0x00e39fb0 | 0x00e39f60 | exact | src/game/SPGonzago/SPAppData.cpp:775 |

### Asset database, parameters and metadata

The object template database holds parameters per asset and can be queried. Asset keys, server IDs and metadata sets sit beside it.

**Query assets by their parameter values (OTDB query)**

- What the game does: The OTDB matcher builds Constraint objects: a terminal sentinel; an integer range [min,max) (Equal is [v,v+1)); a float range (Range with min/max, or Tolerance as value-tol..value+tol); NotEqual, built as a compound of two integer ranges around the value; and Any, a compound OR over a vector of constraints. The functions listed are only the constructors; the query execution and the cheat that prints results live elsewhere (see the species cheat finding).
- What a mod could do: A mod could ask 'which creatures, buildings or parts have health between X and Y' or 'which assets carry parameter Z' and act on the results, for example to build a custom spawn list, a balance report, or a filtered picker in a mod's editor.
- Luau API it suggests: `local hits = ribosome.otdb.query({ {param=0x7358629a, between={1.0, 4.0}}, {param=0x2f05c58, equals=1} })  -- returns asset keys`
- Value / difficulty: medium / hard. Access: call, read-field.
- Data: Constraint kinds: Equal, NotEqual, Range, Tolerance, Any, terminal. Cheat options: -get_key_params, -get_id_params, -query <param=value>, -test_asset, -touch, -reindex, -stress. Cheat description: 'Used to debug OTDB parameters'.
- Trust: Verified in code: the reviewer read the cited source. Float Range and Tolerance share one type. The listed addresses are constructors only, so a mod would also need the matching entry point on the OTDB (ObjectTemplateDB()). Parameter IDs are hash constants without names. Not tested in game. Review: Read all constructors; corrected the constraint list (Equal/NotEqual are integer ranges; Tolerance is a float range), and noted the addresses are only constructors. Value lowered to medium, difficulty raised.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `Constraint_s0055_80e0(Sentinel)` | 0x00558830 | 0x00558830 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5004 |
| `Constraint(param, ToleranceConstraint, float value, float tolerance)` | 0x00558880 | 0x00558880 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5011 |
| `SP::FunctionalMatch::Constraint::Constraint` | 0x005588f0 | 0x005588f0 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5020 |
| `SP::FunctionalMatch::Constraint::Constraint` | 0x00558960 | 0x00558960 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5029 |
| `SP::FunctionalMatch::Constraint::Constraint` | 0x005589c0 | 0x005589c0 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5038 |
| `Constraint(param, NotEqualConstraint, int)` | 0x00558a20 | 0x00558a20 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5047 |
| `Constraint(AnyConstraint, vector of constraints)` | 0x00558ae0 | 0x00558ae0 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5059 |
| `Constraint::IsCompound` | 0x00558b20 | 0x00558b20 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5067 |

**Re-index parameters and reload assets on change messages**

- What the game does: On Init the OTDB registers as a handler for about ten message IDs. Four of them (0xca665fa7, 0x165e841, 0x1a7f758, 0x5132ed1) check whether the asset in the message is known and, if so, re-post message 0x9421c619 with the same payload. Message 0x5132eec reloads the asset given by the message. Message 0x64e331c calls a re-index routine. The reindex flag rebuilds the parameter index for listed resource types.
- What a mod could do: A mod that edits asset data at run time can post the reload or reindex messages so the OTDB sees changes without restarting. A mod can also listen for 0x9421c619 to learn that a known asset changed.
- Luau API it suggests: `ribosome.on('otdb.asset_changed', fn) / ribosome.post('otdb.reload', key)`
- Value / difficulty: medium / medium. Access: message, event.
- Data: Handled message IDs: 0xca665fa7, 0x165e841, 0x1a7f758, 0x5132ed1, 0x5132eec, 0x3743e04, 0x212d3e7, 0x680c633, 0x4c6f86a, 0x64e331c. Posted: 0x9421c619 (object known). Reindexed type IDs: 0x2dc9d1e, 0x5fb46cd, 0x52def3f. Factory name 'OTDB'.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Message meanings are inferred from handler code; the names of the other six IDs are unknown. Re-posting on the message server could recurse if a mod's handler posts back. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPObjectTemplateDB::Init` | 0x005598b0 | 0x005598b0 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5250 |
| `SP::cSPObjectTemplateDB::HandleMessage` | 0x0055c3c0 | 0x0055c390 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5626 |
| `SP::cSPObjectTemplateDB::Shutdown` | 0x0055bfb0 | 0x0055bf80 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5578 |

**Read an asset's parameters by key or server ID**

- What the game does: The 'touch' and 'get_key_params' / 'get_id_params' cheat paths look up one asset by key (or by server ID) and print each stored parameter as an int or float. If an asset has no parameters, it prints a warning. 'test_asset' checks one parameter value against a given value and prints Yes or No.
- What a mod could do: Dump a creature's or building's full parameter table from a script, compare two assets, or check a condition before spawning. Useful for a mod's own debug overlay.
- Luau API it suggests: `ribosome.otdb.params(assetKey) -> { [paramId] = value }`
- Value / difficulty: medium / easy. Access: read-field, call.
- Data: Output format strings: 'Asset (T:0x%08x G:0x%08x I:0x%08x)', '0x%08x = %d' and '0x%08x = %f'. Option names: get_key_params, get_id_params, test_asset, touch.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Parameter values are read from the OTDB cache; freshly edited assets may need a reindex. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cFunctionalTestCheat::Execute` | 0x0055aac0 | 0x0055aac0 | equivalent | src/game/SPEditors/SPObjectTemplateDB.cpp:5391 |
| `SP::cFunctionalTestCheat::Description` | 0x0055beb0 | 0x0055beb0 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5550 |

**Parameter registration and asset metadata summary**

- What the game does: RegisterAssetParameters walks a list of parameter entries. For entries of type 0x2e1a75d it files the asset index under a group-and-key tree, building a multimap from parameter group and key to asset indices. ExtractParameters (cMetadataSummarizer) is the summarizer that reads the metadata of an asset for the OTDB.
- What a mod could do: Understanding how an asset's parameters get indexed lets a mod add its own asset types with searchable parameters. The summarizer hook could feed custom metadata into the index.
- Luau API it suggests: `ribosome.otdb.values(paramId) -> { float... }`
- Value / difficulty: low / hard. Access: read-field, hook.
- Data: Entry type 0x2e1a75d (asset index). Summarizers are registered as cSummarizerA and cSummarizerB at Init.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The source line for GetFloatParameterValues and RebuildFreeList is not confirmed. Summarizer internals are partly decompiler output. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPObjectTemplateDB::RegisterAssetParameters` | 0x0055d230 | 0x0055d200 | equivalent | src/game/SPEditors/SPObjectTemplateDB.cpp:5831 |
| `SP::cMetadataSummarizer::ExtractParameters` | 0x0055a580 | 0x0055a580 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:5365 |
| `cSPObjectTemplateDB::GetFloatParameterValues` | 0x00561d80 | 0x00561d50 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:7072 |

**Asset metadata sets (set: tags) for creature assets**

- What the game does: cMetadataSummarizer and cAssetMetadata read asset metadata strings. Strings prefixed 'set:' are treated as set tags.
- What a mod could do: Read or add set tags to a mod's assets, for example for grouping in the Sporepedia-like browser.
- Luau API it suggests: `assets.metadata(key).sets()`
- Value / difficulty: low / medium. Access: read-field, call.
- Data: Prefix 'set:'. Metadata resource type 0x30bdee3.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Tag semantics are inferred from the code. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::Traits::cMetadataSummarizer::ExtractParameters` | 0x0056c7d0 | 0x0056c7a0 | exact | src/game/SPEditors/TraitClassifier.cpp:1928 |
| `SP::Traits::cAssetMetadata::SetMetadata` | 0x0056c910 | 0x0056c8e0 | exact | src/game/SPEditors/TraitClassifier.cpp:1953 |

**Asset key to server ID mapping and asset metadata**

- What the game does: PollinatorAssetDirectory keeps two maps: local key to server ID and server ID to key. Init registers a metadata resource factory for type 0x030BDEE3 and restores the saved mappings, then listens for save and flush messages. AddAsset/AddMapping inserts a pair and counts writes. GetLocalKey and GetServerId look up either direction, and GetServerId can load the metadata from the resource manager when asked. Writes are batched: save after more than 20 writes, or after a 2-second timer.
- What a mod could do: Map a mod's asset to a shared server ID, read an asset's ID, or hook when the mapping is saved.
- Luau API it suggests: `ribosome.assets.server_id(key) ; ribosome.assets.bind(key, server_id)`
- Value / difficulty: low / medium. Access: call,message,read-field.
- Data: Metadata resource type 0x030BDEE3. Message IDs 0x01EE100A (periodic save tick), 0x0212D3E7 and 0x02319914 (flush). Save after >20 writes or a 2-second timer.
- Trust: Verified in code: the reviewer read the cited source. 'Pollinator' is the internal name for the asset/content ID system. The mapping's purpose is inferred from names. Not tested. Review: Checked Init/Shutdown/AddMapping/HandleMessage. Init registers a metadata factory and handlers for messages 0x01EE100A, 0x0212D3E7 and 0x02319914. 0x01EE100A drives the save (more than 20 writes, or 2 s timer); the other two flush. They are not named 'save' and 'flush' in the code. AddMapping(serverId, key) fills both maps. Only used by the online Pollinator service, which is gone, so value is low. Merged with asset-metadata finding.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::Pollen::cAssetDirectory::Init` | 0x0054df60 | 0x0054df60 | exact | src/game/SPBake/SPPollinatorAssetDirectory.cpp:741 |
| `SP::Pollen::cAssetDirectory::Shutdown` | 0x0054e020 | 0x0054e020 | exact | src/game/SPBake/SPPollinatorAssetDirectory.cpp:763 |
| `SP::Pollen::cAssetDirectory::AddAsset` | 0x0054e250 | 0x0054e250 | exact | src/game/SPBake/SPPollinatorAssetDirectory.cpp:810 |
| `SP::Pollen::cAssetDirectory::GetLocalKey` | 0x0054e460 | 0x0054e460 | exact | src/game/SPBake/SPPollinatorAssetDirectory.cpp:829 |
| `SP::AddPollinatorDebugInfo` | 0x0054e530 | 0x0054e530 | exact | src/game/SPBake/SPPollinatorAssetDirectory.cpp:846 |
| `SP::Pollen::cAssetDirectory::RestoreMappings` | 0x0054fb00 | 0x0054fb00 | exact | src/game/SPBake/SPPollinatorAssetDirectory.cpp:1126 |
| `SP::Pollen::cAssetMetadataResourceFactory::ReadResource` | 0x0054c780 | 0x0054c780 | exact | src/game/SPBake/SPPollinatorAssetDirectory.cpp:510 |
| `SP::Pollen::cAssetMetadata::SetMetadata` | 0x00551620 | 0x00551620 | equivalent | src/game/SPBake/SPPollinatorAssetDirectory.cpp:1553 |
| `SP::Pollen::GetParentServerID` | 0x00552080 | 0x00552080 | exact | src/game/SPBake/SPPollinatorAssetDirectory.cpp:1706 |
| `SP::Pollen::cAssetMetadataResourceFactory::GetSupportedTypes` | 0x0054ddc0 | 0x0054ddc0 | exact | src/game/SPBake/SPPollinatorAssetDirectory.cpp:720 |

**Ban an asset (hide it from the game)**

- What the game does: BanAsset(key, permanent) first checks the group and instance are valid and that the resource exists. It sends message 0x4249453 with the type, group, instance and permanent flag. It then calls OnAssetBanned, notifies the asset browser, and removes the asset's resource keys from the resource manager for every database file that holds them.
- What a mod could do: Hide a stock asset from pickers and the game (for example a creature or building a mod replaces), or let a mod ban its own bad assets. The permanent flag can make the ban survive a restart.
- Luau API it suggests: `ribosome.assets.ban(key, { permanent = false })`
- Value / difficulty: medium / medium. Access: call, message.
- Data: Message 0x4249453 with 4 uint32 fields: type ID, group ID, instance ID, permanent (bool).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Removing resource keys from a packed file is destructive for the session; the 'permanent' persistence path is not traced. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPObjectTemplateDB::BanAsset` | 0x005634e0 | 0x005634b0 | equivalent | src/game/SPEditors/SPObjectTemplateDB.cpp:7496 |

**Asset discovery card queue and messages**

- What the game does: cSPUIAssetDiscoveryManager keeps a queue of discovery cards. PushCard adds a card (with an allocation of 0x100 bytes). Update runs an animation: when the front card is visible it resets the discovery animation and sets a global property (0xb6225e24) to 1.0. Shutdown unregisters three message IDs (0x00f62def, 0xd33b6aa2, 0x533b6aa4).
- What a mod could do: React when a discovery card shows (a discovery event), or push a custom discovery card.
- Luau API it suggests: `ribosome.on('asset.discovered', fn(card)) / ribosome.ui.pushDiscoveryCard(...)`
- Value / difficulty: medium / medium. Access: message, event, write-field.
- Data: Messages 0x00f62def, 0xd33b6aa2, 0x533b6aa4; property 0xb6225e24; card window IDs not read.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Message ID meanings inferred from handler names. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSPUIAssetDiscoveryManager::PushCard` | 0x00e30010 | 0x00e2ffe0 | exact | src/game/SPGonzago/_at_00e30000.cpp:1098 |
| `cSPUIAssetDiscoveryManager::Update` | 0x00e30230 | 0x00e30200 | equivalent | src/game/SPGonzago/_at_00e30000.cpp:1173 |
| `cSPUIAssetDiscoveryManager::Shutdown` | 0x00e300f0 | 0x00e300c0 | exact | src/game/SPGonzago/_at_00e30000.cpp:1128 |
| `cSPUIAssetDiscoveryCard::ApplyFrame` | 0x00e2fcb0 | 0x00e2fc80 | exact | src/game/SPGonzago/_at_00e20000.cpp:1601 |

**Asset discovery data: scenario, avatar, creature and terrain names**

- What the game does: AssetDiscovery_Data records what the player has discovered. AssignFromScenario fills it from a scenario source for an owner. GetAvatarName and GetCreatureName return name keys, GetSceneKeyOut and GetStatKeyOut return keys, CollectTerrainKeys gathers terrain keys into a vector, and AssignCityName sets a city name.
- What a mod could do: Read what a player has discovered, or add custom discoveries from a scenario.
- Luau API it suggests: `ribosome.discovery.list(), ribosome.discovery.add(assetKey)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Name and key fields are placeholders. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `AssetDiscovery_Data::AssignFromScenario` | 0x00dd0710 | 0x00dd06a0 | exact | src/game/SPGonzago/_at_00dd0000.cpp:1456 |
| `AssetDiscovery_Data::GetAvatarName` | 0x00dd0940 | 0x00dd08d0 | exact | src/game/SPGonzago/_at_00dd0000.cpp:1525 |
| `AssetDiscovery_Data::GetCreatureName` | 0x00dd0960 | 0x00dd08f0 | exact | src/game/SPGonzago/_at_00dd0000.cpp:1536 |
| `AssetDiscovery_Data::CollectTerrainKeys` | 0x00dd1070 | 0x00dd1000 | exact | src/game/SPGonzago/_at_00dd0000.cpp:1797 |
| `AssetDiscovery_DataCStr::AssignCityName` | 0x00dd0c00 | 0x00dd0b40 | exact | src/game/SPGonzago/_at_00dd0000.cpp:1642 |

**Asset discovery timing and count tuning**

- What the game does: cSPUIAssetDiscoveryManager::ReloadTuning reads tuning values from a property definition (0x5c770db7): float timings (0x2b12f9ec start, 0xa6f83fb3 scale-back, 0x907d189d rotate, 0x56e50a98 total time), and integer counts (0xfd338528, 0x74cff359, 0x7a927f57). It converts the times to milliseconds. cSPUIAssetDiscoveryCard::Init sets up each card.
- What a mod could do: Change how long the asset discovery screen shows and how many items it shows, by tuning. Read the current timings.
- Luau API it suggests: `tuning.set('AssetDiscovery', key, value)`
- Value / difficulty: low / easy. Access: tuning, write-field.
- Data: Property definition 0x5c770db7. Float keys 0x2b12f9ec, 0xa6f83fb3, 0x907d189d, 0x56e50a98. Int keys 0xfd338528, 0x74cff359, 0x7a927f57. Layout name AssetDiscovery.
- Trust: Verified in code: the reviewer read the cited source. Decomp issues: mCount is assigned three times, mTimeRotateMS uses the last integer rather than a float time, and field names look shifted. Values live in property data. Not tested in game. Review: Read ReloadTuning. Confirmed the properties and the ms conversion, with two problems: the integer counts 0xfd338528, 0x74cff359 and 0x7a927f57 all write the same mCount (last wins), and mTimeRotateMS is computed from nValue (the last integer read) instead of mTimeRotate, so it looks like a decomp error or the names are shifted by one. Field names in the decomp are shifted too (mTimeStopMS holds the start time).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPUIAssetDiscoveryManager::ReloadTuning` | 0x00e2f980 | 0x00e2f950 | complete-not-exact | src/game/SPGonzago/SPUIShared.cpp:845 |
| `SP::cSPUIAssetDiscoveryCard::Init` | 0x00e2f6e0 | 0x00e2f6b0 | equivalent | src/game/SPGonzago/SPUIShared.cpp:746 |

**Collect species and civilization model keys for editors**

- What the game does: CollectSpeciesModelKeys gathers the model key of each species profile from the game data vector, skipping the avatar profile, then sorts and dedups. CollectAllSpeciesModelKeys does the same for all species, and CollectCivilizationModelKeys does it for civilizations.
- What a mod could do: List all species or civilization models present in the game, for a mod's asset browser or a validation step.
- Luau API it suggests: `game.species.allModelKeys()`
- Value / difficulty: low / easy. Access: call, read-field.
- Data: Game data vector nouns with type ids 0x00cd7d10, 0x00d3d420, 0x00accc30, 0x00b1e500, 0x01be418e; profile field mModelKey.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. The vector type IDs are not named. Code reading only; not tried in game. Review: Judged from names and the source comment; vector types unnamed. Lowered to low: only lists keys already available through game.objects/profiles.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `CollectSpeciesModelKeys` | 0x00e434a0 | 0x00e434a0 | equivalent | src/game/SPGonzago/SPUITimeline.cpp:6255 |
| `CollectAllSpeciesModelKeys` | 0x00e435c0 | 0x00e435c0 | equivalent | src/game/SPGonzago/SPUITimeline.cpp:6274 |
| `CollectCivilizationModelKeys` | 0x00e43710 | 0x00e43710 | exact | src/game/SPGonzago/SPUITimeline.cpp:6299 |

**Species query cheat (OTDB search)**

- What the game does: SP::cSpeciesCheat is an ArgScript command with a help text that says it tests species queries against the object template database (OTDB). It takes -<param> <min> <max> options for about 26 stats (cost, baseGear, height, carnivore, herbivore, attack, cuteness, the CapRange values and more) plus -dump and -dumpFull. Execute builds the constraints and runs the query.
- What a mod could do: Run a debug query for creatures with given stats, or dump a stat list, from a console or a mod. Useful for building balanced species lists.
- Luau API it suggests: `ribosome.cheat('species', '-cost 0 100 -attack 0 50')`
- Value / difficulty: medium / easy. Access: call.
- Data: Stat option names: cost, baseGear, height, carnivore, herbivore, numGraspers, totalAttack, attack, cuteness, totalSocial, social, numFeet, meanLookingScore, biteCapRange, strikeCapRange, chargeCapRange, spitCapRange, singCapRange, danceCapRange, charmCapRange, poseCapRange, glideCapRange, stealthCapRange, sprintCapRange, senseCapRange, healthCapRange, plus -dump and -dumpFull.
- Trust: Verified in code: the reviewer read the cited source. Cheat registration name was not found in the batch. The two functions are outside this batch's file list and their TSV status is unknown. The ops in the same file (004db1b0, 004db2c0, 004db470) are empty. Review: Read the species cheat: an ArgScript command that builds float range constraints for 26 parameters (-cost, -height, ...) and queries the OTDB. Confirms how the OTDB query is used.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSpeciesCheat::Description` | 0x004db6b0 | 0x004db710 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4437 |
| `SP::cSpeciesCheat::Execute` | 0x004db6e0 | 0x004db740 | complete-not-exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4454 |

**Creature resource-key and property helpers**

- What the game does: The s00eec5c0 slice holds helpers for editor resource keys and creature properties (f_00eec760 family, a float reader in f_00eed280, a resource-key hash in f_00eed010).
- What a mod could do: Read creature or editor resource keys and their property values from a mod.
- Luau API it suggests: `game.resource.key(object)`
- Value / difficulty: low / medium. Access: read-field.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Helper bodies not read. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `f_00eed010 (resource key hash)` | 0x00eed010 | 0x00eecf30 | exact | match/slices/s00eec5c0/s00eec5c0.cpp |
| `f_00eed280 (float property reader)` | 0x00eed280 | 0x00eed1a0 | exact | match/slices/s00eec5c0/s00eec5c0.cpp |

**Minimum-population refill signal for assets**

- What the game does: The OTDB keeps a count of live instances for each asset population key and a refill threshold. CheckForMinPopulations, when the config flag is 0, loops over the counts. Where the current count is at or below the refill threshold, it sends message 0x45883b0 with the count entry. The same message is sent from another path at a second site. RebuildFreeList clears the counts and releases assets that are not in the free list.
- What a mod could do: React when the game runs low on a kind of asset (for example to top up a population of creatures or buildings from a mod's own spawner). Read the live counts to balance spawns.
- Luau API it suggests: `ribosome.on('population.low', function(key, count, refill) ... end)`
- Value / difficulty: medium / medium. Access: event, read-field.
- Data: Config key 0x5de7b4a (gate: must be 0 to run). Message 0x45883b0 (population low). Member maps: mPopulationCount and mRefillCount.
- Trust: Verified in code: the reviewer read the cited source. The population key and threshold semantics are inferred from variable names, not confirmed by a dev name. The config gate meaning is not named. Not tried in game. Review: Checked. CheckForMinPopulations only runs when ConfigManager int 0x5de7b4a is 0; for each population entry with count at or below the matching refill threshold it calls MessageSend(0x45883b0, &entry). The message is a refill signal consumed by SPPollinator (case 0x45883b0 queues an asset-status transaction for the online service) - so it is part of the online Pollinator flow and not a generic spawn trigger. Rated medium rather than high.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPObjectTemplateDB::CheckForMinPopulations` | 0x00561bd0 | 0x00561ba0 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:7044 |
| `cSPObjectTemplateDB::RebuildFreeList` | 0x00561cc0 | 0x00561c90 | exact | src/game/SPEditors/SPObjectTemplateDB.cpp:7059 |

**Summarizer resource-type mapping for vehicles and buildings**

- What the game does: cVehicleModelSummarizer::GetResType returns the resource type 0x24682294 for index 0 (and -1 otherwise). cBuildingModelSummarizer::GetResType returns 0x2399be55 for index 0. Other summarizer entries in the file are placeholder stubs.
- What a mod could do: Register extra summarizer types for custom vehicle or building models, or read which resource type a summary uses.
- Luau API it suggests: `game.summarizer.resType('vehicle')`
- Value / difficulty: low / easy. Access: read-field.
- Data: Resource types 0x24682294 (vehicle), 0x2399be55 (building).
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Only two of the summarizer functions are real. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cVehicleModelSummarizer::GetResType` | 0x005567c0 | 0x005567c0 | exact | src/game/SPEditors/SPEditorDataSummarizer.cpp:390 |
| `SP::cBuildingModelSummarizer::GetResType` | 0x00556e10 | 0x00556e10 | exact | src/game/SPEditors/SPEditorDataSummarizer.cpp:400 |

**SPID hashing and debug-name lookup**

- What the game does: sHash(name) returns FNV1_String8(name, 0x811c9dc5, lowercase=1), so SPIDs are FNV-1 hashes of the lower-cased name (0 for a null name). FUN_00e4be50 also hashes a name and touches a field map. DebugNameFromSPID(spid) looks the id up in a global catalog (gHashCatalog) and returns the stored name, or '<unknown key>'; spid 0 writes '<null key>' to the buffer but then falls through to the catalog lookup (the result is then '<unknown key>'). It returns a pointer to a shared 256-byte buffer.
- What a mod could do: Name IDs in a mod (hash a string to an SPID), and resolve an SPID to its name for logs or UI.
- Luau API it suggests: `game.spid('spg_war_enemy_death'); game.spid_name(0x...)`
- Value / difficulty: high / easy. Access: call, read-field.
- Data: FNV-1 seed 0x811c9dc5 (EA::Hash::FNV1_String8). Catalog map gHashCatalog (SPID to name). Used by the global SPIDFromName (0x571cf0 elsewhere).
- Trust: Verified in code: the reviewer read the cited source. Hashing is case-insensitive (lowercase flag 1). The catalog only holds registered names. The null-key branch does not return early, so the '<null key>' text is overwritten. The result buffer is shared and overwritten on each call. Also covers the debug/cheat helper FUN_00e4bf30 (same address) merged from another finding. Review: Read sHash and DebugNameFromSPID; added case-insensitive hashing, shared buffer and the missing early return. Merged the 'debug and cheat utilities' finding.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sHash` | 0x00e4a9d0 | 0x00e4a9d0 | exact | src/game/SPGonzago/SPAppData.cpp:873 |
| `SP::sCalatlogedSPIDFromName` | 0x00e4be50 | 0x00e4be00 | equivalent | src/game/SPGonzago/SPAppData.cpp:1435 |
| `SP::DebugNameFromSPID` | 0x00e4bf30 | 0x00e4bee0 | exact | src/game/SPGonzago/SPAppData.cpp:1472 |

### The Sporepedia browser

The asset browser, its grid, its search and the events around picking an asset.

**Event when a Sporepedia item is activated**

- What the game does: When the asset browser modal ends with message 0x5107b1a, OnModalWindowEnd (0x0064bcd0 per the source comment) reads the selected asset key, offers it to a handler map keyed by type, and if no handler consumes it restarts a stopwatch and sends message 0x2ba2010 with the key, then switches on the key type (to trigger achievement tests). The cited HandleMessage (0064b6b0) is a different handler (it builds the large card view) and does not send this message.
- What a mod could do: React when a player opens or picks an asset in Sporepedia, for example to log it, unlock something, or show a tip.
- Luau API it suggests: `ribosome.on('sporepedia.asset_activated', function(key) ... end)`
- Value / difficulty: medium / easy. Access: event, message.
- Data: Message 0x2ba2010 with a Key (type and id fields); the key layout is Key_s0064_acd0.
- Trust: Verified in code: the reviewer read the cited source. The cited function address is wrong for the send; the real sender is OnModalWindowEnd (0x0064bcd0 from a source comment; no GA address known here). The meaning of 0x2ba2010 is inferred from where it is sent. Whether it fires on every pick is not confirmed. Not tried in game. Review: Read the cited HandleMessage (0064b6b0) and found the claim is misplaced. That function handles the browser data message (builds a card for a key and sets a large card view); it does not send 0x2ba2010. The send is in cSPUIAssetBrowserModalHandler::OnModalWindowEnd (source says 0x0064bcd0, SPUIAssetBrowser.cpp:4375-4430): on message 0x5107b1a it takes the asset key, lets a type-keyed handler map consume it, otherwise restarts a stopwatch and sends 0x2ba2010 with the key, then switches on the key type to fire achievements. So the hook point is OnModalWindowEnd, address in the source comment (not in this finding's function list). Lowered to medium: a message listener on 0x2ba2010 may not need a function hook at all.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPUIAssetBrowser::HandleMessage` | 0x0064b6b0 | 0x0064b620 | equivalent | src/game/SPEditors/SPUIAssetBrowser.cpp:4172 |

**Ban or unban a Sporepedia asset**

- What the game does: cSPUIAssetBrowser::BanItem walks the pending ban list. For each entry it resolves the asset key, decides whether the ban applies (official assets, or when a flag at +0x22c is clear), calls ObjectTemplateDB SetBanned on that key, posts message 0x3b60b3ad to refresh the card, then re-filters the grid. HandleMessage triggers it when message 0x5107b1a arrives.
- What a mod could do: Hide or ban specific assets from Sporepedia browsing, or unban them. Useful for a mod that wants to filter out content.
- Luau API it suggests: `game.sporepedia.setBanned(assetKey, true|false)`
- Value / difficulty: low / medium. Access: call, message.
- Data: Message 0x5107b1a (trigger); post 0x3b60b3ad (card refresh); ObjectTemplateDB SetBanned virtual at slot 30 (+0x78); official-check flag at +0x22c.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Trigger path unverified (0x5107b1a is handled in OnModalWindowEnd, not the cited HandleMessage). The official-asset rule and meaning of +0x22c are inferred. Not tried in game. Review: Read BanItem in the source: it walks the pending ban list, calls ObjectTemplateDB SetBanned(key, flag) with flag = official || +0x22c == 0, then sends a refresh message. Trigger by 0x5107b1a is attributed to HandleMessage in the finding; the 0x5107b1a handling was found in OnModalWindowEnd instead, so the trigger claim is unverified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPUIAssetBrowser::BanItem` | 0x0064b4b0 | 0x0064b420 | exact | src/game/SPEditors/SPUIAssetBrowser.cpp:4068 |
| `SP::cSPUIAssetBrowser::HandleMessage` | 0x0064b6b0 | 0x0064b620 | equivalent | src/game/SPEditors/SPUIAssetBrowser.cpp:4172 |

**Set the Sporepedia call-to-action text**

- What the game does: SetCallToActionMessage sets the text of the call-to-action message handler. If no text is passed, it falls back to a property text (id 0x344ec74e) from the property list at +0x194, then refreshes the layout.
- What a mod could do: Show a custom prompt in the Sporepedia call-to-action area.
- Luau API it suggests: `game.sporepedia.setCallToAction(text)`
- Value / difficulty: low / easy. Access: call, write-field.
- Data: Property text id 0x344ec74e; property list at +0x194; handler at +0xb0.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Code read only, not tried in game. Review: Judged from names; low value text setter.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPUIAssetBrowser::SetCallToActionMessage` | 0x006455b0 | 0x00645520 | exact | src/game/SPEditors/SPUIAssetBrowser.cpp:2398 |

**Return to Sporepedia after the editor closes**

- What the game does: LaunchEditorEnd, when a launch-from-editor flag is set, clears the launch flags, fades the browser back in, moves focus to the saved child window, and runs FUN_0064c280. It is the browser's side of leaving an editor it was launched from.
- What a mod could do: Run code when a player comes back to Sporepedia from an editor, for example to reset a filter or apply a prompt.
- Luau API it suggests: `ribosome.on('sporepedia.returned_from_editor', fn)`
- Value / difficulty: low / easy. Access: event.
- Data: Launch-from-editor flag (member b24c); saved window pointers at +0x80 and +0x64.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Code read only, not tried in game. Whether this fires on every editor exit or only on Sporepedia-launched editors is not confirmed. Review: Judged from names; unconfirmed whether it fires on every editor exit.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPUIAssetBrowser::LaunchEditorEnd` | 0x0064acd0 | 0x0064ac40 | equivalent | src/game/SPEditors/SPUIAssetBrowser.cpp:3886 |

**Feed categories driven by properties and archetype queries**

- What the game does: GetArcheTypeAssetKeys reads a property list (id 0xcc489c6f) for a key (0x14593fac). It queries the object template DB for assets whose 0x52def3f field equals that key, then sorts the results. Category headers get their text from property 0x744717c2 in Populate. Filter buttons are created in CreateFilterButtons.
- What a mod could do: Get the list of assets in an archetype category from a script. Add feed categories by setting the properties that drive them.
- Luau API it suggests: `game.sporepedia.archetypeAssets(categoryId) -> list of asset keys`
- Value / difficulty: low / easy. Access: read-field, tuning.
- Data: Property list 0xcc489c6f; key 0x14593fac; query field 0x52def3f; header text property 0x744717c2.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Code read only, not tried in game. The property ids are only known as hashes here, so the property names need a lookup. Review: Names and property ids only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPUIFeedFilter::GetArcheTypeAssetKeys` | 0x00661180 | 0x00661130 | exact | src/game/SPEditors/SPUIFeedFilter.cpp:1588 |
| `SP::cSPUIFeedFilter::CreateFilterButtons` | 0x00661d10 | 0x00661cc0 | equivalent | src/game/SPEditors/SPUIFeedFilter.cpp:1928 |
| `SP::cSPUIFeedListCategory::Populate` | 0x00665c50 | 0x00665c20 | exact | src/game/SPEditors/SPUIFeedListCategory.cpp:1061 |

**Filter, sort and count the asset grid**

- What the game does: FilterGridEntries rebuilds the visible entries from the current filter. UpdateAssets refreshes the asset list for a feed item. Entries are kept sorted by TypeGridEntrySort, and UpdateStatsText writes the 'Displaying n of n items' and 'Selected n items' status line.
- What a mod could do: Read what is currently shown in Sporepedia (the visible entries, counts, selection), or apply a filter from a script.
- Luau API it suggests: `game.sporepedia.visibleAssets() / game.sporepedia.applyFilter(fn)`
- Value / difficulty: low / medium. Access: call, read-field.
- Data: Filter message struct FilterMsg; layout ids 0x21671745 (count text), 0x6f5943eb (selected text); grid entries 0x14 bytes each.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Code read only, not tried in game. Entries are a custom grid vector, so a mod would need a safe way to read them. Sort order rules are only partly read. Review: Names only; grid entries are a custom vector.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSPUIAssetBrowserR::FilterGridEntries` | 0x00648d90 | 0x00648d00 | equivalent | src/game/SPEditors/SPUIAssetBrowser.cpp:3105 |
| `SP::cSPUIAssetGrid::UpdateAssets` | 0x00654730 | 0x006546f0 | equivalent | src/game/SPEditors/SPUIAssetGrid.cpp:4183 |
| `SP::cSPUIAssetGrid::UpdateStatsText` | 0x006528f0 | 0x006528b0 | exact | src/game/SPEditors/SPUIAssetGrid.cpp:3526 |

**Card grid layout parameters**

- What the game does: ComputeCardLayoutParameters reads the card origin X, the vertical step, and an extra spacing value from the browser's property holder, then computes the grid's origin and vertical step for the feed header.
- What a mod could do: Change card spacing and placement in the Sporepedia grid through properties.
- Luau API it suggests: `game.sporepedia.setCardLayout({ originX, stepY, extra })`
- Value / difficulty: low / easy. Access: tuning.
- Data: Properties 0xce9d3dfa (origin X), 0x419d8685 (step Y), 0xf0de9b7f (extra); defaults g_f1486110, g_13eb95c, 0.0f.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Code read only, not tried in game. Property meanings are inferred from their names in the code. Review: Property-driven layout; names only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPUIAssetGrid::ComputeCardLayoutParameters` | 0x00650020 | 0x0064ffe0 | exact | src/game/SPEditors/SPUIAssetGrid.cpp:2936 |

**Grid scroll speed and bounds**

- What the game does: UpdateScrolling takes the scroll step from float property 0xac40f7e5 (default g_147b9f0) and two integers from 0xdfcb730e (default 150) and 0xdf8c884d (default 8), read from the asset browser's tool property holder. It clamps the scroll target, eases the scroll position toward it, and applies the two integers to the scroll frame with SetMin and SetMax.
- What a mod could do: Change how fast the Sporepedia grid scrolls, through the properties.
- Luau API it suggests: `game.sporepedia.setScroll({ step = 1.0, min = 150, max = 8 })`
- Value / difficulty: low / easy. Access: tuning.
- Data: Properties 0xac40f7e5 (float step), 0xdfcb730e (min, default 0x96), 0xdf8c884d (max, default 8)
- Trust: Verified in code: the reviewer read the cited source. Code read only, not tried in game. The helper that reads the properties has a misleading name in the source. Meaning of min and max as scroll bounds is inferred. Review: Read UpdateScrolling. Confirmed: step from float property 0xac40f7e5, min from int property 0xdfcb730e (default 0x96 = 150), max from int 0xdf8c884d (default 8), read from the browser tool property holder. Correction: min/max are applied to the scroll frame with SetMin/SetMax, not as bounds on the scroll target (which is clamped to mfScrollMax).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPUIAssetGrid::UpdateScrolling` | 0x0064fa20 | 0x0064f9e0 | equivalent | src/game/SPEditors/SPUIAssetGrid.cpp:2684 |

**Adventure stats shown on an asset (times played, adventure points)**

- What the game does: cLargeAssetView::ShowMetadata (00ef5e90) sets the times-played counter on the adventure tray from a property bag, then sets the label text to '*number of times played*' (string key 0x6f5943eb, id 0x2100001). cSPScenarioModeSporepediaLargeAssetView::Load (00ef50a0) also reads a property set for the asset, and shows '*adventure points*' (id 0x2100002). Property reads for the asset name, key and two resource keys are in FUN_00ef4620 (cLayerKeyProvider).
- What a mod could do: Read the times-played count and the asset's properties for display or for a mod's own stats, or add a stat line to the asset panel.
- Luau API it suggests: `ribosome.asset.timesPlayed(asset); ribosome.asset.getProperty(asset, 'name')`
- Value / difficulty: low / medium. Access: read-field, event.
- Data: string keys 0x6f5943eb (text ids 0x2100001 and 0x2100002), '*number of times played*', '*adventure points*'; property ids 0x71e9bd1 (name), 0x5cd8beab (key instance), 0xaeb7704e and 0xf9efbb (resource keys); global gAdventureTray->mTimesPlayed.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Property ids are hashes; their meaning comes from the read path (name, key, key), not from a table. The fixed texts shown are placeholders for localized strings. Not tested in game. Review: Names only; property ids are hashes.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cLargeAssetView::ShowMetadata` | 0x00ef5e90 | 0x00ef5d90 | exact | src/game/SPEditors/_at_00ef0000.cpp:5831 |
| `cSPScenarioModeSporepediaLargeAssetView::Load` | 0x00ef50a0 | 0x00ef4fa0 | equivalent | src/game/SPEditors/_at_00ef0000.cpp:5628 |
| `FUN_00ef4620 (asset property read)` | 0x00ef4620 | 0x00ef4520 | exact | src/game/SPEditors/_at_00ef0000.cpp:5303 |

**Open Sporepedia with a launch configuration**

- What the game does: AdvancedLaunch takes a cSPUIAssetBrowserLaunch config, shows the browser (SetVisibility), sets the web-panel visibility and two view objects from the config, copies about 15 config fields into a MsgAssoc, and sends message 0x54495773 on the message server. The browser then opens with that context.
- What a mod could do: Open Sporepedia from a script on a given view, with a given filter or caller, for example from a custom menu or a mod's button.
- Luau API it suggests: `game.sporepedia.open({ view = ..., caller = ... })`
- Value / difficulty: low / hard. Access: call, message.
- Data: Message 0x54495773 (launch). Config fields at offsets +0x08, +0x13, +0x18, +0x1c, +0x20, +0x24, +0x28, +0x2c, +0x30, +0x34, +0x38, +0x3c, +0x40, +0x44.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Code read only, not tried in game. LoadConfigFile (0x00645620), which the launch calls first, has an empty body in the decompilation, so the config-file path is unverified. The config field meanings are guesses from their offsets. Review: Names only; LoadConfigFile is empty in the decomp, so launch config fields are unverified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPUIAssetBrowser::AdvancedLaunch` | 0x0064a990 | 0x0064a900 | exact | src/game/SPEditors/SPUIAssetBrowser.cpp:3728 |

**Search debounce delay**

- What the game does: cSPUISearchBox::Update sends the search message once the user has stopped typing for a threshold. The default is 0x12c (300 ms). If the Asset browser has a property holder, the threshold is read from property 0x6062a61a instead.
- What a mod could do: Tune how quickly Sporepedia search responds, or read when a search fires.
- Luau API it suggests: `game.sporepedia.setSearchDelay(ms)`
- Value / difficulty: low / easy. Access: tuning.
- Data: Property 0x6062a61a (threshold in ms); default 0x12c; stopwatch at +0x18; sent-flag mSearchMessageSent.
- Trust: Verified in code: the reviewer read the cited source. Code read only, not tried in game. The property is read through a helper whose name in the source does not match what it does, so the exact lookup needs checking. Review: Read Update_. Confirmed: threshold default 0x12c (300 ms), replaced by int property 0x6062a61a from the asset browser property holder, and when the stopwatch exceeds it a message 0xd4937185 is sent once. The helper that reads the property (GetTutorialToolPrice) is misnamed in the source.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPUISearchBox::Update` | 0x00672040 | 0x00672000 | exact | src/game/SPEditors/SPUISearchBox.cpp:272 |

**Asset grid pane and paint tables**

- What the game does: SP::cSPUIAssetGrid is the editor asset grid pane, with constructor, layout init, a message handler, refresh, visibility toggle, and id tables for the paint picker.
- What a mod could do: Read the paint picker or asset grid state, or add paint options.
- Luau API it suggests: `ui.assetGrid.visible()`
- Value / difficulty: low / medium. Access: read-field.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Editor UI only. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `FUN_00ee6880 (asset grid pane)` | 0x00ee6880 | 0x00ee6780 | exact | src/game/SPEditors/_at_00ee0000.cpp:4680 |
| `FUN_00ee6b10 (pane handler)` | 0x00ee6b10 | 0x00ee6a10 | exact | src/game/SPEditors/_at_00ee0000.cpp:4775 |

**Feed list refresh and feed edit view**

- What the game does: cSPUIFeedList::FUN_006634d0 refreshes the feed list UI, and cSPUIFeedEditAssetView::FUN_0065c480 is the feed edit asset view's accessor.
- What a mod could do: Know when the feed list is refreshed, or read which asset a feed edit view shows.
- Luau API it suggests: `ui.feed.onRefresh(fn)`
- Value / difficulty: low / easy. Access: hook.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Bodies not read. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSPUIFeedList::FUN_006634d0` | 0x006634d0 | 0x00663490 | equivalent | src/game/SPEditors/_at_00660000.cpp:273 |
| `cSPUIFeedEditAssetView::FUN_0065c480` | 0x0065c480 | 0x0065c430 | exact | src/game/SPEditors/_at_0065bf20_b.cpp:104 |

### Level editor and gameplay markers

The Galactic Adventures level editor places objects and gameplay markers.

**Edit-mode gameplay marker command**

- What the game does: cCommandGameplayMarker is an edit-mode command that creates a gameplay marker from typed arguments: type, definition ID, group ID, position, orientation and alpha. It can also set a trigger source from a definition or a trigger name. A camera command blends the camera to a given position and look-at.
- What a mod could do: Place gameplay markers and triggers from a script, or run the camera command to jump the view.
- Luau API it suggests: `game.editor.placeMarker{type=..., definitionId=..., position=...} (only in edit mode)`
- Value / difficulty: medium / medium. Access: call, message, write-field.
- Data: Argument names: 'type', 'definitionId', 'group id', 'position', 'orientation', 'alpha', 'triggerSourceFromDefinition', 'trigger'; command description string at 0x015825e0 (name not resolved); marker noun class ID 0x036be27e; max 32 values.
- Trust: Verified in code: the reviewer read the cited source. The command name string itself is not resolved in the source. This is an edit-mode debug feature and may be unfinished. Not tested in game. Review: Read the gameplay-marker command parser: an ArgScript console command that spawns a marker noun (0x036be27e) with type, id, definition and group arguments and typed values. Matches in outline.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCommandGameplayMarker::Execute` | 0x00d14830 | 0x00d14690 | equivalent | src/game/SPGonzago/SPEditModeCheats.cpp:365 |
| `SP::cCommandGameplayMarkerTemplate::Parse` | 0x00d14690 | 0x00d148c0 | partial | src/game/SPGonzago/SPEditModeCheats.cpp:317 |
| `SP::cCommandGameplayMarker::ParseTypeEnum` | 0x00d14600 | 0x00d14600 | exact | src/game/SPGonzago/SPEditModeCheats.cpp:293 |
| `SP::cCommandGameplayMarker::Description` | 0x00d14460 | 0x00d14460 | exact | src/game/SPGonzago/SPEditModeCheats.cpp:268 |
| `SP::cCommandSetCamera::Description` | 0x00d14440 | 0x00d14440 | exact | match/synth/stdcall_select_str_if_nonzero.cpp |

**Gameplay marker definition and fields**

- What the game does: InitFromDefinition reads the marker definition's property 0x82b066b7 into a byte at noun data +0x44 (the marker type) and property 0x29831f0c into a byte at +0x50. If the type byte is 0x1f it also reads three uint32 properties (0xe8e03081, 0xeeaf4d29, 0xc7760a47) into +0x58, +0x5c and +0x60.
- What a mod could do: Define a new gameplay marker kind with its own fields in a custom scenario, or read a marker's type from a level.
- Luau API it suggests: `game.gameplayMarkers.get(id).type`
- Value / difficulty: medium / medium. Access: read-field, write-field, tuning.
- Data: Properties 0x82b066b7, 0x29831f0c, 0xe8e03081, 0xeeaf4d29, 0xc7760a47; type constant 0x1f.
- Trust: Verified in code: the reviewer read the cited source. Values are stored as single bytes. It reads fixed properties; it does not let a mod define a new marker kind, so the earlier 'define a new marker kind' claim was too strong. The offsets are into a byte array and come from the source. Not tested in game. Review: Read InitFromDefinition; fixed the claim that it lets mods define new kinds, and the byte-width detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cGameplayMarker::InitFromDefinition` | 0x00c3f040 | 0x00c3f1a0 | exact | src/game/SPGonzago/SPGameplayMarker.cpp:369 |
| `SP::cGameplayMarker::Write` | 0x00c3ed20 | 0x00c3ee80 | exact | src/game/SPGonzago/SPGameplayMarker.cpp:256 |
| `SP::cGameplayMarker::Read` | 0x00c3ee20 | 0x00c3ef80 | exact | src/game/SPGonzago/SPGameplayMarker.cpp:296 |

**Level editor marker picking and committing**

- What the game does: GetGameplayMarkerTypeFromUI hashes the 'LevelEditor' tuning set name, looks the set up in the PropertyManager, reads the marker-type combo box selection and maps its label (from table property 0x185a7a14) back to a marker type via FNV-1. CommitChangesToGameplayMarker, AddGameplayMarkerComboBox/Label/Value and ShowGameplayMarkerProperties build and read the editor controls.
- What a mod could do: Add a marker type to the level editor's list through tuning data, or change what a marker stores.
- Luau API it suggests: `ribosome.editor.addMarkerType(tuningEntry)`
- Value / difficulty: medium / medium. Access: tuning, read-field, write-field.
- Data: Tuning set name 'LevelEditor' (FNV-1 hash 0x811c9dc5 seed); window ids 0xabc0fff8 (combo), 0xabc0fffa; marker class lookup GetGameplayMarkerClassId.
- Trust: Verified in code: the reviewer read the cited source. The marker list comes from tuning data, so extra types can be added by a data mod. Editor UI code; fragile to hook. Not tested in game. Review: Read GetGameplayMarkerTypeFromUI; matches. Value lowered since adding types is a data change.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cGameEditInputStrategy::GetGameplayMarkerTypeFromUI` | 0x00d15fb0 | 0x00d15fb0 | exact | src/game/SPGonzago/SPGameEditInputStrategy.cpp:2857 |
| `SP::cGameEditInputStrategy::CommitChangesToGameplayMarker` | 0x00d172d0 | 0x00d172d0 | equivalent | src/game/SPGonzago/SPGameEditInputStrategy.cpp:3129 |
| `SP::cGameEditInputStrategy::AddGameplayMarkerComboBox` | 0x00d15780 | 0x00d15780 | complete-not-exact | src/game/SPGonzago/SPGameEditInputStrategy.cpp:2576 |
| `SP::cGameEditInputStrategy::AddGameplayMarkerLabel` | 0x00d15630 | 0x00d15630 | exact | src/game/SPGonzago/SPGameEditInputStrategy.cpp:2546 |
| `SP::cGameEditInputStrategy::AddGameplayMarkerValue` | 0x00d17550 | 0x00d17550 | equivalent | - |
| `SP::cGameEditInputStrategy::ShowGameplayMarkerProperties` | 0x00d1a2b0 | 0x00d1a2b0 | equivalent | src/game/SPGonzago/SPGameEditInputStrategy.cpp:3770 |
| `SP::cGameEditInputStrategy::GetGameplayMarkerDefinitionFromUI` | 0x00d16820 | 0x00d16820 | exact | match/slices/s00d16820/s00d16820.cpp |
| `SP::'anonymous namespace'::GetGameplayMarkerTypes` | 0x00d16620 | 0x00d16620 | complete-not-exact | - |

**Level editor key, mouse and mode hooks**

- What the game does: OnKeyDown, OnMouseDown, PreGameModeTransition, PostGameModeTransition, and HandleMessage respond to input and mode changes in the level editor. Instance returns the edit-mode singleton.
- What a mod could do: Hook editor input or mode switches, or add editor shortcuts.
- Luau API it suggests: `ribosome.on('editor.key', fn)`
- Value / difficulty: medium / easy. Access: hook, event.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Two entries are partial.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cGameEditModeStrategy::OnKeyDown` | 0x00d1c2e0 | 0x00d1c2e0 | exact | src/game/SPGonzago/SPGameEditModeStrategy.cpp:709 |
| `SP::cGameEditModeStrategy::OnMouseDown` | 0x00d1c400 | 0x00d1c400 | partial | src/game/SPGonzago/SPGameEditModeStrategy.cpp:746 |
| `SP::cGameEditModeStrategy::PreGameModeTransition` | 0x00d1c560 | 0x00d1c560 | exact | src/game/SPGonzago/SPGameEditModeStrategy.cpp:778 |
| `SP::cGameEditModeStrategy::PostGameModeTransition` | 0x00d1c9e0 | 0x00d1c9e0 | partial | src/game/SPGonzago/SPGameEditModeStrategy.cpp:817 |
| `SP::cGameEditModeStrategy::HandleMessage` | 0x00d1d2e0 | 0x00d1d2e0 | equivalent | src/game/SPGonzago/SPGameEditModeStrategy.cpp:968 |
| `SP::cGameEditModeStrategy::Instance` | 0x00d1bf00 | 0x00d1bf00 | exact | src/game/SPGonzago/SPLinkAccessors.cpp:201 |

**Level editor selection, placement, delete, copy and save**

- What the game does: The level editor selects objects (StartSelection, UpdateSelection, EndSelection), places a template instance (CreateTemplateInstance), deletes objects (DoObjectDeletion and DeleteSelected), manipulates them (DoObjectManipulation), rotates the selection (RotateSelected), copies (Copy), and saves to a file (DoSaveSelectedFile). PopulateLoadPlanetDialogGrid and PopulateLoadDialogGridWithLevels fill the load dialogs. SetPlanet sets the planet being edited.
- What a mod could do: Drive the editor from a script: select, place or delete objects in a level, or save a scenario file.
- Luau API it suggests: `ribosome.editor.selectAt(pos), ribosome.editor.placeTemplate(key, pos)`
- Value / difficulty: medium / medium. Access: call, hook, write-field.
- Data: Selection and object lists; save dialog file names via GetSaveFileName.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Editor-only. DeleteSelected is partial.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cGameEditInputStrategy::StartSelection` | 0x00d15ab0 | 0x00d15ab0 | exact | src/game/SPGonzago/SPGameEditInputStrategy.cpp:2715 |
| `SP::cGameEditInputStrategy::UpdateSelection` | 0x00d15af0 | 0x00d15af0 | exact | src/game/SPGonzago/SPGameEditInputStrategy.cpp:2729 |
| `SP::cGameEditInputStrategy::EndSelection` | 0x00d15280 | 0x00d15280 | equivalent | src/game/SPGonzago/SPGameEditInputStrategy.cpp:2443 |
| `SP::cGameEditInputStrategy::CreateTemplateInstance` | 0x00d15160 | 0x00d15160 | exact | src/game/SPGonzago/SPGameEditInputStrategy.cpp:2397 |
| `SP::cGameEditInputStrategy::DoObjectDeletion` | 0x00d15980 | 0x00d15980 | exact | src/game/SPGonzago/SPGameEditInputStrategy.cpp:2652 |
| `SP::cGameEditInputStrategy::DeleteSelected` | 0x00d164d0 | 0x00d164d0 | partial | - |
| `SP::cGameEditInputStrategy::DoObjectManipulation` | 0x00d178a0 | 0x00d178a0 | equivalent | src/game/SPGonzago/SPGameEditInputStrategy.cpp:3197 |
| `SP::cGameEditInputStrategy::RotateSelected` | 0x00b938b0 | 0x00b93a00 | exact | match/synth/lookup_vcall_id_if_nonnull.cpp |
| `SP::cGameEditInputStrategy::Copy` | 0x00d19460 | 0x00d19460 | exact | src/game/SPGonzago/SPGameEditInputStrategy.cpp:3513 |
| `SP::cGameEditInputStrategy::DoSaveSelectedFile` | 0x00d18df0 | 0x00d18df0 | equivalent | src/game/SPGonzago/SPGameEditInputStrategy.cpp:3400 |
| `SP::cGameEditInputStrategy::SetPlanet` | 0x00d16b90 | 0x00d16b90 | exact | src/game/SPGonzago/SPGameEditInputStrategy.cpp:2940 |
| `SP::cGameEditInputStrategy::PopulateLoadPlanetDialogGrid` | 0x00d194c0 | 0x00d194c0 | exact | src/game/SPGonzago/SPGameEditInputStrategy.cpp:3520 |
| `SP::cGameEditInputStrategy::PopulateLoadDialogGridWithLevels` | 0x00d16960 | 0x00d16960 | exact | match/slices/s00d16960/s00d16960.cpp |

**Hot reload of level-editor tuning**

- What the game does: HotloadLevelEditorProp re-reads the level editor's tuning property list ('LevelEditor') and refills the template, rule and visibility controls, so tuning edits show without restarting the editor.
- What a mod could do: Edit level-editor tuning data while the editor is open, to iterate on marker or template lists.
- Luau API it suggests: `ribosome.editor.reloadTuning()`
- Value / difficulty: medium / easy. Access: tuning, call.
- Data: Tuning set 'LevelEditor'.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Hot-reload logic is in a slice file; behaviour in game not tested.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cGameEditInputStrategy::HotloadLevelEditorProp` | 0x00d160c0 | 0x00d160c0 | exact | match/slices/s00d160c0/hotload.cpp |

### Models and effects

Engine-level model and effect functions found while reading the editors. Most need model or effect handles that Ribosome does not yet expose.

**Fast particle effect control**

- What the game does: cFastParticlesEffect exposes setters that a script could drive: SetIntParams (type 1 sets a texture override key from a 64-bit value and a description byte check), SetFloatParams, SetIsVisible, SetTransforms, Start (with a transition argument), SwitchDescription, and Init. FUN_00a94470 creates one from a description. Shutdown tears it down.
- What a mod could do: Start or stop a particle effect from a mod; change its texture or float parameters; move it with transforms; swap its description.
- Luau API it suggests: `ribosome.effects.play(desc, pos); ribosome.effects.setFloat(effect, type, v); ribosome.effects.setVisible(effect, bool)`
- Value / difficulty: low / hard. Access: call, write-field, tuning.
- Data: Int param type 1 (texture override key); description byte at offset 0xe0; key at 0xc0.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Read from source only; not tried in the game. Parameter type IDs other than 1 are not decoded. Review: Judged from function names and signatures only; setters of the particle effect (Swarm). A script API to start effects would need an effect handle which Ribosome lacks.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cFastParticlesEffect::SetIntParams` | 0x00a93ee0 | 0x00a93e40 | equivalent | src/game/Swarm/_at_00a90000.cpp:1842 |
| `cFastParticlesEffect::SetFloatParams` | 0x00a94220 | 0x00a94180 | equivalent | src/game/Swarm/_at_00a90000.cpp:1961 |
| `cFastParticlesEffect::SetIsVisible` | 0x00a94030 | 0x00a93f90 | exact | src/game/Swarm/_at_00a90000.cpp:1888 |
| `cFastParticlesEffect::SetTransforms` | 0x00a94940 | 0x00a948a0 | equivalent | src/game/Swarm/_at_00a90000.cpp:2207 |
| `cFastParticlesEffect::Start` | 0x00a94130 | 0x00a94090 | exact | src/game/Swarm/_at_00a90000.cpp:1923 |
| `cFastParticlesEffect::SwitchDescription` | 0x00a94b70 | 0x00a94ad0 | exact | src/game/Swarm/_at_00a90000.cpp:2258 |
| `cFastParticlesEffect::Init` | 0x00a94800 | 0x00a94760 | equivalent | src/game/Swarm/_at_00a90000.cpp:2162 |
| `cFastParticlesEffect::Create (FUN_00a94470)` | 0x00a94470 | 0x00a943d0 | equivalent | src/game/Swarm/_at_00a90000.cpp:2035 |
| `cFastParticlesEffect::Shutdown` | 0x00a93ea0 | 0x00a93e00 | exact | src/game/Swarm/_at_00a90000.cpp:1828 |

**Meta particle force drives a camera from an effect script**

- What the game does: This is the effect-script command for a camera move (cMetaParticleForceCommand::Execute). It parses options target (hashed name), pos, targetOffset, path (1 to 1000 points) or pathEndStart (alternative to path), fov, nearClip, farClip, duration and flags noWait and ease into a 0x8c-byte simulator object, which it registers through AddMessageView.
- What a mod could do: Script a cinematic camera move from an effect file: a fly-by of a planet, a dolly into a creature, or a shot for a scripted event. A Ribosome API could expose this as a camera move to a point with a duration and an ease.
- Luau API it suggests: `game.camera.moveTo(target, { fov = 60, duration = 2.0, ease = true })`
- Value / difficulty: low / hard. Access: call, tuning, write-field.
- Data: Options: target, pos, targetOffset, path (1 to 1000 points), pathEndStart, fov, nearClip, farClip, duration. Flags: noWait, ease.
- Trust: Verified in code: the reviewer read the cited source. Simulator layout is guessed from offsets. Whether the camera applied is the game camera or only a meta view is not confirmed. The command lives in effect files, so a modder can already use it by writing effect scripts. No game testing. Review: Read Execute. Confirmed it parses options target (FNV hash), pos, targetOffset, path (1..1000 points), pathEndStart (alternative to path, sets flag +0x44), fov, nearClip, farClip, duration, and flags noWait/ease, filling a 0x8c-byte simulator that is added as a message view. Not confirmed: that it moves the real game camera, and the offsets are decomp-guessed. It is an effect-file command, so modders can already author it in effect files without Luau. Lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `'anonymous namespace'::cMetaParticleForceCommand::Execute` | 0x00ade1d0 | 0x00ade150 | equivalent | src/game/Swarm/MetaParticlesDescription.cpp:45 |

**Model description read and model reference listing**

- What the game does: ReadModelDescription loads a model description from a stream, and CollectModelRefs walks it to list the model resources it refers to (up to a max count). ReadAnimationCurves loads animation curves, and SetKeywordName names a keyword slot. The GObj object pool has message and config binding functions (on_msg, bind_cfg, set_target).
- What a mod could do: List everything an effect file depends on, to package or check a mod; read curves and keyword names from effect files.
- Luau API it suggests: `ribosome.effects.modelRefs(file) -> keys`
- Value / difficulty: low / medium. Access: read-field, call.
- Data: Keyword table index and name; model reference list output (uint32 keys).
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Read from source only; not tried in the game. File format not decoded beyond these readers. Review: Names only; a file-dependency lister is of little use to scripts.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `ReadModelDescription` | 0x00aa22b0 | 0x00aa2200 | exact | src/game/Swarm/_at_00aa0000.cpp:800 |
| `CollectModelRefs` | 0x00aa2340 | 0x00aa2290 | exact | src/game/Swarm/_at_00aa0000.cpp:815 |
| `ReadAnimationCurves` | 0x00aa2210 | 0x00aa2160 | exact | src/game/Swarm/_at_00aa0000.cpp:782 |
| `SetKeywordName` | 0x00aa2fd0 | 0x00aa2f20 | exact | src/game/Swarm/_at_00aa0000.cpp:840 |
| `GObj::on_msg` | 0x00aa06b0 | 0x00aa0600 | equivalent | src/game/Swarm/_at_00aa0000.cpp:446 |
| `GObj::bind_cfg` | 0x00aa0ba0 | 0x00aa0af0 | equivalent | src/game/Swarm/_at_00aa0000.cpp:641 |

**Model effects: play a model as an effect with its own start, stop and transforms**

- What the game does: cModelEffect is an effect that draws a model. It has Init, Start, Stop, Destroy, SetIsVisible, SetIntParams and SetFloatParams, ApplyEffect for each frame, and SetTransforms to place it from a parent transform.
- What a mod could do: Attach a model (a flag, a spark, a cloud) to an effect and place it with the same transform rules as the particle effects.
- Luau API it suggests: `fx:setModel(name)`
- Value / difficulty: low / hard. Access: call, tuning.
- Data: None named in the batch beyond the method names.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Model loading is in other modules. No game testing. Review: Names only; model-as-effect needs an effect system handle.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cModelEffect::Start` | 0x00aa2d80 | 0x00aa2cd0 | exact | src/game/Swarm/ModelEffect.cpp:551 |
| `cModelEffect::Stop` | 0x00aa24b0 | 0x00aa2400 | exact | src/game/Swarm/ModelEffect.cpp:296 |
| `cModelEffect::ApplyEffect` | 0x00aa2840 | 0x00aa2790 | equivalent | src/game/Swarm/ModelEffect.cpp:394 |
| `cModelEffect::SetTransforms` | 0x00aa2cc0 | 0x00aa2c10 | exact | src/game/Swarm/ModelEffect.cpp:522 |
| `cModelEffect::SetIntParams` | 0x00aa24e0 | 0x00aa2430 | exact | src/game/Swarm/ModelEffect.cpp:306 |

**Random walk, attractors and path-following particles**

- What the game does: cRWState::Update, AccumulateForce and Init drive a random-walk force on particles; ApplyAttractor pulls a particle toward an attractor with a strength; InitFromPath starts a particle on a path of points. These are the per-particle motion rules in the Swarm effects engine.
- What a mod could do: Make effects with custom motion from a mod (for example particles that follow a path or get pulled toward a point).
- Luau API it suggests: `ribosome.effects.attractor(pos, strength); ribosome.effects.followPath(points)`
- Value / difficulty: low / hard. Access: tuning, call.
- Data: cRandomWalk and cAttractor parameters; cPathPoint path vector.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Read from source only; not tried in the game. Shown from code only; the effects engine is shared with the game's visuals. Review: Names only; motion rules inside the effects engine are not script-reachable.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cRWState::Update` | 0x00a790a0 | 0x00a79020 | equivalent | src/game/Swarm/_at_00a70000.cpp:1911 |
| `cRWState::AccumulateForce` | 0x00a79300 | 0x00a79280 | complete-not-exact | src/game/Swarm/_at_00a70000.cpp:1978 |
| `cRWState::Init` | 0x00a79430 | 0x00a793b0 | exact | src/game/Swarm/_at_00a70000.cpp:2002 |
| `ApplyAttractor` | 0x00a79500 | 0x00a79480 | equivalent | src/game/Swarm/_at_00a70000.cpp:2023 |
| `InitFromPath` | 0x00a79660 | 0x00a795e0 | exact | src/game/Swarm/_at_00a70000.cpp:2064 |

**Effects render pipeline stages**

- What the game does: The effects renderer has separate stage functions: Render is the top-level entry, and the file also holds RenderModelParticles, RenderTextureParticles and RenderSingleModels. Model and texture particles are streamed into buffers (StreamTextureParticles, StreamTextureParticlesToBuffer), bounding boxes can be drawn (RenderBoundingBoxes), and buffers are released and drawn (ReleaseAndDrawModelBuffer).
- What a mod could do: Hook a stage (for example after particles, before the frame is composited) to draw a custom overlay, count particles, or change which stages run.
- Luau API it suggests: `ribosome.hook('effects.render', fn) / ribosome.hook(0x006f0b90, fn)`
- Value / difficulty: low / hard. Access: hook, call.
- Data: Render flags: pre-pass and post-pass enables are bits (enablePostPass at 0x6395efa property; passFlags shifts by 0x18 and 0x10).
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Whether Render calls each stage in this order was not fully traced. Stage ordering and buffer ownership are read from code only. Review: Names only; stage order not traced.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cEffectsRenderer::Render` | 0x006f0b90 | 0x006f0c00 | equivalent | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:6590 |
| `SP::cEffectsRenderer::RenderModelParticles` | 0x006efc70 | 0x006efce0 | equivalent | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:6204 |
| `SP::cEffectsRenderer::RenderTextureParticles` | 0x006efe90 | 0x006eff00 | equivalent | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:6263 |
| `SP::cEffectsRenderer::RenderSingleModels` | 0x006ee6f0 | 0x006ee760 | complete-not-exact | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:5974 |
| `SP::cEffectsRenderer::StreamTextureParticles` | 0x006ea470 | 0x006ea4e0 | equivalent | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:4095 |
| `SP::cEffectsRenderer::StreamTextureParticlesToBuffer` | 0x006e8810 | 0x006e8880 | equivalent | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:3409 |
| `SP::cEffectsRenderer::RenderBoundingBoxes` | 0x006ea030 | 0x006ea0a0 | equivalent | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:4028 |
| `SP::cEffectsRenderer::ReleaseAndDrawModelBuffer` | 0x006eae40 | 0x006eaeb0 | equivalent | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:4458 |

**Read a model's bounding box, radius and hull**

- What the game does: StallGetBoundingBox and StallGetBoundingRadius wait for a model and return its box or radius. GetHull and GetHullBoundingBox return the collision hull and its box. GetBakedMeshes returns meshes baked at a transform.
- What a mod could do: Measure a creature's size for placement or for a hit test that is more accurate than a sphere. Read the hull for custom collision.
- Luau API it suggests: `game.model(h).bounds() -> min, max, radius`
- Value / difficulty: low / medium. Access: call.
- Data: Box as float min/max; hull query struct.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Stall variants block until the model is loaded. Read from source only; not tried in game. Review: Names and signatures only; the bounds and hull accessors are plain reads. Useful for sizing creatures, but needs a model handle that Ribosome cannot yet get.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cModelWorld::StallGetBoundingBox` | 0x007446a0 | 0x00744720 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3476 |
| `SP::cModelWorld::GetHullBoundingBox` | 0x00746560 | 0x007465d0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:4620 |
| `SP::cModelWorld::GetHull` | 0x00746360 | 0x007463d0 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:4565 |
| `SP::cModelWorld::GetBakedMeshes` | 0x0074a690 | 0x0074a700 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:6061 |

**Enable or disable and reposition effects attached to a model**

- What the game does: SetEffectEnabled toggles an effect on a model and ForEachEffect (three variants) walks the model's effects. SetExternalEffectsTransform sets the transform of external effects that follow the model. SetDynamicDraw toggles a dynamic draw path. GetDeformationHandles returns handles for deformable parts.
- What a mod could do: Turn a particle effect on a creature on or off (a glow when hurt, a smoke trail when burning), or move an effect with the model.
- Luau API it suggests: `game.model(h).effect(name):setEnabled(true)`
- Value / difficulty: low / hard. Access: call, write-field.
- Data: Effect records on the model; transform as a 4x3 matrix or position and rotation.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Effect names are not decoded in this batch. Not tried in game. Review: Names only; per-model effect toggles need model handles.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cModelWorld::SetEffectEnabled` | 0x00744d80 | 0x00744e00 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:3812 |
| `SP::cModelWorld::ForEachEffectA` | 0x00744e10 | 0x00744e90 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3834 |
| `SP::cModelWorld::SetExternalEffectsTransform` | 0x0074a290 | 0x0074a300 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:5932 |
| `SP::cModelWorld::SetDynamicDraw` | 0x00744be0 | 0x00744c60 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3741 |
| `SP::cModelWorld::GetDeformationHandles` | 0x00744f80 | 0x00745000 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3897 |

**gameModel effect description commands**

- What the game does: SWARM_GameModelAddCommands registers a 'gameModel' block (GameModelEffect) and a group command. Inside the block, commands set the model's name, size, color, alpha, world, flags, visibility, group, message, fixed and no-attachment options, and deform, animate, split and splitter entries. The splitter command takes a split kernel name and a type and fuzzy mode, which are enums.
- What a mod could do: Author new effects that show a game model (creature parts, props) with a chosen size, color, animation or split, from script.
- Luau API it suggests: `effects.gameModel.define(name, scriptText) with options set by name`
- Value / difficulty: low / hard. Access: tuning, write-field.
- Data: Options: name, size, color, alpha, world, group, message, fixed, noAttachments, overrideSet, length, channel, vary, sustain, single, loop. Command keys: 'ArgScript/GameModelEffect', 'ArgScript/GroupGameModel'. Splitter enums: kModelSplitterTypeCommands and kModelSplitterFuzzyModeCommands.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Read from code only. The enum values are not recovered in this batch. Review: Names only; it is the effect-file command table for gameModel, usable by authors of effect files without Luau.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SWARM_GameModelAddCommands` | 0x007d2670 | 0x007d2730 | exact | src/game/SPEngine/SPAppGameModelDescription.cpp:1216 |
| `'anonymous namespace'::cGameModelNameCommand::Execute` | 0x007d1cc0 | 0x007d1d90 | exact | src/game/SPEngine/SPAppGameModelDescription.cpp:1080 |
| `cGameModelDeformCommand::Execute` | 0x007d2330 | 0x007d23f0 | exact | src/game/SPEngine/SPAppGameModelDescription.cpp:1113 |
| `'anonymous namespace'::cGameModelSplitterCommand::Execute` | 0x007d23d0 | 0x007d2490 | exact | src/game/SPEngine/SPAppGameModelDescription.cpp:1135 |
| `'anonymous namespace'::cGameModelAnimateCommand::Execute` | 0x007d3930 | 0x007d39f0 | exact | src/game/SPEngine/SPAppGameModelDescription.cpp:1596 |
| `'anonymous namespace'::cGameModelSplitCommand::Execute` | 0x007d3b60 | 0x007d3c20 | exact | src/game/SPEngine/SPAppGameModelDescription.cpp:1638 |
| `'anonymous namespace'::cGroupGameModelCommand::Execute` | 0x007d1570 | 0x007d1640 | equivalent | src/game/SPEngine/SPAppGameModelDescription.cpp:900 |

**Runtime game-model effect: attach, swap instance, visibility and per-frame update**

- What the game does: cGameModelEffect applies a game-model description to a live effect. HandleNotify handles a notification kind: kind 1 replaces the attachment, kind 3 swaps the model instance using a 64-bit id made of a group id and an instance id (matched to a key byte in the description), and kind 6 takes the model world from the caller. Other notifications are passed to each split controller. SetVisible sets visibility on the controllers and on the model flags, Stop ends the effect, UpdateTick runs per frame, and HandleSplitCommand and AddSplitInstance manage split instances.
- What a mod could do: Swap which creature or prop model an effect shows at runtime, toggle its visibility, or react to an effect's notifications.
- Luau API it suggests: `effect.setModel(effectHandle, group, instance), effect.setVisible(effectHandle, bool)`
- Value / difficulty: low / hard. Access: write-field, call, hook.
- Data: Notification kinds seen: 1, 3, 6. Kind 3 payload: count at a[3], entries of 4 words with the key byte at a[6 + i*4] and a 64-bit id at a+(i+1)*4; id is group (high 32) and instance (low 32). Visibility bit 0x1 in the model flags.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Read from code only; the notification kinds 1, 3 and 6 are read from the switch and not named. Not run in game. Review: Names only; notification kinds are unnamed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cGameModelEffect::HandleNotify` | 0x007d4c60 | 0x007d4d20 | exact | src/game/SPEngine/SPAppGameModelEffect.cpp:704 |
| `cGameModelEffect::SetVisible` | 0x007d4820 | 0x007d48e0 | exact | src/game/SPEngine/SPAppGameModelEffect.cpp:591 |
| `cGameModelEffect::Stop` | 0x007d4670 | 0x007d4730 | exact | src/game/SPEngine/SPAppGameModelEffect.cpp:529 |
| `cGameModelEffect::UpdateTick` | 0x007d4dd0 | 0x007d4e90 | equivalent | src/game/SPEngine/SPAppGameModelEffect.cpp:762 |
| `cGameModelEffect::HandleFloatParam` | 0x007d4730 | 0x007d47f0 | equivalent | src/game/SPEngine/SPAppGameModelEffect.cpp:557 |
| `cGameModelEffect::HandleSplitCommand` | 0x007d76d0 | 0x007d7790 | equivalent | src/game/SPEngine/SPAppGameModelEffect.cpp:1143 |
| `cSplitManager::AddSplitInstance` | 0x007d7640 | 0x007d7700 | exact | src/game/SPEngine/SPAppGameModelEffect.cpp:1130 |

**Highlight curve for models**

- What the game does: ResetHighlightCurve resets the highlight value to a stored base value and clears the highlight time. SetCurveSegment and SetCurveRange set the start and end of one of several curve segments. UpdateHighlightProps reloads the highlight settings from properties.
- What a mod could do: Pulse a glow on a selected or targeted model, for example to mark an enemy or a valid build spot.
- Luau API it suggests: `game.models.highlight(h, {curve=..., duration=...})`
- Value / difficulty: low / medium. Access: write-field, call.
- Data: World fields at +0x87c, +0x860, +0x890 (floats); curve segment table at +0x1b8 with stride 0x20.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. The meaning of the curve segments and the owning UI or gameplay caller is not established here. Field offsets are from a raw struct and should be checked before writing. Not tried in game. Review: Names only; the field offsets are from a raw struct.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cModelWorld::ResetHighlightCurve` | 0x00743b00 | 0x00743b80 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3163 |
| `cModelWorld56::SetCurveSegment` | 0x007439d0 | 0x00743a50 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3124 |
| `cModelWorld56::SetCurveRange` | 0x00743a60 | 0x00743ae0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3146 |
| `SP::cModelWorld::UpdateHighlightProps` | 0x00751b30 | 0x00751ba0 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:7929 |

**Reload a model resource in place after it changes**

- What the game does: The model world's message handler (message 0xf62def) looks up the changed resource by key (instance, type, group read from the payload). For each model node on its first list that references that resource chain, it shuts the model down and schedules it for load; for nodes on the second list it only schedules a load. So a changed model resource is reloaded into every live model that uses it.
- What a mod could do: Post the reload message after writing a new model or texture resource to disk to see the change without restarting. Useful for mod authoring.
- Luau API it suggests: `game.models.reloadResource(modelKey)`
- Value / difficulty: medium / easy. Access: message.
- Data: Message ids: 0xf62def (resource changed: reload the matching models), 0x2495f34 (free all model handles held by the world's model nodes).
- Trust: Verified in code: the reviewer read the cited source. Message 0xf62def reads the key from the message payload (fields at +8, +0x10, +0x18); the exact payload type and who posts it are outside this batch. Message 0x2495f34 frees handles and would break live references if posted carelessly. Not tried in game. Review: Read cModelWorldMsg::HandleMessage. Correct in substance: message 0xf62def with key (+8/+0x10/+0x18) looks up the resource and reschedules each model using it. Correction: for the first list it calls ShutdownModel then ScheduleForLoad; for the second list it only calls ScheduleForLoad. Message 0x2495f34 frees handles of the first list (as caveated). Useful for mod authors: post the message after changing a file.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cModelWorld::HandleMessage` | 0x0074d2c0 | 0x0074d330 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:6956 |
| `SP::cModelWorld::ShutdownModel` | 0x00746b90 | 0x00746c00 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:4787 |

**Model-loaded callback and stall-until-loaded**

- What the game does: CallOnLoad registers a callback that runs when a model finishes loading. StallUntilLoaded blocks until a model is resident, and FinishBackgroundLoad completes pending loads. ScheduleForLoad queues a model for loading, and cLoadingModel::JobCallback is the background job step. ModelIsResidentInMemory reports whether a model's resources are present.
- What a mod could do: React to a model becoming ready (apply a material, start an animation) instead of polling, and check residency before using a model handle.
- Luau API it suggests: `ribosome.on('model.loaded', fn) or game.models.whenLoaded(h, fn); game.models.isResident(modelKey)`
- Value / difficulty: low / medium. Access: hook, call, event.
- Data: Load queue entries keyed by resource chain; callback pointer and user data.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Stall functions block the calling thread, so a script must not call them from the frame loop. The load queue is shared with other systems. Not tried in game. Review: Names only; the load callback is internal.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cModelWorld::CallOnLoad` | 0x007445b0 | 0x00744630 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:3426 |
| `SP::cModelWorld::StallUntilLoaded` | 0x00744760 | 0x007447e0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3523 |
| `SP::cModelWorld::FinishBackgroundLoad` | 0x00751560 | 0x007515d0 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:7921 |
| `SP::cModelWorld::ScheduleForLoad` | 0x0074c910 | 0x0074c980 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:6766 |
| `SP::cModelWorld::cLoadingModel::JobCallback` | 0x0074cad0 | 0x0074cb40 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:6821 |
| `SP::cModelWorld::ModelIsResidentInMemory` | 0x0074c670 | 0x0074c6e0 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:6712 |

**Read and replace model materials and region materials**

- What the game does: The model world gets and sets material info by region (GetMaterialInfo, SetMaterialInfo), and the instance can set a tagged region material (SetRegionMaterialInfo) and return a region's material info. ReplaceMaterial rebuilds a model slot value. MakeMaterialInfo builds the material list for an instance from its property list (variant from property 0x4c6ba3c).
- What a mod could do: Give a building a different skin or a creature a recolored material, by region, at runtime.
- Luau API it suggests: `game.model(h).setMaterial(region, matKey); game.model(h).material(region)`
- Value / difficulty: medium / hard. Access: call, write-field.
- Data: Property ids 0x4c6ba3c (variant int, read by MakeMaterialInfo). Region index int; material info object pointer.
- Trust: Verified in code: the reviewer read the cited source. Offsets +0x9c and +0xd8 come from the function bodies, not the headers. Materials are reference counted, so setting one needs correct handling. Needs a model handle and material object that Ribosome scripts cannot make yet. Not tried in game. Review: Read GetMaterialInfo, SetMaterialInfo, SetRegionMaterialInfo. Confirmed: GetMaterialInfo(model, region) returns field +0xd8 for region < 0, otherwise asks the first instance slot; SetMaterialInfo sets +0xd8 for idx < 0 or sets it on up to 4 instance slots. SetRegionMaterialInfo matches a tag against shader data 0x20f of each loaded model and replaces the matching reference. Offsets (+0x9c slots, +0xd8) are from the function bodies. Material objects are interlocked refcounted. Lowered to medium: needs a model handle and material objects that scripts cannot construct yet.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cModelWorld::GetMaterialInfo` | 0x00744ba0 | 0x00744c20 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3731 |
| `SP::cModelWorld::SetMaterialInfo` | 0x00746250 | 0x007462c0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:4497 |
| `SP::cModelInstanceRetail::SetRegionMaterialInfo` | 0x00743150 | 0x007431d0 | exact | src/game/SPEngine/SPGraphicsModelInstance.cpp:4286 |
| `SP::MakeMaterialInfo` | 0x00430450 | 0x00430920 | equivalent | src/game/SPEngine/SPGraphicsModelUtilities.cpp:1531 |
| `SP::ReplaceMaterial` | 0x00756280 | 0x00756300 | equivalent | src/game/SPEngine/SPGraphicsModelUtilities.cpp:2329 |

**Occluders, world bounds and culling settings**

- What the game does: The model world has occluders stored in a heap (AddOccluder, UpdateOccluder, RemoveOccluder) with position and radius, and it sets world bounds. Culling uses a horizon factor and a LOD setting, and the highlight curve has segments and ranges. SetLOD forces a level of detail on a model. These affect what is drawn and how cheaply.
- What a mod could do: Hide a model behind a wall using an occluder, force a low LOD on far models for performance, or set world bounds for a custom map.
- Luau API it suggests: `game.models.addOccluder(pos, r) -> id; game.models.setLOD(h, n); game.render.setHorizonCull(f)`
- Value / difficulty: low / medium. Access: call, write-field.
- Data: Occluder records (position, radius, index); world bounds pair plus two floats; horizon factor float.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. AddOccluder's source line is not in the batch TSV. Occluders can hide things the player expects to see if placed carelessly. Not tried in game. Review: Names only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cModelWorld::UpdateOccluder` | 0x00746b40 | 0x00746bb0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:4780 |
| `SP::cModelWorld::AddOccluder` | 0x00750780 | 0x007507f0 | equivalent | - |
| `SP::cModelWorld::RemoveOccluder` | 0x0074a8c0 | 0x0074a930 | exact | match/slices/s0074a8c0/s0074a8c0.cpp |
| `SP::cModelWorld::SetWorldBounds` | 0x007469b0 | 0x00746a20 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:4751 |
| `SP::cModelWorld::SetLOD` | 0x00744c70 | 0x00744cf0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3770 |
| `SP::cModelWorld::GetNumLODs` | 0x00744c30 | 0x00744cb0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3754 |
| `SP::cModelWorld::SetHorizonCullFactor` | 0x00743ae0 | 0x00743b60 | exact | match/synth/thiscall_float_setter_sse.cpp |

**Property-driven model setup and updates**

- What the game does: UpdateFromPropList and ModelPropUpdateJob::UpdateProps re-read a model's property list and apply it to the live model. ApplyModelFlags and CopyModelProps6 apply flags and copy property values. Properties read here include model keys (0xf9efbb, 0xf9efc0, 0xf9efc1, 0xf9efba), a radius (0xf9efb9), float and int arrays (0x2e33a81, 0x60cbbef, 0x61b99cd, 0x61b99ce, 0x61b99cf) and a key (0x452027c). Changing a property list and calling the update reshapes a live model.
- What a mod could do: Edit a creature's or building's property list (through the existing property system) and push it to the live model, for example to change a collision radius or a material set.
- Luau API it suggests: `game.models.refreshProps(h)`
- Value / difficulty: low / medium. Access: write-field, call, tuning.
- Data: Property ids listed in description; model flags as uint8 passed to ApplyModelFlags.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. The property ids are hex constants; their names are not in this batch, so a mod would need to find the names separately. Not tried in game. Review: Names only; property ids unnamed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cModelWorld::UpdateFromPropList` | 0x0074b760 | 0x0074b7d0 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:6502 |
| `ModelPropUpdateJob::UpdateProps` | 0x00754ca0 | 0x00754d00 | exact | src/game/SPEngine/SPGraphicsModelUtilities.cpp:2086 |
| `ApplyModelFlags` | 0x00753dc0 | 0x00753e20 | exact | src/game/SPEngine/SPGraphicsModelUtilities.cpp:1667 |
| `CopyModelProps6` | 0x00753e00 | 0x00753e60 | equivalent | src/game/SPEngine/SPGraphicsModelUtilities.cpp:1680 |

**Create, register and spawn model instances at runtime**

- What the game does: RegisterModelResource registers a model under a key (instance id, type 0xe6bce5, group) and creates a property list for it. CreateModelInstance(instanceId, groupId, outInstance, flags) builds a model instance for the key, trying type 0xe6bce5 first and then 0x2f4e681b. CreateModel on the model world creates a world model with flags. The result is a visual model, not a game object.
- What a mod could do: Show a decorative model by key (a prop or marker) from a script. It does not spawn a creature or building.
- Luau API it suggests: `game.models.spawn(modelKey, {flags=...}) -> handle; game.models.unregister(modelKey)`
- Value / difficulty: medium / hard. Access: call.
- Data: Resource key: instance id, type 0xe6bce5 (set in RegisterModel), group. Model flags as a uint32 passed to CreateModel.
- Trust: Verified in code: the reviewer read the cited source. Ownership and lifetime of the instance are not in this batch, so a model created without an owner may leak or not draw. Not tried in game. Review: Read RegisterModelResource and CreateModelInstance. Correction: they make a visual model instance only; it is not a game object (no creature, no physics), so this does not add a creature to the world. RegisterModelResource builds key (instance=id, type 0xe6bce5, group=second argument), needs the property list 0xf5895eae/0x44a7f6af from the property manager, and sets property 0xf9efbb. CreateModelInstance tries type 0xe6bce5 then falls back to 0x2f4e681b. Rated medium: mostly decoration.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::RegisterModel` | 0x00754310 | 0x00754370 | exact | src/game/SPEngine/SPGraphicsModelUtilities.cpp:1850 |
| `SP::CreateModelInstance` | 0x00754ba0 | 0x00754c00 | exact | src/game/SPEngine/SPGraphicsModelUtilities.cpp:2002 |
| `SP::CreateModelInstance` | 0x00754960 | 0x007549c0 | equivalent | src/game/SPEngine/SPGraphicsModelUtilities.cpp:1970 |
| `SP::cModelWorld::CreateModel` | 0x0074d4b0 | 0x0074d520 | equivalent | src/game/SPEngine/SPGraphicsModelManager.cpp:7005 |
| `UnregisterModelById` | 0x00754620 | 0x00754680 | equivalent | src/game/SPEngine/SPGraphicsModelUtilities.cpp:1912 |
| `cCreateModelInstanceJob::CreateJob` | 0x00754770 | 0x007547d0 | equivalent | src/game/SPEngine/SPGraphicsModelUtilities.cpp:1937 |

**Split-model kernels (plane, sphere, cylinder) and splitter controller commands**

- What the game does: Split models are described by a kernel: a plane (offset, normal), a sphere (origin, radius) or a cylinder (radius, direction), each with a variation copy. The kernel type command sets which one, and offset, radius, normal, origin and direction commands set its values. The splitter controller effect command builds a map description when a block ends and installs it with the effects parser.
- What a mod could do: Define how a model breaks or splits along a plane, sphere or cylinder, and tune the kernel values from script.
- Luau API it suggests: `effects.split.define(name, { type = 'sphere', origin = ..., radius = ... })`
- Value / difficulty: low / hard. Access: tuning, write-field.
- Data: Kernel type enum kSplitModelKernelTypeCommands with plane (type 0), sphere and cylinder. Command keys: 'ArgScript/SplitModelKernelType', 'Offset', 'Radius', 'Normal', 'Direction', 'Origin', 'SplitControllerEffect', 'GroupSplitController'. Error text: 'Type already specified.', 'Unknown split model kernel type.'.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Read from code only. Kernel values are stored with a random variation copy; what the variation means at runtime is not confirmed. Review: Names only; split kernels are effect-file commands.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `'anonymous namespace'::cSplitModelKernelTypeCommand::Execute` | 0x007e0a00 | 0x007e0ad0 | exact | src/game/SPEngine/SPAppSplitModelDescription.cpp:570 |
| `'anonymous namespace'::cSplitModelKernelOffsetCommand::Execute` | 0x007e0a60 | 0x007e0b30 | exact | src/game/SPEngine/SPAppSplitModelDescription.cpp:580 |
| `'anonymous namespace'::cSplitControllerEffectCommand::OnEndBlock` | 0x007e01a0 | 0x007e0270 | exact | src/game/SPEngine/SPAppSplitModelDescription.cpp:336 |
| `'anonymous namespace'::SplitControllerAddCommands` | 0x007e0850 | 0x007e0920 | equivalent | src/game/SPEngine/SPAppSplitModelDescription.cpp:525 |

**Filtered spatial object sets**

- What the game does: SpatialObjectSet (match slice s00b38190) walks an intrusive list and counts keys into a map. FilterOwner::FUN_00b382a0 and FUN_00b38420 filter model-world objects into an output vector of ref-counted handles, with a flag and an optional predicate, and a 16-slot inline buffer in the second. SortCmp compares by set membership, then by value.
- What a mod could do: Collect all objects that match a predicate (for example all creatures in a radius) in one call.
- Luau API it suggests: `game.objectsWithin(pos, radius, predicate)`
- Value / difficulty: low / medium. Access: call.
- Data: Intrusive list at this+0x2c; map eastl::map<unsigned,unsigned>.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Predicate argument meaning unknown. Not tried in game. Review: Names only; the predicate argument is unknown.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SpatialObjectSet::FUN_00b38190` | 0x00b38190 | 0x00b382a0 | exact | match/slices/s00b38190/s00b38190.cpp |
| `SpatialObjectSet::FUN_00b38d00` | 0x00b38d00 | 0x00b38e10 | exact | match/slices/s00b38190/s00b38190.cpp |
| `FilterOwner::FUN_00b382a0 (model-world filter)` | 0x00b382a0 | 0x00b383b0 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:1788 |
| `FilterOwner::FUN_00b38420 (filter with inline buffer)` | 0x00b38420 | 0x00b38530 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:1845 |

**Embed live 3D models in UI windows and fit the camera to them**

- What the game does: cSPUILayeredObject holds a list of models (AddModel, RemoveModel, RemoveAllModels) and renders them into a window through a layer. get_camera_location_and_zoom computes a camera position and zoom that fit the bounds of the visible models. The layer manager creates layer objects (CreateObject) and the models-and-effects renderer exposes the model world (GetModelWorld). RenderBegin prepares a frame.
- What a mod could do: Show a creature or building preview in a mod's panel; frame a model automatically.
- Luau API it suggests: `ui.modelView(window, creatureOrBuilding, {fit=true})`
- Value / difficulty: low / hard. Access: call, read-field, write-field.
- Data: Model flags bits 0 and 15 decide whether a model counts for camera fitting; bounds come from the model world.
- Trust: Checked by name only: the reviewer matched function names and signatures but did not read the bodies. Static reading only. The flag meanings are inferred. Model lifetime and ownership rules are not traced. Not run in game. Review: Names only; fitting camera computed from bounds.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSPUILayeredObject::AddModel` | 0x0080fc50 | 0x0080fcf0 | exact | src/game/Spui/SPUILayers.cpp:1504 |
| `cSPUILayeredObject::RemoveModel` | 0x0080e980 | 0x0080ea20 | exact | src/game/Spui/SPUILayers.cpp:1016 |
| `cSPUILayeredObject::RemoveAllModels` | 0x0080ea50 | 0x0080eaf0 | exact | src/game/Spui/SPUILayers.cpp:1043 |
| `cSPUILayeredObject::SetRenderModel` | 0x0080d7c0 | 0x0080d860 | exact | src/game/Spui/SmallFunctions.cpp:425 |
| `cSPUILayeredObject::SetWindow` | 0x0080dda0 | 0x0080de40 | exact | src/game/Spui/SPUILayers.cpp:690 |
| `cSPUILayeredObject::get_camera_location_and_zoom` | 0x0080dfe0 | 0x0080e080 | equivalent | src/game/Spui/SPUILayers.cpp:779 |
| `cSPUILayeredObject::RenderBegin` | 0x0080e270 | 0x0080e310 | equivalent | src/game/Spui/SPUILayers.cpp:835 |
| `cSPUIModelsAndEffectsRenderer::GetModelWorld` | 0x0080db70 | 0x0080dc10 | exact | src/game/Spui/SPUILayers.cpp:603 |
| `cSPUILayerManager::CreateObject` | 0x0080f730 | 0x0080f7d0 | equivalent | src/game/Spui/SPUILayers.cpp:1335 |

### Online services

The Pollen and Pollinator online code. The original servers are gone, so most of this is only useful for redirecting or switching it off.

**Offline play switch and login dialog flow**

- What the game does: SetPlayOffline records the offline choice, clears the stored password, and posts message 0x5ff8006 when offline. SetOfflineUserID sets the user to a fixed offline ID (-2) and a hash of the screen name. The login and connecting dialogs post their end and visibility messages (0x4fd2bd3, 0x5c5594a, 0x44db12e with the connected flag). Shutdown removes three handlers from the message server.
- What a mod could do: Mainly useful to know: a mod could force offline mode, watch the login result, or skip the login dialog. Unlikely to be important if the online services are gone.
- Luau API it suggests: `ribosome.on('auth.result', fn)`
- Value / difficulty: low / easy. Access: message, call, write-field.
- Data: Messages: 0x5ff8006 (offline set), 0x4fd2bd3 (login dialog end), 0x5c5594a (login dialog hidden), 0x44db12e (connected flag), 0x5b85ff5 (posted on success path). Login prefs name 'login'. Offline user ID -2.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. The online service may not be running, so this may only matter for offline play. Message meanings are inferred from their posts. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::Pollen::cAuthManager::SetPlayOffline` | 0x00607290 | 0x006072d0 | exact | src/game/SPEditors/SPAuthentication.cpp:1914 |
| `SP::Pollen::cAuthManager::SetOfflineUserID` | 0x006072d0 | 0x00607310 | exact | src/game/SPEditors/SPAuthentication.cpp:1927 |
| `SP::Pollen::cAuthManager::EndLoginDialog` | 0x00606d80 | 0x00606df0 | exact | src/game/SPEditors/SPAuthentication.cpp:1790 |
| `SP::Pollen::cAuthManager::SetLoginDialogVisible` | 0x00606de0 | 0x00606e50 | exact | src/game/SPEditors/SPAuthentication.cpp:1802 |
| `SP::Pollen::'anonymous namespace'::cConnectingDialog::end_dialog` | 0x00606f80 | 0x00606ff0 | exact | src/game/SPEditors/SPAuthentication.cpp:1855 |
| `SP::Pollen::'anonymous namespace'::cOfflineConfirmationDialog::Init` | 0x00607050 | 0x006070b0 | exact | src/game/SPEditors/SPAuthentication.cpp:1867 |
| `SP::Pollen::cAuthManager::Shutdown` | 0x00607190 | 0x006071d0 | exact | src/game/SPEditors/SPAuthentication.cpp:1895 |

**Pollen service URL table: read and redirect online endpoints**

- What the game does: The Pollen URL table has two maps: type keys (0x5384c3f, 0x53dd8c2, 0x55bdfd6, 0x55e9027) map to a host string taken from four globals and cleaned by SanitizeURL; store keys map to a full URL. InitURLs fills the table at startup with RegisterURL (https) and RegisterInsecureURL (http) calls such as /pollinator/handshake, /pollinator/atom/creatureMatch, randomAsset, subscribe, userAssets, /pollinator/telemetry, /pollinator/public-interface/login, AssetUploadServlet, /community/assetBrowser/home, createSporecast, /community/auth/registerNew. GetURL looks up a store key and formats the stored URL. Requests do not hardcode URLs; each looks up a hashed key here.
- What a mod could do: Point the game at a different server (for example a private mirror), or read which endpoints are used. Add a custom host for a mod's own service.
- Luau API it suggests: `online.url(key) ; online.setHost(host) ; online.onRequest(fn)`
- Value / difficulty: high / medium. Access: hook, call, read-field.
- Data: Endpoints: /pollinator/atom/creatureMatch, /pollinator/atom/randomAsset, /pollinator/atom/subscribe, /pollinator/atom/userAssets, /pollinator/telemetry, /pollinator/event/upload, /pollinator/public-interface/login, /community/assetBrowser/home, /community/auth/registerNew, /community/assetBrowser/rate. Key IDs (for example 0x5384c3f, 0x53dd8c2) and host strings come from globals gURL1520cf4 onward.
- Trust: Verified in code: the reviewer read the cited source. Key to meaning mapping is inferred from the path strings. Host globals are filled elsewhere. 00621540 is SanitizeURL, not a register call. Redirecting traffic needs the server side to exist. Not tested in game. Review: Read GetURL, SanitizeURL (00621540), RegisterURL, RegisterInsecureURL and InitURLs. Corrections: 00621540 is SanitizeURL (the TSV called it RegisterHost); it trims a host string. The data model: map A (type key to host: 0x5384c3f, 0x53dd8c2, 0x55bdfd6, 0x55e9027, hosts from four globals gURL1520cf4..d00) and map B (store key to full URL string). RegisterURL builds https://host/path, RegisterInsecureURL http://host/path; GetURL formats the stored string through gURLFormat. Endpoints listed (creatureMatch, randomAsset, subscribe, userAssets, telemetry, assetBrowser/home, registerNew, createSporecast, login, AssetUploadServlet) confirmed in InitURLs. Merged the separate Pollen URL table finding. Kept high: the Spore servers are gone, so redirecting these hosts is the one way to bring Sporepedia online features back.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::Pollen::GetURL` | 0x006214c0 | 0x006214f0 | exact | src/game/SPEditors/SPURL.cpp:166 |
| `SP::Pollen::RegisterHost` | 0x00621540 | 0x00621570 | equivalent | src/game/SPEditors/SPURL.cpp:178 |
| `SP::Pollen::RegisterURL` | 0x006216b0 | 0x006216e0 | exact | src/game/SPEditors/SPURL.cpp:211 |
| `SP::Pollen::RegisterInsecureURL` | 0x00621770 | 0x006217a0 | exact | src/game/SPEditors/SPURL.cpp:229 |
| `SP::Pollen::InitURLs` | 0x00621830 | 0x00621860 | exact | src/game/SPEditors/SPURL.cpp:247 |
| `SP::Pollen::cTelemetryUploadTransaction::TypeID` | 0x006166a0 | 0x006169b0 | exact | match/synth/return_const.cpp |
| `SP::Pollen::cSnapshotUploadTransaction::TypeID` | 0x00617f00 | 0x00618120 | exact | match/synth/return_const.cpp |
| `SP::Pollen::cYouTubeAuthenticationTransaction::TypeID` | 0x006181b0 | 0x006183d0 | exact | match/synth/return_const.cpp |
| `SP::Pollen::cYouTubeVideoURLTransaction::TypeID` | 0x006184b0 | 0x006186d0 | exact | match/synth/return_const.cpp |

**Pollinator enable state and shutdown signal**

- What the game does: SetEnabledState switches the Pollinator on or off from three state codes: 0x4c4d2c3 turns it on, 0x4c4d2cd turns it off, 0x4c4d2df turns it on and marks shutdown in progress; any other value turns it off. Going from off to on sends message 0x3743e04. The second cited function, 00610f30, is an empty body in the source.
- What a mod could do: Detect when the online sharing layer goes on or off, or switch it off from a mod that wants an offline mode.
- Luau API it suggests: `ribosome.pollinator.setEnabled(false); ribosome.on('pollinator.enabled', fn)`
- Value / difficulty: low / easy. Access: call, event.
- Data: State codes 0x4c4d2c3, 0x4c4d2cd, 0x4c4d2df. Message 0x3743e04 (enabled).
- Trust: Verified in code: the reviewer read the cited source. Pollen service is probably unreachable, so this is useful mainly to stop network calls. 00610f30 does nothing in the source. Not tried in game. Review: Read SetEnabledState. Confirmed the three state codes and that turning on from off sends message 0x3743e04. Correction: the cited second function 00610f30 has an empty body, so the claim that shutdown flushes the transaction queue is not supported by this source.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cPollinator::SetEnabledState` | 0x0060cec0 | 0x0060d1e0 | exact | src/game/SPEditors/SPPollinator.cpp:1863 |
| `SP::cPollinator::Shutdown` | 0x00610f30 | 0x00611250 | exact | src/game/SPEditors/SPPollinator.cpp:2670 |

**Online login flag and online tab**

- What the game does: The online tab shows a login checkbox. SaveOnlineSettings writes the login-enabled flag from the window state to the audio/online preferences object, and the online tab init reads it back.
- What a mod could do: Turn the online login flag on or off from a script, for example to run offline.
- Luau API it suggests: `online.setLoginEnabled(false)`
- Value / difficulty: low / easy. Access: read-field, write-field.
- Data: Config ID 0x5de7b4a (online login flag). Preference calls SetLoginEnabled and GetLoginEnabled.
- Trust: Verified in code: the reviewer read the cited source. Window id and state bit come from the body. The effect of the flag is inferred from the method names. Not tested in game. Review: Read SaveOnlineSettings and InitUIState. Confirmed the checkbox (window 0x43b6428, state bit 4) writes prefs->SetLoginEnabled and Save; it also posts message 0x5de7b4a when the YouTube login config changes. Low value: only a preference.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cSPUISettings::SaveOnlineSettings` | 0x005ff850 | 0x005ff8f0 | exact | src/game/SPEditors/SPUISettings.cpp:2278 |
| `SP::cOnlineTab::InitUIState` | 0x00602940 | 0x006029e0 | exact | src/game/SPEditors/SPUISettings.cpp:2834 |
| `SP::cOnlineTab::Init` | 0x00603780 | 0x00603820 | exact | src/game/SPEditors/SPUISettings.cpp:3137 |
| `SP::cOnlineTab::DoMessageTab` | 0x006026f0 | 0x00602790 | exact | src/game/SPEditors/SPUISettings.cpp:2761 |

**Multipart upload builder for Pollinator (creation uploads)**

- What the game does: HTTPMultipartRelatedPostBodyStream builds the multipart body used to upload creations: it adds form fields, XML, video and text segments, a boundary, and finalises the body. Pollinator-owned memory is used for the buffers.
- What a mod could do: Read or change the fields of an upload before it is sent (for example add tags or metadata), or read the payload for a mod's own sharing tool.
- Luau API it suggests: `ribosome.on('upload.form', fn) with fields`
- Value / difficulty: medium / hard. Access: hook, call.
- Data: Pollinator allocator tag; boundary string; content types and transfer encodings.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Uploads can carry personal data; any exposure should be opt-in and read-only by default. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Internet::HTTPMultipartRelatedPostBodyStream::AddFormData` | 0x0060c1b0 | 0x0060c4d0 | exact | src/game/SPEditors/SPHTTPPostBodyStream.cpp:527 |
| `EA::Internet::HTTPMultipartRelatedPostBodyStream::AddFormDataXML` | 0x0060c290 | 0x0060c5b0 | exact | src/game/SPEditors/SPHTTPPostBodyStream.cpp:554 |
| `EA::Internet::HTTPMultipartRelatedPostBodyStream::AddFormData` | 0x0060c780 | 0x0060caa0 | exact | src/game/SPEditors/SPHTTPPostBodyStream.cpp:678 |
| `EA::Internet::HTTPMultipartRelatedPostBodyStream::AddFormDataVideo` | 0x0060c9c0 | 0x0060cce0 | equivalent | src/game/SPEditors/SPHTTPPostBodyStream.cpp:736 |
| `EA::Internet::HTTPMultipartRelatedPostBodyStream::Finalize` | 0x0060c160 | 0x0060c480 | exact | src/game/SPEditors/SPHTTPPostBodyStream.cpp:510 |
| `HTTPMultipartRelatedPostBodyStream::CommitTextSegment` | 0x0060cb90 | 0x0060ceb0 | exact | src/game/SPEditors/SPHTTPPostBodyStream.cpp:786 |

**Pollinator asset directory string building and the telemetry accessor**

- What the game does: SPPollinatorAssetDirectory builds a joined string list (with a separator) and removes entries from its list. The SP::Telemetry accessor returns the pollinator object, which the batch names Telemetry.
- What a mod could do: Read the list of pollinator assets. The telemetry accessor is the entry point for the telemetry system.
- Luau API it suggests: `game.telemetry() (read-only; do not send data without review)`
- Value / difficulty: low / medium. Access: read-field, call.
- Data: Separator string literal at g_013f027c.
- Trust: Not verified: the review did not open the source, and the text comes from function names and signatures. Read from code only. The dev names 'Pollinator' and 'Telemetry' are unverified. What the telemetry sends is not in this batch.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `D_00550cf0::FUN_00550cf0 (pollinator asset list join)` | 0x00550cf0 | 0x00550cf0 | exact | src/game/SPBake/_at_00550cf0.cpp:21 |
| `D_00552c20::FUN_00552c20 (pollinator asset list remove)` | 0x00552c20 | 0x00552c20 | exact | src/game/SPBake/_at_00552c20.cpp:19 |
| `SP::Telemetry` | 0x0067cb30 | 0x0067caf0 | exact | src/game/SPEngine/SPAccessor.cpp:337 |

### Not useful for mods

These items were read and dropped or merged. Most are internal helpers, online-service code for servers that no longer exist, or duplicates.

- Asset metadata: set and read server ID and parent: Duplicate of the asset key/server ID finding; merged into it.
- Verb tray collection setup: Internal tray setup, nothing to script.
- Minimum height for legless creatures: Setter writes one float at a placeholder-struct offset (72); no reader of the field exists in the decompile, so nothing observable for a modder.
- Skin-paint render helpers: placeholder textures and color conversion: Internal render helpers, no mod-facing behaviour.
- Pollinator flood stress test: Debug stress test for the dead online Pollinator service.
- Ball connector handle init: Internal handle initialiser, nothing to script.
- Handle deform weight setter: One-field setter on an editor handle; no consumer shown.
- Use bounds when deleting a part: Same function (004adb60) as the editor model display flags finding; merged into it.
- Havok error reporting disabled for three error IDs: Disables Havok error reporting only; nothing a script could use.
- Hardcoded AES key and encrypt/decrypt helpers: Online-service encryption helpers for the dead Pollinator server; no modding use.
- Editor metadata file read and write: WriteEditorInfo has an empty body and ReadEditorInfo only builds a path; no usable sidecar format shown.
- Turret usage check and unused palette helpers: Unused/palette helpers, no mod-facing behaviour.
- Name generator digit and length limits: Same function (SPNameGenerator::Init, 005ec7c0) as the random name generator finding; merged into it.
- Palette cursor: Palette cursor iterator, internal.
- Buffered stream to a COM target: Buffered stream wrapper; nothing a mod script can use.
- Editor recorder event: Recorder event with no modding use.
- Shopping time and day-of-week strings: Day-of-week/time strings; judged from names only, nothing a modder would want.
- Economy setter is an empty stub: Empty stub; does nothing.
- Pollen notify helper: Notify helper with no clear modding use.
- Conversation object factory (name only): Name-only factory with no behaviour a mod can use.
- Debug and cheat utilities in the batch: Its only function (00e4bf30 DebugNameFromSPID) is merged into the SPID hashing finding.
- Stress-test the OTDB with random queries: Duplicate of the OTDB read finding (0055aac0 is already in 'Read an asset's parameters').
- Movie and photo submode destructors and leftover stubs: Destructors and leftover stubs; no modding use.
- Civ and tribe state-to-icon mapping: Civ/tribe state to icon mapping; judged from names only, low use.
- Swatch manager setup: swatch camera, animation world and grab cursors: Swatch camera/cursor setup; judged from names only, low use.
- Species and paint key tables in the editor (kept for reference): Tables kept for reference only; superseded by the ReadKeys path.
- YouTube upload button layout (row points at wrong file): Row points at the wrong file and is only UI layout.
- Editor resource helpers and analysis vector: Low value, hard, vague helper list.
- Editor page shutdown: Page shutdown; no modding use.
- Editor state flag transition: Only a 1->2 state flip with unknown meaning; nothing a modder can use.
- Editor tool enable and disable: Tool names and ids not identified, so there is no usable tool to toggle; name-only guess.
- Effects model loading and background update: Completion signal inferred from a return value; no usable hook.
- Effects pre-pass and post-pass toggles from properties: Property hashes unresolved and effect unknown; nothing a modder can use as described.
- Texture particle sets by material and image: Layout of the set description only partly known; no usable call.
- Model region jobs and mesh data: Internal job functions; no completion event found.
- Color picker palette set and get: Color math not read; no clear use beyond what the color picker UI already does.
- Runtime model builder flags: Flag meanings unknown; nothing usable.
- Add and remove assets from a feed: Online feed list code; unclear if any effect is local. Pollen service is offline.
- Paging and status text in the feed editor: Feed editor paging UI for the offline online service.
- Bake a game model and generate collision for it: Build-time baking pipeline; running at runtime is impractical and one function has no source.
- Feedback listener table and listener removal: Feedback event keys unknown; nothing usable.
- Split controller effect: copy state from a message and start split instances: Message numbering local to one effect; no usable hook.
- Asset upload to the Pollen (Sporepedia) service: Upload format of an offline service; historical only.
- Feed edit, subscribe and unsubscribe: Offline feed service; partial request bodies.
- Feed loading, feed events and asset requests: Offline feed service; message 0x3d1cd0b is the only event and it needs the service.
- Pollen service URL table and queue type IDs: Merged into the Pollen service URL table finding.
- Postcard email request (send a photo to a friend): Postcard email service is offline.
- Telemetry, handshake and user lookup transactions (stubs): Stubs that send nothing; no modder use.
- YouTube auth and upload transactions: YouTube ClientLogin is dead; stubs; no use.
- Pollination request path and transaction results: CancelTransactions in the source is a loop that does nothing, so the claimed behaviour is not supported; service offline.
- Pollinator feeds: create, update, delete, subscribe and unsubscribe: Offline feed service.
- Pollinator server response parsing and GetTypeFromName: Offline response parser; the type name list was not read.
- YouTube upload and URL transactions: YouTube share is gone; no hook identified.
- Feed description and XML helpers (shared with Atom parser): Plumbing for the Atom parser; not a gameplay hook.
- Handshake XML feed parser (subscriptions, my feeds, author info): Offline handshake parser.
- Feed load and pump: Bodies not read; offline feed pump.
- Feed poll request dispatch: Offline feed polling; unconfirmed.
- Feed poller initialisation: Only an initialiser was read.
- Model instance set update and draw: Only entry points read; no usable behaviour.
- Split-model instance lists: What a split instance is for gameplay is unknown; finding itself says of little use.
- Register skin models for the editor: Staged job with no known caller from script; no usable hook.
- Pollinator and skin-paint accessor shells: Self-described field-access shells; nothing to use.
- Feed lists and asset thumbnails: UI plumbing; caller and effect unconfirmed.
- Sporeguide availability check and launch: Gate conditions are offset guesses.
- Asset card click, hover and telemetry: Telemetry helpers; partly reconstructed; no usable hook.
- Asset panel message handler and layer keys: Most message types unnamed; vague.
- Store URL for missing expansion-pack parts: Merged into the unknown parts and paints finding.
- Feed item selection and subscriber counts: Subscriber counts come from the offline service.
- Feed item sources and header text by kind: Mostly offline telemetry-backed lists.
- Creator feed subscription and creator id messages: Creator feed messages need the offline service.
- Asset comments panel: Depends on the online service; little mod use.
- Sporecast link and subscription messages in the web panel: Depends on the online service.
- Hash grid slot lookup for paint evaluation: Internal hash grid; the finding says it is not useful to mods.
- Ambient occlusion and splatter bakes for thumbnails: Rendering bake internals; no usable behaviour.
- Palette item selection and drag-out hooks: UI-only; finding itself says low use.
- Auto-framing for thumbnails: Merged into finding 91 (Thumbnail and photo capture entry points).


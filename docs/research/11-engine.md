## Engine: rendering, effects and physics

This part of the game covers the Swarm effects system (particles, light and decal effects, effect worlds), the lighting and shadow managers, textures and render targets, the renderer's layers and frame loop, and the Gonzago physics layer (impulses, collision flags, ray and sweep queries). Most of it is data-driven: effects, lighting states and shadow settings come from script files and property lists that a mod can ship without code. The code-level opportunities are starting and steering effect instances, adding point lights, switching the lighting state by message, applying physics impulses and casting rays. Almost all of these need an engine object pointer (an effect, a lighting world, the physics instance) that Ribosome does not yet hold, and the reviewed findings are mostly name-checked, not tested in the game.

Source: 62 reviewed findings. Verification level is stated per capability: 'code' means the reviewer read the function bodies, 'name-only' means judged from names and signatures, 'unchecked' means not opened. No capability in this chapter is marked as already offered by Ribosome: api.md lists no effects, lighting, texture, rendering or physics functions, and its only frame-related entry is `task.wait`, which pauses until the next frame. The combat hit events, objects and positions already in Ribosome are separate and are the natural triggers for several capabilities below.

### Best first

- Physics impulse (`ApplyImpulse`, 0x00b452f0): knockback and launching, read and verified in code, and it pairs directly with Ribosome's combat hit events.
- Effect instance control (`cVisualEffect` Start, Stop, SetSourceTransform, SetBone, SetIsHidden, SetIsPaused): play, move, attach and pause effects from a script; verified in code, but a way to obtain the instance pointer is needed.
- Effect parameters (`SetFloatParams`, 0x00a840c0): drive an effect's intensity or state from game values such as health; verified in code, type ids come from the effect scripts.
- Effect world state (`cEffectsWorld::SetState`, 0x00a720b0): pause, hide or clear all effects of a world in one call; verified in code and cheap once a world is found.
- Live lighting reload by message 0x00f62def: switch the lighting state at runtime by posting a message with a known payload; verified in code, and Ribosome can already post messages.
- Point lights (`cLightingWorld::AddLight`, 0x0070d850): coloured lights at world positions that can be moved and removed; verified in code, the lighting world pointer is the open question.
- Ray and sphere sweeps (`SweepSphereVsTerrain`, 0x00af7c60): ground height, line of sight and placement; wanted by script authors, but result structs are unverified, so the cost is high.
- Effect start and stop messages (`cGameEffect::Start`, 0x00a980b0): lets a mod react to effects through the message listeners it already has; verified in code, needs effect data that sets the flags.
- Texture hot reload (`cTextureManager::ReloadTexture`, 0x007ab6c0): swap a texture's pixels at runtime; verified in code.
- Creature collision toggle (`DisableCreatureCollisions`, 0x00b45410): scripted pass-through; verified in code, and which mode is active at runtime is not known.

### Running effects: playing, moving and controlling

**Start, stop, pause, hide and move an effect instance**

- What the game does: cVisualEffect is one running effect instance. It can be started and stopped, initialised and released, paused (SetIsPaused), hidden (SetIsHidden), given a rigid transform and a source transform (both only copy the value and set flag 4), and attached to a bone (SetBone, GetBone). PrerollEffect runs an effect ahead to a steady state, and ApplyCursorControl lets a cursor drive it. Start refuses to run for some flag combinations (0x2000 without 0x10, 0x200 without 0x400), starts every component, and sends the notify message (mNotifyMessageID, set with SetNotifyMessage) with the effect pointer if one is set.
- What a mod could do: Start an effect at a point, move it every frame by setting its source transform, attach it to a creature bone, hide or pause it. A mod could set a notify message on an effect to learn when it starts.
- Suggested Luau API: `local fx = game.effects.play('name', pos)`, `fx:setTransform(pos)`, `fx:attachToBone(bone)`, `fx:setPaused(true)`, `fx:stop()`
- Value / difficulty: high value / medium difficulty.
- How far to trust it: Verified in code for Start and the transform setters; SetBone, SetIsHidden and SetIsPaused were not read in detail. The blocker is obtaining a cVisualEffect pointer: creating one goes through cEffectsWorld or the manager, which this finding does not cover. Ten of eleven functions are exact or equivalent matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Swarm::cVisualEffect::Start` | 0x00a82700 | 0x00a82660 | equivalent | src/game/Swarm/VisualEffect.cpp:774 |
| `EA::Swarm::cVisualEffect::Stop` | 0x00a82050 | 0x00a81fb0 | exact | src/game/Swarm/VisualEffect.cpp:500 |
| `EA::Swarm::cVisualEffect::Init` | 0x00a81e50 | 0x00a81db0 | equivalent | src/game/Swarm/VisualEffect.cpp:432 |
| `EA::Swarm::cVisualEffect::SetBone` | 0x00a82130 | 0x00a82090 | exact | src/game/Swarm/VisualEffect.cpp:533 |
| `EA::Swarm::cVisualEffect::SetRigidTransform` | 0x00a82830 | 0x00a82790 | exact | src/game/Swarm/VisualEffect.cpp:817 |
| `EA::Swarm::cVisualEffect::SetSourceTransform` | 0x00a82850 | 0x00a827b0 | exact | src/game/Swarm/VisualEffect.cpp:824 |
| `EA::Swarm::cVisualEffect::SetIsHidden` | 0x00a820e0 | 0x00a82040 | exact | src/game/Swarm/VisualEffect.cpp:525 |
| `EA::Swarm::cVisualEffect::SetIsPaused` | 0x00a820c0 | 0x00a82020 | exact | match/synth/flag_setter_bool.cpp |
| `EA::Swarm::cVisualEffect::PrerollEffect` | 0x00a825c0 | 0x00a82520 | equivalent | src/game/Swarm/VisualEffect.cpp:731 |
| `EA::Swarm::cVisualEffect::ApplyCursorControl` | 0x00a82a10 | 0x00a82970 | equivalent | src/game/Swarm/VisualEffect.cpp:886 |
| `EA::Swarm::cVisualEffect::IsRunning` | 0x00a83ee0 | 0x00a83e40 | exact | src/game/Swarm/VisualEffect.cpp:1071 |

**Set float, int and vector parameters on running effects**

- What the game does: cVisualEffect stores parameter values by type id and exposes SetFloatParams(type, data, count), SetIntParams, SetVectorParams and getters, plus SetUnknownParam/GetUnknownParam. Types run from 0 to 0x19, plus 0x101 for LOD scale. The call is dropped if the world is null, description flag bit 7 is set, or count is below 1. Type 0xb drives cursor control and 0x13 sets the LOD distance scale. Each component then receives the same call. SetFloatParams returns whether any component changed. EffectParamsRetail::GetIntParam reads int arrays from the parameter block.
- What a mod could do: Drive a running effect from game state, for example tie a fire effect's strength to a creature's health, or set a state index each frame.
- Suggested Luau API: `fx:setFloatParams(type, {values})`, `fx:setIntParams(type, {values})`, `fx:setVectorParams(type, vec)`
- Value / difficulty: high value / medium difficulty.
- How far to trust it: Verified in code for SetFloatParams (reviewer read VisualEffect.cpp:1080-1125 and corrected the first argument from slot index to type id). What each type id means is not in the files; the effect scripts decide which types an effect reads. Needs the same cVisualEffect pointer as the previous capability.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Swarm::cVisualEffect::SetFloatParams` | 0x00a840c0 | 0x00a84020 | exact | src/game/Swarm/VisualEffect.cpp:1080 |
| `EA::Swarm::cVisualEffect::SetIntParams` | 0x00a84200 | 0x00a84160 | exact | src/game/Swarm/VisualEffect.cpp:1126 |
| `EA::Swarm::cVisualEffect::SetVectorParams` | 0x00a821e0 | 0x00a82140 | exact | src/game/Swarm/VisualEffect.cpp:567 |
| `EA::Swarm::cVisualEffect::GetFloatParams` | 0x00a82260 | 0x00a821c0 | exact | src/game/Swarm/VisualEffect.cpp:590 |
| `EA::Swarm::cVisualEffect::SetUnknownParam` | 0x00a82cc0 | 0x00a82c20 | exact | src/game/Swarm/VisualEffect.cpp:964 |
| `EffectParamsRetail::GetIntParam` | 0x00a826c0 | 0x00a82620 | exact | src/game/Swarm/VisualEffect.cpp:762 |

**Effects worlds with a state machine (running, paused, stopped)**

- What the game does: cEffectsWorld holds the effects of one scene or context. SetState(n) changes its state: 5 deactivates everything (DeactivateAll); 2 releases the effect info of every active effect; 3 deactivates unused effects, then hides and pauses all effects, and leaving state 3 unhides and unpauses them; 1 pauses effects (SetIsPaused(state==1)) without hiding. Other numbers only change mState. The manager creates, finds (GetWorldByName), enumerates and destroys worlds, keyed by a 32-bit id and an optional debug name.
- What a mod could do: Pause all effects in one world (menu open, cutscene) and resume them, stop everything in a world on mode change, or give a mod's own effects a separate world so they can be cleared as a group.
- Suggested Luau API: `game.effects.world('name'):setState('paused')`, `game.effects.world('name'):stopAll()`, `game.effects.createWorld(id, name)`
- Value / difficulty: high value / medium difficulty.
- How far to trust it: Verified in code (reviewer read SetState at EffectsWorld.cpp:1434). The state names in the sketch are proposals; the code uses numbers only, and 'stopped' is a guess. Not tested in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cEffectsWorld::SetState` | 0x00a720b0 | 0x00a72050 | equivalent | src/game/Swarm/EffectsWorld.cpp:1434 |
| `EA::Swarm::cEffectsWorld::CreateInternalEffect` | 0x00a70ec0 | 0x00a70e60 | exact | src/game/Swarm/EffectsWorld.cpp:836 |
| `EA::Swarm::cEffectsWorld::DeactivateUnusedVisualEffects` | 0x00a70a40 | 0x00a709e0 | exact | src/game/Swarm/EffectsWorld.cpp:694 |
| `cEffectsWorld::DeactivateAll` | 0x00a70af0 | 0x00a70a90 | exact | src/game/Swarm/EffectsWorld.cpp:719 |
| `EA::Swarm::cEffectsManager::ResetState` | 0x00a6cba0 | 0x00a6cb40 | exact | src/game/Swarm/EffectsManager.cpp:643 |
| `EA::Swarm::cEffectsManager::CreateWorld` | 0x00a6df30 | 0x00a6ded0 | exact | src/game/Swarm/EffectsManager.cpp:1355 |
| `cEffectsManager::DestroyWorld` | 0x00a6da80 | 0x00a6da20 | equivalent | src/game/Swarm/EffectsManager.cpp:1173 |
| `EA::Swarm::cEffectsManager::GetWorldByName` | 0x00a6d840 | 0x00a6d7e0 | exact | src/game/Swarm/EffectsManager.cpp:1070 |

**Visual effects post game messages on start and stop**

- What the game does: cGameEffect is an effect wrapper that talks to the game's message server. Start() sends up to four messages: 0x0e7a8471 with data1 0 (flag bit 0), 0x0e7a8471 with data1 1 (bit 1), 0x0e7a8473 with data1 2 (bit 2), and the description's own message ID (bit 3). Stop() mirrors this with 0x0e7a8472, 0x0e7a8474 and the description's ID (bit 4). Bits are 0-based; bits 5 to 9 gate data1..data4 and the string in the full payload. Only the description's own message carries the full payload (owner, transform pointer, data1..4, string); the others carry data1 and data2. mLife expires the effect: ApplyEffect adds dt to the age and calls the stop slot when it exceeds life.
- What a mod could do: React when a named effect starts or stops, or register a message ID in an effect script and listen for it to trigger game logic.
- Suggested Luau API: `ribosome.on('effect.started', function(e) ... end)` filtered by message id and data1; `ribosome.effects.onMessage(0x0e7a8471, fn)`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Verified in code for Start, Stop and ApplyEffect. The meaning of the 0x0e7a84xx ids is inferred from their use here, not from a name table. Needs effect data that sets these flags. Whether the messages reach Ribosome's existing message listeners was not checked, and nothing was tested in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Swarm::cGameEffect::Start` | 0x00a980b0 | 0x00a98010 | exact | src/game/Swarm/GameEffect.cpp:338 |
| `EA::Swarm::cGameEffect::Stop` | 0x00a98200 | 0x00a98160 | exact | src/game/Swarm/GameEffect.cpp:396 |
| `EA::Swarm::cGameEffect::ApplyEffect` | 0x00a98050 | 0x00a97fb0 | exact | src/game/Swarm/GameEffect.cpp:322 |
| `cGameEffect::Construct` | 0x00a98340 | 0x00a982a0 | equivalent | src/game/Swarm/GameEffect.cpp:453 |

**Effects manager global settings (wind, sun, gravity point, LOD, app flags)**

- What the game does: cEffectsManager has 32 application flags in a bitmask at manager+0x68 (SetFlag and GetFlag by index below 0x20), SetParams (copies an FXParams block into manager fields), and ICollBase component slots (SetComponent, GetComponent). Global values such as LOD position, sun direction and gravity point strength live in the effects global params, which worlds copy from (EffectsWorld.cpp:399-536). The cheat's windDir option points at the LOD position field, so it writes the LOD position and not a wind vector; no wind setter was found.
- What a mod could do: Toggle application flags that effects check, or set scene-wide sun direction through the global params. A real wind setter does not exist in the code read.
- Suggested Luau API: `game.effects.setFlag(index, bool)`, `game.effects.setSunDirection(vec3)` (the `setWind` name from the finding is not supported by the code)
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Flag mask offset (+0x68) is verified from function bodies. Sun, LOD position and gravity offsets (+0x1c4, +0x18c, +0x1e4) come from the cheat file's stub header, which is known to be unreliable, and must be checked in the game. The meaning of each flag index is not named.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cEffectsManager::SetFlag` | 0x00a6c940 | 0x00a6c8e0 | exact | src/game/Swarm/EffectsManager.cpp:530 |
| `cEffectsManager::GetFlag` | 0x00a6c970 | 0x00a6c910 | exact | src/game/Swarm/EffectsManager.cpp:542 |
| `cEffectsManager::SetParams` | 0x00a6c9b0 | 0x00a6c950 | exact | src/game/Swarm/EffectsManager.cpp:550 |
| `cEffectsManager::SetComponent` | 0x00a6ca90 | 0x00a6ca30 | exact | src/game/Swarm/EffectsManager.cpp:594 |
| `cEffectsManager::GetComponent` | 0x00a6cb10 | 0x00a6cab0 | exact | src/game/Swarm/EffectsManager.cpp:619 |
| `cEffectsManager::AddCollection` | 0x00a6e050 | 0x00a6dff0 | equivalent | src/game/Swarm/EffectsManager.cpp:1407 |
| `cEffectsManager::RemoveCollection` | 0x00a6d3b0 | 0x00a6d350 | exact | src/game/Swarm/EffectsManager.cpp:923 |

**Effects manager frame update and stats**

- What the game does: cEffectsManager::DoUpdate advances every world and effect each frame. GetStatsString builds a one-line summary ('sim %4.1f ms, live:%d, run:%d, cmpts:%d, p_quad:%d/%d p_model:%d/%d p_meta:%d, mdl:%d dcl:%d rib:%d snd:%d'). GetEffectInfo, GetWorldByName, GetEffectParam and HasEffect look things up. FindEffectDescID maps a (type, name) pair to a description id; the top 8 bits are the collection index and the low 24 bits the description component.
- What a mod could do: Show a debug overlay with effect cost, or check whether a named effect exists before playing it.
- Suggested Luau API: `game.effects.stats()`, `game.effects.has(type, name)`, `game.effects.findId(type, name)`
- Value / difficulty: medium value / easy difficulty.
- How far to trust it: Name-only; the reviewer read the names and stats format string, not the bodies. The stats cover the effects system only. No game testing.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Swarm::cEffectsManager::DoUpdate` | 0x00a6d020 | 0x00a6cfc0 | equivalent | src/game/Swarm/EffectsManager.cpp:832 |
| `EA::Swarm::cEffectsManager::GetStatsString` | 0x00a6d640 | 0x00a6d5e0 | exact | src/game/Swarm/EffectsManager.cpp:1010 |
| `EA::Swarm::cEffectsManager::GetEffectInfo` | 0x00a6d730 | 0x00a6d6d0 | exact | src/game/Swarm/EffectsManager.cpp:1028 |
| `EA::Swarm::cEffectsManager::FindEffectDescID` | 0x00a6d7b0 | 0x00a6d750 | equivalent | src/game/Swarm/EffectsManager.cpp:1048 |
| `cEffectsManager::GetEffectParam` | 0x00a6d5a0 | 0x00a6d540 | equivalent | src/game/Swarm/EffectsManager.cpp:988 |
| `cEffectsManager::HasEffect` | 0x00a6d4e0 | 0x00a6d480 | exact | src/game/Swarm/EffectsManager.cpp:967 |

**Swarm effect creation and emitter parameters**

- What the game does: CreateSwarmEffect creates a Swarm effect object, RegisterSwarmVtables switches the vtable registration, SwarmCtrl::Update advances the controller each frame, SwarmEffect::Release and SwarmEffectBase::ClearParticles release effects, SwarmEmitter::SetParameter(command, float array) sets emitter parameters, and RegisterMeshStreamers2 installs mesh streamer callbacks.
- What a mod could do: Create effects from a script, tweak emitter parameters live, stream custom meshes into effects.
- Suggested Luau API: `ribosome.effects.create(kind)`, `ribosome.effects.setEmitterParam(id, cmd, values)`
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Unchecked; read from source only. Emitter command numbers are not mapped to names. Not tried in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `CreateSwarmEffect` | 0x00a96b70 | 0x00a96ad0 | exact | src/game/Swarm/_at_00a90000.cpp:2602 |
| `RegisterSwarmVtables` | 0x00a96bb0 | 0x00a96b10 | exact | src/game/Swarm/_at_00a90000.cpp:2614 |
| `SwarmCtrl::Update` | 0x00a978d0 | 0x00a97830 | equivalent | src/game/Swarm/_at_00a90000.cpp:2670 |
| `SwarmEffect::Release` | 0x00a96c60 | 0x00a96bc0 | exact | src/game/Swarm/_at_00a90000.cpp:2652 |
| `SwarmEffectBase::ClearParticles` | 0x00a96c00 | 0x00a96b60 | exact | src/game/Swarm/_at_00a90000.cpp:2626 |
| `SwarmEmitter::SetParameter` | 0x00a9ca50 | 0x00a9c9a0 | equivalent | src/game/Swarm/_at_00a90000.cpp:3648 |
| `cEmitter::Update` | 0x00a97830 | 0x00a97790 | exact | match/slices/s00a96cb0/s00a96cb0.cpp |
| `RegisterMeshStreamers2` | 0x00a938d0 | 0x00a93830 | exact | src/game/Swarm/_at_00a90000.cpp:1673 |

### Effect data: scripts, descriptions and maps

**Effect draw options and component flags in the parser**

- What the game does: cEffectsParser reads draw options (texture, draw, buffer, layer, sortOffset, light, noFog, shadow, noShadow, noCull, user1 to user3) and component options (offset, rotateX/Y/Z, scale, lodRange, lod, emitScale, sizeScale, alphaScale, prob, timeScale, ignoreLength, respectLength, ignoreParams, rigid, flag). GetInheritedDescription lets one effect extend another. Component flag bits: 1 ignoreLength, 0x20 ignoreParams, 0x40 rigid.
- What a mod could do: Write an effect that inherits from an existing one and overrides scale, rotation, LOD range or the shadow flag, in a data file.
- Suggested Luau API: Data level: `effects.inherit(base, { scale = 2 })`
- Value / difficulty: medium value / easy difficulty.
- How far to trust it: Name-only; judged from parser structure. Flag bit numbers come from the parser code. No game testing.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Swarm::cEffectsParser::ParseDrawInfoOptions` | 0x00a6ed80 | 0x00a6ed20 | equivalent | src/game/Swarm/EffectsParser.cpp:312 |
| `EA::Swarm::cEffectsParser::ParseDescRecOptions` | 0x00a6f110 | 0x00a6f0b0 | equivalent | src/game/Swarm/EffectsParser.cpp:448 |
| `EA::Swarm::cEffectsParser::GetInheritedDescription` | 0x00a6f0d0 | 0x00a6f070 | exact | src/game/Swarm/EffectsParser.cpp:431 |
| `EA::Swarm::cEffectsParser::AddComponentDescription` | 0x00a6f9c0 | 0x00a6f960 | exact | src/game/Swarm/EffectsParser.cpp:611 |
| `EA::Swarm::cEffectsParser::AddDescription` | 0x00a6fc30 | 0x00a6fbd0 | exact | src/game/Swarm/EffectsParser.cpp:639 |

**The 'cloud' effect description language**

- What the game does: The 'cloud' effect is described in ArgScript. Commands set a source (speed, delay, duration, count, tile, material, height range, scale), a surface, the lifetime (loop, single, sustain, hold, kill, delay, trigger, sizeScale, areaScale, volumeScale, speedScale) and the emitter shape (square, quad, cube, box, circle, sphere, ellipse, ellipsoid, ring, torus, point). Battle-effect commands set colour and float lists. Flags map to bits: scaleCloud 0x800, resetIncoming 0x4000000, base 0x8.
- What a mod could do: Author new cloud or particle effects in script text, or change emitter shape, count, lifetime, speed and colour of an existing one.
- Suggested Luau API: `effects.cloud.define(name, scriptText)`, `effects.cloud.set(name, 'shape', ...)`
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Unchecked; read from code only. Several functions are equivalent rather than exact, and the battle use is not confirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SWARM_CloudAddCommands` | 0x00f574c0 | 0x00f57490 | exact | src/game/SPEngine/SPAppCloudDescription.cpp:1596 |
| ``anonymous namespace'::cCloudSourceCommand::Execute` | 0x00f53b60 | 0x00f53b30 | equivalent | src/game/SPEngine/SPAppCloudDescription.cpp:1173 |
| `cCloudSourceCommand::Speed` | 0x00f54040 | 0x00f54010 | equivalent | src/game/SPEngine/SPAppCloudDescription.cpp:1245 |
| `cCloudSourceCommand::Tile` | 0x00f54670 | 0x00f54640 | exact | src/game/SPEngine/SPAppCloudDescription.cpp:1363 |
| `ParseEffectLifetimeOptions` | 0x00f52b80 | 0x00f52b50 | exact | src/game/SPEngine/SPAppCloudDescription.cpp:988 |
| ``anonymous namespace'::cCloudSurfaceCommand::Execute` | 0x00f57a30 | 0x00f57a00 | equivalent | src/game/SPEngine/SPAppCloudDescription.cpp:1650 |
| ``anonymous namespace'::cCloudEffectCommand::cCloudEffectCommand` | 0x00f53590 | 0x00f53560 | equivalent | src/game/SPEngine/SPAppCloudDescription.cpp:1066 |
| `BattleCommand::ColorCommand` | 0x007ed490 | 0x007ed550 | exact | src/game/SPEngine/SPAppCloudDescription.cpp:807 |

**Light effect script: type, life, color, strength, size, spot width, and camera life**

- What the game does: The light effect script has the keywords light, type, life, color, strength, size and spotWidth, each a command setting one field (cLightEffectCommand, cLightSpotWidthCommand, ArgCommand::ExecuteType, ExecuteLife, ExecuteColor). The camera-life command reads a camera value through a host vtable slot (+0x98, loop count at +0xa0) and has options single, loop and sustain.
- What a mod could do: Script dynamic lights for an effect (flickering lamp, a glow that lasts while a creature is near).
- Suggested Luau API: Effect-script level, or `game.lights.add({ color, strength, size, life })`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Name-only for the keywords; the vtable slot meanings were not named. All seven functions are exact or equivalent. No game testing.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ``anonymous namespace'::cCameraLifeCommand::Execute` | 0x00a98700 | 0x00a98660 | exact | src/game/Swarm/LightDescription.cpp:463 |
| ``anonymous namespace'::cLightEffectCommand::Execute` | 0x00a98f60 | 0x00a98ec0 | exact | src/game/Swarm/LightDescription.cpp:683 |
| ``anonymous namespace'::cLightSpotWidthCommand::Execute` | 0x00a98d60 | 0x00a98cc0 | exact | src/game/Swarm/LightDescription.cpp:627 |
| ``anonymous namespace'::AddToScript` | 0x00a98990 | 0x00a988f0 | exact | src/game/Swarm/LightDescription.cpp:515 |
| `ArgCommand::ExecuteType` | 0x00a98a80 | 0x00a989e0 | equivalent | src/game/Swarm/LightDescription.cpp:535 |
| `ArgCommand::ExecuteLife` | 0x00a98bc0 | 0x00a98b20 | exact | src/game/Swarm/LightDescription.cpp:579 |
| `ArgCommand::ExecuteColor` | 0x00a98c90 | 0x00a98bf0 | exact | src/game/Swarm/LightDescription.cpp:603 |

**Particle paths: waypoint, velocity, speed and time commands for moving effects**

- What the game does: ParticleUtilities registers path commands (PathPoint, PathDeltaPoint, PathVelocity, PathSpeed, PathTime, PathDeltaTime and long-form aliases) that fill a PathBuilder, which builds a sampled path. SnapParticleToPath moves a particle onto it and HermiteStep smooths motion between keyed points with a maximum speed.
- What a mod could do: Make a particle effect follow a path, for example a swarm along a curve or a projectile trail. A mod could generate the point list from game data.
- Suggested Luau API: `effects.path(points, { speed = 4 })`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Unchecked. Path units and time base are not confirmed. HermiteStep and CreatePathPoints are 'complete-not-exact'. No game testing.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Swarm::SnapParticleToPath` | 0x00a79f60 | 0x00a79ee0 | equivalent | src/game/Swarm/ParticleUtilities.cpp:613 |
| `HermiteStep` | 0x00a798d0 | 0x00a79850 | complete-not-exact | src/game/Swarm/ParticleUtilities.cpp:544 |
| `EA::Swarm::CreatePathPoints` | 0x00a7ab40 | 0x00a7aaa0 | complete-not-exact | src/game/Swarm/ParticleUtilities.cpp:843 |
| `PathBuilder::Build` | 0x00a7b370 | 0x00a7b2d0 | equivalent | src/game/Swarm/ParticleUtilities.cpp:992 |
| ``anonymous namespace'::cPathCommand::cPathPointCommand::Execute` | 0x00a7b1a0 | 0x00a7b100 | exact | src/game/Swarm/ParticleUtilities.cpp:955 |
| `cPathPointCommand::Execute` | 0x00a7af50 | 0x00a7aeb0 | exact | src/game/Swarm/ParticleUtilities.cpp:911 |
| `cPathVelocityCommand::Execute` | 0x00a7b0d0 | 0x00a7b030 | exact | src/game/Swarm/ParticleUtilities.cpp:938 |
| `cPathSpeedCommand::Execute` | 0x00a7b140 | 0x00a7b0a0 | exact | src/game/Swarm/ParticleUtilities.cpp:946 |

**Particle script commands: emit, life, force, warp, walks, map and surface interaction**

- What the game does: The effects script registers particle commands by keyword: ParticleColor, Alpha, Size, Aspect, Rotate, Source, Emit, Force, Warp, DirectedWalk, RandomWalk, Stretch, Surface, Material, Texture, Model, Frames, and the map commands MapEmit, MapCollide, MapRepelling, MapAdvect, MapForce. Options include attractor, bomb, bounce, drag, gravity, kill, killHeight, wind, worldGravity, worldWind, speedScale, timeScale, sizeScale and alphaScale.
- What a mod could do: Ship new effect files that react to terrain (bounce, flow along a map, stick to a surface). This needs no code, only data.
- Suggested Luau API: Data level; a Ribosome API would be `effects.register(script)` and `effects.setOption(effect, 'gravity', v)`.
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Unchecked; read from the command bodies, several only partly named. Keyword spelling was not all checked. No game testing.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Swarm::CreateParticlesEffectCommand` | 0x00aa32b0 | 0x00aa3200 | exact | src/game/Swarm/ParticlesDescription.cpp:1140 |
| `cParticleEmitCommand::Execute` | 0x00aa3f30 | 0x00aa3e60 | equivalent | src/game/Swarm/ParticlesDescription.cpp:1367 |
| `cParticleRandomWalkCommand::Execute` | 0x00aa4180 | 0x00aa40b0 | exact | src/game/Swarm/ParticlesDescription.cpp:1418 |
| `cParticleMapAdvectCommand::Execute` | 0x00aa4cc0 | 0x00aa4bf0 | exact | src/game/Swarm/ParticlesDescription.cpp:1708 |
| `cParticleMapForceCommand::Execute` | 0x00aa4d70 | 0x00aa4ca0 | exact | src/game/Swarm/ParticlesDescription.cpp:1725 |
| `cParticleMapRepelCommand::Execute` | 0x00aa4b60 | 0x00aa4a90 | equivalent | src/game/Swarm/ParticlesDescription.cpp:1675 |
| `cParticleMapCollideCommand::Execute` | 0x00aa4a50 | 0x00aa4980 | exact | src/game/Swarm/ParticlesDescription.cpp:1648 |
| ``anonymous namespace'::cParticleSurfaceCommand::Execute` | 0x00aa7910 | 0x00aa7840 | exact | src/game/Swarm/ParticlesDescription.cpp:2289 |
| ``anonymous namespace'::cParticleForceCommand::Execute` | 0x00aa5de0 | 0x00aa5d10 | exact | src/game/Swarm/ParticlesDescription.cpp:1938 |
| ``anonymous namespace'::cParticleWarpCommand::Execute` | 0x00aa61c0 | 0x00aa60f0 | exact | src/game/Swarm/ParticlesDescription.cpp:2049 |
| ``anonymous namespace'::cParticleDirectedWalkCommand::Execute` | 0x00aa6590 | 0x00aa64c0 | exact | src/game/Swarm/ParticlesDescription.cpp:2124 |

**Sequence effects: chain and overlap effects with flags**

- What the game does: cSequenceEffectCommand parses the flags loop, noOverlap, hardStop, hardStart, noStop and overlap, which decide how a sequence of effects starts, stops and overlaps.
- What a mod could do: Build multi-step effects (charge-up then burst) from effect files and decide whether a retrigger restarts or overlaps.
- Suggested Luau API: Effect-script level; `fx:start()` and `fx:stop(mode)` from the game.
- Value / difficulty: low value / easy difficulty.
- How far to trust it: Unchecked. Only the flag parse is in the batch; scheduling is elsewhere.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ``anonymous namespace'::cSequenceEffectCommand::Execute` | 0x00f94df0 | 0x00f94d90 | equivalent | src/game/Swarm/SequenceDescription.cpp:28 |

**Surface option parser for effects**

- What the game does: ParseSurfaceOptions reads the options that define a surface an effect can use (collision and surface setup in effect scripts).
- What a mod could do: Define new effect surfaces in effect files for decals or particle collisions; low priority alone.
- Suggested Luau API: Effect-script level; no direct API needed
- Value / difficulty: low value / easy difficulty.
- How far to trust it: Unchecked. Only the parser is in the batch, not the surface data it fills.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Swarm::ParseSurfaceOptions` | 0x00a7d280 | 0x00a7d1e0 | exact | src/game/Swarm/Surface.cpp:23 |

**Ground-cover spawn probability and radius from config, and ground-cover particle physics**

- What the game does: UpdateFromGroundCoverConfig reads two float properties from the ground-cover config, spawn probability (0xc5e2ea1b) and radius (0x352f7423), and refreshes the cache when the config stamp changes. GroundCoverCirclePhysics advances particle age and position in the emitter circle; GroundCoverTransform applies origin, scale and rotation.
- What a mod could do: Make grass, leaves or debris denser or wider-spread by changing two config values.
- Suggested Luau API: `effects.groundCover.setSpawnProbability(p)`, `effects.groundCover.setRadius(r)`
- Value / difficulty: low value / easy difficulty.
- How far to trust it: Verified in code (property ids match). The config is a property file, so a mod can change it by editing data; no hook is needed, and the reviewer judged a Luau API low value.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ``anonymous namespace'::UpdateFromGroundCoverConfig` | 0x007cdcd0 | 0x007cdd80 | exact | src/game/SPEngine/SPAppEffects.cpp:179 |
| ``anonymous namespace'::GroundCoverCirclePhysics` | 0x007ce500 | 0x007ce5b0 | equivalent | src/game/SPEngine/SPAppEffects.cpp:245 |
| `GroundCoverTransform::TransformVectorByMatrix` | 0x007cdee0 | 0x007cdf90 | equivalent | src/game/SPEngine/SPAppEffects.cpp:219 |

**Effect maps: typed map data for effects (rect, color, points)**

- What the game does: MapInfo objects hold an effect's map: a rect, a colour per index, points, a kind and an owner. InitA, InitB and Init9 to Init13 set up maps of different kinds, ReadMapDescription reads one from a stream, and MapInfo::Set chooses a kind from MapInfoD0 to MapInfoD7. The particle map commands (map emit, collide, repel, advect, force) read these maps.
- What a mod could do: Supply the density or flow maps that effects read, so an effect follows a terrain feature or planet map.
- Suggested Luau API: `game.effects.setMap(name, { kind = 'density', rect = {...}, points = {...} })`
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Unchecked. The meaning of the kinds is not named and the stream format is not fully traced. No game testing.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `MapInfo::Set` | 0x00a77b70 | 0x00a77af0 | exact | src/game/Swarm/Maps.cpp:592 |
| `cMapInfo::InitB` | 0x00a758b0 | 0x00a75830 | exact | src/game/Swarm/Maps.cpp:443 |
| `ReadMapDescription` | 0x00a77e20 | 0x00a77da0 | exact | src/game/Swarm/Maps.cpp:612 |
| `cMapInfo::SetColor` | 0x00a752d0 | 0x00a75250 | exact | src/game/Swarm/Maps.cpp:369 |
| `cMapInfo::SetPoint` | 0x00a75340 | 0x00a752c0 | exact | src/game/Swarm/Maps.cpp:400 |
| ``anonymous namespace'::Add` | 0x00a781f0 | 0x00a78170 | equivalent | src/game/Swarm/Maps.cpp:654 |

**Game-model effect that binds a world model to an effect**

- What the game does: cGameModelEffect holds a descriptor, package id, an instance and group id pair (group defaults to -1), a colour (three floats), alpha, scale, an intersection radius (1e-5), a component transform, LOD scales, and a model splitter with a split manager. FindGameModel queries the world for models near mComponentXform and binds to the first whose property-list key has an instance equal to mGameModelInstanceID or a group equal to mGameModelGroupID, releasing the previous model without a check. It does not create models.
- What a mod could do: Bind an effect to an existing world model by id, recolor or scale it. It cannot attach a new model.
- Suggested Luau API: Effect-script level only; the finding's `attachModel` idea is not what the code does.
- Value / difficulty: low value / hard difficulty.
- How far to trust it: Verified in code (reviewer read FindGameModel). The lifetime of the bound model is only partly visible and the world query may be slow. Needs testing in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cGameModelEffect::cGameModelEffect` | 0x007d5af0 | 0x007d5bb0 | equivalent | src/game/SPEngine/_at_007d0000.cpp:1165 |
| `cGameModelEffect::FindGameModel` | 0x007d5e60 | 0x007d5f20 | equivalent | src/game/SPEngine/_at_007d0000.cpp:1221 |
| `cGameModelEffect::~cGameModelEffect` | 0x007d5c50 | 0x007d5d10 | exact | src/game/SPEngine/_at_007d0000.cpp:1202 |
| `cSplitManager::cSplitManager` | 0x007d5d50 | 0x007d5e10 | equivalent | src/game/SPEngine/_at_007d0000.cpp:1206 |

### Effect scattering, decals and swarms

**Surface decals: add, update, remove and clear on a surface**

- What the game does: cSurfaceDecalManager keeps decal cells in an intrusive list plus a hash of quad sets keyed by the decal's draw info. AddDecal allocates a cell, finds or creates the quad set for its info and tells the renderer to create the set if needed. UpdateDecal, RemoveCell, ClearParticles, Reset, Destroy and VisitParticles manage and walk them. The tDecalType parameter of AddDecal is unused in the body; decals are keyed by a cDrawInfo and the transform.
- What a mod could do: Put decals (scorch marks, paint, footprints, damage marks) on a surface at a point and clear them when a creature dies or a planet changes, tied to combat events.
- Suggested Luau API: `game.decals.add(drawInfo, transform, scale)` (a `kind` parameter is not supported by the code)
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Verified in code for AddDecal. A script would need a draw info (material and texture) and the cSurfaceDecalManager pointer. The surface renderer path needs checking. No game testing.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Swarm::cSurfaceDecalManager::AddDecal` | 0x00a81110 | 0x00a81070 | equivalent | src/game/Swarm/SurfaceDecalManager.cpp:741 |
| `cSurfaceDecalManager::UpdateDecal` | 0x00a7fe20 | 0x00a7fd80 | equivalent | src/game/Swarm/SurfaceDecalManager.cpp:314 |
| `cSurfaceDecalManager::RemoveCell` | 0x00a80fe0 | 0x00a80f40 | exact | src/game/Swarm/SurfaceDecalManager.cpp:690 |
| `cSurfaceDecalManager::ClearParticles` | 0x00a80a40 | 0x00a809a0 | exact | src/game/Swarm/SurfaceDecalManager.cpp:466 |
| `cSurfaceDecalManager::Reset` | 0x00a80b80 | 0x00a80ae0 | exact | src/game/Swarm/SurfaceDecalManager.cpp:503 |
| `cSurfaceDecalManager::Destroy` | 0x00a80d10 | 0x00a80c70 | exact | src/game/Swarm/SurfaceDecalManager.cpp:579 |
| `cSurfaceDecalManager::VisitParticles` | 0x00a809d0 | 0x00a80930 | exact | src/game/Swarm/SurfaceDecalManager.cpp:453 |

**Distribute effect: scatter samples over surfaces and volumes**

- What the game does: cDistributeEffect scatters many small sample objects over a shape: CreateSamples2D, CreateClusteredSamples2D and CreateClusteredMatchingSamples2D choose and cluster positions; PinSamplesToSurface, MapSample and ProjectSample fix them to a surface or map; samples have a transform and alpha (SetSampleAlpha). It renders as textured or model particles and has a decal path (cDistributeSimulator::StartDecal and UpdateDecal). Parameters set through SetIntParams and SetFloatParams include density, pinToSurface, pinToMap, scaleParticles, sizeScale, areaScale, volumeScale, propagateIfKilled and propagateAlways.
- What a mod could do: Place many small decorative objects (grass, rocks, debris, fireflies) over a model or terrain, or cluster them where a map has a value.
- Suggested Luau API: `game.effects.distribute(target, { density = 0.5, pinToSurface = true, sampleMap = 'fur' })`
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Unchecked. The source file is the largest in the batch (5216 lines) and heavily lifted; several functions are partly named, and sample count and clustering rules were not traced. Not tested in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Swarm::cDistributeEffect::CreateSamples2D` | 0x00a8d450 | 0x00a8d3b0 | equivalent | src/game/Swarm/DistributeEffect.cpp:2263 |
| `EA::Swarm::cDistributeEffect::CreateClusteredSamples2D` | 0x00a8dea0 | 0x00a8de00 | equivalent | src/game/Swarm/DistributeEffect.cpp:2383 |
| `EA::Swarm::cDistributeEffect::CreateClusteredMatchingSamples2D` | 0x00a8f6a0 | 0x00a8f600 | equivalent | src/game/Swarm/DistributeEffect.cpp:3561 |
| `EA::Swarm::cDistributeEffect::PinSamplesToSurface` | 0x00a91860 | 0x00a917c0 | equivalent | - |
| `EA::Swarm::cDistributeEffect::ApplyEffect` | 0x00a934e0 | 0x00a93440 | equivalent | src/game/Swarm/DistributeEffect.cpp:5130 |
| `EA::Swarm::cDistributeEffect::UpdateSamples` | 0x00a92d90 | 0x00a92cf0 | equivalent | src/game/Swarm/DistributeEffect.cpp:4918 |
| `EA::Swarm::cDistributeEffect::SetIntParams` | 0x00a92450 | 0x00a923b0 | equivalent | src/game/Swarm/DistributeEffect.cpp:4612 |
| `EA::Swarm::cDistributeEffect::SetFloatParams` | 0x00a92920 | 0x00a92880 | equivalent | src/game/Swarm/DistributeEffect.cpp:4722 |
| `cDistributeEffect::SetSampleAlpha` | 0x00a887b0 | 0x00a88710 | exact | src/game/Swarm/DistributeEffect.cpp:1165 |
| `cDistributeSimulator::StartDecal` | 0x00a86590 | 0x00a864f0 | exact | src/game/Swarm/DistributeEffect.cpp:845 |
| `cDistributeSimulator::UpdateDecal` | 0x00a86b30 | 0x00a86a90 | equivalent | src/game/Swarm/DistributeEffect.cpp:928 |
| `cDistributeEffect::ProjectSample` | 0x00a89a90 | 0x00a899f0 | exact | src/game/Swarm/DistributeEffect.cpp:1478 |
| `cDistributeEffect::MapSample` | 0x00a89ce0 | 0x00a89c40 | exact | src/game/Swarm/DistributeEffect.cpp:1536 |

**Effect spawn distribution and simulator**

- What the game does: cDistributeSimulator::OnMessage handles message 1: it takes a 64-bit value and, when it changes and the simulator is active, reinitialises the simulator. SetEmitterFlags toggles bit 0 on the emitter handle (at +0x64). The constructor, Initialize, Deactivate and ReleaseEmitter manage the lifetime; Sim::Activate, Apply, Tick and Sample run the simulation; ReadDesc and ReadLODScales load the description.
- What a mod could do: Control how many or where effect elements spawn, change emitter flags, or drive a simulation value from a script.
- Suggested Luau API: `ribosome.effects.setValue(id, v)`, `ribosome.effects.setFlag(emitter, on)`
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Unchecked; read from source only. Which effects use this path is not confirmed. Not tried in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cDistributeSimulator::OnMessage` | 0x00a85ed0 | 0x00a85e30 | exact | src/game/Swarm/_at_00a80000.cpp:1462 |
| `cDistributeSimulator::SetEmitterFlags` | 0x00a860e0 | 0x00a86040 | exact | src/game/Swarm/_at_00a80000.cpp:1556 |
| `cDistributeSimulator::cDistributeSimulator` | 0x00a86120 | 0x00a86080 | exact | src/game/Swarm/_at_00a80000.cpp:1569 |
| `cDistributeSimulator::Deactivate` | 0x00a86010 | 0x00a85f70 | exact | src/game/Swarm/_at_00a80000.cpp:1516 |
| `cDistributeSimulator::Initialize` | 0x00a86270 | 0x00a861d0 | equivalent | src/game/Swarm/_at_00a80000.cpp:1624 |
| `Sim::Activate` | 0x00a850d0 | 0x00a85030 | exact | src/game/Swarm/_at_00a80000.cpp:1119 |
| `Sim::Apply` | 0x00a85840 | 0x00a857a0 | exact | src/game/Swarm/_at_00a80000.cpp:1280 |
| `Sim::Tick` | 0x00a858c0 | 0x00a85820 | equivalent | src/game/Swarm/_at_00a80000.cpp:1296 |
| `Sim::Sample` | 0x00a851d0 | 0x00a85130 | equivalent | src/game/Swarm/_at_00a80000.cpp:1158 |
| `ReadDesc` | 0x00a85dd0 | 0x00a85d30 | exact | src/game/Swarm/_at_00a80000.cpp:1438 |
| `ReadLODScales` | 0x00a84850 | 0x00a847b0 | exact | src/game/Swarm/_at_00a80000.cpp:896 |

**Create swarm objects and the swarm skin-paint distribute effect**

- What the game does: CreateSwarmObject allocates a swarm object from its param. The swarm skin-paint distribute effect keeps a vector of cDistributeSample (0x1c bytes), whose colour PackColor converts to 8 bits per component (PackComponent). cFlagHolder::ClearFlag clears a flag; CreateDistributeEffect and VectorSample::push_back are also listed.
- What a mod could do: Create swarm objects from a mod or read the samples that paint a creature.
- Suggested Luau API: `swarm.create(param)`, `skinPaint.distributeSamples(creature)`
- Value / difficulty: low value / medium difficulty.
- How far to trust it: Unchecked. The runtime meaning of the distribute effect is not confirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `CreateSwarmObject` | 0x00533ce0 | 0x00533c80 | exact | src/game/SPBake/_at_00530000.cpp:244 |
| `cFlagHolder::ClearFlag` | 0x00533d80 | 0x00533d20 | exact | src/game/SPBake/_at_00530000.cpp:251 |
| `CreateDistributeEffect` | 0x00531220 | 0x005311c0 | exact | match/slices/s00530db0/s00530db0.cpp |
| `VectorSample::push_back` | 0x005349f0 | 0x00534990 | exact | match/slices/s00533dc0/s00533dc0.cpp |

### Effects debug commands

**Effects manager console cheat with stats, listing, kill and resource tools**

- What the game does: cEffectsManagerCheat is a debug command that prints and changes the effects system. Options: -stats, -listActive, -list [-internal|-all], -listEffects, -where, -edit, -resources, -kill, -killAllBut, -showBounds, -showSurfaces, -showEffects, -windDir, -sunDir, -noAlpha, -appFlag, -lod, -worlds, -createWorld, -removeWorld, -memStats, -version, -save, -load, -unload, -collections, -state. It lists worlds and effects with counts (particles, components, meta, quads, models, decals, ribbons) and flags such as [Paused], [Hidden], [Stopping], [Orphan]. cEffectCheat starts a single effect with model and texture (default 'debug'), position, scale, id, world and a parameter list.
- What a mod could do: Expose the same tools in a mod's own console: an effects inspector, killing runaway effects, forcing a test effect at a position.
- Suggested Luau API: `game.debug.effects.stats()`, `game.effects.kill(pattern)`, `game.effects.list(pattern)`
- Value / difficulty: medium value / easy difficulty.
- How far to trust it: Name-only for the cheat classes; not opened by the reviewer. The console command that reaches the object was not found. Printing uses the game's own formatter. Given the wind caveat in the previous entry, the -windDir option cannot be trusted as a wind control. No game testing.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `EA::Swarm::cEffectsManagerCheat::Execute` | 0x00a74260 | 0x00a741e0 | equivalent | src/game/Swarm/Help.cpp:913 |
| `EA::Swarm::cEffectsManagerCheat::cEffectsManagerCheat` | 0x00a73c70 | 0x00a73c10 | exact | src/game/Swarm/Help.cpp:841 |
| `EA::Swarm::cEffectCheat::Execute` | 0x00a73110 | 0x00a730b0 | equivalent | src/game/Swarm/Help.cpp:656 |
| `EA::Swarm::CreateEffectsManagerCommand` | 0x00a73ec0 | 0x00a73e60 | exact | match/synth/eastl_new_factory_arg.cpp |
| `EA::Swarm::cEffectCheat::cEffectCheat` | 0x00a73ef0 | 0x00a73ea0 | exact | match/slices/s00a73ef0/s00a73ef0.cpp |

**Debug text-effect command and swarm effect**

- What the game does: GroupModelCommand::Execute is an effects-parser command. With no sub-arguments it makes an anonymous text effect from the -string option, optionally sets a float from another option, and sets a flag from a switch; otherwise it adds a described effect. SwarmEffect has a constructor and a serialiser (WriteSwarmEffect).
- What a mod could do: Spawn a floating text effect from a command line or debug console.
- Suggested Luau API: `ribosome.debug.textEffect(text, scale)`
- Value / difficulty: low value / easy difficulty.
- How far to trust it: Unchecked. A debug feature; option names come from the file's strings.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `GroupModelCommand::Execute` | 0x007ec9e0 | 0x007ecab0 | equivalent | src/game/SPGonzago/SPGonzagoDebug.cpp:301 |
| `SwarmEffect::SwarmEffect` | 0x007ec5e0 | 0x007ec6b0 | exact | src/game/SPGonzago/SPGonzagoDebug.cpp:199 |
| `WriteSwarmEffect` | 0x007ec6d0 | 0x007ec7a0 | exact | src/game/SPGonzago/SPGonzagoDebug.cpp:223 |

**Shader host mode and parameter setting**

- What the game does: ShaderHost stores a shader mode and sets float and int parameters through CallF1, CallF2, CallF3, SetMode, SetParams and CallIface.
- What a mod could do: Set shader parameters per effect (a colour or a fade value).
- Suggested Luau API: `effects.setShaderParam(name, value)`
- Value / difficulty: low value / hard difficulty.
- How far to trust it: Unchecked. Parameter names are not mapped to shader variables.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `ShaderHost::CallF1` | 0x006e6930 | 0x006e69a0 | exact | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:2511 |
| `ShaderHost::CallF2` | 0x006e69a0 | 0x006e6a10 | exact | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:2529 |
| `ShaderHost::CallF3` | 0x006e6970 | 0x006e69e0 | exact | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:2520 |
| `ShaderHost::SetMode` | 0x006e69e0 | 0x006e6a50 | exact | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:2547 |
| `ShaderHost::SetParams` | 0x006e6b70 | 0x006e6be0 | exact | src/game/SPEngine/SPGraphicsEffectsRenderer.cpp:2559 |

### Lighting

**Live lighting-state reload by message**

- What the game does: cLightingManager registers a handler for message 0x00f62def. When the payload's key (at +0x10) equals gLightingConfigGroupId (initialised to 0x40200100 at SPGraphicsLightingManager.cpp:1671), the state id (at +0x18) selects a config. The handler refills it from the property manager (or an existing entry) and calls ApplyConfig on every lighting world that uses it. LoadLightingStates enumerates configs at load.
- What a mod could do: Post a message to switch the lighting state at runtime (time of day, cinematic mood) and have all lighting worlds update.
- Suggested Luau API: `ribosome.message.post(0xf62def, {key=0x40200100, state=stateId})` after the property list is edited (a `lighting.changed` event is not emitted by the code)
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Verified in code (payload offsets and group key read by the reviewer). The state's property list must already exist or be edited by the mod first. No retail runtime check.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cLightingManager::HandleMessage` | 0x0070de90 | 0x0070df00 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:4560 |
| `MsgRegister` | 0x0070e280 | 0x0070e2f0 | exact | src/game/SPEngine/SPGraphicsLightingManager.cpp:4669 |
| `SP::cLightingManager::LoadLightingStates` | 0x0070e160 | 0x0070e1d0 | exact | src/game/SPEngine/SPGraphicsLightingManager.cpp:4652 |
| `SP::cLightingWorld::UpdateFromLightingState` | 0x007094c0 | 0x00709530 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:3400 |

**Lighting state from property lists (sky, point, directional, SH, HDR)**

- What the game does: FillLightingStateFromConfig reads a lighting property list into a cRetailLightingConfig: camera-space flag (0x100eac6), skylight colour (0x100eab6) and strength (0x100eab7), a point light (position 0x100eac7, colour 0x100eac8, strength 0x100eac9, radius 0x100eaca), four directional lights (keys 0x100eab9 to 0x100eac4, three per light: direction at key-1, colour at key, strength at key+1), explicit SH coefficients (0x100eac5), a hemisphere environment map (0x100eacb, type 0x3e421ed) and an HDR cube map (0x477d61d, type 0x3e421ef), the maps converted to SH by AddSHCoeffs.
- What a mod could do: Author or swap a whole lighting look by writing a property list with the same keys (time of day, area moods), or read the sky and sun values for HUD or camera logic.
- Suggested Luau API: Read-only `lighting.getConfig(stateKey)`; live changes go through the reload message in the next entry.
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Verified in code (keys and directional loop read by the reviewer). There is no setState in this function; a mod must build a property list and trigger a reload. The exact key order per light should be checked against real config data.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cLightingManager::FillLightingStateFromConfig` | 0x0070aed0 | 0x0070af40 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:3900 |
| `SP::cLightingManager::AddSHCoeffs` | 0x00709cf0 | 0x00709d60 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:3562 |

**Local point lights: add, move, remove**

- What the game does: cLightingWorld::AddLight takes a position, colour, strength and size and returns a light id (0xffffffff if the world has no lighting state). It sets info->mGlobal true unconditionally, so every light goes into the global light samples, and strength is stored divided by (size + a constant). UpdateLightPosition moves it, RemoveLight deletes it, ClearLights empties the list.
- What a mod could do: Spawn coloured light sources (lanterns, glow effects) at world positions, move them with objects and remove them when an effect ends.
- Suggested Luau API: `local id = lighting.addPointLight{pos=..., color=..., strength=..., radius=...}`, `lighting.movePointLight(id, pos)`, `lighting.removePointLight(id)`
- Value / difficulty: high value / hard difficulty.
- How far to trust it: Verified in code for AddLight. Finding a cLightingWorld pointer is the hard part. Cost not measured.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cLightingWorld::AddLight` | 0x0070d850 | 0x0070d8c0 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:4393 |
| `SP::cLightingWorld::UpdateLightPosition` | 0x007070d0 | 0x00707140 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:2632 |
| `SP::cLightingWorld::RemoveLight` | 0x007085a0 | 0x00708610 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:3179 |
| `SP::cLightingWorld::CreateLightingInfo` | 0x0070c830 | 0x0070c8a0 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:4199 |
| `SP::cLightingWorld::UpdateLightingInfo` | 0x0070cab0 | 0x0070cb20 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:4205 |
| `SP::cLightingWorld::CreateLocalLightSample` | 0x0070c410 | 0x0070c480 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:4158 |
| `SP::cLightingWorld::Update` | 0x0070a5b0 | 0x0070a620 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:3681 |

**Lighting worlds per key and their lifecycle**

- What the game does: cLightingManager keeps a red-black tree of lighting worlds keyed by an unsigned id. CreateLightingWorld makes one for an owner, GetLightingWorld looks it up, SetLightingState assigns a state, RemoveLightingWorld destroys it.
- What a mod could do: Create a separate lighting context for an area or mini-scene so its lights and sky do not affect the rest of the game.
- Suggested Luau API: `local w = lighting.createWorld(owner)`, `lighting.removeWorld(key)`
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Unchecked. Ownership and threading are not checked, and mod-created worlds may interact with game-owned ones.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cLightingManager::CreateLightingWorld` | 0x0070dc90 | 0x0070dd00 | exact | src/game/SPEngine/SPGraphicsLightingManager.cpp:4487 |
| `SP::cLightingManager::GetLightingWorld` | 0x00706840 | 0x007068b0 | exact | src/game/SPEngine/SPGraphicsLightingManager.cpp:2343 |
| `SP::cLightingWorld::SetLightingState` | 0x0070a560 | 0x0070a5d0 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:3663 |
| `SP::cLightingManager::RemoveLightingWorld` | 0x0070ae70 | 0x0070aee0 | exact | src/game/SPEngine/SPGraphicsLightingManager.cpp:3883 |

**Extended fogging parameters**

- What the game does: SetExtendedFogging copies a Fog98 block into the lighting world's fog state as a plain struct copy.
- What a mod could do: Change fog colour and density per area or lighting state, for moods or to hide draw distance.
- Suggested Luau API: `lighting.setFog({...})`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Unchecked. The Fog98 field layout is not decoded; only the whole-struct copy was read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cLightingManager::SetExtendedFogging` | 0x007051b0 | 0x00705220 | exact | src/game/SPEngine/SPGraphicsLightingManager.cpp:1860 |

**Sun direction and atmosphere phases**

- What the game does: SetAtmosphereModel (setAtm) normalises a sun-direction vector and copies up to 10 atmosphere phase records of 16 bytes each into the lighting world. The result is the sun direction used for lighting.
- What a mod could do: Read or override the sun direction, for example to force a sunset or a fixed sun in a custom area.
- Suggested Luau API: `lighting.setSunDirection(x, y, z)`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Unchecked. The phase record meaning is not decoded.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cLightingManager::SetAtmosphereModel` | 0x00705a20 | 0x00705a90 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:2058 |

**Sample environment and local lighting at a point**

- What the game does: UpdateEnvLightSample and CreateEnvLightSample evaluate environment lighting (SH) at a sample, with a cache keyed by cell. They blend day and night SH coefficients by the sun's elevation at the sample's orientation and apply zonal harmonics. UpdateLocalLightSample and CreateLocalLightSample do the same for nearby local lights, with per-cell lists.
- What a mod could do: Read the ambient light at an object's position to pick its brightness or match a glow to its surroundings.
- Suggested Luau API: `local c = lighting.sampleAt(pos)` returning SH or RGB
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Verified in code for UpdateEnvLightSample. The sample takes an EnvSample with orientation, not just a position, and returns an SH structure whose format is not decoded.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cLightingWorld::UpdateEnvLightSample` | 0x00706170 | 0x007061e0 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:2235 |
| `SP::cLightingWorld::CreateEnvLightSample` | 0x007074e0 | 0x00707550 | exact | src/game/SPEngine/SPGraphicsLightingManager.cpp:2753 |
| `SP::cLightingWorld::UpdateLocalLightSample` | 0x00707370 | 0x007073e0 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:2707 |
| `SP::cLightingWorld::CreateLocalLightSample` | 0x0070c410 | 0x0070c480 | equivalent | src/game/SPEngine/SPGraphicsLightingManager.cpp:4158 |

**Spherical-harmonic lighting from lights, sky and cubemaps**

- What the game does: These functions build spherical-harmonic coefficients: FindSHCoeffsFromHDRCubeMap, FindSHCoeffsFromHemiEnvMap, AddSphereLighting, CalcAtmosphereZH, AddGroundBounce, ApplyDiffuseReflection, MultiplySH and AddColourSample.
- What a mod could do: Compute ambient lighting for a mod's object or scene from a light list or a sky description.
- Suggested Luau API: `game.light.shFromSpheres(list, order)`
- Value / difficulty: low value / medium difficulty.
- How far to trust it: Unchecked. Whether the game uses these helpers for object lighting at runtime is not shown.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::FindSHCoeffsFromHDRCubeMap` | 0x00795ec0 | 0x00795f80 | equivalent | src/game/SPEngine/SPGraphicsSHUtilities.cpp:2206 |
| `SP::FindSHCoeffsFromHemiEnvMap` | 0x00783fb0 | 0x00784060 | equivalent | src/game/SPEngine/SPGraphicsSHUtilities.cpp:438 |
| `SP::AddSphereLighting` | 0x007961d0 | 0x00796290 | equivalent | src/game/SPEngine/SPGraphicsSHUtilities.cpp:2249 |
| `SP::CalcAtmosphereZH` | 0x00796420 | 0x007964e0 | equivalent | src/game/SPEngine/SPGraphicsSHUtilities.cpp:2288 |
| `SP::AddGroundBounce` | 0x00784420 | 0x007844d0 | equivalent | src/game/SPEngine/SPGraphicsSHUtilities.cpp:531 |
| `SP::ApplyDiffuseReflection` | 0x00783b20 | 0x00783bd0 | equivalent | src/game/SPEngine/SPGraphicsSHUtilities.cpp:340 |
| `SP::MultiplySH` | 0x00783f40 | 0x00783ff0 | exact | src/game/SPEngine/SPGraphicsSHUtilities.cpp:427 |
| `SP::AddColourSample` | 0x007948d0 | 0x00794980 | equivalent | src/game/SPEngine/SPGraphicsSHUtilities.cpp:1893 |

### Shadows

**Shadow map size, level count and blur from app properties**

- What the game does: cShadowWorld::Init reads three app properties from g_AppProperties: 0x276ac00 (int, shadow map width and height, default 0x200), 0x33cb1dad (int, number of basis map levels) and 0x5879277 (bool, adds a blur pass per level). It creates the 'ShadowMap' raster and per level 'WorldShadowBasisMap' (and 'WorldShadowBasisMapBlur' with blur). Cleanup tears these down.
- What a mod could do: Raise or lower shadow resolution and level count, or enable blur, for performance mods, by writing these properties before shadows initialise.
- Suggested Luau API: Hook the app property lookup for these keys; there is no game.settings entry for it.
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Verified in code, but the real Init is at src/game/SPEngine/_at_00780000.cpp:160 and its address is not listed; the listed 0x00781d60 is the constructor, which does not read properties. A hook on Init needs the correct address. Reinit after a change is untested.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cShadowWorld_ctor` | 0x00781d60 | 0x00781e10 | equivalent | src/game/SPEngine/_at_00780000.cpp:640 |
| `cShadowWorld::Cleanup` | 0x007806a0 | 0x00780750 | equivalent | src/game/SPEngine/_at_00780000.cpp:497 |
| `cShadowWorldObj::~cShadowWorldObj` | 0x007821b0 | 0x00782260 | exact | src/game/SPEngine/_at_00780000.cpp:713 |
| `cSWsub::FUN_007825d0 (shadow sub-object flag)` | 0x007825d0 | 0x00782680 | exact | src/game/SPEngine/_at_00780000.cpp:758 |
| `ShadowEffectsLayer::DrawLayer` | 0x0077f020 | 0x0077f090 | exact | src/game/SPEngine/_at_00770000.cpp:3341 |

**Shadow world tuning from the property bag**

- What the game does: SetLightingWorld reads shadow defaults and tuning from a property bag: a 2-vector at 0x27f36b9, 0x68ce755 and 0x625e847, and int and float values at 0x27f36bb, 0x27f36ba, 0x5d1b951, 0x5d1b952, 0x6148bad, 0x614a8f1, 0x692e9aa, 0x681a110, 0x5879278 and 0x5879279. Init, BuildBasisMap, GenerateBasisLookupTable, DrawLayer and UpdateShadows build and draw the convolution shadow.
- What a mod could do: Tune shadow softness, size or bias from a mod config, or read the basis map for a shadow debug view.
- Suggested Luau API: `game.render.shadows.set({softness=..., bias=...})`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Unchecked. The property ids are not named in the batch. Not tried in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cShadowWorld::SetLightingWorld` | 0x0077f6a0 | 0x0077f750 | equivalent | src/game/SPEngine/SPGraphicsShadowWorld.cpp:1022 |
| `SP::cShadowWorld::Init` | 0x00780270 | 0x00780320 | equivalent | src/game/SPEngine/SPGraphicsShadowWorld.cpp:1301 |
| `SP::cRenderConvolutionShadow::BuildBasisMap` | 0x0077f380 | 0x0077f430 | exact | src/game/SPEngine/SPGraphicsShadowWorld.cpp:938 |
| `SP::GenerateBasisLookupTable` | 0x0077fbb0 | 0x0077fc60 | equivalent | src/game/SPEngine/SPGraphicsShadowWorld.cpp:1178 |
| `SP::cRenderConvolutionShadow::DrawLayer` | 0x0077ff30 | 0x0077ffe0 | equivalent | src/game/SPEngine/SPGraphicsShadowWorld.cpp:1274 |
| `cShadowUpdater::UpdateShadows` | 0x00780b70 | 0x00780c20 | equivalent | src/game/SPEngine/SPGraphicsShadowWorld.cpp:1325 |

### Textures

**Look up and register textures by key**

- What the game does: The texture manager keeps a hash map of texture instances by resource key. GetTexture builds a key with texture type 0x2f4e681c plus group and instance and calls a vtable slot (+0x1c; HasTexture uses +0x24). GetTextureSync and GetTextureAsync load it, HasTexture and ExtractTexture check and take it, RegisterGameTexture gives a new key from the id generator.
- What a mod could do: Check whether a texture exists, load one by key, register a mod texture.
- Suggested Luau API: `game.textures.has(key)`, `game.textures.get(key)`, `game.textures.register(key)`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Verified in code for the GetTexture and HasTexture wrappers, which return void in the source (signature unreliable). Pointer lifetime rules are not established. A script needs textures only together with a draw path.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cTextureManager::GetTexture` | 0x007a93c0 | 0x007a9470 | exact | src/game/SPEngine/SPGraphicsTextureManager.cpp:697 |
| `SP::cTextureManager::GetTexture` | 0x007acbb0 | 0x007acc70 | equivalent | src/game/SPEngine/SPGraphicsTextureManager.cpp:2219 |
| `SP::cTextureManager::GetTextureSync` | 0x007ac750 | 0x007ac810 | equivalent | src/game/SPEngine/SPGraphicsTextureManager.cpp:2093 |
| `SP::cTextureManager::GetTextureAsync` | 0x007ac850 | 0x007ac910 | exact | src/game/SPEngine/SPGraphicsTextureManager.cpp:2119 |
| `SP::cTextureManager::HasTexture` | 0x007ab5f0 | 0x007ab6b0 | exact | src/game/SPEngine/SPGraphicsTextureManager.cpp:1708 |
| `SP::cTextureManager::ExtractTexture` | 0x007aabb0 | 0x007aac70 | equivalent | src/game/SPEngine/SPGraphicsTextureManager.cpp:1497 |
| `SP::cTextureManager::RegisterGameTexture` | 0x007a9540 | 0x007a95f0 | exact | src/game/SPEngine/SPGraphicsTextureManager.cpp:754 |
| `SP::cTextureManager::RegisterBuiltInGameTexture` | 0x007ac600 | 0x007ac6c0 | equivalent | src/game/SPEngine/SPGraphicsTextureManager.cpp:2055 |
| `SP::cTextureManager::CreateInstance` | 0x007ac2f0 | 0x007ac3b0 | exact | src/game/SPEngine/SPGraphicsTextureManager.cpp:1961 |

**Reload or rewrite a texture at runtime**

- What the game does: ReloadTexture sets key.mType to 0, looks the instance up in the map and calls vtable slot +0x68 with the instance (+8); it returns bool and runs through a job (ReloadTextureImpl). WriteTexture checks flag bit 0x8 and writes sync or async. Update was not read.
- What a mod could do: Replace a texture's pixel data and reload it so the game shows the change; hot-swap a texture on a timer.
- Suggested Luau API: `game.textures.reload(key)`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Verified in code for ReloadTexture. It may complete a frame later. cTextureManager::Shutdown is partial and returns false, so teardown should not be wrapped.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cTextureManager::ReloadTexture` | 0x007ab6c0 | 0x007ab780 | exact | src/game/SPEngine/SPGraphicsTextureManager.cpp:1731 |
| `SP::cTextureManager::ReloadTexture` | 0x007aa200 | 0x007aa2c0 | equivalent | src/game/SPEngine/SPGraphicsTextureManager.cpp:1118 |
| `SP::cTextureManager::WriteTexture` | 0x007a9730 | 0x007a97e0 | exact | src/game/SPEngine/SPGraphicsTextureManager.cpp:816 |
| `SP::cTextureManager::Update` | 0x007abc90 | 0x007abd50 | exact | src/game/SPEngine/SPGraphicsTextureManager.cpp:1836 |

**Texture preload lists**

- What the game does: cTexturePreload holds a list of textures; PreloadTextureList loads them, AllLoaded reports completion, Clear empties it.
- What a mod could do: Preload a mod's textures before a stage or editor opens to avoid hitches.
- Suggested Luau API: `game.textures.preload(list)`, `game.textures.allLoaded()`
- Value / difficulty: low value / easy difficulty.
- How far to trust it: Unchecked. Whether the game's own stage transitions call it is not shown.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cTexturePreload::cTexturePreload` | 0x007b07e0 | 0x007b08a0 | exact | src/game/SPEngine/SPGraphicsTextureUtilities.cpp:1892 |
| `SP::cTexturePreload::PreloadTextureList` | 0x007b1de0 | 0x007b1ea0 | exact | src/game/SPEngine/SPGraphicsTextureUtilities.cpp:2337 |
| `SP::cTexturePreload::AllLoaded` | 0x007b19c0 | 0x007b1a80 | equivalent | - |
| `SP::cTexturePreload::Clear` | 0x007b1950 | 0x007b1a10 | exact | src/game/SPEngine/SPGraphicsTextureUtilities.cpp:2267 |

**Build a texture from raw images or DXT data**

- What the game does: WriteImageDataAsTexture takes a mip chain of images (raw format 2, DXT1, DXT3, DXT5) and creates a texture. SP_RegisterImagesAsTexture wraps it with an owner and an async flag. DXTCompress and cDXTCompressJobData::RunJob compress image data on a job.
- What a mod could do: Create a texture at runtime from decoded image data (custom decal or skin) and register it under a new key.
- Suggested Luau API: `game.textures.fromImages(images, {format='DXT5', async=false})`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Unchecked. The Img and ImgVec struct layouts are not fully read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::WriteImageDataAsTexture` | 0x007aff00 | 0x007affc0 | exact | src/game/SPEngine/SPGraphicsTextureUtilities.cpp:1719 |
| `SP::RegisterImagesAsTexture` | 0x007b10d0 | 0x007b1190 | equivalent | src/game/SPEngine/SPGraphicsTextureUtilities.cpp:2115 |
| `SP::DXTCompress` | 0x007b1710 | 0x007b17d0 | exact | src/game/SPEngine/SPGraphicsTextureUtilities.cpp:2227 |
| `SP::cDXTCompressJobData::RunJob` | 0x007afe10 | 0x007afed0 | exact | src/game/SPEngine/SPGraphicsTextureUtilities.cpp:1690 |
| `SP::cDXTCompressJobData::DXTCompressRow` | 0x007afb70 | 0x007afc30 | equivalent | src/game/SPEngine/SPGraphicsTextureUtilities.cpp:1630 |

### Render targets, capture and the frame

**Render-to-texture capture triggered by a game message**

- What the game does: cRTTCapture::HandleCaptureMessage first asks the app whether capture is allowed; if not it forwards the message and returns, otherwise it allocates a 0x140-byte raster, sets up a render target and a completion job, and takes a snapshot. TakeSnapshot takes view, resolution, cube flag, flags and an SH flag; CaptureCubeMap captures six faces; TileCapture::Capture renders tiles; RegisterListener hooks listeners. Message 0x12d74a2 is posted from a capture-related path (line 1078; the enclosing function is uncertain).
- What a mod could do: Trigger snapshots or cube maps from script (thumbnails, photo mode) and react when a capture finishes.
- Suggested Luau API: `game.render.snapshot{ view=..., size=512, cube=true }`, `ribosome.on('render.capture.done', fn)`
- Value / difficulty: low value / hard difficulty.
- How far to trust it: Verified in code for the entry path. Which message id triggers HandleCaptureMessage is not shown. Whether a script can call it from every app state is unestablished; threading must be checked.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cRTTCapture::HandleCaptureMessage` | 0x0076c210 | 0x0076c280 | equivalent | src/game/SPEngine/_at_00760000.cpp:2023 |
| `cRTTCapture::TakeSnapshot` | 0x0076bc50 | 0x0076bcc0 | equivalent | src/game/SPEngine/_at_00760000.cpp:1857 |
| `CaptureCubeMap76ba` | 0x0076ba30 | 0x0076baa0 | equivalent | src/game/SPEngine/_at_00760000.cpp:1812 |
| `TileCapture::Capture` | 0x0076ce50 | 0x0076cec0 | equivalent | src/game/SPEngine/_at_00760000.cpp:2212 |
| `RegisterListener (cRTTCapture)` | 0x0076acd0 | 0x0076ad40 | equivalent | src/game/SPEngine/_at_00760000.cpp:1544 |
| `capture-related function that is near the post of 0x12d74a2 (enclosing name uncertain)` | 0x0076d7d0 | 0x0076d840 | exact | src/game/SPEngine/_at_00760000.cpp:2361 |

**Cube-map capture and spherical-harmonic lighting from a point**

- What the game does: CaptureCubeMap renders the scene into six faces from a position and rotation (CaptureSceneViews, cViewer::UpdateTransforms). PrefilterCube filters each face into 25 SH coefficients; SHFromCubeMap sums the faces and can dump the result under a name. CoordToIndex, IndexToCoord and WrapCubeFace do the sampling math. Face order map {5,1,4,0,3,2}.
- What a mod could do: Capture an environment probe at a point for a reflection or lighting effect, or read the SH coefficients a point receives.
- Suggested Luau API: `ribosome.render.captureCubeMap{pos=..., size=128, flip=false}`
- Value / difficulty: low value / medium difficulty.
- How far to trust it: Unchecked. SH order and dump format are inferred, and whether the dump writes files is unconfirmed. Capture changes renderer state and must not run mid-frame without care.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::CaptureCubeMap` | 0x006e4210 | 0x006e4280 | equivalent | src/game/SPEngine/SPGraphicsCubeMapCapture.cpp:553 |
| `SP::CaptureSceneViews` | 0x006e3100 | 0x006e3170 | equivalent | src/game/SPEngine/SPGraphicsCubeMapCapture.cpp:398 |
| `SP::cViewer::UpdateTransforms` | 0x006e3000 | 0x006e3070 | exact | src/game/SPEngine/SPGraphicsCubeMapCapture.cpp:385 |
| `SP::PrefilterCube` | 0x006e2b50 | 0x006e2bc0 | equivalent | src/game/SPEngine/SPGraphicsCubeMapCapture.cpp:307 |
| `SP::SHFromCubeMap` | 0x006e51b0 | 0x006e5220 | equivalent | src/game/SPEngine/SPGraphicsCubeMapCapture.cpp:711 |
| `SP::CoordToIndex` | 0x00684bf0 | 0x00684bb0 | exact | src/game/SPEngine/SPCubeMapUtilities.cpp:15 |
| `SP::IndexToCoord` | 0x00684c50 | 0x00684c10 | exact | src/game/SPEngine/SPCubeMapUtilities.cpp:32 |
| `SP::WrapCubeFace` | 0x00684ca0 | 0x00684c60 | equivalent | src/game/SPEngine/SPCubeMapUtilities.cpp:44 |

**Named render targets and their getters**

- What the game does: cGraphicsSystem creates render targets with fixed names (SplatterRTT, AnimGIFExportRTT, EditGIFExportRTT, AORTT, BakeInfoRTT, NMapSpecRTT, FinalBakedRTT, SmallFinalBakedRTT, DepthTexture, ShadowRTT, ShadowBlurTexture, CameraSnapshot, LargeThumbnailRTT, ThumbnailBoundsRect, BakeBuffers, EffectsBuffers) and creates them lazily through getters returning textures or rect ids.
- What a mod could do: Read the camera snapshot or shadow texture for a mod's effect, or find a render target by name for a custom post effect.
- Suggested Luau API: `game.render.target('CameraSnapshot')` returning a texture handle
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Name-only; names only, bodies not read. Getters are lazy and may create resources on first call, so they must run on the render thread at a safe stage.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cGraphicsSystem::InitSplatterTexture` | 0x007a52f0 | 0x007a53b0 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:1048 |
| `SP::cGraphicsSystem::InitAOTexture` | 0x007a54b0 | 0x007a5570 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:1100 |
| `SP::cGraphicsSystem::InitDepthTexture` | 0x007a5730 | 0x007a57f0 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:1180 |
| `SP::cGraphicsSystem::InitShadowTexture` | 0x007a57d0 | 0x007a5890 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:1198 |
| `SP::cGraphicsSystem::InitSnapshotTexture` | 0x007a5900 | 0x007a59c0 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:1232 |
| `SP::cGraphicsSystem::InitLargeThumbnailTexture` | 0x007a5990 | 0x007a5a50 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:1249 |
| `SP::cGraphicsSystem::InitBakeBuffer` | 0x007a5f70 | 0x007a6030 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:1302 |
| `SP::cGraphicsSystem::GetSplatterTexture` | 0x007a5aa0 | 0x007a5b60 | exact | match/synth/lazy_member_ptr_getter_vcall.cpp |
| `SP::cGraphicsSystem::GetAOTexture` | 0x007a5ad0 | 0x007a5b90 | exact | match/synth/lazy_member_ptr_getter_vcall.cpp |
| `SP::cGraphicsSystem::GetShadowTexture` | 0x007a5c40 | 0x007a5d00 | exact | match/synth/lazy_init_getter_member.cpp |
| `SP::cGraphicsSystem::GetCameraSnapshotRectID` | 0x007a5e00 | 0x007a5ec0 | exact | match/synth/lazy_pair_getter.cpp |
| `SP::cGraphicsSystem::GetRectID` | 0x007a4b10 | 0x007a4bd0 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:816 |
| `SP::cGraphicsSystem::GetBufferRectID` | 0x007a68c0 | 0x007a6980 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:1402 |

**Render-target manager: page allocation, texture handles and capture**

- What the game does: cRTTManager allocates render-target pages (AllocateNewPage, default count 2 from property 0x11322a0, page property 0x1132287), returns texture handles and rects (GetTexture, GetTextureHandle, GetRect, GetScaledRect, GetAB), finds and releases pages, handles capture messages (OnCaptureMessage; listener tag 0x3d037f1 registered in Init) and fills sprites (FillSprite). RTTBigJob runs a large batch job.
- What a mod could do: Read a render-target texture (minimap, screenshot tool) or tune how many RTT pages are kept.
- Suggested Luau API: `game.render.getRenderTarget(name)`, `game.render.setRttPages(n)`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Unchecked. A page-count change probably needs a restart; the capture payload is not decoded.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cRTTManager::Init` | 0x0076f050 | 0x0076f0c0 | equivalent | src/game/SPEngine/SPGraphicsRTTManager.cpp:1032 |
| `SP::cRTTManager::AllocateNewPage` | 0x0076e110 | 0x0076e180 | exact | src/game/SPEngine/SPGraphicsRTTManager.cpp:703 |
| `SP::cRTTManager::GetTexture` | 0x0076dbb0 | 0x0076dc20 | exact | src/game/SPEngine/SPGraphicsRTTManager.cpp:558 |
| `SP::cRTTManager::GetRect` | 0x0076dc00 | 0x0076dc70 | equivalent | src/game/SPEngine/SPGraphicsRTTManager.cpp:567 |
| `SP::cRTTManager::ReleasePage` | 0x0076d9e0 | 0x0076da50 | equivalent | src/game/SPEngine/SPGraphicsRTTManager.cpp:492 |
| `OnCaptureMessage` | 0x0076db00 | 0x0076db70 | exact | src/game/SPEngine/SPGraphicsRTTManager.cpp:527 |
| `SP::cRTTManager::FillSprite` | 0x0076dd60 | 0x0076ddd0 | exact | match/slices/s0076db40/s0076db40.cpp |
| `SP::cRTTManager::RTTBigJob` | 0x0076f280 | 0x0076f2f0 | equivalent | src/game/SPEngine/SPGraphicsRTTManager.cpp:1059 |

**Capture-mode flags**

- What the game does: Byte flags on cGraphicsSystem say whether a cubemap, snapshot or impostor capture is in progress. Getters read them; setters set CapturingCubemap and CurrentlyCapturingImpostor. GetBufferTexture is also in this group.
- What a mod could do: Hide a mod's HUD or skip expensive work while the game captures a thumbnail or snapshot.
- Suggested Luau API: `game.render.isCapturing()` returning a table of booleans
- Value / difficulty: low value / easy difficulty.
- How far to trust it: Unchecked. Offsets not decoded. Read-only is the safe form; setting the flags could corrupt a capture.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cGraphicsSystem::GetBufferTexture` | 0x007a4c30 | 0x007a4cf0 | exact | match/synth/thiscall_byte_getter.cpp |
| `SP::cGraphicsSystem::CurrentlyCapturingCubemap` | 0x007a4c40 | 0x007a4d00 | exact | match/synth/thiscall_byte_getter.cpp |
| `SP::cGraphicsSystem::CurrentlyCapturingSnapshot` | 0x007a4c50 | 0x007a4d10 | exact | match/synth/thiscall_byte_getter.cpp |
| `SP::cGraphicsSystem::CurrentlyCapturingImpostor` | 0x007a4c60 | 0x007a4d20 | exact | match/synth/thiscall_byte_setter.cpp |
| `SP::cGraphicsSystem::CapturingCubemap` | 0x007a4c70 | 0x007a4d30 | exact | match/synth/thiscall_byte_setter.cpp |

**Per-frame hook points in the graphics system**

- What the game does: UpdateManagers runs each frame; it also flushes caches when an app flag changes and updates the lighting, texture, material and model managers. UpdateRendering calls the renderer and effects updates with the frame delta and runs debug draw if its property (0x64574ab) is set.
- What a mod could do: Run a mod tick with the engine's frame delta.
- Suggested Luau API: `ribosome.on('frame', function(dt) ... end)`
- Value / difficulty: low value / easy difficulty.
- How far to trust it: Verified in code. api.md lists task.wait with 'until the next frame' but no frame event, and the reviewer believes Ribosome has a frame hook already through Direct3D; that was not confirmed here. Value is low because of that. The debug draw function is UpdateDebugDraw, not SP::cDebugDraw::Update.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cGraphicsSystem::UpdateManagers` | 0x007a4d90 | 0x007a4e50 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:927 |
| `SP::cGraphicsSystem::UpdateRendering` | 0x007a5290 | 0x007a5350 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:1034 |
| `SP::cDebugDraw::Update` | 0x007a4e40 | 0x007a4f00 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:948 |

**Render layers, info flags and pre and post render jobs**

- What the game does: The renderer keeps a sorted list of cILayer objects. SetLayer (sorted insert under a lock, takes layer, number and flags), ClearLayer, Layer and LayerInfoAtIndex manage them; SetInfoFlags, ClearInfoFlags and GetInfoFlags hold per-layer flags. AddPreRenderJob and AddPostRenderJob are partial placeholders in the source (return a != 0 only), so job behaviour is unsupported; RemovePostRenderJob has a real body. Render, Flush and RenderSettings run and gate the frame.
- What a mod could do: Hide a layer or read the layer list for a debug view. Adding a custom pass is not supported by the code checked.
- Suggested Luau API: Hook-level only: `game.render.setLayer(layerObj, number, flags)`
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Verified in code for SetLayer only. Layer names are not known. Luau callbacks on the render thread are not safe.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cRenderer::SetLayer` | 0x007602a0 | 0x00760340 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:1331 |
| `SP::cRenderer::SetInfoFlags` | 0x0075e130 | 0x0075e1d0 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:877 |
| `SP::cRenderer::Layer` | 0x0075e090 | 0x0075e130 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:865 |
| `SP::cRenderer::LayerInfoAtIndex` | 0x0075e3b0 | 0x0075e450 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:935 |
| `SP::cRenderer::AddPreRenderJob` | 0x0075f640 | 0x0075f6e0 | equivalent | src/game/SPEngine/SPGraphicsRenderer.cpp:1152 |
| `SP::cRenderer::AddPostRenderJob` | 0x0075f510 | 0x0075f5b0 | equivalent | src/game/SPEngine/SPGraphicsRenderer.cpp:1146 |
| `SP::cRenderer::RemovePostRenderJob` | 0x0075f8a0 | 0x0075f940 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:1173 |
| `SP::cRenderer::Render` | 0x00760450 | 0x007604f0 | equivalent | src/game/SPEngine/SPGraphicsRenderer.cpp:1358 |
| `SP::cRenderer::Flush` | 0x0075db00 | 0x0075dba0 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:659 |
| `RendererImpl::RenderSettings` | 0x0075de80 | 0x0075df20 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:800 |

**Gamma and shader setup at startup**

- What the game does: SetGamma sets output gamma. InitShaders builds the shader set and sets the instancing flag (property 0x668d4fa1) from device capabilities (caps byte at 0xd4). Init, Start, Update and Flip set up and run the renderer.
- What a mod could do: Change gamma or read whether hardware instancing is on, for a brightness option or graphics report.
- Suggested Luau API: `game.render.setGamma(g)`
- Value / difficulty: low value / easy difficulty.
- How far to trust it: Unchecked. A runtime gamma change may need the settings saved and the device reset.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cRenderer::SetGamma` | 0x0075dc20 | 0x0075dcc0 | equivalent | src/game/SPEngine/SPGraphicsRenderer.cpp:710 |
| `SP::cRenderer::InitShaders` | 0x0075dca0 | 0x0075dd40 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:737 |
| `SP::cRenderer::Init` | 0x0075e830 | 0x0075e8d0 | equivalent | src/game/SPEngine/SPGraphicsRenderer.cpp:975 |
| `SP::cRenderer::Start` | 0x0075f030 | 0x0075f0d0 | exact | src/game/SPEngine/SPGraphicsRenderer.cpp:1090 |

**Procedural disc, box and sphere mesh generators**

- What the game does: CreateDiscMesh takes a radius and segment count and, despite its name, emits a sphere-like ring grid through mesh-builder vtable calls. CreateBoxMesh takes min and max corners. EmitSphere takes radius, z-scale, counts and a flag.
- What a mod could do: Generate simple geometry at runtime (markers, selection outlines, placeholders) with no asset file.
- Suggested Luau API: `local m = game.mesh.sphere{ radius=1, segments=16, subdiv=2 }`
- Value / difficulty: low value / medium difficulty.
- How far to trust it: Verified in code for CreateDiscMesh. A mesh-builder (IVt) object is needed and no Ribosome object wraps it yet.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `CreateDiscMesh` | 0x0071c9e0 | 0x0071ca50 | equivalent | src/game/SPEngine/_at_00710000.cpp:2662 |
| `CreateBoxMesh` | 0x0071cde0 | 0x0071ce70 | equivalent | src/game/SPEngine/_at_00710000.cpp:2762 |
| `EmitSphere` | 0x0071d550 | 0x0071d5e0 | equivalent | src/game/SPEngine/_at_00710000.cpp:2854 |

**Render instance set: message flag and element values**

- What the game does: cRenderInstanceSet::OnMessage handles message 0x044EDD9C by setting mFlag130 and returning true. SetElement, SetColor, ClearElements, GetRange, Tick154 and RenderRange give a set of render instances per-element values and colours.
- What a mod could do: Tint or drive values for a group of instances.
- Suggested Luau API: `game.render.setInstanceColor(set, index, r, g, b, a)` (speculation from names)
- Value / difficulty: low value / medium difficulty.
- How far to trust it: Verified only for OnMessage. The meaning of mFlag130 is unknown and the set's owner is in another batch.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cRenderInstanceSet::OnMessage` | 0x006f3ec0 | 0x006f3f30 | exact | src/game/SPEngine/_at_006f0000.cpp:866 |
| `cRenderInstanceSet::SetElement` | 0x006f40b0 | 0x006f4120 | exact | src/game/SPEngine/_at_006f0000.cpp:925 |
| `cRenderInstanceSet::SetColor` | 0x006f4100 | 0x006f4170 | exact | src/game/SPEngine/_at_006f0000.cpp:941 |
| `cRenderInstanceSet::RenderRange` | 0x006f41e0 | 0x006f4250 | exact | src/game/SPEngine/_at_006f0000.cpp:991 |
| `cRenderInstanceSet::Tick154` | 0x006f4020 | 0x006f4090 | exact | src/game/SPEngine/_at_006f0000.cpp:911 |

**Renderer debug entries cheat**

- What the game does: cRendererCheat::Execute takes an index, a hex flag value and an optional name (4 or 5 arguments). It grows an entry table to the index, sets an enable byte when there is room and stores the flag and name. Entries are 0x40 bytes (enable byte, flags, wide-string name).
- What a mod could do: Add or toggle renderer debug options from a script, for example to show a buffer while a mod is tested.
- Suggested Luau API: `game.debug.setRendererFlag(id, hexFlags, name)`
- Value / difficulty: low value / medium difficulty.
- How far to trust it: Unchecked. The cheat's command name is not in the batch, the table's owner is not recovered, and what each flag toggles is unknown.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cRendererCheat::Execute` | 0x00688570 | 0x00688510 | exact | src/game/SPEngine/_at_00680000.cpp:2578 |

### Culling and spatial queries

**Frustum test for spheres**

- What the game does: cFrustumCull builds a frustum from the world-to-clip matrix (UpdateFromWorldToClipMatrix) and tests a bounding sphere against it (FrustumTestSphere), returning a mask of planes the sphere is in or out of.
- What a mod could do: Ask whether a point or sphere is in the camera's view, for culling, selection or AI that acts only on visible objects.
- Suggested Luau API: `render.inView(center, radius)`
- Value / difficulty: medium value / easy difficulty.
- How far to trust it: Unchecked. Uses the current view; calls must respect the render thread's view state.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cFrustumCull::UpdateFromWorldToClipMatrix` | 0x006ffe00 | 0x006ffe90 | equivalent | src/game/SPEngine/SPGraphicsFrustumCull.cpp:137 |
| `SP::cFrustumCull::FrustumTestSphere` | 0x00700120 | 0x007001b0 | equivalent | src/game/SPEngine/SPGraphicsFrustumCull.cpp:185 |

**Hierarchical grid of objects for spatial queries**

- What the game does: cHierGrid is a multi-level grid. Add inserts an object with radius and position at a level chosen from its size, Update moves it, Clear and Shutdown remove objects, Init sets origin, size and levels. Cell ids are split with GetParentChildInfo and ChildCellIDs.
- What a mod could do: Fast nearby-object queries. A mod could build its own index with the same layout.
- Suggested Luau API: `local near = spatial.query(pos, radius)`
- Value / difficulty: low value / medium difficulty.
- How far to trust it: Unchecked. This is the renderer's index; whether it holds gameplay objects or only render objects is unconfirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cHierGrid::Add` | 0x00703700 | 0x00703790 | equivalent | src/game/SPEngine/SPGraphicsHierGrid.cpp:1355 |
| `SP::cHierGrid::Update` | 0x00703b60 | 0x00703bf0 | equivalent | src/game/SPEngine/SPGraphicsHierGrid.cpp:1379 |
| `SP::cHierGrid::Clear` | 0x00702af0 | 0x00702b80 | equivalent | src/game/SPEngine/SPGraphicsHierGrid.cpp:1061 |
| `SP::cHierGrid::Init` | 0x00704260 | 0x007042f0 | equivalent | src/game/SPEngine/SPGraphicsHierGrid.cpp:1576 |
| `SP::cHierGrid::Shutdown` | 0x00704060 | 0x007040f0 | equivalent | src/game/SPEngine/SPGraphicsHierGrid.cpp:1516 |
| ``anonymous namespace'::GetParentChildInfo` | 0x00700b70 | 0x00700c00 | exact | src/game/SPEngine/SPGraphicsHierGrid.cpp:321 |
| ``anonymous namespace'::ChildCellIDs` | 0x00700bb0 | 0x00700c40 | exact | src/game/SPEngine/SPGraphicsHierGrid.cpp:328 |

### Shaders

**Generated pixel and vertex shader source from fragment flags**

- What the game does: The pixel-shader generator builds HLSL text from fragment declarations (GenerateInputStruct, GenerateCurrentStruct, GenerateOutputStruct, AddPixelFragmentDeclarations) and compiles it through GeneratePixelShader, cached by key (GetGeneratedPixelShader). The vertex side does the same (WriteVSFragments, AddFragmentDeclarations, ClearVSFragment). cFragmentShader::Write serialises the cache.
- What a mod could do: Add a named HLSL fragment so a material can use it, or dump the generated source for a material to debug it.
- Suggested Luau API: `shaders.registerFragment{name=..., hlsl=..., inputs=...}`, `shaders.dumpSource(material)`
- Value / difficulty: low value / hard difficulty.
- How far to trust it: Unchecked. The generator is complex, the fragment table layout is partly mapped, and added fragments could break the shader cache.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ``anonymous namespace'::GeneratePixelShader` | 0x006fb310 | 0x006fb3a0 | equivalent | src/game/SPEngine/SPGraphicsFragmentPS.cpp:868 |
| ``anonymous namespace'::GetGeneratedPixelShader` | 0x006fb5c0 | 0x006fb650 | equivalent | src/game/SPEngine/SPGraphicsFragmentPS.cpp:875 |
| ``anonymous namespace'::AddPixelFragmentDeclarations` | 0x006fb1b0 | 0x006fb240 | equivalent | src/game/SPEngine/SPGraphicsFragmentPS.cpp:861 |
| `SP::WriteVSFragments` | 0x006fe430 | 0x006fe4c0 | equivalent | src/game/SPEngine/SPGraphicsFragmentVS.cpp:428 |
| ``anonymous namespace'::AddFragmentDeclarations` | 0x006fe960 | 0x006fe9f0 | equivalent | src/game/SPEngine/SPGraphicsFragmentVS.cpp:595 |
| `SP::ClearVSFragment` | 0x006ff680 | 0x006ff710 | exact | src/game/SPEngine/SPGraphicsFragmentVS.cpp:816 |
| `cFragmentShader::Write` | 0x006fcf90 | 0x006fd020 | equivalent | src/game/SPEngine/SPGraphicsFragmentShader.cpp:63 |

### Physics: impulses, collisions and queries

**Apply a physics impulse to a space object**

- What the game does: cGonzagoPhysics::ApplyImpulse(object, impulse, scaleByMass) applies a velocity change to the object's Havok rigid body: it sets motion type 1 if needed, optionally multiplies by the body's mass, activates the entity and applies the vector (or adds to the object's cDebugBehavior velocity when one is registered). Mode 1 stores the impulse in a table entry instead.
- What a mod could do: Knock creatures or buildings around, launch objects, push on hit or on an event. Combined with Ribosome's combat hit events this gives knockback.
- Suggested Luau API: `ribosome.physics.applyImpulse(obj, x, y, z)`
- Value / difficulty: high value / medium difficulty.
- How far to trust it: Verified in code (reviewer read ApplyImpulse and the mode-0 helper FUN_00b54340). Needs the cGonzagoPhysics instance and a cSpatialObject pointer. Mode 1 is inferred.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cGonzagoPhysics::ApplyImpulse` | 0x00b452f0 | 0x00b453f0 | exact | src/game/SPGonzago/_at_00b40000.cpp:3710 |

**Turn creature collisions on and off per object**

- What the game does: EnableCreatureCollisions and DisableCreatureCollisions: in mode 0 a helper (FUN_00b544c0 or FUN_00b544f0) clears or sets bit 0x80 in the object's flags at +0x50 and refreshes its collision filter (FUN_00b4d8e0); in mode 1 they edit a field (+0x38 and +0x3c) of the object's entry in a hash table at gHashOwner+0x58.
- What a mod could do: Let a creature pass through terrain or other creatures in a scripted scene and restore collisions afterwards.
- Suggested Luau API: `ribosome.physics.setCreatureCollisions(obj, true|false)`
- Value / difficulty: medium value / easy difficulty.
- How far to trust it: Verified in code. Which objects count as creatures is inferred from the name, and which mode is active at runtime is unknown.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cGonzagoPhysics::EnableCreatureCollisions` | 0x00b453a0 | 0x00b454a0 | exact | src/game/SPGonzago/_at_00b40000.cpp:3743 |
| `SP::cGonzagoPhysics::DisableCreatureCollisions` | 0x00b45410 | 0x00b45510 | exact | src/game/SPGonzago/_at_00b40000.cpp:3768 |

**Ignore collisions between two objects for a time**

- What the game does: IgnoreCollisions in mode 0 forwards the time to FUN_00b57bf0. In mode 1 it looks up both objects, computes a pair key (FUN_00b3d700) and writes a float into a pair table; the decompile writes the key rather than the time, so this part is unreliable.
- What a mod could do: Let one object clip through another for a few seconds, for example during placement or a scripted action.
- Suggested Luau API: `ribosome.physics.ignoreCollisions(a, b, seconds)`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Partly verified. Mode 0 was not read, mode 1 is unreliable, and expiry was not traced.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cGonzagoPhysics::IgnoreCollisions` | 0x00b4c600 | 0x00b4c700 | equivalent | src/game/SPGonzago/_at_00b40000.cpp:6239 |

**Ray, sphere and shape sweeps against world, terrain and nouns**

- What the game does: InitWorld and InitWorld2 set up a query record. RaySphere is a ray-versus-sphere test with scale. SweepWorld is a single ray-versus-sphere test that fills a hit record, not a full world sweep. SweepSphereVsTerrain uses GetObjectsInCapsule and a mask whose bits skip object types, and returns a cSweepResult with a hit distance. SweepSphereVsNoun sweeps against a noun, TracePlanetPath walks a path along a planet surface, ProbeShape pushes a shape out of overlaps. Two ray helpers (FUN_00af4870 along a direction, FUN_00af3e50 with water bias) sit beside them.
- What a mod could do: Ray casts for placing objects on terrain, line of sight, ground height at a point, finding a nearby noun.
- Suggested Luau API: `game.raycast(origin, dir, maxDist)`, `game.sweepSphere(pos, dir, radius)`, `game.groundHeight(x, z)`
- Value / difficulty: high value / hard difficulty.
- How far to trust it: Verified in code for RaySphere, SweepWorld, InitWorld and SweepSphereVsTerrain. Result structs (0xd0 bytes or more) and the stub World struct are partly guessed, the file name SweepQueries.cpp is a placeholder, and mask bits are per object type (bit 4 skips type 0, others unread). The reviewer kept the value high because a script raycast is much wanted, but wrapping is hard.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SweepSphereVsTerrain` | 0x00af7c60 | 0x00af7be0 | equivalent | src/game/SPGonzago/SweepQueries.cpp:2391 |
| `SweepSphereVsNoun` | 0x00af82e0 | 0x00af8260 | equivalent | src/game/SPGonzago/SweepQueries.cpp:2510 |
| `TracePlanetPath` | 0x00af6bf0 | 0x00af6b70 | equivalent | src/game/SPGonzago/SweepQueries.cpp:2118 |
| `ProbeShape` | 0x00af5b40 | 0x00af5ac0 | equivalent | src/game/SPGonzago/SweepQueries.cpp:1790 |
| `RaySphere` | 0x00af16f0 | 0x00af1670 | equivalent | src/game/SPGonzago/SweepQueries.cpp:621 |
| `SweepWorld` | 0x00af17f0 | 0x00af1770 | equivalent | src/game/SPGonzago/SweepQueries.cpp:654 |
| `InitWorld` | 0x00af1570 | 0x00af14f0 | exact | src/game/SPGonzago/SweepQueries.cpp:573 |
| `InitWorld2` | 0x00af1610 | 0x00af1590 | exact | src/game/SPGonzago/SweepQueries.cpp:595 |
| `FUN_00af4870 (ray along a direction)` | 0x00af4870 | 0x00af47f0 | equivalent | src/game/SPGonzago/SweepQueries.cpp:1429 |
| `FUN_00af3e50 (ray with water bias)` | 0x00af3e50 | 0x00af3dd0 | equivalent | src/game/SPGonzago/SweepQueries.cpp:1312 |

**Surface mover drives objects along the planet**

- What the game does: cSurfaceMover::Update returns early if speed is zero or the mover is inactive; in mode 0 it pushes velocity and angular velocity into the object's direction and angular direction and builds a quaternion.
- What a mod could do: Set a mover's velocity or spin for objects that slide or roll on the planet surface.
- Suggested Luau API: `ribosome.surfaceMover.setVelocity(obj, vx, vy, vz)`
- Value / difficulty: low value / medium difficulty.
- How far to trust it: Unchecked. Only mode 0 was read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSurfaceMover::Update` | 0x00b46660 | 0x00b46760 | equivalent | src/game/SPGonzago/_at_00b40000.cpp:4063 |

**Debug behaviour that drives a Havok body toward a target**

- What the game does: cDebugBehavior holds a rigid body. SetEnabled sets a blend rate (1 / fRate), a flag and a float at +0x68 (1.0 enabled, 0.1 disabled). Update blends the target toward the owner's relative transform (0.5 per step, snapping at 0.001 and 0.999). UpdateTransform sets position, rotation, velocity and motion type 1; SetTransform stores a target and can snap; AddVelocity adds to the stored velocity scaled by mfScale. cDebugBehaviorThunk registers a listener by id.
- What a mod could do: Drag, throw or position a physics object, for example a custom grabber.
- Suggested Luau API: `physics.drag(object, target)`, `physics.setVelocity(object, v)`
- Value / difficulty: medium value / medium difficulty.
- How far to trust it: Unchecked. It is compiled into retail but whether a normal game path uses it is unknown; the meaning of +0x68 is guessed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cDebugBehavior::SetEnabled` | 0x00aef390 | 0x00aef310 | exact | src/game/SPGonzago/_at_00ae0000.cpp:348 |
| `cDebugBehavior::Update` | 0x00aef410 | 0x00aef390 | equivalent | src/game/SPGonzago/_at_00ae0000.cpp:360 |
| `cDebugBehavior::UpdateTransform` | 0x00aef330 | 0x00aef2b0 | exact | src/game/SPGonzago/_at_00ae0000.cpp:335 |
| `cDebugBehavior::SetTransform` | 0x00aef530 | 0x00aef4b0 | exact | src/game/SPGonzago/_at_00ae0000.cpp:389 |
| `cDebugBehavior::AddVelocity` | 0x00aef570 | 0x00aef4f0 | exact | src/game/SPGonzago/_at_00ae0000.cpp:400 |
| `cDebugBehaviorThunk::Init` | 0x00aef2c0 | 0x00aef240 | exact | src/game/SPGonzago/_at_00ae0000.cpp:305 |
| `cDebugBehaviorThunk::Shutdown` | 0x00aef2d0 | 0x00aef250 | exact | src/game/SPGonzago/_at_00ae0000.cpp:311 |

**Locomotive controller contact mass scaling**

- What the game does: cHavokLocomotiveController::HandleConfirmedContact, when enabled, takes the two bodies of a confirmed contact, orders them so the controller's own body is first, and sets an inverse-mass scaling for the contact (stored value at +0x20). AddToWorld, SetEnabled, SetPosition and a per-step update (FUN_00aef6b0) manage the body in the Havok world.
- What a mod could do: Change how strongly a walking or driving body is pushed by others, or read its contacts.
- Suggested Luau API: `ribosome.on('locomotive.contact', fn)`, `locomotive.setContactScale(x)`
- Value / difficulty: medium value / hard difficulty.
- How far to trust it: Name-only; judged from names, not read. Which creatures or vehicles use this controller is not confirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cHavokLocomotiveController::HandleConfirmedContact` | 0x00aef610 | 0x00aef590 | equivalent | src/game/SPGonzago/_at_00ae0000.cpp:416 |
| `cHavokLocomotiveController::AddToWorld` | 0x00aef6e0 | 0x00aef660 | exact | src/game/SPGonzago/_at_00ae0000.cpp:471 |
| `cHavokLocomotiveController::SetEnabled` | 0x00aef750 | 0x00aef6d0 | exact | src/game/SPGonzago/_at_00ae0000.cpp:492 |
| `cHavokLocomotiveController::SetPosition` | 0x00aef7e0 | 0x00aef760 | exact | src/game/SPGonzago/_at_00ae0000.cpp:514 |
| `cHavokLocomotiveController::FUN_00aef6b0 (per-step update)` | 0x00aef6b0 | 0x00aef630 | exact | src/game/SPGonzago/_at_00ae0000.cpp:463 |

### Not useful for mods

- Bounding box transform: BoundingBox::TransformBy transforms a physics bounding box by a transform; Matrix3_Abs takes a matrix's absolute value. Kept as reference only, no mod use. Functions: `cSPBoundingBox::Transform` (0x00409dd0).
- Render-target allocation for the shadow and effect passes: Helpers in the shadow and RTT code (cRTTManager::AddClearJob, a shadow world update helper) allocate and clear named render targets and feed the frame's pass list. Kept as reference only, no mod use. Functions: `SP::cRTTManager::AddClearJob` (0x0076dee0), `ShadowWorld update helper` (0x0077f980).
- Entity membership callbacks: Two listener callbacks (FUN_00b4f3e0, FUN_00b4f420) check whether a listener reference is active and the entity is linked to it, then add the entity to or remove it from a list in the entity's property slot 4; the second also checks an enabled flag. Kept as reference only, no mod use. Functions: `FUN_00b4f3e0 (listener add)` (0x00b4f3e0), `FUN_00b4f420 (listener remove)` (0x00b4f420).
- Effects file open and load: OpenEffectsFile (0x00a72cd0) is called by the cheat's -edit path and 'file:sub' splitter (0x00a72f70); it opens the effect file in the effect editor, not a load of resources. The cited source file is the world-update slice, which does not contain it. Nothing to load a mod effects file.
- Debug draw gate: UpdateDebugDraw only computes a debug radius from camera distance; the 0x64574ab gate does nothing a modder can see.
- Blob shadow toggle and transforms: Cited line 513 in SPBlobShadow.cpp is OwnPtrV1::Reset at 0x0041d870, not a property read; the finding's claim does not match the code.
- Snapshot capture flag on the colour store: Only sets one byte inside the colour store; no modder use.
- Effects model dispatch with additional material: Judged by name and signatures only: internal model/material dispatch, no mod-facing parameters. Nothing a script author could use.
- Light effect substructures: Judged by name and signatures only: internal light-effect substructures, no usable interface. Nothing a script author could use.
- Swarm map sampling and material tables: Judged by name and signatures only: internal map sampling tables. Nothing a script author could use.
- Split controller instance updates: Judged by name and signatures only: internal split controller update. Nothing a script author could use.
- Volume effect state and slice generation: Judged by name and signatures only: internal volume slice generation. Nothing a script author could use.
- Effect event tree and object accessors: Judged by name and signatures only: internal event tree accessors. Nothing a script author could use.
- Model splitter and static buffer draw dispatch: Judged by name and signatures only: internal splitter and draw dispatch. Nothing a script author could use.
- Shader preview objects and shader slot state: Judged by name and signatures only: internal shader preview slots. Nothing a script author could use.
- Swarm field node insertion: Judged by name and signatures only: internal swarm field node insert. Nothing a script author could use.
- Async load queue: Judged by name and signatures only: internal async load queue plumbing. Nothing a script author could use.
- Decode DXT and reduce colour: Judged by name and signatures only: DXT decode helper, not useful to a script. Nothing a script author could use.
- Animated GIF export: Judged by name and signatures only: GIF export is internal tool plumbing and needs a render-thread setup; judged by name only. Nothing a script author could use.
- Wu colour quantizer with dithering and remap: Judged by name and signatures only: colour quantiser, generic algorithm. Nothing a script author could use.
- Spherical harmonic lighting rotation: Judged by name and signatures only: spherical-harmonic rotation math helper. Nothing a script author could use.
- Mesh texture-coordinate baking: Judged by name and signatures only: mesh UV baking internals. Nothing a script author could use.
- UV chart packing into a texture atlas: Judged by name and signatures only: atlas packing internals. Nothing a script author could use.
- Convert engine meshes into RenderWare meshes and build BSP and KD trees: Judged by name and signatures only: engine to RenderWare mesh conversion internals. Nothing a script author could use.
- Build runtime model meshes and bone transform arrays from arena data: Judged by name and signatures only: runtime model arena build internals. Nothing a script author could use.
- Immediate-mode buffer draw batching: Judged by name and signatures only: immediate-mode batching internals. Nothing a script author could use.
- Mesh clustering, decimation and UV chart generation: Judged by name and signatures only: mesh clustering internals. Nothing a script author could use.
- Mesh write and primitive lookup: Judged by name and signatures only: mesh write internals. Nothing a script author could use.
- Arrowhead mesh creation: Judged by name and signatures only: single arrowhead mesh builder, debug only. Nothing a script author could use.
- Static vertex buffers and named vertex formats: Judged by name and signatures only: static buffer internals. Nothing a script author could use.
- View manager world layers and message handlers: Judged by name and signatures only: view manager internals with no mod-facing parameters. Nothing a script author could use.
- Shader profile selection and shader-version strings: Judged by name and signatures only: shader profile string selection, no mod use. Nothing a script author could use.
- Fragment shader cache write: Judged by name and signatures only: shader cache write internals. Nothing a script author could use.
- Effects cheat: single-effect test with position, scale and model or texture override: Merged into the effects manager console cheat finding (same cEffectCheat::ParseLine function).

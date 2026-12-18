## Interface, camera and input

This part of the game covers the cameras in each stage, raw keyboard and mouse state, cursors, the HUD, tooltips, dialogs, menus, the layout-driven UI framework, the tutorial hint system and some developer tools that still ship in the code. The camera and tuning findings are the cheapest to use because they are plain fields or exact functions. Modders could script views and cinematics, react to zoom, show custom notices, meters, tooltips and dialogs, and turn hints on or off. Almost all findings are read from the decompiled code only and were not run in the game, so each section states how far it can be trusted. Addresses are 0x-prefixed Spore (first) and Galactic Adventures (second) addresses.

### Best first

- Terrain camera tuning (distance, pitch, mouse sensitivity from a camera VarMap): high value, easy; settings are VarMap keys read by name (default_distance, pitch, mouse sensitivities); the pitch y-sensitivity factor needs a check in game.
- Switching among existing camera controllers by name or index: high value, medium; most manager functions are exact in both builds; registering new controllers is unverified.
- Smooth orbit camera (zoom levels, saved positions, clip planes, subject and look-at messages): high value; the most direct way to script views and cinematics.
- Zoom-changed message in the space planet camera: medium value; lets a mod react to zoom, for example to hide HUD at close range.
- Relationship values between empires: high value, easy; the manager calls are simple and a script could read any pair and its events.
- Play/pause toggle and the counted game-time pause gate: high value, easy; needs balanced increments and decrements.
- Feedback event log (post, restart, edit, history): high value, medium; extends the notices that ui.message already shows.
- Generic property editor and property dump over any property list: high value, medium; shows tuning values live and could write them back.
- Hint system triggers (trigger, untrigger, enable, disable by trigger id): medium value; a mod could show or silence tutorials.
- Custom tooltips and tooltip timing: medium value; show text over any UI window, and tuning floats set the delays.

### Camera controllers, zoom and effects

How the game's cameras are chosen and driven, and what a script could read or change.

**Named camera controllers and switching between them**

- What the game does: cCameraManager keeps a hash map from controller id to a factory, plus the list of built controllers. SetActiveController picks one by name and SetActiveControllerByIndex by position. UpdateFromControllerProperties refreshes the active one from property values. HandleMessage forwards messages to the active controller, and message 0xf62def with a matching id calls the controller's update hook. RegisterController adds a controller with its display name.
- What a mod could do: Add a new camera controller, switch to it, or read the active camera's name and index.
- Suggested Luau API: `game.camera.setController(name|index), game.camera.activeName(), game.camera.register(name, factory)`
- Value / difficulty: high / medium. Access: call, hook, message.
- Trust: verification level "code". Read from code only. The factory signature is inferred from the hash map value type. Registering new controllers is unverified; switching among existing ones is supported by the code.
- Data from the source: Message 0xf62def is the camera update dispatch. Controller ids are 32-bit hashes; the 'camera config' property group maps type ids to factories.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCameraManager::SetActiveController | 0x007c6110 | 0x007c61b0 | exact | src/game/SPEngine/SPAppCameraManager.cpp:185 |
| SP::cCameraManager::SetActiveControllerByIndex | 0x007c6420 | 0x007c64c0 | exact | src/game/SPEngine/SPAppCameraManager.cpp:305 |
| SP::cCameraManager::UpdateFromControllerProperties | 0x007c6200 | 0x007c62a0 | exact | src/game/SPEngine/SPAppCameraManager.cpp:232 |
| SP::cCameraManager::HandleMessage | 0x007c6610 | 0x007c66b0 | exact | src/game/SPEngine/SPAppCameraManager.cpp:350 |
| SP::cCameraManager::RegisterController | 0x007c7270 | 0x007c7310 | equivalent | src/game/SPEngine/SPAppCameraManager.cpp:648 |
| SP::cCameraManager::LoadControllers | 0x007c6b80 | 0x007c6c20 | equivalent | src/game/SPEngine/SPAppCameraManager.cpp:568 |
| eastl::hash_map<unsigned int,SP::cICameraController * (__cdecl*)(SP::cPropertyList *),eastl::hash<unsigned int>,eastl::equal_to<unsigned int>,eastl::allocator,0>::operator[] | 0x007c3a90 | 0x007c3b60 | exact | src/game/SPEngine/SmallFunctions.cpp:357 |

**Smooth orbit and follow camera: zoom levels, rotation, saved slots and limits**

- What the game does: cSmoothCameraController is the main third-person camera. Keyboard keys send requests to HandleRequest: zoom in and out, rotate left and right, reset rotation, and jump to the max or min zoom. It keeps a list of zoom levels with matching fields of view, clip planes, pitch limits and edge constraints. SaveCameraPosition and RestoreCameraPosition store and recall saved positions by index. Subject and look-at positions arrive as messages and are blended into the camera path on Update. Reset returns it to defaults and ConfigUpdated reloads its settings from properties.
- What a mod could do: Save and recall camera views, change zoom levels or clip planes, follow a custom subject point, or drive the camera from a cinematic script by sending subject and look-at messages.
- Suggested Luau API: `game.camera.zoomTo(level), game.camera.rotateStep(dir), game.camera.saveSlot(i), game.camera.restoreSlot(i), game.camera.setSubject(x, y, z), game.camera.setLookAt(x, y, z), game.camera.setClipPlanes(near, far)`
- Value / difficulty: high / medium. Access: hook, call, message, write-field.
- Trust: verification level "code". Read from code only; not run in game. Request ids are hashed names, so the mapping to human names is partly inferred. Some addresses in this controller are equivalent rather than exact. Saved slots and clip-plane limits were not opened in review.
- Data from the source: Key codes: 0xbc, 0xbe, 0xbb, 0xbd (the comma, period, equals and minus keys). Request ids (hashed names): 0x0101b52d and 0x0101b52f (orientation step left and right), 0x0101b527 (keyboard zoom), 0xcca298c4 (zoom level +1) and 0x2ca298e9 (zoom level -1), 0xcca2977c (max zoom), 0x2ca2978b (reset rotation). Message ids: 0x101b534 (subject target), 0x101b537 (subject current and target), 0x101b541 and 0x101b542 (look-at), 0x101b543 and 0x101d576 (relative orientation). Message 0x101b541 and 0x101b542 set a debug flag. The FOV getter at 007dbd40 is a different function (see the UFO tuning finding).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSmoothCameraController::HandleRequest | 0x007dc340 | 0x007dc400 | exact | src/game/SPEngine/SPAppSmoothCamera.cpp:563 |
| SP::cSmoothCameraController::OnKeyDown | 0x007dbc30 | 0x007dbcf0 | exact | src/game/SPEngine/SPAppSmoothCamera.cpp:337 |
| SP::cSmoothCameraController::HandleMessage | 0x007db950 | 0x007dba10 | exact | src/game/SPEngine/SPAppSmoothCamera.cpp:763 |
| SP::cSmoothCameraController::Update | 0x007dd070 | 0x007dd130 | equivalent | src/game/SPEngine/SPAppSmoothCamera.cpp:862 |
| SP::cSmoothCameraController::UpdateSubjectMotion | 0x007dc260 | 0x007dc320 | equivalent | src/game/SPEngine/SPAppSmoothCamera.cpp:545 |
| SP::cSmoothCameraController::SaveCameraPosition | 0x007dbea0 | 0x007dbf60 | exact | src/game/SPEngine/SPAppSmoothCamera.cpp:419 |
| SP::cSmoothCameraController::RestoreCameraPosition | 0x007dbf20 | 0x007dbfe0 | exact | src/game/SPEngine/SPAppSmoothCamera.cpp:437 |
| SP::cSmoothCameraController::SetCurrentZoomLevel | 0x007dbfe0 | 0x007dc0a0 | equivalent | src/game/SPEngine/SPAppSmoothCamera.cpp:459 |
| SP::cSmoothCameraController::SetZoomDuration | 0x007dbd90 | 0x007dbe50 | exact | src/game/SPEngine/SPAppSmoothCamera.cpp:384 |
| SP::cSmoothCameraController::StopMotion | 0x007dbe50 | 0x007dbf10 | exact | src/game/SPEngine/SPAppSmoothCamera.cpp:407 |
| SP::cSmoothCameraController::SetZoomLevels | 0x007df6a0 | 0x007df760 | exact | src/game/SPEngine/SPAppSmoothCamera.cpp:1255 |
| SP::cSmoothCameraController::SetClipPlanes | 0x007df6d0 | 0x007df790 | exact | src/game/SPEngine/SPAppSmoothCamera.cpp:1262 |
| SP::cSmoothCameraController::SetPitchAngles | 0x007df230 | 0x007df2f0 | equivalent | src/game/SPEngine/SPAppSmoothCamera.cpp:1204 |
| SP::cSmoothCameraController::SetEdgeConstraints | 0x007df330 | 0x007df3f0 | exact | src/game/SPEngine/SPAppSmoothCamera.cpp:1216 |
| SP::cSmoothCameraController::ConfigUpdated | 0x007dd880 | 0x007dd940 | equivalent | src/game/SPEngine/SPAppSmoothCamera.cpp:986 |
| SP::cSmoothCameraController::Reset | 0x007de7d0 | 0x007de890 | exact | src/game/SPEngine/SPAppSmoothCamera.cpp:1093 |

**Terrain camera distance, pitch and sensitivity tuning**

- What the game does: The terrain camera controller keeps its settings in a camera VarMap. ReloadZoomProgram reads default_distance, pitch, mouse_rotate_sensitivity_x and _y and mouse_scroll_sensitivity from the VarMap, converts pitch and rotation to radians, and writes distance and height_above_water back. LoadZoomProgram loads a zoom program handle. RunCameraScript runs the zoom program. KeysHeld reads key state for camera keys, and HandleMouse takes mouse input.
- What a mod could do: Change the default camera distance, pitch or mouse sensitivity from a script, or add a camera-changing mode. A mod could set a fixed camera for a cutscene by setting the VarMap values.
- Suggested Luau API: `game.camera.terrain.set('default_distance', 40) / game.camera.terrain.get('pitch')`
- Value / difficulty: high / easy. Access: read-field, write-field, tuning.
- Trust: verification level "code". Read from source only; not tried in game. The mouse_rotate_sensitivity_y conversion uses 0.17453292 in the source, which is ten times the degree factor used for the x axis. That looks like a decompilation or copy slip and should be checked in game before a mod relies on it. Member names in the body are guesses, not header offsets.
- Data from the source: VarMap keys: 'default_distance', 'distance', 'height_above_water', 'pitch', 'mouse_rotate_sensitivity_x', 'mouse_rotate_sensitivity_y', 'mouse_scroll_sensitivity'. Degrees to radians factor 0.017453292.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTerrainCameraController::ReloadZoomProgram | 0x00b108b0 | 0x00b10810 | equivalent | src/game/SPTerrain/SPTerrainCameraController.cpp:489 |
| SP::cTerrainCameraController::RunCameraScript | 0x00b0f270 | 0x00b0f1d0 | exact | match/slices/s00b0f270/s00b0f270_lifted.cpp |
| cTerrainCameraController::LoadZoomProgram | 0x00b11870 | 0x00b117c0 | exact | src/game/SPTerrain/_at_00b11160.cpp:55 |
| cTerrainCameraController::KeysHeld | 0x00b0f9a0 | 0x00b0f900 | exact | src/game/SPTerrain/_at_00b0f9a0.cpp:95 |
| cTerrainCameraController::HandleMouse | 0x00b0fe90 | 0x00b0fdf0 | equivalent | src/game/SPTerrain/SPTerrainCameraController.cpp:360 |

**Zoom state, mouse wheel speed and zoom-changed message**

- What the game does: Zoom is computed from the planet's minimum altitude plus a tuning offset, adjusted by planet-camera state. GetMouseWheelSpeed scales wheel input. UpdateZoom runs each frame and includes an approach ramp that uses the UFO kinesthetics tuning. SendZoomChangedMessage posts a zoom-changed message when the value changes.
- What a mod could do: React to zoom changes (for example to hide HUD at close range), read the current zoom distance, or change how far the wheel moves the camera.
- Suggested Luau API: `ribosome.on('camera.zoomChanged', fn); camera.zoom()`
- Value / difficulty: medium / medium. Access: event, read-field, tuning.
- Trust: verification level "code". The message ID and the exact trigger rule were not checked; not tried in game. Wheel and zoom are per-controller, so the planet and galaxy controllers differ.
- Data from the source: Zoom-changed message sent from SendZoomChangedMessage; message ID is not recovered in the batch text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpacePlanetCameraController::GetCurrentZoom | 0x010187c0 | 0x01018660 | exact | src/game/SPGonzago/SPSolarSystemCameraController.cpp:1945 |
| SP::cSPSpacePlanetCameraController::GetMouseWheelSpeed | 0x01017e80 | 0x01017d20 | exact | src/game/SPGonzago/SPSolarSystemCameraController.cpp:1839 |
| SP::cSPSpacePlanetCameraController::UpdateZoom | 0x0101b670 | 0x0101b520 | equivalent | src/game/SPGonzago/SPSolarSystemCameraController.cpp:2678 |
| SP::cSPSpacePlanetCameraController::SendZoomChangedMessage | 0x0101ad50 | 0x0101ac00 | equivalent | src/game/SPGonzago/SPSolarSystemCameraController.cpp:2396 |
| SP::cDefaultCameraController::UpdateMouseWheel | 0x0101aea0 | 0x0101ad50 | equivalent | src/game/SPGonzago/SPSolarSystemCameraController.cpp:2437 |
| SP::cSPSpacePlanetCameraController::GetReferenceHeight | 0x01017bb0 | 0x01017a50 | exact | src/game/SPGonzago/SPSolarSystemCameraController.cpp:1754 |

**Space camera follow with damping and snap**

- What the game does: C::update positions the camera each frame. It reads the camera and its near and far clip values, computes the length of the vector to the target and the current length, and eases the current length toward a target with a factor of 0.4 and a speed constant. It snaps when a test flag is set, and recalculates the offset direction.
- What a mod could do: Change follow distance, damping or clip planes for cutscenes or custom views.
- Suggested Luau API: `game.camera.setClip(near, far) ; ribosome.on('camera.update', fn(dt))`
- Value / difficulty: medium / hard. Access: write-field, hook, call.
- Trust: verification level "code". Complete but not byte-identical. Several fields are unnamed. Not tested in game.
- Data from the source: Near and far clip fields f310 and f314; damping factor 0.4; speed constant g156d1fc

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| C::update (camera follow) | 0x00bc3700 | 0x00bc3880 | complete-not-exact | src/game/SPGonzago/_at_00bc0000.cpp:3092 |

**Mouse-drag camera controller**

- What the game does: cMouseCameraController handles a mouse drag: Begin records the anchor point, StartDrag and Update move the camera from the drag, SetConfigValue changes a setting by id, and ConfigUpdated reloads settings from properties. A helper converts a quaternion to a matrix.
- What a mod could do: Change drag sensitivity or behaviour from a mod, or drive the camera from a drag gesture that the mod generates.
- Suggested Luau API: `game.camera.mouseDrag.begin(x, y), game.camera.mouseDrag.setSensitivity(v)`
- Value / difficulty: medium / medium. Access: call, write-field.
- Trust: verification level "unchecked". Read from code only. Drag and sensitivity semantics are inferred from function names and body. The batch name for Begin and StartDrag do not match the source; the addresses are from the TSV.
- Data from the source: Config value ids are uint32 hashes passed to SetConfigValue.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cMouseCameraController::Begin | 0x007d9bd0 | 0x007d9c90 | equivalent | src/game/SPEngine/SPAppMouseCamera.cpp:359 |
| cMouseCameraController::StartDrag | 0x007da910 | 0x007da9d0 | equivalent | src/game/SPEngine/SPAppMouseCamera.cpp:538 |
| cMouseCameraController::Update | 0x007da9f0 | 0x007daab0 | equivalent | src/game/SPEngine/SPAppMouseCamera.cpp:561 |
| cMouseCameraController::SetConfigValue | 0x007d9c40 | 0x007d9d00 | equivalent | src/game/SPEngine/SPAppMouseCamera.cpp:373 |
| SP::cMouseCameraController::ConfigUpdated | 0x007d9460 | 0x007d9520 | equivalent | src/game/SPEngine/SPAppMouseCamera.cpp:277 |

**Viewer camera: transform, clip planes, viewport**

- What the game does: cViewer wraps the camera. It can return the camera basis and position, return or set the full transform, read the field of view and aspect ratio, set the near and far clip planes, set the viewport and view window, and set the aspect ratio.
- What a mod could do: Read the player camera position and direction; set clip planes for a mod's camera tweak or screenshot.
- Suggested Luau API: `game.camera.position(), game.camera.setClip(near, far)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Trust: verification level "code". This is the viewer object; the batch does not show which viewer the player's view uses. Writing the transform could fight the game's camera update. Not tried in game. GetTransform body is empty in the decomp.
- Data from the source: camera basis: w, y, z, x axes; camera-to-world transform member mCameraToWorldTransform

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cViewer::GetCameraLocationInfo | 0x007c3d30 | 0x007c3e00 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:403 |
| SP::cViewer::GetTransform | 0x007c40f0 | 0x007c41c0 | equivalent | src/game/SPEngine/SPGraphicsViewer.cpp:509 |
| SP::cViewer::SetTransform | 0x00d2a980 | 0x00d2a980 | equivalent | - |
| SP::cViewer::GetFieldOfView | 0x007c40a0 | 0x007c4170 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:490 |
| SP::cViewer::GetAspectRatio | 0x007c40e0 | 0x007c41b0 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:503 |
| SP::cViewer::SetNearClip | 0x007c4ba0 | 0x007c4c70 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:608 |
| SP::cViewer::SetFarClip | 0x007c4bc0 | 0x007c4c90 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:612 |
| SP::cViewer::SetViewport | 0x007c4a60 | 0x007c4b30 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:563 |
| SP::cViewer::SetViewWindow | 0x007c4b00 | 0x007c4bd0 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:582 |
| SP::cViewer::SetAspectRatio | 0x007c4b50 | 0x007c4c20 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:593 |
| SP::cViewer::UpdateTransformsInternal | 0x007c4940 | 0x007c4a10 | equivalent | src/game/SPEngine/SPGraphicsViewer.cpp:541 |

**World to screen projection**

- What the game does: cViewer::ProjectPoint maps a world point to screen coordinates using the viewer's transform and projection.
- What a mod could do: Draw labels or markers over creatures, buildings or planets; place mod UI next to a world object.
- Suggested Luau API: `game.camera.project(worldPos) returns x, y, visible`
- Value / difficulty: medium / medium. Access: call.
- Trust: verification level "code". Body not read in full, so the output range and the visibility test are unconfirmed. Not tried in game. Decomp body is an empty stub; real behaviour unverified.
- Data from the source: viewport rectangle (r.mLeft, r.mTop, width, height)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cViewer::ProjectPoint | 0x007c4180 | 0x007c4250 | equivalent | src/game/SPEngine/SPGraphicsViewer.cpp:513 |
| SP::cViewer::SetViewport | 0x007c4a60 | 0x007c4b30 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:563 |

**Screen to world picking (cursor rays)**

- What the game does: Four functions are meant to turn screen or cursor coordinates into a world line or ray (GetWorldLineFromScreenCoords, GetWorldLineFromCursor, GetWorldRayFromScreenCoords, GetWorldRayFromCursor). In this decompile each one is a stub that returns false, and the TSV marks them exact, so the matching build appears to do the same.
- What a mod could do: Click-to-pick a creature or building, if picking is live in the shipped build.
- Suggested Luau API: `game.camera.rayFromCursor() (only after the picking path is found)`
- Value / difficulty: medium / hard. Access: call.
- Trust: verification level "code". The stub bodies return false, so the live picker is probably somewhere else (or the game does not pick this way). The exact status means the stub matches the binary, not that it works. Needs an in-game check before any mod relies on it. Not tried in game. Decomp source shows empty stubs; real behaviour unverified.
- Data from the source: out vectors cSPVector3 (start and end or origin and direction)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cViewer::GetWorldRayFromCursor | 0x007c4900 | 0x007c49d0 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:537 |
| SP::cViewer::GetWorldLineFromCursor | 0x007c46f0 | 0x007c47c0 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:529 |
| SP::cViewer::GetWorldLineFromScreenCoords | 0x007c4510 | 0x007c45e0 | equivalent | src/game/SPEngine/SPGraphicsViewer.cpp:525 |
| SP::cViewer::GetWorldRayFromScreenCoords | 0x007c4730 | 0x007c4800 | equivalent | src/game/SPEngine/SPGraphicsViewer.cpp:533 |

**Secondary viewers and render-to-target**

- What the game does: Each cViewer can bind a render target (SetRenderTarget with an RTT rect id, optionally setting the viewport), begin an update (BeginUpdate) and copy between targets (Copy). cViewer::Init creates the camera from a default init.
- What a mod could do: Render a second view (a mini-map or a preview) into a texture for a mod's UI.
- Suggested Luau API: `game.render.viewTo(rtt, camera)`
- Value / difficulty: low / hard. Access: call.
- Trust: verification level "unchecked". The dev name for 007c4dd0 conflicts with its source comment; the source comment is used here. Not tried in game.
- Data from the source: cRenderTargetRectID (page id and alloc id); viewport rect

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cViewer::SetRenderTarget | 0x007c4be0 | 0x007c4cb0 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:616 |
| SP::cViewer::BeginUpdate | 0x007c4fd0 | 0x007c5080 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:718 |
| SP::cViewer::Copy | 0x007c50b0 | 0x007c5160 | equivalent | src/game/SPEngine/SPGraphicsViewer.cpp:747 |
| SP::cViewer::Init | 0x004b8c10 | 0x004b9180 | exact | src/game/SPEngine/SPGraphicsViewer.cpp:275 |
| SP::cSPEditorPhysicsWorld::Init | 0x007c4dd0 | 0x007c4ea0 | equivalent | src/game/SPEngine/SPGraphicsViewer.cpp:661 |

**Camera shake description with noise, duration and event hooks**

- What the game does: cShakeDescription reads a shake definition from a stream (flags, duration fields, two int vectors, a byte and a count). It builds a noise source (cNoiseSource::Init) and uses random ranges (FUN_00abda70 picks a value between lo and hi bounds). At run time the shake accumulates a timer (FUN_00abdbb0), handles events (FUN_00abdb70 accepts event 0x101 for an amplitude and 4 for a scale), and can start based on a trigger (FUN_00abdb20).
- What a mod could do: Trigger a camera shake from a game event (an explosion, a creature landing, a hit). Tune amplitude and duration in the shake file.
- Suggested Luau API: `game.camera.shake({ amplitude = 0.4, duration = 0.8 }) or ribosome.on('shake.start', fn)`
- Value / difficulty: medium / medium. Access: event, call, tuning.
- Trust: verification level "code". Field meanings (which offset is amplitude, which is duration) are inferred from the reader and event handler, not named. Whether the shake is applied to the main game camera is not confirmed. No game testing. Field meanings come from the function bodies, not from the header; link to the main camera is unproven.
- Data from the source: Shake description fields at offsets +0x0c, +0x10, +0x14, +0x18 and +0x2c (int vectors), +0x40, +0x44 (byte), +0x48. Event IDs 0x101 and 4.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Eff::FUN_00abdb70 (shake event handler) | 0x00abdb70 | 0x00abda60 | exact | src/game/Swarm/ShakeDescription.cpp:245 |
| Eff::FUN_00abdbb0 (shake step) | 0x00abdbb0 | 0x00abdaa0 | equivalent | src/game/Swarm/ShakeDescription.cpp:260 |
| FUN_00abd9c0 (shake description reader) | 0x00abd9c0 | 0x00abd8b0 | exact | src/game/Swarm/ShakeDescription.cpp:184 |
| cNoiseSource::Init | 0x00abe110 | 0x00abe040 | partial | src/game/Swarm/ShakeDescription.cpp:413 |
| FUN_00abe010 (shake object factory) | 0x00abe010 | 0x00abdf40 | exact | src/game/Swarm/ShakeDescription.cpp:378 |

**Camera state serialization**

- What the game does: Read and Write serialize the solar camera controller state into the save stream.
- What a mod could do: Persist custom camera settings in a save, or detect which camera state is saved.
- Suggested Luau API: `save.extra('camera', tbl)`
- Value / difficulty: low / medium. Access: read-field, write-field.
- Trust: verification level "unchecked". Stream field layout not recovered; not tried in game.
- Data from the source: Save stream of the solar camera controller.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCameraControllerSolarSystem::Write | 0x01017290 | 0x01017130 | exact | src/game/SPGonzago/SPSolarSystemCameraController.cpp:1480 |
| SP::cSPCameraControllerSolarSystem::Read | 0x01017300 | 0x010171a0 | exact | src/game/SPGonzago/SPSolarSystemCameraController.cpp:1488 |

**The 'camera' console cheat: list, set and render type**

- What the game does: The camera cheat prints the current controller, lists every controller with its id and description, sets a controller by name (error if no such camera), and takes a renderType option.
- What a mod could do: Debug the camera from the console; list the controllers a mod has added.
- Suggested Luau API: `Covered by game.camera.list()`
- Value / difficulty: low / easy. Access: call.
- Trust: verification level "unchecked". Read from code only.
- Data from the source: Cheat name 'camera'. Options: -set, -list, -renderType. Error text 'No such camera'.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| 'anonymous namespace'::cCameraCheat::Execute | 0x007c6750 | 0x007c67f0 | equivalent | src/game/SPEngine/SPAppCameraManager.cpp:482 |

### Raw input, hotkeys and cursors

Key and mouse state, the game's own key handling, and the mouse cursor.

**Raw keyboard and mouse state**

- What the game does: cLocalInputState keeps a bitfield of held keys (up to kLastKey), a modifier state, mouse button states, and drag start position. OnKeyDown, OnKeyUp, OnMouseDown and OnMouseUp update it, and Reset clears it. Also: cLocalInputState.OnMouseWheel stores the three wheel values passed to it in two float fields of the input state object. The window's OnMouseWheel returns false, so the window layer does not consume the event.
- What a mod could do: Check whether a key or mouse button is held (for example, shift-drag), or track a drag from its start point.
- Suggested Luau API: `game.input.isDown(key), game.input.dragStart()`
- Value / difficulty: medium / easy. Access: read-field, hook.
- Trust: verification level "unchecked". Key code constants and the modifier bit layout were not read. Hotkeys already exist in Ribosome, so overlap should be checked. Not tried in game.
- Data from the source: mKeys bitfield (32 bits per word, index key/32); kLastKey; mouse buttons from kMouseButtonFirst; mDragButton, mDragStart x and y, mMouseDownModifiers

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cLocalInputState::OnKeyDown | 0x00697a50 | 0x00697a50 | exact | src/game/SPEngine/SPLocalInputState.cpp:66 |
| SP::cLocalInputState::OnKeyUp | 0x00697a80 | 0x00697a80 | exact | src/game/SPEngine/SPLocalInputState.cpp:75 |
| SP::cLocalInputState::OnMouseDown | 0x00697ab0 | 0x00697ab0 | exact | src/game/SPEngine/SPLocalInputState.cpp:84 |
| SP::cLocalInputState::OnMouseUp | 0x00697af0 | 0x00697af0 | exact | src/game/SPEngine/SPLocalInputState.cpp:98 |
| SP::cLocalInputState::UpdateModifiers | 0x006979c0 | 0x006979c0 | exact | src/game/SPEngine/SPLocalInputState.cpp:49 |
| SP::cLocalInputState::Reset | 0x00697980 | 0x00697980 | exact | src/game/SPEngine/SPLocalInputState.cpp:37 |
| SP::cLocalInputState::OnMouseWheel | 0x00697b20 | 0x00697b20 | exact | src/game/SPEngine/SmallFunctions.cpp:147 |
| EA::UTFWin::CustomWindow::OnMouseWheel | 0x006f2f20 | 0x006f2f90 | exact | src/game/SPEngine/SmallFunctions.cpp:276 |

**Global hotkeys for guide, asset browser, tribe panel and a Shift/Ctrl layer (Ribosome already has this, in part)**

- What the game does: KeyDownHandler is consulted for key presses. It first gives the current game mode's strategy a chance to consume the key, then handles H and slash (guide), B (asset browser), T (a panel posted by message), and a modifier layer. Key-specific actions post game messages rather than acting directly.
- What a mod could do: Add or replace hotkeys, or suppress one in a given mode by returning true from a hook. Listen to the messages posted to react when the guide, asset browser or tribe panel is requested.
- Suggested Luau API: `ribosome.onKey(fn) returning true to consume; ribosome.on('ui.guideRequested', fn)`
- Existing overlap: Ribosome already has hotkeys for a mod's own keys (this is about the game's own key handling, which is not exposed).
- Value / difficulty: medium / easy. Access: hook, event, message.
- Trust: verification level "unchecked". Modifier codes (mod 1, mod 2) are not identified. Several branches depend on window and mode state. Hotkey hooking may overlap Ribosome's existing hotkeys API. Code reading only; not tried in game.
- Data from the source: Keys: 0x48 H, 0xbf slash (guide); 0x42 B (asset browser); 0x54 T; 0x50 P, 0x43 C, 0x4c L, 0x53 S. Messages: 0x5120263 guide open request; 0x5b9ba6c guide already open; 0x5120264 asset browser request; 0x574f0a6 browser already open; 0x5120262 tribe panel request; 0x1cd20f0 posted for modifier code 2 with S. Game modes: 0x1654c01 creature, 0x1654c02 tribe, 0x1654c04 civ, 0x1654c05, 0x1654c10 app G.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| KeyDownHandler | 0x00b189c0 | 0x00b18900 | equivalent | src/game/SPGonzago/SPUISpace.cpp:5979 |

**Mouse coordinate mapping and screen-edge mouse message**

- What the game does: The UI keeps two scale factors, sMouseXScale and sMouseYScale. GetScaledMouse reads the cursor position and subtracts the canvas origin, then multiplies by the scale to get UI coordinates. ScreenToClient does the reverse: it divides by the scale and passes the result to the canvas. ScaleXY scales a point. PostMouseEdgeMsg posts a 32-byte payload under message id 0x01ee1001 to the message server when the mouse reaches a screen edge. DispatchMouseMsg answers message type 6 with a canvas call.
- What a mod could do: Convert between screen pixels and UI coordinates for a mod overlay, for example to draw on top of a window at the right place under high-DPI scaling. Listen to the edge message for edge-scroll behaviour.
- Suggested Luau API: `ui.screenToUI(x, y) -> ux, uy; ui.uiToScreen(ux, uy); ribosome.on('ui.mouseEdge', fn)`
- Value / difficulty: medium / easy. Access: call, read-field, event.
- Trust: verification level "code". The scale values are set elsewhere and their origin (DPI, window size) is not in this batch. Recent commits in this repo touch DPI scaling, so these values may be the place to check that work. Not tested.
- Data from the source: Globals sMouseXScale and sMouseYScale (set outside this batch). Message id 0x01ee1001 (mouse edge). Canvas methods c15, c31 and c15 used for the origin and the client point.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| GetScaledMouse | 0x00812f70 | 0x00813060 | exact | src/game/Spui/_at_00810000.cpp:796 |
| ScreenToClient | 0x00812ff0 | 0x008130e0 | exact | src/game/Spui/_at_00810000.cpp:814 |
| ScaleXY | 0x00813040 | 0x00813130 | exact | src/game/Spui/_at_00810000.cpp:825 |
| PostMouseEdgeMsg | 0x00812c90 | 0x00812d80 | equivalent | src/game/Spui/_at_00810000.cpp:762 |
| DispatchMouseMsg | 0x00812d00 | 0x00812df0 | exact | src/game/Spui/_at_00810000.cpp:781 |

**Drag and drop of files onto the game window**

- What the game does: cFileDropWin32 is an OLE drop target that the window registers. It accepts drag enter, over, leave and drop, takes the dropped data, releases the medium, and revokes the target on shutdown. Dropped data is passed to helper functions defined elsewhere.
- What a mod could do: Accept drag-and-drop of mod files, such as a creature or a package, onto the game window, and run an import.
- Suggested Luau API: `ribosome.on('file.dropped', fn(paths))`
- Value / difficulty: low / medium. Access: hook, event.
- Trust: verification level "unchecked". The consumer of the dropped data is not in this batch, and which screens accept drops is unknown. The window messages 0xd7 and 0xb1 are used without names. Not tested in game.
- Data from the source: OLE interface IDs at 0x014dd504 and 0x014dd514; window messages 0xd7 and 0xb1 sent during the drop.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cFileDropWin32::QueryInterface | 0x006bb830 | 0x006bb800 | exact | src/game/SPEngine/SPFiledropWin32.cpp:58 |
| cFileDropWin32 drag enter handler | 0x006bb8e0 | 0x006bb8b0 | exact | src/game/SPEngine/SPFiledropWin32.cpp:87 |
| cFileDropWin32 release of dropped data | 0x006bba40 | 0x006bba10 | exact | src/game/SPEngine/SPFiledropWin32.cpp:129 |
| cFileDropWin32 drop handler | 0x006bba70 | 0x006bba40 | exact | src/game/SPEngine/SPFiledropWin32.cpp:141 |

**Text-scripted input and UI state machines**

- What the game does: cStateMachineHost::ParseLine reads state-machine script lines. IncludeMachine loads another machine file, DeclareState adds a named state, DeclareMessage maps a name to a message id, and DeclareMenu maps a name to a menu id. Other lines are handled in the same function. The input manager's transitions are built from these.
- What a mod could do: Add a state, message or menu to the game's input or UI flow by writing a machine file, with no code change.
- Suggested Luau API: `ribosome.ui.loadMachine(path)`
- Value / difficulty: medium / medium. Access: read-field, tuning, message.
- Trust: verification level "code". Duplicate VA entry in the TSV (two rows for 00b1cca0). The helper addresses are in the file but not in the batch rows, so they are not listed as functions. (A duplicate TSV row for 00b1cca0 was collapsed.)
- Data from the source: Commands IncludeMachine, DeclareState, DeclareMessage, DeclareMenu; helper lookups GetEventType, GetEventMessage, GetEventKey, GetKeyModifier, GetObjectType, GetObjectFlag, FindState (VAs 00b19a90, 00b1a250, 00b19ef0, 00b19a50, 00b1a290, 00b19ad0, 00b19b10 in the file, outside this batch)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E259 | 0x00b1cca0 | 0x00b1cbe0 | equivalent | src/game/SPGonzago/SPGameInputManager.cpp:733 |

**Walk-around input message routing and states**

- What the game does: HandleMessage ignores the HUD when it is not active and routes three message ids (0x3f3eb2c, 0x17dab3f, 0x1a53705) away from walk-around, passes 0x2df01f2 through to clear the hover text when a mission card is present, and sends everything else to the creature-mode strategy. Init registers four input states: neutral, mouse moving, ban and inspect.
- What a mod could do: Add input handling or a new state to the walk-around mode, for example a custom key or a new inspect action.
- Suggested Luau API: `ribosome.on('input.walkaround', fn(message)); game.input.addWalkAroundState(name)`
- Value / difficulty: medium / medium. Access: message.
- Trust: verification level "unchecked". HandleMessage is partial, so the routing is less certain. Message meanings are not named. Code reading only; not tried in game.
- Data from the source: Message ids 0x3f3eb2c, 0x17dab3f, 0x1a53705, 0x2df01f2; state names "Walk around: neutral", "...mouse moving", "...ban", "...inspect"

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cWalkAroundInputStrategy::HandleMessage | 0x0107bf40 | 0x0107bf70 | partial | src/game/SPGonzago/SPWalkAroundInputStrategy.cpp:419 |
| SP::cWalkAroundInputStrategy::Init | 0x0107c4b0 | 0x0107c4e0 | equivalent | src/game/SPGonzago/SPWalkAroundInputStrategy.cpp:534 |
| SP::cWalkAroundInputStrategy::HandleSimulationUpdate | 0x0107c1e0 | 0x0107c210 | equivalent | src/game/SPGonzago/SPWalkAroundInputStrategy.cpp:454 |

**Named cursor table for the tribe and creature views**

- What the game does: RegisterCursors adds named cursors to a cursor table, each with an ID and a name. The names cover eating, fishing, gathering, stealing, attacking, healing, mating, dancing, domesticating, repairing, social actions, music pickups, planner and camera.
- What a mod could do: Replace cursor art by name, or add new cursor IDs for mod actions.
- Suggested Luau API: `game.cursors.add(id, name)`
- Value / difficulty: medium / easy. Access: call.
- Trust: verification level "unchecked". Cursor IDs are hashes. Whether all names are used at runtime is not checked. Code reading only; not tried in game.
- Data from the source: Cursor names such as cursor-eat-carcass, cursor-eat-fruit, cursor-eat-omni, cursor-fish, cursor-gather, cursor-steal, cursor_atk, cursor-heal, cursor-dance, cursor-mate, cursor_repair, cursor-domesticate, cursor-camera-translate, cursor-no-opt, cur-planner, cursor_social, cursor-more, cursor_pickup-maracas, cursor_pickup-horn, cursor_pickup-didgeridoo, cursor_pickup-axe, cursor_pickup-spears, cursor_pickup-torch, cursor-crg-give-grn.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUITCCCursorStrategy::cSPUITCCCursorStrategy | 0x00cce610 | 0x00cce790 | exact | src/game/SPGonzago/SPUITCCCursorStrategy.cpp:627 |

**Hover cursor and rollover choice for objects and tools**

- What the game does: UpdateCursorStrategy runs each frame when input is free and not in a tutorial mode. With a space tool active it shows a usable-target cursor over a valid object or a fallback. With the ban tool active it checks whether the object can be banned. Otherwise, with the default cursor, it picks a selection cursor, shows a rollover for tribute objects, a city hall or vehicle rollover, and a civ tool cursor when the civ tool is active. HideCityRollover and HideNonCursorAttachedRollovers clear rollovers.
- What a mod could do: Change which cursor shows for a given object or tool, or add a rollover for a custom object type.
- Suggested Luau API: `ribosome.on('cursor.hover', fn) returning a cursor name`
- Value / difficulty: medium / medium. Access: read-field, call, hook.
- Trust: verification level "unchecked". Cursor predicates are declared but not all bodies read. Code reading only; not tried in game.
- Data from the source: Cursor IDs 0xf6879190 (usable space target), 0x5ecbdffd (space tool fallback), 0xf212a38b (ban target), 0x1002 (default), 0x600cd69 (civ tool, camera translate). Predicates: IsSpaceToolActive, CanUseSpaceTool, IsBanToolActive, CanBan, IsTributeObject.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUITCCCursorStrategy::UpdateCursorStrategy | 0x00e35370 | 0x00e35320 | equivalent | src/game/SPGonzago/SPUITCCCursorStrategy.cpp:761 |
| cSPUITCCCursorStrategy::HideNonCursorAttachedRollovers | 0x00e35350 | 0x00e35300 | exact | src/game/SPGonzago/SPUITCCCursorStrategy.cpp:754 |
| HideCityRollover | 0x00e352c0 | 0x00e35270 | exact | src/game/SPGonzago/SPUITCCCursorStrategy.cpp:731 |

**Custom cursor loaded from a generated file**

- What the game does: C_801d80::f is a handler for a specific key (0x2393756). When that key is passed, it writes the cursor data from a stream to a file under a path it builds, then loads that file as a cursor with LoadCursorFromFile. It returns whether the load succeeded.
- What a mod could do: Swap the mouse cursor for a mod-supplied image by feeding it through the same path, for example for a themed UI.
- Suggested Luau API: `ui.setCursor(pngOrCurFilePath)`
- Value / difficulty: low / medium. Access: call.
- Trust: verification level "unchecked". The meaning of key 0x2393756 and the temp path builder (f_932580) are not identified. The function is partly understood. Not tested.
- Data from the source: Key 0x2393756 selects this path. LoadCursorFromFile at retail 0x008026b0 (outside this batch).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| C_801d80::f (cursor load from file) | 0x00802870 | 0x00802960 | exact | src/game/Spui/SPUIStringBinder.cpp:43 |

**Swap the mouse cursor by name and attach items to the cursor**

- What the game does: cSPUICursorManager registers cursors by numeric ID and name. AddStandardCursors installs the standard set (STD_*, cursor-*, alpha variants). SetLocalCursor and GetLocalCursor set and read the cursor for a window. SetCursorAttachment attaches a draggable item (cISPUICursorAttachment) that follows the mouse, and SetCursorVisibility hides or shows the cursor. OnMouseMove moves the cursor and any attachment.
- What a mod could do: Change the cursor when the mouse is over a mod's tool or a placement mode; show an item stuck to the cursor while placing something.
- Suggested Luau API: `ui.setCursor(name) / ui.attachToCursor(itemKey) / ui.clearCursorAttachment()`
- Value / difficulty: medium / medium. Access: call, write-field.
- Trust: verification level "unchecked". Static reading only. AddCursor is partial. Cursor art comes from resources, so mods would also need to ship cursor images. Not run in game.
- Data from the source: Cursor IDs and names: 0x1001 STD_None, 0x1005 STD_Center, 0x1004 STD_IBeam, 0x1006 cursor_link, 0x1007 STD_Help, 0x1008-0x100c STD_Size*, 0x100d cursor-dragselect, 0x1002 cursor-default, 0x1011 cursor-default-debug, 0x1003 cursor-wait, 0x1024 cursor-active-wait, 0x100e cursor-magicwand, 0x100f cursor-paint, 0x1010 cursor-eyedropper, 0x1012-0x101a cursor-default-alpha01..09, 0x101b-0x1023 STD_Center-alpha01..09.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUICursorManager::AddStandardCursors | 0x00802160 | 0x00802250 | exact | src/game/Spui/SPUICursorManager.cpp:729 |
| cSPUICursorManager::AddCursor | 0x00802050 | 0x00802140 | partial | src/game/Spui/SPUICursorManager.cpp:712 |
| cSPUICursorManager::SetLocalCursor | 0x00801bb0 | 0x00801cf0 | exact | src/game/Spui/SPUICursorManager.cpp:576 |
| cSPUICursorManager::GetLocalCursor | 0x008013c0 | 0x00801500 | exact | src/game/Spui/SmallFunctions.cpp:371 |
| cSPUICursorManager::SetCursorAttachment | 0x008017f0 | 0x00801930 | exact | src/game/Spui/SPUICursorManager.cpp:459 |
| cSPUICursorManager::SetCursorVisibility | 0x008013d0 | 0x00801510 | exact | src/game/Spui/SPUICursorManager.cpp:380 |
| cSPUICursorManager::OnMouseMove | 0x008016e0 | 0x00801820 | exact | src/game/Spui/SPUICursorManager.cpp:436 |
| cSPUICursorManager::Init | 0x008014c0 | 0x00801600 | exact | src/game/Spui/SPUICursorManager.cpp:405 |

**Rollover event flags and the cursor attachment**

- What the game does: Several rollover classes return fixed event-flag masks (cSPUIRolloverCityFlags, cSPUIRolloverVehicleFlags, cSPUIRolloverPropertyFlags). cSPUIRolloverCivCityVehicle::Init and SetPurposeIcon set the vehicle rollover and cursor purpose icon. CountRolloverRows counts rows in a property layout.
- What a mod could do: Change which events a rollover reacts to. Set a custom purpose icon for a vehicle cursor.
- Suggested Luau API: `ui.rollover.setPurposeIcon(icon) / ui.rollover.flags(kind)`
- Value / difficulty: low / easy. Access: read-field, write-field.
- Trust: verification level "unchecked". Read from the decompiled C++ only; not tested in the game. Flag bit meanings are not decoded here.
- Data from the source: Event flag masks are fixed return values. Purpose icon ID 0x338babf in the vehicle layout.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIRolloverCivRelationship::GetEventMask | 0x00e2a6a0 | 0x00e2a680 | exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:981 |
| cSPUIRolloverCivCityVehicle::GetEventMask | 0x00e2a690 | 0x00e2a670 | exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:975 |
| cSPUIRolloverPropertyFlags::GetEventFlags | 0x00e2a5f0 | 0x00e2a5d0 | exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:949 |
| cSPUIRolloverCivCityHall::Init | 0x00e2a550 | 0x00e2a530 | exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:922 |
| cSPUIRolloverCivCityVehicle::SetPurposeIcon | 0x00e2b4f0 | 0x00e2b4c0 | exact | match/slices/s00e2adb0/s00e2adb0.cpp |
| CountRolloverRows | 0x00e2a760 | 0x00e2a730 | exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:997 |

### Pause, windows and application state

Pause, quitting, settings, modal windows, movie recording and UI timing.

**Play/pause toggle and game-time pause gate**

- What the game does: on_play_pause_toggle reads the game time manager's pause flag, inverts it, stores the result in a UI property, and toggles the pause gate 0x4bf38a8 on game time. The Ban button (on_ban_content_button) sends 0x44eaa93 or 0x620222b depending on state.
- What a mod could do: Pause or resume the game from a script; detect a play/pause toggle; ask the game to ban-mode from script.
- Suggested Luau API: `game.pause() ; game.resume() ; game.isPaused() ; ribosome.on('ui.pause', fn)`
- Value / difficulty: high / easy. Access: call, write-field, event.
- Trust: verification level "code". Pause gates are counted (Inc/Dec); a mod must balance them or time stops. Not tried in game. The +0x48 pause flag offset is from the function body; the counting behaviour of FUN_00b32280 was not read.
- Data from the source: Pause gate 0x4bf38a8 (play/pause) and 0x4bf38a7 (ban mode). Flag 0x387d0a8 in property list 0x15fd918. Messages 0x44eaa93, 0x620222b.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIGlobalUIRootWinProc::on_play_pause_toggle | 0x00e01270 | 0x00e01240 | exact | src/game/SPGonzago/SPUIGlobalUI.cpp:1168 |
| cSPUIGlobalUIRootWinProc::on_ban_content_button | 0x00e009f0 | 0x00e009c0 | exact | src/game/SPGonzago/SPUIGlobalUI.cpp:828 |
| cSPUIGlobalUI::FindWindowByID | 0x00e012b0 | 0x00e01280 | exact | src/game/SPGonzago/SPUIGlobalUI.cpp:1180 |
| cSPUIGlobalUI::SetVisibility | 0x00e01350 | 0x00e01320 | exact | src/game/SPGonzago/SPUIGlobalUI.cpp:1206 |

**Quit path and save restrictions**

- What the game does: In the modal end handler (OnModalWindowEnd, 00e033d0), when the state is 9 the code asks the cheat manager to run the cheat string 'quit' at 0x014137f8. Save is blocked with messages 'Must leave planet to save' and 'Can not save during tutorial' (strings at SPUIGlobalUI.cpp:1001-1003, in OptObj::Ctor region).
- What a mod could do: Know when the game is about to quit from the pause flow; change save blocking rules.
- Suggested Luau API: `ribosome.on('game.quitRequested', fn) ; save.canSave()`
- Value / difficulty: medium / medium. Access: call, event, hook.
- Trust: verification level "unchecked". The save-block strings' enclosing function is not confirmed; they sit near OptObj::Ctor, so the cited function for them is unknown. The quit cheat is in OnModalWindowEnd per the line range. Not tried in game.
- Data from the source: Cheat string 'quit' (0x014137f8). Save-block string ids 0x2db6dad3 / 0x657c8d4 (leave planet), 0xb7b7acea / 0x6722c20 (tutorial). Debounce timer 1500 ms in OnModalWindowEnd.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIGlobalUIRootWinProc::OnModalWindowEnd | 0x00e033d0 | 0x00e033a0 | equivalent | src/game/SPGonzago/SPUIGlobalUI.cpp:2241 |
| cSPUIGlobalUIRootWinProc::DoMessage | 0x00e02580 | 0x00e02550 | equivalent | src/game/SPGonzago/SPUIGlobalUI.cpp:1724 |
| cSPUIGlobalUI::HandleMessage | 0x00e03f80 | 0x00e03f50 | equivalent | src/game/SPGonzago/SPUIGlobalUI.cpp:2743 |

**Root window message routing and HUD messages**

- What the game does: cSPUIGlobalUIRootWinProc::DoMessage and cSPUIGlobalUI::HandleMessage route UI messages to the right window and HUD element; FindWindowByID and SetVisibility look up or show a window by id. The global UI also owns the tooltip window (AllocAligned with 'UI/cSPUITooltipWinProc') and a network activity window (UI/NetworkActivityProc).
- What a mod could do: Find a window by id to inspect or change it; show or hide a HUD element; catch a UI message.
- Suggested Luau API: `ui.findWindow(id) ; ui.setVisible(id, bool)`
- Value / difficulty: medium / medium. Access: call, read-field, write-field.
- Trust: verification level "unchecked". Window ids are hashes and the names for each id are not recovered. Not tried in game.
- Data from the source: Window classes: UI/cSPUIGlobalOptions, Simulator/cSPUIGlobalUIRootWinProc, UI/cSPUITooltipWinProc, UI/NetworkActivityProc.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIGlobalUIRootWinProc::DoMessage | 0x00e02580 | 0x00e02550 | equivalent | src/game/SPGonzago/SPUIGlobalUI.cpp:1724 |
| cSPUIGlobalUI::HandleMessage | 0x00e03f80 | 0x00e03f50 | equivalent | src/game/SPGonzago/SPUIGlobalUI.cpp:2743 |
| cSPUIGlobalUI::FindWindowByID | 0x00e012b0 | 0x00e01280 | exact | src/game/SPGonzago/SPUIGlobalUI.cpp:1180 |
| cSPUIGlobalUI::SetVisibility | 0x00e01350 | 0x00e01320 | exact | src/game/SPGonzago/SPUIGlobalUI.cpp:1206 |

**Interface state transitions and fades**

- What the game does: cInterfaceState holds the current interface mode and its transitions. ResetDefaults resets them, UpdateTransition, UpdateFade (fade over time), UpdateSequence and UpdateAlpha step the transition, sequence and alpha values. Used for mode changes in the interface.
- What a mod could do: Hook interface transitions, or read the current fade state for a mod overlay.
- Suggested Luau API: `ribosome.ui.onTransition(fn)`
- Value / difficulty: low / easy. Access: hook, read-field.
- Trust: verification level "unchecked". Transition field names not decoded. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cInterfaceState::ResetDefaults | 0x00ddfaf0 | 0x00ddfaa0 | exact | src/game/SPGonzago/_at_00dd0000.cpp:2685 |
| cInterfaceState::UpdateFade | 0x00ddfef0 | 0x00ddfea0 | equivalent | src/game/SPGonzago/_at_00dd0000.cpp:2765 |
| cInterfaceState::UpdateSequence | 0x00de00e0 | 0x00de0090 | equivalent | src/game/SPGonzago/_at_00de0000.cpp:928 |
| cInterfaceState::UpdateAlpha | 0x00de0450 | 0x00de0400 | equivalent | src/game/SPGonzago/_at_00de0000.cpp:997 |

**UI timer scale for the main window**

- What the game does: MainWinTimer::GetScaledElapsed returns the elapsed time from the main window's stopwatch multiplied by the timer's scale field. Anything the UI animates from this timer runs at that scale.
- What a mod could do: Slow down or speed up UI animation for a mod (for example a slow-motion menu) by setting the timer's scale.
- Suggested Luau API: `ui.setAnimationTimeScale(0.5)`
- Value / difficulty: low / easy. Access: read-field, write-field.
- Trust: verification level "unchecked". It is assumed that only UI animations use this timer. Which systems read it is not confirmed in this batch. Not tested.
- Data from the source: Stopwatch field mScale on the timer object; GetElapsedTimeFloat from the stopwatch.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| MainWinTimer::GetScaledElapsed | 0x00813070 | 0x00813160 | exact | src/game/Spui/_at_00810000.cpp:832 |

**Drop shadow quality from app properties**

- What the game does: sInitDropShadowQuality reads two integer app properties (0xe30a842c and 0xa5bbb508) and sets the drop shadow quality for two shadow descriptors. If a property is missing the quality variable is not initialised in this decompilation.
- What a mod could do: Change shadow quality for UI from a mod settings value.
- Suggested Luau API: `settings.set('uiShadowQuality', n)`
- Value / difficulty: low / easy. Access: tuning, write-field.
- Trust: verification level "unchecked". The unset-variable case means the original may have a default that this code does not show. Static reading only.
- Data from the source: App properties 0xe30a842c and 0xa5bbb508 (int32).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| 'anonymous namespace'::sInitDropShadowQuality | 0x00813120 | 0x00813210 | exact | src/game/Spui/SPUIMainWin.cpp:730 |

**Title screen layout and main window mouse scaling**

- What the game does: InitTitleScreen builds a 'TitleScreen' layout, stretches its root window to the main window area, and resizes a sub-window. The main window keeps mouse scale factors (UpdateMouseScale) from the canvas display rect and the window area, so mouse coordinates line up with the game's render size. GetMousePosition returns the scaled position. OnKeyDown handles a key and asks the effects renderer and cursor manager for work; its body in this decompilation is only partly recovered.
- What a mod could do: Replace or augment the title screen layout; convert screen mouse positions to UI coordinates; detect the title screen being built.
- Suggested Luau API: `ribosome.on('ui.titleShown', fn); ui.mousePosition() in UI coordinates`
- Value / difficulty: medium / easy. Access: call, hook, read-field, write-field.
- Trust: verification level "unchecked". Static reading only. OnKeyDown is summarised in the source ('heavy flow summarised'), so do not rely on its behaviour. Not run in game.
- Data from the source: Title layout: name 'TitleScreen', instance 0x40464100, group 0x5b598fa; window IDs 0x362c790 (root) and 0x362d0b0 (sub).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIMainWin::InitTitleScreen | 0x00813980 | 0x00813a70 | equivalent | src/game/Spui/SPUIMainWin.cpp:954 |
| cSPUIMainWin::GetMousePosition | 0x008130c0 | 0x008131b0 | exact | src/game/Spui/SPUIMainWin.cpp:713 |
| cSPUIMainWin::UpdateMouseScale | 0x008131b0 | 0x008132a0 | exact | src/game/Spui/SPUIMainWin.cpp:744 |
| cSPUIMainWin::OnKeyDown | 0x008143a0 | 0x00814490 | equivalent | src/game/Spui/SPUIMainWin.cpp:1089 |

**Open and close the settings window; timed close**

- What the game does: ShowSettingsWindow creates the settings UI and runs it modally. BeginClose hides the window and starts a close timer. The timer comes from a float value read from a child window. The settings window also passes through HandleMessage and SaveAllSettings when it closes.
- What a mod could do: Open the settings window from a script, or react when it closes so mod settings are applied.
- Suggested Luau API: `ui.settings.open() ; ribosome.on('settings.closed', fn)`
- Value / difficulty: low / medium. Access: hook, call, event.
- Trust: verification level "unchecked". BeginClose is complete-not-exact. Close-time semantics are inferred from the code. Not tested in game.
- Data from the source: Window ID 0x43c8b98 holds the close-time value; layout key 0x40464100 GameSettings; world IDs 0x5b598f7 and 0x5b598f6.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::ShowSettingsWindow | 0x006035d0 | 0x00603670 | exact | src/game/SPEditors/SPUISettings.cpp:3073 |
| SP::cSPUISettings::Init | 0x00603260 | 0x00603300 | exact | src/game/SPEditors/SPUISettings.cpp:2998 |
| SP::cSPUISettings::BeginClose | 0x005ff700 | 0x005ff7a0 | complete-not-exact | src/game/SPEditors/SPUISettings.cpp:2248 |
| SP::cSPUISettings::HandleMessage | 0x006041f0 | 0x00604290 | exact | src/game/SPEditors/SPUISettings.cpp:3701 |
| SP::cSPUISettings::Shutdown | 0x00601e60 | 0x00601f00 | exact | src/game/SPEditors/SPUISettings.cpp:2622 |

**Query and end modal dialogs; set asset browser and settings windows**

- What the game does: HasModalUI checks the window manager for a front modal window. EndModal closes a modal window with a result, if it is the current modal. SetAssetBrowserIsVisible, SetAssetBrowserWindow and SetSettingsWindow store the windows used by those panels. IsAppWindowActive reports focus, GetElapsedSeconds gives the UI clock, and UpdateMouseFocus refreshes hover. BeginModal is not reconstructed in this decompilation.
- What a mod could do: Hold a mod's own input or pause while a modal dialog is up; close a dialog from script; read the UI clock for mod timers that match UI time.
- Suggested Luau API: `ui.isModalOpen() / ui.endModal(result) / ui.uiTime()`
- Value / difficulty: medium / easy. Access: call, read-field.
- Trust: verification level "unchecked". Static reading only. BeginModal is a placeholder in this decompilation, so creating a modal from code is not recovered. Not run in game.
- Data from the source: Front-modal query goes through the window manager GetFrontModal.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SPUIHelpers::HasModalUI | 0x00809970 | 0x00809a20 | exact | src/game/Spui/SPUIHelpers.cpp:2690 |
| SPUIHelpers::EndModal | 0x00809c50 | 0x00809d00 | exact | src/game/Spui/SPUIHelpers.cpp:2705 |
| SPUIHelpers::BeginModal | 0x008099a0 | 0x00809a50 | equivalent | src/game/Spui/SPUIHelpers.cpp:2701 |
| SPUIHelpers::SetAssetBrowserIsVisible | 0x008098b0 | 0x00809960 | exact | src/game/Spui/SPUIHelpers.cpp:2666 |
| SPUIHelpers::SetAssetBrowserWindow | 0x008098d0 | 0x00809980 | exact | src/game/Spui/SPUIHelpers.cpp:2670 |
| SPUIHelpers::SetSettingsWindow | 0x00809910 | 0x008099c0 | exact | src/game/Spui/SPUIHelpers.cpp:2678 |
| SPUIHelpers::IsAppWindowActive | 0x00805180 | 0x00805270 | exact | src/game/Spui/SPUIHelpers.cpp:911 |
| SPUIHelpers::GetElapsedSeconds | 0x00805080 | 0x00805170 | exact | src/game/Spui/SPUIHelpers.cpp:853 |
| SPUIHelpers::UpdateMouseFocus | 0x00804f50 | 0x00805040 | exact | src/game/Spui/SPUIHelpers.cpp:812 |

**Modal window toggle and default camera info**

- What the game does: Screen::setModal flips a modal flag on two sub-objects of a window (slots 0x7c) if the value differs; isModal reads it back. CamInfo::initDefault sets a default position from three float constants, clears an orientation block, and asks the owner for its camera (slot 0xbc). CamInfo::forwardC and getPtr route to the owner's camera.
- What a mod could do: Make a dialog modal from a mod script; read or override the default camera placement used by cinematics.
- Suggested Luau API: `ui.setModal(win, true) ; camera.defaultPose()`
- Value / difficulty: low / medium. Access: call, read-field, write-field.
- Trust: verification level "unchecked". Constant values not read. Which window is win[12] is unknown. Not tried in game.
- Data from the source: Float constants KF_167a548, KF_167a54c, KF_167a550 (default camera x,y,z). Window slot win[12].

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Screen::setModal | 0x00ad7e40 | 0x00ad7dc0 | exact | src/game/SPGonzago/_at_00ad79d0.cpp:214 |
| Screen::isModal | 0x00ad7e20 | 0x00ad7da0 | exact | src/game/SPGonzago/_at_00ad79d0.cpp:206 |
| CamInfo::initDefault | 0x00ad7a30 | 0x00ad79b0 | exact | src/game/SPGonzago/_at_00ad79d0.cpp:135 |

**Built-in UI cheats: capture UI, pause screen, localized colouring**

- What the game does: The main window registers ArgScript cheat commands. 'capture UI' (CaptureUICheat::Execute) toggles a config option, saves preferences and prints whether UI capture is on. 'Show pause screen' toggles a flag. 'Enable localized text colorize' (ColorLocalizedCheat::ExecuteColor) turns localized text colouring on the window manager and the string code on or off. The command-line switch 'colorLocalized' turns the colouring on at start.
- What a mod could do: Reuse these switches to take clean screenshots from a mod, hide UI for recording, or test localized text layout.
- Suggested Luau API: `game.cheat('capture UI', on) / game.uiCapture(bool)`
- Value / difficulty: low / easy. Access: call, tuning.
- Trust: verification level "unchecked". Static reading only. The exact cheat name strings are built with the argument specs at registration and were only partly read. Not run in game.
- Data from the source: Config option 0x631621a (UI capture); cheat IDs held in sCaptureUICheatId; command-line switch 'colorLocalized'; cheat text 'toggles UI for image capture', 'Show pause screen' (<bool>), 'Enable localized text colorize' (<bool>).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CaptureUICheat::Execute | 0x00815990 | 0x00815a80 | exact | src/game/Spui/SPUIMainWin.cpp:1245 |
| 'anonymous namespace'::cColorLocalizedCheat::Execute | 0x00815a50 | 0x00815b40 | exact | src/game/Spui/SPUIMainWin.cpp:1263 |
| cSPUIMainWin::Init | 0x00815dd0 | 0x00815ec0 | equivalent | src/game/Spui/SPUIMainWin.cpp:1479 |

**Start and stop movie recording from the main window**

- What the game does: MovieToggle checks the movie system. If it is recording, it stops. Otherwise it would start a recording; that path is only summarised in this source. Also: cSPUIMovieRecordUIHandler::OnMsg reacts to three UI messages: 0x62ff413 shows the movie-record window, and 0x62ff414 and 0x62ff415 hide it and clear its flag. Message 0x604c6e0 asks the movie system (through a function slot at offset 0x30, then one at 0x38) whether recording applies and starts it. setVisible shows the window only when two properties allow it (ids 0x641021a and 0x456f97a, read from a property list), and otherwise hides its three child windows. reload re-registers the message ids and rebinds the layout.
- What a mod could do: Start and stop a recording from a mod, for example to capture a scripted sequence.
- Suggested Luau API: `game.movie.toggle() / game.movie.isRecording()`
- Value / difficulty: low / easy. Access: call.
- Trust: verification level "unchecked". Start path not recovered (summarised). Static reading only. Not run in game.
- Data from the source: IMovieSystem::IsRecording and StopRecording.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIMainWin::MovieToggle | 0x008145d0 | 0x008146c0 | equivalent | src/game/Spui/SPUIMainWin.cpp:1098 |
| cSPUIMovieRecordUIHandler::OnMsg | 0x00817840 | 0x00817920 | exact | src/game/Spui/_at_00810000.cpp:1008 |
| cSPUIMovieRecordUI::setVisible | 0x00817670 | 0x00817750 | equivalent | src/game/Spui/_at_00810000.cpp:960 |
| cSPUIMovieRecordUIFull::reload | 0x008178b0 | 0x00817990 | exact | src/game/Spui/_at_00810000.cpp:1032 |

**Standard Play-mode dialog results and modal callbacks**

- What the game does: A modal-result callback forwards the result of the movie dialog (OnModalWindowEnd, reached through a match/synth file). The movie submode's Shutdown and Init handle the connecting dialog and submode lifecycle.
- What a mod could do: Hook the end of a modal dialog in Play mode.
- Suggested Luau API: `ribosome.on('play.dialogResult', fn(result))`
- Value / difficulty: low / easy. Access: hook, event.
- Trust: verification level "unchecked". Result meanings not decoded. Not tested in game.
- Data from the source: Modal result values passed as two ints

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| 'anonymous namespace'::cPlayModeMovieDialogResultCallback::OnModalWindowEnd | 0x0063c110 | 0x0063c100 | exact | match/synth/post_behavior_message_app_stdcall.cpp |
| SP::cSPPlayModeSubModeMovie::Init | 0x0063caf0 | 0x0063cae0 | exact | src/game/SPEditors/SPSubModeMovie.cpp:2934 |
| SP::cSPPlayModeSubModeMovie::Shutdown | 0x0063bb90 | 0x0063bb80 | exact | src/game/SPEditors/SPSubModeMovie.cpp:2668 |

### HUD, feedback events, meters and rollovers

On-screen readouts that a mod could feed, restyle or react to.

**Feedback event log: posting and managing HUD events (Ribosome already has this, in part)**

- What the game does: PostFeedbackEvent (FUN_00dd8640) is the entry point the game uses to show a feedback event on the HUD: it takes an event id, a category, optional position, and flags. The log holds events with a duration timer that can be restarted or changed, a close callback, text that can be edited, data and user data attached, and a history list. Events can be marked as not added to history. update_event_ui_state and show_text drive the on-screen item. Also: cSPUIEventLog::SetVisibility changes the event log visibility, hides the window manager when turned off, and sets the visibility flag on every event's item window (ID 0x035ee914). Then it updates the log's animator.
- What a mod could do: Post a custom HUD message with a position and duration; listen for an event closing; read or edit the text of an event; remove events; read event history.
- Suggested Luau API: `ui.feedback.post(eventId, {pos=..., duration=3}) ; ui.feedback.onClose(id, fn) ; ui.feedback.history()`
- Existing overlap: Ribosome already has ui.message, which shows a notice in the same event log; this finding is about the wider log (event ids, history, close callbacks).
- Value / difficulty: high / medium. Access: call, event, write-field, message.
- Trust: verification level "unchecked". The ids are hashes; the text and meaning of each event id are not recovered in this batch. PostFeedbackEvent is equivalent, not byte-exact. Not tried in game. PostFeedbackEvent has no source reference; signature unverified.
- Data from the source: Event ids posted by the tribe and UI code: 0x166b09f6 (raid start), 0xb87901de (plan event), 0x507c1213-0x507c1217 (tribe events), 0x6251278c (global UI event), categories 0x182cd6ce, 0x131a9f54. Layout names UI/EventLogItemLayout and EventLogItem. Message ID 0x0147cdf0 is the item name (wide).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUIEventLog::PostFeedbackEvent | 0x00dd8640 | 0x00dd85e0 | equivalent | - |
| SP::cSPUIEventLog::RestartTimer | 0x00dd6a70 | 0x00dd6a00 | exact | src/game/SPGonzago/SPUIEventLog.cpp:984 |
| SP::cSPUIEventLog::SetEventDuration | 0x00dd6ac0 | 0x00dd6a50 | exact | src/game/SPGonzago/SPUIEventLog.cpp:999 |
| SP::cSPUIEventLog::RegisterCallback | 0x00dd6b20 | 0x00dd6ab0 | exact | src/game/SPGonzago/SPUIEventLog.cpp:1017 |
| SP::cSPUIEventLog::RegisterCloseCallback | 0x00dd6b70 | 0x00dd6b00 | exact | src/game/SPGonzago/SPUIEventLog.cpp:1033 |
| SP::cSPUIEventLog::RemoveEvent | 0x00dd6d10 | 0x00dd6ca0 | exact | src/game/SPGonzago/SPUIEventLog.cpp:1087 |
| SP::cSPUIEventLog::RemoveAllEvents | 0x00dd6d70 | 0x00dd6d00 | exact | src/game/SPGonzago/SPUIEventLog.cpp:1106 |
| SP::cSPUIEventLog::ModifyEventText | 0x00dd6df0 | 0x00dd6d80 | exact | src/game/SPGonzago/SPUIEventLog.cpp:1130 |
| SP::cSPUIEventLog::ModifyData | 0x00dd6930 | 0x00dd68c0 | exact | src/game/SPGonzago/SPUIEventLog.cpp:919 |
| SP::cSPUIEventLog::GetEventData | 0x00dd69f0 | 0x00dd6980 | exact | src/game/SPGonzago/SPUIEventLog.cpp:958 |
| SP::cSPUIEventLog::find_event | 0x00dd6710 | 0x00dd66a0 | exact | src/game/SPGonzago/SPUIEventLog.cpp:852 |
| SP::cSPUIEventLog::GetPositionOfLastEvent | 0x00dd6810 | 0x00dd67a0 | exact | src/game/SPGonzago/SPUIEventLog.cpp:877 |
| SP::cSPUIEventLog::GetEventText | 0x00dd68e0 | 0x00dd6870 | exact | src/game/SPGonzago/SPUIEventLog.cpp:904 |
| SP::cSPUIEventLog::add_to_history | 0x00dd6ec0 | 0x00dd6e50 | exact | src/game/SPGonzago/SPUIEventLog.cpp:1163 |
| SP::cSPUIEventLog::EventDoNotAddToHistory | 0x00dd67d0 | 0x00dd6760 | exact | src/game/SPGonzago/SPUIEventLog.cpp:862 |
| SP::cSPUIEventLog::GetEventInstanceID | 0x00dd5d80 | 0x00dd5d10 | exact | src/game/SPGonzago/SPUIEventLog.cpp:623 |
| SP::cSPUIEventLog::update_event_ui_state | 0x00dd60c0 | 0x00dd6050 | partial | src/game/SPGonzago/SPUIEventLog.cpp:726 |
| SP::cSPUIEventLog::SetVisibility | 0x00dd8da0 | 0x00dd8d40 | exact | src/game/SPGonzago/_at_00dd85c0.cpp:207 |

**Minimap markers added from feedback events**

- What the game does: CMinimapWin::HandleNotification handles feedback events. Message 0x287259f6 with a planet model adds an icon for that planet at its direction (FUN_00e0ff80 builds the icon info). Message 0x13 with an object looks up a second object and adds or updates its icon. AddIcon(id, info, parentId, flag) inserts a marker. RemoveIcon and RemoveAllIcons remove them, and FindIcon finds one by ID and direction (it normalises the vector). A tree of icons is kept by ID.
- What a mod could do: Add custom markers to the minimap for planets, objects, or events. Remove or find markers. React to a planet being marked.
- Suggested Luau API: `minimap.addMarker(objectId, options) / minimap.removeMarker(id) / ribosome.on('feedback.0x287259f6', fn)`
- Value / difficulty: medium / medium. Access: event, call, write-field.
- Trust: verification level "code". Read from the decompiled C++ only; not tested in the game. The feedback event IDs are given as numbers without names. The direction and position maths is from the decompile.
- Data from the source: Feedback message IDs 0x287259f6 and 0x13. Icon tree keyed by unsigned ID. Icon flags computed as (~(flags >> 2) & 2) | 0x3e8.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIMinimapWin::DoMessage | 0x00e10220 | 0x00e10200 | equivalent | src/game/SPGonzago/SPUIMinimapWin.cpp:3337 |
| cSPUIMinimapWin::AddIcon | 0x00e10580 | 0x00e10560 | equivalent | src/game/SPGonzago/SPUIMinimapWin.cpp:3455 |
| cSPUIMinimapWin::RemoveIcon | 0x00e0f9c0 | 0x00e0f9a0 | exact | match/slices/s00e0f050/s00e0f050.cpp |
| cSPUIMinimapWin::RemoveAllIcons | 0x00e0fb50 | 0x00e0fb30 | exact | src/game/SPGonzago/SPUIMinimapWin.cpp:3267 |
| cSPUIMinimapWin::UpdateIconPosition | 0x00e0df70 | 0x00e0df50 | equivalent | src/game/SPGonzago/SPUIMinimapWin.cpp:2766 |
| eastl::map<unsigned int,cSPUIMinimapWin::cIconInfo,eastl::less<unsigned int>,eastl::allocator>::operator[] | 0x00e0ff80 | 0x00e0ff60 | exact | src/game/SPGonzago/SPUIMinimapWin.cpp:3295 |

**Relationship values between empires in the rollover**

- What the game does: ShowRelationshipRollover shows the relationship between the player empire and another empire. The player's own empire is fixed at 10.0. For another empire it calls RelationshipManager()->CalculateRelationshipAbsolute(empireId, myEmpire, 0). Civ and tribe mode use different owners to find the player empire. cRelationshipValues::Read fills a map from each relationship event to CalculateRelationshipEvent(from, to, event) (0 if the two are the same). SetValueTextForRollover prints the value as a percentage (value * 100), with a sign.
- What a mod could do: Read the relationship between any two empires, and each event that contributes to it. Show custom relationship text. Use the absolute value to rank empires.
- Suggested Luau API: `game.relationships.get(fromEmpire, toEmpire) / game.relationships.events(from, to) / game.relationships.setText(...)`
- Value / difficulty: high / easy. Access: read-field, call.
- Trust: verification level "code". Read from the decompiled C++ only; not tested in the game. The relationship model itself is in the relationship manager, not in this batch. The meaning of each event ID needs that code.
- Data from the source: Player's own empire value 10.0f. Relationship manager calls: CalculateRelationshipAbsolute(empireId, myEmpire, 0), CalculateRelationshipEvent(from, to, event), GetRelationshipEvents(). Percent = fabs(value * 100). Sort uses absolute value.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIRolloverCivRelationship::ShowRelationshipRollover | 0x00e2d6a0 | 0x00e2d670 | equivalent | src/game/SPGonzago/SPUIRolloverCivCity.cpp:1685 |
| cRelationshipValues::Read | 0x00e2cce0 | 0x00e2ccb0 | complete-not-exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:1440 |
| SetValueTextForRollover | 0x00e2c590 | 0x00e2c560 | exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:1227 |
| cSPUIRolloverCivRelationship::Init | 0x00e2cba0 | 0x00e2cb70 | exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:1406 |
| RelationshipSort | 0x00e2d5f0 | 0x00e2d5c0 | equivalent | src/game/SPGonzago/SPUIRolloverCivCity.cpp:1665 |
| cSPUIRolloverCivRelationship::Shutdown | 0x00e2c9f0 | 0x00e2c9c0 | equivalent | src/game/SPGonzago/SPUIRolloverCivCity.cpp:1344 |

**Generic value meters bound to a game object or link**

- What the game does: cSPUIMeter binds to an object or link (SetTrackedObject, SetLink, SetLinkB, SetSource) and refreshes its fill from that source (UpdateFromSource, Update). Its start value and layout come from SetStart and the constructor. The mineral bar (cSPUIMineralBar::UpdateMeter) uses the same kind of update.
- What a mod could do: Attach a HUD bar to any game object value, such as a custom resource or a health-like number. Read the value a meter shows.
- Suggested Luau API: `ui.meter.create({object=..., field=...}) / ui.meter.value(meter)`
- Value / difficulty: medium / medium. Access: call, read-field.
- Trust: verification level "code". Read from the decompiled C++ only; not tested in the game. Ribosome already exposes creature health, so this mainly adds custom bars. The mineral bar's data source is not confirmed in this batch.
- Data from the source: Link and object pointers stored on the meter; update message type checks are inside Update.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIMeter::SetTrackedObject | 0x00e066e0 | 0x00e066c0 | exact | src/game/SPGonzago/SPUIHealthBar.cpp:572 |
| cSPUIMeter::SetLink | 0x00e06c50 | 0x00e06c30 | exact | src/game/SPGonzago/SPUIHealthBar.cpp:777 |
| cSPUIMeter::SetLinkB | 0x00e06ca0 | 0x00e06c80 | exact | src/game/SPGonzago/SPUIHealthBar.cpp:791 |
| SP::cSPUILoyaltyMeter::SetSpatialObject | 0x00e06cf0 | 0x00e06cd0 | exact | src/game/SPGonzago/SPUIHealthBar.cpp:805 |
| cSPUIMeter::UpdateFromSource | 0x00e06990 | 0x00e06970 | equivalent | src/game/SPGonzago/SPUIHealthBar.cpp:676 |
| cSPUIMeter::Update | 0x00e068e0 | 0x00e068c0 | exact | src/game/SPGonzago/SPUIHealthBar.cpp:639 |
| cSPUIMeter::SetStart | 0x00e066d0 | 0x00e066b0 | exact | src/game/SPGonzago/SPUIHealthBar.cpp:565 |
| SP::cSPUIMineralBar::UpdateMeter | 0x00e07bb0 | 0x00e07b90 | equivalent | src/game/SPGonzago/SPUIHealthBar.cpp:1056 |

**Widgets bound to game property values (live text and progress bars)**

- What the game does: cSPUIPropertyLayout loads a UI layout and binds some of its windows to property ids. Each binding holds a property value. Update reads each bound property, converts numeric values to float, and writes it to the window: for a progress-bar window it clamps the value to 0..100 and sets the bar, otherwise it formats the number with the locale and sets the window text. String properties are resolved through a text-resource lookup. A property whose type is 0x1d00 is treated as a callable: a function pointer stored in the object is called to get the value. DoMessage runs Update on a timer (mAutoUpdateIntervalSeconds) when the window receives message type 0xc. SetPositionAndOffset and ForceVisibleLocation keep the panel on screen.
- What a mod could do: Put a live readout on screen for any game property, for example a creature's health or a planet's counter, by binding a layout window to that property id. Add a progress bar for any 0..100 value. Use the callable type to show derived values computed by a function.
- Suggested Luau API: `ui.bindText(layoutHandle, windowId, propRef); ui.bindBar(layoutHandle, windowId, propRef, 0, 100); ui.bindFunc(layoutHandle, windowId, fn)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call, hook.
- Trust: verification level "code". Reading only. The meaning of message 0xc and of the 0x1d00 callable layout is inferred from the code and not confirmed. The layout loader itself is outside this batch. Not tried in the game; this is a code-level finding.
- Data from the source: Layout resource key built from mResInstanceId, 0x510a95b, mResGroupId. Type codes seen: 0x1d00 (callable getter), 0x22 (string through SP::LoadFromTextProperty), 0x13 and 0x10 (value data), numeric types 6..0xe. Progress-bar window class is found with Cast(0x10edf11). Number format string L"%-F%-p". Flag bit 2 marks dirty and bit 1 marks a progress bar. Timer message type 0xc.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIPropertyLayout::Update | 0x00828740 | 0x00828820 | equivalent | src/game/Spui/SPUIPropertyLayout.cpp:652 |
| cSPUIPropertyLayout::DoMessage | 0x00828080 | 0x00828130 | exact | src/game/Spui/SPUIPropertyLayout.cpp:452 |
| cSPUIPropertyLayout::Init | 0x00828250 | 0x00828300 | exact | src/game/Spui/SPUIPropertyLayout.cpp:512 |
| cSPUIPropertyLayout::SetPositionAndOffset | 0x008283a0 | 0x00828450 | exact | src/game/Spui/SPUIPropertyLayout.cpp:540 |
| cSPUIPropertyLayout::ForceVisibleLocation | 0x00828110 | 0x008281c0 | exact | src/game/Spui/SPUIPropertyLayout.cpp:482 |
| CPL::func24h | 0x00828be0 | 0x00828cc0 | exact | src/game/Spui/SPUIPropertyLayout.cpp:741 |

**City limit meter showing used and capped counts per category**

- What the game does: The limit meter gets the selected city's civilization and reads, for each of three categories, a count and a cap. It writes the text 'used / cap' into six HUD windows. The window ids are 0x6256701 to 0x6256706 and come in pairs per category.
- What a mod could do: Change the caps shown in the HUD, or show a different count.
- Suggested Luau API: `game.city.limits(city) -> {used, cap} per category`
- Value / difficulty: medium / easy. Access: read-field.
- Trust: verification level "code". The text-writing function is at 00d1df40 (from a code comment) and is not in the batch table; the update at 00d1e180 is. The caps come from the civ helpers, which are in another batch. Code reading only; not tried in game. 00d1df40 is the text writer; it is not in the function list because no row exists for it.
- Data from the source: HUD window ids 0x6256701, 0x6256702, 0x6256703, 0x6256704, 0x6256705, 0x6256706; civ count and cap helpers (see the civ batch for their names)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E207 | 0x00d1e180 | 0x00d1e180 | exact | src/game/SPGonzago/SPVehicleLimitMeter.cpp:96 |

**Info-line tray: a stack of HUD info lines, each with its own layout**

- What the game does: cSPUIInfoLineTray holds a vector of info-line records (0x42c bytes each). Add builds a record from a source (its own layout) and appends it. Method lays the active lines out one under another: it finds the widest line, clamps the width to the caller's range, positions each line, and sets the tray size. The dtor clears the vector. Each line's layout is looked up for a window id (0x79830aa) that sizes it.
- What a mod could do: Show a stack of mod-supplied info lines (tips, status, notifications) in the same tray the game uses, without building a separate panel.
- Suggested Luau API: `ui.infoTray.add({layout=key, text=...}); ui.infoTray.clear()`
- Value / difficulty: medium / medium. Access: call, write-field.
- Trust: verification level "unchecked". Which game code calls Add (what the lines say) is outside this batch. The layout of a line needs its layout key. Not tested.
- Data from the source: Record size 0x42c. Window id 0x79830aa used to find the line's sizing window. Vtable and class names not all resolved.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIInfoLineTray::Add | 0x0080ce20 | 0x0080ced0 | exact | src/game/Spui/_at_00800000.cpp:1616 |
| cSPUIInfoLineTray::Method (layout pass) | 0x0080c5d0 | 0x0080c680 | equivalent | src/game/Spui/_at_00800000.cpp:1423 |
| cSPUIInfoLine::ctor | 0x0080c840 | 0x0080c8f0 | equivalent | src/game/Spui/_at_00800000.cpp:1469 |
| cSPUIInfoLineTray::dtor | 0x0080cdd0 | 0x0080ce80 | exact | src/game/Spui/_at_00800000.cpp:1599 |

**Health bar context shown per key and expired by timer**

- What the game does: ShowHealthBar finds or creates a UI context for a key, gives it a health bar layout if it has none, and returns it. UpdateUIContexts, once per step, walks all live contexts, counts down their timer, cleans up the ones that expire, and updates the child windows that match each context's index.
- What a mod could do: Keep a health bar on screen for a creature or building for a set time, or read which UI contexts are live.
- Suggested Luau API: `ribosome.ui.showHealthBar(objKey, seconds)`
- Value / difficulty: medium / medium. Access: call, hook, write-field.
- Trust: verification level "unchecked". The context key is a placeholder; how an object maps to a key was not traced. Not tried in the game.
- Data from the source: layout name 'Simulator/HealthBar' for the allocation tag; UI context fields mLayout, mTimer, mWindows, mIndex, mID

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ShowHealthBar | 0x00b6c2d0 | 0x00b6c3d0 | exact | src/game/SPGonzago/_at_00b60000.cpp:5459 |
| UpdateUIContexts | 0x00b6c710 | 0x00b6c810 | exact | src/game/SPGonzago/_at_00b60000.cpp:5506 |

**Fade controller state and stop**

- What the game does: FadeController stores an owner, tracks playing and fading-out flags, and exposes SetOwner, ReleaseHandle, IsActive (playing and not fading out), IsPlaying, and Stop.
- What a mod could do: Start, stop or poll screen fades from a mod (for example fade to black between scenes).
- Suggested Luau API: `ui.fade.stop() ; ui.fade.isActive()`
- Value / difficulty: low / easy. Access: call, read-field.
- Trust: verification level "unchecked". Start function not in batch. Not tried in game.
- Data from the source: Fields owner, playing, fadingOut.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FadeController::SetOwner | 0x00433a80 | 0x00433f50 | exact | src/game/SPGonzago/_at_00433800.cpp:132 |
| FadeController::ReleaseHandle | 0x00433aa0 | 0x00433f70 | exact | src/game/SPGonzago/_at_00433800.cpp:135 |
| FadeController::IsActive | 0x004340c0 | 0x00434590 | exact | src/game/SPGonzago/_at_00433800.cpp:145 |
| FadeController::IsPlaying | 0x00434100 | 0x004345d0 | exact | src/game/SPGonzago/_at_00433800.cpp:148 |
| FadeController::Stop | 0x00434120 | 0x004345f0 | exact | src/game/SPGonzago/_at_00433800_b.cpp:134 |

**Ban dialog and banning content lists**

- What the game does: The ban and spyglass UI keeps lists of banned entries (BanEntry, 0x24 bytes) and a messaging path (IBanMessageHandler and ISpyglassMessageHandler) used to report bans. Spyglass cursor messages are handled by cUISpyglass::HandleMessage.
- What a mod could do: Read the list of banned entries; react to ban messages.
- Suggested Luau API: `ban.list() ; ribosome.on('ban.entry', fn)`
- Value / difficulty: low / medium. Access: read-field, event.
- Trust: verification level "unchecked". These two functions were not in the TSV rows read; the va values are taken from the batch file only where the function appears, so treat them as unverified. Not tried in game.
- Data from the source: BanEntry struct 0x24 bytes. Messages 0x0620271c, 0x0691a1c3, 0x06202731, 0x044dae7f.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00e09560 (spyglass message filter) | 0x00e09560 | 0x00e09540 | exact | src/game/SPGonzago/SPUIBanningContent.cpp:1027 |
| FUN_00e09600 (spyglass setup) | 0x00e09600 | 0x00e095e0 | exact | src/game/SPGonzago/SPUIBanningContent.cpp:1064 |

**Floating label events with per-kind text and colour**

- What the game does: ProcessLabelEvents, once per step, walks the armed label events and draws each one. Kind 13 shows 'Food Pile' with a color and extra values, kind 0 shows an empty label with a fixed color, and the rest go through a common label helper with a position and a timer.
- What a mod could do: Show a custom floating text (for example a reward or warning) above an object, using the existing label path.
- Suggested Luau API: `ribosome.ui.label(obj, text, seconds)`
- Value / difficulty: low / medium. Access: call, hook.
- Trust: verification level "unchecked". Only the first cases of the switch were read. Not tried in the game.
- Data from the source: label kinds 13 and 0 seen; string 'Food Pile'

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ProcessLabelEvents | 0x00b6d3c0 | 0x00b6d4c0 | exact | src/game/SPGonzago/_at_00b60000.cpp:5710 |

**Minimap source**

- What the game does: FUN_01041d30 takes a minimap source and returns a value used when drawing the minimap. The shader data registration in the same area sets up render data.
- What a mod could do: Read what the minimap draws, or add a custom minimap icon.
- Suggested Luau API: ``
- Value / difficulty: low / medium. Access: call.
- Trust: verification level "unchecked". Only the signature was read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_01041d30 (minimap source) | 0x01041d30 | 0x01041d40 | exact | src/game/SPGonzago/_at_010414c0.cpp:186 |

**Minimap palette, texture and zoom**

- What the game does: UpdatePallete builds a gradient of colours into a buffer from three colours and a divisor. UpdateZoomedMiniMapTexture and UpdateSpaceMiniMapTexture rebuild the minimap texture for the zoomed and space views. ComputeZoomFromPOIs (partial) picks a zoom from points of interest. SetZoom and DrawCameraArrow handle zoom and the camera arrow.
- What a mod could do: Change the minimap colour scheme. Set zoom from script. Replace the camera arrow drawing.
- Suggested Luau API: `minimap.setZoom(v) / minimap.setPalette({...})`
- Value / difficulty: low / medium. Access: call, hook.
- Trust: verification level "unchecked". Read from the decompiled C++ only; not tested in the game. The two texture functions are complete but not exact. ComputeZoomFromPOIs is partial.
- Data from the source: Colours as unsigned ints (colA, colB, colC) and divisor. Zoom uses points of interest.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| UpdatePallete | 0x00e0ad10 | 0x00e0acf0 | equivalent | src/game/SPGonzago/SPUIMinimapWin.cpp:1992 |
| 'anonymous namespace'::UpdateZoomedMiniMapTexture | 0x00e0c820 | 0x00e0c800 | complete-not-exact | - |
| 'anonymous namespace'::UpdateSpaceMiniMapTexture | 0x00e0cba0 | 0x00e0cb80 | complete-not-exact | - |
| cSPUIMinimapWin::ComputeZoomFromPOIs | 0x00e0c320 | 0x00e0c300 | partial | - |
| cSPUIMinimapWin::SetZoom | 0x00e0c2a0 | 0x00e0c280 | exact | match/slices/s00e0c2a0/s00e0c2a0.cpp |
| cSPUIMinimapWin::OnRebuild | 0x00e0d2e0 | 0x00e0d2c0 | equivalent | src/game/SPGonzago/SPUIMinimapWin.cpp:2526 |

**Progress bar text per game mode**

- What the game does: cSPUINewProgressBar::Update formats progress text for the current game mode (switch on GetCurrentGameMode, with case 0x1654c00 and others) and updates a window with the amount. It uses the symbol U+268A. UpdateLevelWindows positions the level windows from progress and offset values.
- What a mod could do: Change the progress text or symbol for a mode. Read the progress value shown. Add a custom progress readout.
- Suggested Luau API: `ui.progress.setText(mode, text)`
- Value / difficulty: low / easy. Access: call, read-field.
- Trust: verification level "unchecked". Read from the decompiled C++ only; not tested in the game. Which progress value feeds the bar is not in this batch.
- Data from the source: Mode 0x1654c00 and others. Global UI window 0xabcd1001. Symbol 0x268a.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUINewProgressBar::SetPercentage | 0x00e29da0 | 0x00e29d80 | equivalent | src/game/SPGonzago/SPUIProgressBar.cpp:524 |
| SP::cSPUINewProgressBar::UpdateLevelWindows | 0x00e28f40 | 0x00e28f20 | equivalent | src/game/SPGonzago/SPUIProgressBar.cpp:337 |
| SP::cSPUINewProgressBar::Init | 0x00e29c80 | 0x00e29c60 | exact | src/game/SPGonzago/SPUIProgressBar.cpp:491 |

**Choose the rollover or health bar layout for an object kind**

- What the game does: sFindOrCreateUI picks a UI layout from a rollover kind number: for example 2 tribe tool, 3 tribe citizen, 4 tribe hut, 5 tribe minimap, 6 vehicles (scenario or civilian), 7 minimap or shared health bar (minimap in space), 8 space city or shared bar, 9 building, 11 UFO, 12 creature (creature or scenario mode), 14 CRG minimap, 16 fixed object, default shared health bar. It then inits the layout, shows it, and finds its named windows.
- What a mod could do: Add a custom rollover panel for a kind, or change which layout an object shows in a given mode.
- Suggested Luau API: `ribosome.ui.showRollover(kind, layoutName) and ribosome.ui.onRolloverShown(fn)`
- Value / difficulty: medium / medium. Access: call, hook, write-field.
- Trust: verification level "name-only". The meaning of the number kinds is inferred from the layout names, and the parameter name param_2 is a guess. Not tried in the game.
- Data from the source: layout names: Rollover_TribeTool, Rollover_TribeCitizen, Rollover_TribeHut, Rollover_Tribe_Minimap, Rollover_ScenarioVehicle, Rollover_CivVehicle, SharedHealthBar, RolloverSpaceCity, RolloverCity_Minimap, Rollover_Building, RolloverUFO, Rollover_Creature, Rollover_ScenarioInvulnerableImage; flags 0xe9f70df9 and 0x5b598f6; window ids 0x93310e4a, 0x933103eb, 0x31e94d0, 0x933103ea, 0x26e0df0

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| sFindOrCreateUI | 0x00b68aa0 | 0x00b68ba0 | equivalent | src/game/SPGonzago/_at_00b60000.cpp:4153 |

**Vertical scroll frames and progress bar fill**

- What the game does: SFV::Create (CreateScrollFrameVertical) builds a scrollable frame from a layout. UpdateScrollFrameVertical keeps its scroll state. cSPUIProgressBarWin draws a fill whose width is a percentage (default 100) of its area; the gradient variant does the same with a gradient image.
- What a mod could do: Scrollable mod lists; progress bars for a mod's own loading or timing UI.
- Suggested Luau API: `ui.progress(window, 0..100)`
- Value / difficulty: low / easy. Access: write-field, call.
- Trust: verification level "unchecked". Static reading only. The field offset is from the decompiled class and was not checked against the shipped binary.
- Data from the source: Progress value field at offset 0x218, default 100.0 (percent).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SPUIHelpers::CreateScrollFrameVertical | 0x0082a140 | 0x0082a220 | exact | src/game/Spui/SPUIHelpers.cpp:2964 |
| SPUIHelpers::UpdateScrollFrameVertical | 0x0082a500 | 0x0082a5e0 | equivalent | src/game/Spui/SPUIHelpers.cpp:3052 |
| cSPUIProgressBarWin::cSPUIProgressBarWin | 0x0081d510 | 0x0081d5e0 | exact | src/game/Spui/SPUIProgressBarWin.cpp:96 |
| cSPUIProgressBarWin::Draw | 0x0081d5e0 | 0x0081d6b0 | exact | src/game/Spui/SPUIProgressBarWin.cpp:110 |
| cSPUIProgressBarGradientWin::cSPUIProgressBarGradientWin | 0x0081d020 | 0x0081d0e0 | exact | src/game/Spui/SPUIProgressBarGradientWin.cpp:88 |

**Cell-name lookup and the pie-menu date text**

- What the game does: CellNameSrc::getName hashes a key with FNV-1 and returns one of four stored strings (f30, f34, f38, f3c), or false for an unknown key. PieMenuTimeText::UpdateTimeText formats the current date (year, month, day, and a dd-mm-yy string) into four text fields for the pie menu.
- What a mod could do: Read the cell-name table for a key a mod uses, or add a new key by filling one of the stored strings so the name shows up in the editor's UI.
- Suggested Luau API: `ui.cellName(key) -> string or nil`
- Value / difficulty: low / easy. Access: call, read-field.
- Trust: verification level "unchecked". Which game-side keys map to which slots is not shown. The slots are filled elsewhere. Not tested in game; code-level finding.
- Data from the source: FNV-1 hash constants 0x6933bb85, 0xae892933, 0xb148e703, 0xce645bea map to the four string slots. Date format strings L"%04u", L"%02u", L"%02u-%02u-%02u".

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CellNameSrc::getName | 0x00817c40 | 0x00817d20 | exact | src/game/Spui/_at_00810000.cpp:1142 |
| PieMenuTimeText::UpdateTimeText | 0x00817cb0 | 0x00817d90 | exact | src/game/Spui/_at_00810000.cpp:1173 |

### Dialogs, tooltips, menus and screens

Windows that a mod could open or whose content it could change.

**Show custom tooltip text over any UI window**

- What the game does: ShowTooltip takes a show flag, a parent window, a rectangle, a window id, an offset, the text, a data word, a behaviour word and a detailed flag. It creates or reuses a tooltip layout keyed on the rectangle, sets the text, and shows or hides the tooltip window. SetTooltipText sets the tooltip's two text-related fields and the window size (kTooltipWindowWidth, kTooltipWindowHeight), and MakeFullyVisibleInMainWindow moves the tooltip on screen. The tooltip window proc's SetText writes the string into the tooltip window.
- What a mod could do: Attach a tooltip with mod-written text to any window that has a layout rectangle, for example on a mod's own panel button, or update the text while the pointer stays on it.
- Suggested Luau API: `ui.tooltip.show(text, {window=w, rect=r, detailed=false})`
- Value / difficulty: medium / medium. Access: call.
- Trust: verification level "code". ShowTooltip parameters are partly inferred. The layout keying on rectangles and the cache are not fully checked. Not tested.
- Data from the source: Size constants kTooltipWindowWidth (0x013fdcf4) and kTooltipWindowHeight (0x013fdcf8). Window id 0xf15f4bd is used to find the tooltip's text child. Parameter meanings for behavior and data are not confirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUITooltipManager::DisplayTooltip | 0x008356e0 | 0x008357c0 | equivalent | src/game/Spui/SPUITooltip.cpp:379 |
| cSPUITooltipManager::SetTooltipText | 0x008354a0 | 0x00835580 | exact | src/game/Spui/SPUITooltip.cpp:269 |
| cSPUITooltipManager::MakeFullyVisibleInMainWindow | 0x00835520 | 0x00835600 | exact | src/game/Spui/SPUITooltip.cpp:315 |
| cSPUITooltipWinProc::SetText | 0x00835ed0 | 0x00835fb0 | exact | src/game/Spui/SPUITooltip.cpp:612 |

**Tooltip timing: show delay, recent-window, timeout and detail delay**

- What the game does: Four tuning floats decide when tooltips appear and go away. ShouldDisplayTooltip shows a tooltip after gTooltipShowDelaySeconds have passed since the window was entered, or immediately if a tooltip was shown recently (within gTooltipRecentWindowSeconds) and the window is new. ShouldTimeoutTooltip hides it after gTooltipTimeoutSeconds. ShouldDisplayDetailedTooltip switches to the detailed form after gTooltipDetailDelaySeconds. Times come from a clock function at retail 0x00805080.
- What a mod could do: Tune tooltip responsiveness, such as shorter delays for a dense editor, or longer timeouts for tooltips with long text, by writing the four values.
- Suggested Luau API: `ui.tooltip.setTiming({showDelay=0.5, timeout=8, detailDelay=2})`
- Value / difficulty: medium / easy. Access: tuning, write-field.
- Trust: verification level "code". Default values are not in the batch. The clock source (0x00805080) is outside. Whether the values are read every frame or cached is not shown. Not tested.
- Data from the source: Globals gTooltipShowDelaySeconds (0x0164f44c), gTooltipRecentWindowSeconds (0x0164f45c), gTooltipTimeoutSeconds (0x0164f46c), gTooltipDetailDelaySeconds (0x0164f47c). Values are set outside this batch (see SPUITooltip/data.txt).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUITooltipManager::ShouldDisplayTooltip | 0x008353f0 | 0x008354d0 | exact | src/game/Spui/SPUITooltip.cpp:236 |
| cSPUITooltipManager::ShouldTimeoutTooltip | 0x00835440 | 0x00835520 | exact | src/game/Spui/SPUITooltip.cpp:249 |
| cSPUITooltipManager::ShouldDisplayDetailedTooltip | 0x00835470 | 0x00835550 | exact | src/game/Spui/SPUITooltip.cpp:259 |

**Rollover frames and tooltip anchoring**

- What the game does: CreateRolloverFrame and UpdateRolloverFrame manage a highlight frame that follows the hovered window. AnchorTooltipToWindow places a tooltip next to a window. SetTooltipText sets the tooltip text.
- What a mod could do: Set tooltip text on mod buttons; anchor a mod's help panel to a control.
- Suggested Luau API: `ui.tooltip(window, text)`
- Value / difficulty: low / easy. Access: call.
- Trust: verification level "unchecked". Static reading only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SPUIHelpers::CreateRolloverFrame | 0x008093b0 | 0x00809460 | exact | src/game/Spui/SPUIHelpers.cpp:2599 |
| SPUIHelpers::UpdateRolloverFrame | 0x00809370 | 0x00809420 | exact | src/game/Spui/SPUIHelpers.cpp:2593 |
| SPUIHelpers::AnchorTooltipToWindow | 0x00808b20 | 0x00808bd0 | equivalent | src/game/Spui/SPUIHelpers.cpp:2433 |

**Generic two-question choice dialog**

- What the game does: cSPUIChoiceDialog is a modal window built from a layout. Init loads the layout, anchors it to the main window and sets an optional image. Show resets two choice slots and opens the window as modal. Accept reads the checked buttons into a first choice (0 to 2) and second choice (0 to 2) and closes. HandleUIMessage maps Enter to Accept and Escape to Cancel.
- What a mod could do: Ask the player a two-part question from a mod (yes or no, then a second option) and read the answers.
- Suggested Luau API: `ui.choice({ question = ..., options = ... }) returns the two answers`
- Value / difficulty: medium / medium. Access: call, hook.
- Trust: verification level "unchecked". Read from source only; not tested in game. The layout resource it loads is referenced by key and is not in this batch. Only one dialog instance is assumed.
- Data from the source: Window ids for the choice buttons (0x61b5e4d, 0x61b5e4e, 0x61b5e4f, 0x61f3ce5, 0x61f3ce6, 0x61f3ce7) and the dialog window (0x61b2daa).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIChoiceDialog::Init | 0x005fea60 | 0x005feaf0 | exact | src/game/SPGonzago/MemoryMan.cpp:568 |
| cSPUIChoiceDialog::Show | 0x005fe6c0 | 0x005fe750 | exact | src/game/SPGonzago/MemoryMan.cpp:484 |
| cSPUIChoiceDialog::Accept | 0x005fe7a0 | 0x005fe830 | exact | src/game/SPGonzago/MemoryMan.cpp:504 |
| cSPUIChoiceDialog::HandleUIMessage | 0x005fe8e0 | 0x005fe970 | exact | src/game/SPGonzago/MemoryMan.cpp:525 |
| cSPUIChoiceDialog::Close | 0x005fe650 | 0x005fe6e0 | exact | src/game/SPGonzago/MemoryMan.cpp:469 |

**Timed message boxes gated by a config option**

- What the game does: cSPUIMessageBoxW::Init reads flags and a time limit from the message box's property list. A stopwatch (LimitStopwatch) enforces the time limit. The box is only shown when a gating flag is set and the config option 0x4ea96cb (also used by the hint disable path) is on. AutoSizeButtons sizes the buttons to their text. The main window builds a 'GlobalUIPause' connection dialog in Init.
- What a mod could do: Show a self-dismissing notice, or a dialog that takes a choice and times out, built from existing layout data; respect the player's tip setting.
- Suggested Luau API: `ui.dialog({text=..., timeout=5, buttons={...}}) returning the chosen index; ui.message already exists, so this would add timeouts and buttons`
- Value / difficulty: medium / medium. Access: call, read-field, tuning.
- Trust: verification level "unchecked". Static reading only. ui.message already exists, so the new value is the timeout and button handling. The dialog's result callback path was not traced in full.
- Data from the source: Property IDs 0x615a51a (gate flag), 0x5108509 (flag), 0xdb8b6bf2 (time limit, uint); config 0x4ea96cb; layout 'GlobalUIPause' group 0xa01a43c8.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIMessageBox::Init | 0x00817040 | 0x00817120 | exact | src/game/Spui/SPUIMessageBox.cpp:363 |
| cSPUIMessageBox::AutoSizeButtons | 0x00816d40 | 0x00816e30 | exact | src/game/Spui/SPUIMessageBox.cpp:297 |
| cSPUIMainWin::Init | 0x00815dd0 | 0x00815ec0 | equivalent | src/game/Spui/SPUIMainWin.cpp:1479 |

**Popup (context) menus built from layout items, with keyboard and wheel**

- What the game does: cSPUIPopupMenuWin holds a list of menu item windows and a scroll button pair for long lists. AddMenuItem adds an item from a layout key and style ID (it loads the layout with group 0x5b598fa). OnMenuItemSelected handles picking an item. OnChar does keyboard selection and OnMouseWheel scrolls. CalcSize sizes the menu to its items. Also: cSPUIPopupMenuDialog returns the selected index, selects an item by index, and sets its text with a printf-style format. EA::Stopwatch elapsed time (in the same file) gives a float of elapsed seconds.
- What a mod could do: Add a right-click menu to a mod's window; populate items from script data; respond to the selected item.
- Suggested Luau API: `ui.contextMenu(window, items, onPick)`
- Value / difficulty: low / medium. Access: call, event.
- Trust: verification level "unchecked". Static reading only. DisplayMenuItems (0081c370) and GetVisibleIndex (0081b990) are equivalent rather than exact and have no source line in the TSV.
- Data from the source: Item layout key instance 0x5b598fa; style IDs passed per item.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIPopupMenuWin::AddMenuItem | 0x0081b650 | 0x0081b710 | exact | src/game/Spui/SPUIPopupMenu.cpp:790 |
| cSPUIPopupMenuWin::AddMenuItem | 0x0081b6a0 | 0x0081b760 | exact | src/game/Spui/SPUIPopupMenu.cpp:801 |
| cSPUIPopupMenuWin::OnMenuItemSelected | 0x0081bef0 | 0x0081bfb0 | exact | src/game/Spui/SPUIPopupMenu.cpp:943 |
| cSPUIPopupMenuWin::HideMenuItems | 0x0081b8b0 | 0x0081b970 | exact | src/game/Spui/SPUIPopupMenu.cpp:877 |
| cSPUIPopupMenuWin::OnChar | 0x0081cbe0 | 0x0081cca0 | exact | src/game/Spui/SPUIPopupMenu.cpp:1074 |
| cSPUIPopupMenuWin::OnMouseWheel | 0x0081cdb0 | 0x0081ce70 | exact | src/game/Spui/SPUIPopupMenu.cpp:1149 |
| cSPUIPopupMenuWin::CalcSize | 0x0081b240 | 0x0081b300 | equivalent | src/game/Spui/SPUIPopupMenu.cpp:670 |
| cSPUIPopupMenuScrollButton::OnTick | 0x0081ce80 | 0x0081cf40 | exact | src/game/Spui/SPUIPopupMenu.cpp:1178 |
| cSPUIPopupMenuDialog::GetSelectedIndex | 0x005fed70 | 0x005fee10 | exact | src/game/SPGonzago/_at_005fe1d0_b.cpp:384 |
| cSPUIPopupMenuDialog::SelectItem | 0x005fed90 | 0x005fee30 | exact | src/game/SPGonzago/_at_005fe1d0_b.cpp:390 |
| cSPUIPopupMenuDialog::SetText | 0x005ff180 | 0x005ff220 | exact | src/game/SPGonzago/_at_005fe1d0_b.cpp:395 |
| EA::Stopwatch::GetElapsedTimeFloat | 0x005ff1a0 | 0x005ff240 | exact | src/game/SPGonzago/_at_005fe1d0_b.cpp:51 |

**Build and drive radial (pie) menus with items, icons, text and callbacks**

- What the game does: cSPUIPieMenu is a ring of items around a point. Show places it at a position and tracks the screen. AddItem and RemoveItem change the item list. Each item (cSPUIPieMenuItem) has an id, icon, text, orientation and enabled state. RebuildLayout places items and DisjoinPieItems pushes overlapping ones apart. DoMessage handles mouse input and selection. Also: HideUTFMenu hides the pie menu, releases its window procedure object, and plays the input click sound when the caller asks. It resets the pie menu state and visibility globals.
- What a mod could do: Give a mod its own tool wheel or context menu in the editor or in play; react to which item was picked; enable or grey out items as game state changes.
- Suggested Luau API: `local m = ui.pie.create({...}); m:addItem{id=1, icon=key, text='Build'}; m:show(x, y); ui.onPieSelect(fn)`
- Value / difficulty: medium / medium. Access: call, hook, event.
- Trust: verification level "unchecked". Static reading only. The selection and hover callback setters are in the same class but their addresses were not in this batch. cSPUIPieMenu::Show takes a screen tracker and max-per-circle argument, whose meanings are inferred. Not run in game.
- Data from the source: Items are identified by a 32-bit id (SetId). Icons and text are passed as resource keys or strings. Pie window sizes come from the layout; allocator tag 'UI/PieMenu'.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIPieMenu::Init | 0x0081a350 | 0x0081a430 | exact | src/game/Spui/SPUIPieMenu.cpp:1375 |
| cSPUIPieMenu::Show | 0x00819ad0 | 0x00819bb0 | equivalent | src/game/Spui/SPUIPieMenu.cpp:1219 |
| cSPUIPieMenu::AddItem | 0x0081a940 | 0x0081aa20 | equivalent | src/game/Spui/SPUIPieMenu.cpp:1478 |
| cSPUIPieMenu::RemoveItem | 0x00818c80 | 0x00818d60 | exact | src/game/Spui/SPUIPieMenu.cpp:915 |
| cSPUIPieMenu::DoMessage | 0x00818d20 | 0x00818e00 | equivalent | src/game/Spui/SPUIPieMenu.cpp:935 |
| cSPUIPieMenu::rebuild_layout | 0x00819360 | 0x00819440 | equivalent | src/game/Spui/SPUIPieMenu.cpp:1073 |
| cSPUIPieMenu::disjoin_items | 0x00818500 | 0x008185e0 | exact | src/game/Spui/SPUIPieMenu.cpp:715 |
| cSPUIPieMenu::reload_icons | 0x00819f90 | 0x0081a070 | equivalent | src/game/Spui/SPUIPieMenu.cpp:1307 |
| cSPUIPieMenuItem::Update | 0x008189a0 | 0x00818a80 | exact | src/game/Spui/SPUIPieMenu.cpp:845 |
| cSPUIPieMenuItem::SetText | 0x00819220 | 0x00819300 | exact | src/game/Spui/SPUIPieMenu.cpp:1034 |
| cSPUIPieMenuItem::SetIcon | 0x00818000 | 0x008180e0 | exact | src/game/Spui/SPUIPieMenu.cpp:573 |
| cSPUIPieMenuItem::SetOrientation | 0x008192e0 | 0x008193c0 | exact | src/game/Spui/SPUIPieMenu.cpp:1052 |
| cSPUIPieMenu::Shutdown | 0x0081a6d0 | 0x0081a7b0 | exact | src/game/Spui/SPUIPieMenu.cpp:1455 |
| SP::cSPPieMenu::HideUTFMenu | 0x00b7c810 | 0x00b7c960 | exact | src/game/SPGonzago/SPPieMenu.cpp:47 |

**Communication screen for civilizations: show, hide and speaker text**

- What the game does: Show and Hide open and close the comm screen. SetSpeakerText sets the speaker line. SetResponseCount and LayoutCommButtons set how many response buttons are shown and lay them out. SetCivilizationInfo and SetCityInfoForWindow fill in the civ and city panels; SetRelationshipInfoForWindow fills the relationship panel. UpdateSpaceInfo refreshes space info from eight flags. DoMessage handles the close button of the comm-event window (window 0x1c3bb0c, control id 1) and radio-group sync for response buttons.
- What a mod could do: Show a custom message from a civ; read the speaker and relationship shown; detect a comm event being closed; add response buttons.
- Suggested Luau API: `comm.show(text, responses) ; comm.hide() ; ribosome.on('comm.closed', fn)`
- Value / difficulty: medium / medium. Access: call, event, hook, read-field.
- Trust: verification level "code". Which comm event types open this screen is not traced here. The 0x65ff54a handler body was not read. Not tried in game.
- Data from the source: Messages: 0x8ef0c8dd (triggers UpdateResponseButtonClipping), 0x65ff54a (comm proc). Window 0x1c3bb0c (comm event). Button ids 0x57df5c8-0x57df5ca, 0x5e51d28, 0x5e51d30. Strings: ScrollFrameVerticalGeneric.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUICommScreen::Show | 0x00dd2e80 | 0x00dd2e10 | exact | src/game/SPGonzago/SPUICommScreen.cpp:1934 |
| SP::cSPUICommScreen::Hide | 0x00dd30d0 | 0x00dd3060 | exact | src/game/SPGonzago/SPUICommScreen.cpp:2017 |
| SP::cSPUICommScreen::SetSpeakerText | 0x00dd2ad0 | 0x00dd2a60 | equivalent | src/game/SPGonzago/SPUICommScreen.cpp:1801 |
| SP::cSPUICommScreen::SetResponseCount | 0x00dd3ed0 | 0x00dd3e60 | equivalent | src/game/SPGonzago/SPUICommScreen.cpp:2358 |
| SP::cSPUICommScreen::UpdateResponseButtonFormatting | 0x00dd32a0 | 0x00dd3230 | equivalent | src/game/SPGonzago/SPUICommScreen.cpp:2083 |
| SP::cSPUICommScreen::SetCivInfoForWindow | 0x00dd35c0 | 0x00dd3550 | exact | src/game/SPGonzago/SPUICommScreen.cpp:2151 |
| SP::cSPUICommScreen::SetCityInfoForWindow | 0x00dd3810 | 0x00dd37a0 | equivalent | src/game/SPGonzago/SPUICommScreen.cpp:2190 |
| SP::cSPUICommScreen::SetRelationshipInfoForWindow | 0x00dd2240 | 0x00dd21d0 | exact | src/game/SPGonzago/SPUICommScreen.cpp:1506 |
| SP::cSPUICommScreen::UpdateSpaceInfo | 0x00dd4b20 | 0x00dd4ab0 | equivalent | src/game/SPGonzago/SPUICommScreen.cpp:2693 |
| SP::cSPUICommScreen::DoMessage | 0x00dd5160 | 0x00dd50f0 | equivalent | src/game/SPGonzago/SPUICommScreen.cpp:2842 |
| SP::cSPUICommScreen::Init | 0x00dd4260 | 0x00dd41f0 | exact | src/game/SPGonzago/SPUICommScreen.cpp:2510 |

**Ban-content (spyglass) mode**

- What the game does: ToggleBanningContent turns on ban mode: it sets the global ban flag, plays a cursor sound, shows the mode windows, and takes a pause gate on game time so the world freezes. EndBanMode reverses it and sends a message (0x5d1536c). DoBan bans the object under the cursor and sends 0x4715068 or 0x452e0ca depending on the result. GetBannability and GetBanMode check whether an object can be banned, using a key from GetKey (the object's id, group and name). ShowConfirmationDialog asks first.
- What a mod could do: Know when the player enters or leaves ban mode; decide which objects can be banned; add a ban rule; react after a ban.
- Suggested Luau API: `ribosome.on('ui.banMode.start', fn) ; ribosome.on('ui.banMode.end', fn) ; ban.canBan(obj)`
- Value / difficulty: medium / medium. Access: event, call, hook.
- Trust: verification level "code". What a ban does to the world (removes content for the game or for this save) is not established from these functions alone. Not tried in game.
- Data from the source: Messages: 0x5d1536c (ban mode ended), 0x4715068 and 0x452e0ca (ban result), 0x44dae7f (ban dialog broadcast), 0x5ecbdffd (ban cursor), 0xf212a38b (ban content cursor). Pause gate hash 0x4bf38a7. Cursor names cursor-ban-mode, cursor-ban-content, cursor_spyglass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeInputStrategy::ToggleBanningContent | 0x00dd17f0 | 0x00dd1780 | exact | src/game/SPGonzago/SPUIBanningContent.cpp:871 |
| SP::cUIBanningContent::EndBanMode | 0x00dd1840 | 0x00dd17d0 | exact | src/game/SPGonzago/SPUIBanningContent.cpp:886 |
| SP::cUIBanningContent::DoBan | 0x00dd1910 | 0x00dd18a0 | exact | src/game/SPGonzago/SPUIBanningContent.cpp:921 |
| SP::cUIBanningContent::GetName | 0x00dd19c0 | 0x00dd1950 | exact | src/game/SPGonzago/SPUIBanningContent.cpp:949 |
| SP::cUIBanningContent::ShowConfirmationDialog | 0x00dd1aa0 | 0x00dd1a30 | equivalent | src/game/SPGonzago/SPUIBanningContent.cpp:983 |
| SP::cUIBanningContent::GetKey | 0x00dd1730 | 0x00dd16c0 | exact | src/game/SPGonzago/SPUIBanningContent.cpp:845 |
| SP::cUIBanningContent::Init | 0x00dd12f0 | 0x00dd1280 | exact | src/game/SPGonzago/SPUIBanningContent.cpp:697 |
| SP::cUIBanningContent::Shutdown | 0x00dd14b0 | 0x00dd1440 | exact | src/game/SPGonzago/SPUIBanningContent.cpp:741 |

**Photo list: move, delete, send, and read photo metadata**

- What the game does: The photo browser lists photos taken in play mode. RemovePhoto deletes a photo's file (optional). MovePhoto moves a photo into the save area. DeleteSelected, DeleteAll, MoveAll and the move and delete modes act on the selection. GetCreatureNameFromPhotoGUID reads the creature name attached to a photo, GetCurrentPhotoKey reads the current photo's key, and SaveThumbnail writes a thumbnail. ShowSendEmailWindow opens the send dialog.
- What a mod could do: React to a photo being taken or saved, export photos for a mod's gallery, or read which creature is in a photo. A mod could move or delete photos under its own rules.
- Suggested Luau API: `ribosome.on('photo.saved', fn); ribosome.photos.list() -> { guid, creature, path }`
- Value / difficulty: medium / medium. Access: call, event, read-field.
- Trust: verification level "unchecked". File moves and deletes touch the user's save folder; a mod must be careful. The photo-saved handler is partly decompiled. Not tried in game.
- Data from the source: Save area ID 0x11ac196 (photo folder). Photo file path built from the GUID.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModePhotoBrowser::MovePhoto | 0x00632320 | 0x00632310 | equivalent | src/game/SPEditors/SPPlayModePhotoBrowser.cpp:1724 |
| SP::cSPPlayModePhotoBrowser::RemovePhoto | 0x006320d0 | 0x006320c0 | equivalent | src/game/SPEditors/SPPlayModePhotoBrowser.cpp:1677 |
| SP::cSPPlayModePhotoBrowser::DeleteSelected | 0x00632660 | 0x00632650 | exact | src/game/SPEditors/SPPlayModePhotoBrowser.cpp:1778 |
| SP::cSPPlayModePhotoBrowser::GetCurrentPhotoKey | 0x00632d60 | 0x00632d50 | exact | src/game/SPEditors/SPPlayModePhotoBrowser.cpp:1980 |
| SP::cSPPlayModePhotoBrowser::GetCreatureNameFromPhotoGUID | 0x00631e50 | 0x00631e40 | equivalent | src/game/SPEditors/SPPlayModePhotoBrowser.cpp:1638 |
| SP::cSPPlayModePhotoBrowser::ShowSendEmailWindow | 0x00630f20 | 0x00630f10 | equivalent | src/game/SPEditors/SPPlayModePhotoBrowser.cpp:1151 |
| cSPPlayModePhotoBrowser::PhotoSaved handler (FUN_00633560) | 0x00633560 | 0x00633550 | equivalent | src/game/SPEditors/SPPlayModePhotoBrowser.cpp:2257 |
| SP::cSPPlayModePhotoBrowser::Init | 0x006339e0 | 0x006339d0 | exact | src/game/SPEditors/SPPlayModePhotoBrowser.cpp:2420 |

**Play mode UI: windows, groups, tooltips, prompts and dialogs**

- What the game does: cSPPlayModeUI manages the play-mode window tree. It finds windows by ID, toggles visibility and enabled state by group, sets editor text, adds and removes tooltips, sets the YouTube prompt, shows or hides the YouTube login dialog, and shows the send-email dialog. Camera-control buttons zoom and rotate the creature camera (via cCreatureCameraBase). Init builds the camera-control layout.
- What a mod could do: Show or hide a mod's own buttons next to the play-mode bar, set a prompt, or react to the camera controls. A mod could also change the text in an editor field.
- Suggested Luau API: `ribosome.ui.setGroupVisible(groupId, true); ribosome.ui.setText(id, text)`
- Value / difficulty: medium / hard. Access: call, write-field.
- Trust: verification level "unchecked". Window IDs are opaque hashes; many are set through the UI layout files. Not tried in game.
- Data from the source: Window IDs are hashes (for example 0x3e831e4, 0x5ac71d9, 0x44594d8). Camera-control window groups use 0x40464100 layout. Button effect IDs gBtnFx0..3 map to zoom and rotate.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModeUI::Init | 0x006358c0 | 0x006358b0 | exact | src/game/SPEditors/SPPlayModeUI.cpp:1447 |
| SP::cSPPlayModeUI::Shutdown | 0x006373e0 | 0x006373d0 | exact | src/game/SPEditors/SPPlayModeUI.cpp:1951 |
| SP::cSPPlayModeUI::Update | 0x00634c80 | 0x00634c70 | exact | src/game/SPEditors/SPPlayModeUI.cpp:1042 |
| SP::cSPPlayModeUI::SetUIGroupVisible | 0x00635760 | 0x00635750 | exact | src/game/SPEditors/SPPlayModeUI.cpp:1392 |
| SP::cSPPlayModeUI::SetEnabled | 0x00634ef0 | 0x00634ee0 | exact | src/game/SPEditors/SPPlayModeUI.cpp:1144 |
| SP::cSPPlayModeUI::SetEditorText | 0x00635010 | 0x00635000 | exact | src/game/SPEditors/SPPlayModeUI.cpp:1189 |
| SP::cSPPlayModeUI::AddToolTip | 0x00635040 | 0x00635030 | exact | src/game/SPEditors/SPPlayModeUI.cpp:1197 |
| SP::cSPPlayModeUI::SetYTPrompt | 0x00635310 | 0x00635300 | exact | src/game/SPEditors/SPPlayModeUI.cpp:1290 |
| SP::cSPPlayModeUI::SetSendEmailDialogVisibility | 0x00635400 | 0x006353f0 | exact | src/game/SPEditors/SPPlayModeUI.cpp:1336 |
| SP::cSPEditorUI::CreateNewCreature | 0x00635810 | 0x00635800 | exact | src/game/SPEditors/SPPlayModeUI.cpp:1419 |
| SP::cSPPlayModeUI::HideYouTubeLoginDialog | 0x00636260 | 0x00636250 | exact | src/game/SPEditors/SPPlayModeUI.cpp:1631 |

**Space view UI message router**

- What the game does: UIHandler::HandleMessage routes messages for the space view. It records a recorder event and refreshes the active tool UI on one message, refreshes a badge on another, handles a special message whose type is 0xddb63e53, shows or hides a window on two more, and stops the SPG_MasterBadge effect when a name-table entry arrives. cSPUISpace::DoMessage handles focus changes and a sound on one message type.
- What a mod could do: Subscribe to the same message IDs to react to space UI state changes, such as tool UI refreshes or badge changes.
- Suggested Luau API: `ribosome.on('spaceui.toolRefresh', fn)`
- Value / difficulty: medium / easy. Access: message, hook.
- Trust: verification level "unchecked". Message IDs are hashes; their meaning is inferred from the handler bodies. Code reading only; not tried in game.
- Data from the source: Message IDs: 0x62b45bb, 0x38cf2fc, 0xf62def (type 0xddb63e53), 0x3ac86ad, 0x3ac86b5, 0x44f1189 (SPG_MasterBadge); windows 0x7ce6631, 0x664c270; DoMessage uses message type codes 2, 7, 10.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::RefreshActiveToolUI | 0x01074bb0 | 0x01074be0 | exact | src/game/SPGonzago/SPUISpace.cpp:11664 |
| SP::cSPUISpace::DoMessage | 0x01072d40 | 0x01072d70 | equivalent | src/game/SPGonzago/SPUISpace.cpp:11180 |

**Sporepedia and Spore Guide context launch**

- What the game does: ShowContextSensitiveSporepedia and ShowContextSensitiveSporeGuide open the Sporepedia or the Spore Guide for the current game mode. The Sporepedia one maps the current mode (mode IDs 0x1654c00-0x1654c04 and more) to the right page and launches with a hash.
- What a mod could do: Open the Sporepedia or the guide on a page from a script; add help for a mod mode.
- Suggested Luau API: `ui.openSporepedia(page) ; ui.openSporeGuide(page)`
- Value / difficulty: low / easy. Access: call.
- Trust: verification level "unchecked". Both are equivalent, not byte-exact. Page list not enumerated. Not tried in game.
- Data from the source: Mode IDs 0x1654c00 to 0x1654c04 (and more in the enum at SPUIGlobalUI.cpp:1541 region).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::ShowContextSensitiveSporepedia | 0x00e02040 | 0x00e02010 | equivalent | src/game/SPGonzago/SPUIGlobalUI.cpp:1541 |
| SP::ShowContextSensitiveSporeGuide | 0x00e02200 | 0x00e021d0 | equivalent | src/game/SPGonzago/SPUIGlobalUI.cpp:1622 |

**Window-level actions: bool state events, shade colour and message-type setup**

- What the game does: cSPUIBehaviorWinBoolStateEvent::Activate fires when a boolean window state changes. WinEvent SetWinMessageType and SetMessageWinId set which window message and which window the event listens to. ShadeColor::Init stores a from and to colour; Apply interpolates a window's shade colour; CopyFromWindow reads the current colour off the window.
- What a mod could do: Tint or fade a mod's window to a colour on a state change; listen for a specific window's message.
- Suggested Luau API: `ui.window(id):fadeTo(color, seconds)`
- Value / difficulty: low / medium. Access: call, write-field.
- Trust: verification level "unchecked". Static reading only. The Activate and setter entries are equivalent rather than exact. The window ID scheme (hex IDs in layouts) is not decoded here.
- Data from the source: Window message type and window ID are set through these calls; shade colours are unsigned colour values.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIBehaviorWinBoolStateEvent::Activate | 0x007fe8c0 | 0x007fe9e0 | equivalent | src/game/Spui/SPUIBehaviorWinEvent.cpp:292 |
| cSPUIBehaviorWinEventBase::SetWinMessageType | 0x007fec00 | 0x007fecd0 | equivalent | src/game/Spui/SPUIBehaviorWinEvent.cpp:367 |
| cSPUIBehaviorWinEventBase::SetMessageWinId | 0x007fec90 | 0x007fed60 | equivalent | src/game/Spui/SPUIBehaviorWinEvent.cpp:389 |
| cSPUIBehaviorWinInterpolatorShadeColor::Apply | 0x007ff570 | 0x007ff690 | exact | src/game/Spui/SPUIBehaviorWinInterpolator.cpp:52 |
| cSPUIBehaviorWinInterpolatorShadeColor::Init | 0x007ff5d0 | 0x007ff6f0 | exact | src/game/Spui/SPUIBehaviorWinInterpolator.cpp:67 |
| cSPUIBehaviorWinInterpolatorShadeColor::copy_from_value_from_window | 0x007ff600 | 0x007ff720 | exact | src/game/Spui/SPUIBehaviorWinInterpolator.cpp:75 |

### UI framework: layouts, behaviours, widgets and text

The data-driven layer under every window.

**Data-driven UI behaviours: events, predicates, actions and broadcast messages**

- What the game does: SPUIBehavior is a small graph: a behaviour event owns predicates and actions (AddPredicate, AddAction, RemovePredicate, RemoveAction). A predicate such as WinState tests a window's state bits (query types 0, 1 and 2 test different bits or child state). Behaviours are read from data by serialization (SerMarshaller Read, SerUpdate). IBehaviorBroadcastServer::Add sends or posts a behaviour message to the game's message server. Messages with IDs below 0x1d are posted or sent; a few special IDs are treated differently.
- What a mod could do: Make a UI element react to a game message (for example a mod message) without script; send a mod message from a UI event; tell a mod's UI to change state when the game changes state.
- Suggested Luau API: `ribosome.on('ui.message.<id>', fn); ui.bindWinEvent(windowId, 'state', fn); ribosome.hook('IBehaviorBroadcastServer::Add', fn)`
- Value / difficulty: medium / hard. Access: message, event, hook, tuning.
- Trust: verification level "code". Static reading only. Meaning of the special message IDs and the query types is inferred from the code, not confirmed. Behaviour data is loaded from resources, so new behaviours need data as well as code. Not run in game.
- Data from the source: Broadcast message IDs: special cases 0x25a5f95, 0x25a5f9a, 0x25a61c5, 0x25c8cb3; IDs below 0x1d go to the message server (posted or sent depending on the flag). Property table sBehaviorEventProps at 0x01542788. Predicate query types 0, 1, 2.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIBehaviorEventBase::AddPredicate | 0x007f9d90 | 0x007f9eb0 | exact | src/game/Spui/SPUIBehavior.cpp:1244 |
| cSPUIBehaviorEventBase::AddAction | 0x007f9e20 | 0x007f9f40 | exact | src/game/Spui/SPUIBehavior.cpp:1259 |
| cSPUIBehaviorEventBase::RemovePredicate | 0x007f9ee0 | 0x007fa000 | exact | src/game/Spui/SPUIBehavior.cpp:1278 |
| cSPUIBehaviorEventBase::RemoveAction | 0x007f9f60 | 0x007fa080 | exact | src/game/Spui/SPUIBehavior.cpp:1293 |
| cSPUIBehaviorEventBase::SerUpdate | 0x007fa1d0 | 0x007fa2f0 | exact | src/game/Spui/SPUIBehavior.cpp:1367 |
| EA::UTFWin::SerMarshaller<cISPUIBehaviorPredicate>::Read | 0x007fa780 | 0x007fa8a0 | exact | src/game/Spui/SPUIBehavior.cpp:1513 |
| cSPUIWinEventBroadcaster::BroadcastMessage | 0x007fa390 | 0x007fa4b0 | equivalent | src/game/Spui/SPUIBehavior.cpp:1406 |
| cSPUIBehaviorPredicateWinState::Evaluate | 0x007ffc70 | 0x007ffd90 | equivalent | src/game/Spui/SPUIBehaviorWinStatePredicate.cpp:54 |
| cSPUIBehaviorEventBase::SetStateString | 0x007fc690 | 0x007fc7b0 | exact | match/slices/s007fc690/s007fc690.cpp |
| cSPUIBehaviorEventBase::SetStateInt | 0x007fc790 | 0x007fc8b0 | exact | match/slices/s007fc790/s007fc790.cpp |

**UI layout files: token format for objects, properties and values**

- What the game does: SPUISerialization parses and writes UI layouts as token streams. ParseObject reads an 'object' element with attributes clsid and id and then its props. ParseProp reads a 'prop' element with propid, type and count (a 'Comment' prop is skipped); the value is inline for one value or child elements for arrays. Type names are mapped through a sorted lookup table (LookupCode, about 0x16 entries). Values go into pooled allocations, object references are kept in an rb-tree, and a matching writer (WriteProp, WriteValue) can serialize the records back out.
- What a mod could do: Author new UI screens or patch existing ones in text, without touching the executable: change a window's properties, add objects with new class ids, retarget bindings, and reload layouts. Round-tripping through the writer could let a mod dump a layout to inspect it.
- Suggested Luau API: `ui.loadLayoutFile(path) / ui.patchLayout(layoutKey, {windowId={propId=value}}); ui.dumpLayout(layoutKey) -> text`
- Value / difficulty: medium / hard. Access: read-field, write-field, call.
- Trust: verification level "code". The XML tokenizer and the layout loader (SPUILayout) are outside this batch, so the complete file grammar is not confirmed. The lookup table contents were not dumped. Whether the shipped game reads loose layout files or only packed resources is not shown here. Nothing has been tested.
- Data from the source: Element names 'object' and 'prop'; attributes 'clsid', 'id', 'propid', 'type', 'count'; the special prop name 'Comment'. Object and prop ids are numeric (wcstoul with base 0). Type names resolved by ParseTypeName and LookupCode.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| 'anonymous namespace'::cSPUISerializeHelper::ParseObject | 0x0082d910 | 0x0082d9f0 | exact | src/game/Spui/SPUISerialization.cpp:1016 |
| 'anonymous namespace'::cSPUISerializeHelper::ParseProp | 0x0082d480 | 0x0082d560 | equivalent | src/game/Spui/SPUISerialization.cpp:920 |
| 'anonymous namespace'::cSPUISerializeHelper::ParseProps | 0x0082d7b0 | 0x0082d890 | equivalent | src/game/Spui/SPUISerialization.cpp:989 |
| 'anonymous namespace'::cSPUISerializeHelper::ParseValue | 0x0082acb0 | 0x0082ad90 | equivalent | src/game/Spui/SPUISerialization.cpp:425 |
| 'anonymous namespace'::cSPUISerializeHelper::LookupDataType | 0x0082afe0 | 0x0082b0c0 | equivalent | src/game/Spui/SPUISerialization.cpp:431 |
| 'anonymous namespace'::cSPUIDeserializeHelper::ProcessStream | 0x0082cd30 | 0x0082ce10 | equivalent | src/game/Spui/SPUISerialization.cpp:684 |
| 'anonymous namespace'::cSPUIDeserializeHelper::ReadProperty | 0x0082b310 | 0x0082b3f0 | equivalent | src/game/Spui/SPUISerialization.cpp:499 |
| 'anonymous namespace'::cSPUISerializeHelper::WriteProp | 0x0082c420 | 0x0082c500 | exact | src/game/Spui/SPUISerialization.cpp:625 |

**Load, hot-reload and filter UI layout resources**

- What the game does: cSPUILayoutObjectCollection subscribes to resource-changed notifications. ResourceChanged flushes a cache (type 6) and reloads the layout when a matching resource changes. cSPUIResourcesKeyFilter accepts two resource types (0xef7d16e1 and 0x0510a95b), which are the layout-related resource types. cSPUILayoutResourceFactory registers the resource types it supports. Init loads layouts by name and instance.
- What a mod could do: Ship new or replacement UI layouts as resources; reload a layout while testing a mod without restarting; enumerate the layouts that are loaded.
- Suggested Luau API: `ui.loadLayout(key) / ui.unloadLayout(key) / ui.listLayouts(); ribosome.on('ui.layoutChanged', fn)`
- Value / difficulty: medium / medium. Access: call, hook, event, read-field.
- Trust: verification level "code". Static reading only. The factory's type list is returned from a function that may depend on more than the two types seen. Whether a mod can override a layout that the base game also ships depends on resource lookup order, which was not traced here.
- Data from the source: Resource types 0xef7d16e1 and 0x0510a95b; cache flush type 6; layout key instance/group pairs such as 'TitleScreen' (0x40464100 group, 0x5b598fa) and 'Hint' (0x40464100, 0xcbdf6e1d).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUILayoutObjectCollection::ResourceChanged | 0x0080feb0 | 0x0080ff50 | exact | src/game/Spui/SPUILayout.cpp:404 |
| cSPUILayoutObjectCollection::subscribe_to_resource_changed_notifications | 0x0080fe10 | 0x0080feb0 | exact | src/game/Spui/SPUILayout.cpp:383 |
| cSPUIResourcesKeyFilter::IsKeyIncluded | 0x0080fef0 | 0x0080ff90 | exact | src/game/Spui/SPUILayout.cpp:413 |
| cSPUILayoutResourceFactory::Init | 0x0080ff50 | 0x0080fff0 | exact | src/game/Spui/SPUILayout.cpp:419 |
| cSPUILayoutResourceFactory::GetSupportedTypes | 0x0080ffa0 | 0x00810040 | exact | src/game/Spui/SPUILayout.cpp:427 |
| cSPUILayoutObjectCollection::Init | 0x0080fd60 | 0x0080fe00 | exact | src/game/Spui/SPUILayout.cpp:362 |

**Layout manager: camera and UI model config keys**

- What the game does: cSPUILayoutManager::ReadCameraConfig reads seven integer properties from the property manager by hash key (0x280852f1, 0x2ae0c7e, 0x4ea8f1a, 0x65cce6d, 0x65cce70, 0x65cce73, 0x65cf1b6, 0x65e3a82, 0x65e3a85), stores each value as a model type key with fixed constants, and then clears a tree and calls a teardown. The function name says camera, but the keys are only passed to SetModelTypeKey.
- What a mod could do: Change layout tuning values for the UI from property files. Inspect which model keys the layout uses.
- Suggested Luau API: `tuning.get('layout', key) / tuning.set(...)`
- Value / difficulty: medium / medium. Access: tuning, read-field.
- Trust: verification level "unchecked". Read from the decompiled C++ only; not tested in the game. The camera name may not be right: the function reads model type keys, not camera fields. MergeFeedback and ShuffleEvents shuffle or merge feedback lists using the game RNG; their use for gameplay is unclear.
- Data from the source: Property keys listed above. Model type keys 0x99e92f05, 0x4e3f7777, 0x47c10953, 0x72c49181, 0xbc1041e6, 0x2090a11b, 0xc15695da. Ints read where property type is 9.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUILayoutManager::ReadCameraConfig | 0x00baa930 | 0x00baaac0 | equivalent | src/game/SPGonzago/SPUIGlobalUICiv.cpp:1202 |
| cSPUILayoutManager::ShuffleEvents | 0x00baac30 | 0x00baadc0 | equivalent | src/game/SPGonzago/SPUIGlobalUICiv.cpp:1333 |
| cSPUILayoutManager::MergeFeedback | 0x00baad00 | 0x00baae90 | equivalent | src/game/SPGonzago/SPUIGlobalUICiv.cpp:1350 |

**Create, style, anchor and tree-walk UI windows**

- What the game does: SPUIHelpers creates windows (CreateNewWindow, CreateTextWindow, CreateWindowFromResource, CreateButtonFromResource), sets their image, material, shader, scale and rotation, sets tooltip text, auto-sizes a window to its text, anchors windows to the screen or to another window, centers a window at a point, and walks the window tree depth first (VisitWindowTreeDepthFirst).
- What a mod could do: Build mod UI from script with the same helpers the game uses; restyle existing windows; find windows by walking the tree.
- Suggested Luau API: `ui.createWindow{kind='text', text=..., parent=..., anchor='screen-top-right'}; ui.visitWindows(root, fn)`
- Value / difficulty: medium / medium. Access: call.
- Trust: verification level "unchecked". Static reading only. Several are equivalent rather than exact. Window ownership and release rules were not traced, which matters for scripted creation.
- Data from the source: Resource keys for images and styles; window IDs are hashed values in layouts.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SPUIHelpers::CreateNewWindow | 0x00806370 | 0x00806460 | exact | src/game/Spui/SPUIHelpers.cpp:1351 |
| SPUIHelpers::CreateTextWindow | 0x008064c0 | 0x008065b0 | exact | src/game/Spui/SPUIHelpers.cpp:1383 |
| SPUIHelpers::CreateWindowFromResource | 0x00807880 | 0x00807970 | exact | src/game/Spui/SPUIHelpers.cpp:1930 |
| SPUIHelpers::CreateButtonFromResource | 0x00808930 | 0x008089e0 | exact | src/game/Spui/SPUIHelpers.cpp:2382 |
| SPUIHelpers::SetWindowImage | 0x00807bb0 | 0x00807ca0 | exact | src/game/Spui/SPUIHelpers.cpp:2032 |
| SPUIHelpers::SetWindowScale | 0x00808190 | 0x00808240 | exact | src/game/Spui/SPUIHelpers.cpp:2170 |
| SPUIHelpers::SetWindowRotation | 0x00808230 | 0x008082e0 | exact | src/game/Spui/SPUIHelpers.cpp:2193 |
| SPUIHelpers::SetWindowSPShader | 0x00807dc0 | 0x00807eb0 | exact | src/game/Spui/SPUIHelpers.cpp:2086 |
| SPUIHelpers::SetWindowSPMaterial | 0x00808ad0 | 0x00808b80 | exact | src/game/Spui/SPUIHelpers.cpp:2420 |
| SPUIHelpers::SetTooltipText | 0x00806de0 | 0x00806ed0 | equivalent | src/game/Spui/SPUIHelpers.cpp:1643 |
| SPUIHelpers::AutoSizeWindowForText | 0x00806e40 | 0x00806f30 | exact | src/game/Spui/SPUIHelpers.cpp:1657 |
| SPUIHelpers::AnchorWindowToScreen | 0x008070d0 | 0x008071c0 | equivalent | src/game/Spui/SPUIHelpers.cpp:1728 |
| SPUIHelpers::VisitWindowTreeDepthFirst | 0x00807d30 | 0x00807e20 | exact | src/game/Spui/SPUIHelpers.cpp:2069 |
| CenterWindowAtPoint | 0x00806ca0 | 0x00806d90 | equivalent | src/game/Spui/SPUIHelpers.cpp:1612 |

**Set images, colors and icons on a standard UI drawable**

- What the game does: SPUIStdDrawable keeps per-state image info. SetImage sets the main image for an index, SetImageIcon sets an icon image, SetImageColor and SetImageIconColor set tint colors, and SetImageIconOffset moves the icon. PickImageInfo chooses which state's image info applies from a flags word, and GetImageInfo and GetImageIcon read them. HitTest tests a point against the drawable.
- What a mod could do: Change a button's art or tint at runtime (for example to show a mod's state or a highlight), or swap the icon on a widget that a mod shows.
- Suggested Luau API: `ui.widget.setImage(window, state, image); ui.widget.setTint(window, state, rgba); ui.widget.setIcon(window, state, image)`
- Value / difficulty: medium / medium. Access: call, read-field, write-field.
- Trust: verification level "unchecked". The meaning of each state index is inferred from PickImageInfo flags, not confirmed. Image loading (which resources a mod may supply) is outside this batch. Not tested.
- Data from the source: Image index selects a state slot. Flags word chooses the state in PickImageInfo. Image and icon are EA UTFWin Image objects.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIStdDrawable::SetImage | 0x008316b0 | 0x00831790 | exact | src/game/Spui/SPUIStdDrawable.cpp:745 |
| cSPUIStdDrawable::SetImageIcon | 0x00831760 | 0x00831840 | exact | src/game/Spui/SPUIStdDrawable.cpp:766 |
| cSPUIStdDrawable::SetImageColor | 0x00831170 | 0x00831250 | exact | src/game/Spui/SPUIStdDrawable.cpp:582 |
| cSPUIStdDrawable::SetImageIconColor | 0x00831380 | 0x00831460 | exact | src/game/Spui/SPUIStdDrawable.cpp:651 |
| cSPUIStdDrawable::GetImageInfoForState | 0x00831410 | 0x008314f0 | exact | src/game/Spui/SPUIStdDrawable.cpp:669 |
| cSPUIStdDrawable::image_info | 0x00830c00 | 0x00830ce0 | exact | src/game/Spui/SPUIStdDrawable.cpp:399 |
| cSPUIStdDrawable::GetImageIcon | 0x00830cf0 | 0x00830dd0 | exact | src/game/Spui/SPUIStdDrawable.cpp:446 |
| cSPUIStdDrawable::HitTest | 0x008315c0 | 0x008316a0 | exact | src/game/Spui/SPUIStdDrawable.cpp:719 |

**Read and fill form fields in Pollen XHTML windows**

- What the game does: The XHTML window keeps a list of form elements. GetFormControlValue and SetFormControlValue read and write a control's value. SubmitForm finds the enabled submit element and sends the form. OnKeyDown handles keyboard input, and CreateXHTMLButton and CreateFormControl build controls.
- What a mod could do: Pre-fill or read login and asset forms in in-game web views. Trigger a submit from a script, or catch the values before they are sent.
- Suggested Luau API: `xhtml.getField(form, name) ; xhtml.setField(form, name, value) ; xhtml.onSubmit(fn)`
- Value / difficulty: medium / medium. Access: call, hook, read-field, write-field.
- Trust: verification level "unchecked". Form layout is the XHTML from the server. The fields that exist depend on the page. Not tested in game.
- Data from the source: Submit type string L"submit" (gValSubmit). Window ID 0xeeee8218 is the submit button. Submit button ID member at +0xa888.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Pollen::cXHTMLWin::GetFormControlValue | 0x006248d0 | 0x00624900 | exact | src/game/SPEditors/SPXHTMLWin.cpp:1791 |
| SP::Pollen::cXHTMLWin::SetFormControlValue | 0x00623c90 | 0x00623cc0 | equivalent | src/game/SPEditors/SPXHTMLWin.cpp:1464 |
| SP::Pollen::cXHTMLWin::SubmitForm | 0x00623660 | 0x00623690 | exact | src/game/SPEditors/SPXHTMLWin.cpp:1333 |
| SP::Pollen::cXHTMLWin::OnKeyDown | 0x00623ef0 | 0x00623f20 | exact | src/game/SPEditors/SPXHTMLWin.cpp:1533 |
| SP::Pollen::CreateXHTMLButton | 0x006230b0 | 0x006230e0 | exact | src/game/SPEditors/SPXHTMLWin.cpp:1130 |
| SP::Pollen::cXHTMLWin::CreateFormControl | 0x00624080 | 0x006240b0 | equivalent | src/game/SPEditors/SPXHTMLWin.cpp:1586 |

**Restyle XHTML form controls through image resources**

- What the game does: Control appearance loads image resources by name for each state (norm, hl, act, off, on) for buttons, checkboxes, radio boxes and scroll bars. It also builds hit masks from resources.
- What a mod could do: Replace button, checkbox, radio and scroll images by providing resources with the same names.
- Suggested Luau API: `ui.replaceImage('button-generic-norm', png)`
- Value / difficulty: low / medium. Access: read-field.
- Trust: verification level "unchecked". Resource loading depends on the resource manager, not checked here. Not tested in game.
- Data from the source: Resource names: button-generic-norm/hl/act/off, button-chckbox-on-*, radiobox-*, text-bakgrnd, scroll-arrows-up/down/left/right, scroll-thumb, scroll-bkgrnd-opaque, hit masks button-generic-hitmask, button-chckbox-hitmask, radiobox-hitmask.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cXHTMLControlAppearance::Init | 0x00622130 | 0x00622160 | exact | src/game/SPEditors/SPXHTMLControlAppearance.cpp:347 |
| SP::cXHTMLControlAppearance::CreateHitMaskFromResource | 0x00621db0 | 0x00621de0 | exact | src/game/SPEditors/SPXHTMLControlAppearance.cpp:220 |

**Load text styles from resources and substitute fonts**

- What the game does: LoadTextStyles reads a text style resource (type 0x248f226, group 0x248e873) into the style manager. InitFonts registers font substitutions: 'web-default' maps to 'Palatino Sans Infl Com' and 'monospace' maps to 'Lucida Console'.
- What a mod could do: Swap the font used for a font family in mod UI; add a text style resource for mod text.
- Suggested Luau API: `ui.fontSubstitute(name, font)`
- Value / difficulty: low / medium. Access: call, write-field.
- Trust: verification level "unchecked". Static reading only. Font files come from the game's resources, so new fonts also need the shipped asset path. Not run in game.
- Data from the source: Text style resource type 0x248f226 and group 0x248e873; font names 'web-default', 'monospace'.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| 'anonymous namespace'::sLoadTextStylesFromCSS | 0x00815bd0 | 0x00815cc0 | equivalent | src/game/Spui/SPUIMainWin.cpp:1361 |
| cSPUIMainWin::InitFonts | 0x00815ce0 | 0x00815dd0 | exact | src/game/Spui/SPUIMainWin.cpp:1394 |

**Token translation inside text: tuning values, property files and conditional text**

- What the game does: cTokenTranslator translates tokens inside strings. A '^p<key>^a^b^' token picks text a or b depending on a lookup (value 1 picks the first). 'prop_file:1<hex>!<hex>' loads a property list through the property manager. 'tuning_float:<hex id>' and 'tuning_int:<hex id>' insert a tuning value from the loaded list as text. The token 'br' becomes a newline.
- What a mod could do: Show a tuning value (cost, damage, speed) inside a UI string or tooltip without hard-coding it, or show different text depending on a flag.
- Suggested Luau API: `ui.translate('tuning_float:<id>') ; a mod can add its own token by hooking Translate`
- Value / difficulty: medium / medium. Access: hook, call, tuning.
- Trust: verification level "code". Read from code only and the status is complete-not-exact. The '^p' branch parses three fields; its lookup key type is not fully recovered. Not run in game.
- Data from the source: Token prefixes: '^p', 'prop_file:1', 'tuning_float:', 'tuning_int:', 'br'. Property lookups use the property manager vtable (slot 0x2c) and the tuning helpers TryGetUIntProperty and GetFloatProperty.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cTokenTranslator::Translate | 0x00b324f0 | 0x00b32600 | complete-not-exact | src/game/SPEngine/SPAccessor.cpp:103 |

**IME composition for CJK text entry**

- What the game does: IMEProxy and IMEComposition handle input method editors for text entry: composition windows, candidate lists, default fonts, and sending characters from the composition to the field.
- What a mod could do: Little for most mods; relevant only if a mod adds text entry for players writing in CJK languages.
- Suggested Luau API: `none planned`
- Value / difficulty: low / medium. Access: call.
- Trust: verification level "unchecked". Static reading only. The class name prefix 'Sims3::UI' is a dev-name artefact from the source file and may not reflect what the game calls it.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Sims3::UI::IMEProxy::HandleMessage | 0x007f5220 | 0x007f5310 | exact | src/game/Spui/IMESupport.cpp:853 |
| Sims3::UI::IMEProxy::StartCandidateList | 0x007f4500 | 0x007f45f0 | exact | src/game/Spui/IMESupport.cpp:635 |
| Sims3::UI::IMEProxy::StartComposition | 0x007f50f0 | 0x007f51e0 | equivalent | src/game/Spui/IMESupport.cpp:809 |
| Sims3::UI::IMEProxy::Update | 0x007f42e0 | 0x007f43d0 | partial | src/game/Spui/IMESupport.cpp:551 |
| Sims3::UI::IMEProxy::Init | 0x007f30e0 | 0x007f31a0 | exact | src/game/Spui/IMESupport.cpp:317 |

### Tutorial and hints

The data-driven hint system.

**Trigger and control data-driven tutorial hints by trigger ID**

- What the game does: cUIHints keeps a list of hints read from the property manager (one per entry of trigger list 0x522de06). Each hint is a small state machine: idle, waiting (period), showing (flash), life, cooldown. A hint shows when its trigger fires and its present/absent/cancel property conditions pass. TriggerHint and UnTriggerHint move a hint into or out of that cycle. SetEnabled and DisableAllHints turn the whole system off; DisableAllHints also clears a config option and posts a message. Update advances timers each frame, reading the enable option.
- What a mod could do: Fire a custom hint from a mod script when the player does something; suppress hints during a scripted cutscene; read which hint is on screen; add new hints by shipping property data; reuse the existing hint window and icon.
- Suggested Luau API: `game.hints.trigger(id) / game.hints.untrigger(id, keepState) / game.hints.setEnabled(bool) / game.hints.current(); ribosome.hook('cUIHints::TriggerHint', fn) to observe triggers`
- Value / difficulty: medium / medium. Access: call, hook, message, tuning, read-field.
- Trust: verification level "code". Static reading only; nothing was run in the game. ParseHints and UpdateHints are equivalent rather than byte-exact. The state enum meanings are inferred from the code, not from a spec. Hint content and triggers come from property data, so the trigger IDs must be taken from the data files, not from this code. Whether TriggerHint is reachable from script threads is unknown.
- Data from the source: Trigger list property 0x522de06; per-hint lists 0x522de07 (present), 0x522de08 (absent), 0x522de09 (cancel); timing 0x522de0a (period), 0x522de0b (wait), 0x7e8708c (life), 0x7e87096 (cooldown), 0x522de0c (flash), 0x522de0d (priority); text 0x522de0e, icon 0x522de10, flash instance 0x522de11, type instance 0x5234ce1, text colour 0x522de12. Config option 0x5b5bb5e read as enable flag; option 0x4ea96cb cleared on disable. Message 0x670eccd posted on disable. Hint window layout 'Hint' (instance 0x40464100). Cheat string 'killallhints' registered in Init.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cUIHints::TriggerHint | 0x0067c830 | 0x0067c7f0 | exact | src/game/Spui/SPHints.cpp:1084 |
| cUIHints::UnTriggerHint | 0x0067c8c0 | 0x0067c880 | exact | src/game/Spui/SPHints.cpp:1118 |
| cUIHints::SetEnabled | 0x0067c420 | 0x0067c3e0 | exact | src/game/Spui/SPHints.cpp:939 |
| DisableAllHints | 0x0067c790 | 0x0067c750 | exact | src/game/Spui/SPHints.cpp:1065 |
| cUIHints::Update | 0x0067c960 | 0x0067c920 | exact | src/game/Spui/SPHints.cpp:1137 |
| cUIHints::UpdateHints | 0x0067c450 | 0x0067c410 | equivalent | src/game/Spui/SPHints.cpp:951 |
| cUIHints::ParseHints | 0x0067b4c0 | 0x0067b480 | equivalent | src/game/Spui/SPHints.cpp:647 |
| cUIHints::Init | 0x0067ba10 | 0x0067b9d0 | exact | src/game/Spui/SPHints.cpp:719 |
| cUIHints::AddCondition | 0x0067ca50 | 0x0067ca10 | exact | src/game/Spui/SPHints.cpp:1180 |
| cUIHints::Refresh | 0x0067c9b0 | 0x0067c970 | exact | src/game/Spui/SPHints.cpp:1149 |

**Hint condition evaluator (tutorial triggers by ID)**

- What the game does: GonzagoHintConditions takes a condition hash and returns true or false. About 133 conditions are checked. Some are game-mode checks (editor, cell, creature, tribe, civ, space). Some read and set the hint tracker (IsDone and MarkDone with hash IDs such as 0x52da204, 0x52da205, 0x5300aea). Creature-stage conditions test avatar values against tuning floats (DAT_01582e1c, DAT_01687a10, DAT_0169e35c), posse counts, and a terrain height. Civ-stage conditions test cities (blocked, has hall, building query flags), the player civ flags mb430 and mb431, population or building counts, and a value mF98 above 100. FUN_00e094f0 is the entry point that forwards to it.
- What a mod could do: Write new tutorial hints, or change when existing ones fire, by replacing a condition's answer. Read which hints the player has completed. Add new hint conditions that check the same state.
- Suggested Luau API: `tutorial.overrideCondition(hashOrName, fn) / tutorial.isDone(hintId) / tutorial.markDone(hintId) / ribosome.hook('FUN_00e094f0', fn)`
- Value / difficulty: medium / medium. Access: hook, read-field, write-field.
- Trust: verification level "code". Read from the decompiled C++ only; not tested in the game. Condition hashes are not mapped to names in this batch, so each one needs its string name found elsewhere. The thresholds read from DAT addresses whose values are not shown here. Side effects: some checks call MarkDone, so reading a hint can change state.
- Data from the source: Condition hashes (for example 0xbb2129cd, 0x3158bf4f, 0xadfcd351). Hint-tracker IDs 0x52da204, 0x52da205, 0x5300aea, 0x52da1f2 to 0x52da1f6, 0x566493f, 0x566492c. Player civ flags mb430, mb431, mF98. Creature thresholds DAT_01582e1c, DAT_01687a10, DAT_0169e35c, and mF14 > 25.0.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| GonzagoHintConditions | 0x00e07e70 | 0x00e07e50 | equivalent | src/game/SPGonzago/SPUIHintConditions.cpp:314 |
| FUN_00e094f0 (entry point) | 0x00e094f0 | 0x00e094d0 | exact | src/game/SPGonzago/SPUIHintConditions.cpp:882 |

**Tutorial checklist UI rows and category toggles**

- What the game does: The checklist UI (CScenarioTutorialsChecklistUI, sub_ef79d0 to sub_ef7b40) has rows and categories. cScenarioTutorials::SetCategoryState and HandleCategoryMessage (00efa0b0, 00efa110) turn categories on and off and respond to messages for a category. CUI::f_efc120 handles a message with type 0x287259f6 and id 0x7732678: when the checklist is expanded it collapses it, otherwise it expands it, and it sends a recorded event 0xcc089e57 with a value read from the system AT.
- What a mod could do: Add a mod's own checklist row or category, or react to the player expanding and collapsing the checklist (the recorded event is a usage metric the game already sends).
- Suggested Luau API: `ribosome.on('tutorial.checklistToggled', fn(expanded))`
- Value / difficulty: low / medium. Access: event, message, call.
- Trust: verification level "unchecked". The meaning of the recorded event 0xcc089e57 is inferred from its position in the code (the game records it, not the mod). Not tested in game.
- Data from the source: message type 0x287259f6 with sub-id 0x7732678 (checklist toggle); recorded event 0xcc089e57

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cScenarioTutorials::SetCategoryState | 0x00efa0b0 | 0x00ef9fb0 | exact | src/game/SPEditors/_at_00ef0000.cpp:7862 |
| cScenarioTutorials::HandleCategoryMessage | 0x00efa110 | 0x00efa010 | exact | src/game/SPEditors/_at_00ef0000.cpp:7879 |
| CUI::f_efc120 (checklist toggle message) | 0x00efc120 | 0x00efc010 | exact | src/game/SPEditors/_at_00ef0000.cpp:8193 |
| FUN_00ef7900 (checklist row) | 0x00ef7900 | 0x00ef7800 | exact | src/game/SPEditors/_at_00ef0000.cpp:6820 |

**Tools panel open, first-time hint and mission card list**

- What the game does: Opening the tools panel sets its slot, title and listener for a selection message, populates the right side, and on the first open for a player signals a game event and shows a hint. OnMessage for the selection message picks the mission whose card was chosen. Mission card panel code updates its card on notify and shows the card in a slot.
- What a mod could do: Detect when the tools panel is first opened, or read which mission card the player picked.
- Suggested Luau API: `ribosome.on('ui.toolsOpened', fn)`
- Value / difficulty: low / easy. Access: event, message.
- Trust: verification level "unchecked". Hint and event IDs are hashes. Code reading only; not tried in game.
- Data from the source: Selection message 0xb3d53f95; tools event game event 0x65e611d; hint key 0x10b45e75 / 0xb1b104 / 0x3629f036; window title key 0xf5e156f8.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUITools::Open | 0x0107bb00 | 0x0107bb30 | exact | src/game/SPGonzago/SPUITools.cpp:1368 |
| cToolsMessage::OnMessage | 0x0107bc30 | 0x0107bc60 | exact | src/game/SPGonzago/SPUITools.cpp:1401 |
| cSPUITools::PopulateRight | 0x0107b760 | 0x0107b790 | partial | src/game/SPGonzago/SPUITools.cpp:1348 |
| cUIMissionCardPanel::OnNotify | 0x00e186d0 | 0x00e186b0 | exact | src/game/SPGonzago/SPUITools.cpp:939 |
| cUIMissionCardPanel::SetVisibleSlot | 0x00e18860 | 0x00e18840 | exact | src/game/SPGonzago/SPUITools.cpp:1018 |

**Positions a tutorial window in the space view**

- What the game does: ShowForTutorial moves a tutorial window, offsetting its vertical bounds by one of two constants, and shows or hides it.
- What a mod could do: Reposition or show custom tutorial windows the same way.
- Suggested Luau API: `game.ui.showTutorialWindow(0|1)`
- Value / difficulty: low / easy. Access: call.
- Trust: verification level "unchecked". Constants not named. Code reading only; not tried in game.
- Data from the source: Window ID 0x30aa150; offsets from constants.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::ShowForTutorial | 0x01066e30 | 0x01066e40 | equivalent | src/game/SPGonzago/SPUISpace.cpp:7177 |

### Debug tools

Developer consoles and editors that ship in the code.

**Generic in-game property editor over any property list**

- What the game does: cPropertyUI builds an editor window (layout id 'PropertyEditor', window id 0x40464100) that lists every property in a property list for a given group and instance ID. LoadPropFile creates one control per property, chosen by type: bool toggle, int32, uint32, float, string8, string16, resource key, vec2/vec3/vec4, RGB, RGBA, plus array forms of each. ProcessTextChange routes an edited control to the matching Modify* function, which writes the value back through the property list's SetProperty. SavePropFile writes all control values back the same way. The editor is shown or hidden through an app property flag (index 0x15) and a message (see the message finding).
- What a mod could do: Open an inspector for any game object or game-global property list during play, read and edit tuning and state values live, dump every property name and value for a group to a log to map the game's property space, and use the editor to find which property controls a given behaviour before writing a hook.
- Suggested Luau API: `game.devui.openPropertyEditor(groupId, instanceId); game.properties.dump(groupId, instanceId) -> {name=value}; game.properties.set(groupId, instanceId, propName, value)`
- Value / difficulty: high / medium. Access: call, read-field, write-field.
- Trust: verification level "code". Read from the decompiled source only; nothing here has been run in the game. The editor is gated by a shipping-build flag whose default is not shown in this batch, and the callers that choose group and instance ids are outside this batch. The per-type control code is long, so the exact write-back path for arrays is only partly checked. Nothing in the batch shows whether writes are safe while the simulation runs.
- Data from the source: Editor window id 0x40464100, layout name 'PropertyEditor'. Property type ids kPropTypeBool, kPropTypeInt32, kPropTypeUInt32, kPropTypeFloat, kPropTypeString8, kPropTypeString16, kPropTypeKey, kPropTypeVector2..4, kPropTypeColorRGB/RGBA, and kPropTypeArray OR-ed with each. Group and instance ids are arguments of LoadPropFile. App property index 0x15 gates the editor. Writes go through cPropertyList::SetProperty with a property id.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPropertyUI::LoadPropFile | 0x00826960 | 0x00826a10 | exact | src/game/Spui/SPUIPropertyEditor.cpp:2559 |
| SP::cPropertyUI::SavePropFile | 0x008220e0 | 0x008221b0 | exact | src/game/Spui/SPUIPropertyEditor.cpp:1436 |
| SP::cPropertyUI::ProcessTextChange | 0x00823b50 | 0x00823c20 | exact | src/game/Spui/SPUIPropertyEditor.cpp:1912 |
| SP::cPropertyUI::DoMessage | 0x00827bf0 | 0x00827ca0 | exact | src/game/Spui/SPUIPropertyEditor.cpp:2847 |
| SP::cPropertyUI::ModifyInt32 | 0x00820ec0 | 0x00820f90 | exact | src/game/Spui/SPUIPropertyEditor.cpp:1258 |
| SP::cPropertyUI::ModifyFloat | 0x00821600 | 0x008216d0 | exact | src/game/Spui/SPUIPropertyEditor.cpp:1324 |
| SP::cPropertyUI::ModifyString8 | 0x008219a0 | 0x00821a70 | exact | src/game/Spui/SPUIPropertyEditor.cpp:1362 |
| SP::cPropertyUI::ModifyString16 | 0x00821d70 | 0x00821e40 | exact | src/game/Spui/SPUIPropertyEditor.cpp:1398 |
| SP::cPropertyUI::ModifyResourceKey | 0x0081f0e0 | 0x0081f1b0 | exact | src/game/Spui/SPUIPropertyEditor.cpp:936 |
| SP::cPropertyUI::ModifyVec2 | 0x0081f490 | 0x0081f560 | exact | src/game/Spui/SPUIPropertyEditor.cpp:969 |

**In-game debug console and the UI layout cheat**

- What the game does: cSPUIDebugConsole is a text console with Clear, Output and Show. The main window creates it with a 0xc350 line cap, hides it at start, and hands it to the cheat manager. cSPUILayoutCheat (a console command) is meant to list loaded layouts, and to load, unload or flag textures when given options. Also: RegisterLayoutCheat constructs a cSPUILayoutCheat command and registers it with the cheat manager. Its Execute reads ArgScript options: with no arguments it prints the list of loaded UI layouts, '-load' loads a named layout (up to 3 arguments), '-unload' unloads one, and a 'textures' flag reports on textures. The command keeps a map of layout keys to loaded layouts.
- What a mod could do: Write mod diagnostics to the in-game console; list loaded UI layouts from a mod's debug tools.
- Suggested Luau API: `log.console(text) / ribosome.hook('cSPUIDebugConsole::Output', fn) to read console text`
- Value / difficulty: low / easy. Access: call, hook, read-field.
- Trust: verification level "code". Important: in this decompilation the body of cSPUIDebugConsole::Output (0x00802950) is empty, and the layout cheat's load and unload branches return without doing work. So the TSV status 'exact' does not mean the behaviour is recovered. Verify against the shipped binary before relying on either. Not run in game. Merged layout-cheat finding: its Execute is only partly reconstructed, console command name unknown.
- Data from the source: Console line cap 0xc350 (50000). Show looks up a window with ID 0x14a4606. Command name for the layout cheat is registered in the cheat manager.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIDebugConsole::Clear | 0x00802910 | 0x00802a00 | exact | src/game/Spui/SPUIDebugConsole.cpp:71 |
| cSPUIDebugConsole::Output | 0x00802950 | 0x00802a40 | exact | src/game/Spui/SPUIDebugConsole.cpp:85 |
| cSPUIDebugConsole::Show | 0x00802a30 | 0x00802b20 | exact | src/game/Spui/SPUIDebugConsole.cpp:91 |
| cSPUIDebugConsole::Init | 0x00802cd0 | 0x00802dc0 | partial | src/game/Spui/SPUIDebugConsole.cpp:172 |
| cSPUILayoutCheat::Execute | 0x008124a0 | 0x00812590 | equivalent | src/game/Spui/SPUILayout.cpp:1556 |
| cSPUIMainWin::Init | 0x00815dd0 | 0x00815ec0 | equivalent | src/game/Spui/SPUIMainWin.cpp:1479 |
| RegisterLayoutCheat | 0x008129c0 | 0x00812ab0 | exact | src/game/Spui/_at_00810000.cpp:683 |

**Property editor toggle messages**

- What the game does: cSPUIPropertyEditor registers as a handler for two message ids at Init. Message 0x015bbbf3 (kMsgTogglePropertyEditor) shows or hides the editor: when the app flag 0x15 is set, it repopulates the groups grid and makes the layout visible, and otherwise it hides the layout. Message 0x016af8d8 (kMsgQueryPropertyEditorActive) answers whether a group and instance are currently selected. Closing the editor dialog (kEditorDialog) flips the app flag and sends the toggle message.
- What a mod could do: Turn the property editor on or off from a script by sending the toggle message, or ask whether it is currently showing a selection, so a mod can build its own key binding for the inspector.
- Suggested Luau API: `game.message.send(0x015bbbf3) to toggle; ribosome.on('propertyEditor.toggled', fn)`
- Value / difficulty: medium / easy. Access: message, event.
- Trust: verification level "unchecked". Message ids and the app flag come from named constants in the source. The message is posted from the editor's own dialog handler at SPUIPropertyEditor.cpp:2863; the other sender is not in this batch. Not tested in game.
- Data from the source: Messages: 0x015bbbf3 (toggle), 0x016af8d8 (query active). App property index 0x15 (bool). Dialog close id kEditorDialog.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUIPropertyEditor::Init | 0x00823a00 | 0x00823ad0 | exact | src/game/Spui/SPUIPropertyEditor.cpp:1869 |
| SP::cSPUIPropertyEditor::HandleMessage | 0x00823ac0 | 0x00823b90 | exact | src/game/Spui/SPUIPropertyEditor.cpp:1887 |
| SP::cSPUIPropertyEditor::Shutdown | 0x0081dce0 | 0x0081ddb0 | exact | src/game/Spui/SPUIPropertyEditor.cpp:828 |

### Not useful for mods

- HUD and feed manager state checks: HUD and feed manager state checks: trivial boolean getters.
- Local input state reset: Local input state reset: internal reset with no useful hook or change.
- Pollen XHTML window helpers and camera randomness: Pollen XHTML helpers and camera randomness: trivial helpers, nothing usable.
- Resource adapter registry (name, flag and dispatch): Resource adapter registry: internal dispatch table.
- Background thumbnail list and background loading: Background thumbnail list: low value editor plumbing.
- UI class factories and COM registration: UI class factories and COM registration: no modder-facing behaviour, only allocation plumbing.
- Credits list read from a property: Credits list: cosmetic only.
- Feedback list shuffling and merging: Feedback list shuffling/merging: internal list maintenance; the useful part is in the feedback log finding.
- Image atlas map for UI images: Image atlas map: internal image lookup, nothing a script can use.
- Launch (splash) screen window procedure: Launch screen window procedure: splash screen only.
- Per-layer float parameters and layer loading from a memory stream: Per-layer float parameters: internal layer loading.
- Search dialog message handler: Search dialog message handler: internal, nothing a mod could use.
- 2D UI material and shader proxies: 2D UI material/shader proxies: internal renderer plumbing, low value and hard.

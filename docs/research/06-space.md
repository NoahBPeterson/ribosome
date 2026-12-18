## Space stage

The space stage is the last of Spore's stages: the player flies a UFO through solar systems and a galaxy map, trades, fights, builds embassies and colonies, terraforms planets and takes part in wars and alliances between empires. Most of its rules live in small functions and property-list tuning (travel range, energy, damage, prices, event frequency, relationship thresholds), which makes it a good target for scripts that change numbers and react to events. The 259 capabilities below come from the reviewed findings; each says how far it can be trusted, and none was tried in the running game unless the trust line says so.

### Best first

- Empire money (`game.empire(id).money`, 0x00c30cb0 and the clamped-balance functions in "Empires"): a plain integer read at offset 0xd0, the base for any economy mod.
- Player UFO max health and max energy (0x00ffd8e0, 0x00ffda80): one hook point each, so a mod can set the UFO's durability and energy cap.
- Travel distance, cost and reach (0x00ffc490 and the functions after it): easy hooks that let a mod change how far and how expensively the UFO travels.
- UFO flight tuning (about 70 float properties, 0x00c38d00): one read function covers speed, acceleration, collision and altitude, so one hook changes the whole flight feel.
- Space economy and combat tuning getters (0x0102fbf0 and the 21 combat getters): many exact, tiny getters that return tuning numbers; hooking them rebalances energy, trade, loot and combat.
- Galaxy event frequency and probability (0x0100d500 and the related functions): changes how often raids, disasters and artifacts happen.
- Raid completion and failure (0x00c5b9c0, 0x00c5bab0): clean points to announce or reward the end of a raid.
- UFO damage intake (0x00c3cd60): the place where damage to a UFO is decided, so a mod can change or cancel it.
- Embassies (0x00c7ae80, 0x00c77450): a mod can give or remove embassies directly.
- Player inventory add and take (0x00c88060, 0x00c87df0): a mod can hand out items, cargo slots and tools.
- One-time game-event flags (0x00c77bf0, 0x00c77c50, 0x00c78420): scripts can read and set the flags the game uses for first visits and first wars.

### Player UFO: flight, energy, health, travel and warp

The player flies a UFO. Its health, energy, flight feel, travel range and warp rules come from upgrade items in the inventory and from property-list tuning, and most of them are read through small functions that can be hooked or overridden. (27 capabilities.)

**Max health and max energy come from upgrade items**

- What the game does: CalculateMaxHealth and CalculateMaxEnergy search the player's inventory for the highest owned upgrade from a ladder of ten health items and ten energy items, then scale the base value by that item's multiplier. A bonus flag in the game state is also applied.
- What a mod could do: Change the health or energy ladder for a mod; grant a custom upgrade item that raises max health; show the current max in a UI.
- Luau API it suggests: `game.ufo.maxHealth() / game.ufo.maxEnergy(); ribosome.hook('ufo.maxHealth', fn)`
- Value / difficulty: high / easy. Access: read-field, hook, tuning.
- Data involved: Item IDs kHealthUpgrade1..kHealthUpgrade10 and kEnergyUpgrade1..kEnergyUpgrade10 (searched highest first); scale read through the item's host interface at vtable slot 0x0c with id 0x707459f0; flags at SpaceGame+0xc4.
- Trust: verification level `code`. Source only. The item IDs are symbols in the source; the actual numbers were not resolved. Not tested in game. Whether the health bar uses these values or a cached copy was not traced. Review note: Checked CalculateMaxHealth: it tests kHealthUpgrade10 down to 1 in the player inventory, matching the claim.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorPlayerUFO::CalculateMaxHealth | 0x00ffd8e0 | 0x00ffd780 | exact | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:2110 |
| SP::cSPSimulatorPlayerUFO::CalculateMaxEnergy | 0x00ffda80 | 0x00ffd920 | exact | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:2158 |

**Context changes, key handling and star selection under the mouse**

- What the game does: OnContextChange reacts when the game switches between galaxy, solar and planet contexts. UpdateUfoKeys reads the keyboard state for the UFO. HandleMessage dispatches game messages to the UFO, and GetStarRecordUnderMouse finds the star under the cursor.
- What a mod could do: React to the context switch for a mod overlay; add a key for a custom UFO action; find the star under the cursor for a tooltip.
- Luau API it suggests: `ribosome.on('ufo.context', fn); game.ufo.starUnderCursor()`
- Value / difficulty: medium / medium. Access: message, event, hook.
- Data involved: Context values passed to OnContextChange; message IDs in HandleMessage (a switch on hashed IDs).
- Trust: verification level `unchecked`. Source only. The message IDs are hashes; the names were not resolved. GetStarRecordUnderMouse is partial. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorPlayerUFO::OnContextChange | 0x00ffe130 | 0x00ffdfd0 | exact | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:2365 |
| SP::cSPSimulatorPlayerUFO::UpdateUfoKeys | 0x00ffe860 | 0x00ffe700 | exact | match/slices/s00ffe860/s00ffe860.cpp |
| SP::cSPSimulatorPlayerUFO::HandleMessage | 0x00fff5f0 | 0x00fff490 | exact | match/slices/s00ffe860/s00ffe860_g7.cpp |
| SP::cSPSimulatorPlayerUFO::GetStarRecordUnderMouse | 0x00fff8e0 | 0x00fff780 | partial | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:2561 |

**Add and remove posse crew and update the posse UFOs**

- What the game does: AddPosseMember and RemovePosseMember change the posse (the crew that travels with the player). UpdatePosseUFO in the space game moves and fires the posse UFOs.
- What a mod could do: Add a custom crew member to the posse when a mission is completed; list the current posse for a UI.
- Luau API it suggests: `game.ufo.addPosse(kind); game.ufo.posse()`
- Value / difficulty: medium / medium. Access: call, read-field.
- Data involved: Posse slot interface (PosseSlotIface).
- Trust: verification level `code`. Source only; the posse slot semantics were not traced fully. Review note: Checked AddPosseMember start: it reads max members from the terrain sphere; the rest not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorPlayerUFO::AddPosseMember | 0x010027b0 | 0x01002650 | equivalent | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:2879 |
| SP::cSPSimulatorPlayerUFO::RemovePosseMember | 0x00ffd710 | 0x00ffd5b0 | equivalent | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:2017 |
| SP::cSPSimulatorSpaceGame::UpdatePosseUFO | 0x01006a40 | 0x010068e0 | equivalent | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:3564 |

**Travel distance, cost and time scaled by upgrades and by distance to a star**

- What the game does: CalcTravelDistance and CalcTravelCost work out how far and how expensive a trip is. CalcMaxTravelDistance finds the best of eleven travel-range items in the inventory. ScaledTravelTime blends the travel time toward a minimum when the UFO is close to a star, using two star-manager parameters. CanReach checks whether a civilization's cities are inside the range of the UFO's current position.
- What a mod could do: Change travel range or cost for a mod; allow travel to a civilization that is out of range; show remaining reach.
- Luau API it suggests: `game.ufo.maxRange(); game.ufo.canReach(civ); ribosome.hook('ufo.travelCost', fn)`
- Value / difficulty: high / easy. Access: read-field, hook, tuning.
- Data involved: Eleven travel-range item IDs (g_id16dba9c..g_id16dbb14); star-manager fields at +0x1c8, +0x1cc, +0x1d0; a terrain-sphere hash 0x61f1454 that exempts a case from the scaling.
- Trust: verification level `code`. Source only. The scaling curve (FUN_00b0f060) was not read. Not tested in game. Review note: Checked: 0x00ffc490 returns max(distance,1) from two civilisations' cities; the later functions only partly read. Star-manager offsets not verified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorPlayerUFO::CalcTravelDistance | 0x00ffc490 | 0x00ffc340 | exact | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:1557 |
| SP::cSPSimulatorPlayerUFO::CalcTravelCost | 0x00ffc4e0 | 0x00ffc390 | equivalent | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:1563 |
| SP::cSPSimulatorPlayerUFO::CalcMaxTravelDistance | 0x00ffc6d0 | 0x00ffc580 | exact | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:1623 |
| cSPSimulatorPlayerUFO::ScaledTravelTime | 0x00ffc7f0 | 0x00ffc6a0 | exact | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:1651 |
| cSPSimulatorPlayerUFO::CanReach | 0x00ffc8d0 | 0x00ffc780 | equivalent | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:1678 |

**Space economy tuning getters (energy, trade, spice, cheat money)**

- What the game does: Energy recharge delay (seconds, read and converted to ms) and recharge rate per ms come from property keys 0x5b14971 and 0x5b14955. Travel fuel cost and colony and alliance travel discounts come from tuning. Trade route ship interval, bundle interval and the maximum number of routes are also read here. | A family of getters reads trade capture numbers from the economy property list: offer prices by index, capture cost per planet (four keys), cost factors for building and turret counts, a per-ms capture rate, distance base and factor, min and max rates, and remaining-planet, city and building ratios. Offer deltas for good, bad and very bad offers also come from this list. | Economy getters read: vehicle cost (int, property 0x040534b0, default 1), max spice a trade may buy (int, 0x050b6164, default 50), max cargo (int, 0x0480bc3d, default 99), and further int getters with default 99 (0x05556581, 0x05556595, 0x0555659a). Float getters in the same family cover other trade and economy values. | Three getters return spice production multipliers: one for the homeworld, one general, and one for storage. The homeworld building multiplier comes from key 0x4ab4745. | GetCheatMoneyAmount returns the amount of money that the cheat command gives.
- What a mod could do: Tune how fast energy recharges, how expensive travel is, the discounts for colonies and allies, and how often trade ships run.
- Luau API it suggests: `ribosome.tuning.economy.set('energy.rechargeDelay', 5)`
- Value / difficulty: high / easy. Access: tuning.
- Data involved: Property keys 0x5b14971 (delay, float seconds), 0x5b14955 (rate, float). | Economy property list keys include 0x55565b4 (offer price array), 0x56778c1, 0x56778c3, 0x56778c5 and 0x56778c6 (capture cost per planet index). | Property ids 0x040534b0, 0x050b6164, 0x0480bc3d, 0x05556581, 0x05556595, 0x0555659a. | Key 0x4ab4745 (homeworld building multiplier, int). | Money cheat command 'money' in cCommandSpace.
- Trust: verification level `code`. Getters are exact. Not tried in game. Review note: Merged 74, 77, 80, 76 and 73: all are property-list getters on the space economy tuning object. Checked energy recharge (0x5b14971 float seconds times 1000), trade offer price (int array 0x55565b4) and max spice to buy (0x050b6164 default 50); the rest judged from names. Checked energy recharge getters: property 0x5b14971 as float seconds times 1000; matches. Merged with other economy tuning getters.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceEconomyTuning::GetEnergyRechargeDelayMS | 0x0102fbf0 | 0x0102fc00 | exact | src/game/SPGonzago/SPSpaceEconomyTuning.cpp:150 |
| SP::cSPSpaceEconomyTuning::GetEnergyRechargePerMS | 0x0102fc60 | 0x0102fc70 | exact | src/game/SPGonzago/SPSpaceEconomyTuning.cpp:161 |
| SP::cSPSpaceEconomyTuning::GetTravelFuelCost | 0x0102feb0 | 0x0102fec0 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetColonyTravelDiscount | 0x0102fd40 | 0x0102fd50 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetAllianceTravelDiscount | 0x0102fd90 | 0x0102fda0 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeRouteShipInterval | 0x010302a0 | 0x010302b0 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeRouteBundleInterval | 0x01030340 | 0x01030350 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeRouteMaxNumber | 0x01030390 | 0x010303a0 | exact | match/synth/qi_vcall_type_check_global.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeCaptureOfferPrice | 0x0102fa30 | 0x0102fa40 | exact | src/game/SPGonzago/SPSpaceEconomyTuning.cpp:126 |
| SP::cSPSpaceEconomyTuning::GetTradeCaptureCostForPlanet | 0x01030000 | 0x01030010 | exact | src/game/SPGonzago/SPSpaceEconomyTuning.cpp:174 |
| SP::cSPSpaceEconomyTuning::GetTradeCaptureBadOfferDelta | 0x0102ff40 | 0x0102ff50 | exact | match/synth/vcall_prop_int_get_default.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeCapturePerMS | 0x01030110 | 0x01030120 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeCaptureDistanceFactor | 0x01030160 | 0x01030170 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeCaptureDistanceBase | 0x010301b0 | 0x010301c0 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeCaptureMinRate | 0x01030200 | 0x01030210 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeCaptureMaxRate | 0x01030250 | 0x01030260 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeCaptureRemainingPlanetRatio | 0x01030560 | 0x01030570 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeCaptureCostBuildingCountFactor | 0x01030070 | 0x01030080 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetTradeCaptureCostTurretCountFactor | 0x010300c0 | 0x010300d0 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetVehicleCost | 0x0102fbb0 | 0x0102fbc0 | exact | src/game/SPGonzago/MoreSmallFunctions.cpp:2593 |
| SP::cSPSpaceEconomyTuning::GetTradingMaxSpiceToBuy | 0x0102fde0 | 0x0102fdf0 | exact | src/game/SPGonzago/MoreSmallFunctions.cpp:2598 |
| SP::cSPSpaceEconomyTuning::GetMaxCargo | 0x0102ff00 | 0x0102ff10 | exact | src/game/SPGonzago/SmallFunctions.cpp:4312 |
| SP::cSPSpaceEconomyTuning::GetSpiceProductionHomeworldMultiplier | 0x0102fa80 | 0x0102fa90 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetSpiceProductionMultiplier | 0x0102fad0 | 0x0102fae0 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetSpiceProductionStorageMultiplier | 0x0102fb20 | 0x0102fb30 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceEconomyTuning::GetHomeWorldBuildingMultiplier | 0x0102fb70 | 0x0102fb80 | exact | src/game/SPGonzago/SPSpaceEconomyTuning.cpp:137 |
| SP::cSPSpaceEconomyTuning::GetCheatMoneyAmount | 0x0102fe20 | 0x0102fe30 | exact | match/synth/qi_vcall_type_check_global.cpp |

**UFO flight feel and camera tuning getters**

- What the game does: Small getters read the UFO's flight-feel values: brake acceleration (+0xb0 float, MoreSmallFunctions.cpp:1735), steering damping (+0xcc float, SmallFunctions.cpp:2909), desired visibility flag (+0x77c), planet destination zoom reach (float, +0x768). The smooth camera controller exposes its current distance (+0xa8 float, MoreSmallFunctions.cpp:1729).
- What a mod could do: Read the UFO's reach and current camera distance; tune flight feel from a mod by changing these values.
- Luau API it suggests: `ufo.brakeAcceleration(); ufo.isEscaping()`
- Value / difficulty: medium / easy. Access: read-field, write-field, tuning.
- Data involved: Field offsets as listed.
- Trust: verification level `unchecked`. Read from source only; not tested in game. Galactic Adventures addresses differ (ga_va column). Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSmoothCameraController::CurrentDistance | 0x00c373f0 | 0x00c37550 | exact | src/game/SPGonzago/MoreSmallFunctions.cpp:1729 |
| cUFOKinestheticsTuning::GetBrakeAcceleration | 0x00c37440 | 0x00c375a0 | exact | src/game/SPGonzago/MoreSmallFunctions.cpp:1735 |
| cSteerConfig::GetDamping | 0x00c37480 | 0x00c375e0 | exact | src/game/SPGonzago/SmallFunctions.cpp:2909 |
| SP::cSPGameDataUFO::GetPlanetDestinationZoom | 0x00c37120 | 0x00c37280 | exact | src/game/SPGonzago/SmallFunctions.cpp:2894 |
| SP::cSPGameDataUFO::GetDesiredVisibility | 0x00c37170 | 0x00c372d0 | exact | src/game/SPGonzago/SmallFunctions.cpp:2900 |
| SP::cSPGameDataUFO::IsEscapeSequenceRunning | 0x00c372b0 | 0x00c37410 | exact | src/game/SPGonzago/SmallFunctions.cpp:2904 |

**Space simulator target, player ship and active tool**

- What the game does: The simulator player UFO returns its target (int at +0xd8). The UFO simulator returns the player ship (+0xdc). ClearActiveTool on the space game calls a routine that clears the current tool. A vehicle group order can be cast to a culturally-convert-city order.
- What a mod could do: Read the UFO's current target in space; clear the active tool from a mod.
- Luau API it suggests: `space.playerTarget(); space.clearTool()`
- Value / difficulty: low / easy. Access: read-field, call.
- Data involved: Offsets +0xd8 and +0xdc.
- Trust: verification level `unchecked`. Read from source only; not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorPlayerUFO::GetTarget | 0x00ffc2d0 | 0x00ffc180 | exact | src/game/SPGonzago/SmallFunctions.cpp:4250 |
| SP::cSPSimulatorSpaceGame::ClearActiveTool | 0x01003480 | 0x01003320 | exact | src/game/SPGonzago/SmallFunctions.cpp:4265 |

**UFO abduction cadence and limits from property tuning**

- What the game does: A UFO update step counts down an interval read from a tuning property, then scans candidate game objects inside a radius read from tuning, and processes at most a capped number per tick. The caps are read from two integer properties and clamped to 16.
- What a mod could do: Speed up or slow down abductions, widen the pickup radius, or cap how many objects a UFO takes per tick by writing those tuning properties.
- Luau API it suggests: `game.tuning.setFloat('ufo.abduct.radius', 80); ribosome.on('ufo.grabbed', fn(ufo, obj))`
- Value / difficulty: medium / medium. Access: tuning, read-field, write-field.
- Data involved: tuning property keys: 0x5aac320e (interval, default 1.0), 0x1d3a528 (radius, default 50.0), 0xfccc22ae (count, default 5), 0xfd23371d (limit, default 5, clamp 16); GetPropFloat, FUN_00ac8fa0 int reader
- Trust: verification level `unchecked`. Property keys are hashes; mapping to exact meaning (interval, radius, count) is inferred from default values and use. The abduct condition also checks flags (b135, b5e) and FUN_00c0b7c0, which are not named. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| UFO update (abduction scan) | 0x00c36ae0 | 0x00c36c40 | complete-not-exact | src/game/SPGonzago/_at_00c30000.cpp:1467 |
| UFO ground container creation | 0x00c368c0 | 0x00c36a20 | equivalent | src/game/SPGonzago/_at_00c30000.cpp:1388 |

**UFO behaviour predicates and placement**

- What the game does: Predicates for the space-stage UFO: FUN_00dbed20 true when the UFO is in a state with distance above 30000; FUN_00dbed70 true when an empire is not allied with the player; FUN_00dbee70 true when an empire is not at war with the player; FUN_00dbef60 places the UFO at its origin at the surface altitude plus kUfoAltitudeA, with scales kUfoScaleA and kUfoScaleB; FUN_00dbf060 does the same at the planet's minimum altitude with kUfoScaleC and kUfoScaleD.
- What a mod could do: Change where the UFO appears, how big it is, or which empires it treats as friends or enemies.
- Luau API it suggests: `ribosome.space.ufo.placement / ribosome.on('ufo.predicate', fn)`
- Value / difficulty: low / medium. Access: read-field, write-field, tuning, hook.
- Data involved: Constants kUfoAltitudeA, kUfoScaleA-D (values not read here); threshold 30000; relationship via SP::RelationshipManager IsAllied.
- Trust: verification level `code`. Threshold 30000 and constants not named. Not tested in game. Review note: Checked: FUN_00dbed20 and neighbours are tiny AI weight predicates; the 30000 threshold is real. Little a script could use. Value lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00dbed20 (UFO far check) | 0x00dbed20 | 0x00dbecb0 | exact | src/game/SPGonzago/_at_00db0000.cpp:388 |
| FUN_00dbed70 (empire not allied) | 0x00dbed70 | 0x00dbed00 | exact | src/game/SPGonzago/_at_00db0000.cpp:402 |
| FUN_00dbee70 (empire not at war) | 0x00dbee70 | 0x00dbee00 | exact | src/game/SPGonzago/_at_00db0000.cpp:437 |
| FUN_00dbef60 (UFO place at surface) | 0x00dbef60 | 0x00dbeef0 | exact | src/game/SPGonzago/_at_00db0000.cpp:471 |
| FUN_00dbf060 (UFO place at min altitude) | 0x00dbf060 | 0x00dbeff0 | exact | src/game/SPGonzago/_at_00db0000.cpp:512 |

**UFO movement and collision state**

- What the game does: The space UFO moves toward its destination by snapping its next position to the destination, computes the next velocity and length, and reports whether collisions are pending.
- What a mod could do: Read or redirect a UFO's destination, hook the arrival step, or check whether a collision is queued.
- Luau API it suggests: `game.ufo(id).destination(); game.ufo(id).pendingCollisions()`
- Value / difficulty: medium / easy. Access: read-field, write-field, call.
- Data involved: fields: mDestination, mNextPosition, mNextVelocity, mf768 (distance)
- Trust: verification level `unchecked`. Field offsets known from the decomp; behaviour shown is code reading only. Not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPGameDataUFO::PopToDestination | 0x00c37e60 | 0x00c37fc0 | exact | src/game/SPGonzago/_at_00c37a90_b.cpp:185 |
| cSPGameDataUFO::HasPendingCollisions | 0x00c38260 | 0x00c383c0 | exact | src/game/SPGonzago/_at_00c37a90_b.cpp:206 |

**UFO targeting of cities and the money gate**

- What the game does: The space game's per-frame tick checks the player's target city. If one is set, it assigns a UFO to it (order type 0xb) only when the player's money covers an estimated cost, computed from the city's phase ratio (FUN_00bfdea0) and the number of cities times 600 plus 1400. With no target, it cancels existing city orders. Once per 60 seconds it also sends a telemetry event and selects a best scoring candidate.
- What a mod could do: Change the cost formula, run custom UFO targeting, or react to targeting orders. The telemetry hook is a candidate for a stats mod.
- Luau API it suggests: `ribosome.on('space.tick', fn(game)); game.space.targetCity(city); ribosome.on('ufo.targeted', fn(ufo, city))`
- Value / difficulty: medium / medium. Access: hook, event, write-field, read-field.
- Data involved: constants: 600 per city, 0x578 base, 60000 ms telemetry period, SpaceTelemetry_Add(2), order type 0xb; GetMoney()
- Trust: verification level `code`. Constants read from the function body; the meaning of 0x578 (1400) and the telemetry payload are not confirmed. The 0x578 constant and the ratio term are taken as-is. Gameplay effect of changing these is untested. Review note: Checked the start of Game::Tick: it looks for a UFO order of type 0xb on the target city. The money gate and telemetry parts were not read. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Game::Tick (space UFO orders) | 0x00bfb020 | 0x00bfb160 | equivalent | src/game/SPGonzago/_at_00bf0000.cpp:4819 |
| CityThing::UpdateDistances | 0x00bf59d0 | 0x00bf5b10 | complete-not-exact | src/game/SPGonzago/_at_00bf0000.cpp:3954 |
| CityThing::GetDistance | 0x00bf5b90 | 0x00bf5cd0 | exact | src/game/SPGonzago/_at_00bf0000.cpp:4022 |

**UFO steering and body magnitude apply**

- What the game does: cUFOLocomotion::FUN_0105eb90 computes the UFO facing from its orientation and desired velocity: it normalises the desired velocity, and if the facing is zero it takes the local forward vector, or an orthogonal vector when the dot product is negative. FUN_0105e290 scales a magnitude by kMagnitudeScale and applies it to a body reached through a wrapper.
- What a mod could do: Read or set the UFO desired velocity, or change how the UFO turns. Mostly interesting for a custom flight mode.
- Luau API it suggests: `game.ufo.desiredVelocity() ; game.ufo.setDesiredVelocity(v)`
- Value / difficulty: medium / hard. Access: read-field, write-field, hook.
- Data involved: UFOState mOrientation, mDesiredVelocity; kLocalForward; kMagnitudeScale
- Trust: verification level `unchecked`. Steering math read from code only. FUN_0105e290 role is unclear. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cUFOLocomotion::FUN_0105eb90 | 0x0105eb90 | 0x0105eba0 | equivalent | src/game/SPGonzago/_at_01050000.cpp:802 |
| SP::FUN_0105e290 | 0x0105e290 | 0x0105e270 | equivalent | src/game/SPGonzago/_at_01050000.cpp:728 |

**UFO encounter events and status effects each update**

- What the game does: UpdateUFOEvents (dev name; the code is named SolarSystemUpdate in the finding) returns early when the app is paused or flags are set, queries the current mode for tag 0x303154cc, and uses its time against thresholds to decide when to trigger the solar-to-galaxy transition and related encounter work (rest not read). UpdateUFOStatusEffects loops over all UFO nouns: it clears per-UFO flag 1 and stops its timer once the timer exceeds 90000 ms, and clears the state508 value and stops its timer after 60000 ms.
- What a mod could do: Add a custom status effect on the player's UFO for a number of seconds; react to an encounter starting.
- Luau API it suggests: `ribosome.on('encounter.start', fn); game.ufo.addStatus(name, seconds)`
- Value / difficulty: medium / medium. Access: event, hook, read-field, write-field.
- Data involved: Mode tag 0x303154cc (the current-mode query used by the event code); encounter timers in cModeTag.
- Trust: verification level `code`. Only the first part of UpdateUFOEvents was read; whether it starts ambush encounters is unconfirmed. The two timeouts (90 s and 60 s) are exact from UpdateUFOStatusEffects. Not tried in game. Review note: Read UpdateUFOEvents and UpdateUFOStatusEffects. UpdateUFOEvents is guarded by pause flags, queries the mode tag (0x303154cc), and in part calls TransitionFromSolarToGalaxy by time thresholds; it does not obviously fire encounter events in the part read. UpdateUFOStatusEffects: for every UFO noun, flag 1 is cleared after its timer passes 0x15f90 ms (90 s) and state508 is cleared after 0xea60 ms (60 s).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorSpaceGame::SolarSystemUpdate | 0x01009df0 | 0x01009c90 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:4477 |
| SP::cSPSimulatorSpaceGame::UpdateUFOStatusEffects | 0x0100a080 | 0x01009f20 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:4581 |

**Player and NPC UFO flight tuning (about 70 float properties)**

- What the game does: cUFOKinestheticsTuning::ReadProps reads a large set of float properties from the tuning property list. They cover altitude limits, velocity factors, acceleration and brake factors, mouse and keyboard speed for zoomed in and out, rotation limits, the hit sphere, plump scales, collision elasticity and restitution, nose tilt, damage-to-velocity scales, and bomber, fighter, uber turret and ally scale factors. GetFloatProp reads each one with a type check.
- What a mod could do: Tune UFO flight feel, turn rate, altitude limits and collision response by changing the properties at load, or change them at run time through the property list.
- Luau API it suggests: `game.tuning.ufo.set('maxRotation', 1.5) and game.tuning.ufo.get('minAltitude')`
- Value / difficulty: high / easy. Access: tuning, write-field.
- Data involved: Property IDs include 0x195d000 (min altitude), 0x195d002 (max altitude), 0x4496ebe (hit terrain damage), 0x331e543 (hit sphere radius), 0x6ba86fb (hit sphere active distance), 0x5ecb58d (plump scale), 0x3066aa0 (collision elasticity), 0x3308805 (collision restitution), 0x339b716 (max rotation), 0x3309693 (acceleration factor), 0x195d014 (brake factor), 0x2fa986f (nose tilt factor). Full list in ReadProps lines 2576 to about 2620.
- Trust: verification level `code`. Property IDs are hashes; member names come from the decompile header and may not match the original tuning file names. Writing the tuning members after load (or hooking GetFloatProp) is the practical route. Not tested in game. Review note: Read ReadProps: it reads about 70 float properties by hash into named members (mHitTerrainDamage, mMinAltitude, mMaxAltitude, mDamageToVelocityScale, mHitSphereRadius, etc.). Names in the source come from the tuning struct. Description matches. Easy for read access; changing the values needs writing to the tuning object.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cUFOKinestheticsTuning::ReadProps | 0x00c38d00 | 0x00c38e60 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2573 |
| SP::cUFOKinestheticsTuning::Init | 0x00c3b7f0 | 0x00c3b950 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2859 |
| SP::GetUFOKinestheticsTuning | 0x00c37360 | 0x00c374c0 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:3978 |

**Warp time and warp multiplier tuning**

- What the game does: GetGalaxyWarpTime reads a float array property (0x5c8077c) and returns a warp time based on the warp mode: mode 2 interpolates between the first two entries by t, mode 4 returns the third entry, and other modes return 1. GetGalaxyWarpMultiplier and GetMaxHeight read the related values.
- What a mod could do: Shorten or lengthen galaxy warp by editing the warp-time array, or read the warp multiplier.
- Luau API it suggests: `game.tuning.warpTime(mode, t)`
- Value / difficulty: medium / easy. Access: tuning, read-field.
- Data involved: Property 0x5c8077c (float array, warp times). Warp modes 2 and 4.
- Trust: verification level `unchecked`. Meaning of warp modes 2 and 4 inferred from the code. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cUFOKinestheticsTuning::GetGalaxyWarpTime | 0x00c3a1b0 | 0x00c3a310 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2691 |
| SP::cUFOKinestheticsTuning::GetGalaxyWarpMultiplier | 0x00c3b880 | 0x00c3b9e0 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2899 |
| SP::cUFOKinestheticsTuning::GetMaxHeight | 0x0105c8d0 | 0x0105c8a0 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:3742 |

**When the UFO may warp**

- What the game does: CanWarp returns whether warp is allowed: never in states 8 and 9, allowed in state 0 if energy is above zero and the galaxy check passes, state 3 allows warp when the player inventory has at least 2 at offset 0x76c, and every other state allows it.
- What a mod could do: Gate warp on custom rules (quests, items, time) by overriding the result.
- Luau API it suggests: `game.ufo.onCanWarp(fn) returning allow or deny`
- Value / difficulty: high / medium. Access: hook, read-field.
- Data involved: UFO state field state714 (values 0, 3, 8, 9). Inventory field f76c.
- Trust: verification level `code`. State meanings are inferred. f4c30 is an unnamed call on the space game. f76c is an unnamed inventory field. Not tested in game. Review note: Read CanWarp. State 8 and 9 false; state 0 needs energy f7f4 > 0 and !f4c30() (galaxy check, name unknown); state 3 needs inventory f76c >= 2 (or true when no inventory); others true. Matches. Field offsets state714, f76c, f7f4 come from headers, but m714/m7f4 agree with the energy function body.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPGameDataUFO::CanWarp | 0x00c37040 | 0x00c371a0 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2204 |

**Player death sequence and exit sequence**

- What the game does: StartPlayerDeathSequence starts the death animation for the player UFO (partial). UpdatePlayerDeathSequence steps it. StartExitSequence creates a locomotion part and restarts the exit timer.
- What a mod could do: Hook player death for custom game-over handling, or trigger the exit sequence.
- Luau API it suggests: `game.events.on('ufo.playerDied', fn)`
- Value / difficulty: medium / medium. Access: hook, event, call.
- Data involved: Death state mDeathState value 2 checked in TakeHit.
- Trust: verification level `unchecked`. StartPlayerDeathSequence is partial; the event fire point is not confirmed. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPGameDataUFO::StartPlayerDeathSequence | 0x00c3c520 | 0x00c3c680 | partial | - |
| SP::cSPGameDataUFO::UpdatePlayerDeathSequence | 0x00c382e0 | 0x00c38440 | exact | match/slices/s00c37a90/s00c37a90.cpp |
| SP::cSPGameDataUFO::StartExitSequence | 0x00c37270 | 0x00c373d0 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2280 |

**Slow death behaviour and death types**

- What the game does: The slow-death behaviour runs when a creature in space dies slowly. SetDeathType stores the death type (1 to 6 are seen) and restarts its timer. Action chooses an animation for the death type and plays it, using an attack timer and a stored animation ID. Partly recovered: modes 7 and 8 and parts of mode 3 are not recovered.
- What a mod could do: Choose a different death animation, or hook when a slow death starts.
- Luau API it suggests: `ribosome.creature.setDeathType(creature, 3)`
- Value / difficulty: low / medium. Access: call, hook, write-field.
- Data involved: Animation GUIDs 0x3cc7f55 (playing), 0x3cc80e8 (death type 6), 0x3cc838c (idle play).
- Trust: verification level `unchecked`. partial: modes 7 and 8 and the exact animation index for mode 3 are not recovered. Not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSpaceGameBehaviorSlowDeath::SetDeathType | 0x01034260 | 0x01034270 | partial | src/game/SPGonzago/SPSpaceGameBehaviorSlowDeath.cpp:321 |
| SP::cSpaceGameBehaviorSlowDeath::Action | 0x01033f50 | 0x01033f60 | partial | src/game/SPGonzago/SPSpaceGameBehaviorSlowDeath.cpp:268 |
| SP::cSpaceGameBehaviorSlowDeath::RemoveAgent | 0x010345b0 | 0x010345c0 | equivalent | src/game/SPGonzago/SPSpaceGameBehaviorSlowDeath.cpp:382 |

**UFO energy meter and its clamp**

- What the game does: IncrementEnergy adds a delta to the UFO energy value (m7f4), clamped between zero and the maximum (m7f8). When energy is low (at or below 20 percent of max) on the first time in a terrain sphere, it sets a flag (0x66269e7) and pushes a tool window (0x73213921). Negative deltas are ignored unless the mission timer is running.
- What a mod could do: Change energy gain or loss, or react when energy falls to the low threshold.
- Luau API it suggests: `game.ufo.addEnergy(d) and game.events.on('ufo.lowEnergy', fn)`
- Value / difficulty: high / easy. Access: call, read-field, write-field, event.
- Data involved: Energy fields m7f4 (current), m7f8 (max). Flag 0x66269e7. Tool window 0x73213921.
- Trust: verification level `code`. Field meanings (m7f4 current, m7f8 max, m714 state) are inferred; m714 and m7f4 agree with CanWarp. The popup shows once per terrain sphere via a flag stored on that sphere. Not tested in game. Review note: Read FUN_00c389f0. Clamp of m7f4 to [0, m7f8], 20 percent low-energy flag 0x66269e7 and tool window 0x73213921 match. Correction: negative deltas are dropped only in state 0 when the mission timer is NOT running (the text had it as 'unless running', which is the same, but the early return also calls a simulator function first). The low-energy popup is state 0 only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPGameDataUFO::IncrementEnergy | 0x00c389f0 | 0x00c38b50 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2467 |

**Energy and hull repair tool**

- What the game does: The energy-repair DoToolAction tops up the UFO's energy: if the item has a repair plugin and it is not disabled, it adds energy scaled by the strategy rate (percent). The repair cost (AdjustCost) scales the base cost by the fraction of energy missing. FUN_0105b180 is the combatant repair path: it repairs a combatant's health by its current value times the rate, and records a telemetry value. AdjustCostPercent does the same for cargo.
- What a mod could do: Change the repair rate or the cost; make repairs cheaper or more expensive; react when a repair runs.
- Luau API it suggests: `game.repair.energyCost(base); ribosome.on('repair.applied', fn)`
- Value / difficulty: medium / medium. Access: write-field, tuning, hook.
- Data involved: Energy fields mEnergyCurrent and mEnergyMax on the player inventory; repair fields f7f8 / f7f4 / f714 on the repair plugin (names unknown).
- Trust: verification level `unchecked`. Plugin field names are not confirmed. The cost formula is read directly. Not tested. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEnergyRepairToolStrategy::DoToolAction | 0x0105b0f0 | 0x0105b0b0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:5143 |
| SP::cSPEnergyRepairToolStrategy::AdjustCost | 0x01053590 | 0x010535a0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:2937 |
| cSPEnergyRepairToolStrategy::AdjustCostPercent | 0x010535e0 | 0x010535f0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:2946 |
| Combatant repair path | 0x0105b180 | 0x0105b140 | equivalent | src/game/SPGonzago/SPToolStrategies.cpp:5161 |

**Gate for entering the galaxy map from the solar system**

- What the game does: TransitionFromSolarToGalaxy (a free function) decides whether the player may enter the galaxy map. It needs a progress advance ID (property hash 0x303154cc) from the current mode, and one of three conditions: the player inventory's enter-planet-context flag is set and CanEnterPlanetContext() passes; or the galaxy-context state is 2 and the player has a wormhole; or the state is 1 and the terrain sphere 0x681c28e is not present. It also requires that no comm screen is open, game time is not paused, and the space UI's check passes. Returns true only when all these hold.
- What a mod could do: Let mods unlock or block galaxy travel by changing the same inputs, for example by overriding the result of a hook on this function to permit travel earlier in a campaign.
- Luau API it suggests: `ribosome.hook('space.can_enter_galaxy', fn(default) return ... end); game.progress.advance_id()`
- Value / difficulty: high / medium. Access: hook, read-field.
- Data involved: Advance property ID 0x303154cc; terrain sphere ID 0x681c28e; inventory flag at +0x74C; wormhole check via InvHasWormhole.
- Trust: verification level `code`. Offset +0x74C is a header field. Context state values 1 and 2 are unnamed. Not tried in game. Review note: Read TransitionFromSolarToGalaxy. Conditions match: advance ID 0x303154cc from the current mode, inventory +0x74C flag with CanEnterPlanetContext, or galaxy-context state 2 with a wormhole, or state 1 and not in terrain sphere 0x681c28e; and no active comm screen, time not paused, and the space UI check false. Useful hook point for blocking galaxy entry.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::TransitionFromSolarToGalaxy | 0x010422e0 | 0x010422f0 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:7196 |

**UFO destinations and planet approach**

- What the game does: SetDestination has three overloads, and SetPlanetaryDestination and SetPlanetDestinationZoom set where the UFO goes around a planet, with zoom. GetNextCollision finds the next hit point. GetTerrainHeightForUFO reads the terrain height under the UFO. CanEnterPlanetContext checks whether the UFO can enter a planet. SetPlanetaryPosition sets the position on the planet.
- What a mod could do: Send an NPC or the player to a chosen planet point, or read terrain height under the UFO.
- Luau API it suggests: `game.ufo.goTo(x, y, z) and game.terrain.heightAt(x, z)`
- Value / difficulty: medium / medium. Access: call, write-field, read-field.
- Data involved: Zoom altitude field 0x768 and key 0x750.
- Trust: verification level `name-only`. The SetDestination overload choice and its arguments are not all traced. Not tested in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPGameDataUFO::SetDestination | 0x00c3bfe0 | 0x00c3c140 | equivalent | src/game/SPGonzago/SPGameDataUFO.cpp:2954 |
| SP::cSPGameDataUFO::SetDestination | 0x00c3c190 | 0x00c3c2f0 | equivalent | src/game/SPGonzago/SPGameDataUFO.cpp:2974 |
| SP::cSPGameDataUFO::SetDestination | 0x00c3c360 | 0x00c3c4c0 | equivalent | src/game/SPGonzago/SPGameDataUFO.cpp:2995 |
| SP::cSPGameDataUFO::SetPlanetaryDestination | 0x00c3be70 | 0x00c3bfd0 | equivalent | - |
| SP::cSPGameDataUFO::SetPlanetDestinationZoom | 0x00c3daa0 | 0x00c3dc00 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:3404 |
| SP::cSPGameDataUFO::SetPlanetaryPosition | 0x00c3aa40 | 0x00c3aba0 | equivalent | - |
| SP::cSPGameDataUFO::GetNextCollision | 0x00c3c4d0 | 0x00c3c630 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:3008 |
| SP::GetTerrainHeightForUFO | 0x00c375d0 | 0x00c37730 | equivalent | src/game/SPGonzago/SPGameDataUFO.cpp:2334 |
| SP::cSPGameDataUFO::CanEnterPlanetContext | 0x00c38270 | 0x00c383d0 | exact | match/slices/s00c38270/s00c38270.cpp |

**Interplanetary drive availability and travel to a system**

- What the game does: FUN_01044920 returns true only when the player is in the space view with the planet-view object present, the comm screen is not active, the game-time pause bit is clear, the player inventory holds the interplanetary drive item (gInterplanetaryDriveItemId), the UFO simulator is not in a flagged state, and no subsystem in the nouns list of g_142db2a reports busy. FUN_01044360 and FUN_01044640 call TravelToSystem with two fixed system ids (0x640b84cf and 0xcb74853c).
- What a mod could do: Check if travel is currently allowed, travel to a fixed system from script, or gate travel on a mod condition.
- Luau API it suggests: `game.space.canTravel() -> bool ; game.space.travelTo(systemId)`
- Value / difficulty: medium / medium. Access: call, hook.
- Data involved: Item key gInterplanetaryDriveItemId (0x90 bytes); view object id 0x303154cd; subsystem list g_142db2a; TravelToSystem system ids 0x640b84cf and 0xcb74853c
- Trust: verification level `code`. The two system ids are hashes; the names of the target systems are not identified. Not tested in game. Review note: Read FUN_01044920 (partial): checks planet view object, comm screen inactive, game-time pause bit, drive item in inventory, then subsystems. Rest by name.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::FUN_01044920 (interplanetary drive ready) | 0x01044920 | 0x01044930 | exact | src/game/SPGonzago/_at_01040000.cpp:754 |
| SP::FUN_01044360 (travel to system 0x640b84cf) | 0x01044360 | 0x01044370 | complete-not-exact | src/game/SPGonzago/_at_01040000.cpp:718 |
| SP::FUN_01044640 (travel to system 0xcb74853c) | 0x01044640 | 0x01044650 | complete-not-exact | src/game/SPGonzago/_at_01040000.cpp:726 |

**Warp to a destination while in space**

- What the game does: Message 0x6148657 starts a warp when the game is not paused and no universe context is open. It restarts a warp timer, sets the player's UFO destination to its current position, spawns the warp effect (effect ID 0x384e54a4) oriented along the local up axis, and pushes the camera controller's warp state. Message 0x6148658 ends the warp: if more than 250 ms have passed it sets the UFO's destination to the player's destination. This is the warp-start and warp-end pair.
- What a mod could do: Play a custom effect when the warp starts, change the warp duration threshold, or block warping in certain missions.
- Luau API it suggests: `ribosome.on('space.warp_start', fn()); ribosome.on('space.warp_end', fn(elapsed_ms))`
- Value / difficulty: medium / easy. Access: message, hook, write-field.
- Data involved: Effect ID 0x384e54a4. Warp threshold 250 ms (hard-coded). Messages 0x6148657 and 0x6148658.
- Trust: verification level `name-only`. The 250 ms threshold is read from the code. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::HandleMessage | 0x00fdfbc0 | 0x00fdfbb0 | equivalent | - |

**UFO follow-avatar behaviour tree tick**

- What the game does: UFO_FOLLOW_AVATAR_Tick makes a UFO follow the avatar at a target distance, wander within a radius when idle, plan each step for planTime, move at speed, and search for objects within searchRange using a spatial query with a filter. Defaults: targetDistance 5, wanderRadius 75, planTime 7.5, speed 5, searchRange 50.
- What a mod could do: Change how the UFO follows and wanders; send the UFO to a point; make it search for a specific object type.
- Luau API it suggests: `ufo.followAvatar.setTuning(...) ; ufo.moveTo(pos)`
- Value / difficulty: medium / medium. Access: tuning, call, write-field.
- Data involved: Property IDs: kPropTargetDistance 0x9b0ef346, kPropWanderRadius 0x0005f8cc, kPropPlanTime 0x34e39082, kPropSpeed 0x829df2e1, kPropSearchRange 0x9650f75f, kPropUnused 0xa58acb11. Group member key 0xee9b2232.
- Trust: verification level `name-only`. Behaviour tree types are placeholder-named; the tick is equivalent but not byte-exact. Which UFO uses this tree is not confirmed. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::UFO_FOLLOW_AVATAR_Tick | 0x00dc2720 | 0x00dc26b0 | equivalent | src/game/SPGonzago/SPUFOBehaviorTrees.cpp:402 |

**UFO solar and galaxy flight, avoidance and hover**

- What the game does: UpdateSolarGalaxyLocomotion steers a UFO in the galaxy view; AvoidSolarObstacles steers around solar bodies; UpdateIdleHover and CalculateAvoidanceDestination compute the hover and avoidance point; ResolvePlanetaryCollisions handles planet collisions. Kinesthetic tuning gives galaxy plump (push) distances and a base UFO damage push, and the UFO has ascend and descend factors, brake acceleration, max damage speed and a damage decay time.
- What a mod could do: Change UFO flight in space; push the UFO away from bodies; read or set UFO position and damage speed; detect a UFO collision.
- Luau API it suggests: `ufo.setAvoidRadiusScale(x) ; ribosome.on('ufo.collide', fn)`
- Value / difficulty: medium / hard. Access: read-field, write-field, tuning, hook.
- Data involved: Kinesthetic fields: mGalaxyMaxPlump (+0x114), mGalaxyMinPlumpDistance (+0x118), mGalaxyMaxPlumpDistance (+0x11c), mBaseUFODamagePush (+0x120). Constants: kAvoidRadiusScale 1.5, kHitMiss -1.0, kRadiusForKindOne, kRadiusForOtherKinds.
- Trust: verification level `name-only`. Locomotion is dense numeric code; field meanings for the plump and push values are from names only. Game-loop threading unverified. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cUFOLocomotion::AvoidSolarObstacles | 0x0105eeb0 | 0x0105eec0 | equivalent | src/game/SPGonzago/SPUFOLocomotion.cpp:879 |
| SP::cUFOLocomotion::UpdateSolarGalaxyLocomotion | 0x0105f2d0 | 0x0105f2e0 | equivalent | src/game/SPGonzago/SPUFOLocomotion.cpp:958 |
| SP::cUFOLocomotion::UpdateIdleHover | 0x0105f760 | 0x0105f770 | equivalent | src/game/SPGonzago/SPUFOLocomotion.cpp:1100 |
| SP::cUFOLocomotion::CalculateAvoidanceDestination | 0x0105fbc0 | 0x0105fbd0 | equivalent | src/game/SPGonzago/SPUFOLocomotion.cpp:1184 |
| SP::cUFOLocomotion::ResolvePlanetaryCollisions | 0x01060150 | 0x01060160 | equivalent | - |

**UFO planetary locomotion and damage speed**

- What the game does: UpdatePlanetLocomotion moves the UFO over a planet: it reads a minimum altitude from a biome-based value, descends or ascends with a factor, brakes with an acceleration, caps damage speed, decays damage velocity over a decay time, and checks an escape altitude from the camera.
- What a mod could do: Change how fast the UFO falls or climbs near a planet; set its escape altitude; detect a UFO heavily damaged in flight.
- Luau API it suggests: `ufo.planet.tuning.maxDamageSpeed`
- Value / difficulty: low / hard. Access: tuning, read-field.
- Data involved: mMaxDamageSpeed, mDamageVelocityDecayTime, GetUFOEscapeAltitude, GetBrakeAcceleration, GetDescendFactor, GetAscendFactor.
- Trust: verification level `name-only`. Read-only tuning reads seen; not confirmed which values the game actually uses per UFO. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cUFOLocomotion::UpdateSolarGalaxyLocomotion | 0x0105f2d0 | 0x0105f2e0 | equivalent | src/game/SPGonzago/SPUFOLocomotion.cpp:958 |

### Weapons, damage and turrets

Projectiles, beams, area-of-effect tools, defense turrets and the damage a UFO takes. (31 capabilities.)

**Raid building damage**

- What the game does: DoBuildingDamage applies damage from a raid attack to buildings on the target planet, using the battle and attacker ids. It is one of the raid damage paths.
- What a mod could do: Change how much damage a raid does to buildings, or hook building damage events during a raid.
- Luau API it suggests: `ribosome.on('raid.buildingDamage', fn)`
- Value / difficulty: medium / hard. Access: hook, call.
- Data involved: Battle object, attacker id, type-4 and type-2 counters
- Trust: verification level `code`. Code read only, not tested in game. The meaning of the counter arguments is not named in the source; the hook point is a guess until traced. Review note: Checked DoBuildingDamage start only; hook point still a guess.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::DoBuildingDamage | 0x00c5c860 | 0x00c5ca10 | equivalent | src/game/SPGonzago/SPMissionRaid.cpp:2211 |
| FUN_00c5d140 (raid helper, not traced) | 0x00c5d140 | 0x00c5d2f0 | equivalent | src/game/SPGonzago/SPMissionRaid.cpp:2459 |
| FUN_00c5c470 (raid helper, not traced) | 0x00c5c470 | 0x00c5c620 | equivalent | src/game/SPGonzago/SPMissionRaid.cpp:2060 |

**UFO creation for solar and galaxy space, and allied formations**

- What the game does: CreateUFOForSolarOrGalaxy and CreateUFO create UFOs for a system or galaxy. Allied UFOs are added to the battle with AddAlliedUFOs and AddHighLODAlliedUFO, and enemy UFOs with AddHighLODEnemyUFOs and AddHighLODUberTurretUFO. UpdateAlliedUFOFormations moves allied ships into formation. sGetNumUFOs counts UFOs. Init sets up the combat tuning.
- What a mod could do: Spawn custom UFOs or waves, change formation rules, or count ships in a fight.
- Luau API it suggests: `ribosome.space.spawnUFO{empire=..., pos=...}; ribosome.space.ufoCount()`
- Value / difficulty: medium / medium. Access: call, hook, tuning.
- Data involved: Allied and enemy UFO entries are created with CreateUFO. Uses the 'SP_CreateUFO' wrapper.
- Trust: verification level `code`. Several are equivalent, not exact. Spawn rules (counts, timing) are inside these bodies and were not all read. Not tried in game. Review note: Checked CreateUFOForSolarOrGalaxy: it creates a noun 0x18ebadc and inits its UFO data; matches. Spawn rules not read. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CreateUFOForSolarOrGalaxy | 0x0102ac50 | 0x0102ac60 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:901 |
| SP::CreateUFO | 0x0102acb0 | 0x0102acc0 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:912 |
| SP::sGetNumUFOs | 0x0102b010 | 0x0102b020 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1028 |
| SP::AddAlliedUFOs | 0x0102b620 | 0x0102b630 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1211 |
| SP::AddHighLODAlliedUFO | 0x0102b1d0 | 0x0102b1e0 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1101 |
| SP::AddHighLODEnemyUFOs | 0x0102b4f0 | 0x0102b500 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1182 |
| SP::AddHighLODUberTurretUFO | 0x0102b780 | 0x0102b790 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1257 |
| SP::UpdateAlliedUFOFormations | 0x0102be20 | 0x0102be30 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1460 |
| SP::cSPSpaceCombatTuning::Init | 0x0102b190 | 0x0102b1a0 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1088 |

**Target selection for UFOs and turrets, and enemy removal**

- What the game does: GetBestUFOTarget and GetBestTurretTarget choose what a UFO or turret attacks. RemoveEnemyUFOs and RemovePassiveUFOs clear enemy and passive ships out of the system. DestroyUFO handles a ship's death (the decompiled body is named DestroyCreature). A creature's mission link is cleared in the destroy path.
- What a mod could do: Change which target a UFO or turret picks, react when a UFO is destroyed, or clear ships for an event.
- Luau API it suggests: `ribosome.on('space.ufoDestroyed', fn(ufo)); ribosome.space.setTarget(ufo, target)`
- Value / difficulty: medium / medium. Access: hook, event, call.
- Data involved: Stimuli type 0x10 blocks attacks on a planet. Creature state value 3 triggers the death path.
- Trust: verification level `code`. DestroyUFO's decompiled body is named DestroyCreature in the source, so the TSV name and the body disagree. Not tried in game. Review note: Checked GetBestUFOTarget start: it reads a tuning float and the space game; the selection rules were not fully read. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetBestUFOTarget | 0x0102bc90 | 0x0102bca0 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1411 |
| SP::GetBestTurretTarget | 0x0102c460 | 0x0102c470 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1633 |
| SP::RemoveEnemyUFOs | 0x0102c0c0 | 0x0102c0d0 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1509 |
| SP::RemovePassiveUFOs | 0x0102c1a0 | 0x0102c1b0 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1540 |
| SP::DestroyUFO | 0x0102c340 | 0x0102c350 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1586 |

**Space combat and colony tuning getters**

- What the game does: The combat tuning object exposes getters for: air raid siren time (ms), background fighter, bomber, turret and uber-turret DPS (by index), city anger time, city capture factor, war surrender threshold, military capture remaining planet and city ratios, UFO health, turret health, colony object health, and weapon level. Most are read from property lists; some fall back to defaults. | Getter functions read numbers from the space tuning property set, each with a fallback default: colony territory radius (float, property 0x0243c000), ring sample point count (int, 0x0243c001, default 1), ring height offset (float, 0x0243c002, default 0), max spice per colony (int, 0x02c60a0e, default 10), seconds between colony simulator ticks (int, 0x04ac8850), capture decay time in seconds (int, 0x05666daf), and many more floats and ints in the same family.
- What a mod could do: Make UFOs or turrets tougher or weaker, change how fast cities turn hostile, set the surrender threshold for a war, or tune background DPS.
- Luau API it suggests: `ribosome.tuning.combat.set('ufo.health', 500)`
- Value / difficulty: high / easy. Access: tuning.
- Data involved: Keys include 0x289453d (air raid siren ms), 0x56b734f, 0x56b7354, 0x56b7358 (background DPS arrays), 0x5d23ad7 (loot min money). Combat tuning object is at DAT_015b7510 in the decompile. | Property ids as listed; defaults in the code: 1 (ring points), 0.0 (height offset), 10 (spice per colony), 50 (spice to buy), 99 (max cargo), 1 (vehicle cost).
- Trust: verification level `code`. Getters are exact. Several getters return a fallback when a key is missing, so a mod must set the key, not just the value. Not tried in game. Review note: Merged 68 and 79: both are tuning getters for combat and colonies. Checked GetSpaceCombatTuning; others judged from names. Checked GetSpaceCombatTuning returns the global combat tuning object. Merged with the space colony and combat tuning getters finding.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetSpaceCombatTuning | 0x01029940 | 0x01029950 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1764 |
| SP::cSPSpaceCombatTuning::GetAirRaidSirenTimeMS | 0x01029af0 | 0x01029b00 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:634 |
| SP::cSPSpaceCombatTuning::GetBackgroundFighterDPS | 0x01029cc0 | 0x01029cd0 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:647 |
| SP::cSPSpaceCombatTuning::GetBackgroundBomberDPS | 0x01029d50 | 0x01029d60 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:659 |
| SP::cSPSpaceCombatTuning::GetBackgroundTurretDPS | 0x01029de0 | 0x01029df0 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:671 |
| SP::cSPSpaceCombatTuning::GetUFOHealth | 0x0102a630 | 0x0102a640 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:772 |
| SP::cSPSpaceCombatTuning::GetTurretHealth | 0x0102a780 | 0x0102a790 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:798 |
| SP::cSPSpaceCombatTuning::GetColonyObjectHealth | 0x0102a7f0 | 0x0102a800 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetWeaponLevel | 0x0102a360 | 0x0102a370 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:748 |
| SP::cSPSpaceCombatTuning::GetCityAngerTime | 0x01029b90 | 0x01029ba0 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceCombatTuning::GetCityCaptureFactor | 0x01029be0 | 0x01029bf0 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetWarSurrenderThreshold | 0x01029c30 | 0x01029c40 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetBackgroundUberTurretDPS | 0x01029e70 | 0x01029e80 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetMilitaryCaptureRemainingPlanetRatio | 0x01029ec0 | 0x01029ed0 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetMilitaryCaptureRemainingCityRatio | 0x01029f10 | 0x01029f20 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceColonyTuning::GetTerritoryRadius | 0x01029820 | 0x01029830 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceColonyTuning::GetRingSamplePointCount | 0x01029870 | 0x01029880 | exact | src/game/SPGonzago/MoreSmallFunctions.cpp:2568 |
| SP::cSPSpaceColonyTuning::GetRingHeightOffset | 0x010298b0 | 0x010298c0 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceColonyTuning::GetMaxSpicePerColony | 0x01029900 | 0x01029910 | exact | match/synth/vcall_prop_int_get_default.cpp |
| SP::cSPSpaceCombatTuning::GetSecondsBetweenColonySimulatorTicks | 0x01029b50 | 0x01029b60 | exact | src/game/SPGonzago/MoreSmallFunctions.cpp:2573 |
| SP::cSPSpaceCombatTuning::GetCaptureDecayTimeS | 0x01029c80 | 0x01029c90 | exact | src/game/SPGonzago/MoreSmallFunctions.cpp:2583 |

**Ornament and morph animation controls**

- What the game does: Space ornaments are morph-based objects. Their morph handles have setters for phase, amplitude and range, and the morph updates a matrix from these values. SimOrnament::SetStyleModel swaps the style model.
- What a mod could do: Animate space ornaments or structures from scripts by driving phase and amplitude.
- Luau API it suggests: `game.ornament(id).setPhase(v); game.ornament(id).setStyle(model)`
- Value / difficulty: low / easy. Access: write-field, call.
- Data involved: morph fields phase, amplitude, range
- Trust: verification level `unchecked`. Animation is only read from setters, not observed in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cMorphHandle::SetPhase | 0x00c662b0 | 0x00c66440 | exact | src/game/SPGonzago/_at_00c60000.cpp:3214 |
| cMorphHandle::SetAmplitude | 0x00c66310 | 0x00c664a0 | exact | src/game/SPGonzago/_at_00c60000.cpp:3225 |
| cMorphHandle::SetRange | 0x00c666f0 | 0x00c66880 | exact | src/game/SPGonzago/_at_00c60000.cpp:3305 |
| SimOrnament::SetStyleModel | 0x00c6f770 | 0x00c6f910 | exact | src/game/SPGonzago/_at_00c60000.cpp:4541 |
| SimSpatial::IsPlayerOwnedOrnament | 0x00c6f7b0 | 0x00c6f950 | exact | src/game/SPGonzago/_at_00c60000.cpp:4550 |

**Projectile views: beam and flak**

- What the game does: Projectile views are the visual objects for projectiles. cDefaultBeamProjectileView builds the beam view and MakeFlakProjectileView builds the flak view.
- What a mod could do: Swap projectile visuals, or add a new projectile type with a custom view.
- Luau API it suggests: `game.projectile.setView(type, fn)`
- Value / difficulty: low / medium. Access: call, hook.
- Data involved: model 'Simulator/cFlakProjectileView'
- Trust: verification level `unchecked`. Views only; the projectile damage is elsewhere. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cDefaultBeamProjectileView ctor | 0x00cc28c0 | 0x00cc2a40 | exact | src/game/SPGonzago/_at_00cc0000.cpp:273 |
| MakeFlakProjectileView | 0x00cc28f0 | 0x00cc2a70 | equivalent | src/game/SPGonzago/_at_00cc0000.cpp:285 |

**Attack-city order**

- What the game does: cMilitaryAttackCityOrder::OnTick runs each tick for a fleet ordered to attack a city. It stops if the city is gone, if the city's civ is the attacker, or if the city is the player's own. For each vehicle it finds the current target, sets it, and if the target is within the weapon range it issues a combat order. It sets a city display flag (0x800) when some vehicle has a city order. Icon and mission keys come from the order mode (IDs 0x9ea3031a, 0x372e2c04, 0xccc35c46, 0x65672ade, 0xff577f34, 0xfffff045).
- What a mod could do: React when a city attack starts or ends, change weapon range checks, or add an icon and mission for a custom attack.
- Luau API it suggests: `ribosome.on('military.attackCity', fn(order)) / ribosome.on('city.underAttack', fn)`
- Value / difficulty: medium / medium. Access: hook, event, read-field, write-field.
- Data involved: Display flag 0x800 on city; icon keys 0x9ea3031a, 0x372e2c04, 0xccc35c46, 0x65672ade; mission keys 0xff577f34, 0xfffff045, 0xff576f79.
- Trust: verification level `code`. Status equivalent for OnTick. Icon and mission key meanings are inferred from the mode switch (not read in review). The check that the city belongs to the player reads a header-named field (mpSomething_44c) on the civilization object; offset unconfirmed. Hooks on OnTick are possible, but the invented events (military.attackCity) would need hand-built wrappers. Not tested in game. Review note: Read cMilitaryAttackCityOrder::OnTick. Stop conditions, SetTarget, weapon-range check and 0x800 city flag match. Detail: the 0x800 flag is set only if some vehicle's locomotion v50() is true, and the combat order is skipped when locomotion mode is 2. The six icon/mission keys are in neighbouring functions and were not read. The player-city compare uses a field (mpSomething_44c) whose offset comes from a header, so treat it as unconfirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cMilitaryAttackCityOrder::OnTick | 0x00dd0380 | 0x00dd0310 | equivalent | src/game/SPGonzago/_at_00dd0000.cpp:1321 |
| cMilitaryAttackCityOrder::GetIconKey | 0x00dd0650 | 0x00dd05e0 | exact | src/game/SPGonzago/_at_00dd0000.cpp:1432 |
| cMilitaryAttackCityOrder::GetMissionKey | 0x00dd06a0 | 0x00dd0630 | exact | src/game/SPGonzago/_at_00dd0000.cpp:1446 |
| cMilitaryAttackCityOrder::GetCityBannerId | 0x00dd0550 | 0x00dd04e0 | exact | src/game/SPGonzago/_at_00dd0000.cpp:1377 |

**Superweapon availability and cooldown gating**

- What the game does: CanUseSuperweapon(type) returns false for type -1. If the global g_bd6c is non-zero it returns true straight away (an override that makes every type usable, probably a cheat or test flag). Types 2, 5 and 8 return false while field m4cc is set. Otherwise it needs the per-type availability byte m484[type], ShouldReact(type) and no cooldown (SuperweaponOnCooldown).
- What a mod could do: Enable or disable superweapons per type, shorten cooldowns, or force availability for scripted events.
- Luau API it suggests: `game.civ.superweapon(type).available(); game.civ.setSuperweaponsEnabled(false)`
- Value / difficulty: high / medium. Access: read-field, write-field, hook.
- Data involved: per-type flags at +0x484 (12 bytes); cooldown timers cSPTimer array at +0x490 (stride 0x20); global flag at 0x0168bd6c; SuperweaponOnCooldown at 0x00bf1790
- Trust: verification level `code`. Earlier text called g_bd6c 'superweapons disabled'; the code returns true when it is set, so it is a force-enable override. Offsets (+0x484 availability, +0x490 timers, m4cc) are taken from the class header, not checked in another function. Type numbers are unnamed. Not tried in game. Review note: Read CanUseSuperweapon. Corrected the g_bd6c meaning: when it is non-zero the function returns TRUE (superweapons always usable), the opposite of 'disabled'. The m484/m4cc offsets come from the header and were not checked against another function.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivilization::CanUseSuperweapon | 0x00bf8a00 | 0x00bf8b40 | exact | src/game/SPGonzago/_at_00bf8710.cpp:93 |
| superweapon gate (lifted) | 0x00bf8710 | 0x00bf8850 | exact | match/slices/s00bf8710/s00bf8710_lift.cpp |

**Boid swarm of ambient objects**

- What the game does: Swarm_s00dd_be40::SpawnOne picks a resource key from the global resource manager, creates a model entity and a boid with two resource slots and a group ID. FUN_00ddc6d0 steps the swarm timer (ticks/1000, capped at 0.2 s) and updates each boid, collecting ones that finished. GetLinkCount and FUN_00dda090 count and set flags on boids with a given group ID. FUN_00dda380 counts boids with state value 100.
- What a mod could do: Count or flag ambient flock members, or spawn one from Luau. Limited gameplay weight.
- Luau API it suggests: `ribosome.swarm.spawn(resourceKey) / ribosome.swarm.count(group)`
- Value / difficulty: low / easy. Access: call, write-field.
- Data involved: Timer cap 0.2 s; state value 100.
- Trust: verification level `unchecked`. Purpose (ambient decoration or gameplay) not confirmed. Not tested in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Swarm_s00dd_be40::SpawnOne | 0x00ddbe40 | 0x00ddbde0 | equivalent | src/game/SPGonzago/_at_00dd0000.cpp:2426 |
| Swarm_s00dd_be40::FUN_00ddc6d0 (tick) | 0x00ddc6d0 | 0x00ddc670 | equivalent | src/game/SPGonzago/_at_00dd0000.cpp:2525 |
| Swarm::GetLinkCount | 0x00dda060 | 0x00dda000 | exact | src/game/SPGonzago/_at_00dd0000.cpp:2037 |
| Swarm::FUN_00dda380 (count state 100) | 0x00dda380 | 0x00dda320 | exact | src/game/SPGonzago/_at_00dd0000.cpp:2122 |

**Nearest-object target search**

- What the game does: FUN_00dc3e10 walks the game data vector of objects and returns the first object whose field 0x224 is below a limit and that passes a filter or whose field 0x220 is above a second limit. It sets it as the stimulus target. FUN_00dc3eb0 returns 0 if any object has field 0x658 equal to 4.
- What a mod could do: Find the nearest valid space target from Luau, or change the targeting rule.
- Luau API it suggests: `ribosome.space.nearestTarget(filter)`
- Value / difficulty: low / easy. Access: read-field, call.
- Data involved: Object fields 0x224, 0x220, 0x658; game data key 0x18c43e8 and 0x2dd8c42.
- Trust: verification level `name-only`. The description says first match, not nearest; offsets 0x224, 0x220 and 0x658 are unnamed header fields and unconfirmed. Not tried in game. Review note: Not read in detail; field offsets 0x224/0x220/0x658 are decompile guesses and the 'nearest object' wording is not supported by the description (first object under a limit, not nearest).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00dc3e10 (target search) | 0x00dc3e10 | 0x00dc3da0 | exact | src/game/SPGonzago/_at_00dc0000.cpp:1657 |
| FUN_00dc3eb0 (type-4 check) | 0x00dc3eb0 | 0x00dc3e40 | exact | src/game/SPGonzago/_at_00dc0000.cpp:1680 |

**Find the best city or creature target for a weapon**

- What the game does: GetBestCityTarget picks a city target for a tribe. FindNearestCreature (dev name GetBestUFOTarget) scans the game's creature list for the nearest one to a point, skipping creatures in cinematic mode, and reads each creature's kind from its data.
- What a mod could do: Choose the nearest creature or city for a space weapon, or override the picker.
- Luau API it suggests: `ribosome.hook('weapon.pickTarget', fn(kind, pos) -> target)`
- Value / difficulty: medium / medium. Access: hook.
- Data involved: Creature kind at +0x714, creature anim object at +0x6c8, GameDataVector game mode tribe
- Trust: verification level `unchecked`. Dev name and body disagree; the body is trusted. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetBestUFOTarget | 0x00cc26a0 | 0x00cc2820 | equivalent | src/game/SPGonzago/SPWeapons.cpp:7575 |
| SP::GetBestCityTarget | 0x00cc15b0 | 0x00cc1730 | equivalent | src/game/SPGonzago/SPWeapons.cpp:7197 |

**Area-of-effect start, stop and update**

- What the game does: cDefaultAoEArea sets up an area (InitArea), starts it (StartArea), stops it (StopArea), updates it each step (Update) and gives the note effect id and position (GetNoteEffectID, GetNoteEffectPositionAndOrientation).
- What a mod could do: Create or change area effects such as repair or rally areas from script.
- Luau API it suggests: `game.aoe.create(pos, radius, effect)`
- Value / difficulty: medium / medium. Access: call.
- Trust: verification level `unchecked`. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cDefaultAoEArea::InitArea | 0x00cb5cf0 | 0x00cb5e80 | exact | src/game/SPGonzago/SPWeapons.cpp:3809 |
| SP::cDefaultAoEArea::StartArea | 0x00cb6090 | 0x00cb6220 | exact | src/game/SPGonzago/SPWeapons.cpp:3941 |
| SP::cDefaultAoEArea::StopArea | 0x00cb61d0 | 0x00cb6360 | exact | src/game/SPGonzago/SPWeapons.cpp:3986 |
| SP::cDefaultAoEArea::Update | 0x00cbea20 | 0x00cbeba0 | equivalent | src/game/SPGonzago/SPWeapons.cpp:6555 |
| SP::cDefaultAoEArea::GetNoteEffectID | 0x00cb6060 | 0x00cb61f0 | exact | src/game/SPGonzago/SPWeapons.cpp:3931 |

**Beam weapon firing, targeting and line tests**

- What the game does: cDefaultBeamProjectile::Fire starts a beam. UpdateTargetPosition moves its aim point, and IsHittingPlayer checks whether it is hitting the player. CombatLineTest and TerrainLineTest test the line between two points against combatants and terrain. GetEndPoints gives the beam ends.
- What a mod could do: Change beam range or line of sight, or check whether a beam hits the player.
- Luau API it suggests: `ribosome.hook('weapon.beam.lineTest', fn(a, b) -> hit)`
- Value / difficulty: medium / hard. Access: hook.
- Trust: verification level `unchecked`. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cDefaultBeamProjectile::Fire | 0x00cb5770 | 0x00cb5900 | equivalent | src/game/SPGonzago/SPWeapons.cpp:3642 |
| SP::cDefaultBeamProjectile::UpdateTargetPosition | 0x00cb5930 | 0x00cb5ac0 | exact | src/game/SPGonzago/SPWeapons.cpp:3699 |
| SP::cDefaultBeamProjectile::IsHittingPlayer | 0x00cb5b70 | 0x00cb5d00 | exact | src/game/SPGonzago/SPWeapons.cpp:3778 |
| SP::CombatLineTest | 0x00cb69e0 | 0x00cb6b70 | exact | src/game/SPGonzago/SPWeapons.cpp:4311 |
| SP::TerrainLineTest | 0x00cb6a50 | 0x00cb6be0 | equivalent | src/game/SPGonzago/SPWeapons.cpp:4332 |
| SP::cDefaultBeamProjectile::GetEndPoints | 0x00cb8ba0 | 0x00cb8cf0 | equivalent | src/game/SPGonzago/SPWeapons.cpp:5027 |

**Damage every combatant inside a radius**

- What the game does: DamageCombatantsInRadius(pos, radius, f1, f2, a3, a4, a5, a6, a7) asks the tool manager (vtable slot 0x48) for objects within radius of pos, then for each one that returns a non-null interface for hash 0x013f94d4 (vtable slot 0xb8) it calls the per-target damage helper FUN_00cb59b0, skipping targets equal to a5 or a6. After the loop it calls the helper once more on a6 itself, then runs a cleanup pass over the result vector.
- What a mod could do: Scale splash damage, add friendly-fire rules, or exclude certain targets from explosions.
- Luau API it suggests: `ribosome.hook('weapon.splashDamage', fn(pos, radius, targets) -> damageScale)`
- Value / difficulty: medium / hard. Access: hook.
- Data involved: Hit handle hash 0x013f94d4 (combatant lookup); radius argument; excluded object pointers
- Trust: verification level `code`. The per-target helper FUN_00cb59b0 is a stub in the source (decompile artifact), so which of f1/f2 is the damage amount is a guess. The final extra call on a6 means a6 is hit, not excluded. Hook at the address; not tried in game. Combat hit events in the existing API may cover most uses. Review note: Read FUN_00cba560 (DamageCombatantsInRadius). It queries the tool manager (vtable slot 0x48) for objects in radius, takes the 0x013f94d4 interface via vtable slot 0xb8, skips two excluded pointers, then calls FUN_00cb59b0 per target. In the decompile source FUN_00cb59b0 is only a placeholder (a run of operator delete[] calls), so the real damage routine is not visible. One excluded object (a6) is damaged separately after the loop, so it is not strictly 'skipped'. Radius, two floats (probably damage values) and several int args are passed through.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::DamageCombatantsInRadius | 0x00cba560 | 0x00cba6e0 | exact | src/game/SPGonzago/SPWeapons.cpp:5658 |

**Space defense missile explodes when its target is hit hard**

- What the game does: cSpaceDefenseMissile::TakeHit forwards damage to the combatant. If the combatant's state goes from something else to state 2, the missile explodes and is removed from the manager.
- What a mod could do: Change when space defense missiles detonate, or react to a missile kill.
- Luau API it suggests: `ribosome.on('missile.detonated', fn(missile))`
- Value / difficulty: medium / medium. Access: hook.
- Data involved: Combatant state value 2
- Trust: verification level `code`. State value 2 is not named in this batch. Code reading only; not tried in game. Review note: Read cCombatant::TakeHit at 00cba4e0: forwards damage, and when damage state goes from something else to 2 it explodes the missile (object found at this - 0x518) and removes it from the manager. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSpaceDefenseMissile::TakeHit | 0x00cba4e0 | 0x00cba660 | exact | src/game/SPGonzago/SPWeapons.cpp:5623 |

**Projectile weapon types and their fire, update and explode steps**

- What the game does: The batch holds six projectile families: ICBM (Fire, Update, Explode), artillery (Fire, Update), flak (Fire, Explode), space defense missile (Fire, Explode, TakeHit, Update), cultural projectile (Explode) and resource projectile (Fire, Update, Explode). Each has its own fire, travel and explosion step, and most explosions call DamageCombatantsInRadius.
- What a mod could do: Change damage, speed, arc or explosion of a weapon type, or add a new projectile kind by copying one.
- Luau API it suggests: `ribosome.on('weapon.explode', fn(projectile, pos, kind)); weapon.setDamage(kind, n)`
- Value / difficulty: medium / medium. Access: hook.
- Data involved: Projectile motion hashes read by PathPrefsForTool (see the path finding); ICBM and resource projectile structures
- Trust: verification level `name-only`. Some Update and Explode functions are complete but not exact. The claim that most explosions use DamageCombatantsInRadius is not supported by the source reviewed (one call site found). Not tried in game. Review note: Judged from function names. Could not confirm 'most explosions call DamageCombatantsInRadius': in the source only one call site (near 0x00cba8cb) is noted, and the damage helper behind it is a stub. Value cut to medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cICBM::Fire | 0x00cb6dc0 | 0x00cb6f50 | equivalent | src/game/SPGonzago/SPWeapons.cpp:4452 |
| SP::cICBM::Update | 0x00cbad00 | 0x00cbae80 | exact | src/game/SPGonzago/SPWeapons.cpp:5863 |
| SP::cICBM::Explode | 0x00cb9650 | 0x00cb97a0 | equivalent | src/game/SPGonzago/SPWeapons.cpp:5275 |
| SP::cArtilleryProjectile::Fire | 0x00cb7040 | 0x00cb71c0 | exact | src/game/SPGonzago/SPWeapons.cpp:4533 |
| SP::cArtilleryProjectile::Update | 0x00cb7110 | 0x00cb7260 | equivalent | src/game/SPGonzago/SPWeapons.cpp:4559 |
| SP::cFlakProjectile::Fire | 0x00cb7ba0 | 0x00cb7cf0 | exact | src/game/SPGonzago/SPWeapons.cpp:4711 |
| SP::cFlakProjectile::Explode | 0x00cb9bd0 | 0x00cb9d50 | equivalent | src/game/SPGonzago/SPWeapons.cpp:5505 |
| SP::cSpaceDefenseMissile::Fire | 0x00cb8760 | 0x00cb88b0 | exact | src/game/SPGonzago/SPWeapons.cpp:4922 |
| SP::cSpaceDefenseMissile::Explode | 0x00cba050 | 0x00cba1d0 | equivalent | - |
| SP::cSpaceDefenseMissile::Update | 0x00cbb160 | 0x00cbb2e0 | complete-not-exact | - |
| SP::cCulturalProjectile::Explode | 0x00cba690 | 0x00cba810 | complete-not-exact | src/game/SPGonzago/SPWeapons.cpp:5702 |
| SP::cResourceProjectile::Update | 0x00cbac80 | 0x00cbae00 | exact | src/game/SPGonzago/SPWeapons.cpp:5839 |
| SP::cResourceProjectile::Fire | 0x00cbe640 | 0x00cbe7c0 | equivalent | - |
| SP::cResourceProjectile::Explode | 0x00cb91d0 | 0x00cb9320 | equivalent | src/game/SPGonzago/SPWeapons.cpp:5158 |

**Default tool projectile fire and its constructor**

- What the game does: cDefaultToolProjectile has a constructor and two Fire variants. Fire sets up the shot for a tool from its data.
- What a mod could do: Change how a tool shoots by default, for example to add a second projectile.
- Luau API it suggests: `ribosome.hook('tool.fire', fn(tool, target))`
- Value / difficulty: medium / medium. Access: hook.
- Trust: verification level `unchecked`. Which Fire variant is used for which tool is not traced. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cDefaultToolProjectile::Fire | 0x00cb7c20 | 0x00cb7d70 | exact | src/game/SPGonzago/SPWeapons.cpp:4736 |
| SP::cDefaultToolProjectile::Fire | 0x00cc0870 | 0x00cc09f0 | equivalent | src/game/SPGonzago/SPWeapons.cpp:7134 |
| SP::cDefaultToolProjectile::cDefaultToolProjectile | 0x00cbc930 | 0x00cbcab0 | equivalent | src/game/SPGonzago/SPWeapons.cpp:6233 |

**Projectile paths: straight, cruise, elliptic orbit and general finder**

- What the game does: BuildStraightProjectilePath, BuildCruisePath and BuildEllipticOrbit build the path a projectile follows. FindProjectilePath picks the best of these for a shot. PathPrefsForTool maps a tool's projectile motion hash to a path preference from 1 to 5, with 2 as the default.
- What a mod could do: Give a weapon a different arc or orbit, or change which path type a motion uses.
- Luau API it suggests: `weapon.setPathPreference(motionHash, n)`
- Value / difficulty: medium / medium. Access: tuning.
- Data involved: Motion hashes 0x3307b570, 0x82ce6992, 0xa7172377, 0x0ba57653, 0x63aa81ae, 0x6a93cd4e
- Trust: verification level `unchecked`. The meaning of preference values 1 to 5 is inferred. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::BuildStraightProjectilePath | 0x00cbcc40 | 0x00cbcdc0 | equivalent | src/game/SPGonzago/SPWeapons.cpp:6302 |
| SP::BuildCruisePath | 0x00cbcde0 | 0x00cbcf60 | complete-not-exact | src/game/SPGonzago/SPWeapons.cpp:6360 |
| SP::BuildEllipticOrbit | 0x00cbd620 | 0x00cbd7a0 | equivalent | src/game/SPGonzago/SPWeapons.cpp:6416 |
| SP::FindProjectilePath | 0x00cbf120 | 0x00cbf2a0 | equivalent | src/game/SPGonzago/SPWeapons.cpp:6670 |
| SP::PathPrefsForTool | 0x00cb36e0 | 0x00cb3880 | exact | src/game/SPGonzago/SPWeapons.cpp:2869 |

**Attack and defense target clearing and attack notice**

- What the game does: NotifyAttack records an attack on the UFO. ClearAttackBehaviorTarget and ClearDefenseBehaviorTarget drop the current attack or defense target so the AI can pick another.
- What a mod could do: Make an NPC retarget after a custom event, or read who attacked a UFO.
- Luau API it suggests: `game.ufo.clearTarget(ufo, 'attack')`
- Value / difficulty: medium / easy. Access: call, hook.
- Trust: verification level `unchecked`.  Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPGameDataUFO::NotifyAttack | 0x00c379a0 | 0x00c37b00 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2426 |
| SP::cSPGameDataUFO::ClearDefenseBehaviorTarget | 0x00c38b10 | 0x00c38c70 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2493 |
| SP::cSPGameDataUFO::ClearAttackBehaviorTarget | 0x00c3b630 | 0x00c3b790 | exact | match/slices/s00c3b630/s00c3b630.cpp |

**Abduct tool: pulling objects into the UFO**

- What the game does: cSPAbductToolStrategy::DoToolAction runs when the abduct tool hits. It checks the target: a building, a UFO, or a creature. If the target is a building that is not flagged as protected, it uses the mission and interaction data on it. StopTool (abduct) ends the beam. The 'terraform abduct' debug flag fills the inventory with every plant and animal species of the planet.
- What a mod could do: Change what the abduct beam can take; add rules for which objects can be abducted; give yourself every species from a planet via the cheat.
- Luau API it suggests: `game.abduct.canTake(target)`
- Value / difficulty: medium / medium. Access: call, hook.
- Data involved: Terraform cheat flag 'abduct' sets inventory slot count to 27 and fills with plant species items at amount 0x32 (50) and animal species items at 50.
- Trust: verification level `unchecked`. Abduct DoToolAction has a branch that is partly uncertain. Not tested. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPAbductToolStrategy::DoToolAction | 0x0105a110 | 0x0105a0d0 | equivalent | src/game/SPGonzago/SPToolStrategies.cpp:4815 |
| SP::cSPAbductToolStrategy::StopTool | 0x01055130 | 0x010550e0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:3558 |
| SP::cCommandTerraform::Execute | 0x01049040 | 0x01049050 | exact | src/game/SPGonzago/SPTerraform.cpp:303 |

**Abduction beam, agents and relationship consequences**

- What the game does: The abduction behaviour sets the beam state, adds and removes agents, and checks whether a creature can join. AdjustRelationship runs when a citizen is abducted: it does nothing while the soothing song is active or if the city belongs to the player. Otherwise it records a relationship event with the city's empire (key 0x526e5d4), applies a community reaction, and posts a feedback event (0x9ad9306e). OnAgentHitsGround handles the abductee on landing, using the terraforming score and the lava height threshold.
- What a mod could do: React to abductions, change the relationship penalty, or change what happens when a creature lands (lava or not).
- Luau API it suggests: `ribosome.on('space.abducted', fn(creature, cityEmpire)); ribosome.on('space.abductionLanded', fn(creature, onLava))`
- Value / difficulty: high / medium. Access: hook, event, call, tuning.
- Data involved: Relationship event key 0x526e5d4 (abduction, delta 1.0). Feedback event 0x9ad9306e (with 0x131a9f54). Citizen interface key 0x4f176642. Soothing song check on the player.
- Trust: verification level `name-only`. Action is complete but not exact. The relation delta is taken from the argument and not verified. Not tried in game. Review note: Judged from names; AdjustRelationship body not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceGameBehaviorAbducted::AdjustRelationship | 0x01030ef0 | 0x01030f00 | exact | src/game/SPGonzago/SPSpaceGameBehaviorAbducted.cpp:650 |
| SP::cSPSpaceGameBehaviorAbducted::OnAgentHitsGround | 0x01030fd0 | 0x01030fe0 | equivalent | src/game/SPGonzago/SPSpaceGameBehaviorAbducted.cpp:672 |
| SP::cSPSpaceGameBehaviorAbducted::SetBeamState | 0x01030dd0 | 0x01030de0 | exact | src/game/SPGonzago/SPSpaceGameBehaviorAbducted.cpp:616 |
| SP::cSPSpaceGameBehaviorAbducted::CanJoin | 0x01030df0 | 0x01030e00 | exact | src/game/SPGonzago/SPSpaceGameBehaviorAbducted.cpp:630 |
| SP::cSPSpaceGameBehaviorAbducted::RemoveAgent | 0x010327b0 | 0x010327c0 | equivalent | src/game/SPGonzago/SPSpaceGameBehaviorAbducted.cpp:866 |
| SP::cSPSpaceGameBehaviorAbducted::AddAgent | 0x010323d0 | 0x010323e0 | equivalent | - |
| SP::cSPSpaceGameBehaviorAbducted::Action | 0x01032bc0 | 0x01032bd0 | complete-not-exact | - |

**Beam and area-of-effect tools**

- What the game does: The default beam tool (CreateBeam, UpdateBeam, StartTool, DoToolAction, StopTool) and the default area tool (CreateArea, UpdateArea, StartTool, DoToolAction, StopTool, Update) apply effects along a beam or within an area. Beam fields include orient-to-terrain and pass-through-to-terrain flags. Repair AOE and the repair tool have their own start and do-action paths (partly read).
- What a mod could do: Change beam length, orientation and area shape; add an area hit rule; hook area application.
- Luau API it suggests: `tool.beam.length = 50; ribosome.on('tool.area_applied', fn)`
- Value / difficulty: medium / medium. Access: tuning, hook, call.
- Data involved: Beam flags mBeamOrientsToTerrain, mBeamPassesThroughToTerrain; area radius mDamageArea (0x57b4eec).
- Trust: verification level `unchecked`. Partly read. Not tested. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPDefaultBeamTool::CreateBeam | 0x01054ec0 | 0x01054e70 | equivalent | src/game/SPGonzago/SPToolStrategies.cpp:3456 |
| SP::cSPDefaultBeamTool::UpdateBeam | 0x01053e00 | 0x01053db0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:3135 |
| SP::cSPDefaultAoETool::CreateArea | 0x01055040 | 0x01054ff0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:3512 |
| SP::cSPDefaultAoETool::UpdateArea | 0x01053f20 | 0x01053ed0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:3182 |
| SP::cSPDefaultAoETool::StartTool | 0x01056b50 | 0x01056b20 | exact | src/game/SPGonzago/SPToolStrategies.cpp:3891 |
| SP::cSPDefaultAoETool::DoToolAction | 0x0105a100 | 0x0105b660 | exact | src/game/SPGonzago/SPToolStrategies.cpp:4807 |
| SP::cSPDefaultBeamTool::StartTool | 0x01059f20 | 0x01059ef0 | equivalent | src/game/SPGonzago/SPToolStrategies.cpp:4753 |
| SP::cSPRepairAOEToolStrategy::StartTool | 0x01058020 | 0x01057ff0 | partial | - |

**Turret aim controller: pick target, lead, roll and fire timing**

- What the game does: cAimController::Update aims a turret. It zeroes the output position, finds the target by a tag (0x436f315) and skips it if the target's flag at +0x684 is set, the combatant is in a special state, or its damage state is 2. It aims at the target (or a fallback position) by normalizing the vector to it. When the facing dot is below 0.96 or the controller is in mode 1, it advances a counter and computes a muzzle offset and a roll step (gAimTurnStep, about 0.785 rad, with a max of about 1.571 rad).
- What a mod could do: Change how turrets pick or track targets, or read the current aim target for UI.
- Luau API it suggests: `ribosome.on('turret.aim', fn(turret, target)) ; game.turret(id).target`
- Value / difficulty: medium / hard. Access: read-field, write-field, hook.
- Data involved: Target tag 0x436f315; globals gAimTurnStep, gAimTurnMax
- Trust: verification level `unchecked`. Equivalent, not exact. Timing and roll behavior were read, not verified in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cAimController::Update | 0x00bd1cd0 | 0x00bd1e20 | equivalent | src/game/SPGonzago/_at_00bd0000.cpp:795 |

**Space-mode reaction to combatant death and the war-enemy counter**

- What the game does: In space mode, when a combatant reaches damage state 2 (destroyed), HandleMessage (message 0x1622184) checks whether the attacker is the player's UFO inventory. If the victim is a creature or building of a community, it posts a feedback event (0xc88d9222 for the player's own planet, 0x8c5cb303 when the owner is at war), records a relationship event (0x526e53c, +1.0) with the community's owner, and triggers a community reaction. If the victim is an enemy, it sets the global property 'spg_war_enemy_death' to 1.0 when the enemy is hostile. A separate branch marks the community's state for enemies that are in a particular state (6).
- What a mod could do: React to a player kill in space, change the relationship gain for kills (0x526e53c), add reactions or a custom counter using the same property, or fire custom feedback events.
- Luau API it suggests: `ribosome.on('space.kill', fn(victim, community, creature_or_building)); game.relations.record(owner, 'kill', 1.0)`
- Value / difficulty: high / medium. Access: event, write-field, call.
- Data involved: Message 0x1622184 (combatant death). Feedback event IDs 0xc88d9222, 0x8c5cb303, 0x131a9f54 (event log). Relationship event 0x526e53c. Global property 'spg_war_enemy_death' (SPIDFromName).
- Trust: verification level `code`. Address mismatch: source file labels this HandleMessage as 0x00fe2ec0 while the PDB name sits at 00fdfbc0; check the correct entry before hooking. Feedback ID meanings are inferred. Not tried in game. Review note: Read the 0x1622184 case in cAppModeSpace::HandleMessage (source annotates the body as 0x00fe2ec0; the finding's address 00fdfbc0 is the PDB-named HandleMessage, kept as given). Logic matches: damage state 2, attacker equals player inventory, feedback events, relationship event 0x526e53c and spg_war_enemy_death. The 'owner at war' check is on the active planet's owner, not the victim community.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::HandleMessage | 0x00fdfbc0 | 0x00fdfbb0 | equivalent | - |
| BldCombatant::TakeDamage (building side of the same kill path) | 0x00bcf6f0 | 0x00bcf860 | equivalent | src/game/SPGonzago/SPBuildings.cpp:2890 |

**Empire combat numbers: background DPS, UFO and turret health**

- What the game does: Background fighter, bomber and turret DPS are cached per empire from the space combat tuning, keyed by the empire's weaponry level. UFO health and turret health come from the same tuning by index and weaponry level, cached on first use.
- What a mod could do: Change the damage per second or health of an empire's background forces, or read the numbers to show in the UI.
- Luau API it suggests: `game.empire(id).ufoHealth(i) ; game.empire(id).setBackgroundFighterDPS(v) ; ribosome.tuning.get('spaceCombat', ...)`
- Value / difficulty: high / medium. Access: read-field, write-field, tuning, call.
- Data involved: Cached fields: mBgFighterDPS, mBgBomberDPS, mBgTurretDPS, mUFOHealth[idx]; tuning via GetSpaceCombatTuning
- Trust: verification level `code`. Cache fields live in the empire object; offsets from header. Changing the tuning after first use has no effect on already cached values. Not tried in game. Review note: Read the five getters: each caches a value from GetSpaceCombatTuning by empire weaponry level on first use (<=0 means not cached; UFO health uses <0). Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cEmpire::GetBackgroundFighterDPS | 0x00c31890 | 0x00c319f0 | exact | src/game/SPGonzago/SPEmpire.cpp:1612 |
| SP::cEmpire::GetBackgroundBomberDPS | 0x00c318c0 | 0x00c31a20 | exact | src/game/SPGonzago/SPEmpire.cpp:1620 |
| SP::cEmpire::GetBackgroundTurretDPS | 0x00c318f0 | 0x00c31a50 | exact | src/game/SPGonzago/SPEmpire.cpp:1628 |
| SP::cEmpire::GetUFOHealth | 0x00c31920 | 0x00c31a80 | exact | src/game/SPGonzago/SPEmpire.cpp:1636 |
| SP::cEmpire::GetTurretHealth | 0x00c31960 | 0x00c31ac0 | exact | src/game/SPGonzago/SPEmpire.cpp:1645 |
| SP::cEmpire::GetWeaponryLevel | 0x00c317a0 | 0x00c31900 | exact | src/game/SPGonzago/SPEmpire.cpp:1583 |

**UFO damage intake (TakeHit)** (Ribosome already has part of this: combat hit events with changeable damage)

- What the game does: TakeHit first returns early for invulnerable UFOs, paused game, dead UFOs, and attacks during the death state. Damage type 10 bypasses this and goes to the base combatant. The attacker is looked up as a UFO; if the attacker is the player (type 3) its political ID is replaced with the player's empire ID. Attacks from the same political ID are ignored. Other checks handle the player's own UFO and the defense state.
- What a mod could do: Scale or cancel damage, make allies immune, or log every hit with its attacker and type. Also the place to add a custom damage multiplier.
- Luau API it suggests: `game.combat.onTakeHit(fn) with damage override (combatant health and damage events exist already)`
- Value / difficulty: high / medium. Access: hook, event, write-field.
- Data involved: Damage types 5 and 10 checked. UFO type field mUFOType (0 player, 3 player-owned/ally). Combat state mCombatState (3 means no damage except type 5). Death state mDeathState (2).
- Trust: verification level `code`. mUFOType names (0 player, 3 ally) inferred. Offsets of fields in the class header are not checked. Good hook point for changing damage taken. Not tried in game. Review note: Read TakeHit. Early returns, damage type 10 bypass, attacker political-ID replacement for type 3 attackers, same-ID ignore all match. Also: player UFO (type 0) in game mode 0x1654c10 takes no hits, and non-player UFOs hit by buildings/NPC UFOs get damage * GetDamageMultiplier(); an impulse is applied. Type 5 only matters when combat state is 3.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPGameDataUFO::TakeHit | 0x00c3cd60 | 0x00c3cec0 | equivalent | src/game/SPGonzago/SPGameDataUFO.cpp:3196 |
| SP::cSPGameDataUFO::NotifyAttack | 0x00c379a0 | 0x00c37b00 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2426 |

**Space turret behavior: target choice, attacks and patterns**

- What the game does: cBehaviorSpaceTurret::Action runs each tick: it returns early in space mode when the planet tool mode is 4, clears targets when there are no active turrets or no targets, takes the head of the target list as the current turret, and attacks when the planet is attackable by the player or a mission of the attack type is active. Attack patterns are generated as vertex grids: SetCirclePattern, SetCheckerboardPattern, SetStarPattern and UpdateFirePattern (the fire pattern is the default for high detail). AddAgent and RemoveAgent manage the interaction agents. CanJoin accepts an object that exposes interface 0x436f315.
- What a mod could do: Make space turrets pick targets differently, change the attack pattern, or stop attacks on a planet. A mod could react to a turret engaging a target or adjust the weapon timers.
- Luau API it suggests: `ribosome.hook(0x00d56c30, fn) to change target choice ; game.turrets.setPattern('star')`
- Value / difficulty: medium / medium. Access: hook, call, tuning.
- Data involved: Interface id 0x436f315 (CanJoin); target interface 0xee9b2232 (OnTargetSelected).
- Trust: verification level `unchecked`. Partial status for GetActiveTurretCount. Mission-type check is a function call not named in batch. Read from code only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cBehaviorSpaceTurret::Action | 0x00d56c30 | 0x00d56be0 | equivalent | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1735 |
| SP::cBehaviorSpaceTurret::AddAgent | 0x00d565c0 | 0x00d56570 | exact | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1577 |
| SP::cBehaviorSpaceTurret::RemoveAgent | 0x00d7a020 | 0x00d79fa0 | exact | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1968 |
| SP::cBehaviorSpaceTurret::CanJoin | 0x00d54730 | 0x00d546e0 | exact | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1170 |
| SP::cBehaviorSpaceTurret::GetActiveTurretCount | 0x00d54ce0 | 0x00d54c90 | partial | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1286 |
| SetCirclePattern | 0x00d55060 | 0x00d55010 | equivalent | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1373 |
| SetCheckerboardPattern | 0x00d552c0 | 0x00d55270 | complete-not-exact | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1392 |
| SetStarPattern | 0x00d557f0 | 0x00d557a0 | equivalent | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1439 |
| UpdateFirePattern | 0x00d56070 | 0x00d56020 | equivalent | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1487 |

**Action circle: slot-based group positioning**

- What the game does: cActionCircle holds a center, facing, radius, slot radius and altitude, and a list of agents placed in slots around the circle. ClearSlots and ClearSlotReservations free the slots. RemoveAgent removes one agent from the circle.
- What a mod could do: Arrange a group of creatures or ships in a circle around a point (for example a posse or a defensive ring).
- Luau API it suggests: `game.formation.circle(center, radius, agents)`
- Value / difficulty: medium / medium. Access: call, write-field.
- Data involved: Fields: center, facing, radius, slot radius, altitude, orientation quaternion, agent list
- Trust: verification level `unchecked`. Used by which behaviors is not confirmed in this batch. Not tested in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cActionCircle::ClearSlotReservations | 0x00afafd0 | 0x00afaf50 | exact | src/game/SPGonzago/SPFormationUtilities.cpp:1106 |
| SP::cActionCircle::cActionCircle | 0x00afba10 | 0x00afb990 | exact | src/game/SPGonzago/SPFormationUtilities.cpp:1342 |
| SP::cActionCircle::RemoveAgent | 0x00afae50 | 0x00afadd0 | exact | match/slices/s00afab70/s00afab70.cpp |

**Turret weapon timers and air-raid siren**

- What the game does: UpdateWeaponData reads property set 0xa4c2f6bd: an int beam lifetime (0x244ea3d) and a float weapon timer in seconds (0x24a0740, converted to milliseconds). UpdateAirRaidSiren starts an air-raid timer and creates effect 0x9254cd2 for the siren, and StopAirRaidSiren stops the timer and the effect.
- What a mod could do: Change how long turret beams last or how often turrets fire, or start and stop the air-raid siren from a mod.
- Luau API it suggests: `game.tuning.set('spaceTurret.beamLifetime', n) ; game.siren.start() / stop()`
- Value / difficulty: medium / easy. Access: tuning, read-field, write-field, call.
- Data involved: Property set 0xa4c2f6bd; properties 0x244ea3d (int beam lifetime), 0x24a0740 (float timer seconds); effect id 0x9254cd2 (siren).
- Trust: verification level `name-only`. Property set and property names are from source. Read from code only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cBehaviorSpaceTurret::UpdateWeaponData | 0x00d547e0 | 0x00d54790 | equivalent | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1203 |
| SP::cBehaviorSpaceTurret::UpdateAirRaidSiren | 0x00d54940 | 0x00d548f0 | equivalent | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1227 |
| SP::cBehaviorSpaceTurret::StopAirRaidSiren | 0x00d54760 | 0x00d54710 | exact | src/game/SPGonzago/SPCityCivAttackBehaviors.cpp:1178 |

**Projectile weapons, turrets and flak**

- What the game does: cSPDefaultProjectileWeapon::StartTool, the turret defense missile, turret flak and drag projectile strategies start a projectile from the UFO. LaunchProjectile (partial) creates the projectile. These set the projectile tuning (speed, turn rate, altitude, detonation distance, timeout) from the tool data. The artillery strategy calls the shared OnHit path, and the drag projectile has an input-driven StopTool.
- What a mod could do: Change weapon speed, homing, detonation and damage; add new weapon kinds that reuse the projectile strategy; hook projectile launch.
- Luau API it suggests: `ribosome.on('weapon.fire', fn); tool.projectileSpeed = 300`
- Value / difficulty: high / medium. Access: tuning, hook, call.
- Data involved: Tool tuning fields mProjectileSpeed, mProjectileAcceleration, mProjectileTurnRate, mProjectileMaxAltitude, mProjectileMinAltitude, mProjectileDetonationDistance, mProjectileTimeout, mProjectileEccentricity, mIsHoming, mMinDamage, mMaxDamage (see cSPSpaceToolData.h).
- Trust: verification level `code`. LaunchProjectile is partial. Several StartTool functions are complete but not byte-exact. Not tested. Review note: Read DefaultProjectile_StartTool: checks target, minimum distance, creates projectile noun 0x24270c5 and calls LaunchProjectile, plays effect. Matches generally; the other starts not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPDefaultProjectileWeapon::StartTool | 0x01056f40 | 0x01056f10 | complete-not-exact | src/game/SPGonzago/SPToolStrategies.cpp:4047 |
| SP::cSPTurretDefenseMissileWeapon::StartTool | 0x01057210 | 0x010571e0 | equivalent | src/game/SPGonzago/SPToolStrategies.cpp:4123 |
| SP::cSPTurretFlakWeapon::StartTool | 0x01057460 | 0x01057430 | complete-not-exact | src/game/SPGonzago/SPToolStrategies.cpp:4181 |
| SP::cSPDragInputProjectileToolStrategy::StartTool | 0x01057990 | 0x01057960 | complete-not-exact | src/game/SPGonzago/SPToolStrategies.cpp:4293 |
| SP::LaunchProjectile | 0x010543e0 | 0x01054390 | partial | src/game/SPGonzago/SPToolStrategies.cpp:3407 |
| SP::cSPArtilleryWeaponStrategy::DoToolAction | 0x0105bd00 | 0x0105bcd0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:5341 |
| SP::cSPDefaultProjectileWeapon::DoToolAction | 0x0105b350 | 0x0105b310 | equivalent | - |

**UFO weapon loadout: tool by level and active weapon**

- What the game does: enableWeapon looks up the tool ID's weapon level count in the space combat tuning and clamps the requested level to that count before enabling it. SetNPCTool replaces an NPC tool slot by creating a tool from its ID and stopping the old one. GetActiveWeapon returns the active weapon slot.
- What a mod could do: Give the player a weapon at a chosen level, or swap an NPC's weapon from a script.
- Luau API it suggests: `game.ufo.setWeapon(toolId, level) and game.ufo.activeWeapon()`
- Value / difficulty: medium / medium. Access: call, write-field, read-field.
- Data involved: Tool manager at FUN_00b3d390. Space combat tuning at GetSpaceCombatTuning (0x1029940 in source).
- Trust: verification level `name-only`. Batch TSV names 00c3b5c0 SetActiveWeapon, but the body shown is SetNPCTool; the names disagree. Not tested in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::`anonymous namespace'::enableWeapon | 0x00c3a220 | 0x00c3a380 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2715 |
| SP::cSPGameDataUFO::SetActiveWeapon | 0x00c3b5c0 | 0x00c3b720 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2834 |
| SP::cSPGameDataUFO::GetActiveWeapon | 0x00c37730 | 0x00c37890 | exact | match/synth/thiscall_field_getter.cpp |

### Space tools and inventory

The space inventory (stacks, cargo slots, tools), tool creation, charges and energy use, scan tools, badges and unlocks. (30 capabilities.)

**Space inventory configuration and palette unlocks**

- What the game does: LoadConfiguration reads a space inventory's status array (int array), two float fields, and an unlock palette: palette type, palette ID, filter, and a key for the palette's config. It builds a palette with those settings and then reads the palette's cursor. It is called by FUN_00599440, which also stores another field. Code names: cSpaceInventory::LoadConfiguration (the TSV dev name is cCollectableItems::LoadConfiguration).
- What a mod could do: Set which collectable status values the space inventory starts with, change its float fields, or change which palette and filter unlock items. A mod could add a new palette tied to collectables.
- Luau API it suggests: `game.inventory.setStatus(...)  -- or a tuning override for the inventory config`
- Value / difficulty: medium / medium. Access: tuning, write-field, read-field.
- Data involved: Property IDs: 0x33265801 (int array, status), 0x86236d5f and 0xfa56f65c (float fields), 0x52d669e8 (palette type), 0x23a13b31 (palette ID), 0xad7cdb56 (palette filter), 0xf5cbe065 (palette key). Group gEditorUnlockGroup.
- Trust: verification level `code`. Field names on cSpaceInventory are placeholders (mField6d74, mField6d78). The decompiled code has a second class name in the TSV. Not tested in game. Review note: Checked LoadConfiguration: reads status int array (0x33265801) and palette keys. Field names are placeholders, as stated. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCollectableItems::LoadConfiguration | 0x00599040 | 0x00599040 | exact | src/game/SPEditors/SPCollectableItems.cpp:2055 |
| SP::cSpaceInventory::FUN_00599440 (calls LoadConfiguration) | 0x00599440 | 0x00599440 | exact | src/game/SPEditors/SPCollectableItems.cpp:2163 |

**Space tool stats (damage, range, projectile, ammo)**

- What the game does: Space tool data getters read fixed fields: projectile motion (int, +0x188), damage area (float, +0x1ac), max damage (float, +0x1b8), min range (float, +0x1c8), damage radius (float, +0x1d0), and UsesAmmo reads bit 0x20 of a flags word at +0x174 on the tool instance.
- What a mod could do: Change a weapon's damage or radius from a mod by hooking the getter; read whether a tool uses ammo.
- Luau API it suggests: `tool.maxDamage(); ribosome.hook('space.tool.damage', fn(default) return v end)`
- Value / difficulty: medium / medium. Access: read-field, hook, write-field.
- Data involved: Field offsets as listed; UsesAmmo bit 0x20 of the word at +0x174.
- Trust: verification level `code`. Read from source only; not tested in game. Offsets are for this build. The meaning of projectile motion values is not traced. Review note: Checked: getters return fields at fixed offsets (0x188, 0x1ac, 0x1b8). The struct declarations are pad-and-field stubs, so the offsets come only from the function bodies and are build-specific. Spore weapons are also set through property files. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceToolData::GetProjectileMotion | 0x0104bd90 | 0x0104bda0 | exact | src/game/SPGonzago/SmallFunctions.cpp:4349 |
| SP::cSPSpaceToolData::GetDamageArea | 0x0104bdb0 | 0x0104bdc0 | exact | src/game/SPGonzago/SmallFunctions.cpp:4355 |
| SP::cSPSpaceToolData::GetMaxDamage | 0x0104bdc0 | 0x0104bdd0 | exact | src/game/SPGonzago/SmallFunctions.cpp:4361 |
| SP::cSPSpaceToolData::GetMinRange | 0x0104be20 | 0x0104be30 | exact | src/game/SPGonzago/MoreSmallFunctions.cpp:2620 |
| SP::cSPSpaceToolData::GetDamageRadius | 0x0104be40 | 0x0104be50 | exact | src/game/SPGonzago/SmallFunctions.cpp:4367 |
| SP::cSPSpaceToolData::UsesAmmo | 0x0104cbc0 | 0x0104cbd0 | exact | src/game/SPGonzago/SmallFunctions.cpp:4461 |

**Unlock card panel tied to missions**

- What the game does: cUnlockPanel::FUN_00e49a40 binds an unlock card to a mission (possibly none), creates its layout, abilities and animator, and registers for message 0x00f62def. When it gets that message with event 0x5c770db7 it refreshes. FUN_00e49d80 is the handler.
- What a mod could do: Show a custom unlock card when a mission completes, by using the same message.
- Luau API it suggests: `ribosome.on('unlock.shown', fn(mission))`
- Value / difficulty: medium / medium. Access: message, event, call.
- Data involved: Message 0x00f62def, event 0x5c770db7; layout key 0x2d2eb184, 0x0510a95b, 0x40464100; window IDs 0x9554487e etc.
- Trust: verification level `unchecked`. Message meaning inferred from handler code. Not tested in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cUnlockPanel::FUN_00e49a40 (bind unlock mission) | 0x00e49a40 | 0x00e49a40 | exact | src/game/SPGonzago/_at_00e40000.cpp:4085 |
| cUnlockPanel::FUN_00e49d80 (message handler) | 0x00e49d80 | 0x00e49d80 | exact | src/game/SPGonzago/_at_00e40000.cpp:4137 |

**Space achievements awarded on space-game events**

- What the game does: AwardSpaceAchievements is a standalone function called when the space game ends or changes state. It awards achievements for space play. The body was not traced in detail beyond its existence.
- What a mod could do: Hook the award point to grant custom achievements or change what counts.
- Luau API it suggests: `ribosome.on('achievement.space_award', fn())`
- Value / difficulty: low / easy. Access: hook.
- Trust: verification level `unchecked`. Body not traced; only the call point is known. Not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| AwardSpaceAchievements | 0x00fdbf90 | 0x00fdbf80 | equivalent | src/game/SPGonzago/SPAppModeSpace.cpp:4729 |

**Badge list and planet context checks**

- What the game does: FUN_00fe3b90 walks the badge tree of the star manager and collects each badge entry into a list. FUN_00fe3b30 checks whether a planet is the one in context: it returns true in universe context 2, the active planet's owner match in context 0, and the system id match in context 1. FUN_00fe3b10 checks the planet against the active planet in context 0.
- What a mod could do: Read the list of earned badges, or check whether a planet is the one being viewed.
- Luau API it suggests: `game.badges.list() -> {id}`
- Value / difficulty: medium / easy. Access: call.
- Data involved: StarManager GetBadgeTree; cBadgeEntry; universe contexts 0, 1, 2
- Trust: verification level `unchecked`. Universe context numbering is inferred from switch values. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00fe3b90 (collect badges) | 0x00fe3b90 | 0x00fe3b80 | exact | src/game/SPGonzago/_at_00fe0000.cpp:791 |
| FUN_00fe3b30 (planet in context) | 0x00fe3b30 | 0x00fe3b20 | exact | src/game/SPGonzago/_at_00fe0000.cpp:767 |
| FUN_00fe3b10 (planet is active) | 0x00fe3b10 | 0x00fe3b00 | exact | src/game/SPGonzago/_at_00fe0000.cpp:756 |

**Badge notification and replacement**

- What the game does: cSPUIBadges::DoMessage (FUN_01063a10) looks up the badge state for a noun in the Space game's badge manager. If the state is 2 and a replacement exists, it shows the replacement badge. Then it plays a badge sound through the system audio.
- What a mod could do: Read a badge state for a noun; trigger a badge display; add a sound for a badge; detect a badge being shown.
- Luau API it suggests: `badges.state(noun) ; ribosome.on('badge.shown', fn)`
- Value / difficulty: medium / medium. Access: read-field, call, event.
- Data involved: Badge state values: 2 = replacement applies. Sound IDs 0x3475365 (audio). Badge manager reached via the Space game's cGameData at the badge slot.
- Trust: verification level `unchecked`. Badge state meaning beyond 2 is not confirmed. Other DoMessage variants (FUN_01063dc0, FUN_01063f70) not read. Not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUIBadges::DoMessage | 0x01063a10 | 0x01063a20 | exact | src/game/SPGonzago/SPUIBadges.cpp:82 |
| SP::cSPUIBadges::AddBadges | 0x01063740 | 0x01063750 | exact | match/slices/s01062ce0/s01062ce0.cpp |
| SP::cSPUIBadges::AsInterface | 0x01062ef0 | 0x01062f00 | exact | match/synth/cast_secondary_base_ids.cpp |

**Delete-cargo command with confirmation**

- What the game does: CmdDeleteCargo is a small state machine. The first state finds the selected item in a window and checks a condition. The second state removes the item through a window call and hides the confirm window. Run steps the states.
- What a mod could do: React to cargo deletion, or cancel it, by hooking the command.
- Luau API it suggests: `ribosome.on('cargo.deleted', fn)`
- Value / difficulty: low / medium. Access: hook, call, event.
- Data involved: Window 0xb2001000 (confirm); condition key 0x15b9268; callback key 0x5107b1a.
- Trust: verification level `unchecked`. Condition function FUN_00809db0 is unnamed. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCommandDeleteCargoButtonState::OnState1 | 0x01066480 | 0x01066490 | equivalent | src/game/SPGonzago/SPUISpace.cpp:6791 |
| SP::cCommandDeleteCargoButtonState::OnState2 | 0x01066520 | 0x01066530 | exact | src/game/SPGonzago/SPUISpace.cpp:6810 |
| SP::cCommandDeleteCargoButtonState::Run | 0x01066570 | 0x01066580 | exact | src/game/SPGonzago/SPUISpace.cpp:6822 |

**Charges and random pick for discoverable tools**

- What the game does: GetChargesForDiscoverableTool gives a random charge count between two properties (IDs 0x2e06e31 and 0x2e06e36 in the 0x30608f0b group), defaulting to 1 when unset. GetRandomDiscoverableTool walks a list of candidate tools from a property group (0x59252ee9), checks each one against the player's inventory, and picks one by weight. The weight array in the decompile looks like a stub, so the random pick is only partly understood.
- What a mod could do: Change how many charges a found tool has; change which tools can be found on a scan or drop; add a new discoverable tool to the candidate list.
- Luau API it suggests: `game.tools.discoverable()`
- Value / difficulty: medium / medium. Access: tuning, call.
- Data involved: Property group 0x30608f0b (tool property lists); charge range keys 0x2e06e31 and 0x2e06e36; candidate list keys 0x59252ee9 and 0x2e06ece.
- Trust: verification level `code`. GetRandomDiscoverableTool weights look zeroed in the decompile, so the real selection logic is not confirmed. Not tested in game. Review note: Read GetChargesForDiscoverableTool: random in [min, max) via RandomUint32Uniform(max-min)+min when both are non-zero, else 1. Random pick function not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPToolManager::GetChargesForDiscoverableTool | 0x0104e470 | 0x0104e480 | exact | src/game/SPGonzago/SPToolManager.cpp:2260 |
| SP::cSPToolManager::GetRandomDiscoverableTool | 0x010513a0 | 0x010513b0 | complete-not-exact | src/game/SPGonzago/SPToolManager.cpp:3628 |

**Drop cargo and the repair tool**

- What the game does: cSPDropCargoToolStrategy::StartTool (equivalent) and StopTool (exact) handle dropping cargo. cSPRepairToolStrategy::DoToolAction (partial, batch row) and the global tool-use path handle the repair tool. GetOutOfUFO tool and its CanUseTool and ActivateTool exit the UFO to walk on the ground.
- What a mod could do: Change what drop-cargo does; add a rule for leaving the UFO.
- Luau API it suggests: `ribosome.on('ufo.exit', fn)`
- Value / difficulty: low / medium. Access: call, hook.
- Trust: verification level `unchecked`. Drop-cargo and repair bodies are partial in the batch. Not tested. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPDropCargoToolStrategy::StartTool | 0x0105aa50 | 0x0105aa10 | equivalent | - |
| SP::cSPDropCargoToolStrategy::StopTool | 0x01053ff0 | 0x01053fa0 | exact | match/slices/s01053ff0/s01053ff0.cpp |
| SP::cSPRepairToolStrategy::DoToolAction | 0x01058950 | 0x01058920 | complete-not-exact | - |
| SP::cSPGetOutOfUFOToolStrategy::ActivateTool | 0x010540d0 | 0x01054080 | exact | src/game/SPGonzago/SPToolStrategies.cpp:3271 |
| SP::cSPGetOutOfUFOToolStrategy::CanUseToolAtLocation | 0x010540b0 | 0x01054060 | exact | src/game/SPGonzago/SPToolStrategies.cpp:3260 |

**Check whether a space inventory item is available on the current planet**

- What the game does: IsAvailableInCurrentPlanet looks at the current planet's list (at offsets 0xbc to 0xc0) and returns true if this inventory item's id is in it.
- What a mod could do: Check if a ship part, item or resource can be used or bought on the planet the player is on, for gating scripted missions or unlocks.
- Luau API it suggests: `game.inventory.availableHere(itemId)`
- Value / difficulty: medium / easy. Access: call.
- Data involved: planet list offsets 0xbc and 0xc0; item id from GetItemID()
- Trust: verification level `name-only`. The list is read as a sorted or searched list of ids; the owner of that list is not named. Not tried in the game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| S::IsAvailableInCurrentPlanet | 0x00b8fb70 | 0x00b8fcc0 | exact | src/game/SPGonzago/_at_00b80000.cpp:1674 |

**Player inventory: stacks, caps, cargo slots and tools**

- What the game does: AddItem adds an item to the inventory. If a matching item exists, it stacks the count, capped by a max per item (mMaxItemCountPerItem, -1 means no cap). Unique items refuse duplicates. Tools (type 2) add their tool count instead. Cargo item types (0, 1, 4, 5, 6) need a free cargo slot. TakeFromInventory removes a count from a tool or item by index. AddCargoSlot grows the number of cargo slots.
- What a mod could do: Change stack caps, grant cargo slots, add or remove items and tool counts, or react when inventory changes.
- Luau API it suggests: `ribosome.space.inventory.add(id, n); ribosome.space.inventory.addCargoSlot(); ribosome.space.inventory.maxPerItem(99)`
- Value / difficulty: high / easy. Access: read-field, write-field, call, event.
- Data involved: Item types 0, 1, 2, 4, 5, 6 (cargo and tools). Tool cast type ID 0x707459f0. Cap field mMaxItemCountPerItem.
- Trust: verification level `code`. Type meanings are inferred from the branches. Not tried in game. Review note: Read AddItem at 00c88060: stacking by key and type, mMaxItemCountPerItem cap, unique refusal, tool branch (type 2) all match. Item-type meanings are inferred. Function dev names (AddToInventory) differ from the source name AddItem; use the address.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceInventory::AddToInventory | 0x00c88060 | 0x00c881f0 | equivalent | src/game/SPGonzago/SPSpaceInventory.cpp:1240 |
| SP::cSPSpaceInventory::TakeFromInventory | 0x00c87df0 | 0x00c87f80 | equivalent | src/game/SPGonzago/SPSpaceInventory.cpp:1219 |
| SP::cSPSpaceInventory::AddCargoSlot | 0x00c88310 | 0x00c884a0 | exact | src/game/SPGonzago/SPSpaceInventory.cpp:1318 |
| SP::cSPSpaceInventory::CreateCargoItem | 0x00c878d0 | 0x00c87a60 | equivalent | src/game/SPGonzago/SPSpaceInventory.cpp:1099 |
| SP::cSPSpaceInventory::cSPSpaceInventory | 0x00c87b20 | 0x00c87cb0 | exact | src/game/SPGonzago/SPSpaceInventory.cpp:1154 |
| SP::cSPSpaceInventoryItem::SetPropertyList | 0x00c877f0 | 0x00c87980 | exact | src/game/SPGonzago/SPSpaceInventory.cpp:1071 |
| SP::cSPSpaceInventoryItem::Clone | 0x00c87880 | 0x00c87a10 | exact | src/game/SPGonzago/SPSpaceInventory.cpp:1090 |

**cSpaceInventory state toggles**

- What the game does: FUN_00599530 and FUN_00599560 set a flag through FUN_00828020 (1 or 0) and then call a virtual method on the held object with (1, 1) or (1, 0).
- What a mod could do: Little. The purpose is unclear from this code alone.
- Luau API it suggests: `(not recommended until the purpose is known)`
- Value / difficulty: low / hard. Access: call.
- Data involved: Virtual slot 0x7c. Helper FUN_00828020.
- Trust: verification level `name-only`. Names are placeholders and the meaning is unknown. Not tested in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSpaceInventory::FUN_00599530 | 0x00599530 | 0x00599530 | exact | src/game/SPEditors/_at_00599040.cpp:236 |
| cSpaceInventory::FUN_00599560 | 0x00599560 | 0x00599560 | exact | src/game/SPEditors/_at_00599040.cpp:247 |

**Inventory and item serialization**

- What the game does: cSPSpaceInventory::Write and Read save the item list, and each item writes its own fields (cSPSpaceInventoryItem::Write and Read). GetFieldValues packs the field values for the inventory.
- What a mod could do: Add custom fields to inventory save data, or read an inventory from a save file.
- Luau API it suggests: `save.read('inventory')`
- Value / difficulty: low / medium. Access: read-field.
- Trust: verification level `name-only`. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceInventory::Write | 0x00c874f0 | 0x00c87680 | exact | src/game/SPGonzago/SPSpaceInventory.cpp:1004 |
| SP::cSPSpaceInventory::Read | 0x00c883d0 | 0x00c88560 | exact | src/game/SPGonzago/SPSpaceInventory.cpp:1351 |
| SP::cSPSpaceInventoryItem::Write | 0x00c87580 | 0x00c87710 | exact | src/game/SPGonzago/SPSpaceInventory.cpp:1020 |
| SP::cSPSpaceInventoryItem::Read | 0x00c879a0 | 0x00c87b30 | equivalent | src/game/SPGonzago/SPSpaceInventory.cpp:1119 |

**Mining tooltip and tool gate for minerals**

- What the game does: UpdateMiningTooltip checks a mineral object: it is only minable when the object has no flag bit 0x100, a creature mission manager exists, and the object's level is 4, and the player has either tool key 0x4ad11866 or 0x8d61d137. It sets the object's model state (minable or not) to match. UpdateLoyaltyBar builds a loyalty meter (CivConversionBar) that shows the object's loyalty value (key 0x403df5f) when visible.
- What a mod could do: Change what tools a mineral needs, or change the level that counts as minable. Read a mineral's loyalty for a UI.
- Luau API it suggests: `game.minerals(m).isMinable(); ribosome.on('mineral.mouseDown', fn)`
- Value / difficulty: medium / easy. Access: read-field, call, hook.
- Data involved: Object level 4; flag 0x100; tool keys 0x4ad11866 and 0x8d61d137; interactable key 0x398420d; loyalty key 0x403df5f
- Trust: verification level `name-only`. Code read only, not tested in game. The batch TSV names 00e8ec30 as cHitSphereView::HandleSimulationUpdate, but the body in the file is cMineralView::OnMouseDown, so the body name is used. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cInteractableObjectView::UpdateAttractorEffect | 0x00e8ef10 | 0x00e8eef0 | exact | src/game/SPGonzago/SPOrnamentView.cpp:771 |
| SP::cMineralView::UpdateLoyaltyBar | 0x00e8f120 | 0x00e8f100 | exact | src/game/SPGonzago/SPOrnamentView.cpp:818 |
| SP::cMineralView::cMineralView | 0x00e8efd0 | 0x00e8efb0 | exact | src/game/SPGonzago/SPOrnamentView.cpp:794 |
| SP::cHitSphereView::HandleSimulationUpdate | 0x00e8ec30 | 0x00e8ec10 | equivalent | src/game/SPGonzago/SPOrnamentView.cpp:737 |

**Place colony and place object tools**

- What the game does: cSPPlaceColonyToolStrategy checks CanUseTool and CanUseToolAtLocation (flagged when the terrain is blocked), and ActivateTool and DeactivateTool, then DoToolAction places a colony. cSPPlaceObjectToolStrategy does the same for ordinary objects: it checks the planet model for the position and the hover object under the cursor before placing.
- What a mod could do: Change where a colony or object can be placed; add placement rules; react when a colony is placed from the UFO.
- Luau API it suggests: `ribosome.on('colony.placing', fn) returning false to block`
- Value / difficulty: medium / medium. Access: hook, call, event.
- Data involved: Placement error string id 0xcebd3c75 (shown when the planet model refuses the position).
- Trust: verification level `name-only`. Placement rules depend on planet model calls not read here. Not tested. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlaceColonyToolStrategy::DoToolAction | 0x0105b960 | 0x0105b930 | exact | src/game/SPGonzago/SPToolStrategies.cpp:5263 |
| SP::cSPPlaceColonyToolStrategy::CanUseToolAtLocation | 0x0105b6a0 | 0x0105b670 | equivalent | src/game/SPGonzago/SPToolStrategies.cpp:5207 |
| SP::cSPPlaceColonyToolStrategy::CanUseTool | 0x01058b60 | 0x01058b30 | exact | src/game/SPGonzago/SPToolStrategies.cpp:4468 |
| SP::cSPPlaceColonyToolStrategy::ActivateTool | 0x01054110 | 0x010540c0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:3281 |
| SP::cSPPlaceObjectToolStrategy::CanUseToolAtLocation | 0x0105ba00 | 0x0105b9d0 | equivalent | src/game/SPGonzago/SPToolStrategies.cpp:5275 |
| SP::cSPPlaceObjectToolStrategy::DoToolAction | 0x0105bc70 | 0x0105bc40 | exact | src/game/SPGonzago/SPToolStrategies.cpp:5326 |
| SP::cSPPlaceObjectToolStrategy::CanUseTool | 0x01057bd0 | 0x01057ba0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:4379 |

**Posse (UFO escort group) panel and item refresh**

- What the game does: RefreshPosseItems updates the positions of posse items for noun type 3 by their node ratio, and adds posse items until the count matches the terrain field. AddPosseUIForUFO adds a UFO to the posse panel, clearing existing entries first, and sets its icon.
- What a mod could do: Read or set the size of the posse, or add a UFO to the posse display from a mod.
- Luau API it suggests: `game.posse.size(); game.posse.add(ufo)`
- Value / difficulty: medium / medium. Access: read-field, call.
- Data involved: Posse slot count field on the terrain sphere; posse item type 3; posse item class PosseItem (0x14c bytes); icon window key 0x3d99162.
- Trust: verification level `name-only`. Meaning of the terrain-sphere count field as posse size is inferred. Code reading only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::UpdatePosseUI | 0x01072680 | 0x010726b0 | exact | src/game/SPGonzago/SPUISpace.cpp:10944 |
| SP::cSPUISpace::AddPosseUIForUFO | 0x0106b500 | 0x0106b530 | exact | src/game/SPGonzago/SPUISpace.cpp:9101 |

**Rally call tool: ships, markers and per-empire sounds**

- What the game does: cSPRallyCallToolStrategy::StartTool calls the base tool start, marks the tool owner and every ship of the player-listed empires with flags (3, 1), plays a sound chosen by the empire archetype (9 cases, with a separate player sound), and spawns the rally effect (0x20316487) at each rally marker that is active or belongs to a listed empire, setting its transform from g_effectPosition and g_effectRotation.
- What a mod could do: Add a sound or effect to the rally, react to a rally being called, or change which ships respond.
- Luau API it suggests: `ribosome.on('space.rallyCalled', fn) ; ribosome.on('space.toolStarted', fn)`
- Value / difficulty: medium / medium. Access: hook, event, call.
- Data involved: Noun type ids 0xcd7d10, 0xd3d420, 0xb5fa10, 0xb1e500, 0x0436f342; effect id 0x20316487; sound ids per archetype (0xa52e7c0f, 0x443798e6, 0x74ceeaf7, 0x7ea8ae64, 0x5ab8c85e, 0x30ae8cc7, 0x45bcbe0e, 0x15032a5e, 0xd11144c7, player 0x21e00685)
- Trust: verification level `name-only`. The per-archetype sound ids and the flags (3,1) are from the code; their gameplay effect is not confirmed in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPRallyCallToolStrategy::StartTool | 0x0105bfb0 | 0x0105bf80 | equivalent | src/game/SPGonzago/_at_01050000.cpp:649 |

**Crop circles and genesis device**

- What the game does: cCropCirclesToolStrategy::DoToolAction, after the default projectile path, creates a crop-circle visual effect (factory 0x3701a5c, effect key from property 0x719f6876) at the target and orients it to the planet surface. cGenesisDeviceToolStrategy::DoToolAction, after the same path, calls the planet's sim (FUN_00ff6450) at the target position, which is the genesis effect. Both only run in space mode.
- What a mod could do: Spawn a custom crop circle at a point; trigger the genesis effect from a script.
- Luau API it suggests: `game.effects.cropCircle(pos); game.genesis(pos)`
- Value / difficulty: medium / medium. Access: call.
- Data involved: Effect factory 0x3701a5c; effect key property 0x719f6876.
- Trust: verification level `name-only`. Genesis path behind FUN_00ff6450 not read. Not tested. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCropCirclesToolStrategy::DoToolAction | 0x0105bde0 | 0x0105bdb0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:5367 |
| SP::cGenesisDeviceToolStrategy::DoToolAction | 0x0105bf50 | 0x0105bf20 | exact | src/game/SPGonzago/SPToolStrategies.cpp:5397 |

**Tool UI toggle and selection by id**

- What the game does: ToggleToolUI opens or closes a tool's UI window by id. Selecting a tool by a property key uses the same path.
- What a mod could do: Open a tool UI from script.
- Luau API it suggests: `game.tools.openUI(toolId)`
- Value / difficulty: low / easy. Access: call.
- Data involved: Tool IDs as 32-bit hashes.
- Trust: verification level `name-only`. Code reading only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::ToggleToolUI | 0x0106e3e0 | 0x0106e410 | equivalent | src/game/SPGonzago/SPUISpace.cpp:9475 |
| cSPUISpace::FUN_0106e5e0 (tool UI refresh) | 0x0106e5e0 | 0x0106e610 | exact | src/game/SPGonzago/SPUISpace.cpp:9517 |

**Scan tools: species, tribe, colony, UFO, plant, building**

- What the game does: Scanning marks a species, tribe, colony, or planet as scanned and shows an event log entry (log type 0x6e000a7a, text 0x131a9f54). ScanSpecies (body; TSV dev name ScanCreature at 0x01053240) marks the planet species scanned. ScanTribe marks the planet's tribe. ScanColony marks the player UFO's colony. ScanAllSpecies marks the species. ScanBuilding (partial) scans a building on a creature's tribe planet; when a species is newly scanned, NotifyScannedCreatureSpecies is called. The scan tool DoToolAction routes to these by target type.
- What a mod could do: React when a species, tribe or colony is first scanned; mark a species as scanned; add scan rewards.
- Luau API it suggests: `ribosome.on('species.scanned', fn); game.scan.markSpecies(planet)`
- Value / difficulty: medium / medium. Access: event, write-field, call.
- Data involved: Event log type 0x6e000a7a; feedback text 0x131a9f54; scan result text from the tray text keys.
- Trust: verification level `code`. The TSV dev names for ScanCreature, ScanVehicle, ScanUFO and ScanPlant do not match their bodies (the bodies are ScanSpecies, ScanTribe, ScanColony, ScanAllSpecies), so verify by address before hooking. ScanBuilding is partial. Not tested. Review note: Read the scan functions. They really are ScanSpecies/ScanTribe/ScanColony/ScanAllSpecies (dev names ScanCreature etc. are wrong). The parameter types in the source (cPlanet, cPlanetSpecies) look like guesses: ScanColony casts the player UFO to cPlanetSpecies, so the argument semantics are unreliable. Each marks something scanned and shows an event-log entry. Value lowered until types are known.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::ScanCreature | 0x01053240 | 0x01053250 | exact | src/game/SPGonzago/SPToolStrategies.cpp:2865 |
| SP::ScanVehicle | 0x01053320 | 0x01053330 | exact | src/game/SPGonzago/SPToolStrategies.cpp:2880 |
| SP::ScanUFO | 0x010533d0 | 0x010533e0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:2895 |
| SP::ScanPlant | 0x010534c0 | 0x010534d0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:2919 |
| SP::ScanBuilding | 0x01058680 | 0x01058650 | partial | src/game/SPGonzago/SPToolStrategies.cpp:4431 |
| SP::cSPScanToolStrategy::DoToolAction | 0x0105a890 | 0x0105a850 | exact | src/game/SPGonzago/SPToolStrategies.cpp:5058 |
| SP::NotifyScannedCreatureSpecies | 0x01058460 | 0x01058430 | exact | match/slices/s01058460/s01058460.cpp |
| SP::ShowScanEventLog | 0x010531b0 | 0x010531c0 | equivalent | src/game/SPGonzago/SPToolStrategies.cpp:2842 |

**Activate and deactivate a tool**

- What the game does: ActivateTool and DeactivateTool on the tool manager start and stop the selected tool; GetToolStrategy looks up the strategy for a tool; GetPositionUnderMouse finds the world point the tool targets. Strategy ActivateTool and StopTool do the per-strategy work (for example the place-colony tool's activate and deactivate, and the get-out-of-UFO tool's activate).
- What a mod could do: Hook tool activation to block or add behaviour; read the strategy for the selected tool; find the world point a tool targets.
- Luau API it suggests: `ribosome.on('tool.activate', fn); ribosome.on('tool.deactivate', fn)`
- Value / difficulty: medium / medium. Access: hook, call, event.
- Data involved: Tool manager keys: default property ID kDefaultPropertyID (used when a tool has no property list).
- Trust: verification level `code`. Hook points are inside a strategy vtable chain; hooking by address needs the right overload. Not tested. Review note: Read ActivateTool and DeactivateTool: look up the strategy by the tool's id at +0x178 (fallback default id), then call strategy virtual slots (0x18 for activate). Matches the description. Hook returns a bool, so blocking activation is feasible. Value lowered; hooks on tool use already cover most needs.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPToolManager::ActivateTool | 0x0104fbb0 | 0x0104fbc0 | exact | src/game/SPGonzago/SPToolManager.cpp:2896 |
| SP::cSPToolManager::DeactivateTool | 0x0104fc10 | 0x0104fc20 | exact | src/game/SPGonzago/SPToolManager.cpp:2911 |
| SP::cSPToolManager::GetToolStrategy | 0x0104f850 | 0x0104f860 | exact | src/game/SPGonzago/SPToolManager.cpp:2750 |
| SP::cSPToolStrategy::StopTool | 0x01053650 | 0x01053660 | exact | src/game/SPGonzago/SPToolStrategies.cpp:2957 |
| SP::cSPToolStrategy::ActivateTool | 0x010537e0 | 0x01053790 | equivalent | src/game/SPGonzago/SPToolStrategies.cpp:2986 |
| SP::cSPToolStrategy::GetPositionUnderMouse | 0x01052f00 | 0x01052f10 | exact | match/slices/s01052f00/s01052f00.cpp |

**Tool charge bar and the space tutorial state machine**

- What the game does: ShowToolChargeBar and HideToolChargeBar toggle a charge bar. UpdateToolChargeBar clamps a value from 0.15 to 1.0 and scales a bar window. T5d20 is a state machine that steps through tutorial config flags when a config gate is set, and isStateSpecial reports whether it is in a special step. Reset clears four config flags.
- What a mod could do: Show a custom charge meter for a mod tool, or reset or skip tutorial steps by setting the config flags.
- Luau API it suggests: `game.config.set(flagId, true); game.ui.setChargeBar(value)`
- Value / difficulty: low / easy. Access: write-field, read-field, tuning.
- Data involved: Config gate 0x4ea96cb; config flags 0x43c18587, 0x1930f01e, 0xf98be0b8, 0xe43f6bbd; charge window IDs 0x341ba47 and 0x341ba3b.
- Trust: verification level `name-only`. What each config flag controls is not named. CfgMgr Set semantics not read. Code reading only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::ShowToolChargeBar | 0x01065ea0 | 0x01065eb0 | exact | src/game/SPGonzago/SPUISpace.cpp:6631 |
| SP::cSPUISpace::HideToolChargeBar | 0x01065ed0 | 0x01065ee0 | exact | src/game/SPGonzago/SPUISpace.cpp:6638 |
| SP::cSPUISpace::UpdateToolChargeBar | 0x01067aa0 | 0x01067ab0 | equivalent | src/game/SPGonzago/SPUISpace.cpp:7481 |
| T5d20::f (tutorial state step) | 0x01065d20 | 0x01065d30 | exact | src/game/SPGonzago/SPUISpace.cpp:6595 |
| T5d20::isStateSpecial | 0x01065e20 | 0x01065e30 | exact | src/game/SPGonzago/SPUISpace.cpp:6613 |
| T5d20::reset | 0x01065e40 | 0x01065e50 | exact | src/game/SPGonzago/SPUISpace.cpp:6621 |

**Tool ammo, charges and deselect after use**

- What the game does: Tool data tracks current ammo with Increment and Decrement functions. IsDeselectedAfterUse and TryDeselectAfterUse decide whether a tool drops back to none after it is used. In UseToolStart, when a tool is in the player inventory and its charge counter runs out, the tool is removed from the inventory and a message is posted to the message server (ID 0x635ae7e).
- What a mod could do: Give tools unlimited ammo; react to a tool running out; change how many uses a tool has.
- Luau API it suggests: `ribosome.on('tool.charge_used', fn); game.tool(id).ammo = 99`
- Value / difficulty: medium / medium. Access: event, message, write-field.
- Data involved: Message ID 0x635ae7e posted to SP::MessageServer() with the tool as payload; fields mMaxAmmoCount, mAmmoUsedPerShot (0x188 offset). Flags at 0x20 in property 0xf0609ed3.
- Trust: verification level `name-only`. Meaning of message 0x635ae7e is inferred from its use (a message posted with the tool as payload). The condition on the charge counter is only partly understood. Not tested. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceToolData::IncrementCurrentAmmoCount | 0x0104cbd0 | 0x0104cbe0 | exact | src/game/SPGonzago/SPToolManager.cpp:1952 |
| SP::cSPSpaceToolData::DecrementCurrentAmmoCount | 0x0104cc00 | 0x0104cc10 | exact | src/game/SPGonzago/SPToolManager.cpp:1963 |
| SP::cSPSpaceToolData::IsDeselectedAfterUse | 0x0104cc40 | 0x0104cc50 | exact | src/game/SPGonzago/SPToolManager.cpp:1970 |
| SP::cSPToolManager::TryDeselectAfterUse | 0x0104e260 | 0x0104e270 | exact | src/game/SPGonzago/SPToolManager.cpp:2184 |
| SP::cSPToolManager::UseToolStart | 0x01050070 | 0x01050080 | equivalent | src/game/SPGonzago/SPToolManager.cpp:3087 |

**Create a space tool from its ID**

- What the game does: CreateToolFromToolID looks up the tool's property list in group 0x30608f0b, builds a cSPSpaceToolData object (0x2a0 bytes), sets its key and flags, attaches the property list and reads its tuning. This is how a tool instance is made from a tool ID.
- What a mod could do: Give the player a tool by ID; create a tool instance to place on a ship or a tribe.
- Luau API it suggests: `game.tools.create(toolId)`
- Value / difficulty: high / medium. Access: call.
- Data involved: Property group 0x30608f0b; object size 0x2a0.
- Trust: verification level `code`. Adding the new tool to the inventory is a separate step not traced here. Not tested. Review note: Read CreateToolFromToolID: gets the property list from group 0x30608f0b by tool instance, allocates 0x2a0 bytes, sets key, reads charges (0xf0609ece/0xf0609ed9 style props). Matches. Useful to create tool instances from a script.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPToolManager::CreateToolFromToolID | 0x0104e340 | 0x0104e350 | exact | src/game/SPGonzago/SPToolManager.cpp:2279 |
| SP::cSPSpaceToolData::Clone | 0x0104ea40 | 0x0104ea50 | exact | src/game/SPGonzago/SPToolManager.cpp:2464 |
| SP::cSPSpaceToolData::operator= | 0x0104e810 | 0x0104e820 | exact | match/slices/s0104e810/s0104e810.cpp |

**Tool strategy class registry**

- What the game does: RegisterToolClasses registers COM factories for each tool strategy class. The registered classes are cSPAbductToolStrategy, cSPScanToolStrategy, cSPDropCargoToolStrategy, cSPPlaceColonyToolStrategy, cSPRepairToolStrategy, cSPEnergyRepairToolStrategy, cSPGetOutOfUFOToolStrategy, cSPDefaultProjectileWeapon, cSPTurretFlakWeapon, cSPDragInputProjectileToolStrategy, cSPDeepSpaceProjectileToolStrategy, cSPDefaultBeamTool, cSPDefaultAoETool, cSPRepairAOEToolStrategy, cSPArtilleryWeaponStrategy, cSPPlaceObjectToolStrategy, cSPMindEraseToolStrategy, cSPGlobalMindEraseToolStrategy, cCropCirclesToolStrategy, cGenesisDeviceToolStrategy, plus cSPSpaceInventoryItem and cSPSpaceToolData.
- What a mod could do: Make a new tool that runs an existing strategy; list what tool types exist; hook the factory to add a new strategy class.
- Luau API it suggests: `game.tools.registerStrategy(name, factory)`
- Value / difficulty: medium / hard. Access: call, hook.
- Data involved: COM class names: SP_Simulator cSPAbductToolStrategy, cSPScanToolStrategy, cGenesisDeviceToolStrategy, cCropCirclesToolStrategy, and others (see the GetClassIds and CreateInstance thunks in SPToolStrategies.cpp).
- Trust: verification level `name-only`. Adding a new strategy class needs a native class (COM factory), so the Luau side can only choose among existing classes unless a native hook is added. Not tested. Review note: Only saw 28 STATIC_REGISTRATION lines; the class names in the finding come from class declarations elsewhere in the file, not from this function. Count and exact list unconfirmed. Strategy classes cannot be added from Luau.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPToolStrategy::RegisterToolClasses | 0x01055890 | 0x01055860 | exact | src/game/SPGonzago/SPToolStrategies.cpp:3740 |
| SP::cSPToolStrategy::AsInterface | 0x010528a0 | 0x010528b0 | exact | match/synth/thiscall_cast2.cpp |

**Tool energy and use cost**

- What the game does: UseToolStart, PlayerUseToolStart and PlayerUseToolUpdate gate and run a tool. PlayerUseToolStart compares a use cost (from the strategy, based on tool field +0x1a4) with a value obtained from the player empire, and a second tool field (+0x1a8) with the player inventory's field at +0x7f4 (probably energy). If both pass, the tool starts. GetUseCost reads the cost through the tool's property list. Where the cost is subtracted was not traced.
- What a mod could do: Make a tool free or expensive; read the energy cost before use; hook a tool use to change its cost at runtime.
- Luau API it suggests: `ribosome.on('tool.use_start', fn); game.tool.useCost(id)`
- Value / difficulty: medium / medium. Access: hook, tuning, call.
- Data involved: Use cost mUseCost (0x2b24d49), energy cost mEnergyCost (0x10609edf).
- Trust: verification level `code`. Exact cost deduction path not fully traced. Not tested. Review note: Read UseToolStart, PlayerUseToolStart and PlayerUseToolUpdate. Correction: there are two limits. The use cost (strategy virtual 0x44 applied to tool field +0x1a4, or GetUseCost) is compared against a value from the player empire (FUN_00c30cb0, probably the currency), and a second field (+0x1a8) is compared against the player inventory field +0x7f4 (energy). The deduction path was not traced. GetUseCost itself calls a property-list virtual with the tool's field; it does not plainly read a cost.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceToolData::GetUseCost | 0x01050020 | 0x01050030 | exact | src/game/SPGonzago/SPToolManager.cpp:3080 |
| SP::cSPToolManager::UseToolStart | 0x01050070 | 0x01050080 | equivalent | src/game/SPGonzago/SPToolManager.cpp:3087 |
| SP::cSPToolManager::PlayerUseToolStart | 0x01050bb0 | 0x01050bc0 | equivalent | src/game/SPGonzago/SPToolManager.cpp:3429 |
| SP::cSPToolManager::UseToolUpdate | 0x010504a0 | 0x010504b0 | equivalent | src/game/SPGonzago/SPToolManager.cpp:3237 |
| SP::cSPToolManager::PlayerUseToolUpdate | 0x01051090 | 0x010510a0 | equivalent | src/game/SPGonzago/SPToolManager.cpp:3559 |

**Space tool tuning fields read from property lists**

- What the game does: cSPSpaceToolData::UpdateTuning reads a tool's properties into fields: ammo (max ammo count), use cost (integer), energy cost (integer), damage area, range, min and max damage, max scale, recharge rate, auto-fire rate, min and max range, damage radius, charge time, and the projectile speed, acceleration, turn rate, altitude limits, detonation distance, timeout and eccentricity (projectile fields), plus flags for beams and homing. Strategy class, weapon subtype, projectile type and motion, and context come from key properties.
- What a mod could do: Change any tool's range, damage, cost, recharge or ammo by editing its property list; add new tools that reuse existing strategies; read tool stats for UI.
- Luau API it suggests: `game.tool('scanner').range = 200; game.tools.get(id).useCost`
- Value / difficulty: high / medium. Access: tuning, read-field, write-field.
- Data involved: Fields (header src/game/include/SP/cSPSpaceToolData.h): mMaxAmmoCount (ATTR 0x2afc090), mUseCost (0x2b24d49), mEnergyCost (0x10609edf), mDamageArea (0x57b4eec), mRange (0x909ac99e), mMinDamage (0x3712dc0), mMaxDamage (0x51191d87), mMaxScale (0x51191d8b), mRechargeRate (0x39fb03d), mAutoFireRate (0x51191d8f), mMinRange (0x51191d96), mMaxRange (0x31192468), mDamageRadius (0x3119246d), mChargeTime (0x3119246e); flags 0xf0609ed3, 0x4163a04, 0x4163a05, 0x4163a06; strategy keys 0x51191d92, 0x23fbb0e, 0x23fbe00, 0x317c936, 0x10609ee4.
- Trust: verification level `code`. Property IDs are hashes; the header gives the field names. Values are re-read when tuning reloads. Not tested in game. Review note: Read UpdateTuning. Property reads match (ammo, use cost, damage, range, recharge, speed, turn rate, effect ids, reward counts and more). Correction: use cost AND energy cost are read with ReadInt, so they are ints, not floats. Field offsets in the header were not relied on.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceToolData::UpdateTuning | 0x0104cf20 | 0x0104cf30 | equivalent | src/game/SPGonzago/SPToolManager.cpp:2042 |
| SP::cSPSpaceToolData::GetRechargeRateMS | 0x0104bde0 | 0x0104bdf0 | exact | src/game/SPGonzago/SPToolManager.cpp:1630 |
| SP::cSPSpaceToolData::GetMaxRange | 0x0104be30 | 0x0104be40 | exact | src/game/SPGonzago/SPToolManager.cpp:1646 |
| SP::cSPSpaceToolData::cSPSpaceToolData | 0x0104c570 | 0x0104c580 | complete-not-exact | src/game/SPGonzago/SPToolManager.cpp:1755 |

**Tool unlock conditions and tool selling**

- What the game does: AreBasicToolConditionsMet checks the conditions for basic tools (the ones the player gets early in space). ConsiderSellingTool (partly recovered) decides whether an NPC will sell a tool to the player. UpdateTuning on an inventory item refreshes its values from tuning.
- What a mod could do: Change when a tool becomes available, or give a tool directly on an event.
- Luau API it suggests: `ribosome.space.unlockTool('interplanetarydrive')`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Data involved: Tool items are inventory type 2 with a tool-data cast (type ID 0x707459f0).
- Trust: verification level `name-only`. ConsiderSellingTool is partial and the unlock conditions were not fully read. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceTrading::AreBasicToolConditionsMet | 0x0103b8d0 | 0x0103b8e0 | exact | src/game/SPGonzago/SPSpaceTrading.cpp:3227 |
| SP::cSPSpaceTrading::ConsiderSellingTool | 0x0103dee0 | 0x0103def0 | partial | src/game/SPGonzago/SPSpaceTrading.cpp:4067 |
| SP::cSPSpaceInventoryItem::UpdateTuning | 0x0104c120 | 0x0104c130 | exact | src/game/SPGonzago/SPSpaceInventory.cpp:1370 |

**Tooltip for a creature or species in the space view**

- What the game does: ShowCreatureTooltip looks up the species profile for a key and, if found, sets a tooltip with the profile's image. SetToolTipForItem sets tooltips for tool items.
- What a mod could do: Add custom tooltips for species or tools in the space view.
- Luau API it suggests: `game.ui.tooltip(target, text)`
- Value / difficulty: low / easy. Access: call.
- Data involved: Species image field 0x51c; tooltip key 0x2f7d0004.
- Trust: verification level `name-only`. SetToolTipForItem is complete but not exact. Code reading only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::ShowCreatureTooltip | 0x01067e70 | 0x01067e80 | exact | src/game/SPGonzago/SPUISpace.cpp:7595 |
| SP::cSPUISpace::SetToolTipForItem | 0x0106e720 | 0x0106e750 | complete-not-exact | src/game/SPGonzago/SPUISpace.cpp:9582 |

**Unlock parts tied to a player**

- What the game does: UnlockAssociatedParts is a listed function in the player code that unlocks parts linked to the player. It was recovered with complete-not-exact status and no source line.
- What a mod could do: Unlock parts for the player from script.
- Luau API it suggests: `game.player.unlockParts()`
- Value / difficulty: low / medium. Access: call, write-field.
- Trust: verification level `name-only`. No source line available; behaviour not read. Not tried in the game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPlayer::UnlockAssociatedParts | 0x00c7a1f0 | 0x00c7a390 | complete-not-exact | - |

### Raids, galaxy events, NPC UFOs and AI

Random galaxy events (raids, disasters, artifacts, collapses), the NPC UFOs that carry them out, ambushes, and the AI that steers them. (23 capabilities.)

**UFO attribute table**

- What the game does: InitUFOAttributes builds a five-entry attribute table for the UFO: mUFOType (0x648cfb0), mPosition (0x648cfb6), mHealth (0x648cfba, offset 0x14), mMaxHealth (0x648cfbe, offset 0x18), and mBomberIndex (0x648cfc2, offset 0x1c).
- What a mod could do: Read or set the UFO health, position or type, or tell which bomber the UFO is.
- Luau API it suggests: `game.ufo.health() ; game.ufo.setHealth(n)`
- Value / difficulty: medium / medium. Access: read-field, write-field.
- Data involved: Attribute hashes listed above; table s_ufoAttrs
- Trust: verification level `code`. Address is not in the batch TSV; from source comment. Not tested in game. Review note: Checked: InitUFOAttributes builds Attribute entries (mUFOType 0x648cfb0, mPosition 0x648cfb6). Address 0x01347610 is the data-init, not in the TSV.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| InitUFOAttributes | 0x01347610 | 0x01347610 | exact | src/game/SPGonzago/_at_01340000.cpp:79 |

**Grob shock state and Grob war or tease raids**

- What the game does: StartGrobShock starts a Grob shock; UpdateGrobShock advances it and selects the next shock from sorted shock data. Grob war attacks (Init, TryCreateMission) and Grob tease raids (TryCreateMission) are the attack events it can produce. The shock data is kept in a sorted vector ordered by a comparison.
- What a mod could do: Start a Grob shock from a script to test a scene; read the current shock; add a Grob event.
- Luau API it suggests: `game.grob.startShock(); ribosome.on('grob.shock', fn)`
- Value / difficulty: medium / medium. Access: call, hook, write-field.
- Data involved: tGrobShockData records (sorted by a comparison); probability helper converts elapsed time into a chance.
- Trust: verification level `code`. Source only. The partial TryCreateMission functions may hide some branches. Not tested in game. Review note: Checked StartGrobShock start: builds shock data keyed on the empire; matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSimulatorUniverse::StartGrobShock | 0x010151a0 | 0x01015040 | exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:2281 |
| SP::cSimulatorUniverse::UpdateGrobShock | 0x01014a00 | 0x010148a0 | equivalent | src/game/SPGonzago/SPSimulatorUniverse.cpp:2149 |
| SP::GrobWarAttackEvent::Init | 0x0100e150 | 0x0100dff0 | equivalent | src/game/SPGonzago/SPSimulatorUniverse.cpp:1039 |
| SP::GrobWarAttackEvent::TryCreateMission | 0x01014220 | 0x010140c0 | partial | src/game/SPGonzago/SPSimulatorUniverse.cpp:1971 |
| SP::GrobTeaseRaidEvent::TryCreateMission | 0x010143d0 | 0x01014270 | partial | src/game/SPGonzago/SPSimulatorUniverse.cpp:2033 |
| `anonymous namespace'::sProbabilityFromElapsedTime | 0x0100d500 | 0x0100d3a0 | exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:838 |

**Artifact events: create an artifact somewhere in the galaxy**

- What the game does: CreateArtifact::Start creates an artifact, and ArtifactEvent gates the event with its frequency and a mission step.
- What a mod could do: Place a custom artifact on a star or planet; hook the artifact creation.
- Luau API it suggests: `game.galaxy.createArtifact(target)`
- Value / difficulty: medium / medium. Access: call, hook.
- Trust: verification level `code`. Source only. Two copies of CreateArtifact::Start are listed; the second is complete-not-exact. Review note: Checked: 0x01010720 is a thin wrapper calling Start(a).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CreateArtifact::Start | 0x01010720 | 0x010105c0 | exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:1396 |
| SP::CreateArtifact::Start | 0x0100f7c0 | 0x0100f660 | complete-not-exact | - |

**Biosphere collapse on a planet, with the planet list it picks from**

- What the game does: BiosphereCollapseEvent::TryCreateMission builds a collapse mission for a planet, and BiosphereCollapse::Start runs it. GetSortedBioSpherePlanetList supplies the candidate planets sorted by a comparison.
- What a mod could do: Force a biosphere collapse on a chosen planet to test a mission; exclude planets from collapse.
- Luau API it suggests: `game.galaxy.forceBiosphereCollapse(planet); ribosome.on('biosphere.collapse', fn)`
- Value / difficulty: medium / medium. Access: call, hook.
- Data involved: Sorted bio-sphere planet list; shares the frequency tuning ids.
- Trust: verification level `code`. TryCreateMission as read does not pick from the sorted planet list: it calls GetPlayerHomePlanet(param) and creates the mission on that. The sorted list is used elsewhere. Source only; not tested in game. Review note: Checked TryCreateMission: it targets the player home planet, not a list pick. Caveat corrected.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::BiosphereCollapseEvent::TryCreateMission | 0x0100e690 | 0x0100e530 | exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:1146 |
| SP::BiosphereCollapse::Start | 0x01014870 | 0x01014710 | equivalent | src/game/SPGonzago/SPSimulatorUniverse.cpp:2144 |
| SP::BiosphereCollapseEvent::GetEventFrequency | 0x0100f930 | 0x0100f7d0 | equivalent | - |

**Happiness disasters and generic disasters, and where they can hit**

- What the game does: HappinessDisasterEvent::GetEventFrequency picks a random player planet, skips uncolonised ones, reads tuning property 0x4f3b63e (cooldown seconds) and turns elapsed time into a probability. TryCreateMission builds the disaster mission. The function the finding calls PlanetCanHandleDisaster (0x0100fb00) is called HasVisibleAvatar in the slice source: it returns false for non-planets, planets with no owning empire, a player planet colonised recently (cooldown m118) and other player-controlled empires. HappinessDisaster::Start runs the disaster. GenericDisaster follows the same pattern.
- What a mod could do: Make a disaster fire on a custom condition; exempt a planet from disasters; add a new disaster type on the same pipeline.
- Luau API it suggests: `ribosome.hook('disaster.start', fn); game.galaxy.planetCanHandleDisaster(planet)`
- Value / difficulty: medium / medium. Access: call, hook, tuning.
- Data involved: Happiness tuning property 0x4f3b63e (cooldown, seconds). The 0x31e94b7/0x31e94b8 ids belong to WarAttackEvent, not this event.
- Trust: verification level `code`. Source only; not run in game. Review note: Corrected from the slice source: the happiness event reads 0x4f3b63e, not 0x31e94b7/8; 0x0100fb00 body is HasVisibleAvatar (the decide-who-can-be-hit check), not a disaster-exemption rule as named. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::HappinessDisasterEvent::GetEventFrequency | 0x0100fbc0 | 0x0100fa60 | complete-not-exact | - |
| SP::HappinessDisasterEvent::TryCreateMission | 0x0100fdb0 | 0x0100fc50 | exact | match/slices/s0100f3e0/s0100f3e0.cpp |
| SP::cSimulatorUniverse::PlanetCanHandleDisaster | 0x0100fb00 | 0x0100f9a0 | exact | match/slices/s0100f3e0/s0100f3e0.cpp |
| SP::HappinessDisaster::Start | 0x01012b50 | 0x010129f0 | equivalent | - |
| SP::GenericDisaster::TryCreateMission | 0x01010650 | 0x010104f0 | exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:1392 |

**Raid events: war raids, pirate raids, plunder and ally raids**

- What the game does: Each raid type has a frequency function (how often it may fire, from property tuning and a time since the last raid), a TryCreateMission step that builds the raid mission, and a Start step. WarRaid::Start, PirateRaidPlunder::Start and CreateNewRaidPlunder run the raid. RemoveRaid cancels a pending raid for a pair of empires.
- What a mod could do: Add a custom raid type that reuses the frequency gate; change raid frequency through tuning; cancel a raid from a script.
- Luau API it suggests: `game.galaxy.raids.remove(id); ribosome.hook('raid.start', fn); game.galaxy.raidTuning(kind)`
- Value / difficulty: high / medium. Access: tuning, call, hook.
- Data involved: WarAttackEvent frequency reads 0x31e94b7 and 0x31e94b8 (src SPSimulatorUniverse.cpp:1018-1027). PirateRaidPlunder frequency reads 0x397a073 (cooldown seconds) and 0x397a072 (rate), scaled by the terrain-sphere radius 0xc42edf05 and divided by the player's planets plus trade routes (slice s0100f3e0). The universe tuning list is at universe+0x10, universe pointer global 0x016dc798.
- Trust: verification level `code`. Source only. The frequency code is partly partial; the exact property meaning for 0x31e94b8 is a guess from its use. Not tested in game. Review note: Checked frequency code: the raid types use different property ids, so 'shared 0x31e94b7/8' was wrong. Corrected the data field.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::WarRaid::Start | 0x01012450 | 0x010122f0 | exact | match/slices/s01012450/s01012450.cpp |
| SP::PirateRaidPlunder::Start | 0x01014540 | 0x010143e0 | partial | src/game/SPGonzago/SPSimulatorUniverse.cpp:2083 |
| SP::cSimulatorUniverse::CreateNewRaidPlunder | 0x01012aa0 | 0x01012940 | exact | match/slices/s01012aa0/s01012aa0_lift.cpp |
| SP::cSimulatorUniverse::RemoveRaid | 0x0100e780 | 0x0100e620 | exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:1190 |
| SP::PirateRaidAllyEvent::TryCreateMission | 0x0100e3c0 | 0x0100e260 | exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:1090 |
| SP::PirateRaidEvent::GetEventFrequency | 0x0100f1e0 | 0x0100f080 | equivalent | src/game/SPGonzago/SPSimulatorUniverse.cpp:1359 |
| SP::WarAttackEvent::GetEventFrequency | 0x0100dfb0 | 0x0100de50 | partial | src/game/SPGonzago/SPSimulatorUniverse.cpp:1006 |

**Event frequency and probability tuning by property ID**

- What the game does: Every galaxy event (raids, disasters, artifacts, collapses) asks a frequency function how likely it is to fire. The function reads a frequency property and a cooldown from the universe's property list, combines them with a rate from the player's terrain sphere, and converts the elapsed time into a probability with an exponential. ProbabilityFromRatio turns a value and a maximum into a probability.
- What a mod could do: Tune how often raids and disasters happen by changing the property values; a mod can read the same values to show the chance.
- Luau API it suggests: `game.galaxy.tuning.get(id) / set(id, value) for the listed IDs`
- Value / difficulty: high / easy. Access: tuning, read-field.
- Data involved: Per-event ids: war attack 0x31e94b7/0x31e94b8; pirate plunder 0x397a072/0x397a073; happiness disaster 0x4f3b63e. Universe tuning property list is at offset +0x10 of the universe object (global 0x016dc798). ProbabilityFromRatio(value,max) = 1 - exp(value/max * half-log constant). Player rate uses 0xc42edf05.
- Trust: verification level `code`. Source only. Several IDs were listed but their meanings were only inferred from the code that reads them. Not tested in game. Review note: Checked ProbabilityFromRatio and several GetEventFrequency bodies. Property ids differ per event, so the finding's 'every event shares these' was corrected. The tuning-list pointer offset is from the function bodies.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::sProbabilityFromElapsedTime | 0x0100d500 | 0x0100d3a0 | exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:838 |
| SP::cSimulatorUniverse::Write | 0x0100d560 | 0x0100d400 | partial | src/game/SPGonzago/SPSimulatorUniverse.cpp:850 |
| `anonymous namespace'::GetPlayerBuildingCount | 0x0100dae0 | 0x0100d980 | exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:948 |

**UFO raid attribute table**

- What the game does: InitUFOAttributes builds the attribute table for raid and UFO data: field offsets and name hashes used for serialization.
- What a mod could do: Know the raid data layout for save inspection or for writing a raid's fields.
- Luau API it suggests: ``
- Value / difficulty: low / easy. Access: read-field.
- Data involved: Attribute table in the raid module
- Trust: verification level `unchecked`. Code read only, not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E420 | 0x01347b70 | 0x01347b70 | exact | src/game/SPGonzago/SPMissionRaid.cpp:2904 |

**Raid message handlers**

- What the game does: RaidHandler::HandleMessage_F50 and HandleMessage_020 take game messages and route them into raid state.
- What a mod could do: Listen for raid-related game messages without touching the raid code.
- Luau API it suggests: `ribosome.listen(messageId, fn)`
- Value / difficulty: low / medium. Access: message.
- Data involved: Message ids are the first argument, not named in this batch
- Trust: verification level `unchecked`. Code read only, not tested in game. Message ids were not traced to their senders. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| RaidHandler::HandleMessage_F50 | 0x00c5df50 | 0x00c5e100 | exact | src/game/SPGonzago/SPMissionRaid.cpp:2829 |
| RaidHandler::HandleMessage_020 | 0x00c5e020 | 0x00c5e1d0 | equivalent | src/game/SPGonzago/SPMissionRaid.cpp:2853 |

**Plunder removes flagged artifacts from the target planet**

- What the game does: cSPRaidPlunderEvent::BackgroundUpdate runs for a raid on a planet. Unless FUN_00fe3b10 returns true for the planet, it walks the planet's artifact list from the end and removes each entry that has flag bit 8 set and a type byte of 4, using RemoveArtifact_00c71160.
- What a mod could do: Decide which artifacts a plunder raid takes, or protect a planet's artifacts from raids by changing the flag.
- Luau API it suggests: `game.raids.plunder(planet).artifacts()`
- Value / difficulty: medium / medium. Access: write-field, call.
- Data involved: Artifact entry stride 0x2c; flag byte offset 0x28 (bit 0x8); type byte offset 0x12 (value 4)
- Trust: verification level `unchecked`. Code read only, not tested in game. The meaning of the flag bit and the type 4 is inferred from the code shape. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPRaidPlunderEvent::BackgroundUpdate | 0x00c5b550 | 0x00c5b6f0 | exact | src/game/SPGonzago/SPMissionRaid.cpp:1592 |

**Raid completion and failure events**

- What the game does: cSPRaidEvent::OnComplete and OnFail run when a raid ends (FUN_00c5b9c0, FUN_00c5bab0). They read a flag from mission properties (0x39787b3) and update the result. Init reads a flag property (0x39787b4) and sets the reward time to 1000000.
- What a mod could do: React to a raid succeeding or failing, or change the reward timer.
- Luau API it suggests: `ribosome.on('raid.completed', fn); ribosome.on('raid.failed', fn)`
- Value / difficulty: high / easy. Access: event, hook, tuning.
- Data involved: Property keys 0x39787b3 and 0x39787b4; reward time 1000000 (default)
- Trust: verification level `code`. Code read only, not tested in game. The reward-time unit is not named in the source. Review note: Checked OnComplete: reads mission property 0x39787b3 as float (type 0xd); rest matches. Reward-time unit unknown.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPRaidEvent::OnComplete | 0x00c5b9c0 | 0x00c5bb60 | exact | src/game/SPGonzago/SPMissionRaid.cpp:1747 |
| SP::cSPRaidEvent::OnFail | 0x00c5bab0 | 0x00c5bc50 | exact | src/game/SPGonzago/SPMissionRaid.cpp:1782 |
| SP::cSPRaidEvent::Init | 0x00c5b600 | 0x00c5b7a0 | exact | src/game/SPGonzago/SPMissionRaid.cpp:1616 |
| cSPRaidEvent::Shutdown | 0x00c5b660 | 0x00c5b800 | exact | src/game/SPGonzago/SPMissionRaid.cpp:1644 |

**Raid distance check against warp speed**

- What the game does: CheckDistanceCondition and Update compute the distance between the attacker's home cities and the target empire's cities, scale it by the UFO kinesthetics warp speed and the galaxy warp multiplier, and cap it at 10000. CheckDistanceCondition then compares that against a budget field (mTargetId) and returns whether the raid can reach. Update uses a threshold from a float property (key 0x3a38abe) and a scaled version of it.
- What a mod could do: Decide whether a raid can launch by distance, change warp speed or the cap through tuning, or show travel time for a raid.
- Luau API it suggests: `game.raids.canReach(missionId)`
- Value / difficulty: medium / medium. Access: tuning, read-field.
- Data involved: Cap 10000.0f; threshold default 10.0f; property key 0x3a38abe (float threshold); kinesthetics tuning GetKinestheticsTuning (mWarpSpeed), GetGalaxyWarpMultiplier(1, 4)
- Trust: verification level `unchecked`. Code read only, not tested in game. The Update path has a dead branch with a null definition in the decompile, so only the distance computation is certain. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPRaidEvent::CheckDistanceCondition | 0x00c5b6c0 | 0x00c5b860 | equivalent | src/game/SPGonzago/SPMissionRaid.cpp:1668 |
| SP::cSPRaidEvent::Update | 0x00c5b860 | 0x00c5ba00 | equivalent | src/game/SPGonzago/SPMissionRaid.cpp:1706 |
| cPlanetMission::UpdateFromPlanet | 0x00c5b280 | 0x00c5b420 | equivalent | src/game/SPGonzago/SPMissionRaid.cpp:1432 |

**AI fleet orders: re-target when allied or not hostile**

- What the game does: The tribe AI's update walks its vehicles. A vehicle whose order targets a city or unit of a civilization it is not hostile to has its order cleared when the relation is 2 or higher (allied) and the target's civilization is not active. It also checks linked cities and alliances via IsAllied.
- What a mod could do: Stop AI fleets from attacking allies, or force an attack on a relation level, or write a custom fleet order routine.
- Luau API it suggests: `ribosome.on('ai.tribe.update', fn(tribe)); game.relation(a,b)`
- Value / difficulty: medium / medium. Access: hook, write-field, call.
- Data involved: relation values from GetRelation(self, other, 1) (threshold 2 = allied); order type 1, 2, 3; Cast tags 0x403df5f, 0xee9b2232, 0x3d5c477; Order(0,0,0)
- Trust: verification level `name-only`. Type tags are hash values; the meaning of 1, 2 and 3 as order kinds is inferred from usage. Not tested in game. Review note: Read the cited source; claims match.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| TribeAI::Update (fleet orders) | 0x00bf5cb0 | 0x00bf5df0 | equivalent | src/game/SPGonzago/_at_00bf0000.cpp:4072 |

**Tribe/civ AI budget and tick gating (not space AI)**

- What the game does: AI::FUN_00bf6cb0 returns a budget by class: 4000 for classes 0, 6 and 11; 16000 for 1, 4 and 7; 2000 for others; for classes 2, 5 and 8 it returns 12000 times the class number, or 12000 when a count is under 2. FUN_00bf71d0 halts the AI spending tick once the active planet's tech level is 5 and otherwise runs a periodic tick every 6 frames. | The AI tick returns early when the active planet's tech level is 5 in space mode. Civ::Update runs SubTick1 only under mode 0x1654c05, and UpdateHunger is skipped under that same mode or when a game-data mode value is 1 or 2.
- What a mod could do: Read-only reference for how the tribe/civ AI budgets spending; little a script can change.
- Luau API it suggests: `game.ai.budget(class) override via ribosome.on('ai.budget', fn(class, value))`
- Value / difficulty: low / easy. Access: tuning, hook.
- Data involved: constants 4000, 16000, 2000, 12000, tech level 5, tick interval 6; GetTechLevel on active planet | game mode constants SP::kSpaceMode and 0x1654c05
- Trust: verification level `name-only`. Class meanings are not named in code. Constants are from the decomp and not tested in game. Review note: Merged 84 and 85: both share 0x00bf71d0. The code is in the tribe/civ AI region (tech level 5, civ mode), so the 'space AI' label is doubtful. Not read in code; value set to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| AI budget by class | 0x00bf6cb0 | 0x00bf6df0 | exact | src/game/SPGonzago/_at_00bf0000.cpp:4443 |
| AI spending tick | 0x00bf71d0 | 0x00bf7310 | exact | src/game/SPGonzago/_at_00bf0000.cpp:4584 |
| Civ::Update (mode gate) | 0x00bfbbf0 | 0x00bfbd30 | equivalent | src/game/SPGonzago/_at_00bf0000.cpp:5133 |

**Carrying a held object (target and drop timer)**

- What the game does: cSpace::UpdateTarget places a held object at a target offset rotated into the object's basis, scaled by a constant, and checks the target against unset sentinel values and a maximum distance. cSpace::Update counts down a timer stored in the target block; when it reaches zero it drops the held object and calls its release virtual. It also drops the object if the target moves too far.
- What a mod could do: Detect carry and drop, change how long an object can be held, or change the carry offset.
- Luau API it suggests: `ribosome.on('space.drop', fn(obj)); ribosome.space.holdTime(seconds)`
- Value / difficulty: medium / medium. Access: hook, write-field, tuning.
- Data involved: Offset scale constant at 0x014007f4; max distance constant at 0x01486110; sentinels at 0x0169f444/48/4c.
- Trust: verification level `unchecked`. Constants are addresses, values not read. Not tested in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSpace::UpdateTarget | 0x00dc18e0 | 0x00dc1870 | equivalent | src/game/SPGonzago/_at_00dc0000.cpp:1086 |
| cSpace::Update | 0x00dc1d70 | 0x00dc1d00 | equivalent | src/game/SPGonzago/_at_00dc0000.cpp:1202 |

**UFO AI behavior tree: setup, tick and teardown**

- What the game does: SetupAI attaches a behavior tree to the UFO, TickUFOBehaviorTree steps it each frame, DeactivateBehaviorTree turns it off, and SetFlag and TestFlag store per-UFO flags for the tree. GetMaxSpeed returns the current speed limit.
- What a mod could do: Replace or extend NPC behavior by swapping the tree, setting flags, or hooking the tick to add decisions.
- Luau API it suggests: `game.ufo.setFlag(id, v), game.ufo.onTick(fn)`
- Value / difficulty: high / medium. Access: hook, call, write-field, read-field.
- Data involved: Behavior tree data type cBehaviorTreeData. Flags are per-UFO bits.
- Trust: verification level `name-only`. These are match slices, so names come from the dev-name lookup and are less readable. Not tested in game. Review note: Judged from dev names in matched slices; code not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPGameDataUFO::SetupAI | 0x00c385d0 | 0x00c38730 | exact | match/slices/s00c37a90/s00c37a90.cpp |
| SP::cSPGameDataUFO::TickUFOBehaviorTree | 0x00c38740 | 0x00c388a0 | exact | match/slices/s00c37a90/s00c37a90.cpp |
| SP::cSPGameDataUFO::DeactivateBehaviorTree | 0x00c38510 | 0x00c38670 | exact | match/slices/s00c37a90/s00c37a90.cpp |
| SP::cSPGameDataUFO::TestFlag | 0x00c38990 | 0x00c38af0 | exact | match/slices/s00c37a90/s00c37a90.cpp |
| SP::cSPGameDataUFO::SetFlag | 0x00c389c0 | 0x00c38b20 | exact | match/slices/s00c37a90/s00c37a90.cpp |
| SP::cSPGameDataUFO::GetMaxSpeed | 0x00c38840 | 0x00c389a0 | exact | match/slices/s00c37a90/s00c37a90.cpp |

**NPC UFO spawning in the galaxy and in solar systems**

- What the game does: GalaxySpawnNPC_UFOs and SolarSystemSpawnNPC_UFOs create the non-player UFOs at the galaxy and solar scales, AddNPC_UFO registers one, and DestroyNPC_UFOs removes them. GalaxyUpdateNPC_UFOs and SolarSystemUpdateNPC_UFOs move them each update.
- What a mod could do: Spawn a custom NPC UFO wave near the player; remove NPC UFOs that interfere with a scripted event.
- Luau API it suggests: `game.space.spawnNpcUfo(kind, pos); game.space.removeNpcUfos(); ribosome.on('npc.spawned', fn)`
- Value / difficulty: high / medium. Access: call, event, write-field.
- Data involved: cSPGameDataUFO record per NPC UFO.
- Trust: verification level `code`. Only AddNPC_UFO was read; the spawn counts and rules are unverified. Hooking AddNPC_UFO sees every NPC UFO added. Review note: Read AddNPC_UFO: appends a cSPGameDataUFO pointer (with AddRef) to mNPCUFOs. The spawn and update functions were not read (sources are '-' for two).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorSpaceGame::AddNPC_UFO | 0x01009a40 | 0x010098e0 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:4383 |
| SP::cSPSimulatorSpaceGame::GalaxySpawnNPC_UFOs | 0x01008e60 | 0x01008d00 | equivalent | - |
| SP::cSPSimulatorSpaceGame::SolarSystemSpawnNPC_UFOs | 0x010091d0 | 0x01009070 | equivalent | - |
| SP::cSPSimulatorSpaceGame::GalaxyUpdateNPC_UFOs | 0x0100b430 | 0x0100b2d0 | complete-not-exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:5139 |
| SP::cSPSimulatorSpaceGame::SolarSystemUpdateNPC_UFOs | 0x01008270 | 0x01008110 | equivalent | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:4217 |

**NPC UFO setup, name, model and visibility**

- What the game does: InitNPC sets up an NPC UFO. SetName sets the display name (default UNINITIALIZED UFO NAME). SetDesiredModel and GetDesiredModel set and read the model. ToggleVisibility shows or hides the UFO. AddDebugInfo writes the debug overlay text: player or NPC header, zoom altitude, and health.
- What a mod could do: Spawn a custom NPC, rename a ship, swap its model, hide it, or show live debug info.
- Luau API it suggests: `game.ufo.spawnNpc(opts), game.ufo.setName(ufo, name), game.ufo.setModel(ufo, key)`
- Value / difficulty: medium / medium. Access: call, write-field, read-field.
- Data involved: Strings: '== Player UFO ==', '== NPC UFO ==', 'Zoom Altitude: %f', 'Health: %.0f/%.0f'. Name default L'UNINITIALIZED UFO NAME'.
- Trust: verification level `unchecked`. InitNPC's full setup not read end to end. Not tested in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPGameDataUFO::InitNPC | 0x00c3dba0 | 0x00c3dd00 | equivalent | src/game/SPGonzago/SPGameDataUFO.cpp:3451 |
| SP::cSPGameDataUFO::SetName | 0x00c3dac0 | 0x00c3dc20 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:3413 |
| SP::cSPGameDataUFO::SetDesiredModel | 0x00c37180 | 0x00c372e0 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2247 |
| SP::cSPGameDataUFO::GetDesiredModel | 0x00c37230 | 0x00c37390 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2270 |
| SP::cSPGameDataUFO::ToggleVisibility | 0x00c37130 | 0x00c37290 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2237 |
| SP::cSPGameDataUFO::AddDebugInfo | 0x00c3e010 | 0x00c3e170 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:3589 |

**SETI signal audio and effect when a civilization is in range**

- What the game does: ManageSeti runs only in one game mode (state 2 of a mode value) and only if an inventory check passes and game time is not paused. It then compares a civilization's distance to a max z value. If in range, it starts or keeps a SETI audio handle (choosing one of two message IDs by an 'ok' flag) and creates a SETI effect from the effects manager, positioned at the civilization. Otherwise it stops the audio handle, records an event and hides the SETI UI.
- What a mod could do: Detect that a civilization is transmitting, add a custom SETI effect or message, or turn signals on and off.
- Luau API it suggests: `ribosome.on('space.setiSignal', fn)`
- Value / difficulty: medium / medium. Access: event, read-field, call.
- Data involved: Inventory check property 0x16e2368; effect definition 0x28115ab8; event IDs 0x40ffb740 (ok), 0x61fcea3d (not ok), 0x17b6fd56 (stop). Mode value 2 required.
- Trust: verification level `unchecked`. Complete-not-exact, so some predicates (FUN_00bb9fb0, FUN_010434e0) are unnamed. The TSV dev name for RecordEvent2 does not match its body. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::ManageSeti | 0x0106b310 | 0x0106b340 | complete-not-exact | src/game/SPGonzago/SPUISpace.cpp:9036 |
| SP::cSPUISpace::KillSetiEffects | 0x00435ed0 | 0x00436390 | exact | src/game/SPGonzago/SPUISpace.cpp:5920 |

**Ambushes, Seti ambushes, rare ambushes and interceptor UFOs**

- What the game does: StartAmbush, StartSetiAmbush and StartRareAmbush start ambush encounters of three kinds. GalaxyTestForIntercept decides whether a UFO intercepts the player, and UpdateInterceptorUFO moves the interceptor. Shared encounter state is in the space game.
- What a mod could do: Trigger an ambush at a chosen time or place; add a new ambush type; make an interceptor target a custom location.
- Luau API it suggests: `game.space.startAmbush(kind); ribosome.on('ambush.start', fn)`
- Value / difficulty: high / medium. Access: call, hook, event.
- Trust: verification level `name-only`. Source only. Whether the StartRareAmbush source is a synthesized tail rather than a readable body was not confirmed. Review note: Judged from dev names (StartAmbush etc.); bodies not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorSpaceGame::StartAmbush | 0x010095e0 | 0x01009480 | equivalent | - |
| SP::cSPSimulatorSpaceGame::StartSetiAmbush | 0x010097f0 | 0x01009690 | exact | match/slices/s01008910/s01008910.cpp |
| SP::cSPSimulatorSpaceGame::StartRareAmbush | 0x01009810 | 0x010096b0 | exact | match/synth/this_call_call_tail.cpp |
| SP::cSPSimulatorSpaceGame::GalaxyTestForIntercept | 0x01008910 | 0x010087b0 | equivalent | - |
| SP::cSPSimulatorSpaceGame::UpdateInterceptorUFO | 0x01003df0 | 0x01003c90 | equivalent | - |

**Message handler for empire switch, contact and first-meeting events**

- What the game does: HandleMessage deals with several space-mode events. Message 0x3795725 sets the player's species from a profile looked up by a key triple, and posts 0x490d429. Message 0x3ac86b5 handles an empire changing hands: it marks the player's terrain sphere, records a relationship event (0x5b6cf09 on first contact, unless 0x5f62736 is already set), updates the player's tribe badge (badge 4 via a badge-manager call), and sends a comm event (0xaff54daa for contact or 0xf31ed5f3 for allies) through the planet's comm context. For the player's own empire it sets the active planet's flag and resets the grob shock selection. Other messages handle the warp timer (0x6148657, 0x6148658), a scan (0x3ec1631), pick priority (0x452e0ca), and the space input modes (0x44eaa93, 0x620222b).
- What a mod could do: Hook first contact or an empire taking control; change which comm event plays; react to warp start and end; read the species the player has chosen.
- Luau API it suggests: `ribosome.on('space.contact', fn(empire)); ribosome.on('space.warp_start', fn()); game.species.player()`
- Value / difficulty: high / medium. Access: message, event, hook.
- Data involved: Messages: 0x1a0219e, 0x3795725, 0x3ac86b5, 0x3ec1631, 0x452e0ca, 0x44eaa93, 0x5e37a2c, 0x5e37a3b, 0x5e37a44, 0x5e37a53, 0x6148657, 0x6148658, 0x620222b. Relationship events 0x5b6cf09, 0x5f62736. Comm events 0xaff54daa, 0xf31ed5f3. Tribe badge index 4.
- Trust: verification level `code`. Same address mismatch as the combatant-death finding (00fdfbc0 vs source label 0x00fe2ec0). Other message cases not read. Not tried in game. Review note: Read the 0x3795725 and 0x3ac86b5 cases of the same HandleMessage; they match (species set from key triple, relationship event 0x5b6cf09 unless 0x5f62736, tribe badge 4, comm events 0xaff54daa / 0xf31ed5f3). Other cases not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::HandleMessage | 0x00fdfbc0 | 0x00fdfbb0 | equivalent | - |

**One-time game-event flags**

- What the game does: The player keeps sets of event keys. HasOneTimeEventFlag checks a set; AddOneTimeEventFlag inserts a key. The function given the dev name SignalGameEvent inserts a key into a set on first call and reports whether it was already there. HasGameEventOccurred and HasVisitedAnyEmpire read such sets.
- What a mod could do: Check whether a one-time event (a first visit, a first war) has already happened, or record one from script.
- Luau API it suggests: `game.events.has(key) ; game.events.add(key) ; ribosome.on('gameEvent', fn)`
- Value / difficulty: high / easy. Access: call, read-field, write-field, event.
- Data involved: Key sets are hash sets of uint32 keys. Event key 0x5763207 is signalled on war start.
- Trust: verification level `code`. Dev names for 00c77bf0, 00c77c50 and 00c78420 do not match the bodies, which do hash-set insert and lookup. The names above are the batch dev names. Not tried in the game. Review note: Read the flag helpers' neighbours; the finding itself already notes the dev names do not match the bodies. Plain hash-set insert/lookup of uint32 keys.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPlayer::SignalGameEvent | 0x00c77bf0 | 0x00c77d90 | exact | src/game/SPGonzago/SPPlayer.cpp:3209 |
| SP::cPlayer::HasOneTimeEventFlag | 0x00c77c50 | 0x00c77df0 | exact | src/game/SPGonzago/SPPlayer.cpp:3233 |
| SP::cPlayer::AddOneTimeEventFlag | 0x00c78420 | 0x00c785c0 | exact | src/game/SPGonzago/SPPlayer.cpp:3485 |
| SP::cPlayer::HasGameEventOccurred | 0x00c772c0 | 0x00c77460 | exact | src/game/SPGonzago/SPPlayer.cpp:2931 |
| SP::cPlayer::HasVisitedAnyEmpire | 0x00c77410 | 0x00c775b0 | exact | src/game/SPGonzago/SPPlayer.cpp:2974 |
| SP::cPlayer::SetStarVisited | 0x00c79fa0 | 0x00c7a140 | equivalent | src/game/SPGonzago/SPPlayer.cpp:3939 |

**World events list with proximity query and property load**

- What the game does: FUN_00bc7570 loads world event records from the property manager by property id into a WE list. WEHolder::FUN_00bc8080 returns events within a radius of a position, passing a filter and collecting ids into an output vector. FUN_00bc8040 clears the list and the grid. Events are tracked in an event grid (cHierGrid).
- What a mod could do: Query world events near a point, or read the event list loaded from properties.
- Luau API it suggests: `game.events.near(pos, radius) ; game.events.list()`
- Value / difficulty: medium / hard. Access: call, read-field.
- Data involved: World event record size 0x7b4; events data allocation tag 'Simulator/cWorldEventsData'
- Trust: verification level `name-only`. Event record field meanings not named. The grid walk is equivalent, not exact. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00bc7570 (load world events) | 0x00bc7570 | 0x00bc76f0 | exact | src/game/SPGonzago/_at_00bc0000.cpp:4447 |
| WEHolder::FUN_00bc8080 (events in radius) | 0x00bc8080 | 0x00bc81f0 | equivalent | src/game/SPGonzago/_at_00bc0000.cpp:4876 |
| FUN_00bc8040 (clear events) | 0x00bc8040 | 0x00bc81b0 | exact | src/game/SPGonzago/_at_00bc0000.cpp:4862 |

### Empires, diplomacy, wars and relationships

Empire records, money, home stars, relationships, alliances, embassies, wars, capture of stars and planets, and the communities that live on planets. (44 capabilities.)

**Empire money read**

- What the game does: GetEmpireMoney returns the integer at offset 0xd0 of an empire, which is its money balance.
- What a mod could do: Read the money of any empire, to gate events or show totals.
- Luau API it suggests: `game.empire(id).money`
- Value / difficulty: high / easy. Access: read-field, call.
- Data involved: Empire field at +0xd0
- Trust: verification level `code`. Writing money is not in this batch; the arithmetic that spends it in missions is inferred from OnAccept. Review note: Checked: body returns the int at offset 0xd0 of the empire, matching the claim. The offset is taken from the function body, not a trusted header. Writing money is not shown.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cEmpire::GetEmpireMoney | 0x00c30cb0 | 0x00c30e10 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:170 |

**Community leader**

- What the game does: SetLeader stores a reference to the leader object in the community using an intrusive pointer.
- What a mod could do: Set or change the leader of a community from a mod.
- Luau API it suggests: `game.community.setLeader(id, creatureHandle)`
- Value / difficulty: medium / medium. Access: write-field, call.
- Data involved: Leader intrusive pointer field.
- Trust: verification level `unchecked`. The GetLeader VA shown is the group value, not necessarily GetLeader. Re-check before use. Not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCommunity::SetLeader | 0x00c00660 | 0x00c007a0 | exact | match/synth/intrusive_ptr_member_assign.cpp |

**Community lanes and navigation obstacles**

- What the game does: UpdateLanes refreshes the lane data of a community; ILaneObject::UpdateZone and ClearLanes update or clear one object's lane zone; RebuildObstacles builds the obstacle sphere list from the owner's objects (position, radius capped by a limit). AddSpecialBubbles adds special bubble zones.
- What a mod could do: Rebuild community navigation after a mod moves buildings; add a special bubble zone; read obstacle spheres for debugging.
- Luau API it suggests: `game.community.refreshLanes(id)`
- Value / difficulty: low / medium. Access: call.
- Data involved: Lane record vector; obstacle sphere list from owner objects (sphere position and radius at +0x74).
- Trust: verification level `unchecked`. Navigation internals are complex and were not traced for consequences. Not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCommunity::UpdateLanes | 0x00c01f90 | 0x00c020f0 | equivalent | src/game/SPGonzago/SPCommunity.cpp:1205 |
| SP::cCommunity::UpdateNavigationMap | 0x00c01e20 | 0x00c01f80 | exact | src/game/SPGonzago/SPCommunity.cpp:1167 |
| ILaneObject::ClearLanes | 0x00c01e80 | 0x00c01fe0 | exact | src/game/SPGonzago/SPCommunity.cpp:1186 |
| SP::cCommunity::AddSpecialBubbles | 0x00c01310 | 0x00c01470 | exact | src/game/SPGonzago/SPCommunity.cpp:1117 |
| ILaneObject::RebuildObstacles | 0x00c014c0 | 0x00c01620 | exact | match/slices/s00c014c0/s00c014c0.cpp |

**Community under-attack notification**

- What the game does: NotifyAttack is called with an attack kind (military, cultural or diplomatic) and the attacker ID. It sends an under-attack slot message to the message server, unless a check on the community blocks it (civ mode always sends). It also stores the time of the last attack for that kind, and a warning timer is kept for the player.
- What a mod could do: React when a community is attacked; show a custom warning; change which attacks count; read the time since the last attack of each kind.
- Luau API it suggests: `ribosome.on('community.underAttack', fn) with kind and attacker; game.community.lastAttack(id, kind)`
- Value / difficulty: medium / medium. Access: event, hook, message, read-field.
- Data involved: Attack kinds: 0 military, 1 cultural, 2 diplomatic. Slot message kind kUnderAttack, sent through the server with vtable slot 0x14. Stored last-attack times at offset 0x98 (three 64-bit values). Warning timer at 0xb0.
- Trust: verification level `code`. The check function gating the send is not named here. Not tested in game. Review note: Checked NotifyAttack: it picks a message by attack kind and game mode. The mode names in the source are confusing (a variable called isSpaceMode compares against kCivMode), so the stage it applies to is unclear. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCommunity::NotifyAttack | 0x00c00b00 | 0x00c00c40 | exact | src/game/SPGonzago/SPCommunity.cpp:865 |

**City population visualizer target**

- What the game does: ComputeVisualizedPopulation returns how many citizens the city shows: the city's creature count times a ratio from an app property, with a minimum of 15. MajorUpdate compares that target with the current count and adds or removes citizens with an effect when they differ.
- What a mod could do: Show more or fewer citizens per creature; change the minimum crowd size; trigger a crowd resize.
- Luau API it suggests: `game.cityCrowd.ratio read/write via the app property; game.cityCrowd.setMinimum(n) via hook`
- Value / difficulty: medium / easy. Access: tuning, read-field, write-field.
- Data involved: App property float key 0x5cad54a (ratio); minimum 15; city creature count via GetCreatureCount.
- Trust: verification level `unchecked`. The app property key is a hash; changing it at runtime was not checked. Not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityVisualizer::ComputeVisualizedPopulation | 0x00d57a00 | 0x00d579b0 | exact | src/game/SPGonzago/SPCityVisualizer.cpp:5514 |
| SP::cCityVisualizer::MajorUpdate | 0x00d5bfa0 | 0x00d5bf50 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:7485 |

**Population tiers**

- What the game does: Community population is counted from its inhabitant list. FUN_00c00aa0 maps a value to a tier 0 to 6 using seven thresholds; FUN_00c00ad0 returns a threshold by index (0 to 7, and 0 beyond that). The thresholds come from a table filled by FUN_00c008c0.
- What a mod could do: Read a community's population tier; change the threshold table to change when tiers change.
- Luau API it suggests: `game.community.population(id); game.community.tier(id)`
- Value / difficulty: medium / easy. Access: read-field, call, write-field.
- Data involved: gTierThresholds global array (8 entries read); inhabitant list at community offsets 0x70 vector.
- Trust: verification level `unchecked`. Threshold values come from FUN_00c008c0 and were not read here. Writing the table is possible but not checked. Not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCommunity::GetInhabitantCount | 0x00c00590 | 0x00c006d0 | exact | src/game/SPGonzago/SPCommunity.cpp:730 |
| FUN_00c00aa0 (population tier) | 0x00c00aa0 | 0x00c00be0 | exact | src/game/SPGonzago/SPCommunity.cpp:843 |
| FUN_00c00ad0 (tier threshold by index) | 0x00c00ad0 | 0x00c00c10 | exact | src/game/SPGonzago/SPCommunity.cpp:855 |

**Universe state saved and loaded**

- What the game does: cSimulatorUniverse::Write and Read save and load the galaxy state with the save file. The space game's Write and Read do the same for the space simulation, and PlayerUFO::Write saves the UFO.
- What a mod could do: Save a mod's own galaxy data alongside the game save; read the universe state from a save for analysis.
- Luau API it suggests: `ribosome.save.set(key, value) / get(key) (per-save mod storage)`
- Value / difficulty: medium / medium. Access: read-field, write-field, message.
- Data involved: Serialized field layouts; helpers in SPSimulatorSerialization (ReadGameTime 00b26970, ReadTimer 00ae3470, ToXmlFloat 00acbb80, ToXmlKeyList 00ae5700).
- Trust: verification level `unchecked`. Source only. Save version handling was not traced. Writing into these streams from a mod risks breaking old saves; treat as read-only until checked. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSimulatorUniverse::Read | 0x0100d790 | 0x0100d630 | exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:883 |
| SP::cSimulatorUniverse::Write | 0x0100d560 | 0x0100d400 | partial | src/game/SPGonzago/SPSimulatorUniverse.cpp:850 |
| SP::cSPSimulatorSpaceGame::Write | 0x01002c30 | 0x01002ad0 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2070 |
| SP::cSPSimulatorSpaceGame::Read | 0x01002cc0 | 0x01002b60 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2087 |
| SP::cSPSimulatorPlayerUFO::Write | 0x00ffbe60 | 0x00ffbd10 | exact | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:1430 |

**Player empire and active star accessors** (Ribosome already has part of this: game.player())

- What the game does: Global helpers return the player empire id, the active star id, the player empire object, and the active star. They read from the living-universe global.
- What a mod could do: Find the player's empire or the star the player is at, from any script.
- Luau API it suggests: `game.player().empireId, game.activeStar().id`
- Value / difficulty: high / easy. Access: read-field, call.
- Data involved: Living-universe global fields mPlayerEmpireID, mActiveStarID
- Trust: verification level `code`.  Review note: Checked: GetPlayerEmpireID and GetActiveStarID read fields of the global DAT_016dda8c. Offsets are not shown in this source; the field names come from the source. game.player() exists already, so the new part is the empire id and active star.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPLivingUniverse::GetPlayerEmpireID | 0x01021090 | 0x01020f40 | exact | src/game/SPGonzago/SPLinkAccessors.cpp:26 |
| SP::cSPLivingUniverse::GetActiveStar | 0x01021230 | 0x010210e0 | exact | src/game/SPGonzago/SPLinkAccessors.cpp:32 |
| SP::cSPLivingUniverse::GetPlayerEmpire | 0x01021300 | 0x010211b0 | exact | src/game/SPGonzago/SPLinkAccessors.cpp:38 |

**Planet and city hostility rules**

- What the game does: IsCityHostileToPlayer (the decompiled body is IsPlanetAttackableByPlayer) returns false for the player's own planets and for planets at 100 or more capture progress, and true when a recorded event shows the owner is hostile. IsPlanetHostileToPlayer checks whether the owner empire is hostile to the player. FUN_01029a10 and FUN_01029a60 decide whether a planet can be targeted, based on the player's inventory and the planet's owner.
- What a mod could do: Make a planet hostile or friendly, change when a planet can be attacked, or check hostility before an event.
- Luau API it suggests: `ribosome.space.isHostile(planet); ribosome.space.setHostile(planet, true)`
- Value / difficulty: high / medium. Access: read-field, hook, call.
- Data involved: Stimuli type 0x10 (attack block). Planet state fields f748 (capture progress, >= 100 means taken) and f220.
- Trust: verification level `code`. The TSV name and the body name differ for 01029950. Field meanings inferred from comparisons. Not tried in game. Review note: Checked 0x01029950: the body is IsPlanetAttackableByPlayer, as the finding says (false for the player's planets and f748>=100, true if f220>0, else a relationship check). Name mismatch with TSV confirmed. Field offsets f748/f220 are inferred.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::IsCityHostileToPlayer | 0x01029950 | 0x01029960 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:579 |
| SP::IsPlanetHostileToPlayer | 0x0102c600 | 0x0102c610 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1676 |
| FUN_01029a10 | 0x01029a10 | 0x01029a20 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:599 |
| FUN_01029a60 | 0x01029a60 | 0x01029a70 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:611 |

**War capture progress and military capture**

- What the game does: Capture progress is a float on each planet and city. AddWarCaptureIncrement adds to it during a war. DoPlayerWarVictory runs when the player wins a war. The military capture ratios decide how much of a planet's remaining buildings, cities and planets must be lost. City anger time and capture factor decide how fast a city turns.
- What a mod could do: Give a war score, change how fast planets are captured, or react to a war victory.
- Luau API it suggests: `ribosome.on('space.warVictory', fn(empireId)); ribosome.space.addCaptureProgress(planet, n)`
- Value / difficulty: medium / medium. Access: tuning, event, call.
- Data involved: Planet state field at offset f748 (capture progress). DoPlayerWarVictory and AddWarCaptureIncrement are called from this file (addresses 00c75520 and 00c76790 appear as callees).
- Trust: verification level `name-only`. Callee bodies are not in this batch; DoPlayerWarVictory is only referenced. Not tried in game. Review note: Functions are in match/synth stubs; not read. Value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceCombatTuning::GetMilitaryCaptureRemainingPlanetRatio | 0x01029ec0 | 0x01029ed0 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetMilitaryCaptureRemainingCityRatio | 0x01029f10 | 0x01029f20 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetCityCaptureFactor | 0x01029be0 | 0x01029bf0 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetCityAngerTime | 0x01029b90 | 0x01029ba0 | exact | match/synth/vcall_float_record_type13.cpp |
| SP::cSPSpaceCombatTuning::GetWarSurrenderThreshold | 0x01029c30 | 0x01029c40 | exact | match/synth/vcall_float_default_global_type13.cpp |

**Alliance, break alliance and attack requests**

- What the game does: TryCreateAlliance compares the relationship value with a threshold from the relationship tuning, and a random roll. It either creates the alliance or refuses and lowers the relationship. TryBreakAlliance removes the relationship and posts an event. AttackPlanet creates a raid mission (ID 0xbbae6b99) against the target empire, sets bomber count from the raid, and accepts it. GetAttackRequestResponse and UpdatePlanetsForAttackRequest handle the planet choice.
- What a mod could do: Change the chance of forming an alliance, react to alliance breaks, start raids from a mod, or change how attack requests are priced.
- Luau API it suggests: `ribosome.on('diplomacy.allianceChanged', fn(empireId, formed)); ribosome.space.attack(empireId, planet)`
- Value / difficulty: high / medium. Access: call, hook, event.
- Data involved: Alliance comm keys 0x20534e67 (break), 0xb1519e40 (create), 0x12510968 (refuse); relation event 0x526e521 with delta 1.0. Raid mission ID 0xbbae6b99.
- Trust: verification level `code`. TryCreateAlliance branch semantics read from code; not tried in game. The relation-change delta is inferred from the argument. Review note: Checked TryCreateAlliance: compares relationship with a tuning threshold from FUN_01040820 against a random double, then accepts or refuses. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::TryCreateAlliance | 0x0102ce30 | 0x0102ce40 | exact | src/game/SPGonzago/SPSpaceCommActions.cpp:888 |
| SP::TryBreakAlliance | 0x0102cd90 | 0x0102cda0 | exact | src/game/SPGonzago/SPSpaceCommActions.cpp:873 |
| SP::AttackPlanet | 0x0102d0b0 | 0x0102d0c0 | exact | src/game/SPGonzago/SPSpaceCommActions.cpp:951 |
| SP::GetAttackRequestResponse | 0x0102d150 | 0x0102d160 | exact | src/game/SPGonzago/SPSpaceCommActions.cpp:972 |
| SP::cAttackRequestConversationData::UpdatePlanetsForAttackRequest | 0x0102daa0 | 0x0102dab0 | equivalent | src/game/SPGonzago/SPSpaceCommActions.cpp:1159 |
| SP::cSPSpaceEconomyTuning::GetTradeCaptureOfferPrice | 0x0102fa30 | 0x0102fa40 | exact | src/game/SPGonzago/SPSpaceEconomyTuning.cpp:126 |
| SP::cSPSpaceEconomyTuning::CalcAttackRequestCost | 0x01030650 | 0x01030660 | equivalent | src/game/SPGonzago/SPSpaceEconomyTuning.cpp:188 |

**Comm screen dispatch and open/close hooks**

- What the game does: DoSpaceCommAction dispatches a comm action by type. CloseCommScreenToSpace clears speaker and response text, applies a reward (0x2710 receiver), and closes the trading subsystem. ResumeSpaceGame returns the trading UI to the game. CreateNewRaid picks a raid mission ID from the language owner's state.
- What a mod could do: Hook comm dispatch to add new comm options, or react when the comm screen closes and rewards are applied.
- Luau API it suggests: `ribosome.on('comm.closed', fn(planet))`
- Value / difficulty: medium / medium. Access: hook, event, call.
- Data involved: Reward receiver ID 0x2710 (apply on close).
- Trust: verification level `code`. Not tried in game. Review note: Checked DoSpaceCommAction start only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::DoSpaceCommAction | 0x0102df20 | 0x0102df30 | equivalent | src/game/SPGonzago/SPSpaceCommActions.cpp:1300 |
| SP::CloseCommScreenToSpace | 0x0102cd40 | 0x0102cd50 | exact | src/game/SPGonzago/SPSpaceCommActions.cpp:858 |
| ResumeSpaceGame | 0x0102cd30 | 0x0102cd40 | exact | src/game/SPGonzago/SPSpaceCommActions.cpp:850 |
| CreateNewRaid | 0x0102cc30 | 0x0102cc40 | exact | src/game/SPGonzago/SPSpaceCommActions.cpp:787 |

**Gift giving and its relationship effect**

- What the game does: GiveGift takes one of three gift types. Each has a cost and a reward, read from the space relationship tuning. If the player can pay (language owner value at least the cost), it deducts the cost as achievement score, applies a relationship change to the planet's empire, and reports whether the relationship moved.
- What a mod could do: Add a new gift type, change gift prices, or react when a gift changes a relationship.
- Luau API it suggests: `ribosome.on('diplomacy.gift', fn(planetId, giftType, changed)); ribosome.tuning.diplomacy.set('gift.0.cost', 50)`
- Value / difficulty: medium / medium. Access: tuning, hook, call.
- Data involved: Relationship tuning offsets: gift costs at +0x78, +0x7c, +0x80; rewards at +0x84, +0x88, +0x8c. Relationship change key 0x526e51f. Achievement test 0x77893b39.
- Trust: verification level `code`. Tuning offsets are from the decompile, not named fields. GiveGift is equivalent, not exact. Not tried in game. Review note: Checked GiveGift: cost is read from the relationship tuning object at offset +0x78 for gift type 0. Offsets are from the decompile.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GiveGift | 0x0102cae0 | 0x0102caf0 | equivalent | src/game/SPGonzago/SPSpaceCommActions.cpp:734 |
| SP::GetSpaceRelationshipTuning | 0x010407c0 | 0x010407d0 | exact | src/game/SPGonzago/SPSpaceTuning.cpp:491 |

**Peace offer prices and AI reactions**

- What the game does: Peace offers are priced from tuning: a base offer price, plus good, bad and very bad offer deltas. The player's offer is compared with the base to decide whether the empire accepts, and which comm message plays. TryPeaceOffer applies the outcome, clears war events and starts peace, then posts a relationship event and a comm message.
- What a mod could do: Make AI empires easier or harder to pacify, change the price curve, or react to a peace accepted or refused.
- Luau API it suggests: `ribosome.on('diplomacy.peaceOffer', fn(empireId, price, accepted))`
- Value / difficulty: high / medium. Access: tuning, hook, message.
- Data involved: Comm keys 0x1273c3f6, 0x6c5f070e, 0x38c512e1 (outcome messages); event keys 0x5661a77 and 0x5661a7c; achievement test 0x77893b39.
- Trust: verification level `code`. TryPeaceOffer is equivalent, not exact. Not tried in game. Review note: Checked GetPeaceOfferPrice: int array 0x5655ab5 times a home-star factor, times 0.01, times 100. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceEconomyTuning::GetPeaceOfferPrice | 0x01030930 | 0x01030940 | exact | src/game/SPGonzago/SPSpaceEconomyTuning.cpp:277 |
| SP::cSPSpaceEconomyTuning::GetPeaceBadOfferDelta | 0x010309c0 | 0x010309d0 | exact | src/game/SPGonzago/SPSpaceEconomyTuning.cpp:292 |
| SP::cSPSpaceEconomyTuning::GetPeaceVeryBadOfferDelta | 0x01030a30 | 0x01030a40 | exact | src/game/SPGonzago/SPSpaceEconomyTuning.cpp:308 |
| SP::cSPSpaceEconomyTuning::GetPeaceGoodOfferDelta | 0x01030aa0 | 0x01030ab0 | exact | src/game/SPGonzago/SPSpaceEconomyTuning.cpp:324 |
| SP::TryPeaceOffer | 0x0102cf10 | 0x0102cf20 | equivalent | src/game/SPGonzago/SPSpaceCommActions.cpp:913 |
| SP::TryPurchaseOffer | 0x0102d1b0 | 0x0102d1c0 | equivalent | src/game/SPGonzago/SPSpaceCommActions.cpp:988 |

**Community game data, community name, and tribe fraction**

- What the game does: cCommunity sets its phase and noun state, with GetCommunityName and func78h; FUN_00c8c0f0 keeps a fraction of a tribe with a minimum; FUN_00c8cb20 and FUN_00c8ce40 apply planet ratios to cities. GameData functions return values and owners.
- What a mod could do: Scale how many members a tribe keeps after an event, or read the community name for UI.
- Luau API it suggests: `game.tribe.keepFraction(tribe, frac, min)`
- Value / difficulty: medium / medium. Access: call, read-field, write-field.
- Data involved: tribe members via cTribe_GetMembers; min keep param
- Trust: verification level `unchecked`. Several names are placeholders. The meaning of the fraction and minimum is inferred from the parameter names in the code. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00c8c0f0 (tribe fraction) | 0x00c8c0f0 | 0x00c8c280 | equivalent | src/game/SPGonzago/_at_00c80000.cpp:1126 |
| FUN_00c8cb20 (planet ratios) | 0x00c8cb20 | 0x00c8ccb0 | equivalent | src/game/SPGonzago/_at_00c80000.cpp:1412 |
| cSO::GetCommunityName | 0x00c890c0 | 0x00c89250 | exact | src/game/SPGonzago/_at_00c80000.cpp:1105 |
| cCommunity::func5Ch | 0x00c884a0 | 0x00c88630 | exact | src/game/SPGonzago/_at_00c80000.cpp:922 |
| cCommunity::func60h | 0x00c88740 | 0x00c888d0 | exact | src/game/SPGonzago/_at_00c80000.cpp:984 |

**Community spawn, activate and editor placement**

- What the game does: Community objects spawn at a position: if the terrain check passes it snaps to a surface point and creates the object, otherwise it uses the sampled point. Activate and Deactivate manage the object, and SetupScenery, LoadModel and InitScenery build its scenery. The community editor inserts, detaches, removes and rebuilds cities from the terrain sphere, and CreateVehicleFromTerrainSphere builds a vehicle on the sphere.
- What a mod could do: Spawn a community at a chosen location, add or remove cities in the community editor, or create vehicles on the terrain sphere from a mod.
- Luau API it suggests: `game.community.spawn(pos, kind); game.vehicle.create(...)`
- Value / difficulty: medium / medium. Access: call, hook, write-field.
- Data involved: cCommunity: SetID, SetState, ResolveID; phase advance; scenery model key
- Trust: verification level `code`. The space-stage role of cCommunity is inferred from the class and its callers. No dev names were in the TSV for these rows. Editor effects on save state are not confirmed. Review note: Checked SpawnAt: it snaps the position to terrain. The cCommunity class is the tribe/civ community, not clearly a space-stage object. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCommunity::SpawnAt | 0x00bfe900 | 0x00bfea40 | exact | src/game/SPGonzago/_at_00bf0000.cpp:5857 |
| cCommunity::Activate | 0x00bfe450 | 0x00bfe590 | exact | src/game/SPGonzago/_at_00bf0000.cpp:5655 |
| cCommunity::Deactivate | 0x00bfe4d0 | 0x00bfe610 | exact | src/game/SPGonzago/_at_00bf0000.cpp:5672 |
| cCommunity::SetupScenery | 0x00bfe530 | 0x00bfe670 | exact | src/game/SPGonzago/_at_00bf0000.cpp:5713 |
| cCommunity::LoadModel | 0x00bfe690 | 0x00bfe7d0 | exact | src/game/SPGonzago/_at_00bf0000.cpp:5754 |
| cCommunityEditor::InsertCityAt | 0x00bf4170 | 0x00bf42b0 | equivalent | src/game/SPGonzago/_at_00bf0000.cpp:3213 |
| cCommunityEditor::DetachCity | 0x00bf45f0 | 0x00bf4730 | equivalent | src/game/SPGonzago/_at_00bf0000.cpp:3368 |
| cCommunityEditor::RemoveAllCities | 0x00bf4e50 | 0x00bf4f90 | exact | src/game/SPGonzago/_at_00bf0000.cpp:3528 |
| cCommunityEditor::RebuildCityFromTerrainSphere | 0x00bf4eb0 | 0x00bf4ff0 | equivalent | src/game/SPGonzago/_at_00bf0000.cpp:3536 |
| cCommunityEditor::CreateVehicleFromTerrainSphere | 0x00bf4fc0 | 0x00bf5100 | exact | src/game/SPGonzago/_at_00bf0000.cpp:3574 |
| VehicleFactory::CreateVehicle | 0x00bf57b0 | 0x00bf58f0 | equivalent | src/game/SPGonzago/_at_00bf0000.cpp:3879 |

**Relation classification thresholds**

- What the game does: cRelationshipManager::Classify maps a float relation value to a level 0 to 4 using four thresholds mMin, mLow, mMid and mHigh: 4 at or above mHigh, 3 from mMid to mHigh, 2 from mLow to mMid, 1 from mMin to mLow, 0 otherwise. The rest of the space AI consumes these levels (e.g., allied is 2 or higher).
- What a mod could do: Read or set diplomatic relation levels, change how many points make an ally, or react to relation changes.
- Luau API it suggests: `game.relations.level(a, b); game.relations.setThresholds(min, low, mid, high)`
- Value / difficulty: medium / medium. Access: read-field, write-field, event.
- Data involved: fields mMin, mLow, mMid, mHigh; relation levels 0 to 4
- Trust: verification level `code`. The field values are set elsewhere and their numeric contents are not read here. The mapping of levels to 'allied' is inferred from callers. Review note: Checked Classify: levels 0 to 4 from mMin/mLow/mMid/mHigh. Matches the finding. The threshold values are set elsewhere. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cRelationshipManager::Classify | 0x00d00780 | 0x00d008e0 | exact | src/game/SPGonzago/_at_00cffd50.cpp:55 |

**Planet capture: population and ownership change**

- What the game does: FUN_00c8d000(planet, newEmpire) runs the planet-capture sequence. It first calls FUN_00c8c9d0 on the planet. If the new empire is the player's, it calls FUN_00c8ce40 with the military-capture remaining-planet ratio and remaining-city ratio from the space combat tuning (the ratios govern what is left of the population and cities). Finally it calls ChangeStarEmpireOwnership(planet, empire). The related-planet and city walk belongs to the neighbouring FUN_00c8d060.
- What a mod could do: React to a planet changing hands, scale the remaining population or city losses, or give the player a bonus on capture.
- Luau API it suggests: `ribosome.on('planet.captured', fn(planet, oldEmpire, newEmpire)); game.planet.setCaptureRatios(planetRatio, cityRatio)`
- Value / difficulty: high / medium. Access: hook, event, tuning.
- Data involved: tuning: GetSpaceCombatTuning()->GetMilitaryCaptureRemainingPlanetRatio / GetMilitaryCaptureRemainingCityRatio; GetPlayerEmpireID(); ChangeStarEmpireOwnership
- Trust: verification level `code`. The capture-ratio call and the ownership change are read from the code. What FUN_00c8c9d0 and FUN_00c8ce40 do with their other arguments is not verified; names are unresolved. Not tried in game. Review note: Read FUN_00c8d000. Actual code is short: it calls FUN_00c8c9d0 (clear/refresh), and only when the new empire is the player's calls FUN_00c8ce40 with the planet and city remaining ratios from the combat tuning, then ChangeStarEmpireOwnership. The 'walks related planets and cities' part is in the neighbouring FUN_00c8d060, not in this function.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00c8d000 (planet empire change) | 0x00c8d000 | 0x00c8d190 | exact | src/game/SPGonzago/_at_00c80000.cpp:1578 |
| FUN_00c8c9d0 (related planets, population reduction) | 0x00c8c9d0 | 0x00c8cb60 | exact | src/game/SPGonzago/_at_00c80000.cpp:1369 |
| FUN_00c8ce40 (capture ratio apply) | 0x00c8ce40 | 0x00c8cfd0 | equivalent | src/game/SPGonzago/_at_00c80000.cpp:1513 |

**Space relationship tuning: alliance threshold, travel time and hot reload**

- What the game does: GetSpaceRelationshipTuning (010407c0) returns the global relationship tuning object. A tuning method FUN_01040820(param) returns 0.0 if the stored threshold m50 is greater than param, otherwise 1.0 (used as an alliance-style threshold test). FUN_01040870 converts a stored seconds value (m9c) to milliseconds. Per the original notes, the object reloads on tuning-changed message 0x00f62def and holds star travel-time keys; those parts were not read in review.
- What a mod could do: Change alliance thresholds, star travel times, or relationship timing. React when relationship tuning reloads.
- Luau API it suggests: `ribosome.on('tuning.reloaded', fn(name))`
- Value / difficulty: medium / easy. Access: tuning, message, hook.
- Data involved: Property list instances 0x86017d53 (relationship group) and 0x5c770db7 (relationship UI group). Tuning-changed message 0x00f62def. Star travel-time keys 0x068d6965 and 0x068d696b.
- Trust: verification level `code`. Field names are guesses from call sites. Not tried in game. Review note: Read the functions. 010407c0 is just a getter of gSpaceRelationshipTuning, not the tuning object itself. FUN_01040820 returns 0.0 when threshold m50 is greater than the param and 1.0 otherwise, so the text had the direction muddled. The ms conversion (m9c * constant) matches. Hot reload and travel-time keys were not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetSpaceRelationshipTuning | 0x010407c0 | 0x010407d0 | exact | src/game/SPGonzago/SPSpaceTuning.cpp:491 |
| cSpaceTuning::FUN_01040820 | 0x01040820 | 0x01040830 | exact | src/game/SPGonzago/SPSpaceTuning.cpp:315 |
| cSpaceTuning::FUN_01040870 | 0x01040870 | 0x01040880 | exact | src/game/SPGonzago/SPSpaceTuning.cpp:324 |
| cSpaceTuning::FUN_010407d0 | 0x010407d0 | 0x010407e0 | exact | src/game/SPGonzago/SPSpaceTuning.cpp:305 |
| SP::cSpaceRelationshipTuning::ReloadTuning | 0x010409b0 | 0x010409c0 | exact | src/game/SPGonzago/SPSpaceTuning.cpp:373 |
| SP::cSpaceRelationshipTuning::HandleMessage | 0x010410e0 | 0x010410f0 | exact | src/game/SPGonzago/SPSpaceTuning.cpp:450 |
| SP::cSpaceRelationshipTuning::Init | 0x01041090 | 0x010410a0 | exact | src/game/SPGonzago/SPSpaceTuning.cpp:429 |

**Living universe state and background planet simulation**

- What the game does: cSPLivingUniverse exposes the active planet, active star, planet record, home planet, universe context, and picking. The background simulator runs when the player is not on a planet: it sorts planets by distance or radius, starts and stops the simulation, and advances a planet list. StopBackgroundSim and ShutdownBackgroundSimulator tear it down. RemovePlayerColony removes a colony from the simulation. AdvanceBackgroundSim runs every frame. In space mode it calls SimulateBackground, which accumulates elapsed time and, each 1000 ms, ticks the low-LOD planets of the current star system (UpdateTerraforming and Tick). Outside space mode it updates the bodies of the solar system by a charge value from g_fBackgroundTickScale.
- What a mod could do: Read or set the active planet and star, detect when the background simulation starts or stops, or sort and list planets by distance.
- Luau API it suggests: `ribosome.space.activePlanet(); ribosome.on('space.backgroundSim.started', fn)`
- Value / difficulty: medium / medium. Access: read-field, write-field, event, call.
- Data involved: Serialized field names (reflection table): mMillisecondsSinceLastUpdate (hash 0x366df4c), mActivePlanet (0x338a74a), mpActiveStar (0x3598939), mCurrentContext (0x366e013), mRotationRateFactor (0x366e045), mPlayerEmpire (0x366e0c2), mTribeCivRelationships (0x6494431), mPlayerColonies (0x4f3cd9b).
- Trust: verification level `name-only`. The reflection table gives field names directly, which helps. Some functions come from match slices, not readable source. Not tried in game. Review note: Merged with 'Background simulation ticks for planets and solar systems' (same subsystem). Text not checked against code (name-only).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPLivingUniverse::GetActivePlanet | 0x01021260 | 0x01021110 | exact | match/slices/s01020e80/s01020e80.cpp |
| SP::cSPLivingUniverse::GetActivePlanetRecord | 0x010212a0 | 0x01021150 | exact | match/slices/s01020e80/s01020e80.cpp |
| SP::cSPLivingUniverse::GetPlayerHomePlanet | 0x01021370 | 0x01021220 | exact | src/game/SPGonzago/SPSpaceBackgroundSim.cpp:316 |
| SP::cSPLivingUniverse::SetContext | 0x010219b0 | 0x010218a0 | exact | match/slices/s01020e80/s01020e80.cpp |
| SP::cSPLivingUniverse::SetUniverseContext | 0x01021960 | 0x01021850 | exact | src/game/SPGonzago/SPSpaceBackgroundSim.cpp:344 |
| SP::cSPLivingUniverse::UpdatePicking | 0x010213b0 | 0x01021260 | exact | src/game/SPGonzago/SPSpaceBackgroundSim.cpp:328 |
| StartBackgroundSim | 0x01022580 | 0x01022470 | exact | src/game/SPGonzago/SPSpaceBackgroundSim.cpp:603 |
| StopBackgroundSim | 0x01022550 | 0x01022440 | exact | src/game/SPGonzago/SPSpaceBackgroundSim.cpp:589 |
| ShutdownBackgroundSimulator | 0x01022460 | 0x01022350 | exact | src/game/SPGonzago/SPSpaceBackgroundSim.cpp:541 |
| SortPlanetsByDistance | 0x01022510 | 0x01022400 | exact | src/game/SPGonzago/SPSpaceBackgroundSim.cpp:577 |
| SortPlanetsByRadius | 0x01022530 | 0x01022420 | exact | src/game/SPGonzago/SPSpaceBackgroundSim.cpp:583 |
| SP::cSPBackgroundSimManager::RemovePlayerColony | 0x01021ab0 | 0x010219a0 | exact | match/slices/s01021ab0/s01021ab0.cpp |
| SP::cSPMission::IsArchived | 0x01021240 | 0x010210f0 | exact | src/game/SPGonzago/SPSpaceBackgroundSim.cpp:308 |
| SimulateBackground | 0x010225d0 | 0x010224c0 | equivalent | src/game/SPGonzago/_at_01020000.cpp:288 |
| AdvanceBackgroundSim | 0x01022920 | 0x01022810 | exact | src/game/SPGonzago/_at_01020000.cpp:320 |

**Civilization conversion meter on a star**

- What the game does: UpdateCaptureBarsVisibility shows a conversion meter on a star when the comm is not active, the target is a star, and its conversion value is above a threshold while no empire holds it. The meter is created once and shut down when the condition fails. Other variants handle per-frame placement.
- What a mod could do: Read a star's conversion progress, or detect when a star is being converted.
- Luau API it suggests: `game.stars.conversionProgress(star)`
- Value / difficulty: medium / medium. Access: read-field, call.
- Data involved: Object kind 5 (star); meter class CivBar; window string key gW_CivConversionBar.
- Trust: verification level `unchecked`. Conversion value function FUN_00c8c7f0 is unnamed. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::UpdateCaptureBarsVisibility | 0x010673f0 | 0x01067400 | equivalent | src/game/SPGonzago/SPUISpace.cpp:7297 |
| SP::cSPUISpace::UpdateCaptureBars | 0x01067720 | 0x01067730 | exact | src/game/SPGonzago/SPUISpace.cpp:7384 |
| SP::cSPUISpace::UpdateCaptureBars | 0x010677b0 | 0x010677c0 | equivalent | src/game/SPGonzago/SPUISpace.cpp:7399 |

**Capture progress entries and decay**

- What the game does: AddStarToPlayerCaptureProgressList adds a timed entry for a star keyed by its enemy empire. RemoveStarFromPlayerCaptureProgressList removes one. UpdatePlayerCaptureProgressDecay walks the list each tick and, for each entry older than the capture decay time (seconds from the combat tuning), applies the star's banner value and removes the entry.
- What a mod could do: Tune how fast capture progress expires, or hook the moment an entry decays to react to a lost capture.
- Luau API it suggests: `tuning.set('capture.decaySeconds', n) ; ribosome.on('capture.decayed', fn)`
- Value / difficulty: high / medium. Access: tuning, hook, write-field, call.
- Data involved: Tuning getter GetCaptureDecayTimeS (seconds). Banner value from the star host. Timer entries of size 0x28.
- Trust: verification level `name-only`. The decay loop is exact in a slice. Not tried in the game. Review note: Judged from names; list entry size 0x28 not verified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPlayer::AddStarToPlayerCaptureProgressList | 0x00c7ba90 | 0x00c7bc30 | exact | src/game/SPGonzago/SPPlayer.cpp:4244 |
| SP::cPlayer::RemoveStarFromPlayerCaptureProgressList | 0x00c7ad40 | 0x00c7aee0 | exact | match/slices/s00c7ad40/s00c7ad40.cpp |
| SP::cPlayer::UpdatePlayerCaptureProgressDecay | 0x00c7ada0 | 0x00c7af40 | exact | match/slices/s00c7ada0/s00c7ada0.cpp |

**Add and remove embassies**

- What the game does: AddEmbassyToPlanet records a star's comm context and its avatar in the player's embassy map if not already there. RemoveEmbassyFromPlanet drops one.
- What a mod could do: Give or remove an embassy on a planet from script, for diplomacy missions.
- Luau API it suggests: `game.embassy.add(planetId) ; game.embassy.remove(planetId)`
- Value / difficulty: high / easy. Access: call, write-field.
- Data involved: Embassy map keyed by comm context. Entry has mAvatar and mUnk04 fields.
- Trust: verification level `code`. Remove function (00c77450) not read. Entry field names are guesses. Not tried in game. Review note: Read FUN_00c7ae80: inserts a map entry keyed by the star's comm context if missing, mUnk04=0 and mAvatar from the star's first banner. Matches. Remove function was not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPlayer::AddEmbassyToPlanet | 0x00c7ae80 | 0x00c7b020 | exact | src/game/SPGonzago/SPPlayer.cpp:4141 |
| SP::cPlayer::RemoveEmbassyFromPlanet | 0x00c77450 | 0x00c775f0 | exact | src/game/SPGonzago/SPPlayer.cpp:2987 |

**Embassy upkeep and relationship effects**

- What the game does: UpdateEmbassyEffects(elapsedMs) runs each tick over the embassy tree. Each embassy timer grows by elapsedMs. For an empire that is not hostile to the player, once the timer exceeds the embassy threshold from the relationship tuning, the embassy expires if the star lacks the embassy flag, otherwise the timer is reduced by the threshold and relationship event 0x580e23b (weight 1.0) is recorded between the star's empire and the player. For a hostile empire, embassy-flag entries on the star are decayed using elapsed seconds times that empire's background fighter DPS (and skipped if the star is the active planet and no universe context).
- What a mod could do: Hook the embassy relationship tick, change the threshold through tuning, or add an event when an embassy expires.
- Luau API it suggests: `tuning.set('embassy.threshold', ms) ; ribosome.on('embassy.expired', fn)`
- Value / difficulty: high / medium. Access: tuning, event, hook, call.
- Data involved: Relationship event ID 0x580e23b. Embassy threshold from GetEmbassyTuningValue on the space relationship tuning. Embassy event flag is g_nEmbassyEvent.
- Trust: verification level `code`. Hostile branch not read in full. Equivalent, not exact. Not tried in the game. Review note: Read UpdateEmbassyEffects. Non-hostile branch matches (timer over embassy threshold from relationship tuning: expire if the star lacks the embassy flag, else subtract threshold and record event 0x580e23b with weight 1.0). The hostile branch is not 'handled separately and unread': it subtracts effects scaled by the empire's background fighter DPS from each embassy flag entry on the star. The first argument to GetPlayerEmpireID is a decompile artifact.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPlayer::UpdateEmbassyEffects | 0x00c774b0 | 0x00c77650 | equivalent | src/game/SPGonzago/SPPlayer.cpp:3004 |

**Empire archetypes and personality**

- What the game does: Each empire has an archetype (Warrior, Trader, Scientist, Shaman, Bard, Zealot, Diplomat, plus a special value 8 for the player's own empire) and a trait. PickRandomPersonality picks the archetype and trait from property lists; the player-owned star uses archetype 8 with trait 0. GetPersonalityTuningID returns the tuning ID for the archetype.
- What a mod could do: Change an empire's archetype or trait, or read the personality of a rival empire to change how the AI behaves.
- Luau API it suggests: `game.empire(id).archetype() ; game.empire(id).setArchetype(n)`
- Value / difficulty: high / medium. Access: read-field, write-field, tuning.
- Data involved: Archetype names: 0 Warrior, 1 Trader, 2 Scientist, 3 Shaman, 4 Bard, 5 Zealot, 6 Diplomat; archetype property IDs 0x55500bf..0x55500f6; trait property IDs 0x2f98dae, 0x2f98db1, 0x2f98db3, 0x2f98db5; property list 0x40020b6f
- Trust: verification level `code`. Archetype names are not in the read code; the list of seven names and a trait list come from other sources and are unverified. Eight archetype property keys are read, not seven. Not tried in game. Review note: Read PickRandomPersonality: player empire gets archetype 8 trait 0; otherwise reads eight archetype entries from property list 0x40020b6f and calls FUN_00ba7320 to pick. Only eight entries (0x55500bf, cd, d5, dc, e2, e9, ee, f6) are read, matching seven named archetypes plus one more; the name mapping (Warrior..Diplomat) was not verified in code.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cEmpire::PickRandomPersonality | 0x00c35320 | 0x00c35480 | complete-not-exact | src/game/SPGonzago/SPEmpire.cpp:3157 |
| SP::cEmpire::GetPersonalityTuningID | 0x00c30e80 | 0x00c30fe0 | exact | src/game/SPGonzago/SPEmpire.cpp:1340 |
| SP::cEmpire::DebugArchetype | 0x00c30eb0 | 0x00c31010 | exact | src/game/SPGonzago/SPEmpire.cpp:1350 |

**Tribute demands, warnings, and interception**

- What the game does: An empire can demand tribute from the player. HasDemandForTributeExpired checks the deadline; EndDemandForTribute ends it. WarnPlayer and WelcomePlayer post the empire's messages. ShouldInterceptPlayer decides whether the empire intercepts the player's ship.
- What a mod could do: Read or end a tribute demand, trigger a warning or welcome, or change the interception rule.
- Luau API it suggests: `ribosome.on('empire.warned', fn(empire)) ; game.empire(id).endTribute()`
- Value / difficulty: medium / medium. Access: call, event, read-field.
- Trust: verification level `code`. Only the expiry check was read; tribute demand, warn, welcome and intercept names are unverified. Tuning offset +0x98 from header. Not tried in game. Review note: Read HasDemandForTributeExpired: elapsed ms of a relationship timer times seconds-per-ms against a tuning field at relationship tuning +0x98. Matches. The tribute amount and warnings are in other functions not read. Merged note: warning/welcome/intercept names were not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cEmpire::HasDemandForTributeExpired | 0x00c30b40 | 0x00c30ca0 | exact | src/game/SPGonzago/SPEmpire.cpp:1226 |
| SP::cEmpire::EndDemandForTribute | 0x00c32610 | 0x00c32770 | exact | src/game/SPGonzago/SPEmpire.cpp:1996 |
| SP::cEmpire::WarnPlayer | 0x00c314a0 | 0x00c31600 | exact | src/game/SPGonzago/SPEmpire.cpp:1495 |
| SP::cEmpire::WelcomePlayer | 0x00c31550 | 0x00c316b0 | exact | src/game/SPGonzago/SPEmpire.cpp:1509 |
| SP::cEmpire::ShouldInterceptPlayer | 0x00c31640 | 0x00c317a0 | equivalent | src/game/SPGonzago/SPEmpire.cpp:1530 |

**Empire money with a clamped balance**

- What the game does: DeltaEmpireMoney adds an amount to the empire money, clamping to the range 0 to 99,999,999. SetEmpireMoney clamps the same way. Money is an int32 field of the empire.
- What a mod could do: Give or take empire money from a mod (for example a reward), reading the balance for UI.
- Luau API it suggests: `game.empire(id).addMoney(n) ; game.empire(id).money()`
- Value / difficulty: high / easy. Access: read-field, write-field, call.
- Data involved: Money field at empire +0xd0; cap 99999999
- Trust: verification level `code`. Names DeltaEmpireMoney/SetEmpireMoney are inferred; source has FUN_00c31a00 / FUN_00c31a60 with raw +0xd0 access. Not tested in game. Review note: Read FUN_00c31a00 and FUN_00c31a60: clamp 0..99999999 on an int32 at empire+0xd0. The add helper first saturates then clamps again. Offset 0xd0 is read directly in both bodies, so it is consistent. Names Delta/SetEmpireMoney are inferred; the source uses FUN_ names.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cEmpire::DeltaEmpireMoney | 0x00c31a00 | 0x00c31b60 | exact | src/game/SPGonzago/SPEmpire.cpp:1680 |
| cEmpire::SetEmpireMoney | 0x00c31a60 | 0x00c31bc0 | exact | src/game/SPGonzago/SPEmpire.cpp:1695 |

**Empire home star and home planet**

- What the game does: GetHomeStar and GetHomePlanet return the empire's home. SetHomePlanet sets it. GetUFOKey and SetUFOKey read and write the UFO key used for UFO spawns.
- What a mod could do: Move an empire's home, or change the UFO key so UFO events come from a different empire.
- Luau API it suggests: `game.empire(id).homePlanet() ; game.empire(id).setHomePlanet(p)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Trust: verification level `unchecked`. Not tested in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cEmpire::GetHomeStar | 0x00c30c60 | 0x00c30dc0 | exact | src/game/SPGonzago/SPEmpire.cpp:1265 |
| SP::cEmpire::GetHomePlanet | 0x00c31730 | 0x00c31890 | exact | src/game/SPGonzago/SPEmpire.cpp:1568 |
| SP::cEmpire::SetHomePlanet | 0x00c316c0 | 0x00c31820 | exact | src/game/SPGonzago/SPEmpire.cpp:1547 |
| SP::cEmpire::GetUFOKey | 0x00c326b0 | 0x00c32810 | equivalent | src/game/SPGonzago/SPEmpire.cpp:2015 |
| SP::cEmpire::SetUFOKey | 0x00c35740 | 0x00c358a0 | exact | src/game/SPGonzago/SPEmpire.cpp:3232 |

**Hostility, alliance and enemy and ally lists**

- What the game does: IsHostileToPlayer, IsEmpireAnAlly and CacheRemoveEnemy/CacheRemoveAlly maintain relations. GetRandomEnemy and GetRandomAlly pick a random enemy or ally with a filter. IsGrob checks for the Grob empire type.
- What a mod could do: Read which empires are at war with the player, pick random allies or enemies, or change alliances.
- Luau API it suggests: `game.empire(id).isHostile() ; game.empire(id).randomEnemy() ; game.empire(id).isAlly(other)`
- Value / difficulty: high / medium. Access: call, read-field, write-field.
- Trust: verification level `name-only`. Relation caches are updated in place; changing them from a mod may need the cache rebuilt. Not tested in game. Review note: Judged from names.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cEmpire::IsHostileToPlayer | 0x00c309e0 | 0x00c30b40 | equivalent | src/game/SPGonzago/SPEmpire.cpp:1195 |
| SP::cEmpire::IsEmpireAnAlly | 0x00c31bc0 | 0x00c31d20 | exact | src/game/SPGonzago/SPEmpire.cpp:1765 |
| SP::cEmpire::GetRandomEnemy | 0x00c31a90 | 0x00c31bf0 | exact | src/game/SPGonzago/SPEmpire.cpp:1707 |
| SP::cEmpire::GetRandomAlly | 0x00c31b50 | 0x00c31cb0 | exact | src/game/SPGonzago/SPEmpire.cpp:1746 |
| SP::cEmpire::IsGrob | 0x00c308b0 | 0x00c30a10 | exact | src/game/SPGonzago/SPEmpire.cpp:1143 |
| SP::cEmpire::CacheRemoveEnemy | 0x00c327a0 | 0x00c32900 | exact | src/game/SPGonzago/SPEmpire.cpp:2051 |
| SP::cEmpire::CacheRemoveAlly | 0x00c32830 | 0x00c32990 | exact | src/game/SPGonzago/SPEmpire.cpp:2082 |

**Empire growth simulator rules (behavior definitions from text)**

- What the game does: cEmpireGrowthSim scores candidate stars for expansion. Behavior rules are written as ArgScript text (value, action type, color, and modifiers for nearMe, nearEnemy, nearNeutral, nearAlly, relationship) and parsed into three rule sets. Five action types are recognized by hashed name (sIndexFromAction). A turn-based TakeTurn step applies the rules; min and max time and forced turn counts come from properties.
- What a mod could do: Change how empires expand: add or tune the behavior rules, weights for star colors and relationships, or the turn timing.
- Luau API it suggests: `ribosome.empire.setRules(mode, {'Behavior Definition ...'}) ; game.empire.growthWeights()`
- Value / difficulty: medium / medium. Access: tuning, read-field, write-field, call.
- Data involved: Behavior rule command name 'Behavior Definition'; args -color, -nearMe, -nearEnemy, -nearNeutral, -nearAlly, -relationship; property IDs 0x429d68c (min time), 0x429d69c (max time), 0x56e61e5 (forced turns), 0x553cc31 (star color weights), 0x553cc32 (relationship modifiers), 0x56e61e1..0x56e61e3 (rule sets); action name hashes 0x599f0502, 0x0ac4aeed, 0x4edcc2bf, 0x92d53411, 0xd1476d98
- Trust: verification level `code`. Only sIndexFromAction was read. Rule parsing flags and property IDs unverified. Editing the behavior text is a data (property) change rather than a script-hook one. Not tried in game. Review note: Read sIndexFromAction: FNV1 hash of the action string mapped to 0..4 with default 0; five action types match. The ArgScript flags and property IDs were not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::sIndexFromAction | 0x00fe8aa0 | 0x00fe8930 | exact | src/game/SPGonzago/SPEmpireGrowthSim.cpp:487 |
| SP::cEmpireGrowthSim::FillOutBehaviorRules | 0x00feab10 | 0x00fea9a0 | complete-not-exact | src/game/SPGonzago/SPEmpireGrowthSim.cpp:970 |
| SP::BehaviorRule::BehaviorRule | 0x00fea960 | 0x00fea7f0 | exact | src/game/SPGonzago/SPEmpireGrowthSim.cpp:904 |
| SP::BehaviorRule::Execute | 0x00feaa70 | 0x00fea900 | exact | src/game/SPGonzago/SPEmpireGrowthSim.cpp:951 |
| SP::cEmpireGrowthSim::SetWeightsForAction | 0x00fe8b00 | 0x00fe8990 | exact | src/game/SPGonzago/SPEmpireGrowthSim.cpp:503 |
| SP::cEmpireGrowthSim::GetScore | 0x00fe8f70 | 0x00fe8e00 | equivalent | src/game/SPGonzago/SPEmpireGrowthSim.cpp:603 |
| SP::cEmpireGrowthSim::TakeTurn | 0x00fe9580 | 0x00fe9410 | equivalent | - |
| SP::cEmpireGrowthSim::OnTick | 0x00fea510 | 0x00fea3a0 | equivalent | src/game/SPGonzago/SPEmpireGrowthSim.cpp:778 |
| SP::sGetCandidateStarList | 0x00fe8c50 | 0x00fe8ae0 | exact | src/game/SPGonzago/SPEmpireGrowthSim.cpp:545 |
| SP::cEmpireGrowthSim::GetStatString | 0x00fe89f0 | 0x00fe8880 | exact | match/slices/s00fe89f0/s00fe89f0.cpp |

**Galaxy-scale wars, alliances and empire awareness**

- What the game does: UpdateEmpires and UpdateEmpireAlliancesAndWars run the galaxy-scale empire logic: who is at war or allied and how that changes. FindEmpiresNearPlayerColonies finds empires near the player's colonies. UpdateAwareness and AdjustAwareness track an awareness level, which GetAwarenessLevel reports.
- What a mod could do: Read how aware the galaxy is of the player; trigger a war event when awareness passes a value; list empires next to the player's colonies.
- Luau API it suggests: `game.galaxy.awareness(); ribosome.on('awareness.changed', fn)`
- Value / difficulty: high / medium. Access: read-field, write-field, hook, event.
- Data involved: Awareness value on the universe object; the function at 010107b0 is named cRewardTierOwner::GetRewardTier in the source comment (line 1473) and GetAwarenessLevel in the batch: confirm which before using the name.
- Trust: verification level `code`. 010107b0 is documented in the source as GetRewardTier (0..3 thresholds, player vs other), not GetAwarenessLevel; confirm before naming. The wars/alliances functions are matched slices not read in review. Not tried in game. Review note: Read the source comment at 010107b0: it is cRewardTierOwner::GetRewardTier (reward tiers 0 to 3 from progress thresholds, own vs other), not GetAwarenessLevel. The batch's dev name is likely a mislabel. Other functions not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSimulatorUniverse::UpdateEmpires | 0x010137b0 | 0x01013650 | partial | src/game/SPGonzago/SPSimulatorUniverse.cpp:1671 |
| SP::cSimulatorUniverse::UpdateEmpireAlliancesAndWars | 0x010134d0 | 0x01013370 | exact | match/slices/s010134d0/s010134d0.cpp |
| SP::cSimulatorUniverse::FindEmpiresNearPlayerColonies | 0x010129c0 | 0x01012860 | exact | match/slices/s010129c0/s010129c0.cpp |
| SP::cSimulatorUniverse::UpdateAwareness | 0x01013ba0 | 0x01013a40 | equivalent | src/game/SPGonzago/SPSimulatorUniverse.cpp:1779 |
| SP::cSimulatorUniverse::AdjustAwareness | 0x01013a70 | 0x01013910 | complete-not-exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:1745 |
| SP::cSimulatorUniverse::GetAwarenessLevel | 0x010107b0 | 0x01010650 | exact | src/game/SPGonzago/SPSimulatorUniverse.cpp:1473 |

**Check whether the player owns a star**

- What the game does: cSPSimulatorSpaceGame::PlayerHasStarOf walks the star list of the space game and returns true if any star's record matches the record of the given empire reference.
- What a mod could do: Ask whether the player holds a given star or empire, for a mod condition.
- Luau API it suggests: `game.space.playerHasStar(empireId) -> bool`
- Value / difficulty: low / easy. Access: call.
- Data involved: mStarList; StarNode mpRecord
- Trust: verification level `code`. The name says player but the argument is any empire reference; the caller was not checked. Review note: Read PlayerHasStarOf: walks mStarList comparing node record to the empire ref's record. Small helper.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPSimulatorSpaceGame::PlayerHasStarOf | 0x00fff270 | 0x00fff110 | exact | src/game/SPGonzago/_at_00ffe860.cpp:63 |

**Empire ownership of stars and planets**

- What the game does: ChangeStarEmpireOwnership moves a star to another empire. AddStar, AddPlanet and RemoveStar update the empire's star and planet lists and the star graph (UpdateStarGraph). SetSpecies sets the empire's species. Colonized checks (HasColonizedPlanet, HasColonizedStar) are read from these lists. GetColonizedPlanets returns the list.
- What a mod could do: Give a star or planet to an empire (conquest, events), read colonized planets, or set an empire's species.
- Luau API it suggests: `game.empire(id).giveStar(star) ; game.empire(id).colonized() ; ribosome.on('star.owner_changed', fn(star, old, new))`
- Value / difficulty: high / medium. Access: call, read-field, write-field, event.
- Data involved: Star and planet lists in empire fields (+0x5c, +0x60, +0x70, +0x74); species set through SetSpecies
- Trust: verification level `code`. Star graph and RemoveStar are complete-not-exact. Field offsets are from the decompile. Not tested in game. Review note: Read ChangeStarEmpireOwnership: it takes the star record and the NEW OWNER AVATAR (not an empire id), looks up both empires via the star manager, calls RemoveStar on the old and AddStar on the new, updates posse members and refreshes comm contexts. Strong hook for conquest-style mods, but call with real avatar pointers.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::ChangeStarEmpireOwnership | 0x00c35240 | 0x00c353a0 | exact | src/game/SPGonzago/SPEmpire.cpp:3129 |
| SP::cEmpire::AddStar | 0x00c341a0 | 0x00c34300 | equivalent | src/game/SPGonzago/SPEmpire.cpp:2626 |
| SP::cEmpire::AddPlanet | 0x00c34e70 | 0x00c34fd0 | exact | src/game/SPGonzago/SPEmpire.cpp:2991 |
| SP::cEmpire::RemoveStar | 0x00c34ee0 | 0x00c35040 | complete-not-exact | src/game/SPGonzago/SPEmpire.cpp:3005 |
| SP::cEmpire::UpdateStarGraph | 0x00c349e0 | 0x00c34b40 | complete-not-exact | src/game/SPGonzago/SPEmpire.cpp:2899 |
| SP::cEmpire::SetSpecies | 0x00c33690 | 0x00c337f0 | exact | src/game/SPGonzago/SPEmpire.cpp:2393 |
| SP::cEmpire::GetColonizedPlanets | 0x00c344f0 | 0x00c34650 | equivalent | src/game/SPGonzago/SPEmpire.cpp:2753 |
| SP::cEmpire::HasColonizedPlanet | 0x00c308e0 | 0x00c30a40 | exact | src/game/SPGonzago/SPEmpire.cpp:1149 |
| SP::cEmpire::HasColonizedStar | 0x00c31470 | 0x00c315d0 | exact | src/game/SPGonzago/SPEmpire.cpp:1485 |

**Peace price for ending a war**

- What the game does: GetPeacePriceForPlayer sums five parts: a relationship part, a capture-difference part, an enemy-size part (enemy star count), a player-size part (own star count), and an elapsed-seconds part for how long the war has run. The total is scaled by a factor read from the enemy's star record. Each factor comes from the economy tuning.
- What a mod could do: Change what the AI asks for peace, or read the current price for a UI.
- Luau API it suggests: `game.war.peacePrice(a, b) ; tuning.set('peace.capFactor', n)`
- Value / difficulty: high / easy. Access: call, tuning, read-field.
- Data involved: Economy tuning getters: peace price elapsed-seconds factor, player-size factor, enemy-size factor, capture factor, relationship factor. Star record properties 0x686e2a4 and 0x686e2a8 scale the total. Returns -1 when there is no war.
- Trust: verification level `code`. Equivalent, not byte-exact (the sum is rebuilt from the lifted code). Not tried in the game. Review note: Read GetPeacePriceForPlayer: sum of relationship, capture delta, enemy star count, player star count and elapsed seconds, each times an economy-tuning factor, then scaled by a property read from the enemy star record (0x686e2a4/0x686e2a8). Returns -1 when no war record. Field offsets (mInt50, mInt54) are decompile guesses. Hooking the return value changes the price directly.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPlayer::GetPeacePriceForPlayer | 0x00c76800 | 0x00c769a0 | equivalent | src/game/SPGonzago/SPPlayer.cpp:2633 |
| SP::cPlayer::GetPlayerWarElapsedSeconds | 0x00c769b0 | 0x00c76b50 | exact | src/game/SPGonzago/SPPlayer.cpp:2670 |

**Surrender test**

- What the game does: TestPlayerWarVictory decides whether the enemy empire surrenders. It returns false with no war record or no progress. An enemy with no stars ends the war but the call still returns false. Otherwise the limit is clamped to progress plus enemy star count and the fraction 1 - progress/limit is tested against the war-surrender threshold (combat tuning) in the usual case; a chance read from a star-record property (0x682ede3, or 0x682f155 in the single-star case) is compared with a random roll.
- What a mod could do: Change when an enemy surrenders, or force a victory from a script.
- Luau API it suggests: `game.war.testVictory(empireId) ; tuning.set('war.surrenderThreshold', x)`
- Value / difficulty: high / medium. Access: call, tuning, hook.
- Data involved: Tuning getter GetWarSurrenderThreshold. Property 0x682ede3 holds the chance. War event record fields mnProgress, mnBaseline, mnLimit.
- Trust: verification level `code`. Only the first part of the body was read; the rest of the chance logic was not checked. Not tried in the game. Review note: Read TestPlayerWarVictory. Corrections: returns false if no war record or progress<=0; enemy with zero stars ends the war via NoteWarEndedWithPlayer but still returns false; the limit is clamped to progress+enemy stars; the threshold check is only applied when limit==1 or star count!=1, otherwise a different star-record property (0x682f155) gives the chance. Result is a random roll against that chance. Whole body was read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPlayer::TestPlayerWarVictory | 0x00c784c0 | 0x00c78660 | equivalent | src/game/SPGonzago/SPPlayer.cpp:3514 |

**War start, end and reset**

- What the game does: NoteWarStartedWithPlayer records an entry keyed by the enemy empire ID: each side's star count at war start, captured counts at zero, and a restarted war timer. It then signals game event 0x5763207. NoteWarEndedWithPlayer clears the war record. ResetWarDataWithPlayer does both.
- What a mod could do: Hook war start and end, read how many stars each side had when the war began, or reset a war from script.
- Luau API it suggests: `ribosome.on('war.started', fn) ; ribosome.on('war.ended', fn)`
- Value / difficulty: medium / easy. Access: event, hook, read-field, call.
- Data involved: War record fields: mEnemyEmpireID, mEnemyCaptured, mPlayerCaptured, mEnemyStartStars, mPlayerStartStars, mTimer. Event 0x5763207 signalled on war start.
- Trust: verification level `code`. Event ID meaning is inferred from the signal call. Not tried in the game. Review note: Read the three functions. Start writes enemy id, start star counts, zero captured counts, restarts the timer, signals 0x5763207; Reset is End then Start. The war record here is mWarData (a different container from the mWars map used by the peace price code); the enemy id is read at raw offset +0x84 of the other player. Value lowered: useful but narrow.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPlayer::NoteWarStartedWithPlayer | 0x00c7bd40 | 0x00c7bee0 | exact | src/game/SPGonzago/SPPlayer.cpp:4401 |
| SP::cPlayer::NoteWarEndedWithPlayer | 0x00c78450 | 0x00c785f0 | exact | src/game/SPGonzago/SPPlayer.cpp:3496 |
| SP::cPlayer::ResetWarDataWithPlayer | 0x00c7be30 | 0x00c7bfd0 | exact | src/game/SPGonzago/SPPlayer.cpp:4421 |

**War victory message**

- What the game does: DoPlayerWarVictory finds the empire by ID, takes its political ID and its home planet's comm context, and sends a comm message through the comm manager using two fixed message IDs.
- What a mod could do: Replace the victory message or hook it to reward the player.
- Luau API it suggests: `ribosome.on('war.victory', fn)`
- Value / difficulty: medium / easy. Access: hook, event, message.
- Data involved: Comm message IDs 0xc8fbf7d7 and 0xabd09746.
- Trust: verification level `name-only`. Not tried in the game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPlayer::DoPlayerWarVictory | 0x00c75520 | 0x00c756c0 | exact | src/game/SPGonzago/SPPlayer.cpp:2166 |

**Relationship counters and attributes**

- What the game does: The relationship manager's attribute table lists five serialized fields: relationship, friendlyCount, numBefriended, numKilled and lastAbilityMode. Each has a name hash and XML and binary read and write functions.
- What a mod could do: Read how many times the player befriended or killed a species, or how often each empire was friendly. Write the values to test a mod.
- Luau API it suggests: `ribosome.species.relationship(speciesId, 'numKilled')`
- Value / difficulty: low / easy. Access: read-field, write-field.
- Data involved: Attribute names and hashes: relationship 0xd358c5eb, friendlyCount 0xd358c5ec, numBefriended 0xb3855529, numKilled 0x739aab32, lastAbilityMode 0x33b214ec. Offsets 0, 4, 8, 0xc, 0x10.
- Trust: verification level `code`. Attribute meanings are from their names. Not tried in game. Review note: Read the attribute table: five fields with names and hashes confirmed. It is data layout only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E207 | 0x013249a0 | 0x013249a0 | exact | src/game/SPGonzago/SPSpeciesRelationshipManager.cpp:126 |

**Community reaction to a non-player object**

- What the game does: SP_DoCommunityReaction checks whether an object's empire is the current player's. If it is not, it looks up up to three related reference objects by type ID (including a city's civilization) and applies a reaction at the given scale and position through a helper outside this batch. Nothing happens when the scale is zero or the object is the player's.
- What a mod could do: Trigger a community reaction (relationship change) from script, or hook it to react when a non-player object is affected.
- Luau API it suggests: `game.relationship.communityReaction(obj, scale, pos)`
- Value / difficulty: medium / medium. Access: call, hook.
- Data involved: Type IDs 0x901f1362, 0x4f396a66, 0xee9b2232 used for lookups.
- Trust: verification level `name-only`. The effect of the outside helper FUN_00ff51f0 is not read here. Not tried in the game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::DoCommunityReaction | 0x00ff5270 | 0x00ff5120 | exact | src/game/SPGonzago/SPRelationshipHelper.cpp:39 |

**Relationship event hooks used by combat and contact**

- What the game does: Relationship events are recorded through the relationship manager. Space mode records 0x526e53c (kill of a community's unit, +1.0) and 0x5b6cf09 (contact, +1.0), and reads 0x5f62736 to avoid duplicates. BldCombatant::TakeDamage records 0x526e501 (+1.0) when a combat damage hits an enemy during a space game. These event IDs are the knobs for how much a kill or contact moves diplomacy.
- What a mod could do: Change the diplomatic gain for kills or first contact, or add mod-defined relationship events.
- Luau API it suggests: `game.relations.event_gain('kill'); game.relations.record(a, b, event, amount)`
- Value / difficulty: medium / medium. Access: tuning, write-field, event.
- Data involved: Relationship events 0x526e53c, 0x5b6cf09, 0x5f62736, 0x526e501. Relationship record fields: owner ID, player political ID, event ID, value.
- Trust: verification level `code`. The event IDs are hashes; their names are inferred from their use. Changing gains may affect other systems that read the same relationship record. Not tried in game. Review note: Checked the call sites. 0x526e53c is recorded in a space-mode handler for community unit kills, 0x5b6cf09 on first contact (only if neither contact nor 0x5f62736 exists yet), 0x526e501 via RecordFoughtEnemyEvent in BldCombatant::TakeDamage when damage>0, the attacker differs from the owner and the game mode is space. IDs are hash constants inlined at each call, so changing gains means hooking RecordEvent, not editing a table. Meanings are inferred from context.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::HandleMessage | 0x00fdfbc0 | 0x00fdfbb0 | equivalent | - |
| BldCombatant::TakeDamage | 0x00bcf6f0 | 0x00bcf860 | equivalent | src/game/SPGonzago/SPBuildings.cpp:2890 |

**Star empire lookup by id**

- What the game does: cStarManager::GetEmpireByID returns the empire for an id from the star manager's empire map, or 0 for the sentinel id. GetByFieldID does the same for the current field id.
- What a mod could do: Look up an empire record from a script-visible id, for example to read a rival's state.
- Luau API it suggests: `game.empire(id) returns the empire handle or nil`
- Value / difficulty: medium / easy. Access: call, read-field.
- Data involved: Empire map keyed by empire id; sentinel 0xffffffff
- Trust: verification level `name-only`. Returns a raw pointer in the decompile; a wrapper must keep the lifetime safe. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cStarManager::GetEmpireByID | 0x00ba9370 | 0x00ba94c0 | exact | src/game/SPGonzago/_at_00ba0000.cpp:4181 |
| cStarManager::GetByFieldID | 0x00ba93b0 | 0x00ba9500 | exact | src/game/SPGonzago/_at_00ba0000.cpp:4192 |

**Star search criteria and star item lookup**

- What the game does: StarSearchCriteria holds acceptable star types (default 0x1fff), acceptable solar tech (0x3f), misc filters and a maximum radius. cStarManager::FindStarItem looks up a star item in the item map by an id.
- What a mod could do: Build star searches with custom filters for a map or a scripted goal, and find the star item for an id.
- Luau API it suggests: `game.stars.search({types = 0x1fff, maxRadius = 500})`
- Value / difficulty: medium / medium. Access: call, read-field.
- Data involved: StarSearchCriteria fields: acceptableStarTypes 0x1fff, acceptableSolarTech 0x3f, maxRadius at +0x10
- Trust: verification level `name-only`. Filter bit meanings are not named. Only the constructor defaults were read. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| StarSearchCriteria::StarSearchCriteria | 0x00ba6880 | 0x00ba69d0 | exact | src/game/SPGonzago/_at_00ba0000.cpp:3219 |
| cStarManager::FindStarItem | 0x00bb5b50 | 0x00bb5cf0 | exact | src/game/SPGonzago/_at_00bb4f30.cpp:132 |

**Star system generation: five bodies per star with fixed kinds**

- What the game does: cStarManager::GenerateStarField creates the bodies of a star system: body 0 (kinds 5, 2, 1, with orbit and spin set up), body 1 (kinds 2, 4, 1), body 2 (kinds 3, 0, 1, with a special satellite descriptor 0x6334d0ad), body 3 (kinds 2, 0, 1) and body 4 (kinds 1, 2, 0). BuildPlanet splits a requested feature amount between two bounds using the random generator.
- What a mod could do: Change what kinds of planets a star system holds, by hooking the body kinds or the satellite descriptor, or by reading the generated bodies.
- Luau API it suggests: `ribosome.on('star.generate', fn(star)) ; game.stars.bodies(star)`
- Value / difficulty: medium / hard. Access: hook, read-field.
- Data involved: Body kind triples (5,2,1), (2,4,1), (3,0,1), (2,0,1), (1,2,0); satellite descriptor 0x6334d0ad with 0xaf
- Trust: verification level `name-only`. The meaning of each kind number is not named. Star generation may run lazily, so timing is unclear. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cStarManager::GenerateStarField | 0x00ba8830 | 0x00ba8980 | equivalent | src/game/SPGonzago/_at_00ba0000.cpp:3998 |
| cStarManager::BuildPlanet | 0x00ba8c40 | 0x00ba8d90 | equivalent | src/game/SPGonzago/_at_00ba0000.cpp:4069 |
| RandomConeDirection | 0x00ba8650 | 0x00ba87a0 | equivalent | src/game/SPGonzago/_at_00ba0000.cpp:3961 |

**Player partial and full capture of a star**

- What the game does: DoesStarHavePartialPlayerCapture (FUN_00c8bb00) returns true when any building on the star's districts is owned by the player's empire and has a value above zero. The helpers c8b820 (reset items of a given size, set id to -1 and value to 0), c8b920 (checks if every building in a node has the given size and a value at or above a threshold), and c8ba00 (checks every building has the same value and size) are the full-capture checks.
- What a mod could do: Ask if the player holds a star; react when a star is fully captured; reset a star's captured buildings.
- Luau API it suggests: `star.playerHasCapture(); ribosome.on('star.captured', fn)`
- Value / difficulty: medium / medium. Access: call, read-field, event.
- Data involved: Empire id via SP::GetPlayerEmpireID; threshold g_13ec4d0.
- Trust: verification level `name-only`. The capture events themselves are elsewhere; these are predicates. Some branch meanings are inferred. Not tested. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::DoesStarHavePartialPlayerCapture | 0x00c8bb00 | 0x00c8bc90 | exact | src/game/SPGonzago/SPStar.cpp:679 |
| c8b820 (reset captured items) | 0x00c8b820 | 0x00c8b9b0 | exact | src/game/SPGonzago/SPStar.cpp:603 |
| c8b920 (full capture check) | 0x00c8b920 | 0x00c8bab0 | exact | src/game/SPGonzago/SPStar.cpp:629 |
| c8ba00 (uniform capture check) | 0x00c8ba00 | 0x00c8bb90 | exact | src/game/SPGonzago/SPStar.cpp:653 |

### Economy, trading, spice and resources

Trading with NPC stores, trade routes, spice, rare commodities, loot, bundles and herds. (20 capabilities.)

**Per-tick spice production formula**

- What the game does: CalculateSpice computes one planet's spice production: a base rate from the economy multiplier (per second scaled), a homeworld multiplier or a planet-index scale (4.5 divided by index for planets past index 4), a storage multiplier when a storage flag is set, a per-colony cap from the colony tuning, and a clamp so the total does not exceed the cap. The result is limited by an existing stock value unless a flag says otherwise. UpdatePlanetSpiceProduction (no source file recorded) drives it.
- What a mod could do: Scale spice income per planet or per colony, or hook the result to add bonuses.
- Luau API it suggests: `ribosome.hook('planet.spiceProduction', fn) ; tuning.set('spice.maxPerColony', n)`
- Value / difficulty: medium / medium. Access: call, tuning, hook.
- Data involved: Tuning getters (names from the lifted code): max spice per colony, spice production multiplier, homeworld multiplier, storage multiplier. Storage bonus uses a flag bit 0x400 on the space game object.
- Trust: verification level `name-only`. The formula comes from machine-shaped lifted C in a slice, so the reading is approximate. The meaning of some parameters (param7, param8, param10) is guessed. Not tried in the game. Review note: Lifted slice, not read. Judged from the finding's own caveats; value lowered to medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::`anonymous namespace'::CalculateSpice | 0x00c71f00 | 0x00c720a0 | exact | match/slices/s00c71bf0/s00c71bf0.cpp |
| SP::cPlanet::UpdatePlanetSpiceProduction | 0x00c72190 | 0x00c72330 | equivalent | - |

**Spend spice from colonies**

- What the game does: SpiceToPickup walks the colonies on a planet and spends up to the requested amount of city value (negative amounts add a fixed bonus first). It returns the amount actually spent. Each city's value is reduced in place.
- What a mod could do: Charge or refund spice for a mission, a purchase or a pickup, and read the amount that was really available.
- Luau API it suggests: `game.spice.spend(amount, planetId) -> spent`
- Value / difficulty: medium / medium. Access: call, write-field.
- Data involved: Uses city value (GetValue/AddValue on city data). Negative input adds a constant from a float in the data segment.
- Trust: verification level `code`. Equivalent, not byte-exact. The constant added for negative input is not named in this source. Not tried in the game. Review note: Checked body: it walks cities, spends city value, adds a data-segment constant for negative input. Matches. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::SpiceToPickup | 0x00c705c0 | 0x00c70760 | equivalent | src/game/SPGonzago/SPPlanet.cpp:9895 |

**Loot drops: money amount, artifact spawn and event**

- What the game does: DropLoot picks a money amount uniformly between a min and max (from tuning, by weapon level), clamped to that range. It converts the amount to a count (round of amount times 0.04, times 25), writes a record into the planet's record list, spawns an artifact with a drop-to-ground locomotion, and posts event 0xa9cf08ea with the audio result. Loot is worth money only when the chance check passes.
- What a mod could do: Change loot size, add extra drops, react when loot lands (event), or spawn custom artifacts with the same path.
- Luau API it suggests: `ribosome.on('space.lootDropped', fn(planet, amount)); ribosome.tuning.combat.set('loot.ufoChance', 0.5)`
- Value / difficulty: high / medium. Access: tuning, event, call.
- Data involved: Event 0xa9cf08ea (loot dropped, with audio result). Record type tag 0x2cb59744 in the loot record. Money count = round(amount * 0.04) * 25.
- Trust: verification level `code`. DropLoot is equivalent, not exact. The 0.04 and 25 factors are hard-coded. Not tried in game. Review note: Checked start of DropLoot: it uses the planet record, empire lookup and tuning; remaining details (event 0xa9cf08ea, 0.04 and 25) not re-read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::DropLoot | 0x0102ba30 | 0x0102ba40 | equivalent | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:1328 |
| SP::cSPSpaceCombatTuning::GetLootMinMoneyDrop | 0x01029f60 | 0x01029f70 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:683 |
| SP::cSPSpaceCombatTuning::GetLootMaxMoneyDrop | 0x01029fd0 | 0x01029fe0 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:696 |
| SP::cSPSpaceCombatTuning::GetLootUFOMoneyChance | 0x0102a1d0 | 0x0102a1e0 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:709 |
| SP::cSPSpaceCombatTuning::GetLootCityMinMoneyDrop | 0x0102a230 | 0x0102a240 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:722 |
| SP::cSPSpaceCombatTuning::GetLootCityMaxMoneyDrop | 0x0102a2a0 | 0x0102a2b0 | exact | src/game/SPGonzago/SPSpaceCombatUtilities.cpp:735 |
| SP::cSPSpaceCombatTuning::GetLootBomberMoneyChance | 0x0102a040 | 0x0102a050 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetLootRaiderMoneyChance | 0x0102a090 | 0x0102a0a0 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetLootDefenderMoneyChance | 0x0102a0e0 | 0x0102a0f0 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetLootInterceptorMoneyChance | 0x0102a130 | 0x0102a140 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetLootThiefMoneyChance | 0x0102a180 | 0x0102a190 | exact | match/synth/vcall_float_default_global_type13.cpp |
| SP::cSPSpaceCombatTuning::GetLootCityMoneyChance | 0x0102a310 | 0x0102a320 | exact | match/synth/vcall_float_default_global_type13.cpp |

**Game bundles: resource containers and state**

- What the game does: A game bundle is a resource stack with a state machine. ComputeState derives a state from fields; IsState0Or4 and IsState234 test groups of states; Set12c134 sets a float; GetFieldValues returns a packed state. Containers sum amounts (GetTotalAmount), find a bundle at a position, and remove items. GetBundleCapacity reports a capacity per bundle type.
- What a mod could do: Read how much of a resource is stored, add or remove bundles, or change capacity limits for a bundle type.
- Luau API it suggests: `game.bundles(container).total(); game.bundles.capacity(type)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Data involved: packed state values; bundle fields at 0x12c, 0x134; capacity lookup by bundle id
- Trust: verification level `unchecked`. State numbering is not named. The meaning of 0x12c and 0x134 fields is inferred, so verify before exposing writes. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cGameBundle::ComputeState | 0x00c35b60 | 0x00c35cc0 | exact | src/game/SPGonzago/_at_00c30000.cpp:948 |
| cGameBundle::IsState0Or4 | 0x00c35d20 | 0x00c35e80 | exact | src/game/SPGonzago/_at_00c30000.cpp:1012 |
| cGameBundle::IsState234 | 0x00c35d40 | 0x00c35ea0 | exact | src/game/SPGonzago/_at_00c30000.cpp:1019 |
| cGameBundle::Set12c134 | 0x00c35b20 | 0x00c35c80 | exact | src/game/SPGonzago/_at_00c30000.cpp:941 |
| cGameBundle::GetFieldValues | 0x00c35e70 | 0x00c35fd0 | exact | src/game/SPGonzago/_at_00c30000.cpp:1060 |
| cGameBundleContainer::GetTotalAmount | 0x00cee380 | 0x00cee4e0 | exact | match/slices/s00cedff0/s00cedff0.cpp |
| cGameBundleContainer::GetBundle | 0x00cee330 | 0x00cee490 | exact | match/slices/s00cedff0/s00cedff0.cpp |
| cGameBundleContainer::RemoveItem | 0x00cee650 | 0x00cee7b0 | exact | match/slices/s00cedff0/s00cedff0.cpp |
| cGameBundleContainer::GetBundleCapacity | 0x00c06340 | 0x00c064a0 | exact | src/game/SPGonzago/_at_00c00000.cpp:1314 |

**Trade and space trading hooks in missions**

- What the game does: The biosphere herbivore bonus calls space trading (SpaceTrading()->FUN_0103dcc0) and the game (FUN_01005d80), so missions drive trade state directly.
- What a mod could do: Trigger trade changes from missions, or hook space trading after a bonus.
- Luau API it suggests: `game.trade.refresh()`
- Value / difficulty: low / medium. Access: call, hook.
- Data involved: SpaceTrading(); cSpaceGame::FUN_01005d80
- Trust: verification level `unchecked`. Only the call site is seen; trade logic is elsewhere. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPMissionBiosphere::TriggerHerbivoreBonus (trade hook) | 0x00c4da10 | 0x00c4db40 | exact | src/game/SPGonzago/_at_00c40000.cpp:728 |

**Amount and price computation for space trades, with the diplomatic category factor**

- What the game does: EconomyTuning::ComputeAmount reads a float array property (id 0x5e90ecf) and picks a factor by index from f0102f820 (the diplomatic category of the player and the target empire). It takes the player inventory budget (current versus max), adds the values of space nouns of type 3, multiplies by the factor, rounds up, and caps the amount by the player empire value divided by the factor. cSPSpaceEconomyTuning::f0102f8d0 does the same with property 0x5e8fcdd and the inventory max minus current as budget. Category helper f0102f820 (merged): player empire returns 1 if the active planet is not the home planet else 0; other empires return 2 if they can contact the player, else by relationship level 0 or 1 -> 5, 3 or 4 -> 3, otherwise 4.
- What a mod could do: Change trade or offer amounts, make a faction price more or less generous, read the amount a trade would give before it happens, or set a cap for a given diplomatic state.
- Luau API it suggests: `game.space.tradeAmount(empireId) -> number, game.tuning.space.get('economy') ; ribosome.on('space.tradeComputed', fn)`
- Value / difficulty: medium / medium. Access: read-field, tuning, call.
- Data involved: Property ids 0x5e90ecf and 0x5e8fcdd (float arrays, indexed by diplomatic category); inventory fields mfMax, mfCurrent; RoundUp on amount times factor
- Trust: verification level `code`. The cap uses FUN_00c30cb0 on the player empire, unnamed (probably money). The amount computation uses inventory fields mField540 and mSub.GetValue() whose meaning is inferred; the budget described as 'max minus current' is not confirmed. Not tried in game. Review note: Read EconomyTuning::ComputeAmount. Reads float array 0x5e90ecf and picks the factor by diplomatic category (f0102f820, though the decompile passes the wrong argument type). Amount is the player inventory current value difference plus values of type-3 nouns; result = RoundUp(amount*factor), capped by a limit from FUN_00c30cb0 divided by factor. The cap source is not 'player empire value' with certainty; the function name is unknown (possibly money). Other function f0102f8d0 not read in detail. Merged the diplomatic-category finding (f0102f820), whose code was also read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EconomyTuning::ComputeAmount | 0x01030b70 | 0x01030b80 | equivalent | src/game/SPGonzago/_at_01030000.cpp:353 |
| cSPSpaceEconomyTuning::f0102f8d0 | 0x0102f8d0 | 0x0102f8e0 | equivalent | src/game/SPGonzago/_at_01020000.cpp:678 |
| SP::GetSpaceEconomyTuning | 0x0102f810 | 0x0102f820 | exact | src/game/SPGonzago/_at_01020000.cpp:725 |
| f0102f820 | 0x0102f820 | 0x0102f830 | exact | src/game/SPGonzago/_at_01020000.cpp:648 |

**Empire-scaled building values with home-world multiplier**

- What the game does: FUN_00bcd480_(empireID, fallback, value) returns fallback unless the game mode is 0x1654c05 and the empire is the player's. For the player it returns value divided by a divisor: the economy tuning's home-world building multiplier when the active planet is the player's home planet, otherwise 1. Wrappers FUN_00bcde40, FUN_00bcde70, FUN_00bcdea0 pass fixed constant pairs.
- What a mod could do: Change how much a building produces or pays on the player's home world, or add a multiplier for other empires.
- Luau API it suggests: `game.economy.home_world_building_multiplier; ribosome.hook('building.output', fn(empire, value))`
- Value / difficulty: medium / medium. Access: tuning, hook.
- Data involved: Home-world building multiplier from the economy tuning (GetHomeWorldBuildingMultiplier). Default constants at DAT_0169c0fc, DAT_0169c100, DAT_0169c07c, DAT_0169c080.
- Trust: verification level `code`. Constants DAT_0169c0fc/100/07c/080 not read, so what the values represent (output, cost, health) is unknown. Not tried in game. Review note: Read FUN_00bcd480_ and wrappers. Correction: in space mode (mode 0x1654c05) if the empire is the player's, returns value / divisor, where divisor is the home-world building multiplier only when the active planet is the home planet (else 1); for any other empire it returns the fallback argument.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00bcde40 (wrapper to FUN_00bcd480_) | 0x00bcde40 | 0x00bcdfb0 | exact | src/game/SPGonzago/SPBuildings.cpp:2431 |
| FUN_00bcd480_ (empire-scaled value) | 0x00bcd480 | 0x00bcd5f0 | exact | src/game/SPGonzago/SPBuildings.cpp:2130 |

**Herd refill and animal count**

- What the game does: SpawnAnimalsIfUnderfilled does nothing while the herd is enabled. Otherwise it computes how many animals are missing (head count minus current count minus tail) and spawns that many of the herd's species near the nest, or near the herd when there is no nest, using the per-species percent-babies value. OnAnimalRemoved handles a removed animal.
- What a mod could do: Make herds respawn faster or slower, keep a herd at a fixed size, or react to animals being removed from a herd.
- Luau API it suggests: `game.herds(h).spawnIfUnderfilled(); ribosome.on('herd.animalRemoved', fn)`
- Value / difficulty: high / easy. Access: call, hook, event, write-field.
- Data involved: Herd head and tail counts; species key mSpeciesKey; spawn helper FUN_00c09fa0
- Trust: verification level `code`. Early return on mbEnabled looks inverted by name; check the flag's real meaning before relying on it. Herd/nest code is also used outside space. Not tried in game. Review note: Read SpawnAnimalsIfUnderfilled. It returns early when mbEnabled is set (flag name may be inverted), computes count = head - current - tail, and spawns that many via FUN_00c09fa0 at the nest or herd position. Herd code is in the shared nest system used on planets, not only in the space stage.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cHerd::SpawnAnimals | 0x00c6b540 | 0x00c6b6e0 | exact | src/game/SPGonzago/SPNest.cpp:1899 |
| SP::cHerd::OnAnimalRemoved | 0x00c6b440 | 0x00c6b5e0 | exact | src/game/SPGonzago/SPNest.cpp:1859 |
| SP::cHerd::GetPercentBabies | 0x00c69f80 | 0x00c6a120 | exact | match/slices/s00c69f80/s00c69f80.cpp |

**Herd species profile and archetype setup**

- What the game does: GetProfileForGeneration returns the species profile for a generation index. InitFromDefinition and UpdateFromArchetype build a herd from its definition (species archetype from the species manager at FUN_004e0050), and EnsureProfiles fills the profile list. SetupEggs creates the herd's eggs by count.
- What a mod could do: Give a herd a different species or generation mix, or create herds from a definition in a script.
- Luau API it suggests: `game.herds(h).setSpecies(key)`
- Value / difficulty: high / medium. Access: call, write-field.
- Data involved: Species archetype lookup FUN_004e0050; herd update entry 00c6d7c0
- Trust: verification level `unchecked`. Code read only, not tested in game. The archetype and generation logic is inferred from the names of the called helpers. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cHerd::GetProfileForGeneration | 0x00c6abf0 | 0x00c6ad90 | exact | src/game/SPGonzago/SPNest.cpp:1544 |
| SP::cHerd::InitFromDefinition | 0x00c6e8f0 | 0x00c6ea90 | equivalent | src/game/SPGonzago/SPNest.cpp:2281 |
| SP::cHerd::UpdateFromArchetype | 0x00c6e200 | 0x00c6e3a0 | exact | match/slices/s00c6d7c0/s00c6d7c0.cpp |
| cHerd::EnsureProfiles | 0x00c6e120 | 0x00c6e2c0 | exact | match/slices/s00c6d7c0/s00c6d7c0.cpp |
| SP::cHerd::Update | 0x00c6d7c0 | 0x00c6d960 | exact | match/slices/s00c6d7c0/s00c6d7c0.cpp |

**Herd watering hole and guard locations**

- What the game does: FindWateringHole searches for the nearest water near the herd, and GetWateringHolePosition returns the stored spot. GuardLocation and ClaimEmptyGuardLocation manage guard spots for a herd, and ComputeHerdLocations builds the list of herd locations.
- What a mod could do: Move a herd's water or guard spots, read where a herd drinks, or place guards.
- Luau API it suggests: `game.herds(h).wateringHole()`
- Value / difficulty: medium / medium. Access: read-field, call, write-field.
- Data involved: Water search via FindClosestWater (0xb8bb70)
- Trust: verification level `unchecked`. Code read only, not tested in game. GuardLocation and ClaimEmptyGuardLocation were read only from the batch TSV, not from source. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cHerd::FindWateringHole | 0x00c6b5b0 | 0x00c6b750 | exact | src/game/SPGonzago/SPNest.cpp:1917 |
| SP::cHerd::GetWateringHole | 0x00c6bdc0 | 0x00c6bf60 | exact | src/game/SPGonzago/SPNest.cpp:1956 |
| SP::cHerd::GuardLocation | 0x00c6b660 | 0x00c6b800 | complete-not-exact | - |
| SP::cHerd::ClaimEmptyGuardLocation | 0x00c6b8e0 | 0x00c6ba80 | equivalent | - |
| SP::cHerd::ComputeHerdLocations | 0x00c6cbf0 | 0x00c6cd90 | equivalent | src/game/SPGonzago/SPNest.cpp:2079 |

**Money effect display**

- What the game does: sUpdateMoneyEffect updates a money effect shown on the space view (for example when money is gained or spent).
- What a mod could do: Show a custom money or reward effect in space.
- Luau API it suggests: `ribosome.space.showMoneyEffect(amount)`
- Value / difficulty: low / medium. Access: call.
- Trust: verification level `name-only`. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::sUpdateMoneyEffect | 0x01036af0 | 0x01036b00 | equivalent | src/game/SPGonzago/SPSpaceGfx.cpp:1119 |

**Rare commodity groups and collections**

- What the game does: IsItemARare checks whether an item is a rare commodity. AddRareCommodity adds a rare to the player's set, and IsRareGroupComplete checks whether a group is complete. RefreshRareGroups rebuilds the groups. MarkRareFound records a rare as found. ConsiderBuyingRareGroup decides whether an NPC buys a complete group (partly recovered).
- What a mod could do: Add new rare commodities or groups, reward completing a group, or read which rares are found.
- Luau API it suggests: `ribosome.space.rareFound(id); ribosome.space.rareGroupComplete(group)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Data involved: Rare trade type 0xb978c47a. Rare groups come from the game's property manager (PropertyManager lookups in FUN_0103a930).
- Trust: verification level `name-only`. ConsiderBuyingRareGroup is partial. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::IsItemARare | 0x0103a3c0 | 0x0103a3d0 | exact | src/game/SPGonzago/SPSpaceTrading.cpp:2592 |
| SP::cSPSpaceTrading::AddRareCommodity | 0x0103aa00 | 0x0103aa10 | equivalent | src/game/SPGonzago/SPSpaceTrading.cpp:2778 |
| SP::cSPSpaceTrading::IsRareGroupComplete | 0x0103ac70 | 0x0103ac80 | equivalent | src/game/SPGonzago/SPSpaceTrading.cpp:2833 |
| SP::cSPSpaceTrading::RefreshRareGroups | 0x01040220 | 0x01040230 | equivalent | src/game/SPGonzago/SPSpaceTrading.cpp:4675 |
| SP::cSPSpaceTrading::ConsiderBuyingRareGroup | 0x0103d580 | 0x0103d590 | partial | - |

**Spice piles, spice selling and spice buying**

- What the game does: BuildSpiceCommodities builds spice items for sale. RefreshNPCSpiceCosts reprices NPC spice. AddCitySpicePile and AddTradeRouteSpice put spice into the world from cities and trade routes. CollectSpicePile lets the player pick up a spice pile. ConsiderSellingSpice and ConsiderBuyingSpice decide whether an NPC buys or sells spice, using the interplanetary drive as a condition for selling.
- What a mod could do: Change spice prices, add spice sources, or react when spice is collected or sold.
- Luau API it suggests: `ribosome.space.spawnSpice(planet, n); ribosome.on('space.spiceCollected', fn(n))`
- Value / difficulty: medium / medium. Access: write-field, call, hook.
- Data involved: Spice trade type 0x82af541. Interplanetary drive item check (kItemInterplanetaryDrive) gates selling spice. Tuning keys for spice production are in the economy finding.
- Trust: verification level `name-only`. ConsiderBuyingSpice is complete but not byte-identical. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceTrading::BuildSpiceCommodities | 0x0103c940 | 0x0103c950 | exact | src/game/SPGonzago/SPSpaceTrading.cpp:3658 |
| SP::cSPSpaceTrading::RefreshNPCSpiceCosts | 0x0103cd00 | 0x0103cd10 | equivalent | src/game/SPGonzago/SPSpaceTrading.cpp:3760 |
| SP::cSPSpaceTrading::AddCitySpicePile | 0x0103ad50 | 0x0103ad60 | equivalent | src/game/SPGonzago/SPSpaceTrading.cpp:2855 |
| SP::cSPSpaceTrading::AddTradeRouteSpice | 0x0103af90 | 0x0103afa0 | exact | src/game/SPGonzago/SPSpaceTrading.cpp:2907 |
| SP::cSPSpaceTrading::CollectSpicePile | 0x0103fe90 | 0x0103fea0 | exact | src/game/SPGonzago/SPSpaceTrading.cpp:4635 |
| SP::cSPSpaceTrading::ConsiderSellingSpice | 0x0103e6e0 | 0x0103e6f0 | equivalent | src/game/SPGonzago/SPSpaceTrading.cpp:4216 |
| SP::cSPSpaceTrading::ConsiderBuyingSpice | 0x0103d9b0 | 0x0103d9c0 | complete-not-exact | - |

**Trade route manager: add, remove, progress and rewards**

- What the game does: The trade route manager stores routes in a tree keyed by a pair of IDs. AddTradeRoute (partly recovered) adds one, RemoveTradeRoute and RemoveAllTradeRoutesFromSystem remove them. UpdateTradeRoutes advances them each tick. MarkRouteInDetectableRange marks a route as visible. SystemHasTradeRouteWithPlayer, GetPlayerProgressOnTradeRoute, ResetPlayerProgressOnTradeRoute and GetNumberOfPlayerTradeRoutes report and reset the player's progress.
- What a mod could do: Read the player's trade route count and progress, reset progress, create or remove routes, or react when a route is removed.
- Luau API it suggests: `ribosome.space.tradeRoutes.count(); ribosome.space.tradeRoutes.resetProgress(routeId)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Data involved: Route key is a pair of unsigned ints (eastl map key). Route data type cTradeRouteData with Read and Write at 01037b50 and 01037ae0.
- Trust: verification level `name-only`. AddTradeRoute is partial. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSpaceTradeRouteManager::RemoveTradeRoute | 0x01038300 | 0x01038310 | exact | src/game/SPGonzago/SPSpaceTradeRouteManager.cpp:668 |
| SP::cSpaceTradeRouteManager::RemoveAllTradeRoutesFromSystem | 0x010383a0 | 0x010383b0 | exact | src/game/SPGonzago/SPSpaceTradeRouteManager.cpp:687 |
| SP::cSpaceTradeRouteManager::AddTradeRoute | 0x010393a0 | 0x010393b0 | partial | src/game/SPGonzago/SPSpaceTradeRouteManager.cpp:704 |
| SP::cSpaceTradeRouteManager::UpdateTradeRoutes | 0x01038410 | 0x01038420 | equivalent | - |
| SP::cSpaceTradeRouteManager::MarkRouteInDetectableRange | 0x01037c30 | 0x01037c40 | exact | src/game/SPGonzago/SPSpaceTradeRouteManager.cpp:389 |
| SP::cSpaceTradeRouteManager::SystemHasTradeRouteWithPlayer | 0x01037dd0 | 0x01037de0 | exact | src/game/SPGonzago/SPSpaceTradeRouteManager.cpp:470 |
| SP::cSpaceTradeRouteManager::GetPlayerProgressOnTradeRoute | 0x01037e40 | 0x01037e50 | exact | src/game/SPGonzago/SPSpaceTradeRouteManager.cpp:486 |
| SP::cSpaceTradeRouteManager::ResetPlayerProgressOnTradeRoute | 0x01037eb0 | 0x01037ec0 | exact | src/game/SPGonzago/SPSpaceTradeRouteManager.cpp:506 |
| SP::cSpaceTradeRouteManager::GetNumberOfPlayerTradeRoutes | 0x01037f20 | 0x01037f30 | exact | src/game/SPGonzago/SPSpaceTradeRouteManager.cpp:526 |

**Trade routes drawn on the minimap**

- What the game does: draw_trade_routes draws the route objects from the game data vector (key 0x2b8a4e7) on the minimap, skipping routes of kind 1, and only for routes with more than one point. Routes are drawn with a road icon image. The function is skipped in modes 0x1654c01 and 0x1654c02.
- What a mod could do: Read trade routes from script. Change which routes show on the minimap and how. Add a custom route display.
- Luau API it suggests: `game.trade.routes() / ribosome.hook('cSPUIMinimapWin::draw_trade_routes', fn)`
- Value / difficulty: medium / medium. Access: read-field, hook.
- Data involved: Route vector game data key 0x2b8a4e7. Route kind field mRouteKind (1 is skipped). Road icon image mpRoadIconImage. Mode IDs 0x1654c01 and 0x1654c02.
- Trust: verification level `name-only`. Read from the decompiled C++ only; not tested in the game. The meaning of route kind 1 (the skip) and the trade system itself are not in this batch. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIMinimapWin::draw_trade_routes | 0x00e10e30 | 0x00e10e10 | equivalent | src/game/SPGonzago/SPUIMinimapWin.cpp:3614 |

**NPC stores, prices and trade execution**

- What the game does: cSPSpaceTrading keeps NPC stores (cNPCStore) with inventories. GetUserItem and GetNPCItem return entries of the current trade lists, FindStoreItem finds the largest-count stock matching an item in the current store, GetTradeBalance sums the item values of both lists (user negative, NPC positive). CreateNPCInventory fills a store, PerformTrade applies the trade to the player inventory and posts event 0xd12f991e and a spice event, AddCommodityToInventory adds items, and HandleMessage clears store entries on messages 0x4445d43 and 0x4445d44.
- What a mod could do: Change what NPCs sell and buy, what they pay, react to trades, or add a new NPC store.
- Luau API it suggests: `ribosome.on('trade.performed', fn(items, profit)); ribosome.trade.npc('SomeNPC').inventory()`
- Value / difficulty: high / medium. Access: hook, event, read-field, call.
- Data involved: Trade type keys in item property lists: 0x34f1a4f (trade type); spice trade type 0x82af541; rare commodity trade type 0xb978c47a. Message IDs 0x4445d43 and 0x4445d44 (NPC store cleanup). Events 0xd12f991e (trade log) and 0x4f2e9db (feedback, not verified).
- Trust: verification level `code`. PerformTrade and HandleMessage are equivalent, not exact. Event 0x4f2e9db is an unverified guess and should be dropped if not confirmed. Not tried in game. Review note: Dev names do not match the source comments: 01039ab0 is GetUserItem, 01039ad0 is GetNPCItem, 01039c00 is FindStoreItem, 01039ca0 is GetTradeBalance (not GetNPCGiving/GetNPCGetting/GetTradeProfit/FindNPCItem). CreateNPCInventory, PerformTrade (posts log 0xd12f991e, spice event, tool and badge handling), HandleMessage (0x4445d43/44) exist as described. Rely on addresses and source names.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceTrading::GetNPCGiving | 0x01039ab0 | 0x01039ac0 | exact | src/game/SPGonzago/SPSpaceTrading.cpp:2377 |
| SP::cSPSpaceTrading::GetNPCGetting | 0x01039ad0 | 0x01039ae0 | exact | src/game/SPGonzago/SPSpaceTrading.cpp:2385 |
| SP::cSPSpaceTrading::GetTradeProfit | 0x01039ca0 | 0x01039cb0 | exact | src/game/SPGonzago/SPSpaceTrading.cpp:2437 |
| SP::cSPSpaceTrading::FindNPCItem | 0x01039c00 | 0x01039c10 | exact | src/game/SPGonzago/SPSpaceTrading.cpp:2420 |
| SP::cNPCStore::cNPCStore | 0x0103cf20 | 0x0103cf30 | exact | src/game/SPGonzago/SPSpaceTrading.cpp:3802 |
| SP::cSPSpaceTrading::CreateNPCInventory | 0x0103e8e0 | 0x0103e8f0 | equivalent | src/game/SPGonzago/SPSpaceTrading.cpp:4259 |
| SP::cSPSpaceTrading::PerformTrade | 0x0103eff0 | 0x0103f000 | equivalent | src/game/SPGonzago/SPSpaceTrading.cpp:4379 |
| SP::cSPSpaceTrading::HandleMessage | 0x0103a7d0 | 0x0103a7e0 | equivalent | src/game/SPGonzago/SPSpaceTrading.cpp:2701 |
| SP::cSPSpaceTrading::AddCommodityToInventory | 0x0103fc10 | 0x0103fc20 | equivalent | src/game/SPGonzago/SPSpaceTrading.cpp:4584 |
| SP::cSPSpaceTrading::ShutdownGonzagoSubsystem | 0x0103dd20 | 0x0103dd30 | exact | src/game/SPGonzago/SPSpaceTrading.cpp:3997 |

**Space trading window: NPC and player item lists**

- What the game does: Opening space trading creates an NPC inventory from the planet, sets the middle panel, registers message handlers, and shows the trade cursor once. Items are added from the NPC and user inventories. Clicking an item calls ModifyTrade on the space trading system with the item and a user or NPC flag, then refreshes the tooltip.
- What a mod could do: Read the planet's trade stock, add items to the NPC list, or react when a trade happens.
- Luau API it suggests: `game.trade.npcItems(planet); ribosome.on('trade.opened', fn)`
- Value / difficulty: high / medium. Access: call, event, read-field.
- Data involved: Message 0x4c70cc0 on open; item control ranges 0x10000-0x11000 (user), 0x20000-0x21000 (NPC); tooltip window 0x51a37b8; trade cursor ID 0x8af87c97 / 0xb1b104 / 0x3629f036; NPC creation via SpaceTrading CreateNPCInventory(planet).
- Trust: verification level `name-only`. ModifyTrade arguments and price rules are not read. Trade logic lives in the space trading system, not in this file. Code reading only; not tried in game. Review note: Judged from names and signatures; source not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpaceTrading::FUN_01077630 (open trading) | 0x01077630 | 0x01077660 | exact | src/game/SPGonzago/SPUISpaceTrading.cpp:1802 |
| cSPUISpaceTrading::Fn10759C0 (trade item action) | 0x010759c0 | 0x010759f0 | equivalent | src/game/SPGonzago/SPUISpaceTrading.cpp:1031 |
| SP::cSPUISpaceTrading::AddNPCItems | 0x01076a00 | 0x01076a30 | exact | src/game/SPGonzago/SPUISpaceTrading.cpp:1504 |
| SP::cSPUISpaceTrading::AddUserItems | 0x01076a60 | 0x01076a90 | exact | src/game/SPGonzago/SPUISpaceTrading.cpp:1516 |
| SP::cSPUISpaceTrading::BuildStock | 0x01076b00 | 0x01076b30 | exact | src/game/SPGonzago/SPUISpaceTrading.cpp:1537 |
| SP::cSPUISpaceTrading::DoMessage | 0x01076b80 | 0x01076bb0 | equivalent | src/game/SPGonzago/SPUISpaceTrading.cpp:1555 |
| SP::cSPUISpaceTrading::Deactivate | 0x01075ef0 | 0x01075f20 | exact | src/game/SPGonzago/SPUISpaceTrading.cpp:1185 |

**Trade route activation between planet nouns**

- What the game does: cSPPlanetNoun::Activate records a relationship between two planet-level nouns in a tree keyed by log id. When the two nouns are on different continents (checked with the planet model's continent lookup) and the flag is 0, it chooses a route flag (2 when either position is at the origin, otherwise a computed route using city centers). It is the path that connects trade and transport between planets.
- What a mod could do: Force a trade route between two cities, or react when a route is created. The cheat for making trade routes calls this path for every trade game-data object.
- Luau API it suggests: `game.trade.connect(cityA, cityB)`
- Value / difficulty: medium / hard. Access: call, hook.
- Data involved: Log ids via VGETID(mpLog590); tree mTree570; position mPos32c; continent lookup via PlanetModel.
- Trust: verification level `name-only`. Status is complete-not-exact, and the meaning of flag values 0 and 2 is inferred. Read from code only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlanetNoun::Activate | 0x00be1340 | 0x00be1490 | complete-not-exact | src/game/SPGonzago/SPCity.cpp:9015 |
| SP::cCommandMakeTradeRoutes::Execute | 0x00cee1c0 | 0x00cee320 | exact | src/game/SPGonzago/SPCityGameCheatManager.cpp:183 |

**Establish trade route order and trade-with-city order**

- What the game does: EstablishTradeRouteOrder_Tick moves a vehicle along a route and checks the exits. It ends with messages such as '(31) TR: path failure', '(32) TR: bad city', '(34)/(35) TR: already exists', and '(36) TR: unknown exit'. TradeWithCityOrder_Activate and _Tick start and run the trade with a city.
- What a mod could do: Read or create trade routes, or react when a route is set up or fails.
- Luau API it suggests: `ribosome.on('trade.routeEstablished', fn(vehicle, city)); game.trade.routes()`
- Value / difficulty: medium / hard. Access: hook.
- Data involved: Messages '(19) trade: no city', '(20) trade: no city'
- Trust: verification level `name-only`. Route data structures are not fully traced. Code reading only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::VehicleTree::EstablishTradeRouteOrder_Tick | 0x00dca100 | 0x00dca090 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3676 |
| SP::VehicleTree::TradeWithCityOrder_Activate | 0x00dcc750 | 0x00dcc6e0 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4168 |
| SP::VehicleTree::TradeWithCityOrder_Tick | 0x00dcc830 | 0x00dcc7c0 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4206 |

**Trade window opens modal and pauses game time**

- What the game does: cTradeUI::Activate builds the trade layout once, sets a window to modal with a second window in mode 2. cUITradingActivity::Deactivate increments a game time pause gate (ID 0x04bf38a7) and sets the owner on each trading window. FUN_00e1dbd0 ends the modal and shuts the layout down. SetMission connects the trade to a mission.
- What a mod could do: Detect when the trade window opens or closes, or read the time pause gate used by trading.
- Luau API it suggests: `ribosome.on('trade.open' | 'trade.close', fn)`
- Value / difficulty: low / easy. Access: hook, event, call.
- Data involved: Pause gate ID 0x04bf38a7; trade window IDs 0x07d4c266, 0x07d4de46; layout key 0x40464100, 0x05b598fa.
- Trust: verification level `code`. Gap IDs are game-internal. Not tested in game. Review note: Read the three functions: Activate builds the layout once and sets modal; Deactivate increments pause gate 0x4bf38a7 and sets window owners. Small UI helper.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cTradeUI::Activate | 0x00e1dae0 | 0x00e1dac0 | exact | src/game/SPGonzago/_at_00e10000.cpp:1468 |
| cUITradingActivity::Deactivate | 0x00e1db60 | 0x00e1db40 | exact | src/game/SPGonzago/_at_00e10000.cpp:1485 |
| cUITradingActivity::SetMission | 0x00e1dc80 | 0x00e1dc60 | exact | src/game/SPGonzago/_at_00e10000.cpp:1536 |

### Planets, terraforming, colonies, stars and solar systems

Planet terraforming scores and tiers, colony growth, solar system and star generation and tuning, nests and eggs, transitions between scales. (37 capabilities.)

**Planet impostor creation from the banner property list**

- What the game does: CFeedbackStore::FUN_00de6f20 runs for a planet key the first time. It copies a property list from the star manager's banner group, sets the list's key and id, inserts the key into a tree, builds a GGE planet object from the list, and attaches it to the planet impostor manager.
- What a mod could do: Hook planet creation for the galaxy view, or change the planet properties before they are attached.
- Luau API it suggests: `ribosome.on('galaxy.planetAdded', fn(planetKey))`
- Value / difficulty: medium / medium. Access: hook, event, write-field.
- Data involved: Property list size 0x1b0; planet object size 0x1c8; allocation name 'Simulator/GGE'.
- Trust: verification level `unchecked`. Meaning of the property list entries is not read. Not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CFeedbackStore::FUN_00de6f20 (add galaxy planet) | 0x00de6f20 | 0x00de6ed0 | exact | src/game/SPGonzago/_at_00de0000.cpp:1440 |
| ReadWorldMap | 0x00de7200 | 0x00de71b0 | exact | src/game/SPGonzago/_at_00de0000.cpp:1508 |

**UFO celebration, UFO transition and the planet-to-space game changes**

- What the game does: StartUFOCelebration runs the sequence when the player's UFO is celebrated on a planet (it can be started from a city). StartCVG2SPG and EndCVG2SPG move between the planet and the space game views. ShowUFOForTransition shows the UFO during the switch.
- What a mod could do: Trigger a custom celebration or cut-scene when a mission completes; run code on entering or leaving a planet's full-detail mode.
- Luau API it suggests: `game.planet.startCelebration(city); ribosome.on('planet.transition', fn)`
- Value / difficulty: medium / medium. Access: hook, call, event.
- Data involved: CVG2SPG transition flags; UFO celebration takes a city pointer.
- Trust: verification level `unchecked`. Source only. Two functions carry the same dev name (one from the comment at 2657 and one at 2963), so the one called from the no-arg path was not separated with certainty. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimPlanetHighLOD::StartUFOCelebration | 0x00ff65f0 | 0x00ff64a0 | complete-not-exact | src/game/SPGonzago/SPSimulatorPlanet.cpp:2657 |
| SP::cSPSimPlanetHighLOD::StartUFOCelebration | 0x00ff74f0 | 0x00ff73a0 | exact | src/game/SPGonzago/SPSimulatorPlanet.cpp:2963 |
| SP::cSPSimPlanetHighLOD::StartCVG2SPG | 0x00ff5ee0 | 0x00ff5d90 | equivalent | src/game/SPGonzago/SPSimulatorPlanet.cpp:2420 |
| SP::cSPSimPlanetHighLOD::EndCVG2SPG | 0x00ff6190 | 0x00ff6040 | exact | src/game/SPGonzago/SPSimulatorPlanet.cpp:2486 |

**City population growth rule from tribe and combat state**

- What the game does: DetermineCityGrowth reads a city's combat state and a sum of five per-tribe counts, then returns a growth amount. DoGrowthSim applies it for a city and OnTick runs it each tick. The counts are gathered by a helper (FUN_00ff5410) that was not read.
- What a mod could do: Change how fast cities grow, or make growth depend on a custom condition, by hooking the growth decision.
- Luau API it suggests: `ribosome.hook('growth.decide', fn) returning a replacement growth value`
- Value / difficulty: medium / medium. Access: hook, call, write-field.
- Data involved: CCityGrow struct; five-bucket counts from a helper; combat-state virtual call.
- Trust: verification level `code`. Source only. The growth formula is only partly read; the five counts were not named. Not tested in game. Review note: Checked DetermineCityGrowth start: it calls a combat-state vtable slot and sums counts; the growth formula is only partly visible. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cColonySimulator::DetermineCityGrowth | 0x00ff5510 | 0x00ff53c0 | equivalent | src/game/SPGonzago/SPSimulatorColony.cpp:127 |
| SP::cColonySimulator::DoGrowthSim | 0x00ff5720 | 0x00ff55d0 | exact | src/game/SPGonzago/SPSimulatorColony.cpp:192 |
| SP::cColonySimulator::OnTick | 0x00ff5840 | 0x00ff56f0 | exact | src/game/SPGonzago/SPSimulatorColony.cpp:242 |

**Terraform score, planet type and liquid level calculation**

- What the game does: GetTerraformPlanetType maps a float to a planet type id (2, 3, 1, 5 or 4) by fixed bands. TerraDistClass gives a 0 to 3 class from distance to the planet center. CalculateTerraformScore and CalculateLiquidLevel compute how well a face or point suits water, ice, vacuum and heat, using the tuned thresholds. CalculateTerraformLevel and CalculateWaterScoreRange give the terraform level bands.
- What a mod could do: Read the terraform score or planet type for a planet, predict whether a terraform change will make water or lava, or chart the terraform state. A mod could pick a planet type from a score.
- Luau API it suggests: `game.planet.terraformType(value) / game.planet.terraformScore(x, y)`
- Value / difficulty: medium / easy. Access: call, read-field.
- Data involved: Planet type ids returned: 1, 2, 3, 4, 5. Lava threshold 0.85 default. Radii defaults 0.3, 0.2, 0.1.
- Trust: verification level `code`. Read from source only; not run in game. The TSV marks FUN_00fc2040 as the lifted exact version; the hand-written one in SPTerrainTerraform.cpp is not byte-exact. Meaning of the planet type numbers is inferred from the code, not from a name table. Review note: Checked GetTerraformPlanetType: bands <0.1 ->2, <0.4 ->3, <0.6 ->1, <lava threshold ->5, else 4. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetTerraformPlanetType | 0x00fc1fd0 | 0x00fc1f90 | exact | src/game/SPTerrain/SPTerrainTerraform.cpp:77 |
| SP::CalculateTerraformLevel | 0x00fc2080 | 0x00fc2040 | exact | src/game/SPTerrain/SPTerrainTerraform.cpp:111 |
| SP::CalculateWaterScoreRange | 0x00fc20e0 | 0x00fc20a0 | equivalent | src/game/SPTerrain/SPTerrainTerraform.cpp:124 |
| SP::CalculateLiquidLevel | 0x00fc2300 | 0x00fc22c0 | exact | src/game/SPTerrain/SPTerrainTerraform.cpp:172 |
| SP::CalculateTerraformScore | 0x00fc2040 | 0x00fc2000 | exact | match/slices/s00fc2040/s00fc2040.cpp |

**Terraform tier from planet terrain values and species count**

- What the game does: A terraform tier is computed from two planet record fields (unk_b0, unk_b4) through TerraDistClass. A tier is available when the planet has at least tier times 3 species entries (or profile entries when a flag is clear). The active planet's terraform value can be checked against a threshold. Changing the terrain height floors the value 0.8 below the top, and a change posts message 0x45fe992.
- What a mod could do: Read how terraformed a planet is, require a tier before allowing an action, or react when terraforming changes the terrain.
- Luau API it suggests: `game.planet.terraformTier(planet); ribosome.on('planet.terraformed', fn)`
- Value / difficulty: medium / medium. Access: read-field, call, message.
- Data involved: PlanetRecord fields unk_b0 and unk_b4 (tier inputs), mFlags bit 0x800, species list at mSpeciesIdsBegin/End (12-byte entries), profile list at mProfilesBegin/End, profile field 0x608. Message 0x45fe992 posted on terrain change. Effect message pair 0xc4875746 and 0x131a9f54 on terraform event.
- Trust: verification level `code`. TerraDistClass body not read, so the tier scale is unknown. Terrain height math in FUN_00bbcf00 is partly read. Field names are placeholders. Code reading only; not tried in game. Review note: Checked: PlanetTerraformDist returns TerraDistClass(r->unk_b0, r->unk_b4). The offsets are placeholder fields. Tier scale not read. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| PlanetTerraformDist | 0x00bbc670 | 0x00bbc7e0 | exact | src/game/SPGonzago/SPUISpace.cpp:6207 |
| PlanetTerraformAtLeast | 0x00bbc6a0 | 0x00bbc810 | exact | src/game/SPGonzago/SPUISpace.cpp:6216 |
| FUN_00bbce40 (tier available from species count) | 0x00bbce40 | 0x00bbcfb0 | exact | src/game/SPGonzago/SPUISpace.cpp:6397 |
| FUN_00bbcda0 (count check) | 0x00bbcda0 | 0x00bbcf10 | exact | src/game/SPGonzago/SPUISpace.cpp:6372 |
| FUN_00bbce00 (species count check) | 0x00bbce00 | 0x00bbcf70 | exact | src/game/SPGonzago/SPUISpace.cpp:6387 |
| TObj::FUN_00bbcf00 (terrain height update and terraform effect) | 0x00bbcf00 | 0x00bbd070 | exact | src/game/SPGonzago/SPUISpace.cpp:6431 |

**Terraform values set on the planet state manager**

- What the game does: SetTerraformValues clamps two inputs to 0 to 1, combines them with a stored offset, and updates the planet's terraform state. RefreshTerraformValues and TerrainStateMgr::SetTerrainTypes push the results into the planet render state. SetTerrainTypes stores the terrain type and dead terrain type pair and refreshes the ramp texture.
- What a mod could do: Set a planet's terrain type and dead-terrain type, or the terraform progress, from a mod. Could drive scripted planet transformations.
- Luau API it suggests: `game.planet.setTerrainTypes(terrainType, deadTerrainType)`
- Value / difficulty: medium / medium. Access: write-field, call.
- Data involved: Fields mTerrainType and mDeadTerrainType in planetary parameters.
- Trust: verification level `unchecked`. Read from source only; not tried in game. The stored offset and what the terraform values drive visually need in-game confirmation. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTerrainStateMgr::SetTerraformValues | 0x00fbddb0 | 0x00fbdd80 | exact | src/game/SPTerrain/SPTerrainStateMgr.cpp:1130 |
| SP::cTerrainStateMgr::SetTerrainTypes | 0x00fbd880 | 0x00fbd850 | exact | src/game/SPTerrain/SPTerrainStateMgr.cpp:991 |

**Terraforming forces and the planet heightfield in the low-detail sim**

- What the game does: The low-detail planet sim keeps a heightfield updated from the terrain sphere, computes terraform forces for the planet, and steps a bullseye physics model that pushes terrain. These run as part of the planet update.
- What a mod could do: Read the terraforming state for a UI; change the terraform force model for a mod-defined terraform tool.
- Luau API it suggests: `ribosome.hook('terraform.forces', fn)`
- Value / difficulty: medium / hard. Access: hook, call.
- Trust: verification level `unchecked`. Source only. Physics constants not read; behaviour of the bullseye model not traced. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSimPlanetLowLOD::UpdateHeightFieldFromTerrainSphere | 0x00c7f060 | 0x00c7f200 | equivalent | src/game/SPGonzago/SPSimPlanetLowLOD.cpp:1195 |
| SP::cSimPlanetLowLOD::CalculateTerraformForces | 0x00c7f5b0 | 0x00c7f750 | equivalent | src/game/SPGonzago/SPSimPlanetLowLOD.cpp:1424 |
| SP::cSimPlanetLowLOD::StepBullseyePhysics | 0x00c7fab0 | 0x00c7fc50 | equivalent | src/game/SPGonzago/SPSimPlanetLowLOD.cpp:1548 |

**Update planets, binaries, comets and hit spheres in a solar system**

- What the game does: UpdatePlanets and UpdatePlanet step each planet's orbit and state. InitBinarySystem sets up a two-star system and its suffix naming; InitComets sets up the comets; Init and Update run the system each frame; ActivateHitSpheres and ActivateGraphics turn the selection spheres and drawing on and off. UpdatePlanetEffects adds the planet and star effects.
- What a mod could do: Hook each frame of a solar system; turn hit spheres off for a cut-scene; add a visual effect to a planet.
- Luau API it suggests: `ribosome.on('solar.update', fn); game.solar.setHitSpheres(false)`
- Value / difficulty: medium / medium. Access: hook, call, event.
- Data involved: Serialized names mStar1, mStar2, mCelestialBodies, mPlanets.
- Trust: verification level `unchecked`. Source only. Name mismatch: the comment at 00c85200 names this InitBinarySystem(WString*) while the batch dev name is SolarSystem::Rename, and 00c85540 is GetBinarySuffix in the comment but InitBinarySystem in the batch. Check the binary before naming it in an API. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSolarSystem::UpdatePlanets | 0x00c85380 | 0x00c85510 | exact | src/game/SPGonzago/SPSolarSystem.cpp:1880 |
| SP::cSolarSystem::UpdatePlanet | 0x00c84d60 | 0x00c84ef0 | complete-not-exact | src/game/SPGonzago/SPSolarSystem.cpp:1759 |
| SP::cSolarSystem::InitBinarySystem | 0x00c85540 | 0x00c856d0 | complete-not-exact | src/game/SPGonzago/SPSolarSystem.cpp:1914 |
| SP::cSolarSystem::Update | 0x00c86390 | 0x00c86520 | equivalent | src/game/SPGonzago/SPSolarSystem.cpp:2106 |
| SP::cSolarSystem::Init | 0x00c86760 | 0x00c868f0 | equivalent | src/game/SPGonzago/SPSolarSystem.cpp:2178 |
| SP::cSolarSystem::ActivateHitSpheres | 0x00c83fd0 | 0x00c84160 | exact | src/game/SPGonzago/SPSolarSystem.cpp:1540 |
| SP::cSolarSystem::ActivateGraphics | 0x00c86c70 | 0x00c86e00 | equivalent | src/game/SPGonzago/SPSolarSystem.cpp:2274 |
| SP::cSolarSystem::UpdatePlanetEffects | 0x00c84950 | 0x00c84ae0 | exact | src/game/SPGonzago/SPSolarSystem.cpp:1677 |

**Star radius, mass, rotation rate and temperature by star type**

- What the game does: GetStarRadius, GetStarMass, GetStarRotationRate and GetStarTemperature return values for a star type. Their numbers come from the default and per-type constants and from star properties (InitTuning reads them by ID from a property table).
- What a mod could do: Make a custom star type or change star sizes and temperatures; read the star values for a UI or for scripts that depend on star size.
- Luau API it suggests: `game.star.radius(type); game.star.mass(type); game.star.temperature(type)`
- Value / difficulty: medium / easy. Access: tuning, read-field, call.
- Data involved: Star property IDs read in InitTuning: 0x4c66e1e4, 0x4c66e1ec, 0x4c66e1ee (table 0x74d2735b); default star property 0x1106d054 (table 0x2ae0c7e); a property read as GetProperty(0x383cd8d) for star type.
- Trust: verification level `code`. Source only. The per-type constants were not read. The value mapping for star types 2 and 3 is shown in the source but the other types were not checked. Review note: Checked GetStarRadius start: a switch on star type with default and per-type globals.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSolarSystem::GetStarRadius | 0x00c84120 | 0x00c842b0 | exact | src/game/SPGonzago/SPSolarSystem.cpp:1567 |
| SP::cSolarSystem::GetStarMass | 0x00c841a0 | 0x00c84330 | exact | src/game/SPGonzago/SPSolarSystem.cpp:1588 |
| SP::cSolarSystem::GetStarRotationRate | 0x00c842a0 | 0x00c84430 | exact | src/game/SPGonzago/SPSolarSystem.cpp:1621 |
| SP::cSolarSystem::GetStarTemperature | 0x00c84310 | 0x00c844a0 | exact | match/slices/s00c84310/s00c84310.cpp |
| SP::cSolarSystem::InitTuning | 0x00c86640 | 0x00c867d0 | exact | src/game/SPGonzago/SPSolarSystem.cpp:2161 |

**Planet internals: artifacts, flags, and model fields**

- What the game does: VPlanet is a wrapper over the planet's model object. It exposes getters and setters for two float fields (mB0, mB4), a field at 0x124, a flags word at 0x2c, and a model setter. RemoveArtifact_00c71160 removes an artifact from a planet by key. CPlanet and PlanetCls hold more accessors.
- What a mod could do: Remove or check artifacts on planets, toggle planet flags, or read planet numeric fields.
- Luau API it suggests: `game.planet(id).removeArtifact(key); game.planet(id).setFlag(bit, on)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Data involved: fields mB0, mB4, mField124, mField2C; artifact key
- Trust: verification level `unchecked`. Field names are placeholders and the meaning of each numeric field is inferred. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::RemoveArtifact | 0x00c71160 | 0x00c71300 | exact | src/game/SPGonzago/_at_00c709d0_b.cpp:254 |
| VPlanet::FUN_00c709d0 | 0x00c709d0 | 0x00c70b70 | exact | src/game/SPGonzago/_at_00c709d0_b.cpp:157 |
| VPlanet::FUN_00c70a00 (mB0 set) | 0x00c70a00 | 0x00c70ba0 | exact | src/game/SPGonzago/_at_00c709d0_b.cpp:161 |
| VPlanet::FUN_00c70a50 (mB4 set) | 0x00c70a50 | 0x00c70bf0 | exact | src/game/SPGonzago/_at_00c709d0_b.cpp:168 |
| SP::cPlanet::PlanetFlagSet | 0x00c71430 | 0x00c715d0 | exact | src/game/SPGonzago/_at_00c709d0_b.cpp:276 |
| SP::cPlanet::SetTerrainKey | 0x00c713c0 | 0x00c71560 | exact | src/game/SPGonzago/_at_00c709d0_b.cpp:273 |
| SP::cPlanet::LogicalAndRecordFlags | 0x00c71560 | 0x00c71700 | exact | src/game/SPGonzago/_at_00c709d0_b.cpp:287 |

**Rocks and planet targeting list**

- What the game does: cRock initializes from a definition and updates its model. cTargetList holds targets and updates them, returns the nearest target by a sort (SortRefs), checks targetability (IsTargetable) and clears entries.
- What a mod could do: Add or inspect rock objects, or change how targets are chosen for planetary weapons or AI.
- Luau API it suggests: `game.targets.nearest(origin); game.targets.isTargetable(obj)`
- Value / difficulty: medium / medium. Access: call, hook, read-field.
- Trust: verification level `unchecked`. Target selection order is taken from the sort helper. Not validated in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cRock ctor | 0x00c7cce0 | 0x00c7ce80 | exact | src/game/SPGonzago/_at_00c70000.cpp:636 |
| cRock::UpdateModel | 0x00c7ce70 | 0x00c7d010 | exact | src/game/SPGonzago/_at_00c70000.cpp:665 |
| IsTargetable | 0x00c7d200 | 0x00c7d3a0 | exact | src/game/SPGonzago/_at_00c70000.cpp:790 |
| SortRefs (nearest sort) | 0x00c7d120 | 0x00c7d2c0 | exact | src/game/SPGonzago/_at_00c70000.cpp:754 |
| cTargetList::Update | 0x00c7dcb0 | 0x00c7de50 | equivalent | src/game/SPGonzago/_at_00c70000.cpp:1087 |
| cTargetList::FindTarget | 0x00c7d7a0 | 0x00c7d940 | equivalent | src/game/SPGonzago/_at_00c70000.cpp:917 |
| cTargetList::Get | 0x00c7e1a0 | 0x00c7e340 | exact | src/game/SPGonzago/_at_00c70000.cpp:1191 |

**Active planet name, owner badge and level**

- What the game does: UpdateActivePlanetInfo sets the planet name label (or a fallback), reads the planet's level, and shows a home-planet badge or an owner badge with a tooltip, depending on whether the planet is the player's home planet and whether its empire is player-controlled.
- What a mod could do: Read the active planet's owner and level for a custom panel.
- Luau API it suggests: `game.planet.info(planet)`
- Value / difficulty: low / easy. Access: read-field.
- Data involved: Name window 0x562a2da; badge window 0x36fe7c1; home badge key 0x15b9124; visibility window 0x755f180.
- Trust: verification level `unchecked`. Empire control predicate FUN_00c30910 is unnamed. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::UpdateActivePlanetInfo | 0x0106a4e0 | 0x0106a500 | equivalent | src/game/SPGonzago/SPUISpace.cpp:8647 |

**Cached planet and star lists for space events**

- What the game does: cCachedEventData keeps lists of planets and stars the space events use: homeworld stars, nearby empire stars, nearby known empire stars, ally colony planets and player colony planets. It rebuilds the lists when game messages 0x043f2583, 0x055bd8f7 (empire stars and player colonies) and 0x043f2585 (ally colonies) arrive. Flush clears them, Prime and Init rebuild them.
- What a mod could do: Read which planets are nearby or owned by allies from a mod, or hook the rebuild to add entries.
- Luau API it suggests: `game.space.nearby_stars(); game.space.ally_colonies(); ribosome.on('space.cache_rebuilt', fn())`
- Value / difficulty: medium / easy. Access: message, read-field, event.
- Data involved: Messages 0x043f2586 (homeworld stars), 0x043f2583 and 0x055bd8f7 (rebuild nearby and player colonies), 0x043f2585 (rebuild ally colonies).
- Trust: verification level `unchecked`. The rebuild triggers come from message IDs whose senders are in other files. Not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCachedEventData::HandleMessage | 0x00fe6fb0 | 0x00fe6e40 | exact | src/game/SPGonzago/SPCachedEventData.cpp:355 |
| SP::cCachedEventData::RebuildNearbyEmpireStarsCache | 0x00fe6bc0 | 0x00fe6a50 | equivalent | src/game/SPGonzago/SPCachedEventData.cpp:207 |
| SP::cCachedEventData::RebuildAllyColonyPlanetCache | 0x00fe6dc0 | 0x00fe6c50 | exact | src/game/SPGonzago/SPCachedEventData.cpp:267 |
| SP::cCachedEventData::RebuildPlayerColonyPlanetCache | 0x00fe6e40 | 0x00fe6cd0 | equivalent | src/game/SPGonzago/SPCachedEventData.cpp:290 |
| SP::cCachedEventData::Flush | 0x00fe7020 | 0x00fe6eb0 | exact | src/game/SPGonzago/SPCachedEventData.cpp:379 |

**Nest and egg views and effects**

- What the game does: cNestView::SetupNestModelKey picks the nest model from the nest object, CreateNestView builds the view, and HandleSimulationUpdate updates it each frame. cEggView::CreateAndStartScaledEffect starts an effect scaled by a value (for hatching or breaking), and cEggView::HandleSimulationUpdate updates the egg visual.
- What a mod could do: Swap the nest or egg model, or add an effect when an egg breaks.
- Luau API it suggests: `ribosome.on('egg.viewUpdate', fn)`
- Value / difficulty: low / easy. Access: call, hook.
- Data involved: Effect id argument; model key from nest object
- Trust: verification level `name-only`. Code read only, not tested in game. Presentation only, so value depends on the mod. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cNestView::SetupNestModelKey | 0x00e8df50 | 0x00e8df30 | equivalent | src/game/SPGonzago/SPNestView.cpp:480 |
| SP::cNestView::MakeView | 0x00e8e160 | 0x00e8e140 | exact | src/game/SPGonzago/SPNestView.cpp:546 |
| SP::cEggView::CreateAndStartScaledEffect | 0x00e8e420 | 0x00e8e400 | equivalent | src/game/SPGonzago/SPNestView.cpp:613 |
| SP::cEggView::HandleSimulationUpdate | 0x00e8e5d0 | 0x00e8e5b0 | equivalent | src/game/SPGonzago/SPNestView.cpp:663 |

**Egg state machine and hatching timer**

- What the game does: An egg moves through states: well or laid, crack 1, crack 2, broken. StateStep advances one step at a time (SetState on each). SetState marks the herd dirty, updates effects, starts the broken timer, unregisters the egg's cell, and sets combat damage to 2 when broken. Update counts mTimeToHatch down by dt and, when it reaches 0, sets the egg to hatched and and, when it has a hatch target, begins placing the hatched creature at the egg position (creation path not traced). Hatching is skipped when hatching is set to never (0x7fffffff) or the herd flag at +0x190 pauses it). AddEggInNest creates an egg with a position, rotation, fixed-hatch flag, state and a hatch target.
- What a mod could do: React to an egg hatching or breaking, change hatch time, or spawn a hatched creature from a script. Read egg states for a nest UI.
- Luau API it suggests: `ribosome.on('egg.hatched', fn); game.eggs(e).setTimeToHatch(seconds)`
- Value / difficulty: medium / medium. Access: event, write-field, call, hook.
- Data involved: Egg states kWell/kLaid, kCrack1, kCrack2, kBroken, kHatched; mTimeToHatch (0x7fffffff means never); herd flag at +0x190 pauses hatching; effect update helper FUN_00c6a100
- Trust: verification level `code`. Code read only, not tested in game. The units of mTimeToHatch (ms or other) are not named; the dt scale is taken from the caller. Review note: Read cEgg::Update: counts mTimeToHatch down by dt, sets hatched state, flags the herd (raw offset +0xfc), restarts the broken timer, unregisters the cell and positions the hatchling (mpToHatch) at the egg, orienting it toward the camera or parent. Skipped when mTimeToHatch<=0, ==0x7fffffff, or herd byte +0x190 set. Herd offsets are raw and unverified against headers. Value lowered: niche.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cEgg::Update | 0x00c6b040 | 0x00c6b1e0 | equivalent | src/game/SPGonzago/SPNest.cpp:1731 |
| SP::cEgg::SetState | 0x00c6a670 | 0x00c6a810 | exact | src/game/SPGonzago/SPNest.cpp:1359 |
| SP::cEgg::StateStep | 0x00c6a6e0 | 0x00c6a880 | equivalent | src/game/SPGonzago/SPNest.cpp:1379 |
| SP::cHerd::AddEggInNest | 0x00c6cf10 | 0x00c6d0b0 | equivalent | src/game/SPGonzago/SPNest.cpp:2144 |
| SP::cEgg::Write | 0x00c6a550 | 0x00c6a6f0 | exact | src/game/SPGonzago/SPNest.cpp:1326 |
| Egg_c6a4d0::Shutdown | 0x00c6a4d0 | 0x00c6a670 | exact | src/game/SPGonzago/SPNest.cpp:1302 |
| SP::cHerd::SetupEggs | 0x00c6e710 | 0x00c6e8b0 | equivalent | src/game/SPGonzago/SPNest.cpp:2201 |

**Nest spawn gating**

- What the game does: CanSpawn (dev name AvatarCanHealHere) returns true when the herd's species matches the player's avatar profile or the herd is enabled. Otherwise it checks a species-manager state and returns true only if that state is 4, so the nest stays shut until it is in that state.
- What a mod could do: Let a nest spawn for a species that is not the player's avatar, or block spawns, by changing the gate.
- Luau API it suggests: `ribosome.on('nest.canSpawn', fn) returning a boolean`
- Value / difficulty: medium / medium. Access: hook, write-field, call.
- Data involved: Herd species key (mSpeciesKey); avatar profile from FUN_00401090; state 4 check
- Trust: verification level `name-only`. Code read only, not tested in game. The dev name 'AvatarCanHealHere' does not match the body, which is about spawning. The state-4 meaning is not named. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cNest::AvatarCanHealHere | 0x00c6aa50 | 0x00c6abf0 | exact | src/game/SPGonzago/SPNest.cpp:1482 |
| SP::cHerd::SetEnabled | 0x00c6ace0 | 0x00c6ae80 | exact | src/game/SPGonzago/SPNest.cpp:1604 |

**Planet to solar and galaxy to solar transitions**

- What the game does: TransitionFromPlanetToSolar and TransitionFromGalaxyToSolar handle the return trip to the solar system from a planet or from the galaxy map. They are the reverse of the entry path and clean up planet state before the solar view is shown. The bodies were read only at the level of the top-level flow, not every step.
- What a mod could do: Hook the moment the player leaves a planet or returns from the galaxy, for example to save custom state or show a message.
- Luau API it suggests: `ribosome.on('mode.leave_planet', fn()); ribosome.on('mode.return_to_solar', fn())`
- Value / difficulty: medium / easy. Access: hook, event.
- Trust: verification level `name-only`. Only the top-level structure was read. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::TransitionFromPlanetToSolar | 0x00fdd390 | 0x00fdd380 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:5412 |
| SP::cAppModeSpace::TransitionFromGalaxyToSolar | 0x00fdd5a0 | 0x00fdd590 | equivalent | src/game/SPGonzago/SPAppModeSpace.cpp:5456 |

**Solar system to planet entry sequence**

- What the game does: TransitionFromSolarToPlanet begins the game's transition when the player goes down to a planet from the solar system. It starts the transition overlay, loads the plant models listed on the planet record (plant species from the planet's record, hidden until the bake finishes), and cancels any previous bake for a different comm context. EnterPlanetTransition checks for custom transition data on the planet record and otherwise falls through to the normal path. Read from decompiled code only.
- What a mod could do: Run custom code when the player enters a planet from space, add or remove plant models at planet entry, or change the entry transition for planets that carry transition data.
- Luau API it suggests: `ribosome.on('planet.enter', fn(planet, record)); planet.plants() to read or change the plant list at entry`
- Value / difficulty: medium / medium. Access: hook, event, read-field.
- Data involved: Planet record fields: plant list begin/size, mpStarRecord comm context (tag). Transition data pointer on the planet record.
- Trust: verification level `code`. The TSV dev name for 00fdf5f0 says OnKeyDown, but the // @ 0x00fdf5f0 comment in the source is on EnterPlanetTransition, so the name is taken from the source comment. The first line of TransitionFromSolarToPlanet reads planet and record directly, and the bake and transition steps are not traced further. Not tried in game. Review note: Read both functions. TransitionFromSolarToPlanet loads plant models for the planet record, starts the transition and bakes; 00fdf5f0 is EnterPlanetTransition by its source comment (the dev name OnKeyDown is wrong), and it takes a custom path only when the record has transition data. Scripts already see app mode changes, so value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::TransitionFromSolarToPlanet | 0x00fdeac0 | 0x00fdeab0 | equivalent | src/game/SPGonzago/SPAppModeSpace.cpp:5845 |
| SP::cAppModeSpace::OnKeyDown | 0x00fdf5f0 | 0x00fdf5e0 | equivalent | src/game/SPGonzago/SPAppModeSpace.cpp:6024 |
| SP::cAppModeSpace::CompleteTransitionFromSolarToPlanet | 0x00fe0c60 | 0x00fe0c50 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:6500 |
| SP::cAppModeSpace::LoadPlanet | 0x00fe0e10 | 0x00fe0e00 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:6544 |

**Plant flood fill and planet lighting**

- What the game does: FloodFillPlants spreads plant presence across a planet's cells. UpdatePlanetLighting updates the light on planets (complete but not byte-identical).
- What a mod could do: Change how plants spread, or read planet light level.
- Luau API it suggests: `ribosome.planet.floodFillPlants(planet)`
- Value / difficulty: low / hard. Access: hook, call.
- Trust: verification level `name-only`. Plant rules were not read in this batch. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::FloodFillPlants | 0x010210e0 | 0x01020f90 | exact | match/slices/s010210e0/s010210e0.cpp |
| SP::UpdatePlanetLighting | 0x01021740 | 0x01021630 | complete-not-exact | - |

**Solar-system simulation update and high-LOD planet sim**

- What the game does: HandleSimulationUpdate runs once per simulation tick in space mode. InitHighLODSim creates the high-detail planet simulation object for planets near the player. UpdateSpaceGrid (00fdc340) recomputes the space grid around a center and radius. These are the loops that drive the space view each frame.
- What a mod could do: Run a per-tick mod callback in space mode, read or change the grid around the player, or spawn custom high-detail planet sims.
- Luau API it suggests: `ribosome.on('space.tick', fn(dt)); game.space.grid_radius(); game.space.grid_center()`
- Value / difficulty: medium / medium. Access: hook, call.
- Data involved: High-LOD planet object size 0x1e8. Grid radius and center arguments.
- Trust: verification level `name-only`. Per-tick cost of the hook is not known; hooking the tick may affect frame time. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::HandleSimulationUpdate | 0x00fe0f40 | 0x00fe0f30 | equivalent | - |
| SP::cAppModeSpace::InitHighLODSim | 0x00fdf9f0 | 0x00fdf9e0 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:6141 |
| UpdateSpaceGrid | 0x00fdc340 | 0x00fdc330 | equivalent | src/game/SPGonzago/SPAppModeSpace.cpp:4855 |

**Spatial object transforms, extents and rollover**

- What the game does: cSpatialObject holds a transform, local extents, and a model. LocalToWorldTransform gives the world transform. GetRolloverScreenPosition gives where the rollover text appears on screen. LoadModel loads the model for the object.
- What a mod could do: Read a space object's world position and bounds, or place a custom label at its screen position.
- Luau API it suggests: `ribosome.space.object.worldPos(obj); ribosome.space.object.screenPos(obj)`
- Value / difficulty: medium / easy. Access: read-field, call.
- Trust: verification level `name-only`. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSpatialObject::LocalToWorldTransform | 0x00c897e0 | 0x00c89970 | exact | src/game/SPGonzago/SPSpatialObject.cpp:651 |
| SP::cSpatialObject::GetRolloverScreenPosition | 0x00c899a0 | 0x00c89b30 | equivalent | src/game/SPGonzago/SPSpatialObject.cpp:719 |
| SP::cSpatialObject::SetLocalExtents | 0x00c89160 | 0x00c892f0 | equivalent | src/game/SPGonzago/SPSpatialObject.cpp:467 |
| SP::cSpatialObject::LoadModel | 0x00c8a550 | 0x00c8a6e0 | equivalent | src/game/SPGonzago/SPSpatialObject.cpp:960 |
| SP::cSpatialObject::Write | 0x00c88a90 | 0x00c88c20 | exact | src/game/SPGonzago/SPSpatialObject.cpp:416 |

**Star map filter buttons and minimap toggle**

- What the game does: convertStarMapButtonToFilter maps six button IDs to filter indices 0 to 5, and returns the input for anything else. ToggleStarmapFilters flips a filter. UpdateStarMapFilters reads the minimap button's state and sets the tooltip accordingly.
- What a mod could do: Add a star map filter by mapping a new button ID, or read which filter is active.
- Luau API it suggests: `game.starmap.filter(); game.starmap.setFilter(index)`
- Value / difficulty: low / easy. Access: call, read-field.
- Data involved: Button IDs 0x2e1b6f8 to 0 , 0x2e1b708 to 1, 0x2e1b720 to 5, 0x2e1b72c to 4, 0x2e1b73c to 3, 0x2e1cbd7 to 2; minimap window 0x5d42af0; button 0x453ef531.
- Trust: verification level `name-only`. Partial reading of the mapping function. Meaning of the filter indices is inferred. Code reading only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::convertStarMapButtonToFilter | 0x010659c0 | 0x010659d0 | partial | src/game/SPGonzago/SPUISpace.cpp:6484 |
| SP::cSPUISpace::ToggleStarmapFilters | 0x01066200 | 0x01066210 | exact | src/game/SPGonzago/SPUISpace.cpp:6730 |
| SP::cSPUISpace::UpdateStarMapFilters | 0x01068140 | 0x01068150 | exact | src/game/SPGonzago/SPUISpace.cpp:7682 |

**Terraforming tuning and level names**

- What the game does: cTerraformTuning::Init loads a property list (0xa6d1bc70 / 0x2ae0c7e). cSpaceTokenTranslator builds display strings for tech levels (7), terraforming levels (4), animal types (4), plant types (3) and the money format, from localized string ids, and cSpaceTokenTranslator::FUN_01049f50 returns a terraforming level name by index.
- What a mod could do: Read the terraforming tuning property list, or show custom level names for terraforming and tech levels.
- Luau API it suggests: `game.tuning.terraform() ; game.text.spaceLevelName(kind, index)`
- Value / difficulty: low / easy. Access: tuning, read-field.
- Data involved: Property list ids 0xa6d1bc70 and 0x2ae0c7e; string table group 0x2db6dad3; ui_space table; tech level string ids and terraforming string ids arrays
- Trust: verification level `name-only`. Property meanings are from the id values only, not named. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cTerraformTuning::Init | 0x01049a20 | 0x01049a30 | exact | src/game/SPGonzago/_at_01040000.cpp:782 |
| cSpaceTokenTranslator::cSpaceTokenTranslator | 0x0104a020 | 0x0104a030 | exact | src/game/SPGonzago/_at_01040000.cpp:796 |
| cSpaceTokenTranslator::FUN_01049f50 | 0x01049f50 | 0x01049f60 | exact | src/game/SPGonzago/_at_01040000.cpp:788 |

**Terraforming slot lock, tool and icon state**

- What the game does: UpdateTerraformingSlots refreshes the terraforming panel on a timer. It asks the terraforming manager for unlocked counts and two keys, and for four slots (index 1 to 3) it sets lock, tool and icon images. It also has a debug path when a debug flag is set that walks all nouns and inserts their keys into a set. UpdateTerraformingBullseye refreshes the bullseye display.
- What a mod could do: Read how many terraforming slots are unlocked, or add a terraform slot display.
- Luau API it suggests: `game.terraform.unlockedCount(0)`
- Value / difficulty: medium / easy. Access: read-field, call.
- Data involved: Lock IDs 0x36969ff, 0x3696a10, 0x3696a1a; tool IDs 0x3693f49, 0x3693f3e, 0x3693f23; icon IDs 0x535cbd8, 0x535cbd9, 0x535cbda; debug flag 0x016e06ee.
- Trust: verification level `name-only`. Terraforming manager methods (F670, GetUnlockedCount) are not read. Code reading only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::UpdateTerraformingSlots | 0x01071d70 | 0x01071da0 | equivalent | src/game/SPGonzago/SPUISpace.cpp:10820 |
| SP::cSPUISpace::UpdateTerraformingBullseye | 0x01066f20 | 0x01066f30 | equivalent | src/game/SPGonzago/SPUISpace.cpp:7201 |

**Universe simulator tuning factors**

- What the game does: cUniverseSimulatorTuning sets default factors at construction: loyalty booster time bonus 1.0, bio stabilizer infection and collapse time bonuses 1.0, uber turret protection factor 1.0, and the buildings-for-targeting-home-planet count 100. It registers a message handler (0xf62def) and Init reads a property (0x3e9793b5) then calls UpdateTuning.
- What a mod could do: Tune how long loyalty boosters and bio stabilizers last, how much protection uber turrets give, or how many buildings count toward targeting a home planet.
- Luau API it suggests: `game.tuning.universe.set('uberTurretProtection', 1.5)`
- Value / difficulty: low / easy. Access: tuning, write-field, message.
- Data involved: Fields mLoyaltyBoosterTimeBonusFactor, mBioStabilizerInfectionTimeBonusFactor, mBioStabilizerCollapseTimeBonusFactor, mUberTurretProtectionFactor, mBuildingsForTargetingHomePlanet; message id 0xf62def; property 0x3e9793b5
- Trust: verification level `code`. Field names are from the decompile member names; the effect of each factor in play is not confirmed. Not tested in game. Review note: Read constructor and Init: defaults match (1.0 factors, 100 buildings for targeting home planet), a message handler is registered, Init loads a property list (0x3e9793b5). What each factor does in play was not traced. Value lowered: unknown effect.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cUniverseSimulatorTuning::cUniverseSimulatorTuning | 0x0107bcc0 | 0x0107bcf0 | exact | src/game/SPGonzago/_at_01070000.cpp:177 |
| cUniverseSimulatorTuning::Init | 0x0107bed0 | 0x0107bf00 | exact | src/game/SPGonzago/_at_01070000.cpp:195 |

**Star map camera target**

- What the game does: UpdateDesiredCamera sets the star map camera target from the current selection (exact, slice-backed). SetPosition moves the visual position of a star on the map.
- What a mod could do: Move the star map camera to a star; read the camera target.
- Luau API it suggests: `game.starmap.focus(star)`
- Value / difficulty: low / easy. Access: call, write-field.
- Trust: verification level `name-only`. Not tested. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cStarMap::UpdateDesiredCamera | 0x01044b70 | 0x01044b80 | exact | match/slices/s01044360/s01044360.cpp |
| SP::cStarMap::SetPosition | 0x01045200 | 0x01045210 | exact | src/game/SPGonzago/SPStarmap.cpp:1539 |

**Capture bars and per-star visuals**

- What the game does: UpdateMiniCaptureBar returns whether the capture bar shows nothing (ratio at or below zero) for a star's view. CreateVisual, CreateStarRecordVisual and CreatePlanetRecordVisual build the per-star and per-planet visual on the map. RemoveVisual and RemoveVisualGroup take them off.
- What a mod could do: Read how far a star is captured on the map; create a custom marker on the map.
- Luau API it suggests: `starmap.markerFor(star)`
- Value / difficulty: low / hard. Access: read-field, call.
- Data involved: Capture ratio from FUN_00c8c5d0; visual id 0xff8bbb2b check.
- Trust: verification level `name-only`. Visual creation depends on effect ids. Not tested. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cStarMap::UpdateMiniCaptureBar | 0x01044b00 | 0x01044b10 | exact | src/game/SPGonzago/SPStarmap.cpp:1181 |
| SP::cStarMap::CreateVisual | 0x01045740 | 0x01045750 | equivalent | src/game/SPGonzago/SPStarmap.cpp:1705 |
| SP::cStarMap::CreateStarRecordVisual | 0x010458f0 | 0x01045900 | exact | src/game/SPGonzago/SPStarmap.cpp:1755 |
| SP::cStarMap::RemoveVisual | 0x01045a60 | 0x01045a70 | exact | src/game/SPGonzago/SPStarmap.cpp:1795 |
| SP::cStarMap::RemoveVisualGroup | 0x01045b90 | 0x01045ba0 | exact | src/game/SPGonzago/SPStarmap.cpp:1852 |

**Star map filter modes and visibility**

- What the game does: FilterHelperAdd switches on a filter: 0 and 1 show the player's own empires or others (FilterHelperEmpires), 2 relationships, 3 visited and wormholes, 4 the travel trail, 5 helper, and 6 home, SETI (FilterHelperSeti) and a helper. FilterHelperEmpires shows another empire's stars only if the omniscience cheat is on, the star is explored, or the empire is allied with the player. The map also shows only stars within a range of the UFO position (FUN_01044bf0 checks distance against the sim's max Z).
- What a mod could do: Show all empires' stars on the map; show relationships or the travel trail; change which stars are visible; make a star visible from a script.
- Luau API it suggests: `game.starmap.filter('empires'); game.cheats.omniscience(true)`
- Value / difficulty: medium / medium. Access: read-field, write-field, call.
- Data involved: Omniscience flag mCheatOmniscience (cStarMap member); filter keys 0x70930c64 and 0x166521a5 (SyncEntryFlags) ; travel trail length mTravelTrailLength.
- Trust: verification level `name-only`. Filter key meanings guessed from usage. Not tested. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cStarMap::FilterHelperAdd | 0x01048aa0 | 0x01048ab0 | exact | src/game/SPGonzago/SPStarmap.cpp:2617 |
| SP::cStarMap::FilterHelperEmpires | 0x01047850 | 0x01047860 | equivalent | src/game/SPGonzago/SPStarmap.cpp:2472 |
| SP::cStarMap::FilterHelperSeti | 0x01046160 | 0x01046170 | equivalent | src/game/SPGonzago/SPStarmap.cpp:2038 |
| SP::cStarMap::FilterHelperWormholes | 0x010463b0 | 0x010463c0 | equivalent | src/game/SPGonzago/SPStarmap.cpp:2145 |
| SP::cStarMap::FilterHelperTravelTrail | 0x01045c80 | 0x01045c90 | complete-not-exact | src/game/SPGonzago/SPStarmap.cpp:1900 |
| SP::cStarMap::FilterHelperVisited | 0x01045f90 | 0x01045fa0 | complete-not-exact | src/game/SPGonzago/SPStarmap.cpp:1979 |
| SP::cStarMap::FilterHelper | 0x01048b40 | 0x01048b50 | equivalent | src/game/SPGonzago/SPStarmap.cpp:2649 |
| SP::cStarMap::FilterHelperRebuildAll | 0x01048ce0 | 0x01048cf0 | exact | src/game/SPGonzago/SPStarmap.cpp:2716 |

**Blow up a star record and ban an object**

- What the game does: cStarRecord::SetBlownUp sets a star's blown-up flag. OnBanObject (in the space game) bans an object, and it is used when a star or object must not be used again.
- What a mod could do: Mark a star as destroyed in a mod scenario; ban a star from a mission.
- Luau API it suggests: `game.star.setBlownUp(star, true)`
- Value / difficulty: medium / easy. Access: write-field, call.
- Data involved: Star record flag bit 0x40 in mFlags.
- Trust: verification level `name-only`. Source only; not run. What else reads the flag was not traced. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cStarRecord::SetBlownUp | 0x00bb9c40 | 0x00bb9db0 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:1931 |
| SP::cSPSimulatorSpaceGame::OnBanObject | 0x00bba2a0 | 0x00bba410 | equivalent | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:1937 |

**Star tech-level evolution sim**

- What the game does: DoEvolutionSim (equivalent) runs once per check. It skips if the sim is busy or the mode is 0 or 5, finds the first noun in the sim with the matching mode and kind above 2, and works out elapsed minutes since the last check. It reads a rate property (group 0x249e8357 / 0x2ae0c7e, key 0x5ff5b59, default 240) and uses a probability 1 - 2^(-elapsed/rate), which is a half-life of rate minutes. When the roll succeeds, a star at tech level 1 goes to 2; level 2 goes to 1 or 4 with equal chance; level 4 goes to 2. Each change calls FUN_00b96f40 to update the noun.
- What a mod could do: Change how fast stars evolve by editing the rate property; force a tech-level change; react to a star changing tech level.
- Luau API it suggests: `game.galaxy.evolutionRate(minutes); ribosome.on('star.tech_changed', fn)`
- Value / difficulty: medium / medium. Access: tuning, write-field, event.
- Data involved: Rate property group 0x249e8357 / 0x2ae0c7e, key 0x5ff5b59, default 240.0; mode values 1, 2, 4 map to tech levels; elapsed timer sim->mLastMinute_0c.
- Trust: verification level `name-only`. Half-life reading comes from the exp() formula. The Sol-specific branch (manager 0x876201aa) is unclear. The tech-level change event inside FUN_00b96f40 is not read. Not tested in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::DoEvolutionSim | 0x00c8bc10 | 0x00c8bda0 | equivalent | src/game/SPGonzago/SPStar.cpp:705 |

**Generated star names by star type**

- What the game does: SP_GenerateNewStarName sets a star's name from the name generator. Types 3 to 12 use one name table (key 0x7cab064c); type 2 uses another (0xdeb2d943); type 1 builds a text from keys 0x2db6dad3 and 0x591bd91. The result is copied into the star's name string.
- What a mod could do: Rename stars; add a naming table; set custom star names.
- Luau API it suggests: `star.setName(text)`
- Value / difficulty: low / easy. Access: write-field, call.
- Data involved: Name table keys 0x7cab064c, 0xdeb2d943; text keys 0x2db6dad3, 0x591bd91.
- Trust: verification level `name-only`. Name tables are data files. Not tested. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GenerateNewStarName | 0x00c8bff0 | 0x00c8c180 | exact | src/game/SPGonzago/SPStar.cpp:841 |

**Star solar system creation**

- What the game does: Owner40::sub_b700 (named CreateSolarSystem in the TSV) creates a cSolarSystem for a star when one is first needed, allocated as 0x54 bytes, initialises it for the star, and releases the old one. The star holds a solar system pointer (mpSolarSystem) and a star record pointer.
- What a mod could do: Know when a star's solar system is built; read a star's solar system; hook creation to add content to the solar system.
- Luau API it suggests: `ribosome.on('star.created', fn); game.star(id).solarSystem()`
- Value / difficulty: medium / medium. Access: call, hook, read-field.
- Data involved: Star fields mpSolarSystem, mpStarRecord, mKey, mFlag44; solar system object size 0x54.
- Trust: verification level `name-only`. Solar system contents are in other files. Not tested. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cStar::CreateSolarSystem | 0x00c8b700 | 0x00c8b890 | exact | src/game/SPGonzago/SPStar.cpp:540 |
| Obj48_s00c8_aa60::sub_b6d0 (star record and type binding) | 0x00c8b6d0 | 0x00c8b860 | exact | src/game/SPGonzago/SPStar.cpp:531 |
| cStar_s00c8_aa60::cStar_s00c8_aa60 (ctor) | 0x00c8b640 | 0x00c8b7d0 | exact | src/game/SPGonzago/SPStar.cpp:515 |
| SP::cStar::~cStar | 0x00c8be70 | 0x00c8c000 | exact | src/game/SPGonzago/SPStar.cpp:793 |

**Weather tuning globals shared across weather and planet code**

- What the game does: The weather code reads float tuning values (gWeatherFloatA to F) and a rain or storm level from properties, and shares the state of the weather phase with the planet state manager and the terrain system's effect registration.
- What a mod could do: Treat as tuning knobs. Set once at planet start, and read by the game later.
- Luau API it suggests: `game.planet.weather.tuning(name, value)`
- Value / difficulty: low / medium. Access: tuning, read-field.
- Data involved: Globals gWeatherFloatA to gWeatherFloatF. Storm phase and temperature phase enums on cWeatherManager.
- Trust: verification level `name-only`. Read from source only. Names for the float globals are not in the code; their roles are inferred. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cWeatherManager::UpdateProperties | 0x00fc31f0 | 0x00fc31b0 | exact | src/game/SPTerrain/SPWeatherManager.cpp:389 |

**Max buildings per colony tier**

- What the game does: GetMaxBuildingsForT1Colony and T2 read integer properties (IDs 0x04a5d473 and 0x04a5d46d) from the terraform property list. GetMaxBuildingsForT3Colony reads 0x052f046e and caps the result at 20. Each returns 0 if the property is missing or not an int.
- What a mod could do: Allow more or fewer buildings on tier 1, 2 and 3 colonies by editing the properties; read the limits for a UI meter.
- Luau API it suggests: `game.terraform.maxBuildings(tier)`
- Value / difficulty: medium / easy. Access: tuning, read-field.
- Data involved: Property IDs 0x04a5d473 (T1), 0x04a5d46d (T2), 0x052f046e (T3, capped at 20).
- Trust: verification level `code`. Property list comes from the terraform tuning object. Not tested. Review note: Read all three getters: property IDs 0x04a5d473, 0x04a5d46d and 0x052f046e match; T3 is capped at 20 via MinInt; each returns 0 when missing or not an int (type 9). Callers (FUN_00bbe5f0) map tier to these. These values are property-file data, so a hook mainly helps scripts choose limits at runtime. Value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTerraformTuning::GetMaxBuildingsForT1Colony | 0x01049e70 | 0x01049e80 | exact | src/game/SPGonzago/SPTerraformTuning.cpp:19 |
| SP::cTerraformTuning::GetMaxBuildingsForT2Colony | 0x01049eb0 | 0x01049ec0 | exact | src/game/SPGonzago/SPTerraformTuning.cpp:33 |
| SP::cTerraformTuning::GetMaxBuildingsForT3Colony | 0x01049ef0 | 0x01049f00 | exact | src/game/SPGonzago/SPTerraformTuning.cpp:47 |

**Terraform float tuning (spread, divergence, thresholds, bullseye physics)**

- What the game does: A family of float getters (in match/synth) each read one float tuning property from the terraform property list, returning 0 if absent. They cover flora chance spread, animal chance spread, water divergence rate, atmosphere divergence rate, bullseye steepness power, lava threshold, ice threshold, flora bullseye radius, flora bullseye force scalar, bullseye marble mass, bullseye marble damping, bullseye time scale and bullseye marble drag coefficient.
- What a mod could do: Tune how far flora and animals spread, how fast water and air change, when lava and ice form, and how the bullseye terraform marbles move; change terraform feel from a mod.
- Luau API it suggests: `game.terraform.tune('lavaThreshold')`
- Value / difficulty: medium / easy. Access: tuning, read-field.
- Data involved: Float property IDs include 0x2b8fc0b (flora spread), 0x2b8fc48 (animal spread), 0xbf26a20e (water divergence), 0xbf26a20f (atmosphere divergence), 0xbf26a210 (bullseye steepness), 0x032a52a3 (lava threshold, 0x32a52a3), 0x04c6ee01 (ice threshold, 0x4c6ee01), 0xbf26a211 (flora bullseye radius).
- Trust: verification level `name-only`. Property IDs are hashes; the getter names are the TSV names. Not tested in game. Review note: Read first getters in match/synth: each reads one property id (0x2b8fc0b, 0x2b8fc48, 0xbf26a20e ...), type 0xd float, default 0. Pattern holds. Mostly property data, so value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTerraformTuning::GetFloraChanceSpread | 0x01049a60 | 0x01049a70 | exact | match/synth/vcall_prop_float_get.cpp |
| SP::cTerraformTuning::GetAnimalChanceSpread | 0x01049ab0 | 0x01049ac0 | exact | match/synth/vcall_prop_float_get.cpp |
| SP::cTerraformTuning::GetWaterDivergenceRate | 0x01049b00 | 0x01049b10 | exact | match/synth/vcall_prop_float_get.cpp |
| SP::cTerraformTuning::GetAtmosphereDivergenceRate | 0x01049b50 | 0x01049b60 | exact | match/synth/vcall_prop_float_get.cpp |
| SP::cTerraformTuning::GetLavaThreshold | 0x01049bf0 | 0x01049c00 | exact | match/synth/vcall_prop_float_get.cpp |
| SP::cTerraformTuning::GetIceThreshold | 0x01049c40 | 0x01049c50 | exact | match/synth/vcall_prop_float_get.cpp |
| SP::cTerraformTuning::GetBullseyeMarbleMass | 0x01049d30 | 0x01049d40 | exact | match/synth/vcall_prop_float_get.cpp |
| SP::cTerraformTuning::GetBullseyeMarbleDragCoeff | 0x01049e20 | 0x01049e30 | exact | match/synth/vcall_prop_float_get.cpp |

**Time since last water change on a planet**

- What the game does: UpdateTimeSinceLastWaterChangeEvent (TSV name UpdatePlanetFaceLevelPartitioning) adds a delta to mTimeSinceLastWaterChangeEvent and caps it at 2000. The planet model is touched first.
- What a mod could do: Read how long since water last changed; use the cap to gate water events.
- Luau API it suggests: `game.terraform.timeSinceWaterChange()`
- Value / difficulty: low / easy. Access: read-field, write-field.
- Data involved: Cap value 2000.
- Trust: verification level `name-only`. The TSV name does not match the body, which is about water-change timing. Not tested. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTerraformingManager::UpdatePlanetFaceLevelPartitioning | 0x00bbd0a0 | 0x00bbd210 | exact | src/game/SPGonzago/SPTerraformingManager.cpp:14 |

**Terraforming tiers and building limits per planet**

- What the game does: TerraformingManager::check_requirements tests unlock queries (keys 0x6d60a1cc, 0x29c388a, 0x3a8be428) against a planet's distance class. unlocked_count returns 3 for the player-owned planet, 0 for flagged (0x800) non-player planets, otherwise 1 to 3 from the distance to the home star, scaled by a radius table. SimSelf::FUN_00bbe5f0 returns the maximum buildings allowed on the planet from the terraforming tier, using cTerraformTuning GetMaxBuildingsForT1Colony, T2 and T3. FUN_00bbecc0 and FUN_00bbee30 decide whether a building id can be placed: a planet below terraform level 1 allows nothing, a per-type count below 4 with the tier check passes, and a special 0x800 planet flag path exists.
- What a mod could do: Raise or lower the building cap per tier, unlock earlier tiers, or deny a building placement from a script.
- Luau API it suggests: `game.terraform.maxBuildings(tier) ; ribosome.on('building.place', fn(buildingId, planet)) returning false to deny`
- Value / difficulty: high / medium. Access: tuning, hook, call.
- Data involved: Unlock keys 0x6d60a1cc, 0x29c388a, 0x3a8be428; placement count limit 4; tuning GetMaxBuildingsForT1Colony / T2Colony / T3Colony; planet flag 0x800 (PlanetRecord flags2c)
- Trust: verification level `code`. Placement check returns through an out pointer; the meaning of the 0x800 flag path is partly inferred. Not tested in game. Review note: Read check_requirements, unlocked_count and FUN_00bbe5f0. Correction: unlocked_count returns 3 for the player's own planet, 0 when planet flag 0x800 is set (non-player), else at least 1 up to 3 (not just 1-3). FUN_00bbe5f0 returns 1 below tier 1 (or flagged 0x800), else the tier's max buildings from cTerraformTuning. Offsets such as +0x2c and +0x1bc are raw.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| TerraformingManager::check_requirements | 0x00bbe370 | 0x00bbe4e0 | exact | src/game/SPGonzago/_at_00bb0000.cpp:1008 |
| TerraformingManager::unlocked_count | 0x00bbe470 | 0x00bbe5e0 | equivalent | src/game/SPGonzago/_at_00bb0000.cpp:1032 |
| TerraformingManager::has_unlocks | 0x00bbe5c0 | 0x00bbe730 | exact | src/game/SPGonzago/_at_00bb0000.cpp:1073 |
| SimSelf::FUN_00bbe5f0 (max buildings by tier) | 0x00bbe5f0 | 0x00bbe760 | equivalent | src/game/SPGonzago/_at_00bb0000.cpp:1081 |
| SimSelf::FUN_00bbecc0 (building placement check) | 0x00bbecc0 | 0x00bbee30 | equivalent | src/game/SPGonzago/_at_00bb0000.cpp:1353 |
| SimSelf::FUN_00bbee30 (placement with flag path) | 0x00bbee30 | 0x00bbefa0 | equivalent | src/game/SPGonzago/_at_00bb0000.cpp:1395 |

### Galaxy screen, game start, save data and mode lifecycle

The galaxy entry screen, new-game flow, save data, message dispatch and the start and end of the space game. (18 capabilities.)

**Galaxy manager serialised attributes**

- What the game does: InitStarManagerAttributes registers the galaxy save fields: mStarRecordGrid (key 0x03fabad0), mStarterStarRecords, mSavedGameStarRecords, mBlackHoles, mEmpireHomeStarRecords, mPossibleStartLocations, mSol, mpGlobalCLGItems, mNextPoliticalID, mGrobID, mEmpires, mTradeRouteManager, sGameTimeManagerContainer, sRelationshipManagerContainer, sNameCountMap, mTransactionLog, mAvailableStarterWorlds, mEmpireNamesInUse, mAdventureIDs and more. Each has read, write, parse, text and XML functions.
- What a mod could do: Know the galaxy save layout; read the empire list, black holes or home stars from save state; find where custom data would fit in the save.
- Luau API it suggests: `game.save.fields() (read-only list)`
- Value / difficulty: medium / medium. Access: read-field, write-field, event.
- Data involved: Attribute names and keys as listed above (mEmpires, mTradeRouteManager, mTransactionLog, sNameCountMap...).
- Trust: verification level `unchecked`. List is partly read (about 19 entries shown). Key values are hashes. Not tested. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E506 | 0x01326120 | 0x01326120 | exact | src/game/SPGonzago/SPStarManager.cpp:1717 |
| SP::cPropertyList::~cPropertyList | 0x00686320 | 0x006862e0 | exact | src/game/SPGonzago/SPStarManager.cpp:1712 |

**Galaxy entry dialog state and mode history**

- What the game does: ShowDialog sets the galaxy entry's dialog value, and when the flag is set it moves the state to 2 if it was 0, 1, 8 or 9, and pushes the state on a mode history stack. FUN_00de8760 runs each frame: it re-toggles a CB index, updates the mode target, computes a millisecond value from the total time, and handles two one-shot flags (refresh icons 0x103 and drop star manager overlay 0x1f6).
- What a mod could do: Read the galaxy mode history, react to dialog changes, or trigger the refresh and overlay drops.
- Luau API it suggests: `ribosome.galaxy.dialogState() / ribosome.on('galaxy.dialog', fn)`
- Value / difficulty: medium / medium. Access: read-field, write-field, hook.
- Data involved: Message flags mb103 (refresh icons, 0x103), mb1f6 (drop star manager overlay, 0x1f6); state field mn108; value field mn10c.
- Trust: verification level `unchecked`. State numbers are unnamed. Not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ShowDialog (GalaxyEntry) | 0x00de86d0 | 0x00de8680 | exact | src/game/SPGonzago/_at_00de0000.cpp:1938 |
| FUN_00de8760 (GalaxyEntry tick) | 0x00de8760 | 0x00de8710 | equivalent | src/game/SPGonzago/_at_00de0000.cpp:1959 |
| S00de6e80::HandleMessage | 0x00de6e80 | 0x00de6e30 | exact | src/game/SPGonzago/_at_00de0000.cpp:1412 |

**Opening a creature, building, vehicle or planet in the editor from the galaxy screen** (Ribosome already has part of this: editor enter and leave events)

- What the game does: HandleEditorLaunchButton and QueueEditorLaunch map a button to an editor launch ID and a resource key. The known launch IDs are 0xef18a560, 0xe46c381e, 0x465c50ba (creature/building/vehicle variants in ShowPlanetModel), 0x96b24187, 0x7d433fad and 0x99e92f05. LoadAsset and EditExistingAsset load an existing asset into the editor, and MakeNewAsset creates a new one. TestEditorToGame sends a test from editor back to game.
- What a mod could do: Open a given asset in the editor from script, or react to which editor a player chose.
- Luau API it suggests: `game.editor.open(assetKey) and game.galaxy.onEditorLaunch(fn)`
- Value / difficulty: medium / medium. Access: call, event, message.
- Data involved: Launch IDs 0xef18a560, 0xe46c381e, 0x465c50ba, 0x96b24187, 0x7d433fad, 0x99e92f05, 0xce7afa41 (editor exit request). Keys mKey4C, mKey64, mKey70 for creature, building and vehicle slots.
- Trust: verification level `code`. Editor enter and leave events already exist per the brief; this adds open-by-key. Not tested in game. Review note: Checked QueueEditorLaunch: stores id, resource key (3 words) and posts message 0x5b5c746. Launch ids come from the finding's text, not re-verified. Works from the galaxy entry screen only. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGalaxyGameEntryUIStateMachine::QueueEditorLaunch | 0x00dec770 | 0x00dec730 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:12985 |
| SP::cGalaxyGameEntryImpl::HandleEditorLaunchButton | 0x00de13d0 | 0x00de1380 | exact | match/slices/s00de0910/s00de0910.cpp |
| SP::cGalaxyGameEntryUIStateMachine::LoadAsset | 0x00dec940 | 0x00dec900 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:13045 |
| SP::cGalaxyGameEntryUIStateMachine::EditExistingAsset | 0x00ded410 | 0x00ded3d0 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:13345 |
| SP::cGalaxyGameEntryUIStateMachine::MakeNewAsset | 0x00dec7c0 | 0x00dec780 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:12996 |
| SP::cGalaxyGameEntryUIStateMachine::ShowPlanetModel | 0x00ded7d0 | 0x00ded790 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:13473 |
| SP::cGalaxyGameEntryImpl::TestEditorToGame | 0x00df2e20 | 0x00df2df0 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:15056 |

**Choosing and starting a galaxy game**

- What the game does: SetPendingGame and SetGameToEnter store the chosen game. StartGame (listed in the batch as DoStartNewGame) takes the chosen game info, spawns the behavior message, clears timers, and adds the star to the game mode if the star is an AC star. For AC stars it posts the system message 0x7b023a50 and the trigger GGE2CLG. OnMessageCloseZoom runs StartGame when the zoom-close message 0x4360e14 arrives. Trigger GGE_zoom_modal starts the zoom.
- What a mod could do: React to a galaxy game being started, or start one from script by calling the same path. Sets the planet position before entry.
- Luau API it suggests: `game.events.on('galaxy.gameStart', fn) and game.galaxy.enter(gameKey)`
- Value / difficulty: medium / medium. Access: hook, event, call, message.
- Data involved: Messages 0x7b023a50 (system X), 0x4360e14 (close zoom). Triggers GGE2CLG and GGE_zoom_modal. Trigger manager via GetTriggerMgr.
- Trust: verification level `code`. Name of the start function differs between the TSV (DoStartNewGame) and the source (StartGame). Code shows the path; not tested in game. Review note: Checked StartGame: reads game info, resource key typed 0x30bdee3. Rest of the described path not read. Value medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGalaxyGameEntryUIStateMachine::DoStartNewGame | 0x00deb930 | 0x00deb8e0 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:12610 |
| cGalaxyGameEntryUIStateMachine::OnMessageCloseZoom | 0x00debe30 | 0x00debde0 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:12734 |
| SP::cGalaxyGameEntryImpl::SetPendingGame | 0x00df7af0 | 0x00df7ac0 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:16405 |
| SP::cGalaxyGameEntryImpl::SetGameToEnter | 0x00df85e0 | 0x00df85b0 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:16517 |

**Galaxy game list: new games, saved games and refresh**

- What the game does: UpdateGames rebuilds the list of games shown in the galaxy screen. GetNewGames and GetSavedGames fill the two sources. ShowGalaxy brings up the screen, and the cGameInfo vector resize helper manages the list storage.
- What a mod could do: Read the current game list (name, path, star, owner) or add entries for a custom galaxy browser.
- Luau API it suggests: `game.galaxy.games() returns name, path, star and key per entry`
- Value / difficulty: medium / medium. Access: read-field, call.
- Data involved: cGameInfo fields: mKey4C, mKey64, mKey70 (resource keys), mPath, GetStarRecord(), mbAC flag.
- Trust: verification level `unchecked`. The data source behind the list (local save versus online) is only partly read. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGalaxyGameEntryImpl::UpdateGames | 0x00de9ec0 | 0x00de9e70 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:11773 |
| SP::cGalaxyGameEntryQuery::GetNewGames | 0x00df7ce0 | 0x00df7cb0 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:16467 |
| SP::cGalaxyGameEntryQuery::GetSavedGames | 0x00df7f60 | 0x00df7f30 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:16472 |
| SP::cGalaxyGameEntryImpl::ShowGalaxy | 0x00de5470 | 0x00de5420 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:11187 |
| eastl::vector<SP::cGameInfo,eastl::sp_vector_allocator>::resize | 0x00de5ee0 | 0x00de5e90 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:11436 |

**Galaxy UI message dispatch**

- What the game does: Impl::DoMessage and UIStateMachine::DoMessage route game messages to the galaxy UI. SendMessage calls pass 0xce7afa41 (editor exit), 0x66f8f25 (confirm/refresh in several panels) and 0x55bdb30f (Launch). Each is a message ID in the game's message server.
- What a mod could do: Listen for or send these galaxy UI messages from a Ribosome hook.
- Luau API it suggests: `ribosome.on('galaxy.message', fn) or game.messages.send(id)`
- Value / difficulty: medium / easy. Access: message, hook.
- Data involved: Message IDs 0xce7afa41, 0x66f8f25, 0x55bdb30f, 0x7b023a50, 0x4360e14.
- Trust: verification level `unchecked`. Lines 11530 and 11535 are from another function in the same file; the TSV did not list 00de95a0 in this batch, so treat its row as outside this batch. Not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGalaxyGameEntryImpl::DoMessage | 0x00df7830 | 0x00df7800 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:16342 |
| SP::cGalaxyGameEntryUIStateMachine::DoMessage | 0x00dfe460 | 0x00dfe430 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:19158 |
| cSPEditorUI::OnExitRequested | 0x00de95a0 | 0x00de9550 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:11528 |

**New game panel list and starter world combo**

- What the game does: A table of new-game panel names (level, diet, creature, name, difficulty, theme, specialty, assets, assets and creature, captain name, start) maps to panel index numbers. FillComboBoxes and FillStarterWorldCombo populate the dropdowns; SetLevel and SelectTheme apply the choice. tNewGameFlow::ReadPropList loads the flow from a property list.
- What a mod could do: Add a new panel or starter world, or change the default difficulty and theme lists by editing the property list.
- Luau API it suggests: `game.newGame.panels() / game.newGame.addPanel(name, index)`
- Value / difficulty: medium / hard. Access: tuning, read-field, write-field.
- Data involved: Panel names: level, diet, creature, name, difficulty, theme, specialty, assets, assets and creature, captain name, start. Property list read in tNewGameFlow::ReadPropList.
- Trust: verification level `unchecked`. The owning function for the panel table is inferred from line ranges (15410 is the nearest function start). Not confirmed. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E465 | 0x00df43d0 | 0x00df43a0 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:15410 |
| SP::tNewGameFlow::ReadPropList | 0x00df10d0 | 0x00df10a0 | exact | match/slices/s00df10d0/s00df10d0.cpp |
| SP::cGalaxyGameEntryUIStateMachine::FillComboBoxes | 0x00df00b0 | 0x00df0080 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:14468 |
| SP::cGalaxyGameEntryUIStateMachine::FillStarterWorldCombo | 0x00df1ba0 | 0x00df1b70 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:14562 |
| SP::cGalaxyGameEntryUIStateMachine::SetLevel | 0x00df2ea0 | 0x00df2e70 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:15074 |
| SP::cGalaxyGameEntryUIStateMachine::SelectTheme | 0x00defdd0 | 0x00defda0 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:14461 |

**New-game state machine state names and transitions**

- What the game does: SetCurrentState and the state machine Update, HandleEvent and HandleMessage move the galaxy UI through named states such as SelectingScenarioForPlay, SelectingAvatarForPlay, NamingAvatar, SelectingPosse, SelectingTerrainForEdit, SelectingAvatarForEdit, WaitingForAutoPollinate, ReadyToLaunchScenarioForEdit and ReadyToLaunchScenarioForPlay. A name table holds the state labels.
- What a mod could do: Read the current UI state, or skip or add steps in the new-game path.
- Luau API it suggests: `game.galaxy.onState(fn) and game.galaxy.state()`
- Value / difficulty: medium / medium. Access: read-field, hook, event.
- Data involved: State names (strings) listed around SPGalaxyGameEntry.cpp:17858. State IDs are not confirmed.
- Trust: verification level `unchecked`. The name table's owning function was not identified; HandleMessage is partial. Not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGalaxyGameEntryUIStateMachine::SetCurrentState | 0x00df0670 | 0x00df0640 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:14506 |
| SP::cGalaxyGameEntryUIStateMachine::Update | 0x00df23b0 | 0x00df2380 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:14722 |
| SP::cGalaxyGameEntryUIStateMachine::HandleEvent | 0x00df3be0 | 0x00df3bb0 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:15230 |
| SP::cGalaxyGameEntryUIStateMachine::HandleMessage | 0x00dee450 | 0x00dee410 | partial | src/game/SPGonzago/SPGalaxyGameEntry.cpp:13838 |

**Random creature, building, vehicle and name generation for new galaxy games**

- What the game does: PickRandomAssets checks which of the creature, vehicle and building panels are unlocked and not locked by the player, then calls PickRandomCreature, PickRandomVehicle or PickRandomByMode. PickRandomBuilding and PickRandomAssets handle the rest. MakeRandomName fills the captain name field from FUN_00defc00. sGetRandomKey draws a random resource key.
- What a mod could do: Seed a custom random new-game generator, or replace the random pool with a mod list.
- Luau API it suggests: `game.newGame.randomize(opts) or game.newGame.setRandomPool(list)`
- Value / difficulty: medium / medium. Access: call, hook, read-field, write-field.
- Data involved: Window IDs 0x54045ce (creature panel), 0x54045e3 (vehicle), 0x5404617 (mode panel), 0x59461b0/1/2 (lock bits), 0x5400fa5 (name field). Random mode ID 0x99e92f05.
- Trust: verification level `unchecked`. Random source is EA::Random LCG; exact seeding not checked. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGalaxyGameEntryUIStateMachine::PickRandomAssets | 0x00df3ab0 | 0x00df3a80 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:15199 |
| SP::cGalaxyGameEntryUIStateMachine::PickRandomCreature | 0x00df2bb0 | 0x00df2b80 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:14977 |
| SP::cGalaxyGameEntryUIStateMachine::PickRandomBuilding | 0x00df2d60 | 0x00df2d30 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:15025 |
| SP::cGalaxyGameEntryUIStateMachine::PickRandomVehicle | 0x00df2d80 | 0x00df2d50 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:15031 |
| SP::cGalaxyGameEntryUIStateMachine::MakeRandomName | 0x00defc80 | 0x00defc40 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:14417 |
| `anonymous namespace'::sGetRandomKey | 0x00df1e70 | 0x00df1e40 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:14608 |

**Opening movie and title sequence**

- What the game does: PlayOpeningMovie plays the opening movie through the movie player, and the title sequence layout (SporeTitleSeq) is created in the galaxy entry. Language selection checks zh-cn and en-us locales.
- What a mod could do: Replace or skip the opening movie, or change the title sequence layout.
- Luau API it suggests: `game.intro.skip() or game.intro.playMovie(path)`
- Value / difficulty: low / easy. Access: call, hook.
- Data involved: Layout name SporeTitleSeq, locales zh-cn and en-us.
- Trust: verification level `unchecked`. Movie path and player object not traced in full. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGalaxyGameEntryImpl::PlayOpeningMovie | 0x00deaad0 | 0x00deaa80 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:12140 |

**Galaxy user data file (GGEUserData.dat) load and save**

- What the game does: OnActivate writes the galaxy user data to GGEUserData.dat.tmp and then renames it to GGEUserData.dat. CGGEUserData is a large struct of red-black trees and refs that holds the galaxy user state. FUN_00de6170 tears it down.
- What a mod could do: Read or edit the saved galaxy state for a profile, or back it up before testing.
- Luau API it suggests: `game.save.galaxyUser() (read-only first)`
- Value / difficulty: medium / hard. Access: read-field, write-field.
- Data involved: File GGEUserData.dat and GGEUserData.dat.tmp. Struct CGGEUserData with red-black trees at +0x03c, +0x058, +0x074, +0x090, +0x0ac and +0x254.
- Trust: verification level `unchecked`. Serialized layout beyond the struct header is not read here. Editing the file could corrupt a profile; read-only access is safer first. Not tested in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGalaxyGameEntryImpl::OnActivate | 0x00de4720 | 0x00de46d0 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:10773 |
| CGGEUserData teardown | 0x00de6170 | 0x00de6120 | equivalent | src/game/SPGonzago/SPGalaxyGameEntry.cpp:11455 |

**Space civilization and bundle serialization**

- What the game does: The space stage serializes civilization and bundle state through cIObjectDatabase streams: ReadSerialized for the simulator, Read and Write for bundle containers and ground containers, and cGamePlant Read and Write. ReadGameData and cGameData::WriteAsText also exist in the batch.
- What a mod could do: Add custom fields to saves, dump game data as text for debugging, or read values out of saves.
- Luau API it suggests: `game.saveData.dumpText(obj); ribosome.on('save.write', fn(stream))`
- Value / difficulty: medium / medium. Access: call, hook, read-field.
- Data involved: stream types SP::cIObjectDatabaseIStream / OStream; WriteAsText dumps game data to text
- Trust: verification level `unchecked`. ReadGameData (creature) is marked complete-not-exact. The format of the text dump is not verified. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ISimulatorSerializable::ReadSerialized | 0x00bf2270 | 0x00bf23b0 | exact | src/game/SPGonzago/_at_00bf0000.cpp:2309 |
| cGameBundleGroundContainer::Write | 0x00c366c0 | 0x00c36820 | exact | src/game/SPGonzago/_at_00c30000.cpp:1313 |
| cGameBundleGroundContainer::Read | 0x00c36740 | 0x00c368a0 | exact | src/game/SPGonzago/_at_00c30000.cpp:1327 |
| cGameData::WriteAsText | 0x00c3e490 | 0x00c3e5f0 | exact | src/game/SPGonzago/_at_00c30000.cpp:1612 |
| cGamePlant::Write | 0x00c3e3b0 | 0x00c3e510 | exact | src/game/SPGonzago/_at_00c30000.cpp:1589 |
| cGamePlant::Read | 0x00c3e9d0 | 0x00c3eb30 | exact | src/game/SPGonzago/_at_00c30000.cpp:1750 |
| ReadGameData (creature) | 0x00c14aa0 | 0x00c14c00 | complete-not-exact | src/game/SPGonzago/_at_00c14350_b.cpp:168 |

**Galaxy background, alliance graph and planet picking**

- What the game does: SetSolarBackgroundEffectsVisible shows or hides the solar background effects (galaxy effects, screen effect, crossfade). InitForGame and ShutdownForGame set up and tear down space graphics. AllianceGraphCreate rebuilds the alliance graph model per colony, and AllianceGraphUpdate shows it when the galaxy view is tilted. GetPlanetUnderMousePtolemaic finds the planet under the mouse on the galaxy map. sCalcTiltAlpha gives the tilt blend.
- What a mod could do: Hide or show space background effects, read which planet is under the cursor on the galaxy map, or change the alliance graph's look.
- Luau API it suggests: `ribosome.space.galaxy.planetUnderCursor(); ribosome.space.galaxy.setBackgroundVisible(false)`
- Value / difficulty: medium / medium. Access: read-field, call, hook.
- Trust: verification level `unchecked`. AllianceGraphUpdate is listed with no status in the batch; treated as partial. Not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSpaceGfx::SetSolarBackgroundEffectsVisible | 0x01034950 | 0x01034960 | exact | src/game/SPGonzago/SPSpaceGfx.cpp:864 |
| SP::cSPSpaceGfx::InitForGame | 0x01035900 | 0x01035910 | exact | src/game/SPGonzago/SPSpaceGfx.cpp:926 |
| SP::cSPSpaceGfx::ShutdownForGame | 0x010372b0 | 0x010372c0 | exact | src/game/SPGonzago/SPSpaceGfx.cpp:1394 |
| SP::cSPSpaceGfx::AllianceGraphCreate | 0x01037700 | 0x01037710 | exact | src/game/SPGonzago/SPSpaceGfx.cpp:1569 |
| AllianceGraphUpdate | 0x01037760 | 0x01037770 | exact | src/game/SPGonzago/SPSpaceGfx.cpp:1588 |
| SP::cSPSpaceGfx::GetPlanetUnderMousePtolemaic | 0x01036e20 | 0x01036e30 | equivalent | src/game/SPGonzago/SPSpaceGfx.cpp:1250 |
| SP::sCalcTiltAlpha | 0x01036610 | 0x01036620 | equivalent | - |
| cSPSpaceGfx::SetEffectEnabled | 0x01036830 | 0x01036840 | exact | src/game/SPGonzago/SPSpaceGfx.cpp:1041 |

**Space game message dispatch**

- What the game does: HandleMessage in the space game dispatches a fixed set of message IDs (seven checks). Several of them only return true, so the dispatch looks partly empty. HandleInputControllerMessage maps controller input IDs to UFO state flags.
- What a mod could do: Listen for the space game's messages with the existing message hook; add a handler for a custom message.
- Luau API it suggests: `ribosome.on('message', id, fn)`
- Value / difficulty: medium / easy. Access: message, event.
- Data involved: Message IDs 0x5417b45, 0x4dd13d1, 0x22d38ee, 0x2e81d88, 0x3056566, 0x589c84b, 0x54a7806, 0x57df7e0; controller switch IDs 0x9afd99c1 ... 0x622280f4 mapped to UFO flag bits.
- Trust: verification level `name-only`. Partial: several message branches only return. Message names unknown. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorSpaceGame::HandleMessage | 0x0100b890 | 0x0100b730 | equivalent | - |
| SP::cSPSimulatorSpaceGame::HandleInputControllerMessage | 0x010053c0 | 0x01005260 | partial | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2852 |

**Space game start and end sequences** (Ribosome already has part of this: app mode and stage change events)

- What the game does: Init (00fdcd40), InitSpaceGame (00fdbd60), EnterSpaceGame (00fdbee0) and InitSpaceMode (00fe0570) set up the space game; ShutdownSPG (00fdc150) and Shutdown (00fde180) tear it down. 00fdc9e0 is PlanetOnMouseDown, not a desktop transition. Which of these runs on new game versus load was not traced.
- What a mod could do: Run mod setup at space-game start or after load, and mod cleanup at shutdown or return to desktop.
- Luau API it suggests: `ribosome.on('mode.space_start', fn()); ribosome.on('mode.space_end', fn())`
- Value / difficulty: medium / medium. Access: hook, event.
- Trust: verification level `code`. Some dev names in the TSV for the transition functions do not match the comments (see the first finding). The per-function VA-to-name pairs should be checked before use. Not tried in game. Review note: Read the source comments at each address. Two entries are mislabelled: 00fdc9e0 is PlanetOnMouseDown (not TransitionToDesktop) and 00fe0570 is InitSpaceMode (not TransitionFromEntryToNewGame); 00fdbd60 is InitSpaceGame and 00fdbee0 is EnterSpaceGame, not TransitionFromLoad*. Only Init, InitSpaceGame, EnterSpaceGame, ShutdownSPG and Shutdown names look right. Scripts already get app-mode and stage change events, so value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::Init | 0x00fdcd40 | 0x00fdcd30 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:5168 |
| SP::cAppModeSpace::TransitionFromLoadShared | 0x00fdbd60 | 0x00fdbd50 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:4664 |
| SP::cAppModeSpace::TransitionFromLoadToGalaxy | 0x00fdbee0 | 0x00fdbed0 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:4706 |
| SP::cAppModeSpace::ShutdownSPG | 0x00fdc150 | 0x00fdc140 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:4781 |
| SP::cAppModeSpace::Shutdown | 0x00fde180 | 0x00fde170 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:5620 |
| SP::cAppModeSpace::TransitionToDesktop | 0x00fdc9e0 | 0x00fdc9d0 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:5089 |
| SP::cAppModeSpace::TransitionFromEntryToNewGame | 0x00fe0570 | 0x00fe0560 | equivalent | src/game/SPGonzago/SPAppModeSpace.cpp:6367 |
| SP::cAppModeSpace::TransitionFromLoadToSolar | 0x00fe19a0 | 0x00fe1990 | exact | match/slices/s00fe0f40/s00fe0f40.cpp |

**Player theme for object templates**

- What the game does: SetTheme stores the player's theme ID and sets it on the object template database, or clears the theme when the ID is zero.
- What a mod could do: Switch the visual theme used for newly created object templates.
- Luau API it suggests: `game.player.setTheme(id)`
- Value / difficulty: low / easy. Access: call, write-field.
- Data involved: Theme field mThemeID.
- Trust: verification level `code`. Not tried in the game. Review note: Read SetTheme: stores mThemeID and calls ObjectTemplateDB SetTheme or ClearTheme. Confirmed. Value lowered, a small helper.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPlayer::SetTheme | 0x00c75580 | 0x00c75720 | exact | src/game/SPGonzago/SPPlayer.cpp:2176 |

**UFO save/load and context change**

- What the game does: Write and Read serialize the UFO state. GetFieldValues exposes fields for the serializer. OnContextChange runs when the UFO's context changes (space, planet, galaxy), and Shutdown tears down. GetScale returns the UFO scale (complete-not-exact).
- What a mod could do: Read the UFO's serialized fields for a save inspector, or hook context changes.
- Luau API it suggests: `game.ufo.fields() and game.events.on('ufo.contextChanged', fn)`
- Value / difficulty: low / easy. Access: read-field, event.
- Trust: verification level `name-only`. GetScale is complete but not byte-exact. Read-only access is the safe first step. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPGameDataUFO::Read | 0x00c37a90 | 0x00c37bf0 | exact | match/slices/s00c37a90/s00c37a90_lift.cpp |
| SP::cSPGameDataUFO::Write | 0x00c36ee0 | 0x00c37040 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2176 |
| SP::cSPGameDataUFO::GetFieldValues | 0x00c3bc80 | 0x00c3bde0 | exact | src/game/SPGonzago/SPGameDataUFO.cpp:2920 |
| SP::cSPGameDataUFO::OnContextChange | 0x00c3a2b0 | 0x00c3a410 | equivalent | - |
| SP::cSPGameDataUFO::GetScale | 0x00c3ae70 | 0x00c3afd0 | complete-not-exact | - |

**Space state names and the community editor state machine**

- What the game does: The space mode's state machine is given names for three states: 'Space: normal', 'Space: banning content' and 'Space: inpsecting content' (the last spelling is in the code). It loads the state machine 'UIMachineCommunityEditor' for the community editor UI. The space mode's Init and Write and Read functions save and restore this state with the mode's data.
- What a mod could do: Add states to the community editor, or read the space mode's current state name.
- Luau API it suggests: `game.space.state()`
- Value / difficulty: low / easy. Access: read-field, call.
- Data involved: State names 'Space: normal', 'Space: banning content', 'Space: inpsecting content'. State machine 'UIMachineCommunityEditor'.
- Trust: verification level `name-only`. The state machine's transitions are in another file. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::LoadStateMachine | 0x00fe1a20 | 0x00fe1a10 | equivalent | src/game/SPGonzago/SPAppModeSpace.cpp:6570 |
| SP::cAppModeSpace::Write | 0x00fdaa90 | 0x00fdaa80 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:4213 |
| SP::cAppModeSpace::Read | 0x00fdab40 | 0x00fdab30 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:4220 |

### Camera, HUD, UI, minimap and presentation

Cameras, HUD helpers, the minimap, rollovers, visual effects and other presentation code. (18 capabilities.)

**Solar and galaxy camera tuning via a property list**

- What the game does: ReadProperties loads camera config from property list instance 0x521d0174 (group 0x2ae0c7e) and reads about 80 values with hard-coded defaults: zoom min/max (20 and 2400 for solar, 0.1 and 1500 for galaxy), transition distances, planet approach offsets (1000 far, 1500 near) and ramp altitudes (500 to 800), snap distance 200, and angles (60 degrees, 15 degrees). Values are read as bool, float, or degrees.
- What a mod could do: Change zoom limits, planet approach distances, snap behaviour or camera angles without code changes; ship camera presets for a mod or a cinematic mode.
- Luau API it suggests: `ribosome.tuning.camera.set('solar.maxZoom', 3000); camera.onActivate(fn)`
- Value / difficulty: medium / easy. Access: tuning, write-field.
- Data involved: Property list instance 0x521d0174, group 0x2ae0c7e. Sample keys: 0x469153d (bool), 0x195a050 (50.0 default), 0x46c082b (2000.0), 0x46d60ad (snap distance 200.0), 0x195a064 (60 deg), 0x63c0261 (1500.0), 0x6295b9e and 0x37e593a (approach offsets), 0x6491aed and 0x6491aef (ramp altitudes), 0x195a021 and 0x195a020 (solar min and max zoom), 0x195a001 and 0x195a000 (galaxy min and max zoom).
- Trust: verification level `code`. Read from decompiled code only; not tried in game. Each key's exact meaning is inferred from the variable name and the call site. Group and instance IDs are hashes, so names must be recovered by hashing candidates. Review note: Checked ReadProperties: property list 0x521d0174 in group 0x2ae0c7e is read with hard-coded defaults. It is a data file, so editing it needs a property override, not a script hook. Value set to medium.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cDefaultCameraController::ReadProperties | 0x0101fb40 | 0x0101f9f0 | exact | src/game/SPGonzago/SPSolarSystemCameraController.cpp:3304 |
| SP::cDefaultCameraController::Activate | 0x01020fc0 | 0x01020e70 | exact | src/game/SPGonzago/SPSolarSystemCameraController.cpp:3474 |

**Civ camera tracking**

- What the game does: cCivModeStrategy::SetCameraTrackObject sets which object the civ-mode camera follows.
- What a mod could do: Make the camera follow a chosen object in civ mode, such as a city or vehicle.
- Luau API it suggests: `game.camera.track(obj)`
- Value / difficulty: medium / easy. Access: call, hook.
- Trust: verification level `unchecked`. Behaviour beyond setting the target is not in this batch. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCivModeStrategy::SetCameraTrackObject | 0x00cf8d70 | 0x00cf8ed0 | exact | src/game/SPGonzago/_at_00cf8d70.cpp:111 |

**Free Camera debug toggle**

- What the game does: A debug toggle switches a free camera on and off, showing the strings 'Free Camera ON' and 'Free Camera OFF'. It reads the active camera, sets a flag, and updates the tribe mode strategy.
- What a mod could do: Enable a free-fly camera for screenshots or debugging, or bind it to a hotkey.
- Luau API it suggests: `game.camera.freeCam(true)`
- Value / difficulty: medium / easy. Access: call, hook.
- Data involved: strings 'Free Camera ON'/'Free Camera OFF'; flag at +0xc8; camera command id 0xcf0a771b
- Trust: verification level `unchecked`. Hidden debug feature. Not tested in game for behaviour. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CInput::F_cd0950 (Free Camera toggle) | 0x00cd0950 | 0x00cd0ad0 | exact | src/game/SPGonzago/_at_00cd0000.cpp:123 |

**Hit spheres and gameplay markers**

- What the game does: cHitSphere holds a position and radius and sets them through SetSphere. Its shutdown and write are standard. cGameplayMarker::Destroy removes marker objects, and RetailSolarHitSphere exposes a solar sphere as an interface.
- What a mod could do: Place or query invisible hit regions for scripted triggers, or spawn markers as waypoints.
- Luau API it suggests: `game.hitSphere.create(pos, radius)`
- Value / difficulty: low / easy. Access: call, write-field.
- Data involved: cSPVector3 position; float radius
- Trust: verification level `unchecked`. Callers that create hit spheres are outside this batch, so their use cases are unverified. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cHitSphere::SetSphere | 0x00c3f160 | 0x00c3f2c0 | exact | src/game/SPGonzago/_at_00c30000.cpp:1804 |
| cGameplayMarker::Destroy | 0x00c3f1f0 | 0x00c3f350 | exact | src/game/SPGonzago/_at_00c30000.cpp:1819 |
| cHitSphere::Write | 0x00c3f340 | 0x00c3f4a0 | exact | src/game/SPGonzago/_at_00c30000.cpp:1849 |
| RetailSolarHitSphere::AsInterface | 0x00c3f1d0 | 0x00c3f330 | exact | src/game/SPGonzago/_at_00c30000.cpp:1811 |

**Space HUD show, hide and toggle helpers**

- What the game does: ShowAll and HideAll toggle the space HUD. ToggleSlotsUI and ToggleMinimapUI flip the slots and minimap panels. ShowCameraControls shows eight camera control windows. UpdateGlobal sets a progress value on a global bar and shows two windows. ShowSavedGames opens the saved games list.
- What a mod could do: Hide the HUD for a cinematic, toggle the minimap from a hotkey, or set a global progress bar from a mod.
- Luau API it suggests: `game.ui.hideHud(); game.ui.toggleMinimap()`
- Value / difficulty: medium / easy. Access: call, write-field.
- Data involved: Window IDs 0x4cab570 to 0x5cab571 (camera); 0x4d039a8; progress key 0x1c404ac; windows 0x6396b68 and 0x6396b78.
- Trust: verification level `unchecked`. Window IDs are hashes. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::HideAll | 0x01066d60 | 0x01066d70 | exact | src/game/SPGonzago/SPUISpace.cpp:7145 |
| SP::cSPUISpace::ShowAll | 0x01066dd0 | 0x01066de0 | exact | src/game/SPGonzago/SPUISpace.cpp:7162 |
| SP::cSPUISpace::ToggleSlotsUI | 0x01067fb0 | 0x01067fc0 | exact | src/game/SPGonzago/SPUISpace.cpp:7642 |
| SP::cSPUISpace::ToggleMinimapUI | 0x01068080 | 0x01068090 | exact | src/game/SPGonzago/SPUISpace.cpp:7663 |
| SP::cSPUISpace::ShowCameraControls | 0x01065c30 | 0x01065c40 | exact | src/game/SPGonzago/SPUISpace.cpp:6582 |
| SP::cSPUISpace::UpdateGlobal | 0x01065fe0 | 0x01065ff0 | equivalent | src/game/SPGonzago/SPUISpace.cpp:6675 |
| SP::cSPUISpace::ShowSavedGames | 0x01070890 | 0x010708c0 | equivalent | src/game/SPGonzago/SPUISpace.cpp:10188 |

**Space trading UI resume and hooks**

- What the game does: ResumeSpaceGame and CloseCommScreenToSpace return control to the space trading UI. These are the open and close points of comm screens.
- What a mod could do: Hook comm screen close to refresh a mod's UI or apply custom rewards.
- Luau API it suggests: `ribosome.on('ui.commClosed', fn)`
- Value / difficulty: low / easy. Access: hook, event.
- Trust: verification level `unchecked`. Duplicates the comm screen finding by design; kept separate for UI hooks. Not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ResumeSpaceGame | 0x0102cd30 | 0x0102cd40 | exact | src/game/SPGonzago/SPSpaceCommActions.cpp:850 |
| CloseCommScreenToSpace | 0x0102cd40 | 0x0102cd50 | exact | src/game/SPGonzago/SPSpaceCommActions.cpp:858 |

**Camera chases between galaxy, solar and planet scales**

- What the game does: ChaseFromGalaxyToSolar, ChaseFromSolarToPlanet, ChaseFromPlanetToSolar and ChaseFromSolarToGalaxy animate the camera as the player zooms between scales. UpdateChasingUFOs keeps UFOs in view during the chase. ChangeCameraByOffset moves the camera by an offset, and FaceCameraTowards turns it.
- What a mod could do: Change the zoom-chase feel for a mod; move the camera to a point for a cut-scene; hook the start and end of a zoom.
- Luau API it suggests: `game.camera.chaseTo(scale); ribosome.on('camera.chase', fn)`
- Value / difficulty: medium / medium. Access: hook, call.
- Trust: verification level `unchecked`. Source only; camera state fields not named. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorSpaceGame::ChaseFromGalaxyToSolar | 0x010077e0 | 0x01007680 | equivalent | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:3944 |
| SP::cSPSimulatorSpaceGame::ChaseFromSolarToPlanet | 0x01007bf0 | 0x01007a90 | equivalent | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:4027 |
| SP::cSPSimulatorSpaceGame::ChaseFromPlanetToSolar | 0x01007ed0 | 0x01007d70 | equivalent | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:4101 |
| SP::cSPSimulatorSpaceGame::ChaseFromSolarToGalaxy | 0x01008100 | 0x01007fa0 | equivalent | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:4167 |
| SP::cSPSimulatorSpaceGame::ChangeCameraByOffset | 0x01003c60 | 0x01003b00 | equivalent | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2552 |
| SP::cSPSimulatorSpaceGame::FaceCameraTowards | 0x01004c80 | 0x01004b20 | partial | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2658 |

**When space communication and camera buttons are enabled**

- What the game does: UpdateCommButtons decides whether the communication button shows. It is hidden when the game is busy (input, bake splash, trigger manager or avatar busy) or when the universe context is 2, or 1 with a zero inventory flag. When shown, it asks the comm manager whether a space tool can be selected for the star's comm context.
- What a mod could do: Know when the player can communicate with a civilization in space, or force the button on or off.
- Luau API it suggests: `game.space.commAvailable(); game.space.setCommButton(on)`
- Value / difficulty: medium / medium. Access: read-field, call.
- Data involved: Universe context values 1 and 2; inventory field m74c; comm context from star record.
- Trust: verification level `unchecked`. Universe context values are inferred. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::UpdateCommButtons | 0x0106a7b0 | 0x0106a7d0 | equivalent | src/game/SPGonzago/SPUISpace.cpp:8720 |
| cSPUISpace::FUN_0106b220 (badge refresh) | 0x0106b220 | 0x0106b250 | exact | src/game/SPGonzago/SPUISpace.cpp:9004 |

**Food web slots and windows**

- What the game does: InitFoodwebInfo and SetupFoodwebWindows build the food web info vector and its windows. The slot vector resizes to a count.
- What a mod could do: Read or change the food web panel content.
- Luau API it suggests: `game.foodweb.info()`
- Value / difficulty: low / medium. Access: call, read-field.
- Data involved: cFoodwebSlotInfo entries.
- Trust: verification level `unchecked`. Not read in depth; purpose of the food web entries is inferred from names. Code reading only; not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::InitFoodwebInfo | 0x01071a00 | 0x01071a30 | exact | src/game/SPGonzago/SPUISpace.cpp:10715 |
| SP::cSPUISpace::SetupFoodwebWindows | 0x01071c20 | 0x01071c50 | exact | src/game/SPGonzago/SPUISpace.cpp:10778 |
| eastl::vector<SP::cSPUISpace::cFoodwebSlotInfo,eastl::sp_vector_allocator>::resize | 0x01070af0 | 0x01070b20 | exact | src/game/SPGonzago/SPUISpace.cpp:10226 |

**Space game init, config refresh, minimap and territory display** (Ribosome already has part of this: the editor enter event)

- What the game does: Init sets up the space game; ConfigUpdated re-reads the config when the settings change; InitMiniMap builds the minimap; ShowPlayerCityTerritories shows the player's city territories; OnEnterLevelEditor handles entry into the level editor; PlanetContextDeactivate runs when leaving a planet.
- What a mod could do: React to config changes in a mod; redraw a custom minimap overlay; react when the level editor opens.
- Luau API it suggests: `ribosome.on('space.init', fn); ribosome.on('space.configChanged', fn); ribosome.on('levelEditor.enter', fn)`
- Value / difficulty: medium / easy. Access: hook, event, call.
- Trust: verification level `unchecked`. Source only; the level-editor hook may duplicate the existing editor enter event that Ribosome already exposes. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorSpaceGame::ConfigUpdated | 0x010060d0 | 0x01005f70 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:3121 |
| SP::cSPSimulatorSpaceGame::InitMiniMap | 0x01005130 | 0x01004fd0 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2778 |
| SP::cSPSimulatorSpaceGame::ShowPlayerCityTerritories | 0x010050d0 | 0x01004f70 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2759 |
| SP::cSPSimulatorSpaceGame::OnEnterLevelEditor | 0x01003070 | 0x01002f10 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2159 |
| SP::cSPSimulatorSpaceGame::Init | 0x01006ef0 | 0x01006d90 | equivalent | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:3649 |
| SP::cSPSimulatorSpaceGame::PlanetContextDeactivate | 0x0100a960 | 0x0100a800 | equivalent | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:4717 |

**Planet mouse down and space-mode mouse and key input**

- What the game does: PlanetOnMouseDown (in the space mode) runs when the player presses the mouse over a planet in space. PlanetOnMouseDownOverTerrain handles the same action for terrain. OnMouseDown, OnMouseUp and OnKeyUp handle the space-mode input. The space mode also toggles a banning-content mode (message 0x44eaa93) and a second mode (0x620222b) that uses the same cursor pick. Each of these is a plain handler; the logic inside was not traced in full.
- What a mod could do: Intercept clicks on planets in space, add a hotkey in space mode, or change the cursor pick logic.
- Luau API it suggests: `ribosome.on('space.planet_click', fn(planet, button)); game.input.set_trigger_config('...')`
- Value / difficulty: medium / medium. Access: hook, call.
- Data involved: Input mode values 0, 1, 2 (GameInputManager mode). Trigger config 'TriggerConfigSpaceFlight' and 'TriggerConfigSpaceGame', and 'TriggerConfigWASD' with a French variant. Key 0xcdcdcdcd probe.
- Trust: verification level `unchecked`. The internal flow of each handler was only skimmed. Not tried in game. Review note: Not opened; first-pass text kept.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::PlanetOnMouseDown | 0x00fdb330 | 0x00fdb320 | equivalent | src/game/SPGonzago/SPAppModeSpace.cpp:4408 |
| SP::cAppModeSpace::PlanetOnMouseDownOverTerrain | 0x00fda2e0 | 0x00fda2d0 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:3953 |
| SP::cAppModeSpace::OnMouseDown | 0x00fdc520 | 0x00fdc510 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:4909 |
| SP::cAppModeSpace::OnMouseUp | 0x00fd9f70 | 0x00fd9f60 | equivalent | src/game/SPGonzago/SPAppModeSpace.cpp:3920 |
| SP::cAppModeSpace::OnKeyUp | 0x00fd9ce0 | 0x00fd9cd0 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:3778 |
| SP::cAppModeSpace::SetDefaultPickPriority | 0x00fddba0 | 0x00fddb90 | equivalent | src/game/SPGonzago/SPAppModeSpace.cpp:5586 |

**Minimap icons and zoo markers**

- What the game does: CreateMinimapIcon adds a minimap icon for a space source, coloured with the empire's colour (alpha set from a constant). SetZooMarker sets a zoo marker. ColorRGBAToU32 packs colours.
- What a mod could do: Add a custom minimap icon for a mod object, or change the colour of a marker.
- Luau API it suggests: `ribosome.space.minimap.addIcon(obj, color)`
- Value / difficulty: low / easy. Access: call.
- Data involved: Minimap icon type flag 0x40000.
- Trust: verification level `name-only`. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CreateMinimapIcon | 0x01042080 | 0x01042090 | exact | src/game/SPGonzago/SPSpaceUtilities.cpp:448 |
| SP::SetZooMarker | 0x01043fd0 | 0x01043fe0 | equivalent | src/game/SPGonzago/SPSpaceUtilities.cpp:831 |
| SP::ColorRGBAToU32 | 0x004580c0 | 0x00458590 | equivalent | src/game/SPGonzago/SPSpaceUtilities.cpp:417 |
| FUN_010421c0 | 0x010421c0 | 0x010421d0 | equivalent | src/game/SPGonzago/SPSpaceUtilities.cpp:484 |

**Empire news feed population**

- What the game does: cEmpire::PopulateFeed_010655a0 refreshes the feed list for the empire: it sets feed state, reserves each feed item and reselects the selected entry.
- What a mod could do: Push a custom news item or react when the feed refreshes.
- Luau API it suggests: `ribosome.on('space.feedRefreshed', fn)`
- Value / difficulty: low / hard. Access: call, hook.
- Data involved: mpFeedList, mpSelected
- Trust: verification level `name-only`. Partial reading only. The feed item contents were not read. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cEmpire::PopulateFeed_010655a0 | 0x010655a0 | 0x010655b0 | partial | src/game/SPGonzago/_at_01060000.cpp:404 |

**Star and civilization rollover text**

- What the game does: UpdateStarRollover looks up the object under the cursor and shows a rollover with its text on a grid position. It hides the rollover when an overlay or modal state is active, or when the mode is one of the blocking states. UpdateStarRollover for civilizations is a related path.
- What a mod could do: Add information to the star rollover, or read which star is under the cursor.
- Luau API it suggests: `game.starmap.hoveredStar()`
- Value / difficulty: low / easy. Access: read-field, call.
- Data involved: Rollover text window 0x1c22501; star query FUN_01036e20.
- Trust: verification level `name-only`. Blocking-state predicates are unnamed. Code reading only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::UpdatePtolemaicRollover | 0x010691e0 | 0x010691f0 | equivalent | src/game/SPGonzago/SPUISpace.cpp:8262 |
| cSPUISpace::FUN_010697b0 (civ rollover) | 0x010697b0 | 0x010697c0 | equivalent | src/game/SPGonzago/SPUISpace.cpp:8349 |

**Spatial object visual effects and animation state**

- What the game does: cSpatialObjectView creates and controls visual effects (CreateEffect with 1, 3 or 4 arguments, CreateAndStartEffect, StartEffect, DestroyEffect, DestroyAllEffects) and checks whether an effect is running. It also sets the model, reports visibility and in-world state, and starts or stops animations (SetAnimationsRunning). DestroyAllEffects skips effects of type 0x2abf6155 when forced.
- What a mod could do: Attach a custom effect to a planet or UFO, stop or start effects by ID, or read whether a space object is visible.
- Luau API it suggests: `ribosome.space.effects.start(obj, effectId); ribosome.space.object.isVisible(obj)`
- Value / difficulty: medium / medium. Access: call, read-field, write-field.
- Data involved: Effect type check 0x2abf6155 in DestroyAllEffects.
- Trust: verification level `name-only`. SetAnimationsRunning is partial. Not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSpatialObjectView::CreateAndStartEffect | 0x00c888e0 | 0x00c88a70 | exact | src/game/SPGonzago/SPSpatialObjectView.cpp:441 |
| SP::cSpatialObjectView::StartEffect | 0x00c88980 | 0x00c88b10 | exact | src/game/SPGonzago/SPSpatialObjectView.cpp:486 |
| SP::cSpatialObjectView::DestroyEffect | 0x00c8ad30 | 0x00c8aec0 | exact | src/game/SPGonzago/SPSpatialObjectView.cpp:687 |
| SP::cSpatialObjectView::DestroyAllEffects | 0x00c8b0a0 | 0x00c8b230 | exact | src/game/SPGonzago/SPSpatialObjectView.cpp:837 |
| SP::cSpatialObjectView::CreateEffect | 0x00c8b040 | 0x00c8b1d0 | exact | src/game/SPGonzago/SPSpatialObjectView.cpp:820 |
| SP::cSpatialObjectView::EffectIsRunning | 0x00c88940 | 0x00c88ad0 | exact | src/game/SPGonzago/SPSpatialObjectView.cpp:468 |
| SP::cSpatialObjectView::GetEffect | 0x00c88910 | 0x00c88aa0 | exact | src/game/SPGonzago/SPSpatialObjectView.cpp:451 |
| SP::cSpatialObjectView::SetModel | 0x00e929b0 | 0x00e92990 | exact | src/game/SPGonzago/SPSpatialObjectView.cpp:1131 |
| SP::cSpatialObjectView::GetIsVisible | 0x00e92c80 | 0x00e92c60 | exact | src/game/SPGonzago/SPSpatialObjectView.cpp:1270 |
| SP::cSpatialObjectView::GetIsInWorld | 0x00e92c60 | 0x00e92c40 | exact | src/game/SPGonzago/SPSpatialObjectView.cpp:1258 |
| SP::cSpatialObjectView::SetAnimationsRunning | 0x00e93160 | 0x00e93140 | partial | src/game/SPGonzago/SPSpatialObjectView.cpp:1281 |

**Per-ability UFO effects: AoE repair, rally call, shield, cloak, radar**

- What the game does: The UFO view flags an effect when the UFO's state flag is set, then creates it through the effects manager and starts it. AoE repair uses effect key 0xa0018993 (with a second key when a state is active). Rally call, shield, cloak and radar have their own update functions. Shield stops its effect when the contact is no longer latched or the state is 1.
- What a mod could do: Change the look of UFO abilities, or add a new ability effect that follows the same flag pattern.
- Luau API it suggests: `ribosome.presentation.ufoAbilityEffect(ability, effectName)`
- Value / difficulty: low / easy. Access: hook.
- Data involved: Effect key 0xa0018993 and 0xb8438bce (offset); flags 2 (AoE repair), 5 and 6 (unlock sounds/effects); UI_unlock_space_rare and UI_unlock_space_tool effect keys (FNV1 hash of these strings)
- Trust: verification level `name-only`. Flag meanings inferred from the effect each one creates. Code reading only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUFOGfx::UpdateAOERepairEffect | 0x00e99f90 | 0x00e99f70 | exact | src/game/SPGonzago/SPViewObjectUFO.cpp:2928 |
| SP::cSPUFOGfx::UpdateRallyCallEffect | 0x00e9a0c0 | 0x00e9a0a0 | exact | src/game/SPGonzago/SPViewObjectUFO.cpp:2959 |
| SP::cSPUFOGfx::UpdateShieldEffect | 0x00e9a360 | 0x00e9a340 | exact | src/game/SPGonzago/SPViewObjectUFO.cpp:3030 |
| SP::cSPUFOGfx::UpdateCloakEffect | 0x00e9a590 | 0x00e9a570 | exact | src/game/SPGonzago/SPViewObjectUFO.cpp:3098 |
| SP::cSPUFOGfx::UpdateRadarEffect | 0x00e9cf30 | 0x00e9cf10 | equivalent | - |

**UFO visibility, shadow, ring, trail and hit effects**

- What the game does: SetVisible turns the UFO view and its shadow on or off. UpdateShadow, UpdateRing and UpdateTrail update the shadow, selection ring and trail. CreateHitEffects and UpdateHitEffects manage hit effects, with a collision effect list. SetUFOModel picks the UFO model, and Init sets up the view.
- What a mod could do: Change the UFO's trail, ring or hit look, or swap its model.
- Luau API it suggests: `ufo.setVisible(bool); ufo.setModel(name)`
- Value / difficulty: low / easy. Access: call.
- Trust: verification level `name-only`. Two functions are not byte-exact. Code reading only; not tried in game. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUFOGfx::SetVisible | 0x00e98db0 | 0x00e98d90 | exact | src/game/SPGonzago/SPViewObjectUFO.cpp:2332 |
| SP::cSPUFOGfx::UpdateShadow | 0x00e998d0 | 0x00e998b0 | complete-not-exact | src/game/SPGonzago/SPViewObjectUFO.cpp:2783 |
| SP::cSPUFOGfx::UpdateRing | 0x00e99c50 | 0x00e99c30 | complete-not-exact | src/game/SPGonzago/SPViewObjectUFO.cpp:2862 |
| SP::cSPUFOGfx::UpdateTrail | 0x00e99550 | 0x00e99530 | equivalent | src/game/SPGonzago/SPViewObjectUFO.cpp:2648 |
| SP::cSPUFOGfx::UpdateHitEffects | 0x00e9b2b0 | 0x00e9b290 | equivalent | src/game/SPGonzago/SPViewObjectUFO.cpp:3419 |
| SP::cSPUFOGfx::CreateHitEffects | 0x00e9bb40 | 0x00e9bb20 | equivalent | - |
| SP::cSPUFOGfx::SetUFOModel | 0x00e9a940 | 0x00e9a920 | equivalent | src/game/SPGonzago/SPViewObjectUFO.cpp:3204 |
| SP::cSPUFOGfx::Init | 0x00e9b1a0 | 0x00e9b180 | equivalent | src/game/SPGonzago/SPViewObjectUFO.cpp:3376 |

**Empire list panel (rares)**

- What the game does: cEmpire (in the rares UI) builds the left-hand list of empires, with PopulateLeft and DefineLeftScroll for scroll and selection handling. Strings are stored in a cString12 type with range assignment.
- What a mod could do: Add or reorder entries in the empire list from script. Read which empires the panel lists.
- Luau API it suggests: `ui.empireList.populate(list)`
- Value / difficulty: low / medium. Access: call.
- Data involved: No stable IDs read in this batch.
- Trust: verification level `name-only`. Read from the decompiled C++ only; not tested in the game. The panel's data source is not visible here, and the class name is a placeholder. Review note: Judged from names and signatures; source not opened.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUIRares::PopulateSelected | 0x01064b60 | 0x01064b70 | equivalent | src/game/SPGonzago/SPUIRares.cpp:367 |
| cEmpireB::DefineLeftScroll_01064f00 | 0x01064f00 | 0x01064f10 | exact | src/game/SPGonzago/SPUIRares.cpp:470 |
| cEmpire::OnWinProcAdd_01064a00 | 0x01064a00 | 0x01064a10 | exact | src/game/SPGonzago/SPUIRares.cpp:312 |

### Startup, configuration and cheats

Command-line switches, directories, plugin loading, graphics init and the cheat commands. (11 capabilities.)

**Command-line switches that change startup behavior**

- What the game does: Init, PreInit, Configure and SetupDirectories read a set of command-line switches: devDirs, shipDirs, dataDir, baseGame, userDataDir, dataBaseDir, noPlugins, safe, demo, noDemo, dev, noDev, writeableData, flock, vSync, noVSync, r (WxH resolution), w (windowed), f (fullscreen), mce (sets a server cheat flag), noMP, noBackground, jobThreads, jobPriority, dumptelemetry. safe skips saved preferences and plugin loading; noPlugins disables plugin loading; dumptelemetry turns on telemetry file dumps.
- What a mod could do: A launcher or Ribosome can pass these switches. A mod can detect safe mode and turn itself off. A mod can read the effective data and user directories to find its own files.
- Luau API it suggests: `ribosome.app.hasSwitch('safe'); ribosome.app.switchValue('dataDir')`
- Value / difficulty: low / easy. Access: read-field, call.
- Data involved: Switch names listed in what_it_does; mDevDirs and mBaseGameMode flags; r takes a WxH string parsed with %dx%d.
- Trust: verification level `code`. Switch meanings are inferred from names and the code that reads them. The purpose of mce and flock is unknown. Init and Configure are equivalent, not byte-exact. Switch parsing is in CommandLine, which is not in this batch. Review note: Checked: Init reads command-line switches before scripts run; no script can use them. Value lowered to low.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppSystem::Init | 0x007e67a0 | 0x007e6850 | exact | src/game/SPEngine/SPAppSystem.cpp:1126 |
| SP::cAppSystem::PreInit | 0x007e8ba0 | 0x007e8c40 | exact | src/game/SPEngine/SPAppSystem.cpp:1685 |
| SP::cAppSystem::Configure | 0x007e7380 | 0x007e7430 | equivalent | src/game/SPEngine/SPAppSystem.cpp:1414 |
| SP::cAppSystem::SetupDirectories | 0x007e7d00 | 0x007e7db0 | exact | src/game/SPEngine/SPAppSystem.cpp:1490 |

**Named directory registry (data, user data, config, locale, temp, plugins)**

- What the game does: Directories are registered under hashed IDs. GetDirFromID returns the path for an ID and GetDataDir returns the data directory. SetupDirectories registers the exe dir, data dir, locale dir, config dir, user data dir, temp dir, and a base-data pair when dev dirs are in use. Paths come from switches, the exe location, or defaults such as Data/, BaseData, UserData/ and Config/.
- What a mod could do: A mod can find the data, user, config and temp folders without hard-coding paths, and can write its own settings or cache files in the right place.
- Luau API it suggests: `ribosome.paths.get('data' | 'user' | 'config' | 'temp' | 'locale')`
- Value / difficulty: low / easy. Access: read-field, call.
- Data involved: Directory IDs: 0xa0214a exe dir; 0xa02149 data dir; 0xa0214b user data dir; 0x45962cc locale dir; 0xa0214f config dir; 0xa02151 temp (or app data, depending on branch); 0x6cbed39 base data dir; 0x6cbed3a base locale dir; 0x39b84d3 plugins override; 0xa02149 is also GetDataDir's key.
- Trust: verification level `unchecked`. Which of 0xa02151 means temp or app data depends on the branch taken in SetupDirectories. RegisterDirectory's body is not in this batch. The IDs are hashed names; their original names are not recovered here. Review note: Name-level only; directories are fixed before scripts load. Value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetDirFromID | 0x006886b0 | 0x00688650 | exact | src/game/SPEngine/SPDirectories.cpp:95 |
| SP::GetDataDir | 0x00688cb0 | 0x00688ca0 | exact | src/game/SPEngine/SPDirectories.cpp:107 |
| SP::cAppSystem::SetupDirectories | 0x007e7d00 | 0x007e7db0 | exact | src/game/SPEngine/SPAppSystem.cpp:1490 |

**Plugin DLL loading from the plugins directory**

- What the game does: Unless -noPlugins or -safe is given, LoadPlugins scans the plugins directory (overridable through directory ID 0x39b84d3, otherwise the default plugins dir) for DLLs and loads each one into mPluginLibraries, skipping names that start with msvc. It always returns true, and no error reporting is visible.
- What a mod could do: Native mod DLLs load at startup with no change to the game executable. This is the hook point a script extender would sit on.
- Luau API it suggests: `ribosome.plugins.list(); ribosome.plugins.onLoad(fn)`
- Value / difficulty: low / medium. Access: call, hook.
- Data involved: Directory ID 0x39b84d3 (plugins override); gDllMask; msvc prefix filter; switches noPlugins and safe.
- Trust: verification level `code`. The default plugins directory and the load order are not visible in this batch. This file does not show whether Ribosome loads through this path. Load failures are not reported here. Needs a check in game. Review note: LoadPlugins body checked: scans the plugins dir (override id 0x39b84d3), skips names starting with msvc, loads each DLL. Native DLL loading is what Ribosome itself needs; script authors gain nothing from it, so value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppSystem::LoadPlugins | 0x007e8760 | 0x007e8810 | equivalent | src/game/SPEngine/SPAppSystem.cpp:1627 |
| SP::cAppSystem::InitPlugins | 0x007e9300 | 0x007e93d0 | exact | src/game/SPEngine/SPAppSystem.cpp:1834 |

**Cheat manager link and space tool cheat command class**

- What the game does: The space UI destructor calls into the cheat manager to unregister, and a space tool cheat command class exists (only its destructor was read). The cheat command body was not read.
- What a mod could do: Find the space tool cheat hook point and add mod cheats beside it.
- Luau API it suggests: `ribosome.cheats.register(name, fn)`
- Value / difficulty: medium / medium. Access: hook, call.
- Data involved: Cheat manager virtual slot 0x1c; command class name nSpaceCheats::cCommandToolCheat.
- Trust: verification level `unchecked`. Only the destructor was read, so the cheat command names and effects are unknown. Code reading only; not tried in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUISpace::~cSPUISpace | 0x0106f5b0 | 0x0106f5e0 | exact | src/game/SPGonzago/SPUISpace.cpp:9970 |
| SP::nSpaceCheats::cCommandToolCheat::`scalar deleting destructor' | 0x01066360 | 0x01066370 | exact | match/synth/scalar_deldtor_base_ext.cpp |

**Space cheat command: flags, options and developer macros**

- What the game does: cCommandSpace::Execute parses flags and options and runs a long list of debug actions. Flags include energy, capture, warValue, starValue, year, siderealDay, day, startEvent, setRelationship, addCargo (slot, animal, plant, rare), findAllRares, enableGetOut, solarrollover, picking, testTravel, zones, trade, demotrade, allEmpires, vtune, reach, dumpEventTimes, money, lategame, initPlanetRecords, initStarRecords, listempires, dumprel, asteroids, debug, wildlife, dump, gotoSave, oursystem or sol, flyto, wormhole, setarchetype, setempiretrait, drone, forceautosave, clearplanet, taketurn, runcinematic, rename, planet, regen_planet and listcomm. Several flags (demo, alex, baris, cricket) chain other commands as presets named after developers. listPlants and listAnimals are marked obsolete or disabled.
- What a mod could do: Use or extend the cheat console for testing. Add a mod command that runs the same actions, or read the dump and event-timing output.
- Luau API it suggests: `ribosome.cheat.register('mycheat', fn(args))`
- Value / difficulty: medium / easy. Access: call, hook.
- Data involved: Developer preset strings: 'tool enable all', 'space -allEmpires', 'space -solarrollover', 'space -debug r', 'mission dd'. Cricket rare counter prints 'Found %.1f rares with %.1f repeats'. Event timing dump labels: PirateRaid, RaidPlunder, BioDisaster.
- Trust: verification level `code`. Not tried in game. The batch names the developer presets, so their meaning is taken from the strings. Some flags print 'obsolete' or 'Disabled'. Review note: Checked: cCommandSpace::Execute parses flags such as 'energy'. Rest of the flag list not re-read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::nSpaceCheats::cCommandSpace::Execute | 0x01025840 | 0x01025850 | equivalent | src/game/SPGonzago/SPSpaceCheats.cpp:2299 |
| SP::nSpaceCheats::sMoveUFOToStarRecord | 0x010229d0 | 0x010228c0 | exact | src/game/SPGonzago/SPSpaceCheats.cpp:1814 |

**Make-trade-routes cheat**

- What the game does: Runs the cheat that gathers all trade game-data objects from the noun manager and activates a route for each one that is not destroyed, through the planet noun manager.
- What a mod could do: Call the same code from a mod to create all trade routes in one step, for testing a new economy setup.
- Luau API it suggests: `game.cheats.run('makeTradeRoutes')`
- Value / difficulty: low / easy. Access: call.
- Data involved: Command object vtable slot; command description string in the description function.
- Trust: verification level `unchecked`. Cheat command name string is not in the batch. Read from code only; not tried in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCommandMakeTradeRoutes::Execute | 0x00cee1c0 | 0x00cee320 | exact | src/game/SPGonzago/SPCityGameCheatManager.cpp:183 |
| SP::cCommandMakeTradeRoutes::Description | 0x00cedfe0 | 0x00cee140 | exact | match/slices/s00cedfe0/s00cedfe0.cpp |

**Startup switches -safe and -showConfigAlerts and the first-run flag**

- What the game does: cConfigManagerInit.Init reads the command line for -safe and -showConfigAlerts, records first-run state, registers the option cheat, adds the resolution option and loads the resolution options.
- What a mod could do: Know whether the game started in safe mode or first run; a mod can read these to decide whether to load its own UI.
- Luau API it suggests: `game.startup.safeMode(), game.startup.firstRun()`
- Value / difficulty: low / easy. Access: read-field.
- Data involved: Command-line switches 'safe' and 'showConfigAlerts'. Config state fields mSafeMode, mUnknownAD (its meaning unconfirmed), mFirstRun.
- Trust: verification level `unchecked`. Field meaning for mUnknownAD is not confirmed. Review note: Startup switches are read before scripts run. Value lowered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cConfigManagerInit::Init | 0x007cd7a0 | 0x007cd850 | equivalent | src/game/SPEngine/SPAppConfigManager.cpp:2848 |
| SP::cConfigManager::Init | 0x00541680 | 0x00541680 | equivalent | src/game/SPEngine/SPAppConfigManager.cpp:1180 |

**Level unlock cheats registered with the Galaxy entry app**

- What the game does: RegisterSmall registers a small object under the name GalaxyGameEntry with a command block. The arg-script spec MakeLevelCheats defines a 'Level Cheats' group with two switches, -unlock (all game levels) and -unlockAdventures (all Maxis adventures). ArgCmd::Parse sets a bit in g_16a1344 at +0x1f5 for the first switch and calls FUN_00f2dde0_ for the second.
- What a mod could do: Expose a hotkey or console command that unlocks all levels or adventures, or read the unlock flag after parsing.
- Luau API it suggests: `game.cheats.register('GalaxyGameEntry', {unlockLevels=fn, unlockAdventures=fn}) or game.unlock.levels()`
- Value / difficulty: medium / medium. Access: call, write-field, message.
- Data involved: Cheat strings: Level Cheats, -unlock, -unlockAdventures, group id 0x2ccd1d2, name GalaxyGameEntry. Flag bits at ArgCmd +0x84 bit0 and bit1. Global g_16a1344_s00dd_dd20 +0x1f5.
- Trust: verification level `unchecked`. Bit meanings inferred from one function; the second flag's target FUN_00f2dde0_ is not identified. Not tested in game. Code shows the cheat exists; it has not been tried in the game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| RegisterSmall (GalaxyGameEntry cheat registration) | 0x00ddde80 | 0x00ddde30 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:8870 |
| MakeLevelCheats | 0x00dddf30 | 0x00dddee0 | exact | match/slices/s00dddf30/s00dddf30.cpp |
| ArgCmd::Parse | 0x00dddf90 | 0x00dddf40 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:8900 |
| SP::cGalaxyGameEntryAppMode::Init | 0x00dddfd0 | 0x00dddf80 | exact | src/game/SPGonzago/SPGalaxyGameEntry.cpp:8913 |

**Graphics init and built-in models**

- What the game does: cGraphicsSystem::Init builds the graphics system; CreateBuiltinModels makes a set of simple built-in meshes (for example a box with half-extent 0.1) and reserves room for 16 of them.
- What a mod could do: Create simple debug meshes (markers, boxes) without shipping assets.
- Luau API it suggests: `game.render.debugBox(pos, size)`
- Value / difficulty: medium / medium. Access: call.
- Data involved: built-in mesh vector reserved at 16; box half-extent 0.1f
- Trust: verification level `unchecked`. Only the first part of CreateBuiltinModels was read. Not tried in game. Review note: Not opened; kept as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGraphicsSystem::Init | 0x007a7d50 | 0x007a7e00 | equivalent | src/game/SPEngine/SPGraphicsSystem.cpp:1711 |
| SP::cGraphicsSystem::CreateBuiltinModels | 0x007a7210 | 0x007a72d0 | exact | src/game/SPEngine/SPGraphicsSystem.cpp:1652 |
| SP::CreateGraphicsSystem | 0x007a67e0 | 0x007a68a0 | exact | match/synth/eastl_new_ctor_call_eh.cpp |

**Space-mode cheat keywords**

- What the game does: The space game registers seven cheat keywords with the cheat manager and removes them in Deactivate: 'space', 'badge', 'mission', 'forceplanet', 'ari', 'egs' and 'commui'. A separate 'raid' cheat name is defined in the same file. Deactivate also resets two space graphics objects and the renderer layer 0x17. The keywords are only tied to the cheat manager here; the handlers are in other files.
- What a mod could do: Use the same cheat manager to add mod cheats that only run during space mode, or list the keywords for a menu of debug tools.
- Luau API it suggests: `game.cheats.list() ; game.cheats.register('mymod', fn)`
- Value / difficulty: low / easy. Access: call, read-field.
- Data involved: Cheat keywords: space, badge, mission, forceplanet, ari, egs, commui, raid (raid defined at line 2071), plus a value at DAT_015b734c.
- Trust: verification level `code`. Registration code was not found in the cited function; only RemoveCheat calls. Handler behavior is elsewhere. Cheats are already available in the game's cheat console. Review note: Read the Deactivate function. It only removes the cheat keywords (space, badge, mission, forceplanet, ari, egs, commui and a global at DAT_015b734c); registration is elsewhere. The 'raid' cheat name was not seen.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeSpace::Deactivate | 0x00fda390 | 0x00fda380 | exact | src/game/SPGonzago/SPAppModeSpace.cpp:3982 |

**Terraform debug cheat command and its flags**

- What the game does: cCommandTerraform::Execute is a debug command with flags: abduct (fills inventory with plant and animal species, 50 each, inventory at least 27 slots), biomecolors (toggles biome colour view), atmosphere or a (set atmosphere), temperature or t (set temperature), water, stopcheats (zeroes atmosphere and temperature scales, unpauses), plantsFlood, plantsKill (kills plants at the origin with radius 1000), pause (toggles pause and zeroes scales), ariwip, ufo (moves the UFO 35 units from the city hall), bullseye, waterLava, biosphere, eradicate N KIND (erases 1 to 3 items of kind 1 to 6), freeze, cubemap, plus the cheat toggles.
- What a mod could do: Use the terraform cheats from a mod (for example call plantsKill or eradicate from a script); add a cheat command with the same parser pattern.
- Luau API it suggests: `game.cheat('terraform', {'plantsKill'})`
- Value / difficulty: medium / easy. Access: call, write-field.
- Data involved: Flag strings: abduct, biomecolors, atmosphere/a, temperature/t, water, stopcheats, plantsFlood, plantsKill, pause, ariwip, ufo, bullseye, waterLava, biosphere, eradicate, freeze, cubemap. Globals gAtmosphereScale, gTemperatureScale, gPaused, gBiomeColorsOn.
- Trust: verification level `code`. Debug cheats only. Some paths (ufo, eradicate) are complex. Not tested in game. Review note: Read the start of cCommandTerraform::Execute: the abduct flag fills the inventory with 50 of each plant of the planet (grows slots to 27) and animals. Other flags by name. A debug command, mostly of use as a model for calling those paths.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCommandTerraform::Execute | 0x01049040 | 0x01049050 | exact | src/game/SPGonzago/SPTerraform.cpp:303 |


### Not useful for mods

These were looked at and left out of the capabilities above.

- Window image, open URL and coordinate helpers: Window image, URL and coordinate helpers for the galaxy entry screen; internal UI plumbing, nothing a script would use.
- Mouse move and rollover in the galaxy screen: Mouse move and rollover handlers of the galaxy entry screen; no useful hook for a mod.
- Login button state and online galaxy lookups: Login button state and online lookups; online services are gone, nothing to use.
- Surface decal emit modes and pool: Surface decal emit modes; low-level rendering pool, no clear modder use.
- Civ city input and resource keys: Civ city key handling; internal input plumbing, covered by hotkeys.
- Civ cursor strategy and selection display: Civ cursor strategy; internal display detail, no clear modder use.
- Auto-add spice to cargo is an empty stub: Empty stub; there is nothing to call or change.
- Cheat and tweak flags registered at static init: Static-init stubs with no named addresses of use; nothing a mod can call.
- Save and load of projectile state: Projectile save/load serialization; nothing a modder would change.
- Empire save and load: Empire save/load serialization; hard and no modding use.
- Colony simulator constructor: Colony simulator constructor; no modder-facing behavior.
- Colony tuning property listener: Colony tuning property listener; reload plumbing only.
- Capture planet imposter model: Planet imposter model; cosmetic internals, no clear use.
- Space zoom labels: Zoom label strings; trivial UI plumbing.
- Herd activation gate for the creature tutorial: Creature-tutorial herd gate; narrow and low use.
- Remove a released object from the space tool selection: Selection-list removal helper; internal bookkeeping.
- Foodweb slot lookup from a UI button: Foodweb slot lookup from a button; UI internals with no modder use.
- Empire connection line drawing: Empire connection-line drawing; rendering internals.
- Background simulation ticks for planets and solar systems / Diplomatic standing category for an empire: Merged into other findings (duplicates).
- Timer read from save data: Reads a timer from save data; internal plumbing.
- Species telemetry counter: Internal telemetry counter; no modder use.
- Space tuning initialization defaults: Constructor defaults for tuning that are overwritten by property files; not unique, not a mod hook.
- Turret defense-missile getter: Single field getter for the turret defense missile; nothing to do with it beyond existing tool data.
- Star attribute table (serialised fields): Serialisation attribute table of the star record; no practical hook for scripts.
- Star type checks: binary and can-have-planets: Trivial star type predicates; scripts can read star type elsewhere.
- Plugin DLL loading (kept above for completeness, low value): script authors gain nothing from it, since native loading is what Ribosome itself needs.
- Capabilities marked low value in the sections above (presentation effects, save-file plumbing, UI helpers) are kept in the document only so that the address lists are complete.

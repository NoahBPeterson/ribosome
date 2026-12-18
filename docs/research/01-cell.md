## Cell stage

The Cell stage is the first stage of Spore: the stage in which the player's creature swims, eats, grows through levels and fights with zap, poison and pokes. Almost all of it lives in SPGonzago code (`SPCellGame.cpp`, `SPCellData.cpp`, `SPCellFluid.cpp`): a cell pool, an interaction queue that ends in `sDoEnd`, per-species stats derived from the creature's parts, and property tables for tuning.

A mod could react to deaths, eating and part breaks through a few central hooks (`sDeath_Start`, `sDoEnd`), replace the damage and food rules, change loot and growth, spawn cells and populations, and read or override derived species stats. The tuning tables are the widest area but their runtime record layout is not yet decoded. Health is the int at cell +0x244 (0 to 6) and the species key is at cell +0xfc; most other offsets in this chapter come from reading function bodies and should be checked in the game before use. In the tables the GA column is the Galactic Adventures address; for most game logic it equals the Spore address, and for some functions (button handlers, camera, data loaders, fluid) it differs.

Source paths are relative to `/Users/noahpeterson/Documents/Projects/spore-decomp`. "Verified in code" means a reviewer read the main function body; "names only" means only names and call sites were checked.

### Best first

- **Cell death event** (`sDeath_Start`, 0x00e7a4a0): one hook gives every death with size, level and killer; verified in code, cheap, and a base for kill counters and quests.
- **Damage amount hook** (`sGetDamageAmount`, 0x00e58980): a two-argument function returning hearts; hooking it rebalances all cell combat with one callback.
- **Player death veto** (`sDeath_Start` blocks on gCellGame+0x5169 and mode 3 or 5): lets a script give god mode or defer death.
- **Interaction-end stream** (`sDoEnd`, 0x00e7e130): one hook delivers eat, damage, zap, grow, break and expel events; fragile but wide.
- **Health read and write** (cell +0x244, 0 to 6): agreed by zap, pickup and graphics code, so a health getter and setter is cheap.
- **Edibility rule** (`sCellIsFoodForPlayer`, 0x00e6b500, and `sIsFood`, 0x00e68470): small verified functions; replacing them changes what can be eaten.
- **Spawn a cell** (`sCreateCell`, 0x00e74a20; `sCreatePlayerCell`, 0x00e750c0): a callable constructor with a documented argument list.
- **Loot tables** (`sDropLoot`, 0x00e771d0): changing drops is a common request; the table format is read, though the entry layout needs a game check.
- **Level thresholds** (`sGetSourceLevel`, 0x00e4ee60, and `sDestroyCell`, 0x00e4ef60): small functions that set growth and the level after being eaten.
- **Avatar position message** (0x052d9bab, sent each frame by `sUpdateGfx`): readable through the existing message listener with no new hook.

### Deaths, damage and combat events

**Cell death event**

- What the game does: `sDamage_End` (run from `sDoEnd` when a damage interaction finishes) calls `sDeath_Start` when the cell's health, the int at cell +0x244, is 0. `sDeath_Start` returns 0 for cells already dying (flags +0x112 or +0x113). For the avatar it calls `sDeathPlayer_Start` unless gCellGame+0x5169 is set or the mode at +0x5158 is 3 or 5. For any other cell it sets +0x113, plays one of three death effects by size class, calls `sSetNearbyCellDied`, bumps the stats counter at +0x6c when argument p4 is non-zero, and, when the cell has a level (+0x358) within one step of the current level, calls `sLevelAdd` and `sDropLoot`. It then queues an I_DYING (6) interaction and calls `sDeath_Update`.
- What a mod could do: Fire an event when any cell dies, with its size, level and species key; keep a kill counter; drive quests from deaths; veto a death by returning 0 from a hook on `sDeath_Start`.
- Luau API it suggests: `ribosome.on("cell.died", function(cell, info) end)` with `info.sizeClass`, `info.level`, `info.speciesKey`; `cell.health`, `cell.setHealth(n)` (0 to 6)
- Value / difficulty: high / medium
- Trust: verified in code. Hook `sDeath_Start`, not `sDeath_Update`, to avoid duplicate events. The meaning of p2 to p6 is not decoded, so whether the +0x6c counter counts kills is inferred.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sDeath_Start` | 0x00e7a4a0 | 0x00e7a4a0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:9719 |
| `SP::sDamage_End` | 0x00e7a770 | 0x00e7a770 | exact | src/game/SPGonzago/SPCellGame.cpp:9793 |
| `SP::sDeath_Update` | 0x00e59170 | 0x00e59170 | exact | src/game/SPGonzago/SPCellGame.cpp:4402 |
| `(unnamed)` | 0x00e7d880 | 0x00e7d880 | equivalent | src/game/SPGonzago/SPCellGame.cpp:10695 |

**Player death**

- What the game does: `sDeathPlayer_Start` runs when the avatar dies. It sets +0x113, puts the trigger manager into modal mode, sets gCellUI+0x936 to 1, runs a clean-up, queues an interaction of kind 0x1d (stored at gCellGame+0x5194) and sets flags +0x16c, +0x178, +0x17c and +0x18c = 7 on the cell. `sDeath_Start` refuses (returns 0) when gCellGame+0x5169 is set or the mode is 3 or 5, so a hook there can block or defer player death.
- What a mod could do: Detect player death; block it (god mode) or delay it; show a custom death screen.
- Luau API it suggests: `ribosome.on("cell.playerDied", fn)`; a veto return value from the `cell.died` event covers blocking
- Value / difficulty: high / medium
- Trust: verified in code. Respawn and restart are not in this function; they happen later in the state machine, so a respawn API is not promised. Kind 0x1d differs from I_PLAYER_DEATH = 28 in `eInteractionType.h`; the header enum is unreliable above 23.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sDeathPlayer_Start` | 0x00e72060 | 0x00e72060 | equivalent | src/game/SPGonzago/SPCellGame.cpp:8062 |
| `SP::sDeath_Start` | 0x00e7a4a0 | 0x00e7a4a0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:9719 |

**Interaction queue and interaction-end events**

- What the game does: `CellSimulationUpdate` (`sUpdate`, 0x00e806b0) runs the fixed-step simulation. Interactions are records in a pool at gCellGame+0x54 (type at +0x24, source cell +0x28, target +0x2c, times at +0x1c/+0x20), queued by zap, bomb, death, grow, eat and other code. `sDoEnd` (0x00e7e130) runs when an interaction finishes and dispatches on its type (I_EATING, I_DAMAGE to `sDamage_End`, I_BREAKING, I_DYING, I_DEATH_EATEN, I_GROW, I_BOMB, I_EATING_PROB_*, I_EXPEL and others), then removes the record.
- What a mod could do: Get one event stream for every interaction type (eat, damage, zap, grow, expel) by hooking `sDoEnd`; run logic every simulation tick by hooking `sUpdate`; cancel an interaction.
- Luau API it suggests: `ribosome.on("cell.interaction", function(kind, actor, target) end)`; `ribosome.on("cell.tick", fn)`
- Value / difficulty: medium / hard
- Trust: verified in code. Hooking `sDoEnd` gives end events, not start events. Kind numbers above about 23 in the header do not match the code (0x1d for player death, 0x24 for the Goldy command). Records are pooled, so a Luau callback must not keep or free them. `sUpdateGame` and `CellSimulationUpdate` bodies were not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sUpdate` | 0x00e806b0 | 0x00e806b0 | equivalent | - |
| `SP::sUpdateGame` | 0x00e7f3a0 | 0x00e7f3a0 | equivalent | - |
| `SP::sUpdateCollisions` | 0x00e7f260 | 0x00e7f260 | equivalent | - |
| `SP::sCollisionResult` | 0x00e59cc0 | 0x00e59cc0 | exact | src/game/SPGonzago/SPCellGame.cpp:4764 |
| `SP::sExecuteCollisionResult` | 0x00e7e7f0 | 0x00e7e7f0 | equivalent | - |
| `SP::sUpdateInteraction` | 0x00e7e6c0 | 0x00e7e6c0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:11077 |
| `SP::sDoEnd` | 0x00e7e130 | 0x00e7e130 | equivalent | src/game/SPGonzago/SPCellGame.cpp:10928 |

**Damage amount between size classes**

- What the game does: `sGetDamageAmount(a, b)` returns the hearts of damage cell a deals to cell b (0 to 6). If neither cell is the avatar it reads a 5x5 table indexed by size class (rows are attacker, columns are target): {0,0,0,0,0}, {6,2,1,0,0}, {6,6,2,0,0}, {6,6,6,2,0}, {6,6,6,6,2}. If a is the avatar, target classes 0 and 1 give 6, class 2 gives 2 when stats +0x7c is 2 and 3 otherwise, classes 3 and 4 give 1. If only b is the avatar, attacker classes map to 1, 1, 2, 3, 6. The caller (`sZap_Start`) subtracts the result from health at +0x244 and floors at 0.
- What a mod could do: Rebalance how much a bigger cell hurts a smaller one; read the relation for HUD feedback; replace the damage with a script function.
- Luau API it suggests: `ribosome.hook("cell.damageAmount", function(attacker, target, hearts) return hearts end)`; `cell.sizeClass`
- Value / difficulty: high / easy
- Trust: verified in code. The table is a stack-local array, so change damage by hooking the two-argument function, not by patching data. Stats +0x7c is the game mode, not a documented field. Size class 0 as smallest is inferred from the table. Ribosome's combat hit event with changeable damage may not fire in the Cell stage; that is unchecked.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sGetDamageAmount` | 0x00e58980 | 0x00e58980 | equivalent | src/game/SPGonzago/SPCellGame.cpp:4217 |
| `SP::sGetSizeRatio` | 0x00e573e0 | 0x00e573e0 | exact | match/slices/s00e56820/s00e56820.cpp |

**Electric zap**

- What the game does: `sZap_Start` finds targets with `sFindZapTargets` (buffer of 512) using `sGetElectricJumpDistance`, queues one I_ZAP (0x11) interaction, and for each target (limit: +0x126c of the species stats for the avatar and species kind 0x1001, otherwise entity +0x5c) queues an I_DAMAGE (2), zeroes velocity, subtracts `sGetDamageAmount` from the target's health (floor 0), calls `sOnGetHitAI` on the zapper and refreshes the health bar for the avatar. `sZap_Update` only sets flags and animation state. `sUpdateElectricAI` drives AI zapping.
- What a mod could do: Trigger a zap from a script; detect that a cell was zapped; tune arc count and range.
- Luau API it suggests: `game.cell.zap(source)`; `ribosome.on("cell.zapped", function(source, targets) end)`
- Value / difficulty: medium / medium
- Trust: verified in code. Target selection in `sFindZapTargets` was not read. +0x126c is the rounded curve value of electric part count (counts[6]) from `sCalcCapsFromParts`. `sHasElectricPart` tests stats +0x1260 != -1.0. The tuning side (numArcs, electricRecharge and so on) is unproven.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sZap_Start` | 0x00e71520 | 0x00e71520 | equivalent | src/game/SPGonzago/SPCellGame.cpp:7938 |
| `SP::sZap_Update` | 0x00e58890 | 0x00e58890 | exact | src/game/SPGonzago/SPCellGame.cpp:4191 |
| `SP::sFindZapTargets` | 0x00e693f0 | 0x00e693f0 | exact | match/slices/s00e686c0/s00e686c0.cpp |
| `SP::sHasElectricPart` | 0x00e68cd0 | 0x00e68cd0 | exact | match/slices/s00e686c0/s00e686c0.cpp |
| `SP::sGetElectricJumpDistance` | 0x00e69480 | 0x00e69480 | equivalent | - |
| `SP::sUpdateElectricAI` | 0x00e71980 | 0x00e71980 | equivalent | - |

**Pickup path: bombs, poison nova and healing**

- What the game does: `FUN_00e7d070` is the avatar's item pickup or eat path (avatar only). If the item record has +0x314 set it calls `sBomb_Start` (allocates a 0x202c-byte bomb object and queues an I_BOMB = 0x10 interaction at the cell position); if +0x315 is set it calls `sPoisonNova_Start`. It then heals the avatar: cell +0x244 gets +2 for a plain item or +item+0x310 (doubled when stats +0x7c is 0), capped at 6, and shows the health bar. Item field +0x30c feeds level and score bookkeeping.
- What a mod could do: React when the player eats an item; change how much a pickup heals; give the player a bomb or poison nova by calling the pickup path with an item handle.
- Luau API it suggests: `ribosome.on("cell.pickup", function(item) end)`; `cell.heal(n)`; `game.cell.dropBomb(cell)`
- Value / difficulty: medium / medium
- Trust: verified in code. `sPoisonNova_Start` is only a partial reconstruction. Item fields +0x30c and +0x310 are unnamed. Needs in-game testing.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sBomb_Start` | 0x00e671c0 | 0x00e671c0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:6073 |
| `SP::sBomb_Update` | 0x00e7b8a0 | 0x00e7b8a0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:10206 |
| `SP::sPoisonNova_Start` | 0x00e77d50 | 0x00e77d50 | partial | - |
| `(unnamed)` | 0x00e7d070 | 0x00e7d070 | equivalent | src/game/SPGonzago/SPCellGame.cpp:10459 |
| `SP::sUpdatePoisonReleaseEffect` | 0x00e6bf30 | 0x00e6bf30 | equivalent | - |

**Poison part and poison AI**

- What the game does: `sHasPoisonPart` returns true when the species stats float at +0x1270 is not 0. That float is the tuned curve value of counts[5], the count of one part type (key 0x92baae19), set in `sCalcCapsFromParts`; it is not a stored flag. `sUpdatePoisonAI` and `sUpdatePoisonReleaseEffect` handle poison cells releasing poison over time; `poisonRecharge` is the tuned cooldown.
- What a mod could do: Ask whether a cell is poisonous; make poison cells avoided by AI; change the release timer.
- Luau API it suggests: `cell.isPoisonous` (read-only property)
- Value / difficulty: medium / easy
- Trust: verified in code. Which creature part is part type 5 is not named in the code. The poison AI bodies were not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sHasPoisonPart` | 0x00e6a1f0 | 0x00e6a1f0 | exact | src/game/SPGonzago/SPCellGame.cpp:7004 |
| `SP::sUpdatePoisonAI` | 0x00e76880 | 0x00e76880 | equivalent | src/game/SPGonzago/SPCellGame.cpp:8864 |
| `SP::sUpdatePoisonReleaseEffect` | 0x00e6bf30 | 0x00e6bf30 | equivalent | - |

**Expel and push**

- What the game does: `sExpel` pushes a cell out using the `expelForce` tuning and a resource effect; `sPull` pulls a cell in; `sResolveDefaultCollision` and `sResolvePartCollision` resolve pushes. `sDoEnd` dispatches I_EXPEL (20) to `FUN_00e7dbd0`. `sEditorEntry_CreateEgg` uses `sExpel` to eject its egg.
- What a mod could do: Push a cell away from a point, or pull one toward the player, from a script.
- Luau API it suggests: `game.cell.push(cell, dx, dy, dz, force)`
- Value / difficulty: medium / easy
- Trust: names only, bodies not read. Only names and the I_EXPEL enum were checked; the bodies of `sExpel` and `sPull` were not read. Force units are unverified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sExpel` | 0x00e76540 | 0x00e76540 | equivalent | - |
| `SP::sPull` | 0x00e5f4d0 | 0x00e5f4d0 | equivalent | - |
| `SP::sResolveDefaultCollision` | 0x00e6a250 | 0x00e6a250 | exact | src/game/SPGonzago/SPCellGame.cpp:7012 |
| `SP::sResolvePartCollision` | 0x00e6a3f0 | 0x00e6a3f0 | equivalent | - |

**Part breaking and pokes**

- What the game does: `sBreak_End` (dispatched for I_BREAKING = 5) removes the broken part from the cell and creates a leak or loose piece through `sDropPieces`. `sUpdateAttachments` and `sUpdateAttachment` move and check attached parts each step. `sPoke_Start` and `sPoke_Update` push a cell (I_POKE = 14). `sResolvePartsShapeCollisions` resolves part-to-part hits.
- What a mod could do: Detect when a part breaks off; spawn a custom piece in its place; react to pokes.
- Luau API it suggests: `ribosome.on("cell.partBroke", function(cell, partIndex) end)`
- Value / difficulty: medium / medium
- Trust: names only, bodies not read. Judged from names and the `sDoEnd` dispatch; bodies not opened. `sPoke_Start` and `sDropPieces` are partial reconstructions.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sBreak_End` | 0x00e7add0 | 0x00e7add0 | exact | src/game/SPGonzago/SPCellGame.cpp:9897 |
| `SP::sUpdateAttachments` | 0x00e7ad70 | 0x00e7ad70 | exact | src/game/SPGonzago/SPCellGame.cpp:9885 |
| `SP::sUpdateAttachment` | 0x00e7aa20 | 0x00e7aa20 | equivalent | src/game/SPGonzago/SPCellGame.cpp:9803 |
| `SP::sDropPieces` | 0x00e77ac0 | 0x00e77ac0 | partial | - |
| `SP::sPoke_Update` | 0x00e593b0 | 0x00e593b0 | exact | src/game/SPGonzago/SPCellGame.cpp:4478 |
| `SP::sPoke_Start` | 0x00e777a0 | 0x00e777a0 | partial | - |
| `SP::sResolvePartsShapeCollisions` | 0x00e73390 | 0x00e73390 | equivalent | - |

**Level-up growth step**

- What the game does: `sGrow_Start` is the visual growth step. It reads the length of the grow animation (anim 0x1d) from the avatar, calls `sCellChangeSize(sGetCellSize(level))`, queues an I_GROW (0xf) interaction and calls `FUN_00e599b0`. If the animation length is 0 it does nothing. It does not use the growAmount, growCount or digestionCount tuning.
- What a mod could do: Run code when the avatar grows to the next size; skip or change the grow animation.
- Luau API it suggests: `ribosome.on("cell.grew", function(newLevel) end)`
- Value / difficulty: low / easy
- Trust: verified in code. Verified in code. The caller that decides when to grow was not located.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sGrow_Start` | 0x00e72b40 | 0x00e72b40 | equivalent | src/game/SPGonzago/SPCellGame.cpp:8286 |

### Eating, levels, loot and growth

**Eating, edibility and digestion**

- What the game does: `sCellIsFoodForPlayer` needs a non-avatar cell whose size ratio to the avatar is 0 or 1 (not larger) and a diet match: avatar stats flag +0x1251 with the target's catalogue type (+0xb4) equal to 3, or flag +0x1250 with type 2. `sIsFood` (0x00e68470) is the cell-versus-cell test with extra size and dying checks. `sDigestion_End` calls `sDigestionOutput` with the species record's digestion loot table (+0x78); `sDigestionOutput` is an `sDropLoot` at a point in front of the cell. `sOnEatEater` counts meals per eater, compares with a per-mode limit, then drops the digestion loot or runs `FUN_00e57170`. Interaction kinds: I_EATING 1, I_DEATH_EATEN 7, I_EAT_FAIL 8, I_EATING_PROB_LIQUID 18, I_EATING_PROB_CREATURE 19.
- What a mod could do: Make species edible or inedible by replacing the food test; watch when a cell is eaten or digested; reward the player for eating a given species.
- Luau API it suggests: `ribosome.hook("cell.isFood", function(eater, target, default) return bool end)`; `ribosome.on("cell.eaten", function(eater, eaten) end)`; `ribosome.on("cell.digested", fn)`
- Value / difficulty: high / medium
- Trust: verified in code. Diet flags come from counts[2], [3], [4] in `sCalcCapsFromParts`, and what part types those are is not named. Types 2 and 3 are catalogue diet classes. Eat probability maths (`sFindPredatorPrey`, `sEatProbUpdateAttachment`) was not read. Needs testing with eating and digestion.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sCellIsFoodForPlayer` | 0x00e6b500 | 0x00e6b500 | exact | src/game/SPGonzago/SPCellGame.cpp:7099 |
| `SP::sIsFood` | 0x00e68470 | 0x00e68470 | equivalent | src/game/SPGonzago/SPCellGame.cpp:6582 |
| `SP::sFindPredatorPrey` | 0x00e68990 | 0x00e68990 | equivalent | - |
| `SP::sEatProbUpdateAttachment` | 0x00e62380 | 0x00e62380 | exact | match/slices/s00e62380/s00e62380.cpp |
| `SP::sDigestion_End` | 0x00e792b0 | 0x00e792b0 | exact | match/slices/s00e786b0/s00e786b0.cpp |
| `SP::sDigestionOutput` | 0x00e791f0 | 0x00e791f0 | equivalent | - |
| `SP::sOnEatEater` | 0x00e79320 | 0x00e79320 | equivalent | - |
| `SP::sDeathFromBeingEaten_End` | 0x00e80660 | 0x00e80660 | exact | match/slices/s00e7fd00/s00e7fd00.cpp |

**Level and growth thresholds**

- What the game does: `sGetSourceLevel(n)` maps a size value to a level index through a threshold table (0x01483c34, stride 7 dwords) and returns an entry of the value table (0x01483c14, stride 7); n = 1000 returns the special value at 0x01483e60. `sDestroyCell(n)` returns 0, 200, 400, 600, 800 or 1000 for n = 0 to 5, and its caller `sDeathFromBeingEaten_End` passes it to `sLoadLevel` as the level to reload after the player is eaten. It is a level value, not a score. `sLevelAdd` (not in this finding's function list) is called in `sDeath_Start` before `sDropLoot`.
- What a mod could do: Read the current stage level; change growth thresholds; change which level the player drops back to after being eaten.
- Luau API it suggests: `game.cell.level()`; `game.cell.setThresholds(table)`; `ribosome.hook("cell.sourceLevel", fn)`
- Value / difficulty: high / easy
- Trust: verified in code. Verified in code. The tables are static image data, so writing them needs direct memory writes, and the layout of the 7-dword entries is not decoded. `sMyCreateModel` in the function list is unrelated.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sGetSourceLevel` | 0x00e4ee60 | 0x00e4ee40 | exact | src/game/SPGonzago/SPCellGame.cpp:2959 |
| `SP::sDestroyCell` | 0x00e4ef60 | 0x00e4ef40 | exact | src/game/SPGonzago/SPCellGame.cpp:2976 |
| `SP::sMyCreateModel` | 0x00e4f000 | 0x00e4efe0 | exact | match/slices/s00e4f000/s00e4f000.cpp |

**Loot drop tables**

- What the game does: `sDropLoot(cell, key, kind, pos, radius, level, tableId, time, out, outCount)` returns early when tableId is 0 or, for non-boss cells, when the level lock gCellGame+0x518c is set. It reads the table via `FUN_00e4cc40(tableId)` and plays the table effect (tbl[6]). Entries are 0x1c bytes with kind at +0 (1 = cell, 2 = sub-table); eligibility needs catalogue slot type (+0xb4) == 6 and a part-lock check on the player (stats +0x34 + sub*4 == 0, and either table flag +0x1c unset or `sCellHasPart(key, sub)`), plus a spatial gate keeping drops inside a box of 3/4 of the level extents. One entry is picked by running weighted choice. A cell entry spawns count + random(countDelta) cells at random offsets between two radii at level + levelOffset (clamped to 0x13); a table entry recurses. Field names: table, cell, nothing, effect, mustHavePart, weight, count, countDelta, levelOffset, minRadius, maxRadius, expelForce, initialAlpha, delay.
- What a mod could do: Change what a killed cell drops; add guaranteed drops; make drops depend on a part the player owns.
- Luau API it suggests: `ribosome.hook("cell.loot", function(cell, tableId, entries) return entries end)`; `game.cell.setLootTable(id, {{cell=key, weight=3, count=2, mustHavePart=6}})`
- Value / difficulty: high / medium
- Trust: verified in code. Entry offsets were read from the function body; the weight offset overlaps radius fields in the first-pass notes, so the exact entry layout is unconfirmed. Names of gate flags 0x518c and +0x34 are unknown. Test in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sDropLoot` | 0x00e771d0 | 0x00e771d0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:9053 |
| `SP::sCellHasPart` | 0x00e699b0 | 0x00e699b0 | exact | src/game/SPGonzago/SPCellGame.cpp:6806 |
| `(unnamed)` | 0x00e5d340 | 0x00e5d340 | exact | match/slices/s00e5d340/s00e5d340.cpp |

### Creating and spawning cells, plants and populations

**Creating cells and the player cell**

- What the game does: `sCreateCell(group, pos, elevation, definitionId, level, sizeScale, size, flag, orientation, filter)` allocates a cell in the pool (size from the level size table when size is 0), sets position, orientation and velocity, and returns a pool id. `sCreatePlayerCell(pos, scale)` moves the cell UI camera, calls `sCreateCell` with the player's species key (globals+0x34), stores the id as the avatar index (gCellGame+0x411c), copies the creature key between the cell (+0xfc) and the level record (+0x10) and starts a spawn effect. `sInitForGame` and `sLoadLevel` bring up a level. Attachments come from `sCreateCellAttachment` (0x00e76d70) and `sCreateLeakAttachment` (0x00e76af0).
- What a mod could do: Spawn a cell of a chosen species at a position; create the player cell from a script; set a starting level.
- Luau API it suggests: `game.cell.spawn(speciesKey, x, y, z, {level=, scale=})` returning a handle; `game.cell.setAvatar(handle)`
- Value / difficulty: high / medium
- Trust: verified in code. Verified in code. Argument types after the first four are as decompiled and several are likely pointers or flags. Pool handles must be read through the pool at gCellGame+0x1c. Avatar switching is not verified. `sCreatePlayerCell` is complete but not byte-exact.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sCreatePlayerCell` | 0x00e750c0 | 0x00e750c0 | complete-not-exact | - |
| `SP::sCreateCell` | 0x00e74a20 | 0x00e74a20 | equivalent | src/game/SPGonzago/SPCellGame.cpp:8696 |
| `SP::sLoadLevel` | 0x00e7fd00 | 0x00e7fd00 | equivalent | - |
| `SP::sInitForGame` | 0x00e819b0 | 0x00e819b0 | exact | match/slices/s00e819b0/s00e819b0_lift.cpp |

**Population and spawners**

- What the game does: `sGenPopulate` and `GridPopulate` fill the world with creatures using clusters (`sGenCluster`) and single placements (`sGenDistribute`). `sNormalizeOffscreenPopulation` keeps off-screen counts near targets; `sUpdateCells` does per-frame upkeep. `sSpawn_Start` and `sSpawn_Update` make spawner cells emit children on a timer (tuning spawnTime, spawnRestTime, spawnOutput). `sMarkerActivate` is in the same area.
- What a mod could do: Change the species mix per level; add or remove spawners; force a population count; react to a refill.
- Luau API it suggests: `game.cell.setPopulation(level, {{species=key, weight=2}})`; `ribosome.on("cell.spawned", function(cell) end)`
- Value / difficulty: high / medium
- Trust: names only, bodies not read. Names and signatures only; the slice bodies were not opened. Ranked high because population control is the most wanted change, but the API sketch is speculative and event timing is unverified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sGenPopulate` | 0x00e7c500 | 0x00e7c500 | equivalent | - |
| `SP::GridPopulate` | 0x00e7c6c0 | 0x00e7c6c0 | equivalent | - |
| `SP::sGenCluster` | 0x00e75350 | 0x00e75350 | exact | match/slices/s00e75350/s00e75350.cpp |
| `SP::sGenDistribute` | 0x00e75900 | 0x00e75900 | exact | match/slices/s00e75900/s00e75900.cpp |
| `SP::sNormalizeOffscreenPopulation` | 0x00e7cd10 | 0x00e7cd10 | equivalent | - |
| `SP::sUpdateCells` | 0x00e7c8c0 | 0x00e7c8c0 | equivalent | - |
| `SP::sSpawn_Start` | 0x00e76480 | 0x00e76480 | exact | match/slices/s00e76480/s00e76480.cpp |
| `SP::sSpawn_Update` | 0x00e76360 | 0x00e76360 | equivalent | - |
| `SP::sMarkerActivate` | 0x00e7c3f0 | 0x00e7c3f0 | equivalent | - |

**Plant placement**

- What the game does: `sGenPlants` places plants through `sCreatePlant_Type1`, `_Type2` and `_Type3`. Type 1 makes a base cell (static resource 0xd); if count >= stage level it adds seven attachments (resource 0xe) at fractions i/7, and if count > stage level it adds three more per attachment (resource 0xf) at fractions 0.4, 0.5, 0.6. Type 2 makes a base cell from resource 0xe and a chain of 8 attachments at random offsets. `count` is a level-like value, not a number of plants.
- What a mod could do: Add a plant type or change plant layout; resize plants; swap the plant model.
- Luau API it suggests: `game.cell.spawnPlant(type, x, y, z, level)`
- Value / difficulty: medium / easy
- Trust: verified in code. Type 1 and Type 2 read in code. Type 3 and the placement loop in `sGenPlants` were not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sCreatePlant_Type1` | 0x00e783d0 | 0x00e783d0 | exact | src/game/SPGonzago/SPCellGame.cpp:9281 |
| `SP::sCreatePlant_Type2` | 0x00e78570 | 0x00e78570 | equivalent | src/game/SPGonzago/SPCellGame.cpp:9312 |
| `SP::sCreatePlant_Type3` | 0x00e786b0 | 0x00e786b0 | equivalent | - |
| `SP::sGenPlants` | 0x00e78830 | 0x00e78830 | equivalent | - |
| `SP::StaticResourceHandle` | 0x00e4cce0 | 0x00e4cc90 | exact | src/game/SPGonzago/SPCellData.cpp:276 |

**Eggs and hatching**

- What the game does: `sEditorEntry_CreateEgg` creates an egg cell on entering the editor and expels it with `sExpel`. `sHatchFromEgg_Start` and `sHatchFromIce_Start` run the hatch animations (interaction kinds I_HATCH_ICE 26, I_HATCH_EGG 27). The effect cell_egg_L0_autohatch is registered; `hatchDuration` controls timing.
- What a mod could do: Hatch eggs on a trigger; change hatch timing; react to a hatch.
- Luau API it suggests: `game.cell.hatch(egg)`; `ribosome.on("cell.hatched", fn)`
- Value / difficulty: medium / easy
- Trust: names only, bodies not read. Names only; bodies not opened. Egg creation is tied to the editor entry path and whether it is reachable elsewhere is not verified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sEditorEntry_CreateEgg` | 0x00e778b0 | 0x00e778b0 | exact | src/game/SPGonzago/SPCellGame.cpp:9201 |
| `SP::sHatchFromEgg_Start` | 0x00e6eb60 | 0x00e6eb60 | exact | match/slices/s00e6eb60/s00e6eb60.cpp |
| `SP::sHatchFromIce_Start` | 0x00e6ecb0 | 0x00e6ecb0 | exact | match/slices/s00e6ecb0/s00e6ecb0.cpp |
| `(unnamed)` | 0x00e67670 | 0x00e67670 | exact | src/game/SPGonzago/SPCellGame.cpp:6216 |

### Cell AI and fear

**Cell AI dispatch**

- What the game does: `sUpdateCellAI` runs per cell with its species record. It first runs `sUpdateCellPartAI`, handles dying cells, and treats the avatar and two tracked cells (+0x51b0, +0x51d4) specially. The stats-block mode at +0x7c (0, 2 or other) only chooses which of three per-species slots (+0x248, +0x194, +0xe0; +0xe0 when the slot is -1) gates whether the AI runs at all. The dispatch is on the species AI kind, the first int of the definition record: 0x1001 parts-based, 0x1005 chomp, 0x1008 caterpillar, and 0x1003, 0x1004, 0x1006, 0x1007, 0x1009, 0x100b to 0x100e for others. Tuning names for AI: awarenessRadius (+Food, +Predator), fleeTime, fleeRestTime, fleeSpeed, chaseTime, chaseRestTime, chaseSpeed, wanderSpeed, flocking, protectRadius, protectTime, pursue_target, flee_target.
- What a mod could do: Override a species' AI by calling one of the AI routines; read whether a cell is chasing or fleeing; add a new behaviour by hooking the dispatch.
- Luau API it suggests: `ribosome.hook("cell.ai.update", function(cell, aiKind) return handled end)`; `cell.aiKind`
- Value / difficulty: medium / hard
- Trust: verified in code. Verified for `sUpdateCellAI` only. Meaning of the three gate slots and of most 0x100x kinds is not decoded, and several AI bodies were not read. Changing AI state mid-frame could corrupt cell state. The function is hot (per cell per frame), so a Luau hook there is costly.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sUpdateCellAI` | 0x00e7a190 | 0x00e7a190 | equivalent | src/game/SPGonzago/SPCellGame.cpp:9652 |
| `SP::sUpdateCellAINewEater` | 0x00e79c30 | 0x00e79c30 | equivalent | src/game/SPGonzago/SPCellGame.cpp:9521 |
| `SP::sUpdateCellAIChomp` | 0x00e702d0 | 0x00e702d0 | equivalent | - |
| `SP::sUpdateAICaterpillar` | 0x00e78fc0 | 0x00e78fc0 | equivalent | - |
| `SP::sUpdatePartsBasedAI` | 0x00e71300 | 0x00e71300 | equivalent | - |
| `SP::sUpdateAIPredPreyReaction` | 0x00e70f20 | 0x00e70f20 | equivalent | - |
| `SP::sAIGeneralRecalc` | 0x00e70cf0 | 0x00e70cf0 | exact | match/slices/s00e70cf0/s00e70cf0.cpp |
| `SP::sUpdateCellPartAI` | 0x00e76a80 | 0x00e76a80 | equivalent | src/game/SPGonzago/SPCellGame.cpp:8902 |

**Fear and nearby-death reactions**

- What the game does: `sSetNearbyCellDamaged` and `sSetNearbyCellDied` notify cells within the fear radii, which start timers that make them flee. `sScared_Start`, `sMad_Start` (animation chosen by `sShouldPlayMadAnimation`) and `sUpdateEyeLookatTarget` handle the visible reaction. `sDeath_Start` calls `sSetNearbyCellDied` with the dying cell (confirmed).
- What a mod could do: Make a species panic at a chosen radius; react to a death witnessed by neighbours; change how long fear lasts.
- Luau API it suggests: `ribosome.on("cell.nearbyDeath", function(dead, witnesses) end)`
- Value / difficulty: medium / medium
- Trust: names only, bodies not read. Only names and the `sDeath_Start` call were checked. Radius and timer units are inferred from names. `sBomb_Update` (0x00e7b8a0) is probably unrelated to fear; it was listed by the first pass and is kept here only so the finding is complete.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sSetNearbyCellDamaged` | 0x00e71ce0 | 0x00e71ce0 | complete-not-exact | - |
| `SP::sSetNearbyCellDied` | 0x00e71f00 | 0x00e71f00 | complete-not-exact | - |
| `SP::sScared_Start` | 0x00e70950 | 0x00e70950 | equivalent | - |
| `SP::sMad_Start` | 0x00e70bc0 | 0x00e70bc0 | exact | match/slices/s00e70bc0/s00e70bc0.cpp |
| `SP::sShouldPlayMadAnimation` | 0x00e57ce0 | 0x00e57ce0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:3897 |
| `SP::sBomb_Update` | 0x00e7b8a0 | 0x00e7b8a0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:10206 |

### Species stats, movement and tuning

**Species stats derived from parts**

- What the game does: `sCalcCapsFromParts(stats, count, parts, skipCurves)` fills the species stats record: counts[0..12] per part type at +0x1204 (stride 4; active parts add 2, inactive 1), bounding centre (+0x1238), max reach (+0x1244), up to three type-5 pick parts (+0x1274 count, +0x1278), val1284 and val1288. Unless skipCurves, it sets +0x1250 (counts[2] or [4] > 0), +0x1251 (counts[3] or [4] > 0), +0x1248 (counts[7] > 0), the movement bitmask +0x1254 (counts[10], [8], [9] as 4, 2, 1; default 1), speed +0x1258 (three curve keys 0x2c574746, 0xbbab1bf5, 0x2ef68471), +0x1260 (electric curve of counts[6], -1 means none), +0x126c (rounded zap count), +0x1270 (poison curve of counts[5]). Other keys used: 0xe5015d0c, 0x03ab589e, 0xaee2835e, 0x92baae19.
- What a mod could do: Read a creature's derived ability values; scale stats by part count; add a new part type's contribution by hooking the count step or its output.
- Luau API it suggests: `game.cell.speciesStats(key)` returning `{counts, speed, movementMask, hasPoison, hasElectric}`; `ribosome.hook("cell.calcStats", fn)`
- Value / difficulty: medium / medium
- Trust: verified in code. Verified in code. Part-type numbers (mouth, flagella, electric) are not named. The record is a cache entry (see species definition lookup).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sCalcCapsFromParts` | 0x00e52060 | 0x00e52040 | equivalent | src/game/SPGonzago/SPCellGame.cpp:3172 |

**Species stats lookup and cache**

- What the game does: `sCreatureGetParts` (0x00e679e0) looks up the int key in a red-black tree at gCellGame+0x70 and, when missing, inserts an entry, fills it with `CreaturePartsCacheEntry` and `sCalcCapsFromParts`, and returns the stats record. Each cell holds its species key at +0xfc. `sCellHasPart(key, partType)` is true when counts[partType] at +0x1204 + 4*type is above 0. `sGetRandomCreatureKey` picks a key.
- What a mod could do: Read a species' derived record from its key; test for a part; pick a random species.
- Luau API it suggests: `game.cell.species(key)` returning `{counts, speed, movementStyle, poison}`; `game.cell.hasPart(cell, partType)`
- Value / difficulty: medium / medium
- Trust: verified in code. Verified in code. The record is a derived cache, not the creature definition, so writes affect every cell of that species until the entry is recomputed. The first-pass notion of `cCreatureDefinition` maps was not confirmed in the lookup function.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sCreatureGetParts` | 0x00e679e0 | 0x00e679e0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:6295 |
| `eastl::map<int,SP::cCreatureDefinition,eastl::less<int>,eastl::allocator>::operator[]` | 0x00e67940 | 0x00e67940 | equivalent | src/game/SPGonzago/SPCellGame.cpp:6266 |
| `SP::sCellHasPart` | 0x00e699b0 | 0x00e699b0 | exact | src/game/SPGonzago/SPCellGame.cpp:6806 |
| `SP::sGetRandomCreatureKey` | 0x00e5c250 | 0x00e5c250 | equivalent | - |

**Movement style and speed**

- What the game does: `sCellGetMovementStyle` returns 1 for cells with no key, a per-record override (+0x10 of another record) when set, else the bitmask at stats +0x1254. `sSpeedInfoFromParts` writes stats +0x1258 into all four speed slots (1.0 with no key). `sCalcSpeedFactor` maps r = levelSize[cell level] / levelSize[current level] to a multiplier: 4.0 at r <= 0.5, falling to 2.0 at 1, 2.0 to r = 2, falling to 1.5 at 4, 1.0 beyond. `FUN_00e563e0` gets the same ratio through the tuning curve with key 0x7ac2e49f. `sGetAIControlFactor` reads an animation deform value (0x98c942b5).
- What a mod could do: Read or override a creature's movement style; change how speed scales with size.
- Luau API it suggests: `game.cell.speed(cell)`; `ribosome.hook("cell.speedFactor", function(cell, ratio, default) return factor end)`
- Value / difficulty: medium / easy
- Trust: verified in code. Verified in code. Speed lives in the shared per-species stats record, so changing it affects every cell of that species and is overwritten when the stats are recomputed; hooking the function is safer. The tuning names movementStyle, speedMin, speedMax and others were not checked here.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sCellGetMovementStyle` | 0x00e67c40 | 0x00e67c40 | exact | src/game/SPGonzago/SPCellGame.cpp:6370 |
| `SP::sSpeedInfoFromParts` | 0x00e67cb0 | 0x00e67cb0 | exact | src/game/SPGonzago/SPCellGame.cpp:6381 |
| `SP::sCalcSpeedFactor` | 0x00e56450 | 0x00e56450 | exact | src/game/SPGonzago/SPCellGame.cpp:3615 |
| `SP::sGetAIControlFactor` | 0x00e56510 | 0x00e56510 | exact | src/game/SPGonzago/SPCellGame.cpp:3630 |
| `SP::sCalcAIFlagellaImpulse` | 0x00e55f60 | 0x00e55f60 | equivalent | src/game/SPGonzago/SPCellGame.cpp:3501 |
| `$E281` | 0x00e563e0 | 0x00e563e0 | exact | src/game/SPGonzago/SPCellGame.cpp:3603 |

**Propulsion effects**

- What the game does: `sCalcAIFlagellaImpulse` computes the impulse for AI flagella. `sUpdatePropulsionEffect`, `sUpdateCellPosition` and `sUpdateScale` update the visible jet, cilia and flagella effects (cell_propulsionJet, cell_propulsionCilia, cell_propulsionFlagella).
- What a mod could do: Read propulsion output for a HUD or sound; swap propulsion effects.
- Luau API it suggests: `game.cell.propulsion(cell)`
- Value / difficulty: low / easy
- Trust: names only, bodies not read. Names only; visual only; impulse units not verified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sCalcAIFlagellaImpulse` | 0x00e55f60 | 0x00e55f60 | equivalent | src/game/SPGonzago/SPCellGame.cpp:3501 |
| `SP::sUpdatePropulsionEffect` | 0x00e639d0 | 0x00e639d0 | equivalent | - |
| `SP::sUpdateCellPosition` | 0x00e7c080 | 0x00e7c080 | equivalent | - |
| `SP::sUpdateScale` | 0x00e7bfb0 | 0x00e7bfb0 | exact | match/slices/s00e7bfb0/s00e7bfb0.cpp |

**Tuning property names for species and loot**

- What the game does: `SPCellData` registers the named property tables of the Cell stage at startup, as name and FNV1 hash pairs with typed defaults and an offset into the cell record: about 90 species fields (movementStyle, speed, speedMin, speedMax, wanderSpeed, chaseSpeed, fleeSpeed, turnFactor, axialMovement, flocking, spawnTime, spawnRestTime, spawnOutput, arcLength, arcLengthSecondary, numArcs, awarenessRadius with Food and Predator variants, keyTransformation, keyProjectile, food, growCount, growAmount, digestionCount, digestionTime, digestionOutput, fleeTime, fleeRestTime, chaseTime, chaseRestTime, chasesDamage, fearsMouths, fearsWeapons, fearsDamage, fearsElectric, fearsPoison, fearsNearby*, ignoresFood, poisonRecharge, electricRecharge, electricRechargeVsSmall, electricDischarge, awakeTime, sleepTime, hatchDuration, protectRadius, protectTime) and the loot and spawn fields listed under loot drop tables.
- What a mod could do: A reference list of every per-species tunable; a runtime get or set of tunables if the record offsets are decoded; new entries.
- Luau API it suggests: `game.cell.tuning.list()`; `game.cell.tuning.get(speciesKey, "fleeTime")` and `.set(...)`
- Value / difficulty: medium / medium
- Trust: verified in code. The names are real. Default values, types and record offsets are not decoded, and nothing read says how to read or set a value per species at runtime (that needs the cell resource record format, read through `FUN_00e4cc40`). Setting a field may need `sCalcCapsFromParts` rerun. Treat the get/set API as a guess.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `$E167` | 0x01374720 | 0x01374720 | exact | src/game/SPGonzago/SPCellData.cpp:1026 |
| `$E161` | 0x013742c0 | 0x013742c0 | exact | src/game/SPGonzago/SPCellData.cpp:899 |
| `$E149` | 0x01373c20 | 0x01373c20 | exact | src/game/SPGonzago/SPCellData.cpp:705 |
| `(unnamed)` | 0x00e4cde0 | 0x00e4cd90 | exact | src/game/SPGonzago/SPCellData.cpp:322 |

### HUD, camera, input and pause

**Health bar and part icons**

- What the game does: `sUpdateHealthUI` and `sUpdateHealthUIValues` set the avatar's health bar; `sUpdatePartIcons` updates the icons of owned parts; `sInitUI` and `sDestroyHealthUI` build and tear down the widgets. `sUIShowHealth(cell, hp)` finds or creates a UI record for a cell (when mHasUI at cell +0x248 is non-zero) at hp * 1/6 and sets its field +0x24 to 0.5. Cell health is the int at cell +0x244 (0 to 6); `sUpdateGfx` also feeds hp/6 to audio parameter 0xb0b3caf6.
- What a mod could do: Show extra numbers in the HUD; draw a custom health bar; read or set a cell's hearts.
- Luau API it suggests: `cell.health` (read/write, 0 to 6); `ribosome.on("cell.healthChanged", fn)`. (Ribosome already has this for creature and combatant handles; the Cell stage cell record at +0x244 is separate.)
- Value / difficulty: medium / medium
- Trust: verified in code. Verified in code: +0x244 as health agrees across zap, pickup and `sUpdateGfx`. Widget ownership and layout IDs are not verified, and the meaning of the UI record value 0.5 is unknown.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sUpdateHealthUI` | 0x00e582c0 | 0x00e582c0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:4070 |
| `SP::sUpdateHealthUIValues` | 0x00e57fd0 | 0x00e57fd0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:3995 |
| `SP::sUpdatePartIcons` | 0x00e57ec0 | 0x00e57ec0 | exact | src/game/SPGonzago/SPCellGame.cpp:3962 |
| `SP::sDestroyHealthUI` | 0x00e54880 | 0x00e54880 | exact | match/slices/s00e53c70/s00e53c70.cpp |
| `SP::sInitUI` | 0x00e54270 | 0x00e54270 | equivalent | - |
| `SP::sFindOrCreateUI` | 0x00e62200 | 0x00e62200 | equivalent | - |
| `SP::sUIShowHealth` | 0x00e62340 | 0x00e62340 | exact | src/game/SPGonzago/_at_00e62340.cpp:19 |

**Camera and zoom**

- What the game does: `sUpdateCamera` follows the avatar; `sCameraZoom` and `sUpdateCameraZoomButtons` set zoom from the mouse wheel and on-screen buttons; `sGetCameraZoom` reads it; `sGetCellSize` and `sGetSizeRatioToScreen` decide how large each cell looks (size ratio classes 0 to 4); `sGetCellSizeForSound` scales audio; `sCellSetPosition` places a cell.
- What a mod could do: Set zoom from a script; read a cell's size class; drive a cinematic camera.
- Luau API it suggests: `game.cell.camera.zoom()`, `game.cell.camera.setZoom(z)`; `cell.sizeClass`
- Value / difficulty: medium / easy
- Trust: names only, bodies not read. Names only; the bodies were not opened and camera follow logic is only partly confirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sUpdateCamera` | 0x00e600a0 | 0x00e600a0 | equivalent | - |
| `SP::sCameraZoom` | 0x00e50f60 | 0x00e50f40 | exact | match/slices/s00e50810/s00e50810.cpp |
| `SP::sUpdateCameraZoomButtons` | 0x00e5c1a0 | 0x00e5c1a0 | exact | match/slices/s00e5c1a0/s00e5c1a0.cpp |
| `SP::sGetCellSize` | 0x00e4eef0 | 0x00e4eed0 | exact | match/slices/s00e4e8d0/s00e4e8d0.cpp |
| `SP::sGetCameraZoom` | 0x00e4eea0 | 0x00e4ee80 | exact | match/slices/s00e4e8d0/s00e4e8d0.cpp |
| `SP::sGetCellSizeForSound` | 0x00e516c0 | 0x00e516a0 | exact | match/slices/s00e50810/s00e50810.cpp |
| `SP::sCellSetPosition` | 0x00e5e590 | 0x00e5e590 | complete-not-exact | - |

**Avatar position broadcast and input**

- What the game does: Every frame `sUpdateGfx` (0x00e73f60) reads the avatar's velocity and scale, smooths speed over four samples, sets audio parameters (0xf03e3ddf from scale, 0xe6a63e05 smoothed speed, 0xb0b3caf6 health/6, 0xa807ac16 zoom flag), and, while an avatar exists, sends message 0x052d9bab with three floats (cursor position in cursor mode, else the avatar position) through the EA message server. `sUpdateInput` and the `cCellMode` mouse and key handlers are the input path.
- What a mod could do: Subscribe to the avatar's live position or the cursor target without reading game objects; drive a minimap; read the mouse or wheel in the Cell stage.
- Luau API it suggests: `ribosome.on("cell.avatarPosition", function(x, y, z) end)`; `game.cell.cursorMode()`. (Ribosome already has this in part: `game.player()` gives a position and message listeners exist.)
- Value / difficulty: medium / easy
- Trust: verified in code. Message and payload verified in code (a stack-allocated message with three floats at data[0..2]; read only inside the listener). The mouse and key handler behaviour was not checked.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sUpdateGfx` | 0x00e73f60 | 0x00e73f60 | exact | src/game/SPGonzago/SPCellGame.cpp:8525 |
| `SP::cCellMode::OnMouseMove` | 0x00e51030 | 0x00e51010 | exact | match/slices/s00e50810/s00e50810.cpp |
| `SP::cCellMode::OnMouseUp` | 0x00e5c0f0 | 0x00e5c0f0 | exact | match/slices/s00e5b2e0/s00e5b2e0.cpp |
| `SP::cCellMode::OnKeyUp` | 0x00e51010 | 0x00e50ff0 | exact | match/slices/s00e50810/s00e50810.cpp |
| `SP::cCellMode::OnMouseWheel` | 0x00e7d660 | 0x00e7d660 | exact | match/slices/s00e7ce10/s00e7ce10.cpp |
| `SP::sUpdateInput` | 0x00e5b790 | 0x00e5b790 | equivalent | - |

**Save, timeline and quit buttons**

- What the game does: `sOnButtonSaveClick`, `sOnTimelineButtonClick` and `sOnQuitDesktopButtonClick` are the button handlers for save, timeline and quit. The save object factory class is `CellSaveGame` (0x00e4f650).
- What a mod could do: Hook the save or quit button; add a save hook; intercept quit.
- Luau API it suggests: `ribosome.on("cell.save", fn)`
- Value / difficulty: low / easy
- Trust: names only, bodies not read. Judged from names; the handlers sit in match slices and were not read. The save format is not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sOnButtonSaveClick` | 0x00e53f20 | 0x00e53f00 | exact | match/slices/s00e53c70/s00e53c70.cpp |
| `SP::sOnTimelineButtonClick` | 0x00e539c0 | 0x00e539a0 | exact | match/slices/s00e52d80/s00e52d80.cpp |
| `SP::sOnQuitDesktopButtonClick` | 0x00e501a0 | 0x00e50180 | exact | match/slices/s00e4f860/s00e4f860.cpp |
| ``SP::cCellMode::Init'::`10'::cCOMFactory_SP_SimulatorCellSaveGame0::CreateInstance` | 0x00e61a50 | 0x00e61a50 | exact | src/game/SPGonzago/SPCellGame.cpp:5108 |

**Pause**

- What the game does: `sSetPause(kind, flag)` sets the pause state; UI handlers call it with (2,1), (1,0) and (1,1). `cCellMode::HandleSimulationUpdate` passes real and simulation delta times to `CellSimulationUpdate`.
- What a mod could do: Pause or resume the Cell stage from a script.
- Luau API it suggests: `game.cell.pause(bool)`
- Value / difficulty: medium / easy
- Trust: names only, bodies not read. Names and call sites only. The meaning of the first argument is not decoded. Time scaling through the simulation delta is not supported by any code read and is not offered.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sSetPause` | 0x00e53660 | 0x00e53640 | equivalent | - |
| `SP::sUpdate` | 0x00e806b0 | 0x00e806b0 | equivalent | - |

### World: currents, fluid, background and effects

**Water current (advection) maps**

- What the game does: `LoadAdvectMap` loads a current map by key from the resource manager and falls back to an empty map (instance 0xc7ee8594, empty.advect) with a log message if missing; `PreloadAdvectMap` warms the cache. `sPositionToAdvectCoords` and `SampleAdvectMaps` read the current at a position; `sRecalcAdvectMap` recalculates it. `LayerLoaderInit` loads the `CellGame/Layers/` directory and `sIsLayerDataPacked` tells whether layer data is packed. Resource type 0x4805684.
- What a mod could do: Read the water current at any point; replace or add a current map; add layer data.
- Luau API it suggests: `game.cell.currentAt(x, y, z)` returning a vector; `game.cell.loadCurrentMap(key)`
- Value / difficulty: medium / medium
- Trust: names only, bodies not read. Names and file citations only; bodies were not opened. Sample units are not verified. Replacing a map needs care with resource ownership.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::LoadAdvectMap` | 0x00e4cc50 | 0x00e4cc00 | exact | src/game/SPGonzago/SPCellData.cpp:254 |
| `SP::PreloadAdvectMap` | 0x00e4ced0 | 0x00e4ceb0 | exact | src/game/SPGonzago/SPCellData.cpp:362 |
| `SP::sIsLayerDataPacked` | 0x00e4ccf0 | 0x00e4cca0 | exact | src/game/SPGonzago/SPCellData.cpp:287 |
| `SP::LayerLoaderInit` | 0x00e4d840 | 0x00e4d820 | exact | src/game/SPGonzago/SPCellData.cpp:658 |
| `SP::SampleAdvectMaps` | 0x00e56d40 | 0x00e56d40 | exact | match/slices/s00e56820/s00e56820.cpp |
| `SP::sPositionToAdvectCoords` | 0x00e56c30 | 0x00e56c30 | equivalent | - |
| `SP::sRecalcAdvectMap` | 0x00e5f360 | 0x00e5f360 | equivalent | - |

**Fluid particles**

- What the game does: The Cell stage keeps a pool of up to 1500 (0x5dc) fluid particles; `FluidParticlesAddParticle` returns -1 at the cap. `FluidParticlesUpdate` advances them through a neighbour grid (`sPartitionGetNeighbors`, `sPositionToCellIndex`), with velocity sampling (`FluidParticlesSampleVelocity`, `FluidParticlesSampleVelMagnitude`). `sUpdateFluidParticles` feeds the world, and `sUpdateGfx` uses the magnitude sampler (confirmed).
- What a mod could do: Read the water velocity at a point; spawn particles; change the particle cap.
- Luau API it suggests: `game.cell.fluidVelocityAt(x, y, z)`; `game.cell.addFluidParticle(pos, vel)`
- Value / difficulty: medium / medium
- Trust: names only, bodies not read. Names and the sampler call only. Particle layout and units are unconfirmed, and `sFluidUpdate` is a partial reconstruction. Pool counters appear at +0x1bd54 and +0x1bd58, the grid at +0x15f94.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::FluidParticlesAddParticle` | 0x00e4dbc0 | 0x00e4dba0 | equivalent | src/game/SPGonzago/SPCellFluid.cpp:33 |
| `SP::FluidParticlesUpdate` | 0x00e4ebe0 | 0x00e4ebc0 | exact | src/game/SPGonzago/SPCellFluid.cpp:213 |
| `SP::sFluidUpdate` | 0x00e4e8d0 | 0x00e4e8b0 | partial | src/game/SPGonzago/SPCellFluid.cpp:114 |
| `SP::sPositionToCellIndex` | 0x00e4dc90 | 0x00e4dc70 | exact | src/game/SPGonzago/SPCellFluid.cpp:65 |
| `SP::FluidParticlesSampleVelocity` | 0x00e4e3c0 | 0x00e4e3a0 | complete-not-exact | - |
| `SP::FluidParticlesSampleVelMagnitude` | 0x00e4e590 | 0x00e4e570 | complete-not-exact | - |
| `SP::sUpdateFluidParticles` | 0x00e59ee0 | 0x00e59ee0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:4845 |
| `SP::sPartitionGetNeighbors` | 0x00e4e340 | 0x00e4e320 | complete-not-exact | - |

**Background, tessellation and extents**

- What the game does: `sUpdateTessilation`, `sUpdateTileBackground`, `sUpdateBackgroundMap` and `sBackgroundMapLookupColor` drive the background and tessellation and colour lookups. `sInitGfx` creates the effect and model worlds (CellSkyboxEffectsWorld, CellBackgroundEffectsWorld, CellEffectsWorld, CellForegroundEffectsWorld, CellModelWorld; ids 0x1010000, 0x1010011, 0x1010016, 0x1010021, 0x1010031 and 0x1010010, 0x1010015, 0x1010020). `sUpdateGameExtents` updates the play bounds.
- What a mod could do: Change background colour; add a skybox effect; read the level bounds.
- Luau API it suggests: `game.cell.backgroundColor(r, g, b)`; `game.cell.extents()`
- Value / difficulty: low / medium
- Trust: names only, bodies not read. Names only; low value. The background map lookups are partial reconstructions.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sUpdateTessilation` | 0x00e5a1a0 | 0x00e5a1a0 | equivalent | src/game/SPGonzago/SPCellGame.cpp:4900 |
| `SP::sUpdateTileBackground` | 0x00e5e2c0 | 0x00e5e2c0 | exact | match/slices/s00e5e2c0/s00e5e2c0.cpp |
| `SP::sBackgroundMapLookupColor` | 0x00e54d30 | 0x00e54d30 | partial | - |
| `SP::sInitGfx` | 0x00e5dba0 | 0x00e5dba0 | exact | src/game/SPGonzago/SPCellGame.cpp:4969 |
| `SP::sUpdateGameExtents` | 0x00e50810 | 0x00e507f0 | equivalent | - |

**Registered effects (call, mate, death, electric)**

- What the game does: The effects registry function (0x00e67670) registers named effects: cell_call_avatar, cell_call_mate, cell_dof_distort_blind, cell_background_color, cell_eyegoo_flow, cell_propulsionJet, cell_propulsionCilia, cell_propulsionFlagella, cell_attack_electrical_*, cell_death_*, cell_egg_L0_autohatch, and the editor texts EDT_currency_text_cell_sellItem and EDT_currency_text_cell_buyItem. `FUN_00e63bf0` sets up the two call effects per cell.
- What a mod could do: Play a call or mate effect on demand; reuse registered effects for custom feedback.
- Luau API it suggests: `game.fx.play("cell_call_mate", cell)`; `game.fx.has(name)`
- Value / difficulty: low / easy
- Trust: names only, bodies not read. Names only. Effect ids are hashes of the names. Whether call and mate effects are reachable in shipped play is not verified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00e67670 | 0x00e67670 | exact | src/game/SPGonzago/SPCellGame.cpp:6216 |
| `(unnamed)` | 0x00e63bf0 | 0x00e63bf0 | exact | src/game/SPGonzago/SPCellGame.cpp:5146 |
| `(unnamed)` | 0x00e660e0 | 0x00e660e0 | exact | src/game/SPGonzago/SPCellGame.cpp:5568 |
| `(unnamed)` | 0x00e67510 | 0x00e67510 | exact | src/game/SPGonzago/SPCellGame.cpp:6169 |

### Game flow, story and resources

**Cell mode lifecycle (Ribosome already has this)**

- What the game does: `RegisterAppMode_cCellMode` registers the stage as an app mode. `cCellMode::Init`, `Shutdown` and `Activate` build and tear down the stage (Init calls `sInitForGame`; Activate resets input, activates graphics, sets effect layer 7, opens the editor entry if requested, hides a layout 0x614de4c and shows the panel). `HandleMessage` routes messages.
- What a mod could do: React to entering or leaving the Cell stage; start the Cell stage from a script.
- Luau API it suggests: Existing: `app mode` and stage change events. Possible addition: `game.app.enterCell()`
- Value / difficulty: low / medium
- Trust: names only, bodies not read. Names only. The existing app mode and stage events already cover most of this. Init and Shutdown ordering relative to the save object is not verified.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `RegisterAppMode_cCellMode` | 0x00e616c0 | 0x00e616c0 | exact | match/slices/s00e61000/s00e61000.cpp |
| `SP::cCellMode::Init` | 0x00e81cf0 | 0x00e81cf0 | exact | match/slices/s00e819b0/s00e819b0.cpp |
| `SP::cCellMode::Shutdown` | 0x00e81f30 | 0x00e81f30 | exact | match/slices/s00e819b0/s00e819b0.cpp |
| `SP::cCellMode::Activate` | 0x00e552f0 | 0x00e552f0 | exact | src/game/SPGonzago/SPCellGame.cpp:3373 |
| `SP::cCellMode::HandleMessage` | 0x00e62700 | 0x00e62700 | exact | match/slices/s00e62700/s00e62700.cpp |
| `SP::sInitForGame` | 0x00e819b0 | 0x00e819b0 | exact | match/slices/s00e819b0/s00e819b0_lift.cpp |
| `SP::sLoadLevel` | 0x00e7fd00 | 0x00e7fd00 | equivalent | - |

**Goldy cinematic and game-end trigger**

- What the game does: `sCinematicGoldy_Start` is gated on gCellGame+0x410c, sets level record +0x68, creates two cells from static resources 1 and 2, sets gCellGame+0x518c, queues an interaction of kind 0x24 (stored at +0x5194 and +0x5198) and posts the trigger `goldies_demise` through the trigger manager. `sCinematicGoldy_Update` advances it.
- What a mod could do: Fire a script event when the cinematic plays; replace the cinematic; listen for the trigger `goldies_demise`.
- Luau API it suggests: `ribosome.on("trigger", function(name) end)` filtered on `goldies_demise`; `ribosome.on("cell.cinematic.goldy", fn)`
- Value / difficulty: medium / medium
- Trust: verified in code. Verified in code. Kind 0x24 does not match I_CINEMATIC_GOLDY = 35 in the header. A trigger listener is not part of this finding.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::sCinematicGoldy_Start` | 0x00e79720 | 0x00e79720 | equivalent | src/game/SPGonzago/SPCellGame.cpp:9395 |
| `SP::sCinematicGoldy_Update` | 0x00e5f160 | 0x00e5f160 | equivalent | - |
| `SP::sDoEnd` | 0x00e7e130 | 0x00e7e130 | equivalent | src/game/SPGonzago/SPCellGame.cpp:10928 |

**Resource loading and missing-asset fallback**

- What the game does: `cCellFactoryBinary` reads and writes binary cell resources (`GetSupportedTypes` returns 0x5c74d18b and 0x4805684). `LoadResource` logs `cannot load asset id:%s (0x%X), type:%s` when an asset is missing, and `sCellResourceLoadFailure` falls back to a default asset (instance 0x7a638526). `ResourceGetFromHandle` and `StaticResourceHandle` map handles to resources.
- What a mod could do: Load a custom cell asset; substitute your own on a missing-asset fallback; log which asset failed.
- Luau API it suggests: `ribosome.on("cell.assetLoadFailed", function(name, type) end)`
- Value / difficulty: medium / medium
- Trust: names only, bodies not read. Names only; not opened. Adding a custom resource needs the binary layout confirmed in game, and resource-manager ownership rules apply.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::cCellFactoryBinary::ReadResource` | 0x00e4cf80 | 0x00e4cf60 | equivalent | src/game/SPGonzago/SPCellData.cpp:382 |
| `SP::cCellFactoryBinary::ReadResourceFromStream` | 0x00e4d000 | 0x00e4cfe0 | exact | src/game/SPGonzago/SPCellData.cpp:413 |
| `SP::cCellFactoryBinary::GetSupportedTypes` | 0x00e4cfc0 | 0x00e4cfa0 | exact | src/game/SPGonzago/SPCellData.cpp:399 |
| `EA::ResourceMan::FactoryBinary::WriteResource` | 0x00e4d0d0 | 0x00e4d0b0 | exact | src/game/SPGonzago/SPCellData.cpp:453 |
| `SP::sCellResourceLoadFailure` | 0x00e82140 | 0x00e82140 | exact | src/game/SPGonzago/SPCellResourceCatalog.cpp:57 |
| `SP::LoadResource` | 0x00e822c0 | 0x00e822c0 | exact | src/game/SPGonzago/SPCellResourceCatalog.cpp:113 |
| `SP::ResourceGetFromHandle` | 0x00e823a0 | 0x00e823a0 | exact | src/game/SPGonzago/SPCellResourceCatalog.cpp:137 |
| `SP::StaticResourceHandle` | 0x00e4cce0 | 0x00e4cc90 | exact | src/game/SPGonzago/SPCellData.cpp:276 |

**Creature name, animation centre and body effects**

- What the game does: `GetCreatureName` looks up a creature in the resource manager with type key 0x30bdee3 and copies its name. `GetAnimationCenter` and `GetAnimationDeformData` read layout data. `AddCreatureBodyEffect` creates a creature effect with an incrementing id (counter at 0x016c4580). `sBlockGetCellPartType` returns a part type code (12 for part key 0x100f0f5a, else 1 when no block). `CreateCellEffectsRenderer` creates the renderer.
- What a mod could do: Read a creature's name from its key; find where to attach effects on a creature; add a body effect.
- Luau API it suggests: `game.cell.creatureName(key)`; `game.cell.animationCenter(cell)`; `game.cell.addBodyEffect(cell, effectId)`
- Value / difficulty: medium / medium
- Trust: names only, bodies not read. Names and file citations only; not tried in game. Part type values beyond 12 and 1 are not decoded.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SP::GetCreatureName` | 0x00e84510 | 0x00e84510 | exact | src/game/SPGonzago/SPCellSlowCompile.cpp:1319 |
| `SP::GetAnimationCenter` | 0x00e83350 | 0x00e83350 | exact | src/game/SPGonzago/SPCellSlowCompile.cpp:790 |
| `SP::GetAnimationDeformData` | 0x00e83380 | 0x00e83380 | exact | src/game/SPGonzago/SPCellSlowCompile.cpp:803 |
| `SP::AddCreatureBodyEffect` | 0x00e833f0 | 0x00e833f0 | exact | src/game/SPGonzago/SPCellSlowCompile.cpp:837 |
| `SP::sBlockGetCellPartType` | 0x00e82770 | 0x00e82770 | exact | src/game/SPGonzago/SPCellSlowCompile.cpp:518 |
| `SP::CreateCellEffectsRenderer` | 0x00e82730 | 0x00e82730 | exact | src/game/SPGonzago/SPCellSlowCompile.cpp:502 |

### Not useful for mods

- Interaction and cell message pool: internal message pool; no modder use (the interaction queue is covered above through `sDoEnd`).
- Cheat manager registration on shutdown: names not read; nothing a modder can use from that function.
- Cell pinning (clamp to pinned cell spine and inflated mesh): editor pinning math; only signatures checked, no modder-facing value found.
- Cell part UI rate: merged into the health bar and part icon capability, since it is the same health bar code.
- `sBomb_Update` (0x00e7b8a0): listed under fear by the first pass but probably unrelated to it; kept only as a table row.
- `sMyCreateModel` (0x00e4f000): listed under level thresholds but unrelated to them.

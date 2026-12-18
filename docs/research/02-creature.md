## Creature stage

The creature stage is the first Spore stage: the player's animal walks a planet, eats, fights, socialises, mates, hatches babies and evolves, with the tribe stage code sharing much of it. The decompiled source shows most of the stage's numbers in property lists and a few small classes (combatant, creature, posse, drama manager, camera), which are the cheapest places for a mod to read or change things. Behaviour-tree state functions, save records and the editor-side file code are present too but are harder to use safely. Items below were found in the source and mostly have not been tried in the running game.

### Best first

- Combatant invulnerability flag: one byte at +0x80 that TakeHit tests before any damage; a script can set it on a creature or building. Verified in code, high value, easy.
- Health and damage model (TakeHit, damage types, death message 0x01622184): damage types that heal or are ignored, and one death message to listen for; extends the hit events Ribosome already has. Verified in code, high value, easy.
- Avatar species selection and runtime species swap: the avatar species is one stored key with message 0x03795725, and SetSpecies re-picks abilities; lets a mod change what the player controls. Verified in code, high value.
- Creature abilities and identity color: ability count and lookup are read in full, and the identity color has a setter (its body was not read); a cheap way to list or extend abilities. Verified in code, high value, easy.
- Using creature abilities: SP_UseAbility and the two verb slots (+0xe74, +0xe70) let a script trigger an ability. Verified in code, high value.
- Speed states and gear speeds: speed comes from a float table at 0x015d9650 indexed by speed state, so speed can be changed without touching game files. Verified in code, high value.
- Creature scale from species size and brain level: CalculateScale and the seven brain-level scale globals decide how big a creature is. Verified in code, high value.
- Creature camera tuning: dozens of property ids feed distance, angles, sway and clip planes, so a zoomed or cinematic camera is a tuning change. Verified in code, high value.
- Creature mode switching (playing, ending, default): the one place that broadcasts event 0xd3353633 when the stage starts playing; gives a clean creature-stage start and end event. Verified in code, high value.
- UFO abduction and the drama manager: events can be triggered, stopped and read; the UFO can be spawned with flag 0 at a fixed spot. Verified in code, high value for the UFO, medium for the manager.

### Combat, health, damage and death

Combatant health and damage live in a small set of functions that Ribosome's hit events already sit on top of. The entries below add the pieces those events do not give: damage types, the death message, invulnerability, stun and the avatar's death.

**Combatant invulnerability flag**

- What the game does: SetInvulnerability writes a bool into a flag block at offset 0x80 of the combatant noun. When set, the combatant ignores damage.
- What a mod could do: Make a creature or building invulnerable for a scene or mission, or toggle it on a hook.
- Suggested Luau API: `ribosome.combatant.setInvulnerable(h, bool)`
- Value / difficulty: high / easy
- Trust: Verified in code: the review read the cited source. Confirmed: TakeHit (00bfcdd0) tests byte +0x80 and returns before applying damage. Retail function is just a byte store, so a script can also write the byte directly. Invulnerable combatants are skipped by creature input target picking. Not tested in game.
- Ids and offsets to check in game: Flag block offset 0x80 (bool); interface id 0x13f94d4

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCombatant::SetInvulnerability | 0x00bfc470 | 0x00bfc5b0 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:149 |
| SP::cCombatant::AsInterface | 0x00bfc380 | 0x00bfc4c0 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:145 |

**Health and damage model for combatants** (Ribosome already has this, in part: combat hit events with changeable damage)

- What the game does: TakeHit reduces health by the damage amount, unless the damage type is one of the ignored types (3, 4, 12, 14, 15, 16). Type 10 heals instead and caps at max health. Type 11 is ignored. Hits in space mode from a UFO tool are scaled by a tool multiplier unless the source is on the player's side. When health drops below zero the combatant is set dead and a message is sent with the death event. The source of the last hit is kept, along with its direction vector.
- What a mod could do: Change how much damage a hit does; make a damage type heal or be ignored; react to death; scale damage for the player or for a tool.
- Suggested Luau API: `ribosome.on('combatant.hit', fn) (extends existing hit events with type and dead info); ribosome.on('combatant.died', fn) on message 0x1622184`
- Value / difficulty: high / easy
- Trust: Verified in code: the review read the cited source. The invulnerability flag (+0x80) is checked first, and mode 0x1654c10 has an extra gate, so not every TakeHit reaches the damage. The decompiled type codes are numbers; their names were not recovered. Ribosome already has hit events; the new part is damage type semantics and the death message. Not tested in game.
- Ids and offsets to check in game: Health at mHealth38 (combatant field), state at mField34 (2 = dead), damage type codes 3, 4, 10, 11, 12, 14, 15, 16. Death message ID 0x1622184 sent through the message server with the combatant and source. Source tracking at mNextTarget28 and mDamageState3c. Space-mode tool data at the UFO space tool (field 0x168d064).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCombatant::TakeHit | 0x00bfcdd0 | 0x00bfcf10 | exact | src/game/SPGonzago/SPCombatant.cpp:722 |
| SP::cCombatant::ClearLastAttacker | 0x00bfcac0 | 0x00bfcc00 | exact | src/game/SPGonzago/SPCombatant.cpp:579 |
| SP::cCombatant::IsHostileTo | 0x00bfcc40 | 0x00bfcd80 | exact | src/game/SPGonzago/SPCombatant.cpp:645 |

**Creature damage intake: reduction stages, downed state and death** (Ribosome already has this, in part: combat hit events with changeable damage)

- What the game does: cCreatureCombatant::TakeDamage (00c1a3c0) skips protected creatures and, in space mode, sets damage to 10000 for some attackers. In game mode 0x1654c10 only it runs up to four reduction stages from the profile counts (+0x668, +0x648, +0x664, +0x660), each possibly spawning a reactive effect. It then calls TakeHit. If the damage state is then 2 (dead/downed) it clears mFlags8 bit 12; if the damage type is not 0 or 1, or a type check passes, and the mode is not creature, tribe or civ, it calls the base virtual at +0xc8 (death/removal); otherwise for damage types 0 and 1 it posts animation messages 0x1b55d9a / 0x1b55d9b for the hit reaction. Damage type 0 also applies a knock-back to the locomotion.
- What a mod could do: Read incoming damage, attacker political ID, damage type and direction. Change damage per creature, make certain attackers instakill or be immune, add custom reactive effects, or react to a creature going down. Detect when a creature has died or is downed, stop death from happening (for example to keep a boss alive), or trigger custom death presentation.
- Suggested Luau API: `ribosome.on('creature.damage', fn(c, dmg, attackerPid, dmgType) return newDmg end) and ribosome.on('creature.downed', fn(c) end)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Hit events with changeable damage already exist in Ribosome, so this adds the creature-side view, reactive effects and the downed event. The meaning of the 10000 rule and the 0x1654c10 mode is inferred, not confirmed. TakeHit body is only partly read. Needs testing in game. The virtual slot target is not identified. Which game modes take which branch is inferred from mode constants only.
- Ids and offsets to check in game: Game modes: SP::kSpaceMode, 0x1654c10 (damage-reduction branch), SP::kCreatureMode, SP::kTribeMode, SP::kCivMode. Flags: mFlags8 bit 9 and 0x1000. Damage types 0, 1, 7 (7 skips reduction). Anim messages 0x1b55d9a and 0x1b55d9b. Profile counts +0x668, +0x648, +0x664, +0x660. Space-mode 10000 damage applies when FUN_00ba6650(attackerPID) passes. Flag mFlags8 bit 0x1000 cleared at downed state. Virtual slot +0xc8 on base. Post messages 0x1b55d9a / 0x1b55d9b.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::TakeHit | 0x00c1a3c0 | 0x00c1a520 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:13096 |
| cCreatureAnimal::TakeDamage | 0x00c07480 | 0x00c075e0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:6566 |
| SP::cSPCreatureBase::Shutdown | 0x00c1c8e0 | 0x00c1ca40 | exact | src/game/SPGonzago/SPCreatureBase.cpp:13739 |

**Combatant health: set, percent, weapon range, repair** (Ribosome already has this, in part: creature and combatant handles with health)

- What the game does: SetHealthPoints writes the health value directly. GetHealthPointPercent returns health divided by max. GetWeaponRange returns the active weapon's max range (0 when there is no weapon). PartialRepair adds an amount to health up to max, resets the damage state to undamaged when health changes state, and sends a state-change message. It also handles a special case for a creature-tuned object before healing.
- What a mod could do: Set a creature's health directly for a scripted fight; read health percent for a HUD bar; read weapon range to decide when to attack. Heal a creature or combatant by an amount; trigger the repaired state; add a healing item effect.
- Suggested Luau API: `game.combatant.health(handle) and game.combatant.setHealth(handle, v); game.combatant.healthPercent(handle); game.combatant.weaponRange(handle)`
- Value / difficulty: high / easy
- Trust: Verified in code: the review read the cited source. SetHealthPoints bypasses the damage-state logic that TakeHit and PartialRepair use. Not tested in game. Marked complete but not byte-exact. The message sent on state change is partly guessed.
- Ids and offsets to check in game: mHealthPoints; GetMaxHealthPoints; active weapon GetMaxRange. mHealthPoints, GetMaxHealthPoints, mDamageState (undamaged value), message object with a vtable at 0x13eb90c.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCombatant::SetHealthPoints | 0x00f924e0 | 0x00f92480 | exact | src/game/SPGonzago/SPClassGetters.cpp:373 |
| SP::cCombatant::GetHealthPointPercent | 0x00bfc490 | 0x00bfc5d0 | exact | src/game/SPGonzago/SPCombatant.cpp:381 |
| SP::cCombatant::GetWeaponRange | 0x00bfc400 | 0x00bfc540 | exact | src/game/SPGonzago/SPCombatant.cpp:367 |
| SP::cCombatant::PartialRepair | 0x00bfd1a0 | 0x00bfd2e0 | complete-not-exact | src/game/SPGonzago/SPCombatant.cpp:828 |

**Stun timers**

- What the game does: IsStunned reports whether the stun timer is running and not yet past its duration. AddStunTime extends the stun. TimedStop and TickSlotArray work with the timer and slots.
- What a mod could do: Stun a creature for a set time from a mod (for example a stun grenade); read whether a creature is stunned.
- Suggested Luau API: `game.combatant.stun(handle, seconds); game.combatant.isStunned(handle)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the review read the cited source. Time units are assumed from the elapsed-time cast. Not tested in game.
- Ids and offsets to check in game: mStunTimer (cSPTimer), mStunDuration; time in elapsed units.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCombatant::IsStunned | 0x00bfc600 | 0x00bfc740 | exact | src/game/SPGonzago/SPCombatant.cpp:420 |
| SP::cCombatant::AddStunTime | 0x00bfc640 | 0x00bfc780 | exact | src/game/SPGonzago/SPCombatant.cpp:431 |
| SP::cCombatant::TimedStop | 0x00bfc6a0 | 0x00bfc7e0 | exact | src/game/SPGonzago/SPCombatant.cpp:446 |

**Dead or down check for combatants and animals**

- What the game does: KindIsActive looks at an object's kind hash. For a set of combatant kinds it returns true when the combatant health percent is zero or below. For two other kinds it returns a flag byte at offset 0xb5e of a queried trait. Despite the name, it answers a dead or down question, not an active one.
- What a mod could do: Decide whether a creature, tribe member or animal counts as down, for AI or mission logic in a mod, without re-deriving the health rule.
- Suggested Luau API: `game.objects.isDown(obj)`
- Value / difficulty: low / easy
- Trust: Verified in code: the review read the cited source. Name in the TSV is misleading; the function returns true for zero health, so 'IsActive' reads inverted. Kind hashes are not named. Code reading only; not tried in game.
- Ids and offsets to check in game: Kind hashes 0xe9cb8ba 0x116d858 0xee02c7 0x1a55e4d 0x436f315 0x1007ae63 0xecade42 0xff10521 use combatant health; kinds 0xd0036e08 and 0x4f176642 use trait query 0xce9f6639 and byte offset 0xb5e.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| KindIsActive (dead/down check) | 0x00b188b0 | 0x00b187f0 | exact | src/game/SPGonzago/SPUISpace.cpp:5955 |

**Creature attacks: choosing and playing attack animations**

- What the game does: Attack picks an ability by index, sets the attack animation (random among the ability's animation IDs, or a special one when an override is active), and sets a rush distance from the ability range scaled by a creature scale factor. Ability type 0x2b is a special range-gated case. Related functions choose the best attack, run ranged attacks, and apply attack effects.
- What a mod could do: Force a creature to use a given attack, change rush distances, add attacks, or react when an attack starts.
- Suggested Luau API: `game.creature.attack(c, abilityIndex); ribosome.on('creature.attack', fn(c, abilityIdx, animId) end)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Ability field names come from the decompile and are not confirmed. The UpdateAttack and ApplyAttackEffect bodies were not read in detail. Needs testing in game.
- Ids and offsets to check in game: Ability fields: mRangeA8, mRangeF4, mAnimationID, mAnimIds (begin/end), mbFlags100, mType (0x2b special). Animation ID -1 means none.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::Attack | 0x00c1e460 | 0x00c1e5c0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:14616 |
| SP::cSPCreatureBase::GetBestAttack | 0x00c12410 | 0x00c12570 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:10375 |
| SP::cSPCreatureBase::UpdateRangedAttacks | 0x00c12640 | 0x00c127a0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:10463 |
| SP::cSPCreatureBase::StartRangedAttack | 0x00c15470 | 0x00c155d0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:11651 |
| SP::cSPCreatureBase::UpdateAttack | 0x00c1e750 | 0x00c1e8b0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp |
| SP::cSPCreatureBase::ApplyAttackEffect | 0x00c20230 | 0x00c20390 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp |

**Hit reactions: wiggle impulse on a hit body part**

- What the game does: HitBody marks a body as hit. UpdateHitWiggles applies a wiggle impulse (a hit index, strength and direction) to the wiggles. CreateWiggle and ComputeWiggle set up a spring wiggle on an animation (spring, damping and index fields). UpdateAndApplyWiggle steps the goal spring in substeps with a delta time, and UpdateWiggles runs all wiggles each frame.
- What a mod could do: Make a creature visibly react to damage (a jiggle or wobble on the hit part), or give a creature extra bounce, from a hit event.
- Suggested Luau API: `ribosome.on('creature.hit', fn) with game.creature(c):wiggleHit(part, strength)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. The mapping of hit strength to impulse is inferred from the function signature. Not tested in game.
- Ids and offsets to check in game: Wiggle index, hit strength (float), damping and spring constants, goal state, substep count

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::creature_instance_data::HitBody | 0x009bb680 | 0x009bb550 | equivalent | - |
| nSPCreatureAnim::creature_instance_data::UpdateHitWiggles | 0x009bb360 | 0x009bb230 | exact | match/slices/s009bb360/s009bb360.cpp |
| nSPCreatureAnim::CreateWiggle | 0x009ba4c0 | 0x009ba390 | exact | src/game/SPCreatureAnim/creature.cpp:5354 |
| nSPCreatureAnim::InitWiggleSpatialInfo | 0x009ba590 | 0x009ba460 | equivalent | src/game/SPCreatureAnim/creature.cpp:5376 |
| nSPCreatureAnim::creature_instance_data::UpdateAndApplyWiggle | 0x009ba990 | 0x009ba860 | equivalent | src/game/SPCreatureAnim/creature.cpp:5476 |
| nSPCreatureAnim::creature_instance_data::UpdateWiggles | 0x009bb4f0 | 0x009bb3c0 | equivalent | src/game/SPCreatureAnim/creature.cpp:5644 |

**Avatar death scenario and death cutscreen**

- What the game does: The avatar death scenario checks whether the avatar has died (a state bit and an animation-state value). When it fires, it starts a death cutscreen, then clamps the terrain height using a property from the avatar's species data and the current DNA amount. Specific death triggers are CRG_AvatarDied, _Starvation and _SeaMonster.
- What a mod could do: Hook avatar death, pick the death trigger, or change the death cutscreen flow.
- Suggested Luau API: `ribosome.on('avatar.died', fn(cause)) with cause = starvation | seaMonster | other`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Cause mapping (5 = starvation, 9 = sea monster) is confirmed from StartDeathCutScreen. Avatar field offsets (+0x110, +0xb4c) come straight from the function body. Not tested in game.
- Ids and offsets to check in game: Trigger names CRG_AvatarDied, CRG_AvatarDied_Starvation, CRG_AvatarDied_SeaMonster; avatar state bit 0x100 at avatar +0x110; animation ID 0x03845d9d check

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::cAvatarDeathScenario::EvaluateEvent | 0x00d40230 | 0x00d401e0 | equivalent | src/game/SPGonzago/SPCreatureModeStrategy.cpp:6581 |
| `anonymous namespace'::cAvatarDeathScenario::StartDeathCutScreen | 0x00d38e60 | 0x00d38e60 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4698 |

**Death linger time chosen by game mode and tribe**

- What the game does: DEATH_Activate sets how long a dead creature lingers before removal. In tribe mode: 15 s when there is no player tribe, otherwise the float property 0x7c399e92 (default 60) when a tribe check passes and the creature has no owner, else property 0xdef7dd75. In creature mode: 60 s. In game mode 0x1654c10 it uses a different branch based on the creature game data.
- What a mod could do: Shorten or extend corpse time per species or per mode; keep a corpse around for a quest; log deaths.
- Suggested Luau API: `ribosome.hook('creature.death', fn(self, linger) return linger end)`
- Value / difficulty: low / easy
- Trust: Verified in code: the review read the cited source. Read from source only; not tested in game. The meaning of the game mode constant 0x1654c10 is not named. The tribe-owner check uses a helper (FUN_00c8e870) that is not traced.
- Ids and offsets to check in game: Property ids 0x7c399e92 (tribe, default 60) and 0xdef7dd75 (tribe default); game mode constant 0x1654c10; state field st->mf0 holds the time.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::DEATH_Activate | 0x00d85c00 | 0x00d85b80 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11624 |

### Abilities and verbs

Creature abilities come from the species data and are used through a pair of verb slots on the creature.

**Creature abilities and identity color**

- What the game does: GetAbilitiesCount returns the species ability count; in creature mode with flag bit 9 it adds 3, in civ/space mode with Flag388 it adds 2 (the code writes n -= -2), and in mode 0x1654c10 with Flag388 it adds 2. GetAbility returns the species ability at that index, and indices past the list fall into 3 extra entries (creature flag) or 2 (mode 0x1654c10). SetIdentityColor (00c03210) sets the identity color vector.
- What a mod could do: Add, read or change creature abilities, or set a creature's identity color.
- Suggested Luau API: `game.creature(c).abilities(); game.creature(c).setIdentityColor(r,g,b)`
- Value / difficulty: high / easy
- Trust: Verified in code: the review read the cited source. Confirmed GetAbilitiesCount and GetAbility from the body; SetIdentityColor was seen in the slice but its body not read. The +0x1010 offset for mIdentityColor was not checked. Not tested in game.
- Ids and offsets to check in game: species mAbilities list; mFlags0b58 bit 9; mIdentityColor at +0x1010

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CreatureBase::GetAbilitiesCount | 0x00c045f0 | 0x00c04750 | exact | src/game/SPGonzago/_at_00c00000.cpp:393 |
| CreatureBase::GetAbility | 0x00c04670 | 0x00c047d0 | equivalent | src/game/SPGonzago/_at_00c00000.cpp:410 |
| CreatureBase::SetIdentityColor | 0x00c03210 | 0x00c03370 | exact | match/slices/s00c02600/s00c02600.cpp |

**Using creature abilities and the ability tick**

- What the game does: SP_UseAbility (creature-side ability use) checks the slot and count, records the ability in one of two slots (mode 0 or mode 1), and when a drama/teaching state is active and the ability flag is set, routes the use through a sub-behaviour instead of running it directly. cSPCreatureBase::UseAbility is the member version.
- What a mod could do: Trigger an ability on a creature from script, read which ability a creature last used, or block abilities during teaching.
- Suggested Luau API: `game.creature.useAbility(c, index); game.creature.currentAbility(c, mode)`
- Value / difficulty: high / medium
- Trust: Verified in code: the review read the cited source. Confirmed SP_UseAbility: ability mode 0 stores the index in +0xe74, mode 1 in +0xe70 (SetSpecies fills these with the first available of ability types 0x25/0x54/0x4d and 0x1e/0x3e/0x4a, so they are the default 'verb' slots). FUN_00c196a0 checks in-use bits, an attack index and chargeLevel >= 1, marks the ability in use and resets charge (it is not the whole 'tick'). Needs testing in game.
- Ids and offsets to check in game: Creature fields +0xe74 and +0xe70 (ability slot per mode), +0xc0 sub-object fn58, ability entry mType and mMode, mB115 flag. Drama manager flag bit 4 at +0x6c.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::UseAbility | 0x00d1e930 | 0x00d1e930 | equivalent | src/game/SPGonzago/SPCreatureAbility.cpp:535 |
| SP::cSPCreatureBase::UseAbility | 0x00c196a0 | 0x00c19800 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:12965 |

**Ability target validity checks**

- What the game does: FUN_00d1e530 decides whether an ability can target a creature. It returns a rejection code for: no target (3), a flagged target (7), a relation check (0xc), or a range check that returns 2 when the creature is closer than a tuning bound. FUN_00d1e4b0 does the range part, using a per-ability bound and a flag from the creature.
- What a mod could do: Explain to players why an ability cannot target something, or override the range rule for a particular ability.
- Suggested Luau API: `ribosome.on('ability.checkTarget', fn(ability, src, dst, code) return code end)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Confirmed: FUN_00d1e530 returns 3 for no target, 0xc for same-group check in mode 0x1654c10 or a relation check, 7 for a flagged creature, else FUN_00d1e4b0, which returns 2 when body distance is under a per-ability bound (skipped when byte 0x1582df5 is 1). Return code meanings are inferred.
- Ids and offsets to check in game: Return codes 0, 2, 3, 7, 0xc. Tuning bound via GetBound(flag). Creature flag mFlagsB58 bit 9.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ability target validity check | 0x00d1e530 | 0x00d1e530 | exact | src/game/SPGonzago/SPCreatureAbility.cpp:377 |
| ability range bound check | 0x00d1e4b0 | 0x00d1e4b0 | exact | src/game/SPGonzago/SPCreatureAbility.cpp:363 |
| ability flag test | 0x00d1e8d0 | 0x00d1e8d0 | equivalent | src/game/SPGonzago/SPCreatureAbility.cpp:520 |

**Creature ability data reader**

- What the game does: ReadAbilityData fills a creature ability record from a property list: name, type, category, social category, special flag, adventurer energy cost, sprint buff (default 2), area of effect, reaction animation (default 0xffffffff), death reaction (0x7a7ffd5), live reaction (0x7a7ffd9), reaction duration (0x75e0100), refresh (default 5, min 0.1), duration, recharge (0x5417d08), and animation id lists (0x52047f7, 0x5204800).
- What a mod could do: Read the stats of any ability. Change energy cost or area of effect for an ability through its property list, or add abilities by writing the same property IDs.
- Suggested Luau API: `game.creature.ability(abilityKey) -> {name, type, category, energyCost, areaOfEffect}`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Confirmed from the body. Field meanings inferred from names and defaults. Not tested in game.
- Ids and offsets to check in game: Property IDs: 0x1b7c544 name, 0x1ba8c38 type, 0x1ef3be2 category, 0x743bdd6 social category, 0x6270927 special, 0x73b88ef energy cost, 0x772e3a5 sprint buff, 0x7460f10 area of effect, 0x75e00b7 reaction animation, 0x7a7ffd5 death reaction, 0x7a7ffd9 live reaction, 0x75e0100 reaction duration, 0x1b8346e refresh, 0x1c6c623 duration, 0x5417d08 recharge.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::ReadAbilityData | 0x004d92b0 | 0x004d9310 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4110 |
| SP::CreatureAbility::CreatureAbility | 0x004d3760 | 0x004d37c0 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:3846 |

**Named creature action table (timed effects)**

- What the game does: At init, six named action records are set up, each with a maximum time (FLT_MAX, so effectively untimed) and start, update and stop callbacks. The names are DamageOverTime, SpeedBoost, ManageBodyEffects, SetAnimationTarget, SetAnimEventControl and DisableAnimationOverlay. Each is a reusable creature behaviour step.
- What a mod could do: Know the list of built-in timed creature effects, or add new ones through the same mechanism if the table can be extended.
- Suggested Luau API: `game.creature.startAction(c, 'DamageOverTime', params)`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Extension of the table is not shown. Mapping of names to callbacks is taken from the setup code. Needs testing in game. Callback addresses come from the setup code, not from a function header.
- Ids and offsets to check in game: Action records at 0x0168d998, 0x44 bytes each. Names as above.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| creature action table setup | 0x01334f10 | 0x01334f10 | exact | src/game/SPGonzago/SPCreatureBase.cpp:15367 |
| SP::ApplyDamageOverTime | 0x00c110e0 | 0x00c11240 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp |

**Verb tray buttons and ability use**

- What the game does: The verb tray registers its buttons from a button table with category bases, looks up a button's category and index, handles key press and click, and uses an ability for the avatar. sPlayerUseAbility picks the verb from the avatar's verb slot, depending on whether the HUD is hidden.
- What a mod could do: Add an ability button, or trigger a creature ability by ID from a mod.
- Suggested Luau API: `ui.verbTray.addButton(id, category) ; game.creature.useAbility(slot)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Verb slot offsets are from the decompile. Not tested in game.
- Ids and offsets to check in game: Button table with bases mBase0 and mBase1 and mCategoryCount; verb slots avatar +0xe70 and +0xe74 (HUD hidden switches slots)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| sPlayerUseAbility | 0x00d495b0 | 0x00d49560 | exact | src/game/SPGonzago/SPCreatureVerbTray.cpp:564 |
| VerbTray_RegisterButtons | 0x00d49b60 | 0x00d49b10 | exact | src/game/SPGonzago/SPCreatureVerbTray.cpp:676 |
| VerbTray_HandleKeyPress | 0x00d4a4a0 | 0x00d4a450 | exact | src/game/SPGonzago/SPCreatureVerbTray.cpp:784 |
| VerbTray_HandleButtonClick | 0x00d49820 | 0x00d497d0 | exact | match/slices/s00d49820/s00d49820.cpp |
| VerbTray_HandleRebuild | 0x00d4a570 | 0x00d4a520 | exact | src/game/SPGonzago/SPCreatureVerbTray.cpp:819 |
| sGetButtonCategoryFromButtonID | 0x00d48bc0 | 0x00d48b70 | exact | src/game/SPGonzago/SPCreatureVerbTray.cpp:249 |

**Verb icons, diet classification and stat-panel categories**

- What the game does: GetVerbIconKeyForModelType reads the editor config for a model type and returns its verb icon key (property 0x4aa3989). ComputeCategoryRankImageMap ranks category images per model type. GetVerbCategory reads a verb's category (property 0x4abbb0d). IsDietCategory says whether a category is one of five diet categories. AccumulateVerbIconData adds icon data to the verb list. FillRefVec18 maps vehicle, building and UFO type IDs to name hashes (for example Vehicle_MilitaryLand, Vehicle_EconomicSea, Building_CityHall, Building_House, Building_Factory).
- What a mod could do: Know what diet a creature is classed as. Read a creature's verb icons and category. Map a vehicle or building type to its named item.
- Suggested Luau API: `game.creature.isCarnivore(c) (via IsDietCategory on its verb category); game.creature.verbCategory(verb)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The diet categories are the five IDs; their names (carnivore, herbivore and so on) were not confirmed here. Code-read only; not tested in game.
- Ids and offsets to check in game: Property IDs 0x4aa3989 (verb icon key), 0x4abbb0d (verb category). Diet category IDs 0xa28a67e8, 0x2dfb4f9f, 0xdfa0d6bf, 0xd9bcb9f0, 0x521a15d5. Hashes for Vehicle_* and Building_* names in FillRefVec18.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::EditorUtils::GetVerbIconKeyForModelType | 0x004e5050 | 0x004e50c0 | exact | src/game/SPBake/SPEditorStats.cpp:508 |
| SP::EditorUtils::ComputeCategoryRankImageMap | 0x004e5180 | 0x004e51f0 | exact | src/game/SPBake/SPEditorStats.cpp:539 |
| SP::EditorUtils::GetVerbCategory | 0x004e58c0 | 0x004e5930 | exact | src/game/SPBake/SPEditorStats.cpp:705 |
| SP::EditorUtils::IsDietCategory | 0x004e5910 | 0x004e5980 | exact | src/game/SPBake/SPEditorStats.cpp:716 |
| AccumulateVerbIconData | 0x004e5960 | 0x004e59d0 | exact | src/game/SPBake/SPEditorStats.cpp:727 |
| FillRefVec18 | 0x004e7990 | 0x004e7a00 | exact | src/game/SPBake/SPEditorStats.cpp:830 |

**Archetype change and progress attributes; gift immunity**

- What the game does: FUN_0133ed00 registers attribute descriptors for archetype change: mChangeArchetypeState, mProgressSoFar, mChangeArchetypeTo, mNumTotalActions, and mKeyHistory (fields at 0x1f0 to 0x200). FUN_01335f70 registers two immunity attributes, GiftImmunity and MildGiftImmunity, with a value of FLT_MAX.
- What a mod could do: Make a creature change archetype on a script condition, read how far a change has progressed, or set gift immunity.
- Suggested Luau API: `game.creature.archetypeChange{target=..., progress=...}`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Field meaning from names only.
- Ids and offsets to check in game: Attribute hashes 0x3385389d (mChangeArchetypeState), 0x3385389e (mProgressSoFar), 0x3385389f (mChangeArchetypeTo), 0x338538a0 (mNumTotalActions), 0x338538a1 (mKeyHistory); strings GiftImmunity, MildGiftImmunity

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_0133ed00 (archetype attributes) | 0x0133ed00 | 0x0133ed00 | exact | src/game/SPGonzago/_at_01330000.cpp:140 |
| FUN_01335f70 (gift immunity) | 0x01335f70 | 0x01335f70 | exact | src/game/SPGonzago/_at_01330000.cpp:119 |

**Creature progression and learned-ability attributes**

- What the game does: FUN_01364240 registers attribute descriptors for the creature progression data: mCurrentBrainLevel, mAvatarNormalizingScale, mNumFlapsAllowed, mAbilityMode, mEvolutionPoints, DEPRECATED_mLearnedAbilities, and mLearnedAbilities. Each has a hash, a size and read, write, text and validate functions. These are the fields saved with the creature.
- What a mod could do: Read or set the brain level, evolution points, or learned abilities of the player creature, or add a custom progression field.
- Suggested Luau API: `game.creature.get('mEvolutionPoints') ; game.creature.set('mCurrentBrainLevel', n)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Confirmed: the function registers the seven attributes with the stated names, hashes and offsets 0x0 to 0x38. The offsets are relative to the progress data object, not to the creature. Whether the saved format tolerates writes was not checked.
- Ids and offsets to check in game: Attribute names and hashes: mCurrentBrainLevel 0xb4177e0e, mEvolutionPoints 0x7220206f, mLearnedAbilities 0x076b6609, mAbilityMode 0xb4177e0f, mNumFlapsAllowed 0x61afd99, mAvatarNormalizingScale 0x61afd98; field offsets 0x0 to 0x38

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_01364240 (register progression attributes) | 0x01364240 | 0x01364240 | equivalent | src/game/SPGonzago/_at_01360000.cpp:143 |

### Species, avatar and identity

The species key decides a creature's profile, abilities and archetype. The avatar's species is a single stored key with a message when it changes.

**Avatar species selection and message**

- What the game does: SetAvatarSpecies stores the avatar species key (the species the player controls), prefetches its template from the object template database, and sends message 0x3795725 with the key's type, instance and group. GetAvatarProfile returns the profile for that key.
- What a mod could do: Switch the player's creature species from a script. React when the avatar species changes. Read the current avatar species profile (its stats, abilities, name).
- Suggested Luau API: `game.avatar.setSpecies(key); ribosome.on('species.avatarChanged', fn)`
- Value / difficulty: high / easy
- Trust: Verified in code: the review read the cited source. Confirmed: SetAvatarSpecies stores the key, prefetches the template when mInstance is nonzero, and sends message 0x3795725 with type, instance and group; SetAvatarProfile forwards to it; GetAvatarProfile returns GetProfile(mAvatarSpeciesKey). Whether the game re-spawns the avatar on the message was not traced.
- Ids and offsets to check in game: Message 0x3795725; args: type, instance, group (uint32 each). Key fields mType, mInstance, mGroup.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorSpeciesManager::SetAvatarSpecies | 0x004df310 | 0x004df380 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4738 |
| SP::cSPEditorSpeciesManager::GetAvatarProfile | 0x004df420 | 0x004df490 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4763 |
| SP::cSPEditorSpeciesManager::SetAvatarProfile | 0x004df3e0 | 0x004df450 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4755 |

**Changing a creature's species at runtime and reading its species key**

- What the game does: SetSpecies (00c222f0) swaps the creature's species profile (falling back to the avatar's profile if null), copies the profile's +0x53c baseline and key into +0xb24/+0xb28, calls FUN_00c21bf0 and a virtual refresh, and then re-picks its two default ability slots (+0xe74, +0xe70). PostDataLoad (00c22470) looks up the profile from the key. GetSpeciesKey (00c0bc00) returns the key from the profile+0x504 or from +0xb28.
- What a mod could do: Turn a creature into another species at runtime, or read which species a creature is.
- Suggested Luau API: `game.creature.setSpecies(c, speciesKey); game.creature.species(c)`
- Value / difficulty: high / medium
- Trust: Verified in code: the review read the cited source. Confirmed from the bodies; offsets +0xb24/+0xb28/+0xe70/+0xe74 come from the function body of this class. Rest of PostDataLoad not read. A swap may not rebuild the model; test in game.
- Ids and offsets to check in game: Species manager GetProfile(key). Fields mpSpeciesProfile, mKey0xB28, mNextSpecies (animal attribute). Profile field +0x53C baseline.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::SetSpecies | 0x00c222f0 | 0x00c22450 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:15261 |
| SP::cSPCreatureBase::PostDataLoad | 0x00c22470 | 0x00c225d0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:15310 |
| SP::cSPCreatureBase::GetSpeciesKey | 0x00c0bc00 | 0x00c0bd60 | exact | src/game/SPGonzago/SPCreatureBase.cpp:7752 |

**Archetypes and replacement species**

- What the game does: Each archetype has an ID and a parent chain (mParentIds). GetSpeciesArchetype finds it by ID and, for a level above 0, walks to the parent at that index. GetReplacementKey returns a species to use in place of a given key for an archetype; if the requested archetype is missing it falls back to the default archetype 0xdada0591. GetDefaultReplacementKey does the same with the default.
- What a mod could do: Choose which species replaces a missing or unwanted creature. Define the archetype chain a species inherits from. Read a species' archetype.
- Suggested Luau API: `game.species.replacementFor(key, archetypeId?) ; game.species.archetype(id, level)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. GetReplacementKeyForArchetype was not read. The archetype data source is not in this batch. Code-read only; not tested in game.
- Ids and offsets to check in game: Default archetype ID 0xdada0591. Archetype map mArchetypes keyed by archetype ID. Parent list mParentIds.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorSpeciesManager::GetSpeciesArchetype | 0x004e0050 | 0x004e00c0 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4980 |
| GetDefaultReplacementKey | 0x004df790 | 0x004df800 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4840 |
| GetReplacementKey | 0x004df7d0 | 0x004df840 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4851 |

**Species and plant profile lookup**

- What the game does: GetProfile looks up a species profile by key in the species map and, if missing, creates one. GetPlantProfile does the same for plant keys, creating a profile only if the key exists in the database. GetMatchingPlantProfiles queries the template database for plant templates with a plant type (constraint 0x2dd90af equal to the plant resource type 0x438f6347, optionally 0x2dc9d1e for a specific plant type) and returns up to maxCount profiles, removing any template that has no profile.
- What a mod could do: Get the stats and abilities of any species by key. List plants that match a plant type. Check whether a species key is known before spawning.
- Suggested Luau API: `game.species.get(key) -> {name, abilities, stats}; game.species.matchingPlants(plantType, max)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. GetMatchingCreatureProfiles (004d2200) is a stub returning 0 in this decompile, so creature matching is not available from this batch. Code-read only; not tested in game.
- Ids and offsets to check in game: Constraint IDs 0x2dd90af (plant type resource check) and 0x2dc9d1e (plant type value). Plant resource type 0x438f6347.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorSpeciesManager::GetProfile | 0x004df550 | 0x004df5c0 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4792 |
| SP::cSPEditorSpeciesManager::GetPlantProfile | 0x004df440 | 0x004df4b0 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4771 |
| SP::cSPEditorSpeciesManager::GetMatchingPlantProfiles | 0x004dfd50 | 0x004dfdc0 | equivalent | src/game/SPBake/SPEditorSpeciesManager.cpp:4926 |

**Creature summary parameters for species queries**

- What the game does: BuildParameters adds nine DeclareParam entries from a creature summary: four flag-like values (set from the summary fields m608, m60c), and values from m5b0, m5ac, m540 and m544. Used to describe a creature for species matching.
- What a mod could do: Read the summary values a creature is matched on (for matching or for building a species query).
- Suggested Luau API: `game.species.summary(creature)`
- Value / difficulty: low / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Summary field names are unknown (only offsets). Code-read only; not tested in game.
- Ids and offsets to check in game: Param IDs 0x2f05c58, 0x2f05c59, 0x3fea1a0, 0x2f05c5f.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::BuildParameters | 0x004d15c0 | 0x004d1630 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:3548 |

**Global species and summarizer tuning values**

- What the game does: LoadSpeciesTuning reads a set of tuning values from the global property list group 0x236f18f2 and stores them in statics. These cover summarizer version numbers, a cache or timeout value (stored in seconds, converted to ms), a set of float thresholds (default 100 for several), a uint32 count, two-vector and float-array tables, and a float array and two Vector3 arrays. It runs once (InitStatics calls it) unless forced.
- What a mod could do: Change species query thresholds and timeouts by editing the tuning property list. Read the current numbers for the creature summary and species query logic.
- Suggested Luau API: `game.tuning.read('species', id) (read); game.tuning.set('species', id, value) followed by a call that re-runs LoadSpeciesTuning(true)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The hashed property names are unknown, so a modder must work from the hash IDs. Values are read only at load, and whether a reload is needed was not traced. ReloadTuning (004dd060) was not read. Code-read only; not tested in game.
- Ids and offsets to check in game: Global property list group 0x236f18f2. Property IDs include 0x1368995d (species summarizer version), 0xd8f99173 (plant summarizer version), 0x7717409a (seconds, x1000), 0x32ca0de1 and 0x0435d996 (seconds, x1000, default 0x11170 = 70 s), 0x24cb8070 and 0x523a8f4c (uint32 counts, default 5), 0x0610d73b, 0x53d75041, 0xf3d75063, 0x33f6c3c4 (arrays). Float defaults in the file include 0.25, 1.25, 10, 17, 120, 500, 0.4, 0.3 and 1.0 to 1.5 for the 0xa597b8c* group. The 0x... IDs are hashes; their names are not recoverable from this file.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::`anonymous namespace'::LoadSpeciesTuning | 0x004d2450 | 0x004d24b0 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:3696 |
| SP::`anonymous namespace'::InitStatics | 0x004d34f0 | 0x004d3550 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:3793 |

**Species query cheat (OTDB filter)**

- What the game does: cSpeciesCheat is a command with a help text 'Used to test species queries to the OTDB'. It takes option pairs, each a parameter name with a min and max, builds a list of constraints from 26 parameters, and runs them against the object template database. It also accepts -dump and -dumpFull to print a parameter.
- What a mod could do: A debug command (or a script-run equivalent) that lists which creature species match a given range of cost, height, diet, attack, capacities and similar values. Useful for mod authors checking what a species query would return.
- Suggested Luau API: `game.cheat('species_query', '-cost 0 100')`
- Value / difficulty: low / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Execute is marked complete-not-exact, and its parameter table (gSpeciesParams, 0x013f07e8) sits in another file. The command name is not confirmed. Code-read only; not tested in game.
- Ids and offsets to check in game: Option names: -cost, -baseGear, -height, -carnivore, -herbivore, -numGraspers, -totalAttack, -attack, -cuteness, -totalSocial, -social, -numFeet, -meanLookingScore, -biteCapRange, -strikeCapRange, -chargeCapRange, -spitCapRange, -singCapRange, -danceCapRange, -charmCapRange, -poseCapRange, -glideCapRange, -stealthCapRange, -sprintCapRange, -senseCapRange, -healthCapRange, -dump <param>, -dumpFull <param>. The cheat's registered command name was not found in this batch.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSpeciesCheat::Execute | 0x004db6e0 | 0x004db740 | complete-not-exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4454 |
| SP::cSpeciesCheat::Description | 0x004db6b0 | 0x004db710 | exact | src/game/SPBake/SPEditorSpeciesManager.cpp:4437 |

**Creature trait descriptors: tallness, colours, textures, author, feed**

- What the game does: Each trait classifier turns a creature or asset into feature vectors with a value and a readable description. Tallness measures the bounding box of parts. Region, base and texture classifiers use the swatch colours and textures. The author and feed classifiers read the asset metadata by resource type 0x30bdee3 and add the author and feed items.
- What a mod could do: Read a creature's shape and colour traits, for example to label creatures or to build a matcher. Build custom classifiers for a mod's own asset types.
- Suggested Luau API: `creature.traits(handle) -> {tallness=..., swatches={...}, texture=...}`
- Value / difficulty: high / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Extraction needs the creature object and the weight vector. The exact trait semantics are inferred from the code. Not tested in game.
- Ids and offsets to check in game: Descriptors: 'tall/wide', 'tall/thin', 'thin/wide', 'swatch N', author name, feed items, metadata sets with the 'set:' prefix. Metadata resource type 0x30bdee3. Feature keys are FNV hashes.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Traits::cTallnessClassifier::ExtractTraits | 0x0056a7b0 | 0x0056a780 | equivalent | src/game/SPEditors/TraitClassifier.cpp:1394 |
| SP::Traits::cTallnessClassifier::DescribeTraits | 0x0056ad20 | 0x0056acf0 | exact | src/game/SPEditors/TraitClassifier.cpp:1447 |
| SP::Traits::cRegionColorClassifier::ExtractTraits | 0x0056d080 | 0x0056d050 | exact | src/game/SPEditors/TraitClassifier.cpp:2078 |
| SP::Traits::cBaseColorClassifier::ExtractTraits | 0x0056d650 | 0x0056d620 | exact | src/game/SPEditors/TraitClassifier.cpp:2176 |
| SP::Traits::cTextureClassifier::ExtractTraits | 0x0056da90 | 0x0056da60 | exact | src/game/SPEditors/TraitClassifier.cpp:2262 |
| SP::Traits::cAuthorClassifier::ExtractTraits | 0x0056c570 | 0x0056c540 | exact | src/game/SPEditors/TraitClassifier.cpp:1886 |
| SP::Traits::cFeedClassifier::ExtractTraits | 0x0056cb30 | 0x0056cb00 | exact | src/game/SPEditors/TraitClassifier.cpp:1982 |
| SP::Traits::cAuthorClassifier::DescribeTraits | 0x0056c670 | 0x0056c640 | exact | src/game/SPEditors/TraitClassifier.cpp:1905 |
| SP::Traits::cFeedClassifier::DescribeTraits | 0x0056cc50 | 0x0056cc20 | exact | src/game/SPEditors/TraitClassifier.cpp:2003 |

**Score how similar two creatures or assets are**

- What the game does: cTraitQuery::Compute combines feature vectors with three operators (Op1, Op2, Op3) to give a score. The Creature Match and random asset endpoints in the Pollen URL table are the online side of this.
- What a mod could do: Rank how alike two creatures are, for example to pick a matching creature or to group creatures by look.
- Suggested Luau API: `traits.similarity(creatureA, creatureB) -> number`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The meaning of Op1 to Op3 is not named in the source. Scoring is unverified. Not tested in game.
- Ids and offsets to check in game: Feature vectors of Key12 entries (type and value). Weight vectors used by IntersectWeights.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::Traits::cTraitQuery::Compute | 0x005709b0 | 0x005709b0 | equivalent | src/game/SPEditors/TraitVector.cpp:276 |
| SP::Traits::cTraitQuery::Op1 | 0x00570c40 | 0x00570c40 | exact | src/game/SPEditors/_at_00570000.cpp:184 |
| SP::Traits::cTraitQuery::Op2 | 0x00570e50 | 0x00570e50 | exact | src/game/SPEditors/_at_00570000.cpp:242 |
| SP::Traits::cTraitQuery::Op3 | 0x00571100 | 0x00571100 | exact | src/game/SPEditors/_at_00570000.cpp:294 |
| SP::Traits::cFeatureVector::add | 0x00571790 | 0x00571790 | exact | src/game/SPEditors/TraitVector.cpp:333 |

### Speed, size, hunger and body state

Per-creature numbers that change how a creature moves and looks in the world.

**Speed states, gear speeds and speed modifiers**

- What the game does: SetSpeedState (cff0) stores the speed state and sets the creature's current speed (+0x2a0) to a gear speed from ce80(state,flag), or to the sprint gear plus g_150c900 when sprinting. ce80 gives the base speed from a float table at 0x15d9650 + state*4 (creature mode) or from a per-state lookup in mode 0x1654c10, with a bonus for the sub-object case. d050 finds the lowest gear whose speed reaches a target. C0c630 (locomotion Execute) picks an animation id and was not fully read.
- What a mod could do: Make creatures faster or slower, add temporary speed effects, or read the current gear.
- Suggested Luau API: `game.creature.setSpeedState(c, state); game.creature.addSpeedModifier(c, mult)`
- Value / difficulty: high / medium
- Trust: Verified in code: the review read the cited source. Confirmed SetSpeedState, GetCorrespondingGearSpeed (ce80) and the gear search; AdjustSpeedModifier (00c0d0c0) was not read. Offsets such as +0x2a0 are from the body and may not match headers. Not tested in game.
- Ids and offsets to check in game: Gear speed table in a float array at 0x15d9650, indexed by speed state; sprint bonus g_150c900; multiplier at 0x1471064. Values not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::SetSpeedState | 0x00c0cff0 | 0x00c0d150 | exact | src/game/SPGonzago/SPCreatureBase.cpp:8214 |
| SP::cSPCreatureBase::GetCorrespondingGearSpeed | 0x00c0ce80 | 0x00c0cfe0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:8173 |
| SP::cSPCreatureBase::AdjustSpeedModifier | 0x00c0d0c0 | 0x00c0d220 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:8248 |
| SP::cCreatureLocomotion::Execute | 0x00c0c630 | 0x00c0c790 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:7997 |

**Speed boost and sprint**

- What the game does: Speed boost is a named action with start, update and stop callbacks (AddSpeedBoost, RemoveSpeedBoost, ManageSpeedBoost). Sprint status is updated per tick and can be set on or off.
- What a mod could do: Start or stop a speed boost on a creature, or check whether it is sprinting.
- Suggested Luau API: `game.creature.speedBoost(c, seconds, mult); game.creature.isSprinting(c)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Boost magnitude and duration are not in this batch. Source is a match slice, so readability is lower. Needs testing in game.
- Ids and offsets to check in game: Action name strings SpeedBoost and DisableAnimationOverlay in the action table.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::AddSpeedBoost | 0x00c10fc0 | 0x00c11120 | exact | match/slices/s00c104d0/s00c104d0.cpp |
| SP::RemoveSpeedBoost | 0x00c11030 | 0x00c11190 | exact | match/slices/s00c104d0/s00c104d0.cpp |
| SP::ManageSpeedBoost | 0x00c11090 | 0x00c111f0 | exact | match/slices/s00c104d0/s00c104d0.cpp |
| SP::cSPCreatureBase::UpdateSprintStatus | 0x00c1aad0 | 0x00c1ac30 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp |
| SP::cSPCreatureBase::SetSprinting | 0x00c1ad10 | 0x00c1ae70 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp |

**Creature state: speed, adult and body flags**

- What the game does: Small setters on cAnimatingCreature write fields on its AnimBody: a speed state, an adult flag and two body bytes. SetModelGroup toggles bit index (below 0x40) on the render instance and every child part, which shows or hides a model group.
- What a mod could do: Switch a creature to adult or juvenile look, toggle a model group (for example a costume or accessory part), or set the speed state the anim system uses to choose locomotion.
- Suggested Luau API: `creature.setAdult(true); creature.setModelGroup(i, false); creature.setSpeedState(n)`
- Value / difficulty: high / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The meaning of speed-state values and of the two unnamed bytes is not traced. Not tried in game.
- Ids and offsets to check in game: AnimBody fields at +0x1684 (speed state), +0x168d (byte), +0x2d4 (adult), +0x2d5 (byte). Model group bits in the render instance bit array (0x40 groups).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAnimatingCreature::SetSpeedState | 0x00a04ad0 | 0x00a04a10 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5399 |
| SP::cAnimatingCreature::SetIsAdult | 0x00a04ca0 | 0x00a04be0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5471 |
| SP::cAnimatingCreature::SetModelGroup | 0x00a04bb0 | 0x00a04af0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5429 |
| cAnimatingCreature::FUN_00a04ab0 | 0x00a04ab0 | 0x00a049f0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5390 |
| cAnimatingCreature::FUN_00a04cc0 | 0x00a04cc0 | 0x00a04c00 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5478 |

**Creature walking-enable, brain-level and turn-rate setters**

- What the game does: Small accessors on the animating creature set the walking-enabled flag (a forwarder to a body field), the brain level, and the turn rate (an int stored at offset 0x2d0 of a sub-object). The source file names for these two addresses disagree, so the exact field each sets is not settled.
- What a mod could do: Stop a creature from walking, or set how fast it turns, from a script.
- Suggested Luau API: `game.creature(c):setWalking(false)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The name for 00a04c80 is SetBrainLevel in the TSV but the source comment says SetTurnRate, and 00a04a90 is named SetVisible in one comment and SetWalkingEnabled in the TSV. Treat the mapping as unconfirmed. Not tested in game.
- Ids and offsets to check in game: Sub-object pointer at +0x17c, turn-rate int at +0x2d0

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAnimatingCreature::SetWalkingEnabled | 0x00a04a90 | 0x00a049d0 | exact | src/game/SPCreatureAnim/SmallFunctions.cpp:51 |
| SP::cAnimatingCreature::SetBrainLevel | 0x00a04c80 | 0x00a04bc0 | exact | src/game/SPCreatureAnim/SmallFunctions.cpp:56 |

**Creature scale from brain level**

- What the game does: GetCreatureScaleForBrainLevel returns one of seven float globals, indexed by the brain level from 0 to 6 (values below zero treated as 0). Any index above 6 gives a default of one.
- What a mod could do: Read or replace the body size a creature gets at each brain level.
- Suggested Luau API: `ribosome.on('creature.brainScale', fn(level, scale) return scale end)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the review read the cited source. Confirmed: FUN_00c0b440 maps 0..6 to seven float globals (g_150c8e4..g_150c8fc), negatives to 0, and larger values to 1.0. The argument is assumed to be the brain level; this is inferred from the name, not shown. Values unread.
- Ids and offsets to check in game: Globals g_150c8e4 to g_150c8fc (7 values). Default gOne1485720.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetCreatureScaleForBrainLevel | 0x00c0b440 | 0x00c0b5a0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:7482 |

**Creature scale from species size**

- What the game does: CalculateScale(char isInit, float) returns a creature's scale. For the default species it uses FUN_00d2e800; otherwise, if the e84 object's field +0x33c is positive, it divides it by the length of the species bounding-box extents. When SubB770() or the argument is set, it also multiplies by a random range (unless flag bit 9 of mFlags0b58 is set), by the herd's scale (herd +0x150) and by a constant if flag bit 0 is set. It then adjusts for the avatar's own species.
- What a mod could do: Change how big a creature renders or simulates, based on its species or a size factor.
- Suggested Luau API: `ribosome.on('creature.scale', fn(creature, scale))`
- Value / difficulty: high / medium
- Trust: Verified in code: the review read the cited source. Confirmed against the body. The e84 object offset (0x33c) and herd offset (0x150) are read straight from the function, so they are consistent with it. Constants gF_15d992c, gF_15d9930, gF_150c8d0 are unnamed. Marked complete-not-exact. Not tested in game.
- Ids and offsets to check in game: species extents aabb_extents (x, y, z); field 0x33c on e84; default species check FUN_00c0c2d0

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CreatureBase::CalculateScale | 0x00c049f0 | 0x00c04b50 | complete-not-exact | src/game/SPGonzago/_at_00c00000.cpp:583 |

**Creature brain level get and set**

- What the game does: GetCurrentBrainLevel and SetCurrentBrainLevel read and write the creature's brain level integer.
- What a mod could do: Read or set a creature's brain level for mods that change AI capability.
- Suggested Luau API: `game.creature(c).brainLevel(); game.creature(c).setBrainLevel(n)`
- Value / difficulty: low / easy
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Level meanings are not documented here.
- Ids and offsets to check in game: brain level integer field on CreatureBase

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CreatureBase::GetCurrentBrainLevel | 0x00c02900 | 0x00c02a60 | exact | match/slices/s00c02600/s00c02600.cpp |
| CreatureBase::SetCurrentBrainLevel | 0x00c02950 | 0x00c02ab0 | exact | match/slices/s00c02600/s00c02600.cpp |

**Stealth status and visibility fade**

- What the game does: UpdateStealthStatus fades a visibility value toward a target over time, 0.2 when stealthed and 1.0 when not. It calls ApplyWave for a wave-based effect and turns stealth off when the stored value reaches zero. SetStealthed sets the flag.
- What a mod could do: Make creatures stealthed or visible, read their visibility, or react when stealth changes.
- Suggested Luau API: `game.creature.setStealth(c, bool); game.creature.visibility(c)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the review read the cited source. Confirmed: FUN_00c1cdd0 fades mf_b7c toward 0.2 (stealthed) or 1.0 with a 0.3^dt weight, snaps above 0.95, and when stealthed applies ApplyWave with a per-ability value and unstealths at zero. The 'fade rate 0.3 per second' is a power base. Field names inferred from offsets.
- Ids and offsets to check in game: Fields mf_b7c (fade value), mb_bb1 (stealthed), mf_e58, mb_b5e, mdw_b58 bit 0x800. Fade rate 0.3 per second as a power.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::UpdateStealthStatus | 0x00c1cdd0 | 0x00c1cf30 | exact | src/game/SPGonzago/SPCreatureBase.cpp:13921 |
| SP::cSPCreatureBase::SetStealthed | 0x00c1aed0 | 0x00c1b030 | exact | match/slices/s00c1aad0/s00c1aad0.cpp |
| SP::cSPCreatureBase::Hide | 0x00c0f280 | 0x00c0f3e0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:9228 |

**Hunger value, motive state, hunger healing and fight/flee thresholds**

- What the game does: ClampHunger stores a hunger value clamped between two globals (field m_bBC). UpdateHunger (00c0d440) advances hunger by a rate field (m_bB8) times dt unless the creature is in mode 0x1654c10, has flag bit 8 or its sub-object says so. A threshold test returns true when hunger is below g_1687a0c or health percent is below it. CheckTargetC/D ask the behaviour selector (table at +0xb28) and return true for answers 2 or 5 (fight) and 1 (flee). UpdateHunger_00c02cb0 heals the creature over time (unless a game-mode or creature-state early exit), by max HP times a constant, and UpdateMotiveState sets one of five motive states (1 to 5) from hunger, HP ratio and a flag, setting a dirty bit (mFieldB61) when it changes.
- What a mod could do: Make creatures hungrier or less hungry, change when they fight or flee, or read their hunger.
- Suggested Luau API: `game.creature.getHunger(c); game.creature.setHunger(c, v); ribosome.on('creature.shouldFight', fn(c, target, result) return result end)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the review read the cited source. Merged the hunger-healing/motive-state finding into this one. Confirmed the bodies. Offsets (0xbb8, 0xbbc, 0xb90, 0xb28) come from the function bodies of different classes (CCB vs CreatureBase headers), so treat the field layouts as unreliable. Constants are unnamed; state meanings inferred. Not tested in game.
- Ids and offsets to check in game: Hunger field m_bBC. Clamp bounds globals g_1687a04 and g_1687a00. Threshold global g_1687a0c. Decision table at base +0xb28, return codes 1, 2, 5.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::SetHunger | 0x00c0b9d0 | 0x00c0bb30 | exact | src/game/SPGonzago/SPCreatureBase.cpp:7682 |
| CCB_s00c0_ce80::UpdateHunger | 0x00c0d440 | 0x00c0d5a0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:8403 |
| hunger threshold test | 0x00c0ba30 | 0x00c0bb90 | exact | src/game/SPGonzago/SPCreatureBase.cpp:7695 |
| SP::cSPCreatureBase::ShouldFight | 0x00c0b860 | 0x00c0b9c0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:7611 |
| SP::cSPCreatureBase::ShouldFlee | 0x00c0b8a0 | 0x00c0ba00 | exact | src/game/SPGonzago/SPCreatureBase.cpp:7624 |
| CreatureBase::UpdateHunger | 0x00c02cb0 | 0x00c02e10 | exact | match/slices/s00c02600/s00c02600.cpp |
| CreatureBase::UpdateMotiveState | 0x00c02df0 | 0x00c02f50 | exact | match/slices/s00c02600/s00c02600.cpp |

**Steering update reads direction and velocity**

- What the game does: Steering::Update, once per step for a steering state, calls the object's per-frame hooks, reads its velocity and steer direction, normalizes the steer direction (or falls back to the object's facing direction scaled by a constant when the steer vector is too short), and reads its position. Results go on to the steering state.
- What a mod could do: Read a creature's intended steer direction and speed, or override steering for a scripted walk.
- Suggested Luau API: `ribosome.creature.steerDirection(creature)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Only the start of the function was read; the rest was not checked. Marked complete-not-exact in the list. Not tried in the game.
- Ids and offsets to check in game: steer direction, velocity, facing direction, position; constant at 0x0137e8e0 used as a per-frame argument

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Steering::Update | 0x00b48110 | 0x00b48210 | complete-not-exact | src/game/SPGonzago/_at_00b40000.cpp:4672 |

**Aim object turns toward a target direction**

- What the game does: Fn_00b46df0 gets a target direction from the aim object, reads the target orientation, computes the dot product with the desired direction and clamps it to 0..1 to get a blend factor for turning.
- What a mod could do: Tune how fast a creature or turret turns to aim, or set a custom aim direction.
- Suggested Luau API: `ribosome.creature.aimBlend(creature)`
- Value / difficulty: low / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Only the first half of the function was read. Not tried in the game.
- Ids and offsets to check in game: aim object; constant gAimConst

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Fn_00b46df0 (aim blend) | 0x00b46df0 | 0x00b46ef0 | equivalent | src/game/SPGonzago/_at_00b40000.cpp:4230 |

**Creature combatant slot table**

- What the game does: A creature keeps a slot table of combatants with functions to count valid slots, find a free or valid slot, find by combatant or by key, and read the combatant at an index. GetStrengthRating returns the creature's strength rating.
- What a mod could do: List the creature's current combatants, or read its strength rating.
- Suggested Luau API: `game.creature.strength(c); game.creature.combatants(c)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Read-only. Needs testing in game.
- Ids and offsets to check in game: Combatant slots, mStrengthRating field.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Simulator::cCreatureBase::GetStrengthRating | 0x00c0b8d0 | 0x00c0ba30 | exact | src/game/SPGonzago/SPCreatureBase.cpp:7635 |
| Simulator_cCreatureBase::CountValid | 0x00c0f570 | 0x00c0f6d0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:9324 |
| Simulator_cCreatureBase::GetAt | 0x00c0f8a0 | 0x00c0fa00 | exact | src/game/SPGonzago/SPCreatureBase.cpp:9393 |
| Simulator_cCreatureBase::FindByCombatant | 0x00c0f8f0 | 0x00c0fa50 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:9405 |

**Current target and target type queries**

- What the game does: GetTargetAsCreature returns the creature behind the creature's steering target (mpSteeringTarget, queried by id 0xce9f6639); 00c0ee90 is named ApplyCombatTarget in the source and returns the steering target if its type id is 0x18eb45e. SetCreatureTarget(pTarget, flag, intention) stores the combatant target, flag and intention, releases the old one, and in tribe mode adds a relation and plays an attack animation if the target's political id differs.
- What a mod could do: Read what a creature is currently chasing or fighting, and set or check its target.
- Suggested Luau API: `game.creature.target(c); game.creature.setTarget(c, other, intention)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the review read the cited source. Original text mixed up the steering target with the combatant target: the Get functions read mpSteeringTarget, SetCreatureTarget writes mpCombatantTarget. The function name for 00c0ee90 differs between sources. Intention codes undecoded.
- Ids and offsets to check in game: Target flag bool and intention int (nIntention) parameters.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::GetTargetAsCreature | 0x00c0ee70 | 0x00c0efd0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:9147 |
| SP::cSPCreatureBase::GetTargetAsAnimal | 0x00c0ee90 | 0x00c0eff0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:9156 |
| Simulator_cCreatureBase::SetCreatureTarget | 0x00c0ed60 | 0x00c0eec0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:9111 |

**Creature, combatant and vehicle field accessors**

- What the game does: Many one-line getters and setters read or write fixed offsets on creature, combatant and vehicle objects: speed state (+0xf98), age (+0xb34), sprint display (+0xbb0), simulation LOD (+0xeac), citizen gate index (+0xff8), city-civ and tribe membership flags (+0x1010, +0x1014), combatant damage state (+0x34), highlight flag (+0x81), vehicle chase target (+0xb7c), hostiles list (+0xb8c), UI state (+0xc38), idle position (+0xb80) and civ data (+0xd08). Some dev_name labels do not match the body (see caveats).
- What a mod could do: Read a creature's age or speed state; set highlight or damage state from a mod; read a vehicle's hostiles and idle position.
- Suggested Luau API: `creature.age(), creature.isSprinting(), creature:setHighlight(bool)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Read from source only; not tested in game. Offsets belong to this build and differ in the Galactic Adventures build (ga_va column in the TSV). Labels disagree with bodies for some rows: 00c0b970 is labelled SetHungerDelta but its body writes a float at +0xbb8 named SetInteractionTarget; 00c227a0 body is UpdateEntry; 00c9f000 range is an interface cast.
- Ids and offsets to check in game: Field offsets as listed (creature base object layout, build-specific).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCombatant::SetDamageState | 0x00bfc460 | 0x00bfc5a0 | exact | src/game/SPGonzago/SmallFunctions.cpp:2634 |
| SP::cCombatant::SetIsHighlighting | 0x00bfc5e0 | 0x00bfc720 | exact | src/game/SPGonzago/SmallFunctions.cpp:2646 |
| SP::cSPCreatureBase::GetSpeedState | 0x00c0b750 | 0x00c0b8b0 | exact | src/game/SPGonzago/SmallFunctions.cpp:2707 |
| SP::cSPCreatureBase::GetAge | 0x00c0b760 | 0x00c0b8c0 | exact | src/game/SPGonzago/SmallFunctions.cpp:2713 |
| SP::cSPCreatureBase::IsSprinting | 0x00c0c120 | 0x00c0c280 | exact | src/game/SPGonzago/SmallFunctions.cpp:2737 |
| SP::cSPCreatureBase::SetSimulationLOD | 0x00c0c300 | 0x00c0c460 | exact | src/game/SPGonzago/SmallFunctions.cpp:2747 |
| SP::cSPCreatureCitizen::SetGateIndex | 0x00c227a0 | 0x00c22900 | exact | src/game/SPGonzago/SmallFunctions.cpp:2781 |
| SP::cSPCreatureCitizen::IsCityCivMember | 0x00c232b0 | 0x00c23410 | exact | src/game/SPGonzago/SmallFunctions.cpp:2817 |
| SP::cSPCreatureCitizen::IsTribeMember | 0x00c232c0 | 0x00c23420 | exact | src/game/SPGonzago/SmallFunctions.cpp:2823 |
| SP::cVehicle::SetUIState | 0x00c9e870 | 0x00c9ea00 | exact | src/game/SPGonzago/SmallFunctions.cpp:3493 |
| SP::cVehicle::GetIdlePosition | 0x00c9e880 | 0x00c9ea10 | exact | src/game/SPGonzago/SmallFunctions.cpp:3499 |
| SP::cVehicle::GetHostiles | 0x00c9e860 | 0x00c9e9f0 | exact | src/game/SPGonzago/SmallFunctions.cpp:3486 |
| SP::cVehicle::SetChaseTarget | 0x00dc4d00 | 0x00dc4c90 | exact | src/game/SPGonzago/SmallFunctions.cpp:3882 |

**Read orientation, idle and blend state**

- What the game does: Predicates classify an animation id: is it an orient start, orient stop, orient idle, rest idle or move idle animation. IsBlendingOut and IsPlayingInfinite report blend and loop state. GetCurrentAnimation returns the current anim index, time and value. GetGoalTimes returns time and value for a goal handle, and a float getter returns a time-like value for an id.
- What a mod could do: Know whether a creature is moving, idle or blending, and read its current animation for UI or logic.
- Suggested Luau API: `creature.isMoving(); creature.currentAnim() -> id, time, value`
- Value / difficulty: high / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The id-to-category mapping depends on anim list data. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAnimatingCreature::IsOrientStartAnim | 0x00a02710 | 0x00a02650 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4623 |
| SP::cAnimatingCreature::IsOrientStopAnim | 0x00a02740 | 0x00a02680 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4631 |
| SP::cAnimatingCreature::IsOrientIdleAnim | 0x00a027a0 | 0x00a026e0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4641 |
| SP::cAnimatingCreature::IsRestIdleAnim | 0x00a02800 | 0x00a02740 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4653 |
| SP::cAnimatingCreature::IsMoveIdleAnim | 0x00a02840 | 0x00a02780 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4663 |
| SP::cAnimatingCreature::IsBlendingOut | 0x00a04940 | 0x00a04880 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5340 |
| SP::cAnimatingCreature::IsPlayingInfinite | 0x00a04990 | 0x00a048d0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5354 |
| cAnimatingCreature::FUN_00a049f0 | 0x00a049f0 | 0x00a04930 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5367 |
| cAnimatingCreature::GetCurrentAnimation | 0x00a05150 | 0x00a05090 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5546 |
| cAnimatingCreature::GetGoalTimes | 0x00a051c0 | 0x00a05100 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5559 |

**Show, hide, hibernate and reset**

- What the game does: Hide and Show toggle a creature's visibility. Hibernate puts a creature into a low-activity state. ResetCreature and Shutdown reset and tear down the creature.
- What a mod could do: Hide or show creatures, hibernate distant creatures to save time, or reset a creature.
- Suggested Luau API: `game.creature.hide(c); game.creature.show(c); game.creature.hibernate(c)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Hibernate conditions are not read. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::Hide | 0x00c0f280 | 0x00c0f3e0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:9228 |
| SP::cSPCreatureBase::Show | 0x00c0f2b0 | 0x00c0f410 | exact | src/game/SPGonzago/SPCreatureBase.cpp:9238 |
| SP::cSPCreatureBase::Hibernate | 0x00c1fe80 | 0x00c1ffe0 | exact | match/slices/s00c1fe80/s00c1fe80.cpp |
| SP::cSPCreatureBase::ResetCreature | 0x00c1c9f0 | 0x00c1cb50 | complete-not-exact | src/game/SPGonzago/SPCreatureBase.cpp:13802 |
| SP::cSPCreatureBase::Shutdown | 0x00c1c8e0 | 0x00c1ca40 | exact | src/game/SPGonzago/SPCreatureBase.cpp:13739 |

**Swap a creature's model and retarget its body**

- What the game does: SetAttachments assigns a new model to the instance and to every part instance. SetTargetRoot and SetTargetAsCreatureBody set the target creature or body that another creature is attached to, and keep reference counts straight.
- What a mod could do: Replace a creature's model at runtime, or attach one creature to another's body, for example a rider or a carried object.
- Suggested Luau API: `creature.setModel(model); creature.attachTo(otherCreature, bodyIndex)`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Refcount ownership rules were read but not verified in game. Not tried in game.
- Ids and offsets to check in game: Fields +0x154, +0x158, +0x15c (target pointer), +0x160 (value), +0x198 (refcount).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAnimatingCreature::SetAttachments | 0x00a04af0 | 0x00a04a30 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5408 |
| anim_creature::SetTargetRoot | 0x00a06250 | 0x00a06190 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6197 |
| SP::cAnimatingCreature::SetTargetAsCreatureBody | 0x00a062a0 | 0x00a061e0 | exact | src/game/SPCreatureAnim/_at_00a062a0.cpp:7 |

**Jump landing and swim start hooks**

- What the game does: OnJumpLand reads the current animation GUID, checks two animation tables, and if the creature is moving downward, issues a locomotion request. OnStartSwimming is the counterpart for entering water.
- What a mod could do: React to a creature landing or starting to swim, for sound, effects or scripted behaviour.
- Suggested Luau API: `ribosome.on('creature.land', fn(c)); ribosome.on('creature.swim', fn(c))`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Animation GUID tables not read here.
- Ids and offsets to check in game: animation GUID checks FUN_00c0be70 and FUN_00c0bea0; locomotion via vtable

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CreatureBase::OnJumpLand | 0x00c04b50 | 0x00c04cb0 | equivalent | src/game/SPGonzago/_at_00c00000.cpp:619 |
| CreatureBase::OnStartSwimming | 0x00c04c90 | 0x00c04df0 | equivalent | src/game/SPGonzago/_at_00c00000.cpp:648 |

**Creature path completion (patrol or path finished)**

- What the game does: cSPCreatureBase::OnPathCompleted runs when a creature finishes a path. It checks the path state (5 means finished) and the count of path entries, then swaps the two progress windows (0x7c79820 and 0x7c796d0). When the creature has tagged data it reads the progress tag and computes the progress values from the path count.
- What a mod could do: React when a patrol or scripted path ends, or show progress on a creature path.
- Suggested Luau API: `ribosome.on('creature.pathCompleted', fn)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Complete but not byte-exact. The meaning of state 5 is from the flag name only.
- Ids and offsets to check in game: mpInfo->mState90 == 5 means finished; window ids 0x7c79820, 0x7c796d0; tag hash 0xcf837237 (type 9 tag)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPCreatureBase::OnPathCompleted | 0x00f15890 | 0x00f15770 | complete-not-exact | src/game/SPGonzago/_at_00f10000.cpp:5099 |

### Creature AI: behaviour tree and decisions

Animals and citizens run a behaviour tree whose states are plain Activate, Tick and Deactivate functions, with utility Decide functions scoring candidates. Most of these are hard to hook cleanly, because the tree runner calls them through function pointers; the property-driven knobs are the cheaper ones.

**Animal behavior state functions (Activate/Tick/Deactivate per state; attack, alert, startle)**

- What the game does: Each animal and citizen creature runs a behavior tree. Its states are plain functions named Activate, Tick and Deactivate, for example ALERT, ATTACK, DRINK, LOUNGE, JOIN_POSSE, CLAIM_NEST, STUN, LOCATING_CALL, GROWL_TIMER and EAT_BUNDLE. Each state reads the creature's stimuli and memory block and sets or clears animations, movement and flags. ATTACK_Tick runs the attack. MOVE_WITHIN_RANGE closes distance to a target. ALERT_Tick and ALERT_Activate run the alert state. STARTLED_RESPONSE_Activate starts a startle response. DIG_UP_OBJECT ticks digging up an object.
- What a mod could do: Log or react to state entry and exit for a chosen creature type; change how a state starts (for example, a longer alert or a different greeting); build a list of states for debugging or a state viewer. Change how far an animal closes to attack; add a startle to a custom event; change the alert length.
- Suggested Luau API: `ribosome.on('creature.state', fn(creature, stateName, phase)) for entry and exit; creature.state() to read the current state`
- Value / difficulty: medium / hard
- Trust: Verified in code: the review read the cited source. Read from source only; not tested in game. Some states are only partially traced; dev_name labels for a few rows (for example PICK_UP_OBJECT_Tick at 00d7eab0) are partial. Hooking a state requires the behavior tree runner to call through the hook, which is not verified. Attack damage is handled elsewhere (combat hit events exist in Ribosome already); this batch does not show the damage call.
- Ids and offsets to check in game: Activate, Tick and Deactivate triplets per state; state names in the dev_name column. Range values from the reach helper FUN_00d38a30 with tag values.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::ATTACK_Tick | 0x00d7ff20 | 0x00d7fea0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:9887 |
| SP::ALERT_Tick | 0x00d81340 | 0x00d812c0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:10254 |
| SP::ALERT_Activate | 0x00d888b0 | 0x00d88820 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:12835 |
| SP::DRINK_Activate | 0x00d81940 | 0x00d818c0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:10409 |
| SP::DRINK_Tick | 0x00d81b60 | 0x00d81ae0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:10451 |
| SP::LOUNGE_Activate | 0x00d8db70 | 0x00d8dae0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14805 |
| SP::LOUNGE_Tick | 0x00d8dcc0 | 0x00d8dc30 | complete-not-exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14841 |
| SP::JOIN_POSSE_Activate | 0x00d889b0 | 0x00d88920 | complete-not-exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:12877 |
| SP::STUN_Activate | 0x00d8a550 | 0x00d8a4c0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:13503 |
| SP::LOCATING_CALL_Activate | 0x00d8f7a0 | 0x00d8f710 | complete-not-exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:15484 |
| SP::GROWL_TIMER_Activate | 0x00d8fdf0 | 0x00d8fd60 | complete-not-exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:15602 |
| SP::EAT_BUNDLE_Tick | 0x00d9c9c0 | 0x00d9c920 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:15729 |
| SP::MOVE_WITHIN_RANGE_Tick | 0x00d80a50 | 0x00d809d0 | complete-not-exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:10077 |
| SP::STARTLED_RESPONSE_Activate | 0x00d8d5b0 | 0x00d8d520 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14656 |
| SP::DIG_UP_OBJECT_Tick | 0x00d86a30 | 0x00d869b0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:12049 |
| SP::DIG_UP_OBJECT_Deactivate | 0x00d86940 | 0x00d868c0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:12011 |

**Utility Decide functions score each candidate behavior**

- What the game does: Decide functions return a float from 0 to 1 and, when they pick a target, call Answer with the stimulus and target. Examples: HUNT (prey within reach), CAN_EAT_FRUIT, MOTIVE_FAILURE_HEALTH_SHOULD_FLEE, NEARBY_ANIMAL_GREAT_THREAT, SEE_CARNIVORE, SEE_ANIMAL_FIGHT, NEARBY_ENEMY_EGG, ALLY_IN_NEED_FIGHT, LOUNGE_VIGNETTE, HOLDING_CREATURE and WAIT_FOR_CARCASS. Reach values come from a tagged range helper (FUN_00d38a30 with tags 3 and 5, not named).
- What a mod could do: Make a species more or less likely to hunt, flee or fight by changing the returned score; add a score for a custom trigger; log which decision won.
- Suggested Luau API: `ribosome.hook('creature.decide.HUNT', fn(self, default) return score end)`
- Value / difficulty: medium / hard
- Trust: Verified in code: the review read the cited source. Read from source only; not tested in game. Return value conventions beyond 0 and 1 are not traced. Several rows are complete-not-exact or equivalent rather than byte-exact.
- Ids and offsets to check in game: Score is a float 0..1. Answer(stim, out, target) is the success path. Reach tags 3 and 5 are passed to FUN_00d38a30 (unnamed).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::HUNT_Decide | 0x00d8c3e0 | 0x00d8c350 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14198 |
| SP::CAN_EAT_FRUIT_Decide | 0x00d8bd30 | 0x00d8bca0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14070 |
| SP::MOTIVE_FAILURE_HEALTH_SHOULD_FLEE_Decide | 0x00d8bb70 | 0x00d8bae0 | complete-not-exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14016 |
| SP::NEARBY_ANIMAL_GREAT_THREAT_Decide | 0x00d8c850 | 0x00d8c7c0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14274 |
| SP::SEE_CARNIVORE_Decide | 0x00d8cab0 | 0x00d8ca20 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14332 |
| SP::SEE_ANIMAL_FIGHT_Decide | 0x00d8cde0 | 0x00d8cd50 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14429 |
| SP::NEARBY_ENEMY_EGG_Decide | 0x00d8cf80 | 0x00d8cef0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14475 |
| SP::ALLY_IN_NEED_FIGHT_Decide | 0x00d8f250 | 0x00d8f1c0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:15298 |
| SP::LOUNGE_VIGNETTE_Decide | 0x00d8f560 | 0x00d8f4d0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:15419 |
| SP::HOLDING_CREATURE_Decide | 0x00d7da70 | 0x00d7d9f0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:9316 |
| SP::WAIT_FOR_CARCASS_Decide | 0x00d7e090 | 0x00d7e010 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:9463 |

**Social behaviours: propose, respond, band, social meter**

- What the game does: SocialValues tracks a social progress meter with two sides (left and right). Update reads the animation progress of the two creatures and moves the widget value toward the target, unless the widget is busy, a timer is running, the meter has failed, or it is draining. StartFillRight sets a fill rate for the right side, and Drain and SetDrainDelay control the decay. AnyActive reports whether any side is in progress. Social behaviors are state machines (propose, respond, band react, band play, band group). Propose targets a creature, moves to it, runs an animation, and on success calls RewardPlayer, which adds the player's social progress and sets a goal. Respond moves to the target and computes the group's contribution. Band behaviors group nearby creatures into a band (FindSocialBandGroup, FindPrimaryAgentForSocialBandGroup) and have them react or play together. The band data is stored in a resizable pool of social bands.
- What a mod could do: Change how fast social interactions fill or drain, read the social meter for a mod's own UI, or make a social interaction fail or succeed based on a custom rule. Start a social interaction from a script, make a band of creatures react to an event, or reward the player on a custom social success.
- Suggested Luau API: `game.social.meter(a, b) -> left, right; game.social.setFillRate(rate)`
- Value / difficulty: medium / hard
- Trust: Verified in code: the review read the cited source. Drain is grouped under cCreatureDisplayStrategy in the TSV, but the code sits in the social behavior file. Read from decompiled code only; not tested in game. Behavior-tree states are partly stubbed in the decompile, and the goal/event IDs are hashes whose names are not recovered.
- Ids and offsets to check in game: widget values index 0 and 1; animation progress query on the creature; drain delay flag mbDrain; timer flag mbTimerRunning; failure flag mbFailed event/goal IDs passed to GetOrderManager()->CreateNode, e.g. node name 'Social' (SPCreatureBehaviorTrees.cpp:5007); RewardPlayer sets a player flag and adds progress through the terrain sphere; a goal resolve by group (offset 0xb28)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSocialProgressValues::Update | 0x00d9ba60 | 0x00d9b9c0 | partial | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:2418 |
| SocialValues::AnyActive | 0x00d9b010 | 0x00d9af70 | exact | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:2232 |
| SocialValues::SetDrainDelay | 0x00d9b040 | 0x00d9afa0 | exact | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:2238 |
| SocialValues::StartFillRight | 0x00d9b090 | 0x00d9aff0 | exact | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:2246 |
| cCreatureDisplayStrategy::Drain | 0x00d9b110 | 0x00d9b070 | exact | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:2254 |
| SP::SOCIAL_PROPOSE_Activate | 0x00da4400 | 0x00da4360 | equivalent | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:4197 |
| SP::SOCIAL_PROPOSE_Tick | 0x00da49f0 | 0x00da4950 | equivalent | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:4389 |
| SP::SOCIAL_PROPOSE_memory_block::RewardPlayer | 0x00d9bc70 | 0x00d9bbd0 | equivalent | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:2464 |
| SP::SOCIAL_PROPOSE_Deactivate | 0x00d9f7e0 | 0x00d9f740 | exact | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:3178 |
| SP::SOCIAL_RESPOND_Tick | 0x00d9c1a0 | 0x00d9c100 | equivalent | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:2620 |
| SP::SOCIAL_RESPOND_memory_block::MoveToTarget | 0x00d9bee0 | 0x00d9be40 | equivalent | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:2535 |
| SP::SOCIAL_RESPOND_memory_block::CalculateGroupContribution | 0x00d9c020 | 0x00d9bf80 | exact | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:2575 |
| SP::FindSocialBandGroup | 0x00d9f0a0 | 0x00d9f000 | partial | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:2987 |
| SP::FindPrimaryAgentForSocialBandGroup | 0x00d9f130 | 0x00d9f090 | exact | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:3003 |
| SP::SOCIAL_BAND_REACT_Tick | 0x00d9f2c0 | 0x00d9f220 | partial | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:3074 |
| SP::SOCIAL_BAND_REACT_Activate | 0x00da1c10 | 0x00da1b70 | exact | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:3761 |
| SP::SOCIAL_BAND_PLAY_Tick | 0x00da2360 | 0x00da22c0 | equivalent | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:3946 |
| SP::SOCIAL_BAND_GROUP_Activate | 0x00da5a40 | 0x00da59a0 | exact | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:4975 |
| SP::cSocialBand::cSocialBand | 0x00da4f00 | 0x00da4e60 | exact | src/game/SPGonzago/SPCreatureBehaviorTrees.cpp:4561 |

**Home owner checks and placement behind the owner**

- What the game does: FUN_00d61d90 returns 1 if the creature's home owner exists. FUN_00d61e00 returns 1 if the owner is in a state with ID 0x02d852e6. FUN_00d61e40 places a creature a set distance behind its owner's direction, projected onto the surface.
- What a mod could do: Read home-owner relations, or place followers behind a leader.
- Suggested Luau API: `ribosome.creature.homeOwner(c)`
- Value / difficulty: low / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Field meaning from names. Not tested in game.
- Ids and offsets to check in game: State ID 0x02d852e6; footprint factor g_f13f08e4.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00d61d90 (owner exists) | 0x00d61d90 | 0x00d61d40 | exact | src/game/SPGonzago/_at_00d60000.cpp:359 |
| FUN_00d61e40 (place behind owner) | 0x00d61e40 | 0x00d61df0 | equivalent | src/game/SPGonzago/_at_00d60000.cpp:384 |

**Creature fight, personal space and stranger behavior decisions**

- What the game does: PLAY_FIGHT_Decide chooses a fight/play action when the species has a flag set and a threshold check passes, then reads the neighbor list. PERSONAL_SPACE_Decide and PLAYER_PERSONAL_SPACE_Decide decide when a creature keeps distance. SEE_STRANGER_PICK_UP_Decide decides pick-up of a stranger. PATROL_TOOFAR_Decide always returns false (a stub).
- What a mod could do: Override the fight or personal-space decision per species, or switch a creature's pick-up behavior.
- Suggested Luau API: `ribosome.behavior.override('PLAY_FIGHT', fn(creature)) ; ribosome.behavior.list()`
- Value / difficulty: low / hard
- Trust: Verified in code: the review read the cited source. The two "stubs" are not real game behavior: partial.txt lists 00d6f1c0 and 00d6f430 as placeholder bodies (retail 622 and 349 bytes). PLAY_FIGHT_Decide reads species field mf58c; the species flag meaning is not confirmed.
- Ids and offsets to check in game: Species flag 0x1f; threshold global g_1470f1c; order manager ID 0x53031f1

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::PLAY_FIGHT_Decide | 0x00d6e2e0 | 0x00d6e250 | exact | src/game/SPGonzago/SPCreaturePersonality.cpp:333 |
| SP::PLAY_FIGHT_Activate | 0x00d6dcf0 | 0x00d6dc90 | exact | match/slices/s00d6dc40/s00d6dc40.cpp |
| SP::PLAY_FIGHT_Tick | 0x00d6e3a0 | 0x00d6e310 | equivalent | src/game/SPGonzago/SPCreaturePersonality.cpp:364 |
| SP::PERSONAL_SPACE_Decide | 0x00d6e7c0 | 0x00d6e730 | complete-not-exact | src/game/SPGonzago/SPCreaturePersonality.cpp:475 |
| SP::PERSONAL_SPACE_Tick | 0x00d6e910 | 0x00d6e880 | complete-not-exact | src/game/SPGonzago/SPCreaturePersonality.cpp:529 |
| SP::SEE_STRANGER_PICK_UP_Decide | 0x00d6f1c0 | 0x00d6f130 | equivalent | src/game/SPGonzago/SPCreaturePersonality.cpp:794 |
| SP::PATROL_TOOFAR_Decide | 0x00d6f430 | 0x00d6f3a0 | equivalent | src/game/SPGonzago/SPCreaturePersonality.cpp:802 |

**Behavior task lifecycle and stimulus helpers**

- What the game does: AssignDefaultStimulus fills a stimulus assignment with default offsets and no targets, then applies a stimulus record. QueryStimulus finds an object in a stimulus source by ID. GetAnimalFromStimulus returns a creature from the source only if it is alive, not unavailable and not flagged. WatchMemoryBlock watches a creature memory block. GetExtinguishAnchor returns the creature to extinguish (fire-style target) when the creature is damaged enough and not already dead. FinishBehaviorTask, StartFindTargetBehavior and CancelBehaviorTask are the three entry points for the creature behaviour task lifecycle. They take the creature and the task record, and start, finish or cancel a find-target task.
- What a mod could do: Make a creature choose a target from a custom stimulus; query a stimulus for a creature by ID; check if a creature is a valid animal target. Hook the start, finish and cancel points to log or change creature behaviour. Good hook points for a creature AI mod.
- Suggested Luau API: `ribosome.on('creature.stimulus', fn); game.creature.queryStimulus(handle, id)`
- Value / difficulty: low / medium
- Trust: Verified in code: the review read the cited source. The threshold meaning is inferred. Stimulus IDs are hashes. Not tested in game. Only the signatures and control flow are read; the task record fields are not decoded.
- Ids and offsets to check in game: Animal lookup ID 0xd0036e08; creature flags at +0x58 (bit 4) and +0x135; damage state 2; minimum distance-ish threshold 0.0000152587890625 (2^-16).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| AssignDefaultStimulus | 0x00d99830 | 0x00d99790 | exact | src/game/SPGonzago/SPCommonBehaviorTreeUtil.cpp:320 |
| QueryStimulus | 0x00d998d0 | 0x00d99830 | exact | src/game/SPGonzago/SPCommonBehaviorTreeUtil.cpp:340 |
| GetExtinguishAnchor | 0x00d998f0 | 0x00d99850 | exact | src/game/SPGonzago/SPCommonBehaviorTreeUtil.cpp:351 |
| SP::GetAnimalFromStimulus | 0x00d99980 | 0x00d998e0 | exact | src/game/SPGonzago/SPCommonBehaviorTreeUtil.cpp:376 |
| SP::WatchMemoryBlock | 0x00d999d0 | 0x00d99930 | exact | src/game/SPGonzago/SPCommonBehaviorTreeUtil.cpp:393 |
| FinishBehaviorTask | 0x00d9e420 | 0x00d9e380 | exact | src/game/SPGonzago/_at_00d90000.cpp:2486 |
| StartFindTargetBehavior | 0x00d9ea30 | 0x00d9e990 | exact | src/game/SPGonzago/_at_00d90000.cpp:2499 |
| CancelBehaviorTask | 0x00d9eb20 | 0x00d9ea80 | exact | src/game/SPGonzago/_at_00d90000.cpp:2532 |

**How animals greet, stalk, call to and offer items to the player avatar**

- What the game does: Several states react to the player's avatar: GREET_AVATAR plays a greeting animation toward the avatar (id 0x5295983c); CALLED_TO_AVATAR, STALK_AVATAR, AVATAR_IDLE, OFFER_ITEM, REACT_TO_AVATAR and FIND_STUFF let animals follow, idle near, hand items to or look for items for the avatar. The avatar comes from the noun manager (GetAvatar).
- What a mod could do: Script an animal to greet, follow or give an item to the player; add a custom reaction when the avatar gets close; log avatar contact.
- Suggested Luau API: `creature.onAvatarNear(fn); creature.greetAvatar(); creature.offerItem(item)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Read from source only; not tested in game. Distances and the trigger for each reaction come from the decide functions, which are only partly traced.
- Ids and offsets to check in game: Avatar lookup through the noun manager; greet animation 0x5295983c; avatar-follow animation 0xb225328f (JOIN_POSSE).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GREET_AVATAR_Activate | 0x00d7c1f0 | 0x00d7c170 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:8505 |
| SP::CALLED_TO_AVATAR_Activate | 0x00d88e50 | 0x00d88dc0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:12959 |
| SP::STALK_AVATAR_Activate | 0x00d850a0 | 0x00d85020 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11325 |
| SP::AVATAR_IDLE_Tick | 0x00d83230 | 0x00d831b0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:10904 |
| SP::OFFER_ITEM_Tick | 0x00d83a60 | 0x00d83bb0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11124 |
| SP::REACT_TO_AVATAR_Deactivate | 0x00d86810 | 0x00d86790 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11973 |
| SP::FIND_STUFF_Tick | 0x00d83370 | 0x00d832f0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:10955 |
| SP::FIND_STUFF_Activate | 0x00d89430 | 0x00d893a0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:13072 |

**Fight behavior: target choice, fight slots, approach and melee distance**

- What the game does: FIGHT_Tick picks a target and moves a creature into an attack position. The approach distance comes from the target's bounds and a 0.98 factor, and melee is allowed when the target's property list says so. The creature waits for a fight slot (GetFightSlots) before attacking. If it cannot get a slot, it moves to a point at a distance taken from a property (default 5.0). Max fight slots come from a global property, and are only raised when the creature has a valid citizen target. TRIBE_FIGHT runs a group version for tribes. CheckForNewTarget picks a new target when the current one is lost.
- What a mod could do: Change how many creatures can attack at once, how close they approach, or who they pick as a target. A mod could also add custom target rules, or count fight events for a custom rule.
- Suggested Luau API: `game.tuning.set('fight.maxSlots', n); ribosome.on('fight.targetChosen', fn)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Slot cap is 31 by default, but the clamp function is not fully read. Read from decompiled code only; not tested in game.
- Ids and offsets to check in game: property 0x816289e0 (max fight slots, global property list); property 0x5753ef17 (float, default 5.0, distance to hold when no slot); property 0xffa5839d (bool, can melee, read from target's property list); mode 3 = special approach; citizen check via type hash 0x4f176642; slot cap default 31 (ClampFightSlotCount)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::FIGHT_Tick | 0x00d65c40 | 0x00d65be0 | equivalent | src/game/SPGonzago/SPCreatureFightBehavior.cpp:1701 |
| SP::`anonymous namespace'::GetFightSlots | 0x00d66370 | 0x00d66310 | exact | src/game/SPGonzago/SPCreatureFightBehavior.cpp:1889 |
| SP::`anonymous namespace'::CheckForNewTarget | 0x00d669c0 | 0x00d66960 | equivalent | src/game/SPGonzago/SPCreatureFightBehavior.cpp:2006 |
| SP::FIGHT_Activate | 0x00d679e0 | 0x00d67980 | equivalent | src/game/SPGonzago/SPCreatureFightBehavior.cpp:2549 |
| SP::FIGHT_memory_block::FindGroup | 0x00d67700 | 0x00d676a0 | equivalent | src/game/SPGonzago/SPCreatureFightBehavior.cpp:2460 |
| SP::TRIBE_FIGHT_Tick | 0x00d697a0 | 0x00d69740 | equivalent | src/game/SPGonzago/SPCreatureFightBehavior.cpp:3115 |
| SP::TRIBE_FIGHT_Activate | 0x00d695a0 | 0x00d69540 | exact | match/slices/s00d695a0/s00d695a0.cpp |
| SP::TRIBE_FIGHT_Deactivate | 0x00d67410 | 0x00d673b0 | exact | src/game/SPGonzago/SPCreatureFightBehavior.cpp:2350 |

**Fruit, bundles and drinking**

- What the game does: EAT_FRUIT_Tick and EAT_BUNDLE_Tick run eating states for fruit and bundles. DRINK_Activate and DRINK_Tick run drinking. CAN_EAT_FRUIT_Decide scores fruit held or near.
- What a mod could do: Add a custom food type that a species eats (a new bundle); change how long a creature drinks.
- Suggested Luau API: `creature.eat(food)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Read from source only; not tested in game.
- Ids and offsets to check in game: Food target type 0x1b (shared with EatFood).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::EAT_FRUIT_Tick | 0x00d87620 | 0x00d87590 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:12537 |
| SP::EAT_BUNDLE_Tick | 0x00d9c9c0 | 0x00d9c920 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:15729 |
| SP::DRINK_Activate | 0x00d81940 | 0x00d818c0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:10409 |
| SP::DRINK_Tick | 0x00d81b60 | 0x00d81ae0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:10451 |

**Evolve speed read from a creature-mode property**

- What the game does: EVOLVE_Activate reads a speed value from the creature mode strategy through a query id 0xc4f054b6. If the value is missing or of an unexpected type it falls back to 60. The result is stored as the evolve speed, and an instant flag from the creature's state byte skips the wait.
- What a mod could do: Speed up or slow down evolution for a test or a mod species without changing game files.
- Suggested Luau API: `game.tuning.set('creature.evolve_speed', v)`
- Value / difficulty: low / easy
- Trust: Verified in code: the review read the cited source. Read from source only; not tested in game. Type handling of the returned variant is only partly traced.
- Ids and offsets to check in game: Query id 0xc4f054b6 (float); default 60; state field m20, m8 set to a fixed animation id 0x37048f6.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::EVOLVE_Activate | 0x00d85f20 | 0x00d85ea0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11718 |
| SP::EVOLVE_Deactivate | 0x00d86130 | 0x00d860b0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11775 |

**Flee and scared behavior timers and freak-out**

- What the game does: FLEE_Activate sets a scared state with fixed timers (5.0, 0.0, 0.0, then 1.1) and a state of 1. A scared-state property (0x82fb1acc, a float) can override the timing value. FreakOut plays a freak-out animation, or a cower animation after interrupting the current one. SCARED_COWER_Tick runs the cower state. FLEE_Tick runs fleeing movement. FUN_00d6aa80 and FUN_00d6aac0 clear the target and hover state when stopping.
- What a mod could do: Make a creature flee or cower from a script, change how long the scare lasts, or pick a different scare animation.
- Suggested Luau API: `game.creature(c).scare(seconds); game.tuning.set('flee.duration', x)`
- Value / difficulty: low / easy
- Trust: Verified in code: the review read the cited source. Animation IDs are hashes. The meaning of timer4 is inferred. Read from decompiled code only; not tested in game.
- Ids and offsets to check in game: scare timers: timer1 = 5.0, timer4 = 1.1; property 0x82fb1acc (float scare duration); animation IDs 0x65e5226 (freak-out), 0xf238f946 (cower), 0x9238f939 (interrupt), 0x2481de5

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::FLEE_Activate | 0x00d6ad60 | 0x00d6ad00 | exact | src/game/SPGonzago/SPCreatureFleeBehavior.cpp:673 |
| SP::FLEE_Tick | 0x00d6b020 | 0x00d6afc0 | equivalent | src/game/SPGonzago/SPCreatureFleeBehavior.cpp:774 |
| SP::FreakOut | 0x00d6aa30 | 0x00d6a9d0 | exact | src/game/SPGonzago/SPCreatureFleeBehavior.cpp:568 |
| SP::PlayScaredAnimation | 0x00d6ab00 | 0x00d6aaa0 | exact | src/game/SPGonzago/SPCreatureFleeBehavior.cpp:605 |
| SP::SCARED_COWER_Tick | 0x00d6abe0 | 0x00d6ab80 | exact | src/game/SPGonzago/SPCreatureFleeBehavior.cpp:638 |
| SP::FUN_00d6aa80 (stop target and hover) | 0x00d6aa80 | 0x00d6aa20 | exact | src/game/SPGonzago/SPCreatureFleeBehavior.cpp:583 |
| SP::FUN_00d6aac0 (stop target and hover, state 1) | 0x00d6aac0 | 0x00d6aa60 | exact | src/game/SPGonzago/SPCreatureFleeBehavior.cpp:594 |

**Eating adds food and can signal a creature event**

- What the game does: EatFood adds an amount to the creature's food value. In a mode other than game mode 0x1654c10 it signals a creature event with id 0xd35dd8c3. When the flag is set it looks for a nearby food target of type 0x1b and checks two property flags on it (0x23705bcc and 0x3d9ae5b3) to decide if the target counts for this food id (0x333b8596 or 0xd33b8593).
- What a mod could do: React to a creature eating (count meals, reward a player for feeding); make a food source count or not count for a given food type.
- Suggested Luau API: `ribosome.on('creature.ate', fn(creature, amount, foodId))`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. The creature-event signal only happens when the creature has flag bit 9 of mFlagsB58 (apparently the avatar/player-controlled), and not in mode 0x1654c10. Two property flag meanings are inferred. Not tested in game.
- Ids and offsets to check in game: Event id 0xd35dd8c3; food target type 0x1b; property ids 0x23705bcc, 0x3d9ae5b3; food ids 0x333b8596, 0xd33b8593.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::EatFood | 0x00d85ad0 | 0x00d85a50 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11583 |

**Forage destination from a per-creature list**

- What the game does: FindForageDestination takes a creature's forage list (12-byte entries, index mnIndex) and turns the entry at that index into a world position through the planet model. It returns false if the list is empty or the index is out of range.
- What a mod could do: Give a creature a specific place to forage (a custom food spot) by writing the forage list.
- Suggested Luau API: `creature.forageList(); creature.setForageTarget(pos)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Read from source only; not tested in game.
- Ids and offsets to check in game: Forage list entries of 12 bytes, index field mnIndex.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::FindForageDestination | 0x00d7cfb0 | 0x00d7cf30 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:8992 |

**Friendly and curious behavior**

- What the game does: CURIOUS_Deactivate finds a nearby creature of a different species through the stimulus, checks the distance and a condition, then sets the stimulus target and clears the curious stimulus. FRIENDLY_Activate, FRIENDLY_Tick and FRIENDLY_Deactivate run friendly approach.
- What a mod could do: Make a species curious about or friendly to another species; read the target a creature picked.
- Suggested Luau API: `creature.onCurious(fn)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Read from source only; not tested in game.
- Ids and offsets to check in game: Stimulus ids 0x800 (curious) and 0x400 (other); species profile compare.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CURIOUS_Deactivate | 0x00d7b060 | 0x00d7afe0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:7889 |
| SP::FRIENDLY_Deactivate | 0x00d7b110 | 0x00d7b090 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:7913 |
| SP::FRIENDLY_Activate | 0x00d8a8c0 | 0x00d8a830 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:13547 |
| SP::FRIENDLY_Tick | 0x00d84c50 | 0x00d84bd0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11157 |

**Held objects, throws and carcass handling**

- What the game does: Creatures can hold objects. AddHeldObject records a held item and AddAlphaFade fades it. PICK_UP_OBJECT and THROW_OBJECT run as ticks. HOLDING_CREATURE and WAIT_FOR_CARCASS are decide states. EPIC_BITE_HELD_CREATURE is an activate state that bites a held creature.
- What a mod could do: Let a mod object be picked up or thrown by animals; script a carcass or a bite sequence; observe what a creature is holding.
- Suggested Luau API: `creature.held() returns a list of held objects; ribosome.on('creature.throw', fn)`
- Value / difficulty: low / hard
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Read from source only; not tested in game. PICK_UP_OBJECT_Tick is only partially traced.
- Ids and offsets to check in game: Held-count and held-slot accessors on the creature; target kind 3 with holder check for fruit.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::AddHeldObject | 0x00d85480 | 0x00d85400 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11429 |
| SP::AddAlphaFade | 0x00d854f0 | 0x00d85470 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11444 |
| SP::PICK_UP_OBJECT_Tick | 0x00d7eab0 | 0x00d7ea30 | partial | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:9754 |
| SP::THROW_OBJECT_Tick | 0x00d7f790 | 0x00d7f710 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:9759 |
| SP::EPIC_BITE_HELD_CREATURE_Activate | 0x00d84d70 | 0x00d84cf0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11197 |
| SP::HOLDING_CREATURE_Decide | 0x00d7da70 | 0x00d7d9f0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:9316 |

**Per-creature loudness accumulator**

- What the game does: Loudness stimuli add to, remove from, or ramp a per-creature loudness value at field +0x1000 of the creature component. UpdateLoudness moves the stimulus value toward a maximum at a rate scaled by frame time and writes the difference back to the creature.
- What a mod could do: Read how loud a creature is for a noise-based alert; add a loud event from a mod (an explosion, a music trigger) that makes nearby animals react.
- Suggested Luau API: `creature.addLoudness(amount); creature.loudness()`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Read from source only; not tested in game. Which behaviors read the loudness value is not traced.
- Ids and offsets to check in game: Creature component field +0x1000 (float); stimulus struct fields mf00, mf04 (rate), mf08 (max), mf0c (current).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::AddLoudness | 0x00d85370 | 0x00d852f0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11387 |
| SP::RemoveLoudness | 0x00d853b0 | 0x00d85330 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11399 |
| SP::UpdateLoudness | 0x00d85400 | 0x00d85380 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:11411 |

**Creature AI tuning and modifier reload**

- What the game does: ReloadModifierTuning reads three float properties from the creature modifiers (ids 0x4247bf2b, 0x703b9a9d, 0x7d10c1b8) with defaults and stores them in global values used by the 'tummy' and reload logic. Other states read the global game clock in milliseconds (g_nGameTime) and a hold time (g_fIdleHold). ReloadTuning reloads the motive tuning, the camera, and the other creature-stage tuning owners, then reloads the gameplay tuning and modifier tuning. LoadCreatureAiTuning picks the loader from a tuning ID that maps to one of four creature tuning groups.
- What a mod could do: Tune the reload and tummy values per run from a mod by changing the modifier properties; read the game clock for a mod timer. Reload creature AI and balance tuning without restarting the stage, after a mod edits tuning.
- Suggested Luau API: `game.tuning.get('creature.reload_a')`
- Value / difficulty: low / easy
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Read from source only; not tested in game. The meaning of each of the three values is only guessed from their names in the comments. Group ID meaning is from the code, not from game data. Not tested in game.
- Ids and offsets to check in game: Property ids 0x4247bf2b, 0x703b9a9d, 0x7d10c1b8 (floats); globals DAT_0169f0f0..0169f0fc; game clock g_nGameTime at 0x01582e24. Tuning ID base 0x01654c01; group IDs 0xf71fa311, 0x02ae0c7e, 0x00000000 with instance 0x7c340397

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::ReloadModifierTuning | 0x00d8b320 | 0x00d8b290 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:13781 |
| SP::cCreatureModeStrategy::ReloadTuning | 0x00d42570 | 0x00d42520 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:7004 |
| SP::cCreatureModeStrategy::LoadCreatureAiTuning | 0x00d414e0 | 0x00d41490 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:6879 |

**Carcass eating and vomit behavior**

- What the game does: EAT_CARCASS_Tick and WAIT_FOR_CARCASS_BABY_Tick drive eating a carcass. A baby waits for a carcass target and assigns itself as an interactor. PUKE_Activate starts the vomit animation with a stimulus handle and, when a flag is set, runs an effect handle.
- What a mod could do: Change how creatures eat carcasses, or react to a vomit event.
- Suggested Luau API: `ribosome.on('creature.vomit', fn(creature))`
- Value / difficulty: low / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Stimulus IDs are from the code. Not tested in game.
- Ids and offsets to check in game: Animation ID 0x931fdcda (puke); effect handle 0xec1190b1; stimulus 0x20000000 and 0x40000

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::EAT_CARCASS_Tick | 0x00d71060 | 0x00d70fd0 | equivalent | src/game/SPGonzago/SPEatCarcass.cpp:670 |
| SP::WAIT_FOR_CARCASS_BABY_Tick | 0x00d70c70 | 0x00d70be0 | equivalent | src/game/SPGonzago/SPEatCarcass.cpp:554 |
| SP::PUKE_Activate | 0x00d70ab0 | 0x00d70a20 | exact | src/game/SPGonzago/SPEatCarcass.cpp:502 |

**Gift order**

- What the game does: FUN_00d9b660 starts a gift behaviour. It plays a stimulus 0x1000, finds a target through FUN_00d994c0, then finds or adds a behaviour order (ID 0x156bb1c6, type 0x18eb4b7, kGiftInField) on the behaviour manager, and activates it. If the target is missing, it fires a stimulus 0x15 and returns false.
- What a mod could do: Detect gift attempts, or trigger a gift order from a mod.
- Suggested Luau API: `ribosome.on('creature.gift', fn)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Order semantics inferred from names and IDs. Not tested in game.
- Ids and offsets to check in game: Order ID 0x156bb1c6; stimulus IDs 0x1000, 0x15; order type 0x18eb4b7.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00d9b660 (gift behaviour) | 0x00d9b660 | 0x00d9b5c0 | exact | src/game/SPGonzago/_at_00d90000.cpp:2051 |
| FUN_00d9b2d0 (gift node match) | 0x00d9b2d0 | 0x00d9b230 | exact | src/game/SPGonzago/_at_00d90000.cpp:1907 |

**Sleep health regeneration**

- What the game does: While the creature is asleep (flag bit 10 cleared on deactivate), SLEEP_Tick repairs its health each tick by the current health times a multiplier times the time step. The multiplier is one of two constants depending on flag bit 8. Sleep ends for juveniles unless the home creature is in the correct behavior tree state. Adults check a layout table.
- What a mod could do: Change how fast creatures heal while sleeping, or change the sleep rules for juveniles.
- Suggested Luau API: `ribosome.creature.setSleepHealRate(rate)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the review read the cited source. Confirmed: SLEEP_Tick heals current health times a constant times dt (so proportional to current, not max, health); constant chosen by flag bit 8 (kA_1687a28 else kA_1687a20); juveniles need the home creature's behaviour tree id 0x2d852f4, adults need a layout lookup. SLEEP_Deactivate clears flag bit 10. Constant values not read. Not tested in game.
- Ids and offsets to check in game: Constants SP::kA_1687a28 and SP::kA_1687a20 (heal rate multipliers); behavior tree state 0x2d852f4 for juveniles; layout lookup ID 2

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::SLEEP_Tick | 0x00d705f0 | 0x00d70560 | equivalent | src/game/SPGonzago/SPCreatureSleep.cpp:225 |
| SP::SLEEP_Deactivate | 0x00d70560 | 0x00d704d0 | exact | src/game/SPGonzago/SPCreatureSleep.cpp:205 |

**Fire, extinguish and building targets by creature type**

- What the game does: ExtinguishTarget returns the creature if it is valid (mB5e clear, mB135 set, not unavailable) unless it casts to type 0x18eb45e and has bit 2 (value 4) of mB58 set. FireTarget returns the creature when its type id is 0x18eb4b7 and it is valid and available. BuildingTarget (00d99500, in another file) was not read.
- What a mod could do: Use these as the stimulus filters for fire or building targets, or add a new type to the same pattern.
- Suggested Luau API: `ribosome.creatureTypes.fire / building`
- Value / difficulty: low / easy
- Trust: Verified in code: the review read the cited source. Original text said Extinguish needs a flag and a cast check; the code shows the cast check is an exclusion. Meaning of the type ids is guessed from function names.
- Ids and offsets to check in game: Creature type IDs 0x018eb45e and 0x018eb4b7; flags mB5e, mB135, mB58 bit 4.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ExtinguishTarget | 0x00d99470 | 0x00d993d0 | exact | src/game/SPGonzago/_at_00d90000.cpp:1333 |
| FireTarget | 0x00d994c0 | 0x00d99420 | exact | src/game/SPGonzago/_at_00d90000.cpp:1344 |
| BuildingTarget | 0x00d99500 | 0x00d99460 | exact | src/game/SPGonzago/_at_00d990a0.cpp:194 |

**Growl targets in range**

- What the game does: Creature_GrowlTargetInRange walks the growl target list, resolves each target by type (0x018c8f0c or 0x01e4daae), and tests whether the creature is inside the target's radius. If so it plays stimulus 0x4000 and sets a scale for the reaction (default 1.25).
- What a mod could do: Detect when creatures growl at a target, or change the growl range.
- Suggested Luau API: `ribosome.on('creature.growl', fn(creature, target))`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Status complete-not-exact. Stimulus semantics inferred. Not tested in game.
- Ids and offsets to check in game: Stimulus 0x4000; target type IDs 0x018c8f0c, 0x01e4daae; default scale 1.25f.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Creature_GrowlTargetInRange | 0x00d90320 | 0x00d90290 | complete-not-exact | src/game/SPGonzago/_at_00d90000.cpp:999 |

**Stimulus description and body-distance helpers**

- What the game does: MakeStimulusDesc, CopyStimulusFlat and AssignStimulus build stimulus descriptors. DistanceBetweenBodies gives the gap between two bodies with radii, optionally clamped. ComputeBodyDistance and RecursiveSurfaceProbe measure distance and find the surface height by bisection, and ProjectToSurface moves a point onto the planet surface.
- What a mod could do: Measure creature distances the same way the AI does, or place a spawned object on the surface.
- Suggested Luau API: `ribosome.geometry.bodyDistance(a, b), ribosome.terrain.projectToSurface(point)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Two of these are partial recoveries. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| MakeStimulusDesc | 0x00d996b0 | 0x00d99610 | exact | src/game/SPGonzago/_at_00d90000.cpp:1413 |
| DistanceBetweenBodies | 0x00d99a60 | 0x00d999c0 | exact | src/game/SPGonzago/_at_00d90000.cpp:1465 |
| ComputeBodyDistance | 0x00d99ac0 | 0x00d99a20 | partial | src/game/SPGonzago/_at_00d90000.cpp:1479 |
| RecursiveSurfaceProbe | 0x00d99cd0 | 0x00d99c30 | partial | src/game/SPGonzago/_at_00d90000.cpp:1508 |
| ProjectToSurface | 0x00d99e20 | 0x00d99d80 | partial | src/game/SPGonzago/_at_00d90000.cpp:1526 |

**Creature message handler for tags 0x18eb45e and 0x18eb4b7**

- What the game does: GameCreature::FUN_00aca360 takes a message object and reads its tag. Tag 0x18eb45e removes the other object's handle from a list held by the creature. Tag 0x18eb4b7 is ignored in tribe mode; otherwise it compares the distance between the creature's position (via a manager at +0xa4 and its child at +0xaf0) and the other object's position, and then acts on that distance.
- What a mod could do: Find out when a creature gets close to another object (for example a tribe member or a building), and react to it.
- Suggested Luau API: `ribosome.on('creature.nearby', fn)`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Tag meanings are guessed from the code shape; the threshold branch was not fully read. Equivalent status. Not tried in game.
- Ids and offsets to check in game: Message tags 0x18eb45e (release handle) and 0x18eb4b7 (distance check). Creature fields +0xa4 (manager), +0xe0 (handle list), other object +0xc0 (position).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| GameCreature::FUN_00aca360 (message handler) | 0x00aca360 | 0x00aca2a0 | equivalent | src/game/SPGonzago/_at_00ac0000.cpp:2130 |

**Creature message value resolution by message id**

- What the game does: GetMessageValue takes a creature and a message context, switches on the creature's message id and computes a lookup key into the message value table: for a property-flag id it returns a default of 0 when the flag is off; for id 0x18c6de8 it maps a property value (0, 1, 2) to one of three hashed keys; for 0x18c88e4 it hashes a name or uses a fixed key; for 0x18eb45e it uses a fixed key only in space mode when bit 9 of a field is set; for 0x3a2511e it hashes a name, or picks a key from the creature type (types 1, 2, 3, 6, 7 map to fixed keys); for 0x629bafe it zeroes the default if the object is missing. It then looks the key up in the table and returns the mapped value, or the default.
- What a mod could do: Change how creature messages resolve (for example give a creature type a different reaction value), or read the value a creature would use for a message.
- Suggested Luau API: `ribosome.creature.messageValue(creature, msgId) (read only)`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The table contents and what each hashed key means are not known from this file alone. Needs the message table to name the reactions. Not tried in the game.
- Ids and offsets to check in game: message ids 0x2a8fb3f, 0x18c8f0c, 0x18c6de8, 0x18c88e4, 0x18eb45e, 0x3a2511e, 0x629bafe, 0x52aa6122; keys 0x28346586, 0x9e3c3dfa, 0x3e9c273b, 0xd8c67022, 0xe1c134a8, 0x67fe5dc7, 0x6b7a9a63, 0x713c33f8, 0x2081b4f5, 0x5d97f762; property names are hashed, not readable

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| GetMessageValue | 0x00b41ee0 | 0x00b41fe0 | equivalent | src/game/SPGonzago/_at_00b40000.cpp:3177 |

**Line of sight and hearing**

- What the game does: CanSee tests whether a target is inside a sight cone. It uses a range check, the creature's sample direction, and a cone angle from a global, overridable by a bonus radius. CanHear is the hearing counterpart.
- What a mod could do: Change how far or wide creatures can see, or make a creature blind or deaf.
- Suggested Luau API: `ribosome.on('creature.canSee', fn(a, target, result) return result end)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Complete but not byte-identical. Needs testing in game.
- Ids and offsets to check in game: Global cone constant gF_150c8b8. Bonus radius field mpBonus->mRadius. Angle factor 0.008726646 (degrees to radians over 2).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::CanSee | 0x00c11480 | 0x00c115e0 | complete-not-exact | src/game/SPGonzago/SPCreatureBase.cpp:10064 |
| SP::cSPCreatureBase::CanHear | 0x00c0d560 | 0x00c0d6c0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:8438 |

**Socialising: whether two creatures may socialise**

- What the game does: SP_CanSocial(self, partner) returns 4 when there is no partner. It asks the species relationship manager to resolve the pair (result 5) and returns 1 if the partner's order has no free slot (2,1). It also returns 1 when the partner has flag mFlagB5e set, 6 for a social goal of 0 with a vcall flag, 5 or 0 depending on a social-data tag check (0x941bd4bf, 0x341bd4be, 0x14fcf96e), otherwise 0.
- What a mod could do: Decide which creature pairs can socialise, or make a creature always or never socialise.
- Suggested Luau API: `ribosome.on('creature.canSocial', fn(a, b, result) return result end)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Confirmed the early returns; the rest is tag-compare logic with unnamed tags. Return code meanings inferred.
- Ids and offsets to check in game: Species relationship manager Resolve(species key, partner, creature). Result code 5. Slot type args (2, 1).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CanSocial | 0x00d1e720 | 0x00d1e720 | exact | src/game/SPGonzago/SPCreatureAbility.cpp:462 |

**Social goal and friendliness from relationship levels**

- What the game does: GetSocialGoal reads the relationship manager's level for the creature's pair. Levels 1, 2 and 3 map to goal values 3, 2 and 1 when the second flag is clear, and anything else gives 0. IsFriendlyTowards uses the same family of checks to say whether one creature is friendly to another.
- What a mod could do: Read whether a creature wants to socialise, fight or avoid a partner, or change its social goal.
- Suggested Luau API: `game.creature.socialGoal(a, b); game.creature.isFriendly(a, b)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the review read the cited source. Confirmed GetSocialGoal (e6a0): relation levels 1,2,3 return 3,2,1 only when a virtual flag (vtable +0xd4) is false; other cases return 0; it needs the species attribute 0x4f176642 and the relationship manager, not just a level. IsFriendlyTowards (e8d0) is a long chain of flag and relationship checks. Goal meanings guessed.
- Ids and offsets to check in game: Relationship manager level (0 to 3). Species key via FUN_00c0bc00 (GetSpeciesKey). Attribute fn 0x4f176642.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::GetSocialGoal | 0x00c0e6a0 | 0x00c0e800 | complete-not-exact | src/game/SPGonzago/SPCreatureBase.cpp:8998 |
| SP::cSPCreatureBase::IsFriendlyTowards | 0x00c0e8d0 | 0x00c0ea30 | complete-not-exact | src/game/SPGonzago/SPCreatureBase.cpp:9021 |

**Creature stimuli: loudness, rage, siren song, mother**

- What the game does: init_169f0f0 registers four stimulus types with a max range: Loudness (add, remove, update callbacks SP::AddLoudness, SP::RemoveLoudness, SP::UpdateLoudness), HeardRagingRoar (held object callback), HeardSirenSong (held object and alpha fade callbacks), and WasMother (no callbacks).
- What a mod could do: Add or tune sensory stimuli, for example make a creature react to a custom sound, or change the range.
- Suggested Luau API: `game.creature.stimulus(name) ; ribosome.on('creature.stimulusHeard', fn)`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Address is not in the batch TSV; taken from the source comment. Not tested in game.
- Ids and offsets to check in game: Stimulus names Loudness, HeardRagingRoar, HeardSirenSong, WasMother; kStimulusMaxRange; callbacks SP::AddLoudness, SP::UpdateLoudness, SP::AddAlphaFade, SP::AddHeldObject

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| init_169f0f0 | 0x013674d0 | 0x013674d0 | exact | src/game/SPGonzago/_at_01360000.cpp:155 |

**Teach-to-baby state and ability target lookup**

- What the game does: AbilityIsBeingTaughtToBaby is true when the drama manager's teaching flag is set and the current agent's first record has the teach tag and the given ability is the one being taught. FUN_00d1e610 returns the current ability target: the avatar in modes 0x1654c01 and 0x1654c10, and the tribe leader in tribe mode (0x1654c02).
- What a mod could do: Know which ability a parent is teaching a baby, or who the current ability target is.
- Suggested Luau API: `game.creature.isBeingTaught(abilityId) ; game.abilityTarget()`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Read-only. Mode names come from the decompile constants. Needs testing in game.
- Ids and offsets to check in game: Drama manager flag +0x6c bit 4. Teach tag 0xb413edc5. Game modes 0x1654c01, 0x1654c02, 0x1654c10.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::AbilityIsBeingTaughtToBaby | 0x00d1e6c0 | 0x00d1e6c0 | exact | src/game/SPGonzago/SPCreatureAbility.cpp:441 |
| current ability target lookup | 0x00d1e610 | 0x00d1e610 | exact | src/game/SPGonzago/SPCreatureAbility.cpp:410 |

### Mating, nests, babies and play

Mating calls, nest claiming, egg laying and baby behaviours.

**Mating, nest claiming and egg laying behaviours**

- What the game does: MATING_CALL_Tick runs a mating call when the creature's value is above zero. MATE_LEAD runs the lead (courting) behavior, and MATE_FOLLOW runs the follow behavior, which steps toward the partner with speed and direction taken from the locomotion. LAY_EGG plays egg-laying animations. IN_HEAT checks whether the creature is in heat (a flag bit in its flags) and whether the avatar is nearby, using a fixed radius (kOffsetBase, 1.0 at start). CLAIM_NEST activates, deactivates and ticks to attach a creature to a nest. CELEBRATE_NEW_NEST plays after a claim. DECORATE_NEST places decorations. GOTO_MY_NEST moves the creature home.
- What a mod could do: Force a creature into heat or a mating call, change how close the avatar must be, or react to an egg being laid. Track which nest a creature has claimed; trigger a celebration or decoration from a mod; send a creature home on a custom condition.
- Suggested Luau API: `game.creature(c).setInHeat(true); ribosome.on('creature.laidEgg', fn)`
- Value / difficulty: medium / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. The egg-laying event is not confirmed as a message. Radius comments say broken-path. Read from decompiled code only; not tested in game. Read from source only; not tested in game.
- Ids and offsets to check in game: animation IDs 0x5e3e754 and 0x5e3e75b (mating call); flags bit 4 (heat); value 0x2c70 (mating drive); kOffsetBase radius 1.0 (0x01582e04) Nest is an object reached through the creature's query; nest owner species via cNest::GetOwnerSpecies (00c6aa30).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::MATING_CALL_Tick | 0x00d6cab0 | 0x00d6ca50 | exact | src/game/SPGonzago/SPCreatureMate.cpp:216 |
| SP::MATE_LEAD_Deactivate | 0x00d6cc30 | 0x00d6cbd0 | exact | src/game/SPGonzago/SPCreatureMate.cpp:262 |
| SP::MATE_FOLLOW_Tick | 0x00d6cd00 | 0x00d6cca0 | exact | src/game/SPGonzago/SPCreatureMate.cpp:298 |
| SP::LAY_EGG_Tick | 0x00d6ce10 | 0x00d6cdb0 | complete-not-exact | src/game/SPGonzago/SPCreatureMate.cpp:353 |
| SP::IN_HEAT_Tick | 0x00d6d1d0 | 0x00d6d170 | equivalent | src/game/SPGonzago/SPCreatureMate.cpp:460 |
| SP::MATE_LEAD_Tick | 0x00d6d5c0 | 0x00d6d560 | equivalent | src/game/SPGonzago/SPCreatureMate.cpp |
| SP::CLAIM_NEST_Activate | 0x00d870b0 | 0x00d87020 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:12301 |
| SP::CLAIM_NEST_Deactivate | 0x00d871a0 | 0x00d87110 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:12344 |
| SP::CLAIM_NEST_Tick | 0x00d8d300 | 0x00d8d270 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14578 |
| SP::CELEBRATE_NEW_NEST_Activate | 0x00d87200 | 0x00d87170 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:12361 |
| SP::DECORATE_NEST_Activate | 0x00d897f0 | 0x00d89760 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:13162 |
| SP::GOTO_MY_NEST_Activate | 0x00d7b7a0 | 0x00d7b720 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:8151 |

**Locating call, nest claim and nest hatch**

- What the game does: SpawnLocatingCallResponse plays the mate-call sound through the audio system's locating events for each slot, once per call. ClaimNearbyNestForAvatar and SetupHatchAtNest handle nest claims and hatching next to the avatar.
- What a mod could do: Hook the mate-call or nest claim to react when the avatar finds a nest or calls for a mate.
- Suggested Luau API: `ribosome.on('creature.mate_call', fn(slot)) ; ribosome.on('nest.claimed', fn(nest))`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. SetupHatchAtNest is partial. Not tested in game.
- Ids and offsets to check in game: Audio: 'vsoc_matecall_2_loop', locating events 0x347536b, 0x3475385, 0x34753a0

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::SpawnLocatingCallResponse | 0x00d38cc0 | 0x00d38cc0 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4642 |
| SP::ClaimNearbyNestForAvatar | 0x00d40cc0 | 0x00d40c70 | complete-not-exact | - |
| SP::SetupHatchAtNest | 0x00d40ff0 | 0x00d40fa0 | partial | - |

**Mate pairing in the drama manager**

- What the game does: MatedWith and ClearMate record and clear the pair of creatures that mated (CheckBabyTeacher is a related check). The drama manager uses these to decide baby-game events.
- What a mod could do: Read the current mate pair, or clear it to start a new pairing.
- Suggested Luau API: `game.creature.mate() ; game.creature.clearMate()`
- Value / difficulty: low / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPDramaManager::MatedWith | 0x00d4b180 | 0x00d4b130 | exact | src/game/SPGonzago/SPDramaManager.cpp:1701 |
| SP::cSPDramaManager::ClearMate | 0x00d4b1d0 | 0x00d4b180 | exact | src/game/SPGonzago/SPDramaManager.cpp:1712 |
| SP::cSPDramaManager::CheckBabyTeacher | 0x00d4b220 | 0x00d4b1d0 | exact | match/slices/s00d4b220/s00d4b220.cpp |

**Baby behaviours: fight, flee, idle, drink, learn abilities**

- What the game does: BABY_FIGHT_Tick runs when a baby has an owner with a live target. It compares health percentages: the baby is strong when its own health is above a threshold, or when it has more health than its target. When it is near the goal it works out an offset from its owner's footprint radius and steps back, scaled by strength. BABY_FLEE_Activate and BABY_FLEE_Tick handle a baby running from danger. BABY_IDLE_Tick handles idle. BABY_DRINK_Tick handles the drink state, which waits for the animation to finish and then sets the locomotion speed from a value. LEARN_ABILITIES_Activate turns the baby towards the creature it is listening to and starts the listening animation.
- What a mod could do: Change when babies join fights, or how strong they count themselves. Change how babies flee, idle, drink or learn, or make a baby learn from a different creature.
- Suggested Luau API: `ribosome.on('baby.fight', fn(baby, owner, strong) return strong end)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Global values are not named. Needs testing in game. Several helpers are only partly read.
- Ids and offsets to check in game: Owner via home info. Health percentage threshold g_f1485544. Footprint scale g_f13f08e4. Baby behaviour state machine (state values 0 to 3, anim field). Learn-ability focus creature.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::BABY_FIGHT_Tick | 0x00d62010 | 0x00d61fc0 | equivalent | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:567 |
| baby fight helper (radius) | 0x00d61dc0 | 0x00d61d70 | exact | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:555 |
| baby fight helper (test) | 0x00d61d10 | 0x00d61cc0 | exact | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:534 |
| SP::BABY_FLEE_Activate | 0x00d624f0 | 0x00d624a0 | equivalent | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:679 |
| SP::BABY_FLEE_Tick | 0x00d626d0 | 0x00d62680 | equivalent | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:782 |
| SP::BABY_IDLE_Tick | 0x00d630c0 | 0x00d63070 | equivalent | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:912 |
| SP::BABY_DRINK_Tick | 0x00d63fd0 | 0x00d63f70 | exact | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:1190 |
| SP::LEARN_ABILITIES_Activate | 0x00d62f60 | 0x00d62f10 | equivalent | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:879 |
| baby flee state helper | 0x00d62d90 | 0x00d62d40 | equivalent | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:839 |
| baby follow helper | 0x00d63560 | 0x00d63510 | equivalent | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:954 |
| baby navigation output helper | 0x00d63c90 | 0x00d63c40 | equivalent | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:1095 |
| baby action args helper | 0x00d63ea0 | 0x00d63e50 | exact | src/game/SPGonzago/SPCreatureBabyBehavior.cpp:1150 |

**Play mode dance moves (creature and baby)**

- What the game does: The dance submode holds six creature dance animation IDs and six baby dance animation IDs, plus six dance event IDs. HandleButton maps six dance button IDs (0x3e830f4 to 0x3e83170) to dance indices 0 to 5. IsDancingAnim checks whether an animation is one of the dance moves, for the creature or for the baby.
- What a mod could do: Add or swap dance moves by replacing the animation IDs in the table, fire a custom event when a dance button is pressed, or detect that the creature is dancing.
- Suggested Luau API: `game.play.dance.setMoves(list) / ribosome.on('play.dance', fn(index, baby))`
- Value / difficulty: low / easy
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. The table is set in Init, so changes must be applied after Init runs. Not tested in game.
- Ids and offsets to check in game: Creature dance anims 0x3fbce75, 0x3fbce97, 0x3fbcea4, 0x3fbceb5, 0x4114b22, 0x4114b5e; baby dance anims 0x44f475b, 0x44f4767, 0x44f476c, 0x44f4771, 0x44f4776, 0x44f477a; event IDs 0xe5025cd9, 0xed65cbf6, 0xe12a2ae7, 0xbd989484, 0x6df196fd, 0x3088ceca; buttons 0x3e830f4 to 0x3e83170 (step 0x7c range)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModeSubModeDance::Init | 0x0063b290 | 0x0063b280 | exact | src/game/SPEditors/SPSubModeDance.cpp:89 |
| SP::cSPPlayModeSubModeDance::HandleButton | 0x0063b330 | 0x0063b320 | equivalent | src/game/SPEditors/SPSubModeDance.cpp:116 |
| SP::cSPPlayModeSubModeDance::IsDancingAnim | 0x0063b570 | 0x0063b560 | exact | src/game/SPEditors/SPSubModeDance.cpp:133 |

### Posse, herds and the noun manager

The posse is the group of creatures following the avatar. Herds are groups of animals of one species. Both are reachable through the noun manager.

**Posse, lounge and group behavior**

- What the game does: Creatures join posses (JOIN_POSSE, POSSE_IDLE, POSSE_FIND_FOOD) and lounges (LOUNGE, LOUNGE_VIGNETTE, FindGuardOrLoungeGroup, LOUNGE_memory_block::JoinGroup). GROWL_TIMER repeats a call. Posse selection is announced through a game event (PosseSelectionChange, in MoreSmallFunctions.cpp).
- What a mod could do: Find which group a creature belongs to; add or remove a creature from a posse from a mod; react to a posse selection change.
- Suggested Luau API: `ribosome.on('posse.selection', fn(selection))`
- Value / difficulty: medium / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Read from source only; not tested in game. The body of PosseSelectionChange shows only a virtual call, so what the id means is not known.
- Ids and offsets to check in game: Posse selection notifies through a virtual call with id 0x0406d0d8 (the id is not named).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::JOIN_POSSE_Activate | 0x00d889b0 | 0x00d88920 | complete-not-exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:12877 |
| SP::POSSE_IDLE_Tick | 0x00d824a0 | 0x00d82420 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:10663 |
| SP::POSSE_FIND_FOOD_Tick | 0x00d89030 | 0x00d88fa0 | complete-not-exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:13033 |
| SP::LOUNGE_Activate | 0x00d8db70 | 0x00d8dae0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14805 |
| SP::LOUNGE_VIGNETTE_Activate | 0x00d821a0 | 0x00d82120 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:10591 |
| SP::FindGuardOrLoungeGroup | 0x00d82040 | 0x00d81fc0 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:10549 |
| SP::LOUNGE_memory_block::JoinGroup | 0x00d8d820 | 0x00d8d790 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:14712 |
| SP::cCivModeStrategy::PosseSelectionChange | 0x00cf74d0 | 0x00cf7630 | exact | src/game/SPGonzago/MoreSmallFunctions.cpp:2118 |

**Posse and avatar-party behaviors (mostly unfinished)**

- What the game does: CRY_TO_AVATAR_Tick, AVATAR_PARTY_Tick and POSSE_PARTY_Tick have empty bodies in this decompile. WARN_AVATAR_Tick is a real animation sequence that plays an animation with a target position and then moves to the target. AVATAR_PARTY_Activate is real. Several other posse functions are empty stubs.
- What a mod could do: Fill in the empty party and cry behaviors as a mod feature, or reuse the warn-avatar animation sequence.
- Suggested Luau API: `ribosome.behavior.register('AVATAR_PARTY', tick_fn) (only if a mod supplies the body)`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Empty bodies mean the feature is unfinished or stripped; a mod would have to write the behavior. Not tested in game.
- Ids and offsets to check in game: Animation ID 0xf403b869 (warn avatar)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CRY_TO_AVATAR_Tick | 0x00d6f800 | 0x00d6f770 | equivalent | src/game/SPGonzago/SPCreaturePosseBehavior.cpp:259 |
| SP::AVATAR_PARTY_Tick | 0x00d6f910 | 0x00d6f880 | equivalent | src/game/SPGonzago/SPCreaturePosseBehavior.cpp:268 |
| SP::POSSE_PARTY_Tick | 0x00d6fa60 | 0x00d6f9d0 | equivalent | src/game/SPGonzago/SPCreaturePosseBehavior.cpp:277 |
| SP::WARN_AVATAR_Tick | 0x00d70280 | 0x00d701f0 | exact | src/game/SPGonzago/SPCreaturePosseBehavior.cpp:345 |
| SP::AVATAR_PARTY_Activate | 0x00d70310 | 0x00d70280 | exact | src/game/SPGonzago/SPCreaturePosseBehavior.cpp:369 |
| SP::WARN_AVATAR_memory_block::FindAnimTargetPosition | 0x00d70080 | 0x00d6fff0 | equivalent | src/game/SPGonzago/SPCreaturePosseBehavior.cpp:302 |

**Posse flock offsets and ring formation tables**

- What the game does: PosseFlockOffsetsInit fills a 15-float table of formation offsets from an input vector and an offset vector (forward and back offsets scaled by 0.4, 0.8 and 0.0). PosseRingTableInit fills 10 cos and sin values from a base value g_posseBase at fixed multipliers (0.48, 1.29, 2.12, 0.95, 1.73). PosseRingAngleInit fills 5 angles from the same base.
- What a mod could do: Change how the posse follows the avatar (flock spacing, ring spacing and speed), by changing the base or the offsets.
- Suggested Luau API: `game.posse.setFormation(...) ; game.posse.setRingBase(x)`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Addresses not in the batch TSV. The tables are only initialised here; whether they are re-read each frame was not checked.
- Ids and offsets to check in game: Globals g_pfo_048..g_pfo_05c, g_pfo_out[15], g_posseBase, g_ring_0..g_ring_9, g_ang_0..g_ang_4

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| PosseFlockOffsetsInit | 0x0139bde0 | 0x0139bde0 | equivalent | src/game/SPGonzago/_at_01390000.cpp:260 |
| PosseRingTableInit | 0x0139bfe0 | 0x0139bfe0 | exact | src/game/SPGonzago/_at_01390000.cpp:287 |
| PosseRingAngleInit | 0x0139c070 | 0x0139c070 | exact | src/game/SPGonzago/_at_01390000.cpp:303 |

**Companion ring placement**

- What the game does: GetPossePosition (cRingPlacer::Place) places a posse member on a ring around the avatar. It sorts candidate slots by how close their angle is to the target direction, skips slots that conflict with other nouns, rotates the offset around the avatar's up axis, and projects the result onto the planet surface. On a planet, only angles within half to one and a half times the ring radius are used.
- What a mod could do: Find where a companion will stand, or pick a custom formation.
- Suggested Luau API: `game.posse.positionFor(creature)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The function's dev name is a guess; the body is the ring placer. Equivalent, not exact. Not tried in the game.
- Ids and offsets to check in game: Ring radius constant kRingRadius and offset base kOffsetBase.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPosseSimulator::GetPossePosition | 0x00d53b50 | 0x00d53b00 | equivalent | src/game/SPGonzago/SPPosseSimulator.cpp:689 |

**Join the posse**

- What the game does: AddPosseMember lets a creature join the avatar's posse (companion group). It refuses if there is no avatar, if the creature is the turret's target, or if the game mode is not the planet/space mode the code checks. Otherwise it clamps the creature's hunger, turns the creature to face its target, and removes its UI selection and herd link. The source comment says the posse is capped at three members.
- What a mod could do: Add or remove companions from script, or react when a creature joins.
- Suggested Luau API: `game.posse.add(creature) ; ribosome.on('posse.joined', fn)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. The source body of 00d54330 looks mis-decompiled: it takes a 'turret' and applies ClampHunger and FaceAtTarget, and the posse cap of three, the UI-selection and herd-link removal appear only in its comment, not in the code. Treat the function name and behaviour as unreliable until checked in a disassembly. Not tested in game.
- Ids and offsets to check in game: Hunger clamp constant kPosseHungerClamp. Game mode constant 0x1654c10 for the allowed mode.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPosseSimulator::AddPosseMember | 0x00d54330 | 0x00d542e0 | equivalent | src/game/SPGonzago/SPPosseSimulator.cpp:782 |

**Per-tick posse update**

- What the game does: OnTick walks every posse member each tick and sets a flag bit on it. For members marked dead, it checks whether the member is leaving, possibly sets a group flag on a controller, and removes the member. The posse tick key is 323799337.
- What a mod could do: Run code each tick while companions are active, or react when a posse member dies or leaves.
- Suggested Luau API: `ribosome.on('posse.tick', fn) ; ribosome.on('posse.memberRemoved', fn)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. In this source, RemovePosseMember is a stub that only calls the noun manager, so removal behaviour is not established from this file. Do not rely on it without game testing. Not tried in the game.
- Ids and offsets to check in game: Posse tick key gPosseTickKey = 323799337 (SPPosseSimulator.cpp:804). Member flag bit 0x100. Controller group key 0xfbf10c5e.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPosseSimulator::OnTick | 0x00d53790 | 0x00d53740 | exact | src/game/SPGonzago/SPPosseSimulator.cpp:541 |
| SP::cPosseSimulator::RemovePosseMember | 0x00d53490 | 0x00d53440 | complete-not-exact | src/game/SPGonzago/SPPosseSimulator.cpp:461 |

**Posse age and flag broadcast**

- What the game does: SetPosseAge sets a flag argument on every posse noun and notifies each noun's link object.
- What a mod could do: Change a posse-wide flag (such as age or state) from script.
- Suggested Luau API: `game.posse.setAge(n)`
- Value / difficulty: low / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Meaning of the flag value is not named. Not tried in the game.
- Ids and offsets to check in game: Flag set at virtual slot 0xe8 on the noun.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPosseSimulator::SetPosseAge | 0x00d52e40 | 0x00d52df0 | exact | src/game/SPGonzago/SPPosseSimulator.cpp:398 |

**Posse size limits and counts**

- What the game does: GetNumPosseMembers returns a count from the noun list minus a stored counter. GetMaxPosseMembers returns the member cap from a stored value (indexed up to three entries, otherwise a fallback value).
- What a mod could do: Read the posse size or its cap for UI and rules.
- Suggested Luau API: `game.posse.count() ; game.posse.max()`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The meaning of the subtracted counter is guessed. Not tried in the game.
- Ids and offsets to check in game: Stored fields at offsets 0x18 and 0x1c of the posse object. Fallback value table g_145c4ac.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPosseSimulator::GetNumPosseMembers | 0x00d52df0 | 0x00d52da0 | exact | src/game/SPGonzago/SPPosseSimulator.cpp:375 |
| SP::cPosseSimulator::GetMaxPosseMembers | 0x00d52e10 | 0x00d52dc0 | exact | src/game/SPGonzago/SPPosseSimulator.cpp:383 |

**Posse tuning values**

- What the game does: ReloadTuning reads a posse property list and stores two values: a uint32 that is multiplied by 1000 (a timeout, converted from seconds to milliseconds in the code) and a float.
- What a mod could do: Change the posse timeout and the second posse value through the property system.
- Suggested Luau API: `tuning.set('posse.timeoutSeconds', n)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Meaning of the float field is not named in the code. The x1000 reading as seconds is an inference. Not tried in the game.
- Ids and offsets to check in game: Property list group 0xad56080c, list id 0x48f5d7cd. Uint id 0xab7b367e (x1000). Float id 0xc5c4b2df.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cPosseSimulator::ReloadTuning | 0x00d533c0 | 0x00d53370 | exact | src/game/SPGonzago/SPPosseSimulator.cpp:448 |

**Posse item distress values and blinking motive bars**

- What the game does: cSPUIPosseItem::SetControlValue stores a control value by ID, with a percentage flag and a setDistress flag. On the first write it also sets a random update tick based on mDistress[2]. cSPUIPosseItem_blink_for_a_motive pulses a motive window when the distress level equals 2 (kDistressHigh), changing its colour and scale over time. SetBlinkerMotive chooses which motive window to show and blink.
- What a mod could do: Read the distress values the player sees for each posse creature. Intercept distress updates. Change when or how motive bars pulse.
- Suggested Luau API: `posse.member(i).distress(motiveId) / posse.onDistressChange(fn) / ribosome.hook('cSPUIPosseItem_s00e2_6680::SetControlValue', fn)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Confirmed SetControlValue: stores value, percentage and distress flags per control id and sets an update tick from mDistress[2] and a random draw. The blink function was not read. UI only; the simulation values feeding it are elsewhere.
- Ids and offsets to check in game: Distress level 2 = kDistressHigh. Control value IDs are passed as u32 keys. Blinker colours from mBlinkerColorFrom and mBlinkerColorTo; scales from mBlinkerScaleFrom and mBlinkerScaleTo. Window ID offsets from v0d4(i).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIPosseItem::SetControlValue | 0x00e27230 | 0x00e27210 | equivalent | src/game/SPGonzago/SPUIPosse.cpp:3848 |
| cSPUIPosseItem::blink_for_a_motive | 0x00e21640 | 0x00e21620 | exact | src/game/SPGonzago/SPUIPosse.cpp:1446 |
| cSPUIPosseItem::set_blinker_motive | 0x00e21cf0 | 0x00e21cd0 | complete-not-exact | src/game/SPGonzago/SPUIPosse.cpp:1629 |
| cSPUIPosseItem_s00e2_1880::SetBlinkerMotiveVisible | 0x00e21ca0 | 0x00e21c80 | exact | src/game/SPGonzago/SPUIPosse.cpp:1617 |
| cSPUIPosse::UpdateCaption | 0x00e26680 | 0x00e26660 | complete-not-exact | src/game/SPGonzago/SPUIPosse.cpp:3619 |

**Posse item selection, select-all, and member counts**

- What the game does: toggle_select_all and ToggleSelectedButton change which posse items are selected. OnCtrlActivated handles a control event with a window and ID. SetPosseMemberCount writes the count (as a localised number) into the caption. SetCaptionText and SetCaptionIcon set the posse caption. UpdateCaption builds the caption from current state.
- What a mod could do: Select or deselect all posse members from script. Read the count shown in the posse caption. Change the caption text or icon.
- Suggested Luau API: `posse.selectAll(bool) / posse.count() / posse.setCaption(text)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Read from the decompiled C++ only; not tested in the game. The selection source (which posse is active) is not in this batch.
- Ids and offsets to check in game: Locale format L"%-F%-p" for numbers. Caption format L"%i/%i" built by FUN_004c0530.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIPosse::toggle_select_all | 0x00e23d50 | 0x00e23d30 | exact | src/game/SPGonzago/SPUIPosse.cpp:2539 |
| cSPUIPosse::ToggleSelectedButton | 0x00e26a90 | 0x00e26a70 | exact | src/game/SPGonzago/SPUIPosse.cpp:3711 |
| cSPUIPosse_s00e2_7310::OnCtrlActivated | 0x00e27b20 | 0x00e27b00 | exact | src/game/SPGonzago/SPUIPosse.cpp:4155 |
| cSPUIPosse::SetPosseMemberCount | 0x00e218e0 | 0x00e218c0 | exact | src/game/SPGonzago/SPUIPosse.cpp:1522 |
| cSPUIPosse::SetCaptionText | 0x00e27c50 | 0x00e27c30 | exact | src/game/SPGonzago/SPUIPosse.cpp:4204 |
| cSPUIPosse::UpdateCaption | 0x00e26680 | 0x00e26660 | complete-not-exact | src/game/SPGonzago/SPUIPosse.cpp:3619 |

**Posse UI (the group following the avatar)**

- What the game does: AddUIForPosseMember adds a UI entry for a creature in the avatar's posse (UI/Posse resource 0x20c), RemoveUIForPosseMember removes it, and PosseUIUpdate refreshes the posse panel.
- What a mod could do: Show or track the posse (followers) in a custom panel, or add a custom posse member entry.
- Suggested Luau API: `ui.posse.list(); ribosome.on('posse.memberAdded', fn)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Read from decompiled code only; not tested in game.
- Ids and offsets to check in game: UI resource 'UI/Posse' id 0x20c; map of creature rect by id (fixed_hash_map, 8 entries)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureDisplayStrategy::AddUIForPosseMember | 0x00d2c2e0 | 0x00d2c2e0 | exact | src/game/SPGonzago/SPCreatureDisplayStrategy.cpp:1244 |
| SP::cCreatureDisplayStrategy::RemoveUIForPosseMember | 0x00d2b8f0 | 0x00d2b8f0 | exact | match/slices/s00d2aec0/s00d2aec0.cpp |
| SP::cCreatureDisplayStrategy::PosseUIUpdate | 0x00d2b950 | 0x00d2b950 | exact | match/slices/s00d2aec0/s00d2aec0.cpp |

**Herd membership**

- What the game does: SetHerd stores a herd object in the creature's slot, releasing the old herd, notifying it with OnAnimalRemoved, and taking a reference on the new herd.
- What a mod could do: Move creatures between herds, or react to herd changes.
- Suggested Luau API: `game.creature(c).setHerd(herd)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the review read the cited source. Only the set path is in this batch.
- Ids and offsets to check in game: herd slot at +0x1674; HerdObj::OnAnimalRemoved

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CreatureBase::SetHerd | 0x00c045a0 | 0x00c04700 | exact | src/game/SPGonzago/_at_00c00000.cpp:377 |

**Herds and the avatar**

- What the game does: InitGameNounManagerExAttributes registers the game noun manager's saved attributes (mNouns, mAvatar, mAvatarHerd, mPosseMembers, mpPlayerTribe, mpPlayer, mPoliticalMap, sInstanceIDGenerator) with their hashes and offsets. CreateHerd (00b23940) and SetAvatarHerd (00b1fdc0) exist as byte-exact slices; the bodies were not read.
- What a mod could do: Create a herd of a species at a place, or change which herd is the avatar's.
- Suggested Luau API: `game.herd.create(species, pos)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Only the attribute table (0131ad80) was verified in code. The constructor arguments of CreateHerd are unknown. Offsets are from the table. Not tested in game.
- Ids and offsets to check in game: Attributes with offsets in the noun manager: mNouns 0x78, mAvatar 0x54, mAvatarHerd 0x58, mPosseMembers 0x5c, mpPlayerTribe 0x70, mpPlayer 0x74, mPoliticalMap 0xd0.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGameNounManager::CreateHerd | 0x00b23940 | 0x00b23920 | exact | match/slices/s00b23940/s00b23940.cpp |
| SP::cGameNounManager::SetAvatarHerd | 0x00b1fdc0 | 0x00b1fd10 | exact | match/synth/intrusive_ptr_member_assign.cpp |
| InitGameNounManagerExAttributes | 0x0131ad80 | 0x0131ad80 | exact | src/game/SPGonzago/SPGameNounManager.cpp:4333 |

### Drama events

The drama manager runs the random events of the creature stage: meteor strike, UFO abduction, night predator, rain storm, sea monster, tribe food raid.

**Drama events manager: trigger, active state, per-event data**

- What the game does: cSPDramaManager holds the drama events (meteor strike, UFO abduction, night predator, sea monster, rain storm, baby game, tribe food raid). TriggerDramaEvent and TriggerEvent start one, recording its type in an active-event mask. Each event type has ShouldActivate, TriggerEvent, TickEvent and ShutdownEvent. StopAllDramaEvents shuts all down. GetActiveEvent and IsDramaEventActive read the state. The manager saves and loads its event instances. cDramaEventInstanceData holds the event's property list, activation type (a float from a property), a countdown counter, the active flag, and a game data pointer. InitFromTuning fills these from a property list. SetGameData and GetGameData link the event to a game data record (key 0x52aa6117). SetNestUpgradeLevel adjusts nest upgrade level for the nest-based events.
- What a mod could do: Trigger drama events from a mod, read which one is active, or stop them all. Read or change an event's countdown or activation type, or the nest upgrade level that gates events.
- Suggested Luau API: `game.drama.trigger('meteorStrike') ; game.drama.isActive('ufoAbduction') ; ribosome.on('drama.started', fn(type)) ; game.drama.stopAll()`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Event-type index names are inferred from the order of the factory registrations. OnTick is partial. Not tested in game. Offsets are from the decompile.
- Ids and offsets to check in game: Event type indexes (0 to 4 used by GetActiveEvent calls, e.g. 3 for meteor); active mask sDramaEventToBitArray; activation type property 0xb1f42539; countdown field at event +0x18 Event field offsets: +0x18 countdown, +0x2c activation type, +0x40 property list, +0x44 game data map; property 0xb1f42539 (activation float)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPDramaManager::TriggerDramaEvent | 0x00d4d790 | 0x00d4d740 | exact | src/game/SPGonzago/SPDramaManager.cpp:2374 |
| SP::cSPDramaManager::TriggerEvent | 0x00d4d530 | 0x00d4d4e0 | exact | src/game/SPGonzago/SPDramaManager.cpp:2270 |
| SP::cSPDramaManager::GetActiveEvent | 0x00d4cad0 | 0x00d4ca80 | exact | src/game/SPGonzago/SPDramaManager.cpp:2023 |
| SP::cSPDramaManager::IsDramaEventActive | 0x00d4cb30 | 0x00d4cae0 | exact | src/game/SPGonzago/SPDramaManager.cpp:2040 |
| SP::cSPDramaManager::StopAllDramaEvents | 0x00d4d6c0 | 0x00d4d670 | equivalent | src/game/SPGonzago/SPDramaManager.cpp:2335 |
| SP::cSPDramaManager::TickDramaEvents | 0x00d4e4a0 | 0x00d4e450 | equivalent | src/game/SPGonzago/SPDramaManager.cpp:2829 |
| SP::cSPDramaManager::Init | 0x00d4e070 | 0x00d4e020 | equivalent | src/game/SPGonzago/SPDramaManager.cpp:2672 |
| SP::cSPDramaManager::Shutdown | 0x00d4e350 | 0x00d4e300 | equivalent | src/game/SPGonzago/SPDramaManager.cpp:2773 |
| SP::cSPDramaManager::OnTick | 0x00d522c0 | 0x00d52270 | partial | - |
| SP::cDramaEventInstanceData::InitFromTuning | 0x00d4af80 | 0x00d4af30 | exact | src/game/SPGonzago/SPDramaManager.cpp:1632 |
| SP::cDramaEventInstanceData::GetGameData | 0x00d4cf10 | 0x00d4cec0 | exact | src/game/SPGonzago/SPDramaManager.cpp:2152 |
| SP::cDramaEventInstanceData::SetGameData | 0x00d4edd0 | 0x00d4ed80 | exact | src/game/SPGonzago/SPDramaManager.cpp:2939 |
| SP::cSPDramaManager::SetNestUpgradeLevel | 0x00d4b860 | 0x00d4b810 | equivalent | - |

**Meteor strike event**

- What the game does: The meteor strike event ShouldActivate checks whether the avatar has a path (range from float property 0xb753f503) to a target. HandleMeteorImpact (approximated in the source) returns early when the active meteor event has no data or the tribe relationship state is 1 or 2, then gathers creatures within the radius at game data +0xbc of the impact position; what it then does to them is not in the recovered source. SetNumCreaturesToAbduct and GetNumCreaturesToAbduct handle the UFO abduction count.
- What a mod could do: React to a meteor impact, change its damage radius, or change the abduction count.
- Suggested Luau API: `ribosome.on('meteor.impact', fn(pos, radius)) ; game.drama.meteor.setRadius(r)`
- Value / difficulty: low / medium
- Trust: Verified in code: the review read the cited source. Radius and strength field meanings are inferred from names in the source. Not tested in game.
- Ids and offsets to check in game: Property 0xb753f503 (float, path range); game data key 0x52aa6117; impact radius at event +0xbc, strength at +0xc4; creature abduct count stored x1000

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cMeteorStrikeEvent::ShouldActivate | 0x00d4ff50 | 0x00d4ff00 | exact | src/game/SPGonzago/SPDramaManager.cpp:3095 |
| SP::cMeteorStrikeEvent::TriggerEvent | 0x00d51890 | 0x00d51840 | exact | match/slices/s00d512f0/s00d512f0.cpp |
| SP::cMeteorStrikeEvent::TickEvent | 0x00d509c0 | 0x00d50970 | exact | src/game/SPGonzago/SPDramaManager.cpp:3333 |
| SP::cMeteorStrikeEvent::ShutdownEvent | 0x00d50960 | 0x00d50910 | exact | src/game/SPGonzago/SPDramaManager.cpp:3320 |
| SP::cSPDramaManager::HandleMeteorImpact | 0x00d4cb70 | 0x00d4cb20 | exact | src/game/SPGonzago/SPDramaManager.cpp:2054 |
| SP::cMeteorStrikeEvent::LoadAndInitMeteorStrikeData | 0x00d50380 | 0x00d50330 | exact | match/slices/s00d50380/s00d50380_lifted.cpp |
| SP::cSPDramaManager::SetNumCreaturesToAbduct | 0x00d516a0 | 0x00d51650 | exact | match/slices/s00d512f0/s00d512f0.cpp |
| SP::cSPDramaManager::GetNumCreaturesToAbduct | 0x00d516d0 | 0x00d51680 | exact | match/slices/s00d512f0/s00d512f0.cpp |

**Other drama events: night predator, rain storm, sea monster, tribe food raid**

- What the game does: ShouldActivate for the night predator checks the game data state and reads a chance from a property (0x360b94a0, type 13 = float). TriggerEvent for the night predator is not recovered (status none in this batch). TriggerEvent for the rain storm finds the nest position, and if it is not the zero vector, sends a storm to the storm target of the planet anchor at that position with the activation type. The sea monster event activates when the avatar and another noun are on different continents, the avatar's continent has been visited, and a count of visits on the avatar's continent reaches a threshold read from a property (default 100). ShutdownEvent for the tribe food raid clears behaviors on all creatures in the game data (game data key 0x52aa6117), removes them from the caster list, and removes the UI event 0xe2def8b4. TickInactiveEvent walks a raid map to track food state each tick. ShouldActivate is an empty body in this decompile.
- What a mod could do: Change the chance of a night predator attack, or disable it. Move or time a rain storm, or read the nest position the storm uses. Change the visit threshold for sea monsters, or force an event when the avatar crosses continents. Read raid state, or end a raid and reset the creatures it affected.
- Suggested Luau API: `game.drama.setChance('nightPredator', v)`
- Value / difficulty: low / medium
- Trust: Verified in code: the review read the cited source. The night predator TriggerEvent has no recovered body (status none), so the full behavior is unknown. Not tested in game. The 00d4bd10 name is not from the TSV dev_name. Visit-count meaning inferred from the field name. ShouldActivate is empty here, so the activation rule is not visible in this decompile.
- Ids and offsets to check in game: Property 0x360b94a0 (float chance) Property 0x8de8a7c2; nest position from FUN_00d4bbd0 (GetNestPosition) Property 0x58d4cf9a (uint32 threshold, default 100); planet continent visit array Game data key 0x52aa6117; UI event 0xe2def8b4

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cNightPredatorEvent::ShouldActivate | 0x00d4d0b0 | 0x00d4d060 | exact | src/game/SPGonzago/SPDramaManager.cpp:2190 |
| SP::cNightPredatorEvent::TriggerEvent | 0x00d4f2e0 | 0x00d4f290 | none | - |
| SP::cRainStormEvent::TriggerEvent | 0x00d4bc60 | 0x00d4bc10 | equivalent | src/game/SPGonzago/SPDramaManager.cpp:1881 |
| FUN_00d4bd10 (cDramaEventInstanceData member, purpose not recovered) | 0x00d4bd10 | 0x00d4bcc0 | exact | src/game/SPGonzago/SPDramaManager.cpp:1898 |
| SP::cSeaMonsterEvent::ShouldActivate | 0x00d4c650 | 0x00d4c5f0 | equivalent | src/game/SPGonzago/SPDramaManager.cpp:1968 |
| SP::cTribeFoodRaidEvent::ShutdownEvent | 0x00d4cf70 | 0x00d4cf20 | exact | src/game/SPGonzago/SPDramaManager.cpp:2164 |
| SP::cTribeFoodRaidEvent::TickInactiveEvent | 0x00d4f260 | 0x00d4f210 | exact | src/game/SPGonzago/SPDramaManager.cpp:2967 |
| SP::cTribeFoodRaidEvent::TriggerEvent | 0x00d4ee20 | 0x00d4edd0 | equivalent | src/game/SPGonzago/SPDramaManager.cpp:2957 |
| SP::cTribeFoodRaidEvent::ShouldActivate | 0x00d4f0a0 | 0x00d4f050 | equivalent | src/game/SPGonzago/SPDramaManager.cpp:2962 |

**UFO abduction event**

- What the game does: The UFO abduction event creates a UFO either from the origin (flag 0, a fixed spot with a direction) or from the star's UFO key and the star distance (flag 1). It orients the UFO to the planet surface at the position and starts the event. The abduction count is set through SetNumCreaturesToAbduct. Shutdown and tick handle the UFO's lifetime.
- What a mod could do: Spawn a UFO at a chosen position, change how many creatures it takes, or hook the abduction.
- Suggested Luau API: `game.drama.spawnUFO(pos) ; ribosome.on('ufo.abduction_started', fn(ufo))`
- Value / difficulty: high / medium
- Trust: Verified in code: the review read the cited source. Read SP_CreateUFO caller (00d4c1b0): flag 0 uses a fixed vector, flag 1 passes the star's UFO key and a distance; the argument types in the flag-1 branch look mis-decompiled (a float address and a key passed as a Vec3*), so call it with flag 0 first. 00d4f8f0 (SetNumCreaturesToAbduct) has no source and was not checked. ShutdownEvent and TickEvent confirmed (they destroy the UFO creature held in game data slot 0xb033b403). Not tested in game.
- Ids and offsets to check in game: UFO type 7 in SP_CreateUFO; key from cEmpire::GetUFOKey; game data key 0x52aa6117

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cUFOAbductionEvent::CreateSpecializedBehaviorUFO | 0x00d4c1b0 | 0x00d4c150 | equivalent | src/game/SPGonzago/SPDramaManager.cpp:1911 |
| SP::cUFOAbductionEvent::TriggerEvent | 0x00d4f8f0 | 0x00d4f8a0 | equivalent | - |
| SP::cUFOAbductionEvent::TickEvent | 0x00d4fbf0 | 0x00d4fba0 | exact | src/game/SPGonzago/SPDramaManager.cpp:3008 |
| SP::cUFOAbductionEvent::ShutdownEvent | 0x00d4fb20 | 0x00d4fad0 | exact | src/game/SPGonzago/SPDramaManager.cpp:2990 |
| SP::cUFOAbductionEvent::PostLoad | 0x00d4d180 | 0x00d4d130 | exact | src/game/SPGonzago/SPDramaManager.cpp:2206 |

### Creature stage state, modes, tuning and save data

Stage-wide values: the current mode, height tiers, tuning property lists, singleton accessors and the save block.

**Global singleton accessors** (Ribosome already has this, in part: game.player())

- What the game does: Small getters return the game's main singletons: the avatar creature, the player tribe, the player's space inventory, the space app mode, the in-game HUD, the creature mission manager and the tribe mission manager.
- What a mod could do: Reach the avatar, the player's tribe, the inventory or the HUD from a mod without hunting for pointers.
- Suggested Luau API: `game.avatar(), game.playerTribe(), game.playerInventory(), game.hud(), game.creatureMissions(), game.tribeMissions()`
- Value / difficulty: medium / easy
- Trust: Verified in code: the review read the cited source. Some of these may already be exposed by ribosome (game.player()). Not tested in game.
- Ids and offsets to check in game: Globals: space app mode, in-game HUD, creature mission manager, tribe mission manager.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGameNounManager::GetAvatar | 0x00b1fdb0 | 0x00b1fd00 | exact | src/game/SPGonzago/SPClassGetters.cpp:45 |
| SP::cGameNounManager::GetPlayerTribe | 0x00bfc5f0 | 0x00bfc730 | exact | src/game/SPGonzago/SPClassGetters.cpp:51 |
| SP::cSPSimulatorSpaceGame::GetPlayerInventory | 0x00a1ad60 | 0x00a1ace0 | exact | src/game/SPGonzago/SPClassGetters.cpp:57 |
| SP::AppModeSpace | 0x00fd9c60 | 0x00fd9c50 | exact | src/game/SPGonzago/SPClassGetters.cpp:416 |
| SP::GetHud | 0x01015df0 | 0x01015c90 | exact | src/game/SPGonzago/SPClassGetters.cpp:422 |
| SP::GetCreatureMissionManager | 0x00d37cb0 | 0x00d37cb0 | exact | src/game/SPGonzago/SPClassGetters.cpp:428 |
| SP::TribeMissionManager | 0x00cd3440 | 0x00cd35c0 | exact | src/game/SPGonzago/SPClassGetters.cpp:434 |

**Switching the creature mode (playing, ending, default)**

- What the game does: SwitchToMode changes the creature game mode. Entering the playing mode broadcasts an event (0xd3353633) to every scenario and sets the avatar into playing mode, then sets input priority. Entering the ending mode sets input priority to the ending strategy. Mode 4 is default.
- What a mod could do: Detect when the creature stage starts playing or ends, or force a switch to a mode for a cutscene.
- Suggested Luau API: `ribosome.on('creature.mode_changed', fn(mode)) ; game.creature.setMode(mode)`
- Value / difficulty: high / medium
- Trust: Verified in code: the review read the cited source. Confirmed: mode 0 sends event 0xd3353633 to each scenario entry, calls the avatar's SetModePlaying and sets input priority 0; mode 1 sets input priority 1; mode 4 sets a flag only. Mode names come from source comments. The strategy 'mGameMode' field offset is not given; use the function body. Not tested in game.
- Ids and offsets to check in game: Mode values 0 (playing), 1 (ending), 4 (default); scenario broadcast event 0xd3353633

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureModeStrategy::SwitchToMode | 0x00d3af00 | 0x00d3af00 | partial | src/game/SPGonzago/SPCreatureModeStrategy.cpp:5105 |
| SP::cCreatureModeStrategy::NotifyWantToGoToEditor | 0x00d3c6a0 | 0x00d3c650 | equivalent | src/game/SPGonzago/SPCreatureModeStrategy.cpp:5825 |
| SP::cCreatureModeStrategy::Deactivate | 0x00d3c380 | 0x00d3c330 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:5695 |

**Creature-stage event broadcast with a height change**

- What the game does: NotifyEvent adds an amount to a clamped creature-stage value and to the terrain sphere height, then (outside the space mode) forwards the amount to the sink and sends a creature event (0x45ab96e) with the avatar and amount to the strategy's event handler. Some events are hashed IDs.
- What a mod could do: React to creature-stage height changes, or raise and lower the terrain height during a creature stage through an event hook.
- Suggested Luau API: `ribosome.on('creature.height_changed', fn(amount, avatar)); game.creature.height()`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Confirmed: adds amount to a clamped value (max kTierMaxHeight) and to the current terrain sphere's mHeight, and outside mode 0x1654c10 sends event 0x45ab96e through FUN_00d39360. Semantics (growth or height change) inferred from field names. Not tested in game.
- Ids and offsets to check in game: Creature event ID 0x45ab96e; clamp value gCreatureModeState.mClampedValue; terrain sphere mHeight; tier max height kTierMaxHeight

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureModeStrategy::NotifyEvent | 0x00d2e8a0 | 0x00d2e8a0 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4186 |

**Creature stage message handler (editor, hatch, meteor, herd, UI)** (Ribosome already has this, in part: editor enter and leave events)

- What the game does: HandleMessage listens for game messages: open the creature editor from the planet, editor results, hot-key reload, game-event triggers (tutorial and hint layers per event name), go-to-editor, hatch at nest, meteor impact, mark posse members, herd refresh, input config reload, and the UI enable/disable pair.
- What a mod could do: Listen for editor opens, editor results, meteor impacts, hatches and posse changes; post the same messages to trigger game behavior.
- Suggested Luau API: `ribosome.on('message.<id>', fn) ; ribosome.post('creature.signal', id)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the review read the cited source. Confirmed: the switch in HandleMessage has exactly these case labels (lines 436 to 674 of the slice). These are messages delivered to the strategy object, so a script would need a hook on HandleMessage (or the message server) rather than a generic listener; Ribosome already has editor enter/leave events. Names are the decompiler's guesses. SignalCreatureEvent (00d3cdc0) is a tutorial/achievement event switch, not a general broadcast. Not tested in game.
- Ids and offsets to check in game: Message IDs: 0x4471c60 (open editor from planet), 0x30c11c7 (editor results), 0xf62def (reload hot-key), 0x44f1189 (game-event triggers), 0x4d9686f (go to editor), 0x4f60b92 (hatch at nest), 0x51b93cd (meteor impact), 0x6566531 (mark posse members), 0x6555abc (herd refresh), 0x679c40d (input config reload), 0x533b6aa4 / 0xd33b6aa2 (UI enable/disable)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureModeStrategy::HandleMessage | 0x00d42ea0 | 0x00d42e50 | exact | match/slices/s00d42ea0/s00d42ea0.cpp |
| SP::cCreatureModeStrategy::SignalCreatureEvent | 0x00d3cdc0 | 0x00d3cd70 | equivalent | src/game/SPGonzago/SPCreatureModeStrategy.cpp:5932 |

**Creature simulation update and per-frame tick**

- What the game does: HandleSimulationUpdate runs once per simulation step for the creature stage. Pre- and post-transition hooks run around a game mode change, and ContinueLoading finishes stage loading. The stage also runs a per-creature event through SignalCreatureEvent.
- What a mod could do: Run custom per-tick logic during the creature stage, or act right before and after the stage mode changes.
- Suggested Luau API: `ribosome.on('tick.creature', fn(dt)) ; ribosome.on('mode.transition', fn(from, to))`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. HandleSimulationUpdate, PreGameModeTransition, PostGameModeTransition and ContinueLoading exist only as match slices (match/slices/s00d45790 etc.); the cited src/ file line 5037 is a different address (00d3aa70, a texture-preload helper). Names are confirmed by slice headers, not by reading each body. The claim about a per-creature event via SignalCreatureEvent is unverified. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureModeStrategy::HandleSimulationUpdate | 0x00d45790 | 0x00d45740 | equivalent | - |
| SP::cCreatureModeStrategy::PreGameModeTransition | 0x00d43a00 | 0x00d439b0 | equivalent | - |
| SP::cCreatureModeStrategy::PostGameModeTransition | 0x00d45530 | 0x00d454e0 | complete-not-exact | - |
| SP::cCreatureModeStrategy::ContinueLoading | 0x00d43e30 | 0x00d43de0 | equivalent | - |

**Per-tick creature update**

- What the game does: cSPCreatureBase::Update is the per-tick update. It is a match slice, so it is hard to read. UpdateGraphics refreshes the graphics. UpdateGraphics and Update are the entry points a mod could hook to run code every frame for a creature.
- What a mod could do: Run per-frame logic for a creature, or read its state every tick.
- Suggested Luau API: `ribosome.on('creature.tick', fn(c, dt) end)`
- Value / difficulty: high / medium
- Trust: Verified in code: the review read the cited source. FUN_00c213d0(elapsedMs) is the creature per-tick: it adds to a time field, ticks a sub-object, runs the stealth and ability-charge updates, calls a virtual (+0x6c) and moves. UpdateGraphics (00c163f0) is virtual slot 26 of cSPCreatureBase per the header. Hooking this runs per creature per frame, so it is hot. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::Update | 0x00c213d0 | 0x00c21530 | exact | match/slices/s00c21090/s00c21090.cpp |
| SP::cSPCreatureBase::UpdateGraphics | 0x00c163f0 | 0x00c16550 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp |

**Creature height tiers and terrain height lookup**

- What the game does: GetTerrainHeight and GetTierHeight read the current terrain sphere height; GetTierForTerrain maps it to a tier. Tier heights (kTier0Height..kTier3Height) and the max height come from the creature gameplay tuning.
- What a mod could do: Read the current creature tier, or change tier thresholds by changing the tuning values for the creature stage.
- Suggested Luau API: `game.creature.tier() ; game.creature.tierHeight(n) ; ribosome.tuning.set('creature', 'tier1Height', v)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the review read the cited source. Confirmed: GetTerrainHeight reads the current terrain sphere's mHeight; GetTierHeight(-1) uses the avatar's tier (FUN_00D8 vcall) and returns kTier0..3Height; SetClampedValue stores mClampedValue. Tier values come from the tuning loader (see the tuning finding).
- Ids and offsets to check in game: kTier0Height, kTier1Height, kTier2Height, kTier3Height, kTierMaxHeight (tuning property hashes 0x11074694, 0x02c73027..0x02c73029, 0x8c248961)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| GetTerrainHeight | 0x00d2e360 | 0x00d2e360 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4051 |
| GetTierHeight | 0x00d2e380 | 0x00d2e380 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4057 |
| GetTierForTerrain | 0x00d2e830 | 0x00d2e830 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4171 |
| SetClampedValue | 0x00d2e480 | 0x00d2e480 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4072 |

**Creature gameplay tuning block (health, timers, heights, sounds)**

- What the game does: LoadCreatureGameplayTuning reads a tuning property list for the creature stage and stores about 40 values: a timer in seconds converted to milliseconds, floats and bools for gameplay rules, unsigned values, a float array, tier heights, a max height, and two int values scaled by 1000. The loader is chosen by a tuning ID (ReloadTuning and FUN_00d414e0 cover the variants: terrain, default, and two others).
- What a mod could do: Edit the creature-stage balance numbers (timers, heights, rates) from a mod, reloading the tuning at runtime.
- Suggested Luau API: `ribosome.tuning.get('creature', 'name') / ribosome.tuning.set(...) / ribosome.tuning.reload('creature')`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Confirmed: LoadCreatureGameplayTuning reads a property list (terrain-specific list when group is 0xad56080c, else by instance/group) into about 20 float/uint/bool globals plus a float array. These are plain .prop values, so modders can also change them by overriding the property file; the hook value is changing them at run time. Hashes are unnamed. Not tested in game.
- Ids and offsets to check in game: Group IDs 0xad56080c (terrain), 0x7c340397 (instance); property hashes include 0x9226de4c (seconds), 0xbaf251a1, 0x9040f372 (bool), 0x724289fe, 0xad0d6a72 (offset base), 0xe39b27bf (float array), 0xb67c4f9a (check for mate), 0xf5c2bf12, 0x3964a33d; tier heights 0x11074694, 0x02c73027..0x02c73029; 0xf15cd7e4 and 0x51cbead0 (int, scaled by 1000)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::LoadCreatureGameplayTuning | 0x00d3d870 | 0x00d3d820 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:6167 |
| SP::cCreatureModeStrategy::ReloadTuning | 0x00d42570 | 0x00d42520 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:7004 |
| SP::cCreatureModeStrategy::LoadCreatureAiTuning | 0x00d414e0 | 0x00d41490 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:6879 |
| SP::cCreatureModeTuning::LoadPrivateTuningVariables | 0x00d39a10 | 0x00d39a10 | exact | match/slices/s00d39800/s00d39800.cpp |
| SP::cCreatureModeTuning::GetPrivateTuningVariable | 0x00d38a30 | 0x00d38a30 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4533 |

**Player trait alignment value and its three outcome IDs**

- What the game does: FUN_00d386a0 reads two trait progress values from the current terrain sphere's player, takes (a - b) over the sum of four weights, adds an adjective term, and clamps to -1..1. FUN_00d38780 maps the result to one of three IDs: 0x17e5ef84 if >= 1/3, 0xfd159d91 if < -1/3, otherwise 0xb9de15f2.
- What a mod could do: Read the player's alignment (for example a good or evil band) from Luau, and display or react to changes.
- Suggested Luau API: `ribosome.player.alignment() -> value, band`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Which band is good and which is evil is not decoded from the IDs. Trait meaning inferred from the code. Not tested in game.
- Ids and offsets to check in game: Trait indices 0 and 1 of the player; adjective key 0xa426730b; band IDs 0x17e5ef84, 0xfd159d91, 0xb9de15f2; thresholds plus/minus 0.33333334.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00d386a0 (trait alignment) | 0x00d386a0 | 0x00d386a0 | exact | src/game/SPGonzago/_at_00d30000.cpp:374 |
| FUN_00d38780 (alignment band ID) | 0x00d38780 | 0x00d38780 | exact | src/game/SPGonzago/_at_00d30000.cpp:391 |

**Creature stage key and mouse wheel input** (Ribosome already has this: hotkeys)

- What the game does: OnKeyDown first asks the game input manager whether the key is handled, then runs creature-stage handling. OnMouseWheel forwards the wheel to the game input manager. Focus, mouse move and mouse button callbacks forward to the input manager through its vtable.
- What a mod could do: Bind custom keys or wheel actions during the creature stage (for example a hotkey that spawns a test event).
- Suggested Luau API: `ribosome.hotkey('creature', key, fn)  (already exists for hotkeys in general)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Ribosome already exposes hotkeys; this confirms the creature-stage input path. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureModeStrategy::OnKeyDown | 0x00d3aff0 | 0x00d3aff0 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:5145 |
| SP::cCreatureModeStrategy::OnMouseWheel | 0x00d38890 | 0x00d38890 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4452 |
| cCreatureModeStrategy::OnMouseMove | 0x00d388a0 | 0x00d388a0 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4458 |
| cCreatureModeStrategy::OnMouseButton | 0x00d388d0 | 0x00d388d0 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4465 |

**Creature mode state save and load**

- What the game does: Read and Write serialize the creature mode state (the scenarios, triggers and event flags) into the save data. ResetCreatureModeState clears the state block and sets the mode to 1.
- What a mod could do: Store mod data with the creature stage save, or reset creature mode state for a new game.
- Suggested Luau API: `ribosome.storage (per-save) ; hook Read/Write to add mod fields`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Save format details are partly lifted; writing to it could corrupt saves. Not tested in game.
- Ids and offsets to check in game: Creature mode state block of 0x50 bytes; flags at offsets 0x38 and 0x3c

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureModeStrategy::Read | 0x00d463a0 | 0x00d46350 | equivalent | src/game/SPGonzago/SPCreatureModeStrategy.cpp:7217 |
| SP::cCreatureModeStrategy::Write | 0x00d39800 | 0x00d39800 | equivalent | match/slices/s00d39800/s00d39800.cpp |
| ResetCreatureModeState | 0x00d2e980 | 0x00d2e980 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4218 |

**Creature state serialization records**

- What the game does: Creatures write their state out through a serializer (Write), and a state-record writer (WriteCreatureStateRecords) writes creature state records for saving. Read paths exist for the same records.
- What a mod could do: Read creature state at save time, or add a custom record to the save.
- Suggested Luau API: `ribosome.on('save.creatureState', fn(c, record) end)`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Save format is sensitive. Record layout not read in full. Needs testing in game before any write access.
- Ids and offsets to check in game: Serializer stream interfaces. Record keys.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::Write | 0x00c0bc20 | 0x00c0bd80 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp |
| WriteCreatureStateRecords | 0x00c0fba0 | 0x00c0fd00 | exact | src/game/SPGonzago/SPCreatureBase.cpp:9565 |

**Creature telemetry stat record**

- What the game does: AddStat builds a telemetry record for the avatar: position, avatar noun ID, game ticks, DNA, number of nouns, avatar color, and a stat kind and sub-kind. It is written to the online telemetry system.
- What a mod could do: Read the telemetry stream for avatar events, or add a custom stat kind for a mod (keep it out of the real telemetry if it is not wanted).
- Suggested Luau API: `ribosome.on('telemetry.avatar_stat', fn(kind, sub, record))`
- Value / difficulty: low / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Telemetry is a sensitive area; a mod should not send data out. Use for local observation only. Not tested in game.
- Ids and offsets to check in game: Telemetry metric base offset 0x0b added to sub-kind; property key 0x3D03F84

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureModeStrategy::AddStat | 0x00d39670 | 0x00d39670 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4891 |
| `anonymous namespace'::cCreatureTelemetry::EvaluateEvent | 0x00d3a5a0 | 0x00d3a5a0 | equivalent | - |

**Checklist and tutorial hint toggles**

- What the game does: cSim FUN_00f3bd90 sets a hint flag for an index, FUN_00f3bde0 reads it, FUN_00f3be60 returns the tutorial record for an index. cChecklist::ToggleHint toggles a hint.
- What a mod could do: Show or hide a tutorial hint, or read which hints have been shown.
- Suggested Luau API: `game.tutorial.setHint(i, on)`
- Value / difficulty: low / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Index meaning not named.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSim::FUN_00f3bd90 (set hint) | 0x00f3bd90 | 0x00f3bc30 | exact | src/game/SPGonzago/_at_00f3b0c0_b.cpp:93 |
| cSim::FUN_00f3bde0 (read hint) | 0x00f3bde0 | 0x00f3bc80 | exact | src/game/SPGonzago/_at_00f3b0c0_b.cpp:102 |

**Creature-stage zoom recompute and camera view scale**

- What the game does: RecomputeZoom and RefreshViewScale recompute the camera zoom from the avatar and the current display mode. GetRecomputedZoom is an exported extern C entry that takes the avatar. SetCreatureDisplayMode switches the display mode with an apply flag.
- What a mod could do: Set a custom zoom or view scale, or force a creature display mode (for example for cinematics or screenshots).
- Suggested Luau API: `game.camera.setCreatureZoom(v) ; ribosome.on('creature.zoom_recomputed', fn)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Display mode values are not named. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| RecomputeZoom | 0x00d2e720 | 0x00d2e720 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4137 |
| RefreshViewScale | 0x00d2e580 | 0x00d2e580 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4102 |
| GetRecomputedZoom | 0x00d2e800 | 0x00d2e800 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4163 |
| SetCreatureDisplayMode | 0x00d2e4a0 | 0x00d2e4a0 | equivalent | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4078 |

### Camera

The creature camera reads its limits from the property list and has a follow mode and a free mode.

**Creature camera tuning (distances, angles, sway, clip planes)**

- What the game does: ReloadTuning reads a large set of camera values from the property list for the current game mode, using hashed property IDs. Values include distance and far limits (converted from degrees), angles, and smoothing. Sway (ApplyShake) changes the camera offset by the distance from the camera to the target, clamped between a minimum and maximum, when the sway global is on. ReloadTuning reads the camera's clip planes, min and max polar angle (converted from degrees to radians), min and max distance, mouse sensitivity for x, y and z, and a camera mode from a tuning group, plus a set of gameplay float tunings. Activate reloads tuning, sets up its camera data, and subscribes to five message IDs with the message server. Mouse and key handlers route input to the camera, and the camera exposes zoom, left-right rotation, polar coordinates and an aim-at-target routine. UpdateCamera_StandardControl moves the camera toward the desired look-at point and updates its platform position and velocity.
- What a mod could do: Change the default camera distance, angles, sway strength, or limits for a more cinematic or closer view. Could expose these as mod settings. Change the creature camera's distance, angle limits, sensitivity or mode from tuning; script zoom, rotation and polar angles; read the camera position for custom effects or audio.
- Suggested Luau API: `game.tuning.get('camera.distance'); game.tuning.set('camera.sway', true)`
- Value / difficulty: high / medium
- Trust: Verified in code: the review read the cited source. Property ids are hashes without recovered names; the list differs by game mode (0x1654c10 uses other keys). Property files could be overridden by data mods without Ribosome. Not tested in game.
- Ids and offsets to check in game: property IDs in ReloadTuning: 0x1102b20, 0x1102b2f, 0xb060e649, 0xb03ee61d, 0x503ee62b, 0x303eb34d, 0x703eb357, 0xd0723c18, 0x30723c1d, 0x19bdd9c, 0x19d778a, 0xf06d1e9b, 0x306d1e9e, 0x506d1ea0, 0x22fb568c, 0x14f8c017, 0xeec1bc52, 0x47a9c597, 0x8c78383d, 0xc8624936, 0x3dbe5f51, 0x126ecc27, 0xe815bc27, 0xb5f3ddd9, 0x61197290, 0xbc7c9cee, 0x60ea71bd, 0x8a1a6bc7, 0x29ce91, 0x8d98b7f8, 0xff6e121b, 0xca517888, 0x7be527ed, 0xedb1e6ec (dist), 0x50c6e997 (far); game mode keys 0xd03a25cf / 0xad56080c, or 0x70ec1123 / 0x408a0100 in the other mode; sway globals gSwayEnabled, gSwayDistanceMin, gSwayDistanceMax Tuning IDs in ReloadTuning: 0x01102b20 (near clip), 0x01102b2f (far clip) (list cut; the full list is in the review file).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureCamera::ReloadTuning | 0x00d247f0 | 0x00d247f0 | equivalent | src/game/SPGonzago/SPCreatureCamera.cpp:2128 |
| SP::cCreatureCamera::ApplyShake | 0x00d22f30 | 0x00d22f30 | equivalent | src/game/SPGonzago/SPCreatureCamera.cpp:1926 |
| SP::cCreatureCamera::Update | 0x00d2aec0 | 0x00d2aec0 | equivalent | match/slices/s00d2aec0/s00d2aec0.cpp |
| SP::cCreatureCamera::ManageAutoCameraMovement | 0x00d22300 | 0x00d22300 | equivalent | - |
| SP::cCreatureCameraBase::ReloadTuning | 0x00626290 | 0x006262c0 | exact | src/game/SPEditors/SPCreatureCameraBase.cpp:1077 |
| SP::cCreatureCameraBase::Activate | 0x00627ca0 | 0x00627cd0 | exact | src/game/SPEditors/SPCreatureCameraBase.cpp:1471 |
| SP::cCreatureCameraBase::UpdateCamera_StandardControl | 0x00626ee0 | 0x00626f10 | equivalent | src/game/SPEditors/SPCreatureCameraBase.cpp:1275 |
| SP::cCreatureCameraBase::ApplyPlayerRequests | 0x00625f70 | 0x00625fa0 | equivalent | src/game/SPEditors/SPCreatureCameraBase.cpp:1011 |
| SP::cCreatureCameraBase::Zoom | 0x00625270 | 0x006252a0 | exact | src/game/SPEditors/SPCreatureCameraBase.cpp:758 |
| SP::cCreatureCameraBase::RotateLeftRight | 0x006252a0 | 0x006252d0 | exact | src/game/SPEditors/SPCreatureCameraBase.cpp:764 |
| SP::cCreatureCameraBase::SetCurrentPolarCoords | 0x00625560 | 0x00625590 | exact | src/game/SPEditors/SPCreatureCameraBase.cpp:824 |

**Camera mode switch and free camera**

- What the game does: SetCameraMode stores the mode. Mode 2 builds a surface orientation from the planet model and applies it. Other modes switch the cursor table to a flagged state, run the free camera update, and reset the camera's internal offsets. ToggleFreeCamera switches between the follow camera and a free (detached) camera. The free camera is updated by UpdateCamera_Free.
- What a mod could do: Switch the camera to a custom view for a cutscene, screenshot or trailer, or move it freely for debugging.
- Suggested Luau API: `game.camera.setMode(mode); game.camera.toggleFree(); ribosome.on('camera.modeChanged', fn)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Mode numbering is only partly known. The Activate and CalculateCameraToWorldMatrix bodies are in match/ slices and were not fully read. Read from decompiled code only; not tested in game.
- Ids and offsets to check in game: camera mode field mI1EC; flag g_1582786 / g_169defc (saved state); cursor table flag

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureCamera::SetCameraMode | 0x00d263d0 | 0x00d263d0 | complete-not-exact | src/game/SPGonzago/SPCreatureCamera.cpp:2454 |
| SP::cCreatureCamera::ToggleFreeCamera | 0x00d272e0 | 0x00d272e0 | exact | src/game/SPGonzago/SPCreatureCamera.cpp:2617 |
| SP::cCreatureCamera::UpdateCamera_Free | 0x00d21d90 | 0x00d21d90 | equivalent | src/game/SPGonzago/SPCreatureCamera.cpp:1813 |
| SP::cCreatureCamera::CalculateCameraToWorldMatrix | 0x00d26c90 | 0x00d26c90 | partial | match/slices/s00d26c90/s00d26c90.cpp |
| SP::cCreatureCamera::Activate | 0x00d26bb0 | 0x00d26bb0 | equivalent | match/slices/s00d26bb0/s00d26bb0.cpp |

**Creature camera input handling (mouse wheel, drag, keys)**

- What the game does: OnMouseWheel, OnMouseDown, OnMouseUp, OnMouseMove and OnKeyUp handle camera zoom, orbit and pan. OnMouseMove applies the drag delta. ApplyPlayerDeltas and ApplyPlayerRequests apply accumulated player input to the camera. SetCameraBehindAvatar puts the camera behind the avatar. OnMouseDown, OnMouseUp, OnMouseMove and OnMouseWheel route input to the camera when it is enabled. OnKeyDown passes keys on only when the window has no input capture and the asset browser is not busy. Key up goes straight through. OnFocusChange resets the input state when focus is lost. The mouse move and wheel handlers also post messages 0x52f180 with values 0x1c and 0x1d.
- What a mod could do: Remap zoom or orbit, add a key that snaps the camera behind the avatar, or make zoom limits per species. React to camera drags and zooms through the message, or remap input by hooking the handlers.
- Suggested Luau API: `ribosome.on('camera.mouseWheel', fn(delta))`
- Value / difficulty: medium / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Input routing relies on the game message system. Read from decompiled code only; not tested in game. The payload meanings 0x1c and 0x1d are inferred from which handler sends them. Not tested in game.
- Ids and offsets to check in game: input is routed through the camera's message handler; mouse button IDs are hashes Message ID 0x52f180 with payloads 0x1c (move) and 0x1d (wheel).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureCamera::OnMouseWheel | 0x00d20530 | 0x00d20530 | equivalent | src/game/SPGonzago/SPCreatureCamera.cpp:1441 |
| SP::cCreatureCamera::OnMouseDown | 0x00d217e0 | 0x00d217e0 | exact | src/game/SPGonzago/SPCreatureCamera.cpp:1675 |
| SP::cCreatureCamera::OnMouseUp | 0x00d20500 | 0x00d20500 | exact | src/game/SPGonzago/SPCreatureCamera.cpp:1434 |
| SP::cCreatureCamera::OnMouseMove | 0x00d25ac0 | 0x00d25ac0 | complete-not-exact | src/game/SPGonzago/SPCreatureCamera.cpp:2249 |
| SP::cCreatureCamera::OnKeyUp | 0x00d204e0 | 0x00d204e0 | exact | src/game/SPGonzago/SPCreatureCamera.cpp:1427 |
| SP::cCreatureCamera::ApplyPlayerDeltas | 0x00d27a70 | 0x00d27a70 | equivalent | src/game/SPGonzago/SPCreatureCamera.cpp:2626 |
| SP::cCreatureCamera::SetCameraBehindAvatar | 0x00d25ca0 | 0x00d25ca0 | equivalent | src/game/SPGonzago/SPCreatureCamera.cpp:2291 |
| SP::cCreatureCamera::HandleMessage | 0x00d213b0 | 0x00d213b0 | exact | src/game/SPGonzago/SPCreatureCamera.cpp:1552 |
| SP::cCreatureCameraBase::OnMouseDown | 0x006254f0 | 0x00625520 | exact | src/game/SPEditors/SPCreatureCameraBase.cpp:801 |
| SP::cCreatureCameraBase::OnMouseUp | 0x00624fb0 | 0x00624fe0 | exact | src/game/SPEditors/SPCreatureCameraBase.cpp:690 |
| SP::cCreatureCameraBase::OnMouseMove | 0x00625010 | 0x00625040 | exact | src/game/SPEditors/SPCreatureCameraBase.cpp:711 |
| SP::cCreatureCameraBase::OnMouseWheel | 0x006251f0 | 0x00625220 | exact | src/game/SPEditors/SPCreatureCameraBase.cpp:742 |
| SP::cCreatureCameraBase::OnKeyDown | 0x00624f20 | 0x00624f50 | exact | src/game/SPEditors/SPCreatureCameraBase.cpp:663 |
| SP::cCreatureCameraBase::OnFocusChange | 0x00624f90 | 0x00624fc0 | exact | src/game/SPEditors/SPCreatureCameraBase.cpp:683 |

**Camera collision with hills and ground**

- What the game does: ResolveHillCollisions and KeepCameraAboveGround move the camera back toward the avatar or lift it when it would go under the terrain. EnsureAvatarVisibility keeps the avatar on screen, and UpdateAvatarAlpha fades the avatar when the camera is close.
- What a mod could do: Change how aggressively the camera avoids terrain, or make the avatar stay visible in a custom map.
- Suggested Luau API: `game.camera.setMinHeight(y)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Read from decompiled code only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureCamera::ResolveHillCollisions | 0x00d26030 | 0x00d26030 | complete-not-exact | src/game/SPGonzago/SPCreatureCamera.cpp:2372 |
| SP::cCreatureCamera::KeepCameraAboveGround | 0x00d23320 | 0x00d23320 | equivalent | src/game/SPGonzago/SPCreatureCamera.cpp:2005 |
| SP::cCreatureCamera::EnsureAvatarVisibility | 0x00d20f00 | 0x00d20f00 | partial | src/game/SPGonzago/SPCreatureCamera.cpp:1548 |
| SP::cCreatureCamera::UpdateAvatarAlpha | 0x00d25e10 | 0x00d25e10 | complete-not-exact | src/game/SPGonzago/SPCreatureCamera.cpp:2327 |

**Audio anchor position for the camera**

- What the game does: GetAudioAnchorPosition returns the point the game uses for 3D sound (the listener) based on the camera position and facing.
- What a mod could do: Play sounds at the camera's listener position, or move the audio listener for a custom camera.
- Suggested Luau API: `game.camera.position(); game.camera.facing()`
- Value / difficulty: low / easy
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Read from decompiled code only; not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureCamera::GetAudioAnchorPosition | 0x00d21c50 | 0x00d21c50 | exact | src/game/SPGonzago/SPCreatureCamera.cpp:1765 |
| SP::cCreatureCamera::GetCurrentCameraPosition | 0x00d270a0 | 0x00d270a0 | equivalent | src/game/SPGonzago/SPCreatureCamera.cpp:2574 |
| SP::cCreatureCamera::GetCurrentCameraFacing | 0x00d271d0 | 0x00d271d0 | equivalent | src/game/SPGonzago/SPCreatureCamera.cpp:2596 |

### Input, cursors and click-to-move

Creature mode registers its cursors and input tunables at start.

**Creature mode cursor table and key triggers**

- What the game does: cCreatureModeInputStrategy::FUN_00f11ca0 turns on creature mode input: it adds a dev-menu sub, selects a trigger config (TriggerConfigWASD, with a French variant when the locale is fr-fr; the scenario mode config is set too), sets the UI machine to UIMachineScenarioMode, and registers 23 cursors by id and name (cursor-target, cursor-mate, cursor-heal, cursor-eat-fruit, cursor-eat-carcass, cursor_atk, cursor-evolve, cursor-validate, cursor_social, cursor_friend, cursor_socialNo, cursor-crg-addposse, cursor-crg-pickup, cursor-crg-putdown, cur_ClaimNest, cursor-crg-give, cursor-crg-throw, cursor-target-creature, cursor_skeleton2, cursor-talkto, cursor-talktoGoal, cursor-target-creature-friend, cursor-target-creature-enemy). It registers 26 message ids on the message server. FUN_00f11f90 undoes all of it.
- What a mod could do: Add or replace a creature cursor, bind keys for creature actions, or react to creature-mode input messages.
- Suggested Luau API: `game.cursors.add(name, id) ; ribosome.on('creature.cursorChanged', fn)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. Confirmed AddCursor calls with ids such as 0x514ab7b0 and the trigger config/UI machine setup in FUN_00f11ca0; the exact count of 23 cursors and the list of names were not recounted. Value overstated: cursor ids are not named and this is setup only, so a modder mostly gets the ability to add or retarget cursors.
- Ids and offsets to check in game: Trigger configs TriggerConfigScenarioMode, TriggerConfigWASD, TriggerConfigWASD_fr-fr; UI machine UIMachineScenarioMode; cursor ids 0x514ab7b0 and others; cursor name strings listed above; 26 message ids in kRegisteredMessageIds

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCreatureModeInputStrategy::FUN_00f11ca0 (enter) | 0x00f11ca0 | 0x00f11b80 | equivalent | src/game/SPGonzago/_at_00f10000.cpp:3564 |
| cCreatureModeInputStrategy::FUN_00f11f90 (leave) | 0x00f11f90 | 0x00f11e70 | equivalent | src/game/SPGonzago/_at_00f10000.cpp:3624 |
| cCreatureModeInputStrategy::FUN_00f11c30 | 0x00f11c30 | 0x00f11b10 | exact | src/game/SPGonzago/_at_00f10000.cpp:3547 |

**Creature-mode cursors and goal/acknowledgement effects**

- What the game does: Creature mode registers about twenty cursors by hash and name, for example cursor-target, cursor-mate, cursor-heal, cursor-eat-fruit, cursor-eat-carcass, cursor_atk, cursor-evolve, cursor-validate, cursor_social, cursor_friend, cursor_socialNo, cursor-crg-addposse, cursor-crg-pickup, cursor-crg-putdown, cursor-crg-give, cursor-crg-throw, cur_ClaimNest, and cursor-target-creature. These show when a given action is available under the mouse. SpawnAcknowledgementEffect spawns a visual effect when the player gives an order that is acknowledged. SpawnMovementGoalEffect spawns the goal marker effect where the avatar is sent.
- What a mod could do: Add a custom cursor for a new action, or replace an existing cursor image by name. Swap the acknowledgement or goal effect for a custom one.
- Suggested Luau API: `ui.cursor.register(name, image); ui.cursor.set(name)`
- Value / difficulty: low / easy
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. The cursor registration call is at SPCreatureInputStrategy.cpp:3863-3881, but the enclosing function was not confirmed from the TSV mapping to Init. Read from decompiled code only; not tested in game. Effect IDs were not read.
- Ids and offsets to check in game: cursor names: cursor-target, cursor-mate, cursor-heal, cursor-eat-fruit, cursor-eat-carcass, cursor_atk, cursor-evolve, cursor-validate, cursor_social, cursor_friend, cursor_socialNo, cursor-crg-addposse, cursor-crg-pickup, cursor-crg-putdown, cursor-crg-give, cursor-crg-throw, cur_ClaimNest, cursor-target-creature, cursor_skeleton2

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureModeInputStrategy::Init | 0x00d36940 | 0x00d36940 | exact | match/slices/s00d36940/s00d36940.cpp |
| SP::cCreatureModeInputStrategy::UpdateCursorStrategy | 0x00d311b0 | 0x00d311b0 | partial | - |
| `anonymous namespace'::SpawnAcknowledgementEffect | 0x00d2f940 | 0x00d2f940 | equivalent | src/game/SPGonzago/SPCreatureInputStrategy.cpp:2452 |
| SP::cCreatureModeInputStrategy::SpawnMovementGoalEffect | 0x00d30fb0 | 0x00d30fb0 | exact | src/game/SPGonzago/SPCreatureInputStrategy.cpp:2833 |

**Creature click-to-move and input tunables**

- What the game does: UpdateAvatarGoal and UpdateAvatarGoalKeyboard set the avatar's movement goal from a click or from keyboard keys. Click-to-move uses a click time limit, a minimum and maximum goal distance, and a stop radius. SpawnMovementGoalEffect shows the goal marker. DidDoubleClick decides whether a double click happened. LoadInputTunables (the ReloadTuning of the input strategy, at 00d30990) reads about twenty input values from the property list: movement distances, click-move time, pick box scale, camera distances for pick boxes, pick box speed and size, and a cone cosine for picking.
- What a mod could do: Change how far a click-to-move goal can be, change the double-click window, or add keyboard movement for a custom avatar. Tune how creatures are picked and moved in creature mode, for example bigger click targets or a different pick cone.
- Suggested Luau API: `game.input.setGoalRange(min, max); game.tuning.set('input.acceptKeyboard', false)`
- Value / difficulty: low / easy
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. The tunables are read through LoadInputTunables (00d30990). Read from decompiled code only; not tested in game. Property IDs are hashes whose names are not recovered.
- Ids and offsets to check in game: tunables: g_MoveGoalMinDist, g_MoveGoalMaxDist, g_StopMaxDistance, g_StopRadiusCap, g_ClickMoveTimeMs (uint, property 0xb895359e); accept-keyboard flag (property 0x1a28c84) property IDs: 0x175ae53, 0x175ae5d, 0x1a28c84 (bool accept keyboard), 0x24ca4c9, 0x2648458, 0x3d03d69, 0x48657b6, 0x368ba8f2, 0x275b79a, 0x275b79f, 0x35ebc26, 0xb895359e (uint click move time), 0x8a6f491 (uint), 0xca16adda, 0x38623218, 0x7a7e1c91 (pick box max scale), 0xc661855e (pick box min camera dist), 0x5c40bbb4 (max camera dist), 0xa117ef5b (min speed), 0xce9f3f71 (max speed), 0x90bd714c (max size), 0xcd1e526d (cone cos)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureModeInputStrategy::UpdateAvatarGoal | 0x00d31a70 | 0x00d31a70 | equivalent | src/game/SPGonzago/SPCreatureInputStrategy.cpp:2958 |
| SP::cCreatureModeInputStrategy::UpdateAvatarGoalKeyboard | 0x00d32330 | 0x00d32330 | equivalent | src/game/SPGonzago/SPCreatureInputStrategy.cpp:3108 |
| SP::cCreatureModeInputStrategy::DidDoubleClick | 0x00d30ee0 | 0x00d30ee0 | exact | src/game/SPGonzago/SPCreatureInputStrategy.cpp:2794 |
| SP::cCreatureModeInputStrategy::SpawnMovementGoalEffect | 0x00d30fb0 | 0x00d30fb0 | exact | src/game/SPGonzago/SPCreatureInputStrategy.cpp:2833 |
| `anonymous namespace'::CorrectPosition | 0x00d2eab0 | 0x00d2eab0 | exact | src/game/SPGonzago/SPCreatureInputStrategy.cpp:2360 |
| SP::cCreatureModeInputStrategy::ReloadTuning | 0x00d30990 | 0x00d30990 | exact | src/game/SPGonzago/SPCreatureInputStrategy.cpp:2760 |
| SP::cCreatureModeInputStrategy::UpdateCreaturePickBoxes | 0x00d342d0 | 0x00d342d0 | equivalent | match/slices/s00d33ec0/s00d33ec0.cpp |

### HUD and UI

The creature HUD, minimap, social meter and posse panel.

**Creature HUD: rollover, timer bar, display strategy**

- What the game does: ConsiderRolloverUpdate decides what the mouse is hovering over. cCreatureTimerBar (Init, Update, Shutdown, SetVisibility) draws a timer bar over a creature, for example for a social or fight timer. SetUIVisible and UpdateAfterEditor toggle the creature HUD and refresh it after an editor session. DrawLayer draws layers of the HUD. Activate and Deactivate set up and tear down the creature HUD. DoMessage handles UI messages: OnSelectItem chooses between a mode where the avatar is selected (camera control, creature effects) and another mode (recorder state, Seti effects). OnDisplayStrategyModal ends a modal when a specific message arrives.
- What a mod could do: Show a custom timer or progress bar over a creature, hide the creature HUD for screenshots, or change what the rollover shows. React to a UI selection, or open a custom modal in the creature HUD.
- Suggested Luau API: `ui.creatureTimerBar(creature, seconds); ui.setCreatureHudVisible(bool)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Read from decompiled code only; not tested in game. The DoMessage TSV address and the OnSelectItem body shown in the source are not clearly the same function, so the mapping should be checked.
- Ids and offsets to check in game: UI message IDs 0x287259f6 and 0x01788526 (modal end); recorder state call

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureDisplayStrategy::ConsiderRolloverUpdate | 0x00b6b4c0 | 0x00b6b5c0 | exact | src/game/SPGonzago/SPCreatureDisplayStrategy.cpp:969 |
| SP::cCreatureTimerBar::Update | 0x00d2bd00 | 0x00d2bd00 | equivalent | src/game/SPGonzago/SPCreatureDisplayStrategy.cpp:1028 |
| SP::cCreatureTimerBar::Init | 0x00d2bac0 | 0x00d2bac0 | exact | match/slices/s00d2bac0/s00d2bac0.cpp |
| SP::cCreatureTimerBar::Shutdown | 0x00d2bc60 | 0x00d2bc60 | exact | match/slices/s00d2aec0/s00d2aec0.cpp |
| SP::cCreatureTimerBar::SetVisibility | 0x00d2bc90 | 0x00d2bc90 | exact | match/slices/s00d2aec0/s00d2aec0.cpp |
| SP::cCreatureDisplayStrategy::SetUIVisible | 0x00d2c200 | 0x00d2c200 | exact | src/game/SPGonzago/SPCreatureDisplayStrategy.cpp:1157 |
| SP::cCreatureDisplayStrategy::UpdateAfterEditor | 0x00d2c000 | 0x00d2c000 | exact | src/game/SPGonzago/SPCreatureDisplayStrategy.cpp:1132 |
| SP::cCreatureDisplayStrategy::DrawLayer | 0x00d2dd20 | 0x00d2dd20 | equivalent | src/game/SPGonzago/SPCreatureDisplayStrategy.cpp:1728 |
| SP::cCreatureDisplayStrategy::Activate | 0x00d2cb10 | 0x00d2cb10 | equivalent | src/game/SPGonzago/SPCreatureDisplayStrategy.cpp:1386 |
| SP::cCreatureDisplayStrategy::Deactivate | 0x00d2cea0 | 0x00d2cea0 | complete-not-exact | src/game/SPGonzago/SPCreatureDisplayStrategy.cpp:1412 |
| SP::cCreatureDisplayStrategy::DoMessage | 0x00d2c570 | 0x00d2c570 | equivalent | src/game/SPGonzago/SPCreatureDisplayStrategy.cpp:1273 |
| OnDisplayStrategyModal | 0x00d2eb30 | 0x00d2eb30 | exact | src/game/SPGonzago/SPCreatureInputStrategy.cpp:2382 |

**Creature stage UI, minimap and ability buttons**

- What the game does: sInitUI builds the creature-stage UI and the minimap; sUpdateMinimap and UpdateMinimap refresh minimap icons; sAddMinimapIcons adds creature icons to it. The minimap layout is UI/CRG_Minimap. CreatureGUI builds the creature GUI objects. InitButtonTable creates the ability button table. Creature editor and creature game use 5 categories with base widget IDs 0x1012010 and 0x1012020. Tribe stage uses 3 categories with base IDs 0x1012060 and 0x1012050. SelectAbility asks the current user for its ability count (vtable slot 0xb0); indexes below the count call SP_UseAbility, the rest in tribe mode go to F_d1fe00.
- What a mod could do: Add custom minimap icons for a mod's creatures or events, or replace the minimap layout. Trigger an ability by index from Luau, or hook selection to add extra actions.
- Suggested Luau API: `ui.minimap.addIcon(noun, style) ; ui.layout.replace('UI/CRG_Minimap', path)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Widget names are from the layout setup code. Not tested in game. Table layout partly guessed from offsets.
- Ids and offsets to check in game: UI layout 'UI/CRG_Minimap'; widget names mbDisplayingEvolutionButton, sCreatureGameData, mAllPartsUnlockedColumn Base IDs 0x1012010, 0x1012020, 0x1012060, 0x1012050; slot 0xb0 of creature vtable; 0xd8 bytes table.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| sInitUI | 0x00d391d0 | 0x00d391d0 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4751 |
| sAddMinimapIcons | 0x00d3c3b0 | 0x00d3c360 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:5727 |
| sInitMinimap | 0x00b8c330 | 0x00b8c480 | equivalent | src/game/SPGonzago/SPCreatureModeStrategy.cpp:3920 |
| sUpdateMinimap | 0x00d425f0 | 0x00d425a0 | equivalent | src/game/SPGonzago/SPCreatureModeStrategy.cpp:7030 |
| CreatureGUI | 0x00d48b50 | 0x00d48b00 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:8141 |
| InitButtonTable | 0x00d48a00 | 0x00d489b0 | exact | src/game/SPGonzago/_at_00d40000.cpp:100 |
| FreeButtonTable | 0x00d48ae0 | 0x00d48a90 | exact | src/game/SPGonzago/_at_00d40000.cpp:130 |
| SelectAbility | 0x00d48b00 | 0x00d48ab0 | exact | src/game/SPGonzago/_at_00d40000.cpp:138 |

**Social values bar fill**

- What the game does: SocialValues::StartFillLeft computes a rate from a total and starts the social rainbow widget fill with color 0xff7bcc76.
- What a mod could do: Read the social bar fill rate, or change its color.
- Suggested Luau API: `ribosome.ui.socialBar(...)`
- Value / difficulty: low / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. UI-only. Not tested in game.
- Ids and offsets to check in game: Color 0xff7bcc76.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SocialValues::StartFillLeft | 0x00d9b0d0 | 0x00d9b030 | exact | src/game/SPGonzago/_at_00d90000.cpp:1899 |

**UI text tokens for species name and counts**

- What the game does: TranslateToken maps token hashes to UI text: a species profile name (from the profile's UI name) and signed or unsigned counts formatted as numbers. Unknown tokens produce an error string.
- What a mod could do: Add custom text tokens for mod UI, such as a species name or a count.
- Suggested Luau API: `ui.text.registerToken(name, fn)`
- Value / difficulty: low / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Only two token hashes are read; other tokens are in the code but not in this batch. Not tested in game.
- Ids and offsets to check in game: Token hashes 0x7142102a (species name), 0x4276d4e (signed count)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureTokenTranslator::TranslateToken | 0x00d48750 | 0x00d48700 | equivalent | src/game/SPGonzago/SPCreatureTokenTranslator.cpp:64 |

### Visuals and effects

Effects attached to creatures, mesh tinting, picking and hit wiggles.

**Visual effects attached to a creature by key**

- What the game does: creature_effect objects are pooled per instance and stored in a hash map keyed by a uint32. AllocateEffect creates one under a key, FindFirstEffect looks one up, DeleteEffect and EraseEffect remove it, and UpdateEffect runs its effect each frame. AttachEffect (TransferEffect) moves an effect from one instance to another. The effect object wraps a visual effect (cIVisualEffect) and a bone index.
- What a mod could do: Attach a visual effect (sparks, glow, smoke) to a creature bone by key, then remove it when the event ends, and move an effect from one creature to another.
- Suggested Luau API: `game.creature(c):attachEffect(key, effectName, bone)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Effect name to asset mapping is not read here. Not tested in game.
- Ids and offsets to check in game: Effect hash map (16 buckets, key uint32 to creature_effect*), creature_effect size 0xac, cIVisualEffect pointer, bone index

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::creature_instance_data::AllocateEffect | 0x009cb300 | 0x009cb230 | equivalent | src/game/SPCreatureAnim/creature_spore.cpp:1671 |
| nSPCreatureAnim::creature_instance_data::FindFirstEffect | 0x009cab60 | 0x009caa90 | exact | src/game/SPCreatureAnim/creature_spore.cpp:1471 |
| nSPCreatureAnim::creature_instance_data::DeleteEffect | 0x009cb460 | 0x009cb390 | exact | src/game/SPCreatureAnim/creature_spore.cpp:1716 |
| nSPCreatureAnim::creature_instance_data::TransferEffect | 0x009cb5a0 | 0x009cb4d0 | exact | src/game/SPCreatureAnim/creature_spore.cpp:1771 |
| nSPCreatureAnim::creature_instance_data::UpdateEffect | 0x009c9910 | 0x009c9840 | equivalent | src/game/SPCreatureAnim/creature_spore.cpp:1263 |
| nSPCreatureAnim::creature_effect::Init | 0x009caa40 | 0x009ca970 | exact | src/game/SPCreatureAnim/creature_spore.cpp:1438 |

**Creature effects, body-attached effects and overhead effects**

- What the game does: Creatures can create effects (CreateEffect, CreateAndStartEffect), attach effects to body parts (CreateBodyEffect, with variants), detach them (DetachBodyEffect) and destroy them all (DestroyAllBodyEffects, DestroyEffect). Overhead effects are created and started conditionally (CreateAndStartOverheadEffect, ConditionalOverheadEffect, OneShotOverheadEffect). ManageBodyEffects is the per-tick manager. Effect lookup is by ID in a hash table.
- What a mod could do: Add visual effects to a creature (for example a glow on a body part), show a one-shot overhead icon, or clear effects.
- Suggested Luau API: `game.creature.addBodyEffect(c, partName, effectId); game.creature.showOverhead(c, effectId)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Effect ID to visual mapping is not in this batch. Needs testing in game.
- Ids and offsets to check in game: Visual effect ID hash table (fixed hash map of cIVisualEffect, 4 buckets). Overhead effect IDs are passed by the caller.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::CreateEffect | 0x00c1d120 | 0x00c1d280 | complete-not-exact | src/game/SPGonzago/SPCreatureBase.cpp:14049 |
| SP::cSPCreatureBase::CreateAndStartEffect | 0x00c1d400 | 0x00c1d560 | exact | src/game/SPGonzago/SPCreatureBase.cpp:14127 |
| SP::cSPCreatureBase::CreateAndStartOverheadEffect | 0x00c1d460 | 0x00c1d5c0 | complete-not-exact | src/game/SPGonzago/SPCreatureBase.cpp:14145 |
| SP::cSPCreatureBase::ConditionalOverheadEffect | 0x00c1d5e0 | 0x00c1d740 | exact | src/game/SPGonzago/SPCreatureBase.cpp:14174 |
| SP::cSPCreatureBase::OneShotOverheadEffect | 0x00c11920 | 0x00c11a80 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:10156 |
| SP::cSPCreatureBase::CreateBodyEffect | 0x00c17c80 | 0x00c17de0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:12312 |
| SP::cSPCreatureBase::DetachBodyEffect | 0x00c12080 | 0x00c121e0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:10263 |
| SP::cSPCreatureBase::DestroyAllBodyEffects | 0x00c151b0 | 0x00c15310 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:11525 |
| SP::ManageBodyEffects | 0x00c16100 | 0x00c16260 | exact | src/game/SPGonzago/SPCreatureBase.cpp:11978 |
| SP::cSPCreatureBase::DestroyEffect | 0x00c17350 | 0x00c174b0 | complete-not-exact | src/game/SPGonzago/SPCreatureBase.cpp:12076 |

**Creature interaction and motive effects**

- What the game does: UpdateInteractionEffects picks an effect from the creature's interaction state (values 1 and 2 select effects 0xd8b86866 and 0xa01d381f). UpdateMotiveEffects shows a motive effect (0x57619fab) when the motive flag is set and the speed value is over 5. CreatureCitizenUpdate refreshes the interaction state and, in space mode, the citizen flag.
- What a mod could do: Change which effect plays for a given interaction or motive state, or add custom creature effects.
- Suggested Luau API: `ribosome.creature.setEffect(state, effectId)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Effect IDs are hashes; the effect content is in game data. Not tested in game.
- Ids and offsets to check in game: Effect IDs 0xd8b86866, 0xa01d381f, 0x57619fab, 0x62edba5, 0x62edba6, 0x6885174; creature field +0x98 (interaction state), +0xa4 (motive), +0x330 flag

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureView::UpdateInteractionEffects | 0x00e8be60 | 0x00e8be40 | exact | src/game/SPGonzago/SPCreatureView.cpp:563 |
| SP::cCreatureView::UpdateMotiveEffects | 0x00e8bf20 | 0x00e8bf00 | exact | src/game/SPGonzago/SPCreatureView.cpp:588 |
| SP::cCreatureView::CreatureCitizenUpdate | 0x00e8c070 | 0x00e8c050 | exact | src/game/SPGonzago/SPCreatureView.cpp:641 |
| SP::cCreatureView::HandleSimulationUpdate | 0x00e8c120 | 0x00e8c100 | exact | src/game/SPGonzago/SPCreatureView.cpp:669 |

**Creature mesh state in the world and per-bone update with color**

- What the game does: creature_mesh_instance_data::SetStateInWorld sets a mesh instance's state against the world. Update writes per-bone mesh data and takes a color or alpha set (r, g, b, a) and two flags, so the mesh's color and visibility can be driven per frame.
- What a mod could do: Tint a creature, or fade it, by passing color and alpha through the mesh update.
- Suggested Luau API: `game.creature(c):setTint(r, g, b, a)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Whether r, g, b, a are a tint or a glow is inferred from the argument names. Not tested in game.
- Ids and offsets to check in game: Mesh bone array (eastl vector), r, g, b, a floats, two flags

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::creature_mesh_instance_data::SetStateInWorld | 0x009c6440 | 0x009c6370 | exact | src/game/SPCreatureAnim/creature_mesh_spore.cpp:378 |
| nSPCreatureAnim::creature_mesh_instance_data::Update | 0x009c6fc0 | 0x009c6ef0 | equivalent | src/game/SPCreatureAnim/creature_mesh_spore.cpp:822 |
| eastl::vector<nSPCreatureAnim::creature_mesh_instance_data::mesh_data::bone,eastl::sp_vector_allocator>::DoInsertValues | 0x009c6a60 | 0x009c6990 | exact | src/game/SPCreatureAnim/creature_mesh_spore.cpp:670 |

**Ray-cast hit test against creature body parts**

- What the game does: HittestCreatureBodies (named RayCastParts in source) takes a ray origin and direction and tests it against a creature's body-part oriented boxes, returning the hit part index, the distance t, the hit point and the normal.
- What a mod could do: Find which body part a click or a projectile hit, and where, for custom selection or hit logic.
- Suggested Luau API: `game.creature(c):rayHit(origin, dir) -> part, t, point, normal`
- Value / difficulty: low / easy
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Box test details beyond the axis setup are not fully read. Not tested in game.
- Ids and offsets to check in game: Body box position and quaternion (mPos, mQuat on the owner), hit index, t, hit point, normal

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::HittestCreatureBodies | 0x009b6450 | 0x009b6320 | equivalent | src/game/SPCreatureAnim/creature.cpp:4368 |

**Gameplay phantom state for objects, keyed by a property**

- What the game does: Fn_00b48770 is entered when an object is added or removed from a phantom group. It finds the object's stored sub-object, checks that it is in the group list, and looks for the phantom property (hashed 'useGameplayPhantom', FNV-1 of that string, cached once). If the property is present, it records the stored object in a map. Mode 0 calls a helper with the flag (add or remove); mode 1 calls two helpers to remove it from the collision map.
- What a mod could do: Mark creatures or buildings as phantoms (no gameplay collision) from a script and clear it later. Useful for ghost or scripted objects.
- Suggested Luau API: `ribosome.objects.setGameplayPhantom(obj, true|false)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The helpers that do the actual phantom work (FUN_00b5a260, FUN_00b539e0, FUN_00b43710, FUN_00b47ee0) were not read, so what 'phantom' does in play is inferred from the name. A second copy of the same key is set near line 5751 in the same file. Not tried in the game.
- Ids and offsets to check in game: property string 'useGameplayPhantom' (FNV1_String8 seed 0x811c9dc5); sub-tags 0x0116dd1b and 0x01186577; flag 0xcf3b981d checked on the message node

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSim_s00b4_8110::Fn_00b48770 | 0x00b48770 | 0x00b48870 | equivalent | src/game/SPGonzago/_at_00b40000.cpp:4835 |

**Limb length and joint bound limits**

- What the game does: UpdateLength (the TSV names this row CheckAndResolveJointAgainstBounds) sets a limb joint's length from the model scale times 0.99, uses a 0.05 margin, and when there is an upper joint it measures from the nearest flagged block's skin tip toward the target. Joint GetOrientation and limb SetUIStateOfLimb give the joint's orientation and UI state. The limb structure constructor sets up the limb record.
- What a mod could do: Read the maximum reach of a limb. Clamp or inspect limb lengths. Detect a limb that is at its bound.
- Suggested Luau API: `game.creature.limbLength(limb) ; ribosome.on('editor.limbBoundHit', fn)`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The TSV name and the body at line 6255 disagree (the TSV says CheckAndResolveJointAgainstBounds, the body is UpdateLength), so the name is uncertain. The constants and branch logic come from the body. Code-read only; not tested in game.
- Ids and offsets to check in game: Constants in UpdateLength: scale 0.99, margin 0.05. Block flag 0x2d (foot) changes the length base to the model's F_7f9410 value.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorLimbJoint::CheckAndResolveJointAgainstBounds | 0x00486910 | 0x00486e10 | equivalent | src/game/SPBake/SPEditorManipulationUtilities.cpp:6255 |
| SP::cSPEditorLimbJoint::GetOrientation | 0x00488600 | 0x00488b00 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:6375 |
| SP::cSPEditorLimbStructure::SetUIStateOfLimb | 0x0048a580 | 0x0048aa80 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:6656 |
| SP::cSPEditorLimbStructure::cSPEditorLimbStructure | 0x00488850 | 0x00488d50 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:6402 |

**Skin radius and vertebra math**

- What the game does: GetExactSkinRadiusFromVertebra computes a skin radius from a model scale: scale x 0.378 x 0.7 x 1.2 x 0.707, with a floor of 0.04. GetSkinRadiusFromVertebra gives the radius in the other path, and GetSkinCenterFromVertebra gives the centre. FindNextVertebra walks to the next spine block.
- What a mod could do: Read the body radius a creature's spine block gives. Compute body dimensions for a scripted creature.
- Suggested Luau API: `game.creature.skinRadius(scale)`
- Value / difficulty: low / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Only GetExactSkinRadiusFromVertebra's body was read in full. Code-read only; not tested in game.
- Ids and offsets to check in game: Constants 0.37802768, 0.7, 1.2, 0.70710677, floor 0.04.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::EditorUtils::GetExactSkinRadiusFromVertebra | 0x004a5b70 | 0x004a6080 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:11344 |
| GetSkinRadiusFromVertebra | 0x004a5c00 | 0x004a6110 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:11365 |
| SP::EditorUtils::GetSkinCenterFromVertebra | 0x004a5d10 | 0x004a6220 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:11393 |
| SP::EditorUtils::FindNextVertebra | 0x004a5970 | 0x004a5e80 | exact | src/game/SPBake/SPEditorManipulationUtilities.cpp:11308 |

### Body data, file formats and export

Creature body definitions, model files and export helpers.

**Creature body definitions read from the blocks file (names, sounds, mass, bounds)**

- What the game does: ReadCreatureStaticDataFromFile and InitCreatureStaticDataFromResource load a creature's static data (one block per body part) from a text blocks file or a resource. Block keywords set each part's name, instance id, parent index, position, orientation, bounding box min and max, mass, scale, the foot, mouth and weapon sound ids, cap, deform channel, submesh index, left-handed flag, and Cal3D bone name and origin. Block commands cNumBlocksCommand, cParentIndexCommand and cBlockBlockCommand handle the structure. Baby variants get ' (baby)' appended to their name.
- What a mod could do: Change a creature's body part mass, bounding boxes, sound ids (footstep, mouth, weapon) or parent hierarchy, or add a new body part, by editing the blocks data.
- Suggested Luau API: `ribosome.creature.setBodyPart(id, {mass=..., soundIDFoot=...})`
- Value / difficulty: medium / medium
- Trust: Verified in code: the review read the cited source. InitCreatureStaticDataFromResource is complete but not byte-exact. Field meanings are from the keyword names. Not tested in game.
- Ids and offsets to check in game: BlockKeywords: name, instanceId, version, parentIndex, symmetricIndex, jointPosition, submeshIndex, leftHanded, cal3DBoneName, cal3DOrigin, position, effectsOrigin, orientation, bBoxMin, bBoxMax, mass, scale, soundIDFoot, soundIDMouth, soundIDWeapon, cap, deformChannel (strings at 0x01550fbc to 0x0155101c); header 'group blocks'; file name patterns '0x%08x!0x%08x.prop' and 'joint_b%d_n%d'

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::InitCreatureStaticDataFromBlocksFile | 0x009cd110 | 0x009cd040 | equivalent | src/game/SPCreatureAnim/creature_spore.cpp:2298 |
| nSPCreatureAnim::InitCreatureStaticDataFromResource | 0x009cbee0 | 0x009cbe10 | complete-not-exact | src/game/SPCreatureAnim/creature_spore.cpp:2074 |
| `anonymous namespace'::cNumBlocksCommand::Execute | 0x009cb9b0 | 0x009cb8e0 | exact | src/game/SPCreatureAnim/creature_spore.cpp:1911 |
| `anonymous namespace'::cParentIndexCommand::Execute | 0x009ccfe0 | 0x009ccf10 | exact | src/game/SPCreatureAnim/creature_spore.cpp:2265 |
| `anonymous namespace'::cBlockBlockCommand::Execute | 0x009cd040 | 0x009ccf70 | exact | src/game/SPCreatureAnim/creature_spore.cpp:2279 |
| `anonymous namespace'::cBlockBlockCommand::OnRegister | 0x009ca4b0 | 0x009ca3e0 | exact | src/game/SPCreatureAnim/creature_spore.cpp:1403 |

**Deform descriptions per context and per key**

- What the game does: cDeformSpecBlockCommand::Execute parses a deform spec block and stores its deform descriptions in a red-black tree keyed by an id. GetAvailableDeformsForContextTarget returns the list of deforms valid for a context target (a flags word, with a default key when certain bits are set). UpdateDeforms updates the deform values each frame, and DisableUnusedDeforms turns off deforms whose centroid key is not used.
- What a mod could do: Find which deforms (shape changes like bending or scaling) apply to a body part in a given context, or disable one for a creature.
- Suggested Luau API: `game.creature(c).deforms()`
- Value / difficulty: low / hard
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. Deform meaning per id is not named. The default key is a four-character code. Not tested in game.
- Ids and offsets to check in game: Context flag masks 0x101c03 and 0x100003, default key 0x746f6f72, deform id key (uint32), deform description vector per key

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::`anonymous namespace'::cDeformSpecBlockCommand::Execute | 0x009fcb30 | 0x009fca70 | exact | match/slices/s009fca70/s009fca70.cpp |
| nSPCreatureAnim::GetAvailableDeformsForContextTarget | 0x009a8560 | 0x009a8470 | exact | src/game/SPCreatureAnim/parts_caps.cpp:376 |
| nSPCreatureAnim::UpdateDeforms | 0x009be150 | 0x009be020 | equivalent | src/game/SPCreatureAnim/creature.cpp:6218 |
| nSPCreatureAnim::DisableUnusedDeforms | 0x0099d2e0 | 0x0099d1f0 | equivalent | src/game/SPCreatureAnim/animation.cpp:988 |
| eastl::rbtree<unsigned int,eastl::pair<unsigned int const ,eastl::vector<nSPCreatureAnim::deform_description,eastl::sp_vector_allocator> *>,eastl::less<unsigned int>,eastl::allocator,eastl::use_first<eastl::pair<unsigned int const ,eastl::vector<nSPCreatureAnim::deform_description,eastl::sp_vector_allocator> *> >,1,1>::find | 0x009a84f0 | 0x009a8400 | exact | match/slices/s009a84f0/s009a84f0.cpp |

**Creature export to XMF, blocks and skin mesh files**

- What the game does: ExportToXMFAndBlocks and ExportBakedModelToXMF write a model as an XMF file, with a dummy static skeleton and the baked mesh data, and write its block layout alongside. cBlockGeometryExporter.Export and ExportBakedMeshes collect the geometry for each block. ExportMeshBegin opens '<basename>.xmf' for writing and writes the header '<MESH VERSION="1000" NUMSUBMESH=n>', recording the submesh count and whether to write ASCII. The TSV names this row Init for the skin manager, but the body is the export helper. ExportCreatureBlocksFile writes a text file named from the base name with the .blocks suffix. It starts with a version line, the creature name, an isPlant flag, the root block index and the block count, then writes one block record per joint, with its index and node data. cExportHelper writes skin meshes to a text XML format. ExportSubmesh and ExportMeshAdd write mesh data with NUMTEXCOORDS, and naming helpers create joint names such as joint_rootnode_N, joint_bone_N, joint_connbone_N, joint_eenode_N, joint_fakenode_N, joint_rigblock_N. ExportSkeleton and ExportDummyStaticSkeleton are present but have empty bodies in this source.
- What a mod could do: Export a custom creature to standard model files for use in another tool, or as a sharing format for mods. Export a creature's mesh to a readable .xmf file for inspection or tools. Build a custom exporter on the same header. Read or write a creature's block layout as text. A mod could generate a rig layout or inspect a creature's blocks without the editor. Export a creature's mesh and skeleton to a file for a mod tool or a 3D program. The joint naming gives the bone map.
- Suggested Luau API: `creature.exportXmf(key, dir)`
- Value / difficulty: low / medium
- Trust: Name-only: the review took function names and signatures from the list and did not read the bodies. File format details beyond the names are not decoded in this batch. Not run in game. The TSV name for this row does not match the body. Only the header is in this function; the submesh writes are elsewhere. Code-read only; not tested in game. Only the header and block-record lines were read; the full per-block fields were not decoded. Empty ExportSkeleton body means the skeleton part of the export may not be written in this build. Not tested.
- Ids and offsets to check in game: file suffixes XMF and blocks; texture names from the _Diffuse, _NormalMap and _BakeInfoMap pattern Output '%ls.xmf'; header MESH VERSION=1000. file format: 'version N', 'name "..."', 'isPlant N', 'cal3DRootBlockIndex N', 'numBlocks N', then 'block N' records; joint names like joint_bone_N, joint_b*_n*, joint_rootnode_N Joint names (joint_rootnode_, joint_bone_, joint_connbone_, joint_eenode_, joint_fakenode_, joint_rigblock_) and XML attribute NUMTEXCOORDS.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::EditorUtils::ExportToXMFAndBlocks | 0x004629e0 | 0x00462eb0 | exact | src/game/SPBake/SPEditorExportUtilities.cpp:2017 |
| SP::EditorUtils::ExportBakedModelToXMF | 0x00466690 | 0x00466b60 | exact | src/game/SPBake/SPEditorExportUtilities.cpp:2765 |
| `anonymous namespace'::cBlockGeometryExporter::Export | 0x00464bb0 | 0x00465080 | exact | src/game/SPBake/SPEditorExportUtilities.cpp:2387 |
| `anonymous namespace'::cBlockGeometryExporter::ExportBakedMeshes | 0x00466e20 | 0x004672f0 | exact | src/game/SPBake/SPEditorExportUtilities.cpp:2863 |
| SP::EditorUtils::GetBakedCreatureMeshData | 0x0046de70 | 0x0046e340 | exact | src/game/SPBake/SPEditorExportUtilities.cpp:4880 |
| SP::cSPEditorSkinManager::Init | 0x00500880 | 0x00500910 | exact | src/game/SPBake/SPEditorSkinManager.cpp:979 |
| SP::EditorUtils::ExportCreatureBlocksFile | 0x0046e450 | 0x0046e920 | exact | src/game/SPBake/SPEditorExportUtilities.cpp:4954 |
| SP::EditorUtils::CreateExportCreatureModel | 0x0046c900 | 0x0046cdd0 | exact | src/game/SPBake/SPEditorExportUtilities.cpp:4485 |
| nSPSkinner::cExportHelper::ExportSubmesh | 0x00500920 | 0x005009b0 | exact | src/game/SPBake/SPSkinnerExportHelper.cpp:197 |
| nSPSkinner::cExportHelper::ExportMeshAdd | 0x00500ef0 | 0x00500f80 | exact | src/game/SPBake/SPSkinnerExportHelper.cpp:255 |
| nSPSkinner::cExportHelper::ExportSkeleton | 0x005002d0 | 0x00500360 | exact | src/game/SPBake/SPSkinnerExportHelper.cpp:138 |
| nSPSkinner::cExportHelper::ExportDummyStaticSkeleton | 0x005001c0 | 0x00500250 | exact | src/game/SPBake/SPSkinnerExportHelper.cpp:134 |

**Creature model file read/write (sporemodel XML and runtime chunks)**

- What the game does: ReadBinaryEditorModel (type hash 0x1a99b06b) reads the binary editor model. WriteRuntimeCreatureData writes a runtime creature chunk: magic 0xabb455b7, version 10, element, value, float and bone counts, an RLE payload (128 bytes), then the element, value, float and bone arrays. ReadRuntimeCreatureData reads the matching chunk. WriteResourceToStream writes an editor model as XML: a sporemodel root with formatversion 0x12, a properties block (modeltype, skineffect1-3, skineffectseed1-3, skincolor1-3, zcorpscore), and a blocks section where each blockref has a blockid, a transform (limbtype, position, orientation with rows, scale, musclescale, basemusclescale, weight), paint lists (paintid, paintregion, channel, color1, color2), child lists, handles and symmetry flags. The reader is a parser (cEditorModelParser::StartElement with XML attribute readers). ReadResource, WriteResource, ReadResourceFromStream and CreateResource provide the resource factory interface for this format.
- What a mod could do: Read the compiled runtime creature data that the game uses in play (elements, values, bones). Write a runtime creature for a modified model. Read a creature's parts, paint and skin from its file. Generate or edit creature files in a script (for example, to create a variant of a creature). Batch-edit many creatures.
- Suggested Luau API: `game.creature.runtimeData(key) -> {elements, values, floats, bones}`
- Value / difficulty: medium / hard
- Trust: Verified in code: the review read the cited source. Record layouts beyond the element size were not read. The writer in 004bfb20 is unnamed. Code-read only; not tested in game. Element list is from string literals; attribute types and the exact schema were not verified by a round trip. Parser error handling was not traced.
- Ids and offsets to check in game: Chunk magic 0xabb455b7, version 10; type hash 0x1a99b06b (binary editor model); 0x10-byte count header; RLE block size 0x80; element record size 0x8c. Root sporemodel, formatversion 0x12. Element names: properties, modeltype, skineffect1..3, skineffectseed1..3, skincolor1..3, zcorpscore, blocks (count attribute), blockref, blockid, transform, limbtype, row0..row2, position, orientation, userorientation(_row0..2), scale, musclescale, basemusclescale, weight, paintlist, paint, paintid, paintregion, channel, color1, color2, childlist, childid, symmetric, isasymmetric, snapped, handles, trianglepickorigin, triangledirection (list cut; the full list is in the review file).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::ReadBinaryEditorModel | 0x004bf9f0 | 0x004bff30 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:2095 |
| `anonymous namespace'::WriteRuntimeCreatureData | 0x004bf770 | 0x004bfcb0 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:2052 |
| `anonymous namespace'::ReadRuntimeCreatureData | 0x004bf430 | 0x004bf970 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:1984 |
| StreamWriter helper (unnamed) | 0x004bfb20 | 0x004c0060 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:2136 |
| SP::cSPEditorResourceFactory::WriteResourceToStream | 0x004bcc50 | 0x004bd190 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:1309 |
| SP::cEditorModelParser::StartElement | 0x004bdcd0 | 0x004be210 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:1522 |
| SP::cSPEditorResourceFactory::ReadResource | 0x004bc540 | 0x004bca80 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:1137 |
| SP::cSPEditorResourceFactory::WriteResource | 0x004bc620 | 0x004bcb60 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:1162 |
| SP::cSPEditorResourceFactory::ReadResourceFromStream | 0x004bc6d0 | 0x004bcc10 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:1183 |
| SP::cSPEditorResourceFactory::CreateResource | 0x004bc300 | 0x004bc840 | exact | src/game/SPBake/SPEditorResourceFactory.cpp:1069 |

**Material memory budget from properties**

- What the game does: cMaterialManager Update reads two integer properties (0x1a34e253 and 0xe1408308) from the app property list. The first is clamped to the second, and if it changed, the material state is rebuilt. This caps how many materials stay resident.
- What a mod could do: Raise or lower the resident material budget for performance tuning or for a low-memory mode.
- Suggested Luau API: `materials.setBudget(n)`
- Value / difficulty: medium / easy
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Property meaning is inferred from the clamp logic and the rebuild path. Effect on memory not measured.
- Ids and offsets to check in game: Property IDs 0x1a34e253 (budget) and 0xe1408308 (cap); a negative cap is ignored.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cMaterialManager::Update | 0x00712450 | 0x007124c0 | equivalent | src/game/SPEngine/SPGraphicsMaterialManager.cpp:2728 |

**Material lookup, state and instance access**

- What the game does: cMaterialManager stores materials keyed by ID (a locked hash map). Functions look up whether a material exists, get it, get several, get an instance, convert a compiled state to an ID, and create a material from a state.
- What a mod could do: Look up a material by ID, create a new material from a state, or check whether a custom material is loaded before using it on an object.
- Suggested Luau API: `local m = materials.get(id); materials.create(state)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Ownership and locking follow the game's own mutex; mod code must use the same path. Not tested.
- Ids and offsets to check in game: Material IDs (uint32). Compiled state as uint32.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cMaterialManager::HasMaterial | 0x00712ba0 | 0x00712c10 | exact | src/game/SPEngine/SPGraphicsMaterialManager.cpp:2900 |
| SP::cMaterialManager::GetMaterial | 0x00712c20 | 0x00712c90 | exact | src/game/SPEngine/SPGraphicsMaterialManager.cpp:2907 |
| SP::cMaterialManager::GetMaterialInstance | 0x00712d60 | 0x00712dd0 | exact | src/game/SPEngine/SPGraphicsMaterialManager.cpp:2942 |
| SP::cMaterialManager::GetIDFromCompiledState | 0x00712e10 | 0x00712e80 | equivalent | src/game/SPEngine/SPGraphicsMaterialManager.cpp:2959 |
| SP::cMaterialManager::CreateMaterialFromState | 0x00712f50 | 0x00712fc0 | equivalent | src/game/SPEngine/SPGraphicsMaterialManager.cpp:3000 |
| SP::cMaterialManager::GetIDFromMaterial | 0x0070e2c0 | 0x0070e330 | exact | src/game/SPEngine/SPGraphicsMaterialManager.cpp:1150 |

### Editor play mode (mom and baby test-drive)

Play mode is the editor's test-drive of a creature, not the creature stage proper, but it shares the creature code.

**Editor play mode: button actions, emotions and keyboard/mouse control**

- What the game does: HandleButton maps a large set of UI button IDs (0x3e99d94, 0x3e99d8c, 0x3fc431c and others) to baby action event IDs (mBabyActionEventIDs), baby emotion event IDs (mBabyEmotionEventIDs) and button indices, calls the editor's OnLayout, and resets record-state (KILL_SETI_REC / KILL_SETI_AT macros). Expansion-pack button ranges (0x4866b68 and others) go to HandleExpansionAnim. Button 0x44eec00 records an event via RecordEvent2(0xf9cd1d06, recorder state). Play-mode submode maps keys (W/A/S/D style codes and arrow-like codes, space) and mouse input to the creature: space wakes the creature and plays an emotion event, key codes mark movement directions (MarkKeyInputKeyDown), and HandleKeyInputMovement turns those into movement. Mouse down/move/up implement picking up the creature and throwing it (cursors named cursor-crg-pickup and cursor-crg-throw are registered in Init). Shutdown tears the submode down.
- What a mod could do: Hook any play-mode action button to run custom logic or add new emotions, or log which action the player chose. Read which event IDs go with which action. Remap or extend play-mode controls, add a key that triggers an emotion or action, make the creature react to a pickup or throw (for example, a bonus when it is thrown), or read whether the creature is currently being carried.
- Suggested Luau API: `ribosome.on('play.button', fn(id)) / ribosome.onPlayAction(fn(name)) mapping action names to these button IDs`
- Value / difficulty: low / medium
- Trust: Verified in code: the review read the cited source. Button ID meanings are inferred from the code shape only (no UI names in the source). Event ID meanings not confirmed. Not tested in game. Key codes are raw char codes from decompiled switch statements; exact W/A/S/D mapping and the pickup/throw state field not verified in game. HandleKeyInputMovement is a decompiler-reconstructed stub name (FUN_00639350).
- Ids and offsets to check in game: Button IDs 0x3e99d94, 0x3e99d8c, 0x3e99d88, 0x3e99de4, 0x3e99d90, 0x3e99e98, 0x3fc42e4, 0x3fc4300, 0x3fc4304, 0x3fc4310, 0x3fc4314, 0x3fc431c, 0x44eec00, 0x5b02188, 0x58b74e8, 0x7034070, 0x7034071; recorder event 0xf9cd1d06; event ID arrays mBabyActionEventIDs and mBabyEmotionEventIDs Space key plays anim 0x44859f9 and emotion event via mBabyEmotionEventIDs[0]; key codes 'W'/'h'/'&' (index 0), 'S'/'b'/'(' (index 2); cursors 0x3b360dc cursor-crg-pickup and 0x3b360e4 cursor-crg-throw; effects world 0x61c8236 'Movement Cursor Effects World'; click handling reads mIsPickingUp

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModeSubModeAction::HandleButton | 0x0063aa90 | 0x0063aa80 | exact | src/game/SPEditors/SPSubModeAction.cpp:1335 |
| SP::cSPPlayModeSubModeAction::HandleExpansionAnim | 0x00638a00 | 0x006389f0 | exact | src/game/SPEditors/SPSubModeAction.cpp:759 |
| SP::cSPPlayModeSubModeAction::HasRequiredPart | 0x00638e90 | 0x00638e80 | exact | src/game/SPEditors/SPSubModeAction.cpp:895 |
| SP::cSPPlayModeSubModeAction::OnKeyDown | 0x00639ec0 | 0x00639eb0 | exact | src/game/SPEditors/SPSubModeAction.cpp:1075 |
| SP::cSPPlayModeSubModeAction::OnKeyUp | 0x00638c90 | 0x00638c80 | exact | src/game/SPEditors/SPSubModeAction.cpp:834 |
| SP::cSPPlayModeSubModeAction::MarkKeyInputKeyDown | 0x006398f0 | 0x006398e0 | exact | src/game/SPEditors/SPSubModeAction.cpp:911 |
| SP::cSPPlayModeSubModeAction::HandleKeyInputMovement | 0x00639350 | 0x00639340 | equivalent | src/game/SPEditors/SPSubModeAction.cpp:907 |
| SP::cSPPlayModeSubModeAction::OnMouseUp | 0x00638750 | 0x00638740 | exact | src/game/SPEditors/SPSubModeAction.cpp:660 |
| SP::cSPPlayModeSubModeAction::OnMouseMove | 0x00638770 | 0x00638760 | exact | src/game/SPEditors/SPSubModeAction.cpp:670 |
| SP::cSPPlayModeSubModeAction::OnMouseDown | 0x00638ba0 | 0x00638b90 | exact | src/game/SPEditors/SPSubModeAction.cpp:801 |
| SP::cSPPlayModeSubModeAction::IsKeyInputKeyDown | 0x006389b0 | 0x006389a0 | exact | src/game/SPEditors/SPSubModeAction.cpp:746 |
| SP::cSPPlayModeSubModeAction::Shutdown | 0x00638ad0 | 0x00638ac0 | exact | src/game/SPEditors/SPSubModeAction.cpp:773 |
| SP::cSPPlayModeSubModeAction::Init | 0x00639bd0 | 0x00639bc0 | equivalent | src/game/SPEditors/SPSubModeAction.cpp:991 |

**Mom and baby creatures: add, toggle, sit state and wakeup**

- What the game does: Play mode tracks a mom creature and a set of babies. AddBaby and ToggleBaby add or switch baby creatures. SetBabySitState and SetAllBabySitState set sit states for babies. SetBabyPath gives a baby a path target. WakeupCreature wakes a sitting creature. SetMomCrouchAnimation and SetMomCelebrationAnim set mom's crouch and celebration animations, and GetHeightOffset returns the height offset used for placement. OnKeyDown and OnMouseDown route input to these actions.
- What a mod could do: Script the mom and babies: spawn an extra baby, make a baby walk to a spot, trigger the mom's celebration or crouch on an event, or read and change sit states during play mode.
- Suggested Luau API: `ribosome.playmode.addBaby(); ribosome.playmode.setBabySit(i, true); ribosome.on('playmode.key', fn)`
- Value / difficulty: medium / hard
- Trust: Verified in code: the review read the cited source. Play mode is the editor's test-drive, not the creature stage; SetBabyPath(id,x,y,z) and OnMouseDown/WakeupCreature were read and match. Other functions are match slices and were not read. Calling outside play mode may fault. Not tested in game.
- Ids and offsets to check in game: Bool property 0x61b67b6 (path separator flag, read via gPropList).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayMode::AddBaby | 0x0062c7e0 | 0x0062c810 | exact | match/slices/s0062c7e0/s0062c7e0.cpp |
| SP::cSPPlayMode::ToggleBaby | 0x0062c990 | 0x0062c9c0 | exact | match/slices/s0062bb40/s0062bb40.cpp |
| SP::cSPPlayMode::SetBabySitState | 0x0062aa90 | 0x0062aac0 | equivalent | src/game/SPEditors/SPPlayMode.cpp:1602 |
| SP::cSPPlayMode::SetBabyPath | 0x0062a230 | 0x0062a260 | equivalent | src/game/SPEditors/SPPlayMode.cpp:1420 |
| SP::cSPPlayMode::SetMomCrouchAnimation | 0x00628830 | 0x00628860 | exact | match/slices/s00627d50/s00627d50.cpp |
| SP::cSPPlayMode::SetMomCelebrationAnim | 0x00628780 | 0x006287b0 | exact | match/slices/s00627d50/s00627d50.cpp |
| SP::cSPPlayMode::GetHeightOffset | 0x00628a40 | 0x00628a70 | exact | match/slices/s00627d50/s00627d50.cpp |
| SP::cSPPlayMode::OnKeyDown | 0x00628af0 | 0x00628b20 | exact | match/slices/s00628af0/s00628af0.cpp |
| cSPPlayMode::OnMouseDown | 0x0062a7f0 | 0x0062a820 | exact | src/game/SPEditors/SPPlayMode.cpp:1568 |
| SP::cSPPlayMode::Init | 0x0062a3d0 | 0x0062a400 | equivalent | src/game/SPEditors/SPPlayMode.cpp:1470 |
| SP::cSPPlayMode::Shutdown | 0x0062c910 | 0x0062c940 | exact | match/slices/s0062c910/s0062c910.cpp |

**Walk creatures along path targets in play mode**

- What the game does: PlayModeCreature keeps a list of path targets. AddPathTarget appends or replaces a target. A per-frame update (FUN_0062cef0 at this address) counts down a wait timer, pops the next waypoint, and moves the creature by its movement and rotation speed. MoveTo with go=false stops the creature and saves its speed. With go=true, a follower can take the leader's path when the leader is walking. HandleCollision reacts to contact.
- What a mod could do: Give play-mode creatures scripted walk routes, pause them, or make one creature follow another. Could drive a mod's own cutscene or patrol.
- Suggested Luau API: `ribosome.creature.walkTo(handle, x, y, z); ribosome.creature.stop(handle)`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The per-frame update is partial, so its exact behaviour is not fully confirmed. Not tried in game.
- Ids and offsets to check in game: Path target type 1 = follow-type target. Creature data fields: mMovementSpeed, mRotationSpeed, mWaitAfter.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayMode_Creature::AddPathTarget | 0x0062ce00 | 0x0062ce30 | exact | src/game/SPEditors/SPPlayMode_Creature.cpp:252 |
| SP::cSPPlayMode_Creature::UpdateMovement | 0x0062cef0 | 0x0062cf20 | partial | src/game/SPEditors/SPPlayMode_Creature.cpp:289 |
| SP::cSPPlayMode_Creature::HandleCollision | 0x0062d0f0 | 0x0062d120 | equivalent | src/game/SPEditors/SPPlayMode_Creature.cpp:343 |

**Grid pathfinder for play-mode creatures**

- What the game does: cSPCasual_Path::FindPath searches a grid of nodes covering the play area, using an open list (GetBestOpenNode, RemoveFromOpenList, ExpandNode, FindPassableNeighbor). FindNode clamps a world position onto the grid and maps it to a node index. Nodes are not passable if blocked.
- What a mod could do: Ask for a route between two points in play mode, or check whether a point is reachable. A mod could draw the computed path for debugging.
- Suggested Luau API: `ribosome.playmode.findPath(x0, y0, x1, y1) -> { {x,y}, ... }`
- Value / difficulty: medium / medium
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. The grid is tied to the play-mode area; coordinates use the play-mode frame. Not tried in game.
- Ids and offsets to check in game: Grid width/length incr, starting offset, and 64-wide node grid (ix * 64 + iy).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPCasual_Path::FindPath | 0x0062e010 | 0x0062e040 | exact | src/game/SPEditors/SPPlayMode_Path.cpp:211 |

### Spawning

Creature-owned objects.

**Spawning a spear projectile and other creature-owned objects**

- What the game does: cGameNounManager::CreateNoun<cSpear> creates a spear noun, used for a thrown or ranged attack. Ranged attacks start through StartRangedAttack.
- What a mod could do: Create a projectile from a creature, or make creatures throw things.
- Suggested Luau API: `game.spawn.projectile(c, target, kind)`
- Value / difficulty: medium / hard
- Trust: Unchecked: the review did not read the source for this finding, so treat it as a lead. Projectile parameters are not read. Synth source file, so less readable. Needs testing in game.
- Ids and offsets to check in game: Noun manager CreateNoun template.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGameNounManager::CreateNoun<SP::cSpear> | 0x00c0fcd0 | 0x00c0fe30 | exact | match/synth/lookup_vcall_id_if_nonnull.cpp |
| SP::cSPCreatureBase::StartRangedAttack | 0x00c15470 | 0x00c155d0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:11651 |

### Not useful for mods

- Random template pick for an object kind: No functions and no address in the batch (FUN_00eef810 only exists in a lifted slice); nothing concrete to hook.
- Behavior records looked up from a resource by id: Vague: lifted slice code with unclear meaning ("records of 0xc4 bytes"), no sourced addresses to call, nothing a modder could use without more reverse engineering.
- Behavior debug tick is an empty stub: Empty stub (every case empty); nothing to use.
- Camera debug print: Camera debug print; nothing useful.
- Creature position and rect query helpers: Only skimmed by the first pass, mode values unidentified, low value.
- ZPR and debug mesh dumps: Debug ZPR dumps, low value, format not decoded.
- Creature hit boxes and pick boxes: Hit boxes and pick-box update for mouse picking; low value and partly editor.
- Creature-mode message handling and simulation update: Generic message routing and simulation update; nothing specific a modder would use (and the finding itself warns of per-frame cost).
- Banning mode, build mode and banned content toggles: Debug/banned-content toggles with unknown effect; nothing a modder could use.
- Build creature material info: Export material info; internal to editor export.
- Root rotation, lean into motion and tilt: Root rotation maths; CalcTiltAngle is a stub in the decompile, little to use.
- Register creature models, placeholders and baby creatures: Register models and export helpers for the build; hard and not a modder feature.
- Creature instance setup, hierarchy and bone grouping: Instance setup internals; low value and hard.
- Skin painting refresh and texture registration: Editor skin painting; partial mapping and low value.
- Skin skeleton and bone build: Skin skeleton build internals; low value.
- Empire and creature behavior: stimulus-driven posse and personality hooks: Vague: "hook pattern inferred" and only empty Tick functions named; nothing concrete.
- Play mode GIF capture and forced animation: Play-mode GIF capture in the editor; low value and hard to use from a script.
- Play-mode submode initialisation and cursors: Plumbing only (Init and cursors for play submodes).
- Action circles and creature citizens: Action circle containers; semantics unverified, no use identified.
- Collectable items unlock notice: Collectable unlock position maths; low value.
- Noun-to-noun and noun-to-creature collision callbacks: Collision callbacks only partly read; type ids unnamed.
- Combatant save data: Save format details only.
- Ranged attack effect spawn gated by lava height and terrain height: Lava height naming is a placeholder; effect semantics unclear; low value.
- Ranged attack teardown: Teardown only.
- Drama manager checks: Predicates whose bit meaning is inferred; internal checks only.
- Baby game event: Little recovered; trigger and save only.
- Drama event factory registration and creation: COM factory registration; needs undocumented factory layout.
- Teleport a creature: Source shows 0x00a047d0 is SetShown(int), not a teleport; the finding's body was never read and the name is contradicted by SPEditorAnimatedCreatureData.cpp:43 and SPCreatureView.cpp:235.
- Creature tuning properties read from the species property list: The cited 00c0af90 is cLocomotiveObject::GetFieldValues (a serializer), not a species property-list reader; 00c21bf0 has no source. Claim unsupported.
- Colour swatch lookup: Colour swatch lookup inside the trait classifier; nothing a modder can use on its own.
- Material and reference read/write: Low value, hard, internal material read/write; not usable from a script.
- Material script tuning entry defaults: Material script tuning defaults; internal engine defaults, no modding use.
- Shader compile at start-up and invalid-shader fallback: Shader compile/fallback internals; not creature-stage and not usable by modders.
- Creature first-target check: Editor play-mode first-target check; trivial helper.
- Avatar stimulus hook (unfinished): Marked unfinished in the finding itself; no behaviour to use.
- Posse save data: Posse save data serialization; nothing a modder can use safely.
- Animated arc meter with rounds (social rainbow): UI arc meter animation; cosmetic internals only.

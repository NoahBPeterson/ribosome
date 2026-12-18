## Creature animation and bodies

This part of Spore covers how creatures and models are animated and moved: the animation engine that plays clips on skeletons, the creature animation system that picks clips, blends them, fires sounds and effects from events, and drives gaits, plus the creature, animal and tribe code that issues movement and animation commands. The source shows many places where a mod could ask a creature to play a clip, read where its bones are, change how it walks, react to an animation event or tune how many creatures animate at once. Most of the engine-level entries are internal classes with no handle that scripts can reach yet, so the cheapest wins are the creature-level calls and the data-driven properties. The Play mode, editor and tribe entries run only in those modes.

Source paths are given as recorded in the reviewed findings, relative to the spore-decomp repository. "Verified" means the review opened the cited source; "name-only" and "unchecked" mean the claim rests on a function name or a first-pass reading.

### Best first

- **Play and query creature animations (0x00c12190, 0x00c0e040, 0x00c0e420):** `PlayAnimation`, `InterruptAnimation`, `GetCurrentAnimationGUID` and `IsIdling` are checked against the source, and one call lets a script drive a creature in the stage.
- **Movement commands (0x00c1c1d0, 0x00c1c5c0):** `MoveToPointAtSpeed` and `MoveToPointAndFacingAtSpeed` walk a creature to a point; one wrapper gives scripted escorts, cutscenes and test tools.
- **Animal attribute table (0x01334790):** alert state, herd, personality, colour, charm and egg fields are registered by name in one table, so one generic get/set helper covers all of them.
- **Model animation control (0x0073ac20, 0x0073b190, 0x0073b530):** start, loop, seek and weight an animation group on any model instance, with keys read from the model's own tables (0x00744790, 0x007447c0).
- **Bone and pose readback (0x0073d6b0, 0x00744a70):** read bone transforms, ids and parents to place effects at a hand or head; the output is matrix rows that need a conversion step.
- **Animation system tuning properties (0x00a0c690):** time scale, LOD thresholds and per-LOD creature caps are plain properties read each frame, so a property write may be enough.
- **Animation events from tracks (0x009a7f10, 0x009a6e60):** footstep and bite sound events pass through one dispatcher, which makes a single hook point for "creature made sound X".
- **Gait style weights (0x009b7b70):** one call sets a style weight for every gait group, which can make a creature walk, run or gallop on command.
- **Impulses on spatial objects (0x00b3dda0, 0x00b3dec0):** knock back or launch objects with plain vector arguments.
- **Named creature-stage triggers (0x00d389d0):** `RunCinematic` posts a hashed trigger name to the trigger manager; one function lets a mod fire or listen for game triggers such as avatar death.

### Playing animations on stage creatures

These entries cover the creature stage and the shared creature class: start, interrupt and query animations, react to animation ends, and queue animation goals.

**Playing, interrupting and querying creature animations (with or without target)**

- What the game does: PlayAnimation and PlayAnimationWithTarget start an animation, with or without a target, and PlayIdleAnimation starts an idle one. InterruptAnimation stops the current one. Queries include the current animation GUID, whether an animation is queued or playing, whether it is idling, and whether it is near its end. WaitForAnimEventOrEnd waits for an animation event or the end.
- What a mod could do: Play a chosen animation on a creature, wait for it to finish, or react to an animation event.
- Luau API suggested: `game.creature.playAnimation(c, animGuid); game.creature.currentAnimation(c); ribosome.on('creature.animEvent', fn(c, evt) end)`.
- Value / difficulty: high / medium. Access: call, read-field, event, hook.
- Trust: verified = code; function status: 2 equivalent, 8 exact, 1 complete-not-exact. Review: Merged with the target/interrupt finding (InterruptAnimationWithTarget calls InterruptAnimation then SP_AddSetAnimationTargetModifierB). Checked PlayAnimation(id, stopCurrent, slotArg): it remaps the id through a layer lookup, returns 0 if the layer is missing or the anim is already playing, and optionally stops the current one first. Data in the code: Animation GUIDs and anim IDs (kAnimNone is -1). Open points: Animation GUID to name mapping is not in this batch. Needs testing in game. Signature seen in source: PlayAnimation(uint32 id, bool stopCurrent, int slotArg). The id is a hashed animation id (0x00261faae style), mapped through the creature layer manager.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::PlayAnimation | 0x00c12190 | 0x00c122f0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:10305 |
| SP::cSPCreatureBase::PlayAnimationWithTarget | 0x00c14910 | 0x00c14a70 | exact | src/game/SPGonzago/SPCreatureBase.cpp:11220 |
| SP::cSPCreatureBase::PlayIdleAnimation | 0x00bc96a0 | 0x00bc9810 | exact | src/game/SPGonzago/SPCreatureBase.cpp:6110 |
| SP::cSPCreatureBase::InterruptAnimation | 0x00c12310 | 0x00c12470 | exact | src/game/SPGonzago/SPCreatureBase.cpp:10349 |
| SP::cSPCreatureBase::GetCurrentAnimationGUID | 0x00c0e040 | 0x00c0e1a0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:8750 |
| SP::cSPCreatureBase::IsIdling | 0x00c0e420 | 0x00c0e580 | exact | src/game/SPGonzago/SPCreatureBase.cpp:8895 |
| SP::cSPCreatureBase::AnimationNearFinished | 0x00c0e2c0 | 0x00c0e420 | complete-not-exact | src/game/SPGonzago/SPCreatureBase.cpp:8835 |
| SP::cSPCreatureBase::WaitForAnimEventOrEnd | 0x00c14ef0 | 0x00c15050 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:11429 |
| SP::cSPCreatureBase::InterruptAnimationWithTarget | 0x00c14990 | 0x00c14af0 | exact | src/game/SPGonzago/_at_00c14350_b.cpp:151 |
| SP::cSPCreatureBase::PlayAnimationWithTarget | 0x00c14940 | 0x00c14aa0 | exact | src/game/SPGonzago/_at_00c14940.cpp:55 |
| SP::cSPCreatureBase::DestroyBodyEffect | 0x00c15150 | 0x00c152b0 | exact | src/game/SPGonzago/_at_00c15150.cpp:11 |

**Animation-finished hooks for creatures**

- What the game does: Two SP::cSPCreatureBase::AnimationFinished entries forward directly to two handler functions. These are the callback points the creature's animation system uses when a clip ends; the two forwarded handlers live in other files.
- What a mod could do: Run code when a creature's animation clip finishes, for example to chain a custom animation or trigger an effect.
- Luau API suggested: `ribosome.on('creature.animationFinished', fn)`.
- Value / difficulty: low / medium. Access: hook, event.
- Trust: verified = code; function status: 2 exact. Review: Checked: both entries are one-line thunks forwarding to FUN_00c0e170 / FUN_00c0e2c0; meaning not decoded. Value lowered. Open points: Two entries with the same dev name; the forwarded handlers are in other files, not read here. Which clips trigger them is not traced.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::AnimationFinished | 0x00c123f0 | 0x00c12550 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:162 |
| SP::cSPCreatureBase::AnimationFinished | 0x00c12400 | 0x00c12560 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:166 |

**Animation event handling and control**

- What the game does: HandleAnimEvent dispatches animation events to the creature. UpdateAnimEventControl sets the event control mode, and Update_AnimationTarget and SetAnimationTarget keep a creature aimed at a target through an animation. Animation target modifiers are added with AddSetAnimationTargetModifier (two variants, one taking a target and one a position).
- What a mod could do: React to animation events such as hit frames, or set what a creature looks at or aims at during an animation.
- Luau API suggested: `ribosome.on('creature.animEvent', fn(c, eventId) end); game.creature.lookAt(c, target)`.
- Value / difficulty: medium / medium. Access: hook, event, call.
- Trust: verified = name-only; function status: 2 equivalent, 3 exact. Review: Not read: the cited source is "-". Judged from names only. Value lowered. Data in the code: Animation target counter field, weight value kCreatureFloatMax. Open points: Event ID meanings are not decoded. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::HandleAnimEvent | 0x00c1a110 | 0x00c1a270 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp |
| SP::UpdateAnimEventControl | 0x00c1a270 | 0x00c1a3d0 | exact | match/slices/s00c1a270/s00c1a270.cpp |
| SP::Update_AnimationTarget | 0x00c19ee0 | 0x00c1a040 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp |
| SP::AddSetAnimationTargetModifier | 0x00c0b510 | 0x00c0b670 | exact | src/game/SPGonzago/SPCreatureBase.cpp:7498 |
| SP::AddSetAnimationTargetModifier | 0x00c0b570 | 0x00c0b6d0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:7511 |

**Animation ids chosen by the AI**

- What the game does: AI code requests animations by hashed id from the creature: greet (0x5295983c), join posse (0xb225328f), an effect (0x33adb87), a stun interrupt (0x48601c0), and an epic attack animation chosen by PickAggressiveEpicAnimation (0xb27c9fde). Movement uses MoveToPointAtSpeed and PlayAnimation/InterruptAnimation calls on the creature.
- What a mod could do: Swap an animation for a creature by replacing the id a state requests; add a custom animation to a state; list the animations the AI uses.
- Luau API suggested: `creature.playAnimation(idHash, flags)`.
- Value / difficulty: low / medium. Access: hook, write-field, call.
- Trust: verified = code; function status: 3 exact, 1 equivalent. Review: Checked: many of the cited functions are generated return_const stubs returning a hashed animation id. Useful as a list of ids, not as hookable behaviour. Data in the code: Animation ids 0x5295983c, 0xb225328f, 0x33adb87, 0x48601c0, 0xb27c9fde (from PickAggressiveEpicAnimation, which returns 0xb27c9fde). Open points: Read from source only; not tested in game. Animation ids are hashes; the animation names are not in the source. The epic-animation dev_name label is the only name for 0xb27c9fde. The ids are constants only; use them as arguments to PlayAnimation.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::PickAggressiveEpicAnimation | 0x00d7a060 | 0x00d79fe0 | exact | match/synth/return_const.cpp |
| SP::GREET_AVATAR_Activate | 0x00d7c1f0 | 0x00d7c170 | equivalent | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:8505 |
| SP::STUN_Activate | 0x00d8a550 | 0x00d8a4c0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:13503 |
| FUN_00d8a660 | 0x00d8a660 | 0x00d8a5d0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:13517 |

**Start, stop and queue animation goals**

- What the game does: QueuedBlender keeps a pending goal, activates one by index, clears queued goals, stops a goal, and resets all goals. SetCreature binds the blender to a creature. Together they form the queue that plays animations on a creature.
- What a mod could do: Queue a specific animation on a creature from script, stop an animation, or clear a creature's queue.
- Luau API suggested: `creature.playAnim(animId, {blend=0.3}); creature.stopAnim(handle); creature.clearAnims()`.
- Value / difficulty: medium / hard. Access: call.
- Trust: verified = code; function status: 6 exact. Review: Checked Activate: guards index < 0x10, looks up mActive[i] then mCommands[v], uses offset 0xc8 (float) and status; internal class. Value lowered. Data in the code: Goal handles packed with packHandle and packGoalHandle. Open points: Handle lifetime and thread rules were not traced. Not tried in game. Uses raw offset 0xc8 on the command; header may be inexact.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| QueuedBlender_s00a0_0980::Activate | 0x00a00d50 | 0x00a00c90 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4160 |
| QueuedBlender::SelectPending | 0x00a006f0 | 0x00a00630 | exact | src/game/SPCreatureAnim/_at_00a00000.cpp:338 |
| AnimGoal::Stop | 0x00a00670 | 0x00a005b0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4093 |
| QueuedBlender::ResetAll | 0x00a007d0 | 0x00a00710 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4112 |
| QueuedBlender::SetCreature | 0x00a00910 | 0x00a00850 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4145 |
| QueuedBlender::Deactivate | 0x00a00f10 | 0x00a00e50 | exact | match/slices/s00a00980/s00a00980.cpp |

**Queued animation goals and the queued-to-active move**

- What the game does: QueuedBlender::QueuedToActive moves queued animation goals into the active set. packHandle and packGoalHandle pack a base value and an index into a handle integer (base shifted by 8 plus index plus 1), so a goal can be referenced by one number.
- What a mod could do: Queue an animation goal for a creature and reference it later by its handle, for scripted action sequences.
- Luau API suggested: `game.creature(c):queueAnimation(name) -> handle`.
- Value / difficulty: medium / hard. Access: call, read-field.
- Trust: verified = unchecked; function status: 3 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Goal stride 0xf0, goal field at 0xb4, handle packing (base << 8) + 1 + index. Open points: Handle format is from pack code only. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::queued_blender::QueuedToActive | 0x009ff040 | 0x009fef80 | exact | match/slices/s009feb30/s009feb30.cpp |
| nSPCreatureAnim::packHandle | 0x009fef70 | 0x009feeb0 | exact | src/game/SPCreatureAnim/queued_blender.cpp:114 |
| nSPCreatureAnim::packGoalHandle | 0x009fef90 | 0x009feed0 | exact | src/game/SPCreatureAnim/queued_blender.cpp:121 |

**Per-goal blend and speed fields**

- What the game does: Setters write typed fields on an AnimGoal, keyed by a goal handle: an int pair, a flag, a float, a scale of a float field, and a pair of ints. The match slices add more setters at offsets 0x70 to 0x88, 0x8C, 0xA0, 0xBC, 0xC8, 0xD8 and 0xDC. Each setter looks the goal up with FindGoalByHandle or ResolveGoalPair and writes only if found.
- What a mod could do: Change the blend weight, speed or flags of a currently playing animation without restarting it.
- Luau API suggested: `creature.setGoalWeight(goal, w); creature.scaleGoalSpeed(goal, k)`.
- Value / difficulty: medium / hard. Access: write-field, call.
- Trust: verified = unchecked; function status: 9 exact. Review: Not opened; judged only from the first-pass text. Data in the code: AnimGoal offsets 0x70 to 0x8C, 0xA0, 0xBC, 0xC8, 0xD0, 0xD4, 0xD8, 0xDC, 0xE0, 0xE8. Open points: What each offset means is inferred from the setter names. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SetGoalFieldE0 | 0x00a00180 | 0x00a000c0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:3909 |
| SetGoalFlagD4 | 0x00a002f0 | 0x00a00230 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:3927 |
| SetGoalFieldCC | 0x00a00340 | 0x00a00280 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:3942 |
| ScaleGoalFieldD0 | 0x00a003c0 | 0x00a00300 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:3962 |
| SetGoalFieldE8 | 0x00a00450 | 0x00a00390 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:3982 |
| SetGoalField8c | 0x009ffe80 | 0x009ffdc0 | exact | match/slices/s009ffa00/s009ffa00.cpp |
| SetGoalFieldA0 | 0x009ffee0 | 0x009ffe20 | exact | match/slices/s009ffa00/s009ffa00.cpp |
| SetGoalField70 | 0x009fff40 | 0x009ffe80 | exact | match/slices/s009ffa00/s009ffa00.cpp |
| SetGoalFieldBC | 0x00a00030 | 0x009fff70 | exact | match/slices/s009ffa00/s009ffa00.cpp |

### Look-at, body parts, IK and collision

Where a creature looks, where its body parts are, and how its bones are solved and tested for hits.

**Head look-at and body part reach**

- What the game does: Look-at is smoothed each tick (smoothHeadLook, SmoothLookAtPositionUpdate, LookAtUpdate). Body parts can be queried by name or index with GetBodyPartIndex, their positions and orientations read with GetBodyPartPosition and GetBodyPartPositionAndOrientation, and reach checked with CanReachPointWithBodyPart.
- What a mod could do: Make a creature look at something, read where its mouth or head is, or check whether a body part can reach a point (for example to eat or attack).
- Luau API suggested: `game.creature.bodyPartPos(c, 'mouth'); game.creature.canReach(c, bodyPart, point)`.
- Value / difficulty: medium / medium. Access: read-field, call.
- Trust: verified = code; function status: 4 equivalent, 1 exact, 2 complete-not-exact. Review: Opened 0x00c104d0: it is a pure head-turn angle helper (target vs. forward, clamped around 60 degrees), not a body-part reach query. Data in the code: Body part names and indices are looked up in QueryCreatureBodyParts. Smoothing constants are globals. Open points: Body part name table not read in this batch. Complete-not-exact in places. Needs testing in game. The first function is only a math helper; look-at state lives elsewhere in the cited list.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::smoothHeadLook | 0x00c104d0 | 0x00c10630 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:10001 |
| SP::cSPCreatureBase::SmoothLookAtPositionUpdate | 0x00c133d0 | 0x00c13530 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:10642 |
| SP::cSPCreatureBase::LookAtUpdate | 0x00c17de0 | 0x00c17f40 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:12362 |
| SP::cSPCreatureBase::GetBodyPartIndex | 0x00c17580 | 0x00c176e0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:12144 |
| SP::cSPCreatureBase::GetBodyPartPosition | 0x00c17a30 | 0x00c17b90 | complete-not-exact | src/game/SPGonzago/SPCreatureBase.cpp:12255 |
| SP::cSPCreatureBase::GetBodyPartPositionAndOrientation | 0x00c11b50 | 0x00c11cb0 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:10194 |
| SP::cSPCreatureBase::CanReachPointWithBodyPart | 0x00c175d0 | 0x00c17730 | complete-not-exact | src/game/SPGonzago/SPCreatureBase.cpp:12156 |

**IK solver: goal-driven bone solve, spine and constraints**

- What the game does: IKCreatureToGoals is the top-level IK pass that turns goals into bone rotations. It uses GoalState merge helpers (Reset, MergeThisBIdx, MergeChild), IkBonePair construction (aim and target bones with a weight and mode) and its coefficient builder, ReconstructSpineSpline rebuilds the spine as a spline, ApplyConstraintRotation applies a target rotation with a tangent and up vector, AccumulateReference blends reference bones by weight, and EnforceAltitudes keeps bones at a set height above the ground.
- What a mod could do: Add look-at or aim constraints to a creature's head or limbs, pin a bone to a point, or keep a creature from sinking into terrain by changing the altitude rule.
- Luau API suggested: `game.creature(c):ikConstraint(bone, target, weight)`.
- Value / difficulty: medium / hard. Access: hook, call, write-field.
- Trust: verified = unchecked; function status: 5 equivalent, 4 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Bone pair (aim and target bones, weight, mode), goal state, IK context, spine spline control points. Open points: IKCreatureToGoals and EnforceAltitudes have no source line in the batch, so only TSV rows are known. Solver numerics are not verified. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::IKCreatureToGoals | 0x009f4660 | 0x009f45a0 | equivalent | - |
| nSPCreatureAnim::EnforceAltitudes | 0x009e7510 | 0x009e7440 | equivalent | - |
| ReconstructSpineSpline | 0x009eddc0 | 0x009edcf0 | equivalent | src/game/SPCreatureAnim/ik_solver.cpp:791 |
| ApplyConstraintRotation | 0x009ec360 | 0x009ec290 | equivalent | src/game/SPCreatureAnim/ik_solver.cpp:626 |
| AccumulateReference | 0x009ed370 | 0x009ed2a0 | equivalent | src/game/SPCreatureAnim/ik_solver.cpp:729 |
| GoalState::Reset | 0x009e6740 | 0x009e6670 | exact | src/game/SPCreatureAnim/ik_solver.cpp:333 |
| GoalState::MergeChild | 0x009e67c0 | 0x009e66f0 | exact | src/game/SPCreatureAnim/ik_solver.cpp:369 |
| IkBonePair::Construct | 0x009e68f0 | 0x009e6820 | exact | src/game/SPCreatureAnim/ik_solver.cpp:445 |
| IkCreatureClear | 0x009e6c60 | 0x009e6b90 | exact | src/game/SPCreatureAnim/ik_solver.cpp:580 |

**Context target flags and mirroring for sagittal targets**

- What the game does: MirrorSagittalContextTarget copies a context-target record while mirroring its sagittal (left and right) part. EvaluateContextTargetQuery is the query that asks which context target applies. Context flags are the bits used by deform and event lookups.
- What a mod could do: Read which context (for example a bite, a grab or a look target) a creature is using, and mirror a target for the other side.
- Luau API suggested: none suggested in the findings.
- Value / difficulty: low / medium. Access: read-field, call.
- Trust: verified = unchecked; function status: 1 exact, 1 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Context target flags (uint32 pair) Open points: Context bit names are not mapped. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::MirrorSagittalContextTarget | 0x009b0280 | 0x009b0150 | exact | src/game/SPCreatureAnim/context.cpp:14 |
| nSPCreatureAnim::EvaluateContextTargetQuery | 0x009b2340 | 0x009b2210 | equivalent | match/slices/s009b2340/s009b2340.cpp |

**Closest body point and ray slab tests**

- What the game does: ClosestBodyPosition finds the closest point on a creature's collision body shapes to a query point and returns it. RaySlab is a ray against an axis-aligned slab test used for body picking.
- What a mod could do: Find where on a creature a projectile or tool would land, or pick a body part by ray.
- Luau API suggested: `creature.closestPoint(pos) -> point; sim.rayPickCreature(origin, dir)`.
- Value / difficulty: medium / medium. Access: call.
- Trust: verified = unchecked; function status: 2 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Body shape entries in a RigidBody with a quaternion. Open points: Equivalent, not exact. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cAnimatingCreature::ClosestBodyPosition | 0x00a04d20 | 0x00a04c60 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5485 |
| RaySlab | 0x00a02530 | 0x00a02470 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4575 |

**Animated creature attach point**

- What the game does: cAnimatedData::FUN_0059b390 takes the creature's position and orientation, rotates the offset (0, -1.5, 0.5) by the orientation, adds the position, and stores the result in fields 0x58 to 0x64. That looks like an attach point for an effect or a label.
- What a mod could do: Read the computed attach point of an animated creature, for example to put an effect above its head.
- Luau API suggested: `creature.attachPoint()`.
- Value / difficulty: low / medium. Access: read-field.
- Trust: verified = unchecked; function status: 1 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Offset (0, -1.5, 0.5). Output stored in mField58, mField5c, mField60. Open points: The purpose of the point is guessed from the offset. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cAnimatedData::FUN_0059b390 | 0x0059b390 | 0x0059b390 | exact | src/game/SPEditors/_at_0059acb0.cpp:110 |

**Body box and arrow debug drawing**

- What the game does: cAnimDebugDraw::Draw draws debug overlays for a viewer: body boxes built by BuildBoxVertices, arrows built from a base and direction, with colors chosen by a color mode and flags. DrawBodyBoxes draws the body boxes of a creature.
- What a mod could do: Show a creature's collision bodies or direction arrows while debugging a mod, with no custom rendering code.
- Luau API suggested: `game.anim.debugDraw({bodies=true, arrows=true})`.
- Value / difficulty: medium / easy. Access: call, hook.
- Trust: verified = unchecked; function status: 4 equivalent, 1 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Draw pass byte, colorMode int, viewer ref, flags int. Green used for arrows. Open points: Flag bits and the cheat or option that turns drawing on were not traced. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureAnimWorld::DrawLayer | 0x00a06d50 | 0x00a06c90 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6427 |
| BuildBoxVertices_00a02da0 | 0x00a02da0 | 0x00a02ce0 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4778 |
| DrawBodyBoxes_00a03f50 | 0x00a03f50 | 0x00a03e90 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5153 |
| FUN_00a03e80 | 0x00a03e80 | 0x00a03dc0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5133 |
| FUN_00a03da0 | 0x00a03da0 | 0x00a03ce0 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5117 |

### Model instances and the animation engine

The lower engine layer that every animated model uses: animation tables, per-group playback, blending, bones, morphs and pose jobs.

**List a model instance's animation ids**

- What the game does: cModelInstance::GetAnimationIDs reports the number of animations held by the model instance, from the difference between two pointers to 8-byte entries.
- What a mod could do: List the animation ids a creature or prop model exposes, so a mod can pick one to play.
- Luau API suggested: `model.animationIds(instance) -> list of ids`.
- Value / difficulty: low / easy. Access: read-field, call.
- Trust: verified = code; function status: 1 exact. Review: Corrected: 0x0073aba0 only returns the count (end-begin of 8-byte entries); it does not list IDs. Data in the code: Entry size 8 bytes; list begin and end at struct offsets 20 and 24. Open points: Read from code only. Only the count is recovered; the id values are read by the caller, which is not in this batch. The function returns a count only; the real ID list comes from cModelWorld::GetAnimationIDs (0x007447c0).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cModelInstance::GetAnimationIDs | 0x0073aba0 | 0x0073ac30 | exact | src/game/SPEngine/SmallFunctions.cpp:279 |

**List animations, their move-to times and ranges on a model**

- What the game does: The model world and instance expose the animation list (animation IDs and the move-to times for each), the number of animations and groups, and the time range of an animation group. These are read straight from the model's animation tables and can be used to discover what a model can do.
- What a mod could do: Build a menu of what a model can play, or validate an animation key before calling it, instead of hard-coding IDs.
- Luau API suggested: `game.model(h).anim.list() -> { {key, group, minTime, maxTime}, ... }`.
- Value / difficulty: high / easy. Access: call.
- Trust: verified = code; function status: 5 exact, 1 equivalent. Review: Checked GetAnimationMoveToTimes: it lives on cModelAnimData, takes (group id, dst buffer, bEnd) and copies entry keys (mKey) of that group; the bEnd flag skips the first mAnimFirstDeform entries. The "move-to times" are really animation keys. Data in the code: Outputs are int ID arrays and float min and max for a range (pointers passed in by the caller). Open points: The GetAnimationIDs source function reads the instance's table; the mapping from IDs to human-readable names is not in this batch. Not tried in game. Entry mKey values are animation keys, not times, despite the name; pass a null dst to get the count first.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cModelInstance::GetAnimationMoveToTimes | 0x0073abb0 | 0x0073ac40 | exact | src/game/SPEngine/SPGraphicsModelInstance.cpp:1754 |
| SP::cModelInstance::GetAnimationRange | 0x0073b6d0 | 0x0073b760 | equivalent | src/game/SPEngine/SPGraphicsModelInstance.cpp:2001 |
| SP::cModelWorld::GetAnimationMoveToTimes | 0x007447f0 | 0x00744870 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3560 |
| SP::cModelWorld::GetAnimationRange | 0x007449a0 | 0x00744a20 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3633 |
| SP::cModelWorld::GetNumAnimations | 0x00744790 | 0x00744810 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3532 |
| SP::cModelWorld::GetAnimationIDs | 0x007447c0 | 0x00744840 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3546 |

**Start, stop and weight an animation on a model (instance and world handle)**

- What the game does: cModelAnimData::SetActive looks up an animation group by index, finds the entry whose key matches, and applies it to the matching bindings with an animating flag, a time, and a loop flag. MoveToTime seeks a group to a time, SetWeight sets a group's blend weight, and Animate advances all bindings by dt. UpdateBinding does the per-binding step. In short, the instance plays, seeks and blends named animations itself.
- What a mod could do: Play a named animation on a creature or building from a script, loop or one-shot it, scrub to a time, fade a second animation in by raising its weight, or drive a custom pose layer.
- Luau API suggested: `game.model(h).anim.play(animKey, group, {loop=true, time=0}); game.model(h).anim.setWeight(animKey, group, w); game.model(h).anim.seek(animKey, group, t)`.
- Value / difficulty: high / medium. Access: call, message.
- Trust: verified = code; function status: 6 exact, 2 equivalent. Review: Merged with the AnimAction/MoveToTime/SetWeight finding. Checked: SetActive is cModelAnimData::SetActive(key, groupIdx, animating, t, loop) and the world-level cModelWorld::AnimAction (0x00744870) calls it on up to six instance slots with act = (flag==2||flag==0), loop = (flag==2), then sets bit 0x40000000 in the model flags. The handle-level wrapper is the easier hook target. Data in the code: Animation keys are integer ids; groups are indexed by int (mAnimGroups, mBindingIdx, mAnimOffset, mAnimCount); bindings carry mLoop and mInfo; time is float seconds. Open points: Keys and group indices must come from the model's own tables (see the animation-ID finding). Read from source only; not tried in game. Threading: the model world drives these during the frame, so calls from script need to be queued to the right point. AnimAction arguments: arga is the animation key, argd the group index; argb values other than 0 and 2 are not decoded. Only six instance slots are walked.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cModelInstance::SetActive | 0x0073ac20 | 0x0073acb0 | exact | src/game/SPEngine/SPGraphicsModelInstance.cpp:1775 |
| SP::cModelInstance::MoveToTime | 0x0073b190 | 0x0073b220 | exact | src/game/SPEngine/SPGraphicsModelInstance.cpp:1874 |
| SP::cModelInstance::SetWeight | 0x0073b530 | 0x0073b5c0 | equivalent | src/game/SPEngine/SPGraphicsModelInstance.cpp:1962 |
| SP::cModelInstance::Animate | 0x0073afb0 | 0x0073b040 | exact | src/game/SPEngine/SPGraphicsModelInstance.cpp:1853 |
| cModelAnimData::UpdateBinding | 0x0073af20 | 0x0073afb0 | equivalent | src/game/SPEngine/SPGraphicsModelInstance.cpp:1826 |
| SP::cModelWorld::AnimAction | 0x00744870 | 0x007448f0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3582 |
| SP::cModelWorld::MoveToTime | 0x00744900 | 0x00744980 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3601 |
| SP::cModelWorld::SetWeight | 0x00744950 | 0x007449d0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3617 |

**Global model animation time scale**

- What the game does: SetTimeScale writes a float at offset 0x11c of the model world. The value is stored on the world object and nothing else in this batch reads it, so its effect on playback speed depends on code outside this batch.
- What a mod could do: A slow-motion or fast-forward switch for all model animation, for example for a cinematic or a debug mode.
- Luau API suggested: `game.anim.setTimeScale(0.5)`.
- Value / difficulty: low / easy. Access: write-field, call.
- Trust: verified = code; function status: 1 exact. Review: Checked: SetTimeScale only writes a float at +0x11c of the object (pointer arg is 8 bytes into the object). No reader found, so effect is unconfirmed. Value lowered. Data in the code: Field offset 0x11c (float) on the model world, reached through the adjusted pointer (world + 8). Open points: Whether this scales all animation or only some models is not established by this batch; the reader of offset 0x11c is elsewhere. Needs checking before use. Not tried in game. Effect unconfirmed; the +0x11c offset comes from the function body, not a header.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cModelWorld::SetTimeScale | 0x00743950 | 0x007439d0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3109 |

**Read the bone transforms and pose of a model each frame**

- What the game does: The instance and world expose bone transforms (current and original pose), bone IDs and bone parents into caller buffers. Also deformation handles and the model's arena resource. This is the read path for skeleton state.
- What a mod could do: Find a creature's hand or head position for attaching effects, measuring reach, or aiming. Read the rest pose to compare against the animated pose.
- Luau API suggested: `game.model(h).bones() -> list of {name?, id, parent, pos, rot, scale}`.
- Value / difficulty: high / medium. Access: call.
- Trust: verified = code; function status: 2 equivalent, 4 exact. Review: Checked GetPoseTransforms: reads the skin matrices (mpSkin->mpMatrices) per bone, inverts them unless original is true, and writes rows into a cMDBoneTransform buffer; returns 0 if no skin. Matrix layout rather than position/quaternion. Data in the code: cMDBoneTransform arrays; bone count from GetNumBones; original vs current pose selected by a flag. Open points: Bone names are not returned by these calls, only IDs and parents, so a name mapping is needed. Transform layout (position, quaternion, scale order) should be checked before exposing. Not tried in game. Output is matrix rows (cMDBoneTransform), not position plus quaternion; the "current" pose is the inverse of the stored skin matrices.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cModelInstance::GetPoseTransforms | 0x0073d6b0 | 0x0073d730 | equivalent | src/game/SPEngine/SPGraphicsModelInstance.cpp:2728 |
| SP::cModelInstance::GetBoneTransforms | 0x00740550 | 0x007405d0 | equivalent | src/game/SPEngine/SPGraphicsModelInstance.cpp:3666 |
| SP::cModelWorld::GetBoneTransforms | 0x00744a40 | 0x00744ac0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3659 |
| SP::cModelWorld::GetPoseTransforms | 0x00744a10 | 0x00744a90 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3651 |
| SP::cModelWorld::GetBoneIDs | 0x00744a70 | 0x00744af0 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3667 |
| SP::cModelWorld::GetBoneParents | 0x00744aa0 | 0x00744b20 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3675 |

**Per-bone callbacks on an animated model**

- What the game does: SetBoneCallback stores a callback pointer and user data on the skin binding for one bone (or for every animated group when the index is -1), and also stores a bone name. The model world version forwards to the instance. These callbacks are the hook through which code can override or post-process a bone's transform each frame.
- What a mod could do: Procedural bone control (a head that tracks a target, a tail that sways, a weapon held to a hand). Needs a C callback, so from Luau it would go through a native bridge.
- Luau API suggested: `game.model(h).setBoneCallback(boneName, fn) (fn is run from the native side per frame)`.
- Value / difficulty: medium / hard. Access: hook, call.
- Trust: verified = unchecked; function status: 2 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Skin binding fields mCallback and mCallbackUserData; bone index int; bone name pointer. Open points: Callbacks run inside the animation update, so a Luau function would need a thread-safe native trampoline. The exact per-frame call site of the callback is not in this batch. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cModelInstance::SetBoneCallback | 0x0073b840 | 0x0073b8d0 | exact | src/game/SPEngine/SPGraphicsModelInstance.cpp:2045 |
| SP::cModelWorld::SetBoneCallback | 0x00744b10 | 0x00744b90 | exact | src/game/SPEngine/SPGraphicsModelManager.cpp:3699 |

**Multi-animation blender state**

- What the game does: cMultiBlender blends several animation interpolators. AnyAnimating (0x0075a6e0) returns true when any interpolator is still animating. F690 (0x0075a690, not byte-exact) advances all interpolators by a time step and resets a counter. The blender holds a weight sum, an add-weight, and a loop flag (mLooping).
- What a mod could do: Ask whether a model's animation blend is still running (for example, to wait before a follow-up action), or drive blend time from script.
- Luau API suggested: `game.animation.isBlending(modelHandle) -> bool`.
- Value / difficulty: medium / medium. Access: read-field, call.
- Trust: verified = unchecked; function status: 2 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Fields: mNumAnims, mAnimating[], mInterpolators with stride, mLooping, mFirstAdd. Open points: F690 is marked partial and the source line is not recovered, so its exact behavior is uncertain. Ownership of the blender (which model owns it) is not shown here. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cMultiBlender::AnyAnimating | 0x0075a6e0 | 0x0075a760 | exact | src/game/SPEngine/_at_00750000.cpp:639 |
| cMultiBlender::F690 (advance) | 0x0075a690 | 0x0075a710 | exact | match/slices/s0075a690/s0075a690.cpp |

**Multi-animation blender: per-animation weights, time and blend flags**

- What the game does: cMultiBlender holds a set of keyframe animations, each with an interpolator, a weight and a blend flag. SetInterpolatorAnim attaches an animation to an interpolator, SetWeight and SetIsBlending and SetIsAnimating set the blend state per animation, and SetTimeAll, AddTimeAll, SubTimeAll and ResetAll move all of them. UpdateBlend and RecalcWeights compute the final weights, and BlendPoses writes the blended pose into the output node array. SetFormatCallback sets the output layout.
- What a mod could do: Layer a custom animation on top of a creature's locomotion (for example an upper-body gesture), with a chosen weight and ramp, without replacing the base animation.
- Luau API suggested: `game.model(h).blender.addLayer(anim, {weight=0.4, blend=true})`.
- Value / difficulty: medium / hard. Access: call, write-field.
- Trust: verified = code; function status: 9 exact, 2 equivalent. Review: Checked source: 0x0075b540 is StartAnim(interp, anim) in the source, not SetInterpolatorAnim as the dev name says; SetWeight/SetAnimating/SetBlending take a KeyframeAnimation* and loop over interpolators. Internal engine class with no handle exposed to mods, so value lowered. Data in the code: Interpolator output array with stride 0x30 per node; keyframe interpolation per channel; blend and animating flags per animation index. Open points: The blender is internal to the animation system; using it safely needs the interpolator and keyframe handles, which are not exposed. Not tried in game. dev_name for 0x0075b540 does not match the source function name (StartAnim); the blender object is only reachable through internals.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cMultiBlender::SetInterpolatorAnim | 0x0075b540 | 0x0075b5c0 | exact | src/game/SPEngine/SPGraphicsMultiBlender.cpp:622 |
| SP::cMultiBlender::SetWeight | 0x0075b630 | 0x0075b6b0 | exact | src/game/SPEngine/SPGraphicsMultiBlender.cpp:658 |
| SP::cMultiBlender::SetIsAnimating | 0x0075b6e0 | 0x0075b760 | exact | src/game/SPEngine/SPGraphicsMultiBlender.cpp:692 |
| SP::cMultiBlender::SetIsBlending | 0x0075b790 | 0x0075b810 | exact | src/game/SPEngine/SPGraphicsMultiBlender.cpp:724 |
| SP::cMultiBlender::SetTimeAll | 0x0075a7d0 | 0x0075a850 | exact | src/game/SPEngine/SPGraphicsMultiBlender.cpp:278 |
| SP::cMultiBlender::SubTimeAll | 0x0075a780 | 0x0075a800 | exact | src/game/SPEngine/SPGraphicsMultiBlender.cpp:265 |
| SP::cMultiBlender::SumWeight | 0x0075a820 | 0x0075a8a0 | exact | src/game/SPEngine/SPGraphicsMultiBlender.cpp:291 |
| SP::cMultiBlender::ResetAll | 0x0075b410 | 0x0075b490 | exact | src/game/SPEngine/SPGraphicsMultiBlender.cpp:575 |
| SP::cMultiBlender::UpdateBlend | 0x0075ca60 | 0x0075cae0 | equivalent | src/game/SPEngine/SPGraphicsMultiBlender.cpp:907 |
| SP::cMultiBlender::Update | 0x0075d440 | 0x0075d4c0 | exact | src/game/SPEngine/SPGraphicsMultiBlender.cpp:1028 |
| SP::cMultiBlender::BlendPoses | 0x0075aa30 | 0x0075aab0 | equivalent | src/game/SPEngine/SPGraphicsMultiBlender.cpp:385 |

**Animation notify and blend output hooks**

- What the game does: cModelAnimData::Notify walks the blend bindings for a model. For each binding with a blender it calls a virtual method on the blender and then a NotifyAdd, and for the second binding set it stores the blender into an info slot and either finishes the notify or allocates one. This is the per-frame point where animation output is pushed to listeners.
- What a mod could do: A place to read the blended result of an animation each frame, or to react when a blend finishes, if the notify payload can be decoded.
- Luau API suggested: `ribosome.on('model.animNotify', fn) (only if the payload is decoded)`.
- Value / difficulty: low / hard. Access: hook.
- Trust: verified = unchecked; function status: 1 exact, 1 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: cNotifyOther field mField40; cAnimBinding fields mBlender, mInfo. Open points: The payload layout and what the listeners do with it are not decoded in this batch, so the event cannot be exposed as a named event yet. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cModelAnimData::Notify | 0x0073bab0 | 0x0073bb40 | exact | src/game/SPEngine/SPGraphicsModelInstance.cpp:2114 |
| cModelAnim::AnimCollect | 0x0073c780 | 0x0073c800 | equivalent | src/game/SPEngine/SPGraphicsModelInstance.cpp:2421 |

**Extra pose transform applied to skeleton jobs**

- What the game does: FUN_00798d30 (0x00798d30) runs a pose job. It uses a pose override if one is passed (else pJob[2]). If the global gHasExtraPoseTransform is set, it passes gExtraPoseTransform as an extra matrix to the pose routine. Skeletons with type 0x30 go to FUN_00796ed0 (0x00796ed0), others to FUN_00796910, or to FUN_00797a20 when DAT_01634370 is set. After the pose, it clears gHasExtraPoseTransform. So a one-shot extra transform is applied to the next pose.
- What a mod could do: Apply a one-frame extra transform (offset, rotation) to a skeleton's pose, for procedural recoil, look-at, or head tilt, without replacing the animation.
- Luau API suggested: `game.animation.nudgeNextPose(skeleton, matrix) (one-shot); ribosome.hook(0x00798d30, fn) to change the pose input`.
- Value / difficulty: medium / medium. Access: write-field, hook, call.
- Trust: verified = code; function status: 2 equivalent, 1 exact. Review: Checked FUN_00798d30: uses gExtraPoseTransform when gHasExtraPoseTransform is set; the clear-after-pose step is beyond the lines read. Mostly a rendering internal; value lowered. Data in the code: Globals gHasExtraPoseTransform (flag), gExtraPoseTransform (matrix), gPoseTransform, DAT_01634370 and DAT_01634374 (alternate pose path). Skeleton type field at offset 0x10 of the skeleton (value 0x30 selects the alternate pose). Open points: The flag clears after one job, so a per-frame effect would need to set it every frame. The skeleton-type meaning of 0x30 and the alternate path are inferred from the code only. Threading: pose jobs may run on worker threads. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| pose job dispatch (FUN_00798d30) | 0x00798d30 | 0x00798df0 | equivalent | src/game/SPEngine/_at_00790000.cpp:2575 |
| FUN_00796ed0 (skeleton type 0x30 pose) | 0x00796ed0 | 0x00796f90 | equivalent | src/game/SPEngine/_at_00790000.cpp:1181 |
| FUN_00796650 (stub handle release) | 0x00796650 | 0x00796710 | exact | src/game/SPEngine/_at_00790000.cpp:776 |

**Morph (blend-shape) weights and CPU blend models**

- What the game does: A morph model keeps a weight list for its morph targets (sum, bounds, collect materials, copy). CreateCPUBlendModel builds a CPU-blended model from morph channels, and cMorphDynamicDrawFactory::Create makes the dynamic draw object. The morph draw implementation dispatches the blended mesh each frame.
- What a mod could do: Drive facial or body morph targets from script (a smile, a squash), or read the morph sum to know how deformed a model is.
- Luau API suggested: `game.model(h).morph.set(channel, w)`.
- Value / difficulty: medium / hard. Access: call, write-field.
- Trust: verified = unchecked; function status: 2 exact, 3 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Morph weight arrays (per channel float); channel material list. Open points: Channel names and which weights a game actually drives are not in this batch. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cMorphDynamicDrawFactory::Create | 0x007585c0 | 0x00758640 | exact | src/game/SPEngine/SPGraphicsMorphModel.cpp:655 |
| SP::CreateCPUBlendModel | 0x00759280 | 0x00759300 | equivalent | src/game/SPEngine/SPGraphicsMorphModel.cpp:860 |
| MorphWeightList::Sum | 0x00759e80 | 0x00759f00 | exact | src/game/SPEngine/SPGraphicsMorphModel.cpp:923 |
| MorphWeightList::Bounds | 0x0075a420 | 0x0075a4a0 | equivalent | src/game/SPEngine/SPGraphicsMorphModel.cpp:1104 |
| SP::`anonymous namespace'::cMorphDrawImpl::Dispatch | 0x0075a260 | 0x0075a2e0 | equivalent | src/game/SPEngine/SPGraphicsMorphModel.cpp:1060 |

**CTrack keyframe evaluation (value interpolation)**

- What the game does: CTrack::SetKey (0x007ef450) accepts only key ID 0x101 and stores a min and max pair. CTrack::Eval (0x007ef480) computes value = min + (max - min) * t, a linear blend over a normalized parameter t. Slot0..Slot3 (0x007ef2a0 through 0x007ef3a0) are the per-frame callbacks that drive it.
- What a mod could do: Drive a numeric effect parameter over time (fade, pulse, sweep) from a script-defined track, or read the blend result for a custom effect.
- Luau API suggested: `local track = effects.track{ min=0, max=1, key=0x101 }; track:eval(t)`.
- Value / difficulty: low / easy. Access: call, write-field.
- Trust: verified = unchecked; function status: 4 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Key ID 0x101 (min and max values). Interpolation is linear only. Open points: The code shows only one key type and a linear blend. Whether this is the main animation path for effects is unknown. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CTrack::SetKey | 0x007ef450 | 0x007ef510 | exact | src/game/SPEngine/_at_007e0000.cpp:458 |
| CTrack::Eval | 0x007ef480 | 0x007ef540 | exact | src/game/SPEngine/_at_007e0000.cpp:467 |
| CTrack::Slot0 | 0x007ef2a0 | 0x007ef360 | exact | src/game/SPEngine/_at_007e0000.cpp:385 |
| CTrack::Slot2 | 0x007ef370 | 0x007ef430 | exact | src/game/SPEngine/_at_007e0000.cpp:426 |

**Animation curve sampling**

- What the game does: Curve1c58::Sample, Curve3c44::Sample, Curve1c1c::Sample and Curve760::CopyInto evaluate and copy animation curves over time.
- What a mod could do: Little direct use; sampling is internal.
- Luau API suggested: none suggested in the findings.
- Value / difficulty: low / medium. Access: call.
- Trust: verified = unchecked; function status: 3 exact. Review: Not opened; judged only from the first-pass text. Open points: Internal math helpers. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Curve3c44::Sample | 0x009dcc50 | 0x009dcb90 | exact | match/slices/s009dc760/s009dc760.cpp |
| Curve1c58::Sample | 0x009dd0c0 | 0x009dd000 | exact | match/slices/s009dc760/s009dc760.cpp |
| Curve1c1c::Sample | 0x009dd440 | 0x009dd380 | exact | match/slices/s009dc760/s009dc760.cpp |

**Pose blending and gait step length**

- What the game does: Blend9::Pos and Blend9::All blend pose values by a time factor. BlendQ::All does the same for quaternions. pose_bone_set::Refresh refreshes the bone set for a pose elapsed time, and gait_record::CalcGaitStepLength gives the step length of a gait record.
- What a mod could do: Read the step length of a gait record, or hook pose refresh to adjust blended poses.
- Luau API suggested: `creature.gaitStepLength()`.
- Value / difficulty: low / medium. Access: read-field, hook.
- Trust: verified = unchecked; function status: 4 exact, 2 equivalent. Review: Not opened; judged only from the first-pass text. Open points: Value of the low importance for modders, mostly internal. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Blend9::Pos | 0x009dba20 | 0x009db960 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:4483 |
| Blend9::All | 0x009dc410 | 0x009dc350 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:4507 |
| BlendQ::All | 0x009dc4f0 | 0x009dc430 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:4532 |
| nSPCreatureAnim::pose_bone_set::Refresh | 0x00a06600 | 0x00a06540 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6335 |
| nSPCreatureAnim::gait_record::CalcGaitStepLength | 0x009dbd50 | 0x009dbc90 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:4492 |
| nSPCreatureAnim::gait_record::Set | 0x009dbe10 | 0x009dbd50 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:4501 |

**Per-body animation blend with weight and mirroring**

- What the game does: EvaluateAnimationBodyState takes a weight, a creature instance, and an animation set. It skips zero-weight states, decides whether the state is mirrored from its flags, and accumulates per-body blends (up to 255 bodies) with unitized-quaternion handling.
- What a mod could do: Scale how strongly one animation drives the body (for example to exaggerate a motion), or force a mirrored pose.
- Luau API suggested: `ribosome.hook('nSPCreatureAnim::EvaluateAnimationBodyState', fn)`.
- Value / difficulty: medium / hard. Access: hook, write-field.
- Trust: verified = unchecked; function status: 3 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: AnimState mFlags bits (bit 0 mirror-capable, bit 1 mirror-off), blend weight, body count 255. Open points: The flag bit meanings come from the branch logic only. Hooking a per-frame function has a cost. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::EvaluateAnimationBodyState | 0x0099d460 | 0x0099d370 | equivalent | src/game/SPCreatureAnim/animation.cpp:1070 |
| nSPCreatureAnim::DisableUnusedDeforms | 0x0099d2e0 | 0x0099d1f0 | equivalent | src/game/SPCreatureAnim/animation.cpp:988 |
| nSPCreatureAnim::QuatRotate | 0x0099c1a0 | 0x0099c0b0 | equivalent | src/game/SPCreatureAnim/animation.cpp:708 |

### Animation events, effects, sound and feedback

Events embedded in animation tracks fire sounds and effects. These entries read or react to them.

**Animation-track events trigger sounds and effects on creatures**

- What the game does: EvaluateAnimEvents walks trigger frames of each animation layer and channel, then ProcessEventList and DispatchCreatureEvent resolve the event's location (body, bone, position, rotation, scale) and call HandleEventType. HandleEventType masks the event type with 0x20007; mode 0 plays a named sound at the body position, allocates a creature_effect and stores the event data on it. Other modes spawn effects.
- What a mod could do: React to a creature's footstep, bite or other animation sound event; replace or add sounds per animation event; trigger extra effects when a named event fires.
- Luau API suggested: `ribosome.on('creature.anim_event', function(e) ... end) with e.name, e.body, e.creature; game.creatures.playSound(name, creature, body)`.
- Value / difficulty: medium / hard. Access: hook, event, read-field.
- Trust: verified = code; function status: 3 equivalent, 1 exact. Review: Checked EvaluateAnimEvents head: walks trigger frames per layer and channel. HandleEventType and later steps not read. Data in the code: eventType mask 0x20007, bit 10 selects a flag passed to sound playback, creature_effect fields EventTypeAndFlags, EventData0I, EventSourcePosFlags, source_pos_creature, RetailCreatureInstanceView offsets +0x2a8 (event condition 4CC) and +0x17a0 (effects table) Open points: Only mode 0 (sound) was traced in detail; other modes not fully read. PlaySound and PlayFootstep are declared here but their bodies are outside this batch. Read from code only; not exercised in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EvaluateAnimEvents | 0x009a7f10 | 0x009a7e20 | equivalent | src/game/SPAudio/eapdsymbolmanager.cpp:1001 |
| DispatchCreatureEvent | 0x009a7810 | 0x009a7720 | equivalent | src/game/SPAudio/eapdsymbolmanager.cpp:784 |
| ProcessEventList | 0x009a7d90 | 0x009a7ca0 | exact | src/game/SPAudio/eapdsymbolmanager.cpp:943 |
| HandleEventType | 0x009a6e60 | 0x009a6d70 | equivalent | src/game/SPAudio/eapdsymbolmanager.cpp:506 |

**Read typed animation event data (int and float) from event records**

- What the game does: GetEventDataAs32Bits and GetEventDataAsFloat read a value out of an animation event record, choosing int or float by a kind flag, and pick a default when the flags say the data is absent.
- What a mod could do: Read the scalar an animation event carries (for example a volume or a timing value) inside an event hook.
- Luau API suggested: `ribosome.on('creature.anim_event', function(e) local v = e.data end)`.
- Value / difficulty: medium / medium. Access: read-field, hook.
- Trust: verified = unchecked; function status: 1 equivalent, 1 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Event flags word, event data table index, int/float kind flag. Open points: The meaning of each event flag bit is not mapped yet. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::GetEventDataAs32Bits | 0x009a5860 | 0x009a5770 | equivalent | src/game/SPCreatureAnim/animation_events.cpp:649 |
| nSPCreatureAnim::GetEventDataAsFloat | 0x009a59a0 | 0x009a58b0 | exact | src/game/SPCreatureAnim/animation_events.cpp:697 |

**Animation event record version converters**

- What the game does: ConvertEvent_v9_v10 and ConvertEvent_v11_v12 convert old event records into the current layout, so older animation files still load.
- What a mod could do: Only useful for a mod that writes its own animation files in an older layout, or for reading old event records.
- Luau API suggested: none suggested in the findings.
- Value / difficulty: low / medium. Access: call.
- Trust: verified = unchecked; function status: 2 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Event record words (EventPropEntry key and six values) Open points: Format-only; no gameplay effect. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::converters::ConvertEvent_v9_v10 | 0x009a8290 | 0x009a81a0 | exact | src/game/SPCreatureAnim/animation_version.cpp:70 |
| nSPCreatureAnim::converters::ConvertEvent_v11_v12 | 0x009a81b0 | 0x009a80c0 | exact | src/game/SPCreatureAnim/animation_version.cpp:42 |

**Per-creature effect table and refresh**

- What the game does: Each creature holds a hash table of active effects keyed by effect key. RefreshCreatureEffects updates that table and EapdHashTable::equal_range looks entries up by key.
- What a mod could do: List or inspect the effects currently attached to a creature; remove stale effects when a creature changes state.
- Luau API suggested: `game.creatures.effects(creature) returns a list of {key, sound, body}`.
- Value / difficulty: low / medium. Access: read-field, call.
- Trust: verified = unchecked; function status: 1 exact, 1 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: creature_instance_data mEffects at retail offset +0x17a0, keyed by unsigned 32-bit effect key. Open points: Hash-table layout is from a dev-header view with retail offset shifts; mapping of keys to effect names is not established. Read from code only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| RefreshCreatureEffects | 0x009a80e0 | 0x009a7ff0 | exact | src/game/SPAudio/eapdsymbolmanager.cpp:1056 |
| EapdHashTable::equal_range | 0x009a6dd0 | 0x009a6ce0 | equivalent | src/game/SPAudio/eapdsymbolmanager.cpp:460 |

**Spawn effects from an animation event**

- What the game does: EffectsSpawn asks the effects manager for an effect by id, optionally at a group position and with a 3x3 matrix, emits an event for it, and starts it. EffectsEmitEvent builds the event descriptor and passes it to the effect.
- What a mod could do: Play a game effect at a creature's position, or spawn a custom effect id from a script.
- Luau API suggested: `effects.spawn(effectId, pos, matrix3x3)`.
- Value / difficulty: medium / medium. Access: call.
- Trust: verified = unchecked; function status: 3 exact. Review: Not opened; judged only from the first-pass text. Open points: Effect ids and the group field meaning not traced. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| EffectsSpawn | 0x009fbfc0 | 0x009fbf00 | exact | src/game/SPCreatureAnim/_at_009f0000.cpp:1358 |
| EffectsEmitEvent | 0x009fbe80 | 0x009fbdc0 | exact | src/game/SPCreatureAnim/_at_009f0000.cpp:1323 |
| EffectsSpawnThunk_009fc050 | 0x009fc050 | 0x009fbf90 | exact | src/game/SPCreatureAnim/_at_009f0000.cpp:1388 |

**Feedback records: animation-driven events**

- What the game does: GetFeedbackRecords picks one of several feedback event sets for a key, by weighted random choice using the game RNG, and writes out its records as x, y, z values plus a time. The name hash FeedbackLookupName turns a feedback name into its key. Mgr::FeedbackJob and SelectFeedbackRecord create and pick feedback records per key, and FbApplyFilter applies a filter mask to a key.
- What a mod could do: React to creature feedback events (sounds, effects, or tool hits, once the keys are mapped), or add a filter so a mod's own feedback key is used.
- Luau API suggested: `ribosome.on('creature.feedback', fn(name, key, records))`.
- Value / difficulty: medium / medium. Access: hook, read-field, event.
- Trust: verified = code; function status: 4 exact, 2 equivalent. Review: Checked GetFeedbackRecords head: looks the key up in a global feedback tree and returns 0 if absent or out is null. Rest not read. Data in the code: FNV1 hash of the feedback name (seed 0x811c9dc5). Records hold f0, f4, f8 values and a time array g_feedbackTime[5]. Open points: What the feedback keys mean (sound, effect, tool hit) is not confirmed. Hooking GetFeedbackRecords would need a stable address in both games. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| GetFeedbackRecords | 0x00a05ee0 | 0x00a05e20 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6094 |
| anim_creature::GetFeedbackValue | 0x00a060a0 | 0x00a05fe0 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6140 |
| FeedbackLookupName | 0x009fc0f0 | 0x009fc030 | exact | src/game/SPCreatureAnim/_at_009f0000.cpp:1394 |
| Mgr::FeedbackJob | 0x00a08090 | 0x00a07ff0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6853 |
| Mgr::SelectFeedbackRecord | 0x00a08110 | 0x00a08070 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6888 |
| Mgr::FbApplyFilter | 0x00a07fc0 | 0x00a07f20 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6833 |

### The creature animation system: lists, static data and the world

How animation lists and clip data are loaded, tuned and reloaded, and how animated creatures are created and capped.

**Anim system follows app mode and reloads** (Ribosome already has app mode change events; the animation manager messages listed here are new)

- What the game does: AnimHandler::HandleMessage handles game messages: 0xf62add and 0x22d1adc set the stored app mode from the message selector. Selector 0x25df0112 calls Do08ba0. Selector 0x4aeb6bc6 reloads the anim lists. Selector 0xee17c6ad looks up a baked anim and calls its Fn. The app mode property 0x213eb74f is read at Init.
- What a mod could do: Run mod logic when the anim system reacts to an app mode change or a reload, or know the current app mode from the anim system.
- Luau API suggested: `ribosome.on_message(0x22d1adc, fn)`.
- Value / difficulty: medium / easy. Access: message, event.
- Trust: verified = code; function status: 2 exact, 1 equivalent. Review: Checked the handler registration: it registers two message ids and reads property 0x213eb74f; message handling details not re-verified. Data in the code: Messages 0xf62add, 0x22d1adc, 0x25df0112, 0x4aeb6bc6, 0xee17c6ad. Property 0x213eb74f (app mode). Open points: Meaning of the message ids and of Do08ba0 is inferred from the mode handling, not from message names. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureAnimManager::HandleMessage | 0x00a0f610 | 0x00a0f590 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9914 |
| Do08ba0 (FUN_00a08ba0) | 0x00a08ba0 | 0x00a08b00 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:7233 |
| AnimMgr::Init | 0x00a0f350 | 0x00a0f2d0 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9843 |

**Auto-baking of animation pose**

- What the game does: UpdateAutoBaking runs each frame over the world's creatures, reads the shared time scale property, and steps the baked pose using the viewer. The baked pose is managed by a separate baked anim manager.
- What a mod could do: Know when a creature is being baked, or turn baking on or off for a test.
- Luau API suggested: `game.anim.isBaked(creature)`.
- Value / difficulty: low / medium. Access: read-field.
- Trust: verified = unchecked; function status: 1 equivalent, 1 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Property 0xf29f5604; manager property block at +0x50. Open points: Baking branch conditions not fully traced. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| AnimWorld::UpdateAutoBaking | 0x00a06310 | 0x00a06250 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6231 |
| SP::cSPCreatureAnimManager::HandleMessage | 0x00a0f610 | 0x00a0f590 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9914 |

**Anim system creation and shutdown points**

- What the game does: CreateCreatureAnimManager builds the manager. AnimMgr::Init sets the global manager, loads anim lists, creates the holder and property list, and registers message handlers. The Shutdown method unregisters the cleanup object.
- What a mod could do: Run setup when the creature anim system starts, or cleanup when it shuts down.
- Luau API suggested: `ribosome.on('anim.ready', fn); ribosome.on('anim.shutdown', fn)`.
- Value / difficulty: medium / medium. Access: hook, event.
- Trust: verified = unchecked; function status: 2 exact, 1 equivalent. Review: Not opened; judged only from the first-pass text. Open points: Hooking the constructor by address needs a stable VA in both games. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CreateCreatureAnimManager | 0x00a0bc60 | 0x00a0bbc0 | exact | match/synth/eastl_new_factory.cpp |
| AnimMgr::Init | 0x00a0f350 | 0x00a0f2d0 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9843 |
| SP::cSPCreatureAnimManager::Shutdown | 0x00a0dfa0 | 0x00a0df20 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9385 |

**Anim list script commands**

- What the game does: Each anim list is parsed with ArgScript. The on-register hooks add commands for the anim list and choice blocks. The global names suggest the keywords Animation, Choice, Idle, EndMode, BlendInTime, AllowLocomotion, DisableToolOverlayMask, MatchVariantForToolMask, PriorityOverride and RandomizeChoicePerLoop, plus older OldAnimID, OldAnimName, OldDuration and OldDurationScale. Choice entries take a probability option, parsed by AddProb.
- What a mod could do: Understand and author anim list entries (what each animation's end mode, blend time, locomotion rule and tool masks are) and see how choices are weighted.
- Luau API suggested: `game.anim.listEntries(); game.anim.onParse(fn)`.
- Value / difficulty: medium / hard. Access: read-field, hook.
- Trust: verified = code; function status: 5 exact. Review: Checked OnRegisterAnimCommand: registers ArgScript commands (OldAnimID, OldAnimName, OldDuration, OldDurationScale, EndMode, Idle, ...) as claimed. This is a file format, not a hook. Data in the code: Global keyword strings g_s_animation, g_s_choice, g_s_idle, g_s_endMode, g_s_blendInTime, g_s_allowLocomotion, g_s_disableToolOverlay, g_s_matchVariantForTool, g_s_priorityOverride, g_s_randomizeChoice. The ArgScript/... labels in the source are registration debug names, not the keyword text. Open points: The keyword text was not pulled from the binary, so the list above is inferred from variable names. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| OnRegObj::OnRegisterAnimCommand | 0x00a08cf0 | 0x00a08c50 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:7285 |
| OnRegObj::OnRegisterAnim | 0x00a08fc0 | 0x00a08f20 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:7314 |
| OnRegObj::OnRegisterChoice | 0x00a09020 | 0x00a08f80 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:7323 |
| Cmd_s00a0_d2d0::AddProb | 0x00a0e350 | 0x00a0e2d0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9494 |
| Cmd_s00a0_d2d0::notify | 0x00a0d570 | 0x00a0d4e0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9240 |

**Animation list loading and hot reload**

- What the game does: AnimMgr::ReadAnimList finds the anim list resources through the resource manager, loads each one (retrying up to five times with 200 ms sleeps), and reads it either as a binary table (magic 0x74736c61, which is ASCII 'alst') or as script text through the parser. Init calls it once, and message 0x4aeb6bc6 calls it again with force set.
- What a mod could do: Reload anim lists at runtime after a mod changes or adds them, and add new animation entries from a mod's own list resources.
- Luau API suggested: `game.anim.reloadLists(); ribosome.on_message(0x4aeb6bc6, fn)`.
- Value / difficulty: high / medium. Access: call, message.
- Trust: verified = code; function status: 2 exact, 2 equivalent. Review: Checked: magic 0x74736c61 is "alst" in little endian; message selector 0x4aeb6bc6 appears as the reload key at lines 9805 and 9964 of the source. Data in the code: Binary magic 0x74736c61. Reload message 0x4aeb6bc6. Resource retry count 5, sleep 200 ms. Open points: The resource keys that hold the anim lists come from the property list 0x1347ba4d; the resolution path was not fully traced. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureAnimManager::ReadAnimList | 0x00a0f080 | 0x00a0f000 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9756 |
| SP::cSPCreatureAnimManager::ReadAnimListBinary | 0x00a0ea10 | 0x00a0e990 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9625 |
| AnimMgr::Init | 0x00a0f350 | 0x00a0f2d0 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9843 |
| SP::cSPCreatureAnimManager::HandleMessage | 0x00a0f610 | 0x00a0f590 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9914 |

**Dump and serialize the anim list**

- What the game does: WriteAnimList and WriteAnimListFile write the in-memory anim table to a stream or file, and WritePartsCaps writes the parts caps data. These mirror the reading path.
- What a mod could do: Export the loaded anim table for inspection, diffing or modding tools.
- Luau API suggested: `game.anim.dumpAnimList(path)`.
- Value / difficulty: medium / easy. Access: call.
- Trust: verified = unchecked; function status: 2 exact, 1 equivalent. Review: Not opened; judged only from the first-pass text. Open points: Output format is only partly known. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureAnimManager::WriteAnimList | 0x00a081b0 | 0x00a08110 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6920 |
| Mgr::WriteAnimListFile | 0x00a08490 | 0x00a083f0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6988 |
| SP::cSPCreatureAnimManager::WritePartsCaps | 0x00a08540 | 0x00a084a0 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:7014 |

**Animation choice probability**

- What the game does: Choice entries in the anim list take a probability option. AddProb reads the option strings and records the weight for the choice. The weight is then used when a choice is picked.
- What a mod could do: Change how often a creature picks one animation over another by editing the probability values.
- Luau API suggested: `animList.setWeight(choiceId, index, w)`.
- Value / difficulty: medium / medium. Access: tuning.
- Trust: verified = code; function status: 2 exact. Data in the code: ArgScript option 'probability'. Open points: Weight use at pick time was not read. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Cmd_s00a0_d2d0::AddProb | 0x00a0e350 | 0x00a0e2d0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9494 |
| Cmd_s00a0_d2d0::SetName | 0x00a0e3f0 | 0x00a0e370 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9507 |

**Preload animations and cache creature static data**

- What the game does: DoAnimationPreload reads an object from the property manager and a list of ids from an array property, and asks the object to preload each one. RemoveAnimationPreload removes one. UpdateAnimationPreloads runs each frame. AddToCache puts creature static data into a cache keyed by a 64-bit key.
- What a mod could do: Preload the animations a mod's creature needs before it spawns, to avoid hitches.
- Luau API suggested: `game.anim.preload({ids...})`.
- Value / difficulty: medium / medium. Access: write-field, call.
- Trust: verified = unchecked; function status: 3 exact, 1 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Property object 0x5de9bcff; array property 0xacdab823 of preload ids. Open points: Which object owns the preload list is only partly traced. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::DoAnimationPreload | 0x00a059d0 | 0x00a05910 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5904 |
| SP::cSPCreatureAnimManager::RemoveAnimationPreload | 0x00a0aa20 | 0x00a0a980 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:8224 |
| SP::cSPCreatureAnimManager::UpdateAnimationPreloads | 0x00a0ba70 | 0x00a0b9d0 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:8618 |
| SP::cSPCreatureAnimManager::AddToCache | 0x00a0a0b0 | 0x00a0a010 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:7804 |

**Animation queries as decision inputs**

- What the game does: anim_qb is a query block: qb_add_query registers references, qb_set_query sets a query's index and mode, qb_enable turns one on, and Update and UpdateQuery evaluate them each frame. Queries decide which animations are eligible.
- What a mod could do: Gate animation choices on conditions, such as a mod's own state, by feeding queries.
- Luau API suggested: `creature.addQuery(id, fn)`.
- Value / difficulty: medium / hard. Access: call.
- Trust: verified = unchecked; function status: 1 exact, 4 equivalent. Review: Not opened; judged only from the first-pass text. Open points: Meaning of the query mode argument is not traced. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| qb_add_query | 0x00a01a00 | 0x00a01940 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4233 |
| qb_set_query | 0x00a01810 | 0x00a01750 | equivalent | src/game/SPCreatureAnim/_at_00a00000.cpp:744 |
| qb_enable | 0x00a01b50 | 0x00a01a90 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4272 |
| anim_qb::UpdateQuery | 0x00a01cd0 | 0x00a01c10 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4328 |
| anim_qb::Update | 0x00a01f40 | 0x00a01e80 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:4418 |

**Load creature static data from a resource**

- What the game does: LoadAnimationStaticDataFromResource and cSPCreatureAnimResourceWrapper::Read load creature static data from a resource stream. GetGlobalThing and StaticDataSlot::SwapStaticData give access to a global static data slot.
- What a mod could do: Replace the static data for a creature from a mod's own resource.
- Luau API suggested: `creature.swapStaticData(resource)`.
- Value / difficulty: low / hard. Access: call, write-field.
- Trust: verified = unchecked; function status: 4 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Refcounted creature_static_data objects. Open points: Refcount and threading rules not traced. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::LoadAnimationStaticDataFromResource | 0x00a088e0 | 0x00a08840 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:7100 |
| SP::cSPCreatureAnimResourceWrapper::Read | 0x00a08a20 | 0x00a08980 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:7157 |
| GetGlobalThing | 0x00a056e0 | 0x00a05620 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5751 |
| EA::AutoRefCount<nSPCreatureAnim::creature_static_data>::operator= (source name StaticDataSlot::SwapStaticData) | 0x00a056f0 | 0x00a05630 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:5757 |

**Load and filter per-animation static data from streams**

- What the game does: LoadAnimationStaticData and ReadAnimationStaticDataFromStreamWrapper read animation static data (the packed clip data) from a stream by name. AllocateAndPackAnimationStaticData clones an animation and can filter it (filterOn flag), and ComputeAnimationStaticDataSizeBytesForVersion sizes the record.
- What a mod could do: Swap in a different animation clip by name at load time, or filter out tracks from an animation before it plays.
- Luau API suggested: `ribosome.hook('nSPCreatureAnim::LoadAnimationStaticData', fn)`.
- Value / difficulty: medium / hard. Access: hook, call, tuning.
- Trust: verified = unchecked; function status: 3 exact, 1 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Animation name string, instance id, filter flag, version number. Open points: The filterOn flag meaning is inferred from the clone code, not confirmed. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::LoadAnimationStaticData | 0x0099efd0 | 0x0099eee0 | exact | src/game/SPCreatureAnim/animation.cpp:1433 |
| nSPCreatureAnim::ReadAnimationStaticDataFromStreamWrapper | 0x0099ed90 | 0x0099eca0 | exact | src/game/SPCreatureAnim/animation.cpp:1334 |
| nSPCreatureAnim::AllocateAndPackAnimationStaticData | 0x0099f110 | 0x0099f020 | equivalent | src/game/SPCreatureAnim/animation.cpp:1499 |
| nSPCreatureAnim::ComputeAnimationStaticDataSizeBytesForVersion | 0x009a8670 | 0x009a8580 | exact | src/game/SPCreatureAnim/animation_version.cpp:222 |

**Tool-dependent animation masks**

- What the game does: Cmd setters read anim list arguments into a creature data record. Mask2c and Mask30 build bitmasks where each tool index gives one bit (1 << index), and an invalid index sets all bits. Set0c, Set34, Set28, Set29 and Set2a store single values from host lookups.
- What a mod could do: Know which tools a given animation is allowed to play with, or add a mod's tool to the masks.
- Luau API suggested: `animList.toolMask(animId)`.
- Value / difficulty: medium / medium. Access: read-field, write-field.
- Trust: verified = unchecked; function status: 7 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Fields at +0x0c, +0x28, +0x29, +0x2a, +0x34, mask fields +0x2c (DisableToolOverlayMask) and +0x30 (MatchVariantForToolMask). Lookups through host h37, h39, h40. Open points: Tool index meaning comes from the host lookups, not read. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Cmd::Mask2c | 0x00a07c30 | 0x00a07b70 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6708 |
| Cmd::Mask30 | 0x00a07cb0 | 0x00a07bf0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6728 |
| Cmd::Set0c | 0x00a07ae0 | 0x00a07a20 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6676 |
| Cmd::Set34 | 0x00a07b70 | 0x00a07ab0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6684 |
| Cmd::Set28 | 0x00a07ba0 | 0x00a07ae0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6692 |
| Cmd::Set29 | 0x00a07c00 | 0x00a07b40 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6700 |
| Cmd::Set2a | 0x00a07d60 | 0x00a07ca0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6748 |

**Destroy an animated creature**

- What the game does: DestroyCreature detaches the anim_creature from its owner cAnimatingCreature and releases its instance and body data. The source is marked complete but not byte-identical.
- What a mod could do: Remove a spawned creature cleanly, for example when a mod's own object is removed.
- Luau API suggested: `sim.creatures.destroy(handle)`.
- Value / difficulty: low / medium. Access: call.
- Trust: verified = code; function status: 1 complete-not-exact. Review: Checked DestroyCreature: releases the owner at +0x15c and the sub-data at instance+0x294 (offsets from the function body). Internal cleanup. Value lowered. Data in the code: anim_creature field at +0x15c (owner pointer) Open points: Partial exactness; the ownership rules around the owner pointer were only partly read. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureAnimWorld::DestroyCreature | 0x00a0a6d0 | 0x00a0a630 | complete-not-exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:8062 |

**Creature anim world update: time scale, LOD and creature caps (tunable properties)**

- What the game does: cSPCreatureAnimWorld::Update scales dt by a property, reads a list of tuning values, frustum-tests every creature, projects a bounding sphere to a screen-size metric, sorts creatures by that size, and assigns LOD 0, 1 or 2 by comparing the size with two thresholds. Creatures outside the view get LOD 0. A per-LOD maximum caps how many creatures get each LOD, and creatures out of their group can be hidden.
- What a mod could do: Raise the creature caps for crowd scenes, change the screen-size thresholds for LOD switching, and scale all animation speed with one property write.
- Luau API suggested: `game.anim.setMaxCreatures(lod, n); game.anim.setTimeScale(x)`.
- Value / difficulty: medium / easy. Access: write-field.
- Trust: verified = code; function status: 2 equivalent. Review: Merged with the animation time-scale finding. Checked cSPCreatureAnimWorld::Update: dt is multiplied by property 0xf29f5604, and LOD sizes and per-LOD maximums come from properties (0x17128238, 0xf2f23c29, 0xf987c782 etc.). These are data properties, so a property-file override can change them without code. Value lowered from high. Data in the code: Property list is read with PropOf(mpProperties, id). Float 0xf29f5604 scales dt (also used by UpdateAutoBaking). Bool 0xf113323d sets gAnimFlagB04. Int 0xcbb76b7a sets gAnimIntB6C. Float 0xa22260b1 is the LOD2 screen-size threshold. Float 0x18c01e40 is the LOD1 size threshold. Bool 0xe0e98b25 hides creatures out of group. Int 0x17128238 is the LOD2 max count, 0xf2f23c29 the LOD1 max count, 0xf987c782 the LOD0 max count. Floats 0xb9a5e29c and 0xee48fd58, uints 0x52451e18 and 0x71ae0ceb are stored in globals whose meaning was not traced. Open points: Property IDs come from the decomp and are not named in the game. Meaning of 0xb9a5e29c, 0xee48fd58, 0x52451e18 and 0x71ae0ceb is guessed. Not tried in game. Tuning values are plain properties; this is not a hook. Property names only seen as ids.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureAnimWorld::Update | 0x00a0c690 | 0x00a0c600 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:8931 |
| AnimWorld::UpdateAutoBaking | 0x00a06310 | 0x00a06250 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:6231 |

**Spawn an animated creature from script**

- What the game does: CreateCreatureWide takes a name, appends '.blocks' to it and calls CreateCreatureController with a position (vector_3), a rotation (vector_4), a userData value and a useCache flag. CreateCreatureFromObject and CreateCreatureFromKey do the same from a resource object or a resource key. The result is an anim_creature with its own instance data, a queued blender and a reference to shared static data.
- What a mod could do: Spawn extra animated creatures at a given position and rotation, tag them with userData so a mod can find them later, and reuse cached static data for repeated spawns.
- Luau API suggested: `sim.creatures.spawn('name', {x=..,y=..,z=..}, rot, userData, useCache)`.
- Value / difficulty: medium / hard. Access: call.
- Trust: verified = code; function status: 3 exact, 1 equivalent. Review: Checked CreateCreatureWide: appends ".blocks" to the name and calls CreateCreatureController. Needs the anim world pointer and a render/update loop; a hard fit for scripts. Data in the code: Resource name suffix '.blocks'. Parameters: position vector_3, rotation vector_4, userData uint32, useCache bool. Open points: Needs the world pointer and the game thread. Which world a script should use is not traced. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureAnimWorld::CreateCreature | 0x00a0b8a0 | 0x00a0b800 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:8567 |
| SP::cSPCreatureAnimWorld::CreateCreatureInternal | 0x00a0b260 | 0x00a0b1c0 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:8398 |
| AnimWorld::CreateCreatureFromObject | 0x00a0b940 | 0x00a0b8a0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:8584 |
| AnimWorld::CreateCreatureFromKey | 0x00a0b980 | 0x00a0b8e0 | exact | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:8591 |

### Gaits and procedural bodies

Gait files, walk dynamics, style weights and spring parts that make a creature body move.

**Unfinished or stub gait and tilt functions**

- What the game does: Several functions in this batch are empty or stubs in the decompile: ComposeGaitFileName (009b3850) and CalcTiltAngle (009b39e0) show no body. Their real behavior is not in this source, so they are listed only as unknown.
- What a mod could do: Knowing these are stubs tells a modder not to hook them expecting gait or tilt logic; a later pass may recover them.
- Luau API suggested: none suggested in the findings.
- Value / difficulty: low / hard. Access: hook.
- Trust: verified = unchecked; function status: 2 equivalent. Review: Not opened; judged only from the first-pass text. Open points: Empty bodies in the decompile are not proof of empty behavior in the game. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::creature_instance_data::ComposeGaitFileName | 0x009b3850 | 0x009b3720 | equivalent | src/game/SPCreatureAnim/creature.cpp:3127 |
| nSPCreatureAnim::CalcTiltAngle | 0x009b39e0 | 0x009b38b0 | equivalent | src/game/SPCreatureAnim/creature.cpp:3149 |

**Walking dynamics: gait phase, stops and foot placement**

- What the game does: dynamics_walking::Update advances the walking state each frame. GaitStyleBlender::BuildStops blends style weights (renormalized with RenormStyleWeights) into a gradient of stops. biasedSigmoid shapes blend curves. dynamics_foot::GetDeltaCoordinate computes a foot's stance or step position delta from the root velocity. GetNumFeet returns the foot count of a phase group.
- What a mod could do: Read the number of feet, or the foot delta, for a creature each frame. Adjust blend shaping to make gait transitions snappier or softer.
- Luau API suggested: `game.creature(c).feetCount()`.
- Value / difficulty: medium / hard. Access: read-field, hook, write-field.
- Trust: verified = unchecked; function status: 3 equivalent, 3 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Style weights (4 per group), stops gradient entries of 0xb4 bytes, foot count field (at offset 0xb8 of the phase group), 5-step blend counter. Open points: Update has no source line in the batch, so only the TSV row is known. The sigmoid exponent meaning is not verified. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::dynamics_walking::Update | 0x009d6700 | 0x009d6640 | equivalent | - |
| nSPCreatureAnim::dynamics_phasegroup::SetGroupGait | 0x009d24c0 | 0x009d23f0 | equivalent | src/game/SPCreatureAnim/gait_dynamics.cpp:2377 |
| nSPCreatureAnim::RenormStyleWeights | 0x009ce560 | 0x009ce490 | exact | src/game/SPCreatureAnim/gait_dynamics.cpp:1739 |
| nSPCreatureAnim::biasedSigmoid | 0x009cdce0 | 0x009cdc10 | equivalent | src/game/SPCreatureAnim/gait_dynamics.cpp:1522 |
| nSPCreatureAnim::dynamics_foot::GetDeltaCoordinate | 0x009cf7d0 | 0x009cf700 | exact | src/game/SPCreatureAnim/gait_dynamics.cpp:2129 |
| nSPCreatureAnim::dynamics_phasegroup::GetNumFeet | 0x009ce410 | 0x009ce340 | exact | src/game/SPCreatureAnim/SmallFunctions.cpp:20 |

**Gait files are text with a keyword format for feet, steps and path keys**

- What the game does: gait_record_static_data::ReadFromText parses a text gait file. Keywords cover foot setup (numfeet, bnd, dutyfactor, stepheight, foottilt), angle and offset limits (maxpitchangle, maxrollangle, maxyawangle, maxlateraloffset, maxsagittaloffset, maxverticaloffset), phase offsets (pitch, roll, sagittal, lateral), speed (speedi, spl, stepgallop), and path keys (numpaths, pos, rot, bnd, numpathposkeys, numpathrotkeys, numpathbndkeys).
- What a mod could do: Author new gaits for creatures by writing a text gait file with different step heights, duty factors, and angle limits, then load it through the gait lookup.
- Luau API suggested: `ribosome.gaits.load(path)`.
- Value / difficulty: medium / medium. Access: tuning, read-field.
- Trust: verified = code; function status: 1 complete-not-exact, 1 exact. Review: Checked head of ReadFromText: allocates a table and registers an ArgScript parser with commands such as steplengthkey; the full keyword list was not read. Data in the code: GaitKeywords: bnd, dutyfactor, foottilt, herfl, lateralphaseoffset, maxlateraloffset, maxpitchangle, maxrollangle, maxsagittaloffset, maxverticaloffset, maxyawangle, numfeet, numpathbndkeys, numpathposkeys, numpathrotkeys, numpaths, pitchphaseoffset, pos, rollphaseoffset, rot, sagittalphaseoffset, speedi, spl, stepgallop, stepheight (strings at 0x0155152c to 0x0155158c) Open points: ReadFromText is complete but not byte-exact. Some keyword meanings are inferred from names. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::gait_record_static_data::ReadFromText | 0x009e4e30 | 0x009e4d60 | complete-not-exact | src/game/SPCreatureAnim/gait_record.cpp:2651 |
| nSPCreatureAnim::gait_record::LoadGaitFile | 0x009e18c0 | 0x009e17f0 | exact | match/slices/s009e18c0/s009e18c0.cpp |

**Gait keyword parser registration (steplength and gait group keys)**

- What the game does: cGaitKeyBlockCommand::OnRegister and cStepLengthKeyBlockCommand::OnRegister register the block commands that the gait parser understands (a gait group key and a step length key). Other keys are registered in the same parser, including speedi and steplength.
- What a mod could do: Add or check the keys a gait file can contain, and see which keys a mod file may use.
- Luau API suggested: none suggested in the findings.
- Value / difficulty: low / medium. Access: hook.
- Trust: verified = unchecked; function status: 2 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Keyword strings 'gaitgroupkey', 'steplengthkey', 'speedi', 'steplength'. Open points: Registration only. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::cGaitKeyBlockCommand::OnRegister | 0x009de8b0 | 0x009de7e0 | exact | src/game/SPCreatureAnim/gait_record.cpp:1227 |
| `anonymous namespace'::cStepLengthKeyBlockCommand::OnRegister | 0x009df360 | 0x009df290 | exact | src/game/SPCreatureAnim/gait_record.cpp:1283 |

**Choose and load a creature's gait file by faction, with a default**

- What the game does: LoadGaitRecord gets the political ID of the creature, looks up a gait-set name from a table of eight names for that ID, and uses the name 'default' when the ID is 7 or out of range. It then loads the matching gait file for the group.
- What a mod could do: Give a faction or species its own gait set, or override the default gait for all creatures.
- Luau API suggested: `ribosome.gaits.setForFaction(id, 'mygait')`.
- Value / difficulty: medium / medium. Access: hook, tuning, write-field.
- Trust: verified = code; function status: 2 equivalent, 1 exact. Review: Checked FUN_009b78c0: political ID selects one of eight names (table at 0x01550c0c); ID 7 uses "default". Gait files are data, so value lowered. Data in the code: Political ID table at 0x01550c0c (8 name pointers), name 'default' for index 7, per-group 0x104-byte name slots. Open points: The exact meaning of political ID (faction, tribe, or species) is inferred. The source copy of ComposeGaitFileName is an empty stub in the decompile, so its body is not read here. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::creature_instance_data::LoadGaitRecord | 0x009b78c0 | 0x009b7790 | equivalent | src/game/SPCreatureAnim/creature.cpp:4513 |
| nSPCreatureAnim::creature_instance_data::ComposeGaitFileName | 0x009b3850 | 0x009b3720 | equivalent | src/game/SPCreatureAnim/creature.cpp:3127 |
| nSPCreatureAnim::gait_record::LoadGaitFile | 0x009e18c0 | 0x009e17f0 | exact | match/slices/s009e18c0/s009e18c0.cpp |

**Set a creature's gait style weights for all gait groups**

- What the game does: SetStyleWeightForAllGroups sets one style weight (for example a walk, run, or gallop style index) for every gait group of the creature. It saves the previous weights, sets a five-frame style transition, loads the gait for a group if it is missing, and writes the new weight.
- What a mod could do: Make a creature walk, run or gallop on command, for example to make a fleeing creature sprint or a tired one amble.
- Luau API suggested: `game.creature(c):setGaitStyle(styleIndex, weight)`.
- Value / difficulty: medium / easy. Access: call, write-field.
- Trust: verified = code; function status: 1 exact. Review: Checked SetStyleWeightForAllGroups: for each gait group sets mStyleWeight[i][style] = weight, saves the previous weights and sets 5 transition frames; lazily loads the gait if missing. Needs a creature_instance_data pointer. Value lowered. Data in the code: Gait record mStyleWeight[group][style], mPrevStyleWeight, mStyleTransitionFrames = 5, mNumGroups, mNumStyles. Open points: Style index meanings (which index is walk or run) are not yet named. Not tested in game. The const char* second argument is passed to the gait loader as a name; the group/style layout uses raw offsets from the body.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::creature_instance_data::SetStyleWeightForAllGroups | 0x009b7b70 | 0x009b7a40 | exact | src/game/SPCreatureAnim/creature.cpp:4594 |

**Procedural bone dynamics**

- What the game does: nSPCreatureAnimDynamics accumulates per-phase data each frame, computes bone angles, finds the steepest bone, reports the max and min bone value, the extent and centre of the bones, and their bounds. AnimDyn::FUN_009d3b50 derives per-bone scale values from a time value.
- What a mod could do: Read how far a creature's bones are bent or stretched (for example to drive a custom reaction), or find the steepest bone for a tilt effect.
- Luau API suggested: `creature.boneExtent(); creature.steepestBone()`.
- Value / difficulty: medium / hard. Access: read-field.
- Trust: verified = unchecked; function status: 6 equivalent, 3 exact. Review: Not opened; judged only from the first-pass text. Open points: AccumulatePhaseData field meanings are only partly known. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnimDynamics::accumulate | 0x009d15e0 | 0x009d1510 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:1637 |
| nSPCreatureAnimDynamics::computeAngles | 0x009d19b0 | 0x009d18e0 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:1702 |
| nSPCreatureAnimDynamics::getMaxBoneValue | 0x009d0c90 | 0x009d0bc0 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:1457 |
| nSPCreatureAnimDynamics::getMinBoneValue | 0x009d0db0 | 0x009d0ce0 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:1475 |
| nSPCreatureAnimDynamics::findSteepestBone | 0x009d0ee0 | 0x009d0e10 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:1493 |
| nSPCreatureAnimDynamics::getExtentAndCentre | 0x009d12c0 | 0x009d11f0 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:1566 |
| nSPCreatureAnimDynamics::computeBounds | 0x009d1090 | 0x009d0fc0 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:1522 |
| nSPCreatureAnimDynamics::resetBoneFields | 0x009d13a0 | 0x009d12d0 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:1587 |
| AnimDyn::FUN_009d3b50 | 0x009d3b50 | 0x009d3a80 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:2636 |

**Walking gait classification, speed and step rate**

- What the game does: dynamics_walking::Classify gives each phase group a taxon: APOD when the creature has a vertebra chain, otherwise a taxon from its foot count, and HEPTAPOD for seven or more feet. GetSpeed returns the larger of linear and angular speed. GetStepScale, GetAmplitude and GetStepRate compute the step cadence from speed, the amplitude ramp and the angle. ComputeLimbs, FindLimbAboveThreshold and ComputeRatios work on the limb list.
- What a mod could do: Read a creature's gait type and speed, or tune step rate and amplitude for a custom creature.
- Luau API suggested: `creature.gait() -> taxon, speed; creature.stepRate()`.
- Value / difficulty: medium / medium. Access: read-field, tuning.
- Trust: verified = unchecked; function status: 8 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Taxon enum eTaxon (APOD, HEPTAPOD, and foot-count values). Tuning globals g_RampScale, g_RampLow, g_RampLowOut, kAmpA, kAmpB, kMaxAngle, g_1485548. Open points: Tuning constants are in the binary and not all named. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::dynamics_walking::Classify | 0x009d3170 | 0x009d30a0 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:2396 |
| nSPCreatureAnim::dynamics_walking::GetSpeed | 0x009d3530 | 0x009d3460 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:2519 |
| Locomotion::GetStepScale | 0x009d3580 | 0x009d34b0 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:2528 |
| Locomotion::GetAmplitude | 0x009d3610 | 0x009d3540 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:2544 |
| Locomotion::GetStepRate | 0x009d3710 | 0x009d3640 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:2565 |
| Locomotion::ComputeLimbs | 0x009d33a0 | 0x009d32d0 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:2469 |
| Locomotion::FindLimbAboveThreshold | 0x009d3410 | 0x009d3340 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:2480 |
| Locomotion::ComputeRatios | 0x009d34a0 | 0x009d33d0 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:2504 |

**Bone chains laid along waypoint paths**

- What the game does: Layout::SetupFrom, AlignLines and Apply lay a chain of bones along a path of waypoints. PathSection computes the length and weights of each section and the direction of its slot. MinThickness and AngleScale feed the spacing. animLayoutEvaluateAll and animLayoutResetAll evaluate and reset the layouts for a creature, and animLayoutScale and animLayoutSyncMat read the scale and sync the matrix.
- What a mod could do: Change how a tail, spine or other chain bends and spaces along a path.
- Luau API suggested: `creature.layouts.reset(); creature.layouts.scale()`.
- Value / difficulty: low / hard. Access: read-field, write-field.
- Trust: verified = unchecked; function status: 5 equivalent, 5 exact, 1 complete-not-exact. Review: Not opened; judged only from the first-pass text. Open points: Layout semantics only partly read. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Layout::Apply | 0x009d1b40 | 0x009d1a70 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:1748 |
| Layout::AlignLines | 0x009d1c90 | 0x009d1bc0 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:1798 |
| Layout::SetupFrom | 0x009d2160 | 0x009d2090 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:1980 |
| Layout::MinThickness | 0x009d25b0 | 0x009d24e0 | exact | src/game/SPCreatureAnim/_at_009d0000.cpp:2049 |
| Layout::AngleScale | 0x009d2700 | 0x009d2630 | complete-not-exact | src/game/SPCreatureAnim/_at_009d0000.cpp:2094 |
| PathSection::ComputeLength | 0x009d2b90 | 0x009d2ac0 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:2212 |
| PathSection::Setup | 0x009d2dd0 | 0x009d2d00 | equivalent | src/game/SPCreatureAnim/_at_009d0000.cpp:2275 |
| animLayoutScale | 0x009f9c60 | 0x009f9ba0 | exact | src/game/SPCreatureAnim/_at_009f0000.cpp:415 |
| animLayoutSyncMat | 0x009f9dc0 | 0x009f9d00 | exact | src/game/SPCreatureAnim/_at_009f0000.cpp:435 |
| animLayoutEvaluateAll | 0x009fa770 | 0x009fa6b0 | exact | src/game/SPCreatureAnim/_at_009f0000.cpp:737 |
| animLayoutResetAll | 0x009fa870 | 0x009fa7b0 | exact | src/game/SPCreatureAnim/_at_009f0000.cpp:770 |

**Wiggle and jiggle spring setup per body part**

- What the game does: creature_static_data::FilterAndAddWiggle keeps or drops a wiggle from the static data and can make it symmetric. InitWiggles on static data and on the instance sets up the spring state for every wiggle. Copy helpers duplicate the wiggle and body-wiggle arrays.
- What a mod could do: Remove the jiggle from a part, or add a bounce to a new part, by changing which wiggles are kept at load time.
- Luau API suggested: none suggested in the findings.
- Value / difficulty: medium / medium. Access: tuning, write-field.
- Trust: verified = unchecked; function status: 4 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: creature_body_wiggle_static_data and instance arrays, keep and symmetric flags. Open points: Which parts are filtered out in retail is not confirmed. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| nSPCreatureAnim::creature_static_data::FilterAndAddWiggle | 0x009c2300 | 0x009c2220 | equivalent | src/game/SPCreatureAnim/creature.cpp:7383 |
| nSPCreatureAnim::creature_static_data::InitWiggles | 0x009c26f0 | 0x009c2610 | equivalent | src/game/SPCreatureAnim/creature.cpp:7482 |
| nSPCreatureAnim::creature_instance_data::InitWiggles | 0x009c2c20 | 0x009c2b40 | equivalent | src/game/SPCreatureAnim/creature.cpp:7588 |
| CopyWiggles | 0x009b43f0 | 0x009b42c0 | equivalent | src/game/SPCreatureAnim/creature.cpp:3312 |

### Movement and locomotion

Commanding creatures to move, steering, impulses, projectiles and rigid-body forces.

**Movement commands and navigation**

- What the game does: Movement can be commanded to a point at a speed, with or without a facing, or along a path plan. Steering and traces are also available: SteerTowards and UpdateSteering apply steering, TraceTo tests a line from one point to another, and IsSlotEmpty and FindRandomEmpty manage a slot table.
- What a mod could do: Walk creatures to a place, make them face a direction, check a path, or steer them.
- Luau API suggested: `game.creature.moveTo(c, x, y, z, speed); game.creature.faceTo(c, dir)`.
- Value / difficulty: high / medium. Access: call, hook.
- Trust: verified = code; function status: 5 equivalent. Review: Checked MoveToPointAtSpeed: builds a tNavigationWaypoint and calls a vtable slot (+0xdc) on the sub-object at this+0xc0 (offsets read from the function body). Data in the code: Navigation waypoint list (tNavigationWaypoint). Goal struct tNavigationGoal. Open points: Needs testing in game for path planning behaviour.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::MoveToPointAtSpeed | 0x00c1c1d0 | 0x00c1c330 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:13558 |
| SP::cSPCreatureBase::MoveToPointAtSpeedPathPlan | 0x00c1c310 | 0x00c1c470 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:13594 |
| SP::cSPCreatureBase::MoveToPointAndFacingAtSpeed | 0x00c1c5c0 | 0x00c1c720 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:13671 |
| Simulator_cCreatureBase::SteerTowards | 0x00c0eae0 | 0x00c0ec40 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:9077 |
| Simulator_cCreatureBase::TraceTo | 0x00c0f2e0 | 0x00c0f440 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:9247 |

**Ground movement goals, steering and stopping**

- What the game does: LocomotiveObject follows a path of waypoints to a goal. UpdateSteeringForMovementStyle adds a steering function when a creature flag (0x64) is on and the goal is further than a threshold, and removes it and resets the goal otherwise. AddSteeringFunction adds a steering function. IsWithinStoppingDistance and ClearGoalAndStop control arrival. GetFinalWaypoint and GetNeighbors expose path and neighbour data.
- What a mod could do: Make creatures or vehicles move differently, or change when they stop, or add steering behaviours.
- Luau API suggested: `ribosome.creatures.setGoal(c, pos) / ribosome.on('creature.pathCompleted', fn)`.
- Value / difficulty: medium / medium. Access: hook, call, write-field.
- Trust: verified = code; function status: 5 exact, 1 equivalent, 1 complete-not-exact. Review: Checked UpdateSteeringForMovementStyle: queries the creature through vtable +0xb8, returns if steering is blocked, and inserts steering function FUN_00b49a50 when the +0x64 flag is set and the goal is far. Value lowered. Data in the code: Creature flag 0x64 (cCreatureBase, via query 0xce9f6639); goal threshold g_GoalDistanceThreshold; steering function FUN_00b49a50 (id not named) Open points: Steering function identity not named. Flag 0x64 meaning is inferred.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cLocomotiveObject::UpdateSteeringForMovementStyle | 0x00c44610 | 0x00c44770 | exact | src/game/SPGonzago/SPLocomotiveObject.cpp:1323 |
| SP::cLocomotiveObject::AddSteeringFunction | 0x00c43fe0 | 0x00c44140 | equivalent | src/game/SPGonzago/SPLocomotiveObject.cpp:1169 |
| SP::cLocomotiveObject::IsWithinStoppingDistance | 0x00c41ed0 | 0x00c42030 | exact | src/game/SPGonzago/SPLocomotiveObject.cpp:809 |
| SP::cLocomotiveObject::ClearGoalAndStop | 0x00c436a0 | 0x00c43800 | exact | src/game/SPGonzago/SPLocomotiveObject.cpp:938 |
| SP::cLocomotiveObject::GetFinalWaypoint | 0x00c421f0 | 0x00c42350 | exact | src/game/SPGonzago/SPLocomotiveObject.cpp:851 |
| SP::cLocomotiveObject::GetNeighbors | 0x00c420d0 | 0x00c42230 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:188 |
| SP::cLocomotiveObject::IsNearGoal | 0x00c42e20 | 0x00c42f80 | complete-not-exact | - |

**Locomotion marker owner and velocity access**

- What the game does: cMarkerOwner::AddMarker adds a waypoint marker (position and a front flag) to a locomotion's marker list. SetVelocity and GetVelocity read and write the object's velocity.
- What a mod could do: Add custom waypoint markers for a creature path, or set velocity directly.
- Luau API suggested: `ribosome.creatures.setVelocity(c, v)`.
- Value / difficulty: medium / easy. Access: write-field, read-field, call.
- Trust: verified = unchecked; function status: 3 exact. Review: Not opened; judged only from the first-pass text. Open points: The dev name on 00c446d0 does not match its body; the body is AddMarker.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cLocomotiveObject::AddImpulse | 0x00c446d0 | 0x00c44830 | exact | src/game/SPGonzago/SPLocomotiveObject.cpp:1354 |
| SP::cLocomotiveObject::SetVelocity | 0x00c41d60 | 0x00c41ec0 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:176 |
| SP::cLocomotiveObject::GetVelocity | 0x00d20610 | 0x00d20610 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:254 |

**Locomotion path completion and save data**

- What the game does: OnPathCompleted runs when a locomotion finishes its path. Read and Write save the locomotion state. Shutdown releases steering. Its dev-name map and the cross-link functions are in the batch.
- What a mod could do: React when a creature finishes walking a path.
- Luau API suggested: `ribosome.on('creature.pathCompleted', fn)`.
- Value / difficulty: medium / medium. Access: hook, event.
- Trust: verified = unchecked; function status: 3 exact. Review: Not opened; judged only from the first-pass text. Open points: Slice file; body not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cLocomotiveObject::OnPathCompleted | 0x00c44760 | 0x00c448c0 | exact | match/slices/s00c44760/s00c44760.cpp |
| SP::cLocomotiveObject::Read | 0x00c43c10 | 0x00c43d70 | exact | src/game/SPGonzago/SPLocomotiveObject.cpp:1013 |
| SP::cLocomotiveObject::Write | 0x00c448a0 | 0x00c44a00 | exact | match/slices/s00c448a0/s00c448a0_lift.cpp |

**Jumping, hovering, hitting the ground and locomotion strategy**

- What the game does: TryJumpToTarget, Hover and DoHitGround handle jumps, hovering and landings. GetLocomotionStrategy returns the ground locomotion strategy, and RevertToDefaultLocomotion switches back to it.
- What a mod could do: Make creatures jump to targets, hover, or switch locomotion type.
- Luau API suggested: `game.creature.jumpTo(c, target); game.creature.setLocomotion(c, 'ground')`.
- Value / difficulty: medium / medium. Access: call, hook.
- Trust: verified = unchecked; function status: 2 equivalent, 1 complete-not-exact, 2 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Locomotion strategy class cGroundLocomotion. Open points: Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureBase::TryJumpToTarget | 0x00c190e0 | 0x00c19240 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:12843 |
| SP::cSPCreatureBase::Hover | 0x00c13a30 | 0x00c13b90 | equivalent | src/game/SPGonzago/SPCreatureBase.cpp:10778 |
| SP::cSPCreatureBase::DoHitGround | 0x00c14cb0 | 0x00c14e10 | complete-not-exact | src/game/SPGonzago/SPCreatureBase.cpp:11325 |
| SP::cGonzagoPhysics::GetLocomotionStrategy<SP::cGroundLocomotion> (source name cGonzagoPhysics::GetLocomotionStrategy<cGroundLocomotion>) | 0x00c14350 | 0x00c144b0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:11030 |
| SP::cSPCreatureBase::RevertToDefaultLocomotion | 0x00c14e50 | 0x00c14fb0 | exact | src/game/SPGonzago/SPCreatureBase.cpp:11396 |

**Locomotion impulse queue and planet-surface correction**

- What the game does: FUN_00b4a720 runs once per step for a locomotion object. It sums the queued impulses (mode 0 adds, mode 1 replaces the velocity), clears the queue, and projects the result. It then checks the object against the planet radius and the water height, and corrects it when it is too far below the surface for its bounds (about 0.55 of its size), so creatures stay on land or in water.
- What a mod could do: Queue custom velocity impulses for creatures, or change how creatures are pushed back onto the surface (for example to allow flying over water).
- Luau API suggested: `ribosome.creature.addImpulse(creature, dx, dy, dz, replace)`.
- Value / difficulty: medium / hard. Access: hook, write-field.
- Trust: verified = unchecked; function status: 1 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: impulse list with modes 0 and 1; GetRadiusAt(pos); GetWaterHeight(); bounds lo/hi; mPlanetCorrection field (0 or 1 handled here) Open points: The correction branch for other mPlanetCorrection values was not read. The name 'Loco' is inferred. Not tried in the game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00b4a720 (locomotion step) | 0x00b4a720 | 0x00b4a820 | equivalent | src/game/SPGonzago/_at_00b40000.cpp:5357 |

**Locomotion request default tuning**

- What the game does: cLocomotionRequest's constructor sets a float block: three tuning floats (DAT_0167a390, DAT_0167a394, DAT_0167a398) at +0x14 to +0x1c, 1.0 at +0x20, 2.0 at +0x60, 0.9 at +0x64, and FLT_MAX at +0x68, plus zeros for flags and vectors. Used as the default request that a creature's movement system fills in.
- What a mod could do: Read or change the default speed and steering values that creatures start with, for example to make walkers faster.
- Luau API suggested: `creature.locomotion.defaults ; tuning.locomotionRequest.maxSpeed (guess)`.
- Value / difficulty: low / medium. Access: read-field, write-field, tuning.
- Trust: verified = code; function status: 1 exact. Review: Checked: constructor sets defaults at +0x14..+0x1c (globals), 1.0 at +0x20, 2.0 at +0x60, 0.9 at +0x64, FLT_MAX at +0x68. Plain defaults. Value lowered. Data in the code: Offsets +0x14..+0x68 as above. DAT_0167a390..DAT_0167a398 hold the three starting floats (values not read). Open points: Field meanings (speed, turn, FLT_MAX as an unset limit) are guessed. The constants were not read. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cLocomotionRequest::cLocomotionRequest | 0x00ac9850 | 0x00ac9790 | exact | src/game/SPGonzago/_at_00ac0000.cpp:1819 |

**Obstacle sweep and path-ahead steering**

- What the game does: The creature locomotion internals sweep a shape along a direction against obstacles (CreatureObstacleSweep, SweepTick), test whether the path ahead is clear (IsPathAheadClear, UpdatePathAhead), and track waypoints with a flags byte where bit 0 means tracked. A trace cache with an insert-result 'already present' flag is also used.
- What a mod could do: Change how creatures steer around obstacles, or debug paths.
- Luau API suggested: `ribosome.on('creature.steer', fn(c, dir))`.
- Value / difficulty: medium / hard. Access: hook, read-field.
- Trust: verified = unchecked; function status: 6 equivalent, 1 exact. Review: Not opened; judged only from the first-pass text. Data in the code: waypoint flags byte bit 0 = tracked. Open points: Internals are heavily machine-shaped; exposure would need careful work.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CreatureObstacleSweep | 0x00c2b170 | 0x00c2b2d0 | equivalent | src/game/SPGonzago/_at_00c20000.cpp:2143 |
| SweepTick | 0x00cb1270 | 0x00cb1410 | equivalent | src/game/SPGonzago/_at_00cb0000.cpp:349 |
| IsPathAheadClear | 0x00cb2480 | 0x00cb2620 | equivalent | src/game/SPGonzago/_at_00cb0000.cpp:660 |
| UpdatePathAhead | 0x00c2cac0 | 0x00c2cc20 | equivalent | src/game/SPGonzago/_at_00c20000.cpp:2717 |
| creature path check | 0x00c2c7b0 | 0x00c2c910 | equivalent | src/game/SPGonzago/_at_00c20000.cpp:2642 |
| Ht::DoInsertValue (trace cache) | 0x00cb1110 | 0x00cb12b0 | exact | src/game/SPGonzago/_at_00cb0000.cpp:321 |
| TurnTowards | 0x00cadf50 | 0x00cae0f0 | equivalent | src/game/SPGonzago/_at_00ca0000.cpp:31 |

**Apply impulses and linear velocity to a spatial object**

- What the game does: cSpatialProxy stores a body and a state (0 or 1). ApplyImpulse adds a force and a torque about the object's centre (from the position) into contact accumulators, unless the body is fixed or the state is not 0/1. ApplyLinearImpulse scales the impulse by the inverse mass and adds it to the velocity. GetInverseMass returns 0 for fixed bodies, 1/mass for state 0, and for state 1 a volume-based value using the bounding box and a constant. Integrate applies accumulated force and torque to velocity and angular velocity, then clears them. IntegrateCollide applies a contact impulse with a threshold.
- What a mod could do: Knock back, launch or pull objects (explosions, a mod's custom forces), and read or set linear and angular velocity.
- Luau API suggested: `object.applyImpulse(vec3) ; object.setVelocity(vec3) ; object.velocity() ; object.boundingBox()`.
- Value / difficulty: high / medium. Access: call, read-field, write-field.
- Trust: verified = code; function status: 9 equivalent, 2 exact. Review: Checked ApplyImpulse: adds to mContactForce and mContactTorque (it accumulates force, not velocity); ignores fixed bodies and states other than 0 or 1. Data in the code: Fields mState (0 or 1), mpBody, mVelocity, mAngularVelocity, mForce, mTorque, mContactForce, mContactTorque, mInvInertia[3][3], mVelocityChanged. Constants g_15695fc (volume density, guessed) and DAT_01461154 (threshold). Open points: Meaning of state 0 and 1 is guessed (likely body-backed or free). The density constant is not read. Equivalent or partial status on several functions. Not tried in game. Despite the name it accumulates contact force that the physics step consumes.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSpatialProxy::ApplyImpulse | 0x00b3dda0 | 0x00b3dea0 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:2583 |
| cSpatialProxy::ApplyLinearImpulse | 0x00b3dec0 | 0x00b3dfc0 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:2601 |
| cSpatialProxy::GetInverseMass | 0x00b3dcd0 | 0x00b3ddd0 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:2544 |
| cSpatialProxy::Integrate | 0x00b3f940 | 0x00b3fa40 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:2878 |
| cSpatialProxy::IntegrateCollide | 0x00b3faa0 | 0x00b3fba0 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:2911 |
| cSpatialProxy::GetPosition | 0x00b3d9c0 | 0x00b3dac0 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:2446 |
| cSpatialProxy::IsAvailable | 0x00b3dd40 | 0x00b3de40 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:2563 |
| cSpatialProxy::Refresh | 0x00b3dbb0 | 0x00b3dcb0 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:2510 |
| cSpatialProxy::GetBoundingBox | 0x00b3f420 | 0x00b3f520 | equivalent | src/game/SPGonzago/_at_00b30000.cpp:2767 |
| cSpatialProxy::GetTransform | 0x00b3f6c0 | 0x00b3f7c0 | exact | src/game/SPGonzago/_at_00b30000.cpp:2809 |
| cSpatialProxy::GetMatrix | 0x00b3f3a0 | 0x00b3f4a0 | exact | src/game/SPGonzago/_at_00b30000.cpp:2734 |

**Abduction beam and drop-to-ground locomotion**

- What the game does: cAbductionBeamLocomotion holds a target with a scale and rate, and has an enabled flag. Its Execute moves the abducted object along the beam. cDropToGroundLocomotion executes the drop of an item (for example loot) to the ground.
- What a mod could do: Change the abduction beam's pull or scale, or the speed items fall.
- Luau API suggested: `ribosome.space.beam.setRate(2.0)`.
- Value / difficulty: low / medium. Access: write-field, hook.
- Trust: verified = unchecked; function status: 1 exact, 2 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Beam scale default -1.0 and rate default 1.0 (constants, from the constructor). Open points: Execute bodies have no source line in the batch. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAbductionBeamLocomotion::cAbductionBeamLocomotion | 0x01030e80 | 0x01030e90 | exact | src/game/SPGonzago/SPSpaceGameBehaviorAbducted.cpp:636 |
| SP::cAbductionBeamLocomotion::Execute | 0x010317d0 | 0x010317e0 | equivalent | - |
| SP::cDropToGroundLocomotion::Execute | 0x01031ef0 | 0x01031f00 | equivalent | - |

**Projectile locomotion: ballistic, vertical rocket, straight line, path-following and space defense**

- What the game does: Each projectile has a locomotion: ballistic (Execute, CalculateFiringVelocity), vertical rocket (Execute), straight line (Execute), path following (Execute, PathUpdated, UpdateEndPoint), and space defense (constructor). These move the projectile each step.
- What a mod could do: Change how a projectile moves, for example faster, curved or homing, by changing its locomotion.
- Luau API suggested: `ribosome.hook('projectile.step', fn(projectile, dt))`.
- Value / difficulty: medium / medium. Access: hook.
- Trust: verified = unchecked; function status: 5 exact, 2 equivalent. Review: Not opened; judged only from the first-pass text. Open points: Code reading only; not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cBallisticLocomotion::Execute | 0x00cb4670 | 0x00cb4810 | exact | src/game/SPGonzago/SPWeapons.cpp:3097 |
| SP::cBallisticLocomotion::CalculateFiringVelocity | 0x00cb46f0 | 0x00cb4890 | equivalent | src/game/SPGonzago/SPWeapons.cpp:3122 |
| SP::cVerticalRocketLocomotion::Execute | 0x00cb4cc0 | 0x00cb4e50 | exact | src/game/SPGonzago/SPWeapons.cpp:3357 |
| SP::cStraightLineLocomotion::Execute | 0x00cb5090 | 0x00cb5220 | exact | src/game/SPGonzago/SPWeapons.cpp:3417 |
| SP::cPathFollowingLocomotion::PathUpdated | 0x00cb4a70 | 0x00cb4c00 | exact | src/game/SPGonzago/SPWeapons.cpp:3222 |
| SP::cPathFollowingLocomotion::Execute | 0x00cb76f0 | 0x00cb7840 | equivalent | src/game/SPGonzago/SPWeapons.cpp:4625 |
| SP::cSpaceDefenseMissileLocomotion::cSpaceDefenseMissileLocomotion | 0x00cb54a0 | 0x00cb5630 | exact | src/game/SPGonzago/SPWeapons.cpp:3525 |

**Animal AI runs on a time-of-day clock and a repair rate**

- What the game does: Resting creatures repair health at a rate from a global (g_fRepairRate, described in the source as the resting repair multiplier), and idle hold time comes from g_fIdleHold. Both are read by the behavior tree. The header comments name them only from their use.
- What a mod could do: Speed up or slow down healing while resting for a species by changing the rate global.
- Luau API suggested: `game.tuning.set('creature.repair_rate', v)`.
- Value / difficulty: medium / easy. Access: tuning, write-field.
- Trust: verified = code; function status: 2 exact. Review: Checked FUN_00d7ba20: rests heal via PartialRepair(maxHealth * g_fRepairRate * rate) and plays animation 0x261faae. The time-of-day part was not read. Data in the code: Globals g_fRepairRate (0x01687a24) and g_fIdleHold (0x01582e9c). Open points: Read from source only; not tested in game. The description of g_fRepairRate comes from a header comment, not from tracing its use.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::REST_Tick | 0x00d7ba20 | 0x00d7b9a0 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:8222 |
| SP::REST_Deactivate | 0x00d7baf0 | 0x00d7ba70 | exact | src/game/SPGonzago/SPAnimalBehaviorTrees.cpp:8250 |

### Creature stage triggers, animals and tribe

Named triggers, animal attributes and the Play mode and tribe state machines.

**Post and run named creature-stage triggers (CRG_ names)**

- What the game does: The creature stage posts named triggers through the trigger manager, for example CRG_AvatarDied, CRG_AvatarDied_Starvation, CRG_AvatarDied_SeaMonster, CRG_SpeciesMigrate. Cinematics are run by name with a hashed ID (CRG_FirstDNA, CRG_FirstPartUnlock, CRG_FirstPosse, CRG_TargetedCreature, CRG_SocialFailure). RunCinematicIfNotOccurred runs one only once and records it.
- What a mod could do: Post the game's own named triggers from a mod, or run a cinematic by name once. Listen for avatar death and species migration triggers.
- Luau API suggested: `game.creature.runCinematic('CRG_FirstPosse') ; game.creature.hasCinematicPlayed(name)`.
- Value / difficulty: medium / easy. Access: call, message, event.
- Trust: verified = code; function status: 4 exact. Review: Checked FUN_00d389d0: stores a noun ref on the terrain sphere and calls PostTrigger(id,1,1,0,0,0) on the trigger manager. Value lowered a step. Data in the code: Trigger names: CRG_AvatarDied, CRG_AvatarDied_Starvation, CRG_AvatarDied_SeaMonster, CRG_SpeciesMigrate, CRG_FirstDNA (0xea7666af), CRG_FirstPartUnlock (0xb721f66f), CRG_FirstPosse (0x532fb9d6), CRG_TargetedCreature (0x135f531f), CRG_SocialFailure (0x33e07240); cinematic-once tracking through the tutorial event log. Open points: Cinematic ID hashes are visible; the cinematic content lives in game data. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCreatureModeStrategy::RunCinematic | 0x00d389d0 | 0x00d389d0 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4517 |
| SP::cCreatureModeStrategy::RunCinematicIfNotOccurred | 0x00d399b0 | 0x00d399b0 | exact | match/slices/s00d39800/s00d39800.cpp |
| SP::cCreatureModeStrategy::HasCreatureTutorialOccurred | 0x00d38980 | 0x00d38980 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4499 |
| SP::cCreatureModeStrategy::ClearTutorialEvent | 0x00d38930 | 0x00d38930 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:4482 |

**Data-driven trigger records (health gain, terrain height, other actions)**

- What the game does: Triggers are read from a table keyed by event ID. Each trigger has an action type: type 0 adjusts the creature's combatant health within its max (clamped to 0..max), type 2 calls NotifyEvent to change the terrain height, type 3 runs another action. A trigger can be gated by a flag on the creature. Events come from fixed IDs 0xd335362b..0xd3353638.
- What a mod could do: Add custom triggers that heal or hurt a creature, or raise terrain, when a named event fires; read which triggers are active.
- Luau API suggested: `ribosome.on('creature.trigger', fn(event, trigger)) ; game.creature.postTrigger(name)`.
- Value / difficulty: medium / medium. Access: read-field, write-field, event, tuning, hook.
- Trust: verified = code; function status: 3 exact, 2 equivalent. Review: Opened the lifted function only; table layout not verified. Value lowered. Data in the code: Event IDs 0xd335362b, 0xd335362c, 0xd335362d, 0xd335362e, 0xd3353636, 0xd3353638; trigger action types 0, 2, 3; creature flag bit 9 of +0xb58 field. Open points: Trigger record layout is partly guessed (mField4 is the action type). The table is a fixed-size fixed_hash_map of 64 entries. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::cCreatureTriggerSystem::ReadTrigger | 0x00d46730 | 0x00d466e0 | exact | match/slices/s00d46730/s00d46730.cpp |
| `anonymous namespace'::cCreatureTriggerSystem::EvaluateTrigger | 0x00d46c30 | 0x00d46be0 | equivalent | src/game/SPGonzago/SPCreatureModeStrategy.cpp:7422 |
| `anonymous namespace'::cCreatureTriggerSystem::GetTrigger | 0x00d47630 | 0x00d475e0 | equivalent | src/game/SPGonzago/SPCreatureModeStrategy.cpp:7728 |
| `anonymous namespace'::cCreatureTriggerSystem::EvaluateEvent | 0x00d478b0 | 0x00d47860 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:7835 |
| cCreatureTriggerSystem trigger map ctor | 0x00d46610 | 0x00d465c0 | exact | src/game/SPGonzago/SPCreatureModeStrategy.cpp:7262 |

**Animal attributes: alert, herd, charm, pregnancy, mission and personality**

- What the game does: The animal attribute table registers named fields on the animal creature class: mPlayerAlertState, mNextSpecies, mHerd, mNoDamageTimer, mLastAvatarDamageTimer, mPregnantEggs, mUntargetDistanceTime, mOwnerMissionID, mPersonality, mColor, mCharmDamage, mCharmTime and mpCharmer. These cover how wild animals react to the player, herding, charm (taming), egg production and mission ownership.
- What a mod could do: Read or set an animal's alert state, herd, personality, colour or charm state, or make it pregnant, charmed or owned by a mission.
- Luau API suggested: `game.animal.get(a, 'mHerd'); game.animal.set(a, 'mPersonality', v)`.
- Value / difficulty: high / easy. Access: read-field, write-field, hook.
- Trust: verified = code; function status: 1 exact. Review: Checked InitSPCreatureAnimalAttributes: the table registers mPlayerAlertState (+0x101c), mNextSpecies (+0x1004), mHerd (+0x1674), mNoDamageTimer (+0xfc0), mLastAvatarDamageTimer (+0xfe0), mPregnantEggs (+0x1678) and more. These offsets are in a registration table, which is more reliable than a header, but should still be confirmed in game. Data in the code: Field names and hash keys (for example mPlayerAlertState 0xd2708c85, mNextSpecies 0x03f6565d, mHerd 0x72ae9fe0, mOwnerMissionID 0x92709161, mPersonality 0x72709236, mColor 0x042a2b01, mCharmDamage 0x0666441b, mCharmTime 0x06664451, mpCharmer 0x06664454). Offsets 0xfc0 to 0x169c. Open points: Offsets and hashes are from the decompile, so the mapping to live fields should be checked. Needs testing in game. Offsets taken from the attribute registration table, not from a header; confirm in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E251 (source name Simulator::InitSPCreatureAnimalAttributes) | 0x01334790 | 0x01334790 | exact | src/game/SPGonzago/SPCreatureAnimal.cpp:224 |

**Animal trap (sacrifice altar) state and update**

- What the game does: cAnimalTrap is a spatial game object with a state. SetState sets it, and state 5 clears a timer. Update checks an effect handle and, if not active, creates an effect at the trap's position and orientation. Construct sets two hashed names: trg_sacrifice_altar1 and TribalTools. Write serializes it with a fixed tag.
- What a mod could do: Read the trap's state, spawn its effect, or react when it changes state (for example, when a sacrifice happens).
- Luau API suggested: `game.tribal.trap(id).state ; ribosome.on('trap.state', fn(trap, state))`.
- Value / difficulty: low / medium. Access: read-field, write-field, event.
- Trust: verified = code; function status: 3 exact, 1 equivalent. Review: Checked SetState/Construct: SetState stores mState and clears m110 on state 5; nothing a modder can act on beyond that. Value lowered. Data in the code: Hashed names trg_sacrifice_altar1 (FNV) and TribalTools (FNV); serializer tag 0x1a80d26; write tag 0x61494bd; state field at +0x108 and timer at +0x110. Open points: The state numbers are not named. Effect id usage was not checked in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cAnimalTrap::SetState | 0x00bcb960 | 0x00bcbad0 | exact | src/game/SPGonzago/_at_00bc0000.cpp:6980 |
| cAnimalTrap::Construct | 0x00bcb980 | 0x00bcbaf0 | exact | src/game/SPGonzago/_at_00bc0000.cpp:6988 |
| cAnimalTrap::Update | 0x00bcbc80 | 0x00bcbdf0 | equivalent | src/game/SPGonzago/_at_00bc0000.cpp:7058 |
| cAnimalTrap::Write | 0x00bcbad0 | 0x00bcbc40 | exact | src/game/SPGonzago/_at_00bc0000.cpp:7029 |

**Tribe tutorial event hashes and raise path**

- What the game does: RaiseEvent (SignalTribeEvent) stores a hashed event name in the terrain sphere and cascades through a fixed chain of related events (0x064c010f -> 0x53203528 -> 0x83861976 -> 0x064d44f9 -> 0x064e70b3 -> 0x5ac72d7c -> 0x14363974). OnInput raises the first-step events from the player's keys (codes 0x11/0x12, 1-4, 9/0x10). DoNextTribeTutorial and HasTribeTutorialOccurred step and query the tutorial.
- What a mod could do: Trigger, skip or detect tutorial steps; add a custom tutorial step by raising a hashed event; gate a mission on a tutorial step having happened.
- Luau API suggested: `tribe.tutorial.raise(name) ; tribe.tutorial.occurred(name) ; ribosome.on('tribe.tutorial.step', fn)`.
- Value / difficulty: medium / medium. Access: call, event, read-field.
- Trust: verified = unchecked; function status: 3 exact, 1 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Event hashes: 0x064c010f, 0x53203528, 0x83861976, 0x064d44f9, 0x064e70b3, 0x5ac72d7c, 0x14363974, 0x056d1871 (cinematic guard), 0x064be5ff (tutorial-active gate), 0x064d44f9. Hash function is FNV-style (FNV1 seed 0x811c9dc5 used elsewhere in this batch). Tutorial mission text is per-step. Open points: Names of the hashed events are not recovered; the hashes are the only identifiers. Raising events out of order may break the chain. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cTribeModeStrategy::SignalTribeEvent | 0x00cd6980 | 0x00cd6b00 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:6199 |
| SP::cTribeModeStrategy::OnKeyDown | 0x00cd75f0 | 0x00cd7770 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:6444 |
| SP::cTribeModeStrategy::DoNextTribeTutorial | 0x00cd6130 | 0x00cd62b0 | equivalent | src/game/SPGonzago/SPTribeModeStrategy.cpp:5914 |
| SP::cTribeModeStrategy::HasTribeTutorialOccurred | 0x00cd4460 | 0x00cd45e0 | exact | src/game/SPGonzago/SPTribeModeStrategy.cpp:4981 |

**Creature sleep, call, sit and celebration timers**

- What the game does: Update runs each frame for the play-mode creature: it counts a sleep timer and switches sleep states (1 or 2 to 3, playing anim 0x4079851), runs a call state that spawns a visual effect 0xe1b24ddb and then a sit timer, and runs a celebrate state that turns the parent toward a target angle (ReachedMomTargetAngle) and then spawns the mom and baby celebration animations. UpdateBabyCelebrationTimes counts down up to four per-baby celebration timers and un-spawns a baby when its timer ends.
- What a mod could do: Read or set the sleep/call/sit/celebrate state, trigger a celebration or call, react when a baby is spawned, or lengthen the sleep timer.
- Luau API suggested: `game.play.sleepState() / game.play.celebrate() / ribosome.on('play.babySpawned', fn)`.
- Value / difficulty: medium / medium. Access: read-field, write-field, event, hook.
- Trust: verified = unchecked; function status: 3 exact. Review: Not opened; judged only from the first-pass text. Data in the code: cSPPlayMode fields: mSleepState (1,2,3), mSleepTimer, mSleepAnimTime (+0x28), mCallState, mCallAnimTime (+0x30), mSitAnimTime (+0x2C), mCelebrateState, mCelebrateTime (+0x34), mBabyCelebrateTime[4] at +0x40, mBabyPhotoMode (+0x51); anims 0x4079851, 0x4079859; effect 0xe1b24ddb; functions SetMomCelebrationAnim, SetBabyCelebrationAnim, GetLatestBabyIndex, SetBabySpawned. Open points: Field offsets taken from decompiled struct offsets; names like mSleepTimer are inferred. The celebrate and sleep transitions depend on animation completion, so forcing them may desync. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModeSubModeAction::Update | 0x0063a0a0 | 0x0063a090 | exact | src/game/SPEditors/SPSubModeAction.cpp:1121 |
| SP::cSPPlayModeSubModeAction::UpdateBabyCelebrationTimes | 0x00638790 | 0x00638780 | exact | src/game/SPEditors/SPSubModeAction.cpp:678 |
| SP::cSPPlayModeSubModeAction::ReachedMomTargetAngle | 0x00638810 | 0x00638800 | exact | src/game/SPEditors/SPSubModeAction.cpp:697 |

**Idle, look-around and walk animation selection in Play mode**

- What the game does: IsLookAroundIdle checks an animation ID against a fixed list of nine look-around idle animations. SetWalkAnimation picks walk and turn animations (it uses the 'in motion' anim 0x4079859 as a special case), sets the creature state to 2 and queues the idle animation (0x4485a0f or 0x4485a08 depending on the current idle state). SetIdleAnimation chooses the idle anim, and IsIdle reports whether the creature is idle.
- What a mod could do: Add or replace idle animations, tell a mod when the creature is doing a look-around idle, or force a walk style.
- Luau API suggested: `ribosome.on('creature.idleChanged', fn) / game.play.setIdleAnim(animId)`.
- Value / difficulty: medium / medium. Access: read-field, write-field, hook, tuning.
- Trust: verified = unchecked; function status: 3 exact, 1 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Look-around idles 0x4112345, 0x44d7f20, 0x411238e, 0x41123a5, 0x407986c, 0x4079862, 0x4079874, 0x4079879, 0x4330317; walk/idle anims 0x452b634, 0x452b64a, 0x4485a0f, 0x4485a08; mCurrIdleAnimState. Open points: Anim IDs are hashes whose names are not in the source; meaning inferred from usage only. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModeSubModeAction::IsLookAroundIdle | 0x00638890 | 0x00638880 | exact | src/game/SPEditors/SPSubModeAction.cpp:709 |
| SP::cSPPlayModeSubModeAction::SetWalkAnimation | 0x006388e0 | 0x006388d0 | exact | src/game/SPEditors/SPSubModeAction.cpp:724 |
| SP::cSPPlayModeSubModeAction::SetIdleAnimation | 0x00638fd0 | 0x00638fc0 | equivalent | src/game/SPEditors/SPSubModeAction.cpp:899 |
| SP::cSPPlayModeSubModeAction::IsIdle | 0x00638d90 | 0x00638d80 | exact | src/game/SPEditors/SPSubModeAction.cpp:865 |

### Editors: animated previews, limbs and spine

Systems that only run in the creature editor or its Play mode. Their reach into the creature stage is not established.

**Creature animation viewer app mode and its cheat commands**

- What the game does: SPAppModeCreatureAnimViewer holds a list of animation records (strings and values) and a cheat command, Cheat::Execute_880, that adds a new entry from a string argument to the viewer's list. The cheat's keyword string is not in this source file.
- What a mod could do: Drive the animation viewer from a script to add and preview animation entries, which is useful for testing a new creature animation.
- Luau API suggested: none suggested in the findings.
- Value / difficulty: low / easy. Access: call, message.
- Trust: verified = code; function status: 3 exact, 1 equivalent. Data in the code: Viewer record vector (string16 name, probability and float fields), cheat argument at MainArguments(1) Open points: Debug feature only. The keyword the cheat is registered under is not found in this file, so it may be a dev tool. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::cAnimViewerCheat::Execute (source name Cheat::Execute_880 (animation viewer cheat)) | 0x00a0d880 | 0x00a0d7f0 | exact | src/game/SPCreatureAnim/SPAppModeCreatureAnimViewer.cpp:212 |
| S::S (viewer record copy constructor) | 0x00a0d7a0 | 0x00a0d710 | exact | src/game/SPCreatureAnim/SPAppModeCreatureAnimViewer.cpp:187 |
| `anonymous namespace'::cViewerAnimData::~cViewerAnimData (source name RecVec::resize) | 0x00a0d660 | 0x00a0d5d0 | exact | src/game/SPCreatureAnim/SPAppModeCreatureAnimViewer.cpp:145 |
| AnimMgr::Init | 0x00a0f350 | 0x00a0f2d0 | equivalent | src/game/SPCreatureAnim/SPCreatureAnimManager.cpp:9843 |

**Animation selection from request and block flags**

- What the game does: GetAnimation takes a request and looks through the animation list. For each entry with an ID property list, it checks whether the request's anim ID matches. Entries that need certain block flags are checked against the model's blocks (the block flag test is done per block). The first fitting animation becomes the result with its play flag. If the request is the forced ID, it returns the forced animation directly. It only runs when the app-properties flag is set.
- What a mod could do: Choose or override which animation a creature plays for a given event, for example by changing a request or returning a custom animation ID for a creature with specific parts.
- Luau API suggested: `ribosome.hook('animation.choose', function(req) return override end)`.
- Value / difficulty: medium / medium. Access: hook, read-field.
- Trust: verified = code; function status: 1 equivalent. Review: Checked GetAnimation: filters the editor animation list by property 0xf150ffb0 (anim id list); this is the editor Play-mode animation manager. Data in the code: Animation-ID list property 0xf150ffb0; required-block-flag property 0xff50f753; forced-animation sentinel kForcedAnimID; gate on gAppProps->mpInner->mFlag. Open points: Block-flag matching is only partly read (per-block flag and position helper names are placeholders). Not tested in game. Applies to the editor animation manager only, not the creature stage.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorAnimationManager::GetAnimation | 0x0059dc70 | 0x0059dc70 | equivalent | src/game/SPEditors/SPEditorAnimationManager.cpp:373 |

**Drive animated creatures by ID (play, move, look, speed, visibility)**

- What the game does: The animated creature manager keeps creatures by ID. A creature can be added from a skin and model or from a model key, then played, moved, turned, made to look at a point, shown or hidden, set to moving, reset, or given movement and rotation speeds. Targets can be set with immediate and raw flags. Delayed events can be queued. Lookups return whether the creature exists, its position, and whether an animation is playing or finished.
- What a mod could do: Script creature actions from Luau: play a chosen animation on a creature, walk one to a point, aim its head at something, change its speed, or read whether it has finished an animation. Useful for cutscenes, custom poses, and automated demos.
- Luau API suggested: `game.creatures.play(id, animID); game.creatures.setSpeed(id, move, turn); game.creatures.lookAt(id, x, y, z); game.creatures.isDone(id)`.
- Value / difficulty: medium / medium. Access: call, write-field, read-field.
- Trust: verified = code; function status: 13 exact. Review: Checked AddCreature: editor animated creature manager (Play mode in the creature editor), builds a creature block from a skin and model. Not usable for creature-stage or in-world creatures, so value lowered. Data in the code: Creature ID is a uint32 key. Creature records are CreatureData objects; speeds stored as mMovementSpeed and mRotationSpeed. Animation is requested by a uint32 anim ID. Open points: This is the editor's animated-creature manager. Whether these creatures are the same objects that gameplay uses (in a stage or in Creature Feedback) is not shown here. Not tested in game. Editor-only system.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorAnimatedCreatureManager::AddCreature | 0x0059c830 | 0x0059c830 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1348 |
| SP::cSPEditorAnimatedCreatureManager::PlayAnimation | 0x0059cb10 | 0x0059cb10 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1418 |
| SP::cSPEditorAnimatedCreatureManager::SetCreatureSpeeds | 0x0059d0b0 | 0x0059d0b0 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1544 |
| SP::cSPEditorAnimatedCreatureManager::SetCreatureTargetPosition | 0x0059cf00 | 0x0059cf00 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1504 |
| SP::cSPEditorAnimatedCreatureManager::SetCreatureLookAtTarget | 0x0059cfb0 | 0x0059cfb0 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1520 |
| SP::cSPEditorAnimatedCreatureManager::SetCreatureTurnRate | 0x0059d180 | 0x0059d180 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1565 |
| SP::cSPEditorAnimatedCreatureManager::SetCreatureVisible | 0x0059ce30 | 0x0059ce30 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1484 |
| SP::cSPEditorAnimatedCreatureManager::SetCreatureMoving | 0x0059d1e0 | 0x0059d1e0 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1573 |
| SP::cSPEditorAnimatedCreatureManager::ResetCreature | 0x0059d240 | 0x0059d240 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1581 |
| SP::cSPEditorAnimatedCreatureManager::IsPlayingAnimation | 0x0059cd20 | 0x0059cd20 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1460 |
| SP::cSPEditorAnimatedCreatureManager::IsAnimationDone | 0x0059cdb0 | 0x0059cdb0 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1472 |
| SP::cSPEditorAnimatedCreatureManager::GetCreaturePosition | 0x0059d110 | 0x0059d110 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1554 |
| SP::cSPEditorAnimatedCreatureManager::AddDelayedEvent | 0x0059cb80 | 0x0059cb80 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1428 |

**Per-creature target position, angle and animation state**

- What the game does: Each editor animated creature record has setters for its target position (with an optional ground clamp), its target angle (with an update flag), whether an animation is interruptible, and the last animation played. A helper sets a flag bit on the underlying creature. WrapAngleToPi keeps angles in range.
- What a mod could do: Read or set where a creature should walk or face, and check whether its current animation can be interrupted.
- Luau API suggested: `game.creatures.setTarget(id, x, y, z, {groundClamp=true})`.
- Value / difficulty: medium / medium. Access: read-field, write-field.
- Trust: verified = unchecked; function status: 1 equivalent, 3 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Fields: target position, ground-clamp flag, target angle, last animation ID; creature flag bit kFlag150 set from a byte. Open points: Some names are placeholders (Simulator::cAnimatedData is inferred). Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorAnimatedCreatureData::SetTargetPosition | 0x0059b0f0 | 0x0059b0f0 | equivalent | src/game/SPEditors/SPEditorAnimatedCreatureData.cpp:52 |
| Simulator::cAnimatedData::SetTargetAngle | 0x0059b2f0 | 0x0059b2f0 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1189 |
| Simulator::cAnimatedData::IsAnimationInterruptible | 0x0059ae80 | 0x0059ae80 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1178 |
| Simulator::cAnimatedData::SetLastAnimationPlayed | 0x0059b420 | 0x0059b420 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1203 |

**Animated-event dispatch and timers**

- What the game does: Update advances a timer on every animated creature by the frame time. When a timer runs out it calls HandleAnimatedEvent and removes the entry. HandleAnimatedEvent looks up the creature, picks an animation through the animation manager, then sets the last animation, the play state, the event's speed (slow for a list of events) and a loop flag on the model. It also has a forced-animation path for one event ID. Event kinds are compared against a long list of hashes. MessagePost and MessageSend create an event info record (creature ID, block, model, baby flag, delay, loop, anim ID, speed) and post it to the message server.
- What a mod could do: Listen to animated events (for example, a block was attached or pinned, or a creature should play an action), and queue or replace animations from script.
- Luau API suggested: `ribosome.on('creature.animEvent', function(ev) ... end); ribosome.post(messageId, payload)`.
- Value / difficulty: medium / medium. Access: event, message, hook.
- Trust: verified = code; function status: 1 equivalent, 3 exact. Review: Checked Update: advances per-creature timers by msec and calls HandleAnimatedEvent on expiry. Editor-only manager (SPEditor*). Value lowered. Data in the code: Message IDs: 0xd1511790 (MessagePost), kAnimEventMessage (MessageSend). Forced event hash 0x04878ee8. Event kind hashes include 0x0eef6cd0, 0xb3a731ca, 0xe12a2ae7, 0xbd989484 and others (they choose slow or forced animations). Event record fields at offsets 0x0c (creature ID), 0x18 (kind), 0x24 (loop flag), 0x28 (anim ID). Open points: The forced-flag tests in HandleAnimatedEvent look at the event pointer's bits, which is a decompiler artifact, so the forced path may not behave as the code suggests. Event kind meanings are not named. Not tested in game. Editor-only system; uses raw offsets (+0x24, +0x28, +0x38) read directly in the function body.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorAnimatedCreatureManager::Update | 0x0059d610 | 0x0059d610 | equivalent | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1665 |
| SP::cSPEditorAnimatedCreatureManager::HandleAnimatedEvent | 0x0059d300 | 0x0059d300 | exact | src/game/SPEditors/SPEditorAnimatedCreatureManager.cpp:1593 |
| SP::cSPEditorAnimatedEventInfo::MessagePost | 0x0059d840 | 0x0059d840 | exact | src/game/SPEditors/SPEditorAnimationEvent.cpp:113 |
| SP::cSPEditorAnimatedEventInfo::MessageSend | 0x0059d8b0 | 0x0059d8b0 | exact | src/game/SPEditors/SPEditorAnimationEvent.cpp:131 |

**Animated creature preview and capture**

- What the game does: ShowCreature and HideCreature show or hide the animated creature in the editor. UpdateAnimatedCreature updates it. SetAnimCaptureOn turns animation capture on or off (a GIF or frame capture path, see cEditorGifRecord). TestCondition reads hashed condition IDs against dev flags and a config query (0x4ea96cb), so the editor UI can show or hide things.
- What a mod could do: Capture a creature animation from a mod; show the animated preview on demand; set custom editor conditions.
- Luau API suggested: `game.editor.creature.show(bool); game.editor.animCapture(on); ribosome.on('editor.animation_capture', fn)`.
- Value / difficulty: medium / medium. Access: call, read-field, tuning.
- Trust: verified = unchecked; function status: 4 exact, 2 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Condition IDs in TestCondition: 0x29930bb7 (always true), 0xb7b7acea (config query 0x4ea96cb), 0x32d61d9f (mode 0xdfad9f51), 0xaa9b2bd0 (mode 0x9ea3031a), 0x9b2b681c, 0x6d7524f9, 0x7fed6bf3, 0x7a0819fb, 0xfb1889ca, 0x60a3fd04, 0x4ade2e01, 0xde0b3ea5, 0xb10dafec, 0x017d4661, 0xd0092be3 (dev flags). Open points: Read from source only; not tried in the game. The meaning of each condition ID is not decoded. The GIF capture path is unconfirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAppModeEditorBase::EnableAnimIK (source name cEditor::ShowCreature) | 0x00573390 | 0x00573390 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8595 |
| cEditor::HideCreature | 0x00573330 | 0x00573330 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:8584 |
| cAppModeEditorBase::UpdateAnimatedCreature | 0x0057ae10 | 0x0057ae10 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:10530 |
| SP::cAppModeEditorBase::SetAnimCaptureOn | 0x00583c50 | 0x00583c50 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:12742 |
| cEditorGifRecord::FUN_00583900 | 0x00583900 | 0x00583900 | equivalent | src/game/SPEditors/SPAppModeEditorBase.cpp:12682 |
| SP::cAppModeEditorBase::TestCondition | 0x00575810 | 0x00575810 | exact | src/game/SPEditors/SPAppModeEditorBase.cpp:9401 |

**Apply non-deform animation tracks to a model**

- What the game does: InitNonDeformAnimations walks a list of about 95 sub-property keys from a capability property list. For each one that is present, it reads position, scale and fall-weight arrays and drives the model interface's Begin, Range, Set and End calls. Each value is interpolated between the range minimum and maximum by the scale array. A flag chooses between the fall-weight values and a default weight of 0.0.
- What a mod could do: Add or tune non-deform animation (position and scale tracks) on a creature's capabilities from data, without changing code.
- Luau API suggested: `ribosome.model.applyNonDeform(model, propGroup, propName, flag)`.
- Value / difficulty: medium / hard. Access: call, write-field.
- Trust: verified = unchecked; function status: 1 exact. Review: Not opened; judged only from the first-pass text. Data in the code: property hashes 0x047bf35f (sub-list), 0x047be908 (positions), 0x047be96f (scales), 0x684d16c (fall weights); default weight global g_defaultWeight. Open points: The key list (about 95 entries) is a global table not read in full. The iface interface is not decoded. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CapabilityManager::InitNonDeformAnimations | 0x00458f60 | 0x00459430 | exact | src/game/SPBake/SPEditorCapabilityManager.cpp:89 |

**Limb and hand badness scores with tuning weights**

- What the game does: The general calculator measures a limb joint: the upper and lower limb lengths, the distance from the original joint position, the change in each limb, the arm angle, the camera angle, the distance from the camera plane and from the symmetry plane, and the alignment of the planes. It flags invalid lengths when a limb is shorter or longer than the block's range. LoadTuning reads 14 float or bool weights from the tuning property list. The hand calculator sums these weighted terms into one score, and for flagged joints mixes it with a second score. Without a joint it returns 1000000.
- What a mod could do: Read or tune how the editor judges creature limbs (penalties for limb lengths, arm angles and camera alignment). Adjust the weights through tuning, or read the badness score to build a custom warning for an ugly or invalid creature.
- Luau API suggested: `game.editor.limbScore(joint) / ribosome.tuning.set('limb.armAngle', 0.5)`.
- Value / difficulty: medium / medium. Access: tuning, read-field, call.
- Trust: verified = code; function status: 2 exact, 1 equivalent. Review: Checked LoadTuning: reads 14 tuning values (floats and one bool) from a property list by hashed id, as claimed. Editor limb placement tuning; data only. Value lowered. Data in the code: Tuning IDs: 0x241149f (distance from original), 0x241204b, 0x2412051 (upper and lower limb change), 0x242175b, 0x2421763, 0x2421767, 0x2421776, 0x242177b (camera and symmetry planes, arm angle), 0x242359a, 0x242359e, 0x24235a4 (arm angle change, camera angle, invalid length), 0x2423fe1, 0x2423fda (limb lengths), 0x255d634 (snap to cardinal orientations, bool). Mode ID 0x14e0be29. Joint block flag bit 15 switches the hand score. Open points: Weight meanings are inferred from field names and the arithmetic. The hand calculator has a dead debug-array block that the decompiler left in; ignore it. The general calculator's first pass and the hand calculator both exist in the decompiled code, so check which one the game calls. Not tested in game. Editor creature builder only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorGeneralBadnessCalculator::SetTuningValues | 0x005a7930 | 0x005a79f0 | exact | src/game/SPEditors/SPEditorGeneralBadnessCalculator.cpp:168 |
| SP::cSPEditorGeneralBadnessCalculator::CalculateValues | 0x005a7d00 | 0x005a7dc0 | equivalent | src/game/SPEditors/SPEditorGeneralBadnessCalculator.cpp:191 |
| SP::cSPEditorHandBadnessCalculator::CalculateBadness | 0x005a85f0 | 0x005a86b0 | exact | src/game/SPEditors/SPEditorHandBadnessCalculator.cpp:124 |

**Moving and adding blocks on the spine**

- What the game does: BeginMoveBlock starts dragging a block along the spine; MoveBlock moves it and updates its coordinates; TryAppendVertebra adds a vertebra at the end of the spine; RemoveBlockFromSpine removes one; ClearAll empties the spine.
- What a mod could do: React to a block being added to or moved along the spine, or add blocks to a spine from a script (for example to build a template creature).
- Luau API suggested: `ribosome.on('spine.block_added', fn); editor.spine.appendBlock(block)`.
- Value / difficulty: medium / medium. Access: hook, call, event.
- Trust: verified = unchecked; function status: 4 equivalent, 1 exact. Review: Not opened; judged only from the first-pass text. Data in the code: block ref list (eastl fixed_vector of block refs); spine handle drag state. Open points: Hooks on these functions need care because they run inside the editor's drag loop. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorSpine::BeginMoveBlock | 0x005d43d0 | 0x005d4480 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:3407 |
| SP::cSPEditorSpine::MoveBlock | 0x005d4630 | 0x005d46e0 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:3458 |
| SP::cSPEditorSpine::TryAppendVertebra | 0x005d27e0 | 0x005d2890 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:2939 |
| SP::cSPEditorSpine::RemoveBlockFromSpine | 0x005d3300 | 0x005d33b0 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:3161 |
| SP::cSPEditorSpine::ClearAll | 0x005d31b0 | 0x005d3260 | exact | src/game/SPEditors/SPEditorSpine.cpp:3123 |

**Spine route, coordinates and surface routes**

- What the game does: CalcSpineRoute finds the best route around the spine outline using point and circle intersection helpers. CalcSpineCoordinates converts blocks to spine coordinates and RepinBlock re-pins a block to the spine. CalcSpineSurfaceRoutes builds the surface routes used when placing blocks along the spine.
- What a mod could do: Read spine coordinates of blocks to position custom parts; re-pin or compute routes from a script when an editor part is added.
- Luau API suggested: `editor.spine.coordinatesOf(block) ; editor.spine.repin(block)`.
- Value / difficulty: low / hard. Access: call, read-field.
- Trust: verified = unchecked; function status: 3 equivalent, 1 complete-not-exact. Review: Not opened; judged only from the first-pass text. Data in the code: spine coordinates per block; Circle records (0x24 bytes) in the belt outline. Open points: CalcSpineSurfaceRoutes is complete but not byte-exact. The geometry helpers are only partly named. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorSpine::CalcSpineRoute | 0x005ce9b0 | 0x005cea60 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:1921 |
| SP::cSPEditorSpine::CalcSpineCoordinates | 0x005cf110 | 0x005cf1c0 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:2049 |
| SP::cSPEditorSpine::RepinBlock | 0x005cf4f0 | 0x005cf5a0 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:2099 |
| SP::cSPEditorSpine::CalcSpineSurfaceRoutes | 0x005d4970 | 0x005d4a20 | complete-not-exact | src/game/SPEditors/SPEditorSpine.cpp:3520 |

**Legs on the spine: first and last**

- What the game does: GetFirstLeg and GetLastLeg return the leg records at each end of the spine.
- What a mod could do: Find the first and last legs of a spine to attach a custom part or to read leg count from a script.
- Luau API suggested: `editor.spine.firstLeg()`.
- Value / difficulty: low / easy. Access: call, read-field.
- Trust: verified = unchecked; function status: 2 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Leg records (limb structure, 0x54 bytes in retail per source comment). Open points: Leg struct layout is inferred from source comments. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorSpine::GetFirstLeg | 0x005d0ce0 | 0x005d0d90 | exact | src/game/SPEditors/SPEditorSpine.cpp:2170 |
| SP::cSPEditorSpine::GetLastLeg | 0x005d0d90 | 0x005d0e40 | exact | src/game/SPEditors/SPEditorSpine.cpp:2188 |

**Spine mass calculation**

- What the game does: CalcSpineMass sums the mass of the spine from its vertebrae and blocks.
- What a mod could do: Read the computed spine mass to show a creature's weight in a mod UI or to balance custom parts.
- Luau API suggested: `editor.spine.mass()`.
- Value / difficulty: low / easy. Access: call.
- Trust: verified = unchecked; function status: 1 exact. Review: Not opened; judged only from the first-pass text. Open points: Units are the Havok mass units; not confirmed the scale. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorSpine::CalcSpineMass | 0x005d3100 | 0x005d31b0 | exact | src/game/SPEditors/SPEditorSpine.cpp:3101 |

**Spine damping (loose state) applied to all vertebrae**

- What the game does: SetTuning walks every vertebra rigid body and writes mSpineLooseLinearDamping and mSpineLooseAngularDamping into the motion, then calls FUN_005d1ba0. This is what makes the spine loose or floppy while it is being edited.
- What a mod could do: Tune how floppy the editor spine feels by changing the two damping values, or read them to show the state in a mod UI.
- Luau API suggested: `tuning.set('spine.loose_linear_damping', 0.5)`.
- Value / difficulty: low / easy. Access: write-field, tuning.
- Trust: verified = unchecked; function status: 1 exact. Review: Not opened; judged only from the first-pass text. Data in the code: fields mSpineLooseLinearDamping, mSpineLooseAngularDamping on cSpine76; hkRigidMotion mLinearDamping / mAngularDamping. Open points: Values come from editor tuning, not a confirmed property ID. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSpine76::SetTuning | 0x005d2740 | 0x005d27f0 | exact | src/game/SPEditors/SPEditorSpine.cpp:2910 |

**Vertebra rigid-body chain construction and constraints**

- What the game does: Builds the editor spine as a chain of Havok vertebra bodies. Each body gets an axial (planar) constraint to the world at the first and last vertebra, and hinge constraints between consecutive vertebrae, then gets its collision filters set in order. CreateVertebraBody and AddVertebraBody make bodies from a scale and transform; the chain build is run by the spine rebuild.
- What a mod could do: Read the vertebra chain or its constraints to build tools that inspect a creature's spine; change constraint setup (for example hinge limits) to make spines stiffer or looser; add an overlay or debug draw of the spine.
- Luau API suggested: `game.creature.spine(id) returns read-only vertebra list; ribosome.hook(0x005d1f30, fn) to observe chain rebuilds`.
- Value / difficulty: low / hard. Access: read-field, hook.
- Trust: verified = unchecked; function status: 3 equivalent, 1 exact. Review: Not opened; judged only from the first-pass text. Data in the code: mVertebrae red-black map of cSPEditorVertebraInfo (mpRigidBody, mpPlanarConstraint); mSpineVertebraHavokPaddingFactor; mVertebraHalfWidth; mFirstVertebra / mLastVertebra. Open points: The Spine class is the editor-side spine model; not confirmed it maps 1:1 to the in-game creature skeleton. Havok types are stubbed in the source, so field offsets are inferred. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorSpine::CreateVertebraBody | 0x005cdd00 | 0x005cddb0 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:1763 |
| SP::CreateAxialConstraintData | 0x005ce0c0 | 0x005ce170 | exact | src/game/SPEditors/SPEditorSpine.cpp:1786 |
| cSpine76 chain build (FUN_005d1f30) | 0x005d1f30 | 0x005d1fe0 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:2717 |
| SP::cSPEditorSpine::UpdateVertebraeOrderAndCollisionFilters | 0x005d1d40 | 0x005d1df0 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:2670 |

**Spine simulate-on/off switch**

- What the game does: SetIsSimulating toggles whether the spine is being simulated (the physics bodies are live) using a flag on the spine object.
- What a mod could do: Pause or resume the spine simulation from a script, for example to freeze a creature preview while a mod UI is open.
- Luau API suggested: `editor.spine.setSimulating(false)`.
- Value / difficulty: low / easy. Access: call, write-field.
- Trust: verified = unchecked; function status: 1 exact. Review: Not opened; judged only from the first-pass text. Data in the code: spine simulating flag (set by SetFlag(bool, int)). Open points: Only the flag write is read; not confirmed every consumer of the flag. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorSpine::SetIsSimulating | 0x005d1600 | 0x005d16b0 | exact | src/game/SPEditors/SPEditorSpine.cpp:2470 |

**Dynamic and static spine tuning loaders**

- What the game does: LoadStaticTuning and LoadDynamicTuning read spine tuning values at init; the dynamic one currently does nothing in this code.
- What a mod could do: Replace the tuning values the spine loads, if they are exposed through the tuning system.
- Luau API suggested: `tuning.reload('spine')`.
- Value / difficulty: low / medium. Access: tuning, hook.
- Trust: verified = unchecked; function status: 2 equivalent. Review: Not opened; judged only from the first-pass text. Open points: The bodies of these loaders are empty in this decompilation, so the values they read may come from elsewhere. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorSpine::LoadStaticTuning | 0x005cf830 | 0x005cf8e0 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:2154 |
| SP::cSPEditorSpine::LoadDynamicTuning | 0x005ce300 | 0x005ce3b0 | equivalent | src/game/SPEditors/SPEditorSpine.cpp:1858 |

**Rig block model transforms and spine handles**

- What the game does: The rig block model recomputes its transforms each update. Spine handles give an attach point, and handles have a state and an enabled flag.
- What a mod could do: Read or move the attach points for a creature's rig blocks, or toggle handles from a script.
- Luau API suggested: `rig.attachPoint(block) ; rig.setHandleEnabled(handle, true)`.
- Value / difficulty: low / medium. Access: read-field, write-field, call.
- Trust: verified = unchecked; function status: 5 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Handle state and enabled flags are ints and bools. Open points: Attach point meaning is inferred from the name. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorRigblockModel::UpdateModelTransforms | 0x005a8d20 | 0x005a8de0 | exact | src/game/SPEditors/_at_005a0000.cpp:592 |
| SP::cSPEditorHandleSpine::GetAttachPoint | 0x005a8b20 | 0x005a8be0 | exact | src/game/SPEditors/_at_005a0000.cpp:556 |
| cHandleish::SetState | 0x005a8a60 | 0x005a8b20 | exact | src/game/SPEditors/_at_005a0000.cpp:528 |
| cHandleish::SetEnabled | 0x005a8a80 | 0x005a8b40 | exact | src/game/SPEditors/_at_005a0000.cpp:537 |
| SP::cSPEditorHandle::GetPropListKey | 0x005a8900 | 0x005a89c0 | exact | src/game/SPEditors/_at_005a0000.cpp:522 |

**Spine collision layers in the editor**

- What the game does: The spine collision filter keeps a 32-bit lookup table for each layer. enableCollisionsBetween and disableCollisionsUsingBitfield set and clear bits, and isCollisionEnabled checks a pair of layers for body, input or ray cast.
- What a mod could do: Allow or disable collisions between spine parts, for example to let mod limbs pass through each other.
- Luau API suggested: `editor.collisions.enable(layerA, layerB)`.
- Value / difficulty: low / medium. Access: write-field, call.
- Trust: verified = unchecked; function status: 4 exact. Review: Not opened; judged only from the first-pass text. Data in the code: Table m_collisionLookupTable[32] of 32-bit masks. Open points: The layer numbers are not named. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SPSpineCollisionFilter::enableCollisionsBetween | 0x005eff70 | 0x005efff0 | exact | src/game/SPEditors/_at_005e0000.cpp:2313 |
| SPSpineCollisionFilter::disableCollisionsUsingBitfield | 0x005effa0 | 0x005f0020 | exact | src/game/SPEditors/_at_005e0000.cpp:2322 |
| SPSpineCollisionFilter::isCollisionEnabled | 0x005efd80 | 0x005efe00 | exact | src/game/SPEditors/_at_005e0000.cpp:2247 |
| SPSpineCollisionFilter::SPSpineCollisionFilter | 0x005effe0 | 0x005f0060 | exact | src/game/SPEditors/_at_005e0000.cpp:2336 |

**Animation panel info loading**

- What the game does: cSPPlayModeAnimation::LoadAllAnimInfo asks the resource manager for every resource key in the play-mode animation group (filter id 0xb1b104 with the type filter) and loads a panel-info record for each one.
- What a mod could do: Add new animation entries to play mode by registering resources in that group, or list the available play-mode animations.
- Luau API suggested: `game.playmode.animations() returns the loaded animation list`.
- Value / difficulty: medium / medium. Access: call.
- Trust: verified = unchecked; function status: 1 exact. Review: Not opened; judged only from the first-pass text. Data in the code: resource group 0xb1b104; resource type filter gResourceTypeFilter; key filter fields -1 and 0xb1b104. Open points: Group id is the same as the trigger group in ToggleTriggerConfig; that match is a shared id, not confirmed to be the same collection. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPPlayModeAnimation::LoadAllAnimInfo | 0x0062f1e0 | 0x0062f210 | exact | src/game/SPEditors/_at_00620000.cpp:997 |

**Read and page the play mode animation list**

- What the game does: The animation panel reads its items from a resource property list. LoadAnimInfo reads an animation ID, four images, icon ID, baby animation ID, baby delay and speed, four extra properties, and a name. LoadPanelInfo reads a panel order and icon. GetAnimCount and GetExpansionAnimInfo report counts and extra-animation info. NextAnimWindowSet and PreviousAnimWindowSet page through the list.
- What a mod could do: Add a custom animation to the play-mode panel by giving a resource property list the right property IDs, or read the list to show what animations a creature has. Could help a mod expose its own animations in the UI.
- Luau API suggested: `ribosome.playmode.animations() -> list of { id, name, babyDelay, babySpeed }`.
- Value / difficulty: medium / medium. Access: read-field, tuning.
- Trust: verified = code; function status: 3 exact, 1 equivalent. Review: Checked LoadAnimInfo: reads animation id, four images and icon from a property list by hashed ids. Data in the code: Property IDs: anim 0x486039f, images 0x4864a96-0x4864a99, icon 0x70204d2, baby anim 0x4879ca4, baby delay 0x4879ca6, baby speed 0x4879ca5, name 0x5c3eb47, order 0x5c43a40, icon 0x5c54e7e, shadow 0x5c54e7f, list 0x48676c2, props 0x703212d/0x70338db/0x70338e4/0x70338e9. Open points: Property IDs are hashes with no names in this file. The panel windows are tied to UI IDs. Not tried in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlayModeAnimation::LoadAnimInfo | 0x0062ec90 | 0x0062ecc0 | exact | src/game/SPEditors/SPPlayModeAnimation.cpp:461 |
| SP::cSPPlayModeAnimation::GetAnimCount | 0x0062e4b0 | 0x0062e4e0 | exact | src/game/SPEditors/SPPlayModeAnimation.cpp:244 |
| SP::cSPPlayModeAnimation::LoadPanelInfo | 0x0062efb0 | 0x0062efe0 | exact | src/game/SPEditors/SPPlayModeAnimation.cpp:525 |
| SP::cSPPlayModeAnimation::UpdateButtonImages | 0x0062e7e0 | 0x0062e810 | equivalent | src/game/SPEditors/SPPlayModeAnimation.cpp:351 |

### UI animation and engine drawing

Tweens for windows and objects, and generic mesh and baked-animation helpers.

**Tween window and object properties with easing, delays and completion callbacks**

- What the game does: SPUIAnimation builds time functions (ramp, smooth ramp, interpolation) and animations that act on a window: position, rotation, scale, size, shade and shade alpha, oscillating fill, plus a generic object animation with setter/getter and an event callback. cSPUIAnimator holds a list of running animations and steps them each frame, clamping dt to a maximum. A finished animation is shut down and released. Sequences are lists of animation infos.
- What a mod could do: Animate a mod's UI (slide a panel in, pulse a button, fade a notice out); run code when an animation ends via the event callback; drive any object property through the generic animation.
- Luau API suggested: `ui.tween(window, 'position', {to=..., duration=0.4, ease='smooth', onDone=fn}); ui.tween(obj, prop, ...)`.
- Value / difficulty: medium / medium. Access: call, hook, event.
- Trust: verified = unchecked; function status: 16 exact, 2 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Animation timing uses SPUIHelpers::GetElapsedSeconds and a max frame delta (g_maxFrameDelta). Timer parameters: duration, preDelay, postDelay, easeIn, easeOut. Object animations take a setter, getter, from/to values and an event function. Open points: Static reading only. 007f6170 (damped periodic timer) is not byte-exact, so use its lifted slice with care. The generic object setter/getter signature was not checked against a real caller. Not run in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SPUICreateAnimationTimerRamp | 0x007f6040 | 0x007f6160 | exact | src/game/Spui/SPUIAnimation.cpp:435 |
| SPUICreateAnimationTimerSmoothRamp | 0x007f60d0 | 0x007f61f0 | exact | src/game/Spui/SPUIAnimation.cpp:456 |
| SPUICreateAnimationTimerInterpolation | 0x007f7eb0 | 0x007f7fd0 | equivalent | src/game/Spui/SPUIAnimation.cpp:1387 |
| SPUICreateWindowAnimationTargetPosition | 0x007f7050 | 0x007f7170 | exact | src/game/Spui/SPUIAnimation.cpp:1009 |
| SPUICreateWindowAnimationRotation | 0x007f7290 | 0x007f73b0 | exact | src/game/Spui/SPUIAnimation.cpp:1076 |
| SPUICreateWindowAnimationTargetScale | 0x007f7340 | 0x007f7460 | exact | src/game/Spui/SPUIAnimation.cpp:1102 |
| SPUICreateWindowAnimationTargetSize | 0x007f73e0 | 0x007f7500 | exact | src/game/Spui/SPUIAnimation.cpp:1119 |
| SPUICreateWindowAnimationTargetShadeAlpha | 0x007f7530 | 0x007f7650 | exact | src/game/Spui/SPUIAnimation.cpp:1159 |
| SPUICreateWindowAnimationTargetShade | 0x007f75d0 | 0x007f76f0 | exact | src/game/Spui/SPUIAnimation.cpp:1175 |
| SPUICreateWindowAnimationTargetOscillatingFill | 0x007f7670 | 0x007f7790 | exact | src/game/Spui/SPUIAnimation.cpp:1195 |
| SPUICreateObjectAnimation | 0x007f7740 | 0x007f7860 | exact | src/game/Spui/SPUIAnimation.cpp:1216 |
| cSPUIAnimator::Update | 0x007f63b0 | 0x007f64d0 | exact | src/game/Spui/SPUIAnimation.cpp:546 |
| cSPUIAnimator::AddAnimation | 0x007f8d10 | 0x007f8e30 | exact | src/game/Spui/SPUIAnimation.cpp:1711 |
| cSPUIAnimationSequence::AddAnimation | 0x007f8fd0 | 0x007f90f0 | exact | src/game/Spui/SPUIAnimation.cpp:1757 |
| cSPUIAnimationSequence::Update | 0x007f9230 | 0x007f9350 | exact | match/slices/s007f8540/s007f8540.cpp |
| cSPUIAnimator::RemoveAnimation | 0x007f6210 | 0x007f6330 | equivalent | src/game/Spui/SPUIAnimation.cpp:491 |
| cSPUIAnimator::HasAnimation | 0x007f62c0 | 0x007f63e0 | exact | src/game/Spui/SPUIAnimation.cpp:510 |
| cSPUIAnimator::Empty | 0x007f6340 | 0x007f6460 | exact | src/game/Spui/SPUIAnimation.cpp:528 |

**UI animation curves: ramp and damped periodic with parameters**

- What the game does: Two time-function objects give UI animations their easing. The ramp is set with a duration and pre and post values and evaluates a curve over time. The damped periodic function takes duration, pre, post, a frequency and a damping value, and evaluates a decaying oscillation. SPUICreateAnimationSequence builds a 0x1c-byte animation sequence object with the function attached. Sequences are kept in an animation-info vector.
- What a mod could do: Build custom UI motion for a mod's panels (ramps, springy bounces) by creating sequences with these curves and attaching them to windows.
- Luau API suggested: `ui.anim.ramp(window, duration, pre, post); ui.anim.dampedPeriodic(window, duration, pre, post, freq, damping)`.
- Value / difficulty: medium / easy. Access: call.
- Trust: verified = unchecked; function status: 4 exact, 2 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Sequence object 0x1c bytes, allocator name 'UI/cSPUIAnimationSequence', vtable 0x0141542c. Meanings of the pre and post parameters are inferred from the setter code. Open points: The eval bodies are only partly read. The parameter meanings are inferred. The equivalence of the factory is recorded in the status. Not tested.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIBehaviorTimeFunctionRamp::SetParams | 0x007fd4a0 | 0x007fd5c0 | exact | src/game/Spui/_at_007f0000.cpp:376 |
| cSPUIBehaviorTimeFunctionRamp::v22 (eval) | 0x007fd4e0 | 0x007fd600 | exact | src/game/Spui/_at_007f0000.cpp:386 |
| cSPUIBehaviorTimeFunctionDampedPeriodic::SetParams | 0x007fd650 | 0x007fd770 | exact | src/game/Spui/_at_007f0000.cpp:407 |
| cSPUIBehaviorTimeFunctionDampedPeriodic::v22 (eval) | 0x007fd790 | 0x007fd8b0 | equivalent | src/game/Spui/_at_007f0000.cpp:438 |
| Damped::v25 | 0x007fd840 | 0x007fd960 | exact | src/game/Spui/_at_007f0000.cpp:458 |
| SPUICreateAnimationSequence | 0x007f9340 | 0x007f9460 | equivalent | src/game/Spui/_at_007f0000.cpp:235 |

**Procedural mesh and vertex attribute builders**

- What the game does: MeshBuilder (pushV8, pushV30, addColors, addBulk120, addDiff134_hi) and MeshBuilder8/MeshBuilderUV (addIndices0, addIndicesSlot, CompactAttributeVertices) build vertex and index arrays with color, UV and skin data. These are the runtime mesh construction tools for effects and generated geometry.
- What a mod could do: Build custom geometry (ribbons, trails, markers) at runtime, with colors and UVs.
- Luau API suggested: `local b = game.mesh.builder(); b:pushVertex(...); b:addIndices(...)`.
- Value / difficulty: low / hard. Access: call.
- Trust: verified = unchecked; function status: 2 exact, 1 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Vertex attributes: positions, colors, UVs, skin weights. Index arrays. Open points: The builder internals are generic and the attribute layout is inferred. Needs testing in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| MeshBuilder::pushV8 | 0x00716700 | 0x00716770 | exact | src/game/SPEngine/_at_00710000.cpp:1729 |
| MeshBuilder::pushV188_2 | 0x00716bf0 | 0x00716c60 | exact | src/game/SPEngine/_at_00710000.cpp:1801 |
| MeshBuilderUV::CompactAttributeVertices | 0x00718820 | 0x00718890 | equivalent | src/game/SPEngine/_at_00710000.cpp:2303 |

**Baked animation cache and render arena creation**

- What the game does: GetBakedAnimations looks up baked animation data through the resource manager using a key built from the arena ID, or collects arena objects when no cached copy exists. CreateArena builds a render arena from baked frame records and makes render objects for them. The cache is keyed by a special resource type ID 0x2f4e681b.
- What a mod could do: Little. A mod could inspect or prewarm baked animations. Mostly useful for understanding asset caching.
- Luau API suggested: `none planned`.
- Value / difficulty: low / hard. Access: call.
- Trust: verified = unchecked; function status: 3 equivalent. Review: Not opened; judged only from the first-pass text. Data in the code: Resource type 0x2f4e681b; arena key bits 0x40000000, 0x600000, 0x1f000000 masks. Open points: Partial understanding of the key format. Not tested in game.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAnimationBaker::GetBakedAnimations | 0x006c1ae0 | 0x006c1b10 | equivalent | src/game/SPEngine/SPGraphicsAnimationBaker.cpp:162 |
| SP::CreateArena | 0x006c24b0 | 0x006c2540 | equivalent | src/game/SPEngine/SPGraphicsArenaUtils.cpp:228 |
| `anonymous namespace'::cBakedArenaResource::cBakedArenaResource (source name cBakedArenaResource ctor) | 0x006c22b0 | 0x006c2340 | equivalent | src/game/SPEngine/SPGraphicsArenaUtils.cpp:191 |

### Not useful for mods

- Animal rank (GetRank stub): returns 0.0f, nothing to read or change.
- Animation curve sampling (Curve1c58, Curve3c44, Curve1c1c, Curve760): internal math helpers with no mod use.
- Animation event record converters (v9 to v10, v11 to v12): file-format migration only.
- Gait file name and tilt stubs (ComposeGaitFileName, CalcTiltAngle): empty in the decompile, so nothing to hook.
- Spine tuning loaders (LoadStaticTuning, LoadDynamicTuning): empty bodies in the decompile.
- Baked animation cache and arena creation: asset caching internals; the findings plan no API.
- Procedural mesh builders and CTrack evaluation: generic internals whose use in creature animation is not shown.
- Pose blending helpers (Blend9, BlendQ) and layout path sections: internal math, low value.
- Locomotion request defaults and steering internals: plain defaults or machine-shaped code, listed above only for completeness.

# Animation and IK

Wander, Agro and every colossus are posed by the same code. Each tick a character goes through two passes. The
**control pass** decides which motion plays and moves it on. The **geometry pass** samples the motion, blends it
with the last one, moves the body by the motion's root, lets the IK adjust the pose, and builds the matrices the
model is drawn with. What differs between characters is their data: which motions they have, how one leads to
another, and which IK each motion runs.

## Skeletons and motions

A **skeleton** (`.skb`, see [Game data](data.md)) is a tree of nodes. Each node has an offset from its parent and a
rest rotation. A skeleton can also have **option nodes**: extra nodes that hang from a node and carry no mesh, such as
the IK feet `OptBone_IKFoot*`. `InitCharacterObj` <a class="aom-src" href="aom-src:src/manager/character/character_obj/init_character_obj.h#InitCharacterObj" title="The source on GitHub" aria-label="Source"></a>
reads the skeleton from the character's definition and sizes the per-node buffers from it.

A **pose** is one rotation per node. `GetMotionMatrix` <a class="aom-src" href="aom-src:src/manager/motion/motion_direct_resource_frame.h#GetMotionMatrix" title="The source on GitHub" aria-label="Source"></a>
walks the tree from the root and builds each node's world matrix from its parent's matrix, its own rotation, and its
offset times the character's scale.

A **motion** is a record in the character's motion table (Wander's is `ph_motion_def`). It names an `.anb` animation
and says how to play it:

| In the motion record | What it is for |
|---|---|
| The animation and its frame rate | What is sampled, and how fast |
| The root-dynamics kind | How the motion's root moves the body ([below](#root-motion)) |
| The IK chain | Which IK runs while it plays ([below](#the-ik-pass)) |
| Entry and leave code | Up to five functions run as it starts, two as it ends |
| The shift list | Its transitions to other motions ([below](#choosing-a-motion)) |
| A water depth and speed | A slower play rate when the character is deeper in water |
| Flags | Among them: whether the head may gaze (bit 0), no blend-in (bit 18), and the [wall bits](climbing.md#push-and-fly-walls) |

## Choosing a motion

Each character is in a **control mode**. A mode is a list of rows. The character's script picks the mode and sets
**control statuses** (`CharaCtrlSetScriptCtrlStatus`); for a colossus that is its brain, see
[A colossus](colossus.md#the-brain).

Each tick the control pass walks the mode's rows in `collisionSubtaskDispatch`
<a class="aom-src" href="aom-src:src/manager/collision/collision_subtask.h#collisionSubtaskDispatch" title="The source on GitHub" aria-label="Source"></a>
(a name the port gave it). A row has:

- **conditions**, tested in turn by `evalCharaCtrlConditionRow`; all must pass;
- optionally a **control status**: while it is set (by the script, or by other game code), the row passes even if a
  condition failed; a row of the other mode is blocked by it instead;
- a **key**: what the row asks for.

Most keys are a motion-change request: the key is stored on the character (`RequestCharacterClassMotionChangeWithParam`).
The `MotOriKind_` keys adjust instead: they turn the character toward a direction (from the input, the wind, the
slope, a wall), speed the play up or down, make it slip, or switch to another control mode and walk that mode's rows.

A key is not a motion. Where it leads is up to the motion that is playing: its **shift list** holds entries of the
form "from this motion, on this key, go to that motion". Wander's are in `ph_motion_orient`.

Then `GetMainAnimation` <a class="aom-src" href="aom-src:src/manager/animation/animation_class.h#GetMainAnimation" title="The source on GitHub" aria-label="Source"></a>
moves the motion on. `setupAnimationSlot` <a class="aom-src" href="aom-src:src/manager/animation/animation_slot_blend.h#setupAnimationSlot" title="The source on GitHub" aria-label="Source"></a>:

1. advances the frame by the time step times the play rate (`GetMotionFrame`). The play rate is the motion's frame
   rate times the character's speed scale, the motion's own speed, the play speed ratio, the water scale and the
   stretch ratio;
2. looks for a shift. With a request waiting, `setupCrossfadeAnimSlot`
   <a class="aom-src" href="aom-src:src/manager/animation/motion_setup_slot.h#setupCrossfadeAnimSlot" title="The source on GitHub" aria-label="Source"></a>
   looks for an entry for the playing motion and that key. Otherwise, or when no entry matched,
   `setupSingleAnimSlot` <a class="aom-src" href="aom-src:src/manager/animation/motion_setup_slot.h#setupSingleAnimSlot" title="The source on GitHub" aria-label="Source"></a>
   looks for the motion's **else** entry, which fires at a set frame or when the motion ends;
3. clears the request. A key the playing motion has no entry for is dropped.

An entry gives the next motion, when the shift may happen (once the playing motion passes a set frame, or when it
ends), the blend length and a callback. The new motion starts where the left-over time of the tick puts it.

## Changing motion

When a shift is found, `startMotionTransition` <a class="aom-src" href="aom-src:src/manager/motion/motion_transition.h#startMotionTransition" title="The source on GitHub" aria-label="Source"></a>
(a name the port gave it) switches:

- A script's control status can carry enter, leave and cancel functions. The live one leaves. If a passing row held
  the status the script is waiting on and this shift answers that row's request, the status becomes live and enters;
  otherwise it is cancelled.
- The old motion's leave code runs, then the new motion's entry code.
- `ForceAcceptMotion` <a class="aom-src" href="aom-src:src/manager/root_dynamics/motrootdyn_startmotionfall.h#ForceAcceptMotion" title="The source on GitHub" aria-label="Source"></a>
  makes the new motion current and sets the blend-in length: the entry's blend frames times the motion's stretch, at
  most the motion's length.
- Going into a fall motion, the take-off velocity is worked out (`calcJumpTakeoffVelocity`).
- A motion whose root kind is `DIRECTPLAY` turns the character's collision off; changing to any other kind turns it
  back on.
- The new motion can name two animation objects; they are started and play in step with it.

## Blending

**Blend-in.** `advanceMainMotion` <a class="aom-src" href="aom-src:src/manager/animation/character_anim_mode_dispatch.h#advanceMainMotion" title="The source on GitHub" aria-label="Source"></a>
sets a blend ratio each tick: the frame over the blend-in length, until it reaches 1. A motion with flag bit 18, or a
character with blending off, starts at 1. A blend-out ratio is kept the same way.

In the geometry pass `CalcNodeInterp` <a class="aom-src" href="aom-src:src/manager/character/calc_node_interp.h#CalcNodeInterp" title="The source on GitHub" aria-label="Source"></a>
applies it. At 1 the motion's rotations are used as they are. Below 1 it keeps a blended pose: each tick every node's
rotation moves from its last value toward the new motion's by the ratio, and is normalised. So the new motion takes
over from wherever the body was.

**Addition motions.** A character has slots for extra motions played on top of the main one, such as a reaction. The
control mode has a second list of rows for them: `requestChildConditionAdditionMotions` tests each row's conditions and
requests the motion of each row that passes (`RequestCharacterClassAdditionMotionChange`). `GetSubAnimation`
<a class="aom-src" href="aom-src:src/gamecore/character/sub_animation_slots.h#GetSubAnimation" title="The source on GitHub" aria-label="Source"></a>
moves the slots on. `AddCharacterClassSubGeometries` <a class="aom-src" href="aom-src:src/manager/character/character_class_core.h#AddCharacterClassSubGeometries" title="The source on GitHub" aria-label="Source"></a>
adds them into the pose, each by its own weight, averaged when the character is set to. An addition motion's root kind
says when it is added: before the IK, after it, or onto the finished matrices.

**Following a partner.** A character can also play in step with another (its sync mode): each tick it takes its
partner's frame and finds its own motion for the partner's. Ending a ride, `nico_ResetPlayerHorseRidingControl`
<a class="aom-src" href="aom-src:src/gamecore/horse/horse_bridle.h#nico_ResetPlayerHorseRidingControl" title="The source on GitHub" aria-label="Source"></a>
gives Wander and Agro their own control back and clears Wander's sync mode.

## Root motion

A motion moves the body through its **root**: an offset and a move each frame. In the geometry pass
`processAnimationIK` <a class="aom-src" href="aom-src:src/manager/animation/process_animation_ik.h#processAnimationIK" title="The source on GitHub" aria-label="Source"></a>
(a name the port gave it) samples the root (`charrootdyn_getMotionRootInfo`) and the node rotations for the frame. It
scales the root by the character's scale (the move also by its root scale ratio) and adds the addition motions'
roots.

The motion's **root-dynamics kind** decides what the move does. `GetCharaRootDynamics`
<a class="aom-src" href="aom-src:src/manager/root_dynamics/get_chara_root_dynamics_subtree.h#GetCharaRootDynamics" title="The source on GitHub" aria-label="Source"></a>
runs the handler for the kind:

| Kind | What runs |
|---|---|
| `XZ`, `XZFIT` | `xz`, `xzfit`: the move across the ground, with collision |
| `FREEFALL`, `FREEFALL_FORCESTOP`, `FALL_WITH_MOTION` | `updateCharacterPhysics`: a fall |
| `EDGEPOINT`, `EDGEXZ` | `edgepoint`, `edgexz` |
| `PARENTPOINTXZFIT` | `parentpointxzfit` |
| `PENDULUM`, `CHAINHANG` | `pendulum`: a swing |
| `CHARNODE_PARENT` | `charnodeparent` |
| `SWIM` | `swim` |
| `NOROOTDYNAMICS_VEL`, `NOROOTDYNAMICS_VEL_XZSTAB` | The body moves by its own velocity; `_XZSTAB` also keeps only its turn about the vertical |
| `NOROOTDYNAMICS_POS_FREE` | `norootdynamics` only |
| `DIRECTPLAY` | The body is placed by the motion's root offset from a fixed point, not moved step by step, and has no collision |

Two more steps turn the body. For a character whose definition asks for it, the motion's root-direction track turns
the root, scaled by the character's root turn ratio (`GetMotionRootDirInfo`). And in the control pass, after the
motion has moved on, `updateBlendIn` <a class="aom-src" href="aom-src:src/manager/animation/animation_slot_blend.h#updateBlendIn" title="The source on GitHub" aria-label="Source"></a>
(a name the port gave it) turns the root toward the direction a row asked for, within the motion's turn limit.

## The IK pass

The IK is switched **per motion**. A motion record can name an **IK chain**: a list of rows, each a node, a function
and a parameter record. `CalcNodeQuaternionWithIK` <a class="aom-src" href="aom-src:src/manager/animation/calc_node_quaternion_with_ik.h#CalcNodeQuaternionWithIK" title="The source on GitHub" aria-label="Source"></a>
builds the node matrices from the blended pose, then calls each row's function in order. It runs only while the
character's IK switch is on; `InitCharacterObj` turns it on for every character.

A node the chain did not visit this tick but that still has an IK rotation and a weight left does not snap back: it
eases from that rotation to the motion's, its weight falling to 0 over the node's own blend time.

The functions the chains can name, by what they do:

| Job | Functions | Who |
|---|---|---|
| Feet on the ground | `nico_IK_footPosCalc`, `nico_IK_legGetLower`, `nico_IK_legGetUpper`, `nico_IK_legCalcAndSetUpper`, `nico_IK_legSetLower`; four legs add `nico_IK_recomputeAll`, `nico_IK_idDetect`, `nico_IK_legSetLowerFit`; `nico_IK_legAddSubPosition` | Wander, Agro, most colossi |
| A head that looks | `nico_gazeHeadIK4` | Agro, colossi |
| | `nico_playerIK_attention_head`, `nico_playerIK_attention_chest` | Wander |
| Hands on a hold | `nico_player_colfit_*`, `nico_player_edgecolfit_*` | Wander |
| Hanging and swinging | `nico_player_pendulum_*` | Wander |
| A neck fitted to a parent | `nico_neckFitToParentInvDirIK`: runs only while the character stands on another character | |
| A beard | `nico_BeardTop`, `nico_BeardNext`, `nico_BeardLast` | Barba's beard, Phaedra's two ladders |
| A long body | `nico_calcWormGenealogicalNode*` | Dirge, Phalanx, Hydrus |
| | `nico_calcTailGenealogicalNode*` | Avion |
| Aim and attack | `nico_aimIK`, `nico_attackIK_waist`, `nico_attackIK_optBone` | |
| Lizards | `lizard_head`, `lizard_chest`, `lizard_waist`, `lizard_tail` | The lizards |

Which motions name which chain is in the game's data, not the code.

### Feet on the ground

One leg is five rows, in this order. `nico_IK_footPosCalc`
<a class="aom-src" href="aom-src:src/gamecore/animation/nico_ik_leg_calc.h#nico_IK_footPosCalc" title="The source on GitHub" aria-label="Source"></a>
casts a ray at the ground under the foot's option node and keeps the point it hits as the target. The next two rows
read the lower and upper leg. `nico_IK_legCalcAndSetUpper` <a class="aom-src" href="aom-src:src/gamecore/nico/nico_ik_upper_leaf.h#nico_IK_legCalcAndSetUpper" title="The source on GitHub" aria-label="Source"></a>
solves the leg as two bones and sets the thigh; the last row bends the shin. The solver bends the knee about the
bone's X axis. For a mod colossus, see [Feet on the ground](../tutorials/leg-ik.md).

<figure id="feet-pair" class="aom-panels" markdown style="--ratio: 720 / 654">

-   **The motion alone**

    ![Wander's legs on a steep grass bank. The leg on the high side is straight and its foot is inside the hill.](../assets/media/docs/learn/feet-motion.webp)

    The foot on the high side is inside the hill.

-   **With the IK**

    ![The same pose with the knee on the high side bent and both feet standing on the slope.](../assets/media/docs/learn/feet-ik.webp)

    That knee bends, and both feet stand on the slope, their soles tilted with it.

<figcaption markdown>

Wander standing across a steep grass bank, his motion held on one frame, with his IK switched off and on.

</figcaption>
</figure>

Placing the hooves is not enough for a horse. Her front and hind legs stand at different heights on a slope, and her body
has to follow. `nico_horseBodyExpression` <a class="aom-src" href="aom-src:src/gamecore/horse/horse_body_expression.h#nico_horseBodyExpression" title="The source on GitHub" aria-label="Source"></a>
does that. From four numbers, the ground heights at her front and rear, left and right feet, it moves and tilts her root,
and bends her hips, spine, shoulders and neck a little.

<figure id="agro-slope" class="aom-panels" markdown style="--ratio: 960 / 720">

-   **The leg IK alone**

    ![Agro stands on a grass slope, facing downhill. Her back is level, her hips are low and her hind legs are folded under her, as if she were crouching.](../assets/media/docs/learn/agro-slope-ik.webp)

    Her hips are too low, and her hind legs have to fold.

-   **With the body expression**

    ![The same place and view. Her hips are higher, her back slopes with the hill and her hind legs are nearly straight. Her hooves are where they were.](../assets/media/docs/learn/agro-slope-body.webp)

    Her hips are raised, and her hind legs stand.

<figcaption markdown>

Agro facing down a slope, with `nico_horseBodyExpression` switched off and on. All four hooves are on the ground either
way. These are two moments of her idle motion, so her tail and reins differ by themselves.

</figcaption>
</figure>

### A head that looks

A colossus's gaze is set in two places.

- **The target.** The brain's script data names a gaze status per mode: what to look at (nothing, the player, a
  point) and how far round. Each tick `updateScriptDataSystem` passes it to `updateGazeCtrlWork`
  <a class="aom-src" href="aom-src:src/gamecore/animation/gaze_ctrl_work.h#updateGazeCtrlWork" title="The source on GitHub" aria-label="Source"></a>,
  which hands the target to the character's gaze work.
- **The turn.** In the IK chain, `nico_gazeHeadIK4` <a class="aom-src" href="aom-src:src/gamecore/animation/gaze_head_ik4.h#nico_gazeHeadIK4" title="The source on GitHub" aria-label="Source"></a>
  compares where the head node points with where the target is. Within the limits it writes a turn and a pitch, each
  -1 to 1. It turns no bone itself. It is active only while the playing motion, and every addition motion playing,
  has flag bit 0.

After the IK, `GetCharacterClassGazeAddMotions` <a class="aom-src" href="aom-src:src/manager/motion/motion_matrix_of_childs.h#GetCharacterClassGazeAddMotions" title="The source on GitHub" aria-label="Source"></a>
plays a short look motion on top of the pose, at the frame the turn and pitch pick. It runs only for characters whose
definition turns the gaze on. Agro's leg chain (`HORSE_LOOKAT_FOOT`) starts with the same `nico_gazeHeadIK4` row.

Wander looks differently. `nico_playerIK_attention_head` <a class="aom-src" href="aom-src:src/gamecore/player/player_control.h#nico_playerIK_attention_head" title="The source on GitHub" aria-label="Source"></a>
turns his head, and `nico_playerIK_attention_chest` his chest; the playing motion's data says which, or neither. The
target follows the camera: the colossus when the camera is turned to it (or when a script asks for it), else Agro
while the camera is in its object-interest mode. With no target the turn is let go.

For a mod colossus, see [A head that follows the player](../tutorials/look-at.md).

### Beard and fur

**Beard.** Barba's data has a `MINOTOUR_BEARD_IK` chain. `nico_BeardTop` starts the chain at its first node.
`nico_BeardNext` <a class="aom-src" href="aom-src:src/gamecore/animation/beard_ik.h#nico_BeardNext" title="The source on GitHub" aria-label="Source"></a>
runs once per node. Each node keeps its own position and speed. Its next point comes from a pull toward the node
above, a pull down and part of its own speed; it is then held at its bone's length. Rays keep it out of the body it
hangs from and out of other collision. The joint is aimed at that point, limited to a turn speed and a largest angle.
`nico_BeardLast` ends the chain.

**Fur is not IK.** The fur on a colossus is a surface you can hold: a mark in the collision attributes of its
triangles. Nothing in the animation code moves it. See [Climbing](climbing.md#what-can-be-held).

### A long body

Dirge, Phalanx and Hydrus are chains of joints that follow the path of the head. `nico_calcWormGenealogicalNodeHead`
<a class="aom-src" href="aom-src:src/gamecore/boss/worm/worm_ik_work.h#nico_calcWormGenealogicalNodeHead" title="The source on GitHub" aria-label="Source"></a>
runs once a tick for the first joint. Each time the joint behind the head has moved one step, it adds a point to a trail
of 32 points, the oldest one making room. `nico_calcWormGenealogicalNodeNext` then runs once for each joint behind it: it
finds the place on the trail one bone's length further back, on a curve through the points, and turns the joint before
it toward that place. `nico_calcWormGenealogicalNodeTail` ends the chain.

<figure id="long-body" class="aom-shot aom-diagram" markdown style="--room: 0.8rem; --ratio: 1288 / 764; --phone: 1288 / 654; --pin1: 91.75% 75.0% auto 2.2%; --key1: #3e8ec7; --pin2: 91.75% 50.7% auto 26.4%; --key2: #d9534f; --pin3: 91.75% 26.5% auto 50.7%; --key3: #c9772b; --pin4: 91.75% 2.2% auto 74.9%; --key4: #3a9a50">

<svg viewBox="0 -64 1288 764" preserveAspectRatio="xMidYMin slice" role="img" aria-label="The front of Hydrus&#x27;s body from above at three moments, all three drawn on the same stretch of its lake. First the body is nearly straight. Then its head has turned a corner and the front half follows round it. Last its head is farther on, and the joints behind it still turn at the same corner, which has not moved. In each, a row of dots marks the trail the head left, and the joints lie on it.">
<path d="M16 16h404v520h-404Z" style="fill: rgba(var(--aom-ink), 0.06); stroke: rgba(var(--aom-ink), 0.35); stroke-width: 2px"/><path d="M442 16h404v520h-404Z" style="fill: rgba(var(--aom-ink), 0.06); stroke: rgba(var(--aom-ink), 0.35); stroke-width: 2px"/><path d="M868 16h404v520h-404Z" style="fill: rgba(var(--aom-ink), 0.06); stroke: rgba(var(--aom-ink), 0.35); stroke-width: 2px"/><text x="218" y="578">0</text><text x="644" y="578">1.8 s</text><text x="1070" y="578">3.8 s</text>
<g><path d="M350.2 200.9a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M353.3 206.8a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M363.6 235.8a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M368.3 265.2a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M369.0 295.2a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M367.8 325.0a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M366.3 354.8a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M364.8 384.6a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M363.2 414.5a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M361.7 444.3a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M360.3 474.1a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M358.8 503.9a16 16 0 1 0 32 0a16 16 0 1 0 -32 0" style="fill: var(--key); stroke: none"/><path d="M655.6 122.0a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M659.6 123.1a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M688.3 132.1a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M715.8 144.0a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M740.9 159.6a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M762.8 180.9a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M779.3 206.8a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M789.6 235.8a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M794.3 265.2a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M795.0 295.2a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M793.8 325.0a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M792.3 354.8a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M790.8 384.6a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M789.2 414.5a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M787.7 444.3a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M786.3 474.1a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M784.8 503.9a16 16 0 1 0 32 0a16 16 0 1 0 -32 0" style="fill: var(--key); stroke: none"/><path d="M919.6 91.5a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M937.2 94.2a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M967.2 99.1a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M997.0 104.2a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1026.7 109.7a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1056.3 115.8a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1085.6 123.1a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1114.3 132.1a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1141.8 144.0a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1166.9 159.6a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1188.8 180.9a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1205.3 206.8a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1215.6 235.8a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1220.3 265.2a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1221.0 295.2a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1219.8 325.0a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1218.3 354.8a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1216.8 384.6a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1215.2 414.5a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1213.7 444.3a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1212.3 474.1a16 16 0 1 0 32 0a16 16 0 1 0 -32 0M1210.8 503.9a16 16 0 1 0 32 0a16 16 0 1 0 -32 0" style="fill: var(--key); stroke: none"/></g>
<g><path d="M331.4 171.9a19 19 0 1 0 38 0a19 19 0 1 0 -38 0M620.7 113.4a19 19 0 1 0 38 0a19 19 0 1 0 -38 0M884.0 86.4a19 19 0 1 0 38 0a19 19 0 1 0 -38 0" style="fill: var(--key); stroke: none"/></g>
<g><path d="M341.4 171.9a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M356.5 199.7a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M368.4 229.1a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M374.6 260.2a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M376.0 291.9a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M374.8 323.5a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M373.3 355.2a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M371.7 386.9a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M370.1 418.4a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M368.5 450.1a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M366.8 481.8a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M365.2 513.4a9 9 0 1 0 18 0a9 9 0 1 0 -18 0" style="fill: var(--key); stroke: none"/><path d="M630.7 113.4a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M661.2 121.7a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M691.6 130.9a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M720.9 143.1a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M747.8 159.8a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M770.4 181.9a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M787.1 208.9a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M797.2 238.9a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M801.5 270.4a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M801.8 302.1a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M800.4 333.7a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M798.7 365.4a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M797.2 397.1a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M795.5 428.7a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M793.9 460.4a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M792.4 492.1a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M790.7 523.6a9 9 0 1 0 18 0a9 9 0 1 0 -18 0" style="fill: var(--key); stroke: none"/><path d="M894.0 86.4a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M925.3 91.3a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M956.6 96.2a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M987.9 101.3a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1019.0 106.9a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1050.1 113.0a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1081.1 120.0a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1111.5 128.8a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1141.1 140.3a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1168.7 155.9a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1192.3 177.1a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1210.2 203.3a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1221.5 232.8a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1226.9 264.1a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1228.0 295.8a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1226.7 327.5a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1225.1 359.0a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1223.5 390.7a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1221.9 422.4a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1220.3 454.0a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1218.6 485.7a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M1217.1 517.4a9 9 0 1 0 18 0a9 9 0 1 0 -18 0" style="fill: var(--key); stroke: none"/></g>
<g><path d="M320.6 184.7a40 40 0 1 0 80 0a40 40 0 1 0 -80 0" style="fill: none; stroke-width: 6px"/><path d="M746.6 184.7a40 40 0 1 0 80 0a40 40 0 1 0 -80 0" style="fill: none; stroke-width: 6px"/><path d="M1172.6 184.7a40 40 0 1 0 80 0a40 40 0 1 0 -80 0" style="fill: none; stroke-width: 6px"/></g>
</svg>
<svg viewBox="0 -64 1288 764" aria-hidden="true">
<g><path d="M175 637L375 504"/><circle cx="375" cy="504"/></g>
<g><path d="M488 637L350 172"/><circle cx="350" cy="172"/></g>
<g><path d="M800 637L801 492"/><circle cx="801" cy="492"/></g>
<g><path d="M1112 637L1213 185"/><circle cx="1213" cy="185"/></g>
</svg>

- Trail points
- Head
- Joints
- One place in the lake

<figcaption markdown>

The front of Hydrus from above, read from a running fight: three moments over the same stretch of its lake. A point is left behind the head about every 2.5 units, and the joints are set on that trail. The bend stays where the head turned; the body slides through it.

</figcaption>
</figure>

So a bend belongs to the place, not to the body. The colossus does not steer its middle: a joint turns when it reaches
the point where the head turned. Where the trail does not reach far enough back, a joint is pulled toward where the
joint behind it was a tick before.

### Hands and hanging

While Wander climbs, his motions run the `colfit` rows: `nico_player_colfit_Shoulder`
<a class="aom-src" href="aom-src:src/gamecore/player/player_colfit_effectors.h#nico_player_colfit_Shoulder" title="The source on GitHub" aria-label="Source"></a>
searches the collision near the shoulder for a point to reach and solves the arm as two bones, and the hand rows set
the hands on it. Hanging motions run the `pendulum` rows, with the `PENDULUM` root kind swinging the body. Which hold
he is on is decided elsewhere; see [Climbing](climbing.md).

## After the pose

Once the matrices are built, `UpdateLayoutClassGeometry` passes them on for drawing and the skinned meshes get their
palettes. Then the cloth runs: `GetClothDynamics`
<a class="aom-src" href="aom-src:src/manager/geometry/geometry_pointer/cloth_dynamics.h#GetClothDynamics" title="The source on GitHub" aria-label="Source"></a>
moves Wander's [mantle](../tutorials/cloth-chains.md#mantle-points), his hair and Agro's bridle chains from the new pose. See
[Cloth and chains](../tutorials/cloth-chains.md).

The port adds two steps of its own at this point, both off unless chosen: the skirt bones of a player character that
has them, and the big-head cheat.

## One tick

The control pass is the `st_controltarget` task <a class="aom-src" href="aom-src:src/gamecore/stage/stage_manager.h#st_controltarget" title="The source on GitHub" aria-label="Source"></a>.
It walks the characters: the one the camera follows gets the pad (`CharaCtrlPlayableControl`), the others run on their
scripts (`CharaCtrlAIControl`). Both lead to `processCharaCtrlMailAndMotion`
<a class="aom-src" href="aom-src:src/manager/character/charactrl_proc.h#processCharaCtrlMailAndMotion" title="The source on GitHub" aria-label="Source"></a>,
which works on the character and on the one it controls: Wander's control target is Agro while he rides.

The geometry pass is the `st_defaultAI` task. It walks the characters on display through `execObjectWithNonTaskSwitch`
<a class="aom-src" href="aom-src:src/gamecore/script/exec_object_with_non_task_switch.h#execObjectWithNonTaskSwitch" title="The source on GitHub" aria-label="Source"></a>
and `ExecCharaGeometry` <a class="aom-src" href="aom-src:src/manager/character/exec_chara_geometry.h#ExecCharaGeometry" title="The source on GitHub" aria-label="Source"></a>.
The control task has priority 2 and the geometry task priority 4, and the script groups run in priority order (see
[One frame](tick.md)), so a character's motion is chosen before it is posed in the same tick.

```mermaid
flowchart TD
    subgraph CP["st_controltarget: the control pass"]
        M["mail and damage letters"] --> R["collisionSubtaskDispatch<br/>the control mode's rows"]
        R --> A["GetMainAnimation<br/>advance, shift, turn"]
        A --> S["addition rows<br/>GetSubAnimation"]
    end
    subgraph GP["st_defaultAI: the geometry pass"]
        P["processAnimationIK<br/>sample the motion and its root"] --> D["GetCharaRootDynamics<br/>move the body"]
        D --> I["CalcNodeInterp<br/>blend in"]
        I --> F["CalcRootFitting"]
        F --> AD1["addition motions"]
        AD1 --> K["CalcNodeQuaternionWithIK<br/>the motion's IK chain"]
        K --> AD2["addition motions"]
        AD2 --> G["GetCharacterClassGazeAddMotions<br/>the look motion"]
        G --> W["GetMotionMatrix<br/>world matrices"]
        W --> AD3["addition motions on the matrices"]
        AD3 --> SK["UpdateLayoutClassGeometry<br/>skin palettes"]
        SK --> C["GetClothDynamics<br/>cloth"]
    end
    S -- "later in the tick" --> P
```

`CalcRootFitting` <a class="aom-src" href="aom-src:src/manager/root_dynamics/calc_root_fitting.h#CalcRootFitting" title="The source on GitHub" aria-label="Source"></a>
copies the blended pose into the one the rest of the pass works on. For a character whose definition turns root
fitting on, it runs a terrain fit (`terrainFitWorkDispatcher`) instead.

Some characters are updated less often. When a character's definition has a view-interval record, `ViewIntervalClip`
saves up its time steps while it is small on screen: its motion does not move on and it is not posed until enough time
has gathered, then both run with the whole step. Large on screen, it runs every tick. The control pass applies this
only to characters on scripts, and not while they play a cutscene. A paused game skips the geometry pass.

The character's own script thread (the player's script, a colossus's brain) runs at the priority its definition
gives, so where it falls between the two passes depends on the data.

## Wander, Agro and the colossi

| | Wander | Agro | A colossus |
|---|---|---|---|
| Control | The pad (`CharaCtrlPlayableControl`) | Its script; Wander's pad while he rides | Its brain (`CharaCtrlAIControl`) |
| Motions | `ph_motion_def` | Its own table | Its own table |
| Legs | Leg chains | `HORSE_LOOKAT_FOOT`: four legs | Most have leg chains |
| Head | Turns to the camera's target | `nico_gazeHeadIK4` | `nico_gazeHeadIK4`, aimed by the brain |
| Other IK | Hands on holds, hanging | | A beard (Barba), a long body (Dirge, Phalanx, Hydrus) |
| Cloth | Mantle, hair, tunic fringe | Bridle chains | |

In the retail data, thirteen colossi have the gaze work; Dirge, Phalanx and Hydrus (the `NARGA`, `SNAKE_C` and
`UNAGI` definitions) have none, so their heads follow only their motions.

!!! tip "For mods"
    `mod.on_tick` runs after the game's tick, so a pose changed there is posed over again. `colossus.on_pose`
    ([reference](../reference/api/colossus.md#colossus-on_pose)) runs at the `GetMotionMatrix` call above: after
    the IK and the gaze, before the skin palettes. `colossus.game_ik` turns a colossus's IK switch off and on,
    `colossus.foot_ik` and `colossus.look_at` add the host's own leg and head IK, and `colossus.add_motion` requests
    an addition motion. Every function with a source link on this page can also be hooked: see
    [Hooks](../tutorials/hooks.md).

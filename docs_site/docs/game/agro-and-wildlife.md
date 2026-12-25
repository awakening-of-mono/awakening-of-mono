# Agro and wildlife

Agro and the small animals are script objects, as a colossus is: a body, plus a brain that runs on the object's own
thread every tick. Agro's brain is the script data system the colossi use, with a horse movement type and a filter
on her controls. The animals are made by a manager that keeps the ones near the player loaded.

## Agro's thread

Agro's GameObject starts `nico_horseRStart` <a class="aom-src" href="aom-src:src/gamecore/horse/nico_horse_start.h#nico_horseRStart" title="The source on GitHub" aria-label="Source"></a>.
It runs once:

1. It makes her horse work and sets up her edge finder: it collects the edges of surfaces marked as virtual walls
   (`kCollisionEtcVrWall`) where they meet other ground (`scanCollisionGeometryEntries`).
2. `initScriptDataSystem` sets up her script data: her modes, her path work and her movement.
3. Her life is set to 100, and her controls are routed through `charaAIActionDecision` (see
   [Gaits and the kick](#gaits-and-the-kick)).
4. The thread jumps to `taskObjectAreaLoop` <a class="aom-src" href="aom-src:src/gamecore/collision/task_object_area_loop.h#taskObjectAreaLoop" title="The source on GitHub" aria-label="Source"></a>,
   which never returns.

Each tick:

```mermaid
flowchart LR
    L["updateDamageRecoveryTime<br/>life, unsafe ground"] --> S["updateScriptDataSystem<br/>her script, her path steering"]
    S --> Y["scrRunM(1)<br/>yield"]
    Y --> W["wait while the AI<br/>stop flag is set"]
    W --> L
```

- `updateDamageRecoveryTime` <a class="aom-src" href="aom-src:src/gamecore/script/update_damage_recovery_time.h#updateDamageRecoveryTime" title="The source on GitHub" aria-label="Source"></a>
  updates her life (see [In a fight](#in-a-fight)), then calls the script data system.
- `updateScriptDataSystem` <a class="aom-src" href="aom-src:src/gamecore/script/update_script_data_system.h#updateScriptDataSystem" title="The source on GitHub" aria-label="Source"></a>
  is the colossi's AI routine (see [A colossus](colossus.md)). It runs the movement of her type, which for Agro is
  `updateHorseCtrlWork`, then the modes of her script data.
- `setHorseAIStopFlag` holds her loop: while the flag is set, she only yields.
- With her advertise flag set (`SCRFuncHorseAdvertisFlag`), or while `opflowAdvertiseDemoStat` is 2, she also waits
  until the stage area under her is loaded.

## Who is in control

Agro and the player are both characters, and each character class names who controls it. When the player mounts,
he takes control of her. The game tests it both ways: `SCRConditionHorseRiddenOn` (her controller is not herself) and
`GAMEUTIL_get_riding_horse_object` (the player's control target is not himself).

```mermaid
stateDiagram-v2
    [*] --> Riderless : nico_horseRStart
    state Riderless {
        Scripted : her script steers her
        SemiAutomatic : her script, plus the wall checks
        [*] --> Scripted
        Scripted --> SemiAutomatic : a mode turns it on
        SemiAutomatic --> Scripted : a mode turns it off
    }
    Ridden : the rider's stick and kicks, filtered
    Riderless --> Ridden : a mount motion
    Ridden --> Riderless : a dismount
```

- **Riderless.** Her script picks a target and `updateHorseCtrlWork` steers her to it (next section).
- **Semi-automatic.** A mode can set `semiAutomaticCtrl` (`setHorseSemiAutomaticCtrl`). Her script still steers her,
  but the wall and edge checks a ridden Agro runs now run too, and her movement's own wall stop is turned off.
- **Ridden.** Her own script keys are dropped, except three about the player (`SCRPlayerBreakDown`,
  `SCRPlayerLifeEmpty`, `SCRPlayerWeaponChangeExec`). Her input is the rider's, filtered by `charaAIActionDecision`.
  While the rider's control mode is one of `SH_HandleCutCtrlmodeListDEFAULT`, her stick reads zero.

## On her own

On each change of mode, the new mode's horse record sets how she moves: whether her movement runs, how she counts a
target as reached, whether she may dash, her speed limits, whether she walks the last stretch, her top speed and
whether she is semi-automatic.

`updateHorseCtrlWork` <a class="aom-src" href="aom-src:src/gamecore/horse/horse_ctrl_work.h#updateHorseCtrlWork" title="The source on GitHub" aria-label="Source"></a>
steers her along her path work toward her target. It does not move her: it raises control keys, and her control
table turns them into motions.

- **Two points ahead.** She aims for a point on the line between them. A ray toward that point tests the horse
  collision group; if it hits, the aim moves toward the path line so her collision radius clears the obstacle.
- **The last point.** `checkArcAngleThreshold` <a class="aom-src" href="aom-src:src/gamecore/horse/check_arc_angle_threshold.h#checkArcAngleThreshold" title="The source on GitHub" aria-label="Source"></a>
  measures the angle to it. Standing, she sets off (`SCRAccel`) when the turn would take less time than the trip.
  Otherwise, past 3 degrees, she turns (`SCRGoR`, `SCRGoL`). Inside the target's range she gets `SCRStop`.
- **Dash.** With dash allowed, she also gets `SCRDash` while the target lies within half her turn limit
  (`horseCtrlIsNearTarget`). A mode that asks her to walk the last stretch stops the dash inside 9 units.
- **Jumps.** If the line to her target crosses a path surface marked `kCollisionActHorseJump`, she gets `SCRJump`,
  and `SCRDash` too when that surface is under 5 units away and the target lies within 60 degrees. The surface's
  normal steers her while the jump plays (`updateMovementSteering`).
- **Stopping short.** In two modes her move data names, if the travel of her stop motion (with a margin) would run
  into something ahead, she gets `SCRStop`. Semi-automatic turns this test off.

Her script uses these functions:

| Script call | What it does |
|---|---|
| `SCRFuncSetPlayerAttainForHorse` <a class="aom-src" href="aom-src:src/gamecore/horse/scr_horse_conditions.h#SCRFuncSetPlayerAttainForHorse" title="The source on GitHub" aria-label="Source"></a> | Sets her target: the nearest path point of a given type near the player when he stands on ground of a given kind, else the player himself. |
| `SCRFuncHorseInterestMain` | Runs her interests (see [Agro and the animals](#agro-and-the-animals)). |
| `SCRFuncHorseEscapeFromBoss`, `SCRFuncHorseEscapeFromBossMain`, `SCRFuncHorseBossCircumferenceMain`, `SCRFuncHorseBossDetectStop` | Targets in a fight (see [In a fight](#in-a-fight)). |
| `SCRFuncHorseForceScriptKey` | Queues a control key for her next decision. |
| `SCRFuncHorseStandRundmSendkey` | Picks one of five stand motions (`PHMotionKind_HORSE_STAND1` to `5`) at random, by weights the script gives, and keeps asking for it until it plays. |
| `SRCFuncHorseRayHitColAttr` | Casts a ray ahead of her and keeps the attribute it hits, for `SRCConditionHorseHitColAttrChack`. |
| `SRCFuncHorseAngleFromPlayerToHorse` | Measures where she stands from the player's facing, for `SRCConditionHorseAngleFromPlayerToHorse`. |
| `SCRConditionHorseNeighPermission` | True once every given interval of the mode's time. |
| `SCRConditionPlayerNippingHorseAndWall` | True when the player is pinned between her and a wall. |

What she does with them, when she follows, waits or wanders, is her script data, not C++.

## The whistle

The whistle is a motion of the player. Its start runs `SCRPlayerCallHorse` <a class="aom-src" href="aom-src:src/gamecore/script/scr_chara_cmds.h#SCRPlayerCallHorse" title="The source on GitHub" aria-label="Source"></a>:
it sets the player's call flag (`PlayerWork.callHorse`) and, when Agro is in the world, turns the game camera toward
her. Its end runs `SCRPlayerCallHorseEnd`, which ends the camera's interest and clears the flag.
`IsHorseCalled_withFlgOff` reads the flag and clears it.

How she answers is in her script data. Test runs saw her
mode graph test the player's call motion (`SCRConditionPlayerLastMotionShiftCheck`) and walk in on the steering above.

## Mounting and dismounting

The mount is a row of the player's control table (data). Its motions call one of three functions, by what the
player touched: `nico_ChangePlayerHorseRidingControlWithParentObj` (the horse under him),
`nico_ChangePlayerHorseRidingControlWithVCol` <a class="aom-src" href="aom-src:src/gamecore/horse/player_horse_riding_control.h#nico_ChangePlayerHorseRidingControlWithVCol" title="The source on GitHub" aria-label="Source"></a>
(his vertical probe) or `nico_ChangePlayerHorseRidingControlWithHCol` (his horizontal probe). Scripts can use
`nico_ForceChangePlayerHorseRidingControl`, which takes the first object of the horse group. Each one:

1. The player takes control of her (`SendCharaControlChangeMsg`), and she takes him as her controller
   (`SendCharaControlledChangeMsg`).
2. Their motions start in sync, and the player's node is parented to her.
3. The reins go to his left hand (`nico_setHorseRidingStatusForHorse`), and his riding flag is set.

`nico_ResetPlayerHorseRidingControl` <a class="aom-src" href="aom-src:src/gamecore/horse/horse_bridle.h#nico_ResetPlayerHorseRidingControl" title="The source on GitHub" aria-label="Source"></a>
undoes it: each controls itself again, the sync ends and the flag clears.
`nico_ResetPlayerHorseRidingControlAndContinueMotionCurrentSpeed` does the same and keeps her running at her
current speed.

## Gaits and the kick

Each tick the character control code, `processCharaCtrlMailAndMotion` <a class="aom-src" href="aom-src:src/manager/character/charactrl_proc.h#processCharaCtrlMailAndMotion" title="The source on GitHub" aria-label="Source"></a>,
copies Agro's control input and hands it to her bypass function, `charaAIActionDecision` <a class="aom-src" href="aom-src:src/gamecore/character/chara_aiaction_decision.h#charaAIActionDecision" title="The source on GitHub" aria-label="Source"></a>.
It can add and clear keys and change the stick before her control table picks the next motion.

```mermaid
flowchart TD
    P["processCharaCtrlMailAndMotion<br/>copies her input"] --> D[charaAIActionDecision]
    D --> R{Ridden?}
    R -- yes --> K["the rider's input:<br/>kick timing, idle slow-down,<br/>speed cap and steering at a run"]
    R -- no --> G
    K --> G["slow ground caps her speed"]
    G --> Q{"Ridden or<br/>semi-automatic?"}
    Q -- no --> T
    Q -- yes --> W["probe rays and edge finder"]
    W --> H{"A wall or an edge ahead?"}
    H -- yes --> M["refuse, steer along,<br/>stop or turn, by gait"]
    H -- no --> N["keep turning to the<br/>heading the last wall gave"]
    M --> T["her control table<br/>picks the next motion"]
    N --> T
```

Her gaits are control modes. The motions and the moves between them are her control tables, which are data; the code
tells them apart like this:

| Control modes | What the code does there |
|---|---|
| `HORSE_DEFAULT`, `HORSE_TURN` | Standing and turning in place. A start toward a steep surface can be refused. No idle slow-down in `HORSE_DEFAULT`. |
| `HORSE_WALK`, `HORSE_TURN_WALK` | The walk. A shift up picked here stays asked for. |
| `HORSE_RUN_N`, `HORSE_TURN_RUN_N` | The first run. A shift up picked here stays asked for. |
| `HORSE_RUN`, `HORSE_TURN_RUN` | The full run: the speed cap and the eased steering apply. |
| `HORSE_RUN_STOP`, `HORSE_RUN_STOP_TURN` | Stopping from the full run. |

In a rider's words these are walk, canter and gallop.

<figure id="gaits-by-kicks" class="aom-shot aom-diagram" markdown style="--room: 0.8rem; --ratio: 1288 / 786; --phone: 1288 / 666; --pin1: 91.18% 75.0% auto 2.2%; --key1: #3e8ec7; --pin2: 91.18% 50.7% auto 26.4%; --key2: #3a9a50; --pin3: 91.18% 26.5% auto 50.7%; --key3: #c9772b; --pin4: 91.18% 2.2% auto 74.9%; --key4: #d9534f">

<svg viewBox="0 -16 1288 786" preserveAspectRatio="xMidYMin slice" role="img" aria-label="Agro&#x27;s speed over twelve seconds in three rides from a stand. After one kick it stays at about 1. After two it rises to about 5. After three it climbs to about 13 within four seconds and stays there. Below, dots mark the kicks: one, two and three, all within the first two seconds.">
<path d="M84 440H1262" style="stroke: rgba(var(--aom-ink), 0.3); stroke-width: 2px"/><text x="44" y="451">0</text><path d="M84 315H1262" style="stroke: rgba(var(--aom-ink), 0.3); stroke-width: 2px"/><text x="44" y="326">5</text><path d="M84 190H1262" style="stroke: rgba(var(--aom-ink), 0.3); stroke-width: 2px"/><text x="44" y="201">10</text><path d="M84 65H1262" style="stroke: rgba(var(--aom-ink), 0.3); stroke-width: 2px"/><text x="44" y="76">15</text><path d="M84 486H1262" style="stroke: rgba(var(--aom-ink), 0.15); stroke-width: 2px"/><path d="M84 522H1262" style="stroke: rgba(var(--aom-ink), 0.15); stroke-width: 2px"/><path d="M84 558H1262" style="stroke: rgba(var(--aom-ink), 0.15); stroke-width: 2px"/><text x="84" y="612">0</text><text x="280" y="612">2 s</text><text x="477" y="612">4 s</text><text x="673" y="612">6 s</text><text x="869" y="612">8 s</text><text x="1066" y="612">10 s</text><text x="1242" y="612">12 s</text>
<g><path d="M158 464H272V580H158Z" style="fill: none; stroke-width: 4px"/></g>
<g><path d="M84 438.6L94 439.0L104 438.9L113 439.0L123 438.9L133 438.2L143 437.8L153 437.9L163 437.9L172 436.9L182 436.8L192 436.8L202 436.6L212 436.1L221 433.8L231 430.7L241 426.3L251 422.8L261 419.7L271 418.3L280 417.8L290 417.5L300 416.8L310 416.0L320 416.2L329 415.8L339 415.0L349 415.0L359 415.1L369 415.4L378 415.5L388 415.5L398 415.6L408 416.3L418 416.2L428 416.7L437 417.2L447 416.8L457 415.6L467 415.6L477 415.0L486 414.3L496 414.6L506 415.3L516 415.1L526 415.5L536 415.9L545 415.9L555 416.4L565 416.7L575 416.9L585 416.7L594 416.7L604 416.2L614 415.5L624 414.9L634 414.7L644 414.6L653 415.0L663 415.8L673 415.6L683 415.8L693 416.4L702 416.2L712 416.5L722 416.6L732 416.6L742 416.0L752 416.1L761 415.7L771 415.2L781 414.9L791 415.1L801 415.0L810 415.1L820 415.5L830 415.9L840 415.9L850 416.5L860 416.7L869 416.6L879 416.3L889 416.2L899 416.1L909 415.5L918 415.0L928 414.8L938 415.3L948 415.1L958 415.4L968 415.9L977 415.9L987 416.2L997 416.7L1007 416.9L1017 416.7L1026 416.7L1036 415.7L1046 415.5L1056 414.8L1066 414.7L1075 414.9L1085 415.3L1095 415.5L1105 415.9L1115 415.6L1125 416.1L1134 416.4L1144 416.5L1154 416.6L1164 416.6L1174 416.1L1183 416.2L1193 415.8L1203 415.1L1213 415.1L1223 415.1L1233 414.7L1242 414.9L1252 414.8" style="fill: none; stroke-width: 6px"/><path d="M171 486a11 11 0 1 0 22 0a11 11 0 1 0 -22 0" style="fill: var(--key); stroke: none"/></g>
<g><path d="M84 437.6L94 437.0L104 437.0L113 437.3L123 437.3L133 437.9L143 438.8L153 439.3L163 439.3L172 439.0L182 439.5L192 439.5L202 438.9L212 438.1L221 434.9L231 431.3L241 426.9L251 422.3L261 419.4L271 416.8L280 413.6L290 409.6L300 406.9L310 403.0L320 399.9L329 396.2L339 392.5L349 386.4L359 379.8L369 373.7L378 367.6L388 363.1L398 360.0L408 353.7L418 347.8L428 343.6L437 334.5L447 324.5L457 324.4L467 322.4L477 315.7L486 321.4L496 325.0L506 319.0L516 320.0L526 325.9L536 318.1L545 319.6L555 325.0L565 321.2L575 317.6L585 324.9L594 320.5L604 317.0L614 322.8L624 321.6L634 315.9L644 321.0L653 322.1L663 316.6L673 322.2L683 324.2L693 318.2L702 319.8L712 323.6L722 316.9L732 320.2L742 325.0L752 320.1L761 318.5L771 325.0L781 319.3L791 319.4L801 325.4L810 322.7L820 317.6L830 323.5L840 320.7L850 316.2L860 321.9L869 323.3L879 316.8L889 320.2L899 322.6L909 316.4L918 320.8L928 324.8L938 319.1L948 319.1L958 324.9L968 318.0L977 319.5L987 324.8L997 321.4L1007 317.6L1017 324.5L1026 319.9L1036 318.7L1046 324.5L1056 324.0L1066 317.9L1075 322.7L1085 322.3L1095 316.0L1105 320.8L1115 323.4L1125 317.8L1134 318.7L1144 323.8L1154 317.6L1164 319.8L1174 324.1L1183 320.3L1193 318.0L1203 323.9L1213 319.1L1223 319.0L1233 324.7L1242 324.9L1252 321.8" style="fill: none; stroke-width: 6px"/><path d="M171 522a11 11 0 1 0 22 0a11 11 0 1 0 -22 0M220 522a11 11 0 1 0 22 0a11 11 0 1 0 -22 0" style="fill: var(--key); stroke: none"/></g>
<g><path d="M84 439.0L94 439.3L104 439.4L113 439.3L123 439.3L133 439.3L143 439.1L153 438.8L163 438.9L172 439.3L182 438.9L192 439.0L202 439.3L212 438.8L221 436.0L231 428.8L241 421.9L251 414.2L261 407.8L271 402.0L280 399.5L290 395.3L300 390.5L310 384.7L320 378.2L329 371.5L339 366.0L349 362.4L359 359.0L369 351.4L378 342.0L388 329.5L398 309.3L408 289.4L418 277.6L428 264.5L437 249.9L447 245.4L457 239.6L467 227.1L477 218.5L486 215.3L496 207.4L506 197.3L516 189.1L526 179.3L536 170.5L545 167.8L555 174.0L565 168.7L575 158.9L585 147.1L594 130.8L604 113.7L614 116.9L624 126.4L634 127.9L644 128.4L653 124.3L663 114.7L673 112.0L683 122.4L693 130.6L702 131.5L712 130.9L722 123.4L732 114.5L742 115.1L752 130.5L761 132.2L771 133.4L781 130.2L791 121.0L801 110.3L810 119.6L820 127.2L830 128.6L840 128.9L850 123.2L860 113.5L869 113.7L879 124.8L889 130.8L899 131.7L909 130.3L918 121.5L928 113.4L938 116.7L948 131.3L958 133.0L968 133.8L977 129.0L987 119.9L997 112.0L1007 122.6L1017 128.0L1026 128.9L1036 128.3L1046 121.9L1056 112.1L1066 115.0L1075 129.1L1085 130.8L1095 131.4L1105 129.3L1115 120.7L1125 110.6L1134 119.4L1144 132.1L1154 133.3L1164 133.8L1174 128.9L1183 119.3L1193 114.4L1203 124.9L1213 128.5L1223 129.1L1233 128.6L1242 122.9L1252 110.9" style="fill: none; stroke-width: 6px"/><path d="M171 558a11 11 0 1 0 22 0a11 11 0 1 0 -22 0M204 558a11 11 0 1 0 22 0a11 11 0 1 0 -22 0M237 558a11 11 0 1 0 22 0a11 11 0 1 0 -22 0" style="fill: var(--key); stroke: none"/></g>
</svg>
<svg viewBox="0 -16 1288 786" aria-hidden="true">
<g><path d="M175 701L172 580"/><circle cx="172" cy="580"/></g>
<g><path d="M488 701L604 416"/><circle cx="604" cy="415"/></g>
<g><path d="M800 701L738 325"/><circle cx="738" cy="325"/></g>
<g><path d="M1112 701L1046 122"/><circle cx="1046" cy="122"/></g>
</svg>

- The kicks
- One kick: walk
- Two: first run
- Three: full run

<figcaption markdown>

Agro's speed over the ground, in units a second, in three rides from a stand along the same line, the stick held forward. Each kick takes her one gait up; then she keeps the gait without another. The dots below are the kicks.

</figcaption>
</figure>

From a stand each kick takes her one gait up: `HORSE_WALK` after the first, `HORSE_RUN_N` after the second, `HORSE_RUN`
after the third. How close together the kicks come does not matter for that: three kicks more than a second apart end in
the full run too, only later. She needs time for each step, so the full run is reached about four seconds after the first
kick. Then, on level ground with the stick held forward, she keeps her gait with no more kicks.

The numbers below are fields of her edit data, a record in the game's data.

- **The kick.** The decision keeps the times of the last three kick presses. Three within `acceleMeasureTime` raise
  `SCRHorseRepeateAccele` and open a window of `runMaxSpeedTime`. In the full run, outside that window, she gets
  `SCRSlowDown` whenever her motion speed is above her motion's maximum times `runNrmSpeedRatio`, and a kick held near
  that speed is dropped. Above that speed she needs repeated kicks; the ordinary full run is below it and holds by itself.
- **Idle.** With the rider's sticks centred and none of the player's control buttons held (`isPadNeutral`) for a time
  from her data, she gets `SCRSlowDown` unless she is standing.
- **Steering at the full run.** The stick has a 0.3 dead zone, and her turn eases toward it at a rate from her data.
- **Slow ground.** On ground whose attribute ACTION is `kCollisionActHorseSpeedLow`, `Mid` or `High`, she gets
  `SCRSlowDown` while her speed is above `lowMotionSpeed`, `midMotionSpeed` or `highMotionSpeed`
  (`charaAIActionForceSlowDown`), and a speed-up she was taking loses its kick. Low ground also cancels the kick and
  the walk's shift up, and a dash asked for there makes her neigh (`SCRHorseNeigh`). Mid ground cancels the kick and
  the run's shift up while she runs. Neither lets `SCRDash` through.
- **Forced keys.** Keys queued by `SCRFuncHorseForceScriptKey` or `setHorseForceKeyIfRiding` are added here. Any but
  her idle ones (the stand motions, tired, the sight turns, kicked, repeated kick) end the decision for that tick.

## Walls and edges

These checks run only while she is ridden or semi-automatic. She does not measure a drop: she stops where the
world's collision says to.

- **The probes.** Three rays start at her position and run ahead along her body's facing: one in the middle and one
  `rayWidth`, 0.5 units, to each side. They are 6 units long, the first of her full run's wall numbers. They test the
  objects of the horse collision group near the probe, and her edge finder tests them against the virtual-wall edges it
  collected.
- **Running along.** At the full run, a surface marked `kCollisionActHorseJump` that she runs nearly along is not
  counted.
- **Cliffs.** A hit on a surface marked `kCollisionEtcHorseOnlyStop` or `kCollisionEtcHorseStopPasThrough` uses her
  cliff numbers instead of the plain ones.

Each gait has four wall numbers: a steer distance, a touch-wall distance, a stop distance and a stop angle. Only a
surface at least as steep as her slope limit counts. The distances are in the game's units, from her position to the
point the ray hits:

| Gait | Steer | Touch the wall | Stop | Stop angle |
|---|---|---|---|---|
| Full run | 6 | 4 | 2.5 | 30° |
| Slower run (`HORSE_RUN_N`) | 6 | 3 (4 at a cliff) | 2 | 30° |
| Walk | 3 | 1.5 | 1 | 15° (10° at a cliff) |

<figure id="agro-walls" class="aom-shot aom-diagram" data-button="top left" markdown style="--room: 0.3rem; --ratio: 1288 / 548; --phone: 1288 / 388; --pin1: 86.5% 80.1% auto 1.5%; --key1: #d9534f; --pin2: 86.5% 60.7% auto 20.9%; --key2: #3e8ec7; --pin3: 86.5% 41.3% auto 40.3%; --key3: #c9772b; --pin4: 86.5% 21.9% auto 59.7%; --key4: #9a72c9; --pin5: 86.5% 2.5% auto 79.1%; --key5: #3a9a50">

<svg viewBox="0 0 1288 548" preserveAspectRatio="xMidYMin slice" role="img" aria-label="Agro from above, facing right. Three rays run ahead of her side by side, 6 units long and 0.5 apart. Four arcs in front of her mark distances from her middle: 0.75, which is level with her neck, then 2.5, 4 and 6.">
<path d="M441 214L435 203L428 201L421 202L414 198L407 197L400 197L393 188L386 191L379 191L373 190L366 191L359 194L352 198L345 199L338 198L331 196L324 194L317 192L311 183L304 171L297 169L290 167L283 164L276 162L269 161L262 162L256 163L249 166L242 170L235 171L228 171L221 155L214 151L207 167L200 166L194 166L187 166L180 166L173 167L166 167L159 168L152 168L145 168L138 162L132 158L125 157L118 156L111 156L104 155L97 154L90 154L83 155L76 156L70 157L63 158L56 162L49 169L42 176L35 189L35 241L42 254L49 261L56 268L63 272L70 273L76 274L83 275L90 276L97 276L104 275L111 274L118 274L125 273L132 272L138 268L145 262L152 262L159 262L166 263L173 263L180 264L187 264L194 264L200 264L207 263L214 279L221 275L228 259L235 259L242 260L249 264L256 267L262 268L269 269L276 268L283 266L290 263L297 261L304 259L311 247L317 238L324 236L331 234L338 232L345 231L352 232L359 236L366 239L373 240L379 239L386 239L393 242L400 233L407 233L414 232L421 228L428 229L435 227L441 216Z" style="fill: rgba(var(--aom-ink), 0.18)"/>
<g><path d="M278 120A129 129 0 0 1 278 310" style="stroke-width: 5px"/><text x="278" y="104">0.75</text></g>
<g><path d="M190 129H1222M190 215H1222M190 301H1222"/></g>
<g><path d="M597 77A430 430 0 0 1 597 353" style="stroke-width: 5px"/><text x="597" y="61">2.5</text></g>
<g><path d="M864 77A688 688 0 0 1 864 353" style="stroke-width: 5px"/><text x="864" y="61">4</text></g>
<g><path d="M1213 77A1032 1032 0 0 1 1213 353" style="stroke-width: 5px"/><text x="1213" y="61">6</text></g>
</svg>
<svg viewBox="0 0 1288 548" aria-hidden="true">
<g><path d="M138 440L278 310"/><circle cx="278" cy="310"/></g>
<g><path d="M388 440L388 301"/><circle cx="388" cy="301"/></g>
<g><path d="M638 440L597 353"/><circle cx="597" cy="353"/></g>
<g><path d="M887 440L864 353"/><circle cx="864" cy="353"/></g>
<g><path d="M1137 440L1213 353"/><circle cx="1213" cy="353"/></g>
</svg>

- Always stops
- Three rays
- Stops
- Brushes the wall
- Turns along it

<figcaption markdown>

Agro at the full run, to scale, in the game's units from her position. A wall within 6 makes her turn to run along it, and within 4 she brushes it if the turn is more than 40 degrees. Within 2.5 she stops, if she heads at it within 30 degrees of straight on; nearer than 0.75 she always stops.

</figcaption>
</figure>

- **Standing, about to set off** (the row picked is `SCRAccel` or a shift up): a steep surface within
  `stopColiLength`, 2, refuses the start. The kick and the stick's push are cleared and she gets `SCRStopR` or `SCRStopL`
  (`checkTargetAngleThreshold` <a class="aom-src" href="aom-src:src/gamecore/ai/check_target_angle_threshold.h#checkTargetAngleThreshold" title="The source on GitHub" aria-label="Source"></a>).
  The side follows the wall unless the rider steers past `sidePlay`, and a side is kept for up to 2 seconds.
- **Walking or running**, `checkDamageThresholdAngleWithRecheck` <a class="aom-src" href="aom-src:src/gamecore/script/damage_threshold_angle.h#checkDamageThresholdAngleWithRecheck" title="The source on GitHub" aria-label="Source"></a>
  measures the wall with the gait's numbers (`checkDamageThresholdAngle`):
    - Closer than `forceStopLength` (`cliffForceStopLength` at a cliff), both 0.75, or pressed into a corner for 0.3 seconds at a
      walk or a run: a wall stop, `SCRHorseWallStopR` or `SCRHorseWallStopL`. The side is the turn she was making,
      else the rider's stick past `sidePlay`, else the wall's side.
    - Within the stop distance and heading into the wall inside the stop angle: the same wall stop.
    - Within the steer distance: she turns to run along the wall (`calculateSteeringRotation` raises `SCRGoR` or
      `SCRGoL` and sets the stick) and keeps that heading. Within the touch-wall distance and turning more than
      `wallTurnDeg`, 40°, she also gets `SCRHorseTouchWallR` or `SCRHorseTouchWallL`.
- **A dash start** (`PHMotionKind_HORSE_DASH_START`): a steep wall within `dashTurnColiLength`, 5, and 60° of head-on, with
  the stick inside `sidePlay`, gives `SCRFastR` or `SCRFastL`, a quick turn.
- **Nothing ahead:** she keeps turning to the heading the last wall gave her, until the rider steers past `sidePlay`.
  A decision taken stays while the stick stays outside the 0.3 dead zone and inside `sidePlay`.

Which motion a wall stop or a refused start plays is in her control table: the code only raises the key.

## In a fight

- **Is a colossus out?** `SRCConditionHorseBossChackAll` is true while the boss group has an object.
- **Running from it.** `SCRFuncHorseEscapeFromBoss` targets a point a given distance from her, straight away from the
  colossus. `SCRFuncHorseEscapeFromBossMain` <a class="aom-src" href="aom-src:src/gamecore/horse/horse.h#SCRFuncHorseEscapeFromBossMain" title="The source on GitHub" aria-label="Source"></a>
  looks along the line from the colossus to the player: of the horses' path points between a minimum and
  a maximum distance from the colossus, inside a given angle of that line, it takes the one nearest the colossus. With
  none, it takes the point at the minimum distance on the line.
- **Riding beside it.** `SCRFuncHorseBossCircumferenceMain` <a class="aom-src" href="aom-src:src/gamecore/horse/horse.h#SCRFuncHorseBossCircumferenceMain" title="The source on GitHub" aria-label="Source"></a>
  works in the colossus's own frame, scaled by its size. If the player is behind a given span of its body, the target
  is behind it; if ahead, ahead of it; else beside it, on the player's side, at the middle of the span. A height is
  added, and the target is locked.
- **Stopping.** `SCRFuncHorseBossDetectStop` sets her target to where she stands when her collision has kept a hit.
- **Life.** Her life starts at 100. Each motion has a life rate: a positive rate heals her by that much a second, up
  to 100, while the motion plays; a negative one takes its whole amount at once, on a tick her character class marks
  a motion shift (`updateDamageRecoveryTime`). So a hurt is a motion, and what plays it is her control table.
  `SCRConditionOverHorseLife` lets her script test her life.
- **Unsafe ground.** If she stands on the stage's `StageLayout_COMPULSION_DEATH_COLI` object for more than 10 seconds
  while the player is alive, she is moved to her nearest path point.
- **Forced stand-by.** When a colossus's intro starts and its row is flagged so, `bossStatStartDemo` moves Agro
  (`bossStatSekibanJumpSetHorsePos`) and raises a one-time latch. `SCRConditionHorseForceStandby` reads it and
  clears it.

A colossus's brain can test whether the player rides with `PlayerRidingHorse` (see
[A brain written as data](../tutorials/table-brain.md)).

## The small creatures

Lizards, birds, hawks, seagulls, fish, catfish, bats and a small turtle are not placed with the world. Each area's
path data holds a table of **spots**. A manager makes creatures at the spots near the player and unloads them when he
moves away.

The disc holds 678 spots in 36 of the world's squares:

<figure id="animal-map" class="aom-shot" data-zoom="2576" markdown style="--map: 0.68; --ratio: 1288 / 843; --pin1: 66.4% 1% auto 69.6%; --key1: #7ed957; --pin2: 87.5% 1% auto 69.6%; --key2: #ff9d4d; --pin3: 35.0% 1% auto 69.6%; --key3: #8fd0ff; --pin4: 23.1% 1% auto 69.6%; --key4: #ffe066; --pin5: 96.1% 1% auto 69.6%; --key5: #34d0ba; --pin6: 76.5% 1% auto 69.6%; --key6: #4d8dff; --pin7: 55.8% 1% auto 69.6%; --key7: #e08cff">

![The map of the land in squares A to H and 0 to 8, with a mark at the places where the game makes a small animal: lizards and hawks over much of the land, gulls mostly in the south, small birds here and there, turtles in a few squares, fish in two and bats in one.](../assets/media/docs/learn/small-animals.webp)
<svg viewBox="0 0 1288 843" aria-hidden="true">
<g><path d="M896 560L844.8 582.1"/><circle cx="844.8" cy="582.1"/></g>
<g><path d="M896 738L742.6 697.9"/><circle cx="742.6" cy="697.9"/></g>
<g><path d="M896 295L720.0 429.5"/><circle cx="720.0" cy="429.5"/></g>
<g><path d="M896 195L684.2 296.6"/><circle cx="684.2" cy="296.6"/></g>
<g><path d="M896 810L743.6 750.8"/><circle cx="743.6" cy="750.8"/></g>
<g><path d="M896 645L691.3 622.8"/><circle cx="691.3" cy="622.8"/></g>
<g><path d="M896 470L253.3 447.7"/><circle cx="253.3" cy="447.7"/></g>
<text x="112" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">A</text>
<text x="212" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">B</text>
<text x="312" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">C</text>
<text x="412" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">D</text>
<text x="512" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">E</text>
<text x="612" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">F</text>
<text x="712" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">G</text>
<text x="812" y="46" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">H</text>
<text x="32" y="119.8" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">0</text>
<text x="32" y="205.6" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">1</text>
<text x="32" y="291.2" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">2</text>
<text x="32" y="376.9" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">3</text>
<text x="32" y="462.7" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">4</text>
<text x="32" y="548.4" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">5</text>
<text x="32" y="634.1" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">6</text>
<text x="32" y="719.8" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">7</text>
<text x="32" y="805.5" style="stroke: #0b0d10; stroke-width: 4px; paint-order: stroke; fill: #f2f2f2; text-anchor: middle; font-weight: 700; font-size: 42px">8</text>
</svg>

- Lizards
- Hawks
- Gulls
- Small birds
- Turtles
- Fish
- Bats

<figcaption markdown>

Where the small animals appear; a mark is one spot, or a few close together. The white-tailed lizards are left off the
map: they are for you to find.

</figcaption>
</figure>

| Animal | Spots | Animals at most | Squares |
|---|---|---|---|
| Lizards | 310 | 352 | 19 |
| Hawks | 216 | 253 | 26 |
| White-tailed lizards | 64 | 77 | 34 |
| Gulls | 35 | 203 | 14 |
| Turtles | 23 | 25 | 5 |
| Small birds | 20 | 119 | 9 |
| Fish | 6 | 22 | 2 |
| Bats | 4 | 40 | 1 |

Seven of the white-tailed lizards' spots have two or three of them, but only one is out at a time: the next can come
once the first is gone. All the others have one.

`updateSmallManager` <a class="aom-src" href="aom-src:src/gamecore/ai/small_manager_update.h#updateSmallManager" title="The source on GitHub" aria-label="Source"></a>
runs once a tick from the event-script loop (`execCallbackLoop`). Its centre is the player. While
`opflowAdvertiseDemoStat` is 1 it is Agro, and while it is 2 the advertise kite.

```mermaid
flowchart TD
    U["updateSmallManager<br/>each tick"] --> T{"A day since the<br/>last tail was eaten?"}
    T -- yes --> C[tailsFlagsAllClr]
    T -- no --> S
    C --> S["searchObjectsInRangeVU0<br/>pool 0: 10 nodes, pool 1: 20 nodes"]
    S --> N["the 10 nearest spots<br/>inside their load radius"]
    N --> D["a spot left, or wants fewer:<br/>its nodes to the free list"]
    N --> L["one new node a tick:<br/>load the row's stage"]
    L --> B["one new body a tick:<br/>made at the spot"]
    D --> F["moveActiveNodeToFreeList<br/>unloads"]
```

1. **Spots.** Each resident area object of the path group carries a point table. A point holds a position, a radius,
   a row of the creature table (`SH_SmallAnimalTypeDEFAULT`), how many to keep out, flag ids, a half height and a
   load radius. Each row belongs to one of two pools. For each pool, `searchObjectsInRangeVU0` <a class="aom-src" href="aom-src:src/gamecore/stage/stage_proximity_loader.h#searchObjectsInRangeVU0" title="The source on GitHub" aria-label="Source"></a>
   keeps the ten spots nearest the centre that are inside their load radius (150 when the spot gives none).
2. **How many.** A spot wants its count. A tracked row (the white-tailed lizards) wants one creature per flag id whose
   "gone" flag (`gexsFlagChk`) is clear, up to the count. A row can also be capped at the number of colossi
   defeated (`bossStatGetDeadBossNum`).
3. **Making.** The manager gives out at most one new node and makes at most one body a tick. A row's stage loads once
   for all its nodes. The body comes from that stage's layout record, one or two parts, at the spot; the row's init
   function places it first when it has one. Nothing is made while the root heap has 1.2 MB or less free.
4. **Unloading.** A spot that leaves the ten, or wants fewer, sends its unlocked nodes to the free list.
   `moveActiveNodeToFreeList` unloads them, and the stage goes with its row's last node. A parked body can go to the
   next spot of the same area and number without being made again. With less than 1 MB free, the manager also
   unloads one creature a tick, parked ones first, then from the farthest spot.
5. **Lock.** `setSmallManagerSystemLock(1)` stops new creatures. The game flow, the colossus flow and Time Attack set
   it.

## The creatures' brains

Each body's GameObject names its start function. It sets up the creature's animal work and jumps to its loop.

| Creature | Start | Loop |
|---|---|---|
| Lizard | `nico_SmallLizardStart` <a class="aom-src" href="aom-src:src/gamecore/wildlife/lizard.h#nico_SmallLizardStart" title="The source on GitHub" aria-label="Source"></a> | `updateEntityCollisionProbe` |
| A lizard's tail | `nico_SmallLizardTailStart` | `runBowDamageLoop` |
| Turtle | `nico_SmallKameStart` | `updateEntityCollisionProbe` |
| Fish, catfish | `nico_SmallNamazuStart` | `runFrameScriptLoop` |
| Bat | `nico_SmallBatStart` | `characterAIMainLoop` |
| Birds, hawks, seagulls (the code calls them kites) | `nico_SmallKiteStart`, `nico_SmallKiteSpecialStart`, `nico_SmallKiteMinoStart`, `nico_SmallKiteAdvertiseStart` | `smallKiteFrameBody`, `minoKiteFrameBody` |

Which row uses which start is in the row's object definition, which is data.

### Lizards and the turtle

`updateEntityCollisionProbe` <a class="aom-src" href="aom-src:src/gamecore/ai/entity_collision_probe.h#updateEntityCollisionProbe" title="The source on GitHub" aria-label="Source"></a>
skips the brain while the area under the creature is not loaded. When it comes back, it puts the creature on the
ground below, or makes it fall. Each tick it runs `entityStateMachineDispatch` <a class="aom-src" href="aom-src:src/gamecore/debug/entity_state_machine_dispatch.h#entityStateMachineDispatch" title="The source on GitHub" aria-label="Source"></a>:

- **The player near.** Past 20 units it ignores him. On foot he scares it within 1 unit, within twice his speed, or
  within 3 units when he speeds up hard. A rider scares it within four times his speed, within 3 units, or within 10
  units when he speeds up hard. Some of the player's motions and control modes, listed in its data, do not scare it;
  being within 3 units of a listed node of his body always does.
- **Running off.** Scared inside its spot's radius, it dashes; outside, it flees. It calms down once the player is far
  enough, then turns and idles. Outside the spot it walks back.
- **Startled.** An impact, or an arrow landing near it, makes it dash. A lizard shot (a reaction or a sound-bow hit)
  dashes too.
- **The tail.** An arrow in an attached tail (`runBowDamageLoop`) sets the lizard's `tailShot`: it falls, with its own
  fall on a slope steeper than 45 degrees, and dashes off once the tail is gone. The tail drops and lands.
- **Death.** A sword hit kills a lizard; an impact kills a creature whose row says so. The body sinks, its spot's
  "gone" flag is set (`gexsFlagSet`), and it is hidden.

The names the port gives these states are its own.

### Birds

A bird flies its path work from point to point. Each point's action names a mode: pass, circle, land, rest, and
others (`Kite_JudgeModeEnter` <a class="aom-src" href="aom-src:src/gamecore/ai/kite_state_machine.h#Kite_JudgeModeEnter" title="The source on GitHub" aria-label="Source"></a>).
Birds fly as a flock: one leads, the others follow it. Their control modes are `KITE_TAKEOFF`, `KITE_FLY`,
`KITE_SURFING`, `KITE_LANDING` and `KITE_DEATH`.

- **To the player.** At a point marked for it, a leading bird comes to the player while he is inside its area and
  moving faster than 8 (`Kite_JudgeEnterNearPlayer` <a class="aom-src" href="aom-src:src/gamecore/ai/ik_positioning_with_quaternion.h#Kite_JudgeEnterNearPlayer" title="The source on GitHub" aria-label="Source"></a>).
  It flies near a rider going faster than 7 and leaves when he drops under 6 or leaves its area
  (`Kite_JudgeNearPlayerOnHorse`, `Kite_JudgeLeaveNearPlayerOnHorse`). On foot, the conditions are stricter
  (`Kite_JudgeNearPlayerOnFoot`).
- **Holding on.** When the player is attached to a bird, `Kite_UpdateParentAndLeader` <a class="aom-src" href="aom-src:src/gamecore/ai/kite_ai.h#Kite_UpdateParentAndLeader" title="The source on GitHub" aria-label="Source"></a>
  locks its node, so the manager does not drop it while he holds on, even if its spot goes out of range.

### Fish and bats

- **Fish and catfish** run `runFrameScriptLoop`. Each tick `namazuSelectMoveRequest` <a class="aom-src" href="aom-src:src/gamecore/boss/poseidon.h#namazuSelectMoveRequest" title="The source on GitHub" aria-label="Source"></a>
  picks the next move; an arrow (a bow or sound-bow hit) or, when its data allows, an impact, hurts it.
- **Bats** fly as a flock. `SmallBat_UpdateLeader` <a class="aom-src" href="aom-src:src/gamecore/wildlife/small_bat.h#SmallBat_UpdateLeader" title="The source on GitHub" aria-label="Source"></a>
  makes the first unhurt bat of the group the leader; the leader holds the flight path and the others follow it.

!!! note "updateBirdCtrlWork"
    Despite its name, `updateBirdCtrlWork` is not the small birds' code. It is one of the movement types of the
    script data system (the bird type), which colossi use, next to Agro's horse type.

## What the player gets

- **Tails.** The player picks up a landed tail and eats it. `handleFruitTailReward` <a class="aom-src" href="aom-src:src/gamecore/player/player_control.h#handleFruitTailReward" title="The source on GitHub" aria-label="Source"></a>
  reads four numbers from the tail's own data: maximum life, maximum grip, life and grip to add. A maximum life under
  100 is raised to 100. Fruit gives its reward through the same function. What each tail gives is data.
- **The tail is remembered.** Eating a tracked lizard's tail sets its spot's tail flag (`tailsFlagSet`) and stamps the
  time from the console clock (`setTailCutTime`). A creature of that spot then loads without its tail. When more than
  86400 seconds (a day) have passed since the last stamp, the manager clears every tail flag (`tailsFlagsAllClr`): all
  tails grow back together.
- **Gone for good.** A tracked lizard that dies sets its "gone" flag, and the manager no longer makes it. Only a new
  game's flag reset (`gameFlagInit`) clears those flags.
- **Saved.** The checkpoint save keeps both flag tables (`gameFlagCheckPointSave`). The map's markers for
  white-tails (`getSmallAnimalSaveTypePos`) list each tracked spot that still has one neither gone nor tailless.

For how grip works, see [Climbing](climbing.md).

## Agro and the animals

- **Interests.** `updateInterestWork` <a class="aom-src" href="aom-src:src/gamecore/horse/scr_horse_conditions.h#updateInterestWork" title="The source on GitHub" aria-label="Source"></a>
  runs while her script calls `SCRFuncHorseInterestMain`. Her path data can hold interest points, each with a radius,
  a duration, a cooldown and a key. With no interest, she looks for a point she perceives (`perceptionExec`), with the
  largest radius, that is not cooling down. If a small animal's interest record (`SCRInterest_SMALLANIMAL`) has a
  larger radius, she takes a creature of the manager's first pool that she perceives instead
  (`getNearInterestSmallAnimal`). The interest becomes her target. Once she is there she sends its key every tick
  until its duration runs out; then it cools down. With no interest at all, her movement is switched off and she
  stops.
- **Riders scare.** The lizards' scare range grows with a rider's speed, and birds come to a fast rider (above).
  Both test `AI_CheckHorseParent`: the player is parented to the horse.

## Not settled here

- **Buttons.** Which button mounts, kicks or whistles is in the player's control table, not in the C++ code.
- **Her behaviour.** When she follows, waits, wanders or answers the whistle is her script data. The C++ gives the
  script its functions and conditions.
- **Throwing the rider.** No C++ function read for this page throws the rider off. If a motion of hers does, that is
  in her control table and motion data.
- **Motions and numbers.** Which motion a key plays, which motions hurt her and by how much, and her edit-data numbers
  are data.

!!! tip "For mods"
    The `creatures` and `agro` tables read and change all of this from Lua: see
    [Creatures and Agro](../tutorials/creatures-and-agro.md), [Another mount](../tutorials/another-mount.md) and the
    [API reference](../reference/api/wildlife.md).

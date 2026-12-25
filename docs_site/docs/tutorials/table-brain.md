# A brain written as data

The sixteen colossi do not run code of their own to decide what to do next. Each has tables: a list of modes, the
motion each mode plays, and conditions that move it from one mode to another. One loop in the game runs those
tables for every colossus.

A mod can write its colossus's brain the same way. `dormin_table_brain` (`mods_examples/dormin_table_brain` in the
repository) is `dormin_fight` with Dormin's behaviour as such a table: it walks up to the player, swings its arms,
shakes off a climber, and below 60% life roars and fights harder.

!!! note "Early API"
    `colossus.brain` and the table's form are experimental: they may change in any release, and
    [API changes](../reference/api_changes.md) lists each break.

## The files

| File | Holds |
|---|---|
| `brain_table.lua` | The brain: modes, motions, transitions |
| `main.lua` | The fight around it: entry, spawn, weak points in stages, results |
| `settings.lua` | The mod's settings |

`main.lua` hands the table to the colossus once it has spawned:

```lua
local BRAIN = require("brain_table")
-- after colossus.spawn and the weak points:
colossus.brain(h, BRAIN)
```

From then on the game runs it every tick. `colossus.brain(h, nil)` stops it and gives the motions back to
`colossus.motion`, as the sample does before Dormin's collapse.

## Modes

```lua
--8<-- "mods_examples/dormin_table_brain/brain_table.lua:idle"
```

A mode names its `motion` and its transitions, `go`. Each tick, once the mode's motion is playing, the game tries
the transitions in order and takes the first whose conditions hold:

- `to`: the next mode.
- `after`: seconds in the mode before this transition can be taken.
- `when`: conditions that must all hold; or `any`: conditions of which one must hold.

A condition is the game's own, by name, then its values: `{ "LessDistanceToPlayerWorldXZ", 55 }` holds while the
player is within 55 units across the ground. Add `expect = false` to require that it does not hold.

A mode can also run game functions: `on_enter`, `every_tick` and `on_exit`, each a list like
`{ { "SetGripDamage", -12 } }` (the grip a gripping player loses a second).

<figure id="brain-modes" class="aom-shot aom-diagram" markdown style="--ratio: 1288 / 810; --phone: 1288 / 480; --pin1: 70% 74.8% auto 2.4%; --key1: #3e8ec7; --pin2: 70% 50.7% auto 26.5%; --key2: #3a9a50; --pin3: 70% 26.5% auto 50.7%; --key3: #c9772b; --pin4: 70% 2.4% auto 74.8%; --key4: #b59a00; --pin5: 90.5% 66.8% auto 2.4%; --key5: #9a72c9; --pin6: 90.5% 34.6% auto 34.6%; --key6: #2a9d8f; --pin7: 90.5% 2.4% auto 66.8%; --key7: #d9534f">

<svg viewBox="0 0 1288 810" preserveAspectRatio="xMidYMin slice" role="img" aria-label="Two groups of boxes with the same arrows between them, joined by one box at the top. In each, the ready mode leads to the far and near modes and back; it and the far mode lead to the shaking mode, which swaps with the calm one, and that leads back to ready. The right group has one box more, for stomping.">
<path d="M239 141L156 209M162 191L156 209L175 206M233 159L239 141L220 144" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M330 141L395 209M376 204L395 209L391 190M349 146L330 141L334 160" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M278 141L212 369M207 350L212 369L226 355" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M129 291L176 369M158 359L176 369L176 349" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M264 410L336 410M319 420L336 410L319 400M281 400L264 410L281 420" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M385 369L305 141M320 154L305 141L301 160" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M864 141L781 209M787 191L781 209L800 206M858 159L864 141L845 144" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M955 141L1020 209M1001 204L1020 209L1016 190M974 146L955 141L959 160" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M903 141L837 369M832 350L837 369L851 355" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M754 291L801 369M783 359L801 369L801 349" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M889 410L961 410M944 420L961 410L944 400M906 400L889 410L906 420" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M1010 369L930 141M945 154L930 141L926 160" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M979 133L1141 217M1121 218L1141 217L1130 200M999 132L979 133L990 150" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M354 100L538 100M521 110L538 100L521 90" style="stroke: var(--ink); stroke-width: 2.5px"/><path d="M666 100L851 100M834 110L851 100L834 90" style="stroke: var(--ink); stroke-width: 2.5px"/><text x="444" y="78">60%</text>
<g><rect x="234" y="67" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/><rect x="859" y="67" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/></g>
<g><rect x="49" y="217" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/><rect x="674" y="217" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/></g>
<g><rect x="379" y="217" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/><rect x="1004" y="217" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/></g>
<g><rect x="1149" y="217" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/></g>
<g><rect x="144" y="377" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/><rect x="769" y="377" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/></g>
<g><rect x="344" y="377" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/><rect x="969" y="377" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/></g>
<g><rect x="546" y="67" width="112" height="66" rx="12" style="fill: var(--key); fill-opacity: 0.55"/></g>
</svg>
<svg viewBox="0 0 1288 810" aria-hidden="true">
<g></g>
<g></g>
<g></g>
<g></g>
<g></g>
<g></g>
<g></g>
</svg>

- Ready: idle, fury
- Far: approach, charge
- Near: attack, fury_attack
- Underfoot: stomp
- Held on to: shake, fury_shake
- Between shakes: calm, fury_calm
- Once, below 60% life: rage

<figcaption markdown>

The twelve modes: the calm half on the left, the furious half on the right, and `rage` the one way across. There is no way back.

</figcaption>
</figure>

The order of the transitions decides. `idle` tests first whether the player holds on, and only then whether life is below
60%: a player who holds on keeps Dormin in `shake` and `calm`, and `rage` comes only once they let go.

## Where it looks

A mode can say where the colossus's head turns while it runs, with `look`:

```lua
--8<-- "mods_examples/dormin_table_brain/brain_table.lua:shake"
```

| `look` | The head |
|---|---|
| `"player"` | follows the player |
| `{ x, y, z }` | turns to a point (`rage` looks at the sky above the arena) |
| a number | turns to one of the colossus's own skeleton nodes |
| `false` | goes back to rest |
| no `look` | keeps what the mode before chose |

The table becomes the game's own gaze records, one per mode, and the game applies a mode's look as it enters the
mode, as it does for the colossi. Which way the face points and how far the head may turn come from
[`colossus.look_at`](look-at.md): call it before `colossus.brain` to set them. Without that call the head gets
`look_at`'s defaults. `colossus.look_at(h, nil)` still sends the head to rest, whatever the mode says.

## Motions

```lua
--8<-- "mods_examples/dormin_table_brain/brain_table.lua:motions"
```

| Field | Meaning |
|---|---|
| `anim` | The colossus's animation, by the end of its file name (`atk` for `dormin_A_atk.anb`) |
| `loop` | `false` plays it once, then `then` |
| `rate`, `blend` | Frames a tick; frames blended from the pose before |
| `speed` | World units a second the body walks ahead: the whole walk, the animation's own stride is not added to it. Dormin's walk at scale 3 strides 5.5 a second at `rate` 0.30 and 7 at 0.38, so those speeds keep its feet from sliding |
| `face` | Degrees a second the body turns toward the player |
| `blows` | At each fraction of the motion, a blow at the listed skeleton node nearest the player |
| `add`, `add_every` | An additive motion every so many ticks, such as `add_common_reaction` for a shake |

## Names a table can use

Conditions: `True`, `ModeLapsedTime`, `OrientLapsedTime`, `LessDistanceToPlayerWorldXZ`,
`OverDistanceToPlayerWorldXZ`, `LessDistanceToPlayerWorld`, `OverDistanceToPlayerWorld`, `OverRandomVal`,
`LessMyselfLife`, `OverMyselfLife` (percent), `PlayerBossParentOverTime` (seconds the player has held on),
`LessPlayerGrip`, `MyselfMotionCheck` (a motion of the table), `Attacked`, `PlayerRidingHorse`.

Functions: `SetGripDamage`, `SetMyselfMotionSpeedRatio`.

A name the table may not use, a mode `to` does not name, or an animation the colossus does not have stops
`colossus.brain` with an error naming the field.

## Watching it

`colossus.brain_state(h)` returns the mode, its seconds so far, and the brain's tick and mode-change counts. With
`trace` on in `data/settings.json`, the sample logs each mode it enters.

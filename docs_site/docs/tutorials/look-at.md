# A head that follows the player

The colossi watch Wander: while he is in front of them, their heads turn to follow him. The game does this with a
gaze IK. Each frame it compares where the head points with where the player is, and writes a turn and a pitch. A
short look motion then turns the head by that amount.

`colossus.look_at` gives a mod colossus the same behaviour. `dormin_fight` turns it on as soon as Dormin spawns:

```lua
--8<-- "mods_examples/dormin_fight/main.lua:look"
```

!!! note "Early API"
    `colossus.look_at` and `colossus.look_state` are experimental: they may change in any release, and
    [API changes](../reference/api_changes.md) lists each break.

## Targets

| Call | The head |
|---|---|
| `colossus.look_at(h, "player")` | follows the player |
| `colossus.look_at(h, { x, y, z })` | turns to a fixed point |
| `colossus.look_at(h, nil)` | goes back to rest at its own pace |

You can call it again at any time to change the target or the limits. A brain written as data (`colossus.brain`)
can choose the target per mode instead: see [Where it looks](table-brain.md#where-it-looks).

Once the head has turned back to rest, it waits until the return has finished before it follows a target again
(`back`).

## Which way the face points

The game measures the face along one bone's −Z axis. Head bones often point up the neck instead. Dormin's do, and
so does the Fox's import. For such a head, name a child bone of the head as `aim_node`. During the gaze, the game
holds that bone's rest rotation with its −Z on the face. The face is the body's front, as the head is posed at the
first call. The drawn pose of that bone does not change. Dormin uses its left eye, node 29.

<figure id="face-direction" class="aom-panels" markdown style="--ratio: 900 / 640">

- **The two bones**

    ![Dormin's horned head from his left. A red arrow runs up and forward from the neck, a blue one from the eye forward and down, a yellow one from the eye level to the front.](../assets/media/docs/learn/look-side.webp)
    <svg viewBox="0 0 900 640" aria-hidden="true"><path d="M540 369L420 132M446 149L420 132L418 163" style="stroke: #ff5a50; stroke-width: 4px"/><path d="M492 298L261 429M276 403L261 429L291 430" style="stroke: #4fb4ff; stroke-width: 4px"/><path d="M492 298L231 305M257 289L231 305L258 320" style="stroke: #ffe128; stroke-width: 4px"/></svg>

    Red: the head bone's −Z, up the neck. Blue: the eye's own. Yellow: the eye's as the gaze holds it, on the body's front.

- **The limits, from above**

    ![Dormin from above, facing up the picture. A yellow fan opens 60 degrees to each side of his face; dashed white lines go straight out to both sides.](../assets/media/docs/learn/look-top.webp)
    <svg viewBox="0 0 900 640" aria-hidden="true"><path d="M450 383L166 220A328 328 0 0 1 734 220Z" style="fill: #ffe128; fill-opacity: 0.3; stroke: #ffe128"/><path d="M122 383A328 328 0 0 1 166 220M734 220A328 328 0 0 1 778 383" style="stroke: #ffffff; stroke-dasharray: 10 8"/><path d="M450 383L122 383M450 383L778 383" style="stroke: #ffffff; stroke-dasharray: 10 8"/></svg>

    Yellow: the head turns 60 degrees to each side. White: up to 90, it stays turned as far as it goes; past that, it goes back to rest.

<figcaption markdown>

Dormin in the rest pose, with the limits `dormin_fight` and the defaults set.

</figcaption>
</figure>

If the head is turned when you call `look_at` (an idle that looks around, as the Fox's does), add `face = "rest"`.
The face then comes from the skeleton's rest pose:

```lua
--8<-- "tests/mods/neck_probe/main.lua:look"
```

## Options

The limits are those of the original colossi's gaze data, and they default to Gaius's values.

| Option | Default | Meaning |
|---|---|---|
| `turn` | 60 | How far left or right the head turns, in degrees |
| `up`, `down` | 25, 47 | How far up and down it turns |
| `speed` | 60 | How fast the head turns at most |
| `smooth` | 0.5 | How much of the remaining way the head covers each frame (0..1) |
| `range` | 90 | How far round from the body's front the target can be before the head stops following |
| `hold` | 1 | Seconds the head stays turned after the target leaves that range |
| `back` | 4.5 | The least time the head takes to turn back to rest |
| `height` | 0 | Added to the target's height. The colossi aim at the player's position |
| `node` | the node named `Bone_KAO` or `Bone_HEAD` | The head bone |
| `aim_node` | none | A child of the head that faces the way the face does (see above) |
| `face` | `"pose"` | `"rest"`: the face comes from the rest pose |
| `depth` | 0 with `aim_node`, else 2 | How many parents up the gaze takes the posed rotation from |

You can set `node`, `aim_node`, `face` and `depth` only on the first call for a colossus.

## Checking it

`colossus.look_state(h)` returns what the gaze did on the last frame:

- whether the gaze is on, and whether the head is on its target;
- the turn and pitch it asked for;
- the angle between the face and the direction to the target (`error`, and `yaw_error` across the ground).

`tests/mods/look_probe` uses it to compare the head with the look off and on.

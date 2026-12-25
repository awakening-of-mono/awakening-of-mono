# An arena

A colossus does not have to be fought in the world. An **arena** is a small stage of its own: a set of placed
objects, each a stage piece with its own mesh and its own collision, standing away from the world's land. The
player goes there when the fight starts and comes back to where they were when it ends.

`arena_ruins` (`mods_examples/arena_ruins` in the repository) builds one from the game's own pieces, a floor
of carved stone blocks with four standing stones on it, and fights `dormin_table_brain`'s
Dormin inside it.

!!! note "Early API"
    The `arena` calls are experimental: they may change in any release, and [API changes](../reference/api_changes.md)
    lists each break.

## What a piece is

The game's stages are lists of placed objects. Each object names a **layout object**: a mesh to draw and a
collision shape to stand on, in one or more **parts**. `SANCTUARY_BLOCK`, for example, holds the shrine's blocks and
pillars: its part `sanctuary_blockA` is a carved block, `sanctuary_poleL` the tall standing stone.

A piece of an arena names a layout object, its part, and where it goes:

```lua
--8<-- "mods_examples/arena_ruins/main.lua:arena"
```

<figure id="arena-outside" class="aom-shot" data-button="bottom left" data-zoom="1920" markdown style="--ratio: 1288 / 657; --pin1: 22.8% 74.4% auto auto; --key1: #69f0ae; --pin2: 8.4% 61.2% auto auto; --key2: #4dd0e1; --pin3: 9.1% auto auto 77.6%; --key3: #f07cff; --pin4: 91.3% auto auto 69.9%; --key4: #ffd040">

![A square floor of dark carved stone blocks floating in pale haze, seen from above one corner, its nearest block outlined. Four thin standing stones rise from it, Dormin crouches beside one of them, and the player is a tiny speck in a ring, near the left edge.](../assets/media/docs/learn/arena-outside.webp)
<svg viewBox="0 0 1288 657" aria-hidden="true">
<g><path d="M330 150L414 299"/><circle cx="427" cy="322" style="r: 26px; fill: none; stroke: var(--key); stroke-width: 3px"/></g>
<g><path d="M500 55L560 172"/><circle cx="560" cy="172"/></g>
<g><path d="M1000 60L872 171"/><circle cx="872" cy="171"/></g>
<g><polygon points="600,522 683,466 795,515 795,557 714,629 600,567" style="stroke: var(--key); stroke-width: 3px"/><path d="M900 600L795 537"/><circle cx="795" cy="537"/></g>
</svg>

- The player's start
- A standing stone
- Dormin
- A block, one of 90

<figcaption markdown>

The finished arena of `arena_ruins` from outside, 1500 units above the place the player came from. The player is the
tiny speck inside the ring.

</figcaption>
</figure>

- `stages`: the game's stage segments that hold the objects. Their data loads when the arena is entered, without
  the objects those stages place themselves.
- `groups`: or a mod's own asset groups (`mod.json` `"groups"`), for pieces made in a modelling program.
- `origin`: where the arena's (0, 0, 0) is in the world. The default is 1500 above where the player stands.
- `start`: where the player arrives, arena-local. Without `y`, on the ground there.
- `fall`: below this height the player is put back at the start (default -60).
- `horse`: Agro comes into the arena. `true` puts her 8 behind the start, `{ x =, z =, yaw = }` at that arena-local
  spot. She can then be whistled, ridden at every gait as in the world, and the bow used from
  her back, an arrow on an open weak point taking damage as in the world. She
  comes anyway when the player rides her in, and `arena.leave` takes her back. Without it she stays in the world.
- `pieces`: `object`, `part` (a name or a number from 1), `x`, `y`, `z`, `yaw`, `pitch`, `roll` in degrees, and
  `scale` (or `sx`, `sy`, `sz`). A layout object can be placed as many times as you like.

## Entering and leaving

```lua
--8<-- "mods_examples/arena_ruins/main.lua:enter"
```

`arena.enter` starts the work and returns at once; `arena.state()` reads `"ready"` when the arena stands and the
player is in it, or `"failed"` with the reason. The game's own stage code creates the pieces, so they behave as the
stage objects of the world do: the player stands, walks and hangs on them, and the colossus walks on them.

`arena.leave()` takes the pieces down, unloads their data, and puts the player back where `arena.enter` found
them. `arena_ruins` does it after the results:

```lua
--8<-- "mods_examples/arena_ruins/main.lua:ending"
```

## Places in the arena

Calls that take a place in the world, such as `colossus.spawn`, take `arena.to_world(x, y, z)`:

```lua
--8<-- "mods_examples/arena_ruins/main.lua:setup"
```

The rest of the `arena` table works arena-local:

| Call | Gives |
|---|---|
| `arena.ground(x, z)` | The top of the pieces at (x, z) and the piece it belongs to |
| `arena.ray(x0, y0, z0, x1, y1, z1)` | The first hit of a segment on the pieces |
| `arena.player()` | The player's place, mode, the piece under them and the piece they hold or stand on |
| `arena.place_player(x, y, z, yaw)` | Moves the player (riding, Agro with him) |
| `arena.info()` | The origin, how many pieces were placed, and how often the player fell |

## Finding pieces

The game's layout objects and their parts are in its stage data; `tools/extract_mod_assets.py` lists a group's
entries, and the [Formats](../formats.md) page describes them.

Look at a piece in the game before building on it: what is drawn and what is solid can lie at different heights, and
`arena.ground` answers for the solid part only. `END_HOME_PLAYABLE1`, the shrine of the ending, draws its land 12
to 23 above its flat collision, so a player standing there is under the ground they see.

## A piece of your own

A piece made outside the game comes in through `tools/import_gltf.py --arena` as a mod asset group. `arena_steps`
(`mods_examples/arena_steps` in the repository) has one that needs no modelling program: a script writes a stepped
stone platform with a wall to climb. Its folder has everything but the group, which these two commands, run in the
repository's folder, build:

```
python tools/make_arena_gltf.py --rise 1.2 steps.glb
python tools/import_gltf.py steps.glb --arena --name STONE_STEPS --nico NICO.DAT --out mods_examples/arena_steps/groups/steps
```

`--nico` names the `NICO.DAT` of your own copy of the game: the group's small records are patterned on one of its
stage objects (see [Making the model](terrain-chip.md#making-the-model)). `mod.json` lists the group,
`"groups": ["steps"]`, and the piece is placed like any other, here on a floor of the same blocks:

```lua
--8<-- "mods_examples/arena_steps/main.lua:arena"
```

[Arena pieces](../authoring-blender.md#arena-pieces) lists the materials that mark a wall to climb, a slope to slide
on and the rest.

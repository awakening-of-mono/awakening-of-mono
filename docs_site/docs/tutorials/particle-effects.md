# Particle effects of your own

The game's sparks, dust, feathers and splashes are rows of its particle sheets. Each row holds one or more
emitters: how many particles, how long each lives, how fast and how far apart they fly, how big they are, their
colour, their texture. The `effect` table lets a mod take one of those rows, change any of those numbers, and play
the result through the game's own particle system: the particles are born, move, fade and die exactly as the game's
own do.

!!! note "Core and experimental calls"
    The `effect` calls are core and stay as they are, except `effect.pool`, which is experimental and may change in
    any release ([API changes](../reference/api_changes.md) lists each break). They work only from `on_tick`, an observer or a hook.

## Finding a row to start from

`colossus.effects()` lists every particle row loaded right now, as `"SHEET/ROW"`. On the field after a New Game the
player's, Agro's, the birds', the arrows' and the torches' sheets are loaded (166 rows), for example
`KITE_PARTICLE/KITE_FEATHER`, `HORSE_PARTICLE/HORSE_SAND_DUST` or `TORCH_PARTICLE/TORCH_SPK`. A colossus's own sheet
loads with its fight.

`effect.info(name)` shows a row's numbers as the game holds them:

```lua
local info = effect.info("KITE_PARTICLE/KITE_FEATHER")
local e = info.main.emitters[1]
log.info(string.format("count %d, life %.2f s, size %.3f, colour %.3f %.3f %.3f, texture %s",
    e.count, e.life, e.size, e.color_r, e.color_g, e.color_b, e.texture))
```

A row has a near version (`main`) and often a far one (`sub`) that the game blends toward with distance.

## Defining an effect

An effect is data: the row it starts from and the numbers you change. Anything you leave out stays the row's.

```lua
effect.define("red_sparks", {
    base = "KITE_PARTICLE/KITE_FEATHER",
    texture = "ring",           -- another particle texture the game has loaded
    count = 12,                 -- 12 particles, then the emitter ends
    max_live = 12,              -- at most 12 alive at once
    rate = 6,                   -- particles a second
    life = 4, life_random = 0,  -- seconds
    size = 0.5, size_random = 0, grow = 0,
    color = { 0.9, 0.15, 0.1 }, color_random = 0,
})
```

Or keep the definitions in a file in the mod's `data/` folder:

```json
{
  "red_sparks": { "base": "KITE_PARTICLE/KITE_FEATHER", "texture": "ring", "count": 12, "life": 4,
                  "size": 0.5, "color": [0.9, 0.15, 0.1] }
}
```

```lua
for name, def in pairs(json.load("effects.json")) do effect.define(name, def) end
```

Units are the game's: life, fade and rate in seconds, colour 0 to 1 per channel, size in world units. A top-level
number sets every emitter of the row; `emitters = { {...}, {...} }` sets them one by one. The full list of fields is
on the [Particle effects reference page](../reference/api/effect.md).

The texture is a name. The names the loaded rows use are in `effect.info(...).main.emitters[i].texture`. A name that
is not one of those is looked for among the other textures loaded at that moment, such as one in a group of your mod
(see [Building a colossus from a model](colossus-from-a-model.md)): use the name your model's materials import (for
a piece imported with `--name TERRAIN_PIT`, `terrain_pit_t0`), not the group's `tex_...` entry name. The group must be
loaded when the effect is first played, so play it near where that group is in use. `effect.define` says when no
loaded texture has the name.

## Playing it

```lua
local id = effect.play("red_sparks", { world = { 150, 4, -290 } })   -- at a place
effect.play("red_sparks", { player = true, at = { 0, 1.5, 0 } })     -- on the player, following them
effect.play("red_sparks", { colossus = h, node = 12 })               -- on a colossus's skeleton node, following it
```

`effect.play` also plays any game row by name, and `colossus.effect` takes your effect's name as well as a game
row's.

An effect with a `count` ends by itself once its particles have lived out. One with `endless = true` emits until you
stop it:

```lua
effect.stop(id)        -- emits no more; its particles live out their time
effect.stop(id, true)  -- also lets go of what it was following at once
```

`effect.state(id)` tells you how it is going: whether it is still up, how many particles are alive, and up to 48
of them as the game holds them (life, age, size, colour, place).

## When the effect goes away

The game's row has to be loaded while your effect plays, because your effect is built from it. When the game
unloads that row (a colossus's sheet when its fight ends, or when you `colossus.despawn` one you spawned), your
effect's particles go with the game's own, even mid-play, and `effect.play` answers `nil` and why until the row is
loaded again. `effect.forget(name)` drops a definition; its
plays live out first. Everything goes when the mod is turned off.

## What to check by eye

The numbers above are proven by a test run. How an effect looks (its texture, blending and colour on screen) only
the picture shows: play it where you can see it.

# A beach ball

A ball the player pushes by running into it, which rolls on the ground, bounces off what it meets and floats in water,
and which a swing of the sword or an arrow knocks away. The game has no physics for props, so the `ball` table gives
a round prop a small simulation of its own, stepped every game tick. The example mod `beach_ball` puts one on the
plateau of the cliff by the shrine, near the tree of the `shrine_rope` mod, with a small pool beside it. The example
mod `beach_episode` floats a ball of its own in the pond it digs by the tree north of the shrine
([A pool in the map](pool.md#finished-pond)); while it runs (`mod.enabled("beach_episode")`), `beach_ball` adds neither its ball
nor its pool, so there is one ball.

!!! note "Early API"
    The `ball` calls are experimental: they may change in any release, and [API changes](../reference/api_changes.md)
    lists each break. `ball.add`, `ball.set` and `ball.push` work only from `on_tick`, an
    observer or a hook.

## The ball as a model

`tools/make_ball_gltf.py` writes a striped ball of radius 1 as a glTF model:

```
python tools/make_ball_gltf.py import/beach_ball.glb --gores 6 --colours red,white,blue,yellow,white,green
```

Import it as one layout object, as any arena piece is ([Building an arena](arena.md)):

```
python tools/import_gltf.py import/beach_ball.glb --arena --name BEACH_BALL --out groups/beach_ball --texture-size 128 --nico NICO.DAT
```

The example's `make_mod.py` does that from your own game files. The model's centre is its origin and its radius is
1, so one model fits a ball of any size: the ball scales it by its own radius. The tool's material carries the extra
`"aom_baked_light": false`: the arena import otherwise bakes a light into the vertex colours, and on a ball that
light would turn with it as it rolls. Without it the colours are the texture's alone and only the stripes turn.

For a shiny plastic ball that casts the game's shadow, as Beach Episode's does, make it with `--gloss` and import it
with `--shadow 2` (how far its shadow reaches, in the game's units: the model is scaled by the ball's radius, its
shadow is not). The game then lights the ball from its own sun, a highlight slides over its panels as the camera
moves, and its shadow floats beside it ([Authoring in Blender](../authoring-blender.md#arena-pieces)). (A
ball imported before the importer drew an arena's surfaces in one pass came out plain grey: build it again.)

## Adding a ball

```lua
ball.add("beach_ball", { x = -86, y = 2.0, z = -244, radius = 0.6,
    object = "BEACH_BALL", group = "beach_ball" })
```

`x`, `y` and `z` are its centre. The object is placed as `placed.add` places one, then moved and turned every tick;
its collision is switched off, so the ball never blocks the player, Agro or anything else. Leave `object` out for a
ball that is not drawn (a test, or a mod that draws its own). A ball whose part of the map is not laid out yet waits
where it is until the ground under it is there (`held` in its state).

What it does each tick, in the game's own terms:

- **Falling and bouncing.** Gravity is the game's (14.7 units a second squared, the arrows'). An impact keeps the
  share `bounce` of its speed into the surface, so each bounce is lower; an impact slower than 1 a second does not
  bounce, and the ball settles.
- **Rolling.** Along the ground it loses `friction` x 14.7 units a second of speed each second (less on a slope), so
  it rests on a slope gentler than `friction` as a gradient (0.15 is about 8.5 degrees) and rolls down a steeper one.
  It turns as it rolls: its spin is its speed over its radius.
- **In the air** it keeps its spin, and a hit changes it: a sword or an arrow turns it by where it meets the ball, the
  player's or Agro's side rubs it round as they pass, two balls rub each other, and a push through its centre
  (`ball.push`, or a straight run into it) turns it forward, half as fast as if it rolled at the speed the push gives.
  The spin does not bend its flight, and rolling takes over where it lands. A velocity given with `ball.set` does not
  turn it.
- **The ground and the walls** are found with the queries the player's own ground and the game's collision rays use,
  over the world's collision: the ground straight under it and its slope, and the surface ahead along its speed. A
  wall turns it back with the same `bounce`.
- **Water.** Under a surface (the game's lakes or a mod's water body: the game asks one question for both) the water
  pushes it up by the part of it that is under, `buoyancy` times its weight when wholly under, and slows it against
  the water's own flow by `water_drag`. As it moves through the water it turns forward, as if it rolled on it. With
  `buoyancy = 8` it floats with an eighth of it under the surface, bobs after it falls in and drifts with a water
  body's `current`. On the water it plays the swimmer's own effects, the
  cards the player's swim and his fall into water kick, laid on the surface round it: a splash as it falls in, rings
  while it floats and at each bob, a wake along its path while it moves, sized to its waterline (and its radius for
  the splash) against the swimmer's body, times `water_fx`.
- **The player and Agro.** Running into it pushes it ahead at their own speed plus `push` (over its mass); it is put
  out of their way, and they are not slowed. Standing still, they turn a rolling ball back.
- **The sword and arrows.** A swing of a sword that meets it (the blade's two nodes now and a tick ago, as the
  swing's own ray takes them) knocks it along the swing at `knock` (over its mass) and lifts it by half that, once a
  swing. A flying arrow that meets it knocks it along the arrow's flight at `knock` and glances off it there, as the
  game's arrows glance off stone.
- **Other balls.** Two balls that meet bounce off each other, whichever mods added them: they share the impact by
  their masses, with the mean of their two `bounce` settings.

## Settings

| Field | Default | What it does |
|---|---|---|
| `radius` | 0.5 | Its size; the drawn object is scaled by it |
| `mass` | 1 | A push, a kick and a knock change its speed by their strength over this |
| `bounce` | 0.6 | The share of its speed into a surface it keeps back out of it |
| `friction` | 0.15 | Rolling friction |
| `drag` | 0.1 | The share of its speed the air takes each second |
| `water_drag` | 3 | The share of its speed against the water's flow the water takes each second, half under or more |
| `buoyancy` | 8 | How many times its weight the water pushes up, wholly under; below 1 it sinks |
| `push` | 1 | The kick a run into it adds |
| `knock` | 6 | The speed a sword or arrow hit gives it |
| `water_fx` | 1 | The size of its rings, wake and splash over the size it gives them; 0 plays none |

`ball.set(name, {...})` changes any of them, and its place (`x`, `y`, `z`) and velocity (`vx`, `vy`, `vz`):

```lua
ball.set("beach_ball", { x = -86, y = 6, z = -244, vx = 0, vy = 0, vz = 0 })  -- drop it from up high
```

## Pushing it from a mod, and reading it

```lua
ball.push("beach_ball", 0, 4, 0)  -- an impulse: its velocity changes by (x, y, z) over its mass
local s = ball.state("beach_ball")
if s.in_water then log.info(string.format("floating %.2f under the surface", s.depth)) end
```

`ball.state` gives its place and velocity, `speed` and `spin`, `on_ground` with the `ground` height and `slope` under
it, `in_water` with the `surface` and `depth`, `asleep` (at rest: not stepped until something moves it), `turn` (its
drawn object's turn as a quaternion, while it is drawn), and counts of its `bounces`, `walls`, `pushes`, `knocks`,
water `entries` and `meets` with other balls, and of the `ripples`, `wakes` and `splashes` it played on the water
(`fx`: those of its last step, each with its place on the surface). Its cards alive at once stay within what the
swimmer's own fall in and one stroke make; an effect that would pass that is left out (`fx_skipped`).

## A pool to float it in

A water body with the game's lake surface drawn over it:

```lua
water.add("pool", { x = -91.5, z = -253.5, r = 3, y = ground + 0.8, surface = { lake = true } })
```

The example sets `y` from the highest ground under the circle (`placed.ground`), so the water covers it. Still water
lets a pushed ball drift until the drag stops it; a body's `current` carries it along. See [Water](water.md) for
bodies, surfaces and currents.

## Things to know

- A sphere only: there are no boxes or other shapes.
- The ball steps after the game's own tick, so it is drawn a tick behind its simulation.
- How hard a push, a kick and a knock are, and how lively the bounce looks, are tuned by eye; the settings above are
  the starting point.

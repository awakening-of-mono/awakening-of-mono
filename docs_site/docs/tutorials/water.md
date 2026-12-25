# Water

The game's lakes are not objects of their own. Each lake is a flat surface at one height, stored with the ground under
it: Pelagia's lake is at height 11.08 and Avion's at 5.00. When the player falls in, the game sees the surface above
their feet, switches them to swimming and holds them just under it. They swim until the water gets too shallow for
swimming.

The `water` table lets a mod add **water bodies** of its own: an area on the ground and a surface height, with a
current if you want one. A body answers the same question the game asks for its own lakes, so the game's own code
handles falling in and swimming.

!!! note "Early API"
    The `water` calls are experimental: they may change in any release, and [API changes](../reference/api_changes.md)
    lists each break.

!!! note "The swim motions load with your first body"
    The game keeps the player's swimming motions loaded only around its own lakes. Your first body loads them, and
    they stay loaded until your last body is gone. Loading takes a few seconds, so add the body a little before anyone
    can reach it. A player who falls in before the motions have loaded is lifted out of the water instead of swimming.

## A pond

```lua
water.add("pond", { x = 150, z = -294, w = 40, d = 40, y = 9.5 })
```

- The area is a **box** (`x`, `z` its centre, `w` and `d` its size along x and z), a **circle** (`x`, `z`, `r`) or a
  **polygon** (`points = { {x, z}, {x, z}, ... }`, 3 to 256 corners in order round it). World units.
- `y` is the surface's height in the world. The ground under the area is the bottom, and there must be one: with no
  ground under a point there is no water there, as in the game. Where the ground rises above the surface there is no
  water either, so a body that reaches onto a slope gets a shore of its own.
- Adding a body with a name you already used replaces it. `water.remove("pond")` takes it away, and `water.clear()`
  removes all of yours. Your bodies also go when your mod is turned off.

Where the game's own water and yours overlap, the game's answers first. Where two bodies overlap, the higher surface
wins.

## A current

```lua
water.add("river", { x = 150, z = -294, w = 80, d = 12, y = 9.5, current = { 2, 0 } })       -- 2 a second along +x
water.add("river", { x = 150, z = -294, w = 80, d = 12, y = 9.5, current = { dir = 90, speed = 2 } })
```

A current carries a swimmer along with the water: `{x, z}` in units a second, or a heading (`dir`, degrees: 0 is +z,
90 is +x) and a `speed`. The game has no currents of its own, so this is new. The push is applied before the game moves
the swimmer, so walls and rocks still stop them. It carries someone swimming near the surface (from 3 below it to
just above), not someone standing in the shallows. A current of 2 carries a floating swimmer 2 units a second, all
the way to the body's edge: past it there is no water, and the swimmer drops to the ground below.

## Its bed

The ground under a body is whatever ground is there, and a few of the player's effects and sounds in the water depend
on what that ground is made of. Over soil, a player held on the bottom kicks up a different pair of bubbles than on
the bed of the game's lakes. `bed = "lake"` makes the ground under the surface, inside the area, count as the game's
lake bed:

```lua
water.add("pond", { x = 150, z = -294, w = 40, d = 40, y = 9.5, bed = "lake" })
```

Then the bubbles on the bottom are the ones the game's lakes use. Anyone wading in the shallows makes the footsteps
and splashes of the lake bed instead of the ground's own. Ground that stands above the surface keeps its own, and so
do Agro and the colossi. Left out (or `bed = false`), the ground keeps what it is made of.

## Its surface

A body is only the water's shape and height; what the player sees is a model. The game draws its lakes with models
whose surfaces are marked as water, which puts them in its water-surface layer. A body can place such a model for
you, sized to its area:

```lua
water.add("pond", { x = 150, z = -294, w = 40, d = 40, y = 9.5,
    surface = { object = "POND_WATER", group = "pond" } })
```

`surface` names a layout object the way [placed.add](placed-objects.md) does (`object` with `group` for one of your
asset groups, or `stage` for one of the game's). The model must be **one unit across**, centred on its origin at
height 0: the body puts it at the area's centre and the surface's height and stretches it to the area (a circle's
width, a polygon's bounding box). It goes when the body goes.

<figure id="pond-surfaces" class="aom-panels" data-zoom="1280" markdown style="--ratio: 960 / 537">

-   **No surface**

    ![A rocky hollow in a green field, with Wander swimming upright in it and nothing to see around him.](../assets/media/docs/learn/pond-bare.webp)

    `surface` left out

-   **The tool's own water**

    ![The same hollow under a flat, see-through blue-green sheet.](../assets/media/docs/learn/pond-tool.webp)

    `surface = { object = "POND_WATER", group = "pond" }`

-   **The game's lake water**

    ![The same hollow under a dark grey, see-through sheet.](../assets/media/docs/learn/pond-lake.webp)

    `surface = { lake = true }`

<figcaption markdown>

One pond at one held moment. Wander swims in all three: the body is there with or without a surface, and only the
model it places differs. The lake water can reflect the scenery, but no reflection can be made out in this pond.

</figcaption>
</figure>

To make one:

```
python tools/make_arena_gltf.py pond.glb --water square        (or --water disc for a round pond)
python tools/import_gltf.py pond.glb --arena --name POND_WATER --template-group 213 --template-object LAKESIDE_WATER_SURF --out mods/my_mod/groups/pond --nico NICO.DAT
```

The first writes a flat square (or disc) with a ripple texture of its own and a material marked `water`; paint or
replace the texture in Blender as you like. The second imports it on the game's own lake surface, so the water
surface keeps the game's lake settings and draws in the lake's layer. List `"pond"` in `mod.json` `"groups"`. Any
arena model can mark a material as water too (the word `water`, or the custom property `aom_water`; see
[Arena pieces](../authoring-blender.md#arena-pieces)).

### The game's own lake water

The game's lakes are drawn with one water colour and two ripple layers on top of it, each scrolling its own way, and
the water colour also shows a wavy reflection and what lies under the surface. To give a body exactly that, with no
model of your own:

```lua
water.add("pond", { x = 150, z = -294, w = 40, d = 40, y = 9.5, surface = { lake = true } })
```

The body places the game's own lake surface, stretched over its area. The game keeps its lake textures loaded only
where it needs them, so the body keeps them loaded for as long as it exists, wherever the player is, and lets them go
when it is removed.

The game's lake surface is a large rectangle, so on a small body its ripples come out finer than in the game. For the
lake water at your own scale or in your own shape, make the model with the lake material and name it with `lake`:

```
python tools/make_arena_gltf.py pond.glb --water square --repeats 4 --grid 4 --style lake
python tools/import_gltf.py pond.glb --arena --name LAKE_POND --template-group 213 --template-object LAKESIDE_WATER_SURF --out mods/my_mod/groups/lakepond --nico NICO.DAT
```

```lua
water.add("pond", { x = 150, z = -294, w = 40, d = 40, y = 9.5,
    surface = { object = "LAKE_POND", group = "lakepond", lake = true } })
```

The model carries only the names of the game's textures, never the textures themselves; without `lake = true` it can
come out partly untextured where the game has not loaded them. The ripples repeat almost four times as often as the
water colour, so keep each triangle under about two repeats of its texture (`--grid` cuts the square into cells).

### Pelagia's and Avion's lakes

Pelagia's and Avion's lakes each draw one more ripple layer than the lake surface above, and Pelagia's has a water colour
and ripple mix of its own. To give a body one of those lakes' whole set of layers, import the model with that lake's
material and name the lake in `lake`:

```
python tools/make_arena_gltf.py pond.glb --water square --repeats 4 --grid 8 --style avion      (or --style pelagia)
python tools/import_gltf.py pond.glb --arena --name LAKE_AVION --template-group 213 --template-object LAKESIDE_WATER_SURF --out mods/my_mod/groups/lakeavion --nico NICO.DAT
```

```lua
water.add("pond", { x = 150, z = -294, w = 40, d = 40, y = 9.5,
    surface = { object = "LAKE_AVION", group = "lakeavion", lake = "avion" } })
```

The importer reads the lake's layers from your own copy of the game, so the model needs the game's data on the
machine that imports it and never carries any of it. These lakes' extra ripples are much finer than their water
colour (up to nine times), so cut the square finer (`--grid 8` for four repeats across). `lake = "pelagia"` or
`"avion"` always takes such a model: the game has no ready-made surface with those layers. Pelagia's water colour is
in the textures the game loads for Pelagia's part of the map, so while a `"pelagia"` body exists the game keeps that
part's textures loaded, and the colour draws wherever the body is.

### Your own ripples

Your own water can have the same layers with your own pictures: in Blender, mark the material `water` and add
`reflect` for the reflection, give it a second image in its Occlusion slot and the custom property
`aom_water_ripple` for a ripple layer, and `aom_water_scroll` to make the water colour drift (see
[Arena pieces](../authoring-blender.md#arena-pieces)). `make_arena_gltf.py --style ripple` writes an example.

The game's ripples also shimmer: their colours cycle through the picture's bands, so the crests seem to move. Add
the custom property `aom_water_palette_cycle` (true, or the frames each step lasts; the game's is 3) and your ripple
does the same. Your ripple picture is then read as a height map: its brightness is cut into 16 bands, each drawn in
the average colour of its pixels, and the bands take turns, in the first pass one band every few frames (the
property's) and in the second one band every frame the other way, as the game's two ripple passes do. A picture with
smooth light and dark swells works best.
`make_arena_gltf.py --style cycle` writes an example.

### Reflections

A reflecting surface (`lake = true`, the lake materials, or your own with `reflect`) shows the world around it upside
down: the game's own reflected sky, and the scenery that stands above the water within about 600 units, mirrored in
the body's surface. Scenery that dips below the surface reflects only its part above the water. Up to four bodies
near the camera reflect at once, each only within its own area. Near the game's own lakes, which have hand-made
reflections, a body shows theirs instead.

## Under the surface

When the camera goes under a body's surface, the view takes on an underwater look; it comes back when the camera
rises above it. By default that is the game's own look under Pelagia's lake. Give your own as
[ambient.set](fog-and-light.md) takes one, or `false` for none:

```lua
water.add("pond", { x = 150, z = -294, w = 40, d = 40, y = 9.5,
    underwater = { fog = { color = { 20, 40, 60 }, near = 2, far = 60 }, blend = 0.2 } })
water.add("puddle", { x = 0, z = 0, r = 3, y = 1, underwater = false })
```

The look follows the camera the frame is drawn from, a cutscene's included, and wins over ambient zones and
`ambient.set` while it holds. The blend defaults to 0.1 seconds. `ambient.get()` tells you which look is in force
(`layer` is `"water"` under a body) and where the camera is. While the look holds, the game treats the camera as
under water, as it does under its own lakes: its in-water sound plays, the echo comes on, the other sound effects are
muffled, and its underwater effects draw as they do there (`ambient.get().under_water` is `true`). A body with
`underwater = false` has none of this.

## Agro

Agro does not go into a body, as she does not go into the game's own lakes and ponds: the game stands walls only she
runs into along its water's edge, and each body gets the same walls along the line where its ground meets its
surface (inside its area), once someone is near and that ground is there. Ridden at the water she stops on the
shore; called with the whistle from the far side she goes round. The player, the ball, the camera and arrows pass
through these walls, as through the game's.

## Getting out

A swimmer leaves the water where the ground rises through the surface: they wade, then walk up the shore. At a sheer
wall they climb out as in the game's own water: jump while holding grab to catch the wall's top edge and hang, then
jump again pushing towards the wall to pull up. Swimming into a wall does nothing by itself. It works where the hands
can reach the edge from the water (a top 0.6 to 1.4 above the surface was tested) and where the wall's collision
carries a ledge the player can hang from, as it does for climbing anywhere else.

## What the player is doing

```lua
local s = water.state()
-- s.in_water, s.surface, s.depth (surface to the ground under it), s.intrusion (feet under the surface),
-- s.mode ("SWIM" floating, "SWIM_MOVE" swimming), s.body (your body's name, when it is one of yours)
```

`water.at(x, z)` gives the surface of a mod body there and its name. `water.list()` lists every body.

## In an arena

An arena can carry its water. The bodies are arena-local, like its pieces, and `arena.leave` removes them:

```lua
arena.enter {
    stages = { 1002 },
    pieces = { ... },
    water = { lake = { x = 0, z = 0, r = 60, y = -2 } },
}
```

## With the workbench

The workbench's **Placement** tab has a **Water body** item: a circle on the ground with its **Surface** height and a
**Current** heading and speed, and **Lake bed** (the body's `bed = "lake"`). **Preview the water** turns the circle
into water until you stop, so you can walk the player in. It is saved in `data/placement.json` under `water`:

```lua
local place = json.load("placement.json")
water.add("lake", { x = place.water.x, z = place.water.z, r = place.water.r, y = place.water.surface,
    current = place.water.current, bed = place.water.bed })
```

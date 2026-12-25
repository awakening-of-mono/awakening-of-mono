# A pool in the map

A pond dug into the world's own ground: the map piece's ground and collision reshaped around a hollow, mod water in
it, and a shore to walk out on. The example mod `beach_episode` digs one into the plain by the big tree on the low
mound north of the shrine, under the rope of [A rope to swing on](rope.md), with a ball of [A beach ball](ball.md)
floating in it: swing out on the rope, let go and drop into the water. This page builds it from three pieces: a tool
that digs the pond from your own game files, `terrain.replace`, and `water.add`.

<figure id="finished-pond" class="aom-shot" markdown style="--ratio: 1288 / 902; --pin1: 7.1% auto auto 44.0%; --key1: #ffe128; --pin2: 47.1% 80.4% auto auto; --key2: #ff40ff; --pin3: 47.1% auto auto 58.0%; --key3: #28c8ff; --pin4: 54.2% auto auto 81.0%; --key4: #ff9628; --pin5: 66.0% 1.4% auto auto; --key5: #ff3232; --pin6: 95.7% 33.0% auto auto; --key6: #3cdc5a">

![A dark oval pond in pale grassy ground. A rope hangs beside a big tree over the steep rocky bank on the left. A striped beach ball floats on the water, and a blue lounger stands by a red and white umbrella on the flat shore on the right.](../assets/media/docs/learn/finished-pond.webp)
<svg viewBox="0 0 1288 902" aria-hidden="true">
<g><path d="M605 64L327 167"/><circle cx="327" cy="167"/></g>
<g><path d="M219 425L399 470"/><circle cx="399" cy="470"/></g>
<g><path d="M786 425L683 538"/><circle cx="683" cy="538"/></g>
<g><path d="M1082 489L956 644"/><circle cx="956" cy="644"/></g>
<g><path d="M1224 595L1140 721"/><circle cx="1140" cy="721"/></g>
<g><path d="M824 863L985 824"/><circle cx="985" cy="824"/></g>
</svg>

- Rope
- Steep bank
- Ball
- Flat shore
- Umbrella
- Lounger

<figcaption markdown>

The finished pond of `beach_episode`: the rope hangs over the steep bank, and the shore on the other side is flat enough
to walk in and out.

</figcaption>
</figure>

!!! note "Early API"
    The `terrain`, `water` and `ball` calls are experimental: they may change in any release, and
    [API changes](../reference/api_changes.md) lists each break. They work only from
    `on_tick`, an observer or a hook.

## Digging the ground

The world's ground is a grid of map pieces, each 100 by 100 (see [A piece of the world's ground](terrain-chip.md)).
`tools/dig_chip_pond.py` reshapes one of them: it reads the piece's two detail models and the collision under it from
your own copy of the game, digs the pond in, and writes the dug models and collision. A mod never carries them: it
carries only the recipe, a few numbers in a file of its own, and its `make_mod.py` runs the tool on each player's own
game files.

```json
{"chip": [33, 29], "outline": [[-326.8, 36.3], [-326.79, 35.86], ...], "surface": -5.9,
 "pools": [[-323, 35.5, 2, 9.5, 2.8], [-328, 42.8, 1.25, 5, 1.7]],
 "beaches": [[-314, 35.2], [-318.6, 45.8]], "wall": [[-325.2, 28.4], [-326.9, 30], ...],
 "mud": {"colour": [0.36, 0.285, 0.205], "from": -0.2, "full": 2.6}}
```

```
python tools/dig_chip_pond.py data/pond.json OUT_DIR --name pond --nico NICO.DAT --plants data/plants.json
```

- `chip` is the map piece (`terrain.chip_at` gives the one under a place); `outline` the pond's outline, a polygon of
  any shape in the world's frame, its corners in order round it. The example's has 126, close enough together to look
  round; the water takes up to 256.
- `pools` make the bed: each is a place (X, Z), the radius within which it is at its full depth, the radius where it
  has risen to the shallows, and that depth under the water's surface `surface`. The example's deep pool is where the
  rope drops you, the other is in the pond's arm.
- From the outline down to the bed the bank is a slope of `grade` (a gradient: 0.7, the default, is 35 degrees).
  Within about 6 of a place in `beaches` it is only `beach_grade` (0.34, 19 degrees) until the water is `wade` (1.3)
  deep: the ways to walk out. A ball rolls up both.
- `wall` is a line along the side that should stay steep: the outline's edges beside it drop to the bed at once. The
  example's runs along the foot of the mound's step, so the step goes on down into the water.
- `refine` and `refine_far` (1.0 and 2.0) are how finely the ground is cut, `carry` (2.0) how far over the ground things
  move with it.
- A plain oval needs none of that: `centre` and `axes` in place of `outline`, with `deep`, `shore`, `bank` and
  `beach`, all told at the top of the tool.
- The ground is cut finer inside the outline (edges at most `refine` long, `refine_far` in the middle-distance
  model), so the hollow is smooth, not blocky. Grass and other things up to `carry` over the ground sink with it;
  branches overhead stay.
- `mud` darkens the bed with depth, as if mud lay on it: the ground's own colour at `from` under the water's surface
  (negative: over it, up the bank) turns smoothly into `colour` at `full` under it. `colour` is the share of the
  ground's red, green and blue that is left, 0 to 1. The ground at the outline must stand over `from`, so the mud ends
  before the untouched ground begins. Leave `mud` out for a bed in the ground's own colour.
- The dug models keep the piece's own textures, so the pond reads as part of the land. The collision keeps the game's
  surface kinds and ledges; walls stay as they are.
- Nothing outside the outline moves. The tool checks it and fails otherwise: every triangle of both models outside the
  outline's box is the game's, and the collision's height there is the game's on a 0.5 grid.

Plants can stand in the pond and round it: `--plants data/plants.json` puts some of the game's own seaweed, lake leaves
and ferns into the dug models, taken from map pieces of your own copy. The recipe says which piece and surface each kind
comes from, and where each plant stands, its turn and its size. They are drawn as the ground is, and nothing collides
with them. `tools/chip_plants.py` tells the recipe at its top.

Choose the place from the map, not by eye: `terrain.ground(x, z)` gives the height under a place and what answers it,
and `tools/read_game_assets.py read --kind terrain` reads a map piece's ground and collision for Blender. The example's
pond lies where a player letting go of the rope at the far end of its swing falls, its west side the steep bank under
the rope and along the mound, its beaches rising to the plain on the east and north-east.

The example's `make_mod.py` builds one asset group, `pond`, from the tool's output: three layout objects, two whose
models are the dug piece's two detail models (`nmo/episode_pond_l0.nmo`, `nmo/episode_pond_l1.nmo`) and one,
`EPISODE_POND`, whose collision is the dug ground.

## Putting it in the map

```lua
terrain.replace { x = 33, z = 29, group = "pond", model = "nmo/episode_pond_l0.nmo", collision = "EPISODE_POND",
    layers = { 0 } }
terrain.replace { x = 33, z = 29, group = "pond", model = "nmo/episode_pond_l1.nmo", layers = { 1 } }
```

From the next time the game streams the piece in, it draws the dug models in place of its own, and while the near
model is in, the dug collision stands in for the game's ground under the piece. Call it once, as soon as play begins;
it lasts until the mod unloads, and then until the piece next streams out. `terrain.chips()` says when the collision
stands.

The dug models draw the area's textures by name, which only a map piece can. Keep them off any object of the mod's:
the collision's object needs a model of its own (the example's is a small floor the host never draws).

## The water

```lua
water.add("pond", { points = outline, y = -5.9, bed = "lake",
    surface = { object = "EPISODE_WATER", group = "water", lake = "avion" } })
```

`outline` is the recipe's own: the example keeps the recipe in its `data/` folder and reads it with
`json.load("pond.json").outline`, so the water and the hole always match. Where the dug ground stands above the
surface, the water is not there: the shore and the bank end it. The surface is a model one unit across that the body
stretches over the outline's box, cut to the outline's own shape so no water shows on low ground beside the pond, drawn
with Avion's lake material: the game's water colour, its scrolling ripples, a fourth finer ripple layer and the reflection, at the scale
the game draws its lakes (the water colour repeats about every 15). The example's `make_mod.py` makes it:

```
python tools/make_arena_gltf.py water.glb --water outline --outline data/pond.json --repeats 1.4 --style avion
python tools/import_gltf.py water.glb --arena --name EPISODE_WATER --template-group 213 --template-object LAKESIDE_WATER_SURF --out groups/water --nico NICO.DAT
```

For an oval pond `--water disc` does the same with no outline. Pick `--repeats` for your pond's size: about its width over 15. `surface = {lake = true}` alone stretches the game's
own large lake surface over the pond instead, and on a pond this small its texture comes out twenty times too fine,
a flat grey. `bed = "lake"` gives its floor the game's lake-bed material, so the splashes, bubbles and
wading sounds are the lakes' own. A falling player meets it as he meets a lake: the game's own entry and swim. Add the
water and the ball once the dug collision stands (`terrain.chips()`), so there is a bed under them. See
[Water](water.md).

## Things to know

- One map piece is one replacement: a pond across two pieces is two recipes and two pairs of `terrain.replace`.
- A fall into water does the player no harm, even from higher than a fall onto the ground kills him from: the game
  takes him straight into a swim.
- Agro stays out of the water by herself: the game keeps her out of its own lakes and ponds with invisible walls
  only she runs into, along the water's edge, and every body you add gets the same walls along the line where its
  ground meets its surface, once that ground is there. Ridden or called with the whistle, she stops at the shore or
  goes round; the player, the ball and the camera pass through them.
- `terrain.chips()` lists only your own mod's pieces; `terrain.ground` names the piece that answers under a place.

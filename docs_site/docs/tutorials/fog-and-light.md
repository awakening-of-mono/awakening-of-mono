# Fog and light

Every area of the world has its own **look**: a fog colour and distance, an ambient light, and three distant lights
(the sun and two fills). When the camera crosses into another area the game eases the fog to that area's over two
seconds and switches the light. Inside an area, **fog volumes** placed in the stages thicken or tint the fog further
as the camera passes through them: the dark grey-green haze in Avion's canyon comes from them, far darker than the
canyon's own record ([a picture of both](../game/fog-and-light.md#fog-pair)).

The `ambient` table lets a mod set its own look, reuse any area's, and tie a look to a place on the ground (an
**ambient zone**) that blends in when the player walks in and back out when they leave.

!!! note "Early API"
    The `ambient` calls are experimental: they may change in any release, and
    [API changes](../reference/api_changes.md) lists each break.

## A look of your own

```lua
ambient.set {
    fog = { color = { 200, 60, 40 }, near = 20, far = 300 },
    light = { ambient = { 0.2, 0.2, 0.5 }, sun = { 2, 0.5, 0.5 }, sun_dir = { 90, 45 } },
    blend = 2,   -- seconds
}
```

- `fog`: `color` ({r, g, b}, 0 to 255, also the colour behind the sky dome), `near` (where it starts) and `far`
  (where it is thickest), in world units. `near_rate` and `far_rate` (0 to 255) are how clear the air stays at
  those distances: 255 clear, lower thicker. The plain by the shrine is 200 and 85, Avion's fight 255 and 32.
  `offset` is the game's fog offset. Leave any of them out to keep the area's.
- `light`: `ambient` ({r, g, b}, the light every surface gets), `sun` and `sun_dir` (the first distant light's
  colour and its {heading, pitch} in degrees), or `lights` for all three distant lights (`{ color =, dir =, on = }`
  each). 1 is full; the game's sun is 1.5. On a colossus, the player and other objects the game shades this light by
  the ground they stand on: where the map marks the ground as shaded, the distant lights do not reach them and the
  ambient is the map's own, so a new `light` changes nothing there. About half of the map's squares are shaded
  throughout.
- `blend`: seconds to blend to it (default 1; 0 cuts).

Anything you leave out stays the game's, and follows the area as the player moves: a look with only a fog colour
keeps each area's own distances and light.

`ambient.reset(seconds)` blends back to the game's look. The look also goes when your mod is turned off.

## An area's look, somewhere else

```lua
ambient.use("avion", 1)          -- the haze of Avion's fight, blended in over a second
ambient.set { use = "H4", fog = { color = { 255, 200, 160 } } }  -- Avion's square's record, with a warmer fog
```

<figure id="three-looks" class="aom-panels" data-zoom="1429" markdown style="--ratio: 960 / 720; --columns: 3">

-   **Its own look**

    ![The cliff the shrine stands on, its bridge and the plain, in bright pale haze.](../assets/media/docs/learn/look-own.webp)

-   **`ambient.use("avion")`**

    ![The same view in a dark grey-green haze.](../assets/media/docs/learn/look-avion.webp)

-   **The red look**

    ![The same view in red fog and light, the clouds of the sky tinted red.](../assets/media/docs/learn/look-red.webp)

<figcaption markdown>

The land east of the shrine at one held moment: with its own look, with the look of Avion's fight, and with the red look
from [A look of your own](#a-look-of-your-own). Only the fog and the light change.

</figcaption>
</figure>

`use` takes two kinds of name:

- A **colossus's name** (`"valus"`, `"quadratus"`, ... `"malus"`): the look the game draws at that colossus's fight,
  its fog volumes included, as measured at the place the game puts you back for that fight. An arena's haze comes
  from its fog volumes, not its square, so this is the name to use for "the fog at Avion's fight".
- An area's **record**, its fog and light before any fog volume: a square of the world map (`"A0"` to `"J9"`;
  Avion's canyon is `"H4"`), an area number 0 to 99, `"shrine"` (its square, F4), or `"here"` for the area the
  camera is in now. Most areas share one record (84 of 100 hold the plain's fog, and all 100 the same light); the
  ones that differ are the dark arenas of Gaius (`"E2"`) and Basaran (`"D3"`), Pelagia's lake, Avion's canyon,
  Kuromori's valley and the bright south.

The light is the same at every colossus's fight and in every record; only the fog differs.

To take a look as the game draws it, fog volumes included, stand there and capture it:

```lua
local haze = ambient.capture()   -- in Avion's canyon
json.save("canyon_look.json", haze)
-- later, anywhere
ambient.set(json.load("canyon_look.json"))
```

`ambient.sets()` lists every area's record, and `ambient.get()` the look in force now:

```lua
local now = ambient.get()
log.info(string.format("%s, %s's look: fog %d,%d,%d from %.0f to %.0f", now.square, now.layer,
    now.fog.color[1], now.fog.color[2], now.fog.color[3], now.fog.near, now.fog.far))
```

## Ambient zones

A zone is a circle (`r`) or a box (`w` by `d`) on the ground, in world x and z, with a look:

```lua
ambient.zone("lake", { x = 110, z = -230, r = 45, use = "avion", blend = 2 })
ambient.zone("lake", nil)        -- removes it
```

While the player stands in it, its look is in force over anything `ambient.set` asked for; leaving blends back over
the same `blend`. Where zones overlap the smallest wins, so a small zone inside a large one works as a room inside a
valley.

The colossus workbench sets one for you: its **Placement** tab has an **Ambient zone** item, a circle with a
**Look** (a colossus's fight, the shrine's square, or any square) and a **Blend**. **Take the look from here** captures the
look drawn where you stand instead (walk into Avion's canyon first for its haze). **Preview the look** blends to it where
you stand. It is saved in `data/placement.json` as `ambient_zone`, ready for `ambient.zone`:

```lua
local place = json.load("placement.json") or {}
if place.ambient_zone then ambient.zone("arena", place.ambient_zone) end
```

A starter mod (`tools/new_colossus.py`) has that line commented out in its `main.lua`, with the look of Avion's fight over its
arena.

## In an arena and a cutscene

`arena.enter` takes an `ambient` field, a look or a set's name, in force while the arena stands; `arena.leave` resets
it. A cutscene step can change the look as the shot changes:

```lua
cutscene.play {
    { ambient = "avion", blend = 0 },     -- cut to the look of Avion's fight
    { camera = { keys = keys } },
    { ambient = false, blend = 2 },       -- back to the game's over two seconds
}
```

The look a cutscene sets stays after it ends, until a step or `ambient.reset` changes it.

## How the game does it

The game keeps one record per area: its fog and its light. When the camera crosses into an area, the game writes the
record's fog as the fog's target and eases the drawn fog to it over 120 frames, and sets the light at once. Inside an
area, the game's **fog volumes** (spheres and boxes placed in a stage, such as a cave mouth or a misty valley floor)
shape the fog further as the camera passes through them. A mod's look is written into the same target the game eases
to, with the blend as the ease's length, and its light goes through the game's own light set-up, stepped over the
blend. [How the game works: fog and light](../game/fog-and-light.md) has the detail.

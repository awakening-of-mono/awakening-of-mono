# A place to lie down

A spot where the player lies down and rests, on something of the mod's own: the example mod `beach_episode` puts a
beach lounger on its pond's east shore, its foot end toward the water ([A pool in the map](pool.md#finished-pond)). Standing beside it, the action
button lays him down on it; a push of the stick or any button gets him up. Two pieces: a model placed in the world
with `placed.add`, and a rest spot declared with `player.rest_spot`.

!!! note "Core and experimental calls"
    The `player` calls are experimental and may change in any release ([API changes](../reference/api_changes.md)
    lists each break); `placed.add` and `placed.ground` are core and stay as they are.

## The lounger as a model

`tools/make_lounger_gltf.py` writes a lounger as a glTF model:

```
python tools/make_lounger_gltf.py import/lounger.glb --size 1.9,0.66 --seat 0.34 --back 0.7,65 --yaw 270
```

It is made about the ground under its middle: a wooden frame on four legs, a cushioned seat `--seat` high and a
backrest at its head end, `--back` long up its slope at that angle. `--yaw` turns it about the vertical (0: its foot
end faces +z, 90: +x, 270: -x, the example's, toward its pond), so the model can be placed as it is. The frame, seat and backrest are drawn only; one box the
seat's height over the whole lounger is its collision (no ledge on its edges), so the player cannot walk through it
and the backrest never pushes him while he rests. The tool prints the rest point: on the seat's top, in front of the
backrest, and the way it faces.

Import it as one placeable object with `tools/import_gltf.py --arena` (the example's `make_mod.py` does it), and name
its group in `mod.json`.

## Placing it

```lua
local y = placed.ground(-311.0, 32.5, 40)
placed.add { object = "EPISODE_LOUNGER", group = "lounger", x = -311.0, y = y, z = 32.5 }
```

Call it once: the game places it with the area round it each time that area streams in, until the mod unloads. Put it
on flat ground: `placed.ground(x, z)` gives the height under a place once the ground there is in (the example waits
for an answer, then places it on the plain east of its pond). See [Objects placed in the world](placed-objects.md).

### A beach umbrella beside it

`tools/make_umbrella_gltf.py` writes a beach umbrella the same way: a pole planted in the sand and a striped canopy
that leans to one side.

```
python tools/make_umbrella_gltf.py import/umbrella.glb --height 2.2 --radius 1.1 --tilt 18 --toward 0
```

`--toward` is the heading the canopy leans to (0: +z, 90: +x). The example's leans north (`--toward 0`); it plants
the pole just north of the lounger's head end, out of the way of the side the player walks up to, and places it as
made, so the canopy leans north, away from the lounger (`rot = { 0, 180, 0 }` would turn it half round, over the
seat):

```lua
placed.add { object = "EPISODE_UMBRELLA", group = "umbrella", x = -310.3, y = placed.ground(-310.3, 33.5, 40), z = 33.5,
    rot = { 0, 0, 0 } }
```

Only the pole collides (its material is `wood_noledge_pole`: the player bumps into it and cannot hang from its top);
the canopy is drawn only (`wood_nocollide_canopy_red`, `_white`), so it never stops a jump or the camera.

## The rest spot

```lua
player.rest_spot("lounger", { x = -310.616, y = y + 0.34, z = 32.5, yaw = 270 })
```

`x, y, z` is where the player's root goes: the rest point the tool printed, moved to where the model stands (`y` the
seat's top). `yaw` is the way his body faces while he rests, toward his feet; he gets up facing it. `reach` (default
1.5) is how near his root must stand to the spot.

What the game does with it:

- Standing within reach in the normal standing mode, the action button puts him on the spot and he rests in the
  game's own sleep, the one he takes at a shrine: its motion and its control mode (`player.get().mode` reads `SLEEP`,
  `player.get().motion` reads `player_A_sleep`). Within reach the press is the rest's: he does not raise his sword.
- A push of the stick or any button wakes him, as the game's sleep does: he gets up facing the spot's way, standing on
  the seat, and walks on.
- Running, swimming, climbing, riding, or with a colossus in the world, the button does what it always does; away from
  every spot too.
- `player.resting()` gives the spot he rests on, `"lying"` or `"getting_up"`, and the mod that declared it.

```lua
mod.on_tick(function()
    local name, phase = player.resting()
    if name == "lounger" and phase == "lying" then
        -- he rests on it now
    end
end)
```

`player.rest_spot("lounger", nil)` takes the spot away; the spots go when the mod is turned off.

## Things to know

- The rest is the game's sleep pose: he sits on the seat, legs along it toward its foot end, head bowed. The
  lounger's backrest is drawn behind him.
- The seat is low enough to step onto: a player walking into the lounger steps up and over it, never through it.
- As he lies down the game's camera is reset, as the game resets it when it lays him down at a shrine after a load,
  to a view in front of him, and held there while he rests: still within a few frames, wherever it stood before. A
  move of the camera stick lets it go. There is no on-screen prompt: the game shows none for its own interactions.
- Away from the game's save points the sleep's animation is not loaded on its own; while a mod declares a rest spot,
  the game holds it, so the first rest anywhere lies on the seat at once.

# A piece of the world's ground

The open world's ground is a grid of 60 x 60 **chips**, each a square 100 units across. The game loads the chips
around the camera as the player moves and lets the far ones go, in two detail levels: a fine one for the chips
nearest the camera and a lighter one for a ring further out. Past that ring the distant land is drawn from
separate far-off pieces.

A mod can put its own model in a chip's place. The game then streams that model in and out exactly as it streams
its own, and the mod's collision stands in for the game's ground under the chip while the chip is near.

`terrain_pit` (`mods_examples/terrain_pit` in the repository) turns chip 31,28, a flat field north-east of the
shrine's bridge, into a stone floor with a pit in the middle.

<figure id="chip-pair" class="aom-panels" markdown style="--ratio: 960 / 596">

-   **The game's field**

    ![Open grass from above, one square of it outlined.](../assets/media/docs/learn/chip-field.webp)
    <svg viewBox="0 0 960 596" aria-hidden="true"><polygon points="513,84 71,225 362,567 889,299"/></svg>

-   **The mod's chip**

    ![The same place with a flat grey square floor where the outlined grass was, and a square pit in its middle.](../assets/media/docs/learn/chip-pit.webp)

<figcaption markdown>

Chip 31,28 from above: the game's own ground, its square outlined, and `terrain_pit`'s floor and pit in its place. The
floor is flat at height 0 and the field there lies 2 to 4 units lower, so the floor's edge stands above it.

</figcaption>
</figure>

!!! note "Early API"
    The `terrain` calls are experimental: they may change in any release, and
    [API changes](../reference/api_changes.md) lists each break.

## Finding the chip

Chip `x` counts from X = 3000 down, chip `z` from Z = 3000 down, 100 units a chip: chip (x, z) covers X from
3000 - 100 (x + 1) to 3000 - 100 x, and Z the same with z. In game, `terrain.chip_at(x, z)` names the chip under a
place, with its square:

```lua
local px, py, pz = colossus.player()
local cx, cz, square = terrain.chip_at(px, pz)
log.info(string.format("chip %d,%d: X %.0f..%.0f, Z %.0f..%.0f", cx, cz, square[1], square[2], square[3], square[4]))
```

In Blender, the add-on's **Import from game**, kind **Map chips**, brings in a chip from your own copy of the game:
its fine model, its lighter model (hidden), its textures, and the game's collision pieces under it, all in world
positions. It is there to model against and is never exported: an export that holds any of it is refused.

## Making the model

Model the new ground in world positions over the chip's square, as the imported chip sits, and export it as glTF.
Then import it as one layout object:

```
python tools/import_gltf.py my_ground.glb --arena --name MY_GROUND --nico NICO.DAT --out mods/my_mod/groups/ground
```

`--nico` names the `NICO.DAT` of your own copy of the game. The importer takes one of the game's plain stage objects
from it (`BOSS_STATUE1`) as the pattern for the group's small records (`defs/`) and fills in your model, collision and
texture. Those records begin as a copy of the game's, which is why the repository holds no built group: whoever wants
the mod builds it from their own copy.

The same model is the chip's picture and, through the layout object, its collision. Materials work as for an arena
piece: a kind such as `stone` or `grass`, `climb` for a wall the player can grip, `nocollide` for a part that only
draws, `nodraw` for a part that only collides.

`terrain_pit`'s floor is made by a script, with no modelling program. Its folder has everything but the group, which
these two commands, run in the repository's folder, build:

```
python tools/make_arena_gltf.py pit.glb --chip 31,28 --floor 0 --pit 6
python tools/import_gltf.py pit.glb --arena --name TERRAIN_PIT --nico NICO.DAT --out mods_examples/terrain_pit/groups/pit
```

The import ends with `IMPORT_VERDICT: PASS`. Then copy `mods_examples/terrain_pit` into the game's `mods` folder.

To change the game's own ground rather than replace it, dig into it: `tools/dig_chip_pond.py` reshapes a chip's own
two models and collision round a pond, keeping its textures, from each player's own copy of the game, and
`beach_episode` serves the result with a model for each level (see [A pool in the map](pool.md)).

## Replacing the chip

```lua
--8<-- "mods_examples/terrain_pit/main.lua"
```

- `x`, `z`: the chip.
- `group`: the asset group holding the model (`mod.json` `"groups"`), or `"other_mod/name"`.
- `model`: the model's path in the group; the group's first model when left out.
- `collision`: the layout object whose collision stands while the chip is near. Without it the game's ground stays.
- `layers`: `{0}` for the fine level only, `{1}` for the lighter one only; both when left out. One model serves
  every level it is given; the distant land past the lighter ring stays the game's.

The game takes the new model the next time it streams the chip in, so replace the chip before the player gets near
it. Until then the game's own model and ground stay. `terrain.restore(x, z)` (or `terrain.restore()` for all of the
mod's chips) gives the chip back, and so does the mod being turned off: your model and its collision stand until the
player has gone far enough for the chip to stream out, and the game's come back the next time it streams in. A mod
reloaded beside its chip takes it back as it stands.

## A chip where there was none

Many cells of the grid hold nothing: open sea and the land's far edges. `terrain.replace` works on those too, and
adds ground where the game had none. Nothing of the game's collides there, so the mod's collision is all that holds
the player up; the chip appears only when the player is near it, not from far away. The grid ends at X and Z of
+-3000: past that there is no cell to fill, but a set can stand there (below).

## A whole arena set in the world

An arena larger than one chip goes down in one call. `terrain.place` takes one layout object (its model and its
collision, made about its own origin) and a world place, works out every chip its model covers, and stands it in the
world while any of those chips is within the game's streaming reach (as far as the lighter detail level goes); when
the last of them falls out of reach the set goes too, and it comes back with them.

```
python tools/make_arena_gltf.py field.glb --set 200,200 --plinth 60,0.4 --cell 10
python tools/import_gltf.py field.glb --arena --name MY_FIELD --nico NICO.DAT --out mods/my_mod/groups/field
```

```lua
local chips = terrain.place { name = "field", group = "field", object = "MY_FIELD", x = -100, y = 1, z = 100 }
-- chips = {30, 28, 31, 29}: chips 30..31 by 28..29
```

- `name`: the set's name; placing the same name again moves it, `terrain.remove(name)` takes it away.
- `x`, `y`, `z`, `yaw`: where the model's origin goes and its turn in degrees (0 faces +z).
- `mode`: `"replace"` (the default) keeps the game's chips under it empty and takes out the game's ground there,
  so only the set is drawn and collides; `"add"` leaves the game's chips and ground and stands the set on them.
- `chips`: `{x0, z0, x1, z1}` to name the chips it covers yourself; by default the chips under its model.
- The workbench's Placement tab has **World arena sets**: set one where you aim, move and turn it, preview it,
  and save it in `data/placement.json` under `terrain`; the mod then calls `terrain.place(t)` for each `t` in
  `place.terrain`.

In `"replace"` mode a set appears from the next time one of its chips streams in, as a replaced chip does, so place
it before the player gets near; an `"add"` set appears at once. "Replace" takes out whole chips: let the set fill the chips it covers, or the player sees and falls
through the gap. Two sets may not share a chip.

A set wholly past the grid (X or Z beyond +-3000) has no chip to stream with; it stands while the camera is within
400 of it.

`terrain.ground(x, z)` answers the height under a place and what it is: `"set field"`, `"chip 31,28"` or `"game"`.

## Watching it

`terrain.chips()` tells what the game has done with each replaced chip, and `terrain.sets()` with each set:

```lua
for _, c in ipairs(terrain.chips()) do
    log.info(string.format("chip %d,%d %s: loaded %d times, collision %s", c.x, c.z, c.state, c.loads[1],
        tostring(c.collision)))
end
```

`terrain.watch(true)` writes every chip the game loads and lets go to the log, with its triangles, bounds and
textures.

## Limits

- One mod per chip.
- The game's ground under the chip is taken out by where each of its triangles' centre lies, so a ground triangle
  that straddles the chip's edge stays or goes whole. Model a little past the edges so the seams meet.
- A replaced chip's square is all it covers: a model that reaches far past it may pop in and out with the chip.
  Use `terrain.place` for anything larger.
- The distant land past the lighter ring is the game's own picture of that place.

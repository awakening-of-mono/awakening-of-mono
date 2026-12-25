# Objects placed in the world

Besides its ground, each area of the open world places objects of its own as the game streams the area in: the
shrine's statues and arches, the save altars, the waves on the shore, the far-off outlines of distant land, and the
ruins in some colossi's arenas. A mod can list them, take one away, put it somewhere else, or add one of its own,
with its collision.

<figure id="placed-objects" class="aom-panels" data-zoom="1280" markdown style="--ratio: 960 / 538">

-   **With its placed objects**

    ![A grassy ruin under a cloudy sky. In front of large overgrown buildings stand a tall broken column, a low stone beam on two feet and a thick ribbed wall.](../assets/media/docs/learn/placed-shown.webp)

-   **With them hidden**

    ![The same view without the column, the beam and the wall. The grass, the edge of the canal and the large buildings behind are still there.](../assets/media/docs/learn/placed-hidden.webp)

<figcaption markdown>

Cenobia's ruins, before and after `placed.hide` on every object that stands on the ground: the column, the beam and the
wall are gone. The large buildings behind stay, because they belong to the ground.

</figcaption>
</figure>

Trees and most ruins in the open world are not placed objects: they are part of the ground's chips, which a mod
changes with `terrain.replace` (see [A piece of the world's ground](terrain-chip.md)).

!!! note "Core and experimental calls"
    The `placed` calls are core and stay as they are, except `placed.stage_at`, `placed.destruct` and
    `placed.breaks_by`: those are experimental and may change in any release
    ([API changes](../reference/api_changes.md) lists each break). They work only from
    `on_tick`, an observer or a hook.

## Finding an object

`placed.near(x, z, radius)` lists what stands near a place, each with an `id` such as
`F4_SUB_COMMON_LAYOUT_INNER_COMMON#25`: the stage that placed it and its row there.

```lua
local px, py, pz = colossus.player()
for _, o in ipairs(placed.near(px, pz, 30)) do
    log.info(string.format("%s %s (%s %s) at %.1f, %.1f, %.1f", o.id, o.object, o.def, o.part, o.x, o.y, o.z))
end
```

From your own copy of the game, the asset reader lists an area's objects without starting it, with the same stage
and row, place, model and collision:

```
python tools/read_game_assets.py list --kind placed --area F4 --nico NICO.DAT
python tools/read_game_assets.py list --kind placed --near -300,-300,60 --nico NICO.DAT
```

Areas are named by their square on [the map](../game/stages.md#world-grid): a letter for the column and a digit for the row; the shrine is F4.

## Taking one away and putting it elsewhere

```lua
local statue = "F4_SUB_COMMON_LAYOUT_INNER_COMMON#25"
placed.hide(statue)                                   -- gone, with its collision
placed.move(statue, { x = -300, y = 9.62, z = -306 }) -- or standing in the middle of the hall
placed.restore(statue)                                -- back as the game has it
```

A hidden or moved object stays so each time its area streams in again, until the mod restores it or unloads.

## Adding one

`placed.add` places an object the way the game places its own: a layout object (a model with its collision), a save
altar or a breakable ruin, a script animation or a script character. Name one of the game's (its stage must be
loaded, or give `stage`, the stage's number, to have it loaded) or one in your mod's asset group (`group`):

```lua
local id = placed.add { object = "MINO_A_STATUE", x = -300, y = 9.62, z = -312.75, rot = { 0, -90, 0 } }
local altar = placed.add { object = "CHECK_NML", x = -300, y = 9, z = -328 }   -- a save altar's stone
local girl = placed.add { object = "GIRL_A", x = -300, y = 9, z = -320 }      -- the shrine's girl, in the shrine
```

Your own model goes the same way: import it with `tools/import_gltf.py --arena --name MY_STEPS --out
groups/steps`, list `"steps"` in your mod.json `groups`, and add it with `{ object = "MY_STEPS", group = "steps", ... }`.
Its collision stands with it.

It stands while its area is streamed in and comes back when the player returns. `placed.added()` tells whether it
stands now and how often it was placed and taken away.

To check what blocks the way, `placed.ray(x0, y0, z0, x1, y1, z1)` gives the first point of collision on a segment,
and `placed.ground(x, z, top)` the height of the first collision below `top`.

## Placing them with the workbench

The workbench's Placement tab has a **World objects** list: pick one of the game's objects where you aim and hide it,
move it or (a breakable) break it, or add an object where you aim. **Save** writes the list into your mod's
`data/placement.json` under `objects`; your mod makes the changes with `placed.apply`:

```lua
local place = json.load("placement.json") or {}
local applied = false
mod.on_tick(function()
    if not applied then
        applied = true
        local ids, errors = placed.apply(place.objects or {})  -- ids[i]: what entry i changed or added
    end
end)
```

Each entry is one change: `{id = "...", hide = true}`, `{id = "...", x = .., y = .., z = .., rot = {..}}` (a move),
`{id = "...", broken = true}` (one of the game's breakables, shown broken), or placed.add's fields for an added
object (`broken = true` places an added breakable broken). See [The colossus workbench](../workbench.md).

## What it cannot do yet

- An object an area's script makes (`script` in `placed.near`: the shrine's reward items, for one) can be hidden but
  not moved: the script sets its place.
- An added object is its own row unless you pass `companions = true`, which also brings the rows the game builds
  onto it, such as the girl's head and hair. An altar never brings the save event its area places beside it, because
  that event is a separate row.
- The waves are defined in the ground pieces along the shrine's south edge, the shore under the long bridge, and
  those pieces are loaded only while the player is outside the shrine and near them. Add waves then, with
  `stage = placed.stage_at(x, z)` at their place: inside the hall it answers nil there.
- An added object streams with its whole area, not with the chip under it.

Reference: [placed](../reference/api/placed.md).

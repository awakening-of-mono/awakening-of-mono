# Breaking ruins

Some colossus arenas have ruins that break: in Cenobia's arena, its charge brings down towers, poles, walls and
arches; Celosia's area has dead trees, and the third Minotaur's hill has terraces and plates. Each one is a small
scene of its own: the standing piece, the pieces that fall, and a collision before and after. A mod can break the
game's ones, add more of them anywhere, and keep them broken in its saved progress.

!!! note "Core and experimental calls"
    The `placed` calls are core and stay as they are, except `placed.destruct`, `placed.breaks_by` and
    `placed.stage_at`: those are experimental and may change in any release
    ([API changes](../reference/api_changes.md) lists each break). They work only from
    `on_tick`, an observer or a hook.

## Finding them

The asset reader lists an area's objects; the breakable ruins are the `lws orient` rows of the arena's layout:

```
python tools/read_game_assets.py list --kind placed --area C2 --nico NICO.DAT
```

In the game, `placed.near` gives each with `breakable = true`:

```lua
for _, o in ipairs(placed.near(1515, -1500, 40)) do
    if o.breakable then
        log.info(o.id .. " " .. o.object .. " " .. o.def)
    end
end
```

## Breaking one of the game's

```lua
placed.destruct("C2_SUB_COMMON_LAYOUT#24")                     -- the wall's fall, as when Cenobia charges it (see below)
placed.destruct("C2_SUB_COMMON_LAYOUT#8", { instant = true })  -- the pole shown broken at once
```

`placed.destruct` sends the ruin the same blow Cenobia's charge does, so the game plays the fall and swaps the
standing collision for the rubble's. With `instant`, the ruin is shown broken straight away, as it is when a save
that broke it is loaded. It stays broken each time its area streams in again, until `placed.restore` or until the
mod unloads.

Some falls need a stage the colossus's fight loads: Cenobia's poles fall by motions only her fight loads. Outside
it, the game loads that stage for the mod first and the fall plays a moment later; `placed.destruct` says so in a
second value. The stage stays loaded until the mod calls `placed.restore()`. A pole takes two blows, as in her
fight: the first swings it and it stands again, the second brings it down; both are sent for you.

```lua
local ok, note = placed.destruct("C2_SUB_COMMON_LAYOUT#8")
if note then
    log.info(note)  -- its fall's motion is in stage 264: loading it, then the fall
end
```

Cenobia's tower is three objects at one place: the whole tower and its two halves (`RUINS_TOWER_C2`, `_L`, `_R`).
Break a half by its own id.

!!! warning "Known problem"
    Her wall (`#24`) breaks, but the arena's own ground has a copy of it, so the place where it stood stays
    blocked, in her fight too. Added ruins fall and clear their place as they should.

The story keeps its own record of the ruins Cenobia broke, and `placed.near` shows it as `story_flag` (read
only). A ruin a mod breaks does not touch it, nor do the ruins its fall brings down: while a mod has broken one of
an arena's ruins, the story's record of that arena's ruins is kept as it was, until `placed.restore()`. The mod
keeps its own record (see below).

## Adding one

`placed.add` takes a breakable's name as it takes a layout object's. Give the stage that holds it so it is loaded:
Cenobia's ruins are in stage 364, Celosia's dead trees in stage 365.

```lua
local wall = placed.add { object = "RUINS_WALL_C", stage = 364, x = -300, y = 9, z = -306.25 }
-- later
placed.destruct(wall)
```

<figure id="wall-breaks" class="aom-panels" data-zoom="1300" markdown style="--ratio: 960 / 793; --columns: 3">

-   **Standing**

    ![A tall mossy ruin wall with pillars on top, in an open field, Wander at the right for scale.](../assets/media/docs/learn/wall-standing.webp)

-   **Falling**

    ![The wall coming apart in the air in a cloud of dust.](../assets/media/docs/learn/wall-falling.webp)

-   **Rubble**

    ![A row of low stone blocks on the ground where the wall was.](../assets/media/docs/learn/wall-rubble.webp)

<figcaption markdown>

A `RUINS_WALL_C` that a mod added, before, during and after `placed.destruct`. The blocks left on the ground are its
rubble.

</figcaption>
</figure>

The names are the `def` column of the reader's list: `RUINS_WALL_C`, `RUINS_STAND_POLE_B`, `RUINS_TOWER_D`,
`RUINS_ARCH_A` and so on.

## Breaking by a colossus

A table brain's blows can break ruins: with `breaks = true`, each blow also sends the structure-breaking blow
from every node it lists, and what stands within `radius` of them breaks.

```lua
motions = {
    charge = { anim = "attack_a", blows = { at = { 0.4 }, nodes = { 12, 13 }, radius = 6, breaks = true } },
}
```

In the game the player's sword and arrows glance off them; nothing the player does breaks one. A mod can let the
sword or the arrows break one, with `breaks_by` when it adds it, or `placed.breaks_by` for one of the game's:

```lua
local id = placed.add { object = "RUINS_WALL_C", stage = 364, x = 1470, y = 30, z = -1500, breaks_by = { "sword" } }
placed.breaks_by("C2_SUB_COMMON_LAYOUT#8", { "sword", "arrow" })  -- one of Cenobia's poles
```

The first blow of the sword, or the first arrow (any of the player's: the bow's, the harpoon, the whistling or the
explosive arrow, out of the water), that meets it brings it down, as `placed.destruct` does; so does an explosive
arrow's burst that reaches it, where the arrow itself strikes nearby. The falling pieces can knock the player over.

## Keeping it broken

`placed.added()` tells whether an added breakable is broken (by `placed.destruct` or by a colossus's blow). Keep
that in the mod's saved state, and add it broken when a save is loaded:

```lua
local state = { broken = false }

mod.on_state_loaded(function()
    state = mod.load_state() or { broken = false }
    wall = placed.add { object = "RUINS_WALL_C", stage = 364, x = -300, y = 9, z = -306.25, broken = state.broken }
end)

mod.on_tick(function()
    for _, a in ipairs(placed.added()) do
        if a.id == wall and a.broken and not state.broken then
            state.broken = true
            mod.save_state(state)
        end
    end
end)
```

The state is written with the player's next save, beside it, never into the story.

Reference: [placed](../reference/api/placed.md).

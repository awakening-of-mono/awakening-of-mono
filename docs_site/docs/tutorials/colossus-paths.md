# A path to walk

When Valus is not after the player it walks: from one place in its valley to the next, turning as it goes, until
it sees the player. A mod colossus can do the same. Give it a **path**, a list of points in order, and it walks from
point to point while a mode of its brain says so; another mode takes it off the path to chase the player, and when
that mode hands back, it walks back to the path.

!!! note "Early API"
    The path calls and `colossus.brain` are experimental: they may change in any release, and
    [API changes](../reference/api_changes.md) lists each break.

## Make the path in the workbench

1. Open the workbench (developer mode) and its **Placement** tab. Pick your mod.
2. Under **Paths**, type a name (`patrol`) and press **New path**.
3. Turn the **Free camera** on, aim at the ground where the first point goes and press **Add a point where I aim**.
   Add the rest the same way. A point is added after the selected one, so you can put one between two others.
4. Pick a point in the list to move it (**Move it to where I aim**, or drag **x, z**) or delete it.
5. Choose how it is walked: **Round** (back to the first point and on), **Back and forth**, or **Once** (it stops at
   the last point).
6. **Save**. The path goes into your mod's `data/placement.json` under `paths`.

The path is drawn in the world: a post at each point (the first one taller), a line to the next with an arrowhead
showing the way it is walked.

## Walk it from a table brain

A mode names the path with `path`. While the mode runs, the colossus walks the path instead of turning toward the
player:

```lua
local BRAIN = {
    start = "patrol",
    motions = {
        walk = { anim = "walk", rate = 0.30, speed = 5.5, face = 25 },
        stride = { anim = "walk", rate = 0.38, speed = 7.0, face = 60 },
    },
    modes = {
        -- Walks the path while the player is away.
        patrol = {
            motion = "walk",
            path = "patrol",
            go = { { to = "chase", when = { { "LessDistanceToPlayerWorldXZ", 35 } } } },
        },
        -- Turns toward the player and strides after them; back to the path once they are far.
        chase = {
            motion = "stride",
            look = "player",
            go = { { to = "patrol", after = 1.0, when = { { "OverDistanceToPlayerWorldXZ", 60 } } } },
        },
    },
}
colossus.brain(h, BRAIN)
```

`tests/mods/path_probe` in the repository runs this brain on Dormin.

- `path = "patrol"` is the path you saved in the workbench. A brain can also carry its own paths in a `paths`
  table, or a mode can give the path as a table on the spot; a name is looked up in the brain's `paths` first.
- The walk's speed and turn rate are the mode's motion's `speed` and `face`: give the walk motion the speed its
  stride covers (`colossus.measure_motion` tells you) so the feet do not skate.
- `LessDistanceToPlayerWorldXZ` takes it off the path when the player comes close; `OverDistanceToPlayerWorldXZ`
  hands it back once the player is far.
- Back on the path it heads for the point it was walking to when it left. `resume = "nearest"` on the path makes it
  head for the nearest point instead.

A path as a table:

```lua
paths = {
    patrol = {
        points = { { 90, -250 }, { 130, -250 }, { 130, -210 }, { 90, -210 } }, -- {x, z} or {x, y, z}
        loop = true,      -- true: round; "pingpong": back and forth; false: once
        speed = 5.5,      -- world units a second (default: the motion's speed)
        turn = 25,        -- degrees a second (default: the motion's face)
        arrive = 5,       -- how near a point counts as reached
        resume = "next",  -- or "nearest"
    },
},
```

The colossus starts at the point nearest to it (`start = 1` starts at the first). It keeps to the ground; a point's
height is not used. The brain's `arena` still holds: a step that would leave the circle is not taken.

## Walk it from a Lua brain

A brain written in Lua hands the path to the host and plays the walk itself:

```lua
colossus.motion(h, "walk", { rate = 0.30 })
colossus.follow_path(h, "patrol", { speed = 5.5, turn = 25 })   -- a name in data/placement.json, or a path table
-- later
local name, target, reached, laps = colossus.path_state(h)
colossus.stop_path(h)                                           -- it stands where it is
```

`follow_path` moves the body every tick until `stop_path`; leaving the path to chase the player is your brain's
call: stop the path, move the colossus yourself, and call `follow_path` again to go back.

## How the game's own colossi do it

The colossi walk a graph of points and lines laid over their area, through the game's route system, and a leg
controller turns the body and drives the walk. A mod colossus has neither, so the host steers it the way the
colossi's walk looks: a turn toward the next point at the turn rate, eased in and out, and a walk ahead at the
stride's speed, slower while the point is off to one side.

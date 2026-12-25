# Creatures and Agro

The world's small creatures (lizards on the walls, hawks over the plains, gulls by the sea, fish in the lake, bats in
the caves, the turtle) are not placed one by one. Each area holds a table of **spots**. When the player comes near
a spot, the game makes its creatures there, and it unloads them again when he moves away. Each creature then runs
its own brain: a lizard runs from the player, a hawk circles its spot.

The `creatures` table lets a mod add its own spots, take creatures away and list what is out. The `agro` table reads
Agro, whistles for her and puts her somewhere.

!!! note "Early API"
    The `creatures` and `agro` calls are experimental: they may change in any release, and
    [API changes](../reference/api_changes.md) lists each break. They work only
    from `on_tick`, an observer or a hook.

## What is out now

```lua
for _, c in ipairs(creatures.list()) do
    log.info(string.format("%s at %.1f %.1f %.1f", c.name, c.x, c.y, c.z))
end
```

`creatures.list(x, z, r)` keeps only the ones within `r` of (`x`, `z`). Each entry has its `obj`, its `type` (a row of
the game's creature table), `kind`, `name`, position, the `area` and `point` of its spot, `spawn` when a mod's
spawn made it, `white_tail` (with its `flag` id), a lizard's `tail` object (where it is, `tail_x`, `tail_y`, `tail_z`, and
`tail_landed` once a cut tail lies on the ground), `model` when its spawn gave it another look, and `parked` for one its spot
has dropped that the game keeps loaded for a while (it may hand it to the next spot of the same number). Standing at the shrine at the start of a New Game, the list holds eight hawks and a lizard on the
ceiling.

`creatures.kinds()` is the game's creature table: 49 rows, each with its kind, a name, the stage that holds its model,
and whether it is `tracked` (the white-tailed lizards: the save remembers each one's tail).

## A creature of your own

```lua
local p = { colossus.player() }  -- x, y, z, ...
local id = creatures.spawn { kind = "lizard", x = p[1] + 6, y = p[2], z = p[3] + 6 }
local birds = creatures.spawn { kind = "bird", x = p[1] - 8, y = p[2] + 3, z = p[3] + 4, count = 3 }
```

A spawn is one more spot in the table of the area it stands in. The game makes the creatures when the player is in
range (`range`, about 80 to 200 by kind), runs them with their own brain, and unloads them like its own when he
leaves. `kind` is `lizard`, `bird`, `hawk`, `seagull`, `catfish`, `fish`, `bat` or `turtle`; or give `type`, a row of
`creatures.kinds()`. `count` is how many the spot keeps out, `radius` how far they wander, `height` how high the birds
keep.

- The spot must be in an area whose table is loaded: spawn near the player.
- `white_tail = true` spawns a white-tailed lizard. Its tail, eaten, raises the grip gauge as the game's do. The game
  keeps each of its own white-tails in the save; a mod's is the session's only: its tail grows back and it is there
  again after a reload, while the grip it gave stays in the save, so the player could eat it again.
- `persist = true` with `flag = n` (an id 0 to 63 of the area, the same every time your mod spawns it) keeps it the
  game's way: the save remembers its tail like the game's own, and it grows back with theirs, a day after the last
  tail was eaten. The save keeps that id's bit even after your mod is gone; no game lizard uses it.
- A lizard row loads one look at a time: a white-tail whose tail was eaten is not made while one of the same row with
  its tail is out. Give white-tails that may be out together different rows (`type`, the tracked rows of
  `creatures.kinds()`).
- `creatures.despawn(id)` removes your spawn; its creatures are unloaded the next frame.
- Not while co-op is on: co-op adds its own lizards to the same tables.

## Taking one away

```lua
local c = creatures.list(x, z, 20)[1]
if c then creatures.remove(c.obj) end
```

The creature's spot keeps one fewer out, so it does not come back while your mod runs. `creatures.restore()` gives
back everything your mod took away and removes your spawns; both also happen when your mod is turned off.

## A lizard's tail

```lua
creatures.cut_tail(c.obj)   -- as an arrow on the tail: the lizard falls, the tail drops
-- some ticks later, once the tail has landed:
creatures.eat_tail(c.obj)   -- the player eats it: the game's own reward
```

`creatures.eat_tail` runs the game's reward for the tail the way the eating motion ends, without the pick-up and the
motion. It refuses until the cut tail has landed. The player picks one up himself standing on the landed tail
(`tail_x`, `tail_y`, `tail_z` in `creatures.list`) and pressing Circle: he eats it and the game's reward follows.

## A creature with another look

One spawn can wear another look while it keeps its own brain:

```lua
creatures.spawn { kind = "lizard", x = x, y = y, z = z, model = { type = 46 } }               -- another row's
creatures.spawn { kind = "lizard", x = x, y = y, z = z, model = { group = "my_lizard", object = "MY_LIZARD" } }
```

`model = { type = n }` takes the body of row `n` of `creatures.kinds()`; `model = { stage = n | group = "name",
object = "NAME" }` takes a GameObject of a stage or of one of your asset groups. The body's skeleton, model and shadow
come from it; the brain is the row's, and it finds its bones by the row's names, so a skeleton of another shape may
leave it stiff. A lizard's tail keeps the row's look.

To change how every creature of a kind looks, replace its row's `stage` group the way
[Replacing the game's files](replacing-assets.md) shows.

## Agro

```lua
local a = agro.state()      -- nil when she is not in the world
if a and not a.riding then
    agro.call()             -- the player whistles; she comes to him
end
```

`agro.state()` gives her position, `yaw`, `speed`, `riding` (the player is on her), `called`, `stand_by`, `life` and
the player's control mode (`"RIDING"`, `"HORSE_CALL"`, `"DEFAULT"`, ...).

- `agro.call()` is the whistle: the player plays his call motion and she answers it the way she answers the button.
  He whistles only on foot, standing or running.
- `agro.place(x, y, z, yaw)` puts her somewhere. Not while the player rides her.

## A fight on horseback

A colossus's table brain can test whether the player rides: the condition `PlayerRidingHorse` (see
[A brain written as data](table-brain.md)). It holds against a mod colossus in the open world:

```lua
colossus.brain(h, {
    start = "afoot",
    motions = { stand = { anim = "stand" }, roar = { anim = "whistle" } },
    modes = {
        afoot = { motion = "stand", go = { { to = "mounted", when = { { "PlayerRidingHorse" } } } } },
        mounted = { motion = "roar", go = { { to = "afoot", when = { { "PlayerRidingHorse", expect = false } } } } },
    },
})
```

In a mod arena Agro comes along when the arena asks for her (`horse = true` in `arena.enter`, see
[An arena](arena.md)): she stands on its floor, the whistle brings her, the player mounts and rides her there at
every gait as in the world, and arrows shot from her back hit the colossus, an open weak point
taking damage.

## Testing it

`tests/mods/wildlife_probe`, `tests/mods/white_tail_probe` and `tests/mods/wildlife_followup_probe` in the repository
run all of this headless from a New Game at the shrine; the last also saves, loads the save and spawns its white-tails
again.

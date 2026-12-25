# Several colossi at once

The game was made for one colossus at a time: one life bar, one boss camera, one set of glowing weak points. A mod
can still put up to four colossi up at once, each with its own brain, weak points and life, placed wherever it
likes. `twin_colossi` (`mods_examples/twin_colossi` in the repository) fights two of Dormin's giant forms in the
open field, and the fight ends once both have fallen.

!!! note "Core and experimental calls"
    Some `colossus` calls are core and stay as they are; others are experimental and may change in any release. The
    [reference](../reference/api/colossus.md) marks which, and [API changes](../reference/api_changes.md) lists each
    break.

## Spawning more than one

Each `colossus.spawn` returns its own handle, and every other call takes that handle. Spawn them one after the
other and wait for each to be ready:

```lua
--8<-- "mods_examples/twin_colossi/main.lua:setup"
```

A spawn finds the ground under the spot it is given, and stands the body on it. The colossi already up are left out
of that search, so a second colossus never stands on the first.

## Placing a colossus

| Call | Where it goes |
|---|---|
| `colossus.spawn{ x =, z = }` | On the ground at (x, z), height-fitted to its feet |
| `colossus.spawn{ x =, z =, y = }` | At that height. Add `follow = false` for a spot with no ground the game knows |
| `colossus.place(h, { x =, z = })` | Moved there now, on the ground |
| `colossus.place(h, { x =, z =, y = })` | Moved there now and held at that height |

Only the spot itself must have ground. Ground farther away is read as the colossus walks onto it.

## One fight, several colossi

Call `colossus.fight_begin` for each. They share the fight: the player returns to where the first one began, and
`colossus.on_player_died` comes once for each colossus. `colossus.on_defeated` names the colossus that fell, so the
mod can end the fight once all of them have:

```lua
--8<-- "mods_examples/twin_colossi/main.lua:register"
```

## What follows one colossus

The life bar, the boss camera and the sword's light each follow one colossus at a time. While two or more are up,
that is `colossus.focus()`: the one the player is holding, else the nearest living one in the fight. The life bar
changes when the focus does.

## Twins share their weak surfaces

Colossi made from the same object share their collision, and with it their weak-point surfaces. A
`colossus.weak_define` on one defines the point on all of them. Each still has its own life and damage, and a
point you leave closed on one takes no strikes there, even while it glows on the other. At most three points can
glow across all of them, so `twin_colossi` opens one point at a time on each twin.

Colossi made from different objects do not share anything: each has its own collision, weak points and glow. A
colossus imported into a copy of Dormin's files needs a name of its own to fight beside Dormin, since names are
global while loaded. `tools/import_gltf.py` gives it one: its map's `"rename": {"DORMIN": "FOX"}` renames every
entry the import changed, and every entry that leads to one, so the Fox's object is `FOX_P`. A spawn from an asset
group may leave `object` out when the group holds one object:

```lua
colossus.spawn { group = "fox", x = 136, z = -236, feet = { 4, 8, 16, 33 } }
```

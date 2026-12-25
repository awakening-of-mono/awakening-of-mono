# A colossus fight

`dormin_fight` (`mods_examples/dormin_fight` in the repository) is the reference colossus mod: Dormin's giant
shadow form at three times its size, as a fight on the open field east of the shrine. It is started from a Custom
Colossi list on the title screen. The player climbs it and stabs six weak points, which open in three stages, each
faster and harder than the last. Then come the results, and the player goes back where they started.

It is built from the game's own data, read from the player's own game files: the mod ships no game data.

!!! note "Core and experimental calls"
    Some `colossus` calls are core and stay as they are; others are experimental and may change in any release. The
    [reference](../reference/api/colossus.md) marks which, and [API changes](../reference/api_changes.md) lists each
    break.

## The files

| File | Holds |
|---|---|
| `mod.json` | The mod's name and description |
| `main.lua` | The fight in four parts: entry, setup, fight, ending |
| `brain.lua` | Dormin's behaviour: one state at a time, ticked each game tick |
| `settings.lua` | The mod's settings and their defaults |

```json
--8<-- "mods_examples/dormin_fight/mod.json"
```

## The fight's numbers

Everything that places the fight is in one table at the top of `main.lua`:

```lua
--8<-- "mods_examples/dormin_fight/main.lua:fight-table"
```

`stage` and `object` name the game data to load: the stage whose object sheet holds Dormin, and the object's name.
`feet` are the skeleton nodes the body stands on.

## Settings

The Mods page shows the settings a mod lists in its `mod.json` ([Settings](../getting-started/mod-json.md#settings)).
This sample does not use them: it declares its own in `settings.lua`, which the page does not read. A value comes from
the mod's `data/settings.json` when that file holds a valid one, else from the defaults:

```lua
--8<-- "mods_examples/dormin_fight/settings.lua"
```

## Entry: the title list

`colossus.register_fight` adds a row to the title screen's Custom Colossi list; it may be called from the main
chunk. When the player picks the row, `colossus.entry()` returns it until the mod calls `colossus.entry_done(id)`.
The mod's `on_tick` starts the fight in a coroutine when that happens, and resumes it once a tick:

```lua
--8<-- "mods_examples/dormin_fight/main.lua:register"
```

A row's `entry` decides how the fight starts. `"title"` starts a fresh game with no opening, with the HP and grip
the row sets. `"save"` opens the title's Load Game; once the loaded game is in play, the mod enters Reminiscence, the
game's own replay mode, so the save's story is untouched. `run` is the whole fight, start to end:

```lua
--8<-- "mods_examples/dormin_fight/main.lua:run"
```

`travel` holds the player in the air above a spot until the ground there has streamed in. Ground that has not
streamed in answers height queries at a floor far below, and a player stood on it is lost.

## Setup

`colossus.spawn` starts loading the colossus and returns its handle at once; the load runs over several ticks, so
the mod waits for `"ready"`. Then it defines the weak points by collision group, sets how much each strike takes,
turns the glow on, and measures the motions the brain will drive:

```lua
--8<-- "mods_examples/dormin_fight/main.lua:setup"
```

Every `colossus` function takes the handle first, so a mod's code does not change when more than one colossus can
run at once.

## The brain

`brain.lua` names the weak points by collision group and the three stages:

```lua
--8<-- "mods_examples/dormin_fight/brain.lua:tables"
--8<-- "mods_examples/dormin_fight/brain.lua:stages"
```

The game does not move this body by itself, so the brain owns its motion, its speed and where it turns.
`measure` plays each motion once with `colossus.measure_motion` and reads how far and which way it moves the body,
and where the arms are at each blow of the attack:

```lua
--8<-- "mods_examples/dormin_fight/brain.lua:measure"
```

A stage opens its points with `colossus.weak_open`; at most three can be open at once:

```lua
--8<-- "mods_examples/dormin_fight/brain.lua:enter-stage"
```

Each state change goes through `set`, which plays the state's motion blended over a few frames, so a player
holding on is not thrown off by a snap:

```lua
--8<-- "mods_examples/dormin_fight/brain.lua:set"
```

An attack sends a blow through the game's own damage path with `colossus.hurt_player`, at the arm or finger node
nearest the player when the motion reaches the blow:

```lua
--8<-- "mods_examples/dormin_fight/brain.lua:blow"
```

A stab shows as a weak point's life dropping; the brain flinches:

```lua
--8<-- "mods_examples/dormin_fight/brain.lua:stabs"
```

And the death is a scripted collapse:

```lua
--8<-- "mods_examples/dormin_fight/brain.lua:die"
```

## The fight

`colossus.fight_begin` turns the boss state on and records the player's position, facing, HP and grip. The fight
then ticks the brain until `colossus.on_defeated` or `colossus.on_player_died` fires. An observer and a hook total
the damage taken (see [Hooks](hooks.md)):

```lua
--8<-- "mods_examples/dormin_fight/main.lua:fight"
```

## Ending

The results popup, a fade, then the way back: `fight_end`, `restore_player` and `despawn` put the player back
where the fight started, with the HP and grip they had. A fight entered from a save ends Reminiscence as the game
does, back at its checkpoint; one from the title goes back to the title:

```lua
--8<-- "mods_examples/dormin_fight/main.lua:ending"
```

`colossus.story_hash` is a hash of the save's story state. The mod logs it before and after, as a check that the
fight left the story as it was.

## Making your own

Start from a copy of `dormin_fight` with a new folder name and `id`. The [Colossus API](../reference/api/colossus.md)
lists every call. What can change today without new tools: where the fight is, its scale, life, weak points,
stages, timings and music, and the behaviour in the brain. New models, skeletons and arenas wait for the asset
[formats](../formats.md).

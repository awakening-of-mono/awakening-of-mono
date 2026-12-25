# Mods

Awakening of Mono runs mods written in Lua. A mod can read and change the game's memory, hook and call almost
any of the game's functions, add a window of its own, and set up a colossus fight of its own.

This section is for people who make mods. To add one to your game, see [Mods](../play/mods.md) in the Play section.

<a class="aom-banner" href="https://gamebanana.com/games/26776">
<span>**Find mods on GameBanana**All the available mods are there, ready to download.</span>
</a>

- [Getting started](../getting-started/what-is-a-mod.md): what a mod is, installing one, `mod.json`, the folder
  layout, developer mode and VS Code.
- [Tutorials](../tutorials/first-mod.md): a first mod, callbacks, hooks, game data, and a whole colossus fight.
- [Example mods](examples.md): the mods in the repository, and the tutorial that explains each.
- [API reference](../reference/api/core.md): every name the game gives a mod.
- [Hookable functions](../reference/functions/index.md): every function a mod can hook or call.
- [Game data](../reference/data/cells.md): the game's named globals and struct views.
- [Formats](../formats.md): model, skeleton, motion, texture and collision files. In progress.

!!! warning "Mods are not sandboxed for security"
    A mod runs inside the game with access to its memory. The sandbox keeps a mod out of files and system
    libraries to limit accidents; it is not a security boundary, and it does not stop a mod written to do harm.
    A mod can also crash the game or damage a save. Install only mods you trust.

!!! note "What stays and what may change"
    The API reference marks each call **Core**, **Experimental** or **Deprecated**. A core call keeps its name,
    arguments and results; an experimental one may change in any release. Every change that can break a mod bumps
    the mod API version and is listed, with what to change, in [API changes](../reference/api_changes.md). The
    game provides mod API `2`. Names that come from the game's code (cells, struct views and their fields, the
    hookable functions) follow the code, and may change in any release.

## What a mod costs the game

The game sets no limits on a mod: it can take the game's shared records or its time. Two to watch:

!!! warning "The particle pool is shared with the game"
    The game has 800 particle records in all, for its own effects and every mod's together. A mod effect with many
    particles, a long life or many plays at once takes records the game's own dust, splashes and sparks then go
    without, so they thin out or do not show. `effect.pool(true)` gives the free records and who holds the rest now:
    each row, its emitters, its records and what they follow. Log it where your effects play
    ([Particle effects](../reference/api/effect.md#effect-pool)).

!!! warning "Each tick waits for your mod"
    `on_tick`, observers, hooks, and the work a mod hands the game each tick (a colossus's pose window, a chain laid
    on a body) all run on the game's own thread, and the game waits for them: at 60 frames a second a frame has
    16.7 ms for the game and every mod together. To measure, start the game with
    `AOM_HOST_PROF=<file>.csv` in its environment; at exit it writes one row a frame, with `modtick_ms` (every mod's
    `on_tick` and observers) and `modpose_ms` (a mod colossus's pose window: chains laid on its body, foot IK,
    `on_pose`). Hooks and the rest run inside the game's own tick: `AOM_FRAME_TIMING=<file>.csv` writes its
    `tick_ms`, the game's tick and the mods' together. Compare a run with your mod and one without, at the same
    place. For scale: one cloth rope laid along a colossus's body every tick (each rein of the `cenobia_mount`
    example) took 1.9 ms a tick at the median and 4 ms at the 90th percentile, most of it finding the body's
    nearest skin.

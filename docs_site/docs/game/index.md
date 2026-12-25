# How the game works

Awakening of Mono runs the original game's own code, rebuilt function by function from the PlayStation 2 release.
These pages follow that code: each names the real functions, and the
<a class="aom-src" href="aom-src:src/main.cpp#main" title="The source on GitHub" aria-label="Source"></a> icon links to
their source.

## The three modules

The original game is three programs that load into one memory space, and the source keeps them apart:

| Module | Source | Holds |
|---|---|---|
| KERNEL | `src/kernel/` | Threads, the frame loop, files and the disc, the controller, memory |
| MANAGER | `src/manager/` | Models, motions, collision, the script system, file loading |
| GAMECORE | `src/gamecore/` | The game itself: the player, the colossi, stages, the camera, menus |

Host code stands in only for the console hardware (graphics, sound, the disc drive, controllers) and for the way the
console switched between threads; the rest is the game's own logic.

## A map of the engine

```mermaid
flowchart TD
    MAIN["main loop<br/>One frame"] --> GT[gamecoreTick]
    GT --> EX["execScript<br/>the script objects"]
    GT --> SH["sheet servicer<br/>file loading"]
    EX --> PL["player<br/>Climbing"]
    EX --> BO["colossi<br/>A colossus"]
    EX --> ST["stage streaming<br/>Stages"]
    ST --> SH
    SH --> DAT[("NICO.DAT<br/>Game data")]
    MAIN --> MODS["modsTick<br/>mods' on_tick"]
```

## The pages

- **[One frame](tick.md)**: what runs in one tick, in what order, and how a fixed-rate game draws smoothly at any
  refresh rate.
- **[Drawing a frame](rendering.md)**: the 32 layers a tick draws into, from the clear to the HUD, and how the PC
  replays them.
- **[Stages](stages.md)**: how the world streams in around the camera.
- **[A colossus](colossus.md)**: how a colossus is built, how its brain runs, how it notices you, and how a sword hit
  becomes damage.
- **[Climbing](climbing.md)**: the grip gauge, the surfaces that can be held, and the hang tests.
- **[Game data](data.md)**: `NICO.DAT`, the file types, how it all fits in 32 MB, definitions and NICO scripts.
- **[The interviews](interviews.md)**: what the developers said about how the game works, set against the code.

For changing any of this, see [Mods](../mods/index.md).

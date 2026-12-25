# What a mod is

A mod is a folder in the game's `mods` folder. It holds a `mod.json` that names it, and usually a `main.lua` the
game runs when the mod loads.

Each enabled mod gets a Lua 5.4 state of its own, so one mod's globals never meet another's. The game gives that
state a few tables:

| Table | For |
|---|---|
| `mod` | The mod's id and its callbacks: each game tick, its window, saving, unloading |
| `log`, `print` | Lines in the mod's log |
| `json` | Reading and writing JSON files in the mod's `data/` folder |
| `imgui` | A few widgets in the mod's window |
| `cell`, `mem`, `struct`, `objects` | The game's memory: named globals, raw addresses, struct views, live objects |
| `hook`, `game` | Hooks on the game's functions, and calls to them |
| `colossus` | Spawning and fighting a colossus |

The [API reference](../reference/api/core.md) lists every name.

## What a mod cannot do

A mod has the standard `string`, `table`, `math`, `utf8` and `coroutine` libraries, and `os.clock`, `os.time` and
`os.date` from `os`. It has no `io`, `package` or `debug`, and no `dofile` or `loadfile`. `load` takes text only,
never a compiled chunk. `require` loads Lua files from the mod's own folder only, and `json` reads and writes only
inside the mod's `data/` folder.

This limits accidents. It is not a security boundary: a mod can write any game memory, and the game treats some
of those values as code.

## When something goes wrong

- An error in a callback turns that one callback off and shows in the [Mods window](developer-mode.md); the game
  and the mod's other callbacks carry on.
- An error while `main.lua` runs stops the mod: it shows as errored.
- A call from the game into the mod that runs more than 20 million Lua instructions stops with the error
  `instruction limit reached`, so a stuck loop cannot hang the game for long.

## With no mod on

Mod support is part of the game. With no mod enabled, no hook runs and the game plays as it does without mods.

A mod enabled during a run loads at once, hooks included. The files that replace the game's own, such as models and
textures, apply after a restart.

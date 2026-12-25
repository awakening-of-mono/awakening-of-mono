# Callbacks

A mod does its work in callbacks it adds to `mod`. Each call adds one function; a mod may add several of a kind, and
they run in the order they were added.

| Callback | Runs |
|---|---|
| [`mod.on_tick(fn)`](../reference/api/core.md#mod-on_tick) | Once a game tick, after the game's own tick |
| [`mod.on_draw_ui(fn)`](../reference/api/core.md#mod-on_draw_ui) | Each frame the Mods window is open, inside the mod's own window |
| [`mod.on_save_config(fn)`](../reference/api/core.md#mod-on_save_config) | When the game saves its settings, and before the mod unloads |
| [`mod.on_unload(fn)`](../reference/api/core.md#mod-on_unload) | Before the mod's state is dropped: on reload, disable and exit |

Hook observers, `colossus.on_defeated` and `colossus.on_player_died` run once a tick too, just before `on_tick`.

## on_tick

`on_tick` runs on the game's main thread, between game ticks. It is the place for game work: reading and writing
memory, and `game.call`. A Lua coroutine is the easy way to spread work over many ticks; the colossus sample runs
its whole fight in one, resumed each tick:

```lua
--8<-- "mods_examples/dormin_fight/main.lua:register"
```

and waits with:

```lua
--8<-- "mods_examples/dormin_fight/main.lua:helpers"
```

## on_draw_ui

`on_draw_ui` draws with `imgui`, and only there: an `imgui` call anywhere else raises. It runs on the host's side of
the frame, so it may read and write cells and memory but not call `game.call`.

```lua
--8<-- "tests/mods/sample_mod/main.lua:ui"
```

## on_save_config and on_unload

```lua
--8<-- "tests/mods/sample_mod/main.lua:save"
--8<-- "tests/mods/sample_mod/main.lua:unload"
```

## Errors

Every callback runs in a protected call. An error turns that callback off, records the message for the Mods window,
and logs its first line as `[mod <id>] error: ...`. The game and the mod's other callbacks carry on. Reload the mod
to turn the callback back on.

A single call from the game that runs more than 20 million Lua instructions stops with
`instruction limit reached`. A `pcall` around a stuck loop does not save it: once over the limit, the next
instruction outside the `pcall` stops too.

Next: [Hooks](hooks.md).

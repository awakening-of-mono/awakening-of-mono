# A first mod

This walks through `sample_mod`, the mod the game's own tests load (`tests/mods/sample_mod` in the repository). It
counts ticks, keeps a little state in a JSON file, reads some game memory, and has a window with a checkbox, a
slider and a button.

## 1. The folder

Make a folder named `sample_mod` in the game's `mods` folder (see [Installing a mod](../getting-started/installing.md)),
and turn on [developer mode](../getting-started/developer-mode.md) so you can see its log.

## 2. mod.json

```json
--8<-- "tests/mods/sample_mod/mod.json"
```

The `id` matches the folder's name. See [mod.json](../getting-started/mod-json.md) for every field.

## 3. main.lua

The main chunk runs once when the mod loads. It loads a helper module from the mod's folder:

```lua
--8<-- "tests/mods/sample_mod/main.lua:require"
```

then reads its saved state from `data/state.json`, or starts fresh when the file does not exist yet, and writes a
line to its log:

```lua
--8<-- "tests/mods/sample_mod/main.lua:state"
```

`log.info` joins its arguments with spaces, as `print` does.

## 4. Each tick

`mod.on_tick` adds a function the game calls once a game tick, after the game's own tick:

```lua
--8<-- "tests/mods/sample_mod/main.lua:tick"
```

`data_line` reads two [cells](../reference/data/cells.md), a field of a [struct view](../reference/data/views.md),
and the player's position through the object list. [Game data](game-data.md) explains each step.

## 5. A window

`mod.on_draw_ui` draws the mod's window while the Mods window is open:

```lua
--8<-- "tests/mods/sample_mod/main.lua:ui"
```

Each widget returns what changed: `imgui.checkbox` returns whether it changed this frame and the new value.

## 6. Saving and unloading

```lua
--8<-- "tests/mods/sample_mod/main.lua:save"
--8<-- "tests/mods/sample_mod/main.lua:unload"
```

`on_save_config` runs when the game saves its settings and before the mod unloads, so the state survives a reload
and a restart.

## 7. Run it

Tick `sample_mod` in the Mods window (<kbd>F12</kbd>). Its log fills with a `tick` line every 600 ticks and a
`data tick` line every 300. Change `main.lua` and save it: the mod reloads, and the load count in its first log line
goes up.

The real `sample_mod` also has a second `on_tick` that fails on purpose on its third tick, to show that an error
turns off only that callback:

```lua
--8<-- "tests/mods/sample_mod/main.lua:fail"
```

Next: [Callbacks](callbacks.md).

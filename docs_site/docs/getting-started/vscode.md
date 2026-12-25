# VS Code

The game's repository has definition files for the Lua language server (LuaLS) in `mods_sdk/annotations`. With them
VS Code completes and checks the mod API: every global, `game.call.<name>` with its argument names and types, the
hookable function names in `hook.add`, `hook.rule` and `hook.observe`, cell names, struct views and their fields. A
misspelt name, a wrong argument type or an unknown hook name is underlined.

The editor does not run the mod, and proves nothing about what it does in the game.

## Set up

1. Install the VS Code extension **Lua** by sumneko (`sumneko.lua`).
2. Copy `mods_sdk/template/.luarc.json` into the mod's folder, beside `mod.json`, and open that folder in VS Code.
3. Its `workspace.library` points at `../../mods_sdk/annotations`: right for a mod in `mods/<id>/` with
   `mods_sdk` beside `mods`. If the annotations are elsewhere, put their folder's path there, absolute or relative
   to the mod's folder.

```json
--8<-- "mods_sdk/template/.luarc.json"
```

It also sets Lua 5.4 and turns off `io`, `os`, `package` and `debug`, which a mod does not have; the annotations
add back the three `os` functions and the `require` a mod does have.

The sample mods in the repository's `mods_examples` folder are set up already: open `mods_examples` itself.

## What the types mean

| In the editor | In the game |
|---|---|
| `aom.Address` | An integer PS2 address |
| `aom.Ref`, `aom.Array<T>`, `aom.<Struct>` | A view of game memory; an array indexes from 0, as in the game's code |
| `game.call` parameter `aom.Address|aom.Ref|nil` | A pointer: an address, a view, or `nil` for 0 |
| `game.call` result `aom.<Struct>|integer` | A view when the game has one for what it points to and the address is mapped, else the address |
| `aom.FunctionName` | Every hookable function; a hot one notes that `hook.add` refuses it |
| `aom.Cells` | The cells with a known type and count; any other `cell.<name>` raises, and is underlined |

`game.call` lists only the functions it accepts. Those that may yield or take a function pointer are left out, so
the editor flags them. See [Hookable functions](../reference/functions/index.md) for the counts.

## Limits

- `dofile` and `loadfile` are absent in a mod but still offered by the editor.
- A hook's `args` table is typed `table<string, any>`: each function's argument names are in the hover of
  `game.call.<name>`, on the [hookable function pages](../reference/functions/index.md), and in `hook.list()`.
- `hook.add(name, ...)` with the name in a variable is flagged as a type mismatch; write
  `name --[[@as aom.FunctionName]]` when that is meant.
- A struct view's field types are read from the game's source text; an unknown type shows as `integer`.

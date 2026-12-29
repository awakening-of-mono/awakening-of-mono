# VS Code

The **Awakening of Mono Mods** extension gives VS Code the mod API's definition files. With them VS Code completes and
checks the mod API: every global, `game.call.<name>` with its argument names and types, the hookable function names in
`hook.add`, `hook.rule` and `hook.observe`, cell names, struct views and their fields. A misspelt name, a wrong argument
type or an unknown hook name is underlined.

The editor does not run the mod, and proves nothing about what it does in the game.

## Set up

1. Download `awakening_of_mono-<version>-vscode.vsix` from the
   [Releases page](https://github.com/awakening-of-mono/awakening-of-mono/releases): the version of the game you make
   the mod for.
2. In VS Code open the **Extensions** view, then **...** > **Install from VSIX...**, and choose the file. It installs the
   **Lua** extension by sumneko (`sumneko.lua`) too, if you do not have it.
3. Open your mod's folder, the one with `mod.json`, or the folder that holds your mods. If VS Code asks, trust it.
4. Choose **Set Up** when the extension asks.

The settings go into `.vscode/settings.json` in that folder; settings you already have there stay as they are. If the
question does not come up, for example because you have just made the `mod.json`, open the Command Palette and run
**Awakening of Mono: Set Up Lua for This Mod**.

For a new version of the game, install its `.vsix` over the old one. Your mods use the new definitions the next time you
open them.

### By hand

In a checkout of the game's repository, or for another editor that runs the Lua language server (LuaLS), the definition
files are in the repository's `mods_sdk/annotations`. Copy `mods_sdk/template/.luarc.json` into the mod's folder, beside `mod.json`. Its
`workspace.library` points at `../../mods_sdk/annotations`: right for a mod in `mods/<id>/` with `mods_sdk` beside
`mods`. If the annotations are elsewhere, put their folder's path there, absolute or relative to the mod's folder.

```json
--8<-- "mods_sdk/template/.luarc.json"
```

It also sets Lua 5.4 and turns off `io`, `os`, `package` and `debug`, which a mod does not have; the annotations
add back the three `os` functions and the `require` a mod does have.

The `workspace.library` of a `.luarc.json` wins over the extension. To go over to the extension, delete the file and run
the command above.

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

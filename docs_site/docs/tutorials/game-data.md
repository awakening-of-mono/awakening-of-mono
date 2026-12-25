# Game data

Four tables reach the game's memory:

| Table | Reaches |
|---|---|
| [`cell`](../reference/api/data.md#cell) | The game's named globals, by name |
| [`struct`](../reference/api/data.md#struct) | Views of the game's structs: fields by name |
| [`mem`](../reference/api/data.md#mem) | Raw reads and writes by PS2 address |
| [`objects`](../reference/api/data.md#objects) | The groups of live game objects |

Addresses are PS2 addresses: integers the game itself uses, from 0 to 0xFFFFFFFF. Every read and write is checked:
an address outside the game's mapped memory is a Lua error, never a crash. The checks keep a mistake from taking
the game down; they do not stop a mod writing a wrong value somewhere valid.

The examples come from `data_test` and `sample_mod` (`tests/mods/` in the repository) and the colossus sample.
`data_test` writes memory to check each rule, so it is not for play.

## Cells

`cell.<name>` reads one of the game's named globals. A scalar reads as its value, and assigning writes it:

```lua
--8<-- "tests/mods/data_test/main.lua:cells"
```

A write is checked against the cell's type. An integer takes both the signed and unsigned range of its width, so
`-1` stores `0xFFFFFFFF` in a 32-bit cell; anything outside, or a fraction, raises. A name the game does not have,
or a cell with no known type, raises too:

```lua
--8<-- "tests/mods/data_test/main.lua:refusals"
```

(`fails` is the test's own helper: it checks that the call raises with that text.)

An array cell reads as an array view, indexed from 0 as in the game's code:

```lua
--8<-- "tests/mods/data_test/main.lua:array"
```

[Cells](../reference/data/cells.md) lists every name with its Lua type. A cell with no type still has an address:
`mem.cell_info(name)` gives its module, address, size and type, and `mem` reads it. The colossus sample reads two
game flags that way:

```lua
--8<-- "mods_examples/dormin_fight/main.lua:in-play"
```

## Struct views

A struct cell, or `struct.<Name>(address)`, gives a view: its fields by name. Reading a field reads memory now;
assigning writes it. An embedded struct reads as a view, an array field as an array view, and a pointer field
(`Ptr32`) as the address it holds; `struct.deref(view, field)` opens what it points to.

```lua
--8<-- "tests/mods/data_test/main.lua:struct"
```

`struct.address(ref [, field])`, `struct.size(ref)`, `struct.name(ref)` and `struct.fields(name)` describe a view.
Field names are the game code's own, including those with no known meaning yet, such as `word228`. [Struct
views](../reference/data/views.md) lists every view and field.

## Objects

`objects.groups()` lists the groups of live game objects, each `{key, count}`, and `objects.group(key)` gives one
group's object addresses. The player is the first object of the group whose key is in `gcGlobalVar.playerGroup`.
`sample_mod` follows it to the player's position:

```lua
--8<-- "tests/mods/sample_mod/main.lua:data"
```

## Raw memory

`mem.read_u8`, `read_u16`, `read_u32` and `read_f32` read by address; `mem.write_*` write. An address is accepted
only when every byte of the value lies in one mapped region of the game's memory; anything else raises
`outside the mapped PS2 memory`.

## Seeing it live

In [developer mode](../getting-started/developer-mode.md), the Mods window's Cells, Structs and Objects tabs show
the same data with live values, and can edit it.

Next: [A colossus fight](colossus-fight.md).

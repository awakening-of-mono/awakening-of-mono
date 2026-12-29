# mod.json

Every mod has a `mod.json` beside its `main.lua`. The game reads it strictly: a key it does not know, a value of
the wrong type, a duplicate key or a missing required key refuses the mod, and the Mods window says why.

The sample colossus mod's:

```json
--8<-- "mods_examples/dormin_fight/mod.json"
```

## Fields

| Key | Type | Required | Rule |
|---|---|---|---|
| `id` | string | yes | 1 to 64 of `a-z`, `0-9` and `_`. It must equal the mod's folder name |
| `name` | string | yes | 1 to 128 bytes. Shown in the Mods window and as the title of the mod's window |
| `version` | string | yes | 1 to 64 bytes. The game does not compare it; `major.minor.patch` is a good habit |
| `author` | string | yes | Up to 128 bytes; may be empty |
| `api` | integer | yes | The mod API version the mod was written for, 1 or more. A mod asking for a newer API than the game provides is refused, naming both numbers; one made for an older API loads, and [API changes](../reference/api_changes.md) lists what changed since. The game provides `2` |
| `dependencies` | list of ids | no | Mods that must be enabled and loaded first; each id once, never the mod's own. A missing one refuses the mod, naming it |
| `description` | string | no | Up to 1024 bytes. Shown in the Mods window |
| `groups` | list of names | no | At most 8 different names of `a-z`, `0-9` and `_`: each a folder in `groups/` the game adds as a new group at startup, for the mod's own calls to load ([A colossus fight](../tutorials/colossus-fight.md)) |
| `replace_groups` | object | no | At most 64 entries, each a game group number as a string (`"102"`, no leading zero) mapped to a different folder name in `groups/`: the game reads that folder in place of the group, from startup ([Replacing the game's files](../tutorials/replacing-assets.md)) |
| `replace_tex_groups` | object | no | At most 64 entries, each a game group with a copy per language, as a string: `"114"` for every language or `"114.2"` for one, 1 to 5 (English, French, German, Italian, Spanish), mapped to a different folder name in `groups/`. Two keys of one group must not share a language ([Replacing the game's files](../tutorials/replacing-assets.md#groups-with-a-copy-per-language)) |
| `min_game_version` | string | no | The oldest game version the mod runs on, as `major.minor.patch` with an optional `-pre.release` part (`"0.2.0"`, `"0.2.0-beta.1"`), never a `+build` part. A malformed value refuses the mod; a game older than it refuses the mod, naming both versions |
| `settings` | list of objects | no | At most 32 settings the player changes on the Mods page, even while the mod is off; see [Settings](#settings) |

The game loads a mod only when every folder that `groups`, `replace_groups` and `replace_tex_groups` name is there, with
its `group.json` and the first file that lists. If not, the mod does not run, and the Mods page says it
[has to be built first](installing.md#build-first): a mod can be shared without the files made from the game.

## Settings

Each setting is an object with an `id` (`a-z`, `0-9` and `_`, different from the mod's other settings), a `type`
and a `label` of 1 to 64 bytes, the text the Mods page shows. Per type:

| `type` | Other keys | `settings.get` returns |
|---|---|---|
| `toggle` | `default`: `true` or `false` (`false` if left out) | a boolean |
| `slider` | `min` and `max`: numbers, `min` below `max`; `step`: above 0, at most `max - min` (a twentieth of the range if left out); `default`: from `min` to `max` (`min` if left out) | a number |
| `choice` | `choices`: 2 to 16 different strings of 1 to 64 bytes, none starting or ending with a space; `default`: one of them (the first if left out) | the chosen string |

A key a type does not take refuses the mod. The page lists a mod's settings under it while the cursor is on that
mod: left and right change the one under the cursor, Confirm flips a toggle or moves a choice on. The game keeps
the player's values in `mod_settings.txt` beside the `mods` folder, a choice by its text (so reordering the
choices keeps the player's pick) and a slider by its number; a stored value the mod no longer allows reads as the
default. A mod reads them with [`settings.get`](../reference/api/core.md) whenever it needs them: a change on the
page is seen at the next call. The HUD demo's:

```json
--8<-- "mods_examples/hud_demo/mod.json"
```

## The game's version

The game's version is the newest release tag its build descends from, without the `v`: a build after the `v0.1.0`
release counts as `0.1.0`. The Mods window shows it on its second line.

## Dependencies

A test mod that drives the sample fight depends on it:

```json
--8<-- "tests/mods/dormin_pilot/mod.json"
```

`dormin_fight` then loads first. If it is disabled or fails to load, `dormin_pilot` is refused with that reason.

## The file itself

JSON as RFC 8259 defines it, UTF-8, with an optional byte-order mark, nested at most 64 deep. Comments and
trailing commas are errors.

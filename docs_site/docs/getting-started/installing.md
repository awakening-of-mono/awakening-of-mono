# Installing a mod

## The Mods page

The title screen's list has a **Mods** row under Co-op once a mod is installed or developer mode is on (before
that, the row is in Bonus Material's list), and Options has a **Mods** entry on its General tab's first page, at the bottom of the right column.
The page lists every installed mod in load order, with its name, version, author, description, whether it is on, and
how many errors and asset conflicts it has. Below the list is the selected mod's description, and the reason in plain
words when it cannot be turned on or stopped with an error; the [Mods window](developer-mode.md) and the log keep the
exact reason for the mod's author.

The mod under the cursor shows its [settings](mod-json.md#settings) under it, on or off, in shorter rows. Down moves
onto them.

| Button | Does |
|---|---|
| Confirm | turns the selected mod on or off; on a setting, flips a toggle or moves a choice on |
| Left / Right | on a setting, changes it |
| L1 / R1 | moves the mod one place earlier or later in the load order |
| the other face button (Circle, or Triangle when Circle is Back) | Add from file |
| Back | leaves the page |

The first time any mod is turned on, the page says once that mods can change the game and can make it stop working.

Lua takes effect at once, hooks included. Turning on or off a mod with assets applies only when the game starts again (`groups`, `replace_groups`, `replace_tex_groups`,
`textures/`). Such a mod's row says "Applies after restart", and leaving the page from the title screen asks whether
to restart now. Opened from Options, which the pause menu also opens, the page never asks: the change waits for the
next start.

## Add from file

Add from file opens the system's file chooser (Windows' open dialog; zenity or kdialog on Linux; the
system's document picker on Android). Choose either:

- a `.zip` with the mod's `mod.json` at its top or inside its one folder, or
- a mod's `mod.json`, to copy the folder it is in. Not on Android, where the game can read only the chosen file.

The game checks `mod.json` as it does at startup, including `api` and `min_game_version`, and refuses the mod by
reason if it would not load. An accepted mod is copied to `mods/<id>/`, named by its id whatever its folder or
archive was called, and starts off. A mod with the same id is replaced, unless it is running: turn it off first. A
zip may not hold a path outside itself, more than 20,000 files or more than 1 GB. It can be packed with Deflate,
Deflate64, BZip2, LZMA, XZ, PPMd or Zstandard, without a password and in one part.

## Where mods go

Mods live in a folder named `mods` in the game's data location: the folder that holds `game_data` and
`aom_settings.ini`. That is the game's own folder, unless the game cannot write there. Then it is the user data
folder:

| System | User data folder |
|---|---|
| Windows | `%APPDATA%\AwakeningOfMono\data` |
| Linux | `~/.local/share/AwakeningOfMono/data` |

On Android it is the app's own storage: use Add from file, or copy the mod's folder into `mods` in the
[Files app](../play/saves.md#on-android) while the game is closed.

The [Mods window](developer-mode.md) shows the folder in use on its second line.

A mod can also be installed by hand: put its folder inside `mods`, so that its `mod.json` is at
`mods/<id>/mod.json`. The folder's name must be the mod's id. File names are case-sensitive on Linux.

## A mod that has to be built first { #build-first }

A mod may not hold files of the game, so one that changes them, or adds models made from them, can come without its
asset groups: each player builds them once from their own copy of the game. Until then the Mods page says "It has to be
built first", and the mod can't be turned on.

1. Read the mod's readme: it names the script to run, such as `build_assets.py` or `make_mod.py`, and what it needs.
   Most need [Python](https://www.python.org/downloads/) 3.8 or newer.
2. Run the script in the mod's folder inside `mods` (the [Mods window](developer-mode.md) shows where that is). If it
   can't find the game's files, give it the path of your `game_data` folder, the way the readme says.
3. Start the game again and turn the mod on.
4. Answer **Restart Now**, or start the game again yourself: the mod's models and ground come in with the next start.

On Android the script can't run, and nothing else can open the game's storage: build the mod on a computer, pack its
folder as a `.zip` with the `groups` folder in it, and use Add from file. That `.zip` holds files made from your copy
of the game: keep it to yourself.

## Turning a mod on

A new mod starts off. Turn it on on the Mods page, in the [Mods window](developer-mode.md) (F12 in developer mode),
or by adding its id to `mods_enabled` in `aom_settings.ini`, with a comma between ids:

```ini
mods_enabled = dormin_fight,my_mod
```

## Load order

The Mods page's order is the load order: Lua states load in it, their callbacks run in it each tick, and when two
mods replace the same group or texture the later one wins. A mod listed in another's `dependencies` always loads
before it, and the page will not move either past the other. A mod that has never been placed goes after the placed
ones, in the order of folder names. A mod whose dependency is not on, or failed to load, is refused with the
dependency's name.

The order is kept in `mod_state.txt` beside `mods`, one `order <id>` line per mod. That file also remembers that the
first-use notice was shown.

## When a start with mods does not finish

While a start with mods on is in progress, the game keeps `mod_boot_marker.txt` beside `mods`. It removes it when the
title list comes up, after 1,800 ticks of play when the title is skipped, or when the game exits normally. If the next
start finds the marker, what it does depends on how the last one ended:

| The last start ended | The mods |
|---|---|
| Closed by the player | Stay on |
| In a crash or a freeze | Are turned off, unless the player picks **Start normally** in the [window](../play/crash-reports.md#when-the-game-cannot-start) a crash before the first screen brings up |
| Without a trace: ended from outside, a power cut, or a crash the game could not record | Stay on the first time; the second in a row turns them off |
| The same, on Android while the app was in the background | Stay on, and it is not counted |

When every mod is turned off, the title says so once, and the Mods page marks those mods "Turned off after a start that
did not finish" until each is turned on again. A crash later in play turns nothing off.

## Saves and records made with mods

A save made with a mod on records the mods in force (`save_mods.txt` beside the memory card file, bound to that
save), with each mod's name. The load and save lists show **Mods missing** beside it when one of those mods, at that
version, is not on now. In the load lists, **Mods** (Square) on such a save, or on any other made with mods, lists its
mods with their versions and whether each is on, turned off, not installed or installed in a different version. Loading
a save with mods missing names them and asks first; **Load Without Them** loads it all the same.

With any mod on, cosmetic ones included, the Records page's times (Time Attack bests, story fights, Boss Rush) are
kept apart in `aom_records_modded.ini`, and the Records page and Boss Rush's table say **Modded**. Turning the last
mod off brings the unmodded records back. The game's own Time Attack best, kept in the save, is not split.

## Turning mods off

Turn the mod off on the Mods page or in the Mods window, or remove its id from `mods_enabled`. With no mod on, the
game creates no Lua state at all and runs as it would without mod support.

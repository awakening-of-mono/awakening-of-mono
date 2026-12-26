# Saves and settings

The game keeps everything it remembers in one place, its **data location**: the imported game data, your saves, the
settings file, and the records of the extras. Back that place up and you have kept all of it.

## Where it is

The data location is normally the game's own folder: the one that holds the game's program and, once your copy of the
game is imported, `game_data`. It is not a folder called `data` inside it, and there is none to make. Only where the
game cannot write in its own folder does it use the system's place for an app's data instead:

| System | Data location when the game cannot write beside itself |
|---|---|
| Windows | `%APPDATA%\AwakeningOfMono\data` |
| Linux | `~/.local/share/AwakeningOfMono/data` |
| Android | The app's own storage |

Once the game data has been imported in one of the two, the game keeps using that one.

## What is in it

| Name | Holds |
|---|---|
| `aom_settings.ini` | Every option, one per line, each with a line describing it. Options writes it; some settings, such as `mouse_look` and some of co-op's, are set only here |
| `saves` | The saves. The save and load screens show ten saves a page, on ten pages; co-op keeps its own saves in `saves/coop` |
| `aom_records.ini` | The [Records page](extras/records.md) and Boss Rush times, across every save; `aom_records_modded.ini` the times made with mods on |
| `aom_achievements.ini` | Each [achievement](extras/achievements.md) earned, and when |
| `aom_skins.dat` | The [skins](extras/skins.md) earned, shared by every save |
| `aom_unlocks.ini` | The [restored items](extras/restored-items.md) unlocked |
| `Reports` | [Crash reports](crash-reports.md), written when the game crashes or freezes |
| `game_data` | The data imported from your copy of the game |
| `module_data.bin` | A part of that data the game prepared for itself; made again when it is missing |
| `characters` | Mono, built from that data |
| `texture_packs` | Texture packs (see [Options](options.md#texture-enhancements)) |
| `fonts` | Fonts of your own for the subtitles, each listed by name under Subtitle Font (see [Subtitle font](enhancements.md#subtitle-font)); the game makes this folder when it starts |
| `mods` | Installed [mods](mods.md), and beside it `mod_state.txt`, their load order |

## Editing the settings file

The settings file can be edited by hand while the game is closed. Each option's line says what its values do, and an
empty value means the option's default.

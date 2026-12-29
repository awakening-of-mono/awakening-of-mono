# Playing as Mono

Mono can make the journey in Wander's place, from the first ride to the last colossus.

## Getting her

There is nothing to unlock. At the first start, once your copy of the game has been imported, the game builds Mono
from the same data (see [Your copy of the game](../first-start.md)) and keeps her in the `characters` folder of the
data location (see [Saves and settings](../saves.md)). If that folder goes missing, the game builds her again in the
background at its next start, and she is on the list once it is done.

## Choosing her

**New Game** opens a short list before the game begins:

| Row | Choices | Shown |
|---|---|---|
| Difficulty | Normal, Hard | Once the game has been cleared |
| Character | Wander, Mono | Once Mono is built |
| Agro | The coats earned | Once a coat besides the usual one is earned (see [Skins](skins.md)) |
| Keep Progress From | None, or a save to carry over (see [New Game+](new-game-plus.md)) | Once a save has a finished game |

Each other row shows only when it has two or more choices, and with no row there is no list. Character starts on the last
character chosen. **Start** begins the game; Back returns to the title screen with nothing changed. Hard Mode is
chosen here: the title screen's own New Game (Hard Mode) row is not shown.

## Saves

A save belongs to the character it was made with: loading it plays as that character, whatever was chosen last. The
save list names each save's character. A save whose character is no longer there cannot be loaded.

In [co-op](coop.md) each player chooses a character of their own.

## Subtitles

While player 1 plays as Mono, subtitles, hints and item captions that speak of the player as a man or a woman use her
gender, and those about the one lying on the altar use Wander's, in every language whose words show it. As Wander, the
text is the original's. In co-op the text follows player 1's character.

## Earned as Mono

Wander and Mono earn their rider looks apart: Untouched and Possessed are earned once by each (see
[Skins](skins.md)). Some of the secret [achievements](achievements.md) are earned only as Mono.

## Settings

Set in the settings file (see [Saves and settings](../saves.md)):

| Setting | What it does | Empty means |
|---|---|---|
| `player_character` | The character New Game starts on: `wander` or `mono`. New Game's list writes it | `wander` |
| `character_cache` | `0`: the game does not build Mono | `1` |

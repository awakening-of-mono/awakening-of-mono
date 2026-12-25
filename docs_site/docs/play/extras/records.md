# Records

Every colossus fight is timed and kept, so each colossus leaves a time to beat.

## Opening it

**Records** is a row under Bonus Material on the title screen, and in the pause menu. **Records**, on the
[General](../options.md#general) tab of Options, turns both off.

## The page

A tab per mode, **Normal**, **Hard**, **Co-op** and **Co-op Hard**, each with one row per colossus and two groups of
times:

- **Time Attack**: the best time, beside the colossus's time limit. A star marks a time within the limit.
- **Story**: the colossus's story fight, best and latest. A story fight is timed from the end of the colossus's
  opening scene to its fall, in play time, so a menu left open does not count.

The two co-op tabs hold the times made in [co-op](coop.md) games. Both co-op difficulties play on Hard Mode, so their
time limits are Hard's.

With [Boss Rush](boss-rush.md) on, a cleared game adds a **Boss Rush** tab: each colossus's fight time in the best
complete run of each mode (Normal, Hard, Co-op, Co-op Hard) and in the latest run, whose heading names its mode and
how many colossi it defeated.

Each tab has two pages: the first eight colossi, then the last eight. Left and Right turn the page. L1 and R1 (Q and E
on the keyboard) change the tab and keep the page. With the mouse, click an arrow, a tab or the bottom line, or turn
the wheel. Back closes the page.

## Where the times are kept

The game keeps one Time Attack best per colossus in each save. The Records page keeps its own copy, across every
save, in `aom_records.ini` (see [Saves and settings](../saves.md)): it takes a save's bests when the save is loaded, and
each new best as you make it, keeping the lower time. Co-op times made before the co-op tabs existed were kept under
Hard and stay there; loading the co-op save brings any Time Attack bests it holds to its own tab.

With any mod on, the records are kept apart, in `aom_records_modded.ini`, and the page says **Modded** (see
[Mods](../mods.md)). With the last mod turned off, the usual records come back.

## For modders

The Time Attack bests are the game's own, read and written through functions mods can hook, such as
`time_attack_get_best_time` and `time_attack_set_best_time` (see the [T](../../reference/functions/t.md) list).
Times made while a mod is on never mix with the player's own.

# Stats

The game counts what you do, and one window shows it: how far you rode, how often you fell, which colossus beat you most.

## Opening it

**Stats** is a row below Records, under Bonus Material on the title screen and in the pause menu. **Stats**, on the
[General](../options.md#general) tab of Options, turns it off: the rows are gone, and nothing is counted.

## The tabs

| Tab | Shows |
|---|---|
| Journey | Play time and fastest playthrough in each mode, the distance covered on foot, on Agro and swimming, the highest fall survived, damage taken, deaths |
| World | Shrines, prayers, fruit, lizard tails, special items and photos; calls to Agro, stunts and falls; time spent holding on to hawks and fish, underwater, and resisting the light |
| Combat | Sword stabs and the strongest one, weak points destroyed, arrows, harpoons and accuracy; climbing; the colossus defeated most, the one that killed you most, and the win with the least health left |
| Colossi | For each colossus, how often you defeated it in the story, Reminiscence, Time Attack and [Boss Rush](boss-rush.md), the total, and your deaths against it |
| Co-op | Time played, colossi defeated and revives in [co-op](coop.md) |

A stat you have not reached yet reads **???**, and so does a colossus you have not defeated. The Co-op tab is always
shown, with zeros until you first play co-op. The play times and fastest playthroughs always name the four modes.

L1 and R1 (Q and E on the keyboard) change the tab. Colossi has two pages: Left and Right turn them. With the mouse,
click a tab, an arrow or the bottom line, or turn the wheel for the page. Back closes the window.

## What is counted

- **Everything starts at zero** with the first version that has Stats. What you did before was not counted, so it cannot
  be shown.
- **The totals cover every save.** Loading an older save takes nothing away.
- **An arrow or harpoon hits** when it strikes any part of a colossus, stone and armor too, an animal or a fruit.
  Walls and ground are misses. Accuracy is the share of arrows and harpoons that hit.
- **The strongest stab** is the share of the colossus's full life that one stab took.
- **In co-op on one screen**, the stats are player 1's. Play time and defeated colossi count once.
- **Cutscenes and the pause menu** do not add to distances or climbs. Play time is the clock your save shows.
- **A cheat or another debug tool** stops the counting until the next New Game or load.

## Where the counts are kept

In `aom_stats.ini` (see [Saves and settings](../saves.md)). With any mod on, the counts are kept apart, in
`aom_stats_modded.ini`, and the window says **Modded** (see [Mods](../mods.md)). With the last mod turned off, the usual
counts come back.

The best times of each colossus are in [Records](records.md).

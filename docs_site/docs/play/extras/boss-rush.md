# Boss Rush

The sixteen colossi in order, one after another, in one run.

## Starting a run

Once the game has been cleared, Bonus Material on the title screen has a **Boss Rush** row. It offers four modes,
each with its rules beside it:

| Mode | Rules |
|---|---|
| Normal | Falling ends the run |
| Hard | As Normal, in the game's Hard Mode |
| Co-op | Two players (see [Co-op](coop.md)). The run ends when both players are down, or when one is not revived in time |
| Co-op Hard | As Co-op, with tougher colossi that have extra vital points |

Normal and Hard then open New Game's list, without its Difficulty row: Character and Agro, where there is a choice
(see [Playing as Mono](mono.md#choosing-her)). The co-op modes open co-op's two-player window. Back returns to the
modes.

**Boss Rush**, on the [General](../options.md#general) tab of Options, turns the row off.

## The run

- Each fight is the colossus's Time Attack, and its time counts towards the run. Past the time limit the fight goes
  on, and the timer shows only the time taken.
- Before each fight, the colossus's picture shows over the black screen.
- After each kill but the last, a card shows that fight's time and the run's total so far. It closes after four
  seconds, or on a press.
- A quarter of your health returns as you reach the next colossus, and your grip is refilled. There is no other
  healing.
- **End Boss Rush**, in the pause menu, ends the run.
- [Photo mode](photo-mode.md) does not open during a run.

## Online

In [online co-op](coop.md#online-in-development) the host, whose game has been cleared, starts the run at the title, in Normal or Hard, and the
others' games start the same run by themselves. Up to four players fight each colossus together, by the rules above,
except:

- A player who is down can be revived. One whom nobody revives in time, or who leaves the place of the fight, comes back
  to the same fight with a quarter of their health. One who is down when the colossus falls goes on with the
  others.
- The run ends for all when nobody is left standing. Only the host can start it again for everyone: a player who chooses
  Retry first waits for the host.
- A player who joins later, or comes back, goes to the colossus the others are at.
- When the host ends the run, all return to the title. When another player ends it, the others go on. When the host's
  connection ends, each goes on alone.
- Masks and cloaks can be changed in the window at any time, but Wander or Mono only before a run.
- The times are not kept in the records. Finishing a run still unlocks the restored item.

## The end of a run

Falling ends the run on the game-over screen, which shows the colossi defeated and the time. **Retry Boss Rush**
starts the run again from the start; Quit returns to the title screen.

After the sixteenth colossus, a table compares the run with your best run of the same mode: each colossus's time in
this run and in the best one, the difference, then the totals. A faster run becomes the new best, and the table says
so.

The [Records](records.md) page keeps the best complete run of each mode and the latest run. Finishing a run also
unlocks a [restored item](restored-items.md).

## For modders

Each fight is started through the game's own Time Attack functions, such as `time_attack_search` and
`time_attack_start`, which mods can hook like any other (see the [T](../../reference/functions/t.md) list). With any
mod on, a run's times are kept apart from the player's own and the table says **Modded**.

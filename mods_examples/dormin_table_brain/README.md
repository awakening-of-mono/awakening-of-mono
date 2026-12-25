# dormin_table_brain

`dormin_fight`'s fight with Dormin's behaviour written as data. `brain_table.lua` lists the modes, the motion each
plays and the conditions that move it between them; `colossus.brain(h, table)` lays the table out as the game's own
script records, and the game's script data system runs it every tick, as it runs the sixteen colossi's.

| File | What |
|---|---|
| `brain_table.lua` | The brain: motions, modes, transitions |
| `main.lua` | Entry, spawn, weak points opened two at a time, results, the return |
| `settings.lua` | dormin_fight's settings |

It uses the player's own game files (stage 221) and ships no game data. The table's form and the walk-through:
`docs_site/docs/tutorials/table-brain.md`. With `{"trace": true}` in `data/settings.json` it logs each mode.

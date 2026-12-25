# arena_ruins

A new arena built from the game's own stage pieces, all parts of `SANCTUARY_BLOCK` (stage 386): a floor of 90 of its
carved blocks (`sanctuary_blockA`), each 6 times its size, and four of its standing stones (`sanctuary_poleL`), placed
by `arena.enter`. Dormin's giant form is fought inside it with `dormin_table_brain`'s brain; the player comes back to
where they were afterwards.

| File | What |
|---|---|
| `main.lua` | Entry, the arena, spawn, weak points, results, the return |
| `brain_table.lua` | The brain, as `dormin_table_brain`'s |
| `settings.lua` | The settings |

It uses the player's own game files and ships no game data. The
walk-through: `docs_site/docs/tutorials/arena.md`. With `{"trace": true}` in `data/settings.json` it logs the fight
every 10 seconds.

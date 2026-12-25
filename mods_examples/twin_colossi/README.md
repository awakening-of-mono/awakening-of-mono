# twin_colossi

Two colossi at once: two of Dormin's giant forms, each spawned where `FIGHT.colossi` places it and height-fitted to
the ground there, each with its own brain table (`dormin_table_brain`'s, with its own arena circle), weak points and
life. A twin that falls collapses while the other fights on; the fight ends once both have fallen, or the player has.

| File | What |
|---|---|
| `brain_table.lua` | The brain both twins run, one copy each |
| `main.lua` | Entry, the two spawns, weak points one a stage per twin, results, the return |
| `settings.lua` | dormin_fight's settings |

Twins are made from one object, so they share their weak surfaces: at most 3 points can be lit across both. While
two or more colossi are up, the game's one-boss state (life bar, boss camera, sword light) follows
`colossus.focus()`. It uses the player's own game files (stage 221) and ships no game data. How several colossi run
at once, and the walk-through: `docs_site/docs/tutorials/several-colossi.md`.
With `{"trace": true}` in `data/settings.json` it logs each change of focus. A test switch there,
`"second_group": "mod/name"` (with `"second_feet"` and `"second_stages"`, its feet and its order of points), spawns
the second colossus from an asset group instead: Dormin beside a colossus you imported,
each with its own collision and weak points.

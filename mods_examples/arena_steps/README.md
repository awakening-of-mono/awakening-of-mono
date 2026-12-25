# arena_steps

An arena with a piece made outside the game: `STONE_STEPS`, a stepped stone platform with a climbable wall, built by
`tools/make_arena_gltf.py` and imported with `tools/import_gltf.py --arena`, standing on a floor of the
game's own carved blocks, as in `arena_ruins`. Dormin's giant form is fought beside it with `dormin_table_brain`'s brain.

| File | What |
|---|---|
| `groups/steps` | The platform: its model, collision (with the BSP the game's collision queries walk) and texture, under a new layout object name. Built, not in this folder |
| `main.lua` | Entry, the arena, spawn, weak points, results, the return |
| `brain_table.lua`, `settings.lua` | As `arena_ruins` |

## Building it

The asset group is made with your own copy of the game (`--nico` names its `NICO.DAT`) and is not part of this
folder. In the repository's folder:

```
python tools/make_arena_gltf.py --rise 1.2 steps.glb
python tools/import_gltf.py steps.glb --arena --name STONE_STEPS --nico NICO.DAT --out mods_examples/arena_steps/groups/steps
```

Then copy this folder, with `groups/` in it, into the game's `mods` folder. Without the group the mod still loads and
the game runs as usual; starting the fight shows "The arena did not open", names this step, and goes back to the title.
The log says `Group steps not added: group.json cannot be read`.

The platform is this mod's own; the floor and Dormin come from the player's own game files. The
walk-through: `docs_site/docs/tutorials/arena.md`.

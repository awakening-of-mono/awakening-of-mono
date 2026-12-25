# terrain_pit

One map chip of the open world replaced: chip 31,28 (X -200..-100, Z 100..200, flat grass north-east of the shrine's
bridge) becomes a stone floor at height 0 with a pit 30 across and 6 deep in its middle. The game streams the model in
and out at both detail layers as it does its own chips; while the chip is near, the floor's collision stands and the
game's own ground under the chip is taken out, so the player can stand at the bottom of the pit.

| File | What |
|---|---|
| `groups/pit` | The floor: its model, collision and texture under the layout object `TERRAIN_PIT`. Built, not in this folder |
| `main.lua` | `terrain.replace` once play begins |

## Building it

The asset group is made with your own copy of the game (`--nico` names its `NICO.DAT`) and is not part of this
folder. In the repository's folder:

```
python tools/make_arena_gltf.py pit.glb --chip 31,28 --floor 0 --pit 6
python tools/import_gltf.py pit.glb --arena --name TERRAIN_PIT --nico NICO.DAT --out mods_examples/terrain_pit/groups/pit
```

Then copy this folder, with `groups/` in it, into the game's `mods` folder. Without the group the game runs as usual
with its own ground there; the Mods page shows an error on the mod, whose description has these commands, and the
log says `Group pit not added: group.json cannot be read`.

The floor is this mod's own. The walk-through:
`docs_site/docs/tutorials/terrain-chip.md`.

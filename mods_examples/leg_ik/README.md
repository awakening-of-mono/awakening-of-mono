# leg_ik

An imported fox walks on a slope east of the shrine, its feet placed in several ways in turn: by its motion alone, by the
game's own leg IK, by `colossus.foot_ik`, and by a solver written in Lua. Then it walks across the field. Each part logs
the feet against the ground. The walk-through is the docs site's tutorial *Feet on the ground*
(`docs_site/docs/tutorials/leg-ik.md`).

| Path | What |
|---|---|
| `mod.json` | `"groups": ["leg_fox"]` names the asset group |
| `main.lua` | the parts, one after another, and what they log |
| `ik.lua` | the two-bone solver |
| `import/Fox.glb` | the model: the Khronos glTF sample Fox (Credits, below) |
| `import/fox_map.json` | the importer's map: the Fox's joints onto Dormin's nodes, its animations onto Dormin's motions, and its four legs for the game's own leg IK (`"ik_legs"`) |
| `make_mod.py` | builds `groups/leg_fox` from your own game files (Dormin's form as the template) |

To build: `python make_mod.py` (needs your own NICO.DAT; `--nico` names it). `groups/` is built from your game files
and is never committed or shared. Then copy this folder, with `groups/` in it, into the game's `mods` folder.

`data/settings.json` may choose one part and its length; the start of `main.lua` lists the keys.

## Credits

The Fox model is from the Khronos glTF Sample Models (`2.0/Fox`):

- Low poly fox by [PixelMannen](https://opengameart.org/content/fox-and-shiba), [CC0](https://creativecommons.org/publicdomain/zero/1.0/).
- Rigging and animation by [@tomkranis on Sketchfab](https://sketchfab.com/models/371dea88d7e04a76af5763f2a36866bc),
  [CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/).
- glTF conversion by [@AsoboStudio and @scurest](https://github.com/KhronosGroup/glTF-Sample-Models/pull/150#issuecomment-406300118).

`import/Fox.glb` is the sample unchanged. The import mirrors it into the game's handedness, scales it by 0.26, re-skins it
to at most three influences a vertex, reduces its texture to 256x256 with 256 colours, drops its hip translation keys and
renames its joints to Dormin's.

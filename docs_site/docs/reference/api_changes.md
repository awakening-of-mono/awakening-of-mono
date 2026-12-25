# API changes

The mod API has a number: the game's is at the top of every page here, and a mod names the one it was made for in
`mod.json`'s `api`. The number goes up by one with every break, and the break is listed below under the new number.

- **A break** is a call removed or renamed, or an argument, field or result removed, retyped, made required, or given
  another meaning or default. A new call, a new optional argument or field, or a new result is not a break.
- **A mod made for an older API still loads.** The Mods page names both numbers under it. Read the sections after its
  number for what changed under it.
- **A mod asking for a newer API than the game provides is refused**, naming both numbers.
- **Core** calls keep their name, arguments and results. To change, one is marked **Deprecated** for at least one
  release first: it names its replacement, still works, and writes one line to the mod's log the first time the mod
  calls it.
- **Experimental** calls may change in any release, without a deprecation first; each change is still listed here.
- **Names from the game's code** are outside the promise: cells, struct views and their fields, and the hookable and
  `game.call` function names follow the code's names, and a rename there is not listed.

Each reference page marks every call Core, Experimental or Deprecated.

## API 2 { #api-2 }

The breaks since API 1 (2026-11-10). A mod made for API 1 changes these, if it uses them:

| Call | What changed | What a mod made for API 1 changes |
|---|---|---|
| [`agro.mount`](api/wildlife.md#agro-mount) | `control = "agro"` (Agro's own riding motions driving the mount's gaits) is gone; `control` takes `"motions"` (the default) or `"colossus"` and refuses anything else. The `map` and `gaits` rules that held only with `control = "agro"` went with it | Leave `control` out (`"motions"`: each horse motion plays the character's motion from `map` or `gaits`), or use `"colossus"` with `orient`, `idle`, `walk`, `run` and `keys` (the character's own motion table) |
| [`agro.mount`](api/wildlife.md#agro-mount) | `bridle_fit` is `{x, y, z}`; a fourth number (the reins' length) is refused. The reins run from that point to the rider's hands at any length | Drop the fourth number |
| [`agro.mount`](api/wildlife.md#agro-mount) | `seat` defaults to `"Bone_KOSI"` (was `"Bone_MUNE"`), and `seat_offset` is in the mount's root frame (x to the side, y up, z forward), in the character's model units, scaled with the mount (was the seat node's own frame) | Give `seat = "Bone_MUNE"` to keep the old node, and measure `seat_offset` again |
| [`agro.mount`](api/wildlife.md#agro-mount) | `charge` starts on its `button`, `"l3"` when left out (was the action button) | Give `button` in `charge` for another button |
| [`photo.add_preset`](api/photo.md#photo-add_preset) | `fov` is gone, refused as "a preset has no field 'fov'"; photo mode zooms instead of changing the field of view | Use `zoom`, 0.5 to 4.0 |
| [`ambient.use`](api/ambient.md#ambient-use) | A colossus's name (`"avion"`) is the fog and light drawn at its fight (was the record of the area the colossus is in); the area records are still asked for by square, area number, `"shrine"` or `"here"` | Name the colossus's square (`"H4"`) or area number for the area's record |
| [`colossus.brain`](api/colossus.md#colossus-brain) | A motion's `speed` is the whole walk in world units a second; the animation's own stride is no longer added on top (an old 5.5 ran about 200 a second) | Set `speed` to the walk wanted |
| [`colossus.eye`](api/colossus.md#colossus-eye) | `hold` (seconds angry before calm) defaults to 5, Valus's (was 2); with `sight`, the eye stays calm while the player stands on the colossus | Give `hold = 2` to keep the old time |

Deprecated in API 2, gone in API 3:

| Call | Use instead |
|---|---|
| [`colossus.music`](api/colossus.md#colossus-music) | `music.play(name, {fade = 0})` to start a track at once, `music.stop(fade)` to fade it out. The track is then the mod's own, stopped when the mod is turned off |
| [`water.add`](api/water.md#aom-WaterSurface)'s surface `lake = "hydrus"` | `lake = "pelagia"`, the same lake: the one at G2 is Pelagia's, not Hydrus's. The importer's `aom_water "hydrus"` and `make_arena_gltf.py --style hydrus` likewise become `"pelagia"` |

# @TITLE@

A colossus mod made with `tools/new_colossus.py`. As made, it fights a placeholder: a box quadruped with fur to
climb, fur collars and flank ledges to rest on, a stone head and one glowing sigil on its back. Replace the model with yours and change the brain; everything
else already works.

## Build it

    python make_mod.py

It extracts Dormin's giant form from your own game files as the template, imports `import/@ID@.glb` with
`import/@ID@_map.json` into `groups/@ID@` (the object `@OBJECT@`), then runs the climb check
(`tools/check_climb.py`). `groups/` is made on your machine from your game and is never shared (`.gitignore`). It
needs Python with numpy and Pillow, and finds the game's `tools` folder from here upward (or pass `--tools`). Asset
changes apply when the game starts; Lua reloads in place.

## Files

| File | What |
|---|---|
| `mod.json` | The mod; `groups` lists its asset group |
| `main.lua` | The fight: the title's Custom Colossi entry, travel to the arena, spawn, weak points, the brain, results, the player returned |
| `brain.lua` | The brain in Lua (the default): idle, approach, a head swipe, shaking while held. Edit `STAGES` and the constants |
| `brain_table.lua` | The same behaviour as a table the game's script system runs; set `BRAIN_KIND = "table"` in `main.lua` to use it |
| `settings.lua` | The settings the mod declares (start from, difficulty, glow, shake strength, after the fight) |
| `data/placement.json` | Where the colossus stands (`colossus` x, z, yaw), where you arrive (`player`), the arena (`arena` x, z, r: the brain's home, where its lunges stop), the `trigger` zone that starts the fight, the `ambient_zone` (a circle with a game look's fog and light, `use`, such as `"avion"`: the look at Avion's fight), and the `intro_camera` and `death_camera` spots (each optional). The workbench's Placement tab edits it in the game |
| `data/cutscenes/intro.json` | The intro: a camera cut round the body, played when you walk into the trigger zone. The workbench's Cutscene camera tab makes and edits cuts; a `death.json` beside it plays while the colossus collapses |
| `import/@ID@.glb` | The placeholder model; replace it with yours (same joint names, or change `joints` in the map) |
| `import/@ID@_map.json` | How the importer maps the model onto Dormin's files (below) |
| `make_mod.py` | Builds `groups/@ID@` and checks it |
| `tests/route.json` | A plan for the test pilot (below) |

## The rig

Every colossus takes Dormin's place: your joints become Dormin's nodes, and the Lua names nodes by Dormin's numbers.
The placeholder's joints:

| Joint | Dormin's node | Number | Used by |
|---|---|---|---|
| hips | Bone_KOSI | 0 | the root; body-local places are measured from it |
| spine | Bone_HARA | 9 | the sigil's collision group (`tests/route.json` "points") |
| chest | Bone_MUNE | 10 | |
| neck | Bone_KUBI | 11 | |
| head | Bone_KAO | 12 | the swipe's blow (`HEAD_NODE`) |
| tail_01, tail_02 | Bone_OP_a, Bone_OP_a1 | 47, 48 | |
| front_upper/lower/ankle/tip_L | Bone_JOWA_L, Bone_UDE_L, Bone_HAND_A_L, Bone_HAND_B_L | 14 15 16 17 | 17: a foot |
| front_upper/lower/ankle/tip_R | Bone_JOWA_R, Bone_UDE_R, Bone_HAND_A_R, Bone_HAND_B_R | 31 32 33 34 | 34: a foot |
| hind_upper/lower/ankle/tip_L | Bone_MOMO_L, Bone_SUNE_L, Bone_TOE_L, Bone_TUMASAKI_L | 1 2 3 4 | 4: a foot |
| hind_upper/lower/ankle/tip_R | Bone_MOMO_R, Bone_SUNE_R, Bone_TOE_R, Bone_TUMASAKI_R | 5 6 7 8 | 8: a foot |

Limits: one skinned mesh, triangles only, at most three influences a vertex, rotations only (the root's travel is
dropped; the game stands the body on its feet), the root joint on node 0.

## The map file

`import/@ID@_map.json`, key by key (`tools/import_gltf.py`'s help has the full list):

| Key | Here | What it does |
|---|---|---|
| `about` | text | Read by no tool |
| `files` | Dormin's paths | The template files the import replaces: skeleton, model, collision, and the motion file pattern (`{name}` is the motion's name) |
| `rename` | `{"DORMIN": "@TOKEN@"}` | Dormin's name in every entry the import changes becomes yours, so the object is `@OBJECT@` and loads beside Dormin |
| `scale` | 1.0 | glTF units to model units. The spawn's `scale` (3 in `main.lua`) multiplies again |
| `fps` | 30 | Poses a second the motions are sampled at (the game plays 30 a second at speed 1) |
| `surface` | 2 | Dormin's model surface record your surfaces copy (its texture registers) |
| `surfaces` | fur 2, armor 2, stone 2, skin 1, eye 1 | The record per surface kind, where it differs |
| `default_surface` | fur | The kind of a material that names none |
| `clear_flags` | 2: `0x01000000` | Takes the shadow creatures' mark off Dormin's body record, so your body is drawn solid |
| `textures` | fur, stone, sigil | Each base-colour image as a texture: `image` (the glTF image's name), `index` (Dormin's texture slot it takes; left out: a new slot), `size` (edge in texels, at most 512), `name` (its name in the game: pick one no game texture has; `brain.lua` glows `@ID@_sigil` with the point) |
| `ledges` | true | Convex edges where a top meets a side between two unclimbable surfaces become ledges to hang from. A climber finds a ledge only from the surface the hands hold or the one next to it, so a ledge needs a climbable surface touching it (the climb check reports the ones nothing reaches) |
| `feet` | the four tips | The joints the body stands on, for the import's root report; `main.lua`'s `feet` gives the same as node numbers to the spawn |
| `joints` | glTF joint -> Dormin's node | The rig above |
| `motions` | stand idle, walk walk, back walk, turn_l walk, turn_r walk | Dormin's 15 motion slots: which of your animations plays in each. A slot left out takes the animation of its name, else stand's (`python tools/import_gltf.py --slots` lists the slots and who plays them) |
| `motion_options` | idle and walk loop | Per animation: `loop`, `rate`, `blend_in`, `blend_out`, `ik`, `like` (also settable as the animation's extras `aom_loop` ...) |

Keys the placeholder does not use: `materials` and `nodes` (override a material's or a node's marks), `fur` (fur
shells), `clear_flags`, `ik_legs` and `ik` (the game's leg IK), `motion_options` for more motions. The materials mark
the body through their extras: `aom_surface` (fur, skin, armor, stone, rock, metal, wood, bone, eye), `aom_climb`,
`aom_weak_point` (1 to 12); see `docs_site/docs/authoring-blender.md`.

## The fight's places and cutscenes

`main.lua` reads `data/placement.json` once at start. With a `trigger` zone, the colossus stands still until you walk
into it; without one the fight starts as you arrive. Then the intro plays: `data/cutscenes/intro.json` if it is there,
else a three-second shot from the `intro_camera` spot, else nothing. When the colossus falls, `death.json` plays the
same way, falling back to the `death_camera` spot. Make both in the game with the workbench (developer mode, F12,
**Colossus workbench**: the Placement and Cutscene camera tabs); delete a file to go without it. The `ambient_zone`
(the look of Avion's fight over the arena by default) is off until you uncomment its `ambient.zone` line in `main.lua`.

## Test it

The climb check, on the built group (also run by `make_mod.py`):

    python tools/check_climb.py groups/@ID@ --scale 3

The route test plays the fight through the pad with the test pilot, in the background, and reports each step:

    python tools/route_test.py path/to/@ID@

`tests/route.json` is its route. Its `trigger` is the placement's trigger zone (x, z, radius): the pilot walks into it
and waits out the intro first; change both together. Then it grabs a hind leg from the ground, climbs onto the leg's collar and rests there
until the grip gauge refills, climbs on to the ledge on the flank and rests again, climbs onto the back, steps onto
the sigil and stabs it. A climb drains about 3.5 grip a second (5.2 with the brain's shakes), and standing refills
12 a second, so a new game's gauge (100) needs those rest spots: the leg alone takes it to about 30. The brain holds
still while it is stood on and shakes only after 5 s of holding on (`STAGES` in `brain.lua`). Run it with
`--no-top-up` to play it with the gauge a person has: the placeholder is felled that way with no test aid (the leg
to the collar leaves 32 grip, the leg to the flank ledge 26, the flank to the back 21; each rest refills it to 95).
Two things the route relies on: a `top` step lets go only once the hold is `side` inside the rest spot's edge (the
climb comes up the underside to the rim, where letting go falls), and the climb on from a rest spot is a grab of the
spot underfoot (`rest` with `grab`) after a walk that ends facing the wall to climb. Standing, the stick climbs the
way the player faces; a jump from a rest spot toward the wall bounces off and falls to the ground.
Change the route or the ledges to suit your model. The report gives each step done or failed and why, the stabs, whether the colossus fell
and with which test aids, and whether the story is unchanged; `docs_site/docs/tutorials/route-tests.md` has every
step and what the pilot can and cannot do that a person can. `data/settings.json` here may hold the test switches
`trace` (log each brain state) and `show_surfaces` (the surface overlay, in developer mode).

## Credits

- Model, textures and code: made with `tools/new_colossus.py` (the placeholder). Put your own credits here: who
  made the model, the textures, the motions, and anything you used under a licence.

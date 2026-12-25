# dip_fox

A prototype of an original colossus design: four long stilt legs banded in carved stone and ending in stone spikes,
a long body in red-brown fur with carved stone towers along its back, a carved-stone wolf head with glowing eyes, and a
huge furred tail. It walks up to you, crouches, leaps and smashes its head into the ground where you stood. Get out of
the way; while its head is stuck, its tail runs from the ground up into its rump as a ramp: walk up its broad top onto the back and stab the sigil where the middle
tower broke off, then walk down the neck to the one on its nape, behind the head.

The whole model is written by a script, `tools/make_dip_fox_gltf.py`: no game model and no game image is in this
folder. Its stone, sigils, eyes and fur shells are the game's own textures, named in the model and drawn from your own
copy of the game. **Nobody has looked at it on screen yet: the look needs your eye.**

## Building it

The mod's asset group is made from your own game files and is not part of this folder:

    python mods_examples/dip_fox/make_mod.py [--nico path/to/NICO.DAT]

It extracts Dormin's giant form (the character the model takes the place of) to a temporary folder and imports
`import/dip_fox.glb` with `import/dip_fox_map.json` into `groups/dip_fox` (the object `DIPFOX_P`). Copy the folder
into the game's `mods` folder with `groups/` in it. `--regenerate` writes `import/dip_fox.glb` again from the script;
`--model my.glb` imports another model with the same rig instead (below).

| Path | What |
|---|---|
| `import/dip_fox.glb` | the model, skeleton, materials and motions, written by `tools/make_dip_fox_gltf.py` |
| `import/dip_fox_map.json` | the map the importer reads: joints onto Dormin's nodes, motions onto Dormin's motion names, the fur texture, the fur shells, the ledges |
| `make_mod.py` | builds `groups/dip_fox` from your game files (git ignores `groups/`) |
| `main.lua` | the title entry, the trip to the arena, the spawn (with Valus's stage 217 loaded for the game textures), the fight and its ending |
| `brain.lua` | approach, crouch, leap, head slam, stuck, recover; the two sigils in two stages |
| `tail.lua` | the tail's worm IK, run every pose from `colossus.on_pose` |
| `settings.lua` | the settings (start from, difficulty, glow, shake strength, how long the head stays stuck, after the fight) |

## Rebuilding it in Blender

Open `import/dip_fox.glb` in Blender (File, Import, glTF 2.0). Remodel it as you like and export it as glTF with
**Include, Custom Properties** ticked, then `make_mod.py --model your.glb`. Keep these so the import, the brain and
the tail IK still find their parts:

**The rig.** One armature, one skinned mesh, at most three bone influences a vertex (the import drops the smallest),
rest rotations as you like. Animations change bone rotations only (no translation keys). Sizes are in model units
(the map's `scale` is 1); the mod spawns it at three times that.

| Bones | Parent | Becomes (Dormin's node, number) | Used by |
|---|---|---|---|
| `hips` | none: the root | `Bone_KOSI` (0) | the body's place |
| `spine`, `chest` | `hips`, `spine` | `Bone_HARA` (9), `Bone_MUNE` (10) | the back sigil's group (9) |
| `neck`, `head` | `chest`, `neck` | `Bone_KUBI` (11), `Bone_KAO` (12) | the head sigil's group (12), the slam's head |
| `front_upper_L`, `front_lower_L`, `front_spike_L`, `front_tip_L` | `chest`, then each the last | `Bone_JOWA_L`, `Bone_UDE_L`, `Bone_HAND_A_L`, `Bone_HAND_B_L` (14 to 17) | `front_tip_*` and `hind_tip_*` stand on the ground |
| `front_upper_R` ... `front_tip_R` | the same | `Bone_JOWA_R` ... `Bone_HAND_B_R` (31 to 34) | |
| `hind_upper_L` ... `hind_tip_L` | `hips`, then each the last | `Bone_MOMO_L`, `Bone_SUNE_L`, `Bone_TOE_L`, `Bone_TUMASAKI_L` (1 to 4) | |
| `hind_upper_R` ... `hind_tip_R` | the same | `Bone_MOMO_R` ... `Bone_TUMASAKI_R` (5 to 8) | |
| `tail_01` ... `tail_12` | `hips`, then each the last | `Bone_OP_a`, `_a1` ... `_a6`, `Bone_OP_b1_L`, `_b2_L`, `_b3_L`, `Bone_OP_b1_R`, `_b2_R` (47 to 52, 78, 55 to 59) | the tail IK, base to tip |

A `*_tip_*` bone sits at the spike's point and needs no vertices: the body stands on the lowest of the four. The
numbers are Dormin's node numbers, which the Lua uses (`brain.lua`: `TAIL`, `FEET`, `HEAD`); they do not change
with your model.

**The motions** (glTF animation names, mapped onto Dormin's motions in the map): `idle` (stand), `walk` (walk,
back, turn), `crouch` (squat_start), `jump` (jump), `slam` (atk), `stuck` (squat_loop), `recover` (squat_end),
`death` (whistle) and `dead` (squat_whistle). The brain plays each at 30 frames a second and moves on at a share of
its length: the crouch at 5/6, the slam's impact at 0.35, the slam, the recovery at its end. The death cutscene in
`main.lua` plays `death` (3 s: `DEATH_SECONDS` in `brain.lua`) and then holds `dead`. The jump's height comes from the brain, not the motion; keep the root
above the feet at the jump's start, middle and end as `JUMP_BELOW` in `brain.lua` says, and the head's landing place
as `IMPACT` (the script prints both). The game stands the body on its spike tips (the map's `feet`), so the stuck
tail's tip goes on the ground under the tips, as low as the crouched body: the import's `root stuck` line prints the
height the game will stand it at.

**The materials** (Material Properties, Custom Properties):

| Material | `aom_surface` | `aom_climb` | `aom_weak_point` | `aom_game_texture` | What |
|---|---|---|---|---|---|
| `fur_body` | `fur` | true | | | the body, neck and tail, one surface from the tail over the rump: climbable, with three fur shells; its own base-colour image (red-brown fur, drawn by the script) becomes the texture `dip_fox_fur` |
| `stone_legs` | `armor` | | | `sz_iwa_k5` | the legs' carved bands and spikes |
| `stone_towers` | `armor` | | | `sz_iwa_k5` | the towers; their caps' rims are ledges |
| `stone_head` | `stone` | | | `sz_iwa_k5` | the head, ears and shards |
| `sigil_back` | `skin` | true | 1 | `weak_point_icon_01` | the disc lying on the back where the middle tower broke off, in a ring of stone sloping down to the fur: walked onto |
| `sigil_head` | `skin` | true | 2 | `weak_point_icon_01` | the disc lying on the neck's fur just behind the head (the stuck head is buried nose first): walked to down the neck |
| `eye` | `eye` | | | `boss_eye_a` | the two eyes |

A material with `aom_game_texture` is drawn with that game texture; its colour or image in the glTF is only your
preview. To see the real ones in Blender, export them from your own game:

    python tools/export_game_textures.py --name "sz_iwa_k5" --out ~/aom_game_textures
    python tools/export_game_textures.py --name "sz_fur_a1" --out ~/aom_game_textures
    python tools/export_game_textures.py --name "weak_point_icon_01" --out ~/aom_game_textures
    python tools/export_game_textures.py --name "boss_eye_a" --out ~/aom_game_textures

They stay on your machine; never put them in the mod.

**The fur shells** are the game's grey `sz_fur_a1` times the shells' vertex colour, which the map's `"fur"` block
sets with `"colour"` (`[76, 29, 21]`, the red-brown of the fur image over the shell texture's grey). Give your fur
image a different colour and change it to match: the body's 0x43 (67) times your image's mean colour over 96.8. All four are held by stage 217, which the mod loads with the
colossus (`texture_stages` in `main.lua`); a game texture from another stage needs that stage instead.

**Ledges** are marked by the import on the convex edges where a level top meets a wall between two stone surfaces:
keep the towers' caps square with a lip, and keep every face's normal pointing out.

## State (2026-11-16)

It has run only in headless tests. Nothing has been seen on screen:
the proportions, the fur shells' colour, the stone, the motions and the dust all need a person to look at them. The
slam raises the game's own dust, broken ground and shock ring (Dormin's `MINO_FOOT_DUST`, `GROUND_DEST_BROKEN_16`,
`SHOCKWAVE_ADD` through `colossus.effect`; `SLAM_EFFECTS` in `brain.lua`). Stuck, the body stands level with the
neck bent into the ground, so the rump is low and the tail's top falls from its crest to the ground at 9 to 27
degrees, under the player's 45-degree stand limit: it is walked, not climbed, and the grip refills on it, on the
back and on the neck. The test pilot (`tests/route.json`, `tools/route_test.py --no-top-up`) steps onto the tail's
tip with a jump but has not yet walked it to the top. The head stays stuck 100 s by default (the slider: 30 to
240 s); the workbench's "hold the stuck pose" switch keeps it stuck while you try the climb by hand. On a slope the body leans with the ground, and the brain lowers it after the slam until the
head lies on the ground (`press_head` in `brain.lua`); the tail is laid onto the ground behind it (`tail.lua`).

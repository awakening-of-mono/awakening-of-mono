# Building a colossus from a model

A colossus is more than a body that walks. It has stone plates the player can hang from but not grip, fur to climb,
weak points that glow, eyes, and a way up from the ground. This page builds one from a model that has none of these,
the Khronos glTF sample Fox, and fights it.

The sample is `fox_colossus`, the Stone Fox. It is not in the repository, because its groups hold files of the game;
the script that makes its model is: `tools/make_fox_colossus_gltf.py` makes everything from the Fox's own mesh, the
plates, the mask, the sigils, the eyes and every texture.

!!! note "Core and experimental calls"
    Some `colossus` calls are core and stay as they are; others are experimental and may change in any release. The
    [reference](../reference/api/colossus.md) marks which, and [API changes](../reference/api_changes.md) lists each
    break. The tools and the map file may change between
    releases.

!!! tip "Starting a colossus of your own"
    `python tools/new_colossus.py my_colossus` makes a mod folder that already imports, spawns and can be fought: a
    placeholder model on Dormin's rig names with fur, a stone head and one sigil, its map (every key explained in
    its README), a Lua brain (or a table brain: `BRAIN_KIND` in `main.lua`), settings, a placement file, a test route
    for the pilot, and `make_mod.py`, which builds the group from your own game files and runs the climb check.
    Replace the model with yours and keep going from section 1 here.

## The plan

| Part | What the game is told | How it is made |
|---|---|---|
| Stone plates on the rump, the withers, the shoulders and the crown | `armor`: not climbable, STONE, slippery | the body's own triangles lifted off it, with a rim |
| Ledges along the plates' rims | the edge flag the game hangs the player from | the map's `"ledges": true` |
| Fur on the legs, haunches, flanks, neck, tail and the saddle behind the withers | `fur`: climbable, FUR | the Fox's own triangles and UVs |
| Fur shells over the fur | three see-through layers | the map's `"fur"` block |
| A sigil on the withers and one on the crown | weak points 1 and 2 | discs laid on the plates, `aom_weak_point` |
| A stone mask with two eyes | `stone`, and `eye` | the upper face lifted like a plate, two discs on it |
| A texture for each material | five textures | drawn by the script |
| Feet on the ground | the game's own leg IK | the map's `"ik_legs"` |

The way up is part of the design. The hind legs are fur from the paw, so a paw can be gripped from the ground. The
leg leads up the haunch to the hips, and the hips' front and the saddle behind the withers stay fur. The withers
plate's back rim is a ledge to pull up by, with the back sigil on top. The neck is fur again up to the crown, whose
rim is the next ledge, and the head sigil sits on the crown.

<figure id="fox-parts" class="aom-shot" data-button="top" markdown style="--ratio: 1244 / 700; --pin1: 9% 2% auto 70%; --key1: #ff3232; --pin2: 23.5% 2% auto 78%; --key2: #7882a0; --pin3: 39% 2% auto 76%; --key3: #28c8ff; --pin4: 64% 76% auto 2%; --key4: #ffe128; --pin5: 87% 76% auto 2%; --key5: #ff9628; --pin6: 95% 40% auto 44%; --key6: #3cdc5a">

![The Stone Fox's back seen from above and behind, on bright sand. Plates of mossy grey stone lie on its head, withers and rump, with brown fur between them, and a pale round sigil sits on the withers plate.](../assets/media/docs/learn/fox-parts.webp)
<svg viewBox="0 0 1244 700" aria-hidden="true">
<g><path d="M871 63L512 246"/><circle cx="512" cy="246"/></g>
<g><path d="M970 164L660 293"/><circle cx="660" cy="293"/></g>
<g><path d="M1070 294L950 579"/><circle cx="950" cy="579"/></g>
<g><path d="M298 448L466 374"/><circle cx="466" cy="374"/></g>
<g><path d="M298 609L563 413"/><circle cx="563" cy="413"/></g>
<g><path d="M650 645L800 503"/><circle cx="800" cy="503"/></g>
</svg>

- Sigil, a weak point
- Plate
- Ledge edge
- Grippable half of the rim
- Rim
- Fur

<figcaption markdown>

The Stone Fox from above, standing in sunlight. Its own arena lies in shade, where it looks much darker.

</figcaption>
</figure>

<figure id="fox-surfaces" class="aom-shot" data-button="bottom left" markdown style="--ratio: 1244 / 700; --pin1: 64% 76% auto 2%; --key1: #3cdc5a; --pin2: 44% 79% auto 1.5%; --key2: #7882a0; --pin3: 9% 2% auto 72%; --key3: #ff3232; --pin4: 9% 38% auto 34%; --key4: #965aaa">

![The same view with thin coloured outlines of triangles over the body: green over the fur and along the lower halves of the rims, grey blue over the plates and the mask, red on the sigil, and a little purple on top of the head.](../assets/media/docs/learn/fox-surfaces.webp)
<svg viewBox="0 0 1244 700" aria-hidden="true">
<g><path d="M298 448L490 441"/><circle cx="490" cy="441"/></g>
<g><path d="M170 286L249 140"/><circle cx="249" cy="140"/></g>
<g><path d="M896 63L512 246"/><circle cx="512" cy="246"/></g>
<g><path d="M423 63L238 71"/><circle cx="238" cy="71"/></g>
</svg>

- Climbable
- Slippery
- Weak point, open
- Weak point, not open yet

<figcaption markdown>

The same moment with the [surface overlay](../getting-started/developer-mode.md#checking-a-colossuss-surfaces) on: what
the game reads. A rim has no colour of its own: its lower half is green as the fur is, its upper half grey blue as the
plate is. The overlay does not mark ledges. It shows some lines through the body, so green ones also cross the plates.

</figcaption>
</figure>

## 1. Mark the materials

The importer reads what each part is from its material (see [Authoring a colossus in Blender](../authoring-blender.md)).
The script gives each material the same custom properties a Blender author would:

```python
--8<-- "tools/make_fox_colossus_gltf.py:materials"
```

- `aom_surface` picks the kind. `fur` and `skin` are climbable, `armor` and `stone` are not.
- `aom_weak_point` makes a material's triangles a weak point. The sigils are `skin`, so the sword can strike them and
  the hands can hold them while it does.
- `eye` is drawn with the character's eye surface.

In Blender you do the same with the add-on ([Authoring a colossus in Blender](../authoring-blender.md#the-add-on)):
one material per part, each with its own Base Color image, and its *Colossus surface* panel (Material Properties)
setting the kind, climbable and weak point. The add-on's export keeps the custom properties on.

## 2. Make the plates

A plate is the body's own surface lifted off it. The script picks the triangles by the joint that weighs most on them
and by the way they face:

```python
--8<-- "tools/make_fox_colossus_gltf.py:plates"
```

Each picked triangle is lifted by the plate's thickness. A **rim** of two triangles per border edge joins the plate's
border to the hole it left in the body, so the body stays closed and its collision has no gaps. Every plate corner
keeps the skin weights of the body corner it came from, so the plate bends with the joints under it, as the armour of
the game's colossi does.

<figure id="plate-lift" class="aom-shot aom-diagram" markdown style="--room: 0.7rem; --ratio: 1288 / 470; --phone: 1288 / 360; --pin1: 87% 67.5% auto 2.5%; --key1: #d9534f; --pin2: 87% 35.0% auto 35.0%; --key2: #3a9a50; --pin3: 87% 2.5% auto 67.5%; --key3: #3e8ec7">

<svg viewBox="0 0 1288 470" preserveAspectRatio="xMidYMin slice" role="img" aria-label="Three cross-sections of a back shaped like a roof, 34 degrees on each side, with a plate lifted off it. In the first the plate's sides lean outward over the back. In the second they stand upright and the top is still a roof of 34 degrees. In the third they stand upright and are taller, and the top is flat.">
<path d="M40 320L40 275L226 150L412 275L412 320M458 320L458 275L644 150L830 275L830 320M876 320L876 275L1062 150L1248 275L1248 320" style="stroke-width: 3px; fill: rgba(var(--aom-ink), 0.1)"/>
<g><path d="M101 234L66 183L226 75L386 183L351 234L226 150Z" style="fill: var(--key); fill-opacity: 0.25; stroke: none"/><path d="M386 183H282M308 183A78 78 0 0 1 321 139" style="stroke: var(--ink); stroke-width: 2px"/><path d="M101 234L66 183M351 234L386 183" style="stroke-width: 11px; vector-effect: none"/><text x="400" y="149">34°</text></g>
<g><path d="M519 234L519 172L644 88L769 172L769 234L644 150Z" style="fill: var(--key); fill-opacity: 0.25; stroke: none"/><path d="M769 172H665M691 172A78 78 0 0 1 704 129" style="stroke: var(--ink); stroke-width: 2px"/><path d="M519 234L519 172M769 234L769 172" style="stroke-width: 11px; vector-effect: none"/><text x="789" y="138">34°</text></g>
<g><path d="M937 234L937 88L1187 88L1187 234L1062 150Z" style="fill: var(--key); fill-opacity: 0.25; stroke: none"/><path d="M937 88L1187 88" style="stroke-width: 11px; vector-effect: none"/><text x="1062" y="64">0°</text></g>
</svg>

- Along its normals
- Straight up
- Top levelled

<figcaption markdown>

The withers plate cut across the spine; the thickness is not to scale. **Along its normals:** the rim faces down, an overhang. **Straight up:** the rim is a wall and its top edge a ledge, but the player slides off a top of 34 degrees: the limit is 22.5. **Top levelled:** flat across the spine, it slopes only as the back does, 17 degrees along it.

</figcaption>
</figure>

- **Plates on top lift straight up** (`LIFT_UP`). The rim is then a wall and its top a level edge, like a step of an
  [arena](arena.md) tier. A plate lifted along its normals on a sloping back gets a rim that faces down, an overhang.
- **Give a plate a player stands on a level top** (`LEVEL_TOP`). Plate stone is slippery, and the player treats a
  top steeper than 22.5 degrees as a slope: the withers plate first kept the Fox's gabled back, about 34 degrees each
  side, and a player who landed on it slid off. The script now
  raises each of its corners to the ridge's height at that point along the spine, so the top slopes only as the back
  does (17 degrees). The back rim keeps its 1.2; the side rims grow taller.
- **Side plates lift along their normals**: the shoulders here, and the mask.
- **The thickness decides how the plate plays.** At 0.4 model units and a 3x spawn the rim is 1.2 high, the step an
  arena tier has.
- **Give the climber a hold below the ledge.** The game looks for a ledge among the edges of the surface the hands
  hold and of the surfaces next to it. A rim's top edge belongs to the rim's upper triangle, which does not touch
  the fur, so a climber coming up the fur never finds it. The script makes each rim's lower triangle a material of
  its own, `armor_grip`: the same stone and texture, but climbable. A climber holds it, the upper triangle is its
  neighbour, and the ledge is found. In Blender, select the rim's faces in Edit Mode and press the add-on's **Make the
  lower half grippable**; **Preview ledges** draws in red every ledge no climbable face touches.
- **Leave fur where the player climbs.** The first plan had plates on the outer haunches too. A climber coming up a
  hind leg met their lower rim from below, an overhang of stone with nothing to hold, and stopped there. The haunches
  and the hips' front are fur now, so the way from a paw to the saddle is fur all the way.

## 3. Sigils, mask and eyes

A sigil is a disc 0.04 units above its plate, so it never fights the stone for the same pixels. Its corners are
dropped onto the plate along the plate's mean normal and take the skin of the plate where they land, so each sigil
follows one joint: the back sigil the withers (`Bone_MUNE`, group 10), the head sigil the head (`Bone_KAO`, group 12).
The head sigil shrinks until every corner lands on the crown plate. The mask is lifted like a plate but thinner, and
the two eyes are smaller discs on it.

**Wind a disc to face out.** A collision triangle counts from its front only: a ray from above passes through one
that faces down. The script's first discs faced down, so a player standing on the back sigil stood on the stone
beneath it, and a grab from there found nothing to hold. The script now winds every disc triangle to face along the plate's normal.
A climber can tell which it holds: `colossus.player_on` returns the weak point whose own triangles the grip is on.

The map draws the sigils with the character's eye surface (`"surfaces": {"skin": 1}`). That surface draws additively,
so the black of the sigil texture adds nothing and its pale lines glow over the stone. Each sigil material is
marked as its point's glow (**Weak-point glow**, `aom_weak_texture`), or the mod names the texture for each point
(`colossus.weak_texture`): the game fades it in as the sword's light comes near and flares it when the point is
cleared. `colossus.eye` gives the eyes the colossi's calm and angry colours.

## 4. Textures

Each material has its own base-colour image, and each image becomes its own texture in the game (up to 512 x 512,
256 colours). What the script draws:

- **Fur**: painted into the Fox's own UV layout, a muted grey-brown per body part with darker legs and a lighter
  belly, then strands of noise.
- **Stone**: layered noise with cracks and moss.
- **Sigil**: a pale ring on black.
- **Eye**: a soft glow.

The map gives each texture its size and name:

```json
"textures": [
 {"image": "fur", "index": 2, "size": 256, "name": "fox_colossus_fur"},
 {"image": "eye", "index": 0, "size": 64, "name": "fox_colossus_eye"},
 {"image": "armor", "size": 256, "name": "fox_colossus_armor"},
 {"image": "mask", "size": 256, "name": "fox_colossus_mask"},
 {"image": "sigil", "size": 128, "name": "fox_colossus_sigil"}
]
```

The fur and eye take the character's body and eye slots; the other three get slots of their own.

## 5. Import

The map, `fox_colossus_map.json`, starts as a copy of the plain Fox's, `mods_examples/leg_ik/import/fox_map.json`, which
gives the joints onto Dormin's nodes, the motions, the leg IK and the fur shells. Take out its `"texture"`,
`"materials"` and `"nodes"`: the script's model carries its own materials and weak points. Put in the `"textures"` above
and these three lines, in place of the ones that are there:

```json
"rename": {"DORMIN": "FOXCOL", "ud_fur_a_ita4_min": "leg_fox_fur_shell"},
"surfaces": {"fur": 2, "armor": 2, "stone": 2, "skin": 1, "eye": 1},
"ledges": true,
```

The import replaces Dormin's giant form, so it needs that group from your own copy of the game: the **template**.
In Blender, the add-on's **Make the template from the game** extracts it once into its work folder; by hand,
`python -I tools/extract_mod_assets.py extract --group 136 --object DORMIN_P TEMPLATE_DIR --nico NICO.DAT`. It
stays on your machine and never goes into the mod.

In Blender: import `fox_colossus.glb` (File, Import, glTF), select its armature, and in the sidebar's *Colossus* tab
set **Name** `fox_colossus` and the **Mod folder**, **Open a map** `fox_colossus_map.json`, and press **Export and
import**. The add-on writes the `.glb` and the map into the mod's `import` folder, imports into
`groups/fox_colossus`, and shows the report below. By hand:

```
python -I tools/make_fox_colossus_gltf.py mods_examples/leg_ik/import/Fox.glb fox_colossus.glb
python -I tools/import_gltf.py fox_colossus.glb --map fox_colossus_map.json --template TEMPLATE_DIR --out groups/fox_colossus --nico NICO.DAT
```

The script prints each plate and decal. The import prints each material's kind and where it came from, the ledges,
and each texture:

```
   528 triangles of fur_body: fur, climbable, weak point none
    70 triangles of armor_plates: armor, not climbable, weak point none
    40 triangles of armor_grip: armor, climbable, weak point none
    38 triangles of stone_mask: stone, not climbable, weak point none
    36 triangles of sigil_back: skin, climbable, weak point 1
    36 triangles of sigil_head: skin, climbable, weak point 2
    16 triangles of eye: eye, not climbable, weak point none
collision attributes: 0x3009, 0x403, 0x409, 0x2c19, 0x2c29, 0x2c03
ledges: 34 edges flagged on both halves (armor_plates 56 halves, stone_mask 12 halves)
```

`0x403` is the armour word of the game's own colossi; Valus's plates carry it. `0x409` is the grippable stone of the
rims, and `0x2c19` and `0x2c29` are climbable skin with weak points 1 and 2.

## 6. The fight

The mod spawns `FOXCOL_P` from the group. The setup of the `dip_fox` sample does the same work: it can show the surface
overlay, opens the weak points by the import's tags, sets the eyes, and moves a tail the Stone Fox does not have:

```lua
--8<-- "mods_examples/dip_fox/main.lua:setup"
```

The brain has two stages with one sigil each: the back first, then the head.

## 7. Check it

- **The climb**: `python tools/check_climb.py groups/fox_colossus` (or the import's
  `--climb-check 3`) checks the collision as the game reads it, against the player's own limits: tops too steep to
  stand on, holds so far overhanging that the player hangs by the hands, ledges no hold finds, weak points wound into
  the body or covered, and a way from the ground to each weak point, listed by collision group. For the Stone Fox it
  finds the way to the back sigil (a hind paw, the hips, standing on the withers) and one finding: the head plate
  lies 0.11 over the head sigil's centre, so a player there stands on the plate. That is the sigil the test runs
  reached only with the drop aid. The page [Climbing](../game/climbing.md) lists the limits.
- **The materials**: the import's report above, one line per material.
- **What the game reads**: with developer mode on, `dev.show_surfaces(true)` (or F1, the surface overlay) colours
  every collision triangle by what it does, as in [the picture above](#fox-surfaces). It logs the counts each time
  they change. For the Stone Fox they match the
  import: 568 climbable (the fur and the rims' lower halves), 124 slippery (plates, mask and eyes), and the 72 sigil
  triangles, idle until the fight opens one (36 live, 36 idle).
- **The way up**: grip a hind paw from the ground and climb. The leg, the haunch and the hips' front are fur, so a
  climber reaches the hips and goes on up onto the withers plate's level top, where the back sigil is.
- **The weak point held**: `colossus.player_on(h)` returns the held group and the weak point whose own triangles the
  grip is on (0 beside it). `colossus.weak_state(h, i)` also gives the point's centre as the body is posed.

!!! note "What the test runs show"
    In the sample's own headless test, a climber went from a hind paw up the leg to the hips. Getting on up onto the
    withers plate (about 47 units up at a 3x spawn) is not proven with the Fox's motions playing in full: the test
    reached both sigils by a drop from above, a test aid (the crown also keeps the Fox's sloping head). Two charged
    stabs cleared each, and the Fox fell. Nobody has looked at it on screen yet.

## Credits

The Fox is from the Khronos glTF Sample Models: low poly fox by PixelMannen (CC0), rigging and animation by
@tomkranis (CC-BY 4.0), glTF conversion by @AsoboStudio and @scurest. A mod that ships a reworked model must keep
the credits its licence asks for. The sample's README lists them and the changes made.

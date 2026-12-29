# Authoring a colossus in Blender

!!! note "In progress"
    The material names and the tools may change between releases. The import itself is described in [Formats](formats.md).

A colossus made in Blender (or any tool that exports glTF) is imported with `tools/import_gltf.py`. What each part of
the body does in the game comes from its **material**: whether it can be climbed, what it is made of, and which weak
point it belongs to. You set this in Blender; no code is needed.

The **Awakening of Mono Colossus** add-on does all of it from Blender: it marks the materials, adds the rig, fills the
motion slots, picks the game's textures, and exports and imports the model with one button, showing the import's
report. Without it, everything below works by hand: the custom properties, a map file written in a text editor, and
the import run from the command line.

## The add-on

**Blender 5.3 or later.** The add-on is a Blender extension; it is tested on Blender 5.3.0, the newest release when
it was made (its Python is 3.13).

1. **Download it.** Get `awakening_of_mono-<version>-blender-addon.zip` from the
   [Releases page](https://github.com/awakening-of-mono/awakening-of-mono/releases), and do not unpack it. The Python
   tools it runs are inside.

   To pack it from a checkout instead: `python tools/package_blender_addon.py` writes `dist/aom_colossus-<version>.zip`.
2. **Install it.** Blender, Edit, Preferences, Get Extensions, the menu at the top right, **Install from Disk**, the
   zip. It appears as *Awakening of Mono Colossus*.
3. **Point it at your game.** The first time Blender opens with the add-on (and whenever something is missing) a
   setup window opens by itself: pick your `NICO.DAT` (or the game's folder holding it), check the folders it writes
   to, and it installs Pillow and xxhash at once, showing the progress. **Done** closes it; **Cancel** leaves it for
   later, once a session, and the sidebar's **Set up** button opens it again. The same settings are in the
   preferences; each field has a folder or file picker and says at once whether the path is right:

    | Setting | |
    |---|---|
    | Tools folder (developers) | optional: a checkout's `tools` folder to run instead of the tools bundled with the add-on; picking the checkout's root fills in its `tools` folder |
    | NICO.DAT | `NICO.DAT` from your own copy of the game |
    | Work folder | where the template made from your game goes (default `aom_colossus` in your home folder) |
    | Game textures | where the game's textures are exported for the preview (default `aom_game_textures` in your home folder) |
    | Game assets | where **Import from game** reads the game's models to (default `aom_game_assets` in your home folder) |

4. **Pillow and xxhash.** The tools run with Blender's own Python, which has numpy but not Pillow (the textures) or
   xxhash (the texture export). The setup window installs them once, from the internet, into a folder of the add-on's
   own; the preferences' **Install Pillow and xxhash** does the same and **Check** says what is there.
5. **Make the template.** Every colossus takes the place of Dormin's giant form (its group 136, the game object
   `DORMIN_P`): its skeleton, motion slots and collision groups. The **Make the template from the game** button in the
   3D view's sidebar (the *Colossus* tab) extracts it from your `NICO.DAT` into the work folder. It stays on your
   machine: the add-on holds none of the game's data, and the template never goes into a mod.

Until all are done, the top of the sidebar's *Colossus* tab lists what is missing: the tools, `NICO.DAT`, Pillow and
xxhash, the template.

**Long work runs in the background.** Import from game, Read the game's list, Install Pillow and xxhash, Check, Make
the template, Export game textures, Export and import and Check only each start a tool and return at once: Blender
keeps working, the sidebar's *Progress* panel (and the preferences, for the install) shows the step, a bar, the
latest output and a **Cancel** button (Esc also stops it), and the status bar shows the step. One runs at a time.
When it ends, the panel says what happened (what was imported and where, or why it failed); **Show the log** opens
the whole output, also kept in the text block *aom_colossus log*. The game's list and each asset read from the game
are kept in the *Game assets* folder for your `NICO.DAT`, so the second time is quick. Texture previews load a few
at a time with a plain icon until they are in.

The sidebar's *Colossus* tab works on the selected armature (or the armature of the selected mesh). Its sections
are below, each where its subject is described; **Open a map** fills them from an existing map file, such as a
sample's.

## Marking a material

The add-on's **Colossus surface** panel (Material Properties) sets all of this per material: the kind, climbable
(as the kind, yes or no), the weak point (0 for none), overlay, death mask, weak-point glow, game texture and game
overlay. It writes the custom properties of point 2 below, and nothing else.

Three ways, the later one winning:

1. **The material's name.** Start the name with any of the words below, joined by `_`:
   `fur_climb_back`, `armor_shell`, `skin_weak2_head`. The words are read from the start of the name and stop at the
   first word that is not one of them.
2. **Custom properties on the material** (Material Properties, Custom Properties). Blender exports them to glTF as the
   material's `extras` when **Include, Custom Properties** is ticked in the glTF export settings.

    | Property | Value |
    |---|---|
    | `aom_surface` | one of the surface kinds below, as text |
    | `aom_climb` | `true` or `false` (a Boolean property) |
    | `aom_weak_point` | a weak point number, 1 to 12 (an Integer property) |
    | `aom_overlay` | `true`: the material has a second texture drawn over its base colour (below) |
    | `aom_game_texture` | the name of one of the game's textures, drawn instead of the material's image (below) |
    | `aom_game_overlay` | the name of one of the game's textures, drawn as the second texture (below) |
    | `aom_death_mask` | `true`: the black blood of a colossus's death spreads over this material from the wound. Its triangles are written once more as a death-mask surface, as the game's colossi have them; the stain grows over the material's UV map, so lay the body out once over the 0..1 square |
    | `aom_weak_texture` | `true`: the material's textures (its base colour, then its overlay) are its weak point's glow textures (below); needs `aom_weak_point` |

3. **The import's map file**, for a model you cannot edit: `"materials": { "<material name>": { "surface": "fur",
   "climb": true, "weak_point": 2, "overlay": true, "game_texture": "sz_iwa_k5", "death_mask": true,
   "weak_texture": true } }`. A map can also set these per skeleton node, for the triangles that follow that
   node: `"nodes": { "<node name>": { "weak_point": 1 } }`.

A material with none of these is `default_surface` from the map file (`skin` when the map does not say).

## Surface kinds

| `aom_surface` | Climbable unless `aom_climb` says otherwise | What the game is told |
|---|---|---|
| `skin` | yes | Material SKIN |
| `fur` | yes | Material FUR (the fur of the game's own colossi) |
| `armor` | no | Material STONE (the armour plates of the game's own colossi) |
| `stone` | no | Material STONE |
| `rock` | no | Material ROCK |
| `metal` | no | Material METAL |
| `wood` | no | Material WOOD |
| `bone` | no | Material BONE |
| `eye` | no | Material SKIN, drawn with the character's eye surface |
| `sigil` | no | Material SKIN, drawn as the colossi's weak-point sigils (below) |
| `push_wall` | no | A wall only for a falling player, passed through on foot (no material; ACTION 25, as the colossi's wall collision) |
| `fly_wall` | no | A wall only for a falling, tripping or blown-off player (ACTION 26) |

**Climbable** is what the player can grab. The game lets a hand hold a colossus's surface unless that surface is
marked slippery; every climbable surface of the game's own colossi carries the same two marks the importer writes
(a colossus surface that can be damaged), and every armour plate the slippery one. The material (SKIN, FUR, STONE ...)
is the game's own list of what a surface is made of; it is written as the game's colossi have it, but which sounds or
effects it changes has not been traced yet.

**Advanced.** The material panel's *Collision attribute, advanced* sets the game's own fields of the collision word
over the kind: *Action* (an edge held with both hands, an edge not hung from, a horse slip ...), *Etc* (the sword
bounces off, arrows pass through, a danger floor ...), *Camera option*, *DP*, each named in the panel, or a *Whole
word* written as it is (a weak point still sets its own part). A
colossus imported from the game carries its whole word on each collision material, so a copy of one keeps it.

**How it is drawn**: each kind can take one of the character's own surfaces for its drawing settings (the map's
`"surfaces": { "fur": 2, "eye": 1 }`, by the number of the character's surface; `"surface"` for every other kind; in
the add-on, *Body*).
A material with a base-colour texture is drawn with that texture; one without keeps that surface's own texture (an
eye keeps the character's eye).

Dormin's body surface (record 2) carries the mark of the shadow creatures: what is drawn with it is blurred and
see-through, and glows in the sun. Every body made over Dormin's form, furred or not, a colossus or a mount, takes the
mark off with `"clear_flags": {"2": "0x01000000"}` in the map (in the add-on, *Body*, *Clear flags*). The import warns
when the line is missing.

## Textures

Give each part of the body its own material and its own Base Color image (hair, eyes, body): every image becomes a
texture of its own in the game, and each part is drawn with its material's. Materials that share an image share one
texture. Each texture is made square, 256 x 256 or the image's size if smaller unless the map file says otherwise
(at most 512 x 512; keep the images square and a power of two, 64 to 512, to keep their look), and reduced to 256
colours. The map file can name each texture and say its size
(`"textures"`, [Formats](formats.md)); the import otherwise names them after the output folder.

The character keeps its own texture slots and each texture takes one; when the model has more textures than the
character has slots, the import adds slots for the rest. A material with no image keeps the texture of the surface it
is drawn with, so that slot is not given to another texture.

**How bright the model is.** The import gives every surface the vertex colour 0x43 (67), the middle of the game's own
colossi (25 to 89). It multiplies the texture: 128 would be the texture's own colour, so in full light a texel comes
out at about half its value. The light multiplies that again, so the model is as bright as the game's colossi beside
it when its texture is as bright as theirs.

- **To make a part brighter or darker**, change its Base Color image: the import reads the image, not the material's
  colour factor. Only fur shells have a colour of their own, the map's `"fur"` `"colour"`.
- **Shade comes from the ground.** The game lights a colossus by the ground it stands on, and about half of the
  world's squares are shaded throughout ([Fog and light](tutorials/fog-and-light.md)). A model that looks dark and flat
  in one place may only be standing in shade: look at it on sunlit ground before you change its texture.
- **The size does not matter.** A model spawned at scale 3 takes the sun as strongly as at scale 1 (the game picks the
  light at the middle of its body, so near a place with a light of its own a tall one can still get another).

The colour is written into the model. If its `group.json` has no `"imported"`, an older importer made it: it has half
this brightness, and its sun grows with its scale. Import it again.

## The game's own textures

A material can be drawn with one of the game's textures: the colossi's fur, fur shells, stone, moss and eyes. Your mod
then holds only a reference to it, by name, and the game draws it from the player's own copy of the game. Nothing of
the game's goes into your mod.

**1. Export them for the preview.** In the add-on, *Game textures*, **Export game textures** (a model's name, such as
`minotaur_A`, or empty for all of them). It runs `tools/export_game_textures.py`, which writes the game's textures as
PNG images from your own copy of the game, with an index of their names:

```
python tools/export_game_textures.py --model minotaur_A --out ~/aom_game_textures
```

| Option | Keeps |
|---|---|
| `--model` | the textures a game model draws (`minotaur_A` or `Valus`, `dormin_A`, `knight_A`, ...: part of the name) |
| `--name` | names matching a pattern (`"sz_fur_*"`) |
| `--kind` | `fur_shell`, `fur`, `stone`, `overlay` (moss, dirt, cracks), `eye`, `glow`, `skin`, `other`: a guess from the names of the textures and of the parts that draw them |
| `--stage`, `--group` | the textures a stage or a group holds |
| `--index-only` | the index without the images |

Without `--out` they go to `aom_game_textures` in your home folder. `index.tsv` (and `index.json`) lists each texture's
name, size, kind, the stages that load it and the game models that draw it. The images are the game's: keep them on
your own machine; the tool will not write them into a mod's folder.

**2. Use one in a material.** In the add-on, *Game textures* lists the index (name, kind, size and the stages that
hold it, with a preview; filter by name, model or kind). Select a texture and press **Base colour of the active
material** (or **Overlay**): the material gets `aom_game_texture` (or `aom_game_overlay`) and, for the base colour,
the exported image as its Base Color, linked from the textures folder and never packed into the `.blend`. By hand: use
the exported image as the material's Base Color, so you see it while you work, and set `aom_game_texture` to its name
(the file name without `.png`). The import does not take the image: it writes the name. The image's UVs are the
material's; the game's textures repeat, so UVs past 0..1 tile it. For a second texture (moss, dirt), lay a second UV
map out and set `aom_game_overlay` instead of `aom_overlay`; an Occlusion image for the preview is optional and is
not taken either. For fur shells, the map's `"fur"` block takes `"texture": {"game": "sz_fur_a1"}` in place of a
texture of its own.

**The preview image stays on your machine.** A `.glb` embeds every image its materials use, so a glTF exported by
hand carries the game's image you previewed with, and a mod that ships its `.glb` would ship it. The add-on's export
replaces each such image (any image a game-texture material draws, and any image named as a game texture) with a
flat grey placeholder before the file is written into the mod, then checks that no image left in the file matches
one in your game textures folder, by its pixels. A material that is not drawn with a game texture but uses a game
image as its own texture is refused: the import would put the game's pixels into the mod. Exporting by hand, do not
ship the `.glb`, or replace the preview images first.

**3. Load the stage that holds it.** The game finds the texture by its name among what it has loaded. The import
prints, for each one, the stages that hold it:

```
game texture sz_hn_bone_01_b: 128x128 PSMT4 in a new slot 3, drawn by bone_plates; the game resolves it by name from a loaded group: one of stages 217 (groups 2191) loaded first: colossus.spawn texture_stages
```

and the mod loads one of them with the colossus:

```lua
colossus.spawn { group = "mine", x = 150, z = -234, scale = 3, texture_stages = { 217 } }
```

The stage loads before the colossus and stays until it is gone. A stage is a whole colossus's or area's data (3 to 11
MB); pick the one stage that holds all the textures you use, and prefer textures of one colossus. Without it the
part is drawn with no texture at all, and nothing says so: if a part looks flat, check `texture_stages`. The add-on
proposes it: *Game textures* lists the game textures the colossus uses and the one `texture_stages = { N }` that holds
them all, and the import's report gives the same line.

Useful textures (all 4-bit, 16 colours):

| Kind | Name | Size | Stage (one that holds it) | What it is |
|---|---|---|---|---|
| fur shell | `sz_fur_a1`, `sz_fur_a2`, `sz_fur_a3` | 128 | 217 (Valus) | the three fur shell layers, inner to outer: grey strands in the alpha |
| fur | `sz_fur_a_sita` | 64 | 217 | the dark fur base under the shells |
| fur | `sz_fur_a_ita3_min`, `sz_fur_a_sakai` | 128, 64 | 217 | strand cards (fins) and fur edges |
| stone | `sz_iwa_k5` | 128 | 217 | the colossi's weathered stone armour |
| stone | `hw_sekkai_mip` | 256 | 219 | pale limestone |
| bone | `sz_hn_bone_01_b` | 128 | 217 | Valus's bone |
| moss, dirt | `sz_yogore_a`, `sz_shadow_c`, `sz_ware_k_b` | 64, 64, 128 | 217 | dirt, shading and cracks: second textures |
| eye | `boss_eye_a` | 64 | 217 | the colossi's glowing eye (white, use `aom_surface` `eye`) |
| eye | `sz_eye_b3_bk_min` | 64 | 217 | the dark eye socket |
| glow | `weak_point_icon_01` | 128 | 217 | a weak-point sigil |

The index has the rest, with every stage that holds each one.

## Moss, dirt and wear

The game's stone and armour carry a second texture (moss, dirt, scratches, cracks) drawn over the base colour in a
second pass, with UVs of their own.

<figure id="moss" class="aom-panels" markdown style="--ratio: 800 / 680; --columns: 3">

- **Base colour**

    ![Pelagia's foreleg: bare brown and white bone, scaled skin and stone bands.](assets/media/docs/learn/moss-base.webp)

- **Overlay alone**

    ![The same leg in plain grey with patches of moss and, on the skin, scales; between them nothing is drawn.](assets/media/docs/learn/moss-overlay.webp)

- **Both**

    ![The leg as the game draws it, the moss lying in patches on the bone.](assets/media/docs/learn/moss-both.webp)

<figcaption markdown>

Pelagia's foreleg. The overlay's alpha is its shape: grey is where it is clear and the base shows.

</figcaption>
</figure>

To give a material one:

1. Add a second UV map to the mesh (Object Data Properties, UV Maps) and lay the overlay out on it.
2. In the material, connect the overlay image to the **Occlusion** input of a **glTF Material Output** node group
   (Add, Group, glTF Material Output), through a **UV Map** node set to the second UV map. The glTF export writes
   it as the material's occlusion texture on the second UV set.
3. Set `aom_overlay` to `true` on the material.

The overlay becomes a texture of its own like any other image (the map's `"textures"` can name it and set its size),
and the part is drawn in two passes: the base colour, then the overlay blended over it by the overlay's alpha (where
the alpha is 0 the base shows). Materials without `aom_overlay` import exactly as before, whatever their occlusion
texture.

The overlay image's **Extension** (in its Image Texture node) is how it wraps, as the game's do: *Repeat* tiles it,
*Extend* stops it at its edge (the game's shadow and dirt layers stop at their edge in one or both directions).
*Mirror* is refused: the game cannot draw it.

## Fur

The game's furred colossi draw their fur as three see-through layers ("shells") a little above the skin, each
showing a scatter of strands that thins outward.

<figure id="fur-layers" class="aom-panels" markdown style="--ratio: 960 / 590">

-   **Bare skin**

    ![Phaedra's lower back close up: smooth dark skin behind a few stone plates.](assets/media/docs/learn/fur-skin.webp)

-   **One layer**

    ![The same place with one layer: the skin has a fine grey grain and its outline is a little higher.](assets/media/docs/learn/fur-1.webp)

-   **Two layers**

    ![With two layers: lighter strands show and the outline begins to break up.](assets/media/docs/learn/fur-2.webp)

-   **Three layers**

    ![With all three layers: thick grey fur, bright at the tips, with loose strands along the outline.](assets/media/docs/learn/fur-3.webp)

<figcaption markdown>

Phaedra's lower back with her fur added a layer at a time: a Blender render from the game's own files, brightened,
without her loose tufts. The layers sit about 0.04, 0.10 and 0.17 units above the skin, and strands cover 38, 15 and 8%
of them.

</figcaption>
</figure>

The map file's `"fur"` block adds them to every `fur` material:

```json
"fur": {"shells": 3, "length": 0.16, "record": 0,
        "texture": {"index": 1, "file": "nto/ud_fur_a_ita4_min.nto", "size": 256, "name": "my_fur_shell"}},
"clear_flags": {"2": "0x01000000"}
```

| `fur` field | Default | |
|---|---|---|
| `shells` | 3 | How many layers (the game's colossi have 3) |
| `length` | 0.16 | How far out the last layer sits, in model units (0.15 to 0.25 on the game's big colossi) |
| `record` | 0 | The character's surface that draws the layers: one drawn see-through and lit (Dormin's beard, 0) |
| `texture` | | The character's texture slot the layers use (no model texture takes it), its file (optional: that slot's), size and a name of its own. The layers take the base-colour texture of the textured material they cover with the most triangles, with strands scattered in its alpha, and lie still on it. Or `{"game": "sz_fur_a1"}`: the game's own shell texture, moving as the game's does (of its fur only Dormin's beard sways), no slot of the character's taken |
| `coverage` | 0.75, 0.5, 0.25 | The share of texels drawn as strands, first layer to last |
| `tint` | 0.75, 0.875, 1 | How bright each layer is, inside to outside |
| `materials` | every `fur` material | Material names to cover instead |

The skin under the layers must draw before them, which the `clear_flags` line sees to
([How it is drawn](#surface-kinds)).

A player can have **Colossus Fur** on Enhanced (see
[Thicker colossus fur](play/enhancements.md#thicker-colossus-fur)), which draws these layers as eight finer ones. It
takes a mod's fur when the shell texture's name has `fur` in it and the layers lie 0.008 to 0.25 units apart; other fur
is drawn as it is. Look at yours with both choices: a coarse shell texture can look lumpy on Enhanced.

In the add-on, *Fur shells* holds the block (tick it in the header), and *Body*, *Clear flags* the `clear_flags`.
`colour` is the shells' vertex colour: with the game's grey shell texture `sz_fur_a1` it is the body's 0x43 (67)
times your fur image's mean colour over 96.8, which **From the fur image** works out from the Base Color image of the
fur material with the most faces.

## Weak points

`aom_weak_point = n` marks the material's triangles as weak point *n*. The mod then opens it by that number:

```lua
colossus.weak_define(h, n, { part = n })
```

A weak point can also be named by skeleton node in the mod itself (`groups = {...}`), with no mark in the model.

**A glowing mark.** Draw the mark as a part of its own over the weak point, a little above the body, with a material
of kind `sigil` and its own image named in the map's `"textures"`. It is drawn as the game's sigils are: glowing,
unlit, after the body. A sigil can have a second image, a soft glow around the mark as the game's have, the way any
material gets an overlay (`aom_overlay`, the image on the second UV map, above); it is added on top as the mark is.
Tick **Weak-point glow** in the material's *Colossus surface* panel (`aom_weak_texture`): the material's textures, its
image and its overlay (or the game textures it names), become the point's glow textures, and the game shows the mark
only while the sword's light is near, and flares it and fades it out once the point is cleared, the last one too. The
import writes them into the group (`group.json` `"weak_textures"`, and the report's `weak_textures`), and every
colossus of the group gets them when it spawns. A point takes at most four textures, from all its marked materials.
The mod can name others for a point, which replace the model's from then on, or clear them with `{}`:

```lua
colossus.weak_texture(h, n, { "my_sigil", "my_sigil_glow" })
```

## Ledges

The player hangs only from edges marked as ledges, as on the stone armour of the game's colossi. Add `"ledges": true`
to the map file and the import marks them: in the rest pose, every outer edge where a top (a face tilted at most
about 45 degrees from level) meets a side (60 degrees or more), between two faces that cannot be climbed (`armor`,
`stone` and the other hard kinds). A raised plate with a rim round it gets a ledge along every level stretch of its
rim; fur and skin, which the player grips anywhere, get none. The import prints how many it marked, per material:

```
ledges: 34 edges flagged on both halves (armor_plates 56 halves, stone_mask 12 halves)
```

The edges follow the body as it moves, since they are part of its collision. Keep the faces' normals pointing out:
an edge whose faces point inward reads as an inner corner and gets no ledge.

A climber finds a ledge only on the surface the hands hold or on one next to it. Under a rim, give the climber
something to hold that touches the face with the ledge: in `fox_colossus` the lower triangle of each rim is a
climbable stone material (`aom_surface` `armor`, `aom_climb` true) drawn with the plate's texture. Give a plate the
player stands on a level top: the player stands from a hold or a landing only on a top under 22.5 degrees, and
slippery stone steeper than that throws the player off. `tools/check_climb.py` (below) lists the ledges no hold
finds.

In the add-on, *Body*, **Ledges** is the map's `"ledges"`, and **Preview ledges** draws in the 3D view the edges the
import will mark, in the rest pose, by the import's own rule: yellow, or red where no climbable face touches either
of the edge's faces (a climber never finds that ledge). In Edit Mode, the *Colossus surface* panel's **Make the lower
half grippable** gives the lower triangle of each selected wall a climbable copy of its material
(`<material>_grip`). A wall is one four-sided face or, as in every imported `.glb`, two triangles: select both. The
status bar says which faces were left alone and why.

<figure id="ledge-pair" class="aom-panels" markdown style="--ratio: 960 / 640">

-   **Plain rims**

    ![The Stone Fox from the side, its stone plates in grey on green fur. Almost every ledge along the plates is red.](assets/media/docs/learn/ledges-before.webp)

    38 ledges, 6 of them within reach.

-   **Lower halves grippable**

    ![The same view. The lower triangle of each rim face is blue, and the ledges along the plates are yellow. A few on the mask stay red.](assets/media/docs/learn/ledges-after.webp)

    34 ledges, 30 within reach.

<figcaption markdown>

The Stone Fox's ledges: yellow within a climber's reach, red where no climbable face touches them; blue marks the rim
triangles that can be climbed. Drawn from the add-on's own rule, not a screenshot of it. The first picture is the
finished model with those triangles counted as not climbable.

</figcaption>
</figure>

## Eyes

A material of kind `eye` is drawn as the colossi's eyes are: see-through and glowing, after the body. Give it an image
of its own named in the map's `"textures"` (white or light, as the colossi's eyes are), and the mod turns its colour
the way the colossi's change: dark until the colossus first sees the player or the player climbs on, then
brightening to calm over 3 seconds; angry when struck or attacking, back to calm after a while; off (black) once it
has lost the player, but calm for as long as the player is on it; and dark for good, over 3 seconds, once the
colossus's life is gone. A second colossus (a part, a twin) can take its eye colour from the first with `follow`.

```lua
colossus.eye(h, "calm", { texture = "my_eye" })
```

The colours and the times are options of `colossus.eye`.

## The rig

The model's joints map onto the template's nodes, Dormin's 79 (`Bone_KOSI`, the root, ... `Bone_OP_a1` ...): the map's
`"joints"`, by name. Your rig can keep its own bone names and map each one, or use the template's.

<figure id="dormin-joints" class="aom-shot aom-numbered" markdown style="--ratio: 1288 / 1173; --key1: #ffd040">

![Dormin seen from the front, a dark horned giant resting on one knee on pale ground, his arms reaching down. Ten numbered dots mark joints: the root, the chest, the head, the left eye, three on the left hind leg and three down the left front leg.](assets/media/docs/learn/dormin-joints.webp)
<svg viewBox="0 0 1288 1173" aria-hidden="true">
<g>
<circle cx="619" cy="632"/><text x="619" y="632">0</text>
<circle cx="787" cy="1082"/><text x="787" y="1082">2</text>
<circle cx="564" cy="913"/><text x="564" y="913">3</text>
<circle cx="630" cy="995"/><text x="630" y="995">4</text>
<circle cx="641" cy="536"/><text x="641" y="536">10</text>
<circle cx="686" cy="397"/><text x="686" y="397">12</text>
<circle cx="922" cy="428"/><text x="922" y="428">14</text>
<circle cx="1158" cy="695"/><text x="1158" y="695">15</text>
<circle cx="1114" cy="1071"/><text x="1114" y="1071">16</text>
<circle cx="763" cy="334"/><text x="763" y="334">29</text>
</g>
</svg>

- 0: `Bone_KOSI`, the root
- 2: `Bone_SUNE_L`, left hind shin
- 3: `Bone_TOE_L`, left hind foot
- 4: `Bone_TUMASAKI_L`, its tip
- 10: `Bone_MUNE`, chest
- 12: `Bone_KAO`, head
- 14: `Bone_JOWA_L`, left front upper leg
- 15: `Bone_UDE_L`, left front lower leg
- 16: `Bone_HAND_A_L`, left front foot
- 29: `Bone_EYE_L`, left eye

<figcaption markdown>

Ten of Dormin's 79 nodes, by number. His left is on the right of the picture. The left hind leg is folded under him, so
3 and 4 lie behind the knee, 2. The picture is brightened.

</figcaption>
</figure>

**Add colossus rig** (the add-on's sidebar) builds an armature from the template made from your game: every bone
named as a template node, at Dormin's rest pose, the lowest point of the body on Blender's ground. Model the body
round it and skin it. The add-on fills *Joints* (each bone to the node of its name) and *Body*, *Feet* (the four
tips). *Joints* lists every row with what the node is used for (the root, the trunk, the legs the leg IK takes, the
feet, Dormin's tentacles that are free for a tail); **Joints from bone names** adds a row for every bone named as a
node. Only the joints you weight need rows; the other nodes stay, zero length.

| | |
|---|---|
| Choice | The rig is built on first use from **your own copy of the game** (Dormin's real skeleton and rest pose), on your machine; the add-on ships no game data. The other way, a generic four-legged layout with only the node names, was not taken: it needs no game data but fits the template less well |

A node with no parent of its own in the template other than the root (Dormin's `Bone_HARA`) is put under
`Bone_KOSI` in the rig: the import needs every mapped joint to have a mapped joint above it.

The rig is for fitting, and the export writes only **your own** bone positions, never Dormin's:

- An export whose rest pose is still Dormin's is refused, with a message: the rig as it was added, or moved, turned
  or scaled as a whole. Fit the bones to your model in Edit Mode first.
- A bone your model uses (it has weights, a motion moves it, it is a foot, an IK leg or the root) that still sits
  where Dormin's does is refused by name: fit it too.
- A bone nothing uses that you left where Dormin's is goes out of the exported `.glb` and out of the map's
  `"joints"`; its node stays the template's, zero length. The report's *Export* rows list them.

## Motions

Every action you export (each glTF animation) becomes one motion of the colossus, **named by the action's name**. A
mod plays it by that name: `colossus.motion(h, "slam_windup_long")`, a table brain's `motions`, a cutscene step's
`motion`. Name actions with letters, digits and `_` (no spaces, at most 63 characters); `rest` is taken.

The add-on's *Motions* lists each slot with an action to fill it and, read from the importer's slot table
(`python tools/import_gltf.py --slots`), whether it loops, whether it is additive, whether the mod host plays it by
name (an empty one of those is marked), and who plays it. Below the slots, every action of yours is listed as the
named motion it becomes, with the slots it fills and its options (loop, leg IK, rate, `like`, blend in and out),
which the panel writes as the action's custom properties. The game's own actions (Import from game) are not listed.

The game and the mod host also play some motions **by the character's own names**, the slots. Give each slot one of
your actions in the map file; a slot you leave out takes the action of the same name, else the rest pose (an
additive slot) or the one `stand` plays:

```json
"motions": { "stand": "idle", "walk": "prowl", "squat_start": "sit_down", "squat_loop": "sit_loop",
             "add_common_reaction": "rest" }
```

| Slot | Who plays it | Loop |
|---|---|---|
| `stand` | the game when the colossus appears; the mod host's fallback loop | yes |
| `squat_start`, `squat_loop` | `colossus.collapse` (then held) | `squat_loop` |
| `add_common_reaction` | `colossus.shake` by default; the game's own control rows (additive) | |
| `add_magic_reaction`, `add_tentacle` | the game, layered (additive) | `add_tentacle` |
| `walk`, `back`, `turn_l`, `turn_r`, `atk`, `jump`, `whistle`, `squat_whistle`, `squat_end` | the brains of the samples by these names; the game's own control rows | `walk`, `back` |

`atk`, `whistle` and `squat_whistle` also run the character's object animations (Dormin's: its breakable floor
pieces, its breath with damage), as your own actions do not. An additive slot holds whole poses near the rest pose,
not differences from it. The old names keep working: a brain that plays `stand` or `atk` plays the action you gave
the slot.

**Options per motion**: custom properties on the action (exported as the animation's `extras` when **Include, Custom
Properties** is ticked), or the map's `motion_options`, which wins:

| Property | Map key | |
|---|---|---|
| `aom_loop` | `loop` | `false`: played once and back to the loop before it (default `true`) |
| `aom_rate` | `rate` | speed, 1 = the game's 30 poses a second |
| `aom_blend_in` | `blend_in` | frames blended in from the pose before |
| `aom_blend_out` | `blend_out` | frames a one-shot blends back into the loop |
| `aom_ik` | `ik` | the game's leg IK on or off for it ([below](#legs-that-fit-the-ground)) |
| `aom_like` | `like` | a slot whose game settings it copies (its sounds and play settings), default `stand`'s |
| `aom_look` | `look` | `false`: while it plays, `colossus.look_at`'s gaze lets go of the head, so the motion's own neck and head show (default: the gaze, when the mod turns it on, aims the face on top of the motion) |

```json
"motion_options": { "slam_windup_long": { "loop": false, "blend_in": 6, "blend_out": 12 },
                    "prowl_fast": { "rate": 1.5 } }
```

What a mod passes to `colossus.motion` wins over these.

**A loop's last frame must repeat its first**: the game plays a loop from the first pose to the last and starts
again, so a last pose that differs jumps. The import checks every loop:

```
seam walk (Walk): last pose off the first by 6.77 degrees at Bone_UDE_L
SEAMS: back 6.8, walk 6.8, Walk 6.8 (a loop's last pose must repeat its first; loop = false makes it a one-shot)
```

It also prints one `slot` line per slot (the action it plays and who plays it), `MISSING_SLOTS` (slots you left out),
and `additive` lines for an additive slot far from the rest pose.

## Legs that fit the ground

A colossus's motions are made on flat ground. Name its legs in the map file and the game's own leg IK, the one its
four-legged colossi use, puts each foot on the ground under it in the motions you choose:

```json
"ik_legs": [
  ["b_LeftLeg02_016", "b_LeftFoot01_017", "b_LeftFoot02_018"],
  ["b_LeftUpperArm_09", "b_LeftForeArm_010", "b_LeftHand_011"]
],
"ik": { "spawn_scale": 3, "motions": ["stand", "walk", "back", "turn_l", "turn_r"] }
```

In the add-on, *Body*, *Leg IK* takes each leg's bones, and **IK options** the `"ik"` block.

Each leg is three joints from the body down, by their Blender (glTF) names or the target's node names: the **upper**
joint, the **lower** joint (the knee or elbow that bends) and the **foot**. Each must be the parent of the next. Pose
the rest pose with every named knee a little bent: the import takes the bend's direction from it, and a straight
leg is refused. The foot lands where its lowest vertices are in the rest pose (the import puts a marker there).

A leg may name a fourth joint, the **toe**, below the foot, as the game's lion colossus has its claws. The knee and the
hip still do the bending and the foot rides along; after that the toe turns to lie on the ground's slope, and the
marker goes under the toe. The Fox's hind legs are named this way:

```json
["b_LeftLeg01_015", "b_LeftLeg02_016", "b_LeftFoot01_017", "b_LeftFoot02_018"]
```

| `ik` field | Default | |
|---|---|---|
| `motions` | every motion but the rest pose | The motions whose feet fit the ground, by motion or slot name; a motion's own `ik` option wins |
| `spawn_scale` | 1 | The `scale` the mod spawns the colossus at: the ground is searched in world units |
| `ray_up`, `ray_down` | the longest leg, twice it (times `spawn_scale`) | How far above and below the foot the ground is searched |
| `name` | from the output folder | The name of the two definitions the import adds |
| `ground_list` | 3 | Which of the game's collision lists the feet search for the ground (3 holds the terrain and not the colossus in the field it was measured in) |

The game's solver bends each knee about one axis only. A motion whose knees also twist keeps only the bend while the
foot is fitted; the import prints how far each motion's knees turn off that axis. `colossus.game_ik(h, false)` turns
the fitting off in the mod and `colossus.game_ik(h, true)` back on.

**Which leg IK to use.** There are three ([Feet on the ground](tutorials/leg-ik.md)):

- `ik_legs` here, the game's own: no code, runs inside the game's pose as for its own colossi, and every foot lands
  on its own ground. The body stays at the height the mod puts it: on a slope, lower it (by default it stands on its
  highest foot, and a leg cannot reach further than straight).
- `colossus.foot_ik`, one call in the mod: also lowers the body onto the lowest ground under the feet, and keeps a
  lifted foot lifted. Pick it for a colossus without `ik_legs` data, when the body should drop on slopes, or when the
  feet should stay planted while the body moves (`plant`): the game's own leg IK puts each foot on the ground under
  where the motion holds it, so a moving body drags its feet.
- Your own solver in `colossus.on_pose`: for legs that are not two bones, or rules of your own.

Use one of them at a time on a colossus.

## Chains: hair, tails and hanging things

A run of bones can swing on its own, through the game's cloth simulation (the one that moves Wander's mantle and
Agro's long chains): the first bone stays where the motion puts it, the bones below it lag when the body moves, hang
under gravity and come back toward the motion's pose. Mark the run on its first bone: select it, and in *Bone
Properties* tick the **Colossus chain** panel, pick its **Last bone** and set the values you want (-1 keeps the
default). The panel keeps them in the bone's custom property `aom_chain`, and the add-on's export writes it into the
joint whatever your Blender version's glTF exporter does with bone properties. Colliders go in that property by hand
(a list `colliders` in the group) or in the map file, which also takes whole runs:

```json
"chains": [
  {"from": "b_Tail01", "to": "b_Tail06", "stiffness": 0.5, "gravity": 1,
   "colliders": [{"from": "b_Hips", "to": "b_Spine02", "radius": 0.8}]}
]
```

`to` is the run's last bone; each bone from `from` down to it must be the parent of the next. The map's entry wins
over a bone's own property for the same first bone. Every other field is optional:

| Field | Default | |
|---|---|---|
| `nodes` | one a bone, one for the tip | Simulated points along the run, 2 to 64 |
| `pull` | 0.1 | How strongly the run is pulled toward where the motion puts its tip |
| `stiffness` | 0.2 | How far down the run that pull reaches: higher keeps the motion's line, lower lags and swings longer |
| `damping` | 0 | 0 to 1: the share of its speed a point loses each step |
| `gravity` | 1 | Gravity's share |
| `wind` | 0.2 | The game wind's share |
| `colliders` | none | Up to 16 capsules from one joint to another, `radius` in model units: the run is pushed out of them |

The defaults are Agro's long chains, the game's own. The import writes the runs into the group, and every colossus
spawned from it gets them; in Lua `cloth.chains(h)` lists them and `cloth.chain_set` changes their values
([Cloth and chains](tutorials/cloth-chains.md)). The simulation keeps each point no further than its share of the
run's length from the one above, so a run lies along a line between its first joint and its pull point, bent only by
gravity, the swing and the colliders: a run the motion keeps folded (a bent knee) straightens.

## Root height

The motions keep every joint's rotation, not the root joint's movement: the game moves the colossus itself. The mod
spawns it with the nodes it stands on (`colossus.spawn` `feet`), and every moment the game puts the lowest of them on
the ground, plus the spawn's `clearance`. So the body's height comes from its feet:

- **Crouch, squat, lie down** as you would in Blender: move the root (the hips) down and keep the feet on the ground.
  The feet hold their place under the root, so the game stands the body as low as you made it.
- **Keep the feet on the ground** in every frame where the body stands. A foot under Blender's ground lifts the whole
  body in the game by that much; a body with every foot in the air (a jump) is put back down on them.
- **Lying on the belly**: the feet still decide. Keep the lowest foot level with the belly, or the body sinks into the
  ground or floats over it.
- **Leaps and forward travel** are the mod's: walk on the spot and move the colossus with `colossus.move`; fly a leap
  with `colossus.place` and a `y` (the game stops standing it on its feet until the next `place` without one).

<figure id="root-height-pairs" class="aom-panels" markdown style="--ratio: 900 / 470">

- **Feet on the ground**

    ![Two wolves of boxes stand side by side on a ground line, legs straight, at the same height.](assets/media/docs/learn/root-level.webp)

    Root at 6.00 in both.

- **Crouch**

    ![Both wolves crouch on bent legs with their feet on the ground, at the same height.](assets/media/docs/learn/root-crouch.webp)

    Root at 4.43 in both: the feet hold.

- **One foot below ground**

    ![Left, a crouching wolf with one straight front leg that goes into the ground. Right, the same pose lifted until that foot stands on the ground and the other three hang.](assets/media/docs/learn/root-sunk.webp)

    4.43 in the file, 6.00 in the game.

- **Jump**

    ![Left, a wolf with tucked legs in the air. Right, the same pose standing on the ground.](assets/media/docs/learn/root-jump.webp)

    7.43 in the file, 4.43 in the game.

<figcaption markdown>

Left in each picture, the pose in your file; right, where the import works out that the game will stand it. The right
halves are drawn from the import's `root` lines, which give the numbers; they are not frames of the game.

</figcaption>
</figure>

Name the same nodes in the map file (`"feet": ["front_tip_L", "front_tip_R", "hind_tip_L", "hind_tip_R"]`, by their
Blender or target names) and the import prints, for every motion, the root's height as your file has it and as the
game will stand it, and the root's movement it leaves out:

```
root: the game stands the root over the lowest of nodes [4, 8, 17, 34] (the joints lowest at rest; spawn with the same `feet`), that node on the ground plus the spawn's clearance; it is 0.00 above the ground at rest (a clearance of 0.00 x the spawn's scale keeps the soles on it). Heights above the ground in model units (before the spawn's scale), the game's with that clearance
root crouch (squat_start): the file 5.00..8.00, the game 5.00..8.00; largest difference +0.00 at pose 7; travel dropped x 0.00..0.00 z -0.00..-0.00
root stuck (squat_loop): the file 6.05..6.05, the game 6.05..6.05; largest difference -0.00 at pose 0; travel dropped x 0.00..0.00 z -0.00..-0.00
root dead (squat_whistle): the file 1.93..1.93, the game 1.93..1.93; largest difference -0.00 at pose 0; travel dropped x 0.00..0.00 z -0.00..-0.00
```

Heights are above the ground under the rest pose (its lowest point), in model units before the spawn's `scale`. A
difference is a foot off the ground in your file: negative, the feet hang above it (the game lowers the body that
much); positive, a foot is below it (the game raises the body). The last line sums it up:
`ROOT_HEIGHT: every motion stands as the file has it`, or the motions that do not. A foot joint usually sits a little
above its sole: the report gives that height, and a spawn `clearance` of it times the spawn's `scale` keeps the soles
on the ground. Without `"feet"` the report takes the joints lowest in the rest pose, as a spawn without `feet` does.

## The game's own models

The sidebar's **Import from game** section (and File, Import, *Awakening of Mono: from the game*) loads any of the
game's assets from your own `NICO.DAT` into the scene, to look at and to fit your model against:

| List | What it holds |
|---|---|
| Colossi | the sixteen colossi by name (Valus to Malus) and Dormin: the model with its textures, the skeleton as an armature, the collision files of the model (the body, the weak points, the walls; not those of parts with a skeleton of their own, such as Phaedra's ladders) and, with **Motions**, its whole motion set as actions: every record of the model's motion tables, whose animations the game keeps in other groups too (Phaedra's 75: her standby in her own group, the rest in three more) |
| Characters | every other skinned model: the player, the horse, the girl, the guards ... |
| Props | a static model and the collision of the same entry |
| Areas | the world's ground collision by region (`world_kirins_hill`, `world_home` ...: 46 regions of 16 pieces), and each stage group's models and collision (the colossus arenas, the shrine pieces) |
| Map chips | the open world's visible ground, one 100 × 100 chip at a time (`chip_31_28`): its near model, its model for further away (imported hidden), its textures and the collision under it, all in world positions |

<figure class="aom-shot" markdown style="--ratio: 1260 / 970; --pin1: 19.1% 79.4% auto auto; --key1: #4dd0e1; --pin2: 43.8% auto auto 70.6%; --key2: #ff9f43; --pin3: 68.6% auto auto 70.6%; --key3: #c3e65a">

![Phaedra in the Blender viewport: a tall four-legged colossus of mottled stone plates with grey fur along the back and neck. A long grey bone hangs under the chest.](assets/media/docs/learn/phaedra-import.webp)
<svg viewBox="0 0 1260 970" aria-hidden="true">
<g><path d="M260 185L570 290"/><circle cx="570" cy="290"/></g>
<g><path d="M890 425L755 475"/><circle cx="755" cy="475"/></g>
<g><path d="M890 665L685 550"/><circle cx="685" cy="550"/></g>
</svg>

- Fur
- Textures
- A bone

<figcaption markdown>

Phaedra after **Import from game**. The bone, `Bone_KE_B`, belongs to the skeleton; most of the others are inside the
body. The black wire shape is the new scene's own camera.

</figcaption>
</figure>

<figure id="phaedra-outliner" class="aom-shot aom-numbered" markdown style="--ratio: 1288 / 431; --key1: #ffd040; --dot: 24px">

![The top right of the Blender window: the list of the imported objects, seven rows, each with a number.](assets/media/docs/learn/phaedra-outliner.webp)
<svg viewBox="0 0 1288 431" aria-hidden="true">
<g>
<circle cx="31" cy="31"/><text x="31" y="31">1</text>
<circle cx="31" cy="92"/><text x="31" y="92">2</text>
<circle cx="31" cy="153"/><text x="31" y="153">3</text>
<circle cx="31" cy="214"/><text x="31" y="214">4</text>
<circle cx="31" cy="275"/><text x="31" y="275">5</text>
<circle cx="31" cy="337"/><text x="31" y="337">6</text>
<circle cx="31" cy="398"/><text x="31" y="398">7</text>
</g>
</svg>

- 1: `Phaedra (game)`: all that the import made
- 2: `Collision phaedra`: the collision, hidden here with the eye icon; the import leaves it visible
- 3: `..._chain_coli`: seven triangles on the chest, neck and head
- 4: `..._coli`: the body
- 5: `..._wall_col`: push walls, which only stop a falling player
- 6: `..._weak_coli`: the weak points
- 7: `game_phaedra_kirin_A`: the skeleton, an armature; the model and the collision hang on it

<figcaption markdown>

The same import in Blender's outliner, the list at the top right of the window.

</figcaption>
</figure>

**Read the game's list** fills the list; type in the search field to narrow it. In the import dialog, the *Name*
field searches the chosen kind as you type (colossi by their names, with their model and group); a name not in the
list is refused with the nearest ones. The list is read once, the first time it is needed, and kept. Everything lands in a collection
named after it, `Phaedra (game)`, with the collision in a collection of its own inside, `Collision phaedra`: one
material per surface of the game's, carrying the same marks your own materials take (kind, climbable; an area's also slip and ledge), coloured
by kind. The files are read into the *Game assets* folder (refused inside a checkout or a `mods` folder).

It is the game's, not yours: everything imported is marked as game data, and **Export and import** refuses an
export that holds any of it (a mesh, a material, an image or an action), as does `tools/import_gltf.py`. Fit your
own model against it; never parent it to your rig. The visible ground of the open world is not in the stage groups,
so a world region comes in as its collision only: import its **Map chips** to see it (see
[A piece of the world's ground](tutorials/terrain-chip.md)).

By hand: `python tools/read_game_assets.py list [--kind area] [--search hill]` and `python tools/read_game_assets.py
read --kind colossus --name Phaedra --out DIR [--motions]`.

## Collision

A colossus collides where its collision is: the surfaces the player grips, stands on and stabs. By default it is the
visible model itself. For a proper one, model a separate **low-poly collision mesh**:

- Put it in a collection named `Collision` (or select it and press **Mark collision** in the *Import from game*
  section's *Collision of your model* box). It must be under the armature: skinned to it with an Armature modifier,
  or parented to a bone (a rigid part, such as one box a bone).
- Give it materials marked as in [Marking a material](#marking-a-material): its kinds, climbable parts and weak
  points are the climb data. The visible model's marks then only pick how it draws.
- On export the add-on writes `aom_collision` on those objects; the importer builds the game's collision from them
  alone, and its read-back checks that the written collision is that mesh (`verify: collision read back: ... PASS`).
  The visible model only draws.

Without a mesh marked collision, the collision is the visible model's own triangles, as before. Arena pieces take a
mesh marked collision the same way: it only collides, and the other meshes only draw.

How the game does it, measured on the retail colossi at rest (`tools/read_game_assets.py measure`): the body's
collision is a **simplified mesh**, not the visible one. It has 13 to 33% of the visible triangles, and about two
thirds of its corners sit on a visible vertex: it follows the surface where the player climbs and leaves out what is
never gripped.

<figure id="seen-and-climbed" class="aom-panels" markdown style="--ratio: 960 / 1200; --columns: 3">

-   **What you see**

    ![Phaedra's model from the front left: a horse-like colossus with stone plates on the legs and head, a mane of stone slabs, and long grey fur on the back.](assets/media/docs/learn/phaedra-seen.webp)

    13,859 triangles, three layers of fur among them.

-   **What you climb**

    ![Phaedra's collision from the same place: a plain shape of large triangles. The top of the head, the shoulder and the back are bright green; everything else is grey blue.](assets/media/docs/learn/phaedra-climbed.webp)

    1,962 triangles. Bright green can be climbed, grey blue cannot.

-   **One over the other**

    ![Both models in the same place. The grey blue collision spans the hollows between the stone plates; the fur stands out above the green parts.](assets/media/docs/learn/phaedra-both.webp)

    The collision spans the hollows in the stone, and the fur stands out over it.

<figcaption markdown>

Phaedra at rest, drawn in Blender from the game's own files. The triangle edges and the colours of the collision are
added for this picture, and in the third the visible model is half see-through.

</figcaption>
</figure>

| Colossus | Visible triangles | Collision triangles | Corners on a visible vertex | Collision to the visible surface (mean / max) | Visible to the collision (mean / 95% / max) | Size |
|---|---|---|---|---|---|---|
| Dormin | 5,754 | 1,896 (33%) | 651 of 952 | 0.014 / 0.29 | 0.50 / 2.84 / 3.68 | 28.1 |
| Valus | 13,781 | 1,766 (13%) | 524 of 932 | 0.038 / 0.59 | 0.09 / 0.26 / 1.26 | 35.1 |
| Phaedra | 13,859 | 1,962 (14%) | 603 of 1,010 | 0.029 / 0.98 | 0.12 / 0.44 / 2.13 | 15.7 |

Distances are model units. The collision's corners stay within 1 of the visible surface, most of them on it or
close to it, but its faces span the hollows between them: over half of the part of Phaedra that cannot be climbed lies
outside the visible surface. The visible model reaches past the
collision where it is not climbed (Dormin's tentacles, 3.7 at most).

## Export and import

The add-on's *Export and import* section, with the *Colossus* settings' **Name** (the group's folder, `groups/<name>`)
and **Mod folder**:

- **Export and import** writes `import/<name>.glb` (custom properties on, every game preview image a placeholder,
  the add-on's own settings and the rig's unused bones still at Dormin's pose left out, [The rig](#the-rig), the
  `Collision` collection's meshes marked as the collision, [Collision](#collision); refused if it holds anything
  imported from the game) and `import/<name>_map.json` in the mod folder, runs `tools/import_gltf.py`
  into `groups/<name>` with the template and your `NICO.DAT`, and shows its report.
- **Check only** does the same with the import's `--dry-run`: everything is imported and checked, and the group is not
  written.

The report: the result and the verdicts, then one row per material (the arrow selects its faces), the ledges, the
root heights of every motion, the textures and the proposed `texture_stages`. A failed check is red. The whole log is
the text block `aom_import_log`. The mod lists the group in `mod.json` (`"groups": ["<name>"]`) and spawns
`<RENAME>_P`, the template's object renamed (*Rename DORMIN to*; the name in capitals by default).

By hand, the same import is

```
python tools/import_gltf.py MODEL.glb --map MAP.json --template TEMPLATE_DIR --out MOD/groups/NAME --nico NICO.DAT [--report REPORT.json] [--dry-run]
```

with the template extracted by `python tools/extract_mod_assets.py extract --group 136 --object DORMIN_P TEMPLATE_DIR`.
The tools need Python with numpy and Pillow (and xxhash for `export_game_textures.py`). The import writes the same
bytes with Blender's Python as with any other, whatever their numpy, and takes about a minute for dip_fox. `--report`
also writes the report as JSON; `--dry-run` writes nothing.

## Checking what you got

The import prints one line per material and a count of triangles per kind:

```
material fox_material: surface fur (map), climb true (map), weak point none (default); NMO surface record 2, texture slot 2
   576 triangles of fox_material: fur, climbable, weak point none
collision attributes: 0x3009
texture image 0: 256x256 PSMT8 in the template's slot 2 as fox_import_fur (nto/hn_dormin_noise_bleu_C.nto)
```

The word in brackets says where each value came from: `default`, `name`, `extras` or `map`. After the read-back,
one `verify: texture` line per texture and one `verify: surface` line per drawn part say which texture each part
draws.

## Checking the climb

`tools/check_climb.py` reads the imported group's collision as the game does, poses it at rest and in the motions,
at the spawn's scale, and checks it against the player's own limits (the page [Climbing](game/climbing.md) lists
them):

```
python tools/check_climb.py my_mod/groups/my_colossus --scale 3 [--motions all|stuck,walk] [--json out.json]
                             [--places run.log --places-motion stuck]
```

It reports tops too steep to stand on, climbable faces past 135 degrees (the player hangs there by the hands),
ledges no hold finds, weak points wound into the body, covered by it or smaller than the player, a way from
the ground to each weak point as the collision groups it passes (climbing and walking), or the nearest place
reached, and where a walk alone ends short of a point, beside which steep top. A weak point found
wanting, or reached in no pose, is a finding (exit 1); the rest are warnings.

The motions are not the whole pose: a mod's `colossus.on_pose` turns (a lean, a tail's IK) change the shape the
player walks on. `--places` checks the poses a run logged as well (lines `PLACES ... nodes N: x,y,z;...`, every
node's body-local place, as dip_fox's `trace` setting writes them), each bone swung from the named motion's first
frame onto its logged place. The import runs it with
`--climb-check 3` (its report's `climb`). It is an estimate: a run of the test pilot is the proof.

## Limits

- Textures of at most 512 x 512, 256 colours each; materials without one keep the character's own textures. A game
  texture is drawn only while a stage holding it is loaded (`texture_stages`).
- A kind takes one of the character's surfaces as it is. Fur shells are the map's `"fur"` block, drawn with a texture
  slot of their own (made from the image of the fur material with the most triangles). An eye's colour is set by
  the mod (`colossus.eye`); a weak point's glow textures come from the model (`aom_weak_texture`) or the mod
  (`colossus.weak_texture`).
- One overlay (second texture) a material.
- At most 12 weak points.

## Arena pieces

A piece of an arena (see [An arena](tutorials/arena.md)) is a static model: no skeleton, every mesh of the scene
merged into one object with its node transforms applied.

```
python tools/import_gltf.py arena.glb --arena --name STONE_STEPS --nico NICO.DAT --out mods/my_arena/groups/steps
```

`--nico` names the `NICO.DAT` of your own copy of the game, which the group's small records are patterned on.

The mod lists `"groups": ["steps"]` in `mod.json` and places the piece with `arena.enter{ groups = {"steps"},
pieces = {{ object = "STONE_STEPS", ... }} }`. Its materials mark the collision in the same three ways as above,
with these words:

| Word | What the game is told |
|---|---|
| `stone` (the default), `rock`, `grass`, `soil`, `sand`, `gravel`, `wood`, `metal` | What the ground is made of |
| `climb` | A wall the player can grip and climb (the game's GRIP mark, as on the world's climbable walls) |
| `slip` | A slope the player slides down |
| `noledge` | No hanging from this surface's edges |
| `nocollide` | Drawn, not collided with |
| `nodraw` | Collided with, not drawn |
| `water` | A water surface: drawn in the game's water-surface layer, as its lakes are, and never collided with. The material's alpha (Base Color's alpha) sets how much shows through |
| `reflect` | With `water`: the surface also shows the game's wavy reflection and what lies under it, as its lakes do |
| `lake` | The game's own lake water (its water colour and two scrolling ripple layers, drawn from the player's copy of the game; your image is not used). The body that places it needs `lake = true` ([the game's own lake water](tutorials/water.md#the-games-own-lake-water)) |

The custom property `aom_water` set to `"pelagia"` or `"avion"` in place of `lake` gives that lake's whole set of
layers (its water colour and three ripple layers, read from the player's copy of the game when importing); the body
that places it names the same lake, `lake = "pelagia"` or `"avion"`
([Pelagia's and Avion's lakes](tutorials/water.md#pelagias-and-avions-lakes)).

With the lake surface as the donor, a `water` material also takes these custom properties: `aom_water_scroll`
`[u, v]`, how fast the water colour drifts (steps of 1/4096 of the texture a frame; default `[3, -3]`, the game's),
and `aom_water_ripple` (true: the image in the material's Occlusion slot drawn as a ripple layer over the water, in
two passes drifting by `aom_water_ripple_scroll` `[[u, v], [u, v]]`, default `[[5, 5], [5, -5]]`, the game's), and
with it `aom_water_palette_cycle` (true, or the frames each step lasts, 1 to 255; the game's is 3): the ripple
image's brightness becomes 16 bands whose colours cycle, so the ripple shimmers as the game's does.

A piece casts the game's own shadow with `--shadow` (and optionally its length in game units: how far the shadow
reaches from the piece, default twice the piece's height):

```
python tools/import_gltf.py lounger.glb --arena --name MY_LOUNGER --shadow --out mods/my_mod/groups/lounger
```

The importer makes a shadow shape from the piece's drawn faces (a simpler copy past 256 triangles), as the game's own
placed fruit carries one. Its shadow falls away from the sun onto the ground and whatever stands beside it, moves
with the piece, and goes with the game's shadow switch. A material with the custom property `aom_shadow` false is
left out of the shape; water never casts. A shiny material takes `aom_gloss` true (or, without it, a Roughness of
0.25 or less): the game's own shine, the one on the sword's blade, a highlight that slides over the surface as the
camera moves while its colours stay. A piece with a shadow or a shiny material is lit by the game's own light, as the
game's props are, so no light is baked into its colours.

A piece that only draws, such as a water surface for a [water body](tutorials/water.md#its-surface), takes the
game's lake surface as its donor, which has no collision:

```
python tools/make_arena_gltf.py pond.glb --water square
python tools/import_gltf.py pond.glb --arena --name POND_WATER --template-group 213 --template-object LAKESIDE_WATER_SURF --out mods/my_mod/groups/pond
```

Ledges are marked for you. The game hangs the player only from edges marked as ledges, and the importer marks
every outer edge where a top (a face tilted at most about 45 degrees from level) meets a side (60 degrees or more),
on both faces; its report counts them. To keep the player from hanging on an edge, give one of its faces a
`noledge` material. Faces collide from their front only, as the game's own do, so keep the normals pointing out: an
edge whose faces point inward reads as an inner corner and gets no ledge. A `climb` wall is gripped by jumping at it
with the grip button held; its top edge is a ledge like any other, so the player pulls up onto it.
`tools/make_arena_gltf.py` writes a stepped stone platform to start from.

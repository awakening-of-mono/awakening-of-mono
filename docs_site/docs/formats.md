# Formats

!!! note "In progress"
    The import below works for one kind of model so far: a character that takes the place of one the game already
    has. The tools and the names in their files may change between releases.

A mod can build a fight from the game's own models, motions and collision, as
[the colossus sample](tutorials/colossus-fight.md) does. New art goes through the same files the game uses:

| Files | For |
|---|---|
| Models | A colossus's body: triangle strips, skinned to the skeleton |
| Skeletons | The nodes a model bends at, and the collision groups that follow them |
| Motions | Walks, turns, attacks, reactions: a rotation for each node, pose by pose |
| Textures | Colours of a model: 256 colours from a palette |
| Collision | What the player can stand on and grip, and where the weak points are: one group of triangles per node |

## Importing a model from glTF

`tools/import_gltf.py` takes a skinned, animated glTF model (`.glb` or `.gltf`) and writes it into a copy of a
character's asset group, in place of that character's model, skeleton, motions, textures and collision. Everything else
in the group stays, so the character's object, its motion names and its collision groups still work, and the mod
spawns it as before with `colossus.spawn { group = "<folder>" }`.

```
python tools/import_gltf.py model.glb --map map.json --template groups/target --out groups/mine
```

`--template` is the group the model replaces, as `tools/extract_mod_assets.py` extracts it from the player's own
game files. The map file says how the model fits that character:

```json
{
 "files": { "skb": "skel/target.skb", "nmo": "nmo/target.nmo", "clb": "col/target_coli.clb",
            "anim": "anim/target_{name}.anb" },
 "scale": 0.26,
 "fps": 30,
 "surface": 2,
 "textures": [ { "image": "body", "index": 2, "size": 256, "name": "mine_body" },
               { "image": "hair", "size": 128, "name": "mine_hair" } ],
 "joints": { "Hips": "Node_Hips", "Head": "Node_Head" },
 "motions": { "stand": "Idle", "walk": "Walk", "add_common_reaction": "rest" },
 "motion_options": { "Slam": { "loop": false, "blend_in": 6 } }
}
```

- **joints** gives each joint of the model a node of the character's skeleton. The skeleton keeps all of the
  character's nodes: a node no joint takes stays in place as a point at its parent. So every node number the game, a
  brain or a weak point uses still means a part of the body. The model's root joint must take node 0.
- Every animation of the model becomes a **motion of its own**, named by the animation, which a mod plays by that
  name. **motions** gives each of the character's motion slots (the motions the game and the host play by the
  character's own names: `stand`, `walk`, `squat_loop`, ...) an animation of the model, or `rest` for the rest pose; a
  slot left out takes the animation of its name, else the rest pose (an additive slot) or `stand`'s, and the report
  lists it. **motion_options** sets a motion's `loop`, `rate`, `blend_in`, `blend_out`, `ik` and `like`
  ([Motions](authoring-blender.md#motions)).
- **textures** says, for each base-colour texture of the model (by its image's name, file name or number), which
  of the character's texture slots it takes (`index`), its size and its name. Every texture becomes a texture of its
  own, and every part of the mesh is drawn with its material's texture. A texture with no `index` takes a slot of the
  character's that no other texture takes and no untextured material is drawn with; when there are none left, the
  tool adds a new slot, with its own texture file, to the model. A texture with no entry gets those defaults, its
  image's size up to 256, and a name made from the output folder's (`mine_t3`). Names are global while the game has
  them loaded: pick ones no game texture has. `"texture": {...}` is the one-entry form.
- A material can instead draw one of **the game's own textures** by name (`aom_game_texture`, or
  `"materials": {"<name>": {"game_texture": "sz_fur_a1"}}`): the import writes a reference to it, no image, and
  the game draws it from the player's own copy once a stage holding it is loaded ([Authoring in
  Blender](authoring-blender.md#the-games-own-textures)).
- **surface** names the character's surface the model's triangles copy their drawing settings from.

The tool reads its files back as the game does and compares them with the glTF model skinned directly, pose by pose,
and prints the largest difference. A complete example, a model of its own in place of a colossus, is the
`dip_fox` sample mod.

### What is converted

- Space: glTF's axes mirrored in X (the game's left is -X), scaled by `scale`, with the root joint at the origin.
- Mesh: triangles as strips of at most 20 vertices, normals smoothed from the triangles, at most three joints a vertex
  (the lightest are dropped and the rest re-weighted).
- Textures: each base-colour texture, resized to a square (`size`, at most 512) and reduced to 256 colours.
  Two materials over one image share one texture.
- Brightness: every surface gets the vertex colour 0x43 (67; 128 is the texture's own colour), the middle of the
  game's colossi ([How bright the model is](authoring-blender.md#textures)). `group.json` gets `"imported": true`,
  which keeps the sun on the colossus the same at every scale.
- Motions: every joint's rotation, sampled at `fps`. Joint translations in an animation are dropped; joints keep the
  lengths of the rest pose. The root's height comes back from the feet the game stands the body on; the import
  reports it per motion ([Root height](authoring-blender.md#root-height)).
- Collision: the model's own triangles, each one following the node that weighs most on its corners, so the whole body
  can be gripped. Weak points are named by node (`colossus.weak_define`).

### Limits

One skinned mesh, triangles only, at most 128 skeleton nodes, textures of at most 512 x 512, and only characters
that already exist can be replaced: new characters are a later step. Grip and weak-point surfaces are marked by
material ([Authoring in Blender](authoring-blender.md)); arenas are [their own import](tutorials/arena.md).

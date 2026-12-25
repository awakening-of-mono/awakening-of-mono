#!/usr/bin/env python3
"""Import a skinned, animated glTF model into a mod's asset group, in place of an existing character.

    python tools/import_gltf.py MODEL.glb --map MAP.json --template GROUP_DIR --out GROUP_DIR

GROUP_DIR is a group folder as tools/extract_mod_assets.py writes it (group.json, defs/, files/), for
the character the model replaces (Dormin: `extract --group 136 --object DORMIN_P`). --out gets a copy
of it with the model, skeleton, motions, textures and collision files replaced; every def is kept, so
the character's game object, motion names and collision groups still resolve. The mod lists the
folder in mod.json "groups" and spawns the object from it.
--shadow [LENGTH]: the character casts the colossi's skinned shadow: a hull of its drawn triangles, each position
with its own influences, on Valus's ShadowObjDef (SHADOW_DONOR_SKINNED), named by its ScriptCharObjDef's +0x1C.

MAP.json (an example: mods_examples/leg_ik/import/fox_map.json):
    "files"     target paths in files/: skb, nmo, clb, and anim with {name} for the motion name
    "scale"     glTF units to game units
    "fps"       motion sampling rate (the game plays 30 poses a second at speed 1)
    "joints"    glTF joint name -> target node name; the target's other nodes stay, zero-length
    "motions"   slot name (the template's motions: SLOT_INFO, `--slots`) -> glTF animation name, or "rest" for the
                rest pose. Every glTF animation is also a motion of its own, named by it (motion_plan,
                write_motion_table); a slot left out takes the animation of its name, else rest (additive) or stand's
    "motion_options"  {motion name: {"loop", "rate", "blend_in", "blend_out", "ik", "like", "look"}}, over the animation's
                extras aom_loop, aom_rate, ... (anim_options)
    "feet"      joint names (glTF or target) the mod spawns the colossus standing on (colossus.spawn `feet`); only
                the root report reads them (default: the joints lowest at rest)
    "surface"   the target NMO surface record the model's surfaces copy (texture, GS registers)
    "surfaces"  {surface kind: target NMO surface record} for kinds drawn otherwise (e.g. "eye")
    "default_surface"  the surface kind of a material that names none (default "skin")
    "materials" {material name: {"surface", "climb", "weak_point", "overlay", "game_texture", "game_overlay",
                "death_mask", "weak_texture"}}:
                overrides a material's own marks
    "nodes"     {target node name: {"surface", "climb", "weak_point"}}: overrides for the triangles a node owns
    "chains"    [{"from": joint, "to": joint, "nodes", "pull", "gravity", "damping", "stiffness", "wind",
                "colliders": [{"from": joint, "to": joint, "radius"}]}]: cloth chains on the bones from "from" down to
                "to", over the joints' extras aom_chain (chain_specs; group.json "chains", run by the game's cloth
                simulation when the colossus spawns)
    "rename"    {TOKEN: NEW}: TOKEN becomes NEW in the names of the entries the import changed and of every entry
                whose A rows lead to one (rename_imported), so the model can be up beside the character it was
                made from (fox_map: {"DORMIN": "FOX"}, the object FOX_P); without it the names stay the target's
    "root_motion"  true: every motion keeps the root joint's authored translation as its ANB root track (height over
                the rest pose's lowest vertex, and its travel), as the game's own characters carry it, and the root's
                turn about the up axis from the motion's first pose as its root direction track (kept in the root
                node's own rotation too, as Agro's turn motions carry it). The game turns those tracks into the object's
                travel, turn and its root's height (processAnimation, GetCharaRootDynamics), so
                it is for a model whose object the game moves: a mount (agro.mount { group = }), never a colossus the
                host places (the default drops it; see "Limits")
    "option_nodes"  [{"name", "joint" (glTF joint or target node; null or left out: the root), "at" (a rest place,
                glTF units; left out: the joint's own)}]: the skeleton's option nodes, in this order, in place of the
                template's. A mount needs the horse's ten in her order (agro.mount: the game's horse code reads them
                by number: the rider's seat, the four feet, the head's look point, the girl's seat, the gaze, the
                direction, the camera base; tools/new_mount.py writes them)
    "ik_legs"   [[upper, lower, foot], ...] or [[upper, lower, foot, toe], ...] (glTF joint or target node names):
                turns on the game's own leg IK. The upper and lower joints are re-framed (bone along -Z, knee about
                X), an option node goes under the last joint at its sole, and the group gets the defs that run the
                solver (write_ik_defs). A fourth joint is LEO's form: the toe hangs off the foot, the two-bone solve
                carries it, and after it the toe turns to the ground's slope
    "ik"        {"motions": [names] (default every imported one), "name", "spawn_scale" (the scale the
                colossus is spawned at: the ground rays are world units), "ray_up", "ray_down", "ground_list"
                (the collision list the rays search, default IK_GROUND_LIST),
                "donor": {"group", "param", "chain"} (retail LEO's, read from --nico)}
    "fur"       fur shells as the game's furred colossi have them (fur_shells): {"shells" (3), "length" (0.16, model
                units), "record" (a transparent template record, 0), "texture": {"index", "file", "size", "name"} (the
                shell texture: the base colour with strand alpha, standing still) or {"game": a game shell texture's
                name, such as "sz_fur_a1", which moves as the game's does}, "coverage", "tint", "colour" (the shells'
                vertex colour before the tint, RGB with 128 the texel's own colour; default the body's, 0x43),
                "levels", "seed", "materials" (default: every material of kind fur)}
    "clear_flags"  {template record: flag bits}: cleared in every surface copying that record (Dormin's body
                record 2 drops bit 24, the shadow effect's layer 8: with it the model is drawn as the shadow creatures'
                smoke is, blurred and see-through, after everything else)
    "ledges"    true: the collision's ledges (skinned_ledges): in the rest pose, every convex edge where a top meets a
                side between two surfaces that are not climbable (armour, stone), flagged as the retail colossi's

ARENA (--arena): a static scene, every mesh node merged with its world transform applied, into ONE new placeable
layout object: GameObject -> LayoutObjDef -> DispObjDef (NMO) + ColObjDef (CLB):
    python tools/import_gltf.py SCENE.glb --arena --name STONE_STEPS --out GROUP_DIR
        [--template-group 2347 --template-object BOSS_STATUE1 | --template-dir DONOR_DIR] [--scale 1] [--texture-size 256]
The donor (a plain layout object; default the shrine statue BOSS_STATUE1: 7 entries, a static NMO with 2 texture
slots) is extracted, every one of its names renamed (entries, SH hashes, A rows, payload paths, the layout's model
name, NMO surface / model / texture names and imports, NTO exports and file names), and its payloads replaced:
the model as unlit strips with the light baked into the vertex colours (retail stage models are drawn so; a material
with the extra aom_baked_light false gets its colour alone), or with --lit, --shadow or a gloss material lit strips
(normals) on lit surface records that the game lights (LIT_SURFACE), one
base-colour texture in slot 0 (the other slots an 8x8 grey), the collision in the retail static tree form
(encode_clb_static). Game space is glTF's mirrored in X. Materials mark the collision by the leading words of their
name or extras (arena_material): a kind (stone default, rock, grass, soil, sand, gravel, wood, metal), `climb`
(the GRIP bit), `slip` (ACT_ABSOLUTE_SLIP2), `noledge` (ACT_EDGE_NO_HANG, and no ledge on its edges), `nocollide`,
`nodraw`, `water` (drawn only, on a surface of its own in the game's water-surface layer 17: WATER_SURFACE_SET; its
vertex alpha the base colour's). A water material also takes (name words or extras): `reflect` / aom_water_reflect
(flag bit 13, so the surface is also drawn in the refraction layer 9 and the reflection-surface layer 15, as the game's
water_color), aom_water_scroll [u, v] (the base texture's scroll steps, default the game's water_color 3, -3),
aom_water_ripple (the material's occlusionTexture as a ripple layer over it: a kind-2 surface copying the donor's
ripple record, the image in two texture slots scrolling by aom_water_ripple_scroll [[u, v], [u, v]], default the
game's ud_wave_add 5, 5 and ud_wave_nor 5, -5; with aom_water_palette_cycle, true or the frames a step holds, the
two ripple textures are PSMT4 height maps whose CLUTs rotate as ud_wave_add's and ud_wave_nor's do: arena_texture), or
`lake` / aom_water "lake" (the game's own lake material: every water surface of the donor, each importing the game's
textures by name, none shipped: water.add's surface lake = true holds the stage that exports them), or aom_water
"pelagia" / "avion" (that lake's whole set of records as its map chip carries them, LAKE_SETS, read from the player's
NICO.DAT: chip_water_surfaces; water.add's surface lake = "pelagia" / "avion"; "hydrus", deprecated, is "pelagia").
Ripple and lake need the lake donor
(LAKE_DONOR). A donor without a ColObjDef (the
game's lake surface LAKESIDE_WATER_SURF, group 213, whose three surface records are a lake's: water_color, and the
ripples water_wave and z_water_wave) makes an object that only draws: no CLB. Ledges are flagged on the collision's edges (ledge_edges): every convex edge where a top (normal y >= 0.7)
meets a side (normal y <= 0.5), unless either face is `noledge`. Triangles must span less than 8 texture repeats.
--shadow [LENGTH]: the object casts the game's shadow, as the placed fruit does: a hull .nso of its drawn triangles
(shadow_hull; materials with aom_shadow false and water left out), a ShadowObjDef made on the fruit's and the
LayoutObjDef's shadow reference (add_shadow). A material with aom_gloss true, or a roughnessFactor of at most
GLOSS_ROUGHNESS, draws on a surface of its own with the sword's shine (GLOSS_WORDS) and the importer's own highlight
in texture slot 1 (gloss_texture). A read-back ends it.

Materials mark the body (docs_site/docs/authoring-blender.md): glTF material extras aom_surface (KINDS
below), aom_climb (bool), aom_weak_point (1..12), aom_overlay (bool: the material's occlusionTexture is a second
texture drawn over the base in a second pass, on the UV set its texCoord names: overlay_texture), aom_game_texture /
aom_game_overlay (a game texture's name, tools/export_game_textures.py: the base / second pass draws that texture
from the player's own game data, game_texture_plan; the material's image, if any, is only the modder's preview and is
not embedded; a game overlay reads the occlusionTexture's UV set, else TEXCOORD_1), aom_death_mask (bool: the
material's triangles drawn once more as a death-mask surface, death_mask_surfaces), aom_weak_texture (bool: the
material's textures, base then overlay, are its weak point's glow textures, weak_textures; group.json "weak_textures"),
or the leading words
of the material's name
(fur_climb_back, armor_shell, skin_weak2_head); the map's entries win, then extras, then the name.
    "textures"  [{"image": the glTF image's name, file name or index, "index": the target NMO texture slot,
                "size": edge in texels (at most MAX_TEX_EDGE), "name": the texture's exported name}], every key
                optional; "texture" {...} is the one-entry form. Each base-colour image is its own PSMT8 texture,
                each material's triangles a surface drawing it (plan_textures). A template slot keeps its file's
                path (its texlist_def and texseg rows stay); a texture without an index takes a template slot no
                untextured material draws, else a new slot: an NMO texture record and import symbol, an NTO and a
                texlist_def of its own, listed in the template texture's texseg_def (add_texture_entries). Texture
                names are global while loaded: pick ones no game texture has

Limits: one skinned mesh; triangles only; textures of at most MAX_TEX_EDGE; rotation tracks only (joint
translation keys are dropped unless "root_motion" keeps the root's: a mod colossus's root is placed by the host, which
stands it on its feet; the report's
`root` lines give each motion's root height as the file has it and as the game will stand it); at most 3 influences a vertex (the smallest are dropped); at most 128
target nodes (collision groups are packed in 7 bits). Collision is the model's own triangles, skinned as
the model is: one node's triangles in its group, triangles across joints as dependent surfaces with
blended corners (Dormin's form); or, when any mesh node carries the extras aom_collision (the add-on's `Collision`
collection), those meshes' triangles alone (collision_source: skinned, or rigid to the bone a node hangs from), their
materials marking the surfaces, read back against them (verify_collision_mesh); the visible mesh then only draws. An
arena takes such meshes as collision only and the others as drawn only. A model holding anything with the extras
aom_game_data (the add-on's Import from game) is refused. Exit: 0 ok / 2 failed.

--report FILE also writes the report as JSON (the Blender add-on, tools/blender/aom_colossus, shows it): tool, version,
model, map, out, arena, dry_run, exit, error (the message a refused import stops on), verdicts {VERIFY_VERDICT,
IK_FRAMES_VERDICT, ROOT_HEIGHT, IMPORT_VERDICT, MISSING_SLOTS, SEAMS: the text after the colon}, log (every printed line); a skinned import
adds model, materials (each with its settings, where each came from, record, slots and triangle counts),
collision_attributes, ledges, motions, motion_table (slots, missing, seams, additive, motions with their options
and files, ik), root, textures, game_textures and texture_stages (the stages holding every game
texture the template does not, the colossus.spawn texture_stages to pick from). --dry-run imports into a temporary
folder of the same name and removes it: everything is checked, --out is not written. --climb-check SCALE runs
tools/check_climb.py on the group at that spawn scale and adds its CLIMB_VERDICT and the report's "climb".
"""
import argparse
import base64
import collections
import io
import json
import math
import os
import shutil
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import encode_mod_assets as E  # noqa: E402
from write_mod_assets import Xff  # noqa: E402

MIRROR = np.diag([-1.0, 1.0, 1.0])
ROOT_TOLERANCE = 0.01  # of the rest root height: a root height difference the import reports

# Collision attribute word, read off the game's own debug display (DEBUG_disp_collision_attribute_info):
# bit 0 BOSS, 1 SLIP, 2 GRIP, 3 DAMAGE,
# bits 4-9 PARTS, 10-14 MATERI (the game's names below). Every retail colossus surface a player climbs carries
# BOSS | DAMAGE (Dormin's 0x9, fur 0x3009 + a part); armour and stone carry BOSS | SLIP (0x403, 0x2C03, 0x1003).
ATTR_BOSS, ATTR_SLIP, ATTR_DAMAGE = 0x1, 0x2, 0x8
MATERI = {"nothing": 0, "stone": 1, "metal": 3, "rock": 4, "wood": 7, "skin": 11, "fur": 12, "bone": 13}
# Surface kinds an author picks: (collision MATERI, climbable by default). `eye` is skin that is not climbed
# (retail eyes are PARTS EYE, which the mod weak points use for their own numbers, so no part is set); `sigil` is a
# weak-point sigil drawn as the retail ones are (SIGIL_SET).
KINDS = {"skin": ("skin", True), "fur": ("fur", True), "armor": ("stone", False), "stone": ("stone", False),
         "rock": ("rock", False), "metal": ("metal", False), "wood": ("wood", False), "bone": ("bone", False),
         "eye": ("skin", False), "sigil": ("skin", False), "push_wall": ("nothing", False),
         "fly_wall": ("nothing", False)}
# Kinds that are an ACTION, not a material: the colossi's `*_wall_col` push walls (Phaedra's 0x64000003: BOSS | SLIP,
# ACTION 25 ACT_FALL_WALL; ACTION 26 ACT_FLY_WALL on others).
KIND_ACTION = {"push_wall": 25, "fly_wall": 26}
# A material's advanced attribute fields (aom_<field>): (bit, width).
ATTR_FIELDS = {"action": (26, 5), "etc": (31, 5), "cam_opt": (42, 4), "dp": (47, 7)}
MAX_WEAK = 12  # the mod host's weak points (kMaxPoints in mod_colossus_backend.h), numbered from 1


def material_settings(mat, cfg, default_kind):
    """A glTF material's surface kind, climb and weak point: defaults < name prefix < extras < the map's
    "materials" entry. Returns (settings, {key: where it came from})."""
    out = {"surface": default_kind, "climb": None, "weak_point": None, "overlay": False, "game_texture": None,
           "game_overlay": None, "death_mask": False, "weak_texture": False, "action": None, "etc": None, "cam_opt": None, "dp": None,
           "attribute": None}
    src = {k: "default" for k in out}
    name = mat.get("name", "")
    for tok in name.lower().split("_"):
        if tok in KINDS:
            out["surface"], src["surface"] = tok, "name"
        elif tok in ("climb", "noclimb"):
            out["climb"], src["climb"] = tok == "climb", "name"
        elif tok.startswith("weak") and tok[4:].isdigit():
            out["weak_point"], src["weak_point"] = int(tok[4:]), "name"
        else:
            break
    ex = mat.get("extras") or {}
    for key, ek in (("surface", "aom_surface"), ("climb", "aom_climb"), ("weak_point", "aom_weak_point"),
                    ("overlay", "aom_overlay"), ("game_texture", "aom_game_texture"),
                    ("game_overlay", "aom_game_overlay"), ("death_mask", "aom_death_mask"),
                    ("weak_texture", "aom_weak_texture"),
                    ("action", "aom_action"), ("etc", "aom_etc"), ("cam_opt", "aom_cam_opt"), ("dp", "aom_dp"),
                    ("attribute", "aom_attribute")):
        if ek in ex:
            out[key], src[key] = ex[ek], "extras"
    for key, v in (cfg.get("materials", {}).get(name) or {}).items():
        if key not in out:
            raise SystemExit("map materials.%s: unknown key %s" % (name, key))
        out[key], src[key] = v, "map"
    return out, src


def check_settings(where, st):
    if st["surface"] not in KINDS:
        raise SystemExit("%s: surface %r is not one of %s" % (where, st["surface"], ", ".join(KINDS)))
    for k in ("game_texture", "game_overlay"):
        v = st.get(k)
        if v is not None and not (isinstance(v, str) and 0 < len(v) <= 63 and v.isascii() and v.isprintable()):
            raise SystemExit("%s: %s %r is not a texture name" % (where, k, v))
    if not isinstance(st.get("death_mask", False), bool):
        raise SystemExit("%s: death_mask must be true or false" % where)
    if not isinstance(st.get("weak_texture", False), bool):
        raise SystemExit("%s: weak_texture must be true or false" % where)
    check_attr_fields(where, st)
    if st["climb"] is None:
        st["climb"] = KINDS[st["surface"]][1]
    if not isinstance(st["climb"], bool):
        raise SystemExit("%s: climb must be true or false" % where)
    wp = st["weak_point"]
    if wp is not None and (isinstance(wp, bool) or not isinstance(wp, int) or not 1 <= wp <= MAX_WEAK):
        raise SystemExit("%s: weak_point must be 1..%d" % (where, MAX_WEAK))
    if st.get("weak_texture") and not wp:
        raise SystemExit("%s: weak_texture needs the material's weak point (weak_point 1..%d)" % (where, MAX_WEAK))


def attr_word(st):
    w = ATTR_BOSS | (ATTR_DAMAGE if st["climb"] else ATTR_SLIP) | MATERI[KINDS[st["surface"]][0]] << 10
    return attr_fields(st, w | (st["weak_point"] or 0) << 4)


def check_attr_fields(where, st):
    """The advanced attribute fields: each a whole number that fits its bits; attribute a 64-bit word."""
    for k, (_b, n) in ATTR_FIELDS.items():
        v = st.get(k)
        if v is not None and (isinstance(v, bool) or not isinstance(v, int) or not 0 <= v < 1 << n):
            raise SystemExit("%s: %s must be 0..%d" % (where, k, (1 << n) - 1))
    a = st.get("attribute")
    if a not in (None, ""):
        try:
            v = int(a, 0) if isinstance(a, str) else a
        except ValueError:
            v = -1
        if isinstance(v, bool) or not isinstance(v, int) or not 0 <= v < 1 << 64:
            raise SystemExit("%s: attribute must be a 64-bit word (\"0x64000003\")" % where)


def attr_fields(st, w):
    """The word with a kind's ACTION and the material's advanced fields set (each replaces its bits); a whole
    `attribute` word replaces everything but a weak point's PARTS."""
    a = st.get("attribute")
    if a not in (None, ""):
        w = int(a, 0) if isinstance(a, str) else a
        if st.get("weak_point"):
            w = w & ~0x3F0 | st["weak_point"] << 4
        return w
    act = KIND_ACTION.get(st["surface"])
    if act is not None:
        w = w & ~(0x1F << 26) | act << 26
    for k, (b, n) in ATTR_FIELDS.items():
        v = st.get(k)
        if v is not None:
            w = w & ~(((1 << n) - 1) << b) | v << b
    return w


# ----------------------------------------------------------------------------------------- math
# The same file bytes from any numpy: matrix and vector products as plain multiplies and adds in a fixed order
# (numpy's `@`, dot and vector norm go through BLAS, whose kernels differ between numpy builds and CPUs: numpy 2.4.6's
# 3x3 `@` differs from 2.3.4's in the last bit on most inputs). Element-wise multiply and add are exact IEEE
# operations in every numpy, so these give one answer everywhere, and work on stacks of matrices too. Each sum starts
# from 0.0, as BLAS's does, so a sum of negative zeros is +0.0 there too.
def mm(a, b):
    """a @ b for matrices (..., n, k) x (..., k, m), or a matrix times a vector (..., n, k) x (..., k)."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    if b.ndim == 1:
        out = 0.0 + a[..., :, 0] * b[0]
        for k in range(1, a.shape[-1]):
            out = out + a[..., :, k] * b[k]
        return out
    out = 0.0 + a[..., :, 0, None] * b[..., 0, None, :]
    for k in range(1, a.shape[-1]):
        out = out + a[..., :, k, None] * b[..., k, None, :]
    return out


def mv(a, v):
    """Matrices (..., n, k) times vectors (..., k), stacks on both sides."""
    a, v = np.asarray(a, float), np.asarray(v, float)
    out = 0.0 + a[..., :, 0] * v[..., 0, None]
    for k in range(1, a.shape[-1]):
        out = out + a[..., :, k] * v[..., k, None]
    return out


def vdot(a, b):
    """Dot products along the last axis, in order."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    out = 0.0 + a[..., 0] * b[..., 0]
    for k in range(1, a.shape[-1]):
        out = out + a[..., k] * b[..., k]
    return out


def vnorm(a):
    """Lengths along the last axis, in order."""
    return np.sqrt(vdot(a, a))


def qmat(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def matq(m):
    t = m[0, 0] + m[1, 1] + m[2, 2]
    if t > 0:
        s = math.sqrt(t + 1.0) * 2
        q = ((m[2, 1] - m[1, 2]) / s, (m[0, 2] - m[2, 0]) / s, (m[1, 0] - m[0, 1]) / s, 0.25 * s)
    elif m[0, 0] > m[1, 1] and m[0, 0] > m[2, 2]:
        s = math.sqrt(1.0 + m[0, 0] - m[1, 1] - m[2, 2]) * 2
        q = (0.25 * s, (m[0, 1] + m[1, 0]) / s, (m[0, 2] + m[2, 0]) / s, (m[2, 1] - m[1, 2]) / s)
    elif m[1, 1] > m[2, 2]:
        s = math.sqrt(1.0 + m[1, 1] - m[0, 0] - m[2, 2]) * 2
        q = ((m[0, 1] + m[1, 0]) / s, 0.25 * s, (m[1, 2] + m[2, 1]) / s, (m[0, 2] - m[2, 0]) / s)
    else:
        s = math.sqrt(1.0 + m[2, 2] - m[0, 0] - m[1, 1]) * 2
        q = ((m[0, 2] + m[2, 0]) / s, (m[1, 2] + m[2, 1]) / s, 0.25 * s, (m[1, 0] - m[0, 1]) / s)
    q = np.array(q)
    q /= vnorm(q)
    return q if q[3] >= 0 else -q


def stored(m):
    """A rotation matrix as the game stores it: the conjugate quaternion."""
    x, y, z, w = matq(m)
    return (float(-x), float(-y), float(-z), float(w))


def slerp(a, b, t):
    a, b = np.asarray(a, float), np.asarray(b, float)
    d = float(vdot(a, b))
    if d < 0:
        b, d = -b, -d
    if d > 0.9995:
        r = a + (b - a) * t
        return r / vnorm(r)
    th = math.acos(d)
    return (math.sin((1 - t) * th) * a + math.sin(t * th) * b) / math.sin(th)


# ----------------------------------------------------------------------------------------- glTF

class Gltf:
    def __init__(self, path):
        raw = open(path, "rb").read()
        self.dir = os.path.dirname(os.path.abspath(path))
        if raw[:4] == b"glTF":
            jl = struct.unpack_from("<I", raw, 12)[0]
            self.j = json.loads(raw[20:20 + jl])
            o = 20 + jl
            self.bins = [raw[o + 8:o + 8 + struct.unpack_from("<I", raw, o)[0]]] if o < len(raw) else []
        else:
            self.j = json.loads(raw)
            self.bins = []
        bufs = []
        for i, b in enumerate(self.j.get("buffers", [])):
            uri = b.get("uri")
            if uri is None:
                bufs.append(self.bins[0])
            elif uri.startswith("data:"):
                bufs.append(base64.b64decode(uri.split(",", 1)[1]))
            else:
                bufs.append(open(os.path.join(self.dir, uri), "rb").read())
        self.buffers = bufs
        self.nodes = self.j["nodes"]
        self._acc, self._trs = {}, {}
        self.parent = {}
        for i, n in enumerate(self.nodes):
            for c in n.get("children", []):
                self.parent[c] = i

    def view(self, i):
        bv = self.j["bufferViews"][i]
        o = bv.get("byteOffset", 0)
        return self.buffers[bv["buffer"]][o:o + bv["byteLength"]], bv.get("byteStride")

    def acc(self, i):
        """Accessor i as an array, decoded once; read-only (a caller that needs to change it copies it)."""
        if i not in self._acc:
            arr = self._read_acc(i)
            arr.flags.writeable = False
            self._acc[i] = arr
        return self._acc[i]

    def _read_acc(self, i):
        a = self.j["accessors"][i]
        n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[a["type"]]
        dt = np.dtype({5126: "<f4", 5125: "<u4", 5123: "<u2", 5122: "<i2", 5121: "u1", 5120: "i1"}[a["componentType"]])
        data, stride = self.view(a["bufferView"])
        off = a.get("byteOffset", 0)
        cnt = a["count"]
        if stride and stride != n * dt.itemsize:
            arr = np.stack([np.frombuffer(data, dt, n, off + k * stride) for k in range(cnt)])
        else:
            arr = np.frombuffer(data, dt, n * cnt, off).reshape(cnt, n)
        if a.get("normalized"):
            arr = arr.astype(float) / float(np.iinfo(dt).max)
        return arr.astype(float) if dt.kind == "f" or a.get("normalized") else arr

    def trs(self, i):
        """Node i's rest (translation, rotation, scale), read once; read-only arrays."""
        if i not in self._trs:
            out = self._read_trs(i)
            for x in out:
                x.flags.writeable = False
            self._trs[i] = out
        return self._trs[i]

    def _read_trs(self, i):
        n = self.nodes[i]
        if "matrix" in n:
            m = np.array(n["matrix"], float).reshape(4, 4).T
            t = m[:3, 3].copy()
            sc = vnorm(m[:3, :3].T)
            return t, matq(m[:3, :3] / sc), sc
        return (np.array(n.get("translation", [0, 0, 0]), float), np.array(n.get("rotation", [0, 0, 0, 1]), float),
                np.array(n.get("scale", [1, 1, 1]), float))

    def image(self, tex_index):
        from PIL import Image
        src = self.j["textures"][tex_index]["source"]
        im = self.j["images"][src]
        if "bufferView" in im:
            data = self.view(im["bufferView"])[0]
        elif im["uri"].startswith("data:"):
            data = base64.b64decode(im["uri"].split(",", 1)[1])
        else:
            data = open(os.path.join(self.dir, im["uri"]), "rb").read()
        return Image.open(io.BytesIO(data))

    def world_rest(self):
        out = {}

        def w(i):
            if i in out:
                return out[i]
            t, q, s = self.trs(i)
            m = np.eye(4)
            m[:3, :3] = mm(qmat(q), np.diag(s))
            m[:3, 3] = t
            out[i] = mm(w(self.parent[i]), m) if i in self.parent else m
            return out[i]
        for i in range(len(self.nodes)):
            w(i)
        return out


def sample(g, anim, t):
    """Local rotations of every node at time t (rest where unanimated)."""
    rot = {i: g.trs(i)[1] for i in range(len(g.nodes))}
    for ch in anim["channels"]:
        if ch["target"].get("path") != "rotation":
            continue
        s = anim["samplers"][ch["sampler"]]
        times = g.acc(s["input"]).ravel()
        vals = g.acc(s["output"])
        interp = s.get("interpolation", "LINEAR")
        if interp == "CUBICSPLINE":
            vals = vals[1::3]
        k = int(np.searchsorted(times, t, side="right")) - 1
        if k < 0:
            q = vals[0]
        elif k >= len(times) - 1:
            q = vals[-1]
        elif interp == "STEP":
            q = vals[k]
        else:
            f = (t - times[k]) / (times[k + 1] - times[k])
            q = slerp(vals[k], vals[k + 1], f)
        rot[ch["target"]["node"]] = np.asarray(q, float) / vnorm(q)
    return rot


def sample_translations(g, anim, t):
    """Local translations of every node at time t (rest where unanimated)."""
    out = {i: g.trs(i)[0] for i in range(len(g.nodes))}
    for ch in anim["channels"]:
        if ch["target"].get("path") != "translation":
            continue
        s = anim["samplers"][ch["sampler"]]
        times = g.acc(s["input"]).ravel()
        vals = g.acc(s["output"])
        if s.get("interpolation", "LINEAR") == "CUBICSPLINE":
            vals = vals[1::3]
        k = int(np.searchsorted(times, t, side="right")) - 1
        if k < 0:
            v = vals[0]
        elif k >= len(times) - 1:
            v = vals[-1]
        elif s.get("interpolation", "LINEAR") == "STEP":
            v = vals[k]
        else:
            f = (t - times[k]) / (times[k + 1] - times[k])
            v = vals[k] + (vals[k + 1] - vals[k]) * f
        out[ch["target"]["node"]] = np.asarray(v, float)
    return out


def root_path(g, anim, fps, frames, dur, root_gi, hip, scale, min_y):
    """The root joint as the file animates it, per pose, in game units: (x, height over the rest pose's lowest
    vertex, z), x and z from its rest place (+Z ahead)."""
    out = []
    for f in range(frames):
        t = min(dur, f / fps)
        rot, tr = sample(g, anim, t), sample_translations(g, anim, t)
        m, gi = np.eye(4), root_gi
        while True:
            loc = np.eye(4)
            loc[:3, :3] = qmat(rot[gi]) @ np.diag(g.trs(gi)[2])
            loc[:3, 3] = tr[gi]
            m = loc @ m
            if gi not in g.parent:
                break
            gi = g.parent[gi]
        p = scale * (MIRROR @ (m[:3, 3] - hip))
        out.append((float(p[0]), float(p[1] - min_y), float(p[2])))
    return out


def root_turn(rws, least=0.5):
    """The root joint's turn about the game's up axis from the motion's first pose, per pose: the rotation matrices
    of the root direction track (getMotionRootDirInfoFloatFrame). Agro's turn motions carry the turn there and in
    their nodes' own tracks too: the motion change turns the object by its base node's pose
    (character_motchange_adjustrootrot). None when it never turns `least` degrees."""
    ys, top = [], 0.0
    for rw in rws:
        v = mm(mm(rw, rws[0].T), np.array([0.0, 0.0, 1.0]))
        ang = math.atan2(v[0], v[2])
        top = max(top, abs(math.degrees(ang)))
        c, s = math.cos(ang), math.sin(ang)
        ys.append(np.array([[c, 0.0, s], [0.0, 1.0, 0.0], [-s, 0.0, c]]))
    return ys if top >= least else None


def root_report(g, anim, fps, frames, dur, root_gi, hip, scale, min_y, bones, poses, feet):
    """The root joint as the file animates it against where the game stands it, per pose. Without "root_motion" the
    motions keep rotations only: the game's object carries the root, and a mod colossus's object is placed by the
    host, which stands the body on its feet (colossus.follow_ground: the lowest of the spawn's `feet` nodes on the
    ground, plus clearance). Returns (authored heights, game heights, dropped x, dropped z), game units, the ground
    the rest pose's lowest vertex."""
    path = root_path(g, anim, fps, frames, dur, root_gi, hip, scale, min_y)
    game = []
    for f in range(frames):
        w = node_worlds(bones, poses[f])
        game.append(-min(w[i][1, 3] for i in feet))
    return (np.array([p[1] for p in path]), np.array(game), np.array([p[0] for p in path]),
            np.array([p[2] for p in path]))


# ----------------------------------------------------------------------------------------- target

def read_skb(x):
    c = Xff(x)
    R = c.rodata
    h = c.entry
    n, table = struct.unpack_from("<II", R, h + 4)
    root = struct.unpack_from("<3f", R, h + 0x10)
    oc, ot, on = struct.unpack_from("<3I", R, h + 0x20)

    def name(o):
        return R[o:R.index(b"\0", o)].decode("latin1")
    nodes = []
    for i in range(n):
        f = struct.unpack_from("<Iiif4f4f3if", R, table + 64 * i)
        nodes.append(dict(name=name(f[0]), t=f[4:7], q=f[8:12], parent=f[14]))
    opts = []
    for i in range(oc):
        f = struct.unpack_from("<Iiif4f4f3if", R, ot + 64 * i)
        opts.append(dict(name=name(on + f[0]), t=f[4:7], q=f[8:12], parent=f[12]))  # +0x30, as retail LEO's
    return nodes, root, opts


def node_worlds(bones, qs):
    """Each node's world matrix for a pose (stored quaternions, one per node), in game conventions."""
    out = {}

    def w(i):
        if i not in out:
            q = qs[i]
            m = np.eye(4)
            m[:3, :3] = qmat((-q[0], -q[1], -q[2], q[3]))
            m[:3, 3] = bones[i]["t"]
            out[i] = mm(w(bones[i]["parent"]), m) if bones[i]["parent"] >= 0 else m
        return out[i]
    for i in range(len(bones)):
        w(i)
    return out


def target_world(nodes):
    out = {}

    def w(i):
        if i not in out:
            b = nodes[i]
            m = np.eye(4)
            q = b["q"]
            m[:3, :3] = qmat((-q[0], -q[1], -q[2], q[3]))
            m[:3, 3] = b["t"]
            out[i] = mm(w(b["parent"]), m) if b["parent"] >= 0 else m
        return out[i]
    for i in range(len(nodes)):
        w(i)
    return out


# ----------------------------------------------------------------------------------------- strips

def stripify(tris, limit=E.MAX_BATCH):
    """Triangle strips of at most `limit` vertices covering `tris` (index triples, outward winding
    a, b, c), in the order the game draws them: strip triangle j is (s[j], s[j+1], s[j+2]) when j is
    even and (s[j+2], s[j+1], s[j]) when odd."""
    by_edge = collections.defaultdict(list)
    for t, (a, b, c) in enumerate(tris):
        for u, v, w in ((a, b, c), (b, c, a), (c, a, b)):
            by_edge[(u, v)].append((t, w))
    used = [False] * len(tris)

    def grow(s, mark):
        taken = []
        while len(s) < limit:
            j = len(s) - 2
            key = (s[j], s[j + 1]) if j % 2 == 0 else (s[j + 1], s[j])
            nxt = next(((t, w) for t, w in by_edge.get(key, ()) if not used[t] and t not in taken), None)
            if nxt is None:
                break
            taken.append(nxt[0])
            s.append(nxt[1])
        if mark:
            for t in taken:
                used[t] = True
        return s, taken

    strips = []
    for t0, (a, b, c) in enumerate(tris):
        if used[t0]:
            continue
        used[t0] = True
        best = None
        for s0 in ([a, b, c], [b, c, a], [c, a, b]):
            s, taken = grow(list(s0), False)
            if best is None or len(s) > len(best):
                best = s0
        s, _ = grow(list(best), True)
        strips.append(s)
    return strips


def strip_tris(s):
    out = []
    for j in range(len(s) - 2):
        out.append((s[j], s[j + 1], s[j + 2]) if j % 2 == 0 else (s[j + 2], s[j + 1], s[j]))
    return out


def canon(t):
    k = t.index(min(t))
    return t[k:] + t[:k]


# ----------------------------------------------------------------------------------------- fur shells

# The retail shell textures (sz_fur_a1..a3) test alpha GEQUAL 64 with AFAIL FB_ONLY: a texel at 64 or more is a strand
# (colour and Z), a fainter one blends its colour only.
FUR_ALPHA_TEST = (5, 64, 1)


def fur_shell_alpha(coverage, levels):
    """The vertex alpha at which `coverage` of a shell texture's texels (alpha 128 (j + 1) / levels, j uniform) reach
    AREF 64 after the GS's modulate (texel x vertex >> 7)."""
    j0 = min(levels - 1, max(0, levels - int(round(coverage * levels))))
    t_min = int(round(128 * (j0 + 1) / levels))
    return min(128, -(-64 * 128 // t_min) + 1)


def fur_shells(cfg, mats, tris, tmat, rid, vtx, slot):
    """The map's "fur" block, the shells of the game's furred colossi: each fur material's triangles again, `shells`
    times, every vertex moved out along its normal to (k + 1) / shells of `length` (model units), drawn with template
    surface record `record` (transparent and lit) and the shell texture's `slot`. A shell's vertex alpha sets the share
    of texels that are strands (`coverage`, first shell to last); `tint` scales its vertex colour (`colour`, RGB). The
    shell colour is the texel times the vertex colour, so a grey game shell texture reads in the vertex colour's hue.
    -> [((record, slot), strips)], strips of vertex dicts."""
    f = cfg["fur"]
    n = int(f.get("shells", 3))
    length = float(f.get("length", 0.16))
    levels = int(f.get("levels", 4))
    rec = int(f.get("record", 0))
    cov = f.get("coverage") or [0.75 - 0.5 * k / max(1, n - 1) for k in range(n)]
    tint = f.get("tint") or [0.75 + 0.25 * k / max(1, n - 1) for k in range(n)]
    colour = f.get("colour") or list(E.SKIN_COLOUR[:3])
    if len(cov) != n or len(tint) != n:
        raise SystemExit("fur: coverage and tint need one value per shell")
    if len(colour) != 3 or not all(0 <= c <= 255 for c in colour):
        raise SystemExit("fur: colour is three values 0..255")
    names = f.get("materials")
    sel = {i for i, m in enumerate(mats) if (m["name"] in names if names else m["st"]["surface"] == "fur")}
    rtris = [(rid[a], rid[b], rid[c]) for (a, b, c), mi in zip(tris, tmat) if mi in sel]
    if not rtris:
        raise SystemExit("fur: no triangle has a fur material")
    strips = stripify(rtris)
    out = []
    for k in range(n):
        d = length * (k + 1) / n
        rgba = bytes(min(255, int(round(c * tint[k]))) for c in colour) + bytes(
            (fur_shell_alpha(cov[k], levels),))
        out.append(((rec, slot), [[dict(vtx[i], p=tuple(p + d * q for p, q in zip(vtx[i]["p"], vtx[i]["n"])),
                                        rgba=rgba) for i in s] for s in strips]))
    return out


# The surface flags of every retail death-mask surface (the one surface of each `*_death.nmo`, e.g. minotaur_A_death):
# bit 17, the death mask (modelDisp draws the surface only while getNowBossEffect bit 0 is up, with the mask
# setBossEffectTexture leaves as its texture, and findClosestSkinnedVertex looks for the wound's vertex only on such
# surfaces), and bit 18 (effect_blood_set's walk skips it). Not transparent (8) and not the shadow effect's layer (24).
DEATH_MASK_SET, DEATH_MASK_CLEAR = 0x00060000, 0x01000100
# Bit 24 of a surface's flags: layer 8, drawn between bossDeathEffectBegin and bossDeathEffectEnd (setShadowEffect).
SHADOW_EFFECT = 0x01000000
# The flags of every retail weak-point sigil on skin or stone (Valus's weak_icon_ue, minotaur_A record 67:
# 0x0901019F): 27 (VU1 entry 28, unlit), 24 (layer 8, the shadow effect's), 16, 8 (transparent) and 7. A sigil with a
# second texture draws it as Valus's weak_point_cc2_01 is: additive (ALPHA_2 = ALPHA_1, 0x48 on the eye record),
# clamped as the first (CLAMP_2 = CLAMP_1), and the second texture entry +0x30 {0x00010001, 0.5, 7}.
SIGIL_SET = 0x09010180
GS_ALPHA_1, GS_ALPHA_2, GS_CLAMP_1, GS_CLAMP_2 = 0x42, 0x43, 0x08, 0x09
# glTF sampler wraps -> a GS CLAMP field (WMS bits 0-1, WMT bits 2-3): REPEAT 0, CLAMP_TO_EDGE 1. The GS has no
# mirrored repeat; MIRRORED_REPEAT is refused.
GLTF_WRAP = {10497: 0, 33071: 1}


def ad_entry(rec, reg):
    """The +0x80.. A+D entry of a surface record writing GS register reg, as its offset, or None."""
    for a in range(0x80, 0x100, 0x10):
        if struct.unpack_from("<I", rec, a + 8)[0] == reg:
            return a
    return None


def sampler_clamp(g, tex_index, what):
    """The GS CLAMP value of a glTF texture's sampler wraps, or None when its sampler names neither (the record's
    own value stays)."""
    sm = g.j["textures"][tex_index].get("sampler")
    smp = g.j.get("samplers", [])[sm] if sm is not None else {}
    if "wrapS" not in smp and "wrapT" not in smp:
        return None
    ws, wt = smp.get("wrapS", 10497), smp.get("wrapT", 10497)
    if ws not in GLTF_WRAP or wt not in GLTF_WRAP:
        raise SystemExit("%s: the image's extension is mirrored, which the game cannot draw (use Repeat or Extend)"
                         % what)
    return GLTF_WRAP[ws] | GLTF_WRAP[wt] << 2


def patched_record(rec, sigil, two, clamp2):
    """A template surface record drawn as a sigil (SIGIL_SET's second-texture fields when it has two) and with the
    overlay's own CLAMP_2 (clamp2, None: kept)."""
    rec = bytearray(rec)
    if sigil and two:
        a1, a2, c1, c2 = (ad_entry(rec, r) for r in (GS_ALPHA_1, GS_ALPHA_2, GS_CLAMP_1, GS_CLAMP_2))
        if None in (a1, a2, c1, c2):
            raise SystemExit("the sigil's record has no ALPHA_1 / ALPHA_2 / CLAMP_1 / CLAMP_2 for a second texture")
        rec[a2:a2 + 8] = rec[a1:a1 + 8]
        rec[c2:c2 + 8] = rec[c1:c1 + 8]
        struct.pack_into("<IfI", rec, 0x30, 0x00010001, 0.5, 7)
    if clamp2 is not None:
        c2 = ad_entry(rec, GS_CLAMP_2)
        if c2 is None:
            raise SystemExit("the overlay's record has no CLAMP_2")
        struct.pack_into("<Q", rec, c2, clamp2)
    return bytes(rec)


def death_mask_surfaces(mats, tris, tmat, rid, vtx):
    """The materials marked aom_death_mask (extras, or the map's materials entry "death_mask": true): their triangles
    again, on a surface of their own that copies the material's record with the death-mask flags (DEATH_MASK_SET),
    drawing the same texture slot (the mask replaces it) and no second pass. The mask is drawn at the wound vertex's
    UV and grows over the surface's UV map, so the UVs should lay the body out once over 0..1.
    -> [((record, slot), strips)]: one per marked surface, in surface order."""
    out = []
    keys = []
    for m in mats:
        if m["st"].get("death_mask") and m["srf"][:2] not in keys:
            keys.append(m["srf"][:2])
    for key in keys:
        rtris = [(rid[a], rid[b], rid[c]) for (a, b, c), mi in zip(tris, tmat)
                 if mats[mi]["st"].get("death_mask") and mats[mi]["srf"][:2] == key]
        strips = stripify(rtris)
        out.append((key, [[{k: v for k, v in vtx[i].items() if k != "uv2"} for i in st] for st in strips]))
    return out


def fur_texture(img, f, template):
    """The shell texture: the model's base colour (quantised to 256 / levels colours) with a per-texel strand height
    in the alpha, `levels` steps of 128 / levels, uniform and seeded; PSMT8, the retail shells' alpha test. It stands
    still: the image is a painted layout, which Dormin's ud_fur_a_ita4_min's sway (1000, 300) would slide off its
    parts."""
    levels = int(f.get("levels", 4))
    size = img.size[0]
    q = img.convert("RGB").quantize(256 // levels, method=0, dither=0)
    pal = (q.getpalette() or [])[:3 * (256 // levels)]
    pal += [0] * (3 * (256 // levels) - len(pal))
    rng = np.random.default_rng(int(f.get("seed", 1)))
    lvl = rng.integers(0, levels, size=(size, size), dtype=np.uint8)
    ind = np.asarray(q, dtype=np.uint8) * levels + lvl
    palette = [(pal[3 * (i // levels)], pal[3 * (i // levels) + 1], pal[3 * (i // levels) + 2],
                int(round(128 * (i % levels + 1) / levels))) for i in range(256)]
    t = f["texture"]
    return E.encode_nto(template, size, size, ind.astype(np.uint8).tobytes(), palette, name=t.get("name"),
                        alpha_test=FUR_ALPHA_TEST, scroll=(0, 0), sway=(0, 0))


# ----------------------------------------------------------------------------------------- motion table

# Record layouts from the game's type descriptors (pack_nico_group.descriptor_slots, retail NICO.DAT): motion-def
# (_MotionKind), motion-orient (_MotionOrient), animobj_def, objtype_script_animation.
MOTION_SIZE = 220
MOTION_FREFS = [0x94, 0x98, 0x9C, 0xA0, 0xA4, 0xA8, 0xAC, 0xCC, 0xD0]
MK_NAME, MK_IK, MK_SE, MK_ANIM, MK_SYNC, MK_RATE = 0x00, 0x30, 0x48, 0x50, 0x54, 0x5C
ORIENT_SIZE, ORIENT_REFS, ORIENT_FREFS = 28, [0x0, 0x4, 0x8, 0x18], [0x14]
ANIMOBJ_SIZE = 16
SCRANIM_SIZE = 116
SCRANIM_REFS = [0x4, 0x8, 0xC, 0x10, 0x18, 0x24, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C, 0x40, 0x44, 0x48, 0x4C, 0x50,
                0x54, 0x58, 0x5C, 0x60]
SCRANIM_FREFS = [0x64, 0x68, 0x70]
SEAM_TOLERANCE = 2.0  # degrees: a loop's last pose off its first by more is reported
ADDITIVE_FAR = 30.0  # degrees: an additive slot's pose this far from rest is reported (they hold absolute poses)
MOTION_OPTIONS = ("loop", "ik", "blend_in", "blend_out", "rate", "like", "look")
GROUP_MOTION_OPTIONS = ("loop", "rate", "blend_in", "blend_out", "look")  # what group.json carries to the host

# Dormin's motion slots (DORMIN_P, retail group 136): who
# plays each record, read from the group's own defs. `host` marks the slots the mod host plays by name itself, which an
# import must fill (MISSING_SLOTS); `loop` is how the game runs it (a successor row back to itself, or held by a
# control); `additive` slots are layered by the ADD shift list and hold absolute poses near rest.
SLOT_INFO = {
    "stand": dict(loop=True, host=True, plays="the game object's default motion (objtype_script_char +0xDC, record 0);"
                  " record 1 is where atk returns; every slot's successor row ends in it; the host's fallback loop "
                  "(spawn, measure_motion)"),
    "turn_r": dict(loop=False, plays="the control rows (orient kind 437, held: its row back to itself)"),
    "turn_l": dict(loop=False, plays="the control rows (orient kind 438, held)"),
    "back": dict(loop=True, plays="the control rows (orient kind 426, held)"),
    "walk": dict(loop=True, plays="the control rows (orient kind 30, held); successor stand after 20 frames"),
    "atk": dict(loop=False, plays="the control rows (orient kind 251); its object animation `DorminP attack SA` "
                "(objtype_script_animation row 0: objanim_<model>_atk) drives GROUND_DEST, Dormin's breakable floor "
                "pieces, with DORMIN_DAMAGE and the effect segment; successor record 1"),
    "jump": dict(loop=False, plays="the control rows (orient kind 164)"),
    "whistle": dict(loop=False, plays="the control rows (orient kind 327); its object animation `DorminP roar SA` "
                    "(row 1) runs DORMIN_PARTICLE (breath fire, smoke, sand dust) with DORMIN_DAMAGE; "
                    "scr_arrowthrustmotlist names it: arrows stuck in the body are shed while it plays"),
    "squat_whistle": dict(loop=False, plays="orient kind 327 from the squat; its object animation `DorminP roar "
                          "(collapsed) SA` (row 2) runs DORMIN_PARTICLE with DORMIN_DAMAGE; successor squat_loop"),
    "squat_start": dict(loop=False, host=True, plays="orient kind 378; the host's colossus.collapse (then "
                        "squat_loop)"),
    "squat_loop": dict(loop=True, host=True, plays="orient kind 378 held; the host's colossus.collapse"),
    "squat_end": dict(loop=False, plays="the successor of squat_start and squat_loop when the squat control lets go"),
    "add_common_reaction": dict(loop=False, additive=True, host=True, plays="the ADD shift list (orient kind 860: "
                                "COMMON_CONTROL rows 29 and 83); colossus.shake's default"),
    "add_magic_reaction": dict(loop=False, additive=True, plays="the ADD shift list (orient kind 672: control row "
                               "DORMIN 8, script control `Dormin freeze`)"),
    "add_tentacle": dict(loop=True, additive=True, plays="the ADD shift list (orient kind 900: control row DORMIN 12, "
                         "the control mode DORMIN_P)"),
}


def _gdir_read(gdir, rel):
    return open(os.path.join(gdir, *rel.split("/")), "rb").read()


def _anim_name(files, path):
    pre, post = files["anim"].split("{name}")
    if path.startswith(pre) and path.endswith(post) and len(path) > len(pre) + len(post):
        return path[len(pre):len(path) - len(post)]
    return None


def template_motions(gdir, files):
    """The template's motion table: the motion-def whose records play animobj rows named by files["anim"], its
    records' slot names, the animobj_def, its object-animation rows (rows no record plays) and the
    objtype_script_animation defs naming them, the motion-orient list whose rows start from the records, and
    which records are additive (the `to` of a list whose rows start from another motion-def)."""
    import pack_nico_group as P
    man = json.load(open(os.path.join(gdir, "group.json"), encoding="utf-8"))
    ents = man["entries"]
    byh = {int(e["hash"], 16): e for e in ents}
    found = []
    for e in ents:
        if e["type"] & 0x3FF != 30:
            continue
        recs = P.portable_records(_gdir_read(gdir, e["def"]), MOTION_SIZE, MOTION_REFS, MOTION_FREFS)
        aos = {r[MK_ANIM // 4][1] for r in recs if r[MK_ANIM // 4][0] == "A"}
        if len(aos) != 1 or list(aos)[0] not in byh:
            continue
        ao = byh[list(aos)[0]]
        rows = [s["path"] for s in sorted(ao.get("payload", {}).get("files", []), key=lambda s: s["elem"])]
        names = [_anim_name(files, rows[r[MK_ANIM // 4][3]]) if r[MK_ANIM // 4][0] == "A" else None for r in recs]
        if all(names):
            found.append((e, recs, ao, rows, names))
    if len(found) != 1:
        raise SystemExit("motion table: the template has %d motion-defs whose records all play %s" % (
            len(found), files["anim"]))
    md, recs, ao, rows, names = found[0]
    mh, ah = int(md["hash"], 16), int(ao["hash"], 16)
    played = {r[MK_ANIM // 4][3] for r in recs}
    scr = []
    for e in ents:
        if e["type"] & 0x3FF != 101:
            continue
        sr = P.portable_records(_gdir_read(gdir, e["def"]), SCRANIM_SIZE, SCRANIM_REFS, SCRANIM_FREFS)
        if any(w[0] == "A" and w[1] == ah for r in sr for w in r):
            scr.append((e, sr))
    orient, additive = None, set()
    for e in ents:
        if e["type"] & 0x3FF != 31:
            continue
        orr = P.portable_records(_gdir_read(gdir, e["def"]), ORIENT_SIZE, ORIENT_REFS, ORIENT_FREFS)
        if orr and all(r[0][0] == "A" and r[0][1] == mh for r in orr):
            if orient is not None:
                raise SystemExit("motion table: two motion-orient lists start from %s" % md["name"])
            orient = (e, orr)
        elif orr:
            additive |= {r[2][3] for r in orr if r[2][0] == "A" and r[2][1] == mh}
    if orient is None:
        raise SystemExit("motion table: no motion-orient list starts from %s" % md["name"])
    return dict(md=md, recs=recs, ao=ao, rows=rows, names=names, objanim=[i for i in range(len(rows))
                                                                          if i not in played],
                scr=scr, orient=orient, additive={names[i] for i in additive})


def anim_options(g, cfg, name, src):
    """A motion's options: its glTF animation's extras (aom_loop, aom_ik, aom_blend_in, aom_blend_out, aom_rate,
    aom_like), then the map's "motion_options" entry for its name, which wins."""
    out = {}
    for a in g.j.get("animations", []):
        if a.get("name") == src:
            for k, v in (a.get("extras") or {}).items():
                if k.startswith("aom_") and k[4:] in MOTION_OPTIONS:
                    out[k[4:]] = v
    out.update((cfg.get("motion_options") or {}).get(name, {}))
    for k, v in out.items():
        if k not in MOTION_OPTIONS:
            raise SystemExit("motion_options %s: unknown option %s (%s)" % (name, k, ", ".join(MOTION_OPTIONS)))
        if k in ("loop", "ik", "look") and not isinstance(v, bool):
            raise SystemExit("motion_options %s: %s is true or false" % (name, k))
        if k in ("blend_in", "blend_out") and not (isinstance(v, (int, float)) and v >= 0):
            raise SystemExit("motion_options %s: %s is frames, 0 or more" % (name, k))
        if k == "rate" and not (isinstance(v, (int, float)) and 0 < v <= 8):
            raise SystemExit("motion_options %s: rate is a speed over 0 (1 = the game's 30 poses a second)" % name)
        if k == "like" and v not in SLOT_INFO:
            raise SystemExit("motion_options %s: like names a slot (%s)" % (name, ", ".join(SLOT_INFO)))
    return out


def motion_plan(cfg, g, template, files):
    """The import's own motion table. Every glTF animation is a record named by the animation; the template's
    records stay at their indices (the game's own rows play them by index: SLOT_INFO) and each plays the animation
    the map's "motions" gives its slot, else the animation of the same name, else the rest pose for an additive slot,
    else stand's (a missing slot). -> dict(motions: name -> source animation or "rest", slots first; path: source ->
    the ANB's path; missing; opts: name -> options; tm: template_motions)."""
    tm = template_motions(template, files)
    anims = [a.get("name") for a in g.j.get("animations", [])]
    if not anims or any(not isinstance(a, str) or not a for a in anims):
        raise SystemExit("motions: every glTF animation needs a name (it names the motion)")
    if len(set(anims)) != len(anims):
        raise SystemExit("motions: two glTF animations share a name")
    bad = [a for a in anims if not all(32 < ord(ch) < 127 for ch in a) or len(a) > 63]
    if bad:
        raise SystemExit("motions: animation names are printable ASCII without spaces, at most 63: %s" % bad)
    if "rest" in anims:
        raise SystemExit("motions: \"rest\" names the rest pose; rename the glTF animation")
    slots = list(collections.OrderedDict.fromkeys(tm["names"]))
    smap = dict(cfg.get("motions") or {})
    for s, src in smap.items():
        if s not in slots:
            raise SystemExit("motions: %s is not a slot of the template (%s); a motion of its own needs no entry, "
                             "it is named by its glTF animation" % (s, ", ".join(slots)))
        if src != "rest" and src not in anims:
            raise SystemExit("motions: slot %s plays %s, which is not a glTF animation (%s)" % (s, src, anims))
    missing = []
    for s in slots:
        if s in smap:
            continue
        if s in anims:
            smap[s] = s
        elif s in tm["additive"]:
            smap[s] = "rest"
        else:
            missing.append(s)
    if "stand" in missing:
        smap["stand"] = anims[0]
    for s in missing:
        smap.setdefault(s, smap["stand"])
    for a in anims:
        if a in slots and smap[a] != a:
            raise SystemExit("motions: the animation %s is named like a slot that plays %s; rename one" % (a, smap[a]))
    motions = collections.OrderedDict((s, smap[s]) for s in slots)
    for a in anims:
        if a not in motions:
            motions[a] = a
    srcs = list(collections.OrderedDict.fromkeys([smap["stand"]] + list(motions.values())))
    path, used = collections.OrderedDict(), set()
    taken = {s["path"] for e in json.load(open(os.path.join(template, "group.json"), encoding="utf-8"))["entries"]
             for s in e.get("payload", {}).get("files", []) if e is not tm["ao"]} - set(tm["rows"])
    for src in srcs:
        # Lower case: the record's +0x00 names the motion, so the file name only has to be unique, and a name that
        # differs from the template's file in case alone would keep the old case on a case-blind file system.
        stem = "".join(ch if ch.isalnum() or ch in "_-" else "_" for ch in src).lower()
        p, k = files["anim"].format(name=stem), 1
        while p.lower() in used or p in taken:
            k += 1
            p = files["anim"].format(name="%s_%d" % (stem, k))
        used.add(p.lower())
        path[src] = p
    opts = {m: anim_options(g, cfg, m, src) for m, src in motions.items()}
    for m in cfg.get("motion_options") or {}:
        if m not in motions:
            raise SystemExit("motion_options: no motion named %s" % m)
    return dict(motions=motions, path=path, missing=missing, opts=opts, tm=tm, slots=slots)


def write_motion_table(args, cfg, plan):
    """The import's motion-def, animobj_def, object-animation rows and successor rows, in the --out group (template
    names; rename_imported follows): one animobj row per source animation (stand's first, as the game object's
    animobj reference reads row 0), then the template's object-animation rows; the template's records at their
    indices, each named (+0x00) and playing its slot's source; then one record per other motion, named by it, a copy
    of its `like` slot's record (default stand's, without its sound-frame row), and a successor row in the
    motion-orient list (to itself for a loop, else to stand, at the end, `blend_out` frames). `rate` sets +0x5C, the
    poses a second the game plays it at (30 x rate). The template's ANBs no row plays are removed."""
    import pack_nico_group as P
    from hash_symbols import make_hash  # noqa: F401
    gdir = args.out
    tm = plan["tm"]
    motions, path, opts = plan["motions"], plan["path"], plan["opts"]
    gpath = os.path.join(gdir, "group.json")
    man = json.load(open(gpath, encoding="utf-8"))
    ents = man["entries"]
    byk = {(e["type"], e["name"]): e for e in ents}

    def ent(e):
        return byk[(e["type"], e["name"])]

    def wr(rel, x):
        with open(os.path.join(gdir, *rel.split("/")), "wb") as f:
            f.write(x)

    def remake(e, size, refs, frefs, recs):
        x = _gdir_read(gdir, e["def"])
        y, h = P.make_def(x, e["name"], size, recs, refs, frefs)
        if h != int(e["hash"], 16):
            raise SystemExit("motion table: %s rebuilt with hash 0x%08x, not %s" % (e["name"], h, e["hash"]))
        wr(e["def"], y)
    srcs = list(path)
    rows = [path[s] for s in srcs] + [tm["rows"][i] for i in tm["objanim"]]
    rowmap = {old: len(srcs) + k for k, old in enumerate(tm["objanim"])}
    ao = ent(tm["ao"])
    aox = _gdir_read(gdir, ao["def"])
    arec = list(P.portable_records(aox, ANIMOBJ_SIZE, [], [])[0])
    arecs = []
    for p in rows:
        r = list(arec)
        r[0] = ("S", p.encode("latin1"))
        arecs.append(tuple(r))
    remake(ao, ANIMOBJ_SIZE, [], [], arecs)
    ao["payload"]["files"] = [dict(path=p, elem=i, field=0) for i, p in enumerate(rows)]
    for e, sr in tm["scr"]:
        new = []
        for r in sr:
            r = list(r)
            for k, w in enumerate(r):
                if w[0] == "A" and w[1] == int(ao["hash"], 16):
                    r[k] = ("A", w[1], w[2], rowmap[w[3]])
            new.append(tuple(r))
        remake(ent(e), SCRANIM_SIZE, SCRANIM_REFS, SCRANIM_FREFS, new)
    md = ent(tm["md"])
    ah = int(ao["hash"], 16)
    recs = [list(r) for r in tm["recs"]]
    first = {}
    for i, nm in enumerate(tm["names"]):
        first.setdefault(nm, i)
    awt = tm["recs"][0][MK_ANIM // 4][2]

    def fill(r, name, src):
        r[MK_NAME // 4] = ("S", name.encode("latin1"))
        r[MK_ANIM // 4] = ("A", ah, awt, srcs.index(src))
        if "rate" in opts[name]:
            r[MK_RATE // 4] = ("v", max(1, int(round(30 * float(opts[name]["rate"])))))
    for i, nm in enumerate(tm["names"]):
        fill(recs[i], nm, motions[nm])
    named = [m for m in motions if m not in first]
    for m in named:
        like = opts[m].get("like")
        r = list(tm["recs"][first[like or "stand"]])
        if like is None:
            r[MK_SE // 4] = ("v", 0)
        r[MK_SYNC // 4] = ("v", 0)
        fill(r, m, motions[m])
        recs.append(r)
    remake(md, MOTION_SIZE, MOTION_REFS, MOTION_FREFS, [tuple(r) for r in recs])
    oe, orr = tm["orient"]
    oe = ent(oe)
    stand_row = [r for r in orr if r[0][3] == first["stand"] and r[2][3] == first["stand"]]
    if not stand_row:
        raise SystemExit("motion table: no successor row from stand to itself in %s" % oe["name"])
    base = list(stand_row[0])
    rows_add = []
    for k, m in enumerate(named):
        i = len(tm["recs"]) + k
        r = list(base)
        loop = opts[m].get("loop", True)
        r[0] = ("A", r[0][1], r[0][2], i)
        r[2] = ("A", r[2][1], r[2][2], i if loop else first["stand"])
        r[3] = ("v", struct.unpack("<I", struct.pack("<f", -1.0))[0])
        r[4] = ("v", struct.unpack("<I", struct.pack("<f", float(opts[m].get("blend_out", 0))))[0])
        rows_add.append(tuple(r))
    if rows_add:
        ox = _gdir_read(gdir, oe["def"])
        wr(oe["def"], P.edit_def(ox, ORIENT_SIZE, ORIENT_REFS, ORIENT_FREFS, inserts={len(orr): rows_add}))
    keep = {s["path"] for e in ents for s in e.get("payload", {}).get("files", [])}
    gone = [p for p in tm["rows"] if p not in keep]  # run() removed their files before writing the new ANBs
    with open(gpath, "w", encoding="utf-8", newline="\n") as f:
        json.dump(man, f, indent=1)
        f.write("\n")
    print("motion table: %s, %d records (%d the template's slots, %d named), %d animobj rows (%d animations, %d "
          "object animations), %d successor rows added, %d template ANBs removed" % (
              md["name"], len(recs), len(tm["recs"]), len(named), len(rows), len(srcs), len(tm["objanim"]),
              len(rows_add), len(gone)))


def write_motion_options(args, plan):
    """group.json "motion_options": {game object: {motion: {loop, rate, blend_in, blend_out}}}, the defaults
    colossus.motion uses for what its caller leaves out (src/kernel/platform/mod_lua_backend.cpp reads them)."""
    gpath = os.path.join(args.out, "group.json")
    man = json.load(open(gpath, encoding="utf-8"))
    per = {m: {k: v for k, v in o.items() if k in GROUP_MOTION_OPTIONS}
           for m, o in plan["opts"].items()}
    per = {m: o for m, o in per.items() if o}
    if not per:
        man.pop("motion_options", None)
    else:
        objs = [e["name"] for e in man["entries"] if e["type"] & 0x3FF == 17]
        man["motion_options"] = {o: per for o in objs}
    with open(gpath, "w", encoding="utf-8", newline="\n") as f:
        json.dump(man, f, indent=1)
        f.write("\n")


def weak_textures(mats, tplan, slots):
    """The materials marked weak_texture: {weak point: [texture name, ...]}, each material's base texture then its
    overlay (a game texture by its name), in material order, at most 4 a point (the part row's +0x44..+0x50)."""
    out = {}
    for m in mats:
        if not m["st"].get("weak_texture"):
            continue
        names = []
        for gt, t in ((m["st"]["game_texture"], m["tex"]), (m["st"]["game_overlay"], m["tex2"])):
            if gt:
                names.append(gt)
            elif t is not None:
                names.append(tplan[t]["name"] or slots[tplan[t]["slot"]]["symbol"])
        if not names or names[0] is None:
            raise SystemExit("material %s: weak_texture needs a texture of its own (a Base Color image or a game "
                             "texture)" % m["name"])
        pt = out.setdefault(m["st"]["weak_point"], [])
        pt += [n for n in names if n not in pt]
        if len(pt) > 4:
            raise SystemExit("weak point %d: %d weak textures (%s); a point takes at most 4" % (
                m["st"]["weak_point"], len(pt), ", ".join(pt)))
    return out


def write_weak_textures(args, weak):
    """group.json "weak_textures": {game object: {point: [texture, ...]}}, what colossus.weak_texture names for each
    point when a colossus of the object spawns (src/kernel/platform/mod_lua_backend.cpp reads them)."""
    gpath = os.path.join(args.out, "group.json")
    man = json.load(open(gpath, encoding="utf-8"))
    if not weak:
        man.pop("weak_textures", None)
    else:
        objs = [e["name"] for e in man["entries"] if e["type"] & 0x3FF == 17]
        man["weak_textures"] = {o: {str(k): v for k, v in sorted(weak.items())} for o in objs}
    with open(gpath, "w", encoding="utf-8", newline="\n") as f:
        json.dump(man, f, indent=1)
        f.write("\n")


def write_imported(args):
    """group.json "imported": true, which has the host light the colossus the same at every scale
    (src/gamecore/boss/mod_colossus_backend.h hookLightScale)."""
    gpath = os.path.join(args.out, "group.json")
    man = json.load(open(gpath, encoding="utf-8"))
    man["imported"] = True
    with open(gpath, "w", encoding="utf-8", newline="\n") as f:
        json.dump(man, f, indent=1)
        f.write("\n")


CHAIN_VALUES = ("pull", "gravity", "damping", "stiffness", "wind")


def chain_specs(cfg, g, tidx, bones):
    """The cloth chains the model declares: a joint's extras aom_chain ({"to": joint, "nodes", the values, "colliders":
    [{"from", "to", "radius"}]}: the chain from that joint down to "to"), then the map's "chains" list (each with its
    own "from"), which wins for a chain of the same first joint. Joint names are glTF or target names; the result
    names target node numbers (the game's skeleton), as group.json "chains" carries them."""
    jm = cfg.get("joints", {})

    def node(name, where):
        tn = jm.get(name, name)
        if tn not in tidx:
            raise SystemExit("%s: %r is not a joint of the model or a node of the target" % (where, name))
        return tidx[tn]
    raw = collections.OrderedDict()
    for n in g.nodes:
        ex = (n.get("extras") or {}).get("aom_chain")
        if ex is not None:
            if not isinstance(ex, dict):
                raise SystemExit("joint %s: aom_chain is an object {\"to\": joint, ...}" % n.get("name"))
            raw[n.get("name")] = dict(ex, **{"from": n.get("name")})
    for c in cfg.get("chains", []):
        if not isinstance(c, dict) or "from" not in c:
            raise SystemExit("map chains: each is {\"from\": joint, \"to\": joint, ...}")
        raw[c["from"]] = c
    out = []
    for name, c in raw.items():
        where = "chain from %s" % name
        if "to" not in c:
            raise SystemExit("%s: needs \"to\", its last joint" % where)
        a, b = node(c["from"], where), node(c["to"], where)
        k = b
        while k >= 0 and k != a:
            k = bones[k]["parent"]
        if k != a:
            raise SystemExit("%s: %s is not below %s in the skeleton" % (where, c["to"], c["from"]))
        spec = collections.OrderedDict([("from", a), ("to", b)])
        if "nodes" in c:
            if not isinstance(c["nodes"], int) or not 2 <= c["nodes"] <= 64:
                raise SystemExit("%s: nodes is 2..64" % where)
            spec["nodes"] = c["nodes"]
        for key in CHAIN_VALUES:
            if key in c:
                if not isinstance(c[key], (int, float)) or isinstance(c[key], bool):
                    raise SystemExit("%s: %s is a number" % (where, key))
                spec[key] = float(c[key])
        cols = []
        for col in c.get("colliders", []):
            if not isinstance(col, dict) or not {"from", "to", "radius"} <= set(col) or not col["radius"] > 0:
                raise SystemExit("%s: a collider is {\"from\": joint, \"to\": joint, \"radius\": > 0}" % where)
            cols.append(collections.OrderedDict([("from", node(col["from"], where)), ("to", node(col["to"], where)),
                                                 ("radius", float(col["radius"]))]))
        if len(cols) > 16:
            raise SystemExit("%s: at most 16 colliders" % where)
        if cols:
            spec["colliders"] = cols
        out.append(spec)
    return out


def write_chains(args, specs):
    """group.json "chains": {game object: [spec, ...]}, the cloth chains a colossus of the object gets when it spawns
    (src/kernel/platform/mod_lua_backend.cpp reads them)."""
    gpath = os.path.join(args.out, "group.json")
    man = json.load(open(gpath, encoding="utf-8"))
    if not specs:
        man.pop("chains", None)
    else:
        objs = [e["name"] for e in man["entries"] if e["type"] & 0x3FF == 17]
        man["chains"] = {o: specs for o in objs}
    with open(gpath, "w", encoding="utf-8", newline="\n") as f:
        json.dump(man, f, indent=1)
        f.write("\n")


def quat_deg(a, b):
    d = abs(sum(x * y for x, y in zip(a, b)))
    return math.degrees(2 * math.acos(min(1.0, d)))


def motion_checks(plan, anbs, bones, tnodes, legs_ik):
    """The report's motion lines: the slot table (each slot's source and who plays it), MISSING_SLOTS, each loop's
    seam (last pose against the first; GetMotionFloatFrame wraps at pose count - 1, so they must match), additive
    slots far from rest, and the motions the leg IK runs on. The same goes to REPORT["motion_table"]."""
    motions, path, opts, tm = plan["motions"], plan["path"], plan["opts"], plan["tm"]
    rest = [b["q"] for b in bones]
    poses = {}
    for src, p in path.items():
        fr, trk = E.decode_anb(anbs[p][0])
        poses[src] = [[t[1][f] for t in trk] for f in range(fr)]
    rep = collections.OrderedDict(slots=[], missing=list(plan["missing"]), seams=[], additive=[], motions=[],
                                  ik=legs_ik)
    for i, nm in enumerate(tm["names"]):
        info = SLOT_INFO.get(nm, {})
        first = tm["names"].index(nm)
        rep["slots"].append(dict(record=i, slot=nm, animation=motions[nm], plays=info.get("plays"),
                                 host=bool(info.get("host")), loop=info.get("loop"),
                                 additive=nm in tm["additive"], missing=nm in plan["missing"],
                                 second_of=first if first != i else None))
        if first != i:
            print("slot %d %s <- %s: a second record of slot %d (another row's successor)" % (
                i, nm, motions[nm], first))
            continue
        print("slot %d %s <- %s: %s%s" % (i, nm, motions[nm], info.get("plays", "not in Dormin's table"),
                                          " (the host plays it by name)" if info.get("host") else ""))
    host_missing = [s for s in plan["missing"] if SLOT_INFO.get(s, {}).get("host")]
    print("MISSING_SLOTS: %s" % (
        "none" if not plan["missing"] else "%s play stand's animation%s" % (
            ", ".join(plan["missing"]), "; the host plays %s by name" % ", ".join(host_missing) if host_missing
            else "")))
    bad = []
    for m, src in motions.items():
        if src == "rest":
            continue
        info = SLOT_INFO.get(m)
        loop = opts[m].get("loop", info["loop"] if info else True)
        if not loop:
            continue
        ps = poses[src]
        d = [quat_deg(a, b) for a, b in zip(ps[0], ps[-1])]
        k = int(np.argmax(d))
        print("seam %s (%s): last pose off the first by %.2f degrees at %s" % (m, src, d[k], tnodes[k]["name"]))
        rep["seams"].append(dict(motion=m, animation=src, degrees=float(d[k]), node=tnodes[k]["name"],
                                 ok=bool(d[k] <= SEAM_TOLERANCE)))
        if d[k] > SEAM_TOLERANCE:
            bad.append("%s %.1f" % (m, d[k]))
    print("SEAMS: %s" % ("every loop closes" if not bad else "%s (a loop's last pose must repeat its first; "
                                                            "loop = false makes it a one-shot)" % ", ".join(bad)))
    for m, src in motions.items():
        if m in tm["additive"] and src != "rest":
            far = max(quat_deg(a, b) for f in poses[src] for a, b in zip(f, rest))
            rep["additive"].append(dict(slot=m, animation=src, degrees=float(far), far=bool(far > ADDITIVE_FAR)))
            print("additive %s (%s): %.1f degrees from rest at most%s" % (
                m, src, far, " (additive slots hold absolute poses near rest)" if far > ADDITIVE_FAR else ""))
    named = [m for m in motions if m not in SLOT_INFO]
    for m, src in motions.items():
        rep["motions"].append(dict(name=m, animation=src, slot=m in SLOT_INFO, file=path[src],
                                   options=dict(opts[m]), ik=legs_ik is not None and m in legs_ik))
    print("motions: %d by name (%s); slots %s" % (len(named), ", ".join(named) or "none", ", ".join(plan["slots"])))
    if legs_ik is not None:
        print("ik motions: %s" % ", ".join(legs_ik))
    REPORT["motion_table"] = rep


def ik_wanted(cfg, plan):
    """The records the leg IK runs on, by name: the map's "ik" "motions" (default every motion not the rest pose),
    then each motion's own `ik` option."""
    motions = plan["motions"]
    want = (cfg.get("ik") or {}).get("motions") or [m for m, s in motions.items() if s != "rest"]
    for m in want:
        if m not in motions:
            raise SystemExit("ik motions: no motion named %s" % m)
    out = [m for m in motions if (m in want and plan["opts"][m].get("ik", True)) or plan["opts"][m].get("ik") is True]
    return out


# ----------------------------------------------------------------------------------------- leg IK

# The motion-def record's reference fields (_MotionKind, 220 bytes; +0x30 is MotionKind::ikChain, +0x50 the
# animobj_def row of its animation).
MOTION_REFS = [8, 12, 16, 20, 28, 32, 36, 40, 44, 48, 72, 76, 80, 84, 88, 96, 100, 200]
IK_FUNCS = ("nico_IK_footPosCalc", "nico_IK_legGetLower", "nico_IK_legGetUpper", "nico_IK_legCalcAndSetUpper",
            "nico_IK_legSetLower")
# Retail LEO_FOOT's extra records for a leg whose option node hangs off a toe below the foot (four joints):
# nico_IK_legAddSubPosition on the toe after footPosCalc (the target carried from the toe's frame into the foot's),
# then, after every leg, nico_IK_recomputeAll (the world matrices again) and per such leg nico_IK_idDetect on its
# option node and nico_IK_legSetLowerFit on its toe (the toe turned to the ground the ray found).
IK_TOE_FUNCS = ("nico_IK_legAddSubPosition", "nico_IK_recomputeAll", "nico_IK_idDetect", "nico_IK_legSetLowerFit")
IK_PARAM_FLAG_ALONG_Y = 0x20000  # entityPerFrameUpdate: the foot target along the option node's Y, not its offset
# entityPerFrameUpdate's ray list: with 0x10000 the ground is searched in CharacterClass::characterTypeGroups[low 16
# bits] (character_ikcolsearch's direct form; KIRIN's and YAMORI2's parameters use list 15); without it, in the class's
# own collision finder, which only the game's physics fills, so a host-placed mod colossus finds nothing. The list is a
# choice: in the field east of the shrine lists 3, 5, 8, 13, 16 and 22 answered the terrain alone, 1, 2, 7 and 14 also
# the Fox's own body, and 15 nothing. The map's "ik" "ground_list" overrides it.
IK_PARAM_FLAG_TYPE_LIST, IK_GROUND_LIST = 0x10000, 3


def ik_legs(cfg, tidx, parent):
    """The map's "ik_legs": [[upper, lower, foot], ...] or with a fourth joint, the toe, each a glTF joint name or a
    target node name, as target node indices. They must be a chain of mapped joints, each the parent of the next."""
    joints = cfg["joints"]
    out = []
    for k, leg in enumerate(cfg.get("ik_legs", [])):
        if not isinstance(leg, list) or len(leg) not in (3, 4):
            raise SystemExit("ik_legs %d: name three joints, upper, lower and foot, or four with the toe" % k)
        idx = []
        for nm in leg:
            tn = joints.get(nm, nm)
            if tn not in tidx or tidx[tn] not in parent:
                raise SystemExit("ik_legs %d: %s is not a joint the map imports" % (k, nm))
            idx.append(tidx[tn])
        for j in range(1, len(idx)):
            if parent[idx[j]] != idx[j - 1]:
                raise SystemExit("ik_legs %d: %s must be the parent of %s" % (k, leg[j - 1], leg[j]))
        out.append(tuple(idx))
    # the joints the solver turns: upper and lower, and a toe
    moved = [i for leg in out for i in leg[:2] + leg[3:]]
    if len(set(moved)) != len(moved):
        raise SystemExit("ik_legs: an upper, lower or toe joint is named by two legs")
    return out


def reframe_legs(legs, RW, PW, tnodes):
    """Gives each leg's upper and lower joint the frame the game's solver assumes (nico_IK_legGetLower,
    nico_IK_legCalcAndSetUpper, as every retail IK skeleton is built): the bone to the next joint along the node's
    -Z, the knee's bend about X. X is cross(upper bone, lower bone) in the rest pose, the sense retail LEO's legs have
    with their parameter's flip word (+0x24) set. RW is rewritten in place; the return is each node's constant change
    of frame, R_new = R_old @ C, which the motions apply to every sampled pose."""
    fix = {}
    for u, lo, f in (leg[:3] for leg in legs):
        U, L = PW[lo] - PW[u], PW[f] - PW[lo]
        X = np.cross(U, L)
        n = float(vnorm(X))
        if n < 1e-3 * float(vnorm(U) * vnorm(L)):
            raise SystemExit("ik_legs: %s - %s - %s is straight in the rest pose; the knee's bend axis needs it bent" % (
                tnodes[u]["name"], tnodes[lo]["name"], tnodes[f]["name"]))
        X /= n
        for node, bone in ((u, U), (lo, L)):
            Z = -bone / vnorm(bone)
            F = np.column_stack([X, np.cross(Z, X), Z])
            fix[node] = mm(RW[node].T, F)
            RW[node] = F
    return fix


def ik_option_nodes(legs, opts, tnodes, parent, cskin, ppos, RW, PW):
    """One option node per leg, a child of its last joint (the foot, or the toe) at the sole (the lowest rest-pose
    vertices that joint and the joints under it carry), identity rotation; appended to opts. nico_IK_footPosCalc rays
    the ground under it and entityPerFrameUpdate aims the foot so that this point lands on the hit."""
    out = []
    names = {o["name"] for o in opts}
    for k, leg in enumerate(legs):
        u, lo, f = leg[0], leg[1], leg[-1]
        def under(i):
            while i >= 0:
                if i == f:
                    return True
                i = parent.get(i, -1)
            return False
        pts = np.array([ppos[q] for q, sk in cskin.items() if under(sk[0][0])])
        if not len(pts):
            raise SystemExit("ik_legs %d: no vertex follows %s or a joint under it" % (k, tnodes[f]["name"]))
        y0 = float(pts[:, 1].min())
        low = pts[pts[:, 1] <= y0 + 0.02 * float(np.ptp(pts[:, 1])) + 1e-6]
        sole = np.array([math.fsum(low[:, 0]) / len(low), y0, math.fsum(low[:, 2]) / len(low)])
        name = "OptBone_IKFoot%d" % k
        if name in names:
            raise SystemExit("the target skeleton already has an option node %s" % name)
        t = mm(RW[f].T, sole - PW[f])
        opts.append(dict(name=name, parent=f, t=tuple(float(a) for a in t), q=(0.0, 0.0, 0.0, 1.0)))
        out.append(dict(index=len(opts) - 1, name=name, sole=sole,
                        length=float(sum(vnorm(PW[b] - PW[a]) for a, b in zip(leg, leg[1:])) +
                                     vnorm(sole - PW[f]))))
    return out


def write_ik_defs(args, cfg, legs, ik_opt, tnodes, files, wanted):
    """The game's leg IK switched on by data in the --out group: skelfocus_def rows naming the leg joints and the
    option nodes, a col_2bone_ik_param_def and a mot2_ikctrl_def of five records a leg (nico_IK_footPosCalc,
    legGetLower, legGetUpper, legCalcAndSetUpper, legSetLower, as every retail leg chain; a leg with a toe adds
    LEO_FOOT's legAddSubPosition, and after every leg recomputeAll and its idDetect + legSetLowerFit), made in the
    containers of the donor's (retail LEO_F_FOOT and LEO_FOOT, group 2241), and +0x30 of the chosen motions' records
    naming the chain."""
    import pack_nico_group as P
    from extract_mod_assets import read_group
    from hash_symbols import make_hash
    ik = cfg.get("ik", {})
    gdir = args.out
    gpath = os.path.join(gdir, "group.json")
    man = json.load(open(gpath, encoding="utf-8"))
    ents = man["entries"]

    def rd(e):
        return open(os.path.join(gdir, e["def"]), "rb").read()

    def wr(rel, x):
        os.makedirs(os.path.dirname(os.path.join(gdir, rel)), exist_ok=True)
        with open(os.path.join(gdir, rel), "wb") as f:
            f.write(x)
    # skelfocus_def: the one the skeleton's skelobj_def names at +0x18
    so = [e for e in ents if e["type"] & 0x3FF == 116 and any(
        s["path"] == files["skb"] for s in e.get("payload", {}).get("files", []))]
    if len(so) != 1:
        raise SystemExit("ik: no single skelobj_def loads %s" % files["skb"])
    ref = P.portable_records(rd(so[0]), 36, [0x18, 0x1C, 0x20], [])[0][6]
    sf = [e for e in ents if e["type"] & 0x3FF == 110 and int(e["hash"], 16) == ref[1]]
    if ref[0] != "A" or len(sf) != 1:
        raise SystemExit("ik: the skelobj_def's name table is not a skelfocus_def of this group")
    sf = sf[0]
    sfx = rd(sf)
    rows = [r[0][1].decode("latin1") for r in P.portable_records(sfx, 12, [], [])]
    sf_tw = ref[2]
    add = []

    def row(name):
        if name not in rows:
            rows.append(name)
            add.append((("S", name.encode("latin1")), ("S", name.encode("latin1")), ("v", 0xFFFFFF00)))
        return rows.index(name)
    leg_rows = [(row(tnodes[leg[0]]["name"]), row(tnodes[leg[1]]["name"]), row(tnodes[leg[2]]["name"]),
                 row(o["name"]), row(tnodes[leg[3]]["name"]) if len(leg) == 4 else None)
                for leg, o in zip(legs, ik_opt)]
    if add:
        n0 = len(rows) - len(add)
        wr(sf["def"], P.edit_def(sfx, 12, [], [], inserts={n0: add}))
    # the donor's two defs
    dn = ik.get("donor", {})
    nico = args.nico or W_DEFAULT_NICO()
    if not os.path.exists(nico):
        raise SystemExit("ik: %s absent (the donor defs are read from the game's NICO.DAT; pass --nico)" % nico)
    dents = P.parse_group_blob(read_group(nico, int(dn.get("group", 2241))))

    def donor(name, ty):
        m = [e for e in dents if e["name"] == name and e["type"] & 0x3FF == ty]
        if not m:
            raise SystemExit("ik: donor %s (type %d) not in group %s" % (name, ty, dn.get("group", 2241)))
        return m[0]
    dp, dc = donor(dn.get("param", "LEO_F_FOOT"), 37), donor(dn.get("chain", "LEO_FOOT"), 52)
    base = ik.get("name") or "MOD_" + os.path.basename(os.path.normpath(gdir)).upper() + "_LEGS"
    rec = list(P.portable_records(dp["xff"], 92, [0x3C, 0x40], [])[0])
    s = float(ik.get("spawn_scale", 1.0))
    longest = max(o["length"] for o in ik_opt)
    up, down = float(ik.get("ray_up", longest * s)), float(ik.get("ray_down", 2 * longest * s))
    ground = int(ik.get("ground_list", IK_GROUND_LIST))
    rec[0] = ("v", (rec[0][1] & ~(IK_PARAM_FLAG_ALONG_Y | 0xFFFF)) | IK_PARAM_FLAG_TYPE_LIST | ground)
    rec[3] = ("v", struct.unpack("<I", struct.pack("<f", up))[0])
    rec[4] = ("v", struct.unpack("<I", struct.pack("<f", down))[0])
    px, ph = P.make_def(dp["xff"], base, 92, [tuple(rec)], [0x3C, 0x40], [])
    fh = {fn: make_hash(fn) for fn in IK_FUNCS + IK_TOE_FUNCS}
    dB = set(P.def_parts(dc["xff"])["B"])
    if not set(fh.values()) <= dB:
        raise SystemExit("ik: the donor chain does not name the leg functions")
    chain = []
    sfh = int(sf["hash"], 16)

    def rec_(node, fn):
        chain.append((("A", sfh, sf_tw, node), ("F", fh[fn]), ("A", ph, 0x25, 0)))
    for ru, rl, rf, ro, rt in leg_rows:
        rec_(ro, "nico_IK_footPosCalc")
        if rt is not None:
            rec_(rt, "nico_IK_legAddSubPosition")
        for node, fn in ((rf, "nico_IK_legGetLower"), (rl, "nico_IK_legGetUpper"), (ru, "nico_IK_legCalcAndSetUpper"),
                         (rl, "nico_IK_legSetLower")):
            rec_(node, fn)
    toes = [(ro, rt) for _, _, _, ro, rt in leg_rows if rt is not None]
    if toes:
        chain.append((("v", 0), ("F", fh["nico_IK_recomputeAll"]), ("v", 0)))
        for ro, rt in toes:
            rec_(ro, "nico_IK_idDetect")
            rec_(rt, "nico_IK_legSetLowerFit")
    cx, ch = P.make_def(dc["xff"], base, 12, chain, [0, 8], [4])
    # the motions that fit their feet: the records named (+0x00, write_motion_table) as the wanted motions
    names = {m.encode("latin1") for m in wanted}
    first, set_count = None, 0
    for i, e in enumerate(ents):
        if e["type"] & 0x3FF != 30:
            continue
        x = rd(e)
        recs = P.portable_records(x, MOTION_SIZE, MOTION_REFS, MOTION_FREFS)
        sets = {(k, MK_IK): ("A", ch, 0x34, 0) for k, r in enumerate(recs)
                if r[MK_NAME // 4][0] == "S" and r[MK_NAME // 4][1] in names}
        if sets:
            wr(e["def"], P.edit_def(x, 220, MOTION_REFS, [], sets=sets))
            first = i if first is None else first
            set_count += len(sets)
    if first is None:
        raise SystemExit("ik: no motion record plays the motions %s" % ", ".join(wanted))
    new = [{"type": dp["type"], "name": base, "hash": "0x%08x" % ph,
            "def": "defs/col_2bone_ik_param_def/%s.xff2" % base},
           {"type": dc["type"], "name": base, "hash": "0x%08x" % ch, "def": "defs/mot2_ikctrl_def/%s.xff2" % base}]
    for e in new:
        if any(int(o["hash"], 16) == int(e["hash"], 16) for o in ents):
            raise SystemExit("ik: the group already has an entry hashed %s" % e["hash"])
    wr(new[0]["def"], px)
    wr(new[1]["def"], cx)
    man["entries"] = ents[:first] + new + ents[first:]
    with open(gpath, "w", encoding="utf-8", newline="\n") as f:
        json.dump(man, f, indent=1)
        f.write("\n")
    print("ik: %d legs (%d with a toe), %d chain records (%s), parameter %s (flags 0x%x, ray up %.2f down %.2f), "
          "skelfocus %s + %d rows, %d motion records of %s" % (
              len(legs), len(toes), len(chain), base, base, rec[0][1], up, down, sf["name"], len(add), set_count,
              ", ".join(wanted)))


def W_DEFAULT_NICO():
    import write_mod_assets
    return write_mod_assets.DEFAULT_NICO


def verify_ik(odir, files, legs, ik_opt):
    """Reads the written skeleton back: each leg's lower and foot joints on -Z of their parent's frame, the two
    frames' X axes the same at rest, the option node under the foot; and how far each motion's knee turns off X (the
    solver bends about X only)."""
    nodes, _, opts = read_skb(open(os.path.join(odir, files["skb"]), "rb").read())
    wm = target_world(nodes)
    worst = 0.0
    for k, (leg, o) in enumerate(zip(legs, ik_opt)):
        u, lo, f = leg[:3]
        offs = []
        for c in (lo, f):
            t = np.array(nodes[c]["t"])
            offs.append(math.degrees(math.acos(max(-1.0, min(1.0, -t[2] / np.linalg.norm(t))))))
        xd = float(np.dot(wm[u][:3, 0], wm[lo][:3, 0]))
        worst = max(worst, max(offs), math.degrees(math.acos(max(-1.0, min(1.0, xd)))))
        op = opts[o["index"]]
        if op["name"] != o["name"] or op["parent"] != leg[-1]:
            raise SystemExit("verify ik: option node %d reads back as %s under %d" % (o["index"], op["name"],
                                                                                      op["parent"]))
        print("verify ik: leg %d (%s): lower and foot off -Z by %.4f, %.4f deg; X axes agree to %.4f deg; "
              "%s at (%.2f, %.2f, %.2f) under %s" % (
                  k, ", ".join(nodes[i]["name"] for i in leg), offs[0], offs[1],
                  math.degrees(math.acos(max(-1.0, min(1.0, xd)))), op["name"], *op["t"], nodes[leg[-1]]["name"]))
    for p in sorted(os.listdir(os.path.join(odir, os.path.dirname(files["anim"])))):
        full = os.path.join(odir, os.path.dirname(files["anim"]), p)
        try:
            frames, tracks = E.decode_anb(open(full, "rb").read())
        except Exception:
            continue
        if len(tracks) != len(nodes) or any(t[1] is None for t in tracks):
            continue
        off = 0.0
        for lo in (leg[1] for leg in legs):
            for x, y, z, w in tracks[lo][1]:
                # swing-twist about X: the twist is (x, 0, 0, w); the swing is q times the twist's inverse
                n = math.hypot(x, w) or 1.0
                tx, tw = x / n, w / n
                sy, sz = y * tw - z * tx, z * tw + y * tx
                off = max(off, math.degrees(2 * math.asin(min(1.0, math.hypot(sy, sz)))))
        if off > 1.0:
            print("verify ik: %s: a knee turns up to %.1f deg off its X axis (the solver keeps only the X bend)" % (
                p, off))
    # float32 frames composed down the hip chain: the Fox's fore legs read 0.007 deg, its four-joint hind legs 0.035
    ok = worst < 0.1
    print("IK_FRAMES_VERDICT: %s (largest frame error %.5f deg)" % ("PASS" if ok else "FAIL", worst))
    return 0 if ok else 2


# ----------------------------------------------------------------------------------------- import

# ----------------------------------------------------------------------------------------- textures

# A texture's edge. The game uploads the textures a draw samples into the GS's "image" block (graphInit: 16187 blocks
# of 256 bytes less the frame buffers), a cache it empties when one does not fit (texTransResolve's outOfVram), so the
# limit is per texture: retail PAL draws at 512x448 (screenEnv, read in a run), leaving 5435 blocks; a 512x512 PSMT8
# texture takes 1024. Without a size, a texture takes its image's edge up to DEFAULT_TEX_EDGE.
MAX_TEX_EDGE = 512
DEFAULT_TEX_EDGE = 256


def quantize_texture(img, size):
    """A PIL image as a size x size PSMT8 texture: (indices, 256 (r, g, b, a) with a in GS units)."""
    from PIL import Image
    img = img.convert("RGBA").resize((size, size), Image.LANCZOS)
    alpha = np.asarray(img)[:, :, 3]
    q = img.convert("RGB").quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = q.getpalette()[:768]
    pal += [0] * (768 - len(pal))
    ind = np.asarray(q, dtype=np.uint8)
    a_by = {}
    for i, a in zip(ind.ravel(), alpha.ravel()):
        a_by.setdefault(int(i), []).append(int(a))
    palette = [(pal[3 * i], pal[3 * i + 1], pal[3 * i + 2],
                (int(round(np.mean(a_by[i]) * 128 / 255)) if i in a_by else 0x80)) for i in range(256)]
    return ind.tobytes(), palette


def template_texture_slots(gdir, nmo):
    """The template NMO's texture records: [dict(slot, symbol (the name it imports), entry (the texlist_def whose NTO
    exports it), path (that NTO under files/), texseg (the texseg_def listing that entry, or None))]."""
    from pack_nico_group import def_parts
    c = Xff(nmo)
    tex_off, tex_n = struct.unpack_from("<2I", c.rodata, c.entry + 0x40)
    man = json.load(open(os.path.join(gdir, "group.json"), encoding="utf-8"))
    exports = {}
    for e in man["entries"]:
        if e["type"] & 0x3FF != 1 or "payload" not in e:
            continue
        for fr in e["payload"]["files"]:
            p = os.path.join(gdir, "files", *fr["path"].split("/"))
            if fr["path"].endswith(".nto") and os.path.exists(p):
                for s in Xff(open(p, "rb").read()).symbols:
                    if s["name"]:
                        exports[s["name"]] = (e, fr["path"])
    segs = [(e, def_parts(open(os.path.join(gdir, *e["def"].split("/")), "rb").read())["A"][1:])
            for e in man["entries"] if e["type"] & 0x3FF == 2]
    out = []
    for i in range(tex_n):
        o = tex_off + 32 * i
        imp = [r[1] for r in c.rel if o <= r[0] < o + 32 and r[1] != 1]
        sym = c.symbols[imp[0]]["name"] if len(imp) == 1 else None
        e, path = exports.get(sym, (None, None))
        seg = None
        if e is not None:
            h = int(e["hash"], 16)
            seg = next((s["name"] for s, rows in segs if any(r[1] == h for r in rows)), None)
        out.append(dict(slot=i, symbol=sym, entry=e and e["name"], path=path, texseg=seg))
    return out


def image_label(g, tex_index):
    t = g.j["textures"][tex_index]
    im = g.j["images"][t["source"]]
    return im.get("name") or os.path.basename(im.get("uri", "")) or "image %d" % t["source"]


def overlay_texture(g, mat, prim):
    """A material marked aom_overlay (extras, or the map's materials entry "overlay": true): its second texture, drawn
    in a second pass over the base colour as the retail stone's moss and dirt are (encode_mod_assets.second_texture).
    The texture is the material's occlusionTexture (in Blender: an image into the glTF Material Output's Occlusion,
    through a UV Map node naming the second UV map); its texCoord names the UV set (TEXCOORD_n, 1 for a second UV
    map). -> (glTF texture index, the primitive's UVs for it) or None for a material without the mark."""
    ot = mat.get("occlusionTexture")
    if ot is None:
        raise SystemExit("material %s: aom_overlay needs an occlusionTexture (the overlay image on the second UV map)"
                         % mat.get("name", "?"))
    attr = "TEXCOORD_%d" % int(ot.get("texCoord", 0))
    if attr not in prim["attributes"]:
        raise SystemExit("material %s: its overlay reads %s, which the mesh has not" % (mat.get("name", "?"), attr))
    return ot["index"], g.acc(prim["attributes"][attr])


def game_overlay_uvs(g, mat, prim):
    """A material's aom_game_overlay: the UV set its second pass reads, the occlusionTexture's texCoord when the
    material has one (the modder's preview image, not embedded), else TEXCOORD_1 (Blender's second UV map)."""
    ot = mat.get("occlusionTexture")
    attr = "TEXCOORD_%d" % int(ot.get("texCoord", 0) if ot else 1)
    if attr not in prim["attributes"]:
        raise SystemExit("material %s: its game overlay reads %s, which the mesh has not" % (mat.get("name", "?"), attr))
    return g.acc(prim["attributes"][attr])


def game_texture_plan(args, names, gslot, next_new, slots):
    """The game textures a model draws by name (aom_game_texture, aom_game_overlay, the fur block's "game"): {name:
    dict(name, slot, new, dims, format, groups, stages, needs, game=True)}. One the template already imports keeps its
    record (gslot); any other is a new texture record importing the name, sized as the disc's texture, with no NTO or
    texlist_def in the group: the game resolves it from whichever loaded group exports it."""
    if not names:
        return {}
    import export_game_textures as GT
    nico = args.nico or os.environ.get("AOM_DISC_DIR") and os.path.join(os.environ["AOM_DISC_DIR"], "NICO.DAT") \
        or W_DEFAULT_NICO()
    if not os.path.exists(nico):
        raise SystemExit("game textures (%s) are looked up in the game's NICO.DAT: give --nico" % ", ".join(names))
    tex, seg_of = GT.scan(nico)
    out = {}
    for n in names:
        t = tex.get(n)
        if t is None:
            raise SystemExit("game texture %r is not on the disc (tools/export_game_textures.py --index-only lists "
                             "the names)" % n)
        if n in gslot:
            slot, new = gslot[n], False
        else:
            slot, new, next_new = next_new, True, next_new + 1
        stages = sorted({s for gi in t["groups"] for s in seg_of.get(gi, ())})
        own = not new and slots[slot]["path"] is not None
        out[n] = dict(name=n, slot=slot, new=new, dims=(t["w"], t["h"]), format=GT.PSM_NAMES.get(t["psm"], "?"),
                      groups=t["groups"], stages=stages, game=True, donor=None,
                      needs="the template group exports it (%s)" % slots[slot]["path"] if own else
                      "one of stages %s (groups %s) loaded first: colossus.spawn texture_stages" % (
                          ", ".join(map(str, stages)) or "none", ", ".join(map(str, t["groups"]))))
    return out


def surface_sources(surf_keys, clear, death=(), looks=None, template_rec=None):
    """encode_nmo's surface_src for each (template record, texture slot[, overlay slot]) key; the surfaces numbered in
    `death` take the death-mask flags; looks {key: dict(sigil, clamp2)} draws a key's surface as a sigil (SIGIL_SET)
    and with its overlay's CLAMP_2, from template_rec(record) -> the template record's bytes."""
    out = []
    for i, k in enumerate(surf_keys):
        d = dict(src=k[0], texture=k[1], clear=clear.get(k[0], 0))
        if len(k) > 2:
            d["texture2"] = k[2]
        lk = (looks or {}).get(k)
        if lk and i not in death:
            if lk["sigil"]:
                d["set"] = SIGIL_SET
            if lk["sigil"] or lk["clamp2"] is not None:
                d["raw"] = patched_record(template_rec(k[0]), lk["sigil"], len(k) > 2, lk["clamp2"])
        if i in death:
            d["clear"] |= DEATH_MASK_CLEAR
            d["set"] = DEATH_MASK_SET
        out.append(d)
    return out


def verify_death_masks(gdir, nmo_rel, death):
    """Each death-mask surface reads back with bit 17 set (and 8, 24 clear) and has geometry. -> 0 ok / 2."""
    if not death:
        return 0
    c = Xff(open(os.path.join(gdir, "files", *nmo_rel.split("/")), "rb").read())
    srf_off = struct.unpack_from("<I", c.rodata, c.entry + 0x50)[0]
    geo, gcnt = struct.unpack_from("<2I", c.rodata, c.entry + 0x60)
    bad = 0
    for si in sorted(death):
        fl, kind = struct.unpack_from("<II", c.rodata, srf_off + 288 * si + 0x18)
        tri = sum(struct.unpack_from("<I", c.rodata, geo + 32 * g + 0x14)[0] for g in range(gcnt)
                  if struct.unpack_from("<I", c.rodata, geo + 32 * g + 8)[0] == si)
        ok = fl & DEATH_MASK_SET == DEATH_MASK_SET and not fl & DEATH_MASK_CLEAR and kind == 1 and tri > 0
        print("verify: surface %d death mask, flags 0x%08x kind %d, %d triangles%s" % (
            si, fl, kind, tri, "" if ok else "  MISMATCH"))
        bad += not ok
    return 2 if bad else 0


def verify_looks(gdir, nmo_rel, surf_keys, looks):
    """Each sigil surface reads back with SIGIL_SET's flags (and, with two textures, ALPHA_2 = ALPHA_1 and
    CLAMP_2 = CLAMP_1), each overlay with its CLAMP_2. -> 0 ok / 2."""
    c = Xff(open(os.path.join(gdir, "files", *nmo_rel.split("/")), "rb").read())
    srf_off = struct.unpack_from("<I", c.rodata, c.entry + 0x50)[0]
    bad = 0
    for si, k in enumerate(surf_keys):
        lk = looks.get(k)
        if not lk or not (lk["sigil"] or lk["clamp2"] is not None):
            continue
        rec = c.rodata[srf_off + 288 * si:srf_off + 288 * si + 288]
        fl, kind = struct.unpack_from("<II", rec, 0x18)
        ad = {r: struct.unpack_from("<Q", rec, ad_entry(rec, r))[0] if ad_entry(rec, r) is not None else None
              for r in (GS_ALPHA_1, GS_ALPHA_2, GS_CLAMP_1, GS_CLAMP_2)}
        ok = True
        if lk["sigil"]:
            ok = fl & SIGIL_SET == SIGIL_SET and (kind != 2 or (ad[GS_ALPHA_2] == ad[GS_ALPHA_1] and (
                lk["clamp2"] is not None or ad[GS_CLAMP_2] == ad[GS_CLAMP_1])))
        if lk["clamp2"] is not None:
            ok = ok and ad[GS_CLAMP_2] == lk["clamp2"]
        print("verify: surface %d %s, flags 0x%08x kind %d, ALPHA_1 0x%x ALPHA_2 0x%x CLAMP_1 0x%x CLAMP_2 0x%x%s" % (
            si, "sigil" if lk["sigil"] else "overlay", fl, kind, ad[GS_ALPHA_1] or 0, ad[GS_ALPHA_2] or 0,
            ad[GS_CLAMP_1] or 0, ad[GS_CLAMP_2] or 0, "" if ok else "  MISMATCH"))
        bad += not ok
    return 2 if bad else 0


def verify_overlays(gdir, nmo_rel, surf_keys):
    """Each surface with an overlay reads back as a kind-2 record drawing it second (+0x3C), its packet's ST UNPACK
    carrying the second set (V4-16 in slot 3, decode_nmo_vif reading the first two lanes). -> 0 ok / 2."""
    if not any(len(k) > 2 for k in surf_keys):
        return 0
    c = Xff(open(os.path.join(gdir, "files", *nmo_rel.split("/")), "rb").read())
    srf_off = struct.unpack_from("<I", c.rodata, c.entry + 0x50)[0]
    geo, gcnt = struct.unpack_from("<2I", c.rodata, c.entry + 0x60)
    bad = 0
    for si, k in enumerate(surf_keys):
        kind, = struct.unpack_from("<I", c.rodata, srf_off + 288 * si + 0x1C)
        t2, = struct.unpack_from("<i", c.rodata, srf_off + 288 * si + 0x3C)
        v4 = []
        for gi in range(gcnt):
            size, _l, surf, _n, at = struct.unpack_from("<5I", c.rodata, geo + 32 * gi)
            if surf == si:
                pk = bytes(c.rodata[at:at + size])
                v4.append(any(pk[q + 3] == 0x6D and pk[q] == 3 for q in range(12, len(pk) - 3, 4)))
        want = len(k) > 2
        ok = (kind == 2 and t2 == k[2] and v4 and all(v4)) if want else not any(v4)
        if want or not ok:
            print("verify: surface %d kind %d, second texture slot %d, second uv set %s%s" % (
                si, kind, t2, "yes" if v4 and all(v4) else "no", "" if ok else "  MISMATCH"))
        bad += not ok
    return 2 if bad else 0


def plan_textures(cfg, g, model_tex, slots, reserved, default_prefix):
    """Each base-colour texture of the model (model_tex: glTF texture indices, one per image, in first use) its own
    game texture: [dict(tex, label, slot, size, name, new (a record the template lacks), donor (the template slot it
    is copied from))]. The map's "textures" (or the one-entry "texture") lists entries {"image": the glTF image's name,
    file name or index (optional), "index": the target NMO texture slot (optional), "size", "name"}; an entry with an
    "image" goes to that image, the others to the remaining images in order. A texture without a slot takes a
    template slot no entry names and no untextured surface draws with (`reserved`), else a new one."""
    ents = list(cfg.get("textures") or ([cfg["texture"]] if "texture" in cfg else []))
    for e in ents:
        for k in e:
            if k not in ("image", "index", "size", "name"):
                raise SystemExit("map textures: unknown key %s" % k)
    labels = [image_label(g, t) for t in model_tex]
    srcs = [g.j["textures"][t]["source"] for t in model_tex]
    chosen = [None] * len(model_tex)
    for e in ents:
        if "image" not in e:
            continue
        im = e["image"]
        hit = [i for i in range(len(model_tex)) if im in (labels[i], srcs[i])]
        if len(hit) != 1:
            raise SystemExit("map textures: image %r names %d of the model's textures (%s)" % (
                im, len(hit), ", ".join(labels)))
        if chosen[hit[0]] is not None:
            raise SystemExit("map textures: two entries for image %r" % im)
        chosen[hit[0]] = e
    rest = iter(e for e in ents if "image" not in e)
    for i in range(len(model_tex)):
        if chosen[i] is None:
            chosen[i] = next(rest, {})
    left = list(rest)
    if left:
        raise SystemExit("map textures: %d entries more than the model's %d textures" % (len(left), len(model_tex)))
    named = {int(e["index"]) for e in chosen if "index" in e}
    free = [s["slot"] for s in slots if s["slot"] not in named and s["slot"] not in reserved and s["path"]]
    plan, next_new = [], len(slots)
    for i, (t, e) in enumerate(zip(model_tex, chosen)):
        if "index" in e:
            slot = int(e["index"])
            if not 0 <= slot < len(slots):
                raise SystemExit("map textures: index %d; the template has slots 0..%d (leave it out for a new one)"
                                 % (slot, len(slots) - 1))
            if slots[slot]["path"] is None:
                raise SystemExit("map textures: slot %d's texture file is not in the template group" % slot)
        elif free:
            slot = free.pop(0)
        else:
            slot, next_new = next_new, next_new + 1
        im = g.image(t)
        size = int(e.get("size", min(DEFAULT_TEX_EDGE, max(8, 1 << int(math.log2(max(im.size)))))))
        if size & (size - 1) or not 8 <= size <= MAX_TEX_EDGE:
            raise SystemExit("texture %s: size %d; a power of two from 8 to %d" % (labels[i], size, MAX_TEX_EDGE))
        new = slot >= len(slots)
        name = e.get("name") or ("%s_t%d" % (default_prefix, i) if new else None)
        if name is not None and not (0 < len(name) <= 63 and name.isascii() and name.isprintable()):
            raise SystemExit("texture name %r: 1 to 63 printable ASCII characters" % name)
        plan.append(dict(tex=t, label=labels[i], slot=slot, size=size, name=name, new=new, donor=None))
    used = [p["slot"] for p in plan]
    if len(set(used)) != len(used):
        raise SystemExit("map textures: two textures in one slot (%s)" % used)
    names = [p["name"] or slots[p["slot"]]["symbol"] for p in plan]
    if len(set(names)) != len(names):
        raise SystemExit("map textures: two textures named alike (%s)" % names)
    return plan


def add_texture_entries(gdir, adds):
    """New textures' group entries: per add (dict(name, path, donor: the texlist_def entry to copy, texseg)), a
    texlist_def `tex_<name>` copied from the donor with its NTO at `path`, its hash appended to the texseg_def's rows
    (the textures a model's segment lists, as every retail texseg holds them). -> {name: hash}."""
    from extract_mod_assets import replace_def_strings, safe
    from pack_nico_group import def_parts, rename_def
    from nmo_file import texseg_build
    mp = os.path.join(gdir, "group.json")
    man = json.load(open(mp, encoding="utf-8"))
    by = {(e["type"] & 0x3FF, e["name"]): e for e in man["entries"]}
    hashes = {}
    for ad in adds:
        d = by[(1, ad["donor"])]
        ename = "tex_" + ad["name"]
        if (1, ename) in by:
            raise SystemExit("texture %s: the group already has a texlist_def %s" % (ad["name"], ename))
        x = open(os.path.join(gdir, *d["def"].split("/")), "rb").read()
        x, h = rename_def(x, ename)
        x = replace_def_strings(x, {d["payload"]["files"][0]["path"]: ad["path"]})
        rel = "%s/%s.xff2" % (d["def"].rsplit("/", 1)[0], safe(ename))
        with open(os.path.join(gdir, *rel.split("/")), "wb") as f:
            f.write(x)
        e = collections.OrderedDict(type=d["type"], name=ename, hash="0x%08x" % h, def_=rel, payload=dict(
            name=ename, files=[dict(path=ad["path"], elem=0, field=0)]))
        man["entries"].insert(man["entries"].index(d) + 1, e)
        by[(1, ename)] = e
        hashes[ad["name"]] = h
        if ad["texseg"]:
            s = by[(2, ad["texseg"])]
            sp = os.path.join(gdir, *s["def"].split("/"))
            sx = open(sp, "rb").read()
            rows = [r[1] for r in def_parts(sx)["A"][1:]]
            with open(sp, "wb") as f:
                f.write(texseg_build(sx, rows + [h]))
    with open(mp, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(man, indent=1).replace('"def_"', '"def"') + "\n")
    return hashes


def verify_textures(gdir, nmo_rel, plan, surf_keys, mats, gplan=None):
    """The textures read back as the game resolves them: each NMO texture record's import names a symbol exported by
    the NTO of a texlist_def in the group, the record's size is that NTO's, and each surface draws (+0x2C) the slot
    its materials' texture took; a game texture's record imports its name at the disc texture's size. -> 0 ok / 2."""
    from pack_nico_group import def_parts
    bad = 0
    nmo = open(os.path.join(gdir, "files", *nmo_rel.split("/")), "rb").read()
    slots = template_texture_slots(gdir, nmo)
    c = Xff(nmo)
    tex_off, _ = struct.unpack_from("<2I", c.rodata, c.entry + 0x40)
    srf_off, srf_n = struct.unpack_from("<2I", c.rodata, c.entry + 0x50)
    man = json.load(open(os.path.join(gdir, "group.json"), encoding="utf-8"))
    segs = {e["name"]: {r[1] for r in def_parts(open(os.path.join(gdir, *e["def"].split("/")), "rb").read())["A"][1:]}
            for e in man["entries"] if e["type"] & 0x3FF == 2}
    hash_of = {e["name"]: int(e["hash"], 16) for e in man["entries"] if e["type"] & 0x3FF == 1}
    for p in plan:
        s = slots[p["slot"]]
        w, h = struct.unpack_from("<HH", c.rodata, tex_off + 32 * p["slot"] + 0x1C)
        ok = s["path"] is not None and (p["name"] is None or s["symbol"] == p["name"])
        if ok:
            gs = struct.unpack_from("<I", Xff(open(os.path.join(gdir, "files", *s["path"].split("/")), "rb").read())
                                    .rodata, 0x1C)[0]
            ok = (1 << (gs >> 16 & 0xF), 1 << (gs >> 20 & 0xF)) == (w, h) == (p["size"], p["size"]) and gs & 0xFF == 0x13
        inseg = s["texseg"] is not None and hash_of.get(s["entry"]) in segs.get(s["texseg"], ())
        print("verify: texture %s -> slot %d %s %dx%d, file %s (%s), segment %s%s" % (
            p["label"], p["slot"], s["symbol"], w, h, s["path"], s["entry"], s["texseg"],
            "" if ok and inseg else "  MISMATCH"))
        bad += not (ok and inseg)
    for p in sorted((gplan or {}).values(), key=lambda q: q["slot"]):
        s = slots[p["slot"]] if p["slot"] < len(slots) else dict(symbol=None, path=None)
        w, h = struct.unpack_from("<HH", c.rodata, tex_off + 32 * p["slot"] + 0x1C)
        ok = s["symbol"] == p["name"] and (w, h) == p["dims"]
        print("verify: game texture %s -> slot %d imports %s %dx%d, %s%s" % (
            p["name"], p["slot"], s["symbol"], w, h,
            "exported in this group by %s" % s["path"] if s["path"] else "resolved from another loaded group",
            "" if ok else "  MISMATCH"))
        bad += not ok
    for si in range(srf_n):
        drawn = struct.unpack_from("<i", c.rodata, srf_off + 288 * si + 0x2C)[0]
        want = surf_keys[si][1]
        ms = [m["name"] for m in mats if m["srf"] == surf_keys[si]]
        print("verify: surface %d (%s) draws texture slot %d (%s)%s" % (
            si, ", ".join(ms) or "fur shell", drawn, slots[drawn]["symbol"] if 0 <= drawn < len(slots) else "?",
            "" if want is None or drawn == want else "  MISMATCH"))
        bad += want is not None and drawn != want
    return 2 if bad else 0


def dep_corner_poses(deps, cskin, poses, bones, RW, PW, ppos):
    """Each dependent surface's three corners in its owner node's frame, in every pose: (surfaces, poses x 3, 3). A
    corner is the weighted sum of its nodes' copies in influence order, carried into the owner's frame by the owner's
    rigid inverse; every pose at once."""
    if not deps:
        return np.zeros((0, 0, 3))
    cq = sorted({q for d in deps for q in d["qs"]})
    crow = {q: k for k, q in enumerate(cq)}
    by_n = collections.defaultdict(list)
    for q in cq:
        by_n[len(cskin[q])].append(q)
    sets = []
    for _n, qs_n in sorted(by_n.items()):
        sets.append((np.array([crow[q] for q in qs_n], int),
                     np.array([[bn for bn, _ in cskin[q]] for q in qs_n], int),
                     np.array([[w for _, w in cskin[q]] for q in qs_n], float),
                     np.array([[mm(RW[bn].T, ppos[q] - PW[bn]) for bn, _ in cskin[q]] for q in qs_n], float)))
    owner = np.array([d["owner"] for d in deps], int)
    rows = np.array([[crow[q] for q in d["qs"]] for d in deps], int)
    out = []
    for qs_rot in poses:
        wm = node_worlds(bones, qs_rot)
        M = np.array([wm[i] for i in range(len(bones))])
        cp = np.zeros((len(cq), 3))
        for crows, nodes, ws, locs in sets:
            acc = None
            for k in range(nodes.shape[1]):
                Mk = M[nodes[:, k]]
                v = ws[:, k, None] * (mv(Mk[:, :3, :3], locs[:, k]) + Mk[:, :3, 3] * 1.0)
                acc = 0.0 + v if acc is None else acc + v
            cp[crows] = acc
        Mo = M[owner]
        Rt = np.swapaxes(Mo[:, :3, :3], 1, 2)
        ti = -mv(Rt, Mo[:, :3, 3])
        out.append(mv(Rt[:, None], cp[rows]) + ti[:, None] * 1.0)
    return np.stack(out, axis=1).reshape(len(deps), -1, 3)


def skinned_ledges(ppos, ctris, edge_of, tri_words):
    """map "ledges": true. The collision edges to flag as ledges, measured in the rest pose: E.ledge_edges' rule (a
    convex edge where a top meets a side) on edges whose two faces are both not climbable (SLIP set: armour, stone),
    as the retail colossi's flagged edges are. -> {triangle: (edge, ...)}, both halves of each edge."""
    tris = [qs for _, _, _, qs in ctris]
    links = []
    for qs in tris:
        links.append([((edge_of.get((qs[(e + 1) % 3], qs[e])) or [None])[0],) for e in range(3)])
    links = [[nb if nb[0] is not None else None for nb in row] for row in links]
    found = E.ledge_edges([tuple(p) for p in ppos], tris, links, allow=lambda t: bool(tri_words[t] & ATTR_SLIP))
    out = collections.defaultdict(list)
    for t, e in sorted(found):
        out[t].append(e)
    return {t: tuple(es) for t, es in out.items()}


def run(args):
    cfg = json.load(open(args.map, encoding="utf-8"))
    g = Gltf(args.model)
    refuse_game_data(g)
    tdir = os.path.join(args.template, "files")
    files = cfg["files"]

    def tpl(rel):
        return open(os.path.join(tdir, rel), "rb").read()
    tnodes, troot, topts = read_skb(tpl(files["skb"]))
    tidx = {n["name"]: i for i, n in enumerate(tnodes)}
    if len(tnodes) > 128:
        raise SystemExit("the target has %d nodes; collision groups allow 128" % len(tnodes))
    joints = cfg["joints"]
    gidx = {n.get("name"): i for i, n in enumerate(g.nodes)}
    for gn, tn in joints.items():
        if gn not in gidx or tn not in tidx:
            raise SystemExit("joint map: %s -> %s names a missing node" % (gn, tn))
    tmap = {tidx[tn]: gidx[gn] for gn, tn in joints.items()}  # target node -> glTF node
    gmap = {v: k for k, v in tmap.items()}  # glTF node -> target node
    if 0 not in tmap or tnodes[0]["parent"] >= 0:
        raise SystemExit("a joint must map to target node 0, the target's root")

    def mapped_ancestor(gi):
        while gi in g.parent:
            gi = g.parent[gi]
            if gi in gmap:
                return gmap[gi]
        return -1
    parent = {}
    for ti, gi in tmap.items():
        parent[ti] = mapped_ancestor(gi) if ti != 0 else -1
        if ti != 0 and parent[ti] < 0:
            raise SystemExit("joint %s has no mapped ancestor" % g.nodes[gi]["name"])
    scale = float(cfg.get("scale", 1.0))
    W = g.world_rest()
    hip = W[tmap[0]][:3, 3].copy()

    def gpos(p):
        return scale * mm(MIRROR, np.asarray(p, float) - hip)

    def grot(m):
        r = m[:3, :3] / vnorm(m[:3, :3].T)
        return mm(mm(MIRROR, r), MIRROR)
    RW = {ti: grot(W[gi]) for ti, gi in tmap.items()}
    PW = {ti: gpos(W[gi][:3, 3]) for ti, gi in tmap.items()}
    legs = ik_legs(cfg, tidx, parent)
    reframe = reframe_legs(legs, RW, PW, tnodes)
    # ---- skeleton
    bones = []
    for i, tn in enumerate(tnodes):
        if i in tmap:
            p = parent[i]
            if p < 0:
                rl, tl = RW[i], np.zeros(3)
            else:
                rl = mm(RW[p].T, RW[i])
                tl = mm(RW[p].T, PW[i] - PW[p])
            bones.append(dict(name=tn["name"], parent=p, t=tuple(float(a) for a in tl), q=stored(rl)))
        else:
            bones.append(dict(name=tn["name"], parent=tn["parent"], t=(0.0, 0.0, 0.0), q=(0.0, 0.0, 0.0, 1.0)))
    # ---- mesh
    skin_nodes = [i for i, n in enumerate(g.nodes) if "mesh" in n and "skin" in n and not is_collision_node(n)]
    if not skin_nodes:
        raise SystemExit("no skinned mesh")
    mnode = g.nodes[skin_nodes[0]]
    skin = g.j["skins"][mnode["skin"]]
    jmap = []
    for gi in skin["joints"]:
        jmap.append(gmap.get(gi, mapped_ancestor(gi) if gi != tmap[0] else 0))
    P, UV, SK, T, TM, UV2 = [], [], [], [], [], []
    mats, mat_ids, model_tex, tex_of_src = [], {}, [], {}
    default_kind = cfg.get("default_surface", "skin")
    for prim in g.j["meshes"][mnode["mesh"]]["primitives"]:
        if prim.get("mode", 4) != 4:
            raise SystemExit("only triangle primitives are imported")
        a = prim["attributes"]
        pos = g.acc(a["POSITION"])
        uv = g.acc(a["TEXCOORD_0"]) if "TEXCOORD_0" in a else np.zeros((len(pos), 2))
        jj = g.acc(a["JOINTS_0"])
        ww = g.acc(a["WEIGHTS_0"])
        idx = g.acc(prim["indices"]).ravel() if "indices" in prim else np.arange(len(pos))
        mat = g.j["materials"][prim["material"]] if "material" in prim else {"name": "(none)"}
        bct = mat.get("pbrMetallicRoughness", {}).get("baseColorTexture")
        mt = None
        if material_settings(mat, cfg, default_kind)[0]["game_texture"]:
            bct = None  # the image is the modder's preview of the game texture: not embedded
        if bct is not None:  # one game texture per image: two glTF textures over one image share it
            src = g.j["textures"][bct["index"]]["source"]
            if src not in tex_of_src:
                tex_of_src[src] = len(model_tex)
                model_tex.append(bct["index"])
            mt = tex_of_src[src]
        mkey = prim.get("material", -1)
        if mkey not in mat_ids:
            st, why = material_settings(mat, cfg, default_kind)
            check_settings("material %s" % mat.get("name", mkey), st)
            mat_ids[mkey] = len(mats)
            mats.append(dict(name=mat.get("name", str(mkey)), st=st, why=why, tex=mt, tex2=None))
        mi = mat_ids[mkey]
        uv2 = None
        if mats[mi]["st"]["game_overlay"]:
            uv2 = game_overlay_uvs(g, mat, prim)
            if mat.get("occlusionTexture"):
                mats[mi]["clamp2"] = sampler_clamp(g, mat["occlusionTexture"]["index"],
                                                   "material %s's overlay" % mats[mi]["name"])
        elif mats[mi]["st"]["overlay"]:
            ot, uv2 = overlay_texture(g, mat, prim)
            mats[mi]["clamp2"] = sampler_clamp(g, ot, "material %s's overlay" % mats[mi]["name"])
            src = g.j["textures"][ot]["source"]
            if src not in tex_of_src:
                tex_of_src[src] = len(model_tex)
                model_tex.append(ot)
            mats[mi]["tex2"] = tex_of_src[src]
        base = len(P)
        for k in range(len(pos)):
            acc = collections.defaultdict(float)
            for j4, w4 in zip(jj[k], ww[k]):
                if w4 > 0:
                    t_node = jmap[int(j4)]
                    if t_node < 0:
                        raise SystemExit("a weighted joint has no mapped ancestor")
                    acc[t_node] += float(w4)
            sk = sorted(acc.items(), key=lambda t: -t[1])[:3]
            sk = [(b, w) for b, w in sk if w >= 1.0 / 255] or sk[:1]
            tot = sum(w for _, w in sk)
            SK.append(tuple((b, round(w / tot, 5)) for b, w in sk))
            P.append(gpos(pos[k]))
            UV.append((float(uv[k][0]), float(uv[k][1])))
            UV2.append(None if uv2 is None else (float(uv2[k][0]), float(uv2[k][1])))
        for k in range(0, len(idx) - 2, 3):
            ia, ib, ic = (base + int(v) for v in idx[k:k + 3])
            T.append((ia, ic, ib))  # mirrored: reverse the winding
            TM.append(mi)
    # Weld: render vertices by (position, uv, skin); positions alone for normals and collision.
    pkey, rkey = {}, {}
    pid, rid = [], []
    rverts = []
    for k in range(len(P)):
        pk = tuple(np.round(P[k], 5))
        pid.append(pkey.setdefault(pk, len(pkey)))
        rk = (pk, tuple(np.round(UV[k], 5)), SK[k])
        if UV2[k] is not None:
            rk += (tuple(np.round(UV2[k], 5)),)
        if rk not in rkey:
            rkey[rk] = len(rverts)
            rverts.append(k)
        rid.append(rkey[rk])
    ppos = np.zeros((len(pkey), 3))
    for k in range(len(P)):
        ppos[pid[k]] = P[k]
    pn = np.zeros((len(pkey), 3))
    tris, tmat = [], []
    for (a, b, c), mi in zip(T, TM):
        fa, fb, fc = pid[a], pid[b], pid[c]
        if len({fa, fb, fc}) < 3:
            continue
        pn[[fa, fb, fc]] += np.cross(ppos[fb] - ppos[fa], ppos[fc] - ppos[fa])
        tris.append((a, b, c))
        tmat.append(mi)
    pn /= np.maximum(vnorm(pn)[:, None], 1e-12)
    vtx = []
    for k in rverts:
        vtx.append(dict(p=tuple(float(a) for a in P[k]), n=tuple(float(a) for a in pn[pid[k]]), uv=UV[k],
                        skin=list(SK[k])))
        if UV2[k] is not None:
            vtx[-1]["uv2"] = UV2[k]
    # One NMO surface per (template surface record, texture): the kind picks the record ("surfaces" in the map,
    # else "surface"); a textured material draws with its own texture's slot, an untextured one with the record's
    # own texture.
    srf_of_kind = cfg.get("surfaces", {})
    tnmo = tpl(files["nmo"])
    slots = template_texture_slots(args.template, tnmo)
    tx = Xff(tnmo)
    srf_off = struct.unpack_from("<I", tx.rodata, tx.entry + 0x50)[0]

    def rec_texture(rec):
        return struct.unpack_from("<i", tx.rodata, srf_off + 288 * rec + 0x2C)[0]
    # A sigil without a record of its own copies the eye's (Dormin's dormin_eye: additive, layer 8, as Valus's).
    recs = [int(srf_of_kind.get("sigil", srf_of_kind.get("eye", cfg.get("surface", 0))) if m["st"]["surface"] == "sigil"
                else srf_of_kind.get(m["st"]["surface"], cfg.get("surface", 0))) for m in mats]
    reserved = {rec_texture(r) for r, m in zip(recs, mats) if m["tex"] is None and not m["st"]["game_texture"]}
    fgame = cfg["fur"]["texture"].get("game") if cfg.get("fur") else None
    gnames = []  # game textures the model draws by name, in first use
    for n in [x for m in mats for x in (m["st"]["game_texture"], m["st"]["game_overlay"])] + [fgame]:
        if n and n not in gnames:
            gnames.append(n)
    gslot = {}  # a game texture the template already imports keeps that record
    for n in gnames:
        hit = [s["slot"] for s in slots if s["symbol"] == n]
        if hit:
            gslot[n] = hit[0]
            reserved.add(hit[0])
    fslot = None if not cfg.get("fur") else gslot.get(fgame) if fgame else int(cfg["fur"]["texture"]["index"])
    if cfg.get("fur") and not fgame:  # the fur shells' texture has a slot of its own
        if not 0 <= fslot < len(slots) or slots[fslot]["path"] is None:
            raise SystemExit("fur: texture index %d is not a template slot with a texture file" % fslot)
        if any(int(e.get("index", -1)) == fslot for e in cfg.get("textures") or ([cfg["texture"]] if "texture" in cfg
                                                                                  else [])):
            raise SystemExit("fur: texture slot %d is also given to a model texture" % fslot)
        reserved.add(fslot)
    prefix = "".join(ch for ch in os.path.basename(os.path.abspath(args.out)).lower() if ch.isalnum() or ch == "_")
    tplan = plan_textures(cfg, g, model_tex, slots, reserved, prefix or "mod")
    gplan = game_texture_plan(args, gnames, gslot, len(slots) + sum(p["new"] for p in tplan), slots)
    if fgame:
        fslot = gplan[fgame]["slot"]
    surf_keys, geos, looks = [], [], {}
    for m, rec in zip(mats, recs):
        gt, go = m["st"]["game_texture"], m["st"]["game_overlay"]
        key = (rec, gplan[gt]["slot"] if gt else tplan[m["tex"]]["slot"] if m["tex"] is not None else None)
        if go:
            key += (gplan[go]["slot"],)
        elif m["tex2"] is not None:
            key += (tplan[m["tex2"]]["slot"],)
        if key not in surf_keys:
            surf_keys.append(key)
        m["srf"] = key
        lk = dict(sigil=m["st"]["surface"] == "sigil", clamp2=m.get("clamp2"))
        if looks.setdefault(key, lk) != lk:
            raise SystemExit("material %s draws as another material with the same record and textures, but as a %s "
                             "and with CLAMP_2 %s: give one of them another texture" % (
                                 m["name"], "sigil" if lk["sigil"] else "plain surface", lk["clamp2"]))
    for p in list(tplan) + sorted(gplan.values(), key=lambda q: q["slot"]):
        # a new record copies the texture record of the first surface record drawing it
        if p["new"] and p.get("game"):
            k0 = next((k[0] for k in surf_keys if p["slot"] in k[1:]), int(cfg.get("surface", 0)))
            p["donor"] = rec_texture(k0) if 0 <= rec_texture(k0) < len(slots) else 0
        elif p["new"]:
            p["donor"] = rec_texture(next(k[0] for k in surf_keys if p["slot"] in k[1:]))
            if slots[p["donor"]]["path"] is None:
                raise SystemExit("texture %s: the template's slot %d has no texture file to copy" % (
                    p["label"], p["donor"]))
    for si, key in enumerate(surf_keys):
        rtris = [(rid[a], rid[b], rid[c]) for (a, b, c), mi in zip(tris, tmat) if mats[mi]["srf"] == key]
        strips = stripify(rtris)
        got = sorted(canon(t) for s in strips for t in strip_tris(s))
        if got != sorted(canon(t) for t in rtris):
            raise SystemExit("internal: strips do not cover the triangles")
        geos.append(dict(surface=si, strips=[[vtx[i] for i in s] for s in strips]))
    if cfg.get("fur"):
        for key, strips in fur_shells(cfg, mats, tris, tmat, rid, vtx, fslot):
            surf_keys.append(key)
            geos.append(dict(surface=len(surf_keys) - 1, strips=[[{k: v for k, v in x.items() if k != "uv2"}
                                                                  for x in st] for st in strips]))
    death = set()
    for key, strips in death_mask_surfaces(mats, tris, tmat, rid, vtx):
        surf_keys.append(key)
        death.add(len(surf_keys) - 1)
        geos.append(dict(surface=len(surf_keys) - 1, strips=strips))
    # ---- textures: one PSMT8 NTO each; a template slot's file is replaced, a new slot's is a copy of its donor's
    tex_dims, tex_names, tex_add, ntos = {}, {}, [], {}
    for p in sorted(tplan, key=lambda p: p["slot"]):
        ind, palette = quantize_texture(g.image(p["tex"]), p["size"])
        if p["new"]:
            p["path"] = "nto/%s.nto" % p["name"]
            ntos[p["path"]] = E.encode_nto(tpl(slots[p["donor"]]["path"]), p["size"], p["size"], ind, palette,
                                           name=p["name"], file_name=p["name"] + ".nto", scroll=(0, 0), sway=(0, 0))
            tex_add.append(dict(src=p["donor"], name=p["name"], dims=(p["size"], p["size"])))
        else:
            p["path"] = slots[p["slot"]]["path"]
            ntos[p["path"]] = E.encode_nto(tpl(p["path"]), p["size"], p["size"], ind, palette, name=p["name"],
                                           scroll=(0, 0), sway=(0, 0))
            tex_dims[p["slot"]] = (p["size"], p["size"])
            if p["name"]:
                tex_names[p["slot"]] = p["name"]
    if cfg.get("fur") and not fgame:  # the shell texture from the base colour of the fur material with most triangles
        from PIL import Image
        ft = cfg["fur"]["texture"]
        fpath = ft.get("file", slots[fslot]["path"])
        if fpath != slots[fslot]["path"]:
            raise SystemExit("fur: texture file %s is not slot %d's (%s)" % (fpath, fslot, slots[fslot]["path"]))
        fsize = int(ft.get("size", 256))
        names = cfg["fur"].get("materials")
        per = collections.Counter(tmat)
        furred = [mi for mi, m in enumerate(mats) if m["tex"] is not None and (
            m["name"] in names if names else m["st"]["surface"] == "fur")]
        src = mats[max(furred, key=lambda mi: (per[mi], -mi))]["tex"] if furred else None
        if src is None:
            raise SystemExit("fur: the shells take a fur material's base-colour texture, and none has one")
        ntos[fpath] = fur_texture(g.image(model_tex[src]).convert("RGBA").resize((fsize, fsize), Image.LANCZOS),
                                  cfg["fur"], tpl(fpath))
        tex_dims[fslot] = (fsize, fsize)
        if ft.get("name"):
            tex_names[fslot] = ft["name"]
    for p in sorted(gplan.values(), key=lambda q: q["slot"]):  # after the own textures' new records, in slot order
        if p["new"]:
            tex_add.append(dict(src=p["donor"], name=p["name"], dims=p["dims"]))
    clear = {int(k): int(str(v), 0) for k, v in cfg.get("clear_flags", {}).items()}
    nmo = E.encode_nmo(tnmo, geos, surface_sources(surf_keys, clear, death, looks,
                                                   lambda r: tx.rodata[srf_off + 288 * r:srf_off + 288 * r + 288]),
                       tex_dims or None, texture_names=tex_names or None, texture_add=tex_add)
    # ---- collision, skinned as the model is: a triangle whose corners all follow one node is a surface of that
    # node's group; any other is a dependent surface whose corners follow their own nodes, a corner weighted to
    # several nodes being an influence (the sum of its weighted node-local copies), as Dormin's collision is.
    cskin = {}
    for k in range(len(P)):
        cskin.setdefault(pid[k], SK[k])
    csrc = collision_source(g, cfg, default_kind, gpos, W, gmap, mapped_ancestor, ppos)
    c_ppos, c_skin, c_tris, c_tmat, c_mats = csrc or (ppos, cskin, [(pid[a], pid[b], pid[c]) for a, b, c in tris],
                                                      tmat, mats)
    gverts = [dict() for _ in tnodes]  # group -> {(position, weight key): index}
    gvlist = [[] for _ in tnodes]

    def gvert(gi, q, w):
        key = (q, round(w, 6))
        if key not in gverts[gi]:
            gverts[gi][key] = len(gvlist[gi])
            loc = mm(RW[gi].T, c_ppos[q] - PW[gi])
            gvlist[gi].append((float(loc[0] * w), float(loc[1] * w), float(loc[2] * w), float(w)))
        return gverts[gi][key]
    infl_of, influences = {}, []

    def cref(q):
        sk = c_skin[q]
        if len(sk) == 1:
            return (sk[0][0], gvert(sk[0][0], q, 1.0))
        if q not in infl_of:
            infl_of[q] = len(influences)
            influences.append([(b, gvert(b, q, w)) for b, w in sk])
        return (-1, infl_of[q])
    ctris = []  # (kind, owner group, refs or local corners, position keys)
    for qs in c_tris:
        acc = collections.defaultdict(float)
        for q in qs:
            for bn, w in c_skin[q]:
                acc[bn] += w
        owner = max(acc.items(), key=lambda t: (t[1], -t[0]))[0]
        sks = [c_skin[q] for q in qs]
        if all(len(sk) == 1 and sk[0][0] == owner for sk in sks):
            ctris.append(("local", owner, tuple(gvert(owner, q, 1.0) for q in qs), qs))
        else:
            ctris.append(("dep", owner, tuple(cref(q) for q in qs), qs))
    # Collision attributes: one record per distinct word; record 0 a climbable one of the default kind (the mod
    # host builds its weak-point records from record 0). The map's "nodes" entries override a material's settings
    # for the triangles owned by that node.
    node_over = {}
    for tn, ov in cfg.get("nodes", {}).items():
        if tn not in tidx:
            raise SystemExit("map nodes: %s is not a target node" % tn)
        for k in ov:
            if k not in ("climb", "weak_point", "surface"):
                raise SystemExit("map nodes.%s: unknown key %s" % (tn, k))
        node_over[tidx[tn]] = ov
    base_st = dict(surface=default_kind, climb=True, weak_point=None)
    check_settings("default_surface", base_st)
    words = [attr_word(base_st)]
    tri_attr, report = [], collections.OrderedDict()
    for (_, grp, _, _), mi in zip(ctris, c_tmat):
        st = dict(c_mats[mi]["st"])
        if grp in node_over:
            st.update(node_over[grp])
            if "surface" in node_over[grp] and "climb" not in node_over[grp]:
                st["climb"] = None
        check_settings("node %s" % tnodes[grp]["name"], st)
        w = attr_word(st)
        if w not in words:
            words.append(w)
        tri_attr.append(words.index(w))
        rk = (c_mats[mi]["name"], st["surface"], st["climb"], st["weak_point"], grp in node_over)
        report[rk] = report.get(rk, 0) + 1
    # Each triangle's place: ("local", surface, group) or ("dep", entry in its owner's list, owner); dependent
    # surfaces are numbered in triangle order.
    slot, nloc, nown, deps_all = [], collections.Counter(), collections.Counter(), []
    for kind, grp, _, _ in ctris:
        if kind == "local":
            slot.append(("local", nloc[grp], grp))
            nloc[grp] += 1
        else:
            slot.append(("dep", nown[grp], grp))
            nown[grp] += 1
            deps_all.append(len(slot) - 1)
    edge_of = {}
    for t, (_, _, _, qs) in enumerate(ctris):
        for e in range(3):
            edge_of.setdefault((qs[e], qs[(e + 1) % 3]), []).append(t)
    links = []
    for _, _, _, qs in ctris:
        row = []
        for e in range(3):
            nb = edge_of.get((qs[(e + 1) % 3], qs[e]))
            row.append(slot[nb[0]] if nb else None)
        links.append(row)
    dep_number = {t: i for i, t in enumerate(deps_all)}
    ledges = skinned_ledges(c_ppos, ctris, edge_of, [words[a] for a in tri_attr]) if cfg.get("ledges") else {}
    groups = [dict(verts=list(gvlist[gi]), tris=[], deps=[], dep_bounds=[]) for gi in range(len(tnodes))]
    deps = []
    for t, (kind, grp, refs, qs) in enumerate(ctris):
        if kind == "local":
            groups[grp]["tris"].append(dict(v=refs, edges=links[t], attribute=tri_attr[t], ledges=ledges.get(t, ())))
        else:
            groups[grp]["deps"].append(dep_number[t])
            deps.append(dict(refs=refs, edges=links[t], attribute=tri_attr[t], owner=grp, qs=qs,
                             ledges=ledges.get(t, ())))
    attrs = [struct.pack("<QQ", w, 0) for w in words]
    radius = float(max(np.max(vnorm(ppos)), np.max(vnorm(c_ppos))))
    # ---- skeleton file: root offset and option nodes follow the model's size
    min_y = float(ppos[:, 1].min())
    ratio = -min_y / troot[1] if troot[1] else 1.0
    tw = target_world(tnodes)
    opts = []
    for o in topts:
        m = np.eye(4)
        m[:3, :3] = qmat((-o["q"][0], -o["q"][1], -o["q"][2], o["q"][3]))
        m[:3, 3] = o["t"]
        ow = mm(tw[o["parent"]], m) if o["parent"] >= 0 else m  # -1: the model's root
        pr = o["parent"]
        prw = RW.get(pr, np.eye(3))
        ppw = PW.get(pr, np.zeros(3))
        tl = mm(prw.T, ow[:3, 3] * ratio - ppw)
        opts.append(dict(name=o["name"], parent=pr, t=tuple(float(a) for a in tl), q=stored(mm(prw.T, ow[:3, :3]))))
    if cfg.get("option_nodes") is not None:
        opts = []
        for k, o in enumerate(cfg["option_nodes"]):
            if set(o) - {"name", "joint", "at"} or "name" not in o:
                raise SystemExit("option_nodes[%d]: keys are name, joint, at" % k)
            j = o.get("joint")
            pr = -1 if j is None else tidx.get(j, gmap.get(gidx.get(j, -1)))
            if pr is None or (pr >= 0 and pr not in tmap):
                raise SystemExit("option_nodes %s: %s is not a mapped joint" % (o["name"], j))
            prw = RW.get(pr, np.eye(3))
            ppw = PW.get(pr, np.zeros(3))
            at = gpos(o.get("at", W[tmap[pr]][:3, 3] if pr >= 0 else hip))
            opts.append(dict(name=o["name"], parent=pr, t=tuple(float(a) for a in mm(prw.T, at - ppw)),
                             q=stored(prw.T)))
        print("option nodes: %d from the map (%s)" % (len(opts), ", ".join(o["name"] for o in opts)))
    ik_opt = ik_option_nodes(legs, opts, tnodes, parent, cskin, ppos, RW, PW)
    skb = E.encode_skb(tpl(files["skb"]), bones, (0.0, -min_y, 0.0), opts)
    # ---- motions: one ANB per source animation (motion_plan), in an ANB container of the template's
    fps = float(cfg.get("fps", 30))
    anims = {a.get("name"): a for a in g.j.get("animations", [])}
    plan = motion_plan(cfg, g, args.template, files)
    container = tpl(plan["tm"]["rows"][plan["tm"]["recs"][0][MK_ANIM // 4][3]])
    rest_tracks = [b["q"] for b in bones]
    anbs = {}
    for src, path in plan["path"].items():
        if src == "rest":
            anbs[path] = (E.encode_anb(container, rest_tracks, 2), 2)
            continue
        a = anims[src]
        dur = max(float(g.acc(s["input"]).max()) for s in a["samplers"])
        frames = max(2, int(round(dur * fps)) + 1)
        per = [[] for _ in tnodes]
        root_rw = []
        for f in range(frames):
            rot = sample(g, a, min(dur, f / fps))
            wr = {}

            fr_ = {}

            def wrot(gi):
                if gi not in wr:
                    m = mm(qmat(rot[gi]), np.diag(g.trs(gi)[2]))
                    wr[gi] = mm(wrot(g.parent[gi]), m) if gi in g.parent else m
                return wr[gi]

            def frame(ti):
                if ti not in fr_:
                    fr_[ti] = mm(grot(wrot(tmap[ti])), reframe.get(ti, np.eye(3)))
                return fr_[ti]
            for ti in range(len(tnodes)):
                if ti not in tmap:
                    continue
                rw = frame(ti)
                p = parent[ti]
                rl = rw if p < 0 else mm(frame(p).T, rw)
                per[ti].append(stored(rl))
                if ti == 0:
                    root_rw.append(rw)
        root_dir = root_turn(root_rw) if cfg.get("root_motion") and root_rw else None
        if root_dir is not None:
            root_dir = [stored(y) for y in root_dir]
        tracks = []
        for ti in range(len(tnodes)):
            if ti not in tmap:
                tracks.append(rest_tracks[ti])
            elif max(max(abs(a - b) for a, b in zip(q, per[ti][0])) for q in per[ti]) < 1e-6:
                tracks.append(per[ti][0])
            else:
                tracks.append(per[ti])
        root = root_path(g, a, fps, frames, dur, tmap[0], hip, scale, min_y) if cfg.get("root_motion") else None
        anbs[path] = (E.encode_anb(container, tracks, frames, root, root_dir), frames)
    # ---- the root's height: as the file animates it, and as the game stands it on its feet
    if cfg.get("feet"):
        feet = []
        for n in cfg["feet"]:
            ti = tidx.get(n, gmap.get(gidx.get(n, -1)))
            if ti is None or ti not in tmap:
                raise SystemExit("feet: %s is not a mapped joint" % n)
            feet.append(ti)
    else:  # colossus.spawn without `feet`: the nodes lowest once posed, within 0.15 of the root's height of the lowest
        low = min(PW[ti][1] for ti in tmap)
        feet = sorted(ti for ti in tmap if PW[ti][1] < low + 0.15 * -min_y)
    roots = []
    for src, path in plan["path"].items():
        if src == "rest":
            continue
        names = [m for m, s2 in plan["motions"].items() if s2 == src]
        a = anims[src]
        _, trk = E.decode_anb(anbs[path][0])
        fr = anbs[path][1]
        dur = max(float(g.acc(s["input"]).max()) for s in a["samplers"])
        roots.append((src, names) + root_report(g, a, fps, fr, dur, tmap[0], hip, scale, min_y, bones,
                                                [[t[1][f] for t in trk] for f in range(fr)], feet))
    # ---- collision file: each dependent surface's bound, in its owner's frame, holds it in every pose
    poses = [[b["q"] for b in bones]]
    for x, fr in anbs.values():
        _, trk = E.decode_anb(x)
        for f in range(fr):
            poses.append([t[1][f] for t in trk])
    pts_all = dep_corner_poses(deps, c_skin, poses, bones, RW, PW, c_ppos)
    for i, d in enumerate(deps):
        pts = pts_all[i]
        cen = (pts.min(0) + pts.max(0)) / 2
        groups[d["owner"]]["dep_bounds"].append(
            tuple(float(v) for v in cen) + (float(vnorm(pts - cen).max()) * 1.05 + 0.01,))
    for d in deps:
        del d["owner"], d["qs"]
    clb = E.encode_clb_skinned(tpl(files["clb"]), groups, deps, influences, attrs, radius)
    # ---- write
    if os.path.abspath(args.out) == os.path.abspath(args.template):
        raise SystemExit("--out must differ from --template")
    if os.path.exists(args.out):
        shutil.rmtree(args.out)
    shutil.copytree(args.template, args.out)
    odir = os.path.join(args.out, "files")
    # The template's motions go first: a new ANB whose name differs only in case would keep the old file's name on a
    # case-blind file system.
    tmo = plan["tm"]
    for i, p in enumerate(tmo["rows"]):
        if i not in tmo["objanim"] and os.path.exists(os.path.join(odir, *p.split("/"))):
            os.remove(os.path.join(odir, *p.split("/")))
    outs = {files["skb"]: skb, files["nmo"]: nmo, files["clb"]: clb}
    outs.update(ntos)
    for p, (x, _) in anbs.items():
        outs[p] = x
    for p, x in outs.items():
        os.makedirs(os.path.dirname(os.path.join(odir, p)), exist_ok=True)
        with open(os.path.join(odir, p), "wb") as f:
            f.write(x)
    if tex_add:
        add_texture_entries(args.out, [dict(name=p["name"], path=p["path"], donor=slots[p["donor"]]["entry"],
                                            texseg=slots[p["donor"]]["texseg"]) for p in tplan if p["new"]])
    write_motion_table(args, cfg, plan)
    # The rename comes first: rename_def needs a def's name at the tail of its strings, which the IK's rows are not.
    renamed = rename_imported(args, cfg, (110, 30) if legs else ()) if cfg.get("rename") else None
    ik_names = ik_wanted(cfg, plan) if legs else None
    if legs:
        write_ik_defs(args, cfg, legs, ik_opt, tnodes, files, ik_names)
    write_motion_options(args, plan)
    chains = chain_specs(cfg, g, tidx, bones)
    write_chains(args, chains)
    REPORT["chains"] = chains
    weak = weak_textures(mats, tplan, slots)
    write_weak_textures(args, weak)
    write_imported(args)
    REPORT["weak_textures"] = {str(k): v for k, v in sorted(weak.items())}
    for k, v in sorted(weak.items()):
        print("weak textures: point %d %s" % (k, ", ".join(v)))
    if chains:
        print("chains: %s" % ", ".join("%d -> %d" % (c["from"], c["to"]) for c in chains))
    # ---- the shadow (--shadow): a skinned hull of the drawn mesh, each position with its own influences, on Valus's
    # ShadowObjDef, named by the character's ScriptCharObjDef (+0x1C), as the colossi's are
    shadow = None
    if args.shadow is not None:
        man = json.load(open(os.path.join(args.out, "group.json"), encoding="utf-8"))
        owners = [e["name"] for e in man["entries"] if e["type"] & 0x3FF == SHADOW_OWNER_CHAR[0]]
        if len(owners) != 1:
            raise SystemExit("--shadow: the group has %d ScriptCharObjDefs; a skinned shadow takes one" % len(owners))
        hpos, htris, hcell, hsrc = shadow_hull(ppos, [(pid[a], pid[b], pid[c]) for a, b, c in tris])
        hskin = [cskin[v[0]] for v in hsrc]
        hh = max(q[1] for q in hpos) - min(q[1] for q in hpos)
        hlen = float(args.shadow) if args.shadow != "auto" else max(1.0, round(2.0 * hh / 0.05) * 0.05)
        sname, nso_path = "%s_SHADOW" % owners[0], "nso/%s_shadow.nso" % owners[0].lower()
        nso, sh, hstrips = add_shadow(args, args.out, sname, nso_path, hpos, htris, hlen, owner=SHADOW_OWNER_CHAR,
                                      skins=hskin)
        shadow = (nso_path, sname, sh, hpos, htris, hlen, hskin)
        print("shadow: %s (skinned) of %d triangles%s, %d positions, %d strips; %s on %s, length %.2f%s" % (
            nso_path, len(htris), " (simplified from %d on a %.3f grid)" % (len(tris), hcell) if hcell else "",
            len(hpos), len(hstrips), sname, owners[0], hlen, "" if args.shadow != "auto" else " (twice its height)"))
    # ---- report
    nb = collections.Counter(len(s) for s in SK)
    print("model: %d triangles, %d vertices (%d welded positions), influences %s" % (
        len(tris), len(rverts), len(pkey), dict(sorted(nb.items()))))
    allst = [st for gm in geos for st in gm["strips"]]
    print("strips: %d batches in %d surfaces, %.1f vertices a batch, longest %d" % (
        len(allst), len(geos), sum(map(len, allst)) / len(allst), max(map(len, allst))))
    print("skeleton: %d nodes, %d from the model; root offset y %.3f; size ratio to the target %.3f" % (
        len(bones), len(tmap), -min_y, ratio))
    print("bounds: x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f" % (
        ppos[:, 0].min(), ppos[:, 0].max(), ppos[:, 1].min(), ppos[:, 1].max(), ppos[:, 2].min(), ppos[:, 2].max()))
    REPORT["model"] = dict(triangles=len(tris), vertices=len(rverts), positions=len(pkey), nodes=len(bones),
                           mapped=len(tmap), root_offset_y=-min_y, ratio=float(ratio),
                           bounds=[[float(v) for v in ppos.min(0)], [float(v) for v in ppos.max(0)]])
    used = {gi: len(g["tris"]) + len(g["deps"]) for gi, g in enumerate(groups) if g["tris"] or g["deps"]}
    nolink = sum(1 for row in links for e in row if e is None)
    print("collision: %d triangles owned by %d groups %s; %d follow one node, %d span joints (%d blended "
          "corners); %d open edges" % (len(ctris), len(used), used, len(ctris) - len(deps), len(deps),
                                       len(influences), nolink))
    if cfg.get("ledges"):
        per = collections.Counter(c_mats[c_tmat[t]]["name"] for t, es in ledges.items() for _ in es)
        print("ledges: %d edges flagged on both halves (%s)" % (
            sum(per.values()) // 2, ", ".join("%s %d halves" % kv for kv in sorted(per.items())) or "none"))
    for p, (x, fr) in sorted(anbs.items()):
        print("motion %s: %d poses, %d bytes" % (p, fr, len(x)))
    motion_checks(plan, anbs, bones, tnodes, ik_names)
    # The motions carry rotations only (encode_anb): the game stands the root over its feet, so the file's root
    # height comes back wherever a foot is on the ground, and the root's travel and any flight do not.
    # The host puts a foot NODE on the ground; the file's ground is the rest pose's lowest vertex, `lift` under it.
    lift = -min_y + min(PW[ti][1] for ti in feet)
    REPORT["feet"] = [int(ti) for ti in feet]
    print("root: the game stands the root over the lowest of nodes %s (%s; spawn with the same `feet`), that node "
          "on the ground plus the spawn's clearance; it is %.2f above the ground at rest (a clearance of %.2f x the "
          "spawn's scale keeps the soles on it). Heights above the ground in model units (before the spawn's scale), the game's with that clearance"
          % (feet, "the map's \"feet\"" if cfg.get("feet") else "the joints lowest at rest", lift, lift))
    off = []
    for src, names, auth, game, dx, dz in roots:
        game = game + lift
        d = game - auth
        k = int(np.argmax(np.abs(d)))
        print("root %s (%s): the file %.2f..%.2f, the game %.2f..%.2f; largest difference %+.2f at pose %d; travel "
              "dropped x %.2f..%.2f z %.2f..%.2f" % (src, ", ".join(names), auth.min(), auth.max(), game.min(),
                                                      game.max(), d[k], k, dx.min(), dx.max(), dz.min(), dz.max()))
        if abs(d[k]) > ROOT_TOLERANCE * -min_y:
            off.append("%s %+.2f" % (src, d[k]))
    print("ROOT_HEIGHT: %s" % ("every motion stands as the file has it" if not off else
                               "the game stands the root otherwise in %s (docs_site authoring-blender, Root height)"
                               % ", ".join(off)))
    for m in mats:
        print("material %s: surface %s (%s), climb %s (%s), weak point %s (%s); NMO surface record %d, %s" % (
            m["name"], m["st"]["surface"], m["why"]["surface"], str(m["st"]["climb"]).lower(), m["why"]["climb"],
            m["st"]["weak_point"] or "none", m["why"]["weak_point"], m["srf"][0],
            ("texture slot %d" % m["srf"][1] if m["srf"][1] is not None else "its own texture")
            + (" (game texture %s)" % m["st"]["game_texture"] if m["st"]["game_texture"] else "")
            + (", overlay slot %d (a second pass on its second uv set)" % m["srf"][2] if len(m["srf"]) > 2 else "")
            + (" (game texture %s)" % m["st"]["game_overlay"] if m["st"]["game_overlay"] else "")))
    if csrc is not None:
        print("collision mesh: %d triangles from the meshes marked collision (the visible model only draws)" %
              len(c_tris))
    for (mn, kind, climb, wp, by_node), n in report.items():
        print("  %4d triangles of %s: %s, %s, weak point %s%s" % (
            n, mn, kind, "climbable" if climb else "not climbable", wp or "none", " (map nodes)" if by_node else ""))
    REPORT["materials"] = [dict(
        name=m["name"], surface=m["st"]["surface"], surface_from=m["why"]["surface"], climb=m["st"]["climb"],
        climb_from=m["why"]["climb"], weak_point=m["st"]["weak_point"], weak_point_from=m["why"]["weak_point"],
        overlay=m["st"]["overlay"], death_mask=m["st"]["death_mask"], weak_texture=m["st"]["weak_texture"],
        game_texture=m["st"]["game_texture"],
        game_overlay=m["st"]["game_overlay"], record=m["srf"][0], texture_slot=m["srf"][1],
        overlay_slot=m["srf"][2] if len(m["srf"]) > 2 else None,
        triangles=[dict(count=n, surface=kind, climb=climb, weak_point=wp, by_node=by_node)
                   for (mn, kind, climb, wp, by_node), n in report.items() if mn == m["name"]]) for m in mats]
    REPORT["collision_attributes"] = list(words)
    lper = collections.Counter(c_mats[c_tmat[t]]["name"] for t, es in ledges.items() for _ in es)
    REPORT["ledges"] = None if not cfg.get("ledges") else dict(
        edges=sum(lper.values()) // 2, halves=dict(sorted(lper.items())))
    REPORT["motions"] = [dict(path=p, poses=fr, bytes=len(x)) for p, (x, fr) in sorted(anbs.items())]
    REPORT["root"] = dict(feet=feet, feet_from="map" if cfg.get("feet") else "lowest", lift=float(lift), motions=[
        dict(motion=src, slots=names, file=[float(auth.min()), float(auth.max())],
             game=[float((game + lift).min()), float((game + lift).max())],
             largest=float((game + lift - auth)[int(np.argmax(np.abs(game + lift - auth)))]),
             pose=int(np.argmax(np.abs(game + lift - auth)))) for src, names, auth, game, dx, dz in roots], off=off)
    REPORT["textures"] = [dict(image=p["label"], size=p["size"], slot=p["slot"], new=p["new"],
                               name=p["name"] or slots[p["slot"]]["symbol"], path=p["path"]) for p in tplan]
    REPORT["game_textures"] = [dict(
        name=p["name"], width=p["dims"][0], height=p["dims"][1], format=p["format"], slot=p["slot"], new=p["new"],
        groups=list(p["groups"]), stages=list(p["stages"]), needs=p["needs"],
        users=[m["name"] for m in mats if p["name"] in (m["st"]["game_texture"], m["st"]["game_overlay"])]
        + (["the fur shells"] if p["name"] == fgame else [])) for p in sorted(gplan.values(), key=lambda q: q["slot"])]
    need = [set(p["stages"]) for p in gplan.values() if p["new"] or slots[p["slot"]]["path"] is None]
    REPORT["texture_stages"] = None if not need else sorted(set.intersection(*need))
    print("collision attributes: %s" % ", ".join("0x%x" % w for w in words))
    for p in tplan:
        print("texture %s: %dx%d PSMT8 in %s slot %d as %s (%s)" % (
            p["label"], p["size"], p["size"], "a new" if p["new"] else "the template's", p["slot"],
            p["name"] or slots[p["slot"]]["symbol"], p["path"]))
    for p in sorted(gplan.values(), key=lambda q: q["slot"]):
        users = [m["name"] for m in mats if p["name"] in (m["st"]["game_texture"], m["st"]["game_overlay"])]
        print("game texture %s: %dx%d %s in %s slot %d, drawn by %s; the game resolves it by name from a loaded "
              "group: %s" % (
                  p["name"], p["dims"][0], p["dims"][1], p["format"], "a new" if p["new"] else "the template's",
                  p["slot"], ", ".join(users + (["the fur shells"] if p["name"] == fgame else [])), p["needs"]))
    body = int(cfg.get("surface", 0))
    if any(k[0] == body for k in surf_keys) and (struct.unpack_from("<I", tx.rodata, srf_off + 288 * body + 0x18)[0]
                                                 & ~clear.get(body, 0) & SHADOW_EFFECT):
        print("WARNING: the body's surface record %d is drawn in the shadow creatures' effect, see-through and washed "
              "out: put \"clear_flags\": {\"%d\": \"0x%08x\"} in the map" % (body, body, SHADOW_EFFECT))
    if cfg.get("fur"):
        f = cfg["fur"]
        print("fur: %d shells of record %d with slot %d, %.3f deep; vertex colour %s; records cleared %s" % (
            int(f.get("shells", 3)), int(f.get("record", 0)), fslot, float(f.get("length", 0.16)),
            sorted({tuple(g_["strips"][0][0]["rgba"]) for g_ in geos if g_["strips"][0][0].get("rgba")}),
            {k: hex(v) for k, v in clear.items()}))
    for p in (files["skb"], files["nmo"], files["clb"]) + tuple(sorted(ntos)):
        print("%s: %d bytes" % (p, len(outs[p])))
    rc = verify(g, cfg, odir, tmap, hip, scale, anims, fps, plan, collision_separate=csrc is not None)
    if csrc is not None:
        rc = max(rc, verify_collision_mesh(odir, files, c_ppos, c_tris))
        REPORT["collision_mesh"] = dict(triangles=len(c_tris), positions=len(c_ppos), materials=[
            dict(name=m["name"], surface=m["st"]["surface"], climb=m["st"]["climb"], weak_point=m["st"]["weak_point"],
                 triangles=sum(1 for t in c_tmat if c_mats[t] is m)) for m in c_mats])
    if legs:
        rc = max(rc, verify_ik(odir, files, legs, ik_opt))
    if renamed is not None:
        import extract_mod_assets as X
        for (t, old), new in sorted(renamed.items()):
            print("renamed %s (type %d) -> %s" % (old, t, new))
        man = json.load(open(os.path.join(args.out, "group.json"), encoding="utf-8"))
        objs = [e["name"] for e in man["entries"] if e["type"] & 0x3FF == 17]
        print("game object: %s" % ", ".join(objs))
        rc = max(rc, 2 if X.check_group(args.out, [], args.nico or W_DEFAULT_NICO(),
                                        elsewhere=X.named_elsewhere(args.template), game_textures=set(gplan)) else 0)
    rc = max(rc, verify_textures(args.out, files["nmo"], tplan, surf_keys, mats, gplan))
    rc = max(rc, verify_overlays(args.out, files["nmo"], surf_keys))
    rc = max(rc, verify_looks(args.out, files["nmo"], surf_keys, looks))
    rc = max(rc, verify_death_masks(args.out, files["nmo"], death))
    if shadow is not None:
        rc = max(rc, verify_shadow(args.out, shadow[0], shadow[1], shadow[2], shadow[3], shadow[4], shadow[5],
                                   owner=SHADOW_OWNER_CHAR, skins=shadow[6]))
        print("SHADOW_VERDICT: %s" % ("PASS" if rc == 0 else "FAIL"))
    return rc


def rename_imported(args, cfg, ik_types=()):
    """map "rename" {TOKEN: NEW}: the entries the import changed (a def or payload that differs from the template's,
    or one it added, and the entries of ik_types the leg IK edits next), and every entry whose A rows reach one, get
    TOKEN replaced by NEW in their names (TOKEN's lowercase by NEW's), so the imported character loads beside the template's own (names are global while loaded;
    the newest registration wins). The GameObject is on that chain. Entries named without a token keep their names.
    -> {(type, old name): new name}."""
    import extract_mod_assets as X
    from pack_nico_group import def_parts
    out = args.out
    man = json.load(open(os.path.join(out, "group.json"), encoding="utf-8"))
    tman = json.load(open(os.path.join(args.template, "group.json"), encoding="utf-8"))
    tby = {(e["type"], e["name"]): e for e in tman["entries"]}

    def blob(gdir, e):
        b = open(os.path.join(gdir, *e["def"].split("/")), "rb").read()
        for fr in (e.get("payload") or {}).get("files", []):
            b += open(os.path.join(gdir, "files", *fr["path"].split("/")), "rb").read()
        return b
    key = lambda e: (e["type"], e["name"])  # noqa: E731
    changed = {key(e) for e in man["entries"] if key(e) not in tby or e["type"] & 0x3FF in ik_types or
               blob(out, e) != blob(args.template, tby[key(e)])}
    byh = {int(e["hash"], 16): key(e) for e in man["entries"]}
    reach = {key(e): {byh[h] for j, (_z, h, _tw) in enumerate(def_parts(open(os.path.join(
        out, *e["def"].split("/")), "rb").read())["A"]) if j and h in byh} for e in man["entries"]}
    chain = set(changed)
    while True:
        more = {k for k, to in reach.items() if to & chain} - chain
        if not more:
            break
        chain |= more
    names = {}
    for e in man["entries"]:
        if key(e) not in chain:
            continue
        new = e["name"]
        for tok, rep in cfg["rename"].items():
            new = new.replace(tok, rep).replace(tok.lower(), rep.lower())
        if new != e["name"]:
            if (e["type"], new) in {key(x) for x in man["entries"]}:
                raise SystemExit("rename: %s -> %s is already an entry of its type" % (e["name"], new))
            names[key(e)] = new
    pre = out + ".pre_rename"
    if os.path.exists(pre):
        shutil.rmtree(pre)
    os.replace(out, pre)
    X.rename_group(pre, out, names, {}, {})
    shutil.rmtree(pre)
    return names


def verify(g, cfg, odir, tmap, hip, scale, anims, fps, plan, collision_separate=False):
    """Reads the written files back the way the game reads them (stored quaternions, world = parent x
    local, skinning by node index) and compares them with the glTF skinned directly (hip translation
    held at rest, as the motions drop it): the rest pose, the collision against the model, and every
    pose of every imported motion. Prints the largest vertex error in game units."""
    files = cfg["files"]

    def rd(p):
        return open(os.path.join(odir, p), "rb").read()
    nodes, _, _ = read_skb(rd(files["skb"]))
    rest_w = target_world(nodes)
    inv_rest = {i: np.linalg.inv(m) for i, m in rest_w.items()}
    geo = E.decode_nmo_strips(rd(files["nmo"]))
    verts = [v for _, strips in geo for s in strips for v in s]
    # The reference: glTF linear blend skinning in game space, joints by their own glTF index.
    mnode = next(n for n in g.nodes if "mesh" in n and "skin" in n)
    skin = g.j["skins"][mnode["skin"]]
    ibm = g.acc(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
    gpos = {}
    for prim in g.j["meshes"][mnode["mesh"]]["primitives"]:
        a = prim["attributes"]
        for p, jj, ww in zip(g.acc(a["POSITION"]), g.acc(a["JOINTS_0"]), g.acc(a["WEIGHTS_0"])):
            gp = tuple(np.round(scale * (MIRROR @ (p - hip)), 5))
            gpos.setdefault(gp, (p, jj, ww))
    G = np.eye(4)
    G[:3, :3] = scale * MIRROR
    G[:3, 3] = -scale * (MIRROR @ hip)
    Ginv = np.linalg.inv(G)

    def ref_world(rot):
        out = {}

        def w(i):
            if i not in out:
                t, q, s = g.trs(i)
                if i == tmap[0]:
                    t = g.trs(i)[0]  # translation held at rest
                m = np.eye(4)
                m[:3, :3] = qmat(rot[i]) @ np.diag(s)
                m[:3, 3] = t
                out[i] = w(g.parent[i]) @ m if i in g.parent else m
            return out[i]
        return w

    def game_world(qs):
        out = {}

        def w(i):
            if i not in out:
                b = nodes[i]
                q = qs[i]
                m = np.eye(4)
                m[:3, :3] = qmat((-q[0], -q[1], -q[2], q[3]))
                m[:3, 3] = b["t"]
                out[i] = w(b["parent"]) @ m if b["parent"] >= 0 else m
            return out[i]
        return w

    # Every vertex at once: the glTF source of each written vertex (by its rounded position), its glTF influences,
    # and its written influences padded to three with weight 0.
    vsrc = [gpos.get(tuple(np.round(p, 5))) for p, _n, _uv, _sk in verts]
    keep = [k for k, s in enumerate(vsrc) if s is not None]
    v_gp = np.array([G @ np.append(vsrc[k][0], 1.0) for k in keep]).reshape(-1, 4)
    v_jj = np.array([[skin["joints"][int(j)] for j in vsrc[k][1]] for k in keep], int).reshape(len(keep), -1)
    v_ww = np.array([[w if w > 0 else 0.0 for w in vsrc[k][2]] for k in keep], float).reshape(len(keep), -1)
    v_p = np.array([np.append(verts[k][0], 1.0) for k in keep]).reshape(-1, 4)
    nsk = max((len(verts[k][3]) for k in keep), default=1)
    v_b = np.zeros((len(keep), nsk), int)
    v_bw = np.zeros((len(keep), nsk))
    for r, k in enumerate(keep):
        sk = verts[k][3]
        tot = sum(w for _, w in sk)
        for c, (b, w) in enumerate(sk):
            v_b[r, c], v_bw[r, c] = b, w / tot
    gnode = np.array([tmap.get(i, 0) for i in range(len(nodes))], int)

    def compare(rot, qs):
        """(largest conversion error, largest error from the dropped influences, skinned min, max)."""
        rw, gw = ref_world(rot), game_world(qs)
        J = np.zeros((len(g.nodes), 4, 4))
        for k, j in enumerate(skin["joints"]):
            J[j] = G @ rw(j) @ ibm[k] @ Ginv
        GW = np.array([gw(b) @ inv_rest[b] for b in range(len(nodes))])
        if not keep:
            return 0.0, 0.0, np.full(3, 1e9), np.full(3, -1e9)
        full = np.einsum("vk,vkij,vj->vi", v_ww, J[v_jj], v_gp)[:, :3]
        same = np.einsum("vk,vkij,vj->vi", v_bw, J[gnode[v_b]], v_gp)[:, :3]
        got = np.einsum("vk,vkij,vj->vi", v_bw, GW[v_b], v_p)[:, :3]
        return (float(np.linalg.norm(same - got, axis=1).max()), float(np.linalg.norm(full - same, axis=1).max()),
                got.min(0), got.max(0))
    rest_rot = {i: g.trs(i)[1] for i in range(len(g.nodes))}
    w0, _, _, _ = compare(rest_rot, [b["q"] for b in nodes])
    print("verify: rest pose, game skinning vs glTF: max vertex error %.5f" % w0)
    # Collision read back as the game reads it (collGetVertexPoints3Full: a corner is a group vertex transformed by
    # its node, or the sum of an influence's weighted copies), posed, against the model skinned in the same pose.
    c = Xff(rd(files["clb"]))
    R = c.rodata
    gc, gt, ni, nd, ia, da = struct.unpack_from("<iIiiII", R, c.entry + 4)
    gv = []
    corners = []
    for gi in range(gc):
        nv, va = struct.unpack_from("<iI", R, gt + 0x90 * gi)
        gv.append([np.array(struct.unpack_from("<4f", R, va + 16 * k)) for k in range(nv)])
        sc, sa = struct.unpack_from("<iI", R, gt + 0x90 * gi + 0x10)
        for k in range(sc):
            corners += [(gi, v) for v in struct.unpack_from("<3I", R, sa + 0x34 * k)]
    infl = []
    for k in range(ni):
        r = struct.unpack_from("<I", R, ia + 4 * k)[0]
        n = struct.unpack_from("<i", R, r)[0]
        infl.append([struct.unpack_from("<iI", R, r + 4 + 8 * j) for j in range(n)])
    for k in range(nd):
        refs = struct.unpack_from("<6i", R, da + 0x40 * k)
        corners += [(refs[2 * j], refs[2 * j + 1]) for j in range(3)]

    nska = max((len(v[3]) for v in verts), default=1)
    a_b = np.zeros((len(verts), nska), int)
    a_w = np.zeros((len(verts), nska))
    for r, (_p, _n, _uv, skn) in enumerate(verts):
        tot = sum(x for _, x in skn)
        for c, (b, w) in enumerate(skn):
            a_b[r, c], a_w[r, c] = b, w / tot
    a_p = np.array([np.append(v[0], 1.0) for v in verts]).reshape(-1, 4)
    terms = [[(gg, vv)] if gg >= 0 else list(infl[vv]) for gg, vv in corners]
    nt = max((len(t) for t in terms), default=1)
    c_g = np.zeros((len(corners), nt), int)
    c_q = np.zeros((len(corners), nt, 4))
    for r, t in enumerate(terms):
        for c, (gg, vv) in enumerate(t):
            c_g[r, c], c_q[r, c] = gg, gv[gg][vv]

    inv_all = np.array([inv_rest[b] for b in range(len(nodes))])

    def posed(qs):
        gw = game_world(qs)
        mats = np.array([gw(i) for i in range(len(nodes))])
        sk = np.einsum("vk,vkij,vj->vi", a_w, (mats @ inv_all)[a_b], a_p)[:, :3]
        Mc = mats[c_g]
        pts = (np.einsum("ckij,ckj->ci", Mc[:, :, :3, :3], c_q[:, :, :3]) +
               np.einsum("cki,ck->ci", Mc[:, :, :3, 3], c_q[:, :, 3]))
        return sk, pts
    # Each corner's own vertex: the nearest one in the rest pose. A pose's gap is each corner to its own vertex, an
    # upper bound of the distance to the nearest vertex in that pose.
    sk0, pts0 = posed([b["q"] for b in nodes])
    near = np.zeros(len(pts0), int)
    step = max(1, 4000000 // max(1, len(sk0)))
    for o in range(0, len(pts0), step):
        near[o:o + step] = np.linalg.norm(pts0[o:o + step, None, :] - sk0[None, :, :], axis=2).argmin(1)

    def posed_gap(qs):
        sk, pts = posed(qs)
        return float(np.linalg.norm(pts - sk[near], axis=1).max()) if len(pts) else 0.0
    cw = posed_gap([b["q"] for b in nodes]) if not collision_separate else 0.0
    for src, p in plan["path"].items() if not collision_separate else ():
        if src == "rest":
            continue
        frames, tracks = E.decode_anb(rd(p))
        for f in range(0, frames, max(1, frames // 8)):
            cw = max(cw, posed_gap([t[1][f] for t in tracks]))
    if not collision_separate:
        print("verify: collision corners to the skinned model, every motion: max %.5f (%d corners, %d blended)" % (
            cw, len(corners), ni))
    worst_all = max(w0, cw)
    done = set()
    for src, p in plan["path"].items():
        if src == "rest" or src in done:
            continue
        done.add(src)
        mname = ", ".join(m for m, s in plan["motions"].items() if s == src)
        frames, tracks = E.decode_anb(rd(p))
        a = anims[src]
        dur = max(float(g.acc(s["input"]).max()) for s in a["samplers"])
        worst = drop = 0.0
        lo, hi = np.full(3, 1e9), np.full(3, -1e9)
        for f in range(frames):
            rot = sample(g, a, min(dur, f / fps))
            w, d, l, h = compare(rot, [t[1][f] for t in tracks])
            worst, drop = max(worst, w), max(drop, d)
            lo, hi = np.minimum(lo, l), np.maximum(hi, h)
        worst_all = max(worst_all, worst)
        print("verify: %s (%s, %d poses): max vertex error %.5f (%.5f more from dropped influences); "
              "skinned y %.2f..%.2f" % (mname, src, frames, worst, drop, lo[1], hi[1]))
    mpos = np.array([v[0] for v in verts])
    ok = worst_all < 0.01 * max(1.0, float(np.ptp(mpos, axis=0).max()))
    print("VERIFY_VERDICT: %s (largest error %.5f)" % ("PASS" if ok else "FAIL", worst_all))
    return 0 if ok else 2


# ----------------------------------------------------------------------------------------- arena (static)
# Collision attribute fields for static ground, measured on every retail static collision with a tree (719 files,
# 1.4 million surfaces): floors and walls carry a MATERI (STONE 1, GRASS 2, METAL 3, ROCK 4, SOIL 6, WOOD 7, SAND 8)
# plus camera and sound fields. A ledge is an edge flag, not an attribute (encode_clb_static, ledge_edges). Surfaces
# the player grips carry the GRIP bit (bit 2; 3,247 retail static surfaces in 46 files, ACTION 0 on 2,493 of them),
# which checkGeoCollisionStatus reads (GRIP or BOSS, not SLIP). ACTION 12 ACT_GRIP_WALL is not the player's: 344
# surfaces, all on colossus-arena pieces (*_boss_col, ruins_poleB), and the arrow, camera, foot IK and other judges
# reject it, so a player walks through it. Slippery slopes ACTION 22 ACT_ABSOLUTE_SLIP2 (the commonest slip on retail
# slopes and walls); ACTION 6 ACT_EDGE_NO_HANG. Names from the game's own tables (ACTION bits 26-30).
ARENA_MATERI = {"stone": 1, "grass": 2, "metal": 3, "rock": 4, "gravel": 5, "soil": 6, "wood": 7, "sand": 8}
ACT_EDGE_NO_HANG, ACT_ABSOLUTE_SLIP2 = 6, 22
ARENA_FLAGS = ("climb", "slip", "noledge", "nocollide", "nodraw", "water", "lake", "reflect")
# A water material's surface: transparent (bit 8) and water surface (bit 9), the two layer bits every retail lake
# surface record carries (the chips' water_color 0x04002386 and water_wave 0x00010386, lakeside_water_surf.nmo's
# water_color), so modelGetDlLayer files it in display layer 17, the game's lakes' layer. The bits modelGetDlLayer
# tests before bit 9 (17 and 24 -> layer 8, 23 -> 10, 25 -> 16) are cleared.
WATER_SURFACE_SET = 0x300
WATER_SURFACE_CLEAR = 0x1020000 | 1 << 23 | 1 << 25
# Bit 13 with bit 9: modelInitDispModelClass adds layers 9 and 15 to the model's layer mask (0x8200), and the host draws
# the surface again in the water-surface refraction layer 9 and the reflection-surface layer 15, as every retail lake's
# water_color record (0x04002386) carries it.
WATER_REFLECT = 0x2000
# The game's lake material: the placeable lake surface's donor, its records and the stage that exports its textures.
LAKE_DONOR = (213, "LAKESIDE_WATER_SURF")
LAKE_TEXTURE_STAGE = 327
# lakeside_water_surf.nmo's ST densities (a unit of x or z): water_color 1/15, the ripples' first ST 1/4 and second
# 1/7. A ripple layer's ST is the base's times these ratios.
RIPPLE_ST, RIPPLE_ST2 = 15.0 / 4.0, 15.0 / 7.0
WATER_SCROLL = (3, -3)  # water_color's scroll steps (NTO +0x28 / +0x2C)
RIPPLE_SCROLL = ((5, 5), (5, -5))  # ud_wave_add's and ud_wave_nor's
# The lake ripples' CLUT rotations (NTO +0x60 window, +0x68 hold, +0x6C step; measured, retail PAL): ud_wave_add
# (a ripple's first texture) entries 1..15 step -1 holding 3 frames; ud_wave_nor / ud_wave_sub (its second) 0..15 step
# +1 every frame (hold 0).
PALETTE_HOLD = 3
PALETTE_CYCLE = ((1, 15, None, -1), (0, 15, 0, 1))
# Pelagia's and Avion's lakes in full, as their map chips carry them (retail PAL, layer 0): the chip and its water
# records, the base first. Pelagia (chip 38, 44, poseidons_lake m01_m01): water_color (water_color_pose), water_wave
# (ud_wave_add over ud_wave_sub, ALPHA_2 0x44), z_water_wave (the same, 0x42), zzz_water_rip (ud_wave_f0 over
# ud_wave_f1). Avion (chip 44, 32, canyon m01_m01): water_color, water_wave (over ud_wave_nor), z_water_wave,
# zzz_water_rip.
LAKE_SETS = {"pelagia": dict(chip=(38, 44), recs=(55, 59, 96, 113)),
             "avion": dict(chip=(44, 32), recs=(45, 46, 72, 74))}
# The lake names that went, and the name each became (water.add's lake takes the same ones; mod API 3 drops them).
LAKE_RENAMED = {"hydrus": "pelagia"}
# A lit surface (--lit, --shadow, a gloss material): bits 0 and 4 of the flag word, as on the retail rigid surfaces
# drawn from lit strips (STCYCL 0x104: 778 of the 779 without bit 12 carry both). Bit 4 is the light calc
# (modelInitDispModelClass's display flag bit 1): CalcLightLayoutObj lights the object every frame and
# buildLayoutSortPacket writes the shadow's extrusion into its light packet's w lanes, scaled by the ShadowObjDef's
# length.
LIT_SURFACE = 0x11
# The sword's shine (sword.nmo's sword_sword_specular, flags 0x010000b7): flag bit 5 with bit 12 clear draws a second
# pass of the record's +0x3C texture at an ST the microcode makes from the normal; +0x40 5 picks entry 0x28 of
# modelSurfaceGifNloop's solid table, the view-space normal's x and y (the sword's and the eyes' highlights). The pass
# blends by ALPHA_2 0x44 with the texture's alpha, so the base colours stay wherever the highlight is clear. The other
# words are the retail shine records' own (sword_sword_specular, fruit_E's, the emon rings').
GLOSS_FLAG = 0x20
GLOSS_WORDS = {0x30: 0x00010001, 0x34: 0x3F800000, 0x38: 7, 0x40: 5, 0x48: 0x3F800000, 0x104: 3}
GLOSS_ROUGHNESS = 0.25
GLOSS_SIZE = 32  # the highlight texture's edge, as sword_speculer's and p_ref's
GLOSS_SPOT = (0.38, 0.70)  # the highlight's centre in the shine's ST: up and to the left on screen (t grows upward)
# The shadow (--shadow): the placed fruit's ShadowObjDef (group 256, FRUIT_SHADOW, nso/fruit_H_shadow.nso: the rigid
# hull form MC_SOLID_SHADOW_VOLUME reads) as the donor of the new ShadowObjDef and its .nso, read from the player's
# disc. A hull of more triangles than SHADOW_HULL_MAX is simplified (shadow_hull).
SHADOW_DONOR = (256, "FRUIT_SHADOW")
SHADOW_TYPE = 118
LAYOUT_REFS = [4, 8, 12, 16]
SHADOW_HULL_MAX = 256


def display_layer(flags):
    """modelGetDlLayer's layer for a surface's flag word (+0x18), its first tests; None for the ordinary layers
    (2/3/5/6), which also read the model's class flag and the draw's transparency."""
    if flags & 0x1020000:
        return 8
    for bit, layer in ((23, 10), (25, 16), (9, 17)):
        if flags >> bit & 1:
            return layer
    if flags >> 10 & 1:
        return 13 if flags >> 8 & 1 else 12
    for bit, layer in ((14, 1), (6, 22), (15, 18)):
        if flags >> bit & 1:
            return layer
    return None


def arena_material(mat):
    """A glTF material's arena marks: kind (ARENA_MATERI), climb (the GRIP bit), slip (ACT_ABSOLUTE_SLIP2), noledge
    (ACT_EDGE_NO_HANG and no ledge flags), nocollide (drawn only), nodraw (collision only), water (drawn only, on a
    surface of its own in the water-surface layer: WATER_SURFACE_SET). From the leading words of the material's
    name (stone_climb_wall, rock_slip, glass_nocollide, water) and the extras aom_surface, aom_climb, aom_slip,
    aom_ledge (false = noledge), aom_collide, aom_draw, aom_water; extras win. aom_baked_light false: no light baked
    into its vertex colours (a prop the game turns, such as a rolling ball, whose baked light would turn with it).
    aom_gloss true (or, without it, a roughnessFactor of GLOSS_ROUGHNESS or less): the sword's shine
    (GLOSS_WORDS). aom_shadow false: left out of the --shadow hull."""
    st = dict(kind="stone", climb=False, slip=False, noledge=False, nocollide=False, nodraw=False, water=False,
              lake=False, reflect=False, ripple=False, scroll=None, ripple_scroll=None, palette_cycle=None,
              baked=True, gloss=False, shadow=True)
    for tok in mat.get("name", "").lower().split("_"):
        if tok in ARENA_MATERI:
            st["kind"] = tok
        elif tok in ARENA_FLAGS:
            st[tok] = True
        else:
            break
    ex = mat.get("extras") or {}
    if "aom_surface" in ex:
        st["kind"] = ex["aom_surface"]
    for key, ek, neg in (("climb", "aom_climb", False), ("slip", "aom_slip", False), ("noledge", "aom_ledge", True),
                         ("nocollide", "aom_collide", True), ("nodraw", "aom_draw", True), ("water", "aom_water", False),
                         ("reflect", "aom_water_reflect", False), ("ripple", "aom_water_ripple", False)):
        if ek in ex:
            st[key] = (not ex[ek]) if neg else bool(ex[ek])
    if "aom_baked_light" in ex:
        st["baked"] = bool(ex["aom_baked_light"])
    rough = mat.get("pbrMetallicRoughness", {}).get("roughnessFactor")
    st["gloss"] = bool(ex["aom_gloss"]) if "aom_gloss" in ex else rough is not None and rough <= GLOSS_ROUGHNESS
    if "aom_shadow" in ex:
        st["shadow"] = bool(ex["aom_shadow"])
    if ex.get("aom_water") in LAKE_RENAMED:
        new = LAKE_RENAMED[ex["aom_water"]]
        print("material %s: aom_water \"%s\" is deprecated (it goes in mod API 3): use \"%s\", the same lake" % (
            mat.get("name"), ex["aom_water"], new), file=sys.stderr)
        ex = dict(ex, aom_water=new)
    if ex.get("aom_water") in ("lake",) + tuple(LAKE_SETS):
        st["lake"] = "shore" if ex["aom_water"] == "lake" else ex["aom_water"]
    elif isinstance(ex.get("aom_water"), str):
        raise SystemExit("material %s: aom_water is true, false, \"lake\", \"pelagia\" or \"avion\"" % mat.get("name"))
    elif st["lake"]:
        st["lake"] = "shore"
    if "aom_water_palette_cycle" in ex:
        v = ex["aom_water_palette_cycle"]
        if v is True:
            v = PALETTE_HOLD
        if v is not False and not (isinstance(v, int) and not isinstance(v, bool) and 1 <= v <= 255):
            raise SystemExit("material %s: aom_water_palette_cycle is true (the game's %d frames a step) or the frames "
                             "each step holds, 1..255" % (mat.get("name"), PALETTE_HOLD))
        st["palette_cycle"] = v or None
    for key, ek, n in (("scroll", "aom_water_scroll", 1), ("ripple_scroll", "aom_water_ripple_scroll", 2)):
        if ek in ex:
            v = ex[ek]
            pairs = [v] if n == 1 else v
            if not (isinstance(pairs, list) and len(pairs) == n and all(
                    isinstance(q, list) and len(q) == 2 and all(isinstance(c, int) and -4095 <= c <= 4095 for c in q)
                    for q in pairs)):
                raise SystemExit("material %s: %s is %s of whole steps (-4095..4095)" % (
                    mat.get("name"), ek, "[u, v]" if n == 1 else "[[u, v], [u, v]]"))
            st[key] = [tuple(q) for q in pairs] if n == 2 else tuple(v)
    st["water"] = st["water"] or st["lake"]
    if (st["reflect"] or st["ripple"] or st["scroll"] or st["ripple_scroll"]) and not st["water"]:
        raise SystemExit("material %s: reflect, scroll and ripple mark a water material" % mat.get("name"))
    if st["lake"] and (st["ripple"] or st["scroll"] or st["ripple_scroll"] or st["reflect"]):
        raise SystemExit("material %s: lake is the game's own material (its ripples, scroll and reflection); it takes "
                         "no ripple, scroll or reflect of its own" % mat.get("name"))
    if st["ripple_scroll"] and not st["ripple"]:
        raise SystemExit("material %s: aom_water_ripple_scroll without aom_water_ripple" % mat.get("name"))
    if st["palette_cycle"] and not st["ripple"]:
        raise SystemExit("material %s: aom_water_palette_cycle cycles the ripple's palette: it needs aom_water_ripple"
                         % mat.get("name"))
    if st["gloss"] and (st["water"] or st["nodraw"]):
        if "aom_gloss" in ex:
            raise SystemExit("material %s: aom_gloss marks a drawn material that is not water" % mat.get("name"))
        st["gloss"] = False
    if st["water"]:
        if st["nodraw"]:
            raise SystemExit("material %s: water and nodraw: a water surface is drawn" % mat.get("name"))
        st["nocollide"] = True  # the swim comes from water.add's body, never from a collided surface
    if st["kind"] not in ARENA_MATERI:
        raise SystemExit("material %s: surface %r is not one of %s" % (mat.get("name"), st["kind"], ", ".join(ARENA_MATERI)))
    if st["climb"] and st["slip"]:
        raise SystemExit("material %s: climb and slip: a slippery surface is not gripped; pick one" % mat.get("name"))
    if st["nocollide"] and st["nodraw"]:
        raise SystemExit("material %s: nocollide and nodraw leave nothing" % mat.get("name"))
    return st


def arena_attr_word(st):
    act = ACT_ABSOLUTE_SLIP2 if st["slip"] else ACT_EDGE_NO_HANG if st["noledge"] else 0
    return ARENA_MATERI[st["kind"]] << 10 | act << 26 | (E.ATTR_GRIP if st["climb"] else 0)


def def_strings(x):
    """The c-strings a def's section relocations point at (payload paths, a layout's model name), not its own name."""
    from write_xff2_def import extract
    c = extract(x)
    s1 = c["secs"][1]
    out = []
    for r in c["rel"].get(1, []):
        a = r[3]
        if r[1] == 1 and a < len(s1) and b"\0" in s1[a:]:
            s = s1[a:s1.index(b"\0", a)]
            if len(s) >= 3 and all(32 <= ch < 127 for ch in s):
                out.append(s.decode("latin1"))
    return out


def arena_template(args, tmp):
    """The donor group: --template-dir as given, else extracted from NICO.DAT (--template-group, --template-object)."""
    if args.template_dir:
        return args.template_dir
    import extract_mod_assets as X
    nico = args.nico or W_DEFAULT_NICO()
    if not os.path.exists(nico):
        raise SystemExit("no NICO.DAT: pass --nico, your own copy of the game's")
    blob = X.read_group(nico, args.template_group)
    from pack_nico_group import parse_group_blob
    ents = parse_group_blob(blob)
    d = os.path.join(tmp, "donor")
    X.extract(blob, d, X.closure(ents, args.template_object), X.type_names(nico),
              "retail NICO.DAT group %d, gameobject %s and what it needs" % (args.template_group, args.template_object))
    return d


def donor_water_surfaces(nc, tpl_nmo, slot_names):
    """The donor's water records (flag bit 9), in record order: dict(rec, kind, flags, t1, t2 (texture slots), names
    (slot names), rgba (the commonest vertex colour of its strips), dy (its height over the first one's)). The lake
    donor's are water_color (kind 1), water_wave and z_water_wave (kind 2, two textures)."""
    srf_off, srf_n = struct.unpack_from("<2I", nc.rodata, nc.entry + 0x50)
    verts = collections.defaultdict(list)
    for si, strips in E.decode_nmo_vif(tpl_nmo):
        verts[si] += [v for st in strips for v in st]
    out = []
    for i in range(srf_n):
        o = srf_off + 288 * i
        fl, kind = struct.unpack_from("<Ii", nc.rodata, o + 0x18)
        t1, t2 = struct.unpack_from("<i", nc.rodata, o + 0x2C)[0], struct.unpack_from("<i", nc.rodata, o + 0x3C)[0]
        if not fl >> 9 & 1 or not verts[i]:
            continue
        cols = collections.Counter(bytes(v["rgba"]) for v in verts[i])
        out.append(dict(rec=i, kind=kind, flags=fl, t1=t1, t2=t2 if kind == 2 else None,
                        names=[slot_names[t1]] + ([slot_names[t2]] if kind == 2 else []),
                        rgba=cols.most_common(1)[0][0], y=float(np.mean([v["p"][1] for v in verts[i]]))))
    for w in out:
        w["dy"] = round(w["y"] - out[0]["y"], 4)
    return out


def st_density(strips, key):
    """The median ST units a world unit of a water record's strips (in x and z), for its `key` ST set."""
    out = []
    for st in strips:
        for j in range(len(st) - 2):
            a, b, c = st[j], st[j + 1], st[j + 2]
            if key not in a or a[key] is None:
                return None
            p = [(v["p"][0], v["p"][2]) for v in (a, b, c)]
            u = [v[key] for v in (a, b, c)]
            ap = abs((p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[1][1] - p[0][1]) * (p[2][0] - p[0][0]))
            au = abs((u[1][0] - u[0][0]) * (u[2][1] - u[0][1]) - (u[1][1] - u[0][1]) * (u[2][0] - u[0][0]))
            if ap > 1e-6 and au > 1e-9:
                out.append(math.sqrt(au / ap))
    return float(np.median(out)) if out else None


def chip_water_surfaces(nico, lake):
    """A game lake's water records as its map chip carries them (LAKE_SETS: Pelagia's or Avion's lake), in the form
    donor_water_surfaces gives the lakeside surface's, plus raw (the 288-byte record), texrec ({texture name: its
    32-byte texture record}), k1 / k2 (its ST sets' density over the base's)."""
    import read_game_assets as A
    cfg = LAKE_SETS[lake]
    r = A.chip_record(A.Disc(nico), 0, *cfg["chip"])
    if not r["kind"]:
        raise SystemExit("lake %s: map chip %d, %d is empty on this disc" % ((lake,) + cfg["chip"]))
    x = r["xff"]
    c = Xff(x)
    R = c.rodata
    tex_off, tex_n = struct.unpack_from("<2I", R, c.entry + 0x40)
    srf_off, srf_n = struct.unpack_from("<2I", R, c.entry + 0x50)
    tnames = [R[o:R.index(b"\0", o)].decode("latin1") for o in
              (struct.unpack_from("<I", R, tex_off + 32 * i + 4)[0] for i in range(tex_n))]
    strips = collections.defaultdict(list)
    for si, st in E.decode_nmo_vif(x):
        strips[si] += st
    out = []
    for i in cfg["recs"]:
        o = srf_off + 288 * i
        fl, kind = struct.unpack_from("<Ii", R, o + 0x18)
        t1, t2 = struct.unpack_from("<i", R, o + 0x2C)[0], struct.unpack_from("<i", R, o + 0x3C)[0]
        verts = [v for st in strips[i] for v in st]
        if not fl >> 9 & 1 or not verts:
            raise SystemExit("lake %s: record %d of %s is not a drawn water record" % (lake, i, r["name"]))
        names = [tnames[t1]] + ([tnames[t2]] if kind == 2 else [])
        cols = collections.Counter(bytes(v["rgba"]) for v in verts)
        out.append(dict(rec=i, kind=kind, flags=fl, t1=t1, t2=t2 if kind == 2 else None, names=names,
                        rgba=cols.most_common(1)[0][0], y=float(np.mean([v["p"][1] for v in verts])),
                        raw=bytes(R[o:o + 288]), d1=st_density(strips[i], "uv"),
                        d2=st_density(strips[i], "uv2") if kind == 2 else None,
                        texrec={n: bytes(R[tex_off + 32 * t:tex_off + 32 * t + 32]) for n, t in
                                zip(names, [t1] + ([t2] if kind == 2 else []))}))
    base = out[0]
    if base["kind"] != 1 or not base["d1"]:
        raise SystemExit("lake %s: the first record is not the lake's base" % lake)
    for w in out:
        w["dy"] = round(w["y"] - base["y"], 4)
        w["k1"] = round(w["d1"] / base["d1"], 4)
        w["k2"] = round(w["d2"] / base["d1"], 4) if w["d2"] else None
    return out


def arena_texture(g, tex, size, tpl_nto, name, scroll=None, cycle=None):
    """The material's image as a PSMT8 texture; with cycle (frames each palette step holds), a PSMT4 one in the form
    of the game's ud_wave_add: the image read as a height map in 16 levels of brightness (index 0 the darkest), each
    level's colour the mean of its texels, and its CLUT rotating as PALETTE_CYCLE's: cycle is (first, last, hold,
    step), so the bands of the ripple move as the game's do."""
    from PIL import Image
    img = g.image(tex).convert("RGBA").resize((size, size), Image.LANCZOS)
    alpha = np.asarray(img)[:, :, 3]
    if cycle is not None:
        rgb = np.asarray(img)[:, :, :3].astype(np.float64)
        lum = rgb @ np.array([0.299, 0.587, 0.114])
        lo, hi = float(lum.min()), float(lum.max())
        ind = np.clip(np.floor((lum - lo) / max(hi - lo, 1e-9) * 16), 0, 15).astype(np.uint8)
        palette = []
        for i in range(16):
            sel = ind == i
            if sel.any():
                c = rgb[sel].mean(axis=0)
                palette.append((int(round(c[0])), int(round(c[1])), int(round(c[2])),
                                int(round(float(alpha[sel].mean()) * 128 / 255))))
            else:
                palette.append((0, 0, 0, 0x80))
        return E.encode_nto(tpl_nto, size, size, ind.tobytes(), palette, name=name, file_name=name + ".nto",
                            scroll=scroll, bits4=True, clut_cycle=tuple(int(v) for v in cycle))
    q = img.convert("RGB").quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = q.getpalette()[:768]
    pal += [0] * (768 - len(pal))
    ind = np.asarray(q, dtype=np.uint8)
    a_by = {}
    for i, a in zip(ind.ravel(), alpha.ravel()):
        a_by.setdefault(int(i), []).append(int(a))
    palette = [(pal[3 * i], pal[3 * i + 1], pal[3 * i + 2],
                (int(round(np.mean(a_by[i]) * 128 / 255)) if i in a_by else 0x80)) for i in range(256)]
    return E.encode_nto(tpl_nto, size, size, ind.tobytes(), palette, name=name, file_name=name + ".nto", scroll=scroll,
                        clut_rotation=False)


ARENA_SUN = np.array([-0.35, 0.85, 0.40])  # baked light for the unlit strips (retail stage models are pre-lit)


def shadow_hull(ppos, wtris, cap=SHADOW_HULL_MAX):
    """A shadow hull from welded triangles (position ids in the game's outward winding, the winding of the game's own
    hulls: a closed one's signed volume is positive). Repeats are dropped. A hull of more than `cap` triangles has its
    positions merged on the finest grid (64 cells along each axis of its box down to 2, so a long thin part keeps
    its girth) that brings it under, each cell's positions at
    their mean, the triangles that collapse dropped. -> (positions, triangles, grid cell or None, each position's
    source ids, nearest the mean first). Each triangle the
    microcode extrudes is a closed prism of its own, so the hull need not be closed: the game's are not (the fruit's
    hull has 20 open edges of 30)."""
    pts = np.asarray(ppos, dtype=float)

    def unique(tris):
        seen, out = set(), []
        for t in tris:
            if len(set(t)) == 3 and canon(tuple(t)) not in seen:
                seen.add(canon(tuple(t)))
                out.append(tuple(t))
        return out
    tris = unique(wtris)
    used = sorted({v for t in tris for v in t})
    if len(tris) <= cap:
        idx = {v: i for i, v in enumerate(used)}
        return ([tuple(float(c) for c in pts[v]) for v in used], [tuple(idx[v] for v in t) for t in tris], None,
                [[v] for v in used])
    lo = pts[used].min(axis=0)
    span = np.maximum(pts[used].max(axis=0) - lo, 1e-6)
    for k in range(64, 1, -1):
        cell = span / k
        cid, members = {}, collections.defaultdict(list)
        for v in used:
            c = tuple(min(k - 1, int(a)) for a in np.floor((pts[v] - lo) / cell))
            cid[v] = c
            members[c].append(v)
        keys = sorted(members)
        kid = {c: i for i, c in enumerate(keys)}
        pos = [pts[members[c]].mean(axis=0) for c in keys]
        ct = [t for t in unique([tuple(kid[cid[v]] for v in t) for t in tris])
              if np.linalg.norm(np.cross(pos[t[1]] - pos[t[0]], pos[t[2]] - pos[t[0]])) > 1e-9]
        if 0 < len(ct) <= cap:
            live = sorted({v for t in ct for v in t})
            idx = {v: i for i, v in enumerate(live)}
            src = [sorted(members[keys[v]], key=lambda u: float(np.linalg.norm(pts[u] - pos[v]))) for v in live]
            return ([tuple(float(c) for c in pos[v]) for v in live], [tuple(idx[v] for v in t) for t in ct],
                    float(cell.max()), src)
    raise SystemExit("--shadow: the hull does not simplify to %d triangles" % cap)


def signed_volume(pos, tris):
    p = np.asarray(pos, dtype=float)
    return sum(float(np.dot(p[a], np.cross(p[b], p[c]))) for a, b, c in tris) / 6.0


# The owner of a shadow reference: (sheet type, record size, reference fields, the shadow's field). The LayoutObjDef
# (objtype_layout) of a placed object, and the ScriptCharObjDef (objtype_script_char) of a character, whose +0x1C the
# colossi's carry (MINOTAUR_A's names MINOTAUR_A_SHADOW), and its reference fields.
SHADOW_OWNER_LAYOUT = (97, 24, LAYOUT_REFS, 0xC)
SHADOW_OWNER_CHAR = (100, 360, [12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 176, 200, 208, 216, 220, 224, 228, 232,
                                236, 240, 244, 248, 260, 268, 272, 276, 280, 296, 300, 304, 308, 316, 320, 324, 328, 332,
                                336, 344, 356], 0x1C)
# A skinned hull's donor: Valus's (group 2191, MINOTAUR_A_SHADOW, nso/minotaur_A_shadow.nso), the skinned form
# MC_SKIN_SHADOW_VOLUME reads.
SHADOW_DONOR_SKINNED = (2191, "MINOTAUR_A_SHADOW")


def add_shadow(args, out, sname, nso_path, hpos, htris, length, owner=SHADOW_OWNER_LAYOUT, skins=None):
    """An object's shadow, as the game's (the placed fruit's LayoutObjDef +0xC names FRUIT_SHADOW, Valus's
    ScriptCharObjDef +0x1C MINOTAUR_A_SHADOW): a ShadowObjDef (sheet type 118) named `sname` made on the donor's
    (SHADOW_DONOR, or SHADOW_DONOR_SKINNED with `skins`, one [(bone, weight)] a hull position; its +0x0 the hull's
    path, +0xC `length`, the shadow's extrusion in game units), its payload the hull as an .nso on the donor's
    (encode_nso), and the owner's shadow reference (the group's one def of that sheet type) pointing at it. The donor
    is read from the player's NICO.DAT. -> (the hull's bytes, the ShadowObjDef's SH hash, the hull's strips)."""
    import extract_mod_assets as X
    import pack_nico_group as P
    nico = args.nico or W_DEFAULT_NICO()
    donor = SHADOW_DONOR if skins is None else SHADOW_DONOR_SKINNED
    ents = P.parse_group_blob(X.read_group(nico, donor[0]))
    d = [e for e in ents if e["type"] & 0x3FF == SHADOW_TYPE and e["name"] == donor[1]]
    if len(d) != 1:
        raise SystemExit("--shadow: the donor %s (type %d) is not once in group %d" % (donor[1], SHADOW_TYPE, donor[0]))
    d = d[0]
    subs = P.parse_payload(d["payload"])["subs"]
    if len(subs) != 1:
        raise SystemExit("--shadow: the donor's payload is not one hull")
    rec = list(P.portable_records(d["xff"], 16, [], [])[0])
    if rec[0][0] != "S" or [r[0] for r in rec[1:]] != ["v"] * 3:
        raise SystemExit("--shadow: the donor's ShadowObjDef is not (path, 0, 0, length)")
    strips = stripify(htris, E.MAX_HULL_BATCH if skins is None else E.MAX_SKIN_HULL_BATCH)
    if sorted(canon(t) for s in strips for t in strip_tris(s)) != sorted(canon(t) for t in htris):
        raise SystemExit("internal: the hull's strips do not cover its triangles")
    data = ([[hpos[i] for i in s] for s in strips] if skins is None else
            [[(hpos[i], sorted(skins[i], key=lambda t: -t[1])[:3]) for i in s] for s in strips])
    nso = E.encode_nso(subs[0]["data"], data, os.path.basename(nso_path))
    rec[0] = ("S", nso_path.encode("latin1"))
    rec[3] = ("v", struct.unpack("<I", struct.pack("<f", length))[0])
    sx, sh = P.make_def(d["xff"], sname, 16, [tuple(rec)])
    gpath = os.path.join(out, "group.json")
    man = json.load(open(gpath, encoding="utf-8"))
    otype, osize, orefs, ofield = owner
    lay = [i for i, e in enumerate(man["entries"]) if e["type"] & 0x3FF == otype]
    if len(lay) != 1:
        raise SystemExit("--shadow: the group has %d defs of sheet type %d (the shadow's owner)" % (len(lay), otype))
    le = man["entries"][lay[0]]
    lx = open(os.path.join(out, *le["def"].split("/")), "rb").read()
    lrec = P.def_records(lx, osize, orefs)
    if len(lrec) != 1 or lrec[0][ofield // 4] != ("v", 0):
        raise SystemExit("--shadow: %s is not one record with no shadow" % le["name"])
    if any(int(e["hash"], 16) == sh for e in man["entries"]):
        raise SystemExit("--shadow: the group already has an entry hashed 0x%08x" % sh)
    lx = P.edit_def(lx, osize, orefs, [], sets={(0, ofield): ("A", sh, d["type"], 0)})
    sdef = "defs/shadowobj_def/%s.xff2" % sname
    for rel, x in ((le["def"], lx), (sdef, sx), ("files/" + nso_path, nso)):
        p = os.path.join(out, *rel.split("/"))
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "wb") as f:
            f.write(x)
    man["entries"].insert(lay[0], collections.OrderedDict(
        type=d["type"], name=sname, hash="0x%08x" % sh, **{"def": sdef},
        payload=collections.OrderedDict(name=sname, files=[collections.OrderedDict(
            path=nso_path, elem=subs[0]["elem"], field=subs[0]["field"])])))
    with open(gpath, "w", encoding="utf-8", newline="\n") as f:
        json.dump(man, f, indent=1)
        f.write("\n")
    return nso, sh, strips


def verify_shadow(out, nso_path, sname, sh, hpos, htris, length, owner=SHADOW_OWNER_LAYOUT, skins=None):
    """Reads the shadow back: the hull's strips as the walk reads them give back its triangles in their winding (and
    a skinned one each position's influences), the ShadowObjDef names the hull and holds the length, and the owner's
    shadow reference points at the ShadowObjDef."""
    import pack_nico_group as P
    otype, osize, orefs, ofield = owner
    man = json.load(open(os.path.join(out, "group.json"), encoding="utf-8"))
    se = [e for e in man["entries"] if e["name"] == sname and e["type"] & 0x3FF == SHADOW_TYPE]
    le = [e for e in man["entries"] if e["type"] & 0x3FF == otype]
    nso = open(os.path.join(out, "files", *nso_path.split("/")), "rb").read()
    strips, skinned, got_skins = E.decode_nso(nso)
    got = sorted(canon(tuple(tuple(round(c, 4) for c in s[i]) for i in t)) for s in strips
                 for t in strip_tris(list(range(len(s)))))
    want = sorted(canon(tuple(tuple(round(c, 4) for c in hpos[i]) for i in t)) for t in htris)
    cap = E.MAX_HULL_BATCH if skins is None else E.MAX_SKIN_HULL_BATCH
    ok = got == want and skinned == (skins is not None) and all(3 <= len(s) <= cap for s in strips)
    if ok and skins is not None:
        at = {tuple(round(c, 4) for c in p): i for i, p in enumerate(hpos)}
        for s, ks in zip(strips, got_skins):
            for p, k in zip(s, ks):
                w = sorted(skins[at[tuple(round(c, 4) for c in p)]], key=lambda t: -t[1])[:3]
                ok = ok and [b for b, _ in k] == [b for b, _ in w] and all(
                    abs(a[1] - b[1]) < 1e-5 or (a[1] > 0.9999 and b[1] > 0.9999) for a, b in zip(k, w))
    print("read back: shadow hull %s, %d strips, %s its %d triangles in their winding (%s)" % (
        nso_path, len(strips), "giving back" if ok else "NOT giving back", len(htris),
        "rigid" if skins is None else "skinned, each position's influences"))
    rc = 0 if ok else 2
    rec = P.portable_records(open(os.path.join(out, *se[0]["def"].split("/")), "rb").read(), 16, [], [])[0] \
        if len(se) == 1 else None
    lrec = P.def_records(open(os.path.join(out, *le[0]["def"].split("/")), "rb").read(), osize, orefs)[0] \
        if len(le) == 1 else None
    got_len = struct.unpack("<f", struct.pack("<I", rec[3][1]))[0] if rec else None
    ok = (rec is not None and rec[0] == ("S", nso_path.encode("latin1")) and abs(got_len - length) < 1e-6
          and [p["path"] for p in se[0]["payload"]["files"]] == [nso_path] and int(se[0]["hash"], 16) == sh
          and lrec is not None and lrec[ofield // 4] == (sh, 0))
    print("read back: %s names %s, length %s; %s's shadow reference (+0x%X) %s it" % (
        sname, nso_path, "%.2f" % got_len if got_len is not None else "-", le[0]["name"] if le else "-", ofield,
        "points at" if ok else "does NOT point at"))
    return rc | (0 if ok else 2)


def gloss_texture(g_tpl_nto, name, size=GLOSS_SIZE):
    """The shine's highlight, the importer's own (no game texture): a white spot whose alpha falls from 0x80 at its
    centre to nothing, with a faint halo round it, clear everywhere else, so the second pass (ALPHA_2 0x44: (Cs - Cd)
    x As + Cd) leaves the base colours where it is clear. The pass reads it at (s, t) = ((n.x + 1) / 2, (n.y + 1) / 2)
    of the view-space normal n: the spot sits where the normals face up and to the left on screen (GLOSS_SPOT)."""
    idx = bytearray(size * size)
    for y in range(size):
        for x in range(size):
            d = math.hypot((x + 0.5) / size - GLOSS_SPOT[0], (y + 0.5) / size - GLOSS_SPOT[1])
            a = max(0.0, 1.0 - d / 0.11) ** 1.5 + 0.18 * max(0.0, 1.0 - d / 0.3) ** 2
            idx[y * size + x] = int(round(255 * min(1.0, a)))
    pal = [(0xFF, 0xFF, 0xFF, int(round(0x80 * i / 255))) for i in range(256)]
    return E.encode_nto(g_tpl_nto, size, size, bytes(idx), pal, name=name, file_name=name + ".nto")


def run_arena(args):
    """A static glTF scene as one new placeable layout object (GameObject -> LayoutObjDef -> DispObjDef + ColObjDef):
    the donor's group renamed, its NMO, CLB and NTOs replaced. See the module doc."""
    import tempfile
    import extract_mod_assets as X
    name = args.name
    if not name or not all(ch.isalnum() or ch == "_" for ch in name) or not name[0].isalpha() or len(name) > 40:
        raise SystemExit("--name: letters, digits and _, starting with a letter, at most 40")
    low = name.lower()
    tmp = tempfile.mkdtemp(prefix="arena_")
    try:
        return _run_arena(args, X, name, low, tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def _run_arena(args, X, name, low, tmp):
    tdir = arena_template(args, tmp)
    man = json.load(open(os.path.join(tdir, "group.json"), encoding="utf-8"))
    ents = man["entries"]
    by_type = collections.defaultdict(list)
    for e in ents:
        by_type[e["type"] & 0x3FF].append(e)
    if [len(by_type[t]) for t in (17, 97, 117)] != [1, 1, 1] or len(by_type[119]) > 1:
        raise SystemExit("the donor must be one GameObject -> LayoutObjDef -> DispObjDef [+ ColObjDef] (types 17, 97, "
                         "117 once each, 119 at most once); it has %s" % {t: len(by_type[t]) for t in (17, 97, 117, 119)})
    donor_col = bool(by_type[119])
    if set(by_type) - {1, 2, 17, 97, 117, 119}:
        raise SystemExit("the donor holds other sheet types %s: pick a plain layout object" % sorted(
            set(by_type) - {1, 2, 17, 97, 117, 119}))

    def rd(rel):
        return open(os.path.join(tdir, *rel.split("/")), "rb").read()
    nmo_path = by_type[117][0]["payload"]["files"][0]["path"]
    clb_path = by_type[119][0]["payload"]["files"][0]["path"] if donor_col else None
    tpl_nmo = rd("files/" + nmo_path)
    tpl_clb = rd("files/" + clb_path) if donor_col else None
    nc = Xff(tpl_nmo)
    if struct.unpack_from("<I", nc.rodata, nc.entry + 0x18)[0] & 1:
        raise SystemExit("the donor's model is skinned")
    tex_off, tex_n = struct.unpack_from("<2I", nc.rodata, nc.entry + 0x40)

    def cstr(o):
        return nc.rodata[o:nc.rodata.index(b"\0", o)].decode("latin1")
    slot_names = [cstr(struct.unpack_from("<I", nc.rodata, tex_off + 32 * i + 4)[0]) for i in range(tex_n)]
    texlist = {e["name"]: e for e in by_type[1]}
    for s in slot_names:
        if "tex_" + s not in texlist:
            raise SystemExit("texture %s of the donor model has no texlist_def tex_%s in the group" % (s, s))
    # ---- names: every donor name gets the new one (textures by slot)
    new_tex = ["%s_t%d" % (low, i) for i in range(tex_n)]
    names = {by_type[t][0]["name"]: name for t in (17, 97, 117, 119) if by_type[t]}
    for e in by_type[2]:
        names[e["name"]] = "texseg_" + low
    paths = {nmo_path: "nmo/%s.nmo" % low}
    if donor_col:
        paths[clb_path] = "col/%s_col.clb" % low
    nto_paths = {}
    for i, s in enumerate(slot_names):
        e = texlist["tex_" + s]
        names[e["name"]] = "tex_" + new_tex[i]
        p = e["payload"]["files"][0]["path"]
        paths[p] = "nto/%s.nto" % new_tex[i]
        nto_paths[i] = (p, paths[p])
    stem = os.path.splitext(os.path.basename(nmo_path))[0]
    strings = dict(paths)
    donor_tokens = set(names) | {os.path.splitext(os.path.basename(p))[0] for p in paths} | set(slot_names)
    for e in ents:
        for s in def_strings(rd(e["def"])):
            if s.lower() == stem.lower():
                strings[s] = low
            donor_tokens.add(s) if s in strings else None
    srf_off, srf_n = struct.unpack_from("<2I", nc.rodata, nc.entry + 0x50)
    donor_tokens |= {cstr(struct.unpack_from("<I", nc.rodata, srf_off + 288 * i + 0xC)[0]) for i in range(srf_n)}
    donor_tokens.add(cstr(struct.unpack_from("<I", nc.rodata, nc.entry + 0x70)[0]))
    donor_tokens = sorted(t for t in donor_tokens if len(t) >= 4)
    # ---- the scene: every mesh node, world transform applied, mirrored in X into game space
    g = Gltf(args.model)
    Wd = g.world_rest()
    scale = float(args.scale)
    mats, mat_ids = [], {}
    P, N, UV, T, TM, tex, ripple_tex = [], [], [], [], [], None, None
    refuse_game_data(g)
    has_col = any("mesh" in n and is_collision_node(n) for n in g.nodes)
    for ni, node in enumerate(g.nodes):
        if "mesh" not in node:
            continue
        is_col = is_collision_node(node)
        if "skin" in node:
            raise SystemExit("node %s is skinned: an arena is static" % node.get("name", ni))
        Mw = Wd[ni]
        R3 = Mw[:3, :3]
        nrm_m = np.linalg.inv(R3).T
        flip = np.linalg.det(R3) < 0
        for prim in g.j["meshes"][node["mesh"]]["primitives"]:
            if prim.get("mode", 4) != 4:
                raise SystemExit("only triangle primitives are imported")
            a = prim["attributes"]
            pos = g.acc(a["POSITION"])
            nor = g.acc(a["NORMAL"]) if "NORMAL" in a else None
            uv = g.acc(a["TEXCOORD_0"]) if "TEXCOORD_0" in a else np.zeros((len(pos), 2))
            idx = g.acc(prim["indices"]).ravel() if "indices" in prim else np.arange(len(pos))
            mat = g.j["materials"][prim["material"]] if "material" in prim else {"name": "stone"}
            mkey = (prim.get("material", -1), is_col)
            if mkey not in mat_ids:
                st = arena_collision_marks(arena_material(mat), is_col, has_col)
                if not donor_col and not st["nocollide"]:
                    if st["nodraw"]:
                        raise SystemExit("material %s: collision only, and the donor has no collision" %
                                         mat.get("name"))
                    st["nocollide"] = True  # a donor without a ColObjDef: the object only draws
                bct = mat.get("pbrMetallicRoughness", {}).get("baseColorTexture")
                if bct is not None:
                    if tex is not None and tex != bct["index"]:
                        raise SystemExit("more than one base-colour texture: an arena takes one")
                    tex = bct["index"]
                if st["ripple"]:
                    ot = mat.get("occlusionTexture")
                    if ot is None:
                        raise SystemExit("material %s: aom_water_ripple needs an occlusionTexture (the ripple image)"
                                         % mat.get("name"))
                    if ripple_tex is not None and ripple_tex != ot["index"]:
                        raise SystemExit("more than one ripple image: an arena takes one")
                    ripple_tex = ot["index"]
                st["colour"] = mat.get("pbrMetallicRoughness", {}).get("baseColorFactor", [1, 1, 1, 1])
                st["name"] = mat.get("name", str(mkey))
                st["word"] = arena_attr_word(st)
                mat_ids[mkey] = len(mats)
                mats.append(st)
            mi = mat_ids[mkey]
            base = len(P)
            wp = (np.c_[pos, np.ones(len(pos))] @ Mw.T)[:, :3]
            for k in range(len(pos)):
                P.append(scale * (MIRROR @ wp[k]))
                if nor is not None:
                    n = MIRROR @ (nrm_m @ nor[k])
                    N.append(n / max(np.linalg.norm(n), 1e-12))
                else:
                    N.append(None)
                UV.append((float(uv[k][0]), float(uv[k][1])))
            for k in range(0, len(idx) - 2, 3):
                ia, ib, ic = (base + int(v) for v in idx[k:k + 3])
                T.append((ia, ib, ic) if flip else (ia, ic, ib))  # mirrored: reverse the winding (twice if det < 0)
                TM.append(mi)
    if not T:
        raise SystemExit("no triangles in the scene")
    # ---- weld positions (collision, normals)
    pkey, pid = {}, []
    for p in P:
        pid.append(pkey.setdefault(tuple(np.round(p, 4)), len(pkey)))
    ppos = np.zeros((len(pkey), 3))
    for k, p in enumerate(P):
        ppos[pid[k]] = p
    tris, tmat = [], []
    for (a, b, c), mi in zip(T, TM):
        if len({pid[a], pid[b], pid[c]}) == 3 and np.linalg.norm(np.cross(ppos[pid[b]] - ppos[pid[a]],
                                                                           ppos[pid[c]] - ppos[pid[a]])) > 1e-8:
            tris.append((a, b, c))
            tmat.append(mi)
    fn = {}
    for (a, b, c) in tris:
        n = np.cross(P[b] - P[a], P[c] - P[a])
        for v in (a, b, c):
            fn[v] = fn.get(v, 0) + n
    # ---- collision: welded triangles of the collidable materials
    words = []
    for m in mats:
        if m["word"] not in words and not m["nocollide"]:
            words.append(m["word"])
    cv_key, cverts, ctris = {}, [], []
    for (a, b, c), mi in zip(tris, tmat):
        if mats[mi]["nocollide"]:
            continue
        ids = []
        for v in (a, b, c):
            if pid[v] not in cv_key:
                cv_key[pid[v]] = len(cverts)
                cverts.append(tuple(float(x) for x in ppos[pid[v]]))
            ids.append(cv_key[pid[v]])
        ctris.append((ids[0], ids[1], ids[2], words.index(mats[mi]["word"])))
    cinfo = {}
    clb = None
    if donor_col:
        if not ctris:
            raise SystemExit("no collidable triangles (a scene that only draws, such as a water surface, takes a donor "
                             "without collision: --template-group 213 --template-object LAKESIDE_WATER_SURF)")
        ctm = [mi for (a, b, c), mi in zip(tris, tmat) if not mats[mi]["nocollide"]]
        clinks = E.link_edges([(0, i, tuple(t[:3])) for i, t in enumerate(ctris)])
        ledges = E.ledge_edges(cverts, ctris, clinks, allow=lambda i: not mats[ctm[i]]["noledge"])
        clb = E.encode_clb_static(tpl_clb, cverts, ctris, words, info=cinfo, ledges=ledges)
    # ---- lit: strips with normals on lit surface records, lit by the game (no baked light), when asked, for the
    # shadow (its extrusion is the light calc's) and for a gloss material (its pass reads the normals)
    wants_gloss = any(m["gloss"] for m in mats if not m["nodraw"])
    lit = bool(args.lit or args.shadow is not None or wants_gloss)
    if wants_gloss and tex_n < 2:
        raise SystemExit("a gloss material needs a second texture slot in the donor (its highlight)")
    # ---- the shadow hull: the drawn triangles of the materials that cast (not water), welded
    hull = None
    if args.shadow is not None:
        cast = [(pid[a], pid[b], pid[c]) for (a, b, c), mi in zip(tris, tmat)
                if not mats[mi]["nodraw"] and not mats[mi]["water"] and mats[mi]["shadow"]]
        if not cast:
            raise SystemExit("--shadow: no drawn triangle casts (water and aom_shadow false do not)")
        hpos, htris, hcell, _src = shadow_hull(ppos, cast)
        hh = max(p[1] for p in hpos) - min(p[1] for p in hpos)
        hlen = float(args.shadow) if args.shadow != "auto" else max(1.0, round(2.0 * hh / 0.05) * 0.05)
        if not 0.0 < hlen <= 50.0:
            raise SystemExit("--shadow: a length over 0 and at most 50")
        hull = (hpos, htris, hcell, hlen, len(cast))
    # ---- display: unlit strips with baked light (the donor's surface record 0, texture slot 0), or lit ones; a gloss
    # material on a surface of its own; a water material on surfaces of its own, a ripple or lake material on one
    # surface per layer
    sun = ARENA_SUN / np.linalg.norm(ARENA_SUN)
    wants_lake = any(m["lake"] for m in mats if not m["nodraw"])
    wants_ripple = any(m["ripple"] for m in mats if not m["nodraw"])
    dwater = donor_water_surfaces(nc, tpl_nmo, slot_names) if wants_lake or wants_ripple else []
    ripple_rec = next((w for w in dwater if w["kind"] == 2), None)
    if (wants_lake or wants_ripple) and (ripple_rec is None or dwater[0]["kind"] != 1):
        raise SystemExit("a ripple or lake material copies the lake donor's water records: --template-group %d "
                         "--template-object %s" % LAKE_DONOR)
    if wants_ripple and tex_n < 3:
        raise SystemExit("a ripple material needs three texture slots in the donor (base, two ripple textures)")
    lake_sets = sorted({m["lake"] for m in mats if m["lake"] and not m["nodraw"]})
    if len(lake_sets) > 1:
        raise SystemExit("one lake material a scene: %s" % ", ".join(lake_sets))
    lake_set = lake_sets[0] if lake_sets else None
    for w in dwater:
        w["k1"], w["k2"] = (1.0, None) if w["kind"] == 1 else (RIPPLE_ST, RIPPLE_ST2)
    # the lake's records: the lakeside surface's (the donor's), or Pelagia's or Avion's as their chips carry them
    lwater = chip_water_surfaces(args.nico or W_DEFAULT_NICO(), lake_set) if lake_set in LAKE_SETS else dwater
    lake_names = sorted({n for w in lwater for n in w["names"]}) if wants_lake else []
    vkey, vtx = {}, []
    layers = collections.OrderedDict()  # surface key -> its triangles (vertex ids)
    span_bad = 0

    def shifted(uvs):
        lo_uv = uvs.min(axis=0)
        sh = 4 * np.floor(lo_uv / 4)  # whole repeats off, in steps of 4 where it fits, so neighbours keep one shift
        sh = np.where(uvs.max(axis=0) - sh < 7.9, sh, np.floor(lo_uv))
        uvs = uvs - sh
        return None if uvs.max() >= 7.9 else uvs

    for (a, b, c), mi in zip(tris, tmat):
        m = mats[mi]
        if m["nodraw"]:
            continue
        base = np.array([UV[a], UV[b], UV[c]])
        lit_rgb = []
        for v in (a, b, c):
            n = N[v] if N[v] is not None else fn[v] / max(np.linalg.norm(fn[v]), 1e-12)
            light = 0.45 + 0.65 * max(0.0, float(np.dot(n, sun))) if m["baked"] and not lit else 1.0
            lit_rgb.append((n, tuple(int(max(0, min(255, round(0x80 * light * float(m["colour"][k])))))
                                     for k in range(3))))
        # (surface key, ST scale, second ST scale, fixed RGBA, height over the triangle)
        if m["lake"]:
            passes = [(("lake", w["rec"]), w["k1"], w["k2"], w["rgba"], w["dy"]) for w in lwater]
        elif m["water"]:
            passes = [(("water", m["reflect"]), 1.0, None, None, 0.0)]
            if m["ripple"]:
                passes.append((("ripple",), RIPPLE_ST, RIPPLE_ST2, None, ripple_rec["dy"]))
        else:
            passes = [(("gloss",) if m["gloss"] else ("s0",), 1.0, None, None, 0.0)]
        made = []
        for key, k1, k2, fixed, dy in passes:
            uvs = shifted(base * k1)
            uv2s = shifted(base * k2) if k2 is not None else None
            if uvs is None or (k2 is not None and uv2s is None):
                made = None
                break
            ids = []
            for j, v in enumerate((a, b, c)):
                n, col = lit_rgb[j]
                if fixed is not None:
                    rgba = bytes(fixed)
                elif key[0] == "ripple":
                    rgba = bytes(col) + bytes((ripple_rec["rgba"][3],))  # the donor ripple's vertex alpha
                elif m["water"]:
                    # a water surface's vertex alpha is its base colour's (GS 0x80 = opaque)
                    rgba = bytes(col) + bytes((int(max(0, min(0x80, round(0x80 * float(m["colour"][3]))))),))
                else:
                    rgba = bytes(col) + b"\x80"
                uv = (float(uvs[j][0]), float(uvs[j][1]))
                uv2 = (float(uv2s[j][0]), float(uv2s[j][1])) if uv2s is not None else None
                vk = (pid[v], dy, round(uv[0], 4), round(uv[1], 4), uv2 and (round(uv2[0], 4), round(uv2[1], 4)), rgba)
                if vk not in vkey:
                    vkey[vk] = len(vtx)
                    d = dict(p=(float(P[v][0]), float(P[v][1]) + dy, float(P[v][2])), uv=uv,
                             n=tuple(float(x) for x in n), rgba=rgba)
                    if uv2 is not None:
                        d["uv2"] = uv2
                    vtx.append(d)
                ids.append(vkey[vk])
            made.append((key, tuple(ids)))
        if made is None:
            span_bad += 1
            continue
        for key, t in made:
            layers.setdefault(key, []).append(t)
    if span_bad:
        raise SystemExit("%d triangles span 8 or more texture repeats (a 16-bit ST holds +-8; a ripple or lake layer's "
                         "ST is %.2f times the base's): split them" % (span_bad, RIPPLE_ST))
    if not layers:
        raise SystemExit("no drawn triangles")
    # One surface per layer present, in this order: the ordinary one (the donor's record 0), the water ones (record 0
    # with the water-surface bits, reflecting or not), the ripple, the lake's.
    order = [("s0",), ("gloss",), ("water", False), ("water", True), ("ripple",)] + [("lake", w["rec"]) for w in lwater]
    keys = [k for k in order if k in layers]
    dtris = [t for k in keys for t in layers[k]]
    # texture slots: 0 the base image; a ripple's image in slots 1 and 2 (two scrolls); a lake's game textures added
    # (Pelagia's and Avion's with their chip's texture records)
    lake_slot = {n: tex_n + i for i, n in enumerate(lake_names)}
    lake_texrec = {n: r for w in lwater for n, r in w.get("texrec", {}).items()}
    texture_add = [dict(src=0, name=n, rec=lake_texrec[n], dims=struct.unpack_from("<HH", lake_texrec[n], 0x1C))
                   if n in lake_texrec else
                   dict(src=slot_names.index(n), name=n,
                        dims=struct.unpack_from("<HH", nc.rodata, tex_off + 32 * slot_names.index(n) + 0x1C))
                   for n in lake_names]
    surface_src, surface_names, geos, strips, kinds = [], [], [], [], []
    for si, k in enumerate(keys):
        part = layers[k]
        st = stripify(part, E.MAX_STATIC_BATCH)
        if sorted(canon(t) for s_ in st for t in strip_tris(s_)) != sorted(canon(t) for t in part):
            raise SystemExit("internal: strips do not cover the triangles")
        strips += st
        geos += [dict(surface=si, strips=[[vtx[i] for i in s_] for s_ in st[j:j + 64]]) for j in range(0, len(st), 64)]
        # The ordinary surface and the water one are one pass: the statue donor's record 0 draws a second texture
        # (kind 2, its moss) the scene has no image for, which would cover the image with the grey 8x8 of slot 1.
        if k[0] == "water":
            surface_src.append(dict(src=0, texture=0, set=WATER_SURFACE_SET | (WATER_REFLECT if k[1] else 0),
                                    clear=WATER_SURFACE_CLEAR | (0 if k[1] else WATER_REFLECT), single=True))
            surface_names.append("%s_water" % low)
        elif k[0] == "ripple":
            surface_src.append(dict(src=ripple_rec["rec"], texture=1, texture2=2))
            surface_names.append("%s_ripple" % low)
        elif k[0] == "lake":
            w = next(x for x in lwater if x["rec"] == k[1])
            d = dict(src=0 if "raw" in w else w["rec"], raw=w.get("raw"), texture=lake_slot[w["names"][0]])
            if w["kind"] == 2:
                d["texture2"] = lake_slot[w["names"][1]]
            surface_src.append(d)
            surface_names.append("%s_lake%d" % (low, len(kinds)))
        elif k[0] == "gloss":
            # the sword's shine over the base texture: one record, the highlight in slot 1
            surface_src.append(dict(src=0, texture=0, single=True, set=LIT_SURFACE | GLOSS_FLAG,
                                    words={**GLOSS_WORDS, 0x3C: 1}))
            surface_names.append("%s_gloss" % low)
        else:
            surface_src.append(dict(src=0, texture=0, single=True, set=LIT_SURFACE if lit else 0))
            surface_names.append("%s_s0" % low)
        kinds.append(k[0])
    size = int(args.texture_size)
    if size & (size - 1) or not 8 <= size <= 512:
        raise SystemExit("--texture-size: a power of two from 8 to 512")
    base_drawn = any(k[0] != "lake" for k in keys)  # a lake alone draws the game's textures: slot 0 is a grey 8x8
    if wants_gloss and wants_ripple:
        raise SystemExit("a gloss material and a ripple take the same texture slot: one or the other in a scene")
    gloss_drawn = ("gloss",) in layers
    dims = {i: (size, size) if (i == 0 and base_drawn) or (wants_ripple and i in (1, 2)) else
            (GLOSS_SIZE, GLOSS_SIZE) if gloss_drawn and i == 1 else (8, 8) for i in range(tex_n)}
    nmo = E.encode_nmo_static(tpl_nmo, geos, surface_src, dims, {i: new_tex[i] for i in range(tex_n)},
                              lit=lit, names=dict(surfaces=surface_names, model="%s.nmo" % low),
                              texture_add=texture_add)
    ntos = {}
    wmat = next((m for m in mats if m["water"] and not m["lake"] and not m["nodraw"]), None)
    rmat = next((m for m in mats if m["ripple"] and not m["nodraw"]), None)
    rsc = (rmat["ripple_scroll"] or RIPPLE_SCROLL) if rmat else None
    # A water texture takes its texture parameters (filtering, alpha test, LOD) from the donor's texture of the same
    # role: the base from its water record's (water_color's), the ripple's two from its ripple record's.
    dw = donor_water_surfaces(nc, tpl_nmo, slot_names) if wmat or rmat else []
    role_tpl = {}
    if wmat and dw and dw[0]["kind"] == 1:
        role_tpl[0] = dw[0]["t1"]
    if rmat:
        role_tpl[1], role_tpl[2] = ripple_rec["t1"], ripple_rec["t2"]
    for i in range(tex_n):
        tpl_nto = rd("files/" + nto_paths[role_tpl.get(i, i)][0])
        if i == 0 and tex is not None and base_drawn:
            # a water base scrolls by its material's steps (default water_color's); any other keeps the template's
            ntos[i] = arena_texture(g, tex, size, tpl_nto, new_tex[i],
                                    scroll=(wmat["scroll"] or WATER_SCROLL) if wmat else None)
        elif rmat is not None and i in (1, 2):
            # each ripple texture cycles its palette as the game's of its role does: ud_wave_add's (the hold the
            # mark gives), then ud_wave_nor's
            cyc = None
            if rmat["palette_cycle"]:
                first, last, hold, step = PALETTE_CYCLE[i - 1]
                cyc = (first, last, rmat["palette_cycle"] if hold is None else hold, step)
            ntos[i] = arena_texture(g, ripple_tex, size, tpl_nto, new_tex[i], scroll=rsc[i - 1], cycle=cyc)
        elif gloss_drawn and i == 1:
            ntos[i] = gloss_texture(tpl_nto, new_tex[i])
        else:  # a slot the model does not draw with: a grey 8x8 (or the whole texture when the scene has none)
            sz = size if i == 0 and base_drawn else 8
            ntos[i] = E.encode_nto(tpl_nto, sz, sz, bytes(sz * sz), [(0x80, 0x80, 0x80, 0x80)] * 256, name=new_tex[i],
                                   file_name=new_tex[i] + ".nto")
    # ---- the group: the donor's renamed, the payloads replaced
    out = args.out
    if os.path.abspath(out) == os.path.abspath(tdir):
        raise SystemExit("--out must differ from the template")
    X.rename_group(tdir, out, names, strings, paths, source="tools/import_gltf.py --arena %s: %s on a renamed donor "
                   "layout object" % (os.path.basename(args.model), name))
    outs = {paths[nmo_path]: nmo}
    if donor_col:
        outs[paths[clb_path]] = clb
    for i in range(tex_n):
        outs[nto_paths[i][1]] = ntos[i]
    for p, x in outs.items():
        with open(os.path.join(out, "files", *p.split("/")), "wb") as f:
            f.write(x)
    shadow = None
    if hull is not None:
        nso_path, sname = "nso/%s_shadow.nso" % low, "%s_SHADOW" % name
        nso, sh, hstrips = add_shadow(args, out, sname, nso_path, hull[0], hull[1], hull[3])
        shadow = (nso_path, sname, sh, hstrips)
        outs[nso_path] = nso
        donor_tokens = sorted(set(donor_tokens) | {SHADOW_DONOR[1], "fruit_H_shadow"})
    # ---- report
    nb = [len(s) for s in strips]
    print("scene: %d triangles (%d drawn, %d collide), %d welded positions, %d materials" % (
        len(tris), len(dtris), len(ctris), len(pkey), len(mats)))
    for m in mats:
        print("  material %s: %s%s, attribute 0x%x" % (m["name"], m["kind"], "".join(
            " " + f for f in ARENA_FLAGS if m[f]) + (" ripple" if m["ripple"] else ""), m["word"]))
    if lake_names:
        print("lake (%s): the game's textures %s imported by name (none shipped); water.add's surface lake = %s holds "
              "the stages that export them" % (lake_set, ", ".join(lake_names),
                                                "true" if lake_set == "shore" else '"%s"' % lake_set))
        for w in lwater:
            print("  record %d: flags 0x%08x kind %d %s, ST %.4f%s of the base's, %.3f higher" % (
                w["rec"], w["flags"], w["kind"], " over ".join(w["names"]), w["k1"],
                " and %.4f" % w["k2"] if w["k2"] else "", w["dy"]))
    print("display: %d vertices, %d strips (%.1f vertices a strip, longest %d) in %d geometry entries" % (
        len(vtx), len(strips), sum(nb) / len(nb), max(nb), len(geos)))
    if donor_col:
        print("collision: %d triangles, %d vertices, %d leaves (%d surface references, at most %d a leaf), %d nodes, "
              "depth %d, %d open edges, %d ledge edges, %d attribute words" % (
                  cinfo["triangles"], cinfo["vertices"], cinfo["leaves"], cinfo["leaf_refs"], cinfo["max_leaf"],
                  cinfo["nodes"], cinfo["depth"], cinfo["open_edges"], cinfo["ledges"], len(words)))
    else:
        print("collision: none (the donor has no ColObjDef; the object only draws)")
    lo, hi = ppos.min(axis=0), ppos.max(axis=0)
    print("bounds: x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f" % (lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]))
    if lit:
        print("light: lit strips (normals) on lit surface records (flag bits 0 and 4): the game lights the object and "
              "its light calc runs; no light baked in%s" % (" (gloss)" if wants_gloss else ""))
    if shadow is not None:
        hpos, htris, hcell, hlen, ncast = hull
        print("shadow: %s (%s) of %d triangles%s, %d positions, %d strips, signed volume %.4f; %s, length %.2f%s" % (
            shadow[0], "rigid", len(htris), " (simplified from %d on a %.3f grid)" % (ncast, hcell) if hcell else "",
            len(hpos), len(shadow[3]), signed_volume(hpos, htris), shadow[1], hlen,
            "" if args.shadow != "auto" else " (twice its height)"))
    for p, x in sorted(outs.items()):
        print("%s: %d bytes" % (p, len(x)))
    rc = verify_arena(out, outs, paths[nmo_path], paths[clb_path] if donor_col else None, dtris, vtx, cverts, ctris,
                      [t for t in donor_tokens if not any(t in n for n in lake_names)], args.nico or W_DEFAULT_NICO(),
                      water=kinds, game_textures=lake_names, lit=lit)
    if shadow is not None:
        rc |= verify_shadow(out, shadow[0], shadow[1], shadow[2], hull[0], hull[1], hull[3])
        print("SHADOW_VERDICT: %s" % ("PASS" if rc == 0 else "FAIL"))
    return rc


def verify_arena(out, outs, nmo_rel, clb_rel, dtris, vtx, cverts, ctris, donor_tokens, nico, water=("s0",),
                 game_textures=(), lit=False):
    """Reads the written group back: the model as the host loader reads it gives back the drawn triangles, each
    surface's flags put it in its display layer (17 for a water, ripple or lake surface, as the game's lakes; never
    17 for the others; a reflecting one also in layers 9 and 15) and a two-texture kind only with a second texture, a
    lit model's ordinary and gloss surfaces lit (flag bits 0 and 4) over strips with normals, a gloss surface the
    sword's shine (bit 5, not 12, entry 0x28, its highlight texture), the collision (when the donor has one) as the game's
    walkers read it agrees with brute force, the files round-trip through write_mod_assets, and the renamed group
    checks out (check_group; a lake's game textures are imports no NTO of the group exports)."""
    import extract_mod_assets as X
    import write_mod_assets as WM
    rc = 0
    nmo, clb = outs[nmo_rel], (outs[clb_rel] if clb_rel else None)
    dec = E.decode_nmo_vif(nmo)
    got = []
    for _surf, strips in dec:
        for s in strips:
            for t in strip_tris(list(range(len(s)))):
                got.append(tuple(tuple(round(c, 4) for c in s[i]["p"]) for i in t))
    want = [tuple(tuple(round(c, 4) for c in vtx[i]["p"]) for i in t) for t in dtris]
    same = sorted(map(canon_any, got)) == sorted(map(canon_any, want))
    flat = [v for _s, st in dec for s in st for v in s]
    want2 = {}
    for v in vtx:
        if "uv2" in v:
            want2.setdefault(tuple(round(c, 4) for c in v["p"]), []).append(v["uv2"])
    got2 = [v for v in flat if "uv2" in v and tuple(round(c, 4) for c in v["p"]) in want2]
    if want2:
        err2 = max(min(max(abs(a - b) for a, b in zip(v["uv2"], w)) for w in want2[tuple(round(c, 4) for c in v["p"])])
                   for v in got2) if got2 else 1.0
        ok2 = err2 <= 1.0 / 8192 + 1e-9 and len(got2) == sum(1 for v in flat if "uv2" in v)
        print("read back: second ST set on %d vertices, %s the written ones (within %.5f)" % (
            len(got2), "equal to" if ok2 else "DIFFERENT from", err2))
        rc |= 0 if ok2 else 2
    src = {}
    for v in vtx:
        src.setdefault(tuple(round(c, 4) for c in v["p"]), []).append(v)
    uverr = max(min(max(abs(a - b) for a, b in zip(v["uv"], w["uv"])) for w in src[tuple(round(c, 4) for c in v["p"])])
                for v in flat)
    colours = all(any(v["rgba"] == w["rgba"] for w in src[tuple(round(c, 4) for c in v["p"])]) for v in flat)
    same = same and uverr <= 1.0 / 8192 + 1e-9 and colours
    print("read back: model %d triangles as the host loader reads them, %s the drawn ones (ST within %.5f, colours %s)"
          % (len(got), "equal to" if same else "DIFFERENT from", uverr, "equal" if colours else "DIFFER"))
    rc |= 0 if same else 2
    if lit:
        normals = all(v.get("n") is not None for v in flat)
        print("read back: lit strips, %s" % ("every vertex with its normal" if normals else "vertices WITHOUT normals"))
        rc |= 0 if normals else 2
    c = Xff(nmo)
    srf_off, srf_n = struct.unpack_from("<2I", c.rodata, c.entry + 0x50)
    tex_off, tex_n = struct.unpack_from("<2I", c.rodata, c.entry + 0x40)
    tname = [c.rodata[o:c.rodata.index(b"\0", o)].decode("latin1") for o in
             (struct.unpack_from("<I", c.rodata, tex_off + 32 * k + 4)[0] for k in range(tex_n))]
    for i in range(srf_n):
        fl, kind = struct.unpack_from("<Ii", c.rodata, srf_off + 288 * i + 0x18)
        t1, t2 = (struct.unpack_from("<i", c.rodata, srf_off + 288 * i + o)[0] for o in (0x2C, 0x3C))
        lay = display_layer(fl)
        w = water[i] if i < len(water) else "s0"
        ordinary = w in ("s0", "gloss")
        # kind 2 is a ripple's or a lake's with two textures; an ordinary or water surface draws one
        two = kind != 2 or (w == "ripple" or (w == "lake" and t2 != 0))
        ok = (lay == 17) == (not ordinary) and two and (w != "ripple" or kind == 2)
        if ordinary:
            ok = ok and (fl & LIT_SURFACE == LIT_SURFACE) == (lit or w == "gloss")
        rec = c.rodata[srf_off + 288 * i:srf_off + 288 * i + 288]
        if w == "gloss":
            ok = ok and fl & GLOSS_FLAG and not fl >> 12 & 1 and 0 <= t2 < tex_n and all(
                struct.unpack_from("<I", rec, o)[0] == v for o, v in GLOSS_WORDS.items())
        elif ordinary:
            ok = ok and not fl & GLOSS_FLAG
        refl = fl & 0x2200 == 0x2200 and not fl >> 25 & 1
        print("verify: surface %d (%s) flags 0x%08x kind %d texture %s%s%s -> display layer %s%s%s" % (
            i, {"s0": "ordinary"}.get(w, w), fl, kind, tname[t1] if 0 <= t1 < tex_n else "-",
            " + %s" % tname[t2] if kind == 2 and 0 <= t2 < tex_n else "",
            ", shine %s (entry 0x28, the sword's)" % tname[t2] if w == "gloss" and 0 <= t2 < tex_n else "",
            lay if lay is not None else
            "2/3/5/6 (ordinary)", ", and 9 and 15 (reflect)" if refl else "", "" if ok else ", WRONG"))
        rc |= 0 if ok else 2
    if clb is None:
        for rel, x in outs.items():
            if not WM.roundtrip(x, os.path.splitext(rel)[1])[0]:
                print("FAIL: %s does not round-trip through write_mod_assets" % rel)
                rc |= 2
        rc |= 2 if X.check_group(out, donor_tokens, nico, game_textures=game_textures) else 0
        print("IMPORT_VERDICT: %s" % ("PASS" if rc == 0 else "FAIL"))
        return rc
    d = E.decode_clb_static(clb)
    qerr = max(math.dist(d["V"][k], cverts[k]) for k in range(len(cverts)))
    berr = max(max(math.dist(d["V"][k], d["B"][i][:3]) for k in d["S"][i][1:4]) - d["B"][i][3] for i in range(len(d["S"])))
    chk = E.check_static_clb(clb, 300)
    ok = chk["exist"] == chk["segments"] and chk["sphere_ok"] == chk["spheres"] and berr <= 0
    print("read back: collision vertices within %.4f of the model's (16-bit), bounds hold their corners (%.4f), walkers "
          "vs brute force: %d/%d segments find a hit exactly when one exists (%d hit, %d nearest), %d/%d spheres" % (
              qerr, berr, chk["exist"], chk["segments"], chk["hits"], chk["nearest"], chk["sphere_ok"], chk["spheres"]))
    rc |= 0 if ok else 2
    for rel, x in outs.items():
        if not WM.roundtrip(x, os.path.splitext(rel)[1])[0]:
            print("FAIL: %s does not round-trip through write_mod_assets" % rel)
            rc |= 2
    rc |= 2 if X.check_group(out, donor_tokens, nico, game_textures=game_textures) else 0
    print("IMPORT_VERDICT: %s" % ("PASS" if rc == 0 else "FAIL"))
    return rc


def canon_any(t):
    k = t.index(min(t))
    return t[k:] + t[:k]


# ----------------------------------------------------------------------------------------- separate collision mesh

def is_collision_node(node):
    """A mesh node the author marked as collision: the node extras aom_collision (the Blender add-on sets it on every
    object in a `Collision` collection and on objects with its Collision toggle)."""
    return bool((node.get("extras") or {}).get("aom_collision"))


def refuse_game_data(g):
    """Refuses a model holding anything the Blender add-on's Import from game built from the game's own files (the
    extras aom_game_data): those are the player's reference copies, never imported into a mod."""
    for kind in ("scenes", "nodes", "meshes", "materials", "images", "textures", "animations", "skins"):
        for i, it in enumerate(g.j.get(kind, [])):
            if (it.get("extras") or {}).get("aom_game_data"):
                raise SystemExit("%s %s is the game's own data (Import from game): a mod never takes it" % (
                    kind[:-1], it.get("name", i)))


def collision_source(g, cfg, default_kind, gpos, W, gmap, mapped_ancestor, vis_ppos):
    """The collision from the meshes marked collision instead of the visible model: (positions in game space,
    {position: skin}, [position triples], [material per triangle], materials), or None when no node is marked. A
    skinned collision mesh follows its own weights (joints mapped as the visible mesh's are); an unskinned one is
    rigid to its nearest mapped ancestor joint (an object parented to a bone), placed by its world transform. Its
    materials mark the surfaces as the visible model's do (material_settings)."""
    nodes = [i for i, n in enumerate(g.nodes) if "mesh" in n and is_collision_node(n)]
    if not nodes:
        return None
    pkey, ppos, skin, tris, tmat, mats, mat_ids = {}, [], {}, [], [], [], {}
    for ni in nodes:
        node = g.nodes[ni]
        if "skin" in node:
            sj = g.j["skins"][node["skin"]]["joints"]
            jmap = [gmap.get(gi, mapped_ancestor(gi)) for gi in sj]
            rigid = None
        else:
            gi = ni
            while gi in g.parent and g.parent[gi] not in gmap:
                gi = g.parent[gi]
            rigid = gmap.get(g.parent.get(gi), 0) if gi in g.parent else 0
        for prim in g.j["meshes"][node["mesh"]]["primitives"]:
            if prim.get("mode", 4) != 4:
                raise SystemExit("collision mesh %s: only triangle primitives" % node.get("name", ni))
            a = prim["attributes"]
            pos = g.acc(a["POSITION"])
            idx = g.acc(prim["indices"]).ravel() if "indices" in prim else np.arange(len(pos))
            mat = g.j["materials"][prim["material"]] if "material" in prim else {"name": "(none)"}
            mkey = prim.get("material", -1)
            if mkey not in mat_ids:
                st, why = material_settings(mat, cfg, default_kind)
                check_settings("collision material %s" % mat.get("name", mkey), st)
                mat_ids[mkey] = len(mats)
                mats.append(dict(name=mat.get("name", str(mkey)), st=st, why=why))
            if rigid is None:
                jj, ww = g.acc(a["JOINTS_0"]), g.acc(a["WEIGHTS_0"])
            ids = []
            for k in range(len(pos)):
                if rigid is None:
                    acc = collections.defaultdict(float)
                    for j4, w4 in zip(jj[k], ww[k]):
                        if w4 > 0:
                            if jmap[int(j4)] < 0:
                                raise SystemExit("collision mesh %s: a weighted joint has no mapped ancestor" %
                                                 node.get("name", ni))
                            acc[jmap[int(j4)]] += float(w4)
                    sk = sorted(acc.items(), key=lambda t: -t[1])[:3]
                    sk = [(b, w) for b, w in sk if w >= 1.0 / 255] or sk[:1]
                    tot = sum(w for _, w in sk)
                    sk = tuple((b, round(w / tot, 5)) for b, w in sk)
                    p = gpos(pos[k])
                else:
                    sk = ((rigid, 1.0),)
                    p = gpos(mm(W[ni], np.append(pos[k], 1.0))[:3])
                key = tuple(np.round(p, 5))
                if key not in pkey:
                    pkey[key] = len(ppos)
                    ppos.append(p)
                    skin[pkey[key]] = sk
                ids.append(pkey[key])
            for k in range(0, len(idx) - 2, 3):
                ia, ib, ic = (ids[int(v)] for v in idx[k:k + 3])
                if len({ia, ib, ic}) == 3:
                    tris.append((ia, ic, ib))  # mirrored: reverse the winding
                    tmat.append(mat_ids[mkey])
    if not tris:
        raise SystemExit("the meshes marked collision hold no triangles")
    return np.array(ppos, float), skin, tris, tmat, mats


def verify_collision_mesh(odir, files, c_ppos, c_tris):
    """Reads the written collision back in the rest pose (collGetVertexPoints3Full: a group vertex by its node, an
    influence as the sum of its weighted copies) and compares it with the collision mesh: the triangle count and each
    corner's distance to the mesh's nearest position."""
    import read_game_assets as RG
    nodes, root = RG.read_skb(open(os.path.join(odir, files["skb"]), "rb").read())
    rest = RG.worlds(nodes)
    d = RG.decode_clb(open(os.path.join(odir, files["clb"]), "rb").read())
    pts = []
    for terms in d["corners"]:
        p = np.zeros(3)
        for gi, q in terms:
            p += np.array(RG.mapply(rest[gi], q[:3], q[3]))
        pts.append(p)
    pts = np.array(pts)
    gap = float(np.linalg.norm(pts[:, None, :] - c_ppos[None, :, :], axis=2).min(1).max()) if len(pts) else 0.0
    ok = len(d["tris"]) == len(c_tris) and gap < 1e-3 * max(1.0, float(np.ptp(c_ppos, axis=0).max()))
    print("verify: collision read back: %d triangles (the collision mesh has %d), corners within %.5f of it: %s" % (
        len(d["tris"]), len(c_tris), gap, "PASS" if ok else "FAIL"))
    return 0 if ok else 2


def arena_collision_marks(st, is_col, has_col):
    """With a mesh marked collision in the scene, it only collides and every other mesh only draws."""
    if has_col:
        st["nodraw"], st["nocollide"] = is_col, not is_col
        if is_col:
            st["water"] = False
    return st


def main():
    if sys.argv[1:] == ["--slots"]:  # the slot table, for tools (the Blender add-on)
        print(json.dumps({k: dict(v, loop=v["loop"], additive=bool(v.get("additive")), host=bool(v.get("host")))
                          for k, v in SLOT_INFO.items()}, indent=1))
        return 0
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("model")
    ap.add_argument("--map", help="skinned import: the joint and motion map")
    ap.add_argument("--template", help="skinned import: the group folder of the character the model replaces")
    ap.add_argument("--out", required=True)
    ap.add_argument("--nico", help="the game's NICO.DAT, for the leg IK's donor defs and the arena's donor group "
                                   "(default: the extracted retail one)")
    ap.add_argument("--arena", action="store_true", help="a static scene as one new layout object (see ARENA above)")
    ap.add_argument("--name", help="arena: the new object's name (GameObject, LayoutObjDef, DispObjDef, ColObjDef)")
    ap.add_argument("--template-group", type=int, default=2347, help="arena: the donor's NICO.DAT group")
    ap.add_argument("--template-object", default="BOSS_STATUE1", help="arena: the donor GameObject")
    ap.add_argument("--template-dir", help="arena: a donor group folder already extracted (instead of the two above)")
    ap.add_argument("--scale", default="1.0", help="arena: glTF units to game units")
    ap.add_argument("--texture-size", default="256", help="arena: the texture's edge in texels (PSMT8, 256 colours)")
    ap.add_argument("--lit", action="store_true", help="arena: lit strips (normals, STCYCL 0x104) on lit surface "
                                                       "records (LIT_SURFACE): the game lights the object, no baked "
                                                       "light (a gloss material or --shadow implies it)")
    ap.add_argument("--shadow", nargs="?", const="auto", metavar="LENGTH",
                    help="arena: the object casts the game's shadow (a hull .nso, a ShadowObjDef on the placed fruit's, "
                         "the LayoutObjDef's shadow reference); LENGTH its extrusion in game units (default twice the "
                         "hull's height)")
    ap.add_argument("--report", help="also write the report as JSON to this file (REPORT_KEYS above)")
    ap.add_argument("--dry-run", action="store_true", help="import and verify into a temporary folder, then remove "
                                                           "it: --out is not written")
    ap.add_argument("--climb-check", type=float, metavar="SCALE", help="after the import, tools/check_climb.py on "
                                                                         "the group at this spawn scale (climb_report)")
    a = ap.parse_args()
    if not a.arena and (not a.map or not a.template):
        ap.error("a skinned import needs --map and --template")
    REPORT.clear()
    REPORT.update(tool="import_gltf", version=1, model=os.path.abspath(a.model), map=a.map and os.path.abspath(a.map),
                  out=os.path.abspath(a.out), arena=a.arena, dry_run=a.dry_run, exit=None, error=None)
    out, tmp, rc = a.out, None, 2
    log = _Tee(sys.stdout) if a.report else None
    if log:
        sys.stdout = log
    try:
        if a.dry_run:  # the same folder name: texture and IK names default from it
            import tempfile
            tmp = tempfile.mkdtemp(prefix="import_gltf_dry_")
            a.out = os.path.join(tmp, os.path.basename(os.path.normpath(os.path.abspath(out))))
        rc = run_arena(a) if a.arena else run(a)
        if rc == 0 and a.climb_check:
            climb_report(a)
        return rc
    except SystemExit as e:
        if isinstance(e.code, str):
            REPORT["error"] = e.code
        raise
    except Exception as e:
        REPORT["error"] = "internal: %s: %s" % (type(e).__name__, e)
        raise
    finally:
        if tmp:
            shutil.rmtree(tmp, ignore_errors=True)
        if log:
            sys.stdout = log.stream
            REPORT["exit"] = rc if REPORT["error"] is None else 1
            REPORT["log"] = "".join(log.parts).splitlines()
            REPORT["verdicts"] = collections.OrderedDict(
                (ln.split(":", 1)[0], ln.split(":", 1)[1].strip()) for ln in REPORT["log"]
                if ln.split(":", 1)[0] in VERDICT_LINES)
            with open(a.report + ".tmp", "w", encoding="utf-8", newline="\n") as f:
                json.dump(REPORT, f, indent=1)
            os.replace(a.report + ".tmp", a.report)


def climb_report(args):
    """--climb-check SCALE: tools/check_climb.py on the imported group (an arena: its static collision), printed with
    the import's lines and kept as the report's "climb" (the checker's JSON). It warns; the import's exit stays."""
    import check_climb
    if args.arena:
        r = check_climb.check_arena(args.out)
    else:
        r = check_climb.check_group(args.out, args.climb_check, feet=REPORT.get("feet"))
    check_climb.print_report(r)
    REPORT["climb"] = r


# The report's verdict lines (REPORT["verdicts"]: the text after the colon).
VERDICT_LINES = ("VERIFY_VERDICT", "IK_FRAMES_VERDICT", "ROOT_HEIGHT", "IMPORT_VERDICT", "MISSING_SLOTS",
                 "SEAMS", "CLIMB_VERDICT")
REPORT = collections.OrderedDict()


class _Tee:
    """sys.stdout for --report: prints as before and keeps the text for the report's "log"."""

    def __init__(self, stream):
        self.stream, self.parts = stream, []

    def write(self, s):
        self.parts.append(s)
        return self.stream.write(s)

    def flush(self):
        self.stream.flush()


if __name__ == "__main__":
    sys.exit(main())

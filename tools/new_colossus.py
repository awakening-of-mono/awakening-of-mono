#!/usr/bin/env python3
"""Make a starter colossus mod folder, ready to edit, import and fight.

    python tools/new_colossus.py NAME [--out PARENT] [--title "The Name"] [--brain lua|table] [--force]

NAME is the mod's id (lowercase letters, digits and _; it names the folder, the asset group and the files). The
folder PARENT/NAME (PARENT defaults to the current folder) gets:

  mod.json              the mod, its asset group listed
  main.lua              the fight: title entry, travel, spawn, weak points, the brain, results, the player returned
  brain.lua             the starter brain in Lua (the default; fox_colossus and dip_fox are written this way)
  brain_table.lua       the same behaviour as a table the game's own script system runs (dormin_table_brain's form);
                        main.lua's BRAIN_KIND picks one ("lua", or "table" with --brain table)
  settings.lua          the settings the mod declares (start from, difficulty, glow, shake strength, after the fight)
  data/placement.json   the workbench Placement tab's file: where the colossus stands and the player arrives, the
                        arena (the brain's home), the trigger zone that starts the fight, the intro and death
                        camera spots
  data/cutscenes/intro.json  the workbench director's file: a three-key camera cut round the body, played when the
                        player walks into the trigger zone
  import/NAME.glb       a placeholder model, generated here: a box quadruped on Dormin's rig names, fur to climb, a
                        stone head, one weak-point sigil on its back, two motions (idle, walk). Replace it with yours.
  import/NAME_map.json  the importer's map for it (every key explained in README.md)
  make_mod.py           builds groups/NAME from the player's own game files: Dormin's form extracted as the template,
                        the model imported, then the climb check (tools/check_climb.py)
  tests/route.json      a plan for the test pilot (tests/mods/dormin_pilot): up a leg to the back, onto the sigil,
                        stab it
  README.md             what each file is, every map key, how to test, credits
  .gitignore            groups/ (built from the player's own game files, never shared)

Nothing of the game's is written: the template and the group are made by make_mod.py on the modder's machine.
Exit: 0 made / 2 refused.
"""
import argparse
import io
import json
import math
import os
import re
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)

# ------------------------------------------------------------------------------------------------ the placeholder

# (glTF joint, parent, rest position (model units, +Z ahead, +Y up), Dormin's node it becomes [its number]).
JOINTS = [
    ("hips", None, (0.0, 6.0, -3.0), "Bone_KOSI"),            # [0] the root
    ("spine", "hips", (0.0, 6.0, 0.0), "Bone_HARA"),          # [9]
    ("chest", "spine", (0.0, 6.0, 3.0), "Bone_MUNE"),         # [10]
    ("neck", "chest", (0.0, 6.8, 4.6), "Bone_KUBI"),          # [11]
    ("head", "neck", (0.0, 8.2, 6.0), "Bone_KAO"),            # [12]
    ("tail_01", "hips", (0.0, 6.4, -4.6), "Bone_OP_a"),       # [47]
    ("tail_02", "tail_01", (0.0, 5.6, -7.0), "Bone_OP_a1"),   # [48]
]
LEG_TARGETS = {
    ("front", "L"): ("chest", "Bone_JOWA_L", "Bone_UDE_L", "Bone_HAND_A_L", "Bone_HAND_B_L"),  # [14 15 16 17]
    ("front", "R"): ("chest", "Bone_JOWA_R", "Bone_UDE_R", "Bone_HAND_A_R", "Bone_HAND_B_R"),  # [31 32 33 34]
    ("hind", "L"): ("hips", "Bone_MOMO_L", "Bone_SUNE_L", "Bone_TOE_L", "Bone_TUMASAKI_L"),    # [1 2 3 4]
    ("hind", "R"): ("hips", "Bone_MOMO_R", "Bone_SUNE_R", "Bone_TOE_R", "Bone_TUMASAKI_R"),    # [5 6 7 8]
}
LEG_Z = {"front": 3.2, "hind": -3.2}
LEG_X = 1.4
LEG_YS = (5.2, 3.0, 0.8, 0.0)   # upper (hip or shoulder), knee, ankle, tip
FEET_NODES = [17, 34, 4, 8]      # the tips: the nodes the body stands on (colossus.spawn `feet`)
TORSO = ((-2.0, 2.0), (4.6, 7.4), (-4.6, 4.6))
SIGIL_R, SIGIL_LIFT, SIGIL_Z = 1.1, 0.25, 0.0
# Rest spots, where a climber stands and the grip refills: a fur collar round each lower leg, its flat top COLLAR_OUT
# wide at COLLAR_Y, and a fur ledge on the flank over each leg (FLANK_OUT out from the side, its top at FLANK_Y). Each
# has a COLLAR_RIM rim and an underside COLLAR_UNDER degrees from the vertical, under the hang limit.
COLLAR_Y, FLANK_Y = 2.6, 5.4
COLLAR_OUT, FLANK_OUT, COLLAR_RIM, COLLAR_UNDER = 0.8, 0.7, 0.15, 30.0
FPS = 15


def build_joints():
    names, parent, rest, target = [], {}, {}, {}
    for n, p, pos, t in JOINTS:
        names.append(n)
        parent[n], rest[n], target[n] = p, np.array(pos, float), t
    for (kind, side), (par, *tg) in LEG_TARGETS.items():
        sx = 1.0 if side == "L" else -1.0
        prev = par
        for part, y, t in zip(("upper", "lower", "ankle", "tip"), LEG_YS, tg):
            n = "%s_%s_%s" % (kind, part, side)
            names.append(n)
            parent[n], rest[n], target[n] = prev, np.array((sx * LEG_X, y, LEG_Z[kind]), float), t
            prev = n
    return names, parent, rest, target


class Mesh:
    def __init__(self):
        self.tris = {}

    def add(self, mat, a, b, c, skins, uvs=((0, 0), (1, 0), (0, 1))):
        self.tris.setdefault(mat, []).append([(np.array(p, float), uv, sk) for p, uv, sk in zip((a, b, c), uvs, skins)])

    def quad(self, mat, a, b, c, d, skin_of, uvs=((0, 0), (1, 0), (1, 1), (0, 1))):
        """Corners counter-clockwise seen from outside."""
        self.add(mat, a, b, c, [skin_of(a), skin_of(b), skin_of(c)], (uvs[0], uvs[1], uvs[2]))
        self.add(mat, a, c, d, [skin_of(a), skin_of(c), skin_of(d)], (uvs[0], uvs[2], uvs[3]))


def box(mesh, mat, lo, hi, skin_of, nz=1, ny=1, skip=()):
    """A box, its faces split nz times along Z and ny times along Y (so it bends with its joints)."""
    (x0, x1), (y0, y1), (z0, z1) = lo_hi = list(zip(lo, hi))
    del lo_hi
    zs = [z0 + (z1 - z0) * k / nz for k in range(nz + 1)]
    ys = [y0 + (y1 - y0) * k / ny for k in range(ny + 1)]
    for k in range(nz):
        za, zb = zs[k], zs[k + 1]
        if "top" not in skip:
            mesh.quad(mat, (x0, y1, za), (x0, y1, zb), (x1, y1, zb), (x1, y1, za), skin_of)
        if "bottom" not in skip:
            mesh.quad(mat, (x0, y0, za), (x1, y0, za), (x1, y0, zb), (x0, y0, zb), skin_of)
        for m in range(ny):
            ya, yb = ys[m], ys[m + 1]
            mesh.quad(mat, (x1, ya, za), (x1, yb, za), (x1, yb, zb), (x1, ya, zb), skin_of)
            mesh.quad(mat, (x0, ya, za), (x0, ya, zb), (x0, yb, zb), (x0, yb, za), skin_of)
    for m in range(ny):
        ya, yb = ys[m], ys[m + 1]
        if "front" not in skip:
            mesh.quad(mat, (x0, ya, z1), (x1, ya, z1), (x1, yb, z1), (x0, yb, z1), skin_of)
        if "back" not in skip:
            mesh.quad(mat, (x0, ya, z0), (x0, yb, z0), (x1, yb, z0), (x1, ya, z0), skin_of)


def face(mesh, a, b, c, d, out, skin_of):
    """A fur quad wound to face `out`."""
    n = np.cross(np.subtract(b, a), np.subtract(c, a))
    if np.dot(n, out) < 0:
        a, b, c, d = d, c, b, a
    mesh.quad("fur", a, b, c, d, skin_of)


def collar(mesh, cx, cz, w, y_top, skin_of):
    """A rest spot round a leg: a flat ring COLLAR_OUT wide at y_top, a short rim, and an underside sloping in to the
    leg at COLLAR_UNDER degrees from the vertical, so a climb goes up over it rather than hanging under it."""
    o = w + COLLAR_OUT
    y_rim = y_top - COLLAR_RIM
    y_low = y_rim - COLLAR_OUT / math.tan(math.radians(COLLAR_UNDER))
    sq = [(1, 1), (1, -1), (-1, -1), (-1, 1)]
    for k in range(4):
        (ax, az), (bx, bz) = sq[k], sq[(k + 1) % 4]
        ia, ib = (cx + ax * w, cz + az * w), (cx + bx * w, cz + bz * w)
        oa, ob = (cx + ax * o, cz + az * o), (cx + bx * o, cz + bz * o)
        side = ((ax + bx) / 2, 0.0, (az + bz) / 2)
        face(mesh, (ia[0], y_top, ia[1]), (ib[0], y_top, ib[1]), (ob[0], y_top, ob[1]), (oa[0], y_top, oa[1]),
             (0, 1, 0), skin_of)
        face(mesh, (oa[0], y_top, oa[1]), (ob[0], y_top, ob[1]), (ob[0], y_rim, ob[1]), (oa[0], y_rim, oa[1]), side,
             skin_of)
        face(mesh, (oa[0], y_rim, oa[1]), (ob[0], y_rim, ob[1]), (ib[0], y_low, ib[1]), (ia[0], y_low, ia[1]),
             (side[0], -1.0, side[2]), skin_of)


def flank_ledge(mesh, sx, x_wall, z0, z1, y_top, skin_of):
    """A rest spot on the flank (sx: +1 the left side, -1 the right): a flat top FLANK_OUT out from the wall at x_wall,
    a rim, an underside sloping back to the wall at COLLAR_UNDER degrees from the vertical, and closed ends."""
    xo = x_wall + sx * FLANK_OUT
    y_rim = y_top - COLLAR_RIM
    y_low = y_rim - FLANK_OUT / math.tan(math.radians(COLLAR_UNDER))
    face(mesh, (x_wall, y_top, z0), (x_wall, y_top, z1), (xo, y_top, z1), (xo, y_top, z0), (0, 1, 0), skin_of)
    face(mesh, (xo, y_top, z0), (xo, y_top, z1), (xo, y_rim, z1), (xo, y_rim, z0), (sx, 0, 0), skin_of)
    face(mesh, (xo, y_rim, z0), (xo, y_rim, z1), (x_wall, y_low, z1), (x_wall, y_low, z0), (sx, -1.0, 0), skin_of)
    for z, dz in ((z0, -1.0), (z1, 1.0)):
        face(mesh, (x_wall, y_top, z), (xo, y_top, z), (xo, y_rim, z), (x_wall, y_low, z), (0, 0, dz), skin_of)


def build_mesh(rest):
    mesh = Mesh()

    def rigid(j):
        return lambda p: [(j, 1.0)]

    def torso_skin(p):
        z = p[2]
        if z < -1.5:
            return [("hips", 1.0)]
        if z < 1.5:
            return [("spine", 1.0)]
        return [("chest", 1.0)]
    (tx, ty, tz) = TORSO
    box(mesh, "fur", (tx[0], ty[0], tz[0]), (tx[1], ty[1], tz[1]), torso_skin, nz=6, ny=2)
    for (kind, side) in LEG_TARGETS:
        sx = 1.0 if side == "L" else -1.0
        cx, cz = sx * LEG_X, LEG_Z[kind]
        w = 0.7
        names = ["%s_%s_%s" % (kind, part, side) for part in ("upper", "lower", "ankle")]
        spans = ((LEG_YS[1], ty[0] + 0.4), (LEG_YS[2], LEG_YS[1]), (LEG_YS[3], LEG_YS[2]))
        for nm, (y0, y1) in zip(names, spans):
            box(mesh, "fur", (cx - w, y0, cz - w), (cx + w, y1, cz + w), rigid(nm), ny=2)
        collar(mesh, cx, cz, w, COLLAR_Y, rigid("%s_lower_%s" % (kind, side)))
        flank_ledge(mesh, sx, sx * tx[1], cz - w, cz + w, FLANK_Y, torso_skin)
    box(mesh, "fur", (-1.0, 6.0, 4.4), (1.0, 8.0, 6.0), rigid("neck"), nz=2, ny=2)
    box(mesh, "armor", (-1.3, 7.4, 5.8), (1.3, 9.4, 8.6), rigid("head"), nz=2, ny=2)
    box(mesh, "fur", (-0.8, 5.6, -7.2), (0.8, 6.8, -4.4), lambda p: [("tail_01" if p[2] > -5.8 else "tail_02", 1.0)],
        nz=2)
    # The sigil: a disc a little over the back's fur, wound to face up (out of the body), on the spine.
    y = ty[1] + SIGIL_LIFT
    n = 12
    rim = [(SIGIL_R * math.sin(2 * math.pi * k / n), y, SIGIL_Z + SIGIL_R * math.cos(2 * math.pi * k / n))
           for k in range(n)]
    for k in range(n):
        a, b = rim[k], rim[(k + 1) % n]
        uv = ((0.5, 0.5), (0.5 + 0.5 * math.sin(2 * math.pi * k / n), 0.5 + 0.5 * math.cos(2 * math.pi * k / n)),
              (0.5 + 0.5 * math.sin(2 * math.pi * (k + 1) / n), 0.5 + 0.5 * math.cos(2 * math.pi * (k + 1) / n)))
        mesh.add("sigil", (0.0, y, SIGIL_Z), a, b, [[("spine", 1.0)]] * 3, uv)
    return mesh


def quat_axis(axis, deg):
    a = math.radians(deg) / 2
    ax = np.array(axis, float) / np.linalg.norm(axis)
    return [float(ax[0] * math.sin(a)), float(ax[1] * math.sin(a)), float(ax[2] * math.sin(a)), float(math.cos(a))]


def motions(names):
    """idle: the chest breathes and the tail sways; walk: the legs swing in a four-beat gait. Loops end on their first
    pose (the game wraps at the last pose)."""
    out = {}
    n_idle, n_walk = 3 * FPS, 2 * FPS
    ident = [0.0, 0.0, 0.0, 1.0]
    for name, nf, fn in (("idle", n_idle, "idle"), ("walk", n_walk, "walk")):
        rots = {j: [] for j in names}
        for f in range(nf + 1):
            ph = 2 * math.pi * f / nf
            for j in names:
                q = ident
                if fn == "idle":
                    if j == "chest":
                        q = quat_axis((1, 0, 0), 2.0 * math.sin(ph))
                    elif j == "tail_01":
                        q = quat_axis((0, 1, 0), 8.0 * math.sin(ph))
                    elif j == "head":
                        q = quat_axis((0, 1, 0), 6.0 * math.sin(ph))
                else:
                    if j.endswith("_upper_L") or j.endswith("_upper_R"):
                        off = {"hind_upper_L": 0.0, "front_upper_L": 0.25, "hind_upper_R": 0.5,
                               "front_upper_R": 0.75}[j]
                        q = quat_axis((1, 0, 0), 18.0 * math.sin(ph + 2 * math.pi * off))
                    elif j == "tail_01":
                        q = quat_axis((0, 1, 0), 10.0 * math.sin(ph))
                rots[j].append(q)
        out[name] = ([f / FPS for f in range(nf + 1)], rots)
    return out


def images():
    """The three base-colour images, drawn here: brown fur noise, grey stone noise, a pale ring and cross."""
    from PIL import Image, ImageDraw
    rng = np.random.default_rng(7)
    g = rng.normal(0, 14, (64, 64))
    out = {"fur": Image.fromarray(np.stack([92 + g, 60 + g * 0.8, 38 + g * 0.6], axis=2).clip(0, 255).astype(np.uint8)),
           "stone": Image.fromarray(np.stack([118 + g * 0.7] * 3, axis=2).clip(0, 255).astype(np.uint8))}
    sig = Image.new("RGB", (64, 64), (40, 70, 90))
    d = ImageDraw.Draw(sig)
    d.ellipse((6, 6, 58, 58), outline=(170, 230, 255), width=4)
    d.line((32, 12, 32, 52), fill=(170, 230, 255), width=4)
    d.line((14, 32, 50, 32), fill=(170, 230, 255), width=3)
    out["sigil"] = sig
    res = {}
    for k, im in out.items():
        b = io.BytesIO()
        im.save(b, "PNG")
        res[k] = b.getvalue()
    return res


MATERIALS = [  # name, image, the importer's extras (docs_site/docs/authoring-blender.md)
    ("fur", "fur", {"aom_surface": "fur", "aom_climb": True}),
    ("armor", "stone", {"aom_surface": "armor", "aom_climb": False}),
    ("sigil", "sigil", {"aom_surface": "skin", "aom_climb": True, "aom_weak_point": 1}),
]


def write_placeholder(path, model_name):
    names, parent, rest, target = build_joints()
    mesh = build_mesh(rest)
    keys = motions(names)
    imgs_data = images()
    blob = bytearray()
    views, accs = [], []

    def view(data, tgt=None):
        while len(blob) % 4:
            blob.append(0)
        v = dict(buffer=0, byteOffset=len(blob), byteLength=len(data))
        if tgt:
            v["target"] = tgt
        blob.extend(data)
        views.append(v)
        return len(views) - 1

    def accessor(arr, ctype, typ, tgt=None, minmax=False):
        arr = np.ascontiguousarray(arr)
        a = dict(bufferView=view(arr.tobytes(), tgt), componentType=ctype, count=int(arr.shape[0]), type=typ)
        if minmax:
            a["min"] = [float(x) for x in arr.min(0)]
            a["max"] = [float(x) for x in arr.max(0)]
        accs.append(a)
        return len(accs) - 1
    jidx = {n: i for i, n in enumerate(names)}
    nodes = []
    for n in names:
        off = rest[n] - (rest[parent[n]] if parent[n] else 0)
        node = dict(name=n, translation=[float(x) for x in off])
        kids = [jidx[c] for c in names if parent[c] == n]
        if kids:
            node["children"] = kids
        nodes.append(node)
    mesh_node = len(nodes)
    nodes.append(dict(name=model_name, mesh=0, skin=0))
    ibm = np.zeros((len(names), 16), "<f4")
    for i, n in enumerate(names):
        m = np.eye(4)
        m[:3, 3] = -rest[n]
        ibm[i] = m.T.ravel()
    skin = dict(name=model_name + "_rig", joints=list(range(len(names))), skeleton=0,
                inverseBindMatrices=accessor(ibm, 5126, "MAT4"))
    imgs, texs, img_index = [], [], {}
    for key in ("fur", "stone", "sigil"):
        imgs.append(dict(name=key, mimeType="image/png", bufferView=view(imgs_data[key])))
        texs.append(dict(sampler=0, source=len(imgs) - 1))
        img_index[key] = len(texs) - 1
    mats, prims = [], []
    for name, image, extras in MATERIALS:
        corners = [c for tr in mesh.tris[name] for c in tr]
        pa = np.array([c[0] for c in corners], "<f4")
        ta = np.array([c[1] for c in corners], "<f4")
        ja = np.zeros((len(corners), 4), "<u2")
        wa = np.zeros((len(corners), 4), "<f4")
        for k, c in enumerate(corners):
            for s, (jn, w) in enumerate(c[2][:4]):
                ja[k, s], wa[k, s] = jidx[jn], w
        mats.append(dict(name=name, extras=extras, pbrMetallicRoughness=dict(
            baseColorTexture=dict(index=img_index[image]), metallicFactor=0.0, roughnessFactor=0.9)))
        prims.append(dict(attributes=dict(
            POSITION=accessor(pa, 5126, "VEC3", 34962, True), TEXCOORD_0=accessor(ta, 5126, "VEC2", 34962),
            JOINTS_0=accessor(ja, 5123, "VEC4", 34962), WEIGHTS_0=accessor(wa, 5126, "VEC4", 34962)),
            material=len(mats) - 1))
    animations = []
    for name, (times, rots) in keys.items():
        tacc = accessor(np.array(times, "<f4")[:, None], 5126, "SCALAR", minmax=True)
        samplers, channels = [], []
        for j in names:
            samplers.append(dict(input=tacc, output=accessor(np.array(rots[j], "<f4"), 5126, "VEC4"),
                                 interpolation="LINEAR"))
            channels.append(dict(sampler=len(samplers) - 1, target=dict(node=jidx[j], path="rotation")))
        animations.append(dict(name=name, samplers=samplers, channels=channels, extras={"aom_loop": True}))
    j = dict(asset=dict(version="2.0", generator="tools/new_colossus.py (placeholder model)"),
             scene=0, scenes=[dict(name=model_name, nodes=[0, mesh_node])], nodes=nodes, skins=[skin],
             meshes=[dict(name=model_name, primitives=prims)], materials=mats, images=imgs, textures=texs,
             samplers=[dict(magFilter=9729, minFilter=9987, wrapS=10497, wrapT=10497)], animations=animations,
             accessors=accs, bufferViews=views)
    while len(blob) % 4:
        blob.append(0)
    j["buffers"] = [dict(byteLength=len(blob))]
    js = json.dumps(j, separators=(",", ":")).encode()
    js += b" " * ((-len(js)) % 4)
    glb = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(blob))
    glb += struct.pack("<I4s", len(js), b"JSON") + js + struct.pack("<I4s", len(blob), b"BIN\0") + bytes(blob)
    with open(path, "wb") as f:
        f.write(glb)
    return names, target, sum(len(t) for t in mesh.tris.values())


# ------------------------------------------------------------------------------------------------ the folder

# The default placement (world x, z; the ground's height is found when y is absent). The player arrives south of the
# colossus, outside the trigger zone, and walks north into it, toward its hind legs (yaw 0: tests/route.json climbs a
# hind leg first, and names the same trigger zone for the pilot).
PLACE = {"x": 110.0, "z": -230.0, "start_z": -290.0, "trigger_z": -268.0, "trigger_r": 8.0, "home_r": 45.0}


def placement_json():
    x, z = PLACE["x"], PLACE["z"]
    return {
        "format": 1,
        "colossus": {"x": x, "z": z, "yaw": 0},
        "player": {"x": x, "z": PLACE["start_z"], "yaw": 0},
        "arena": {"x": x, "z": z, "r": PLACE["home_r"]},
        "trigger": {"x": x, "z": PLACE["trigger_z"], "r": PLACE["trigger_r"]},
        "home_radius": PLACE["home_r"],
        # The arena's own fog and light while the player stands in it (main.lua's ambient.zone line, commented out).
        "ambient_zone": {"x": x, "z": z, "r": PLACE["home_r"], "use": "avion", "blend": 2},
        # Camera spots (world places; the ground here is near y -2). The intro cut replaces the intro spot while
        # data/cutscenes/intro.json exists; the death spot is the collapse's shot until a death.json is made.
        "intro_camera": {"at": [x - 30, 12, PLACE["start_z"] + 5], "look": [x, 15, z], "fov": 45},
        "death_camera": {"at": [x + 30, 25, z - 45], "look": [x, 10, z], "fov": 45},
    }


def intro_json():
    """The intro: from low before the head, round the flank, up behind the back. Each camera stands on the body
    (body-local, model units times the spawn scale) and looks at a node, so it follows the colossus wherever it is
    placed."""
    return {
        "format": 1, "name": "intro", "length": 6, "ease": "linear", "letterbox": True, "end_blend": 1,
        "keys": [
            {"t": 0, "at": {"local": [1.5, 1.0, 16.0]}, "look": {"node": 12, "offset": [0, 0, 0]}, "fov": 40},
            {"t": 3, "at": {"local": [14.0, 5.0, 4.0]}, "look": {"node": 9, "offset": [0, 0, 0]}, "fov": 45,
             "ease": "inout"},
            {"t": 6, "at": {"local": [5.0, 12.0, -16.0]}, "look": {"node": 9, "offset": [0, 0, 0]}, "fov": 50},
        ],
    }

def map_json(mid, token, names, target):
    return {
        "about": "%s's model onto Dormin's giant form (DORMIN_P, group 136 of the player's own game files), renamed "
                 "%s. make_mod.py runs tools/import_gltf.py with it; README.md explains every key." % (mid, token),
        "files": {"skb": "skel/dormin_A.skb", "nmo": "nmo/dormin_A.nmo", "clb": "col/dormin_A_coli.clb",
                  "anim": "anim/dormin_A_{name}.anb"},
        "rename": {"DORMIN": token},
        "scale": 1.0,
        "fps": 30,
        "surface": 2,
        "surfaces": {"fur": 2, "armor": 2, "stone": 2, "skin": 1, "eye": 1},
        "default_surface": "fur",
        "clear_flags": {"2": "0x01000000"},
        "textures": [
            {"image": "fur", "index": 2, "size": 64, "name": mid + "_fur"},
            {"image": "stone", "size": 64, "name": mid + "_stone"},
            {"image": "sigil", "size": 64, "name": mid + "_sigil"},
        ],
        "ledges": True,
        "feet": ["front_tip_L", "front_tip_R", "hind_tip_L", "hind_tip_R"],
        "joints": {n: target[n] for n in names},
        "motions": {"stand": "idle", "walk": "walk", "back": "walk", "turn_l": "walk", "turn_r": "walk"},
        "motion_options": {"idle": {"loop": True}, "walk": {"loop": True}},
    }


def read_template(name):
    with open(os.path.join(HERE, "new_colossus_files", name), encoding="utf-8") as f:
        return f.read()


def fill(text, values):
    for k, v in values.items():
        text = text.replace("@%s@" % k, v)
    left = re.findall(r"@[A-Z_]+@", text)
    if left:
        raise SystemExit("internal: unfilled %s" % ", ".join(sorted(set(left))))
    return text


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("name", help="the mod's id: lowercase letters, digits and _, 3 to 24 characters")
    ap.add_argument("--out", default=".", help="the folder the mod's folder is made in (default: here)")
    ap.add_argument("--title", help='the name players see (default: from the id, "frost_wolf" -> "Frost Wolf")')
    ap.add_argument("--brain", choices=("lua", "table"), default="lua",
                    help="which brain main.lua runs; both files are written (default lua)")
    ap.add_argument("--force", action="store_true", help="write into an existing folder, replacing these files")
    a = ap.parse_args()
    mid = a.name
    if not re.fullmatch(r"[a-z][a-z0-9_]{2,23}", mid):
        ap.error("the name must be 3 to 24 lowercase letters, digits or _, starting with a letter")
    token = re.sub(r"[^A-Z0-9]", "", mid.upper())
    if len(token) < 2 or "DORMIN" in token:
        ap.error("the name gives the object name %r; pick another" % token)
    title = a.title or " ".join(w.capitalize() for w in mid.split("_") if w)
    dest = os.path.join(a.out, mid)
    if os.path.exists(dest) and os.listdir(dest) and not a.force:
        print("refused: %s exists and is not empty (--force replaces the starter's files in it)" % dest)
        return 2
    for sub in ("", "import", "data", "data/cutscenes", "tests"):
        os.makedirs(os.path.join(dest, sub), exist_ok=True)
    names, target, ntris = write_placeholder(os.path.join(dest, "import", mid + ".glb"), mid)
    with open(os.path.join(dest, "import", mid + "_map.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(map_json(mid, token, names, target), f, indent=1)
        f.write("\n")
    values = {"ID": mid, "TITLE": title, "OBJECT": token + "_P", "TOKEN": token, "BRAIN_KIND": a.brain,
              "TAG": mid[:12], "FEET": ", ".join(str(n) for n in FEET_NODES)}
    files = {"mod.json": "mod.json", "main.lua": "main.lua", "brain.lua": "brain.lua",
             "brain_table.lua": "brain_table.lua", "settings.lua": "settings.lua", "make_mod.py": "make_mod.py",
             "README.md": "README.md", "tests/route.json": "route.json",
             ".gitignore": "gitignore"}
    for out, tpl in files.items():
        with open(os.path.join(dest, *out.split("/")), "w", encoding="utf-8", newline="\n") as f:
            f.write(fill(read_template(tpl), values))
    for out, data in (("data/placement.json", placement_json()), ("data/cutscenes/intro.json", intro_json())):
        with open(os.path.join(dest, *out.split("/")), "w", encoding="utf-8", newline="\n") as f:
            json.dump(data, f, indent=2)
            f.write("\n")
    print("made %s: %s (object %s), placeholder model %d triangles, %d joints, brain %s" % (
        dest, title, token + "_P", ntris, len(names), a.brain))
    print("next: python %s   (builds groups/%s from your own game files)" % (
        os.path.join(dest, "make_mod.py"), mid))
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Write a rope as a model the importer takes: a thin furred rope skinned to a chain of bones, and its import map.

    python tools/make_rope_gltf.py OUT.glb [--map OUT_map.json] [--name NAME] [--length 5.0] [--bones 9]
                                   [--radius 0.22] [--grip-radius R] [--sides 8] [--object TOKEN]

The rope hangs straight down from its root joint `anchor` (the point it is tied to: the spawn's root, so a mod spawns
it with y = the branch's height and follow = false). Below the anchor a short knot, then `--bones` bones `rope_01` ..
`rope_NN` of equal length and a tip joint, `--length` game units from the first joint to the tip. The joints map onto
Dormin's first nodes in order (the anchor his node 0), each the parent of the next, so the rope's bones are skeleton
nodes 1 .. NN and the cloth chain runs from node 1 to node NN.

The mesh is a tube of `--sides` sides round the bones, a ring at each joint shared half and half by the two bones it
joins and a ring in each bone's middle on that bone alone, so the rope bends smoothly where its bones turn; a cone
closes the tip. Its one material is fur and climbable: the player grips it as a colossus's fur, and the collision is
those same triangles, skinned as the drawing is; with `--grip-radius` the collision is a tube of its own of that
radius on the same bones (a mesh marked aom_collision), so a thin drawn rope keeps a tube a jump can catch. One motion, `idle`, holds the rest pose (the cloth chain moves the
bones). The map (the importer's, tools/import_gltf.py) puts the model in Dormin's files, renamed TOKEN (default
from NAME), and declares the cloth chain on the rope's bones: gravity 1, no pull, no stiffness and no wind, so the
rope hangs straight down and still, and a little damping so a swing dies away.
Exit: 0 written / 2 refused.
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
sys.path.insert(0, HERE)
import new_colossus as NC  # noqa: E402  (Mesh)
import new_mount  # noqa: E402  (DORMIN_NODES: Dormin's first node names, in his skeleton's order)

KNOT = 0.15  # the anchor down to the rope's first joint: the rope's turn round the branch
FPS = 30
# The chain's values: the game's cloth simulation. Gravity alone hangs
# the rope straight down; without pull, stiffness and wind nothing else moves it, so it is still until pushed.
# Damping 0.005 a step loses half a swing's speed in about 2 s at the colossus's 67 steps a second.
CHAIN_VALUES = {"pull": 0.0, "gravity": 1.0, "damping": 0.005, "stiffness": 0.0, "wind": 0.0}


def joints(bones, length):
    """[(name, parent, rest position)], the anchor at the origin, +Y up."""
    seg = length / bones
    out = [("anchor", None, (0.0, 0.0, 0.0))]
    prev = "anchor"
    for k in range(bones + 1):
        name = "rope_%02d" % (k + 1) if k < bones else "rope_tip"
        out.append((name, prev, (0.0, -KNOT - seg * k, 0.0)))
        prev = name
    return out


def build_mesh(js, radius, sides):
    mesh = NC.Mesh()
    names = [n for n, _, _ in js]
    ys = [p[1] for _, _, p in js]
    bones = names[1:-1]  # rope_01 .. rope_NN
    rings = []  # (y, skin)
    # The first joint's ring on the first bone; each later joint's ring half its two bones'; a middle ring each bone.
    for k, b in enumerate(bones):
        y0, y1 = ys[k + 1], ys[k + 2]
        if k == 0:
            rings.append((y0, [(b, 1.0)]))
        else:
            rings.append((y0, [(bones[k - 1], 0.5), (b, 0.5)]))
        rings.append(((y0 + y1) / 2.0, [(b, 1.0)]))
    rings.append((ys[-1], [(bones[-1], 1.0)]))
    # The knot: a short, slightly thicker band from the anchor to the first joint, on the first bone.
    rings.insert(0, (0.0, [(bones[0], 1.0)]))
    ring_r = [radius * 1.25] + [radius] * (len(rings) - 1)

    def ring(i):
        y, _ = rings[i]
        r = ring_r[i]
        return [(r * math.cos(2 * math.pi * s / sides), y, r * math.sin(2 * math.pi * s / sides)) for s in range(sides)]
    total = abs(rings[-1][0] - rings[0][0])
    for i in range(len(rings) - 1):
        a, b = ring(i), ring(i + 1)
        sa, sb = rings[i][1], rings[i + 1][1]
        va, vb = abs(rings[i][0]) / total * 6.0, abs(rings[i + 1][0]) / total * 6.0
        for s in range(sides):
            t = (s + 1) % sides
            ua, ub = s / sides, (s + 1) / sides
            # Wound to face out of the tube (counter-clockwise seen from outside).
            mesh.add("rope", a[s], b[t], b[s], [sa, sb, sb], ((ua, va), (ub, vb), (ua, vb)))
            mesh.add("rope", a[s], a[t], b[t], [sa, sa, sb], ((ua, va), (ub, va), (ub, vb)))
    # The top: a disc over the knot, and the tip: a cone below the last ring.
    top, low = ring(0), ring(len(rings) - 1)
    y_top, y_low = rings[0][0], rings[-1][0]
    st, sl = rings[0][1], rings[-1][1]
    cone = (0.0, y_low - radius * 1.5, 0.0)
    for s in range(sides):
        t = (s + 1) % sides
        mesh.add("rope", (0.0, y_top, 0.0), top[t], top[s], [st, st, st], ((0.5, 0.0), (0.6, 0.1), (0.4, 0.1)))
        mesh.add("rope", low[s], low[t], cone, [sl, sl, sl], ((0.4, 6.0), (0.6, 6.0), (0.5, 6.2)))
    return mesh


def image():
    """A rope's colour: twisted strands, pale hemp with darker grooves, tiling in both directions."""
    from PIL import Image
    rng = np.random.default_rng(5)
    h = w = 64
    u = np.arange(w)[None, :] / w
    v = np.arange(h)[:, None] / h
    twist = np.sin(2 * math.pi * (3 * u + 4 * v))  # three strands winding along the rope
    grain = rng.normal(0, 6, (h, w))
    shade = 0.78 + 0.22 * twist
    rgb = np.stack([170 * shade + grain, 140 * shade + grain * 0.9, 96 * shade + grain * 0.7], axis=2)
    b = io.BytesIO()
    Image.fromarray(rgb.clip(0, 255).astype(np.uint8)).save(b, "PNG")
    return b.getvalue()


def write_model(path, model_name, bones, length, radius, sides, grip_radius=None):
    js = joints(bones, length)
    names = [n for n, _, _ in js]
    parent = {n: p for n, p, _ in js}
    rest = {n: np.array(p, float) for n, _, p in js}
    mesh = build_mesh(js, radius, sides)
    grip = build_mesh(js, grip_radius, sides) if grip_radius and grip_radius != radius else None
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
    if grip is not None:
        nodes.append(dict(name=model_name + "_grip", mesh=1, skin=0, extras={"aom_collision": True}))
    ibm = np.zeros((len(names), 16), "<f4")
    for i, n in enumerate(names):
        m = np.eye(4)
        m[:3, 3] = -rest[n]
        ibm[i] = m.T.ravel()
    skin = dict(name=model_name + "_rig", joints=list(range(len(names))), skeleton=0,
                inverseBindMatrices=accessor(ibm, 5126, "MAT4"))
    def prims_of(m):
        corners = [c for tr in m.tris["rope"] for c in tr]
        pa = np.array([c[0] for c in corners], "<f4")
        ta = np.array([c[1] for c in corners], "<f4")
        ja = np.zeros((len(corners), 4), "<u2")
        wa = np.zeros((len(corners), 4), "<f4")
        for i, c in enumerate(corners):
            for s, (jn, w) in enumerate(c[2][:4]):
                ja[i, s], wa[i, s] = jidx[jn], w
        return [dict(attributes=dict(
            POSITION=accessor(pa, 5126, "VEC3", 34962, True), TEXCOORD_0=accessor(ta, 5126, "VEC2", 34962),
            JOINTS_0=accessor(ja, 5123, "VEC4", 34962), WEIGHTS_0=accessor(wa, 5126, "VEC4", 34962)), material=0)]
    meshes = [dict(name=model_name, primitives=prims_of(mesh))]
    if grip is not None:
        meshes.append(dict(name=model_name + "_grip", primitives=prims_of(grip)))
    mats = [dict(name="rope", extras={"aom_surface": "fur", "aom_climb": True},
                 pbrMetallicRoughness=dict(baseColorTexture=dict(index=0), metallicFactor=0.0, roughnessFactor=0.95))]
    imgs = [dict(name="rope", mimeType="image/png", bufferView=view(image()))]
    texs = [dict(sampler=0, source=0)]
    # idle: the rest pose held (two poses, every joint unturned).
    tacc = accessor(np.array([0.0, 1.0], "<f4")[:, None], 5126, "SCALAR", minmax=True)
    samplers, channels = [], []
    for n in names:
        samplers.append(dict(input=tacc, output=accessor(np.array([[0, 0, 0, 1], [0, 0, 0, 1]], "<f4"), 5126, "VEC4"),
                             interpolation="LINEAR"))
        channels.append(dict(sampler=len(samplers) - 1, target=dict(node=jidx[n], path="rotation")))
    animations = [dict(name="idle", samplers=samplers, channels=channels, extras={"aom_loop": True})]
    j = dict(asset=dict(version="2.0", generator="tools/make_rope_gltf.py"),
             scene=0, scenes=[dict(name=model_name, nodes=[0, mesh_node])], nodes=nodes, skins=[skin],
             meshes=meshes, materials=mats, images=imgs, textures=texs,
             samplers=[dict(magFilter=9729, minFilter=9987, wrapS=10497, wrapT=10497)], animations=animations,
             accessors=accs, bufferViews=views)
    while len(blob) % 4:
        blob.append(0)
    j["buffers"] = [dict(byteLength=len(blob))]
    data = json.dumps(j, separators=(",", ":")).encode()
    data += b" " * ((-len(data)) % 4)
    glb = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(data) + 8 + len(blob))
    glb += struct.pack("<I4s", len(data), b"JSON") + data + struct.pack("<I4s", len(blob), b"BIN\0") + bytes(blob)
    with open(path, "wb") as f:
        f.write(glb)
    return names, len(mesh.tris["rope"])


def map_json(name, token, names, bones):
    if len(names) > len(new_mount.DORMIN_NODES):
        raise SystemExit("at most %d bones" % (len(new_mount.DORMIN_NODES) - 2))
    return {
        "about": "%s: a rope on Dormin's giant form (DORMIN_P, group 136 of the player's own game files), renamed "
                 "%s, hung by its root and swung by the game's cloth simulation on its bones (made by "
                 "tools/make_rope_gltf.py)." % (name, token),
        "files": {"skb": "skel/dormin_A.skb", "nmo": "nmo/dormin_A.nmo", "clb": "col/dormin_A_coli.clb",
                  "anim": "anim/dormin_A_{name}.anb"},
        "rename": {"DORMIN": token},
        "scale": 1.0,
        "fps": FPS,
        "surface": 2,
        "surfaces": {"fur": 2},
        "default_surface": "fur",
        # Dormin's record 2 carries flag bit 24, his shadow form's layer 8, drawn after every transparent layer:
        # the rope draws as a colossus's body does (layers 2/5), behind what stands in front of it.
        "clear_flags": {"2": "0x01000000"},
        "textures": [{"image": "rope", "index": 2, "size": 64, "name": name + "_rope"}],
        "feet": ["rope_tip"],
        "joints": {n: new_mount.DORMIN_NODES[k] for k, n in enumerate(names)},
        "motions": {"stand": "idle", "walk": "idle", "back": "idle", "turn_l": "idle", "turn_r": "idle"},
        "motion_options": {"idle": {"loop": True}},
        "chains": [dict({"from": "rope_01", "to": "rope_%02d" % bones, "nodes": bones + 1}, **CHAIN_VALUES)],
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", help="the .glb to write")
    ap.add_argument("--map", help="the import map to write (default: OUT with _map.json)")
    ap.add_argument("--name", default="rope", help="the model's name, lowercase (default rope)")
    ap.add_argument("--object", help="the game object's token, A-Z and digits (default: from --name)")
    ap.add_argument("--length", type=float, default=5.0, help="first joint to tip, game units (default 5)")
    ap.add_argument("--bones", type=int, default=9, help="the rope's bones, 2 to 28 (default 9)")
    ap.add_argument("--radius", type=float, default=0.22, help="the rope's radius (default 0.22)")
    ap.add_argument("--grip-radius", type=float, help="the collision tube's radius (default: the rope's own)")
    ap.add_argument("--sides", type=int, default=8, help="sides round the rope (default 8)")
    a = ap.parse_args()
    if not re.fullmatch(r"[a-z][a-z0-9_]{2,23}", a.name):
        ap.error("--name is 3 to 24 lowercase letters, digits or _, starting with a letter")
    token = a.object or re.sub(r"[^A-Z0-9]", "", a.name.upper())
    if not re.fullmatch(r"[A-Z][A-Z0-9]{1,15}", token) or "DORMIN" in token:
        ap.error("the object token %r is not usable; pass --object" % token)
    if not 2 <= a.bones <= 28 or not a.length > 0 or not 0 < a.radius < a.length or not 3 <= a.sides <= 16:
        ap.error("bones 2..28, length > 0, radius 0..length, sides 3..16")
    if a.grip_radius is not None and not 0 < a.grip_radius < a.length:
        ap.error("--grip-radius 0..length")
    names, ntris = write_model(a.out, a.name, a.bones, a.length, a.radius, a.sides, a.grip_radius)
    mp = a.map or re.sub(r"\.glb$", "", a.out) + "_map.json"
    with open(mp, "w", encoding="utf-8", newline="\n") as f:
        json.dump(map_json(a.name, token, names, a.bones), f, indent=1)
        f.write("\n")
    print("wrote %s (%d triangles, %d joints, object %s_P) and %s" % (a.out, ntris, len(names), token, mp))
    return 0


if __name__ == "__main__":
    sys.exit(main())

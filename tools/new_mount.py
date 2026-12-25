#!/usr/bin/env python3
"""Make a starter mount mod folder: a model of its own ridden in Agro's place (agro.mount { group = }).

    python tools/new_mount.py NAME [--out PARENT] [--title "The Name"] [--force]

NAME is the mod's id (lowercase letters, digits and _; it names the folder, the asset group and the files). The
folder PARENT/NAME (PARENT defaults to the current folder) gets:

  mod.json              the mod, its asset group listed
  main.lua              agro.mount with the group: the gaits by name, the seat node, the speed setting
  settings.lua          the speed setting (the mount's travel, 1 = its own motions')
  import/NAME.glb       a placeholder model, generated here: a box horse on Dormin's rig names (horse size, so it
                        mounts at scale 1), a `seat` joint on the middle of its back, and seven motions with root
                        travel: idle, walk, canter, gallop, stop, turn_l, turn_r (these two turn the root too).
                        Replace it with yours.
  import/NAME_map.json  the importer's map for it ("root_motion": the motions keep their root travel)
  make_mod.py           builds groups/NAME from the player's own game files: Dormin's form extracted as the template,
                        the model imported over it
  README.md             what each file is, how the gaits and the seat are found, credits
  .gitignore            groups/ (built from the player's own game files, never shared)

Nothing of the game's is written: the template and the group are made by make_mod.py on the modder's machine.
Exit: 0 made / 2 refused.
"""
import argparse
import json
import math
import os
import re
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import new_colossus as NC  # noqa: E402  (Mesh, box, quat_axis, images, fill)

FPS = 30
# Dormin's first 30 node names, in his skeleton's order (the import's template). The import keeps the template's node
# order, and the game's horse tables name Agro's nodes by number (her option nodes' parents, her collision groups, the
# rider's and her feet's points), so joint k of this rig becomes Dormin's node k and sits where Agro's node k is on her
# body. The names are only labels.
DORMIN_NODES = ["Bone_KOSI", "Bone_MOMO_L", "Bone_SUNE_L", "Bone_TOE_L", "Bone_TUMASAKI_L", "Bone_MOMO_R",
                "Bone_SUNE_R", "Bone_TOE_R", "Bone_TUMASAKI_R", "Bone_HARA", "Bone_MUNE", "Bone_KUBI", "Bone_KAO",
                "Bone_KATA_L", "Bone_JOWA_L", "Bone_UDE_L", "Bone_HAND_A_L", "Bone_HAND_B_L", "Bone_KOYUBI_A_L",
                "Bone_KOYUBI_B_L", "Bone_KUSURIYUBI_A_L", "Bone_KUSURIYUBI_B_L", "Bone_YUBI_A_L", "Bone_YUBI_B_L",
                "Bone_SASIYUBI_A_L", "Bone_SASIYUBI_B_L", "Bone_OYAYUBI_A_L", "Bone_OYAYUBI_B_L", "Bone_MABUTA_L",
                "Bone_EYE_L"]
# (glTF joint, parent, rest position (game units: +Z ahead, +Y up, the ground at 0)), in Agro's node order: the body
# root and chest, the front legs (shoulder, upper arm, thigh, shin, hoof), the stirrups, the hind legs (hip, upper,
# thigh, shin), the neck, the hind hooves, the tail, the head, the ears.
FRONT_Z, HIND_Z, LEG_X = 0.6, -0.6, 0.25
JOINTS = [
    ("hips", None, (0.0, 1.35, -0.6)),
    ("chest", "hips", (0.0, 1.40, 0.6)),
    ("front_shoulder_L", "chest", (0.2, 1.30, FRONT_Z)), ("front_shoulder_R", "chest", (-0.2, 1.30, FRONT_Z)),
    ("front_upper_L", "front_shoulder_L", (LEG_X, 1.15, FRONT_Z)),
    ("front_upper_R", "front_shoulder_R", (-LEG_X, 1.15, FRONT_Z)),
    ("front_thigh_L", "front_upper_L", (LEG_X, 0.80, FRONT_Z)),
    ("front_shin_L", "front_thigh_L", (LEG_X, 0.45, FRONT_Z)),
    ("front_thigh_R", "front_upper_R", (-LEG_X, 0.80, FRONT_Z)),
    ("front_shin_R", "front_thigh_R", (-LEG_X, 0.45, FRONT_Z)),
    ("front_hoof_L", "front_shin_L", (LEG_X, 0.08, FRONT_Z)),
    ("front_hoof_R", "front_shin_R", (-LEG_X, 0.08, FRONT_Z)),
    ("stirrup_L", "hips", (0.32, 0.90, -0.1)), ("stirrup_R", "hips", (-0.32, 0.90, -0.1)),
    ("hind_hip_L", "hips", (0.2, 1.30, HIND_Z)), ("hind_upper_L", "hind_hip_L", (LEG_X, 1.15, HIND_Z)),
    ("hind_thigh_L", "hind_upper_L", (LEG_X, 0.80, HIND_Z)), ("hind_shin_L", "hind_thigh_L", (LEG_X, 0.45, HIND_Z)),
    ("hind_hip_R", "hips", (-0.2, 1.30, HIND_Z)), ("hind_upper_R", "hind_hip_R", (-LEG_X, 1.15, HIND_Z)),
    ("hind_thigh_R", "hind_upper_R", (-LEG_X, 0.80, HIND_Z)),
    ("hind_shin_R", "hind_thigh_R", (-LEG_X, 0.45, HIND_Z)),
    ("neck", "chest", (0.0, 1.60, 0.85)), ("neck_top", "neck", (0.0, 1.85, 1.0)),
    ("hind_hoof_L", "hind_shin_L", (LEG_X, 0.08, HIND_Z)), ("hind_hoof_R", "hind_shin_R", (-LEG_X, 0.08, HIND_Z)),
    ("tail", "hips", (0.0, 1.45, -0.95)),
    ("head", "neck_top", (0.0, 2.00, 1.15)),
    ("ear_L", "head", (0.08, 2.15, 1.15)), ("ear_R", "head", (-0.08, 2.15, 1.15)),
    # The rider's seat: the middle of the back, on the top of the torso; a node of Dormin's past Agro's 30.
    ("seat", "hips", (0.0, 1.62, -0.1)),
]
SEAT_NODE = "Bone_OP_g"
TORSO = ((-0.3, 0.3), (1.1, 1.6), (-0.9, 0.9))
# The skeleton's option nodes in Agro's order (the horse's code reads them by number): the rider's point, her four
# hooves, the head's look point, the girl's seat, the gaze, the direction, the camera base (joint None: the root).
OPTION_NODES = [("OptBone_boy", None, (0.0, 1.62, -0.1)), ("OptBone_IKFootFL", "front_hoof_L", None),
                ("OptBone_IKFootFR", "front_hoof_R", None), ("OptBone_IKFootBL", "hind_hoof_L", None),
                ("OptBone_IKFootBR", "hind_hoof_R", None), ("OptBone_Look", "head", (0.0, 2.0, 1.45)),
                ("OptBone_girl", "hips", (0.0, 1.62, -0.5)), ("OptBone_gaze00", "head", None),
                ("OptBone_direction", None, None), ("OptBone_cam_base", None, None)]
# The collision's attribute word: Agro's flank in her collision file (group 103, col/horse_ride_colli.clb): SLIP,
# ACTION 8 ACT_HORSE_L (the class 0x20000000 of bits 26-30 the player's standing-mount rows test), ETC 13
# ETC_HORSE_REACTION_WALL, CAM_OPT 1 RAY_THROUGH.
HORSE_BODY_ATTRIBUTE = "0x00000406A0000002"

# Each gait: (cycle seconds, travel forward over a cycle in game units, leg swing degrees, leg phase offsets
# (hind L, front L, hind R, front R), body bob, loops). The travel per second: walk 0.5, canter 2.4, gallop 6.9 (Agro's
# walk and gallop over the ground: 0.48 and 6.9 a second).
GAITS = {
    "idle": (2.0, 0.0, 0.0, (0, 0, 0, 0), 0.01, True),
    "walk": (1.2, 0.6, 20.0, (0.0, 0.25, 0.5, 0.75), 0.02, True),
    "canter": (0.8, 1.92, 28.0, (0.0, 0.3, 0.3, 0.6), 0.06, True),
    "gallop": (0.6, 4.14, 38.0, (0.0, 0.5, 0.1, 0.6), 0.10, True),
    "stop": (0.6, 0.3, 20.0, (0.0, 0.5, 0.1, 0.6), 0.04, False),
    "turn_l": (1.0, 0.15, 12.0, (0.0, 0.25, 0.5, 0.75), 0.01, True),
    "turn_r": (1.0, 0.15, 12.0, (0.0, 0.25, 0.5, 0.75), 0.01, True),
}

# The turns' root turn over a cycle, degrees (a left turn about +Y).
TURN_DEG = 90.0


def build_joints():
    names, parent, rest, target = [], {}, {}, {}
    for k, (n, p, pos) in enumerate(JOINTS):
        names.append(n)
        parent[n], rest[n] = p, np.array(pos, float)
        target[n] = DORMIN_NODES[k] if k < len(DORMIN_NODES) else SEAT_NODE
    return names, parent, rest, target


def build_mesh():
    mesh = NC.Mesh()

    def rigid(j):
        return lambda p: [(j, 1.0)]

    def torso_skin(p):
        return [("hips" if p[2] < 0.0 else "chest", 1.0)]
    (tx, ty, tz) = TORSO
    NC.box(mesh, "coat", (tx[0], ty[0], tz[0]), (tx[1], ty[1], tz[1]), torso_skin, nz=6, ny=2)
    w = 0.09
    for kind, z in (("front", FRONT_Z), ("hind", HIND_Z)):
        for side, sx in (("L", 1.0), ("R", -1.0)):
            cx = sx * LEG_X
            for nm, (y0, y1) in (("upper", (0.80, ty[0] + 0.1)), ("thigh", (0.45, 0.80)), ("shin", (0.08, 0.45)),
                                 ("hoof", (0.0, 0.08))):
                NC.box(mesh, "mane" if nm == "hoof" else "coat", (cx - w, y0, z - w), (cx + w, y1, z + w),
                       rigid("%s_%s_%s" % (kind, nm, side)), ny=1 if nm == "hoof" else 2)
    NC.box(mesh, "coat", (-0.15, 1.35, 0.7), (0.15, 1.85, 1.05), rigid("neck"), nz=2, ny=2)
    NC.box(mesh, "mane", (-0.14, 1.85, 0.95), (0.14, 2.1, 1.45), rigid("head"), nz=2)
    NC.box(mesh, "mane", (0.04, 2.1, 1.1), (0.1, 2.25, 1.2), rigid("ear_L"))
    NC.box(mesh, "mane", (-0.1, 2.1, 1.1), (-0.04, 2.25, 1.2), rigid("ear_R"))
    NC.box(mesh, "mane", (-0.06, 1.2, -1.25), (0.06, 1.5, -0.9), rigid("tail"))
    NC.box(mesh, "mane", (-0.22, 1.6, -0.35), (0.22, 1.66, 0.15), rigid("seat"))  # the saddle pad
    return mesh


def gait_keys(names, rest, name):
    """One gait: (times, {joint: rotations}, hips translations). The hips carry the root travel: forward over the
    cycle by its travel (a loop's last pose is its first plus the travel, as the game's own walks), bobbing twice a
    cycle; the stop eases its travel out."""
    dur, travel, swing, offs, bob, loop = GAITS[name]
    nf = int(round(dur * FPS))
    order = {"hind_L": 0, "front_L": 1, "hind_R": 2, "front_R": 3}
    rots, trans = {j: [] for j in names}, []
    ident = [0.0, 0.0, 0.0, 1.0]
    for f in range(nf + 1):
        u = f / nf
        ph = 2 * math.pi * u
        amp = swing * (1.0 - u if name == "stop" else 1.0)
        for j in names:
            q = ident
            parts = j.split("_")
            if len(parts) == 3 and parts[0] in ("front", "hind") and parts[1] in ("upper", "thigh"):
                s = math.sin(ph + 2 * math.pi * offs[order[parts[0] + "_" + parts[2]]])
                q = NC.quat_axis((1, 0, 0), amp * s) if parts[1] == "upper" else \
                    NC.quat_axis((1, 0, 0), -0.6 * amp * max(0.0, s))
            elif j == "tail":
                q = NC.quat_axis((0, 1, 0), 10.0 * math.sin(ph))
            elif j == "head":
                turn = 15.0 if name == "turn_l" else -15.0 if name == "turn_r" else 0.0
                q = NC.quat_axis((0, 1, 0), turn + 4.0 * math.sin(ph))
            elif j == "hips" and name in ("turn_l", "turn_r"):
                # The root turns over the cycle: the import writes it as the root direction track the game turns
                # the object by (Agro's quick turn: 90 degrees in 20 poses).
                q = NC.quat_axis((0, 1, 0), (TURN_DEG if name == "turn_l" else -TURN_DEG) * u)
            elif j == "chest" and name == "idle":
                q = NC.quat_axis((1, 0, 0), 2.0 * math.sin(ph))
            rots[j].append(q)
        z = travel * (1 - (1 - u) ** 2 if name == "stop" else u)
        y = bob * math.sin(2 * ph)
        trans.append([float(rest["hips"][0]), float(rest["hips"][1] + y), float(rest["hips"][2] + z)])
    return [f / FPS for f in range(nf + 1)], rots, trans, loop


def images():
    from PIL import Image
    import io
    rng = np.random.default_rng(11)
    g = rng.normal(0, 10, (64, 64))
    out = {"coat": np.stack([150 + g, 112 + g * 0.8, 74 + g * 0.6], axis=2),
           "mane": np.stack([52 + g * 0.5, 40 + g * 0.4, 34 + g * 0.4], axis=2)}
    res = {}
    for k, a in out.items():
        b = io.BytesIO()
        Image.fromarray(a.clip(0, 255).astype(np.uint8)).save(b, "PNG")
        res[k] = b.getvalue()
    return res


MATERIALS = [("coat", "coat", {"aom_surface": "armor", "aom_climb": False, "aom_attribute": HORSE_BODY_ATTRIBUTE}),
             ("mane", "mane", {"aom_surface": "armor", "aom_climb": False, "aom_attribute": HORSE_BODY_ATTRIBUTE})]


def write_model(path, model_name):
    names, parent, rest, target = build_joints()
    mesh = build_mesh()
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
    imgs, texs = [], []
    for key in ("coat", "mane"):
        imgs.append(dict(name=key, mimeType="image/png", bufferView=view(imgs_data[key])))
        texs.append(dict(sampler=0, source=len(imgs) - 1))
    mats, prims = [], []
    for k, (name, image, extras) in enumerate(MATERIALS):
        corners = [c for tr in mesh.tris[name] for c in tr]
        pa = np.array([c[0] for c in corners], "<f4")
        ta = np.array([c[1] for c in corners], "<f4")
        ja = np.zeros((len(corners), 4), "<u2")
        wa = np.zeros((len(corners), 4), "<f4")
        for i, c in enumerate(corners):
            for s, (jn, w) in enumerate(c[2][:4]):
                ja[i, s], wa[i, s] = jidx[jn], w
        mats.append(dict(name=name, extras=extras, pbrMetallicRoughness=dict(
            baseColorTexture=dict(index=k), metallicFactor=0.0, roughnessFactor=0.9)))
        prims.append(dict(attributes=dict(
            POSITION=accessor(pa, 5126, "VEC3", 34962, True), TEXCOORD_0=accessor(ta, 5126, "VEC2", 34962),
            JOINTS_0=accessor(ja, 5123, "VEC4", 34962), WEIGHTS_0=accessor(wa, 5126, "VEC4", 34962)),
            material=len(mats) - 1))
    animations = []
    for name in GAITS:
        times, rots, trans, loop = gait_keys(names, rest, name)
        tacc = accessor(np.array(times, "<f4")[:, None], 5126, "SCALAR", minmax=True)
        samplers, channels = [], []
        for j in names:
            samplers.append(dict(input=tacc, output=accessor(np.array(rots[j], "<f4"), 5126, "VEC4"),
                                 interpolation="LINEAR"))
            channels.append(dict(sampler=len(samplers) - 1, target=dict(node=jidx[j], path="rotation")))
        samplers.append(dict(input=tacc, output=accessor(np.array(trans, "<f4"), 5126, "VEC3"),
                             interpolation="LINEAR"))
        channels.append(dict(sampler=len(samplers) - 1, target=dict(node=jidx["hips"], path="translation")))
        animations.append(dict(name=name, samplers=samplers, channels=channels, extras={"aom_loop": loop}))
    j = dict(asset=dict(version="2.0", generator="tools/new_mount.py (placeholder model)"),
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


def map_json(mid, token, names, target):
    return {
        "about": "%s's model onto Dormin's giant form (DORMIN_P, group 136 of the player's own game files), renamed "
                 "%s, as a mount: agro.mount reads its skeleton, model and motions. make_mod.py runs "
                 "tools/import_gltf.py with it." % (mid, token),
        "files": {"skb": "skel/dormin_A.skb", "nmo": "nmo/dormin_A.nmo", "clb": "col/dormin_A_coli.clb",
                  "anim": "anim/dormin_A_{name}.anb"},
        "rename": {"DORMIN": token},
        "scale": 1.0,
        "fps": FPS,
        "root_motion": True,
        "surface": 2,
        "surfaces": {"armor": 2},
        "default_surface": "armor",
        "clear_flags": {"2": "0x01000000"},
        "textures": [
            {"image": "coat", "index": 2, "size": 64, "name": mid + "_coat"},
            {"image": "mane", "size": 64, "name": mid + "_mane"},
        ],
        "feet": ["front_hoof_L", "front_hoof_R", "hind_hoof_L", "hind_hoof_R"],
        "option_nodes": [dict({"name": n, "joint": j}, **({"at": list(at)} if at else {}))
                         for n, j, at in OPTION_NODES],
        "joints": {n: target[n] for n in names},
        "motions": {"stand": "idle", "walk": "walk", "back": "walk", "turn_l": "turn_l", "turn_r": "turn_r"},
        "motion_options": {g: {"loop": GAITS[g][5]} for g in GAITS},
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("name", help="the mod's id: lowercase letters, digits and _, 3 to 24 characters")
    ap.add_argument("--out", default=".", help="the folder the mod's folder is made in (default: here)")
    ap.add_argument("--title", help='the name players see (default: from the id, "box_mount" -> "Box Mount")')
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
    os.makedirs(os.path.join(dest, "import"), exist_ok=True)
    names, target, ntris = write_model(os.path.join(dest, "import", mid + ".glb"), mid)
    with open(os.path.join(dest, "import", mid + "_map.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(map_json(mid, token, names, target), f, indent=1)
        f.write("\n")
    values = {"ID": mid, "TITLE": title, "OBJECT": token + "_P", "SEAT": SEAT_NODE}
    for out in ("mod.json", "main.lua", "settings.lua", "make_mod.py", "README.md", ".gitignore"):
        with open(os.path.join(HERE, "new_mount_files", out.lstrip(".")), encoding="utf-8") as f:
            text = NC.fill(f.read(), values)
        with open(os.path.join(dest, out), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    print("made %s: %s (object %s), placeholder model %d triangles, %d joints, %d motions" % (
        dest, title, token + "_P", ntris, len(names), len(GAITS)))
    print("next: python %s   (builds groups/%s from your own game files)" % (os.path.join(dest, "make_mod.py"), mid))
    return 0


if __name__ == "__main__":
    sys.exit(main())

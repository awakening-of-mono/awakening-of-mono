#!/usr/bin/env python3
"""Add named test animations to a skinned .glb, for testing tools/import_gltf.py's motion table on a model with many
motions.

    python tools/add_gltf_test_motions.py IN.glb SPEC.json OUT.glb

SPEC.json:
    "node"    the glTF joint each new animation turns (a joint whose children move with it, e.g. the neck)
    "axis"    [x, y, z] in that joint's local frame
    "motions" [{"name": the new animation's name, "base": an animation of IN.glb, "degrees": the turn, "extras": {...}}]
A new animation is a copy of its base with the joint's rotation keys turned by `degrees` about `axis` (each key
q -> q * turn, so the turn is in the joint's own frame and the base's seams stay); a base that does not key the joint
gets one constant key. `extras` become the animation's glTF extras (aom_loop, aom_ik, ...). Exit: 0 ok / 2 failed.
"""
import copy
import json
import math
import struct
import sys

import numpy as np


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    raw = open(sys.argv[1], "rb").read()
    spec = json.load(open(sys.argv[2], encoding="utf-8"))
    if raw[:4] != b"glTF":
        print("not a .glb")
        return 2
    jl = struct.unpack_from("<I", raw, 12)[0]
    j = json.loads(raw[20:20 + jl])
    o = 20 + jl
    bl = struct.unpack_from("<I", raw, o)[0]
    binb = bytearray(raw[o + 8:o + 8 + bl])
    names = {n.get("name"): i for i, n in enumerate(j["nodes"])}
    node = names.get(spec["node"])
    if node is None:
        print("no joint %s" % spec["node"])
        return 2
    ax = np.asarray(spec["axis"], float)
    ax /= np.linalg.norm(ax)
    anims = {a["name"]: a for a in j["animations"]}

    def acc_data(i):
        a = j["accessors"][i]
        bv = j["bufferViews"][a["bufferView"]]
        n = {"SCALAR": 1, "VEC4": 4}[a["type"]]
        off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(bytes(binb[off:off + 4 * n * a["count"]]), "<f4").reshape(a["count"], n)

    def add_acc(arr, typ):
        while len(binb) % 4:
            binb.append(0)
        off = len(binb)
        binb.extend(np.asarray(arr, "<f4").tobytes())
        j["bufferViews"].append(dict(buffer=0, byteOffset=off, byteLength=len(binb) - off))
        a = dict(bufferView=len(j["bufferViews"]) - 1, componentType=5126, count=len(arr), type=typ)
        if typ == "SCALAR":
            a["min"], a["max"] = [float(np.min(arr))], [float(np.max(arr))]
        j["accessors"].append(a)
        return len(j["accessors"]) - 1
    for m in spec["motions"]:
        if m["name"] in anims or any(a["name"] == m["name"] for a in j["animations"]):
            print("animation %s already exists" % m["name"])
            return 2
        base = anims.get(m["base"])
        if base is None:
            print("no base animation %s" % m["base"])
            return 2
        h = math.radians(float(m["degrees"])) / 2
        turn = tuple(ax * math.sin(h)) + (math.cos(h),)
        a = copy.deepcopy(base)
        a["name"] = m["name"]
        if m.get("extras"):
            a["extras"] = m["extras"]
        ch = [c for c in a["channels"] if c["target"]["node"] == node and c["target"]["path"] == "rotation"]
        if ch:
            s = a["samplers"][ch[0]["sampler"]]
            q = acc_data(s["output"])
            out = [qmul(tuple(k), turn) for k in q]
            a["samplers"].append(dict(input=s["input"], output=add_acc(out, "VEC4"),
                                      interpolation=s.get("interpolation", "LINEAR")))
            ch[0]["sampler"] = len(a["samplers"]) - 1
        else:
            r = j["nodes"][node].get("rotation", [0, 0, 0, 1])
            t_end = max(float(acc_data(s["input"]).max()) for s in a["samplers"])
            q = qmul(tuple(r), turn)
            a["samplers"].append(dict(input=add_acc([0.0, t_end], "SCALAR"), output=add_acc([q, q], "VEC4"),
                                      interpolation="LINEAR"))
            a["channels"].append(dict(sampler=len(a["samplers"]) - 1, target=dict(node=node, path="rotation")))
        j["animations"].append(a)
    while len(binb) % 4:
        binb.append(0)
    j["buffers"][0]["byteLength"] = len(binb)
    js = json.dumps(j, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    out = (struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(binb)) + struct.pack("<I", len(js)) +
           b"JSON" + js + struct.pack("<I", len(binb)) + b"BIN\0" + bytes(binb))
    with open(sys.argv[3], "wb") as f:
        f.write(out)
    print("%s: %d animations (%d added)" % (sys.argv[3], len(j["animations"]), len(spec["motions"])))
    return 0


if __name__ == "__main__":
    sys.exit(main())

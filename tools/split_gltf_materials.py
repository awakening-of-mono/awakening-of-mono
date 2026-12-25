#!/usr/bin/env python3
"""Split a skinned .glb's mesh into several materials by joint, each with a texture of its own, for testing
tools/import_gltf.py on a model with more than one texture.

    python tools/split_gltf_materials.py IN.glb SPEC.json OUT.glb

SPEC.json:
    "keep"   {"material": name, "extras": {...}}: the triangles no part takes keep the first material's texture
             under this name and these extras
    "parts"  [{"material": name, "joints": [glTF joint names], "extras": {...},
               "texture": {"pattern": "checker" | "stripes" | "dots", "size": edge, "colours": [[r, g, b], [r, g, b]]}}]
A triangle goes to the first part naming the joint that weighs most on its three corners (summed). Each part's
texture is a procedural PNG made here (no outside art), embedded. The mesh's attributes are shared; each material
gets its own primitive with its own indices. Exit: 0 ok / 2 failed.
"""
import json
import struct
import sys
import zlib

import numpy as np


def png(n, rows):
    raw = b"".join(b"\0" + bytes(r) for r in rows)

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def pattern(t):
    n = int(t.get("size", 64))
    a, b = (tuple(c) for c in t.get("colours", [[200, 60, 40], [40, 40, 40]]))
    k = max(1, n // 8)
    rows = []
    for y in range(n):
        r = []
        for x in range(n):
            if t["pattern"] == "checker":
                on = (x // k + y // k) % 2 == 0
            elif t["pattern"] == "stripes":
                on = (y // k) % 2 == 0
            else:
                on = ((x % (2 * k)) - k) ** 2 + ((y % (2 * k)) - k) ** 2 < (k * 0.6) ** 2
            r += a if on else b
        rows.append(r)
    return png(n, rows)


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    raw = open(sys.argv[1], "rb").read()
    spec = json.load(open(sys.argv[2], encoding="utf-8"))
    if raw[:4] != b"glTF":
        raise SystemExit("not a .glb")
    jl = struct.unpack_from("<I", raw, 12)[0]
    j = json.loads(raw[20:20 + jl])
    o = 20 + jl
    binl = struct.unpack_from("<I", raw, o)[0]
    blob = bytearray(raw[o + 8:o + 8 + binl])

    def acc(i):
        a = j["accessors"][i]
        bv = j["bufferViews"][a["bufferView"]]
        n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[a["type"]]
        dt = np.dtype({5126: "<f4", 5125: "<u4", 5123: "<u2", 5121: "u1"}[a["componentType"]])
        st = bv.get("byteStride") or n * dt.itemsize
        base = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.stack([np.frombuffer(blob, dt, n, base + k * st) for k in range(a["count"])])

    def add_view(data, target=None):
        while len(blob) % 4:
            blob.append(0)
        v = dict(buffer=0, byteOffset=len(blob), byteLength=len(data))
        if target:
            v["target"] = target
        blob.extend(data)
        j["bufferViews"].append(v)
        return len(j["bufferViews"]) - 1

    skinned = [n for n in j["nodes"] if "mesh" in n and "skin" in n]
    if not skinned:
        raise SystemExit("no skinned mesh")
    mesh = j["meshes"][skinned[0]["mesh"]]
    if len(mesh["primitives"]) != 1:
        raise SystemExit("the mesh has %d primitives; one expected" % len(mesh["primitives"]))
    prim = mesh["primitives"][0]
    joints = j["skins"][skinned[0]["skin"]]["joints"]
    jname = [j["nodes"][n].get("name") for n in joints]
    jj, ww = acc(prim["attributes"]["JOINTS_0"]), acc(prim["attributes"]["WEIGHTS_0"])
    cnt = j["accessors"][prim["attributes"]["POSITION"]]["count"]
    idx = acc(prim["indices"]).ravel() if "indices" in prim else np.arange(cnt)
    parts = spec["parts"]
    tris = [[] for _ in range(len(parts) + 1)]
    for t in range(0, len(idx) - 2, 3):
        w = {}
        for v in idx[t:t + 3]:
            for a, b in zip(jj[v], ww[v]):
                if b > 0:
                    w[jname[int(a)]] = w.get(jname[int(a)], 0.0) + float(b)
        top = max(w.items(), key=lambda kv: kv[1])[0]
        k = next((i for i, p in enumerate(parts) if top in p["joints"]), len(parts))
        tris[k].append(idx[t:t + 3])
    old = j["materials"][prim.get("material", 0)]
    mats, prims = [], []
    for k, ts in enumerate(tris):
        if not ts:
            continue
        if k == len(parts):
            m = json.loads(json.dumps(old))
            m["name"], m["extras"] = spec["keep"]["material"], spec["keep"].get("extras", {})
        else:
            p = parts[k]
            iv = add_view(pattern(p["texture"]))
            j["images"].append(dict(name=p["material"], mimeType="image/png", bufferView=iv))
            j["textures"].append(dict(sampler=0, source=len(j["images"]) - 1))
            m = dict(name=p["material"], extras=p.get("extras", {}), pbrMetallicRoughness=dict(
                baseColorTexture=dict(index=len(j["textures"]) - 1), metallicFactor=0, roughnessFactor=0.6))
        mats.append(m)
        data = np.asarray(ts, dtype="<u2").ravel().tobytes()
        j["accessors"].append(dict(bufferView=add_view(data, 34963), componentType=5123, count=len(ts) * 3,
                                   type="SCALAR"))
        q = dict(prim)
        q["indices"] = len(j["accessors"]) - 1
        q["material"] = len(mats) - 1
        prims.append(q)
        print("material %s: %d triangles" % (m["name"], len(ts)))
    j["materials"] = mats
    mesh["primitives"] = prims
    while len(blob) % 4:
        blob.append(0)
    j["buffers"][0]["byteLength"] = len(blob)
    js = json.dumps(j, separators=(",", ":")).encode()
    js += b" " * ((-len(js)) % 4)
    out = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(blob))
    out += struct.pack("<I4s", len(js), b"JSON") + js + struct.pack("<I4s", len(blob), b"BIN\0") + bytes(blob)
    open(sys.argv[3], "wb").write(out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

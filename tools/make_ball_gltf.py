#!/usr/bin/env python3
"""Write a striped beach ball as a .glb for tools/import_gltf.py --arena (no game or third-party assets).

    python tools/make_ball_gltf.py OUT.glb [--segments 24] [--rings 12] [--gores 6] [--colours red,yellow,...]
                                   [--size 128] [--gloss]

A sphere of radius 1 centred on the origin (the importer's object origin), so the mod's ball (the Lua `ball` table)
scales it by its own radius and turns it about its centre. `--segments` around,
`--rings` from pole to pole; the texture is `--gores` coloured gores running pole to pole (the colours in turn, 6 by
default: red, white, blue, yellow, white, green), a white cap round each pole with a thin dark ring, made here as a
PNG and embedded. One material, `ball` (the importer's stone kind: the ball's collision is switched off in the game,
so the kind only names it), with the extra aom_baked_light false: the arena import bakes no light into its vertex
colours, which would turn with the ball as it rolls; only the texture's stripes turn. --gloss makes it shiny plastic:
the material's extra aom_gloss true (roughness 0.15), so the import gives it the sword's shine over its gores and lit
strips the game lights (tools/import_gltf.py GLOSS_WORDS). Exit: 0 written / 2 refused.
"""
import argparse
import json
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from make_arena_gltf import png  # noqa: E402  (an RGB PNG from rows of bytes)

COLOURS = {
    "red": (214, 40, 40), "white": (244, 244, 238), "blue": (36, 96, 206), "yellow": (250, 206, 40),
    "green": (46, 166, 80), "orange": (240, 128, 30), "pink": (236, 110, 170), "purple": (130, 70, 190),
}
DEFAULT = "red,white,blue,yellow,white,green"
CAP = 0.09   # each pole's white cap, as a share of the texture's height (pole to pole)
RING = 0.02  # the thin ring at the cap's edge


def texture(size, gores):
    """size x size/2 texels: u round the ball (gores), v from the top pole (0) to the bottom one (1)."""
    w, h = size, max(8, size // 2)
    rows = []
    for y in range(h):
        v = (y + 0.5) / h
        row = []
        for x in range(w):
            u = (x + 0.5) / w
            edge = min(v, 1.0 - v)
            if edge < CAP:
                c = COLOURS["white"]
            elif edge < CAP + RING:
                c = (40, 40, 48)
            else:
                g = int(u * len(gores)) % len(gores)
                c = gores[g]
                # a faint seam between gores
                f = (u * len(gores)) % 1.0
                if f < 0.02 or f > 0.98:
                    c = tuple(int(k * 0.8) for k in c)
            row += list(c)
        rows.append(row)
    return png(w, h, rows)


def sphere(segments, rings):
    """Positions, normals, uvs and indices of a unit UV sphere, +Y up; the seam's column doubled for its uv."""
    P, N, T, I = [], [], [], []
    for j in range(rings + 1):
        v = j / rings
        th = math.pi * v
        for i in range(segments + 1):
            u = i / segments
            ph = 2 * math.pi * u
            p = (math.sin(th) * math.cos(ph), math.cos(th), math.sin(th) * math.sin(ph))
            P.append(p)
            N.append(p)
            T.append((u, v))
    row = segments + 1
    for j in range(rings):
        for i in range(segments):
            a = j * row + i
            b, c, d = a + 1, a + row, a + row + 1
            # wound counter-clockwise seen from outside (glTF front faces)
            if j > 0:
                I += [a, b, c]
            if j < rings - 1:
                I += [b, d, c]
    return P, N, T, I


def write(path, segments, rings, gores, size, gloss=False):
    P, N, T, I = sphere(segments, rings)
    blob = bytearray()
    views, accs = [], []

    def view(data, tgt=None):
        while len(blob) % 4:
            blob.append(0)
        vw = dict(buffer=0, byteOffset=len(blob), byteLength=len(data))
        if tgt:
            vw["target"] = tgt
        blob.extend(data)
        views.append(vw)
        return len(views) - 1

    def accessor(rows, fmt, ctype, typ, tgt=None, minmax=False):
        data = b"".join(struct.pack(fmt, *r) if isinstance(r, tuple) else struct.pack(fmt, r) for r in rows)
        a = dict(bufferView=view(data, tgt), componentType=ctype, count=len(rows), type=typ)
        if minmax:
            a["min"] = [min(r[k] for r in rows) for k in range(len(rows[0]))]
            a["max"] = [max(r[k] for r in rows) for k in range(len(rows[0]))]
        accs.append(a)
        return len(accs) - 1
    pos = accessor(P, "<3f", 5126, "VEC3", 34962, True)
    nor = accessor(N, "<3f", 5126, "VEC3", 34962)
    uv = accessor(T, "<2f", 5126, "VEC2", 34962)
    idx = accessor(I, "<H", 5123, "SCALAR", 34963)
    img = view(texture(size, gores))
    j = dict(asset=dict(version="2.0", generator="tools/make_ball_gltf.py"), scene=0,
             scenes=[dict(name="beach_ball", nodes=[0])], nodes=[dict(name="beach_ball", mesh=0)],
             meshes=[dict(name="beach_ball", primitives=[dict(
                 attributes=dict(POSITION=pos, NORMAL=nor, TEXCOORD_0=uv), indices=idx, material=0)])],
             materials=[dict(name="ball", extras=dict({"aom_surface": "stone", "aom_baked_light": False},
                                                      **({"aom_gloss": True} if gloss else {})),
                             pbrMetallicRoughness=dict(baseColorTexture=dict(index=0), metallicFactor=0.0,
                                                       roughnessFactor=0.15 if gloss else 0.6))],
             images=[dict(name="beach_ball", mimeType="image/png", bufferView=img)],
             textures=[dict(sampler=0, source=0)],
             samplers=[dict(magFilter=9729, minFilter=9987, wrapS=10497, wrapT=33071)],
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
    return len(I) // 3, len(P)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", help="the .glb to write")
    ap.add_argument("--segments", type=int, default=24, help="faces round the ball, 6 to 64 (default 24)")
    ap.add_argument("--rings", type=int, default=12, help="bands from pole to pole, 3 to 32 (default 12)")
    ap.add_argument("--gores", type=int, default=6, help="coloured gores, 2 to 16 (default 6)")
    ap.add_argument("--colours", default=DEFAULT, help="the gores' colours in turn, from %s (default %s)" % (
        ", ".join(COLOURS), DEFAULT))
    ap.add_argument("--size", type=int, default=128, help="the texture's width in texels, 32 to 256 (default 128)")
    ap.add_argument("--gloss", action="store_true", help="shiny plastic: the material's aom_gloss (the sword's shine)")
    a = ap.parse_args()
    names = [c.strip() for c in a.colours.split(",") if c.strip()]
    bad = [c for c in names if c not in COLOURS]
    if bad or not names:
        ap.error("unknown colours %s; take them from %s" % (", ".join(bad), ", ".join(COLOURS)))
    if not (6 <= a.segments <= 64 and 3 <= a.rings <= 32 and 2 <= a.gores <= 16 and 32 <= a.size <= 256):
        ap.error("segments 6..64, rings 3..32, gores 2..16, size 32..256")
    if (a.segments + 1) * (a.rings + 1) > 65535:
        ap.error("too many vertices")
    gores = [COLOURS[names[k % len(names)]] for k in range(a.gores)]
    ntri, nvert = write(a.out, a.segments, a.rings, gores, a.size, a.gloss)
    print("wrote %s (%d triangles, %d vertices, radius 1, %d gores%s)" % (a.out, ntri, nvert, a.gores,
                                                                        ", gloss" if a.gloss else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())

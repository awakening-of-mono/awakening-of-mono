#!/usr/bin/env python3
"""Write a procedural test arena as a .glb (no game or third-party assets): a stepped stone platform with a
climbable wall, for tools/import_gltf.py --arena.

    python tools/make_arena_gltf.py OUT.glb [--tiers 4] [--base 80] [--rise 1.8] [--step 8] [--wall 8]
    python tools/make_arena_gltf.py OUT.glb --chip X,Z [--floor Y] [--pit 6]     a map chip's ground (build_chip)
    python tools/make_arena_gltf.py OUT.glb --set W,D [--plinth 60,1.5] [--cell 10]
                                                                                  an arena set for terrain.place (build_set)
    python tools/make_arena_gltf.py OUT.glb --water square|disc|outline [--outline JSON] [--repeats 4] [--grid 1] [--style plain|ripple|cycle|lake|pelagia|avion]
                                                                                  a water surface (build_water)

Glb units are game units (import with --scale 1). The platform: TIERS square tiers, the lowest BASE across, each
RISE high and STEP narrower on every side than the one below, so each tier's top edge is a ledge the player can
hang from and pull up onto (import_gltf.py flags it); a flat top in the middle; on the top's back edge a wall WALL
high whose front face is the climbable material `stone_climb_wall` (the GRIP bit), the rest `stone`. Every face is cut into cells of at most
CELL units, the texture repeating once a cell (a 16-bit ST holds +-8 repeats a triangle). The texture is a 128x128
procedural block pattern, PNG, embedded.
"""
import argparse
import json
import math
import random
import struct
import sys
import zlib

CELL = 4.0


def png(w, h, rows, alpha=False):
    """An RGB (RGBA with alpha) PNG from rows of bytes."""
    raw = b"".join(b"\0" + bytes(r) for r in rows)

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6 if alpha else 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def stone_texture(n=128, seed=7):
    """Offset rows of blocks with dark mortar and per-block tone, plus fine noise."""
    rnd = random.Random(seed)
    rows_n, cols_n = 4, 2
    bh, bw = n // rows_n, n // cols_n
    tone = {(r, c): rnd.uniform(0.8, 1.1) for r in range(rows_n) for c in range(cols_n + 1)}
    out = []
    for y in range(n):
        r = y // bh
        off = (bw // 2) * (r % 2)
        row = []
        for x in range(n):
            xs = (x + off) % n
            c = (x + off) // bw
            mortar = y % bh < 2 or xs % bw < 2
            k = 0.45 if mortar else tone[(r, c % cols_n)]
            k *= rnd.uniform(0.9, 1.1)
            row += [int(min(255, 150 * k)), int(min(255, 142 * k)), int(min(255, 125 * k))]
        out.append(row)
    return png(n, n, out)


class Mesh:
    def __init__(self):
        self.prims = {}  # material -> (positions, normals, uvs, indices)

    def quad(self, mat, o, u, v, normal):
        """A rectangle from corner o along u and v (u x v along the outward normal), cut into cells."""
        P, N, T, I = self.prims.setdefault(mat, ([], [], [], []))
        lu, lv = math.sqrt(sum(a * a for a in u)), math.sqrt(sum(a * a for a in v))
        nu, nv = max(1, math.ceil(lu / CELL - 1e-9)), max(1, math.ceil(lv / CELL - 1e-9))
        base = len(P)
        for j in range(nv + 1):
            for i in range(nu + 1):
                P.append([o[k] + u[k] * i / nu + v[k] * j / nv for k in range(3)])
                N.append(list(normal))
                T.append([i * lu / nu / CELL, j * lv / nv / CELL])
        for j in range(nv):
            for i in range(nu):
                a = base + j * (nu + 1) + i
                b, c, d = a + 1, a + nu + 1, a + nu + 2
                I += [a, b, d, a, d, c]

    def box_sides(self, mat, x0, x1, z0, z1, y0, y1, front_mat=None):
        """The four vertical faces of a box, outward; the -Z face takes front_mat when given."""
        h = y1 - y0
        self.quad(front_mat or mat, (x1, y0, z0), (x0 - x1, 0, 0), (0, h, 0), (0, 0, -1))  # -Z
        self.quad(mat, (x0, y0, z1), (x1 - x0, 0, 0), (0, h, 0), (0, 0, 1))  # +Z
        self.quad(mat, (x0, y0, z0), (0, 0, z1 - z0), (0, h, 0), (-1, 0, 0))  # -X
        self.quad(mat, (x1, y0, z1), (0, 0, z0 - z1), (0, h, 0), (1, 0, 0))  # +X

    def top(self, mat, x0, x1, z0, z1, y):
        self.quad(mat, (x0, y, z1), (x1 - x0, 0, 0), (0, 0, z0 - z1), (0, 1, 0))


def build(tiers, base, rise, step, wall):
    m = Mesh()
    for i in range(tiers):
        h = base / 2 - i * step
        y0, y1 = i * rise, (i + 1) * rise
        m.box_sides("stone", -h, h, -h, h, y0, y1)
        if i + 1 < tiers:  # the ring of this tier's top the next tier leaves free
            n = h - step
            m.top("stone", -h, h, n, h, y1)
            m.top("stone", -h, h, -h, -n, y1)
            m.top("stone", -h, -n, -n, n, y1)
            m.top("stone", n, h, -n, n, y1)
    top = base / 2 - (tiers - 1) * step
    yt = tiers * rise
    wx, wz0, wz1 = top * 0.6, top * 0.55, top * 0.8  # the wall on the top's +Z side, its climbable face to -Z
    m.top("stone", -top, top, -top, wz0, yt)
    m.top("stone", -top, top, wz1, top, yt)
    m.top("stone", -top, -wx, wz0, wz1, yt)
    m.top("stone", wx, top, wz0, wz1, yt)
    m.box_sides("stone", -wx, wx, wz0, wz1, yt, yt + wall, front_mat="stone_climb_wall")
    m.top("stone", -wx, wx, wz0, wz1, yt + wall)
    return m


def triangles(poly):
    """A polygon [(x, z), ...] of any shape as triangles (index triples) with x cross z positive: its ears cut off, the
    best shaped first."""
    def cross(a, b, c):
        return (poly[b][0] - poly[a][0]) * (poly[c][1] - poly[a][1]) - \
               (poly[c][0] - poly[a][0]) * (poly[b][1] - poly[a][1])

    left = list(range(len(poly)))
    if sum(poly[i - 1][0] * poly[i][1] - poly[i][0] * poly[i - 1][1] for i in left) < 0:
        left.reverse()
    out = []
    while len(left) > 3:
        best = None
        for k in range(len(left)):
            a, b, c = left[k - 1], left[k], left[(k + 1) % len(left)]
            area = cross(a, b, c)
            if area <= 0 or any(cross(a, b, p) >= 0 and cross(b, c, p) >= 0 and cross(c, a, p) >= 0
                                for p in left if p not in (a, b, c)):
                continue
            shape = area / max(math.dist(poly[u], poly[v]) for u, v in ((a, b), (b, c), (c, a))) ** 2
            if best is None or shape > best[0]:
                best = (shape, k, (a, b, c))
        if best is None:
            raise ValueError("the outline crosses itself")
        out.append(best[2])
        del left[best[1]]
    return out + [tuple(left)]


def build_water(shape, repeats, grid=1, outline=None):
    """A water surface for water.add's `surface`: one unit across (a square 1 x 1 cut into grid x grid cells, a disc 1
    across, 48 sides, or the polygon `outline`, [[X, Z], ...] in the game's frame, its box scaled to 1 x 1), centred on
    the origin at height 0, facing up, its texture repeating `repeats` times across. The body scales it to its own
    size. Material `water` (import_gltf.py's water mark: drawn in the water-surface layer, never collided)."""
    m = Mesh()
    P, N, T, I = m.prims.setdefault("water", ([], [], [], []))
    if shape == "square":
        for j in range(grid + 1):
            for i in range(grid + 1):
                x, z = -0.5 + i / grid, 0.5 - j / grid
                P.append([x, 0.0, z])
                N.append([0.0, 1.0, 0.0])
                T.append([(x + 0.5) * repeats, (0.5 - z) * repeats])
        for j in range(grid):
            for i in range(grid):
                a, b = j * (grid + 1) + i, j * (grid + 1) + i + 1
                c, d = a + grid + 1, b + grid + 1
                I += [a, b, d, a, d, c]
        return m
    if shape == "outline":
        xs, zs = [p[0] for p in outline], [p[1] for p in outline]
        poly = [((max(xs) + min(xs)) / 2 - x, z - (max(zs) + min(zs)) / 2) for x, z in outline]  # glTF x = -X
        poly = [(x / (max(xs) - min(xs)), z / (max(zs) - min(zs))) for x, z in poly]
        for x, z in poly:
            P.append([x, 0.0, z])
            N.append([0.0, 1.0, 0.0])
            T.append([(x + 0.5) * repeats, (0.5 - z) * repeats])
        middles = {}

        def middle(a, b):  # every triangle in four: a 16-bit ST holds +-8 repeats a triangle
            k = (min(a, b), max(a, b))
            if k not in middles:
                middles[k] = len(P)
                P.append([(u + v) / 2 for u, v in zip(P[a], P[b])])
                N.append([0.0, 1.0, 0.0])
                T.append([(u + v) / 2 for u, v in zip(T[a], T[b])])
            return middles[k]

        for a, b, c in triangles(poly):
            ab, bc, ca = middle(a, b), middle(b, c), middle(c, a)
            for p, q, r in ((a, ab, ca), (ab, b, bc), (ca, bc, c), (ab, bc, ca)):
                I += [p, r, q]
        return m
    n = 48
    P.append([0.0, 0.0, 0.0])
    N.append([0.0, 1.0, 0.0])
    T.append([0.5 * repeats, 0.5 * repeats])
    for k in range(n):
        a = 2 * math.pi * k / n
        x, z = 0.5 * math.cos(a), 0.5 * math.sin(a)
        P.append([x, 0.0, z])
        N.append([0.0, 1.0, 0.0])
        T.append([(x + 0.5) * repeats, (0.5 - z) * repeats])
    for k in range(n):
        I += [0, 1 + (k + 1) % n, 1 + k]
    return m


def ripple_texture(n=64, seed=23):
    """Light ripple crests on black, RGBA with the alpha at 0.5 (an original pattern, no game texture): the ripple
    layer's image (import_gltf.py's aom_water_ripple, drawn additively by the lake donor's ripple record)."""
    rnd = random.Random(seed)
    ph = [rnd.uniform(0, 2 * math.pi) for _ in range(3)]
    rows = []
    for y in range(n):
        row = []
        for x in range(n):
            u, v = 2 * math.pi * x / n, 2 * math.pi * y / n
            w = max(0.0, math.sin(2 * u + ph[0]) * math.sin(3 * v + ph[1]) + 0.4 * math.sin(u - 2 * v + ph[2]))
            k = int(min(1.0, w) * 120)
            row += [k, k, k, 128]
        rows.append(row)
    return png(n, n, rows, alpha=True)


def water_texture(n=64, seed=11):
    """Soft blue-green ripples, RGBA with the alpha at 0.6 (an original pattern, no game texture)."""
    rnd = random.Random(seed)
    ph = [rnd.uniform(0, 2 * math.pi) for _ in range(4)]
    rows = []
    for y in range(n):
        row = []
        for x in range(n):
            u, v = 2 * math.pi * x / n, 2 * math.pi * y / n
            w = (math.sin(u + ph[0]) + math.sin(2 * v + ph[1]) + 0.5 * math.sin(3 * (u + v) + ph[2])
                 + 0.5 * math.sin(2 * u - 3 * v + ph[3])) / 3.0
            k = 0.85 + 0.15 * w
            row += [int(40 * k), int(95 * k), int(110 * k), 153]
        rows.append(row)
    return png(n, n, rows, alpha=True)


def build_chip(cx, cz, floor, pit, size=30.0):
    """A map chip's ground for terrain.replace, in world positions: chip (cx, cz)'s 100 x 100 square (X and Z in
    [3000 - 100 (i + 1), 3000 - 100 i]) as a flat floor at height FLOOR
    with a square pit SIZE across and PIT deep in its middle, walls facing in. glTF's X is the game's mirrored."""
    m = Mesh()
    X0, X1 = 3000.0 - 100.0 * (cx + 1), 3000.0 - 100.0 * cx
    Z0, Z1 = 3000.0 - 100.0 * (cz + 1), 3000.0 - 100.0 * cz
    x0, x1 = -X1, -X0  # glTF x = -X
    mx, mz, h = (x0 + x1) / 2, (Z0 + Z1) / 2, size / 2
    px0, px1, pz0, pz1 = mx - h, mx + h, mz - h, mz + h
    m.top("stone", x0, x1, Z0, pz0, floor)
    m.top("stone", x0, x1, pz1, Z1, floor)
    m.top("stone", x0, px0, pz0, pz1, floor)
    m.top("stone", px1, x1, pz0, pz1, floor)
    lo = floor - pit
    m.top("stone", px0, px1, pz0, pz1, lo)
    m.quad("stone", (px0, lo, pz0), (px1 - px0, 0, 0), (0, pit, 0), (0, 0, 1))
    m.quad("stone", (px1, lo, pz1), (px0 - px1, 0, 0), (0, pit, 0), (0, 0, -1))
    m.quad("stone", (px0, lo, pz1), (0, 0, pz0 - pz1), (0, pit, 0), (1, 0, 0))
    m.quad("stone", (px1, lo, pz0), (0, 0, pz1 - pz0), (0, pit, 0), (-1, 0, 0))
    return m


def build_set(w, d, plinth, rise):
    """An arena set for terrain.place, about its own origin: a flat floor W x D at height 0 and in its middle a square
    plinth PLINTH across and RISE high (none when PLINTH is 0), its sides facing out."""
    m = Mesh()
    x0, x1, z0, z1 = -w / 2, w / 2, -d / 2, d / 2
    h = plinth / 2
    if plinth <= 0:
        m.top("stone", x0, x1, z0, z1, 0.0)
        return m
    m.top("stone", x0, x1, z0, -h, 0.0)
    m.top("stone", x0, x1, h, z1, 0.0)
    m.top("stone", x0, -h, -h, h, 0.0)
    m.top("stone", h, x1, -h, h, 0.0)
    m.top("stone", -h, h, -h, h, rise)
    m.box_sides("stone", -h, h, -h, h, 0.0, rise)
    return m


def write_glb(m, path, style="plain", materials=None):
    """style (a water surface): plain (the material `water`, its own texture), ripple (also reflecting, scrolling and
    a ripple layer from a second image: aom_water_reflect, aom_water_scroll, aom_water_ripple with an
    occlusionTexture), cycle (ripple, and the ripple's palette cycling as the game's ud_wave_add does:
    aom_water_palette_cycle), lake (aom_water "lake": the game's lakeside material, the image only a preview), pelagia or
    avion (aom_water "pelagia" / "avion": that lake's whole set of layers).
    materials: [(name, PNG bytes, RGBA factor)] in place of the stone pair, one image a distinct PNG (another tool's
    ground: tools/make_basin_gltf.py)."""
    water = "water" in m.prims
    tex = water_texture() if water else stone_texture()
    bin_ = bytearray()
    views, accs, prims = [], [], []
    mats = ["water"] if water else [n for n, _, _ in materials] if materials else ["stone", "stone_climb_wall"]

    def view(data, target=None):
        while len(bin_) % 4:
            bin_.append(0)
        v = {"buffer": 0, "byteOffset": len(bin_), "byteLength": len(data)}
        if target:
            v["target"] = target
        bin_.extend(data)
        views.append(v)
        return len(views) - 1

    for mat, (P, N, T, I) in m.prims.items():
        def acc(vals, n, ctype, typ, target, mm=False):
            fmt = {5126: "f", 5125: "I"}[ctype]
            flat = [x for v in vals for x in (v if n > 1 else [v])]
            a = {"bufferView": view(struct.pack("<%d%s" % (len(flat), fmt), *flat), target), "componentType": ctype,
                 "count": len(vals), "type": typ}
            if mm:
                a["min"] = [min(v[k] for v in vals) for k in range(n)]
                a["max"] = [max(v[k] for v in vals) for k in range(n)]
            accs.append(a)
            return len(accs) - 1
        prims.append({"attributes": {"POSITION": acc(P, 3, 5126, "VEC3", 34962, True),
                                     "NORMAL": acc(N, 3, 5126, "VEC3", 34962),
                                     "TEXCOORD_0": acc(T, 2, 5126, "VEC2", 34962)},
                      "indices": acc(I, 1, 5125, "SCALAR", 34963), "material": mats.index(mat), "mode": 4})
    if materials and not water:
        pngs = []
        for _, image, _ in materials:
            if image not in pngs:
                pngs.append(image)
        tex = pngs[0]
    img = view(tex)
    extras = {"aom_water": style} if style in ("lake", "pelagia", "avion") else {"aom_water": True}
    if style in ("ripple", "cycle"):
        extras.update(aom_water_reflect=True, aom_water_scroll=[3, -3], aom_water_ripple=True)
    if style == "cycle":
        extras["aom_water_palette_cycle"] = True
    wmat = {"name": "water", "alphaMode": "BLEND", "extras": extras,
            "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "baseColorFactor": [1.0, 1.0, 1.0, 0.75],
                                     "metallicFactor": 0.0}}
    images = [{"bufferView": img, "mimeType": "image/png"}]
    textures = [{"source": 0, "sampler": 0}]
    if style in ("ripple", "cycle"):
        images.append({"bufferView": view(ripple_texture()), "mimeType": "image/png"})
        textures.append({"source": 1, "sampler": 0})
        wmat["occlusionTexture"] = {"index": 1}
    if water:
        gmats = [wmat]
    elif materials:
        for image in pngs[1:]:
            images.append({"bufferView": view(image), "mimeType": "image/png"})
            textures.append({"source": len(images) - 1, "sampler": 0})
        gmats = [{"name": n, "pbrMetallicRoughness": {"baseColorTexture": {"index": pngs.index(image)},
                                                     "baseColorFactor": list(factor), "metallicFactor": 0.0}}
                 for n, image, factor in materials]
    else:
        gmats = [{"name": "stone", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.0}},
                 {"name": "stone_climb_wall", "pbrMetallicRoughness": {
                     "baseColorTexture": {"index": 0}, "baseColorFactor": [0.75, 0.95, 0.7, 1.0],
                     "metallicFactor": 0.0}}]
    j = {"asset": {"version": "2.0", "generator": "awakening-of-mono make_arena_gltf.py"},
         "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": "arena", "mesh": 0}],
         "meshes": [{"name": "arena", "primitives": prims}],
         "materials": gmats,
         "textures": textures, "samplers": [{"wrapS": 10497, "wrapT": 10497}],
         "images": images,
         "buffers": [{"byteLength": 0}], "bufferViews": views, "accessors": accs}
    while len(bin_) % 4:
        bin_.append(0)
    j["buffers"][0]["byteLength"] = len(bin_)
    js = json.dumps(j, separators=(",", ":")).encode()
    js += b" " * ((-len(js)) % 4)
    out = struct.pack("<3I", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(bin_))
    out += struct.pack("<2I", len(js), 0x4E4F534A) + js + struct.pack("<2I", len(bin_), 0x004E4942) + bytes(bin_)
    with open(path, "wb") as f:
        f.write(out)
    return sum(len(p[3]) // 3 for p in m.prims.values()), len(out)


def main():
    global CELL
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--tiers", type=int, default=4)
    ap.add_argument("--base", type=float, default=80.0)
    ap.add_argument("--rise", type=float, default=1.8)
    ap.add_argument("--step", type=float, default=8.0)
    ap.add_argument("--wall", type=float, default=8.0)
    ap.add_argument("--chip", help="X,Z: a map chip's ground instead (build_chip), for terrain.replace")
    ap.add_argument("--floor", type=float, default=0.0, help="--chip: the floor's height")
    ap.add_argument("--pit", type=float, default=6.0, help="--chip: the pit's depth")
    ap.add_argument("--set", help="W,D: an arena set for terrain.place instead (build_set)")
    ap.add_argument("--plinth", default="60,1.5", help="--set: the middle plinth's size and rise (0,0: none)")
    ap.add_argument("--cell", type=float, default=CELL, help="the largest cell a face is cut into (texture repeats)")
    ap.add_argument("--water", choices=("square", "disc", "outline"),
                    help="a water surface one unit across (build_water)")
    ap.add_argument("--outline", metavar="JSON", help="--water outline: a file whose \"outline\" is the polygon")
    ap.add_argument("--repeats", type=float, default=4.0, help="--water: texture repeats across")
    ap.add_argument("--grid", type=int, default=1, help="--water square: cells along each side")
    ap.add_argument("--style", choices=("plain", "ripple", "cycle", "lake", "pelagia", "avion", "hydrus"),
                    default="plain", help="--water: the material (write_glb); hydrus, deprecated, is pelagia")
    a = ap.parse_args()
    if a.style == "hydrus":
        print("--style hydrus is deprecated (it goes in mod API 3): use --style pelagia, the same lake", file=sys.stderr)
        a.style = "pelagia"
    CELL = a.cell
    if a.set:
        w, d = (float(v) for v in a.set.split(","))
        size, rise = (float(v) for v in a.plinth.split(","))
        tris, nbytes = write_glb(build_set(w, d, size, rise), a.out)
        print("%s: %d triangles, %d bytes" % (a.out, tris, nbytes))
        return 0
    if a.water:
        # a 16-bit ST holds +-8 repeats a triangle; a ripple or lake layer's ST is 15/4 of the base's
        per = a.repeats / (a.grid if a.water == "square" else 1) * (15.0 / 4.0 if a.style != "plain" else 1.0)
        if not 0 < a.repeats or per >= 7.9 or a.grid < 1:
            ap.error("--repeats %.2f over --grid %d is %.2f repeats a cell%s: below 7.9" % (
                a.repeats, a.grid, per, " in the ripple layer" if a.style != "plain" else ""))
        if (a.water == "outline") != bool(a.outline):
            ap.error("--water outline and --outline go together")
        outline = None
        if a.outline:
            with open(a.outline, encoding="utf-8") as f:
                outline = json.load(f)["outline"]
        tris, size = write_glb(build_water(a.water, a.repeats, a.grid, outline), a.out, a.style)
        print("%s: %d triangles, %d bytes" % (a.out, tris, size))
        return 0
    if a.chip:
        cx, cz = (int(v) for v in a.chip.split(","))
        tris, size = write_glb(build_chip(cx, cz, a.floor, a.pit), a.out)
        print("%s: %d triangles, %d bytes" % (a.out, tris, size))
        return 0
    if a.base / 2 - (a.tiers - 1) * a.step <= 2:
        ap.error("the tiers leave no top: lower --tiers or --step")
    tris, size = write_glb(build(a.tiers, a.base, a.rise, a.step, a.wall), a.out)
    print("%s: %d triangles, %d bytes" % (a.out, tris, size))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

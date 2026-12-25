#!/usr/bin/env python3
"""Write a pool's basin as a .glb (no game or third-party assets): a rock basin to hold a mod water body, with a sand
shore that rises out of the water so a swimmer can walk out, for tools/import_gltf.py --arena and terrain.place
(a pool standing on the ground; tools/dig_chip_pond.py digs one into a map piece's own ground instead).

    python tools/make_basin_gltf.py OUT.glb [--size 13.2,22.4] [--depth 4] [--rim 0.6,1.2] [--shore 10.4]
                                    [--base -170] [--solid -12] [--cell 4]

About its own origin, which is the water's surface: the water fills the box SIZE (x, z) at height 0 (water.add's
body, `w` and `d`), its floor DEPTH under it. On the -z side the floor rises as a ramp over SHORE along z to the rim,
at about atan((DEPTH + RIM[0]) / SHORE): the shore, the player standing up where the water is under 0.7 deep. The
rim stands RIM[0] over the surface, RIM[1] wide all round. The outer sides go down from the rim to BASE, so the basin
stands on the ground (or the sea) under it; their collision ends at SOLID, the rest is drawn only. Every face is cut
into cells of at most CELL units, a texture repeat a cell (the deep outer sides twice that).

Materials: `rock` (kind rock: the rim, the floor, the walls), `rock_nocollide` (the outer sides below SOLID), `sand`
(kind sand: the shore). The rim's edges are ledges (import_gltf.py flags each convex top edge), so a swimmer can also
jump and catch the rim. glTF's X is the game's mirrored; the basin is symmetric in x, its shore at -z in both.
Texture: a procedural rock, 128 x 128 PNG, embedded; the shore is it tinted (an arena takes one texture).
"""
import argparse
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_arena_gltf as A  # noqa: E402  (Mesh, png, write_glb)


def periodic_noise(n, cells, rnd):
    """Smooth value noise n x n, tiling, on a lattice of cells x cells."""
    lat = [[rnd.random() for _ in range(cells)] for _ in range(cells)]
    out = []
    for y in range(n):
        fy = y * cells / n
        y0 = int(fy)
        ty = fy - y0
        ty = ty * ty * (3 - 2 * ty)
        row = []
        for x in range(n):
            fx = x * cells / n
            x0 = int(fx)
            tx = fx - x0
            tx = tx * tx * (3 - 2 * tx)
            a, b = lat[y0 % cells][x0 % cells], lat[y0 % cells][(x0 + 1) % cells]
            c, d = lat[(y0 + 1) % cells][x0 % cells], lat[(y0 + 1) % cells][(x0 + 1) % cells]
            row.append((a * (1 - tx) + b * tx) * (1 - ty) + (c * (1 - tx) + d * tx) * ty)
        out.append(row)
    return out


def textured(n, colour, octaves, seed, cracks=0.0):
    """colour (RGB) shaded by octaves [(cells, amplitude)] of tiling noise, with dark cracks along one octave's
    mid line when cracks > 0."""
    rnd = random.Random(seed)
    layers = [(periodic_noise(n, c, rnd), amp) for c, amp in octaves]
    crack = periodic_noise(n, 6, rnd) if cracks else None
    rows = []
    for y in range(n):
        row = []
        for x in range(n):
            v = sum(layer[y][x] * amp for layer, amp in layers) / sum(amp for _, amp in layers)
            k = 0.72 + 0.56 * v
            if crack is not None and abs(crack[y][x] - 0.5) < cracks:
                k *= 0.55
            row += [int(min(255, ch * k)) for ch in colour]
        rows.append(row)
    return A.png(n, n, rows)


# An arena import takes one base-colour texture; a material's colour factor is baked into its vertex colours, so the
# shore is the rock texture tinted to sand.
SAND = (1.32, 1.22, 0.98, 1.0)


def rock_texture():
    return textured(128, (128, 121, 108), [(4, 0.45), (8, 0.25), (16, 0.18), (32, 0.12)], 31, cracks=0.012)


def build_basin(w, d, depth, rim_h, rim_w, shore, base, solid, cell):
    """The basin about the water's surface at the origin (see the module's text)."""
    if not (0 < shore < d and depth > 0 and rim_h > 0 and rim_w > 0 and base < solid < -depth < 0):
        raise SystemExit("make_basin_gltf: need 0 < shore < D, base < solid < -depth (got shore %.2f, D %.2f, "
                         "depth %.2f, base %.2f, solid %.2f)" % (shore, d, depth, base, solid))
    m = A.Mesh()
    hw, hd = w / 2.0, d / 2.0
    yf, yr = -depth, rim_h
    za = -hd + shore  # the ramp's low end
    A.CELL = cell
    m.top("rock", -hw, hw, za, hd, yf)
    rise = yr - yf
    nl = math.hypot(shore, rise)
    m.quad("sand", (-hw, yf, za), (w, 0.0, 0.0), (0.0, rise, -shore), (0.0, shore / nl, rise / nl))
    # the inner walls, facing the water (under the ramp they stand in the ground it fills)
    h = yr - yf
    m.quad("rock", (hw, yf, hd), (-w, 0.0, 0.0), (0.0, h, 0.0), (0.0, 0.0, -1.0))
    m.quad("rock", (hw, yf, -hd), (0.0, 0.0, d), (0.0, h, 0.0), (-1.0, 0.0, 0.0))
    m.quad("rock", (-hw, yf, hd), (0.0, 0.0, -d), (0.0, h, 0.0), (1.0, 0.0, 0.0))
    # the rim
    x0, x1, z0, z1 = -hw - rim_w, hw + rim_w, -hd - rim_w, hd + rim_w
    m.top("rock", x0, x1, hd, z1, yr)
    m.top("rock", x0, x1, z0, -hd, yr)
    m.top("rock", x0, -hw, -hd, hd, yr)
    m.top("rock", hw, x1, -hd, hd, yr)
    # the outer sides: collided down to SOLID, drawn only below it, with larger cells
    m.box_sides("rock", x0, x1, z0, z1, solid, yr)
    A.CELL = cell * 2
    m.box_sides("rock_nocollide", x0, x1, z0, z1, base, solid)
    A.CELL = cell
    return m


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--size", default="13.2,22.4", help="W,D: the water's box along x and z")
    ap.add_argument("--depth", type=float, default=4.0, help="the floor under the surface")
    ap.add_argument("--rim", default="0.6,1.2", help="H,W: the rim's height over the surface and its width")
    ap.add_argument("--shore", type=float, default=10.4, help="the shore ramp's length along z, on the -z side")
    ap.add_argument("--base", type=float, default=-170.0, help="the outer sides' foot, under the surface")
    ap.add_argument("--solid", type=float, default=-12.0, help="the outer sides' collision ends here")
    ap.add_argument("--cell", type=float, default=4.0, help="the largest cell a face is cut into (a texture repeat)")
    a = ap.parse_args()
    w, d = (float(v) for v in a.size.split(","))
    rim_h, rim_w = (float(v) for v in a.rim.split(","))
    m = build_basin(w, d, a.depth, rim_h, rim_w, a.shore, a.base, a.solid, a.cell)
    rock = rock_texture()
    white = (1.0, 1.0, 1.0, 1.0)
    tris, size = A.write_glb(m, a.out, materials=[("rock", rock, white), ("rock_nocollide", rock, white),
                                                  ("sand", rock, SAND)])
    slope = math.degrees(math.atan2(a.depth + rim_h, a.shore))
    print("%s: %d triangles, %d bytes; water %.2f x %.2f, floor %.2f, shore %.1f degrees, rim %.2f over it" % (
        a.out, tris, size, w, d, -a.depth, slope, rim_h))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

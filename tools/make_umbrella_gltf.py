#!/usr/bin/env python3
"""Write a beach umbrella as a .glb (no game or third-party assets) for tools/import_gltf.py --arena and placed.add:
a pole planted in the sand and a striped canopy on it, tilted to one side (mods_examples/beach_episode).

    python tools/make_umbrella_gltf.py OUT.glb [--height 2.2] [--radius 1.1] [--tilt 18] [--toward 0] [--gores 16]
                                       [--plant 0.3]

About its own origin, the ground at the pole's foot. The pole stands straight up HEIGHT over the ground and PLANT
under it (pushed into the sand); the canopy sits on its top, a shallow dome RADIUS across its half, of GORES panels
alternately red and white, tilted TILT degrees from level toward the heading TOWARD (degrees about the vertical: 0
toward +z, 90 toward +x, as placed.add's and player.rest_spot's yaw), so it leans its shade that way. A finial caps
the canopy. The canopy is drawn on both faces, so it reads from under it too.

Materials: `wood_noledge_pole` (drawn and collided, no ledge on its top: the player bumps into the pole and cannot hang
from it), `wood_nocollide_canopy_red`, `wood_nocollide_canopy_white` and `wood_nocollide_finial` (drawn only: the
canopy never stops a jump or a camera). glTF's X is the game's mirrored: every place is written with x negated and
each face's winding kept outward. Texture: a pale procedural canvas weave, 128 x 128 PNG, embedded; the panels and the
pole are it tinted.
"""
import argparse
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_arena_gltf as A  # noqa: E402  (Mesh, png, write_glb)

POLE = (0.92, 0.90, 0.84, 1.0)
RED = (1.05, 0.36, 0.30, 1.0)
WHITE = (1.05, 1.03, 0.98, 1.0)
POLE_R = 0.035   # the pole's radius (an octagon)
POLE_SIDES = 8
DROP = 0.38      # the canopy's rim under its crown, as a share of RADIUS
RINGS = ((0.0, 0.0), (0.18, 0.04), (0.5, 0.3), (1.0, 1.0))  # (share of the radius out, share of the drop down)
FINIAL = 0.05
UV_SCALE = 1.0   # texture repeats a unit


def canvas_texture(n=128, seed=9):
    """A pale canvas: a fine over-under weave with a little noise."""
    rnd = random.Random(seed)
    rows = []
    for y in range(n):
        row = []
        for x in range(n):
            over = ((x // 2) + (y // 2)) % 2
            k = 0.90 + 0.06 * over + rnd.uniform(-0.025, 0.025)
            row += [int(min(255, c * k)) for c in (246, 242, 234)]
        rows.append(row)
    return A.png(n, n, rows)


class Builder:
    """Triangles in the game's frame, written mirrored in x for glTF (winding reversed so faces stay outward)."""

    def __init__(self):
        self.m = A.Mesh()

    def tri(self, mat, ps, ns, uvs):
        P, N, T, I = self.m.prims.setdefault(mat, ([], [], [], []))
        base = len(P)
        for p, n, t in zip(ps, ns, uvs):
            P.append([-p[0], p[1], p[2]])
            N.append([-n[0], n[1], n[2]])
            T.append(list(t))
        I += [base, base + 2, base + 1]


def unit(v):
    l = math.sqrt(sum(a * a for a in v))
    return tuple(a / l for a in v)


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def face_normal(a, b, c):
    return unit(cross(tuple(b[k] - a[k] for k in range(3)), tuple(c[k] - a[k] for k in range(3))))


def build(height, radius, tilt, toward, gores, plant):
    if not (height > 1.0 and radius > 0.3 and 0 <= tilt < 60 and 4 <= gores <= 48 and gores % 2 == 0 and plant >= 0):
        raise SystemExit("make_umbrella_gltf: need a height over 1, a radius over 0.3, a tilt from 0 to 60 and an even "
                         "number of gores from 4 to 48")
    b = Builder()
    # the pole: an octagon from PLANT under the ground to HEIGHT, its top capped
    for k in range(POLE_SIDES):
        a0, a1 = 2 * math.pi * k / POLE_SIDES, 2 * math.pi * (k + 1) / POLE_SIDES
        p0 = (POLE_R * math.sin(a0), -plant, POLE_R * math.cos(a0))
        p1 = (POLE_R * math.sin(a1), -plant, POLE_R * math.cos(a1))
        q0, q1 = (p0[0], height, p0[2]), (p1[0], height, p1[2])
        n = unit((math.sin((a0 + a1) / 2), 0.0, math.cos((a0 + a1) / 2)))
        u0, u1 = k / POLE_SIDES, (k + 1) / POLE_SIDES
        # outward: each face's corners turn about its outward normal by the right hand
        b.tri("wood_noledge_pole", [p0, p1, q1], [n] * 3, [(u0, 0), (u1, 0), (u1, height + plant)])
        b.tri("wood_noledge_pole", [p0, q1, q0], [n] * 3, [(u0, 0), (u1, height + plant), (u0, height + plant)])
        b.tri("wood_noledge_pole", [(0, height, 0), q0, q1], [(0, 1, 0)] * 3, [(0.5, 0.5), (u0, 0), (u1, 0)])
    # the canopy's frame: its axis tilted from up toward the heading
    th, hd = math.radians(tilt), math.radians(toward)
    lean = (math.sin(hd), 0.0, math.cos(hd))
    up = (lean[0] * math.sin(th), math.cos(th), lean[2] * math.sin(th))
    side = unit(cross(up, lean)) if tilt > 0 else (math.cos(hd), 0.0, -math.sin(hd))
    fwd = unit(cross(side, up))
    crown = (0.0, height + 0.06, 0.0)
    drop = DROP * radius

    def at(r_share, d_share, ang):
        r, d = r_share * radius, d_share * drop
        return tuple(crown[k] + r * (math.cos(ang) * fwd[k] + math.sin(ang) * side[k]) - d * up[k] for k in range(3))

    for g in range(gores):
        mat = "wood_nocollide_canopy_red" if g % 2 == 0 else "wood_nocollide_canopy_white"
        a0, a1 = 2 * math.pi * g / gores, 2 * math.pi * (g + 1) / gores
        for (r0, d0), (r1, d1) in zip(RINGS, RINGS[1:]):
            p00, p01 = at(r0, d0, a0), at(r0, d0, a1)
            p10, p11 = at(r1, d1, a0), at(r1, d1, a1)
            w0, w1 = r0 * radius * (a1 - a0) * UV_SCALE, r1 * radius * (a1 - a0) * UV_SCALE
            v0, v1 = r0 * radius * UV_SCALE, r1 * radius * UV_SCALE
            quads = [(p00, p10, p11, ((0.5 - w0 / 2, v0), (0.5 - w1 / 2, v1), (0.5 + w1 / 2, v1))),
                     (p00, p11, p01, ((0.5 - w0 / 2, v0), (0.5 + w1 / 2, v1), (0.5 + w0 / 2, v0)))]
            for pa, pb, pc, uv in quads:
                if math.dist(pa, pb) < 1e-6 or math.dist(pb, pc) < 1e-6 or math.dist(pa, pc) < 1e-6:
                    continue
                n = face_normal(pa, pb, pc)
                if sum(n[k] * up[k] for k in range(3)) < 0:  # the top face looks up the axis
                    pb, pc, uv = pc, pb, (uv[0], uv[2], uv[1])
                    n = face_normal(pa, pb, pc)
                b.tri(mat, [pa, pb, pc], [n] * 3, list(uv))
                # the underside, a hair under the top, facing down
                lo = [tuple(p[k] - 0.012 * up[k] for k in range(3)) for p in (pa, pc, pb)]
                b.tri(mat, lo, [tuple(-a for a in n)] * 3, [uv[0], uv[2], uv[1]])
    # the finial: a small four-sided point on the crown
    tip = tuple(crown[k] + 2.5 * FINIAL * up[k] for k in range(3))
    ring = [tuple(crown[k] + FINIAL * (math.cos(a) * fwd[k] + math.sin(a) * side[k]) for k in range(3))
            for a in (0.0, math.pi / 2, math.pi, 1.5 * math.pi)]
    for k in range(4):
        pa, pb = ring[k], ring[(k + 1) % 4]
        n = face_normal(tip, pa, pb)
        if sum(n[i] * up[i] for i in range(3)) < 0:
            pa, pb = pb, pa
            n = face_normal(tip, pa, pb)
        b.tri("wood_nocollide_finial", [tip, pa, pb], [n] * 3, [(0.5, 1.0), (0.0, 0.0), (1.0, 0.0)])
    rim = max(at(1.0, 1.0, 2 * math.pi * g / gores)[1] for g in range(gores))
    low = min(at(1.0, 1.0, 2 * math.pi * g / gores)[1] for g in range(gores))
    return b.m, low, rim


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--height", type=float, default=2.2, help="the pole's top over the ground")
    ap.add_argument("--radius", type=float, default=1.1, help="the canopy's radius")
    ap.add_argument("--tilt", type=float, default=18.0, help="degrees the canopy leans from level")
    ap.add_argument("--toward", type=float, default=0.0, help="the heading it leans to (0 +z, 90 +x)")
    ap.add_argument("--gores", type=int, default=16, help="the canopy's panels, alternately red and white (even)")
    ap.add_argument("--plant", type=float, default=0.3, help="the pole's length under the ground")
    a = ap.parse_args()
    m, low, rim = build(a.height, a.radius, a.tilt, a.toward, a.gores, a.plant)
    canvas = canvas_texture()
    tris, size = A.write_glb(m, a.out, materials=[("wood_noledge_pole", canvas, POLE),
                                                  ("wood_nocollide_canopy_red", canvas, RED),
                                                  ("wood_nocollide_canopy_white", canvas, WHITE),
                                                  ("wood_nocollide_finial", canvas, POLE)])
    print("%s: %d triangles, %d bytes; the pole %.2f high (%.2f planted), the canopy %.2f across leaning %.0f "
          "degrees toward %.0f, its rim %.2f to %.2f over the ground" % (
              a.out, tris, size, a.height, a.plant, 2 * a.radius, a.tilt, a.toward % 360, low, rim))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Write a beach lounger as a .glb (no game or third-party assets) for tools/import_gltf.py --arena and placed.add:
a wooden frame on four legs, a cushioned seat and a raised backrest at its head end (mods_examples/beach_episode).

    python tools/make_lounger_gltf.py OUT.glb [--size 1.9,0.66] [--seat 0.34] [--back 0.7,65] [--rest 0.22]
                                      [--yaw 0]

About its own origin, the ground under its middle, built facing +z (its foot end) and then turned by YAW degrees
about the vertical (0 faces +z, 90 faces +x: player.rest_spot's yaw). SIZE is its length and width, SEAT the
cushion's top over the ground, BACK the backrest's length up its slope and its angle from the horizontal; the
backrest's foot stands on the seat at the head end. The rest point, REST in front of the backrest's foot on the
seat's top, is printed in the game's frame: where player.rest_spot puts the resting player's root (his hips sit
there, his legs along the seat toward the foot end), with the yaw his body faces.

Materials: `wood_nocollide_frame` and `wood_nocollide_cushion` (drawn only: the frame, legs, seat and backrest, and the
cushion on the seat and the backrest), and `wood_nodraw_noledge` (collision only: one box over the whole lounger, the
seat's height, no ledge on its edges), so the player cannot walk through it and the backrest never pushes the rester.
glTF's X is the game's mirrored: every place is written with x negated and each face's winding kept outward.
Texture: a pale procedural wood grain, 128 x 128 PNG, embedded; the frame and the cushion are it tinted.
"""
import argparse
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_arena_gltf as A  # noqa: E402  (Mesh, png, write_glb)

FRAME = (0.78, 0.56, 0.38, 1.0)
CUSHION = (0.62, 0.80, 1.05, 1.0)
WHITE = (1.0, 1.0, 1.0, 1.0)
LEG = 0.06    # the legs' square section
SLAB = 0.07   # the frame's seat board, under the cushion
PAD = 0.05    # the cushion's thickness


def grain_texture(n=128, seed=5):
    """A pale wood grain: bands along v, bent by smooth noise."""
    rnd = random.Random(seed)
    phase = [rnd.uniform(0, 2 * math.pi) for _ in range(4)]
    rows = []
    for y in range(n):
        row = []
        for x in range(n):
            u = x / n
            bend = 0.04 * math.sin(2 * math.pi * (y / n) * 2 + phase[0]) + 0.02 * math.sin(2 * math.pi * u * 3 + phase[1])
            band = 0.5 + 0.5 * math.sin(2 * math.pi * (u + bend) * 9 + phase[2])
            k = 0.86 + 0.14 * band + rnd.uniform(-0.03, 0.03)
            row += [int(min(255, c * k)) for c in (226, 214, 192)]
        rows.append(row)
    return A.png(n, n, rows)


class Turned:
    """A.Mesh in the game's frame: each quad turned by yaw about +y, then mirrored in x for glTF (u and v swapped so
    u x v still points along the outward normal)."""

    def __init__(self, yaw):
        self.m = A.Mesh()
        self.c, self.s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))

    def turn(self, p):
        x, y, z = p
        return (x * self.c + z * self.s, y, -x * self.s + z * self.c)

    def game(self, p):
        return self.turn(p)

    def quad(self, mat, o, u, v, n):
        mirror = lambda p: (-p[0], p[1], p[2])  # noqa: E731
        self.m.quad(mat, mirror(self.turn(o)), mirror(self.turn(v)), mirror(self.turn(u)), mirror(self.turn(n)))

    def box(self, mat, x0, x1, y0, y1, z0, z1, bottom=True):
        w, h, d = x1 - x0, y1 - y0, z1 - z0
        self.quad(mat, (x0, y1, z1), (w, 0, 0), (0, 0, -d), (0, 1, 0))  # top
        if bottom:
            self.quad(mat, (x0, y0, z0), (w, 0, 0), (0, 0, d), (0, -1, 0))
        self.quad(mat, (x1, y0, z0), (-w, 0, 0), (0, h, 0), (0, 0, -1))  # -z
        self.quad(mat, (x0, y0, z1), (w, 0, 0), (0, h, 0), (0, 0, 1))  # +z
        self.quad(mat, (x0, y0, z0), (0, 0, d), (0, h, 0), (-1, 0, 0))  # -x
        self.quad(mat, (x1, y0, z1), (0, 0, -d), (0, h, 0), (1, 0, 0))  # +x

    def slanted(self, mat, x0, x1, foot, up, length, thick):
        """A board from foot (y, z) rising along the unit direction up = (dy, dz) for length, thick behind its face."""
        fy, fz = foot
        dy, dz = up
        ny, nz = -dz, dy  # the face's normal, toward the rester (+z side when the board leans back to -z)
        if nz < 0:
            ny, nz = -ny, -nz
        w = x1 - x0
        a = (x0, fy, fz)
        v = (0, dy * length, dz * length)
        back = (0, -ny * thick, -nz * thick)
        self.quad(mat, a, (w, 0, 0), v, (0, ny, nz))  # the face
        self.quad(mat, (x1, fy + back[1], fz + back[2]), (-w, 0, 0), v, (0, -ny, -nz))  # the back
        self.quad(mat, (x0, fy + v[1], fz + v[2]), (w, 0, 0), back, (0, dy, dz))  # the top edge
        self.quad(mat, a, v, back, (-1, 0, 0))
        self.quad(mat, (x1, fy, fz), back, v, (1, 0, 0))


def build(length, width, seat, back_len, back_deg, rest, yaw):
    if not (length > 0.8 and width > 0.3 and seat > SLAB + PAD + 0.05 and 0 < back_deg < 90 and back_len > 0.1):
        raise SystemExit("make_lounger_gltf: need a length over 0.8, a width over 0.3, a seat over %.2f and a backrest "
                         "angle between 0 and 90" % (SLAB + PAD + 0.05))
    t = Turned(yaw)
    hl, hw = length / 2.0, width / 2.0
    run = back_len * math.cos(math.radians(back_deg))
    rise = back_len * math.sin(math.radians(back_deg))
    zb = -hl + run + 0.05  # the backrest's foot on the seat
    if not -hl < zb + rest < hl - 0.3:
        raise SystemExit("make_lounger_gltf: the rest point falls off the seat (backrest foot %.2f, rest %.2f)" % (zb, rest))
    top = seat - PAD  # the frame's board under the cushion
    A.CELL = 0.5
    # the frame: the seat board and four legs
    t.box("wood_nocollide_frame", -hw, hw, top - SLAB, top, -hl, hl)
    for sx in (-1, 1):
        for sz in (-1, 1):
            x = sx * (hw - LEG)
            z = sz * (hl - LEG)
            t.box("wood_nocollide_frame", x - LEG / 2, x + LEG / 2, 0.0, top - SLAB, z - LEG / 2, z + LEG / 2,
                  bottom=False)
    # the cushion on the seat, from the backrest's foot to the foot end
    t.box("wood_nocollide_cushion", -hw + 0.03, hw - 0.03, top, seat, zb, hl - 0.03)
    # the backrest: a board leaning back from its foot, its cushion on the face
    up = (math.sin(math.radians(back_deg)), -math.cos(math.radians(back_deg)))
    t.slanted("wood_nocollide_frame", -hw, hw, (top, zb - 0.02), up, back_len + 0.05, SLAB)
    face = (-up[1], up[0])  # the board's face normal (y, z): toward the foot end and up
    t.slanted("wood_nocollide_cushion", -hw + 0.03, hw - 0.03, (top + face[0] * PAD, zb - 0.02 + face[1] * PAD), up,
              back_len - 0.02, PAD)
    # the collision: one box, the seat's height, over the whole lounger
    t.box("wood_nodraw_noledge", -hw, hw, 0.0, seat, -hl, hl, bottom=False)
    rest_pt = t.game((0.0, seat, zb + rest))
    return t.m, rest_pt, rise


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--size", default="1.9,0.66", help="LENGTH,WIDTH")
    ap.add_argument("--seat", type=float, default=0.34, help="the cushion's top over the ground")
    ap.add_argument("--back", default="0.7,65", help="LENGTH,DEGREES: the backrest up its slope, its angle")
    ap.add_argument("--rest", type=float, default=0.22, help="the rest point in front of the backrest's foot")
    ap.add_argument("--yaw", type=float, default=0.0, help="degrees the foot end faces (0 +z, 90 +x)")
    a = ap.parse_args()
    length, width = (float(v) for v in a.size.split(","))
    back_len, back_deg = (float(v) for v in a.back.split(","))
    m, rest_pt, rise = build(length, width, a.seat, back_len, back_deg, a.rest, a.yaw)
    grain = grain_texture()
    tris, size = A.write_glb(m, a.out, materials=[("wood_nocollide_frame", grain, FRAME),
                                                  ("wood_nocollide_cushion", grain, CUSHION),
                                                  ("wood_nodraw_noledge", grain, WHITE)])
    print("%s: %d triangles, %d bytes; %.2f x %.2f, seat %.2f, backrest to %.2f; rest point (%.3f, %.3f, %.3f) from "
          "the origin, facing %.1f" % (a.out, tris, size, length, width, a.seat, a.seat - PAD + rise, rest_pt[0],
                                        rest_pt[1], rest_pt[2], a.yaw % 360))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

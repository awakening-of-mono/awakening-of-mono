#!/usr/bin/env python3
"""Dig a pond into one map chip's own ground, from the player's own NICO.DAT, for terrain.replace (a mod's make_mod.py
runs it; the output is game data reshaped and stays in the mod's groups/, never committed or shipped).

    python tools/dig_chip_pond.py RECIPE.json OUT_DIR [--nico NICO.DAT] [--name NAME] [--plants PLANTS.json]

RECIPE (the mod carries only this): {"chip": [x, z], "centre": [X, Z], "axes": [half X, half Z], "surface": Y,
"deep": D, "shore": "+x" | "-x" | "+z" | "-z", "bank": 0.35, "beach": 0.0, "beach_rise": [0.7, 0.9], "refine": 1.0,
"refine_far": 2.0, "carry": 2.0, "mud": {"colour": [R, G, B], "from": D0, "full": D1}}. The pond is the ellipse of
centre and axes (the game's frame). Its bed lies D under the water's surface Y, rising on the shore side in a straight
ramp from the middle to the surface at the outline; over the outer `bank` share of the radius the bed blends back into
the ground, which is untouched at the outline and outside it. With `beach` (a gradient) the bank is a straight slope
instead wherever the ground at the outline stands no higher than beach_rise[0] over the surface (fading back to the
steep bank by beach_rise[1], so a mound beyond the outline keeps it): from the ground at the outline down along the
ray from the centre at that gradient until it meets the bed, a bank a rolling ball and the player go up and out of.

Instead of "centre", "axes", "deep", "shore", "bank", "beach" and "beach_rise", "outline": [[X, Z], ...] gives the pond
any shape, hollows in it included: a polygon in order round it (water.add takes up to 256 corners). With it go
"pools": [[X, Z, R0, R1, D], ...], the bed: D under the surface within R0 of (X, Z), rising smoothly to "shelf" (0.35)
at R1, the deepest pool counting where they meet; "grade" (0.7), the bank's gradient from the ground at the outline
down to the bed; "beaches": [[X, Z], ...], within 6 of which the bank is only "beach_grade" (0.34) steep, turning to
`grade` by 11, until it is "wade" (1.3) under the surface, where he swims; and "wall": [[X, Z], ...], a line along
the outline's steep side: every edge of the outline whose both ends are within 1.2 of it drops to the bed within
"wall_bank" (1.3), a wall going on down from a step of the ground's; along the outline the other banks steepen into it
over 4. Every length is taken from the outline itself.

Every triangle of the chip's two models and of its collision touching the outline's box is cut by its midpoints until
each part reaching inside the outline has edges at most `refine` long (`refine_far` in the middle layer's model; uvs,
second uvs and vertex colours interpolated), and every vertex up to `carry` over the ground moves down with the ground
under it. The ground is the lowest collision surface under a place that is not a wall, so a rock standing in the
outline is dug down with the ground round it, grass cards on the ground go down with it, and branches overhead stay. A
moved vertex's texture coordinates follow the dug surface: on a surface the game maps flat from above (its terrain),
the move is unfolded along the slope from the outline (with "outline", spread evenly over the whole dug surface; a
steep face the game maps from the side goes on down its bank at the same scale), so a bank shows its texture at the
ground's scale instead of drawn out down it. A collision wall the player's judges skip (its normal within 0.2 of level
and a non-zero ETC field: the large horse-only walls standing in a plain) stays whole and unmoved, and the game's ledge
edges are carried over.
Nothing outside the outline moves.

With `mud` the bed darkens with depth, in both models alike: every moved vertex's colour is multiplied by a tint that
goes smoothly (a smoothstep) from none at `from` under the water's surface (negative: over it) to `colour` (each
channel a share of the ground's own, 0 to 1) at `full` under it. A vertex counts by its own height, so grass
standing on the bed is darkest at its foot. Alpha, which blends the ground's layers, stays. The ground at the outline
must stand over `from`, so the tint is none there (else the dig fails). Without `mud` no colour changes.

The models are re-encoded on the chip's own NMO (encode_mod_assets.encode_nmo_static: its texture records, imports
and surfaces kept), so the dug chip draws with the area's own textures as the game's chip does. The collision is the
set terrain.replace carves out of the area's col_div16 pieces (every surface whose centre lies in the chip's square)
with the same attribute words, encoded static (encode_clb_static) in the world's frame for a layout object at the
origin. Written: OUT_DIR/NAME_lyr0.nmo, NAME_lyr1.nmo, NAME_col.clb and NAME_report.json (the checks below).

With --plants, plants of the game's own map chips stand in both models (tools/chip_plants.py: the recipe, and the texture
files OUT_DIR/TEXTURE.nto the mod's group must hold); they are drawn only, the collision has none.

Checks (exit 1 when one fails): every triangle of each model outside the box decodes from the output exactly as from
the game's (position, uv, colour); the collision's highest surface under every point of a 0.5 grid over the chip's
square outside the box is the game's to 1e-3 before encoding (the cuts along the box's edge move it by under 2e-4);
the encoded CLB read back is reported (points within 0.01, and those off by more or with no surface).
Exit: 0 ok / 1 a check failed / 2 failed / 3 no NICO.DAT.
"""
import argparse
import json
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import read_game_assets as G  # noqa: E402
import encode_mod_assets as E  # noqa: E402


class Pond:
    def __init__(self, r):
        self.surface = r["surface"]
        self.set_shape(r)
        self.shore = r.get("shore", "+x")
        self.bank, self.refine, self.carry = r.get("bank", 0.35), r.get("refine", 1.0), r.get("carry", 2.0)
        self.refine_far = r.get("refine_far", 2.0)
        self.beach = r.get("beach", 0.0)
        self.beach_rise = r.get("beach_rise", (0.7, 0.9))
        mud = r.get("mud")
        self.mud = (tuple(mud["colour"]), mud["from"], mud["full"]) if mud else None
        if mud and not (len(mud["colour"]) == 3 and all(0.0 <= c <= 1.0 for c in mud["colour"]) and
                        mud["from"] < mud["full"]):
            raise ValueError("mud: colour is three shares from 0 to 1, and from lies over full")
        self.rim = None  # the ground at the outline, a degree apart round it (set_rim)

    def set_shape(self, r):
        self.cx, self.cz = r["centre"]
        self.ax, self.az = r["axes"]
        self.deep = r["deep"]
        self.box = (self.cx - self.ax - 0.5, self.cx + self.ax + 0.5, self.cz - self.az - 0.5, self.cz + self.az + 0.5)

    def holds(self, x, z):
        """Whether (x, z) lies inside the outline."""
        return math.hypot((x - self.cx) / self.ax, (z - self.cz) / self.az) < 1.0

    def middle(self):
        return self.cx, self.cz

    def unfold(self, gcells):
        return Unfold(self, gcells)

    def set_rim(self, gcells):
        """The ground at the outline every degree round it (its parametric angle), for the beach."""
        self.rim = []
        for k in range(360):
            a = math.radians(k)
            h = ground_at(gcells, self.cx + self.ax * math.cos(a), self.cz + self.az * math.sin(a))
            self.rim.append(h if h is not None else self.surface + max(self.beach_rise) + 1.0)

    def check_mud(self):
        """The mud's top lies under the ground all round the outline (else its colour would end there in a line)."""
        if self.mud and min(self.rim) < self.surface - self.mud[1]:
            raise ValueError("mud: the ground at the outline goes down to %.2f, under the mud's top at %.2f"
                             % (min(self.rim), self.surface - self.mud[1]))

    def muddied(self, rgba, y):
        """The vertex colour of the dug ground (or what stands on it) at height y; alpha stays."""
        colour, top, full = self.mud
        t = min(1.0, max(0.0, (self.surface - y - top) / (full - top)))
        f = t * t * (3 - 2 * t)
        return bytes(int(round(c * (1.0 + (m - 1.0) * f))) for c, m in zip(rgba, colour)) + bytes(rgba[3:])

    def beach_at(self, u, w, r):
        """(share, the beach's height) at the normalised place (u, w), r = |(u, w)| < 1: where the ground at the
        outline stands no higher than beach_rise[0] over the surface the whole beach, fading out by beach_rise[1]
        (a mound beyond the outline keeps the steep bank). The beach falls from the ground at the outline at the
        gradient `beach` along the ray from the centre."""
        if not self.beach or self.rim is None or r < 1e-9:
            return 0.0, None
        a = math.degrees(math.atan2(w, u)) % 360.0
        k0 = int(a) % 360
        fa = a - int(a)
        top = self.rim[k0] * (1 - fa) + self.rim[(k0 + 1) % 360] * fa
        lo, hi = self.beach_rise
        t = min(1.0, max(0.0, (hi - (top - self.surface)) / max(hi - lo, 1e-9)))
        share = t * t * (3 - 2 * t)
        reach = math.hypot(self.ax * u / r, self.az * w / r) * (1.0 - r)
        return share, top - self.beach * reach

    def inbox(self, x, z):
        return self.box[0] <= x <= self.box[1] and self.box[2] <= z <= self.box[3]

    def touches(self, ps):
        """Whether the box round points ps reaches inside the outline (the only ground the dig moves)."""
        x = min(max(self.cx, min(p[0] for p in ps)), max(p[0] for p in ps))
        z = min(max(self.cz, min(p[2] for p in ps)), max(p[2] for p in ps))
        return math.hypot((x - self.cx) / self.ax, (z - self.cz) / self.az) < 1.0

    def dug(self, x, z, h):
        """The ground at (x, z) whose game height is h, after the dig."""
        u, w = (x - self.cx) / self.ax, (z - self.cz) / self.az
        r = math.hypot(u, w)
        if r >= 1.0:
            return h
        t = min(1.0, (1.0 - r) / self.bank)
        f = t * t * (3 - 2 * t)
        s = {"+x": u, "-x": -u, "+z": w, "-z": -w}[self.shore]
        bed = self.surface - self.deep * (1.0 if s <= 0 else max(0.0, 1.0 - s))
        steep = min(h, h + (bed - h) * f)
        share, beach = self.beach_at(u, w, r)
        if share <= 0.0:
            return steep
        return min(h, steep + (min(h, max(bed, beach)) - steep) * share)


def smooth(t):
    t = min(1.0, max(0.0, t))
    return t * t * (3 - 2 * t)


def line_distance(line, x, z):
    """The distance from (x, z) to the polyline [[x, z], ...]."""
    best = math.inf
    for (ax, az), (bx, bz) in zip(line, line[1:]):
        ex, ez = bx - ax, bz - az
        t = min(1.0, max(0.0, ((x - ax) * ex + (z - az) * ez) / ((ex * ex + ez * ez) or 1.0)))
        best = min(best, math.hypot(x - ax - ex * t, z - az - ez * t))
    return best


class OutlinePond(Pond):
    """A pond whose outline is a polygon of any shape. Its bed is made of the depth its pools give a place and of the
    bank there, both by the distance from the outline."""

    ROUND = 0.3  # a gentle bank leaves the ground over about this length
    BLEND = 0.5  # and meets the bed over about this height
    TURN = 4.0
    WALL = 1.2  # an outline's edge this near the wall's line is the wall's

    def set_shape(self, r):
        self.outline = [tuple(p) for p in r["outline"]]
        if len(self.outline) < 3:
            raise ValueError("outline: a polygon has three corners or more")
        self.closed = self.outline + self.outline[:1]
        self.wall = [tuple(p) for p in r.get("wall", [])]
        self.wall_bank = r.get("wall_bank", 1.3)
        self.beaches = r.get("beaches", [])
        self.pools, self.shelf = r["pools"], r.get("shelf", 0.35)
        self.grade, self.beach_grade = r.get("grade", 0.7), r.get("beach_grade", 0.34)
        self.wade = r.get("wade", 1.3)
        self.known = {}
        edges = list(zip(self.closed, self.closed[1:]))
        steep = [bool(self.wall) and all(line_distance(self.wall, *p) < self.WALL for p in e) for e in edges]
        self.steep = [(e, 1.0) for e, w in zip(edges, steep) if w]
        # a bank beside the wall's end is as steep as 2 and eases off along the outline over TURN
        turn = [smooth(1.0 - line_distance(self.wall, *e[0]) / self.TURN) if self.wall else 0.0 for e in edges]
        self.gentle = [(e, 1.0 + (2.0 / self.grade - 1.0) * t) for e, w, t in zip(edges, steep, turn) if not w]
        xs, zs = [p[0] for p in self.outline], [p[1] for p in self.outline]
        self.box = (min(xs) - 0.5, max(xs) + 0.5, min(zs) - 0.5, max(zs) + 0.5)

    def middle(self):
        """The first pool's middle."""
        return self.pools[0][0], self.pools[0][1]

    def set_rim(self, gcells):
        self.rim = []
        for (ax, az), (bx, bz) in zip(self.closed, self.closed[1:]):
            for t in (0.0, 0.5):
                h = ground_at(gcells, ax + (bx - ax) * t, az + (bz - az) * t)
                if h is not None:
                    self.rim.append(h)

    def unfold(self, gcells):
        return UnfoldField(self, gcells)

    def holds(self, x, z):
        inside = False
        for (ax, az), (bx, bz) in zip(self.closed, self.closed[1:]):
            if (az > z) != (bz > z) and x < (bx - ax) * (z - az) / (bz - az) + ax:
                inside = not inside
        return inside

    def touches(self, ps):
        x0, x1 = min(p[0] for p in ps), max(p[0] for p in ps)
        z0, z1 = min(p[2] for p in ps), max(p[2] for p in ps)
        if self.holds(x0, z0):
            return True
        for (ax, az), (bx, bz) in zip(self.closed, self.closed[1:]):
            t0, t1 = 0.0, 1.0  # the edge's part over the box
            for a, d, lo, hi in ((ax, bx - ax, x0, x1), (az, bz - az, z0, z1)):
                if d == 0:
                    if not lo <= a <= hi:
                        t1 = -1.0
                else:
                    p, q = sorted(((lo - a) / d, (hi - a) / d))
                    t0, t1 = max(t0, p), min(t1, q)
            if t0 <= t1:
                return True
        return False

    def place(self, x, z):
        """What the bed at (x, z) is made of: (distance from the outline's wall side, from its gentle side (more
        beside the wall's ends), the bed's
        depth, the gentle bank's gradient while he wades), or None outside."""
        k = (x, z)
        if k not in self.known:
            self.known[k] = None
            if self.box[0] < x < self.box[1] and self.box[2] < z < self.box[3] and self.holds(x, z):
                depth = max(self.shelf + (deep - self.shelf) * smooth((outer - math.hypot(x - px, z - pz)) /
                                                                      (outer - inner))
                            for px, pz, inner, outer, deep in self.pools)
                near = min((math.hypot(x - bx, z - bz) for bx, bz in self.beaches), default=math.inf)
                wading = self.grade + (self.beach_grade - self.grade) * smooth((11.0 - near) / 5.0)
                self.known[k] = tuple(min((line_distance(e, x, z) * more for e, more in side), default=math.inf)
                                      for side in (self.steep, self.gentle)) + (depth, wading)
        return self.known[k]

    def down(self, gcells, x, z, h):
        """How much farther down a place of the dug surface is than the ground's height h there, the way down measured
        along the surface from the nearest place of the outline."""
        best = (math.inf, x, z)
        for (ax, az), (bx, bz) in zip(self.closed, self.closed[1:]):
            ex, ez = bx - ax, bz - az
            t = min(1.0, max(0.0, ((x - ax) * ex + (z - az) * ez) / (ex * ex + ez * ez)))
            best = min(best, (math.hypot(x - ax - ex * t, z - az - ez * t), ax + ex * t, az + ez * t))
        _d, ox, oz = best
        top = y = ground_at(gcells, ox, oz)
        if top is None:
            return 0.0
        way, steps = 0.0, 24
        for k in range(1, steps + 1):
            px, pz = ox + (x - ox) * k / steps, oz + (z - oz) * k / steps
            g = ground_at(gcells, px, pz)
            to = self.dug(px, pz, g) if g is not None else y
            way += math.hypot(best[0] / steps, to - y)
            y = to
        return way - (top - h)

    def dug(self, x, z, h):
        at = self.place(x, z)
        if at is None:
            return h
        steep, gentle, depth, wading = at
        y = self.surface - depth
        if y >= h:
            return h
        if steep < self.wall_bank:
            y = h + (y - h) * smooth(steep / self.wall_bank)
        if gentle < math.inf:
            d = gentle - self.ROUND * (1.0 - math.exp(-gentle / self.ROUND))
            swim = max(0.0, h - self.surface + self.wade) / wading  # where the bank is `wade` under the surface
            bank = h - wading * min(d, swim) - self.grade * max(0.0, d - swim)
            over = max(0.0, self.BLEND - abs(bank - y)) / self.BLEND
            y = max(bank, y) + over * over * self.BLEND / 4.0
        return min(h, y)


def ground_tris(tris, least=0.7):
    """The surfaces of [((x, y, z) x 3)] whose normal's height is at least `least` (either winding): the flat ones
    by default, the ground the outside check compares."""
    cells = {}
    for a, b, c in tris:
        n = E._unit_normal([a, b, c], (0, 1, 2))
        if abs(n[1]) < least:
            continue
        for i in range(int(math.floor(min(a[0], b[0], c[0]) / CELL)), int(math.floor(max(a[0], b[0], c[0]) / CELL)) + 1):
            for k in range(int(math.floor(min(a[2], b[2], c[2]) / CELL)),
                           int(math.floor(max(a[2], b[2], c[2]) / CELL)) + 1):
                cells.setdefault((i, k), []).append((a, b, c))
    return cells


CELL = 4.0  # the ground's lookup cells


def height_under(cells, x, z, top=1e9, lowest=False):
    """The highest surface of the ground cells under (x, z) at or below top (the lowest with `lowest`), or None."""
    best = None
    for (ax, ay, az), (bx, by, bz), (cx, cy, cz) in cells.get((int(math.floor(x / CELL)), int(math.floor(z / CELL))),
                                                                 ()):
        if x < min(ax, bx, cx) or x > max(ax, bx, cx) or z < min(az, bz, cz) or z > max(az, bz, cz):
            continue
        d = (bz - cz) * (ax - cx) + (cx - bx) * (az - cz)
        if abs(d) < 1e-12:
            continue
        l1 = ((bz - cz) * (x - cx) + (cx - bx) * (z - cz)) / d
        l2 = ((cz - az) * (x - cx) + (ax - cx) * (z - cz)) / d
        l3 = 1 - l1 - l2
        if min(l1, l2, l3) < -1e-7:
            continue
        y = l1 * ay + l2 * by + l3 * cy
        if y <= top + 1e-6 and (best is None or (y < best if lowest else y > best)):
            best = y
    return best


def ground_at(gcells, x, z):
    """The ground the dig moves a vertex at (x, z) with: the lowest surface there that is not a wall (at the foot of
    a wall, where only the wall stands over the point, the lowest a step to either side)."""
    h = height_under(gcells, x, z, lowest=True)
    if h is not None:
        return h
    for step in (0.02, 0.1):
        near = [height_under(gcells, x + dx, z + dz, lowest=True)
                for dx, dz in ((step, 0), (-step, 0), (0, step), (0, -step))]
        near = [y for y in near if y is not None]
        if near:
            return min(near)
    return None


class Unfold:
    """Where a moved vertex's texture is read from, for a surface mapped flat from above: along the ray from the
    pond's centre the dug surface's length from the outline inward, spread evenly over the ray's flat length, so the
    texture runs down a bank at one scale (the whole inside a little larger than outside) and meets the game's at the
    outline. A table of rays (every degree, 100 steps out) is read with linear steps between them."""

    RAYS, STEPS = 360, 100

    def __init__(self, pond, gcells):
        self.pond = pond
        self.share = []  # per ray: the share of the dug length from the centre out at each step
        for k in range(self.RAYS):
            a = 2 * math.pi * k / self.RAYS
            ys, xs = [], []
            for i in range(self.STEPS + 1):
                t = i / self.STEPS
                x = pond.cx + pond.ax * t * math.cos(a)
                z = pond.cz + pond.az * t * math.sin(a)
                h = ground_at(gcells, x, z)
                ys.append(pond.dug(x, z, h) if h is not None else (ys[-1] if ys else pond.surface - pond.deep))
                xs.append((x, z))
            run = [0.0]
            for i in range(1, len(xs)):
                run.append(run[-1] + math.dist((xs[i][0], ys[i], xs[i][1]), (xs[i - 1][0], ys[i - 1], xs[i - 1][1])))
            self.share.append([s / run[-1] for s in run])

    def at(self, x, z):
        """The flat place (x, z) whose texture a vertex at (x, z) on the dug surface shows."""
        p = self.pond
        u, w = (x - p.cx) / p.ax, (z - p.cz) / p.az
        r = math.hypot(u, w)
        if r >= 1.0 or r < 1e-9:
            return x, z
        a = (math.atan2(w, u) / (2 * math.pi)) % 1.0 * self.RAYS
        k0 = int(a) % self.RAYS
        k1, fk = (k0 + 1) % self.RAYS, a - int(a)
        i = min(int(r * self.STEPS), self.STEPS - 1)
        fi = r * self.STEPS - i

        def share(k):
            return self.share[k][i] + (self.share[k][i + 1] - self.share[k][i]) * fi

        s = share(k0) * (1 - fk) + share(k1) * fk
        return p.cx + u * p.ax * s / r, p.cz + w * p.az * s / r


class UnfoldField:
    """Unfold for an outline of any shape: the flat place each place of the dug surface shows is the harmonic map of
    that surface onto the outline's inside, which keeps the outline where it is and spreads the surface's extra
    length evenly over it with no seam. Solved on a grid of STEP (cotangent weights, over-relaxed sweeps) and read
    with linear steps."""

    STEP, SWEEPS = 0.25, 600

    def __init__(self, pond, gcells):
        self.pond = pond
        x0, x1, z0, z1 = pond.box
        s = self.STEP
        self.x0, self.z0 = x0, z0
        self.nx, self.nz = int(math.ceil((x1 - x0) / s)) + 1, int(math.ceil((z1 - z0) / s)) + 1
        nx = self.nx
        pts, free = [], []
        for k in range(self.nz):
            for i in range(nx):
                x, z = x0 + i * s, z0 + k * s
                h = ground_at(gcells, x, z)
                if h is None:
                    h = pond.surface
                pts.append((x, pond.dug(x, z, h), z))
                free.append(pond.holds(x, z))
        links = [{} for _ in pts]
        for k in range(self.nz - 1):
            for i in range(nx - 1):
                a = k * nx + i
                b, c, d = a + 1, a + nx, a + nx + 1
                for t in ((a, b, d), (a, d, c)):
                    for j in range(3):
                        o, p, q = t[j], t[(j + 1) % 3], t[(j + 2) % 3]
                        u = [pts[p][m] - pts[o][m] for m in range(3)]
                        v = [pts[q][m] - pts[o][m] for m in range(3)]
                        cr = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
                        cot = sum(m * n for m, n in zip(u, v)) / max(math.sqrt(sum(m * m for m in cr)), 1e-12)
                        links[p][q] = links[p].get(q, 0.0) + cot
                        links[q][p] = links[q].get(p, 0.0) + cot
        self.u = [p[0] for p in pts]
        self.w = [p[2] for p in pts]
        rows = [(n, [(m, c / sum(links[n].values())) for m, c in links[n].items()]) for n in range(len(pts)) if free[n]]
        for _ in range(self.SWEEPS):
            most = 0.0
            for n, row in rows:
                du = sum(c * self.u[m] for m, c in row) - self.u[n]
                dw = sum(c * self.w[m] for m, c in row) - self.w[n]
                self.u[n] += 1.8 * du
                self.w[n] += 1.8 * dw
                most = max(most, abs(du), abs(dw))
            if most < 1e-5:
                break
        else:
            raise ValueError("the texture's unfolding did not settle (%.5f)" % most)

    def at(self, x, z):
        if not self.pond.holds(x, z):
            return x, z
        a, b = (x - self.x0) / self.STEP, (z - self.z0) / self.STEP
        i, k = min(int(a), self.nx - 2), min(int(b), self.nz - 2)
        a, b, n = a - i, b - k, k * self.nx + i

        def read(f):
            return (f[n] * (1 - a) + f[n + 1] * a) * (1 - b) + (f[n + self.nx] * (1 - a) + f[n + self.nx + 1] * a) * b

        return read(self.u), read(self.w)


def flat_maps(dec):
    """Each surface's texture scale when the game maps it flat from above: {surface: (du/dx, dv/dz)}, from its
    triangles whose uvs follow x and z alone (one scale on every such triangle of the surface), else absent."""
    seen = {}
    for s, strips in dec:
        for st in strips:
            for t in strip_tris(st):
                ps, uvs = [v["p"] for v in t], [v.get("uv") for v in t]
                if None in uvs:
                    continue
                (ax, _ay, az), (bx, _by, bz), (cx, _cy, cz) = ps
                d = (bx - ax) * (cz - az) - (cx - ax) * (bz - az)
                if abs(d) < 1e-6:
                    continue
                m = []
                for k in (0, 1):
                    du1, du2 = uvs[1][k] - uvs[0][k], uvs[2][k] - uvs[0][k]
                    m.append(((du1 * (cz - az) - du2 * (bz - az)) / d, ((bx - ax) * du2 - (cx - ax) * du1) / d))
                if abs(m[0][1]) < 2e-3 and abs(m[1][0]) < 2e-3 and abs(abs(m[0][0]) - abs(m[1][1])) < 2e-3:
                    seen.setdefault(s, []).append((round(m[0][0], 3), round(m[1][1], 3)))
    out = {}
    for s, scales in seen.items():
        best = max(set(scales), key=scales.count)
        if scales.count(best) * 2 > len(scales):
            out[s] = best
    return out


def mid(a, b):
    out = {}
    for k, v in a.items():
        if k == "rgba":
            out[k] = bytes((p + q + 1) // 2 for p, q in zip(v, b[k]))
        elif v is None:
            out[k] = None
        else:
            out[k] = tuple((p + q) / 2 for p, q in zip(v, b[k]))
    return out


def lerp(a, b, t):
    """The vertex dict t of the way from a to b (mid's attributes, at any share)."""
    out = {}
    for k, v in a.items():
        if k == "rgba":
            out[k] = bytes(int(round(p + (q - p) * t)) for p, q in zip(v, b[k]))
        elif v is None:
            out[k] = None
        else:
            out[k] = tuple(p + (q - p) * t for p, q in zip(v, b[k]))
    return out


def centre(tri):
    """The vertex dict at a triangle's centroid."""
    return lerp(lerp(tri[0], tri[1], 0.5), tri[2], 1.0 / 3.0)


def close_t_joints(parts, pond):
    """[(tag, [vertex dict x 3])] with every T joint inside the outline closed: a part touching the outline that has
    another part's corner on one of its edges, seen from above (within 0.1 in height: a decal layer lies a hair over
    the ground it marks), is cut into a fan round its centroid through a point of its own at that corner's place
    (its attributes and height interpolated along the edge). The dig moves a vertex by its place from above, so that
    point moves with the corner instead of a crack opening along the longer edge. -> (parts, parts cut)."""
    cell = 0.5
    grid = {}
    for _tag, tri in parts:
        for v in tri:
            p = v["p"]
            grid.setdefault((int(math.floor(p[0] / cell)), int(math.floor(p[2] / cell))), set()).add(tuple(p))
    out, cut = [], 0
    for tag, tri in parts:
        if not pond.touches([v["p"] for v in tri]):
            out.append((tag, tri))
            continue
        ring, extra = [], False
        for e in range(3):
            a, b = tri[e], tri[(e + 1) % 3]
            pa, pb = a["p"], b["p"]
            dx, dz = pb[0] - pa[0], pb[2] - pa[2]
            dd = dx * dx + dz * dz
            ring.append(a)
            if dd < 1e-12:
                continue
            on = set()
            for i in range(int(math.floor(min(pa[0], pb[0]) / cell)), int(math.floor(max(pa[0], pb[0]) / cell)) + 1):
                for k in range(int(math.floor(min(pa[2], pb[2]) / cell)),
                               int(math.floor(max(pa[2], pb[2]) / cell)) + 1):
                    for q in grid.get((i, k), ()):
                        t = ((q[0] - pa[0]) * dx + (q[2] - pa[2]) * dz) / dd
                        if not 1e-6 < t < 1 - 1e-6:
                            continue
                        if math.hypot(pa[0] + dx * t - q[0], pa[2] + dz * t - q[2]) < 1e-4 and \
                                abs(pa[1] + (pb[1] - pa[1]) * t - q[1]) < 0.1:
                            on.add(round(t, 7))
            for t in sorted(on):
                ring.append(lerp(a, b, t))
                extra = True
        if not extra:
            out.append((tag, tri))
            continue
        cut += 1
        c = centre(tri)
        for i in range(len(ring)):
            out.append((tag, [c, ring[i], ring[(i + 1) % len(ring)]]))
    return out, cut


def subdivide(tri, most, pond):
    """[vertex dict x 3] cut into four by its midpoints until every edge of a part reaching inside the pond's outline
    is at most `most`; a part wholly outside stays whole. Nothing outside the outline moves, so the T joints this
    leaves open no crack."""
    a, b, c = tri
    if not pond.touches([v["p"] for v in tri]):
        return [tri]
    if max(math.dist(a["p"], b["p"]), math.dist(b["p"], c["p"]), math.dist(c["p"], a["p"])) <= most:
        return [tri]
    ab, bc, ca = mid(a, b), mid(b, c), mid(c, a)
    out = []
    for t in ([a, ab, ca], [ab, b, bc], [ca, bc, c], [ab, bc, ca]):
        out += subdivide(t, most, pond)
    return out


def strip_tris(st):
    """A strip's triangles in drawing order and facing (odd ones reversed), joins (a repeated corner) left out."""
    out = []
    for j in range(len(st) - 2):
        t = (st[j], st[j + 1], st[j + 2]) if j % 2 == 0 else (st[j + 2], st[j + 1], st[j])
        if len({tuple(v["p"]) for v in t}) == 3:
            out.append(list(t))
    return out


def tri_key(t):
    return tuple((tuple(round(a, 5) for a in v["p"]), tuple(round(a, 5) for a in (v["uv"] or (0, 0))),
                  bytes(v["rgba"] or b"")) for v in t)


def dig_model(x, pond, gcells, most, unfold, plant=None):
    """plant(geometries, surface_src, texture names, surface names) -> texture_add puts more surfaces in (chip_plants).
    -> (the dug NMO, triangles changed, triangles added, the outside check's mismatches, {counts})."""
    c = E.Xff(x)
    R = c.rodata
    p0 = struct.unpack_from("<I", R, struct.unpack_from("<I", R, c.entry + 0x60)[0] + 0x10)[0]
    lit = (struct.unpack_from("<I", R, p0)[0] & 0xFF) == 4
    dec = E.decode_nmo_vif(x)
    tex, srf, _geos = G.nmo_tables(x)
    keys = ("p", "uv", "rgba") + (("n",) if lit else ())

    def vert(v, two):
        d = {k: v.get(k) for k in keys}
        d["uv"] = d["uv"] or (0.0, 0.0)
        d["rgba"] = d["rgba"] or E.STATIC_COLOUR
        if two:
            d["uv2"] = v.get("uv2") or (0.0, 0.0)
        return d

    flat = flat_maps(dec)
    counts = dict(vertices_moved=0, uvs_unfolded=0, inside_no_ground=0, triangles_rebased=0)

    def from_side(q, s):
        """(which, sign) of the uv that follows the height alone in a triangle the game maps from the side (its steep
        faces, on a surface otherwise mapped flat from above), else None."""
        if not isinstance(pond, OutlinePond) or s not in flat:
            return None
        p, uv = [v["p"] for v in q], [v["uv"] for v in q]
        off = max(abs(uv[i][k] - uv[0][k] - flat[s][k] * (p[i][2 * k] - p[0][2 * k])) for i in (1, 2) for k in (0, 1))
        c = abs(flat[s][0])
        best = min((max(abs(uv[i][k] - uv[0][k] - b * c * (p[i][1] - p[0][1])) for i in (1, 2)), k, b)
                   for k in (0, 1) for b in (1, -1))
        return best[1:] if off > 2e-3 and best[0] < off / 4 else None

    def move(v, s, side=None):
        x_, y, z_ = v["p"]
        h = ground_at(gcells, x_, z_)
        if h is None:
            if pond.holds(x_, z_):
                counts["inside_no_ground"] += 1
            return v
        dy = pond.dug(x_, z_, h) - h
        if y - h > pond.carry or dy == 0.0:
            return v
        v = dict(v)
        v["p"] = (x_, y + dy, z_)
        counts["vertices_moved"] += 1
        if pond.mud:
            v["rgba"] = pond.muddied(v["rgba"], y + dy)
        if side:
            k, b = side
            by = -b * abs(flat[s][0]) * pond.down(gcells, x_, z_, h)
            v["uv"] = (v["uv"][0] + by * (k == 0), v["uv"][1] + by * (k == 1))
            counts["uvs_unfolded"] += 1
        elif s in flat and v.get("uv") is not None:
            fx, fz = unfold.at(x_, z_)
            v["uv"] = (v["uv"][0] + flat[s][0] * (fx - x_), v["uv"][1] + flat[s][1] * (fz - z_))
            counts["uvs_unfolded"] += 1
        return v

    def rebase(q, old):
        """A moved part's uvs shifted by whole repeats toward 0 (the encoder holds +-8), when they changed."""
        if all(a.get("uv") == b.get("uv") for a, b in zip(q, old)):
            return q
        du = math.floor(min(v["uv"][0] for v in q))
        dv = math.floor(min(v["uv"][1] for v in q))
        if du or dv:
            counts["triangles_rebased"] += 1
            q = [dict(v, uv=(v["uv"][0] - du, v["uv"][1] - dv)) for v in q]
        if max(max(v["uv"]) for v in q) >= 8.0:
            raise ValueError("a dug triangle's uvs span 8 repeats or more")
        return q

    geoms, changed, added, outside_in, cut = [], 0, 0, set(), []
    for s, strips in dec:
        two = any("uv2" in v for st in strips for v in st)
        out = []
        for st in strips:
            if len(st) < 3:
                continue
            touch = any(pond.inbox(v["p"][0], v["p"][2]) for v in st)
            if not touch:
                out.append([vert(v, two) for v in st])
                for t in strip_tris(st):
                    outside_in.add((s, tri_key(t)))
                continue
            for t in strip_tris(st):
                t = [vert(v, two) for v in t]
                if not any(pond.inbox(v["p"][0], v["p"][2]) for v in t):
                    out.append(t)
                    outside_in.add((s, tri_key(t)))
                    continue
                parts = subdivide(t, most, pond)
                changed += 1
                added += len(parts) - 1
                cut += [(len(geoms), q) for q in parts]
        geoms.append(dict(surface=s, strips=out))
    cut, counts["t_joints_closed"] = close_t_joints(cut, pond)
    for g, q in cut:
        geoms[g]["strips"].append(rebase([move(v, geoms[g]["surface"], from_side(q, geoms[g]["surface"]))
                                         for v in q], q))
    sources, names = list(range(len(srf))), [n for n, _t in srf]
    more = plant(geoms, sources, tex, names) if plant else []
    nmo = E.encode_nmo_static(x, geoms, sources, lit=lit, names=dict(surfaces=names), texture_add=more)
    seen = set()
    for s, strips in E.decode_nmo_vif(nmo):
        for st in strips:
            for t in strip_tris(st):
                seen.add((s, tri_key(t)))
    missing = len(outside_in - seen)
    if G.nmo_tables(nmo)[0] != tex + [t["name"] for t in more]:
        missing += 1
    return nmo, changed, added, missing, counts


def chip_pieces(disc, cat, cx_, cz_):
    """The area pieces' triangles whose centre lies in the chip's square (what terrain.replace carves), in the world's
    frame: [((x, y, z) x 3, attribute word, (edge 0-1, 1-2, 2-0 a ledge))], and the template CLB (the first piece's
    bytes)."""
    x0, x1, z0, z1 = G.chip_rect(cx_, cz_)
    regions = {}
    for o in cat["terrain"]:
        if abs(o["x"] - cx_) <= 1 and abs(o["z"] - cz_) <= 1:
            regions.setdefault(o["region"], G.area_of_chip(o["x"], o["z"]))
    tris, seen, template = [], set(), None
    for r, a in sorted(regions.items()):
        area = next((ar for ar in cat["area"] if ar["id"] == "world_" + r), None)
        ax_, az_ = G.area_centre(a)
        for g, p in (area or {}).get("parts", []):
            if p in seen:
                continue
            seen.add(p)
            data = disc.files(g)[p]
            m = G.collision_mesh(p, data, 0.0, [])
            d = G.decode_clb(data)
            vs = [(-(v[0] - ax_), v[2], -(v[1] - az_)) for v in m["verts"]]
            for t, dt, led in zip(m["tris"], d["tris"], d["tri_ledges"]):
                q = [vs[i] for i in t[:3]]
                mx, mz = sum(v[0] for v in q) / 3, sum(v[2] for v in q) / 3
                if x0 <= mx < x1 and z0 <= mz < z1:
                    tris.append((q, d["attrs"][dt[3]], led))
                    template = template or data
    return tris, template


WALL = 0.2  # a collision surface whose normal is this near level is a wall


def lowest_left(nmo, pond, gcells):
    """How far over the dug ground the lowest vertex inside the outline stands that the dig left where it was (a
    branch overhead); a rock or bank left standing reads under `carry`."""
    low = math.inf
    for _s, strips in E.decode_nmo_vif(nmo):
        for st in strips:
            for v in st:
                x, y, z = v["p"]
                if not pond.holds(x, z):
                    continue
                h = ground_at(gcells, x, z)
                if h is None:
                    continue
                d = pond.dug(x, z, h)
                if abs(y - d) > 1e-3 and y - h > pond.carry:
                    low = min(low, y - d)
    return low


def etc_field(word):
    """A collision word's ETC field (bits 31..35, tools/census_collision_attributes.py): 4 HORSE_ONLY_STOP, 6
    HORSE_AT, 0 for the ground."""
    return (word >> 31) & 31


def dig_collision(tris, pond, gcells):
    """-> ([(triangle, word, ledges)], surfaces cut, ledge edges lost to a cut). A wall with a non-zero ETC field
    (the large horse-only ones crossing the pond) stays whole and unmoved; every other surface, a rock's walls among
    them, is dug with the ground under it."""
    out, changed, lost, parts = [], 0, 0, []
    for q, word, led in tris:
        if not any(pond.inbox(v[0], v[2]) for v in q) or (
                abs(E._unit_normal(q, (0, 1, 2))[1]) < WALL and etc_field(word)):
            out.append((q, word, led))
            continue
        changed += 1
        lost += sum(led)
        parts += [(word, part) for part in subdivide([dict(p=v) for v in q], pond.refine, pond)]
    parts, _closed = close_t_joints(parts, pond)
    for word, part in parts:
        vs = []
        for v in part:
            x_, y, z_ = v["p"]
            h = ground_at(gcells, x_, z_)
            vs.append((x_, y if h is None or y - h > pond.carry else y + pond.dug(x_, z_, h) - h, z_))
        out.append((vs, word, (False, False, False)))
    return out, changed, lost


def encode_col(template, tris, info=None):
    """The CLB of [(triangle, word, ledges)], every ledge whose edge has a surface on its other side flagged on both
    halves (the game's own flags, carried; one on the chip square's rim, its other half in the next chip, is left out
    and counted in info["ledges_open"])."""
    verts, index, faces, attrs, ai, flagged = [], {}, [], [], {}, []
    for q, word, led in tris:
        ids = []
        for v in q:
            k = tuple(round(a, 5) for a in v)
            if k not in index:
                index[k] = len(verts)
                verts.append(k)
            ids.append(index[k])
        if word not in ai:
            ai[word] = len(attrs)
            attrs.append(word)
        if len(set(ids)) == 3:
            flagged += [(len(faces), e) for e in range(3) if led[e]]
            faces.append((ids[0], ids[1], ids[2], ai[word]))
    links = E.link_edges([(0, i, tuple(t[:3])) for i, t in enumerate(faces)])
    keep = [(i, e) for i, e in flagged if links[i][e] is not None]
    if info is not None:
        info["ledge_halves"] = len(flagged)
        info["ledges_open"] = len(flagged) - len(keep)
    return E.encode_clb_static(template, verts, faces, attrs, info=info, ledges=keep)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("recipe")
    ap.add_argument("out")
    ap.add_argument("--nico")
    ap.add_argument("--name", default="pond_ground")
    ap.add_argument("--plants")
    a = ap.parse_args()
    nico = a.nico or G.default_nico()
    if not nico or not os.path.exists(nico):
        print("UNMEASURED: no NICO.DAT (--nico)")
        return 3
    rec = json.load(open(a.recipe, encoding="utf-8"))
    pond = OutlinePond(rec) if "outline" in rec else Pond(rec)
    cx_, cz_ = rec["chip"]
    disc = G.Disc(nico)
    cat = G.catalog(disc)
    os.makedirs(a.out, exist_ok=True)
    tris, template = chip_pieces(disc, cat, cx_, cz_)
    gcells = ground_tris([q for q, w, _l in tris if not etc_field(w)], WALL)
    pond.set_rim(gcells)
    pond.check_mud()
    unfold = pond.unfold(gcells)
    report = dict(chip=[cx_, cz_], recipe=rec, box=pond.box)
    plants = None
    if a.plants:
        import chip_plants

        def dug_at(x, z):
            h = ground_at(gcells, x, z)
            if h is None:
                raise ValueError("plants: no ground at (%.2f, %.2f)" % (x, z))
            return pond.dug(x, z, h)
        plants = chip_plants.Plants(json.load(open(a.plants, encoding="utf-8")), disc, pond, dug_at)
        for tname, data in plants.texture_files(disc, G.nmo_tables(G.chip_record(disc, 0, cx_, cz_)["xff"])[0]).items():
            with open(os.path.join(a.out, tname + ".nto"), "wb") as f:
                f.write(data)
    ok = True
    for layer in (0, 1):
        r = G.chip_record(disc, layer, cx_, cz_)
        if not r["kind"]:
            continue
        nmo, changed, added, missing, counts = dig_model(r["xff"], pond, gcells,
                                                         pond.refine if layer == 0 else pond.refine_far, unfold,
                                                         plants and (lambda *m, y=layer: plants.add(disc, y, *m)))
        with open(os.path.join(a.out, "%s_lyr%d.nmo" % (a.name, layer)), "wb") as f:
            f.write(nmo)
        low = lowest_left(nmo, pond, gcells)
        if plants:
            report["plants_lyr%d" % layer] = plants.report
        report["lyr%d" % layer] = dict(source=r["name"], bytes=[len(r["xff"]), len(nmo)], triangles_cut=changed,
                                       triangles_added=added, outside_mismatches=missing, lowest_left=low, **counts)
        ok = ok and missing == 0 and counts["inside_no_ground"] == 0
        print("layer %d (%s): %d triangles in the box cut into %d more; outside it %d mismatches; %d vertices moved "
              "(%d uvs unfolded), %d inside with no ground; the lowest vertex left in the outline %.2f over the dug "
              "ground" % (layer, r["name"], changed, added, missing, counts["vertices_moved"], counts["uvs_unfolded"],
                          counts["inside_no_ground"], low))
    dug, cut, lost = dig_collision(tris, pond, gcells)
    info = {}
    clb = encode_col(template, dug, info)
    with open(os.path.join(a.out, "%s_col.clb" % a.name), "wb") as f:
        f.write(clb)
    old = ground_tris([q for q, _w, _l in tris])
    new = ground_tris([q for q, _w, _l in dug])
    back = G.decode_clb(clb)
    bt = []
    for t in back["tris"]:
        bt.append(tuple(tuple(sum(q[k] for _g, q in back["corners"][i]) for k in range(3)) for i in t[:3]))
    bt = ground_tris(bt)
    x0, x1, z0, z1 = G.chip_rect(cx_, cz_)
    worst = worst_enc = 0.0
    n = enc_missing = 0
    xs = x0 + 0.25
    while xs < x1:
        zs = z0 + 0.25
        while zs < z1:
            if not (pond.box[0] - 0.1 <= xs <= pond.box[1] + 0.1 and pond.box[2] - 0.1 <= zs <= pond.box[3] + 0.1):
                h0, h1, h2 = height_under(old, xs, zs), height_under(new, xs, zs), height_under(bt, xs, zs)
                n += 1
                if (h0 is None) != (h1 is None):
                    worst = math.inf
                elif h0 is not None:
                    worst = max(worst, abs(h0 - h1))
                    if h2 is None or abs(h0 - h2) > 0.01:
                        enc_missing += 1
                    else:
                        worst_enc = max(worst_enc, abs(h0 - h2))
            zs += 0.5
        xs += 0.5
    mx, mz = pond.middle()
    deepest = min(pond.dug(mx, mz, height_under(old, mx, mz) or 0.0), 0.0)
    report["collision"] = dict(triangles=[len(tris), len(dug)], triangles_cut=cut, grid_points=n,
                               outside_worst=worst, outside_worst_encoded=worst_enc,
                               outside_no_surface_encoded=enc_missing, bed_at_centre=deepest,
                               attributes=len({w for _q, w, _l in dug}),
                               ledges=dict(game_halves=sum(sum(l) for _q, _w, l in tris), lost_to_cuts=lost,
                                           kept_halves=info["ledge_halves"] - info["ledges_open"],
                                           open_halves=info["ledges_open"], encoded=info.get("ledges"),
                                           read_back=back["ledges"]))
    ok = ok and worst <= 1e-3
    print("collision: %d triangles in the chip's square (%d cut), %d after; outside the box over %d points the "
          "highest surface differs by %.6f (after encoding: within %.4f, %d points off by over 0.01 or with none); "
          "the bed at the centre %.2f" % (len(tris), cut, len(dug), n, worst, worst_enc, enc_missing, deepest))
    with open(os.path.join(a.out, "%s_report.json" % a.name), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=1)
    print("checks %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, struct.error) as e:
        print("failed: %s" % e)
        sys.exit(2)

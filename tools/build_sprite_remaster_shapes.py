#!/usr/bin/env python3
"""Write src/manager/sprite/sprite_remaster_shapes.inc: each table cell's approved shape as primitives.

    python tools/build_sprite_remaster_shapes.py --cells DIR [--check] [--sheet PNG [--k N]] --lato TTF

DIR is the output of `tools/extract_text_sprite_cells.py --out DIR`; the cells are build_sprite_remaster_table.py's.
The geometry is the approved preview's (make_preview.py, not published), its SVG paths copied here
verbatim, placed and sized from each cell's own art as the preview did from the English pages. Primitives are in
texels from the cell's top left, the frame of SpriteBackend's quad:

    fill   rings of a flattened path, nonzero or evenodd, one colour and opacity. A stroke is written as fill
           rings, one per segment and one per join (miter, limit 4, as SVG), all wound one way, so nonzero fills
           their union. With stops, colour and opacity follow a vertical SVG linear gradient instead, read at each
           pixel row's centre.
    image  the cell's art, a texel per square, alpha 12 of 255 or less dropped: the preview's px_svg cards.

Painted in order, over, 4x4 samples a pixel, by spriteremaster::paintShape. --sheet writes the shapes rasterised by
the same rule at scale k (default 4) beside the art, for checking by eye. --check compares instead of writing.
A SMOOTH family has no primitives: the backend smooths its page's resident art (spriteremaster::smoothedPiece), and
this tool writes only the TM sign it stamps back, drawn with --lato.
Exit: 0 ok / 1 differs / 2 failed check.
"""
import argparse
import json
import math
import os
import re
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sprite_remaster_table import ROOT, entries, shape_name  # noqa: E402

OUT = os.path.join(ROOT, "src", "manager", "sprite", "sprite_remaster_shapes.inc")
WHITE = (0xFFFFFF, 1.0)


def arc_points(x, y, rx, ry, phi, large, sweep, ex, ey, n=32):
    """SVG's endpoint arc (SVG 1.1 F.6.5) as n points after (x, y), ending at (ex, ey)."""
    c, s = math.cos(math.radians(phi)), math.sin(math.radians(phi))
    hx, hy = (x - ex) / 2, (y - ey) / 2
    x1, y1 = c * hx + s * hy, -s * hx + c * hy
    lam = x1 * x1 / (rx * rx) + y1 * y1 / (ry * ry)
    if lam > 1:
        rx, ry = rx * math.sqrt(lam), ry * math.sqrt(lam)
    num_ = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1
    coef = math.sqrt(max(0.0, num_ / (rx * rx * y1 * y1 + ry * ry * x1 * x1)))
    if large == sweep:
        coef = -coef
    cx1, cy1 = coef * rx * y1 / ry, -coef * ry * x1 / rx
    cx, cy = c * cx1 - s * cy1 + (x + ex) / 2, s * cx1 + c * cy1 + (y + ey) / 2
    t1 = math.atan2((y1 - cy1) / ry, (x1 - cx1) / rx)
    dt = math.atan2((-y1 - cy1) / ry, (-x1 - cx1) / rx) - t1
    if sweep and dt < 0:
        dt += 2 * math.pi
    elif not sweep and dt > 0:
        dt -= 2 * math.pi
    pts = []
    for k in range(1, n + 1):
        t = t1 + dt * k / n
        pts.append((cx + rx * math.cos(t) * c - ry * math.sin(t) * s, cy + rx * math.cos(t) * s + ry * math.sin(t) * c))
    pts[-1] = (ex, ey)
    return pts


def parse_path(d, seg=8):
    """Absolute M L H V Q C A Z only (all the preview's paths use): a list of (points, closed) subpaths."""
    toks = re.findall(r"[MLHVQCAZ]|-?(?:\d+\.?\d*|\.\d+)", d)
    subs, cur, cmd, i = [], None, None, 0
    x = y = 0.0

    def num():
        nonlocal i
        v = float(toks[i])
        i += 1
        return v

    while i < len(toks):
        t = toks[i]
        if t in "MLHVQCAZ":
            cmd = t
            i += 1
            if cmd == "Z":
                cur[1] = True
                x, y = cur[0][0]
                cmd = None
                continue
        elif cmd is None:
            raise ValueError("path: number without a command in %r" % d)
        if cmd == "M":
            x, y = num(), num()
            cur = [[(x, y)], False]
            subs.append(cur)
            cmd = "L"
        elif cmd == "L":
            x, y = num(), num()
            cur[0].append((x, y))
        elif cmd == "H":
            x = num()
            cur[0].append((x, y))
        elif cmd == "V":
            y = num()
            cur[0].append((x, y))
        elif cmd == "Q":
            cx, cy, ex, ey = num(), num(), num(), num()
            for k in range(1, seg + 1):
                t_ = k / seg
                cur[0].append(((1 - t_) ** 2 * x + 2 * (1 - t_) * t_ * cx + t_ * t_ * ex,
                               (1 - t_) ** 2 * y + 2 * (1 - t_) * t_ * cy + t_ * t_ * ey))
            x, y = ex, ey
        elif cmd == "A":
            rx, ry, phi, large, sweep, ex, ey = (num() for _ in range(7))
            cur[0].extend(arc_points(x, y, rx, ry, phi, int(large), int(sweep), ex, ey))
        elif cmd == "C":
            ax, ay, bx, by, ex, ey = num(), num(), num(), num(), num(), num()
            for k in range(1, 2 * seg + 1):
                t_ = k / (2 * seg)
                s_ = 1 - t_
                cur[0].append((s_ ** 3 * x + 3 * s_ * s_ * t_ * ax + 3 * s_ * t_ * t_ * bx + t_ ** 3 * ex,
                               s_ ** 3 * y + 3 * s_ * s_ * t_ * ay + 3 * s_ * t_ * t_ * by + t_ ** 3 * ey))
            x, y = ex, ey
    out = []
    for pts, closed in subs:
        if closed and len(pts) > 1 and np.allclose(pts[0], pts[-1]):
            pts = pts[:-1]
        out.append((pts, closed))
    return out


def area(p):
    return 0.5 * sum(p[i][0] * p[i - 1][1] - p[i - 1][0] * p[i][1] for i in range(len(p)))


def wound(p):
    return p if area(p) >= 0 else p[::-1]


def stroke(subs, width, limit=4.0):
    """SVG stroke (butt caps, miter joins) as rings all wound one way."""
    hw = width / 2
    rings = []
    for pts, closed in subs:
        n = len(pts)
        segs = [(pts[i], pts[i + 1]) for i in range(n - 1)] + ([(pts[-1], pts[0])] if closed else [])
        dirs = []
        for a, b in segs:
            dx, dy = b[0] - a[0], b[1] - a[1]
            ln = math.hypot(dx, dy)
            dirs.append((dx / ln, dy / ln))
            nx, ny = -dy / ln * hw, dx / ln * hw
            rings.append(wound([(a[0] + nx, a[1] + ny), (a[0] - nx, a[1] - ny), (b[0] - nx, b[1] - ny), (b[0] + nx, b[1] + ny)]))
        joins = range(len(segs)) if closed else range(1, len(segs))
        for j in joins:
            d1, d2 = dirs[j - 1], dirs[j]
            p = segs[j][0]
            n1, n2 = (-d1[1], d1[0]), (-d2[1], d2[0])
            turn = d2[0] * n1[0] + d2[1] * n1[1]
            if abs(turn) < 1e-9:
                continue
            s = -1.0 if turn > 0 else 1.0
            a = (p[0] + s * n1[0] * hw, p[1] + s * n1[1] * hw)
            b = (p[0] + s * n2[0] * hw, p[1] + s * n2[1] * hw)
            dot = n1[0] * n2[0] + n1[1] * n2[1]
            if 1.0 + dot > 1e-9 and math.sqrt(2.0 / (1.0 + dot)) <= limit:
                tip = (p[0] + s * (n1[0] + n2[0]) * hw / (1 + dot), p[1] + s * (n1[1] + n2[1]) * hw / (1 + dot))
                rings.append(wound([p, a, tip, b]))
            else:
                rings.append(wound([p, a, b]))
    return rings


def moved(rings, dx, dy):
    return [[(x + dx, y + dy) for x, y in r] for r in rings]


def fill(d, colour=WHITE, rule="NonZero"):
    return dict(kind="fill", rings=[p for p, _ in parse_path(d)], rule=rule, rgb=colour[0], alpha=colour[1])


def ink_box(crop, thr=0, min_count=1):
    a = crop[..., 3]
    cols = np.where((a > thr).sum(axis=0) >= min_count)[0]
    rows = np.where((a > thr).sum(axis=1) >= min_count)[0]
    return int(cols[0]), int(rows[0]), int(cols[-1]) + 1, int(rows[-1]) + 1


# make_preview.py ARROW: the selection arrow on the art's ink box.
def arrow(e):
    x0, y0, x1, y1 = ink_box(e["crop"])
    W, H = x1 - x0, y1 - y0
    d = f"M0 .25Q0 0 .25 0H3L{W} {H / 2}L3 {H}H.25Q0 {H} 0 {H - .25}Z"
    p = fill(d)
    p["rings"] = moved(p["rings"], x0, y0)
    return [p]


# make_preview.py box(): a rounded square ring; BOX_ON adds the centre square and four corner strokes.
def box_path(w, h):
    return (f"M.25 0H{w - .25}Q{w} 0 {w} .25V{h - .25}Q{w} {h} {w - .25} {h}H.25Q0 {h} 0 {h - .25}V.25Q0 0 .25 0Z"
            f"M1 1V{h - 1}H{w - 1}V1Z")


def box_off(e):
    x0, y0, x1, y1 = ink_box(e["crop"], 100, 3)
    p = fill(box_path(x1 - x0, y1 - y0), rule="EvenOdd")
    p["rings"] = moved(p["rings"], x0, y0)
    return [p]


def box_on(e):
    x0, y0, x1, y1 = ink_box(e["crop"], 100, 3)
    w, h = x1 - x0, y1 - y0
    ring = fill(box_path(w, h), rule="EvenOdd")
    centre = fill(f"M{w * .3} {h * .3}H{w * .7}V{h * .7}H{w * .3}Z")
    lines = (f"M1 1 {w * .3} {h * .3}M{w - 1} 1 {w * .7} {h * .3}M1 {h - 1} {w * .3} {h * .7}"
             f"M{w - 1} {h - 1} {w * .7} {h * .7}")
    strokes = dict(kind="fill", rings=stroke(parse_path(lines), .9), rule="NonZero", rgb=WHITE[0], alpha=WHITE[1])
    out = [ring, centre, strokes]
    for p in out:
        p["rings"] = moved(p["rings"], x0, y0)
    return out


# make_preview.py arrows_card: each arrow on its strong ink (alpha > 100), in the art's colour at its bottom middle.
def page_arrow(e):
    c = e["crop"]
    x0, y0, x1, y1 = ink_box(c, 100)
    w, h = x1 - x0, y1 - y0
    q = c[y1 - 1, (x0 + x1 - 1) // 2]
    if "OPTIONS_MENU_CURSOR" in e["parts"]:
        pts = [(0, 0), (3, 0), (w, h / 2), (3, h), (0, h)]
    else:
        pts = [(0, h), (0, h - 2.5), (w / 2, 0), (w, h - 2.5), (w, h)]
    return [dict(kind="fill", rings=[[(x0 + a, y0 + b) for a, b in pts]], rule="NonZero",
                 rgb=(int(q[0]) << 16) | (int(q[1]) << 8) | int(q[2]), alpha=round(int(q[3]) / 255, 2))]


def image(e):
    c = e["crop"].copy()
    c[c[..., 3] <= 12] = 0
    return [dict(kind="image", rgba=c)]


# make_preview.py CHECK, drawn on the 36x24 crop at 92,103 of tex_time_attack_font_uk. Its outline pokes 1.4 texels
# above and 0.25 left of that page's cell (93,105,35,23), so it moves down and right until it fits, uncut.
CHECK = "M1.7 10.3H5.5L11.5 16.6 31.4 1.4 34 1.2 12.6 22H9.8Z"


def ta_check(e):
    u, v = e["rect"][:2]
    face = fill(CHECK)
    edge = dict(kind="fill", rings=stroke(parse_path(CHECK), 1.0), rule="NonZero", rgb=0x20202A, alpha=1.0)
    allp = [p for r in edge["rings"] for p in r]
    dx = 92 - u
    dy = 103 - v
    dx += max(0.0, -(min(x for x, _ in allp) + dx))
    dy += max(0.0, -(min(y for _, y in allp) + dy))
    if min(x for x, _ in allp) + dx < 0 or max(x for x, _ in allp) + dx > e["rect"][2] or \
            max(y for _, y in allp) + dy > e["rect"][3]:
        raise SystemExit("FAIL: the check mark does not fit %s %s" % (e["page"], e["rect"]))
    for p in (face, edge):
        p["rings"] = moved(p["rings"], dx, dy)
    return [face, edge]


def poly_on(pts, box, rgb=WHITE[0], alpha=WHITE[1], size=None):
    """A make_preview.py polygon drawn on an ink box (x0, y0, x1, y1); with size (w, h), from the preview's own box,
    scaled to this one."""
    x0, y0, x1, y1 = box
    sx, sy = ((x1 - x0) / size[0], (y1 - y0) / size[1]) if size else (1.0, 1.0)
    return dict(kind="fill", rings=[[(x0 + a * sx, y0 + b * sy) for a, b in pts]], rule="NonZero", rgb=rgb, alpha=alpha)


def sel_shape(w, h):
    return [(0, 0), (3, 0), (w, h / 2), (3, h), (0, h)]


def white_box(c, a_min=0, rgb_min=0xF0):
    m = (c[..., 3] > a_min) & (c[..., :3].min(axis=2) >= rgb_min)
    ys, xs = np.where(m)
    return int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1


# make_preview.py TITLE_SVG on the arrow's white texels: the German and Spanish pictures add a dark glow round it,
# which titlepolish::plainArrow drops as well.
def title_arrow(e):
    x0, y0, x1, y1 = white_box(e["crop"])
    return [poly_on(sel_shape(x1 - x0, y1 - y0), (x0, y0, x1, y1))]


# make_preview.py BONUS_SVG (pointed top) and CFG_SVG, drawn on the English art's 8x6 and 14x11 ink boxes.
def bonus_arrow(e):
    return [poly_on([(4, 0), (8, 3.6), (8, 6), (0, 6), (0, 3.6)], ink_box(e["crop"]), size=(8, 6))]


def cfg_arrow(e):
    return [poly_on([(0, 3), (8, 3), (8, 0), (9, 0), (14, 5.5), (9, 11), (8, 11), (8, 8), (0, 8)], ink_box(e["crop"]),
                    size=(14, 11))]


# make_preview.py LANG_SVG: the arrow on its white texels over its shadow one texel down and right, in the shadow
# texels' mean colour and opacity.
def lang_arrow(e):
    c = e["crop"]
    x0, y0, x1, y1 = white_box(c, 200, 201)
    shade = (c[..., 3] > 0) & (c[..., 0] <= 200)
    rgb = [int(round(v)) for v in c[shade][:, :3].mean(axis=0)]
    alpha = round(float(c[shade][:, 3].mean()) / 255, 3)
    pts = sel_shape(x1 - x0, y1 - y0)
    return [poly_on(pts, (x0 + 1, y0 + 1, x1 + 1, y1 + 1), (rgb[0] << 16) | (rgb[1] << 8) | rgb[2], alpha),
            poly_on(pts, (x0, y0, x1, y1))]


def arc(cx, cy, r, a0, a1, n=24):
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
             cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]


def mirrored(p, w):
    return dict(p, rings=[[(w - x, y) for x, y in r][::-1] for r in p["rings"]])


# make_preview.py meter(), in the 64x9 frame it assembles: caps 3 wide at 0 and 61, the centre between. The game draws
# the centre at any width, so its pieces are only rows; a cap's arcs, which reach x 4 there, are cut at its edge,
# where they meet the centre's rows within 0.17 texel.
METER_DARK, METER_LINE = 0x212121, 0x282828


def meter_left_waku():
    def stroked(pts, rgb):
        return dict(kind="fill", rings=stroke([(pts, False)], 1.0), rule="NonZero", rgb=rgb, alpha=1.0)
    return [stroked(arc(4, 5, 3.5, 90, 180), METER_LINE), stroked(arc(4, 4, 3.5, 270, 90), 0xFFFFFF),
            stroked(arc(4, 4, 2.5, 270, 180), METER_LINE)]


def meter_left_mask():
    return [dict(kind="fill", rings=[[(4 + 3 * x, 4.25 + 3.25 * y) for x, y in arc(0, 0, 1, 270, 90)]],
                 rule="NonZero", rgb=METER_DARK, alpha=1.0)]


def rows(w, spans):
    return [dict(kind="fill", rings=[[(0, a), (w, a), (w, b), (0, b)]], rule="NonZero", rgb=rgb, alpha=1.0)
            for a, b, rgb in spans]


def meter(e):
    part = e["parts"][0]
    w = e["rect"][2]
    if len(e["parts"]) != 1:
        raise SystemExit("FAIL: meter cell %s holds %s" % (e["rect"], e["parts"]))
    if part.endswith("WAKU_CENTER_sizeaffect"):
        return rows(w, [(0, 1, 0xFFFFFF), (1, 2, METER_LINE), (7, 8, 0xFFFFFF), (8, 9, METER_LINE)])
    if part.endswith("MASK_CENTER_sizeaffect"):
        return rows(w, [(1, 7.5, METER_DARK)])
    left = meter_left_waku() if "WAKU" in part else meter_left_mask()
    return left if part.endswith("LEFT") else [mirrored(p, w) for p in left]


# The fill (MEMOCA_ACS_METER_BAR, its BLUR over it) spans the whole frame, 230 x 9 texels, when full: the game draws
# texels u 0..31 of the 32-wide cell over it, and while it fills a slice u 0..n at 7.1875 to the texel. Its art is
# square-ended, so its canvas holds the mask's rounded shape (meter() of make_preview.py) in the frame's texels, laid
# so that u 0..31 is the frame; the canvas runs on to u 32, past the frame's right end.
FILL_W, FILL_H = 230, 9
FILL_U = 31  # the u the full fill reaches
FILL_CW = 238  # canvas texels across the cell's 32: 230 * 32 / 31, rounded up
FILL_SX = FILL_CW * FILL_U / 32 / FILL_W  # canvas texels per frame texel


def fill_outline(n=24):
    left = [(4 + 3 * x, 4.25 + 3.25 * y) for x, y in arc(0, 0, 1, 90, 270, n)]
    right = [(FILL_W - 4 + 3 * x, 4.25 + 3.25 * y) for x, y in arc(0, 0, 1, -90, 90, n)]
    return [(x * FILL_SX, y) for x, y in left + right]


def clip(poly, hull):
    """poly cut by the convex hull (both wound one way): Sutherland-Hodgman."""
    s = area(hull) < 0  # area() is the negated shoelace sum
    for i in range(len(hull)):
        a, b = hull[i - 1], hull[i]

        def inside(p):
            return ((b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]) >= 0) == s

        def cut(p, q):
            d1 = (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
            d2 = (b[0] - a[0]) * (q[1] - a[1]) - (b[1] - a[1]) * (q[0] - a[0])
            t = d1 / (d1 - d2)
            return (p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t)

        out = []
        for j in range(len(poly)):
            p, q = poly[j - 1], poly[j]
            if inside(q):
                if not inside(p):
                    out.append(cut(p, q))
                out.append(q)
            elif inside(p):
                out.append(cut(p, q))
        poly = out
        if not poly:
            break
    return poly


def check_fill_layout(cells_dir):
    """Every layout places the fill over the frame: 230 x 9, the caps' outer edges at -115 and 115."""
    d = json.load(open(os.path.join(cells_dir, "cells.json"), encoding="utf-8"))
    for c in d["cells"]:
        p = c.get("part", "")
        if not p.startswith("MEMOCA_ACS_METER_"):
            continue
        if "_BAR" in p:
            ok = abs(c["w"] * c["sx"] - FILL_W) < 0.01 and abs(c["h"] * c["sy"] - FILL_H) < 0.01 and c["x"] == -115
        elif p.endswith(("_LEFT", "_RIGHT")):
            ok = abs(c["x"]) == 113.5 and c["sx"] == 1.0
        else:
            ok = abs(c["w"] * c["sx"] - (FILL_W - 6)) < 0.01 and c["x"] == 0
        if not ok:
            raise SystemExit("FAIL: %s in %s is not placed as the fill assumes" % (p, c["parts_def"]))


def meter_fill(e):
    c = e["crop"].astype(float)
    hull = fill_outline()
    if (c[..., 3] != c[0, 0, 3]).any():
        raise SystemExit("FAIL: meter fill %s has uneven alpha" % (e["rect"],))
    alpha = round(c[0, 0, 3] / 255, 3)
    cols = c[..., :3].mean(axis=0)  # the art's rows differ by one step of dither only
    if (np.ptp(c[..., :3], axis=(0, 1)) == 0).all():
        rgb = tuple(int(v) for v in c[0, 0, :3])
        return [dict(kind="fill", rings=[hull], rule="NonZero", rgb=(rgb[0] << 16) | (rgb[1] << 8) | rgb[2],
                     alpha=alpha)]
    # Bands four to an art column, each in the bilinear colour at its middle; a band reaches into the next, which
    # paints over it, so neighbours leave no seam.
    n = 4 * c.shape[1]
    step = FILL_CW / n
    out = []
    for i in range(n):
        u = (i + 0.5) * c.shape[1] / n - 0.5  # the cell's u at the band's middle, less the texel centre
        j = int(math.floor(u))
        t = u - j
        a, b = cols[max(0, min(j, c.shape[1] - 1))], cols[max(0, min(j + 1, c.shape[1] - 1))]
        col = [int(round(a[k] * (1 - t) + b[k] * t)) for k in range(3)]
        x0, x1 = i * step, min(FILL_CW, (i + 2) * step) if i + 1 < n else FILL_CW
        ring = clip([(x0, 0), (x1, 0), (x1, FILL_H), (x0, FILL_H)], hull)
        if len(ring) >= 3:
            out.append(dict(kind="fill", rings=[ring], rule="NonZero", rgb=(col[0] << 16) | (col[1] << 8) | col[2],
                            alpha=alpha))
    return out


def gradient(p, stops, y0=None, y1=None):
    """An SVG linearGradient from (0, y0) to (0, y1), stops (offset, rgb, opacity); y0 and y1 default to the path's
    bounding box (gradientUnits objectBoundingBox, x1 = x2)."""
    ys = [y for r in p["rings"] for _, y in r]
    p["grad"] = dict(y0=min(ys) if y0 is None else y0, y1=max(ys) if y1 is None else y1, stops=stops)
    return p


def circle(cx, cy, r, colour, n=48):
    return dict(kind="fill", rings=[[(cx + r * math.cos(2 * math.pi * k / n), cy + r * math.sin(2 * math.pi * k / n))
                                     for k in range(n)]], rule="NonZero", rgb=colour, alpha=1.0)


# make_preview.py CURSOR, drawn on the art's ink box, which is 10x14 at 11,7 of tex_map_cursor's 32x32.
def map_cursor(e):
    x0, y0, x1, y1 = ink_box(e["crop"])
    if (x1 - x0, y1 - y0) != (10, 14):
        raise SystemExit("FAIL: tex_map_cursor's ink is %dx%d, not the preview's 10x14" % (x1 - x0, y1 - y0))
    body = gradient(fill("M4.7 1H5.3L9 11.1V13H8.5L5 9.8L1.5 13H1V11.1Z"),
                    [(0.0, 0xFF9708, 1.0), (0.5, 0xFFCD88, 1.0), (1.0, 0xFFFFFF, 1.0)])
    out = [fill("M4.3 0H5.7L10 11V14H8L5 11.2L2 14H0V11Z", (0x000000, 1.0)), body, circle(5, 9, 2.2, 0x000000),
           circle(5, 9, 1.1, 0x21606A)]
    for p in out:
        p["rings"] = moved(p["rings"], x0, y0)
        if "grad" in p:
            p["grad"]["y0"] += y0
            p["grad"]["y1"] += y0
    return out


# make_preview.py CONE, in tex_map_cursor_vector's own texels: the fill's opacity grows towards the apex, and the edge
# lines fade out towards the arc.
def map_cone(e):
    if e["rect"][2:] != (64, 64):
        raise SystemExit("FAIL: tex_map_cursor_vector is %dx%d, not 64x64" % e["rect"][2:])
    face = gradient(fill("M29.6 26.5 10 7.6A38.3 38.3 0 0 1 53 7.6L33.4 26.5Q31.5 21.5 29.6 26.5Z"),
                    [(0.0, 0x549AAC, 0.19), (1.0, 0x549AAC, 0.46)])
    lines = gradient(dict(kind="fill", rings=stroke(parse_path("M10 7.6 30 26.9M53 7.6 33 26.9"), 1.0),
                          rule="NonZero", rgb=0xDFE6E8, alpha=1.0),
                     [(0.0, 0xDFE6E8, 0.95), (1.0, 0xDFE6E8, 0.0)], 26.9, 7.6)
    return [face, lines]


def octagon(x0, y0, x1, y1, c):
    return f"M{x0 + c} {y0}H{x1 - c}L{x1} {y0 + c}V{y1 - c}L{x1 - c} {y1}H{x0 + c}L{x0} {y1 - c}V{y0 + c}Z"


# make_preview.py ARMS, in tex_arms_icon_bg's own texels: the diagonal cut is where the art's top edge (row 7, alpha
# over 200) starts, less 11.
def arms_panel(e):
    top = np.where(e["crop"][7, :, 3] > 200)[0]
    cut = int(top[0]) - 11
    if cut != 3:
        raise SystemExit("FAIL: tex_arms_icon_bg's cut is %d texels, not the preview's 3" % cut)
    face = fill(octagon(12, 8, 51, 54, cut), (0xFFFFFF, 0.25))
    edge = dict(kind="fill", rings=stroke(parse_path(octagon(12, 8, 51, 54, cut)), 2.0), rule="NonZero",
                rgb=0x25323C, alpha=1.0)
    inner = dict(kind="fill", rings=stroke(parse_path(octagon(13.5, 9.5, 49.5, 52.5, max(cut - .6, 1))), 1.0),
                 rule="NonZero", rgb=0xFFFFFF, alpha=0.75)
    return [face, edge, inner]


# make_preview.py LOGO_UP: the title logo's page smoothed at SMOOTH_SCALE by the backend, then its TM sign, which the
# smoothing loses, cleared (pixels CLEAR, inclusive, as PIL's rectangle) and stamped back in Lato-Bold 13 px at MARK_AT,
# white at the glyphs' coverage, as PIL's paste of a colour through a mask leaves it on the cleared pixels.
SMOOTH = {"logo"}
SMOOTH_SCALE = 4
CLEAR = (148 * 4, 74 * 4, 155 * 4, 79 * 4)
MARK_AT = (148 * 4, 75 * 4)


def mark(lato):
    from PIL import ImageDraw, ImageFont
    m = Image.new("L", (40 * 4, 12 * 4), 0)
    ImageDraw.Draw(m).text((0, 0), "TM", font=ImageFont.truetype(lato, 13), fill=255)
    m = np.array(m.crop(m.getbbox()))
    h, w = m.shape
    if not (CLEAR[0] <= MARK_AT[0] and MARK_AT[0] + w <= CLEAR[2] + 1 and CLEAR[1] <= MARK_AT[1] and
            MARK_AT[1] + h <= CLEAR[3] + 1):
        raise SystemExit("FAIL: the TM sign (%dx%d) leaves the cleared rect" % (w, h))
    return m
# make_preview.py assembled() (player) and boss_bar() (colossus), re-expressed by part. Bar coordinates: x 0 is the
# centre's left edge, the left end's cell is x -w..0 and the right end's cell is its mirror; y is the cell row, which
# every part of a bar shares (they are drawn at one y and height). Rows, columns and colours are the page's art; the
# cards were composites of their own size, so their geometry is kept in proportion to the art's rows. A cap stroke's
# corner per card: (corner height / half height, first control point's share of the corner width, second control
# point's share of the corner height), outer and inner, from CAP_L and boss_bar()'s cap. Only the player card has
# CAP_GLOW; its grey rect at rows 8-11 is left out, the art being clear there.
CAPS = {"player_life_all3": dict(outer=(4.9 / 6.5, 1.7 / 2.7, 2.1 / 4.9), inner=(3.9 / 5.5, 1.1 / 1.7, 1.7 / 3.9),
                                 glow=True),
        "boss_life_all": dict(outer=(3.7 / 5.5, 1.7 / 2.7, 1.5 / 3.7), inner=(2.7 / 4.5, 1.1 / 1.7, 1.3 / 2.7),
                              glow=False)}
ARC = 16


def colour(q):
    return (int(q[0]) << 16) | (int(q[1]) << 8) | int(q[2]), round(int(q[3]) / 255, 3)


def solid(rings, q, rule="NonZero"):
    rgb, a = colour(q)
    return dict(kind="fill", rings=rings, rule=rule, rgb=rgb, alpha=a)


def box(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def plain_column(crop):
    """The column of the period the most columns share: a column with no dent or notch."""
    cols = [tuple(crop[:, x, 3]) for x in range(crop.shape[1])]
    best = max(set(cols), key=cols.count)
    return cols.index(best)


def frame_rows(centre):
    p = plain_column(centre)
    rows = [r for r in range(centre.shape[0]) if centre[r, p, 3] > 0]
    top = [r for r in rows if r < centre.shape[0] // 2]
    low = [r for r in rows if r >= centre.shape[0] // 2]
    return p, top, low


def periodic(rings, period, x0, x1):
    """Each ring, and its copies a period left and right where they reach into the period."""
    out = []
    for r in rings:
        lo, hi = min(x for x, _ in r), max(x for x, _ in r)
        for s in (-period, 0, period):
            if lo + s < x1 and hi + s > x0:
                out.append([(x + s, y) for x, y in r])
    return out


def band(cx, y0, h0, y1, h1):
    if h1 == 0:
        return [(cx - h0, y0), (cx + h0, y0), (cx, y1)]
    return [(cx - h0, y0), (cx + h0, y0), (cx + h1, y1), (cx - h1, y1)]


def frame_centre(c):
    """The edge lines in the art's row colours; each dent one triangle in its own rows' colours (dent_down, dent_up)."""
    p, top, low = frame_rows(c)
    w = c.shape[1]
    out = [solid([box(0, r, w, r + 1)], c[r, p]) for r in top + low]
    layers = [{}, {}, {}]
    t1, b1 = top[1], low[-2]
    for x in range(w):
        cx = x + .5
        if c[t1 + 2, x, 3] > 40 and c[t1 + 2, p, 3] == 0:
            base = t1
            for n, (ring, q) in enumerate(((band(cx, base, .9, base + 2.02, .3), c[base + 1, x]),
                                           (band(cx, base + 2, .3, base + 3, 0), c[base + 2, x]),
                                           (band(cx, base, .55, base + 1.5, 0), c[base, x]))):
                layers[n].setdefault(tuple(int(v) for v in q), []).append(ring)
        if c[b1 - 2, x, 3] > 40 and c[b1 - 2, p, 3] == 0:
            base = b1 + 1
            for n, (ring, q) in enumerate(((band(cx, base, .9, base - 2.02, .3), c[base - 2, x]),
                                           (band(cx, base - 2, .3, base - 3, 0), c[base - 3, x]),
                                           (band(cx, base, .55, base - 1.5, 0), c[base - 1, x]))):
                layers[n].setdefault(tuple(int(v) for v in q), []).append(ring)
    for layer in layers:
        for q, rings in sorted(layer.items()):
            if q[3] > 0:
                out.append(solid(periodic(rings, w, 0, w), q))
    return out


def bracket(xv, y0, y1, corner):
    """A cap stroke's path: from the joint along the edge line, an elliptical corner, down, and back (CAP_L)."""
    ratio, f1, f2 = corner
    dy = ratio * (y1 - y0) / 2
    x1 = 0.2 - f1 * (0.2 - xv)
    return (f"M0.6 {y0}H0.2C{x1:.4f} {y0} {xv} {y0 + f2 * dy:.4f} {xv} {y0 + dy:.4f}V{y1 - dy:.4f}"
            f"C{xv} {y1 - f2 * dy:.4f} {x1:.4f} {y1} 0.2 {y1}H0.6")


def frame_end(end, centre, page):
    """The left cap in bar coordinates: a bracket of the art's two edge columns whose strokes run into the edge lines,
    and on the player bar CAP_GLOW, its highlight joining the top highlight line and its band the bottom one."""
    cap = CAPS[page]
    p, top, low = frame_rows(centre)
    w = end.shape[1]
    col = int(np.where(end[..., 3].max(axis=0) > 0)[0][0])
    mid = end.shape[0] // 2
    xo = col - w + .5
    out = []
    if cap["glow"]:
        t2, b2, xg = top[2], low[-3], xo + 1.5
        out.append(solid([pts for pts, _ in parse_path(
            f"M0.6 {t2}H0.2C-0.5 {t2} {xg} {t2 + 1.4} {xg} {t2 + 3.4}V{t2 + 4.6}L0.1 {t2 + 3.1}"
            f"C0.1 {t2 + 2} 0.2 {t2 + 1} 0.6 {t2 + 1}Z", ARC // 2)], centre[t2, p]))
        out.append(solid([box(xg + .2, b2 - 1, 0.2, b2 + .5)], centre[b2, p]))
    out.append(solid(stroke(parse_path(bracket(xo, top[0] + .5, low[-1] + .5, cap["outer"]), ARC // 2), 1.0),
                     end[mid, col]))
    out.append(solid(stroke(parse_path(bracket(xo + 1, top[1] + .5, low[-2] + .5, cap["inner"]), ARC // 2), 1.0),
                     end[mid, col + 1]))
    return out, xo


def back_rows(back):
    p = plain_column(back)
    rows = [r for r in range(back.shape[0]) if back[r, p, 3] > 0]
    return p, rows[0], rows[-1], rows[0] - .5, rows[-1] + 1.5


def back_centre(c):
    """The backing in the art's colour, each square notch a small triangular cut-out the size of the pixel."""
    p, r0, r1, y0, y1 = back_rows(c)
    w = c.shape[1]
    holes = []
    for x in range(w):
        if c[r0, x, 3] < 40:
            t = .1 / (r0 + 1.05 - y0 + .1)
            holes.append([(x - .05 + .55 * t, y0), (x + 1.05 - .55 * t, y0), (x + .5, r0 + 1.05)])
        if c[r1, x, 3] < 40:
            t = .1 / (y1 + .1 - (r1 - .05))
            holes.append([(x - .05 + .55 * t, y1), (x + .5, r1 - .05), (x + 1.05 - .55 * t, y1)])
    holes = periodic(holes, w, 0, w)
    for i, a in enumerate(holes):
        for b in holes[i + 1:]:
            if min(x for x, _ in a) < max(x for x, _ in b) and min(x for x, _ in b) < max(x for x, _ in a) and \
                    min(y for _, y in a) < max(y for _, y in b) and min(y for _, y in b) < max(y for _, y in a):
                raise SystemExit("FAIL: two backing notches overlap, which evenodd would fill")
    return [solid([box(-2, y0, w + 2, y1)] + holes, c[(r0 + r1) // 2, p], "EvenOdd")]


def back_end(back, xi):
    """The left end of the backing: the card's rect with elliptical corners, from the inner cap stroke."""
    p, r0, r1, y0, y1 = back_rows(back)
    rx, ry = 2.2, 4 / 5.5 * (y1 - y0) / 2
    cx = xi + rx
    ring = [(1, y0), (cx, y0)]
    ring += [(cx - rx * math.sin(math.pi / 2 * k / ARC), y0 + ry - ry * math.cos(math.pi / 2 * k / ARC))
             for k in range(1, ARC + 1)]
    ring += [(cx - rx * math.cos(math.pi / 2 * k / ARC), y1 - ry + ry * math.sin(math.pi / 2 * k / ARC))
             for k in range(1, ARC + 1)]
    ring += [(1, y1)]
    return [solid([ring], back[(r0 + r1) // 2, p])]


def bar(e, es):
    sib = [f for f in es if f["texture"] == e["texture"]]

    def part(fam, tile=None, end=None):
        return next(f for f in sib if f["family"] == fam and (tile is None or f["tile"] == tile) and
                    (end is None or any(end in n for n in f["parts"])))

    frame_c, frame_l = part("bar_frame", tile=True), part("bar_frame", tile=False, end="L_END")
    if e["tile"]:
        return frame_centre(e["crop"]) if e["family"] == "bar_frame" else back_centre(e["crop"])
    w = e["rect"][2]
    caps, xo = frame_end(frame_l["crop"], frame_c["crop"], e["page"])
    prims = caps if e["family"] == "bar_frame" else back_end(part("bar_back", tile=True)["crop"], xo + 1)
    right = any("R_END" in n for n in e["parts"])
    for q in prims:
        q["rings"] = [[(-x, y) if right else (x + w, y) for x, y in r] for r in q["rings"]]
    return prims


BUILD = {"arrow": arrow, "page_arrow": page_arrow, "box_off": box_off, "box_on": box_on, "option_box": image,
         "aspect_box": image, "slider": image, "corners": image, "ta_check": ta_check, "map_cursor": map_cursor,
         "map_cone": map_cone, "arms_panel": arms_panel, "title_arrow": title_arrow, "bonus_arrow": bonus_arrow,
         "cfg_arrow": cfg_arrow, "lang_arrow": lang_arrow, "meter": meter, "meter_fill": meter_fill}
PAINTERS = {"window": "paintWindow"}
CANVAS = {"meter_fill": (FILL_CW, FILL_H)}  # canvas texels, where they are not the cell's
LEFT_SLICES = {"meter_fill"}  # the save meter's fill: its UV width grows with the progress, from 0


def shapes(es):
    out = {}
    for e in es:
        name = shape_name(e["family"], e["crop"])
        if name in out:
            continue
        w, h = CANVAS.get(e["family"], e["rect"][2:4])
        if e["family"] in SMOOTH:
            out[name] = dict(w=w, h=h, painter=None, prims=[], smooth=True)
        elif e["family"] in PAINTERS:
            out[name] = dict(w=w, h=h, painter=PAINTERS[e["family"]], prims=[])
        elif e["family"] in ("bar_frame", "bar_back"):
            out[name] = dict(w=w, h=h, painter=None, prims=bar(e, es))
        else:
            out[name] = dict(w=w, h=h, painter=None, prims=BUILD[e["family"]](e))
            if not out[name]["prims"]:
                raise SystemExit("FAIL: %s %s draws nothing" % (e["page"], e["rect"]))
    return dict(sorted(out.items()))


def fnum(v):
    s = ("%.4f" % v).rstrip("0")
    s = s + "0" if s.endswith(".") else s
    return (s if s != "-0.0" else "0.0") + "f"


def render(sh, lato):
    L = ["// Generated by tools/build_sprite_remaster_shapes.py from the approved preview's geometry; do not edit.",
         "// Points are texels from the cell's top left."]
    L.append("enum ShapeId : uint16_t {")
    for name in sh:
        L.append("    Shape_%s," % name)
    L.append("};")
    for name, s in sh.items():
        for i, p in enumerate(s["prims"]):
            tag = "%s_%d" % (name, i)
            if p["kind"] == "fill":
                flat = [fnum(c) for r in p["rings"] for xy in r for c in xy]
                L.append("inline constexpr float kPts_%s[] = {" % tag)
                for j in range(0, len(flat), 12):
                    L.append("    " + ", ".join(flat[j:j + 12]) + ",")
                L.append("};")
                L.append("inline constexpr uint16_t kRings_%s[] = {%s};" % (tag, ", ".join(str(len(r)) for r in p["rings"])))
                if "grad" in p:
                    L.append("inline constexpr float kStops_%s[] = {%s};" % (tag, ", ".join(
                        "%s, %s, %s, %s, %s" % (fnum(t), fnum((rgb >> 16) & 255), fnum((rgb >> 8) & 255),
                                                fnum(rgb & 255), fnum(a)) for t, rgb, a in p["grad"]["stops"])))
            else:
                b = p["rgba"].astype(np.uint8).tobytes()
                L.append("inline constexpr uint8_t kImage_%s[] = {" % tag)
                for j in range(0, len(b), 24):
                    L.append("    " + ", ".join("0x%02x" % x for x in b[j:j + 24]) + ",")
                L.append("};")
        if s["prims"]:
            L.append("inline constexpr Prim kPrims_%s[] = {" % name)
            for i, p in enumerate(s["prims"]):
                tag = "%s_%d" % (name, i)
                if p["kind"] == "fill" and "grad" in p:
                    g = p["grad"]
                    L.append("    {kPts_%s, kRings_%s, %d, Rule::%s, 0x%06X, %s, nullptr, kStops_%s, %d, %s, %s}," % (
                        tag, tag, len(p["rings"]), p["rule"], p["rgb"], fnum(p["alpha"]), tag, len(g["stops"]),
                        fnum(g["y0"]), fnum(g["y1"])))
                elif p["kind"] == "fill":
                    L.append("    {kPts_%s, kRings_%s, %d, Rule::%s, 0x%06X, %s, nullptr}," % (
                        tag, tag, len(p["rings"]), p["rule"], p["rgb"], fnum(p["alpha"])))
                else:
                    L.append("    {nullptr, nullptr, 0, Rule::NonZero, 0, 1.0f, kImage_%s}," % tag)
            L.append("};")
    m = mark(lato)
    L.append("// The title logo's smoothing scale and TM sign, in pixels of its page at that scale: the rect cleared "
             "(x0, y0, x1, y1,")
    L.append("// exclusive), where the sign's coverage goes, and the coverage.")
    L.append("inline constexpr int kSmoothScale = %d;" % SMOOTH_SCALE)
    L.append("inline constexpr int kMarkClear[4] = {%d, %d, %d, %d};" % (CLEAR[0], CLEAR[1], CLEAR[2] + 1, CLEAR[3] + 1))
    L.append("inline constexpr int kMarkAt[2] = {%d, %d};" % MARK_AT)
    L.append("inline constexpr int kMarkW = %d, kMarkH = %d;" % (m.shape[1], m.shape[0]))
    b = m.astype(np.uint8).tobytes()
    L.append("inline constexpr uint8_t kMark[] = {")
    for j in range(0, len(b), 24):
        L.append("    " + ", ".join("0x%02x" % x for x in b[j:j + 24]) + ",")
    L.append("};")
    L.append("inline constexpr Shape kShapes[] = {")
    for name, s in sh.items():
        if s.get("smooth"):
            L.append("    {%d, %d, nullptr, 0, nullptr, 1}," % (s["w"], s["h"]))
        elif s["painter"]:
            L.append("    {%d, %d, nullptr, 0, %s}," % (s["w"], s["h"], s["painter"]))
        else:
            L.append("    {%d, %d, kPrims_%s, %d, nullptr}," % (s["w"], s["h"], name, len(s["prims"])))
    L.append("};")
    L.append("// Shapes whose cell the game draws growing from its left edge, a slice of it a frame: such a slice takes the")
    L.append("// same slice of the canvas.")
    L.append("inline constexpr uint16_t kLeftSlices[] = {%s};"
             % ", ".join("Shape_" + n for n in sh if n.rsplit("_", 1)[0] in LEFT_SLICES))
    return "\n".join(L) + "\n"


def grad_at(g, y):
    """The gradient's colour and opacity at row y, as spriteremaster::gradientAt."""
    t = min(1.0, max(0.0, (y - g["y0"]) / (g["y1"] - g["y0"])))
    st = g["stops"]
    if t <= st[0][0]:
        return st[0][1], st[0][2]
    for (ta, ca, aa), (tb, cb, ab) in zip(st, st[1:]):
        if t <= tb:
            f = 0.0 if tb == ta else (t - ta) / (tb - ta)
            rgb = 0
            for sh in (16, 8, 0):
                rgb |= int(((ca >> sh) & 255) + f * (((cb >> sh) & 255) - ((ca >> sh) & 255)) + .5) << sh
            return rgb, aa + f * (ab - aa)
    return st[-1][1], st[-1][2]


def raster(s, k, art):
    """The rule paintShape follows, for --sheet."""
    w, h = s["w"] * k, s["h"] * k
    if s["painter"] or s.get("smooth"):
        return np.zeros((h, w, 4), np.uint8) if art is None else np.kron(art, np.ones((k, k, 1))).astype(np.uint8)
    col = np.zeros((h, w, 3))
    al = np.zeros((h, w))
    sub = (np.arange(4) + .5) / 4
    ys = (np.arange(h)[:, None] + sub[None, :]).reshape(-1) / k
    xs = (np.arange(w)[:, None] + sub[None, :]).reshape(-1) / k
    X, Y = np.meshgrid(xs, ys)
    for p in s["prims"]:
        if p["kind"] == "image":
            img = np.kron(p["rgba"], np.ones((k, k, 1)))
            sa = img[..., 3] / 255.0
            src = img[..., :3]
        else:
            wind = np.zeros(X.shape)
            for r in p["rings"]:
                for i in range(len(r)):
                    (ax, ay), (bx, by) = r[i - 1], r[i]
                    up = (ay <= Y) & (by > Y)
                    dn = (by <= Y) & (ay > Y)
                    cr = (bx - ax) * (Y - ay) - (X - ax) * (by - ay)
                    wind += np.where(up & (cr > 0), 1, 0) - np.where(dn & (cr < 0), 1, 0)
            ins = (wind != 0) if p["rule"] == "NonZero" else (wind.astype(int) % 2 != 0)
            cov = ins.reshape(h, 4, w, 4).mean(axis=(1, 3))
            if "grad" in p:
                rows = [grad_at(p["grad"], (y + .5) / k) for y in range(h)]
                sa = cov * np.array([a for _, a in rows])[:, None] * p["alpha"]
                src = np.broadcast_to(np.array([[(c >> 16) & 255, (c >> 8) & 255, c & 255] for c, _ in rows],
                                               float)[:, None, :], (h, w, 3))
            else:
                sa = cov * p["alpha"]
                src = np.broadcast_to(np.array([(p["rgb"] >> 16) & 255, (p["rgb"] >> 8) & 255, p["rgb"] & 255], float),
                                      (h, w, 3))
        ao = sa + al * (1 - sa)
        col = np.where(ao[..., None] > 0, (src * sa[..., None] + col * (al * (1 - sa))[..., None]) / np.maximum(ao, 1e-9)[..., None], col)
        al = ao
    return np.dstack([np.round(col), np.round(al * 255)]).astype(np.uint8)


def sheet(es, sh, path, k):
    seen, rows = set(), []
    for e in es:
        name = shape_name(e["family"], e["crop"])
        if name in seen:
            continue
        seen.add(name)
        art = np.kron(e["crop"], np.ones((k, k, 1))).astype(np.uint8)
        rows.append((art, raster(sh[name], k, e["crop"])))
    W = max(a.shape[1] + b.shape[1] for a, b in rows) + 3 * 8
    H = sum(max(a.shape[0], b.shape[0]) + 8 for a, b in rows) + 8
    out = Image.new("RGBA", (W, H), (93, 94, 80, 255))
    y = 8
    for a, b in rows:
        out.alpha_composite(Image.fromarray(a, "RGBA"), (8, y))
        out.alpha_composite(Image.fromarray(b, "RGBA"), (16 + a.shape[1], y))
        y += max(a.shape[0], b.shape[0]) + 8
    out.save(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cells", required=True)
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--sheet")
    ap.add_argument("--k", type=int, default=4)
    ap.add_argument("--lato", required=True, help="Lato-Bold.ttf, which draws the TM sign")
    a = ap.parse_args()
    es = entries(a.cells)
    check_fill_layout(a.cells)
    sh = shapes(es)
    print("shapes %d" % len(sh))
    if a.sheet:
        sheet(es, sh, a.sheet, a.k)
        print("wrote %s" % a.sheet)
    text = render(sh, a.lato)
    if a.check:
        same = os.path.exists(OUT) and open(OUT, encoding="utf-8").read() == text
        print("same" if same else "DIFFERS: %s" % OUT)
        return 0 if same else 1
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("wrote %s" % OUT)
    return 0


if __name__ == "__main__":
    sys.exit(main())

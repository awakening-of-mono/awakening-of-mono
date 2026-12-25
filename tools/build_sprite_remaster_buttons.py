#!/usr/bin/env python3
"""Write src/manager/sprite/sprite_remaster_buttons.inc: the approved button pictures as layers.

    python tools/build_sprite_remaster_buttons.py --cells DIR [--check]

DIR is the output of `tools/extract_text_sprite_cells.py --out DIR`: the symbol colours of the four face buttons
are read from tex_button_icon_set as the preview read them. The geometry is the approved preview's
(dev/aom_sprite_preview/make_preview.py), its SVG copied here verbatim, in texels of each picture. A layer is
painted over the ones before it, as SVG paints its elements:

    rings  fill rings (nonzero), less the minus rings (a mask's black shape), within the clip rings (a clipPath),
           one colour and opacity. A stroke is written as fill rings (butt caps, miter joins, as SVG).
    label  one line of Lato Bold (the shared text pack's font, drawn at run time): font size, anchor x (middle or
           start), baseline y, an optional textLength, the y scale and offset of its group's matrix, and an
           optional stroke drawn under it (paint-order stroke).

The keycap is not here: its width follows its label, so spriteremaster::keycapPicture builds it from key_svg's
numbers. R3 is 37 texels wide, the game's own cell (36,59,37,17), one less than the preview's frame: its ink ends
inside 37. --check compares instead of writing. Exit: 0 ok / 1 differs / 2 failed check.
"""
import argparse
import glob
import math
import os
import re
import sys
from collections import Counter

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_sprite_remaster_shapes import fnum, stroke  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "src", "manager", "sprite", "sprite_remaster_buttons.inc")

FACE, DARK, LIT = "#404040", "#1b1b1b", "#808080"
CAP = .725


def colour(c):
    c = c.lstrip("#")
    if len(c) == 3:
        c = "".join(x * 2 for x in c)
    return int(c, 16)


def parse_path(d, qseg=8, cseg=12):
    """Absolute M L H V Q C Z, implicit L after M: a list of (points, closed) subpaths."""
    toks = re.findall(r"[MLHVQCZ]|-?(?:\d+\.?\d*|\.\d+)", d)
    subs, cur, cmd, i = [], None, None, 0
    x = y = 0.0

    def num():
        nonlocal i
        v = float(toks[i])
        i += 1
        return v

    while i < len(toks):
        t = toks[i]
        if t in "MLHVQCZ":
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
            for k in range(1, qseg + 1):
                s = k / qseg
                cur[0].append(((1 - s) ** 2 * x + 2 * (1 - s) * s * cx + s * s * ex,
                               (1 - s) ** 2 * y + 2 * (1 - s) * s * cy + s * s * ey))
            x, y = ex, ey
        elif cmd == "C":
            ax, ay, bx, by, ex, ey = num(), num(), num(), num(), num(), num()
            for k in range(1, cseg + 1):
                s = k / cseg
                u = 1 - s
                cur[0].append((u ** 3 * x + 3 * u * u * s * ax + 3 * u * s * s * bx + s ** 3 * ex,
                               u ** 3 * y + 3 * u * u * s * ay + 3 * u * s * s * by + s ** 3 * ey))
            x, y = ex, ey
    out = []
    for pts, closed in subs:
        if closed and len(pts) > 1 and np.allclose(pts[0], pts[-1]):
            pts = pts[:-1]
        out.append((pts, closed))
    return out


def ellipse(cx, cy, rx, ry, n=64):
    return [(cx + rx * math.cos(2 * math.pi * k / n), cy + ry * math.sin(2 * math.pi * k / n)) for k in range(n)]


def rrect(x, y, w, h, rx=0.0, ry=None, n=8):
    """An SVG rect with rx / ry, clockwise on screen as SVG draws it."""
    ry = rx if ry is None else ry
    rx, ry = min(rx, w / 2), min(ry, h / 2)
    if rx <= 0 or ry <= 0:
        return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]
    pts = []
    for cx, cy, a0 in ((x + w - rx, y + ry, -90), (x + w - rx, y + h - ry, 0), (x + rx, y + h - ry, 90),
                       (x + rx, y + ry, 180)):
        for k in range(n + 1):
            a = math.radians(a0 + 90 * k / n)
            pts.append((cx + rx * math.cos(a), cy + ry * math.sin(a)))
    return pts


def fills(d):
    return [p for p, _ in parse_path(d)]


def moved(rings, dx, dy):
    return [[(px + dx, py + dy) for px, py in r] for r in rings]


def yform(rings, d, f):
    """matrix(1 0 0 d 0 f)."""
    return [[(px, py * d + f) for px, py in r] for r in rings]


def layer(rings, c, alpha=1.0, minus=None, clip=None):
    return dict(kind="rings", fill=rings, minus=minus or [], clip=clip or [], rgb=colour(c), alpha=alpha)


def label(text, em, x, y, c, middle=True, length=0.0, d=1.0, f=0.0, alpha=1.0, rim=None):
    rim_rgb, rim_alpha, rim_w = rim or (0, 0.0, 0.0)
    return dict(kind="label", text=text, em=em, x=x, y=y, middle=middle, length=length, d=d, f=f, rgb=colour(c),
                alpha=alpha, rim_rgb=rim_rgb, rim_alpha=rim_alpha, rim_w=rim_w)


# ---- make_preview.py, verbatim but for SVG elements written as layers ----

def crescent(c, dx, dy):
    # The top face's own outline minus that outline moved by (dx, dy): a line that tapers to a point at both ends.
    return layer([ellipse(10, 8.5, 9, 7.5)], c, minus=[ellipse(10 + dx, 8.5 + dy, 9, 7.5)])


def disc(symbol):
    # The button seen from above: an oval top face, its dark side showing below, lit along the top face's lower right.
    return ([layer([ellipse(10, 10.2, 9, 7.8)], DARK), layer([ellipse(10, 8.5, 9, 7.5)], FACE)]
            + [crescent("#313131", .71, .7), crescent(LIT, -.82, -.74)] + symbol)


def tint(art, box):
    c = art[box[1]:box[3], box[0]:box[2]].reshape(-1, 4)
    px = [tuple(int(v) for v in q) for q in c if q[3] > 200 and int(max(q[:3])) - int(min(q[:3])) > 50]
    return "#%02x%02x%02x" % Counter(px).most_common(1)[0][0][:3]


def stroked(subs, width, c):
    return layer(stroke(subs, width), c)


L1_FACE = "M4 1H23Q26 1 26 4V16.5Q26 17.2 25.3 17.2H24.3Q23.8 16 22.6 16H6.4Q5.2 16 4.7 17.2H1.8Q1 17.2 1 16.4V4Q1 1 4 1Z"
# The key seen from above: its top face swept 2 texels down and right makes the dark side, as on the round buttons.
L1_BODY = ([layer(moved(fills(L1_FACE), k / 4, k / 4), DARK) for k in range(1, 9)]
           + [layer(fills(L1_FACE), FACE), layer(fills(L1_FACE), LIT, minus=moved(fills(L1_FACE), 1, 1))])
L1 = L1_BODY + [layer(yform(fills("M6 3H8V12H14V14H6Z"), .92, .84), "#fff"),
                layer(yform(fills("M19 3H21V14H19V6.2H17V5.2Z"), .92, .84), "#fff")]


def rounded(pts, r=.35):
    d = ''
    n = len(pts)
    for i, (x, y) in enumerate(pts):
        px, py = pts[i - 1]
        qx, qy = pts[(i + 1) % n]
        la = max(((x - px) ** 2 + (y - py) ** 2) ** .5, 1e-6)
        lb = max(((qx - x) ** 2 + (qy - y) ** 2) ** .5, 1e-6)
        ra, rb = min(r, la / 2), min(r, lb / 2)
        ax, ay = x + (px - x) * ra / la, y + (py - y) * ra / la
        bx, by = x + (qx - x) * rb / lb, y + (qy - y) * rb / lb
        d += f'{"L" if i else "M"}{ax:.2f} {ay:.2f}Q{x} {y} {bx:.2f} {by:.2f}'
    return d + 'Z'


def bevel(d, c, dx, dy):
    return layer(fills(d), c, minus=moved(fills(d), dx, dy))


def dpad(lit=3):
    # lit: 0 up, 1 right, 2 down, 3 left.
    arm = [(6, 1), (12, 1), (12, 5.6), (9.7, 8.1), (8.3, 8.1), (6, 5.6)]

    def turned(points, turns):
        out = []
        for x, y in points:
            dx, dy = x - 9, y - 9.5
            for _ in range(turns % 4):
                dx, dy = -dy, dx
            out.append((round(9 + dx, 2), round(9.5 + dy, 2)))
        return out

    out = []
    for turn in range(4):
        if turn == lit:
            continue
        d = rounded(turned(arm, turn))
        out += [layer(fills(d), FACE), bevel(d, "#5d5d5d", .7, .7), bevel(d, "#313131", -.7, -.7)]
    white = rounded(turned([(1, 5), (4.6, 5), (7.5, 8), (7.5, 11), (4.6, 14), (1, 14), (0, 13), (0, 6)], lit - 3), .5)
    face = rounded(turned([(1.6, 6), (4.2, 6), (6.5, 8.4), (6.5, 10.6), (4.2, 13), (1.6, 13), (1, 12.4), (1, 6.6)], lit - 3))
    out += [layer(fills(white), "#fff"), layer(fills(face), FACE)]
    return out + [bevel(face, "#5d5d5d", .7, .7), bevel(face, "#313131", -.7, -.7)]


# One silhouette narrowing to a neck, the cap's dished top above it, the base and the neck's dark socket below.
STICK_CAP = 'M9 .9C13 .9 16.1 2.4 16.1 4.6C16.1 6.8 13 8.7 9 8.7C5 8.7 1.9 6.8 1.9 4.6C1.9 2.4 5 .9 9 .9Z'
STICK_BASE = 'M9 10.1C13 10.1 16.1 11.2 16.1 12.9C16.1 14.8 13 16.1 9 16.1C5 16.1 1.9 14.8 1.9 12.9C1.9 11.2 5 10.1 9 10.1Z'
STICK_BODY = ('M9 0C13.6 0 17 2.1 17 4.6C17 6.6 14.6 8.2 13.4 8.9Q12.9 9.2 13.4 9.5C15.3 9.9 17 11.2 17 12.9C17 15.3 13.6 17 9 17'
              'C4.4 17 1 15.3 1 12.9C1 11.2 2.7 9.9 4.6 9.5Q5.1 9.2 4.6 8.9C3.4 8.2 1 6.6 1 4.6C1 2.1 4.4 0 9 0Z')
STICK = ([layer(fills(STICK_BODY), "#313131"), layer(fills(STICK_BASE), FACE), bevel(STICK_BASE, "#5d5d5d", .25, -.9),
          layer([ellipse(9, 10.9, 4.8, 1.7)], "#313131"), layer([ellipse(9, 11.2, 3.6, .75)], FACE),
          layer(fills(STICK_CAP), FACE), bevel(STICK_CAP, "#5d5d5d", .7, .75), bevel(STICK_CAP, "#5d5d5d", .15, -.8),
          layer([ellipse(6.8, 3.6, 1.9, .9)], "#5d5d5d")])


def swept(d, depth):
    # The top face pushed straight down: the dark side showing below it.
    return [layer(moved(fills(d), 0, k / 4), DARK) for k in range(1, int(depth * 4) + 1)]


def caption(word, width):
    return label(word, 5.5, 1, 18, "#808080", middle=False, length=width)


START_FACE = rounded([(3, 1), (17, 5), (17, 6), (3, 9.7)], .5)
START = (swept(START_FACE, 3.2) + [layer(fills(START_FACE), FACE)]
         + [bevel(START_FACE, "#313131", .8, .8), bevel(START_FACE, LIT, 0, -.9), caption('START', 19)])
SELECT_FACE = rounded([(3, 3), (17, 3), (17, 10), (3, 10)], 1.2)
SELECT = (swept(SELECT_FACE, 3) + [layer(fills(SELECT_FACE), FACE)]
          + [bevel(SELECT_FACE, "#313131", .8, .8), bevel(SELECT_FACE, LIT, -.8, -.8), caption('SELECT', 18)])


def label_svg(text, cap, cx, cy, flat, c="#fff", rim=None):
    size = float(f"{cap / CAP:.2f}")
    return label(text, size, cx, float(f"{cy + cap / 2:.2f}"), c, d=flat, f=float(f"{cy * (1 - flat):.3f}"), rim=rim)


XB_FACES = (('A', (0x5D, 0xC2, 0x1E)), ('B', (0xE8, 0x34, 0x3C)), ('X', (0x3C, 0x8E, 0xF0)), ('Y', (0xF5, 0xC5, 0x18)))


def xb_face_svg(text, rgb):
    c = '#%02x%02x%02x' % rgb
    return disc([label_svg(text, 8, 10, 8.5, .88, c, rim=(colour("#f2f2f2"), .55, .55))])


def xb_shoulder_svg(text):
    return L1_BODY + [label_svg(text, 10.2, 13.6, 8.5, .92)]


def xb_stick_svg(text):
    return STICK + [label_svg(text, 6.1, 9, 8.5, 1)]


def flat_group(rings_layers):
    out = []
    for p in rings_layers:
        q = dict(p)
        q["fill"] = yform(p["fill"], .88, 1.02)
        q["minus"] = yform(p["minus"], .88, 1.02)
        q["clip"] = yform(p["clip"], .88, 1.02)
        out.append(q)
    return out


XB_MENU = disc(flat_group([layer([rrect(5.8, float(f"{7.78 + n * 2.6:.2f}"), 8.4, 1.44, .3)], "#f0f0f0")
                           for n in (-1, 0, 1)]))
_VIEW_BACK = rrect(8.9, 5.2, 4.4, 4.4)
_VIEW_FRONT = rrect(6.7, 7.4, 4.4, 4.4)
XB_VIEW = disc(flat_group([stroked([(_VIEW_BACK, True)], 1, "#f0f0f0"), layer([_VIEW_FRONT], FACE),
                           stroked([(_VIEW_FRONT, True)], 1, "#f0f0f0")]))


# ---- make_preview.py's Nintendo section: the pads by position (SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS 0) ----

SW_INK = "#f0f0f0"


def hexc(rgb):
    return "#%02x%02x%02x" % tuple(int(round(v)) for v in rgb[:3])


def shade(rgb, k):
    # k < 1 darkens toward black, k > 1 lightens toward white by (k - 1).
    if k <= 1:
        return tuple(v * k for v in rgb)
    return tuple(v + (255 - v) * (k - 1) for v in rgb)


def recoloured(layers, table):
    """The SVG's colours swapped as make_preview.py's str.replace swaps them."""
    out = []
    for p in layers:
        q = dict(p)
        q["rgb"] = table.get(p["rgb"], p["rgb"])
        out.append(q)
    return out


def scaled(layers, s, tx, ty):
    """A group of translate(tx ty) scale(s)."""
    out = []
    for p in layers:
        q = dict(p)
        if p["kind"] == "label":
            q.update(em=p["em"] * s, x=tx + s * p["x"], y=p["y"] * s, length=p["length"] * s, f=ty + s * p["f"],
                     rim_w=p["rim_w"] * s)
        else:
            for k in ("fill", "minus", "clip"):
                q[k] = [[(tx + s * x, ty + s * y) for x, y in r] for r in p[k]]
        out.append(q)
    return out


def round_stroke(p0, c, p1, w, n=32, cap=12):
    """A quadratic's stroke with round caps (stroke-linecap round) as one ring."""
    hw = w / 2
    mid, nrm = [], []
    for k in range(n + 1):
        t = k / n
        mid.append(((1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * c[0] + t * t * p1[0],
                    (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * c[1] + t * t * p1[1]))
        dx = 2 * (1 - t) * (c[0] - p0[0]) + 2 * t * (p1[0] - c[0])
        dy = 2 * (1 - t) * (c[1] - p0[1]) + 2 * t * (p1[1] - c[1])
        ln = math.hypot(dx, dy)
        nrm.append((-dy / ln, dx / ln))
    ring = [(x + nx * hw, y + ny * hw) for (x, y), (nx, ny) in zip(mid, nrm)]
    for end, sgn in ((n, 1), (0, -1)):
        (x, y), (nx, ny) = mid[end], nrm[end]
        fx, fy = ny * sgn, -nx * sgn
        for k in range(1, cap):
            a = math.pi * k / cap
            ring.append((x + hw * (math.cos(a) * nx * sgn + math.sin(a) * fx),
                         y + hw * (math.cos(a) * ny * sgn + math.sin(a) * fy)))
        if end == n:
            ring += [(x - nx * hw, y - ny * hw) for (x, y), (nx, ny) in reversed(list(zip(mid, nrm)))]
    return ring


def dashed(pts, closed, dash, gap, width, c):
    """SVG stroke-dasharray "dash gap" from the path's start, butt caps."""
    if closed:
        pts = pts + [pts[0]]
    acc = [0.0]
    for a, b in zip(pts, pts[1:]):
        acc.append(acc[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))

    def at(s):
        for i in range(1, len(acc)):
            if s <= acc[i]:
                t = (s - acc[i - 1]) / max(acc[i] - acc[i - 1], 1e-9)
                a, b = pts[i - 1], pts[i]
                return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t), i
        return pts[-1], len(pts) - 1

    subs, s = [], 0.0
    while s < acc[-1]:
        e = min(s + dash, acc[-1])
        p, i = at(s)
        q, j = at(e)
        sub = []
        for v in [p] + pts[i:j] + [q]:
            if not sub or math.hypot(v[0] - sub[-1][0], v[1] - sub[-1][1]) > 1e-6:
                sub.append(v)
        if len(sub) > 1:
            subs.append((sub, False))
        s += dash + gap
    return layer(stroke(subs, width), c)


def sw_face_svg(text):
    return disc([label_svg(text, 8, 10, 8.5, .88, SW_INK)])


def shoulder_svg(text, body=None):
    return (body or L1_BODY) + [label_svg(text, 10.2, 13.6, 8.5, .92)]


def plus_minus_svg(kind):
    bars = [layer([rrect(5.9, 7.75, 8.2, 1.5, .3)], "#f0f0f0")]
    if kind == '+':
        bars.append(layer([rrect(9.25, 4.4, 1.5, 8.2, .3)], "#f0f0f0"))
    return disc(flat_group(bars))


# GameCube: the buttons in the pad's own colours (A green, B red, X / Y light grey, Z violet, C-stick yellow).
GC_A, GC_B, GC_XY, GC_Z, GC_START, GC_C = ((0x23, 0xA4, 0x5F), (0xD6, 0x33, 0x3A), (0xC6, 0xC6, 0xC6),
                                           (0x7B, 0x67, 0xCC), (0x9C, 0x9C, 0x9C), (0xEC, 0xBB, 0x1E))
GC_LETTER_DARK = "#3a3a3a"


def gc_disc(rgb, symbol=(), s=1.0, tx=None, ty=None):
    body = ([layer([ellipse(10, 10.2, 9, 7.8)], hexc(shade(rgb, .42))), layer([ellipse(10, 8.5, 9, 7.5)], hexc(rgb))]
            + [crescent(hexc(shade(rgb, .78)), .71, .7), crescent(hexc(shade(rgb, 1.45)), -.82, -.74)] + list(symbol))
    if s != 1:
        tx = 10 * (1 - s) if tx is None else tx
        ty = 9.4 * (1 - s) if ty is None else ty
        body = scaled(body, s, float(f"{tx:.2f}"), float(f"{ty:.2f}"))
    return body


def gc_round_svg(text, rgb, s=1.0):
    return gc_disc(rgb, [label_svg(text, 8, 10, 8.5, .88, "#f4f4f4")], s)


# The kidney buttons: a thick curved stroke (its centre line a quadratic curve) with round ends.
GC_BEANS = {'Y': ((4.0, 10.0), (10, 5.0), (16.0, 10.0), 6.6), 'X': ((8.6, 3.8), (13.8, 9.2), (8.6, 14.2), 6.4)}


def gc_bean_svg(text):
    p0, c, p1, w = GC_BEANS[text]
    bean = [round_stroke(p0, c, p1, w)]
    mx, my = .25 * p0[0] + .5 * c[0] + .25 * p1[0], .25 * p0[1] + .5 * c[1] + .25 * p1[1]
    return [layer(moved(bean, 0, 1.6), hexc(shade(GC_XY, .42))), layer(bean, hexc(GC_XY)),
            layer(bean, hexc(shade(GC_XY, 1.6)), minus=moved(bean, .75, .75)),
            label_svg(text, 6, mx, my, .92, GC_LETTER_DARK)]


GC_Z_BODY = recoloured(L1_BODY, {colour(FACE): colour(hexc(GC_Z)), colour(DARK): colour(hexc(shade(GC_Z, .42))),
                                 colour(LIT): colour(hexc(shade(GC_Z, 1.4)))})
GC_START_SVG = gc_disc(GC_START, (), .58, 4.2, 1.3) + [caption('START', 19)]
GC_C_SVG = recoloured(STICK, {0x313131: colour(hexc(shade(GC_C, .38))), colour(FACE): colour(hexc(GC_C)),
                              0x5D5D5D: colour(hexc(shade(GC_C, 1.45)))}) + [label_svg('C', 5.6, 9, 4.6, .9, "#332800")]


def none_svg(kind):
    # A button the pad does not have: the slot's outline, dashed, struck through. No letter.
    ink = "#a0a0a0"
    if kind == 'disc':
        outline, strike = (ellipse(10, 9.3, 8.4, 7.6, 256), True), ((5, 15.2), (15, 3.4))
    elif kind == 'shoulder':
        outline, strike = parse_path(L1_FACE, 16)[0], ((8, 15.5), (19, 2.5))
    elif kind == 'stick':
        outline, strike = (ellipse(9, 8.5, 7.6, 7.6, 256), True), ((4.5, 14), (13.5, 3))
    else:
        r = rrect(1.5, 1.5, 15, 16, 2, n=16)
        outline, strike = (r[-1:] + r[:-1], True), ((4, 16), (14, 3))
    mid = ((strike[0][0] + strike[1][0]) / 2, (strike[0][1] + strike[1][1]) / 2)
    return [dashed(outline[0], outline[1], 2.2, 1.5, .9, ink),
            layer([round_stroke(strike[0], mid, strike[1], 1.1)], ink)]


def mouse_svg(token):
    ink = '#e8e8e8'
    body = ellipse(7.5, 10.5, 6.5, 7.5)
    regions = {'L': (0, 0, 7, 9), 'R': (8, 0, 8, 9), 'M': (6, 0, 3, 9), 'UP': (6, 0, 3, 9), 'DOWN': (6, 0, 3, 9),
               'X1': (0, 9, 4, 5), 'X2': (11, 9, 5, 5)}
    x, y, w, h = regions[token]
    out = [layer([rrect(x, y, w, h)], ink, clip=[body])]
    out.append(stroked([(ellipse(7.5, 10.5, 6, 7), True)], 1, ink))
    out.append(stroked(parse_path("M1.6 9H13.4M7.5 3.5V9"), 1, ink))
    if token == 'UP':
        out.append(layer(fills("M14.5 .8 17 3.9H12Z"), ink))
    if token == 'DOWN':
        out.append(layer(fills("M14.5 19.2 17 16.1H12Z"), ink))
    return out


def pictures(art):
    tri = disc([stroked(parse_path("M10 4.9 15.3 11.2H4.7Z"), 1.25, tint(art, (0, 20, 20, 39)))])
    cir = disc([stroked([(ellipse(10, 8.4, 5.4, 4.2), True)], 1.25, tint(art, (20, 20, 40, 39)))])
    cro = disc([stroked(parse_path("M6.9 5 13.7 11.9M13.1 5 6.3 11.9"), 1.3, tint(art, (40, 20, 60, 39)))])
    squ = disc([stroked(parse_path("M5.8 5H14.2L14.7 12.1H5.3Z"), 1.2, tint(art, (60, 20, 80, 39)))])
    out = [
        ("TRIANGLE", 20, 19, tri), ("CIRCLE", 20, 19, cir), ("CROSS", 20, 19, cro), ("SQUARE", 20, 19, squ),
        ("L1", 29, 20, L1),
        ("L2", 29, 20, L1_BODY + [label_svg('L', 11, 10, 8.5, .92), label_svg('2', 11, 20, 8.5, .92)]),
        ("R1", 29, 20, L1_BODY + [label_svg('R', 11, 10, 8.5, .92), label_svg('1', 11, 20, 8.5, .92)]),
        ("R2", 29, 20, L1_BODY + [label_svg('R', 11, 10, 8.5, .92), label_svg('2', 11, 20, 8.5, .92)]),
        ("L3", 36, 17, STICK + [label_svg('L', 11, 22, 9, 1), label_svg('3', 11, 31, 9, 1)]),
        ("R3", 37, 17, STICK + [label_svg('R', 11, 21.5, 9, 1), label_svg('3', 11, 32.3, 9, 1)]),
        ("ANALOG", 18, 17, STICK),
        # The marked sticks (not on the page): the stick with its letter as the Xbox sticks carry theirs, at the
        # 9-texel cap ANALOG_L / ANALOG_R have today.
        ("ANALOG_L", 18, 17, STICK + [label_svg('L', 9, 9, 8.5, 1)]),
        ("ANALOG_R", 18, 17, STICK + [label_svg('R', 9, 9, 8.5, 1)]),
        ("DPAD_UP", 18, 19, dpad(0)), ("DPAD_RIGHT", 18, 19, dpad(1)), ("DPAD_DOWN", 18, 19, dpad(2)),
        ("DPAD_LEFT", 18, 19, dpad(3)),
        ("START", 20, 19, START), ("SELECT", 20, 20, SELECT),
    ]
    for n, rgb in XB_FACES:
        out.append(("XB_" + n, 20, 19, xb_face_svg(n, rgb)))
    for n in ('LB', 'RB', 'LT', 'RT'):
        out.append(("XB_" + n, 29, 20, xb_shoulder_svg(n)))
    for n in ('LS', 'RS'):
        out.append(("XB_" + n, 18, 17, xb_stick_svg(n)))
    out += [("XB_MENU", 20, 19, XB_MENU), ("XB_VIEW", 20, 19, XB_VIEW)]
    # The Switch's sticks are ANALOG_L / ANALOG_R as they are, the GameCube's main stick ANALOG, its L and R NS_L / NS_R.
    for n in ('A', 'B', 'X', 'Y'):
        out.append(("NS_" + n, 20, 19, sw_face_svg(n)))
    for n in ('L', 'R', 'ZL', 'ZR'):
        out.append(("NS_" + n, 29, 20, shoulder_svg(n)))
    out += [("NS_PLUS", 20, 19, plus_minus_svg('+')), ("NS_MINUS", 20, 19, plus_minus_svg('-')),
            ("GC_A", 20, 19, gc_round_svg('A', GC_A)), ("GC_B", 20, 19, gc_round_svg('B', GC_B, .78)),
            ("GC_X", 20, 19, gc_bean_svg('X')), ("GC_Y", 20, 19, gc_bean_svg('Y')),
            ("GC_Z", 29, 20, shoulder_svg('Z', GC_Z_BODY)), ("GC_START", 20, 19, GC_START_SVG),
            ("GC_C", 18, 17, GC_C_SVG),
            ("NONE_DISC", 20, 19, none_svg('disc')), ("NONE_SHOULDER", 29, 20, none_svg('shoulder')),
            ("NONE_STICK", 18, 17, none_svg('stick')), ("NONE_DPAD", 18, 19, none_svg('dpad'))]
    for token, name in (("MOUSE_L", 'L'), ("MOUSE_R", 'R'), ("MOUSE_M", 'M'), ("MOUSE_X1", 'X1'), ("MOUSE_X2", 'X2'),
                        ("WHEEL_UP", 'UP'), ("WHEEL_DOWN", 'DOWN')):
        out.append((token, 16, 20, mouse_svg(name)))
    return out


def c_name(token):
    return re.sub(r"[^A-Za-z0-9]", "_", token)


def ringset(L, tag, rings, seen):
    """Rings shared by several pictures (the disc, the shoulder key, the stick) are written once."""
    if not rings:
        return "{nullptr, nullptr, 0}"
    flat = [fnum(c) for r in rings for xy in r for c in xy]
    key = (tuple(flat), tuple(len(r) for r in rings))
    if key in seen:
        return seen[key]
    seen[key] = "{kBtnPts_%s, kBtnRings_%s, %d}" % (tag, tag, len(rings))
    L.append("inline constexpr float kBtnPts_%s[] = {" % tag)
    for j in range(0, len(flat), 12):
        L.append("    " + ", ".join(flat[j:j + 12]) + ",")
    L.append("};")
    L.append("inline constexpr uint16_t kBtnRings_%s[] = {%s};" % (tag, ", ".join(str(len(r)) for r in rings)))
    return "{kBtnPts_%s, kBtnRings_%s, %d}" % (tag, tag, len(rings))


def render(pics):
    L = ["// Generated by tools/build_sprite_remaster_buttons.py from the approved preview's geometry; do not edit.",
         "// Points are texels from the picture's top left."]
    seen = {}
    for token, w, h, layers in pics:
        name = c_name(token)
        rows = []
        for i, p in enumerate(layers):
            tag = "%s_%d" % (name, i)
            if p["kind"] == "label":
                L.append('inline constexpr ButtonLabel kBtnLabel_%s = {"%s", %s, %s, %s, %s, %s, %s, %s, 0x%06X, %s, %s};'
                         % (tag, p["text"], fnum(p["em"]), fnum(p["x"]), fnum(p["y"]),
                            "true" if p["middle"] else "false", fnum(p["length"]), fnum(p["d"]), fnum(p["f"]),
                            p["rim_rgb"], fnum(p["rim_alpha"]), fnum(p["rim_w"])))
                rows.append("    {{nullptr, nullptr, 0}, {nullptr, nullptr, 0}, {nullptr, nullptr, 0}, &kBtnLabel_%s, "
                            "0x%06X, %s}," % (tag, p["rgb"], fnum(p["alpha"])))
                continue
            f = ringset(L, tag + "f", p["fill"], seen)
            m = ringset(L, tag + "m", p["minus"], seen)
            c = ringset(L, tag + "c", p["clip"], seen)
            rows.append("    {%s, %s, %s, nullptr, 0x%06X, %s}," % (f, m, c, p["rgb"], fnum(p["alpha"])))
        L.append("inline constexpr ButtonLayer kBtnLayers_%s[] = {" % name)
        L += rows
        L.append("};")
    L.append("inline constexpr ButtonPicture kButtonPictures[] = {")
    for token, w, h, layers in pics:
        L.append('    {"%s", %s, %s, kBtnLayers_%s, %d},' % (token, fnum(w), fnum(h), c_name(token), len(layers)))
    L.append("};")
    return "\n".join(L) + "\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cells", required=True)
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    pages = glob.glob(os.path.join(a.cells, "pages", "tex_button_icon_set_*.png"))
    if len(pages) != 1:
        print("FAIL: tex_button_icon_set page in %s: %d found" % (a.cells, len(pages)))
        return 2
    art = np.array(Image.open(pages[0]).convert("RGBA"))
    pics = pictures(art)
    print("pictures %d" % len(pics))
    text = render(pics)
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

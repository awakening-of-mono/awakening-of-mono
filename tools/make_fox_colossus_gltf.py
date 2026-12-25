#!/usr/bin/env python3
"""Rework the Khronos glTF sample Fox into a colossus: stone armour plates, fur between them, two weak-point
sigils, a stone face mask with eyes, and a texture of its own for each material, all made here from the Fox's own
mesh (docs_site/docs/tutorials/colossus-from-a-model.md).

    python tools/make_fox_colossus_gltf.py FOX.glb OUT.glb [--report]

What it does to the Fox (sizes in model units, the glTF's times SCALE, the map's "scale"):
  plates   the triangles a rule below picks (by the joint that weighs most on them and their facing) are lifted
           off the body by PLATE_THICK along their vertex normals, and a rim joins each plate's border to the
           border of the hole it left, so the body stays closed. A plate's corners keep the skin of the body
           corners they came from, so a plate bends with the joints under it. The rim's top edge meets the plate's
           top at a convex corner: the importer's "ledges" make the level ones ledges. The withers plate's top is
           levelled across the spine (LEVEL_TOP), so a player can stand on it and on its sigil.
  fur      every triangle no plate takes, with the Fox's own UVs: the climbable body.
  sigils   a disc on the back plate and one on the head plate, a little above it, skinned as the plate under
           each corner is; weak points 1 (back) and 2 (head).
  mask     the upper face, lifted like a plate; two eye discs on it.
The materials carry the importer's extras (aom_surface, aom_climb, aom_weak_point); each has a base-colour PNG
drawn here (no outside art). The skeleton, skin and animations are the Fox's, unchanged.

The Fox is Khronos's glTF sample (CC-BY 4.0: low poly fox by PixelMannen, CC0; rigging and animation by
@tomkranis; glTF conversion by @AsoboStudio and @scurest). Exit: 0 ok / 2 failed.
"""
import argparse
import collections
import io
import json
import math
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from import_gltf import Gltf  # noqa: E402

SCALE = 0.26          # glTF units to model units (the map's "scale")
PLATE_THICK = 0.40    # plate height above the body: at a 3x spawn, 1.2 world units, an arena tier's step
MASK_THICK = 0.22
DECAL_LIFT = 0.04     # sigils and eyes above the stone
SIGILS = (("sigil_back", "back", 0.95), ("sigil_head", "head", 0.75))  # material, plate, radius
EYE_RADIUS = 0.30
TEX_SIZE = 256
SEED = 7

# --8<-- [start:plates]
# Plates: name -> a rule on (dominant joint, centroid c, face normal n), c and n in model units, +Y up, +Z the
# Fox's front. The rules are symmetric in X.
PLATES = {
    # the rump behind the hips; the haunches and the hips' front stay fur, the way up from a hind leg to the saddle
    "hip": lambda j, c, n: j == "b_Hip_01" and n[1] > 0.7 and c[2] < 0.5,
    # the withers, from behind the shoulders to the base of the neck: the back sigil
    "back": lambda j, c, n: j == "b_Spine02_03" and n[1] > 0.7,
    # the outer upper forelegs
    "shoulder": lambda j, c, n: j in ("b_LeftUpperArm_09", "b_RightUpperArm_06") and abs(n[0]) > 0.9
    and c[1] > -1.5,
    # the crown, behind the face and between the ears: the head sigil
    "head": lambda j, c, n: j == "b_Head_05" and n[1] > 0.55 and c[2] < 20.0 and c[1] > 5.5
    and not (abs(n[0]) > 0.3 and n[0] * c[0] < 0),
}
LIFT_UP = ("hip", "back", "head")  # plates on top lift straight up (walls for rims); the others along their normals
LEVEL_TOP = ("back",)  # lifted plates whose top is levelled across the spine: the withers, where the back sigil is
MASK = lambda j, c, n: j == "b_Head_05" and c[2] > 19.8 and 3.5 < c[1] < 7.0 and n[1] > 0.1 and n[2] > 0.2  # noqa
EYE_DIR = (0.60, 0.60, 0.20)  # where an eye sits on the mask, from the head: up, out and forward
# --8<-- [end:plates]

# --8<-- [start:materials]
MATERIALS = [  # name, image, extras
    ("fur_body", "fur", {"aom_surface": "fur", "aom_climb": True}),
    ("armor_plates", "armor", {"aom_surface": "armor"}),
    ("armor_grip", "armor", {"aom_surface": "armor", "aom_climb": True}),  # the rims' lower halves
    ("stone_mask", "mask", {"aom_surface": "stone"}),
    ("sigil_back", "sigil", {"aom_surface": "skin", "aom_climb": True, "aom_weak_point": 1}),
    ("sigil_head", "sigil", {"aom_surface": "skin", "aom_climb": True, "aom_weak_point": 2}),
    ("eye", "eye", {"aom_surface": "eye"}),
]
# --8<-- [end:materials]


# ------------------------------------------------------------------------------------------------ textures

def _noise(rng, size, octaves=((8, 1.0), (16, 0.5), (32, 0.25), (64, 0.12))):
    from PIL import Image
    acc = np.zeros((size, size))
    tot = 0.0
    for cells, amp in octaves:
        grid = (rng.random((cells, cells)) * 255).astype(np.uint8)
        up = np.asarray(Image.fromarray(grid).resize((size, size), Image.BICUBIC), float) / 255.0
        acc += amp * up
        tot += amp
    return acc / tot


def _png(arr):
    from PIL import Image
    buf = io.BytesIO()
    Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8), "RGB").save(buf, "PNG")
    return buf.getvalue()


def tex_fur(rng, tris_uv, tris_tone):
    """The Fox's UV layout painted by body part (tris_tone, a grey-brown per triangle), then strands."""
    from PIL import Image, ImageDraw
    n = TEX_SIZE
    im = Image.new("RGB", (n, n), (92, 86, 76))
    d = ImageDraw.Draw(im)
    for uv, tone in zip(tris_uv, tris_tone):
        pts = [(float(u) * n, float(v) * n) for u, v in uv]  # glTF UV origin is the image's top left
        d.polygon(pts, fill=tuple(int(c) for c in tone))
    base = np.asarray(im, float)
    # strands: short streaks of a darker and a lighter shade along V
    streak = np.zeros((n, n))
    for _ in range(2200):
        x, y = rng.integers(0, n), rng.integers(0, n)
        ln = rng.integers(4, 12)
        v = rng.choice((-1.0, 1.0)) * rng.uniform(0.4, 1.0)
        for k in range(ln):
            streak[(y + k) % n, (x + (k // 4)) % n] += v * (1 - k / ln)
    grain = _noise(rng, n, ((32, 1.0), (64, 0.6), (128, 0.4))) - 0.5
    out = base * (1 + 0.10 * np.clip(streak, -1.5, 1.5)[..., None] + 0.18 * grain[..., None])
    return _png(out)


def tex_stone(rng, base, moss, grooves=False):
    n = TEX_SIZE
    v = _noise(rng, n)
    fine = _noise(rng, n, ((64, 1.0), (128, 0.5))) - 0.5
    col = np.array(base, float)[None, None, :] * (0.78 + 0.42 * v[..., None] + 0.12 * fine[..., None])
    m = np.clip((_noise(rng, n, ((6, 1.0), (12, 0.5))) - 0.58) * 4.0, 0, 1)[..., None]
    col = col * (1 - 0.55 * m) + np.array(moss, float) * 0.55 * m
    crack = np.zeros((n, n))
    for _ in range(14):  # cracks: random walks, darker
        x, y = rng.uniform(0, n), rng.uniform(0, n)
        a = rng.uniform(0, 2 * math.pi)
        for _ in range(rng.integers(30, 90)):
            a += rng.normal(0, 0.35)
            x, y = (x + math.cos(a)) % n, (y + math.sin(a)) % n
            crack[int(y), int(x)] = 1
    if grooves:  # the mask: carved bands
        yy = np.arange(n)[:, None] * np.ones((1, n))
        crack = np.maximum(crack, (np.abs(((yy / n * 6) % 1) - 0.5) < 0.04).astype(float) * 0.8)
    col *= (1 - 0.45 * crack)[..., None]
    return _png(col)


def tex_sigil(rng):
    """A pale glyph on black: drawn additively, the black adds nothing."""
    n = TEX_SIZE // 2
    yy, xx = np.mgrid[0:n, 0:n]
    r = np.hypot(xx - n / 2 + 0.5, yy - n / 2 + 0.5) / (n / 2)
    a = np.arctan2(yy - n / 2 + 0.5, xx - n / 2 + 0.5)
    ring = np.exp(-((r - 0.78) / 0.05) ** 2) + 0.6 * np.exp(-((r - 0.55) / 0.035) ** 2)
    spokes = (np.abs(np.sin(a * 4)) > 0.985) * (r > 0.2) * (r < 0.72) * 0.9
    eye = np.exp(-((r - 0.16) / 0.05) ** 2)
    glow = np.exp(-(r / 0.9) ** 2) * 0.15
    v = np.clip(ring + spokes + eye + glow, 0, 1)
    col = np.array((150, 215, 205), float)[None, None, :] * v[..., None]
    return _png(col)


def tex_eye(rng):
    n = 64
    yy, xx = np.mgrid[0:n, 0:n]
    r = np.hypot(xx - n / 2 + 0.5, yy - n / 2 + 0.5) / (n / 2)
    v = np.clip(1.15 - r, 0, 1) ** 1.6
    col = np.stack([200 * v + 40 * v ** 4, 225 * v + 25 * v ** 4, 215 * v + 35 * v ** 4], -1)
    return _png(col)


# ------------------------------------------------------------------------------------------------ geometry

def ray_tri(o, d, a, b, c):
    """Möller-Trumbore: (t, u, v) or None."""
    e1, e2 = b - a, c - a
    p = np.cross(d, e2)
    det = float(np.dot(e1, p))
    if abs(det) < 1e-12:
        return None
    s = o - a
    u = float(np.dot(s, p)) / det
    if u < -1e-6 or u > 1 + 1e-6:
        return None
    q = np.cross(s, e1)
    v = float(np.dot(d, q)) / det
    if v < -1e-6 or u + v > 1 + 1e-6:
        return None
    return float(np.dot(e2, q)) / det, u, v


def blend_skin(skins, ws):
    acc = collections.defaultdict(float)
    for sk, w in zip(skins, ws):
        for j, x in sk:
            acc[j] += x * w
    top = sorted(acc.items(), key=lambda t: -t[1])[:4]
    tot = sum(x for _, x in top)
    return [(j, x / tot) for j, x in top]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("fox")
    ap.add_argument("out")
    ap.add_argument("--report", action="store_true", help="print each plate's triangles")
    args = ap.parse_args()
    rng = np.random.default_rng(SEED)
    g = Gltf(args.fox)
    mi = next(i for i, n in enumerate(g.nodes) if "mesh" in n and "skin" in n)
    mnode = g.nodes[mi]
    skin = g.j["skins"][mnode["skin"]]
    jname = [g.nodes[j]["name"] for j in skin["joints"]]
    prims = g.j["meshes"][mnode["mesh"]]["primitives"]
    if len(prims) != 1:
        raise SystemExit("the Fox has one primitive; this one has %d" % len(prims))
    a = prims[0]["attributes"]
    pos = g.acc(a["POSITION"])
    uv = g.acc(a["TEXCOORD_0"])
    jj, ww = g.acc(a["JOINTS_0"]), g.acc(a["WEIGHTS_0"])
    idx = g.acc(prims[0]["indices"]).ravel() if "indices" in prims[0] else np.arange(len(pos))
    hip = g.world_rest()[next(i for i, n in enumerate(g.nodes) if n.get("name") == "b_Hip_01")][:3, 3]
    vskin = [[(int(j), float(w)) for j, w in zip(jj[k], ww[k]) if w > 0] for k in range(len(pos))]

    # welded corners: one id per position, its first skin
    key_of, P, PS = {}, [], []
    vid = []
    for k in range(len(pos)):
        kk = tuple(np.round(pos[k], 5))
        if kk not in key_of:
            key_of[kk] = len(P)
            P.append(pos[k].astype(float))
            PS.append(vskin[k])
        vid.append(key_of[kk])
    P = np.array(P)
    T = [(int(idx[t]), int(idx[t + 1]), int(idx[t + 2])) for t in range(0, len(idx) - 2, 3)]
    TV = [(vid[x], vid[y], vid[z]) for x, y, z in T]

    def model(p):
        return SCALE * (np.asarray(p) - hip)

    fn, fc, fj = [], [], []
    for (x, y, z), (pa, pb, pc) in zip(T, TV):
        nrm = np.cross(P[pb] - P[pa], P[pc] - P[pa])
        fn.append(nrm / (np.linalg.norm(nrm) + 1e-12))
        fc.append(model((P[pa] + P[pb] + P[pc]) / 3))
        w = collections.Counter()
        for v in (x, y, z):
            for j, wt in vskin[v]:
                w[jname[j]] += wt
        fj.append(w.most_common(1)[0][0])
    owner = {}
    for name, rule in PLATES.items():
        for t in range(len(T)):
            if t not in owner and rule(fj[t], fc[t], fn[t]):
                owner[t] = name
    for t in range(len(T)):
        if t not in owner and MASK(fj[t], fc[t], fn[t]):
            owner[t] = "mask"

    out = collections.defaultdict(list)  # material -> [(p, uv, skin)] x 3 per triangle

    def tri(mat, corners):
        out[mat].append(corners)

    # ---- fur: the Fox's own triangles and UVs
    fur_uv, fur_tone = [], []
    for t, (x, y, z) in enumerate(T):
        if t in owner:
            continue
        tri("fur_body", [(pos[v], uv[v], vskin[v]) for v in (x, y, z)])
        c = fc[t]
        tone = np.array((112, 104, 92))
        if c[1] < -4.5:
            tone = tone * 0.72  # legs and paws darker
        if fj[t].startswith("b_Tail"):
            tone = tone * 1.1 + 8
        if fn[t][1] < -0.6:
            tone = tone * 1.12 + 6  # the belly a little lighter
        fur_uv.append([uv[v] for v in (x, y, z)])
        fur_tone.append(np.clip(tone, 0, 255))

    # ---- plates and the mask: lifted, with a rim
    def box_uv(p, n, k=0.33):
        m = model(p)
        ax = int(np.argmax(np.abs(n)))
        u, v = [i for i in range(3) if i != ax]
        return (float(m[u] * k), float(m[v] * k))

    lifted = {}  # plate name -> {corner id: lifted position}, for the decals
    plate_tris = collections.defaultdict(list)
    report = []
    for name in list(PLATES) + ["mask"]:
        ts = [t for t in range(len(T)) if owner.get(t) == name]
        if not ts:
            raise SystemExit("plate %s: no triangle" % name)
        mat = "stone_mask" if name == "mask" else "armor_plates"
        thick = (MASK_THICK if name == "mask" else PLATE_THICK) / SCALE
        vn = collections.defaultdict(lambda: np.zeros(3))
        for t in ts:
            pa, pb, pc = TV[t]
            area_n = np.cross(P[pb] - P[pa], P[pc] - P[pa])
            for v in TV[t]:
                vn[v] += area_n
        if name in LIFT_UP:  # straight up: the rim is a wall and its top a level edge, an arena tier's
            up = {v: P[v] + thick * np.array((0.0, 1.0, 0.0)) for v in vn}
            if name in LEVEL_TOP:
                # Level across: every corner raised to the ridge's height at its own z (the ridge: the corners
                # nearest the spine, a line fitted along z), so the top slopes only as the back does.
                vs = list(up)
                ax = np.array([abs(P[v][0]) for v in vs])
                ridge = [v for v, a_ in zip(vs, ax) if a_ <= ax.min() + 1e-4]
                zs = np.array([P[v][2] for v in ridge])
                ys = np.array([up[v][1] for v in ridge])
                b_, a_ = np.polyfit(zs, ys, 1) if np.ptp(zs) > 1e-6 else (0.0, ys.mean())
                for v in vs:
                    up[v] = np.array((P[v][0], max(up[v][1], a_ + b_ * P[v][2]), P[v][2]))
                rims = [(up[v][1] - P[v][1]) * SCALE for v in vs]
                z0 = min(P[v][2] for v in vs)
                back = [(up[v][1] - P[v][1]) * SCALE for v in vs if P[v][2] <= z0 + 0.5 / SCALE]
                report.append("plate %s: top levelled across, %.1f degrees along the spine; rim %.2f..%.2f high, "
                              "%.2f..%.2f at the back" % (name, math.degrees(math.atan(abs(b_))), min(rims),
                                                          max(rims), min(back), max(back)))
        else:
            up = {v: P[v] + thick * n / (np.linalg.norm(n) + 1e-12) for v, n in vn.items()}
        lifted[name] = up
        edges = collections.Counter()
        for t in ts:
            q = TV[t]
            for e in range(3):
                edges[(q[e], q[(e + 1) % 3])] += 1
        rim = 0
        for t in ts:
            q = TV[t]
            n = fn[t]
            tri(mat, [(up[v], box_uv(up[v], n), PS[v]) for v in q])
            plate_tris[name].append(tuple(up[v] for v in q))
            for e in range(3):
                va, vb = q[e], q[(e + 1) % 3]
                if (vb, va) in edges:
                    continue  # inside the plate
                rn = np.cross(P[vb] - P[va], up[va] - P[va])
                rn = rn / (np.linalg.norm(rn) + 1e-12)
                ua, ub = up[va], up[vb]
                # The rim's lower triangle (on the fur's edge) is stone a hand can hold: a climber holding it is one
                # neighbour from the upper triangle, whose top edge is the ledge (charrootdyn_detectCharEdge reads
                # the flagged edges of the held surface and of its neighbours).
                tri("armor_grip" if mat == "armor_plates" else mat,
                    [(P[va], box_uv(P[va], rn), PS[va]), (P[vb], box_uv(P[vb], rn), PS[vb]),
                     (ub, box_uv(ub, rn), PS[vb])])
                tri(mat, [(P[va], box_uv(P[va], rn), PS[va]), (ub, box_uv(ub, rn), PS[vb]),
                          (ua, box_uv(ua, rn), PS[va])])
                rim += 1
        cs = np.array([fc[t] for t in ts])
        report.append("plate %-8s %3d triangles, %3d rim edges, %.2f thick; spans x %.1f..%.1f y %.1f..%.1f "
                      "z %.1f..%.1f" % (name, len(ts), rim, thick * SCALE, cs[:, 0].min(), cs[:, 0].max(),
                                        cs[:, 1].min(), cs[:, 1].max(), cs[:, 2].min(), cs[:, 2].max()))
        if args.report:
            for t in ts:
                report.append("    %d %s %s c %s" % (t, fj[t], np.round(fn[t], 2), np.round(fc[t], 2)))

    # ---- decals: discs dropped onto a plate's lifted surface along its mean normal
    plate_skin = {}
    for name in plate_tris:
        ts = [t for t in range(len(T)) if owner.get(t) == name]
        plate_skin[name] = [tuple(PS[v] for v in TV[t]) for t in ts]

    def decal(mat, plate, centre, normal, radius, rings, segs):
        normal = normal / np.linalg.norm(normal)
        side = np.cross(normal, (0.0, 0.0, 1.0))
        if np.linalg.norm(side) < 0.1:
            side = np.cross(normal, (1.0, 0.0, 0.0))
        side /= np.linalg.norm(side)
        fwd = np.cross(side, normal)
        r = radius / SCALE
        pts = [(0.0, 0.0)] + [(rr / rings * math.cos(2 * math.pi * s / segs), rr / rings * math.sin(2 * math.pi * s
                                                                                                    / segs))
                              for rr in range(1, rings + 1) for s in range(segs)]
        corners, tris_out = [], []
        for px, py in pts:
            o = centre + (side * px + fwd * py) * r + normal * 4.0 / SCALE
            best = None
            for k, (a3, b3, c3) in enumerate(plate_tris[plate]):
                h = ray_tri(o, -normal, a3, b3, c3)
                if h and h[0] > 0 and (best is None or h[0] < best[0]):
                    best = (h[0], h[1], h[2], k)
            if best is None:
                return None
            t_, u_, v_, k = best
            a3, b3, c3 = plate_tris[plate][k]
            tn = np.cross(b3 - a3, c3 - a3)
            tn /= np.linalg.norm(tn)
            hit = o - normal * t_ + tn * DECAL_LIFT / SCALE
            sk = blend_skin(plate_skin[plate][k], (1 - u_ - v_, u_, v_))
            corners.append((hit, (0.5 + 0.5 * px, 0.5 - 0.5 * py), sk))
        n_ring = segs
        for s in range(segs):  # centre fan, then ring quads
            tris_out.append([corners[0], corners[1 + s], corners[1 + (s + 1) % segs]])
        for rr in range(1, rings):
            b0, b1 = 1 + (rr - 1) * n_ring, 1 + rr * n_ring
            for s in range(segs):
                s1 = (s + 1) % segs
                tris_out.append([corners[b0 + s], corners[b1 + s], corners[b1 + s1]])
                tris_out.append([corners[b0 + s], corners[b1 + s1], corners[b0 + s1]])
        # Wound to face out along `normal`, as the plate under it does: a collision ray from above passes through a
        # triangle facing the other way, so a player would stand on the stone beneath.
        for t_ in tris_out:
            if np.dot(np.cross(t_[1][0] - t_[0][0], t_[2][0] - t_[0][0]), normal) < 0:
                t_[1], t_[2] = t_[2], t_[1]
        return tris_out

    def place_decal(mat, plate, centre, normal, radius, rings, segs):
        """The disc at `radius`, shrunk until every corner lands on the plate."""
        r = radius
        while r > radius * 0.3:
            got = decal(mat, plate, centre, normal, r, rings, segs)
            if got is not None:
                for t_ in got:
                    tri(mat, t_)
                return r
            r *= 0.9
        for line in report:
            print(line)
        raise SystemExit("decal %s: no disc of %.2f or less fits on plate %s" % (mat, radius, plate))

    def plate_centre(plate):
        """The middle of the plate's most level triangles (the head plate's sides would pull it off the crown)."""
        tri3 = plate_tris[plate]
        ny = [np.cross(b - a_, c - a_) for a_, b, c in tri3]
        ny = [n[1] / np.linalg.norm(n) for n in ny]
        tri3 = [t for t, y in zip(tri3, ny) if y >= max(ny) - 0.15]
        ar = np.array([np.linalg.norm(np.cross(b - a_, c - a_)) / 2 for a_, b, c in tri3])
        cen = sum(w * (a_ + b + c) / 3 for w, (a_, b, c) in zip(ar, tri3)) / ar.sum()
        nrm = sum(np.cross(b - a_, c - a_) for a_, b, c in tri3)
        return cen, nrm / np.linalg.norm(nrm)

    for mat, plate, radius in SIGILS:
        cen, nrm = plate_centre(plate)
        cen[0] = 0.0  # on the spine
        nrm[0] = 0.0
        r = place_decal(mat, plate, cen, nrm, radius, 2, 12)
        report.append("%s: a disc of %.2f on plate %s at %s" % (mat, r, plate, np.round(model(cen), 2)))
    head = np.mean([P[v] for t in range(len(T)) if owner.get(t) == "mask" for v in TV[t]], axis=0)
    for sx in (1.0, -1.0):
        d = np.array((sx * EYE_DIR[0], EYE_DIR[1], EYE_DIR[2]))
        best = max(plate_tris["mask"], key=lambda tr: float(np.dot((tr[0] + tr[1] + tr[2]) / 3 - head, d)))
        cen = (best[0] + best[1] + best[2]) / 3
        nrm = np.cross(best[1] - best[0], best[2] - best[0])
        r = place_decal("eye", "mask", cen, nrm, EYE_RADIUS, 1, 8)
        report.append("eye: a disc of %.2f on the mask at %s" % (r, np.round(model(cen), 2)))

    # ---- textures
    images = {
        "fur": tex_fur(rng, fur_uv, fur_tone),
        "armor": tex_stone(rng, (118, 122, 112), (84, 98, 74)),
        "mask": tex_stone(rng, (150, 146, 134), (110, 112, 96), grooves=True),
        "sigil": tex_sigil(rng),
        "eye": tex_eye(rng),
    }

    # ---- write: the Fox's nodes, skin and animations; a new mesh, materials and images
    j = json.loads(json.dumps(g.j))
    blob = bytearray()
    views = []

    def view(data, target=None):
        while len(blob) % 4:
            blob.append(0)
        v = dict(buffer=0, byteOffset=len(blob), byteLength=len(data))
        if target:
            v["target"] = target
        blob.extend(data)
        views.append(v)
        return len(views) - 1
    keep = set()
    for s in j.get("skins", []):
        if "inverseBindMatrices" in s:
            keep.add(s["inverseBindMatrices"])
    for an in j.get("animations", []):
        for sm in an["samplers"]:
            keep.update((sm["input"], sm["output"]))
    accs, amap, vmap = [], {}, {}
    for ai in sorted(keep):
        acc = dict(j["accessors"][ai])
        ov = acc["bufferView"]
        if ov not in vmap:  # accessors share views at their own offsets
            data, stride = g.view(ov)
            vmap[ov] = view(bytes(data))
            if stride:
                views[vmap[ov]]["byteStride"] = stride
        acc["bufferView"] = vmap[ov]
        amap[ai] = len(accs)
        accs.append(acc)
    for s in j.get("skins", []):
        if "inverseBindMatrices" in s:
            s["inverseBindMatrices"] = amap[s["inverseBindMatrices"]]
    for an in j.get("animations", []):
        for sm in an["samplers"]:
            sm["input"], sm["output"] = amap[sm["input"]], amap[sm["output"]]

    def accessor(arr, ctype, typ, target=None, minmax=False):
        arr = np.ascontiguousarray(arr)
        a_ = dict(bufferView=view(arr.tobytes(), target), componentType=ctype, count=int(arr.shape[0]), type=typ)
        if minmax:
            a_["min"] = [float(x) for x in arr.min(0)]
            a_["max"] = [float(x) for x in arr.max(0)]
        accs.append(a_)
        return len(accs) - 1
    img_index, imgs, texs = {}, [], []
    for key, data in images.items():
        imgs.append(dict(name=key, mimeType="image/png", bufferView=view(data)))
        texs.append(dict(sampler=0, source=len(imgs) - 1))
        img_index[key] = len(texs) - 1
    mats, new_prims = [], []
    counts = []
    for name, image, extras in MATERIALS:
        corners = [c for tr in out[name] for c in tr]
        if not corners:
            raise SystemExit("material %s has no triangle" % name)
        pa = np.array([c[0] for c in corners], "<f4")
        ta = np.array([c[1] for c in corners], "<f4")
        ja = np.zeros((len(corners), 4), "<u2")
        wa = np.zeros((len(corners), 4), "<f4")
        for k, c in enumerate(corners):
            for s, (jn_, w) in enumerate(c[2][:4]):
                ja[k, s], wa[k, s] = jn_, w
        mats.append(dict(name=name, extras=extras, pbrMetallicRoughness=dict(
            baseColorTexture=dict(index=img_index[image]), metallicFactor=0.0, roughnessFactor=0.9)))
        new_prims.append(dict(attributes=dict(
            POSITION=accessor(pa, 5126, "VEC3", 34962, True), TEXCOORD_0=accessor(ta, 5126, "VEC2", 34962),
            JOINTS_0=accessor(ja, 5123, "VEC4", 34962), WEIGHTS_0=accessor(wa, 5126, "VEC4", 34962)),
            material=len(mats) - 1))
        counts.append("%s %d" % (name, len(out[name])))
    j["accessors"], j["bufferViews"] = accs, views
    j["images"], j["textures"], j["materials"] = imgs, texs, mats
    j["samplers"] = [dict(magFilter=9729, minFilter=9987, wrapS=10497, wrapT=10497)]
    j["meshes"] = [dict(name="fox_colossus", primitives=new_prims)]
    mnode["mesh"] = 0
    j["nodes"][mi]["mesh"] = 0
    j["asset"] = dict(version="2.0", generator="tools/make_fox_colossus_gltf.py",
                      copyright="Fox: CC-BY 4.0 PixelMannen (model, CC0), @tomkranis (rigging, animation), "
                                "@AsoboStudio and @scurest (glTF); reworked by Awakening of Mono")
    while len(blob) % 4:
        blob.append(0)
    j["buffers"] = [dict(byteLength=len(blob))]
    js = json.dumps(j, separators=(",", ":")).encode()
    js += b" " * ((-len(js)) % 4)
    glb = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(blob))
    glb += struct.pack("<I4s", len(js), b"JSON") + js + struct.pack("<I4s", len(blob), b"BIN\0") + bytes(blob)
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "wb") as f:
        f.write(glb)
    for line in report:
        print(line)
    print("materials: %s triangles" % ", ".join(counts))
    print("wrote %s: %d bytes, %d images" % (args.out, len(glb), len(imgs)))
    return 0


if __name__ == "__main__":
    sys.exit(main())

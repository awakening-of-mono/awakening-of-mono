#!/usr/bin/env python3
"""Can a player climb this colossus? An estimate from the collision as the game reads it, with the player's own limits.

    python tools/check_climb.py GROUP_DIR [--scale 3] [--motions all|NAME,NAME] [--frames 4] [--json OUT]
    python tools/check_climb.py --arena GROUP_DIR [--json OUT]        a static arena (every static CLB in it)
    python tools/check_climb.py --self-test

GROUP_DIR is an imported group (tools/import_gltf.py's --out): its skeleton (files/skel/*.skb), its skinned body
collision (the files/col/*.clb whose groups are the skeleton's nodes) and its motions (files/anim/*.anb with a track
per node). The collision is posed in the rest pose and in each chosen motion (--frames poses spread over it), at the
spawn's scale (the Lua spawn's `scale`, default 3), and checked in each pose:

  STAND   tops (plane y > 0) too steep to stand on: slippery (SLIP) tops past the player's slip limit, any top past
          its slope limit; the player slides or tumbles off them.
  CLIMB   climbable surfaces (SLIP clear, GRIP or BOSS set) that face down past the hang limit: the hands hold, the
          player hangs and cannot climb on (an overhang); a dead end on the path.
  LEDGE   flagged ledge edges the game never lists: the held surface's own flagged edges, and those of the surfaces
          next to it across its unflagged edges, are the only ones it searches; a ledge whose surface and neighbours
          are all unclimbable is never found.
  WEAK    weak points (PARTS 1..12) whose triangles face into the body (a ray out of their centre meets the body
          first) or whose disc is smaller than the player's collision sphere.
  PATH    a path from the ground to each weak point over triangles: hold a climbable triangle, climb to one next to
          it or within the hands' wall probe, stand on a top, walk to a neighbouring top, pull up from a ledge the
          hold lists, grab from a top or from the ground within reach. Reported as the collision groups (skeleton
          nodes) it passes, or, for a point it never reaches, the reached triangle nearest to it.

Every limit is the game's (LIMITS below, each with where the code reads it); cases measured
in the game check them, they do not set them. The checker is an estimate: a route
test (the pilot) is the proof. Exit: 0 no finding / 1 findings / 2 error.
"""
import argparse
import collections
import glob
import json
import math
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import encode_mod_assets as E  # noqa: E402
import read_game_assets as RG  # noqa: E402
from write_mod_assets import Xff  # noqa: E402

# The player's limits. Values marked CLASS / ROWS were read from the running game by tests/mods/climb_limits_probe
# (the player's CharacterClass fields and the condition rows its motion graph judges); the code that uses each is
# named beside it.
LIMITS = collections.OrderedDict(
    # checkGeoCollisionStatus (gamecore/collision/geo_collision_status.h): a surface is gripped when SLIP is clear and
    # GRIP or BOSS is set.
    grip_mask=0x7, grip_slip=0x2,
    # checkGeoCollisionStatus: the hands' climbable-wall probe, charrootdyn_detectCharClimbableWall(1.3, 0.55, 0.5),
    # takes a wall nearer than 0.55 (world units) to the hold: a hold moves to a climbable surface that near.
    wall_probe_near=0.55, wall_probe_far=1.3,
    # charrootdyn_checkSlopeLimit (manager/root_dynamics/charrootdyn_offset.h): a plane whose y in the character's
    # frame is below iosGetTableCos(0x2AAA) = cos 60 degrees is refused as a parent whatever the motion.
    parent_limit_deg=60.0,
    # ROWS: the stand, walk and run rows (PLAYER_DEFAULT 3, 10, 14; PLAYER_RUN 4, 8, 12) take ParentPlaneSlope <= 45
    # on ground with BOSS clear (their ParentColAttr row has invert 0). No slope row stops a player walking on a
    # colossus before RUN 106 (>= 70, RUN_FALL), and the parent limit (60) comes first: dip_fox's fur was run on at
    # 47.6. 45 is kept as a margin, a choice. The tumbles are the ground moving (RUN 45..50 -> SLOPE, SLOPE 29..36 and
    # 66..73 -> TUMBLE_DOWN: mod_dip_fox_2026_11_16.md), not its slope. SLIP tops: walk_slip_deg below.
    walk_deg=45.0,
    # ROWS: a hold with the grab held splits at 22.5 degrees (PLAYER_GRIP2 17, PLAYER_CROUCH 38 and 39, PLAYER_DEFAULT
    # 59 and 60: <= 22.5 one motion, > 22.5 another), as a landing on a non-slip colossus surface does (PLAYER_JUMP 39,
    # PLAYER_JYURYOKU_FALL 32: HColSlope 22.5..60). A top steeper than this is a slope to the player: letting go or
    # landing there does not stand, and slippery stone (no grip) there throws the player off.
    stand_deg=22.5, walk_slip_deg=22.5,
    # ROWS: a hold on a surface whose ParentPlaneSlope is 135..270 (facing down past 135 degrees) goes to the hang by
    # the hands (PLAYER_GRIP2 9, PLAYER_GRIP2_TURN 9, PLAYER_HANG3_START_GRIP 1, PLAYER_HANG3_GRIP 3); only a slope
    # under 135 takes it back to climbing (PLAYER_HANG3_GRIP 2).
    hang_deg=135.0,
    # CLASS: collisionSphereRadius 0.3 (init_character_obj.h from the player's object definition).
    sphere_radius=0.3,
    # From the ground: the root rose at most 0.84 in a jump before a grip (probe JUMP lines), plus the hands' wall
    # probe's far reach 1.3 (checkGeoCollisionStatus). An estimate: the hang rays (gPlayerHangPointTable) are data
    # not read here.
    reach=2.14,
    # A jump onto a top from the ground: the same probe JUMP lines' rise, 0.84 (a top whose lowest corner is that
    # near the ground is boarded, as the pilot's `board` jumps onto dip_fox's tail tip).
    jump=0.84,
)

ATTR_BOSS, ATTR_SLIP, ATTR_GRIP = 0x1, 0x2, 0x4
SKINNED_LEDGE_WORD = 0xFFFFFFFF


# ------------------------------------------------------------------------------------------------ reading

def decode_clb_edges(x):
    """A CLB as the game walks it: (corners [[(group, (x, y, z, w))]], tris [(a, b, c)], attrs per tri (64-bit word),
    group per tri, ledge flags per tri [3], neighbour per tri [3] (a triangle index or -1), static). Edge e runs from
    corner e to corner e + 1. A skinned group's local edge (word, surface, group | 0x80000000) names a surface of that
    group, a dependent one (word, entry, owner) the owner's dep list entry (GetCollisionDBNext3); a short (static)
    edge is (flag, surface), 0x8000 + 0xFFFF for none, a ledge when the flag's low 15 bits are not 0."""
    c = Xff(x)
    R = c.rodata
    h = c.entry
    _w00, gc, gt, ni, nd, ia, da = struct.unpack_from("<iiIiiII", R, h)
    ac, at = struct.unpack_from("<iI", R, h + 0x30)
    words = [struct.unpack_from("<Q", R, at + 16 * i)[0] for i in range(ac)]
    corners, cid = [], {}

    def corner(terms):
        k = tuple((g, tuple(round(v, 6) for v in q)) for g, q in terms)
        if k not in cid:
            cid[k] = len(corners)
            corners.append(terms)
        return cid[k]
    gverts, base, deplist, raw = [], [], [], []
    static = False
    for gi in range(gc):
        o = gt + 0x90 * gi
        nv, vp, compact, short = struct.unpack_from("<iIBB", R, o)
        comp, ns, sp, _bp = struct.unpack_from("<IiII", R, o + 0xC)
        ndl, dl = struct.unpack_from("<iI", R, o + 0x50)
        if compact:
            static = True
            off = struct.unpack_from("<4f", R, comp)
            sc = struct.unpack_from("<4f", R, comp + 16)
            V = [tuple(struct.unpack_from("<3h", R, vp + 6 * i)[k] / 32768.0 * sc[k] + off[k] for k in range(3)) + (1.0,)
                 for i in range(nv)]
        else:
            V = [struct.unpack_from("<4f", R, vp + 16 * i) for i in range(nv)]
        gverts.append(V)
        base.append(len(raw))
        deplist.append([struct.unpack_from("<I", R, dl + 4 * k)[0] for k in range(ndl)] if (ndl > 0 and dl) else [])
        for i in range(ns):
            if short:
                s = struct.unpack_from("<10H", R, sp + 0x14 * i)
                v, a = s[1:4], s[0]
                edges = []
                for k in range(3):
                    fl, nb = s[4 + 2 * k], s[5 + 2 * k]
                    none = fl == 0x8000 and nb == 0xFFFF
                    edges.append((0 if none else fl & 0x7FFF, ("short", gi, nb) if not none else None))
            else:
                s = struct.unpack_from("<3I" + "iIi" * 3 + "i", R, sp + 0x34 * i)
                v, a = s[:3], s[12]
                edges = []
                for k in range(3):
                    w, nb, g = s[3 + 3 * k], s[4 + 3 * k], s[5 + 3 * k]
                    if nb == 0xFFFFFFFF:
                        edges.append((w & 0xFFFFFFFF, None))
                    elif g < 0:
                        edges.append((w & 0xFFFFFFFF, ("local", g & 0x7FFFFFFF, nb)))
                    else:
                        edges.append((w & 0xFFFFFFFF, ("dep", g, nb)))
            raw.append((tuple(corner([(gi, V[k])]) for k in v), a, gi, edges))
    infl = []
    for k in range(ni):
        r, = struct.unpack_from("<I", R, ia + 4 * k)
        n, = struct.unpack_from("<i", R, r)
        infl.append([struct.unpack_from("<iI", R, r + 4 + 8 * j) for j in range(n)])
    nlocal = len(raw)
    for k in range(nd):
        d = struct.unpack_from("<6i" + "iIi" * 3 + "i", R, da + 0x40 * k)
        cs = []
        for j in range(3):
            g, v = d[2 * j], d[2 * j + 1]
            terms = [(g, gverts[g][v])] if g >= 0 else [(gg, gverts[gg][vv]) for gg, vv in infl[v]]
            cs.append(corner(terms))
        edges = []
        for m in range(3):
            w, nb, g = d[6 + 3 * m], d[7 + 3 * m], d[8 + 3 * m]
            if nb == 0xFFFFFFFF:
                edges.append((w & 0xFFFFFFFF, None))
            elif g < 0:
                edges.append((w & 0xFFFFFFFF, ("local", g & 0x7FFFFFFF, nb)))
            else:
                edges.append((w & 0xFFFFFFFF, ("dep", g, nb)))
        owner = next((gi for gi in range(gc) if k in deplist[gi]), -1)
        raw.append((tuple(cs), d[15], owner, edges))
    tris, attrs, groups, flags, nbrs = [], [], [], [], []
    for v, a, gi, edges in raw:
        tris.append(v)
        attrs.append(words[a] if 0 <= a < len(words) else 0)
        groups.append(gi)
        fl, nb = [], []
        for w, link in edges:
            fl.append(w != 0)
            if link is None:
                nb.append(-1)
            elif link[0] == "short":
                nb.append(base[link[1]] + link[2])
            elif link[0] == "local":
                nb.append(base[link[1]] + link[2] if link[1] < gc else -1)
            else:
                dl = deplist[link[1]] if link[1] < gc else []
                nb.append(nlocal + dl[link[2]] if link[2] < len(dl) else -1)
        flags.append(fl)
        nbrs.append(nb)
    return dict(corners=corners, tris=tris, attrs=attrs, groups=groups, ledge=flags, nbrs=nbrs, static=static)


def find_body(gdir):
    """(skb path, clb path, [(motion name, anb path)]) of an imported group."""
    skbs = sorted(glob.glob(os.path.join(gdir, "files", "skel", "*.skb")))
    if not skbs:
        raise SystemExit("%s: no files/skel/*.skb (not an imported colossus group)" % gdir)
    nodes, _root = RG.read_skb(open(skbs[0], "rb").read())
    best = None
    for p in sorted(glob.glob(os.path.join(gdir, "files", "col", "*.clb"))):
        d = decode_clb_edges(open(p, "rb").read())
        if d["static"] or max(d["groups"], default=-1) >= len(nodes):
            continue
        if best is None or len(d["tris"]) > best[1]:
            best = (p, len(d["tris"]))
    if best is None:
        raise SystemExit("%s: no skinned collision for the skeleton's %d nodes" % (gdir, len(nodes)))
    motions = []
    for p in sorted(glob.glob(os.path.join(gdir, "files", "anim", "*.anb"))):
        try:
            frames, tracks = E.decode_anb(open(p, "rb").read())
        except Exception:
            continue
        if len(tracks) == len(nodes) and frames > 0:
            motions.append((os.path.splitext(os.path.basename(p))[0], p))
    return skbs[0], best[0], motions


# ------------------------------------------------------------------------------------------------ posing

def pose_qs(nodes, anb, frame):
    frames, tracks = E.decode_anb(anb)
    qs = []
    for i, n in enumerate(nodes):
        keys = tracks[i][1] if i < len(tracks) else None
        qs.append(keys[min(frame, len(keys) - 1)] if keys else n["q"])
    return qs, frames


def read_places(path):
    """The node places a mod logged as the game posed the body: every `PLACES ... nodes N: x,y,z;...` line of a log
    (dip_fox's trace: body-local model units, node 0 first) -> [[(x, y, z)] per node] in log order."""
    out = []
    for ln in open(path, encoding="utf-8", errors="replace"):
        i = ln.find("PLACES ")
        if i < 0 or ": " not in ln[i:]:
            continue
        body = ln[i:].split(": ", 1)[1].strip()
        try:
            out.append([tuple(float(v) for v in p.split(",")) for p in body.split(";") if p])
        except ValueError:
            continue
    if not out:
        raise SystemExit("%s: no PLACES line" % path)
    return out


def worlds_from_places(nodes, qs, places):
    """World matrices that put every node where the game posed it: top down, each node keeps its motion rotation
    turned by the least rotation that points its children's rest offsets at their logged places (one child: the swing
    between the two directions; more: the best fit, Kabsch). The mod's own turns (pose_rotate: the lean, a tail's IK)
    are all such swings; a turn about a bone's own axis is not seen in places and is lost."""
    P = np.array(places[:len(nodes)], float)
    P = P - P[0]
    kids = collections.defaultdict(list)
    for i, n in enumerate(nodes):
        if n["parent"] >= 0:
            kids[n["parent"]].append(i)
    out = [None] * len(nodes)

    def fit(i, R):
        cs = [c for c in kids[i] if c < len(P) and np.linalg.norm(nodes[c]["t"]) > 1e-6]
        if not cs:
            return R
        a = np.array([R @ np.array(nodes[c]["t"]) for c in cs])
        b = np.array([P[c] - P[i] for c in cs])
        if len(cs) == 1:
            u, v = a[0] / np.linalg.norm(a[0]), b[0] / max(np.linalg.norm(b[0]), 1e-12)
            ax = np.cross(u, v)
            s, c = np.linalg.norm(ax), float(u @ v)
            if s < 1e-9:
                return R
            k = ax / s
            K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
            return (np.eye(3) + s * K + (1 - c) * K @ K) @ R
        U, _, Vt = np.linalg.svd(a.T @ b)
        D = np.diag([1.0, 1.0, np.sign(np.linalg.det(Vt.T @ U.T))])
        return Vt.T @ D @ U.T @ R

    def w(i):
        if out[i] is None:
            n = nodes[i]
            L = np.array(RG.qmat(qs[i] if qs else n["q"]))
            R = (np.array(w(n["parent"]))[:3, :3] @ L) if n["parent"] >= 0 else L
            R = fit(i, R) if i < len(P) else R
            t = P[i] if i < len(P) else np.array(RG.mapply(w(n["parent"]), n["t"]))
            out[i] = RG.m4(R.tolist(), list(t))
        return out[i]
    for i in range(len(nodes)):
        w(i)
    return out


def posed_corners(nodes, corners, qs=None, W=None):
    W = W or RG.worlds(nodes, qs)
    out = np.zeros((len(corners), 3))
    for i, terms in enumerate(corners):
        p = np.zeros(3)
        for gi, q in terms:
            if gi < len(W):
                p += np.array(RG.mapply(W[gi], q[:3], q[3]))
            else:
                p += np.array(q[:3])
        out[i] = p
    return out


# ------------------------------------------------------------------------------------------------ geometry

def tri_planes(P, T):
    a, b, c = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]
    n = np.cross(b - a, c - a)
    area = np.linalg.norm(n, axis=1)
    n = n / np.maximum(area, 1e-12)[:, None]
    return n, area / 2.0, (a + b + c) / 3.0


def slope_deg(n):
    """GetPlaneSlopeDegree (manager/motion/motion_matrix_walk.h): acos of the plane's y, in degrees."""
    return np.degrees(np.arccos(np.clip(n[:, 1], -1.0, 1.0)))


def _seg_seg(p1, q1, p2, q2):
    d1, d2, r = q1 - p1, q2 - p2, p1 - p2
    a = np.einsum("ij,ij->i", d1, d1)
    e = np.einsum("ij,ij->i", d2, d2)
    f = np.einsum("ij,ij->i", d2, r)
    c = np.einsum("ij,ij->i", d1, r)
    b = np.einsum("ij,ij->i", d1, d2)
    den = a * e - b * b
    s = np.where(den > 1e-12, np.clip((b * f - c * e) / np.maximum(den, 1e-12), 0, 1), 0.0)
    t = (b * s + f) / np.maximum(e, 1e-12)
    s = np.where(t < 0, np.clip(-c / np.maximum(a, 1e-12), 0, 1), np.where(t > 1, np.clip((b - c) / np.maximum(a, 1e-12), 0, 1), s))
    t = np.clip(t, 0, 1)
    return np.linalg.norm(p1 + d1 * s[:, None] - p2 - d2 * t[:, None], axis=1)


def _pt_tri(p, a, b, c):
    """Distance from points p to triangles (a, b, c), row by row."""
    ab, ac, ap = b - a, c - a, p - a
    n = np.cross(ab, ac)
    nn = np.maximum(np.einsum("ij,ij->i", n, n), 1e-18)
    dist_plane = np.einsum("ij,ij->i", ap, n) / nn
    proj = p - n * dist_plane[:, None]
    # barycentric of proj
    v0, v1, v2 = ab, ac, proj - a
    d00 = np.einsum("ij,ij->i", v0, v0)
    d01 = np.einsum("ij,ij->i", v0, v1)
    d11 = np.einsum("ij,ij->i", v1, v1)
    d20 = np.einsum("ij,ij->i", v2, v0)
    d21 = np.einsum("ij,ij->i", v2, v1)
    den = np.maximum(d00 * d11 - d01 * d01, 1e-18)
    v = (d11 * d20 - d01 * d21) / den
    w = (d00 * d21 - d01 * d20) / den
    inside = (v >= 0) & (w >= 0) & (v + w <= 1)
    d_in = np.linalg.norm(p - proj, axis=1)
    d_e = np.minimum(np.minimum(_seg_seg(p, p, a, b), _seg_seg(p, p, b, c)), _seg_seg(p, p, c, a))
    return np.where(inside, d_in, d_e)


def near_pairs(P, T, dist):
    """Pairs (i, j), i < j, of triangles closer than dist (corner-to-triangle and edge-to-edge)."""
    cen = (P[T[:, 0]] + P[T[:, 1]] + P[T[:, 2]]) / 3.0
    rad = np.max(np.linalg.norm(P[T] - cen[:, None, :], axis=2), axis=1)
    out = []
    n = len(T)
    step = max(1, 2000000 // max(1, n))
    for s in range(0, n, step):
        d = np.linalg.norm(cen[s:s + step, None, :] - cen[None, :, :], axis=2)
        ii, jj = np.nonzero(d - rad[s:s + step, None] - rad[None, :] < dist)
        ii = ii + s
        keep = ii < jj
        out.append(np.stack([ii[keep], jj[keep]], 1))
    cand = np.concatenate(out) if out else np.zeros((0, 2), int)
    if not len(cand):
        return cand
    A, B = P[T[cand[:, 0]]], P[T[cand[:, 1]]]
    best = np.full(len(cand), np.inf)
    for k in range(3):
        best = np.minimum(best, _pt_tri(A[:, k], B[:, 0], B[:, 1], B[:, 2]))
        best = np.minimum(best, _pt_tri(B[:, k], A[:, 0], A[:, 1], A[:, 2]))
        for m in range(3):
            best = np.minimum(best, _seg_seg(A[:, k], A[:, (k + 1) % 3], B[:, m], B[:, (m + 1) % 3]))
    return cand[best < dist]


def ray_hits(P, T, origin, d, skip):
    """The nearest t > 0 where the ray origin + t d meets a triangle not in skip (Moller-Trumbore), and its index."""
    a, b, c = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]
    e1, e2 = b - a, c - a
    h = np.cross(d[None, :], e2)
    det = np.einsum("ij,ij->i", e1, h)
    ok = np.abs(det) > 1e-12
    inv = np.where(ok, 1.0 / np.where(ok, det, 1.0), 0.0)
    s = origin[None, :] - a
    u = np.einsum("ij,ij->i", s, h) * inv
    q = np.cross(s, e1)
    v = np.einsum("j,ij->i", d, q) * inv
    t = np.einsum("ij,ij->i", e2, q) * inv
    hit = ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 1e-6)
    if skip is not None:
        hit &= ~skip
    if not hit.any():
        return None, -1
    i = int(np.argmin(np.where(hit, t, np.inf)))
    return float(t[i]), i


# ------------------------------------------------------------------------------------------------ the checks

def classify(attrs, n):
    attrs = np.array(attrs, dtype=np.uint64)
    slip = (attrs & ATTR_SLIP) != 0
    grip = ~slip & ((attrs & (ATTR_GRIP | ATTR_BOSS)) != 0)
    weak = ((attrs >> 4) & 0x3F).astype(int)
    sl = slope_deg(n)
    return slip, grip, weak, sl


def check_pose(P, d, names, scale, L, label, ground=None):
    """Every check on one pose. P: corner positions, model units; the checks run in world units (times scale). ground:
    the ground's height (model units) where the game stands the body; default its lowest corner."""
    T = np.array(d["tris"], int)
    Pw = P * scale
    n, area, cen = tri_planes(Pw, T)
    slip, grip, weak, sl = classify(d["attrs"], n)
    groups = np.array(d["groups"])
    nt = len(T)
    top = n[:, 1] > 0
    # Where a player stands: arriving (a let-go or a landing) only on a top no steeper than stand_deg; walking on
    # across tops up to walk_deg (slippery stone: walk_slip_deg). Nothing steeper than parent_limit_deg holds a parent.
    standable = top & (sl <= min(L["stand_deg"], L["parent_limit_deg"]))
    walkable = top & (sl <= np.minimum(np.where(slip, L["walk_slip_deg"], L["walk_deg"]), L["parent_limit_deg"]))
    overhang = grip & (sl > L["hang_deg"])
    res = collections.OrderedDict(pose=label)

    def gname(g):
        return "%d %s" % (g, names[g]) if 0 <= g < len(names) else str(g)

    def by_group(mask):
        c = collections.Counter(groups[mask].tolist())
        return [dict(group=gname(g), tris=k, area=round(float(area[mask & (groups == g)].sum()), 2))
                for g, k in c.most_common()]
    steep_slip = top & slip & (sl > L["walk_slip_deg"]) & (sl <= 90)
    steep_any = top & ~slip & (sl > L["walk_deg"]) & (sl <= 90)
    res["stand"] = dict(slippery_too_steep=by_group(steep_slip), too_steep=by_group(steep_any))
    res["climb"] = dict(overhang=by_group(overhang))

    # Ledges the game can't find (charrootdyn_detectCharEdge through GetCollisionDBEdgeInfoNext3).
    found_by = collections.defaultdict(set)
    for s in range(nt):
        if not grip[s]:
            continue
        for e in range(3):
            if d["ledge"][s][e]:
                found_by[(s, e)].add(s)
        for e in range(3):
            nb = d["nbrs"][s][e]
            if nb < 0 or d["ledge"][s][e]:
                continue
            for e2 in range(3):
                if d["ledge"][nb][e2]:
                    found_by[(nb, e2)].add(s)
    lost, seen = [], set()
    for t in range(nt):
        for e in range(3):
            if not d["ledge"][t][e]:
                continue
            nb = d["nbrs"][t][e]
            key = (min(t, nb), max(t, nb)) if nb >= 0 else (t, -1 - e)
            if key in seen:
                continue
            seen.add(key)
            other = [(nb, e2) for e2 in range(3) if nb >= 0 and d["nbrs"][nb][e2] == t and d["ledge"][nb][e2]]
            if found_by.get((t, e)) or any(found_by.get(o) for o in other):
                continue
            lost.append((t, nb))
    lc = collections.Counter(gname(groups[t]) for t, _ in lost)
    res["ledges"] = dict(flagged=len(seen), never_found=len(lost),
                         never_found_by_group=[dict(group=g, edges=k) for g, k in lc.most_common()])

    # Weak points.
    weak_ids = sorted(set(weak[weak > 0].tolist()))
    wres = []
    for w in weak_ids:
        m = weak == w
        nsum = (n[m] * area[m][:, None]).sum(0)
        nl = np.linalg.norm(nsum)
        nrm = nsum / nl if nl > 0 else np.array([0.0, 1.0, 0.0])
        c = (cen[m] * area[m][:, None]).sum(0) / max(area[m].sum(), 1e-12)
        radius = float(np.max(np.linalg.norm(Pw[T[m]].reshape(-1, 3) - c, axis=1)))
        facing = n[m] @ nrm
        # The surface it lies on: the nearest triangle of the body under its centre. A disc wound against it faces
        # into the body: a player standing there stands on that surface, and a grab finds nothing to hold.
        others = np.nonzero(~m)[0]
        dist = _pt_tri(np.repeat(c[None, :], len(others), 0), Pw[T[others, 0]], Pw[T[others, 1]], Pw[T[others, 2]])
        under = int(others[np.argmin(dist)]) if len(others) else -1
        t_out, i_out = ray_hits(Pw, T, c + nrm * 1e-3, nrm, m)
        r = collections.OrderedDict(point=w, tris=int(m.sum()), group=sorted({gname(g) for g in groups[m].tolist()}),
                                    radius=round(radius, 3), normal_y=round(float(nrm[1]), 3),
                                    climbable=bool(grip[m].all()), standable=bool(standable[m].any()),
                                    mixed_winding=int((facing < 0).sum()))
        if under >= 0:
            r["lies_on"] = dict(group=gname(groups[under]), gap=round(float(dist.min()), 3),
                                facing=round(float(n[under] @ nrm), 3))
            if n[under] @ nrm < 0:
                r["faces_into_body"] = "wound against the surface it lies on (group %s, %.2f under its centre)" % (
                    gname(groups[under]), float(dist.min()))
        if t_out is not None and t_out < L["sphere_radius"] and "faces_into_body" not in r:
            r["covered"] = "group %s lies %.2f over its centre: a player there stands on that" % (
                gname(groups[i_out]), t_out)
        if radius < L["sphere_radius"]:
            r["too_small"] = "radius %.2f under the player's collision sphere %.2f" % (radius, L["sphere_radius"])
        wres.append(r)
    res["weak_points"] = wres

    # The path: nodes are (triangle, held) and (triangle, standing), plus the ground.
    adj = [set() for _ in range(nt)]
    for t in range(nt):
        for e in range(3):
            nb = d["nbrs"][t][e]
            if nb >= 0:
                adj[t].add(nb)
                adj[nb].add(t)
    near = [set() for _ in range(nt)]
    for i, j in near_pairs(Pw, T, L["wall_probe_near"]):
        near[i].add(j)
        near[j].add(i)
    reach = [set() for _ in range(nt)]
    for i, j in near_pairs(Pw, T, L["reach"]):
        reach[i].add(j)
        reach[j].add(i)
    ground = float(Pw[:, 1].min()) if ground is None else ground * scale
    tri_lo = Pw[T][:, :, 1].min(1)
    ledge_top = {}
    for (t, e), holders in found_by.items():
        nb = d["nbrs"][t][e]
        for s in holders:
            for u in (t, nb):
                if u >= 0 and standable[u]:
                    ledge_top.setdefault(s, set()).add(u)
    start = []
    for t in range(nt):
        if grip[t] and tri_lo[t] - ground <= L["reach"]:
            start.append((t, 0))
        if walkable[t] and tri_lo[t] - ground <= L["wall_probe_near"]:
            start.append((t, 1))
    prev = {s: None for s in start}
    todo = collections.deque(start)
    while todo:
        t, st = todo.popleft()
        nxt = []
        if st == 0:  # held
            if overhang[t]:
                continue
            nxt += [(u, 0) for u in adj[t] | near[t] if grip[u]]
            nxt += [(u, 1) for u in adj[t] | {t} if standable[u] and grip[u]]
            nxt += [(u, 1) for u in ledge_top.get(t, ())]
        else:  # standing
            nxt += [(u, 1) for u in adj[t] | near[t] if walkable[u]]
            nxt += [(u, 0) for u in reach[t] | {t} if grip[u]]
        for q in nxt:
            if q not in prev:
                prev[q] = (t, st)
                todo.append(q)
    reached = {t for t, _ in prev}
    paths = []
    for w in weak_ids:
        m = np.nonzero(weak == w)[0]
        goal = [(t, s) for t in m for s in (0, 1) if (t, s) in prev]
        if goal:
            g = goal[0]
            chain = []
            while g is not None:
                chain.append(g)
                g = prev[g]
            chain.reverse()
            seq = []
            for t, s in chain:
                tag = gname(groups[t]) + (" standing" if s else "")
                if not seq or seq[-1] != tag:
                    seq.append(tag)
            paths.append(dict(point=w, reached=True, via=seq))
        else:
            wc = cen[m].mean(0)
            rlist = sorted(reached, key=lambda t: float(np.linalg.norm(cen[t] - wc)))
            stop = rlist[0] if rlist else None
            p = dict(point=w, reached=False)
            if stop is not None:
                p["nearest_reached"] = dict(group=gname(groups[stop]), distance=round(float(np.linalg.norm(cen[stop] - wc)), 2),
                                            held=(stop, 0) in prev, standing=(stop, 1) in prev,
                                            overhang=bool(overhang[stop]), body_local=[round(float(v) / scale, 2)
                                                                                      for v in cen[stop]])
            paths.append(p)
    res["path"] = dict(start_triangles=len(start), reached_triangles=len(reached), of=nt, points=paths)

    # The walk alone: from a top at the ground, standing only, across walkable tops (a ramp meant to be walked, as
    # dip_fox's tail). Where it ends short of a point, the steep tops next to the walked ones are what stops it.
    wstart = [t for t in range(nt) if walkable[t] and tri_lo[t] - ground <= L["jump"]]
    wprev = {t: None for t in wstart}
    todo = collections.deque(wstart)
    while todo:
        t = todo.popleft()
        for u in adj[t] | near[t]:
            if walkable[u] and u not in wprev:
                wprev[u] = t
                todo.append(u)
    walks = []
    for w in weak_ids:
        m = np.nonzero(weak == w)[0]
        hit = [t for t in m if t in wprev]
        q = dict(point=w, reached=bool(hit))
        if not hit and wprev:
            wc = cen[m].mean(0)
            stop = min(wprev, key=lambda t: float(np.linalg.norm(cen[t] - wc)))
            q["walked_to"] = dict(group=gname(groups[stop]), distance=round(float(np.linalg.norm(cen[stop] - wc)), 2),
                                  body_local=[round(float(v) / scale, 2) for v in cen[stop]])
            # the steep tops bordering the walk's nearest end, steepest first
            edge = sorted({u for t in wprev if np.linalg.norm(cen[t] - cen[stop]) < 2.0 * scale
                           for u in adj[t] | near[t] if top[u] and not walkable[u]}, key=lambda u: -sl[u])
            q["blocked_by"] = [dict(group=gname(groups[u]), slope=round(float(sl[u]), 1),
                                    body_local=[round(float(v) / scale, 2) for v in cen[u]]) for u in edge[:4]]
        walks.append(q)
    res["walk"] = dict(start_triangles=len(wstart), walked_triangles=len(wprev), points=walks)
    return res


def findings(res):
    """-> (blocking, warnings). Blocking: a weak point wound into the body, covered, too small, not climbable, or
    reached from the ground in no pose. Warnings: steep tops, ledges no hold finds, a point the path misses in one
    pose (fights pose the body: dip_fox is climbed only while stuck), a disc closer to the surface under it than the
    player's sphere."""
    block, warn = [], []
    reached = collections.defaultdict(list)
    for r in res:
        p = r["pose"]
        st = r["stand"]
        if st["slippery_too_steep"]:
            warn.append("%s: slippery tops steeper than %.1f degrees (the player slides off): %s" % (
                p, LIMITS["walk_slip_deg"], ", ".join("%s (%d)" % (g["group"], g["tris"]) for g in st["slippery_too_steep"][:6])))
        if st["too_steep"]:
            warn.append("%s: tops (not slippery) steeper than %.0f degrees (walked onto, the player runs off; "
                        "past %.0f no parent holds): %s" % (
                            p, LIMITS["walk_deg"], LIMITS["parent_limit_deg"],
                            ", ".join("%s (%d)" % (g["group"], g["tris"]) for g in st["too_steep"][:6])))
        for q in r.get("walk", {}).get("points", []):
            if q["reached"] or not q.get("walked_to"):
                continue
            wt = q["walked_to"]
            warn.append("%s: weak point %d not reached by walking alone; the walk ends on group %s at body-local %s, "
                        "%.1f away, beside %s" % (
                            p, q["point"], wt["group"], wt["body_local"], wt["distance"],
                            ", ".join("%s at %.0f degrees %s" % (b["group"], b["slope"], b["body_local"])
                                      for b in q["blocked_by"][:2]) or "no steep top"))
        if r["climb"]["overhang"]:
            warn.append("%s: climbable surfaces facing down past %.0f degrees (the hands hold, the player hangs): %s" % (
                p, LIMITS["hang_deg"], ", ".join("%s (%d)" % (g["group"], g["tris"]) for g in r["climb"]["overhang"][:6])))
        if r["ledges"]["never_found"]:
            warn.append("%s: %d of %d ledges never found (no climbable surface holds them or their neighbour): %s" % (
                p, r["ledges"]["never_found"], r["ledges"]["flagged"],
                ", ".join("%s (%d)" % (g["group"], g["edges"]) for g in r["ledges"]["never_found_by_group"][:6])))
        for w in r["weak_points"]:
            if "faces_into_body" in w:
                block.append("%s: weak point %d faces into the body: %s" % (p, w["point"], w["faces_into_body"]))
            if "covered" in w:
                block.append("%s: weak point %d covered: %s" % (p, w["point"], w["covered"]))
            if w["mixed_winding"]:
                block.append("%s: weak point %d has %d triangles wound against the rest" % (p, w["point"], w["mixed_winding"]))
            if "too_small" in w:
                block.append("%s: weak point %d too small: %s" % (p, w["point"], w["too_small"]))
            if not w["climbable"]:
                block.append("%s: weak point %d is not climbable everywhere" % (p, w["point"]))
            lo = w.get("lies_on")
            if lo and "faces_into_body" not in w and lo["gap"] * 1.0 < LIMITS["sphere_radius"]:
                warn.append("%s: weak point %d lies %.2f over group %s, under the player's sphere (%.2f): a grab "
                            "there may take that surface instead" % (p, w["point"], lo["gap"], lo["group"],
                                                                      LIMITS["sphere_radius"]))
        for q in r["path"]["points"]:
            reached[q["point"]].append(q["reached"])
            if not q["reached"]:
                nr = q.get("nearest_reached") or {}
                warn.append("%s: weak point %d not reached; the nearest reached triangle is in group %s, %.1f away%s" % (
                    p, q["point"], nr.get("group"), nr.get("distance", 0.0),
                    " (an overhang: the hands hold, the player hangs)" if nr.get("overhang") else ""))
    for pt, ok in sorted(reached.items()):
        if not any(ok):
            block.append("weak point %d is reached from the ground in no pose checked" % pt)
    return _merge(block), _merge(warn)


def _merge(lines):
    """One line per message, naming the poses it holds in ("rest: x" and "walk frame 0: x" -> "x (rest, walk frame 0)")."""
    poses = collections.OrderedDict()
    for ln in lines:
        p, _, msg = ln.partition(": ") if ": " in ln and not ln.startswith("weak point") else ("", "", ln)
        poses.setdefault(msg, []).append(p)
    out = []
    for msg, ps in poses.items():
        ps = [p for p in ps if p]
        out.append(msg + (" [%s]" % (", ".join(ps) if len(ps) <= 3 else "%d poses: %s ..." % (len(ps), ", ".join(ps[:3])))
                          if ps else ""))
    return out


def feet_ground(W, feet, clearance, scale):
    """The ground the game stands the body on (model units): the lowest foot node the spawn's clearance (world units)
    over it (the host's `feet`). None without feet: the lowest corner then."""
    if not feet:
        return None
    return min(RG.mapply(W[i], (0, 0, 0))[1] for i in feet) - clearance / scale


def check_group(gdir, scale=3.0, motions="all", frames=4, limits=None, clb=None, skb=None, places=None,
                places_motion=None, feet=None, clearance=0.0):
    """The checks on an imported group, rest pose and the chosen motions -> dict(limits, poses, findings). places: a
    log with PLACES lines (read_places): each a pose as the game built it, the nodes' turns taken from places_motion's
    first frame (default the rest pose) and swung onto the logged places (worlds_from_places). feet: the skeleton
    nodes (indices or names) the game stands the body on, with the spawn's clearance; without them the ground is each
    pose's lowest corner, which a body sunk into the ground (a stuck head, a tail laid under it) puts too low."""
    L = dict(LIMITS)
    L.update(limits or {})
    skb_p, clb_p, mots = find_body(gdir)
    skb_p, clb_p = skb or skb_p, clb or clb_p
    nodes, _root = RG.read_skb(open(skb_p, "rb").read())
    names = [nd["name"] for nd in nodes]
    d = decode_clb_edges(open(clb_p, "rb").read())
    feet = [f if isinstance(f, int) else names.index(f) for f in (feet or [])]
    poses = [("rest", None)]
    if motions:
        want = None if motions == "all" else set(motions.split(","))
        for name, p in mots:
            if want is not None and not any(w == name or name.endswith("_" + w) for w in want):
                continue
            x = open(p, "rb").read()
            nf, _ = E.decode_anb(x)
            for k in range(frames):
                f = int(round(k * (nf - 1) / max(1, frames - 1))) if frames > 1 else 0
                poses.append(("%s frame %d" % (name, f), (x, f)))
    res = []
    for label, src in poses:
        qs = pose_qs(nodes, *src)[0] if src else None
        W = RG.worlds(nodes, qs)
        res.append(check_pose(posed_corners(nodes, d["corners"], W=W), d, names, scale, L, label,
                              feet_ground(W, feet, clearance, scale)))
    if places:
        src = [p for n, p in mots if places_motion and (n == places_motion or n.endswith("_" + places_motion))]
        if places_motion and not src:
            raise SystemExit("--places-motion %s: no such motion" % places_motion)
        qs = pose_qs(nodes, open(src[0], "rb").read(), 0)[0] if src else None
        for k, pl in enumerate(read_places(places)):
            W = worlds_from_places(nodes, qs, pl)
            res.append(check_pose(posed_corners(nodes, d["corners"], W=W), d, names, scale, L, "logged pose %d" % (k + 1),
                                  feet_ground(W, feet, clearance, scale)))
    return dict(tool="check_climb", group=os.path.abspath(gdir), clb=os.path.relpath(clb_p, gdir), scale=scale,
                feet=feet, clearance=clearance, limits=L, poses=res, **dict(zip(("findings", "warnings"), findings(res))))


def check_arena(gdir, limits=None):
    L = dict(LIMITS)
    L.update(limits or {})
    res = []
    for p in sorted(glob.glob(os.path.join(gdir, "files", "col", "*.clb"))):
        d = decode_clb_edges(open(p, "rb").read())
        if not d["static"]:
            continue
        P = np.array([np.array(t[0][1][:3]) for t in d["corners"]])
        res.append(check_pose(P, d, [], 1.0, L, os.path.basename(p)))
    return dict(tool="check_climb", arena=os.path.abspath(gdir), limits=L, poses=res,
                **dict(zip(("findings", "warnings"), findings(res))))


def print_report(r):
    for pr in r["poses"]:
        pa = pr["path"]
        print("pose %s: ledges %d (%d never found), weak points %s, path from %d ground triangles reaches %d of %d" % (
            pr["pose"], pr["ledges"]["flagged"], pr["ledges"]["never_found"],
            " ".join("%d:%s" % (q["point"], "reached" if q["reached"] else "NOT") for q in pa["points"]) or "none",
            pa["start_triangles"], pa["reached_triangles"], pa["of"]))
        for q in pa["points"]:
            if q["reached"]:
                print("  point %d via %s" % (q["point"], " > ".join(q["via"])))
        wk = pr.get("walk")
        if wk:
            print("  walking alone from %d ground tops: %d tops, weak points %s" % (
                wk["start_triangles"], wk["walked_triangles"],
                " ".join("%d:%s" % (q["point"], "reached" if q["reached"] else "NOT") for q in wk["points"]) or "none"))
    for f in r["warnings"]:
        print("WARNING " + f)
    for f in r["findings"]:
        print("FINDING " + f)
    print("CLIMB_VERDICT: %s" % ("PASS (%d warnings)" % len(r["warnings"]) if not r["findings"] else
                                 "%d findings, %d warnings" % (len(r["findings"]), len(r["warnings"]))))


def self_test():
    # Two triangles sharing an edge, both climbable; a third far away.
    P = np.array([[0, 0, 0], [1, 0, 0], [0, 1, 0], [1, 1, 0], [5, 5, 5], [6, 5, 5], [5, 6, 5]], float)
    T = np.array([[0, 1, 2], [1, 3, 2], [4, 5, 6]])
    pr = near_pairs(P, T, 0.1)
    assert {tuple(x) for x in pr.tolist()} == {(0, 1)}, pr
    t, i = ray_hits(P, T, np.array([0.2, 0.2, -1.0]), np.array([0.0, 0.0, 1.0]), None)
    assert i == 0 and abs(t - 1.0) < 1e-9, (t, i)
    assert abs(slope_deg(np.array([[0.0, 1.0, 0.0]]))[0]) < 1e-9
    # A three-node chain bent 30 degrees at its middle joint: the logged places give that turn back.
    nodes = [dict(t=(0.0, 0.0, 0.0), q=(0, 0, 0, 1), parent=-1), dict(t=(0.0, 0.0, -1.0), q=(0, 0, 0, 1), parent=0),
             dict(t=(0.0, 0.0, -1.0), q=(0, 0, 0, 1), parent=1)]
    a = math.radians(30)
    places = [(0, 0, 0), (0, 0, -1), (0, -math.sin(a), -1 - math.cos(a))]
    W = worlds_from_places(nodes, None, places)
    got = RG.mapply(W[1], (0, 0, -1))
    assert np.allclose(got, places[2], atol=1e-9), got
    print("self-test PASS")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("group", nargs="?")
    ap.add_argument("--arena", action="store_true")
    ap.add_argument("--scale", type=float, default=3.0, help="the Lua spawn's scale (default 3)")
    ap.add_argument("--motions", default="all", help="all, none, or motion names (file names or their last part)")
    ap.add_argument("--frames", type=int, default=4, help="poses per motion, spread over it")
    ap.add_argument("--places", metavar="LOG", help="also check each pose a mod logged (PLACES lines: the game's own "
                    "pose, the mod's on_pose turns included)")
    ap.add_argument("--places-motion", metavar="NAME", help="the motion playing when the places were logged (its "
                    "first frame gives each bone's turn about its own axis; default the rest pose)")
    ap.add_argument("--feet", help="the nodes (names or numbers, comma-separated) the game stands the body on: the "
                    "map's \"feet\" as the import reports them (default: each pose's lowest corner is the ground)")
    ap.add_argument("--clearance", type=float, default=0.0, help="the spawn's clearance (world units) of --feet")
    ap.add_argument("--json", help="write the result as JSON here")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    if a.self_test:
        return self_test()
    if not a.group:
        ap.error("a group folder")
    if a.arena:
        r = check_arena(a.group)
    else:
        feet = [int(f) if f.strip().isdigit() else f.strip() for f in a.feet.split(",")] if a.feet else None
        r = check_group(a.group, a.scale, None if a.motions == "none" else a.motions, a.frames, places=a.places,
                        places_motion=a.places_motion, feet=feet, clearance=a.clearance)
    print_report(r)
    if a.json:
        with open(a.json, "w", encoding="utf-8", newline="\n") as f:
            json.dump(r, f, indent=1)
    return 1 if r["findings"] else 0


if __name__ == "__main__":
    sys.exit(main())

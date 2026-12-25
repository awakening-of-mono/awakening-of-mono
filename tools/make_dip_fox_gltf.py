#!/usr/bin/env python3
"""Write dip_fox, an original colossus design, as a rigged and animated glTF from nothing (mods_examples/dip_fox).

    python tools/make_dip_fox_gltf.py OUT.glb [--rig RIG.json]

The body plan (model units = glTF units, +Y up, +Z the front; the map's "scale" is 1 and the mod spawns it at 3):
  body     a long furred trunk from the rump to the chest, with a furred neck up to the head
  legs     four stilt legs, each three bones (upper, lower, spike) and an unweighted tip joint at the spike's point;
           banded in carved stone, ending in stone spikes
  head     a carved-stone wolf head with two stone ears, two eyes; on the nape, where the neck's fur meets the
           head, a sigil (weak point 2)
  towers   five carved-stone towers along the back; the middle one is a broken stump carrying a sigil (weak point 1)
  tail     a huge furred tail of twelve bones from the rump: the way up, climbed while the colossus is stuck
Every material carries the importer's extras (aom_surface, aom_climb, aom_weak_point, aom_game_texture). The fur's
base colour is drawn here; the stone, the sigils and the eyes are the game's own textures by name
(aom_game_texture), so the glTF holds only a preview colour for them and the mod ships none of the game's images.

Animations, written as keyframes from poses solved here (each leg a two-bone IK onto planted feet, the tail a chain
kept off the ground): idle, walk, crouch, jump, slam (the head driven into the ground), stuck (head in the ground,
tail lying on it), recover, death (a last heave, then down onto the belly, legs buckled) and dead (lying still).
--rig writes the joint names, their target nodes and the numbers the mod's Lua reads (the impact point, the tail's
radii, the jump's foot depths).
Exit: 0 ok / 2 failed.
"""
import argparse
import io
import json
import math
import os
import struct
import sys

import numpy as np

SEED = 11
FPS = 15  # keyframes a second written; the importer samples at the map's fps

# --8<-- [start:skeleton]
# (glTF joint, parent, rest position, the target node it becomes in Dormin's skeleton). The rest rotations are all
# identity, so a joint's rest offset from its parent is the difference of the positions. Node numbers in brackets
# are what the mod's Lua names (colossus.node, pose_rotate, weak_define groups).
TRUNK = [
    ("hips", None, (0.0, 8.0, -3.4), "Bone_KOSI"),     # [0] the root
    ("spine", "hips", (0.0, 8.2, 0.0), "Bone_HARA"),    # [9]
    ("chest", "spine", (0.0, 8.5, 3.4), "Bone_MUNE"),   # [10]
    ("neck", "chest", (0.0, 9.0, 5.0), "Bone_KUBI"),    # [11]
    ("head", "neck", (0.0, 10.0, 6.8), "Bone_KAO"),     # [12]
]
# leg: parent, upper, knee (lower), ankle (spike), tip; the left side (+X); the right is mirrored.
LEGS = {
    "front": ("chest", (1.3, 7.6, 3.8), (2.4, 4.8, 4.6), (2.75, 1.7, 5.3), (2.85, 0.0, 5.4)),
    "hind": ("hips", (1.3, 7.3, -3.8), (2.4, 4.6, -4.9), (2.75, 1.7, -5.3), (2.85, 0.0, -5.4)),
}
LEG_TARGETS = {
    ("front", "L"): ("Bone_JOWA_L", "Bone_UDE_L", "Bone_HAND_A_L", "Bone_HAND_B_L"),  # [14 15 16 17]
    ("front", "R"): ("Bone_JOWA_R", "Bone_UDE_R", "Bone_HAND_A_R", "Bone_HAND_B_R"),  # [31 32 33 34]
    ("hind", "L"): ("Bone_MOMO_L", "Bone_SUNE_L", "Bone_TOE_L", "Bone_TUMASAKI_L"),   # [1 2 3 4]
    ("hind", "R"): ("Bone_MOMO_R", "Bone_SUNE_R", "Bone_TOE_R", "Bone_TUMASAKI_R"),   # [5 6 7 8]
}
TAIL_TARGETS = ["Bone_OP_a", "Bone_OP_a1", "Bone_OP_a2", "Bone_OP_a3", "Bone_OP_a4", "Bone_OP_a5", "Bone_OP_a6",
                "Bone_OP_b1_L", "Bone_OP_b2_L", "Bone_OP_b3_L", "Bone_OP_b1_R", "Bone_OP_b2_R"]
TAIL_BASE = (0.0, 8.4, -5.0)
TAIL_SEG = 1.2       # each of the 12 tail bones
TAIL_PITCH = (4.0, 1.0)  # the rest tail's world pitch, degrees down: first segment, then more each segment
# --8<-- [end:skeleton]


def tail_radius(s):
    """The tail's radius at s (0 the base, 1 the tip): a bushy fox tail, widest a third of the way."""
    if s < 0.35:
        return 1.2 + (2.0 - 1.2) * math.sin(s / 0.35 * math.pi / 2)
    return 0.25 + (2.0 - 0.25) * math.cos((s - 0.35) / 0.65 * math.pi / 2) ** 1.3


# torso and neck: (centre, half-width, half-height), Catmull-Rom between
TORSO = [((0, 8.1, -5.9), 1.4, 1.35), ((0, 8.0, -4.7), 1.6, 1.55), ((0, 8.0, -3.4), 1.8, 1.7),
         ((0, 8.1, -1.7), 1.7, 1.6), ((0, 8.2, 0.0), 1.65, 1.6), ((0, 8.35, 1.7), 1.75, 1.7),
         ((0, 8.5, 3.4), 1.9, 1.85), ((0, 8.75, 4.3), 1.7, 1.7), ((0, 9.0, 5.0), 1.35, 1.4),
         ((0, 9.5, 5.9), 1.15, 1.2), ((0, 10.0, 6.8), 1.05, 1.1), ((0, 10.2, 7.3), 0.9, 0.95)]
# head: along the axis from the head joint to the snout, (s, half-width, half-height, lift)
HEAD_TIP = (0.0, 8.7, 10.6)
HEAD = [(0.0, 1.25, 1.25, 0.10), (0.22, 1.2, 1.15, 0.05), (0.5, 0.85, 0.8, 0.0), (0.78, 0.58, 0.52, -0.05),
        (1.0, 0.3, 0.26, -0.08)]
# towers along the back: (z, half-width, height above the back). The stump is broken off flush with the fur and
# carries the back sigil (its sizes unused): a disc lying on the back SIGIL_BACK_LIFT above the fur (over the fur
# shells), in a ring of stone that slopes down to the fur at STUMP_R, so a walk along the back runs on to it
TOWERS = [(-3.9, 0.55, 1.1), (-2.4, 0.5, 1.7), (0.0, 0.0, 0.0), (2.4, 0.65, 2.3), (4.1, 0.55, 1.4)]
STUMP = 2
SIGIL_BACK_R = 0.85
SIGIL_BACK_LIFT = 0.25
STUMP_R = 1.35
# the head's sigil lies on the neck's fur just behind the head (the stuck head is buried nose first, its crown a wall;
# the nape is walked to down the neck): centred SIGIL_HEAD_Z along the spine, SIGIL_HEAD_LIFT over the fur
SIGIL_HEAD_R = 0.6
SIGIL_HEAD_Z = 6.1
SIGIL_HEAD_LIFT = 0.25
EYE_R = 0.2

# --8<-- [start:materials]
MATERIALS = [  # name, preview colour / image, extras
    ("fur_body", "fur", {"aom_surface": "fur", "aom_climb": True}),
    ("stone_legs", (120, 116, 104), {"aom_surface": "armor", "aom_game_texture": "sz_iwa_k5"}),
    ("stone_towers", (120, 116, 104), {"aom_surface": "armor", "aom_game_texture": "sz_iwa_k5"}),
    ("stone_head", (132, 126, 112), {"aom_surface": "stone", "aom_game_texture": "sz_iwa_k5"}),
    ("sigil_back", (150, 215, 205), {"aom_surface": "skin", "aom_climb": True, "aom_weak_point": 1,
                                     "aom_game_texture": "weak_point_icon_01"}),
    ("sigil_head", (150, 215, 205), {"aom_surface": "skin", "aom_climb": True, "aom_weak_point": 2,
                                     "aom_game_texture": "weak_point_icon_01"}),
    ("eye", (230, 240, 235), {"aom_surface": "eye", "aom_game_texture": "boss_eye_a"}),
]
# --8<-- [end:materials]


# ------------------------------------------------------------------------------------------------ maths

def v3(p):
    return np.asarray(p, float)


def unit(v):
    n = np.linalg.norm(v)
    return v / n if n > 1e-12 else v


def rot(axis, deg):
    a = unit(v3(axis))
    t = math.radians(deg)
    k = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + math.sin(t) * k + (1 - math.cos(t)) * k @ k


def swing(a, b):
    """The least rotation taking direction a onto direction b."""
    a, b = unit(a), unit(b)
    c = float(np.dot(a, b))
    ax = np.cross(a, b)
    s = np.linalg.norm(ax)
    if s < 1e-9:
        if c > 0:
            return np.eye(3)
        p = np.cross(a, (1, 0, 0)) if abs(a[0]) < 0.9 else np.cross(a, (0, 1, 0))
        return rot(p, 180.0)
    return rot(ax, math.degrees(math.atan2(s, c)))


def quat(m):
    """(x, y, z, w) of a rotation matrix."""
    tr = m[0, 0] + m[1, 1] + m[2, 2]
    if tr > 0:
        s = math.sqrt(tr + 1.0) * 2
        q = ((m[2, 1] - m[1, 2]) / s, (m[0, 2] - m[2, 0]) / s, (m[1, 0] - m[0, 1]) / s, 0.25 * s)
    elif m[0, 0] > m[1, 1] and m[0, 0] > m[2, 2]:
        s = math.sqrt(1.0 + m[0, 0] - m[1, 1] - m[2, 2]) * 2
        q = (0.25 * s, (m[0, 1] + m[1, 0]) / s, (m[0, 2] + m[2, 0]) / s, (m[2, 1] - m[1, 2]) / s)
    elif m[1, 1] > m[2, 2]:
        s = math.sqrt(1.0 + m[1, 1] - m[0, 0] - m[2, 2]) * 2
        q = ((m[0, 1] + m[1, 0]) / s, 0.25 * s, (m[1, 2] + m[2, 1]) / s, (m[0, 2] - m[2, 0]) / s)
    else:
        s = math.sqrt(1.0 + m[2, 2] - m[0, 0] - m[1, 1]) * 2
        q = ((m[0, 2] + m[2, 0]) / s, (m[1, 2] + m[2, 1]) / s, 0.25 * s, (m[1, 0] - m[0, 1]) / s)
    q = np.array(q)
    return q / np.linalg.norm(q)


def smooth(x):
    x = min(1.0, max(0.0, x))
    return x * x * (3 - 2 * x)


def lerp(a, b, t):
    return a + (b - a) * t


def piecewise(table, u):
    """Linear through (u, value) pairs."""
    for (u0, a), (u1, b) in zip(table, table[1:]):
        if u <= u1:
            return lerp(a, b, (u - u0) / (u1 - u0) if u1 > u0 else 1.0)
    return table[-1][1]


# ------------------------------------------------------------------------------------------------ the rig

class Rig:
    def __init__(self):
        self.names, self.parent, self.rest, self.target = [], {}, {}, {}
        for n, p, pos, t in TRUNK:
            self.add(n, p, pos, t)
        self.legs = []
        for kind, (par, up, kn, an, tip) in LEGS.items():
            for side, sx in (("L", 1.0), ("R", -1.0)):
                pts = [v3(q) * (sx, 1, 1) for q in (up, kn, an, tip)]
                names = ["%s_%s_%s" % (kind, part, side) for part in ("upper", "lower", "spike", "tip")]
                prev = par
                for nm, q, t in zip(names, pts, LEG_TARGETS[(kind, side)]):
                    self.add(nm, prev, q, t)
                    prev = nm
                self.legs.append(dict(kind=kind, side=side, names=names, home=pts[3].copy()))
        self.tail = []
        p = v3(TAIL_BASE)
        prev = "hips"
        for k in range(12):
            nm = "tail_%02d" % (k + 1)
            self.add(nm, prev, p, TAIL_TARGETS[k])
            self.tail.append(nm)
            prev = nm
            ph = math.radians(TAIL_PITCH[0] + TAIL_PITCH[1] * k)
            p = p + TAIL_SEG * np.array((0.0, -math.sin(ph), -math.cos(ph)))
        self.tail_end = p  # the tail's tip: no joint
        self.index = {n: i for i, n in enumerate(self.names)}

    def add(self, n, p, pos, t):
        self.names.append(n)
        self.parent[n] = p
        self.rest[n] = v3(pos)
        self.target[n] = t

    def off(self, n):
        p = self.parent[n]
        return self.rest[n] - (self.rest[p] if p else 0)

    def child_off(self, n):
        """The rest offset to the joint a bone points at (a tip joint and the tail's last point the same way)."""
        kids = [c for c in self.names if self.parent[c] == n]
        if n == self.tail[-1]:
            return self.tail_end - self.rest[n]
        if n.endswith(("_tip_L", "_tip_R")):
            return self.child_off(self.parent[n])
        if kids:
            return self.rest[kids[0]] - self.rest[n]
        return np.array((0.0, 0.0, 1.0))


RIG = Rig()


def default_pose():
    return dict(body_h=8.0, body_dz=0.0, pitch=0.0, roll=0.0, spine=0.0, chest=0.0, neck=0.0, head=0.0,
                neck_yaw=0.0, head_yaw=0.0, feet={l["names"][0]: (0.0, 0.0, 0.0) for l in RIG.legs},
                spike={l["names"][0]: 0.0 for l in RIG.legs}, tail=(TAIL_PITCH[0], TAIL_PITCH[1]),
                tail_yaw=[0.0] * 12, tail_bend=[0.0] * 12, tail_lift=0.0)


def blend(a, b, t):
    out = {}
    for k in a:
        if k == "feet":
            out[k] = {n: tuple(lerp(np.array(a[k][n]), np.array(b[k][n]), t)) for n in a[k]}
        elif k == "spike":
            out[k] = {n: lerp(a[k][n], b[k][n], t) for n in a[k]}
        elif k in ("tail", "tail_yaw", "tail_bend"):
            out[k] = [lerp(x, y, t) for x, y in zip(a[k], b[k])]
        else:
            out[k] = lerp(a[k], b[k], t)
    return out


def solve(p):
    """World rotations and positions of every joint for a pose (feet planted on y = 0, tail kept off it)."""
    R, P = {}, {}
    root = "hips"
    R[root] = rot((0, 0, 1), p["roll"]) @ rot((1, 0, 0), p["pitch"])
    P[root] = RIG.rest[root] + (0.0, p["body_h"] - RIG.rest[root][1], p["body_dz"])
    for n, ang, yaw in (("spine", p["spine"], 0.0), ("chest", p["chest"], 0.0), ("neck", p["neck"], p["neck_yaw"]),
                        ("head", p["head"], p["head_yaw"])):
        par = RIG.parent[n]
        P[n] = P[par] + R[par] @ RIG.off(n)
        R[n] = R[par] @ rot((0, 1, 0), yaw) @ rot((1, 0, 0), ang)
    for leg in RIG.legs:
        up, lo, sp, tip = leg["names"]
        par = RIG.parent[up]
        P[up] = P[par] + R[par] @ RIG.off(up)
        dx, dy, dz = p["feet"][up]
        sx = 1.0 if leg["side"] == "L" else -1.0
        T = leg["home"] + (sx * dx, dy, dz)
        sdir = unit(RIG.rest[sp] - RIG.rest[tip])
        sdir = rot((1, 0, 0), p["spike"][up]) @ sdir
        slen = np.linalg.norm(RIG.rest[sp] - RIG.rest[tip])
        A = T + sdir * slen
        a = np.linalg.norm(RIG.off(lo))
        b = np.linalg.norm(RIG.off(sp))
        H = P[up]
        d = A - H
        dl = min(np.linalg.norm(d), (a + b) * 0.999)
        dhat = unit(d)
        # the knee bends toward the rest knee's side of the hip-ankle line, carried by the parent's rotation
        r_ank = RIG.rest[sp]
        r_line = r_ank - RIG.rest[up]
        r_knee = RIG.rest[lo] - RIG.rest[up]
        pole = R[par] @ (r_knee - unit(r_line) * np.dot(r_knee, unit(r_line)))
        c = unit(pole - dhat * np.dot(pole, dhat))
        alpha = math.acos(max(-1.0, min(1.0, (a * a + dl * dl - b * b) / (2 * a * dl))))
        K = H + a * (math.cos(alpha) * dhat + math.sin(alpha) * c)
        A = H + dhat * dl if np.linalg.norm(d) > dl else A
        R[up] = swing(R[par] @ RIG.child_off(up), K - H) @ R[par]
        P[lo] = K
        R[lo] = swing(R[up] @ RIG.child_off(lo), A - K) @ R[up]
        P[sp] = A
        tipp = A - sdir * slen
        R[sp] = swing(R[lo] @ RIG.child_off(sp), tipp - A) @ R[lo]
        P[tip] = tipp
        R[tip] = R[sp]
    # tail: world pitch per segment (down +), yawed about the body's up, lifted off the ground
    beta, kappa = p["tail"][0], p["tail"][1]
    prevR = R[root]
    pos = P[root] + R[root] @ RIG.off(RIG.tail[0])
    for k, n in enumerate(RIG.tail):
        P[n] = pos
        ph = math.radians(beta + kappa * k + p["tail_bend"][k])
        yaw = R[root] @ np.array((0.0, 1.0, 0.0))
        d = rot(yaw, p["tail_yaw"][k]) @ np.array((0.0, -math.sin(ph), -math.cos(ph)))
        nxt = pos + TAIL_SEG * unit(d)
        floor = tail_radius((k + 1) / 12.0) * 0.92 + 0.05 + p["tail_lift"]
        if nxt[1] < floor:
            h = np.array((d[0], 0.0, d[2]))
            dy = max(-0.98, min(0.98, (floor - pos[1]) / TAIL_SEG))
            d = unit(h) * math.sqrt(1 - dy * dy) + np.array((0.0, dy, 0.0))
            nxt = pos + TAIL_SEG * d
        R[n] = swing(prevR @ RIG.child_off(n), nxt - pos) @ prevR
        prevR = R[n]
        pos = nxt
    return R, P


def local_quats(R):
    out = {}
    for n in RIG.names:
        par = RIG.parent[n]
        out[n] = quat(R[n] if par is None else R[par].T @ R[n])
    return out


# ------------------------------------------------------------------------------------------------ the motions

GAIT = {("hind", "L"): 0.0, ("front", "L"): 0.25, ("hind", "R"): 0.5, ("front", "R"): 0.75}
STRIDE = 2.4
WALK_T = 2.4
JUMP_BELOW = [(0.0, 5.0), (0.15, 7.4), (0.45, 4.2), (0.75, 4.6), (1.0, 5.8)]  # the root above the tips, per jump
SLAM_IMPACT = 0.35  # of the slam's length: the head meets the ground


def p_idle(t):
    T = 4.0
    w = 2 * math.pi * t / T
    p = default_pose()
    p.update(body_h=8.0 + 0.06 * math.sin(w), chest=1.5 * math.sin(w), neck=2.0 * math.sin(w + 1.0),
             head=-2.0 * math.sin(w + 1.0), head_yaw=6.0 * math.sin(w), tail=(TAIL_PITCH[0] + 2 * math.sin(w), 1.0),
             tail_yaw=[3.0 * math.sin(w - 0.5 * k) for k in range(12)])
    return p


def p_walk(t):
    u0 = t / WALK_T
    w = 2 * math.pi * u0
    p = default_pose()
    p.update(body_h=7.9 + 0.1 * math.sin(2 * w), roll=1.5 * math.sin(w), neck=2.0 * math.sin(2 * w),
             head=-1.5 * math.sin(2 * w), tail_yaw=[5.0 * math.sin(w - 0.45 * k) for k in range(12)])
    feet = {}
    for leg in RIG.legs:
        u = (u0 + GAIT[(leg["kind"], leg["side"])]) % 1.0
        if u < 0.75:
            dz, dy = STRIDE / 2 - STRIDE * u / 0.75, 0.0
        else:
            s = (u - 0.75) / 0.25
            dz, dy = -STRIDE / 2 + STRIDE * smooth(s), 0.9 * math.sin(math.pi * s)
        feet[leg["names"][0]] = (0.0, dy, dz)
    p["feet"] = feet
    return p


def p_crouched():
    p = default_pose()
    p.update(body_h=5.0, pitch=-6.0, chest=-3.0, neck=-18.0, head=8.0, tail=(-6.0, 1.5))
    p["feet"] = {n: (0.4, 0.0, 0.0) for n in p["feet"]}
    return p


def p_crouch(t):
    return blend(p_idle(0.0), p_crouched(), smooth(t / 1.0))


def p_landing():
    p = default_pose()
    p.update(body_h=JUMP_BELOW[-1][1], pitch=4.0, neck=-25.0, head=6.0, tail=(10.0, 0.5))
    for leg in RIG.legs:
        p["feet"][leg["names"][0]] = (0.5, 0.0, 0.9 if leg["kind"] == "front" else -0.3)
    return p


def p_jump(t):
    u = t / 1.2
    below = piecewise(JUMP_BELOW, u)
    tuck = smooth((u - 0.15) / 0.3) * (1 - smooth((u - 0.6) / 0.35))
    p = blend(p_crouched(), p_landing(), smooth((u - 0.5) / 0.5))
    p["body_h"] = below
    p["pitch"] = lerp(-10.0, 4.0, smooth(u)) if u > 0.1 else lerp(-6.0, -10.0, u / 0.1)
    for leg in RIG.legs:
        n = leg["names"][0]
        x, y, z = p["feet"][n]
        inward = -0.5 * tuck
        back = (-0.8 if leg["kind"] == "front" else 0.8) * tuck
        p["feet"][n] = (x + inward, y, z + back)
        p["spike"][n] = (40.0 if leg["kind"] == "front" else -40.0) * tuck
    p["tail"] = (lerp(-6.0, 14.0, smooth(u)), 1.0)
    p["tail_yaw"] = [0.0] * 12
    return p


# The slam's impact and the stuck pose: the body level, the neck and head bent down into the ground, so the rump (and
# the tail's ramp from it) stands low.
IMPACT_POSE = dict(pitch=0.0, chest=6.0, neck=40.0, head=25.0)


def p_impact(body_h):
    p = default_pose()
    p.update(body_h=body_h, tail=(-10.0, 2.0), **IMPACT_POSE)
    for leg in RIG.legs:
        if leg["kind"] == "front":
            p["feet"][leg["names"][0]] = (1.1, 0.0, 0.9)
        else:
            p["feet"][leg["names"][0]] = (0.4, 0.0, 0.0)
    return p


# The ground the game stands the body on: the import drops the root's translation and the host stands the lowest spike
# tip (colossus.spawn `feet`) CLEARANCE world units over its ground, so in every pose the ground lies GROUND under the
# tips, the root as high over it as the pose made it (the importer's `root` report: the stuck loop 6.05).
SCALE, CLEARANCE = 3.0, 0.4  # main.lua's spawn
GROUND = -CLEARANCE / SCALE
_STUCK_TAIL = {}


# The stuck tail's top falls from the rump's crest to the ground at TAIL_TOP_SHAPE[k] times one scale, segment by segment
# (base first): gentle off the crest, steepest in the middle, and its last segments lying along the ground. Every slope
# stays under the player's 45-degree stand limit on a colossus, so the tail is walked up, not climbed.
TAIL_TOP_SHAPE = [0.45, 0.6, 0.85, 1.1, 1.25, 1.3, 1.3, 1.25, 1.1, 0.8, 0.5, 0.4]
TAIL_WIDE = 1.3  # the tail's half-width over its radius: a wide top to walk on
TAIL_RINGS = 4  # the tail tube's rings a bone (build_mesh)


def stuck_tail(p):
    """The stuck tail's world pitch per segment, base first, from TAIL_TOP_SHAPE: each segment pitched so the top line
    (centre plus the half-height) falls at that segment's slope, the scale found so the tail reaches the ground (where
    solve() lays the last segments along it)."""
    if p["body_h"] not in _STUCK_TAIL:
        _, P = solve(dict(p, tail_bend=[0.0] * 12))
        floor = GROUND + tail_radius(1.0) * 0.92 + 0.05  # solve()'s floor under the tip
        r = [tail_radius(k / 12.0) * 0.92 for k in range(13)]

        def pitches(m):
            y, out = P[RIG.tail[0]][1], []
            for k in range(12):
                want = math.tan(math.radians(m * TAIL_TOP_SHAPE[k]))
                lo, hi = -60.0, 85.0
                for _ in range(50):
                    a = math.radians((lo + hi) / 2)
                    if TAIL_SEG * math.sin(a) + r[k] - r[k + 1] < TAIL_SEG * math.cos(a) * want:
                        lo = (lo + hi) / 2
                    else:
                        hi = (lo + hi) / 2
                out.append((lo + hi) / 2)
                y -= TAIL_SEG * math.sin(math.radians(out[-1]))
            return y, out
        lo, hi = 0.0, 60.0
        for _ in range(40):
            m = (lo + hi) / 2
            if pitches(m)[0] > floor:
                lo = m
            else:
                hi = m
        _STUCK_TAIL[p["body_h"]] = pitches((lo + hi) / 2)[1]
    return list(_STUCK_TAIL[p["body_h"]])


def p_stuck_base(body_h):
    p = p_impact(body_h)
    p.update(neck=IMPACT_POSE["neck"] - 2.0, head=IMPACT_POSE["head"] + 1.0, tail=(0.0, 0.0), tail_lift=GROUND)
    p["tail_bend"] = stuck_tail(p)
    return p


def p_slam(t, body_h):
    u = t / 1.0
    if u <= SLAM_IMPACT:
        e = (u / SLAM_IMPACT) ** 2  # accelerating into the ground
        p = blend(p_landing(), p_impact(body_h), e)
        p["tail"] = (lerp(14.0, -10.0, e), 1.0)
        return p
    e = smooth((u - SLAM_IMPACT) / (1 - SLAM_IMPACT))
    p = blend(p_impact(body_h), p_stuck_base(body_h), e)
    p["neck"] += 3.0 * math.sin(math.pi * min(1.0, (u - SLAM_IMPACT) / 0.2))  # the recoil
    return p


def p_stuck(t, body_h):
    T = 2.0
    w = 2 * math.pi * t / T
    p = p_stuck_base(body_h)
    p["neck"] += 2.5 * math.sin(w)
    p["chest"] += 1.0 * math.sin(w)
    p["head_yaw"] = 3.0 * math.sin(w + 0.7)
    p["tail_yaw"] = [1.0 * math.sin(w - 0.3 * k) for k in range(12)]
    return p


def p_recover(t, body_h):
    u = t / 2.0
    a, b = p_stuck_base(body_h), p_idle(0.0)
    p = blend(a, b, smooth((u - 0.1) / 0.9))
    p["neck"] += -22.0 * math.sin(math.pi * min(1.0, u / 0.6))  # the head wrenched out of the ground
    return p


DEATH_T = 3.0
THROE = 0.25  # of the death's length: the last heave before the fall


def p_dead(body_h):
    """Lying dead: the legs buckled and splayed (the front spikes reaching forward, the hind back), the belly on the
    ground, leaning to one side, the head down and turned, the tail flat."""
    p = default_pose()
    p.update(body_h=body_h, pitch=2.0, roll=9.0, chest=2.0, neck=16.0, head=10.0, neck_yaw=8.0, head_yaw=22.0,
             tail=(25.0, 1.0))
    for leg in RIG.legs:
        front = leg["kind"] == "front"
        p["feet"][leg["names"][0]] = (1.5, 0.0, 1.5 if front else -1.5)
        p["spike"][leg["names"][0]] = -50.0 if front else 50.0
    return p


def p_death(t, body_imp, body_dead):
    """The fall: from the stuck pose a last heave (the head half out of the ground), then down onto the belly."""
    u = t / DEATH_T
    a = p_stuck_base(body_imp)
    throe = p_stuck_base(body_imp)
    throe.update(body_h=body_imp + 0.5, neck=6.0, head=8.0, chest=0.0, tail=(-10.0, 0.5))
    if u <= THROE:
        return blend(a, throe, smooth(u / THROE))
    return blend(throe, p_dead(body_dead), smooth((u - THROE) / (1 - THROE)))


def p_lying(t, body_dead):
    """Dead and still; only the tail's tip settles."""
    p = p_dead(body_dead)
    p["tail_yaw"] = [0.4 * math.sin(2 * math.pi * t / 4.0 - 0.3 * k) * k / 11 for k in range(12)]
    return p


# ------------------------------------------------------------------------------------------------ the mesh

class Mesh:
    def __init__(self):
        self.tris = {m[0]: [] for m in MATERIALS}  # material -> [(pos, uv, skin) x 3]

    def tri(self, mat, a, b, c, out=None):
        """One triangle; with `out` (a point inside the solid), wound so its normal faces away from it."""
        if out is not None:
            n = np.cross(b[0] - a[0], c[0] - a[0])
            if np.dot(n, (a[0] + b[0] + c[0]) / 3 - out) < 0:
                b, c = c, b
        self.tris[mat].append((a, b, c))


def skin_trunk(pt):
    """Weights for a point of the trunk or neck, by where it falls along hips-spine-chest-neck-head."""
    chain = ["hips", "spine", "chest", "neck", "head"]
    best = None
    for k in range(len(chain) - 1):
        a, b = RIG.rest[chain[k]], RIG.rest[chain[k + 1]]
        t = float(np.dot(pt - a, b - a) / np.dot(b - a, b - a))
        tc = min(1.0, max(0.0, t))
        d = np.linalg.norm(a + (b - a) * tc - pt)
        if best is None or d < best[0] - 1e-9:
            best = (d, k, t)
    _, k, t = best
    if t < 0 and k == 0:
        return [("hips", 1.0)]
    if t > 1 and k == len(chain) - 2:
        return [("head", 1.0)] if t > 1.15 else [("neck", 0.5), ("head", 0.5)]
    t = min(1.0, max(0.0, t))
    own, w = chain[k], {}
    w[own] = 1.0
    if t < 0.3 and k > 0:
        w[chain[k - 1]] = 0.5 * (1 - t / 0.3)
    if t > 0.7:
        w[chain[k + 1]] = 0.5 * (t - 0.7) / 0.3
    tot = sum(w.values())
    return [(n, x / tot) for n, x in w.items()]


def catmull(pts, n_per):
    out = []
    P = [pts[0]] + list(pts) + [pts[-1]]
    for i in range(1, len(P) - 2):
        p0, p1, p2, p3 = (np.array(x, float) for x in (P[i - 1], P[i], P[i + 1], P[i + 2]))
        for s in range(n_per):
            t = s / n_per
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t +
                              (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
    out.append(np.array(pts[-1], float))
    return out


def tube(mesh, mat, rings, sides, skins, uv_around=2.0, uv_len=3.0, cap0=False, cap1=False, phase=0.0):
    """rings: [(centre, x axis, y axis, half-width, half-height)]; skins: one per ring. Rings joined in quads."""
    pts, uvs = [], []
    v = 0.0
    for i, (c, ax, ay, rx, ry) in enumerate(rings):
        if i:
            v += np.linalg.norm(c - rings[i - 1][0]) / uv_len
        row = []
        for j in range(sides + 1):
            a = 2 * math.pi * (j / sides) + phase
            row.append((c + ax * rx * math.cos(a) + ay * ry * math.sin(a), (uv_around * j / sides, v)))
        pts.append(row)
    for i in range(len(rings) - 1):
        inner = (rings[i][0] + rings[i + 1][0]) / 2
        for j in range(sides):
            a = (pts[i][j][0], pts[i][j][1], skins[i])
            b = (pts[i][j + 1][0], pts[i][j + 1][1], skins[i])
            c = (pts[i + 1][j + 1][0], pts[i + 1][j + 1][1], skins[i + 1])
            d = (pts[i + 1][j][0], pts[i + 1][j][1], skins[i + 1])
            mesh.tri(mat, a, b, c, out=inner)
            mesh.tri(mat, a, c, d, out=inner)
    for i, flag, step in ((0, cap0, 1), (len(rings) - 1, cap1, -1)):
        if not flag:
            continue
        inner = rings[i + step][0]
        centre = (rings[i][0], (0.5 * uv_around, pts[i][0][1][1]), skins[i])
        for j in range(sides):
            mesh.tri(mat, centre, (pts[i][j][0], pts[i][j][1], skins[i]),
                     (pts[i][j + 1][0], pts[i][j + 1][1], skins[i]), out=inner)


def frame(tangent, ref):
    t = unit(tangent)
    y = unit(ref - t * np.dot(ref, t))
    x = unit(np.cross(y, t))
    return x, y


def build_mesh():
    mesh = Mesh()
    # ---- trunk and neck
    centres = catmull([c for c, _, _ in TORSO], 2)
    rx = np.interp(np.linspace(0, len(TORSO) - 1, len(centres)), range(len(TORSO)), [t[1] for t in TORSO])
    ry = np.interp(np.linspace(0, len(TORSO) - 1, len(centres)), range(len(TORSO)), [t[2] for t in TORSO])
    rings, skins = [], []
    for i, c in enumerate(centres):
        tg = centres[min(i + 1, len(centres) - 1)] - centres[max(i - 1, 0)]
        ax, ay = frame(tg, np.array((0.0, 1.0, 0.0)))
        rings.append((c, ax, ay, rx[i], ry[i]))
        skins.append(skin_trunk(c))
    # the rump has no cap: its rim is the tail's first ring, so the fur runs on from the tail onto the back
    tube(mesh, "fur_body", rings, 12, skins, uv_around=2.0, uv_len=3.0, cap1=True, phase=-math.pi / 2)
    rump, rump_skin = rings[0], skins[0]

    def back_top(z, x=0.0):
        """The top of the back at (x, z) on the trunk's 12-sided section, and the trunk's skin above the spine there."""
        zs = [c[2] for c in centres]
        i = int(np.clip(np.searchsorted(zs, z), 1, len(zs) - 1))
        t = (z - zs[i - 1]) / (zs[i] - zs[i - 1])
        c = centres[i - 1] + (centres[i] - centres[i - 1]) * t
        hw, hh = lerp(rx[i - 1], rx[i], t), lerp(ry[i - 1], ry[i], t)
        knots = [math.cos(math.radians(a)) for a in (90, 60, 30, 0)]
        up = float(np.interp(min(abs(x) / hw, 1.0), knots, [math.sin(math.radians(a)) for a in (90, 60, 30, 0)]))
        return float(c[1] + hh * up), skin_trunk(c)

    # ---- tail: one tube with the trunk, from the rump's rim; the first bone's half inside the trunk has no ring.
    # The rings are framed along the trunk's direction (rump to chest) so the shared rim lines up vertex for vertex.
    joints = [RIG.rest[n] for n in RIG.tail] + [RIG.tail_end]
    rings, skins = [rump], [rump_skin]
    # TAIL_RINGS rings a bone, each weighted between the two bones nearest it (half and half at a joint, all one bone
    # at the bone's middle): a bend is spread over a whole segment. With two rings a bone and the joint ring the only
    # blended one, a bend of 20 to 30 degrees in the stuck pose folded the thick tube's top over itself (faces turned
    # back, a wall to a walking player).
    for k in range(12):
        for f in [i / TAIL_RINGS for i in range(TAIL_RINGS)]:
            c = joints[k] + (joints[k + 1] - joints[k]) * f
            if c[2] > rump[0][2] - 0.2:
                continue
            s = (k + f) / 12.0
            ax, ay = frame(joints[k] - joints[k + 1], np.array((0.0, 1.0, 0.0)))
            r = tail_radius(s)
            # widening from the rump's rim over the first segment
            rings.append((c, ax, ay, r * min(TAIL_WIDE, 1.0 + (TAIL_WIDE - 1.0) * s * 12), r * 0.92))
            if f < 0.5:
                w = {RIG.tail[k]: 0.5 + f, (RIG.tail[k - 1] if k else "hips"): 0.5 - f}
            elif k < 11:
                w = {RIG.tail[k]: 1.5 - f, RIG.tail[k + 1]: f - 0.5}
            else:
                w = {RIG.tail[k]: 1.0}
            w = {n: x for n, x in w.items() if x > 1e-6}
            tot = sum(w.values())
            skins.append([(n, x / tot) for n, x in w.items()])
    ax, ay = frame(joints[11] - joints[12], np.array((0.0, 1.0, 0.0)))
    rings.append((joints[12], ax, ay, 0.05, 0.05))
    skins.append([(RIG.tail[11], 1.0)])
    tube(mesh, "fur_body", rings, 12, skins, uv_around=2.0, uv_len=3.0, phase=-math.pi / 2)

    # ---- legs: stone bands, then a stone spike
    for leg in RIG.legs:
        up, lo, sp, tip = leg["names"]
        par = RIG.parent[up]
        rings, skins = [], []
        segs = [(up, RIG.rest[up], RIG.rest[lo], 0.55, 0.45), (lo, RIG.rest[lo], RIG.rest[sp], 0.45, 0.38)]
        for bi, (bone, a, b, r0, r1) in enumerate(segs):
            ln = np.linalg.norm(b - a)
            marks = [(0.0, 0.0)]
            for c0 in (0.22, 0.6):  # two raised bands a bone
                marks += [(c0, 0.0), (c0, 0.12), (c0 + 0.16, 0.12), (c0 + 0.16, 0.0)]
            if bi == 1:
                marks.append((1.0, 0.0))
            for f, band in marks:
                c = a + (b - a) * f
                ax, ay = frame(b - a, np.array((0.0, 0.0, 1.0)))
                r = lerp(r0, r1, f) + band
                rings.append((c, ax, ay, r, r))
                if f == 0.0 and bi == 0:
                    skins.append([(bone, 0.6), (par, 0.4)])
                elif f == 0.0:
                    skins.append([(bone, 0.5), (segs[0][0], 0.5)])
                elif f == 1.0:
                    skins.append([(bone, 0.5), (sp, 0.5)])
                else:
                    skins.append([(bone, 1.0)])
        a, b = RIG.rest[sp], RIG.rest[tip]
        for f, r in ((0.12, 0.42), (0.55, 0.24), (0.999, 0.03)):
            ax, ay = frame(b - a, np.array((0.0, 0.0, 1.0)))
            rings.append((a + (b - a) * f, ax, ay, r, r))
            skins.append([(sp, 1.0)])
        tube(mesh, "stone_legs", rings, 6, skins, uv_around=1.0, uv_len=1.2, cap0=True, cap1=True,
             phase=math.pi / 6)

    # ---- head: a faceted stone loft along the snout, two ears, two cheek shards and the eyes
    h0, h1 = RIG.rest["head"], v3(HEAD_TIP)
    axis = unit(h1 - h0)
    hx, hy = frame(axis, np.array((0.0, 1.0, 0.0)))
    hs = [("head", 1.0)]
    rings = []
    for s, w, hh, lift in HEAD:
        rings.append((h0 + (h1 - h0) * s + hy * lift, hx, hy, w, hh))
    tube(mesh, "stone_head", rings, 8, [hs] * len(rings), uv_around=1.0, uv_len=1.2, cap0=True, cap1=True,
         phase=math.pi / 8)
    centre = (h0 + h1) / 2

    def spike(mat, base_c, base_r, apex, skin):
        b = [base_c + rot(unit(apex - base_c), 90 * k) @ (unit(np.cross(apex - base_c, (1.0, 0.0, 0.0))) * base_r)
             for k in range(4)]
        inner = base_c
        for k in range(4):
            mesh.tri(mat, (b[k], (0.0, 0.0), skin), (b[(k + 1) % 4], (1.0, 0.0), skin), (apex, (0.5, 1.5), skin),
                     out=inner - unit(apex - base_c) * 0.3)
        mesh.tri(mat, (b[0], (0, 0), skin), (b[1], (1, 0), skin), (b[2], (1, 1), skin), out=apex)
        mesh.tri(mat, (b[0], (0, 0), skin), (b[2], (1, 1), skin), (b[3], (0, 1), skin), out=apex)

    for sx in (1.0, -1.0):
        spike("stone_head", h0 + hx * sx * 0.62 + hy * 0.95 + axis * 0.25, 0.32,
              h0 + hx * sx * 0.95 + hy * 2.5 - axis * 0.35, hs)
        spike("stone_head", h0 + hx * sx * 0.95 + hy * 0.2 + axis * 0.9, 0.22,
              h0 + hx * sx * 1.9 + hy * 0.5 - axis * 0.6, hs)

    def disc(mat, c, nrm, radius, rings_n, segs, skin):
        nrm = unit(nrm)
        side = unit(np.cross(nrm, (0.0, 0.0, 1.0))) if abs(nrm[2]) < 0.9 else unit(np.cross(nrm, (1.0, 0.0, 0.0)))
        fwd = np.cross(side, nrm)
        pts = [(0.0, 0.0)] + [(rr / rings_n * math.cos(2 * math.pi * s / segs),
                                rr / rings_n * math.sin(2 * math.pi * s / segs))
                               for rr in range(1, rings_n + 1) for s in range(segs)]
        cs = [(c + (side * px + fwd * py) * radius, (0.5 + 0.5 * px, 0.5 - 0.5 * py), skin) for px, py in pts]
        below = c - nrm
        for s in range(segs):
            mesh.tri(mat, cs[0], cs[1 + s], cs[1 + (s + 1) % segs], out=below)
        for rr in range(1, rings_n):
            b0, b1 = 1 + (rr - 1) * segs, 1 + rr * segs
            for s in range(segs):
                s1 = (s + 1) % segs
                mesh.tri(mat, cs[b0 + s], cs[b1 + s], cs[b1 + s1], out=below)
                mesh.tri(mat, cs[b0 + s], cs[b1 + s1], cs[b0 + s1], out=below)

    # the octagon's faces sit at cos(22.5 degrees) of the half-sizes
    k8 = math.cos(math.pi / 8)
    s_eye = 0.3
    w_eye = np.interp(s_eye, [x[0] for x in HEAD], [x[1] for x in HEAD])
    for sx in (1.0, -1.0):
        c = h0 + (h1 - h0) * s_eye + hx * sx * (w_eye * k8 + 0.03) + hy * 0.2
        disc("eye", c, hx * sx + axis * 0.25, EYE_R, 1, 8, hs)

    # ---- the nape sigil: a disc laid on the neck's fur (straight down onto its triangles), skinned as the fur under it
    fur = np.array([[v[0] for v in tr] for tr in mesh.tris["fur_body"]])  # (n, 3 corners, xyz)

    def fur_top(x, z):
        a, b, c = fur[:, 0], fur[:, 1], fur[:, 2]
        v0, v1 = b - a, c - a
        det = v0[:, 0] * v1[:, 2] - v1[:, 0] * v0[:, 2]
        ok = np.abs(det) > 1e-12
        det = np.where(ok, det, 1.0)
        dx, dz = x - a[:, 0], z - a[:, 2]
        u = (dx * v1[:, 2] - v1[:, 0] * dz) / det
        w = (v0[:, 0] * dz - dx * v0[:, 2]) / det
        hit = ok & (u >= -1e-6) & (w >= -1e-6) & (u + w <= 1 + 1e-6)
        return float(np.max((a[:, 1] + u * v0[:, 1] + w * v1[:, 1])[hit]))

    def nape(r, a_):
        x_, z_ = r * math.cos(a_), SIGIL_HEAD_Z + r * math.sin(a_)
        return (np.array((x_, fur_top(x_, z_) + SIGIL_HEAD_LIFT, z_)),
                (0.5 + 0.5 * r / SIGIL_HEAD_R * math.cos(a_), 0.5 - 0.5 * r / SIGIL_HEAD_R * math.sin(a_)),
                back_top(z_)[1])

    ang = [2 * math.pi * s_ / 12 for s_ in range(12)]
    centre = nape(0.0, 0.0)
    below = centre[0] - (0.0, 1.5, 0.0)
    sig = [[nape(r, a_) for a_ in ang] for r in (SIGIL_HEAD_R * 0.5, SIGIL_HEAD_R)]
    for s_ in range(12):
        s1 = (s_ + 1) % 12
        mesh.tri("sigil_head", centre, sig[0][s_], sig[0][s1], out=below)
        mesh.tri("sigil_head", sig[0][s_], sig[1][s_], sig[1][s1], out=below)
        mesh.tri("sigil_head", sig[0][s_], sig[1][s1], sig[0][s1], out=below)

    # ---- towers along the back, each with an overhanging cap; the stump carries the back sigil
    for ti, (z, hw, ht) in enumerate(TOWERS):
        top, skin = back_top(z)
        y0, y1 = top - 0.6, top + ht

        def box(w, ya, yb, uvk=0.8):
            """A square shaft's four sides from ya to yb; returns its top corners and its centre."""
            c = np.array((0.0, (ya + yb) / 2, z))
            corners = [np.array((sx * w, y, z + sz * w)) for y in (ya, yb) for sx, sz in
                       ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            va, vb = (ya - y0) * uvk, (yb - y0) * uvk
            for k in range(4):
                a, b = corners[k], corners[(k + 1) % 4]
                a2, b2 = corners[4 + k], corners[4 + (k + 1) % 4]
                ln = np.linalg.norm(b - a) * uvk
                mesh.tri("stone_towers", (a, (0, va), skin), (b, (ln, va), skin), (b2, (ln, vb), skin), out=c)
                mesh.tri("stone_towers", (a, (0, va), skin), (b2, (ln, vb), skin), (a2, (0, vb), skin), out=c)
            return corners[4:], c

        def flat(a, b, d, below):
            mesh.tri("stone_towers", (a, (a[0] * 0.8, (a[2] - z) * 0.8), skin),
                     (b, (b[0] * 0.8, (b[2] - z) * 0.8), skin), (d, (d[0] * 0.8, (d[2] - z) * 0.8), skin), out=below)
        if ti == STUMP:
            # the sigil and the stump's ring lie on the fur: polar rings round (0, z), each vertex at its own height
            def on_back(r, a_, lift):
                x_, z_ = r * math.cos(a_), z + r * math.sin(a_)
                return np.array((x_, back_top(z_, x_)[0] + lift, z_))

            def lift_at(r):
                if r <= SIGIL_BACK_R + 1e-9:
                    return SIGIL_BACK_LIFT
                return lerp(SIGIL_BACK_LIFT, 0.02, (r - SIGIL_BACK_R) / (STUMP_R - SIGIL_BACK_R))

            below = np.array((0.0, top - 1.5, z))
            ang = [2 * math.pi * s_ / 12 for s_ in range(12)]
            centre = (on_back(0.0, 0.0, SIGIL_BACK_LIFT), (0.5, 0.5), skin)
            sig = [[(on_back(r, a_, SIGIL_BACK_LIFT), (0.5 + 0.5 * r / SIGIL_BACK_R * math.cos(a_),
                                                       0.5 - 0.5 * r / SIGIL_BACK_R * math.sin(a_)), skin)
                    for a_ in ang] for r in (SIGIL_BACK_R * 0.5, SIGIL_BACK_R)]
            for s_ in range(12):
                s1 = (s_ + 1) % 12
                mesh.tri("sigil_back", centre, sig[0][s_], sig[0][s1], out=below)
                mesh.tri("sigil_back", sig[0][s_], sig[1][s_], sig[1][s1], out=below)
                mesh.tri("sigil_back", sig[0][s_], sig[1][s1], sig[0][s1], out=below)
            ring = [[on_back(r, a_, lift_at(r)) for a_ in ang]
                    for r in (SIGIL_BACK_R, (SIGIL_BACK_R + STUMP_R) / 2, STUMP_R)]
            ring = [[(v, (v[0] * 0.8, (v[2] - z) * 0.8), skin) for v in row] for row in ring]
            for k in range(2):
                for s_ in range(12):
                    s1 = (s_ + 1) % 12
                    mesh.tri("stone_towers", ring[k][s_], ring[k + 1][s_], ring[k + 1][s1], out=below)
                    mesh.tri("stone_towers", ring[k][s_], ring[k + 1][s1], ring[k][s1], out=below)
        else:
            box(hw, y0, y1)
            cap = hw + 0.18
            tc, cc = box(cap, y1, y1 + 0.3)
            flat(tc[0], tc[1], tc[2], cc)
            flat(tc[0], tc[2], tc[3], cc)
            u4 = [np.array((sx * cap, y1, z + sz * cap)) for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            flat(u4[0], u4[1], u4[2], cc + (0.0, 1.0, 0.0))
            flat(u4[0], u4[2], u4[3], cc + (0.0, 1.0, 0.0))
    return mesh


# ------------------------------------------------------------------------------------------------ the fur texture

def _noise(rng, size, octaves):
    from PIL import Image
    acc = np.zeros((size, size))
    tot = 0.0
    for cells, amp in octaves:
        grid = (rng.random((cells, cells)) * 255).astype(np.uint8)
        up = np.asarray(Image.fromarray(grid).resize((size, size), Image.BICUBIC), float) / 255.0
        acc += amp * up
        tot += amp
    return acc / tot


def tex_fur(rng, n=256):
    """Red-brown fur in long overlapping locks, darker in their roots: tiles both ways."""
    base = np.array((128, 52, 36), float)
    grain = _noise(rng, n, ((8, 1.0), (16, 0.6), (32, 0.3))) - 0.5
    img = base[None, None, :] * (0.85 + 0.5 * grain[..., None])
    locks = np.zeros((n, n))
    for _ in range(900):
        x, y = rng.uniform(0, n), rng.uniform(0, n)
        ln = rng.uniform(10, 26)
        wd = rng.uniform(1.5, 3.5)
        tone = rng.uniform(-1, 1)
        for k in range(int(ln)):
            f = k / ln
            yy = int(y + k) % n
            for dx in range(int(-wd), int(wd) + 1):
                xx = int(x + dx * (1 - f) + 0.15 * k) % n
                locks[yy, xx] += tone * (1 - f) * 0.6 + 0.25 * f
    locks = np.clip(locks, -1.2, 1.2)
    img = img * (1 + 0.28 * locks[..., None])
    img[..., 1] *= 0.94
    from PIL import Image
    buf = io.BytesIO()
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(buf, "PNG")
    return buf.getvalue()


# ------------------------------------------------------------------------------------------------ the numbers

def impact_height(R, P):
    """The head's lowest point above the ground, posed."""
    mesh_head = HEAD_VERTS
    pts = [P["head"] + R["head"] @ (v - RIG.rest["head"]) for v in mesh_head]
    return min(p[1] for p in pts), pts


HEAD_VERTS = []


def lowest_body(P, R):
    """The lowest posed vertex of the trunk, neck, tail and head (every material but the legs'), and which."""
    best = (1e9, None)
    for mat, tris in BODY_TRIS.items():
        for tr in tris:
            for v, _, skin in tr:
                q = sum(w * (P[j] + R[j] @ (v - RIG.rest[j])) for j, w in skin)
                if q[1] < best[0]:
                    best = (float(q[1]), mat)
    return best


BODY_TRIS = {}


def find_dead_height():
    """The body height lying dead that puts its lowest vertex 0.05 above the ground (the spike tips on it)."""
    lo, hi = 0.5, 6.0
    for _ in range(30):
        mid = (lo + hi) / 2
        R, P = solve(p_dead(mid))
        y, _ = lowest_body(P, R)
        if y > 0.05:
            hi = mid
        else:
            lo = mid
    return (lo + hi) / 2


def find_impact_height():
    """The body height at the slam's impact that puts the head's lowest point 0.1 above the ground."""
    lo, hi = 1.5, 9.0
    for _ in range(40):
        mid = (lo + hi) / 2
        R, P = solve(p_impact(mid))
        y, _ = impact_height(R, P)
        if y > 0.1:
            hi = mid
        else:
            lo = mid
    return (lo + hi) / 2


# ------------------------------------------------------------------------------------------------ write

def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("out")
    ap.add_argument("--rig", help="also write the rig's names, nodes and the numbers the mod reads, as JSON")
    args = ap.parse_args()
    rng = np.random.default_rng(SEED)
    mesh = build_mesh()
    HEAD_VERTS.extend(c[0] for tr in mesh.tris["stone_head"] for c in tr if c[2] == [("head", 1.0)])
    body_imp = find_impact_height()
    for mat, tris in mesh.tris.items():
        if mat != "stone_legs":  # every eighth triangle is enough to find the lowest point
            BODY_TRIS[mat] = tris[::8] if len(tris) > 64 else tris
    body_dead = find_dead_height()

    anims = {
        "idle": (4.0, p_idle),
        "walk": (WALK_T, p_walk),
        "crouch": (1.2, lambda t: p_crouch(min(t, 1.0))),
        "jump": (1.2, p_jump),
        "slam": (1.0, lambda t: p_slam(t, body_imp)),
        "stuck": (2.0, lambda t: p_stuck(t, body_imp)),
        "recover": (2.0, lambda t: p_recover(t, body_imp)),
        "death": (DEATH_T, lambda t: p_death(t, body_imp, body_dead)),
        "dead": (4.0, lambda t: p_lying(t, body_dead)),
    }
    report = []
    keys = {}
    for name, (T, fn) in anims.items():
        n = int(round(T * FPS))
        times, rots = [], {j: [] for j in RIG.names}
        low_tail = []
        for k in range(n + 1):
            t = T * k / n
            R, P = solve(fn(t))
            q = local_quats(R)
            times.append(t)
            for j in RIG.names:
                rots[j].append(q[j])
            low_tail.append(min(P[x][1] for x in RIG.tail[4:]))
        for j in RIG.names:  # one hemisphere, so the importer's slerp takes the short way
            for k in range(1, len(rots[j])):
                if np.dot(rots[j][k], rots[j][k - 1]) < 0:
                    rots[j][k] = -rots[j][k]
        keys[name] = (times, rots)
        report.append("motion %-8s %.1f s, %d keys; the tail's back two thirds %.2f..%.2f above the feet" % (
            name, T, n + 1, min(low_tail), max(low_tail)))

    R, P = solve(p_impact(body_imp))
    _, hp = impact_height(R, P)
    low = sorted(hp, key=lambda p: p[1])[:6]
    imp = np.mean(low, axis=0) - P["hips"]
    Rs, Ps = solve(p_stuck_base(body_imp))
    report.append("slam: the root %.2f above the feet at the impact; the head lands at body-local (%.2f, %.2f, "
                  "%.2f)" % (body_imp, imp[0], imp[1], imp[2]))
    Rd, Pd = solve(p_dead(body_dead))
    low, what = lowest_body(Pd, Rd)
    report.append("dead: the root %.2f above the feet lying; the lowest body vertex %.2f above the ground (%s)" % (
        body_dead, low, what))
    ends = [Ps[n] for n in RIG.tail] + [Ps[RIG.tail[-1]] + Rs[RIG.tail[-1]] @ RIG.child_off(RIG.tail[-1])]
    tops = [(e[1] + tail_radius(k / 12.0) * 0.92 - GROUND, e[2] - Ps["hips"][2]) for k, e in enumerate(ends)]
    slopes = [math.degrees(math.atan2(tops[k][0] - tops[k + 1][0], tops[k][1] - tops[k + 1][1])) for k in range(12)]
    report.append("stuck: the root %.2f over the game's ground; the tail's top over it at each joint and the tip "
                  "(height, z from the root): %s; each segment's top falling at %s degrees" % (
                      body_imp - GROUND, ", ".join("%.1f@%.1f" % t for t in tops),
                      " ".join("%.0f" % a for a in slopes)))
    _, hs = impact_height(Rs, Ps)
    hl = min(hs, key=lambda q: q[1]) - Ps["head"]
    report.append("stuck: the head's lowest point from the head joint (y, z) %.2f, %.2f" % (hl[1], hl[2]))

    # ---- glTF
    blob = bytearray()
    views, accs = [], []

    def view(data, target=None):
        while len(blob) % 4:
            blob.append(0)
        v = dict(buffer=0, byteOffset=len(blob), byteLength=len(data))
        if target:
            v["target"] = target
        blob.extend(data)
        views.append(v)
        return len(views) - 1

    def accessor(arr, ctype, typ, target=None, minmax=False):
        arr = np.ascontiguousarray(arr)
        a_ = dict(bufferView=view(arr.tobytes(), target), componentType=ctype, count=int(arr.shape[0]), type=typ)
        if minmax:
            a_["min"] = [float(x) for x in arr.min(0)]
            a_["max"] = [float(x) for x in arr.max(0)]
        accs.append(a_)
        return len(accs) - 1

    jidx = {n: i for i, n in enumerate(RIG.names)}
    nodes = []
    for n in RIG.names:
        node = dict(name=n, translation=[float(x) for x in RIG.off(n)])
        kids = [jidx[c] for c in RIG.names if RIG.parent[c] == n]
        if kids:
            node["children"] = kids
        nodes.append(node)
    mesh_node = len(nodes)
    nodes.append(dict(name="dip_fox", mesh=0, skin=0))
    ibm = np.zeros((len(RIG.names), 16), "<f4")
    for i, n in enumerate(RIG.names):
        m = np.eye(4)
        m[:3, 3] = -RIG.rest[n]
        ibm[i] = m.T.ravel()
    skin = dict(name="dip_fox_rig", joints=list(range(len(RIG.names))), skeleton=0,
                inverseBindMatrices=accessor(ibm, 5126, "MAT4"))
    images = {"fur": tex_fur(rng)}
    imgs, texs, img_index = [], [], {}
    for key, data in images.items():
        imgs.append(dict(name=key, mimeType="image/png", bufferView=view(data)))
        texs.append(dict(sampler=0, source=len(imgs) - 1))
        img_index[key] = len(texs) - 1
    mats, prims, counts = [], [], []
    for name, image, extras in MATERIALS:
        tris = mesh.tris[name]
        if not tris:
            raise SystemExit("material %s has no triangle" % name)
        corners = [c for tr in tris for c in tr]
        for tr in tris:
            us = np.array([c[1] for c in tr], float)
            if np.abs(us).max() > 7.9:
                raise SystemExit("material %s: a UV of %s (keep them within +-8)" % (name, us.tolist()))
        pa = np.array([c[0] for c in corners], "<f4")
        ta = np.array([c[1] for c in corners], "<f4")
        ja = np.zeros((len(corners), 4), "<u2")
        wa = np.zeros((len(corners), 4), "<f4")
        for k, c in enumerate(corners):
            for s, (jn, w) in enumerate(c[2][:4]):
                ja[k, s], wa[k, s] = jidx[jn], w
        if isinstance(image, str):
            pbr = dict(baseColorTexture=dict(index=img_index[image]), metallicFactor=0.0, roughnessFactor=0.9)
        else:  # a game texture: the colour is only Blender's preview; export_game_textures.py gives the image
            pbr = dict(baseColorFactor=[c / 255.0 for c in image] + [1.0], metallicFactor=0.0, roughnessFactor=0.9)
        mats.append(dict(name=name, extras=extras, pbrMetallicRoughness=pbr))
        prims.append(dict(attributes=dict(
            POSITION=accessor(pa, 5126, "VEC3", 34962, True), TEXCOORD_0=accessor(ta, 5126, "VEC2", 34962),
            JOINTS_0=accessor(ja, 5123, "VEC4", 34962), WEIGHTS_0=accessor(wa, 5126, "VEC4", 34962)),
            material=len(mats) - 1))
        counts.append("%s %d" % (name, len(tris)))
    animations = []
    for name, (times, rots) in keys.items():
        tacc = accessor(np.array(times, "<f4")[:, None], 5126, "SCALAR", minmax=True)
        samplers, channels = [], []
        for j in RIG.names:
            samplers.append(dict(input=tacc, output=accessor(np.array(rots[j], "<f4"), 5126, "VEC4"),
                                 interpolation="LINEAR"))
            channels.append(dict(sampler=len(samplers) - 1, target=dict(node=jidx[j], path="rotation")))
        animations.append(dict(name=name, samplers=samplers, channels=channels))
    j = dict(asset=dict(version="2.0", generator="tools/make_dip_fox_gltf.py",
                        copyright="dip_fox: a design by the Awakening of Mono user; model written by the script"),
             scene=0, scenes=[dict(name="dip_fox", nodes=[0, mesh_node])], nodes=nodes, skins=[skin],
             meshes=[dict(name="dip_fox", primitives=prims)], materials=mats, images=imgs, textures=texs,
             samplers=[dict(magFilter=9729, minFilter=9987, wrapS=10497, wrapT=10497)], animations=animations,
             accessors=accs, bufferViews=views)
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
    if args.rig:
        rig = dict(joints=[dict(name=n, parent=RIG.parent[n], target=RIG.target[n]) for n in RIG.names],
                   tail=RIG.tail, legs=[l["names"] for l in RIG.legs],
                   impact_body_height=round(body_imp, 4), impact_local=[round(float(x), 4) for x in imp],
                   jump_below=JUMP_BELOW, slam_impact=SLAM_IMPACT,
                   tail_radius=[round(tail_radius(k / 12.0), 3) for k in range(13)])
        with open(args.rig, "w", encoding="utf-8", newline="\n") as f:
            f.write(json.dumps(rig, indent=1) + "\n")
    for line in report:
        print(line)
    print("materials: %s triangles" % ", ".join(counts))
    print("wrote %s: %d bytes, %d joints, %d motions" % (args.out, len(glb), len(RIG.names), len(animations)))
    return 0


if __name__ == "__main__":
    sys.exit(main())

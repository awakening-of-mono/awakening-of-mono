#!/usr/bin/env python3
"""Extract the PREVIEW build's mounted sword swing from the player's own preview disc, once, and write it as a retail
mod group. A proof of concept, not a general preview importer.

    python tools/extract_preview_mounted_sword.py [--preview NICO.DAT] [--retail NICO.DAT] [--out GROUP_DIR]

Reads from PREVIEW NICO.DAT only what the swing is: the two animations (`player_A_uma_atk1.anb`,
`player_A_uma_atk1_cancel.anb`, payload of `animobj_def PLAYER_COMMON` rows 252-253), the three motion rows
(`ph_motion_def PLAYER` 541-543), their transitions (`ph_motion_orient PLAYER_NORMAL_ORIENT`) and the riding attack
control rows (`control-assign PLAYER_RIDDING_ATTACK`, the attack rows of `PLAYER_RIDDING_DEFAULT` / `_HANG`).
Every preview row number is mapped to a RETAIL row by content (pack_nico_group's portable records): motions by the
animation they play, sound and effect frame tables by their sub-table runs, keys and control rows by the retail rows
that play the same part on foot, control modes by their exported cell names. Then writes GROUP_DIR (default
mods_examples/mounted_sword_poc/groups/mounted_sword) in the layout tools/extract_mod_assets.py packs and the game
reads at startup (mod.json "groups"):

  animobj_def      MS_PLAYER_UMA_ATK      the two ANBs (the retail format: write_mod_assets round-trips them)
  ph_motion_def    MS_PLAYER_UMA_ATK      0 swing, 1 hit, 2 miss: retail row 579 (the mounted pat, the preview twin
                                          of preview 544) with the words preview 541-543 differ from 544 in
  ph_motion_orient MS_PLAYER_UMA_ATK      the transitions in and out, retail numbering
  control-assign   MS_PLAYER_RIDDING_DEFAULT / MS_PLAYER_RIDDING_HANG   retail's lists with the two attack rows put
                                          where preview has them; MS_PLAYER_RIDDING_ATTACK the attack mode's rows
  control-mode     MS_PLAYER_CONTROL_MODE 0 riding, 1 riding hang (retail's rows on the lists above), 2 riding attack

The defs reference retail sheets by name hash, so the group holds no other game data; the game resolves them when it
loads it. GROUP_DIR holds the preview disc's data: it is gitignored and never shipped. Exit 0 ok / 2 a check failed /
3 UNMEASURED (a disc absent).
"""
import argparse
import collections
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import local_paths  # noqa: E402
import pack_nico_group as P  # noqa: E402
from hash_symbols import make_hash  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PREVIEW_NICO = local_paths.preview_nico()
DEFAULT_OUT = os.path.join(REPO, "mods_examples", "mounted_sword_poc", "groups", "mounted_sword")
NAME = "MS_PLAYER_UMA_ATK"
PV_ATTACK = (541, 542, 543)  # P攻撃1（馬上）, its hit, its miss
PV_TEMPLATE = 544            # 馬乗り撫で（P）: the mounted pat, the motion the three differ least from
ANIM_ROWS = (252, 253)       # animobj_def PLAYER_COMMON: uma_atk1, uma_atk1_cancel
OUT_OF_SCOPE = (672, 684)    # the standing-on-the-horse swing (a blend_mot_def row): not taken


class Fail(Exception):
    pass


def check(ok, msg):
    if not ok:
        raise Fail(msg)


# ------------------------------------------------------------------------------------------------ a build's sheets

class Build:
    """One NICO.DAT: its entries by (csv, name) and by SH hash, read lazily, and their portable records."""

    def __init__(self, path, tag, fmt):
        self.path, self.tag, self.fmt = path, tag, fmt
        self.rows = P.index_nico(path, 0)
        import extract_mod_assets as E
        tn = E.type_names(path)
        for r in self.rows:
            r["csv"] = tn.get(r["type"] & 0x3FF, "?")
        self.slots = P.descriptor_slots(path, 0)
        self.by_name, self.by_hash = {}, {}
        for r in self.rows:
            self.by_name.setdefault((r["csv"], r["name"]), r)
            self.by_hash.setdefault(r["hash"], r)
        self._recs = {}
        self.f = P.ArchiveFile(path)

    def entry(self, csv, name):
        r = self.by_name.get((csv, name))
        check(r is not None, "%s: no %s %s" % (self.tag, csv, name))
        return r

    def xff(self, r):
        return P.read_xff(self.f, r)

    def payload(self, r):
        return P.parse_payload(P.read_payload(self.f, r), self.fmt)

    def recs(self, r):
        if id(r) not in self._recs:
            size, refs, frefs = self.slots[r["csv"]]
            self._recs[id(r)] = P.portable_records(self.xff(r), size, refs, frefs)
        return self._recs[id(r)]

    def recs_of(self, h):
        r = self.by_hash.get(h)
        return None if r is None or r["csv"] not in self.slots else self.recs(r)

    def named(self, csv, name):
        return self.recs(self.entry(csv, name))

    def sheet_name(self, h):
        r = self.by_hash.get(h)
        return "%s %s" % (r["csv"], r["name"]) if r else "0x%08x" % h

    def cells(self, csv, name):
        """{record: cell name} of the .sdata globals a def exports."""
        r = self.entry(csv, name)
        return {k: nm for nm, k in P.def_cells(self.xff(r), self.slots[csv][0])}

    def deep(self, h, row, d):
        """A record's content with each reference replaced by its target's content, d levels down; strings dropped
        (retail strips the debug names)."""
        R = self.recs_of(h)
        if R is None or row >= len(R) or d == 0:
            return (h, row) if d else (h,)
        return (h, tuple(self.deep(w[1], w[3], d - 1) if w[0] == "A" else (("S",) if w[0] == "S" else w)
                         for w in R[row]))


def ref_to(spec):
    """(sheet hash, row) of a reference word, else None."""
    return (spec[1], spec[3]) if spec[0] == "A" else None


def A(h, tw, row):
    return ("A", h, tw, row)


# ----------------------------------------------------------------------------------------------- row mappings

class Mapper:
    def __init__(self, pv, rt):
        self.pv, self.rt = pv, rt
        self.log = []     # (what, preview, retail, how)
        self.tw = {}      # sheet hash -> the A-row type word a retail reference to it carries

    def note(self, what, p, r, how):
        self.log.append((what, p, r, how))

    def learn_types(self, *csv_names):
        for csv, name in csv_names:
            for rec in self.rt.named(csv, name):
                for w in rec:
                    if w[0] == "A":
                        self.tw.setdefault(w[1], w[2])

    def type_word(self, h):
        check(h in self.tw, "no retail reference to %s seen; its A-row type word is unknown" % self.rt.sheet_name(h))
        return self.tw[h]

    # Motions: a preview PLAYER row plays an animobj row; the retail row playing the animation of that file name.
    def motion(self, prow):
        pm, rm = self.pv.named("ph_motion_def", "PLAYER"), self.rt.named("ph_motion_def", "PLAYER")
        pa, ra = self.pv.named("animobj_def", "PLAYER_COMMON"), self.rt.named("animobj_def", "PLAYER_COMMON")
        path = pa[ref_to(pm[prow][0x50 // 4])[1]][0][1]
        h_ra = self.rt.entry("animobj_def", "PLAYER_COMMON")["hash"]
        hits = [k for k, rec in enumerate(rm) if rec[0x50 // 4][0] == "A" and rec[0x50 // 4][1] == h_ra and
                ra[rec[0x50 // 4][3]][0][1] == path]
        check(len(hits) >= 1, "no retail motion plays %s (preview PLAYER %d)" % (path, prow))
        # Several retail rows may play one file (other speeds or callbacks): the one whose words agree most.
        best = max(hits, key=lambda k: sum(a == b for a, b in zip(rm[k], pm[prow])))
        self.note("motion", prow, best, "plays %s" % path.decode())
        return best

    # Sound / effect frame tables: the retail row whose sub-table run has the same content.
    def frame_table(self, csv, name, prow):
        """The deepest level at which some retail row has the same content decides (a sound's own package differs
        between the builds a few levels down)."""
        h = self.pv.entry(csv, name)["hash"]
        R = self.rt.recs_of(h)
        for depth in (6, 5, 4):
            want = self.pv.deep(h, prow, depth)
            hits = [k for k in range(len(R)) if self.rt.deep(h, k, depth) == want]
            if len(hits) == 1:
                self.note(csv + " " + name, prow, hits[0], "same sub-table run, %d levels deep" % depth)
                return hits[0], True
            if len(hits) > 1:
                k = min(hits, key=lambda q: abs(q - prow))
                self.note(csv + " " + name, prow, k, "same run %d levels deep as rows %s; the nearest" % (depth, hits))
                return k, True
        # No exact run: the retail row of the same number when its run is preview's minus entries (retail dropped a
        # frame), else refuse.
        sub = self.run(self.pv, h, prow)
        mine = self.run(self.rt, h, prow)
        check(mine and all(x in sub for x in mine) and len(sub) - len(mine) <= 1,
              "%s %s row %d: no retail row has its run %s" % (csv, name, prow, sub))
        self.note(csv + " " + name, prow, prow, "SUBSTITUTED: retail's row %d is the run without %s"
                  % (prow, [x for x in sub if x not in mine]))
        return prow, False

    def run(self, b, h, row):
        """A frame table row's sub-table run: (frame, the sheet each entry plays) per entry, to the empty row."""
        tab = b.recs_of(h)[row]
        sh, srow = ref_to(tab[0])
        S = b.recs_of(sh)
        out = []
        while srow < len(S) and S[srow][1] != ("v", 0):
            f = struct.unpack("<f", struct.pack("<I", S[srow][0][1]))[0]
            out.append((f, b.sheet_name(S[srow][1][1]) if S[srow][1][0] == "A" else None))
            srow += 1
        return out

    # Script-control bits: the retail row with the same bit (+4) and mode (+8).
    def script_ctrl(self, prow):
        p = self.pv.named("script-ctrl-def", "DEFAULT")[prow]
        R = self.rt.named("script-ctrl-def", "DEFAULT")
        hits = [k for k, r in enumerate(R) if r[1:] == p[1:]]
        # Several rows name one bit (a status read in several places); the row of the same number when it is one.
        k = prow if prow in hits else (hits[0] if len(hits) == 1 else None)
        check(k is not None, "script-ctrl-def DEFAULT %d: %d retail rows hold bit %d" % (prow, len(hits), p[1][1]))
        self.note("script-ctrl-def DEFAULT", prow, k, "bit %d (%d rows hold it)" % (p[1][1], len(hits)))
        return k

    # Control modes: by the cell the def exports for the row.
    def control_mode(self, prow):
        name = self.pv.cells("control-mode", "PLAYER_CONTROL_MODE").get(prow)
        rc = {v: k for k, v in self.rt.cells("control-mode", "PLAYER_CONTROL_MODE").items()}
        if name is None or name not in rc:
            return None
        self.note("control-mode PLAYER_CONTROL_MODE", prow, rc[name], name)
        return rc[name]

    def else_orient(self, prow):
        """An else_orient_def PLAYER_ANOTHER row: the retail row returning to the same (named) control mode."""
        p = self.pv.named("else_orient_def", "PLAYER_ANOTHER")[prow]
        mode = self.control_mode(ref_to(p[1])[1])
        check(mode is not None, "else_orient_def PLAYER_ANOTHER %d: its mode has no retail cell" % prow)
        R = self.rt.named("else_orient_def", "PLAYER_ANOTHER")
        hits = [k for k, r in enumerate(R) if r[1][0] == "A" and r[1][3] == mode]
        check(len(hits) == 1, "else_orient_def PLAYER_ANOTHER: %d retail rows return to mode %d" % (len(hits), mode))
        self.note("else_orient_def PLAYER_ANOTHER", prow, hits[0], "returns to mode %d" % mode)
        return hits[0]

    def same_chain(self, pref, rref):
        """A preview and a retail control-def condition chain (rows to the end row, kind 1) are the same: each
        row's kind through retail_control_kind, every other word equal."""
        if pref[0] != "A" or rref[0] != "A" or pref[1] != rref[1]:
            return False
        prc, rrc = self.pv.recs_of(pref[1]), self.rt.recs_of(rref[1])
        p, r = pref[3], rref[3]
        while p < len(prc) and r < len(rrc):
            pw, rw = prc[p], rrc[r]
            # A reference compares by (sheet, row): the A-row type ids differ between the builds.
            if P.retail_control_kind(rw[0][1]) != pw[0][1] or [P.spec_content(w) for w in pw[1:]] != \
                    [P.spec_content(w) for w in rw[1:]]:
                return False
            if pw[0][1] == 1:
                return True
            p, r = p + 1, r + 1
        return False

    def assign_rows_to(self, b, assign, mode_row):
        return [(k, r) for k, r in enumerate(b.named("control-assign", assign)) if r[3][0] == "A" and
                r[3][3] == mode_row]


# ----------------------------------------------------------------------------------------------- the conversion

# MotionKind words, preview offset -> retail offset (pack_nico_group.MOTION_KIND_LAYOUT read backwards): preview adds
# five words at +0x94 and has four entry callbacks at +0xA8..+0xB4 where retail has five at +0x94..+0xA4.
def motion_slot(poff):
    if poff < 0x94:
        return poff
    check(not 0x94 <= poff < 0xA8, "preview motion word +0x%x has no retail slot" % poff)
    if poff < 0xB8:
        return poff - 0x14
    return poff - 0x10


def chain_kinds(b, ref):
    """The condition kinds of a control-def chain, to its end row (kind 1)."""
    if ref[0] != "A":
        return set()
    R, k, out = b.recs_of(ref[1]), ref[3], set()
    while k < len(R) and R[k][0][1] != 1:
        out.add(R[k][0][1])
        k += 1
    return out


def choose_donor(rt, csv):
    """The container a new def of this sheet type copies (make_def): the smallest retail def holding a record whose
    exported cells, if any, are one (renamed with the new def)."""
    for xs, name in sorted({(r["xs"], r["name"]) for r in rt.rows if r["csv"] == csv}):
        p = P.def_parts(rt.xff(rt.entry(csv, name)))
        others = [g[0] for g in p["c"]["globals"] if not g[0].startswith(("SH_", "_")) and not g[0].endswith(name)]
        S1 = p["c"]["secs"][1]
        own = P._cstr(S1, struct.unpack_from("<I", S1, p["sh"])[0]).decode("latin1")
        # make_def renames by the name the SH header points at: it must be the entry's (TREE's is not).
        if p["count"] >= 1 and len(others) <= 1 and own == name:
            return name
    raise Fail("no retail %s can be a donor" % csv)


def donor_cells(rt, csv, donor, new):
    p = P.def_parts(rt.xff(rt.entry(csv, donor)))
    return {g[0]: new for g in p["c"]["globals"] if not g[0].startswith(("SH_", "_")) and not g[0].endswith(donor)}


def convert(pv, rt, log=print):
    m = Mapper(pv, rt)
    m.learn_types(("ph_motion_def", "PLAYER"), ("ph_motion_orient", "PLAYER_NORMAL_ORIENT"),
                  ("control-assign", "PLAYER_RIDDING_DEFAULT"), ("control-assign", "PLAYER_ATTACK"),
                  ("control-mode", "PLAYER_CONTROL_MODE"))
    pm = pv.named("ph_motion_def", "PLAYER")
    rm = rt.named("ph_motion_def", "PLAYER")
    rslots = rt.slots
    h_rm = rt.entry("ph_motion_def", "PLAYER")["hash"]
    h_pv_anim = pv.entry("animobj_def", "PLAYER_COMMON")["hash"]

    # Our own sheets' hashes, from the donors' SH type names.
    donors = {csv: choose_donor(rt, csv) for csv in ("animobj_def", "ph_motion_def", "ph_motion_orient",
                                                     "control-assign", "control-mode")}
    tname = {}
    for csv, dn in donors.items():
        # As make_def names it: the SH symbol less the name its header points at.
        p = P.def_parts(rt.xff(rt.entry(csv, dn)))
        sh = [g for g in p["c"]["globals"] if g[0].startswith("SH_")][0][0]
        S1 = p["c"]["secs"][1]
        old = P._cstr(S1, struct.unpack_from("<I", S1, p["sh"])[0]).decode("latin1")
        tname[csv] = sh[3:len(sh) - len(old)]
    H = lambda csv, name: make_hash("SH_" + tname[csv] + name)  # noqa: E731
    h_anim, h_mot, h_ori = H("animobj_def", NAME), H("ph_motion_def", NAME), H("ph_motion_orient", NAME)
    h_mode = H("control-mode", "MS_PLAYER_CONTROL_MODE")
    names_assign = {"atk": "MS_PLAYER_RIDDING_ATTACK", "def": "MS_PLAYER_RIDDING_DEFAULT",
                    "hang": "MS_PLAYER_RIDDING_HANG"}
    h_assign = {k: H("control-assign", v) for k, v in names_assign.items()}
    tw = m.tw
    tw[h_anim] = rm[579][0x50 // 4][2]
    tw[h_mot] = tw[h_rm]
    tw[h_mode] = rt.named("control-assign", "PLAYER_RIDDING_DEFAULT")[0][3][2]
    for h in h_assign.values():
        tw[h] = rt.named("control-mode", "PLAYER_CONTROL_MODE")[83][0][2]

    # 1. The animations.
    pa = pv.payload(pv.entry("animobj_def", "PLAYER_COMMON"))
    anims = []
    for row in ANIM_ROWS:
        subs = [s for s in pa["subs"] if s["elem"] == row]
        check(len(subs) == 1, "animobj_def PLAYER_COMMON row %d: %d payload files" % (row, len(subs)))
        path = subs[0]["path"].rstrip(b"\0").decode()
        data = subs[0]["data"]
        import write_mod_assets as W
        ok, how = W.roundtrip(data, "anb")
        check(ok, "%s: the retail ANB writer does not rebuild it (%s)" % (path, how))
        anims.append((path, data))
        log("anim %s: %d bytes, rebuilt byte-exact by the retail ANB writer" % (path, len(data)))
    rpaths = {rec[0][1] for rec in rt.named("animobj_def", "PLAYER_COMMON")}
    for path, _ in anims:
        check(path.encode() not in rpaths, "%s is in retail PLAYER_COMMON: nothing to restore" % path)

    # 2. The motion rows: retail's twin of the preview template plus the words each preview row differs in.
    rt_template = m.motion(PV_TEMPLATE)
    se = {}
    motions = []
    for k, prow in enumerate(PV_ATTACK):
        rec = list(rm[rt_template])
        rec[0] = ("S", b"0")
        for j, (a, b) in enumerate(zip(pm[prow], pm[PV_TEMPLATE])):
            if a == b or 4 * j == 0:
                continue
            off = motion_slot(4 * j)
            if a[0] == "A":
                sheet = pv.sheet_name(a[1])
                if a[1] == h_pv_anim:
                    v = A(h_anim, tw[h_anim], ANIM_ROWS.index(a[3]))
                elif sheet.startswith(("se-frame-table", "eff-frame-table")):
                    csv, name = sheet.split(" ")
                    row, exact = m.frame_table(csv, name, a[3])
                    se[(prow, off)] = exact
                    v = A(a[1], m.type_word(a[1]), row)
                else:
                    raise Fail("preview %d +0x%x: a reference to %s has no mapping" % (prow, 4 * j, sheet))
            elif a[0] == "F" or a[0] == "v":
                v = a
            else:
                raise Fail("preview %d +0x%x: a %s word" % (prow, 4 * j, a[0]))
            rec[off // 4] = v
        # A word the template sets and the preview row leaves 0.
        motions.append(tuple(rec))
        log("motion %d (preview %d): retail %d with %d words changed" %
            (k, prow, rt_template, sum(x != y for x, y in zip(rec, rm[rt_template]))))
    m.note("motion template", PV_TEMPLATE, rt_template, "preview 541-543 = this row plus their differing words")

    # 3. Keys. Hit and miss: the keys retail's on-foot attack list (PLAYER_ATTACK) gives for the same script bit.
    def bit_keys(b, assign):
        out = {}
        for r in b.named("control-assign", assign):
            cd = b.recs_of(r[0][1])[r[0][3]] if r[0][0] == "A" else None
            if cd and cd[0x14 // 4][0] == "A" and b.sheet_name(cd[0x14 // 4][1]) == "script-ctrl-def DEFAULT":
                out[cd[0x14 // 4][3]] = r[2][3]
        return out
    pbk, rbk = bit_keys(pv, "PLAYER_ATTACK"), bit_keys(rt, "PLAYER_ATTACK")
    key = {}
    for bit_row, pkey in pbk.items():
        rrow = m.script_ctrl(bit_row)
        if rrow in rbk:
            key[pkey] = [rbk[rrow]]
            m.note("motion-orient-def DEFAULT", pkey, rbk[rrow], "the key PLAYER_ATTACK gives for script row %d" % rrow)
    # The swing: the keys PLAYER_DEFAULT gives into the on-foot attack mode (cell ControlMode_PLAYER_ATTACK), in order.
    p_atk = {v: k for k, v in pv.cells("control-mode", "PLAYER_CONTROL_MODE").items()}["ControlMode_PLAYER_ATTACK"]
    r_atk = {v: k for k, v in rt.cells("control-mode", "PLAYER_CONTROL_MODE").items()}["ControlMode_PLAYER_ATTACK"]
    # The first run of rows into it is the plain swing (the later ones are the swings out of other moves).
    def first_run(rows):
        out = rows[:1]
        for k, r in rows[1:]:
            if k != out[-1][0] + 1:
                break
            out.append((k, r))
        return out
    p_rows = first_run(m.assign_rows_to(pv, "PLAYER_DEFAULT", p_atk))
    r_rows = first_run(m.assign_rows_to(rt, "PLAYER_DEFAULT", r_atk))
    check(len(p_rows) == len(r_rows) == 2, "PLAYER_DEFAULT: %d preview / %d retail rows into the attack mode" %
          (len(p_rows), len(r_rows)))
    pk = {r[2][3] for _, r in p_rows}
    check(len(pk) == 1, "preview PLAYER_DEFAULT's attack rows give %d keys" % len(pk))
    swing_key = pk.pop()
    attack_rows = [(p[1][0], r[1]) for p, r in zip(p_rows, r_rows)]  # (preview control-def, retail row)
    key[swing_key] = [r[2][3] for _, r in attack_rows]
    m.note("motion-orient-def DEFAULT", swing_key, key[swing_key],
           "SUBSTITUTED: the keys retail PLAYER_DEFAULT rows %s give for the attack button (one key in preview)" %
           [k for k, _ in r_rows])

    # 4. Transitions.
    po = pv.named("ph_motion_orient", "PLAYER_NORMAL_ORIENT")
    h_pm = pv.entry("ph_motion_def", "PLAYER")["hash"]
    h_key = rt.entry("motion-orient-def", "DEFAULT")["hash"]
    h_else = rt.entry("else_orient_def", "PLAYER_ANOTHER")["hash"]

    def mot(prow):
        if prow in PV_ATTACK:
            return A(h_mot, tw[h_mot], PV_ATTACK.index(prow))
        return A(h_rm, tw[h_rm], m.motion(prow))
    orients = []
    for k, rec in enumerate(po):
        fr, to = ref_to(rec[0]), ref_to(rec[2])
        if not ({fr[1], to[1]} & set(PV_ATTACK)) or {fr[1], to[1]} & set(OUT_OF_SCOPE):
            continue
        check(fr[0] == to[0] == h_pm, "preview orient %d: not PLAYER motions" % k)
        kind = pv.sheet_name(rec[1][1])
        base = [mot(fr[1]), None, mot(to[1])] + list(rec[3:])
        if kind == "else_orient_def PLAYER_ANOTHER":
            base[1] = A(h_else, m.type_word(h_else), m.else_orient(rec[1][3]))
            orients.append(tuple(base))
        else:
            check(kind == "motion-orient-def DEFAULT" and rec[1][3] in key, "preview orient %d: key %s unmapped" %
                  (k, kind))
            for rk in key[rec[1][3]]:
                base[1] = A(h_key, m.type_word(h_key), rk)
                orients.append(tuple(base))
        check(rec[6] == ("v", 0), "preview orient %d: a shift callback parameter" % k)
    # The retail list must not already turn these motions on these keys.
    ro = rt.named("ph_motion_orient", "PLAYER_NORMAL_ORIENT")
    for o in orients:
        if o[0][1] == h_rm and o[1][1] == h_key:
            clash = [k for k, r in enumerate(ro) if r[0][3] == o[0][3] and r[1][1] == h_key and r[1][3] == o[1][3]]
            check(not clash, "retail orient rows %s already turn motion %d on key %d" % (clash, o[0][3], o[1][3]))
    log("orient: %d transitions (preview %d)" % (len(orients), sum(
        1 for r in po if {ref_to(r[0])[1], ref_to(r[2])[1]} & set(PV_ATTACK) and
        not {ref_to(r[0])[1], ref_to(r[2])[1]} & set(OUT_OF_SCOPE))))

    # 5. Control rows. The attack mode's rows: preview PLAYER_RIDDING_ATTACK, hit / miss on the mapped bits into
    # the new mode, every other row as the retail rows of the riding list that go to the same (named) mode.
    pmode = pv.named("control-assign", "PLAYER_RIDDING_ATTACK")
    pv_atk_mode = ref_to(pmode[0][3])[1]
    new_mode = A(h_mode, tw[h_mode], 2)
    rdef = rt.named("control-assign", "PLAYER_RIDDING_DEFAULT")
    atk = []
    for k, r in enumerate(pmode):
        tmode = ref_to(r[3])[1]
        if tmode == pv_atk_mode:
            check(r[1][0] == "A" and r[2][3] in key, "PLAYER_RIDDING_ATTACK %d: not a script-bit row" % k)
            check(m.same_chain(r[0], r[0]), "PLAYER_RIDDING_ATTACK %d: control-def %s row %d differs in retail" %
                  (k, pv.sheet_name(r[0][1]), r[0][3]))
            m.note("control-def " + pv.sheet_name(r[0][1]).split(" ")[1], r[0][3], r[0][3],
                   "the same chain to the end row (kinds through retail_control_kind)")
            atk.append((r[0], A(r[1][1], m.type_word(r[1][1]), m.script_ctrl(r[1][3])),
                        A(h_key, m.type_word(h_key), key[r[2][3]][0]), new_mode))
            continue
        # Another row (a fall, a death): the retail riding row with the same condition chain, with its own key and
        # mode (retail renumbered both, and gave the fall a mode of its own).
        same = [rr for rr in rdef if m.same_chain(r[0], rr[0])]
        check(len(same) == 1, "PLAYER_RIDDING_ATTACK %d: %d retail riding rows have its condition chain" %
              (k, len(same)))
        atk += same
        m.note("control-assign PLAYER_RIDDING_ATTACK", k, rdef.index(same[0]),
               "the retail PLAYER_RIDDING_DEFAULT row with the same condition chain (preview mode %s, retail %s)" %
               (pv.cells("control-mode", "PLAYER_CONTROL_MODE").get(tmode),
                rt.cells("control-mode", "PLAYER_CONTROL_MODE").get(same[0][3][3])))
    # The attack rows put into retail's riding lists, at preview's place (after the row preview has before them).
    lists = {}
    for tag, assign in (("def", "PLAYER_RIDDING_DEFAULT"), ("hang", "PLAYER_RIDDING_HANG")):
        prow = pv.named("control-assign", assign)
        rrow = list(rt.named("control-assign", assign))
        at = [k for k, r in enumerate(prow) if r[2][0] == "A" and r[2][3] == swing_key]
        check(at == list(range(at[0], at[0] + 2)), "%s: the preview attack rows are not two in a row" % assign)
        before = [r for r in prow[:at[0]]]
        # After the retail rows like the preview row before them: the first run of rows into the same (named) mode.
        last = before[-1]
        lm = m.control_mode(ref_to(last[3])[1])
        cand = [k for k, r in enumerate(rrow) if r[3][0] == "A" and r[3][3] == lm]
        check(cand, "%s: no retail row like preview row %d" % (assign, at[0] - 1))
        ins = cand[0] + 1
        while ins in cand:
            ins += 1
        # CHOICE: retail added rows reading the attack button HELD (kind 0x6b, kCharaPadAttackHeld: PLAYER_RIDDING_DEFAULT
        # 27-28, the sword raised high); held is set on the press frame too, and the last passing row of a walk sets
        # the request, so after them the press swings (the sword is still raised with the other button, rows 25-26).
        held = [k for k, r in enumerate(rrow) if chain_kinds(rt, r[0]) & {0x6B}]
        if held and held[-1] >= ins:
            m.note("control-assign " + assign, held, held[-1] + 1,
                   "CHOICE: the attack rows go after retail's rows on the attack button held (they take the press)")
            ins = held[-1] + 1
        cand = [ins - 1]
        rows = [(r[0], ("v", 0), A(h_key, m.type_word(h_key), r[2][3]), new_mode) for _, r in attack_rows]
        lists[tag] = rrow[:ins] + rows + rrow[ins:]
        m.note("control-assign " + assign, at, list(range(ins, ins + 2)),
               "the retail attack-button rows (control-defs %s), after retail row %d" %
               ([r[0][3] for _, r in attack_rows], cand[0]))
    # The control modes: retail's riding rows on our lists, and the attack mode (preview's row, retail strings).
    rcm = rt.named("control-mode", "PLAYER_CONTROL_MODE")
    rcells = {v: k for k, v in rt.cells("control-mode", "PLAYER_CONTROL_MODE").items()}
    modes = []
    for tag, cell in (("def", "ControlMode_PLAYER_RIDING"), ("hang", "ControlMode_PLAYER_RIDING_HANG")):
        r = list(rcm[rcells[cell]])
        r[0] = A(h_assign[tag], tw[h_assign[tag]], 0)
        modes.append(tuple(r))
    pcm = pv.named("control-mode", "PLAYER_CONTROL_MODE")[pv_atk_mode]
    modes.append((A(h_assign["atk"], tw[h_assign["atk"]], 0), pcm[1], ("S", b"MS riding attack")) + pcm[3:])
    check(pcm[1] == ("v", 0) and all(w[0] == "v" for w in pcm[3:]), "preview attack mode row has refs past +0")
    return dict(m=m, anims=anims, motions=motions, orients=orients, atk=atk, lists=lists, modes=modes,
                names_assign=names_assign, donors=donors, se=se)


# ----------------------------------------------------------------------------------------------- the group

def write_group(rt, c, out, log=print):
    from write_xff2_def import extract  # noqa: F401  (make_def checks each def with def_records)
    toc_type = {csv: rt.entry(csv, dn)["type"] for csv, dn in c["donors"].items()}
    entries = []

    def make(csv, name, recs, cells=None):
        size, refs, frefs = rt.slots[csv]
        donor = rt.xff(rt.entry(csv, c["donors"][csv]))
        x, h = P.make_def(donor, name, size, [tuple(r) for r in recs], refs, frefs, cells=cells)
        rel = "defs/%s/%s.xff2" % (csv, name)
        os.makedirs(os.path.join(out, os.path.dirname(rel)), exist_ok=True)
        with open(os.path.join(out, rel), "wb") as f:
            f.write(x)
        e = {"type": toc_type[csv], "name": name, "hash": "0x%08x" % h, "def": rel}
        log("def %s %s: %d records, %d bytes" % (csv, name, len(recs), len(x)))
        return e

    zero = lambda n: [("v", 0)] * n  # noqa: E731
    anim_recs = [(("S", p.encode()),) + tuple(zero(3)) for p, _ in c["anims"]]
    e = make("animobj_def", NAME, anim_recs)
    e["payload"] = {"name": NAME, "files": [{"path": p, "elem": k, "field": 0} for k, (p, _) in enumerate(c["anims"])]}
    for p, data in c["anims"]:
        fp = os.path.join(out, "files", p)
        os.makedirs(os.path.dirname(fp), exist_ok=True)
        with open(fp, "wb") as f:
            f.write(data)
    entries.append(e)
    entries.append(make("ph_motion_def", NAME, c["motions"]))
    entries.append(make("ph_motion_orient", NAME, c["orients"]))
    for tag in ("atk", "def", "hang"):
        recs = c["atk"] if tag == "atk" else c["lists"][tag]
        entries.append(make("control-assign", c["names_assign"][tag], recs))
    entries.append(make("control-mode", "MS_PLAYER_CONTROL_MODE", c["modes"],
                        cells=donor_cells(rt, "control-mode", c["donors"]["control-mode"],
                                          "ControlMode_MS_PLAYER_RIDING")))
    man = {"format": 1, "source": "PREVIEW NICO.DAT rows of the mounted sword swing, converted to retail rows by "
                                  "tools/extract_preview_mounted_sword.py; the preview disc's own data, never shipped",
           "entries": entries}
    with open(os.path.join(out, "group.json"), "w", encoding="utf-8") as f:
        json.dump(man, f, indent=1)
    with open(os.path.join(out, "mapping.txt"), "w", encoding="utf-8") as f:
        f.write("# preview row -> retail row, how each was matched (tools/extract_preview_mounted_sword.py)\n")
        for what, p, r, how in c["m"].log:
            f.write("%s\t%s\t%s\t%s\n" % (what, p, r, how))
    return man


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--preview", default=PREVIEW_NICO)
    ap.add_argument("--retail", default=None)
    ap.add_argument("--out", default=DEFAULT_OUT)
    a = ap.parse_args()
    import write_mod_assets as W
    retail = a.retail or W.DEFAULT_NICO
    for p in (a.preview, retail):
        if not os.path.exists(p):
            print("UNMEASURED: %s absent" % p)
            return 3
    try:
        pv = Build(a.preview, "preview", "preview")
        rt = Build(retail, "retail", "retail")
        c = convert(pv, rt)
        os.makedirs(a.out, exist_ok=True)
        write_group(rt, c, a.out)
        # The packer the game's loader mirrors must take the folder.
        import extract_mod_assets as E
        blob = E.pack(a.out)
        ents = P.parse_group_blob(blob)
        print("packed: %d entries, %d bytes" % (len(ents), len(blob)))
        for what, p, r, how in c["m"].log:
            print("  %-40s %-14s -> %-14s %s" % (what, p, r, how))
    except Fail as e:
        print("FAILED: %s" % e)
        return 2
    print("wrote %s" % a.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

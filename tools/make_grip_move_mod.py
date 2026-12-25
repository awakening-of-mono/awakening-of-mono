#!/usr/bin/env python3
"""Write the grip-move example mod's asset group from the player's own RETAIL disc.
A mod grip move on the path player.motions already takes:
its own motion, its own control-mode row, and a button that asks
for it while the player grips with the feet on the surface (ControlMode_PLAYER_GRIP2).

    python tools/make_grip_move_mod.py [--retail NICO.DAT] [--anim anim/<file>.anb] [--out GROUP_DIR]

Everything comes from retail rows, chosen by content, never by a guessed number:

  ph_motion_def    GM_PLAYER_GRIP_MOVE   0 the move: a copy of the retail GRIP2 motion that plays
                                         anim/player_A_grip_fail2.anb (a one-shot that ends back in the grip loop
                                         through an else_orient row to ControlMode_PLAYER_GRIP2); --anim makes it play
                                         another file of animobj_def PLAYER_COMMON
  ph_motion_orient GM_PLAYER_GRIP_MOVE   into the move from every motion the game's GRIP2 forward row leaves from
                                         (the motions that move on to the grip loop's forward move), on a key no
                                         retail row uses; out of it, the template's own retail rows (its return)
  control-assign   GM_PLAYER_GRIP2       retail PLAYER_GRIP2 with one row added after its attack-button rows:
                                         COMMON_CONTROL's lone "action button pressed" chain (kind 0x65) asks for
                                         that key, the mode staying GRIP2
  control-mode     GM_PLAYER_CONTROL_MODE 0 retail's GRIP2 row on that list (player.motions replace
                                         ControlMode_PLAYER_GRIP2 = 1)

The defs name retail sheets by hash; the group holds retail rows, so GROUP_DIR is gitignored and never shipped.
Exit 0 ok / 2 a check failed / 3 UNMEASURED (the disc absent).
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack_nico_group as P  # noqa: E402
import extract_preview_mounted_sword as X  # noqa: E402
from hash_symbols import make_hash  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_OUT = os.path.join(REPO, "mods_examples", "grip_move", "groups", "grip_move")
NAME = "GM_PLAYER_GRIP_MOVE"
LIST = "GM_PLAYER_GRIP2"
MODES = "GM_PLAYER_CONTROL_MODE"
CELL = "ControlMode_PLAYER_GRIP2"
TEMPLATE_FILE = b"anim/player_A_grip_fail2.anb"
ACTION_KIND = 0x65  # check_control_def.h: buttonFlags bit 3, the action button pressed
ATTACK_KIND = 0x6A  # buttonFlags bit 1, the attack button pressed
check = X.check
Fail = X.Fail


def convert(rt, anim=None, log=print):
    m = X.Mapper(rt, rt)
    for r in rt.rows:
        if r["csv"] in ("control-assign", "control-mode", "ph_motion_orient", "ph_motion_def"):
            for rec in rt.recs(r):
                for w in rec:
                    if w[0] == "A":
                        m.tw.setdefault(w[1], w[2])
    tw = m.tw
    pm = rt.named("ph_motion_def", "PLAYER")
    pa = rt.named("animobj_def", "PLAYER_COMMON")
    po = rt.named("ph_motion_orient", "PLAYER_NORMAL_ORIENT")
    eo = rt.named("else_orient_def", "PLAYER_ANOTHER")
    h_pm = rt.entry("ph_motion_def", "PLAYER")["hash"]
    h_pa = rt.entry("animobj_def", "PLAYER_COMMON")["hash"]
    h_key = rt.entry("motion-orient-def", "DEFAULT")["hash"]
    h_else = rt.entry("else_orient_def", "PLAYER_ANOTHER")["hash"]
    h_cm = rt.entry("control-mode", "PLAYER_CONTROL_MODE")["hash"]
    rc = {v: k for k, v in rt.cells("control-mode", "PLAYER_CONTROL_MODE").items()}
    check(CELL in rc, "no %s cell" % CELL)
    grip2 = rc[CELL]

    def plays(row):
        w = pm[row][0x50 // 4]
        return pa[w[3]][0][1] if w[0] == "A" and w[1] == h_pa else None

    def is_motion(w):
        return w[0] == "A" and w[1] == h_pm

    # 1. The template: the GRIP2 motion playing grip_fail2 whose else_orient row returns to GRIP2.
    def returns_to_grip2(row):
        for o in po:
            if is_motion(o[0]) and o[0][3] == row and o[1][0] == "A" and o[1][1] == h_else:
                e = eo[o[1][3]]
                if any(w[0] == "A" and w[1] == h_cm and w[3] == grip2 for w in e):
                    return o
        return None
    cands = [k for k in range(len(pm)) if plays(k) == TEMPLATE_FILE and returns_to_grip2(k)]
    check(len(cands) == 1, "%d retail motions play %s and return to GRIP2" % (len(cands), TEMPLATE_FILE.decode()))
    tmpl = cands[0]
    idle = returns_to_grip2(tmpl)[2][3]
    m.note("template", TEMPLATE_FILE.decode(), tmpl, "returns to %s in motion %d (%s)" %
           (CELL, idle, plays(idle).decode()))

    # 2. The key: a motion-orient-def DEFAULT row no retail orient or control row names.
    used = set()
    for r in rt.rows:
        if r["csv"] in ("ph_motion_orient", "control-assign"):
            for rec in rt.recs(r):
                for w in rec:
                    if w[0] == "A" and w[1] == h_key:
                        used.add(w[3])
    # The rows exported as MotOriKind_* cells are not keys: collisionSubtaskDispatch compares the row with each of
    # them and does that kind's work (a turn, a mode change) in place of a motion request.
    keys = rt.named("motion-orient-def", "DEFAULT")
    kinds = rt.cells("motion-orient-def", "DEFAULT")
    free = [k for k in range(len(keys)) if k not in used and k not in kinds and keys[k][0] == ("v", 0)]
    check(free, "every motion-orient-def DEFAULT row is in use")
    key = free[0]
    m.note("key", "-", key, "the first motion-orient-def DEFAULT row no retail orient or control row names, not a "
           "MotOriKind_* cell")

    # 3. The control row: COMMON_CONTROL's chain that is the action press alone.
    cc = rt.named("control-def", "COMMON_CONTROL")
    h_ccd = rt.entry("control-def", "COMMON_CONTROL")["hash"]
    chains = [i for i, r in enumerate(cc) if r[0] == ("v", ACTION_KIND) and (i == 0 or cc[i - 1][0] == ("v", 1)) and
              i + 1 < len(cc) and cc[i + 1][0] == ("v", 1) and r[10] == ("v", 1)]
    check(len(chains) == 1, "COMMON_CONTROL has %d lone action-press chains" % len(chains))
    check(h_ccd in tw, "no retail row names control-def COMMON_CONTROL")
    m.note("control-def COMMON_CONTROL", "-", chains[0], "kind 0x%x then the end row" % ACTION_KIND)
    lst = list(rt.named("control-assign", "PLAYER_GRIP2"))
    check(rt.named("control-mode", "PLAYER_CONTROL_MODE")[grip2][0][1] ==
          rt.entry("control-assign", "PLAYER_GRIP2")["hash"], "%s does not read control-assign PLAYER_GRIP2" % CELL)
    for r in lst:
        check(not (X.chain_kinds(rt, r[0]) & {ACTION_KIND}), "PLAYER_GRIP2 already reads the action button")
    attack = [k for k, r in enumerate(lst) if X.chain_kinds(rt, r[0]) & {ATTACK_KIND}]
    check(attack, "PLAYER_GRIP2 has no attack-button row")
    at = attack[-1] + 1
    row = (X.A(h_ccd, tw[h_ccd], chains[0]), ("v", 0), X.A(h_key, tw[h_key], key), X.A(h_cm, tw[h_cm], grip2))
    lst.insert(at, row)
    m.note("control-assign PLAYER_GRIP2", "-", at, "CHOICE: the move's row after the attack-button rows %s" % attack)

    # 4. The motion row.
    rec = list(pm[tmpl])
    rec[0] = ("S", b"0")
    if anim:
        hits = [k for k, r in enumerate(pa) if r[0][1] == anim.encode()]
        check(len(hits) == 1, "animobj_def PLAYER_COMMON has %d rows playing %s" % (len(hits), anim))
        rec[0x50 // 4] = X.A(h_pa, tw[h_pa], hits[0])
        m.note("animation", anim, hits[0], "--anim")
    h_mot = make_hash("SH_" + type_name(rt, "ph_motion_def") + NAME)
    tw[h_mot] = tw[h_pm]
    mine = X.A(h_mot, tw[h_mot], 0)

    # 5. Transitions: into the move from every motion the GRIP2 forward row leaves from; out, the template's rows.
    fwd = [r for r in lst if r[3][0] == "A" and r[3][3] == grip2 and r[2][0] == "A" and
           X.chain_kinds(rt, r[0]) & {0x40} and r[2][3] != key]
    # The first such row the grip loop itself has a transition for (the turn rows key a turn the loop has no row on).
    kmove = move = None
    for r in fwd:
        to_move = [o for o in po if is_motion(o[0]) and o[0][3] == idle and o[1][0] == "A" and o[1][1] == h_key and
                   o[1][3] == r[2][3] and is_motion(o[2])]
        if len(to_move) == 1:
            kmove, move = r[2][3], to_move[0][2][3]
            break
    check(kmove is not None, "the grip loop %d has no transition on a PLAYER_GRIP2 stick row's key" % idle)
    froms = [o for o in po if is_motion(o[0]) and o[1][0] == "A" and o[1][1] == h_key and o[1][3] == kmove and
             is_motion(o[2]) and o[2][3] == move]
    check(froms, "no motion leaves on key %d into motion %d" % (kmove, move))
    orients = []
    for o in froms:
        orients.append((o[0], X.A(h_key, tw[h_key], key), mine) + tuple(o[3:]))
    m.note("orient in", [o[0][3] for o in froms], len(froms),
           "the motions with a row on key %d (GRIP2 row: stick) into motion %d (%s); blend words of those rows" %
           (kmove, move, plays(move).decode()))
    out = [o for o in po if is_motion(o[0]) and o[0][3] == tmpl]
    check(any(o[1][0] == "A" and o[1][1] == h_else for o in out), "the template has no else_orient row")
    for o in out:
        orients.append((mine,) + tuple(o[1:]))
    m.note("orient out", tmpl, len(out), "the template's own retail rows, from the move")
    for o in orients:
        for w in o[:3]:
            check(w[0] == "A", "an orient row with a word that is not a reference")

    # 6. The control mode: retail's GRIP2 row on the list.
    h_assign = make_hash("SH_" + type_name(rt, "control-assign") + LIST)
    tw[h_assign] = rt.named("control-mode", "PLAYER_CONTROL_MODE")[grip2][0][2]
    mode = list(rt.named("control-mode", "PLAYER_CONTROL_MODE")[grip2])
    mode[0] = X.A(h_assign, tw[h_assign], 0)
    return dict(m=m, motions=[tuple(rec)], orients=orients, list=lst, modes=[tuple(mode)], key=key,
                template=tmpl, froms=[o[0][3] for o in froms])


def type_name(rt, csv):
    """The sheet type's SH prefix, as make_def names a def: the donor's SH symbol less the name its header points at."""
    import struct
    dn = X.choose_donor(rt, csv)
    p = P.def_parts(rt.xff(rt.entry(csv, dn)))
    sh = [g for g in p["c"]["globals"] if g[0].startswith("SH_")][0][0]
    S1 = p["c"]["secs"][1]
    old = P._cstr(S1, struct.unpack_from("<I", S1, p["sh"])[0]).decode("latin1")
    return sh[3:len(sh) - len(old)]


def write_group(rt, c, out, log=print):
    donors = {csv: X.choose_donor(rt, csv) for csv in ("ph_motion_def", "ph_motion_orient", "control-assign",
                                                       "control-mode")}
    entries = []

    def make(csv, name, recs, cells=None):
        size, refs, frefs = rt.slots[csv]
        donor = rt.xff(rt.entry(csv, donors[csv]))
        x, h = P.make_def(donor, name, size, [tuple(r) for r in recs], refs, frefs, cells=cells)
        rel = "defs/%s/%s.xff2" % (csv, name)
        os.makedirs(os.path.join(out, os.path.dirname(rel)), exist_ok=True)
        with open(os.path.join(out, rel), "wb") as f:
            f.write(x)
        log("def %s %s: %d records, %d bytes" % (csv, name, len(recs), len(x)))
        return {"type": rt.entry(csv, donors[csv])["type"], "name": name, "hash": "0x%08x" % h, "def": rel}

    entries.append(make("ph_motion_def", NAME, c["motions"]))
    entries.append(make("ph_motion_orient", NAME, c["orients"]))
    entries.append(make("control-assign", LIST, c["list"]))
    entries.append(make("control-mode", MODES, c["modes"],
                        cells=X.donor_cells(rt, "control-mode", donors["control-mode"], "ControlMode_GM_PLAYER_GRIP2")))
    man = {"format": 1, "source": "RETAIL NICO.DAT rows of the GRIP2 grip, written by tools/make_grip_move_mod.py "
                                  "from the player's own disc; never shipped", "entries": entries}
    with open(os.path.join(out, "group.json"), "w", encoding="utf-8") as f:
        json.dump(man, f, indent=1)
    with open(os.path.join(out, "mapping.txt"), "w", encoding="utf-8") as f:
        f.write("# what each row is and how it was chosen (tools/make_grip_move_mod.py)\n")
        for what, p, r, how in c["m"].log:
            f.write("%s\t%s\t%s\t%s\n" % (what, p, r, how))
    return man


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--retail", default=None)
    ap.add_argument("--anim", default=None, help="an animobj_def PLAYER_COMMON file the move plays instead")
    ap.add_argument("--out", default=DEFAULT_OUT)
    a = ap.parse_args()
    import write_mod_assets as W
    retail = a.retail or W.DEFAULT_NICO
    if not os.path.exists(retail):
        print("UNMEASURED: %s absent" % retail)
        return 3
    try:
        rt = X.Build(retail, "retail", "retail")
        c = convert(rt, a.anim)
        os.makedirs(a.out, exist_ok=True)
        write_group(rt, c, a.out)
        import extract_mod_assets as E
        blob = E.pack(a.out)
        print("packed: %d entries, %d bytes" % (len(P.parse_group_blob(blob)), len(blob)))
        for what, p, r, how in c["m"].log:
            print("  %-30s %-14s -> %-6s %s" % (what, p, r, how))
    except Fail as e:
        print("FAILED: %s" % e)
        return 2
    print("wrote %s" % a.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

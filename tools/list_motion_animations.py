#!/usr/bin/env python3
"""List the rows of a motion sheet with the animation each plays, grouped by a bit field of the row.

A ph_motion_def / motion-def row (MotionKind, 0xDC bytes) plays the animation its +0x50 word refers to: an
animobj_def row (its first word is the .anb path) or a blend_mot_def row, whose first word is the motion row it
blends from (followed here to that row's animation). The bit field is read from the row word at --word, so

    python tools/list_motion_animations.py                     PLAYER rows by expression type (+0x6C bits 10..14)
    python tools/list_motion_animations.py --sheet PLAYER --word 0x6C --shift 15 --width 3
    python tools/list_motion_animations.py --preview           also the preview row of the same animation, with its
                                                               EUC-JP debug name (retail strips the names)

Retail NICO.DAT from the main checkout's extracted/retail_pam1 (write_mod_assets.DEFAULT_NICO). Rows whose field
is --hide (default 1, the expression type of every motion that sets none) are counted, not listed.
Exit: 0 ok / 3 UNMEASURED (a NICO.DAT absent).
"""
import argparse
import collections
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))


def animation_of(b, word, depth=0):
    """The animation a row's +0x50 word reaches, as text."""
    if word[0] != "A":
        return "-" if word == ("v", 0) else repr(word)
    sheet = b.sheet_name(word[1])
    recs = b.recs_of(word[1])
    if recs is None or word[3] >= len(recs):
        return "%s[%d]?" % (sheet, word[3])
    rec = recs[word[3]]
    if sheet.startswith("animobj_def"):
        return rec[0][1].decode() if rec[0][0] == "S" else repr(rec[0])
    if sheet.startswith(("ph_motion_def", "motion-def")) and depth < 4:
        return "row %d: %s" % (word[3], animation_of(b, rec[0x50 // 4], depth + 1))
    if sheet.startswith("blend_mot_def") and depth < 4:
        return "blend of " + animation_of(b, rec[0], depth + 1)
    return "%s[%d]" % (sheet, word[3])


def rows(b, csv, sheet, word, shift, width):
    out = []
    for k, rec in enumerate(b.named(csv, sheet)):
        w = rec[word // 4]
        field = (w[1] >> shift) & ((1 << width) - 1) if w[0] == "v" else None
        name = rec[0][1].decode("euc_jp", "replace") if rec[0][0] == "S" else ""
        out.append((k, field, animation_of(b, rec[0x50 // 4]), name))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--csv", default="ph_motion_def")
    ap.add_argument("--sheet", default="PLAYER")
    ap.add_argument("--word", type=lambda s: int(s, 0), default=0x6C)
    ap.add_argument("--shift", type=int, default=10)
    ap.add_argument("--width", type=int, default=5)
    ap.add_argument("--hide", type=int, default=1)
    ap.add_argument("--preview", action="store_true")
    ap.add_argument("--nico", default=None)
    a = ap.parse_args()
    import extract_preview_mounted_sword as X
    import write_mod_assets as W
    path = a.nico or W.DEFAULT_NICO
    for p in (path,) + ((X.PREVIEW_NICO,) if a.preview else ()):
        if not os.path.exists(p):
            print("UNMEASURED: %s absent" % p)
            return 3
    rt = X.Build(path, "retail", "retail")
    table = rows(rt, a.csv, a.sheet, a.word, a.shift, a.width)
    pv_by_anim = collections.defaultdict(list)
    if a.preview:
        pv = X.Build(X.PREVIEW_NICO, "preview", "preview")
        for k, _, anim, name in rows(pv, a.csv, a.sheet, a.word, a.shift, a.width):
            pv_by_anim[anim.split(": ")[-1]].append("%d %s" % (k, name))
    groups = collections.defaultdict(list)
    for r in table:
        groups[r[1]].append(r)
    print("%s %s: %d rows, field = (word +0x%X >> %d) & 0x%X" % (a.csv, a.sheet, len(table), a.word, a.shift,
                                                                 (1 << a.width) - 1))
    for value in sorted(groups, key=lambda v: (v is None, v)):
        print("== %s: %d rows" % (value, len(groups[value])))
        if value == a.hide:
            continue
        for k, _, anim, _ in groups[value]:
            pv_rows = "; ".join(pv_by_anim.get(anim.split(": ")[-1], [])[:2])
            print("  %4d  %-72s %s" % (k, anim, ("| preview " + pv_rows) if pv_rows else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())

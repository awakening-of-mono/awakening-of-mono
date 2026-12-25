#!/usr/bin/env python3
"""Census of the collision attribute words the game uses: every colossus's collision files and every static
collision on the disc (the stage groups and the world's ground), split into the attribute's fields and named from
the game's own name tables.

    python tools/census_collision_attributes.py [--nico NICO.DAT] [--manager MANAGER_relocated.bin] [--json OUT]

Fields (debug_disp_center_collision_attribute_info.h, the game's attribute display): bit 0 BOSS, 1 SLIP, 2 GRIP,
3 DAMAGE, 4-9 PARTS, 10-14 MATERIAL, 15-20 CAMERA, 21-24 EVENT, 26-30 ACTION, 31-35 ETC, 36-41 CAM_PLACE,
42-45 CAM_OPT, 47-53 DP, 61 PATH; 54-55 the weak class and 56 the hard-mode bit (weak
files). Bits 25, 46, 57-60, 62 and 63 have no name in the display.
The names come from the retail MANAGER image's tables (collisionPartsNames ... collisionDpNames), found by their cell
names in src/link/cells/manager_s4_s6.inc. Exit: 0 ok / 2 failed / 3 UNMEASURED (no NICO.DAT or MANAGER image).
"""
import argparse
import collections
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)

FIELDS = (("BOSS", 0, 1), ("SLIP", 1, 1), ("GRIP", 2, 1), ("DAMAGE", 3, 1), ("PARTS", 4, 6), ("MATERIAL", 10, 5),
          ("CAMERA", 15, 6), ("EVENT", 21, 4), ("BIT25", 25, 1), ("ACTION", 26, 5), ("ETC", 31, 5),
          ("CAM_PLACE", 36, 6), ("CAM_OPT", 42, 4), ("BIT46", 46, 1), ("DP", 47, 7), ("WEAK", 54, 2), ("HARD", 56, 1),
          ("BITS57_60", 57, 4), ("PATH", 61, 1), ("BITS62_63", 62, 2))
TABLES = ("collisionPartsNames", "collisionMaterialNames", "collisionActionNames", "collisionCamPlaceNames",
          "collisionCamOptNames", "collisionEtcNames", "collisionDpNames")
NAMED = {"PARTS": "collisionPartsNames", "MATERIAL": "collisionMaterialNames", "ACTION": "collisionActionNames",
         "CAM_PLACE": "collisionCamPlaceNames", "CAM_OPT": "collisionCamOptNames", "ETC": "collisionEtcNames",
         "DP": "collisionDpNames"}
IMAGE_BASE = 0x40200000  # the MANAGER image's load address


def split(word):
    return {n: word >> b & ((1 << w) - 1) for n, b, w in FIELDS}


def name_tables(image):
    """{table: [names]} from the MANAGER image; each table runs to the next one's start."""
    inc = open(os.path.join(ROOT, "src", "link", "cells", "manager_s4_s6.inc"), encoding="utf-8").read()
    addr = {}
    for t in TABLES + ("collisionDpNames",):
        m = re.search(r"\b%s = (0x[0-9A-Fa-f]+)u" % t, inc)
        if not m:
            raise SystemExit("no cell %s in manager_s4_s6.inc" % t)
        addr[t] = int(m.group(1), 16)
    img = open(image, "rb").read()

    def cstr(a):
        o = a - IMAGE_BASE
        if not 0 <= o < len(img):
            return None
        e = img.index(b"\0", o)
        return img[o:e].decode("ascii", "replace")
    order = sorted(TABLES, key=lambda t: addr[t])
    out = {}
    for k, t in enumerate(order):
        end = addr[order[k + 1]] if k + 1 < len(order) else addr[t] + 4 * 128
        names = []
        for a in range(addr[t], end, 4):
            p = struct.unpack_from("<I", img, a - IMAGE_BASE)[0]
            s = cstr(p) if p else None
            if s is None or not s or not all(32 <= ord(ch) < 127 for ch in s):
                break
            names.append(s)
        out[t] = names
    return out


def surface_attrs(x):
    """{attribute word: surfaces} of a collision file, read from its group surfaces and dependent surfaces."""
    from write_mod_assets import Xff
    c = Xff(x)
    R = c.rodata
    h = c.entry
    _w00, gc, gt, ni, nd, ia, da = struct.unpack_from("<iiIiiII", R, h)
    ac, at = struct.unpack_from("<iI", R, h + 0x30)
    attrs = [struct.unpack_from("<Q", R, at + 16 * i)[0] for i in range(ac)]
    count = collections.Counter()
    for gi in range(gc):
        o = gt + 0x90 * gi
        short, = struct.unpack_from("<B", R, o + 9)
        ns, sp = struct.unpack_from("<iI", R, o + 0x10)
        for i in range(ns):
            a = struct.unpack_from("<H", R, sp + 0x14 * i)[0] if short else struct.unpack_from("<i", R, sp + 0x34 * i + 48)[0]
            count[attrs[a]] += 1
    for k in range(nd):
        a, = struct.unpack_from("<i", R, da + 0x40 * k + 60)
        count[attrs[a]] += 1
    return count


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--nico")
    ap.add_argument("--manager", default=os.path.join(os.path.expanduser("~"), "Documents", "isos", "retail",
                                                      "MANAGER_relocated.bin"))
    ap.add_argument("--json")
    a = ap.parse_args()
    import read_game_assets as G
    nico = a.nico or G.default_nico()
    if not os.path.exists(nico) or not os.path.exists(a.manager):
        print("UNMEASURED: need NICO.DAT (%s) and the MANAGER image (%s)" % (nico, a.manager))
        return 3
    names = name_tables(a.manager)
    disc = G.Disc(nico)
    cat = G.catalog(disc)
    words = collections.defaultdict(lambda: dict(surfaces=0, users=collections.Counter()))
    files = 0
    seen = set()
    for it in cat["colossus"]:
        fs = disc.files(it["group"])
        for p in sorted(fs):
            if p.startswith("col/%s_" % it["model"]) and p.endswith(".clb"):
                role = os.path.basename(p)[len(it["model"]) + 1:-4]
                for w, n in surface_attrs(fs[p]).items():
                    words[w]["surfaces"] += n
                    words[w]["users"]["%s %s" % (it["name"], role)] += n
                files += 1
                seen.add((it["group"], p))
    static = collections.Counter()
    for it in cat["area"]:
        for g, p in it["parts"]:
            if not p.endswith(".clb") or (g, p) in seen:
                continue
            seen.add((g, p))
            try:
                cnt = surface_attrs(disc.files(g)[p])
            except (KeyError, struct.error, ValueError, IndexError):
                continue
            files += 1
            label = "world ground" if p.startswith("col_div16/") else "stage %d" % g
            for w, n in cnt.items():
                words[w]["surfaces"] += n
                words[w]["users"][label] += n
                static[w] += n
    rows = []
    for w, d in sorted(words.items(), key=lambda kv: -kv[1]["surfaces"]):
        f = split(w)
        named = {k: (names[NAMED[k]][f[k]] if f[k] < len(names[NAMED[k]]) else "?%d" % f[k]) for k in NAMED}
        rows.append(dict(word="0x%016x" % w, surfaces=d["surfaces"], fields=f, names=named,
                         users=d["users"].most_common()))
    print("%d files, %d distinct attribute words, %d surfaces" % (files, len(rows), sum(r["surfaces"] for r in rows)))
    if a.json:
        with open(a.json, "w", encoding="utf-8") as fo:
            json.dump(dict(names=names, rows=rows, fields=FIELDS), fo, indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""List the sheet type registry of a NICO.DAT (the boot data), and map retail type ids to preview.

The boot data is header words 0-1 (sector, size): two leading `[u32 size][xff2]` modules (CsvRoot),
then `u32 n` and n x `[u32 nameLen][u32 xffSize][csv name][xff2 descriptor]`. Entry i is sheet
type id i+1 (texlist_def = 1; preview player_hydeobjlist = 249 == its root-segment sheetId 0xf9).
Each descriptor exports one `_<TypeName>`, whose makeHashValue is the SH word 2 of every def of
that type. Descriptor words: [0] -> csv name, [3] struct size, [4] nRef, [5] -> u32 ref offsets.

    python tools/list_nico_sheet_types.py [--preview | --retail]      table of one build
    python tools/list_nico_sheet_types.py --map                        retail id -> preview id
    python tools/list_nico_sheet_types.py --self-test
Retail types map to preview by csv name (unique in both; `_MotionOrient` is exported twice).
Exit: 0 ok / 2 failed check / 3 UNMEASURED (NICO.DAT absent).
"""
import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from list_nico_group_entries import PREVIEW, RETAIL_ISO, RETAIL_BASE_SECTOR, SECTOR  # noqa: E402
from dump_nico_module import parse as parse_xff  # noqa: E402


def read_boot(path, base):
    with open(path, "rb") as f:
        f.seek(base)
        sec, size = struct.unpack("<2I", f.read(8))
        f.seek(base + sec * SECTOR)
        return f.read(size)


def descriptor_fields(x):
    """(struct size, [ref offsets]) of one type descriptor xff2."""
    h, sec, syms, blk = parse_xff(x)
    s1 = [s for s in sec if s["idx"] == 1][0]
    d = x[s1["file_off"]:s1["file_off"] + s1["size"]]
    exp = [s for s in syms if s["name"].startswith("_") and s["sect"] == 1][0]
    w = struct.unpack_from("<6I", d, exp["addr"])
    relo = {r[0]: r[3] for b in blk if b["sect"] == 1 for r in b["rows"]}
    p = relo.get(exp["addr"] + 20)
    refs = list(struct.unpack_from("<%dI" % w[4], d, p)) if (w[4] and p is not None) else []
    return w[3], refs


def load_registry(path, base=0):
    """{type_id: dict(csv, export, size, refs)} from a NICO.DAT boot data."""
    d = read_boot(path, base)
    o = 0
    while d[o + 4:o + 8] == b"xff2":
        o += 4 + struct.unpack_from("<I", d, o)[0]
    n = struct.unpack_from("<I", d, o)[0]
    o += 4
    reg = {}
    for i in range(n):
        nl, xs = struct.unpack_from("<2I", d, o)
        csv = d[o + 8:o + 8 + nl].split(b"\0")[0].decode()
        x = d[o + 8 + nl:o + 8 + nl + xs]
        _, _, syms, _ = parse_xff(x)
        exp = [s["name"] for s in syms if s["name"].startswith("_") and s["sect"] != 0]
        size, refs = descriptor_fields(x)
        reg[i + 1] = dict(csv=csv, export=exp[0] if exp else None, size=size, refs=refs)
        o += 8 + nl + xs
    if o != len(d):
        raise ValueError("boot data parse ended at 0x%x of 0x%x" % (o, len(d)))
    return reg


def retail_registry():
    return load_registry(RETAIL_ISO, RETAIL_BASE_SECTOR * SECTOR)


def preview_registry():
    return load_registry(PREVIEW, 0)


def type_map(rt, pv):
    """retail id -> preview id (None when the type does not exist in preview)."""
    by = {v["csv"]: k for k, v in pv.items()}
    return {k: by.get(v["csv"]) for k, v in rt.items()}


def self_test():
    for p in (PREVIEW, RETAIL_ISO):
        if not os.path.exists(p):
            print("SELFTEST_VERDICT: UNMEASURED (%s absent -- NOT a pass)" % p)
            return 3
    pv, rt = preview_registry(), retail_registry()
    m = type_map(rt, pv)
    fails = []
    exp = [(pv, 1, "_TexListDef"), (pv, 249, "_PlayerHydeObjList"), (rt, 256, "_PlayerHydeObjList"),
           (pv, 89, "_StageData"), (rt, 91, "_StageData")]
    for reg, t, e in exp:
        if reg.get(t, {}).get("export") != e:
            fails.append("type %d export %r, expected %r" % (t, reg.get(t, {}).get("export"), e))
    if len(pv) != 250 or len(rt) != 257:
        fails.append("registry sizes %d/%d, expected 250/257" % (len(pv), len(rt)))
    if len(set(v["csv"] for v in pv.values())) != len(pv):
        fails.append("preview csv names not unique")
    for a, b in ((1, 1), (2, 2), (83, 81), (256, 249), (231, 225), (91, 89)):
        if m.get(a) != b:
            fails.append("map %d -> %r, expected %d" % (a, m.get(a), b))
    if pv[115]["size"] != 0x38 or rt[117]["size"] != 0x40 or rt[117]["refs"] != [12, 16]:
        fails.append("dispobj_def size/refs %r %r" % (pv[115], rt[117]))
    for f in fails:
        print("  FAIL: " + f)
    print("SELFTEST_VERDICT: %s" % ("FAIL" if fails else "PASS"))
    return 2 if fails else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--retail", action="store_true")
    ap.add_argument("--map", action="store_true")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    if a.self_test:
        return self_test()
    path = RETAIL_ISO if (a.retail or a.map) else PREVIEW
    if not os.path.exists(path) or (a.map and not os.path.exists(PREVIEW)):
        print("UNMEASURED: NICO.DAT source absent")
        return 3
    if a.map:
        rt, pv = retail_registry(), preview_registry()
        for k, v in sorted(type_map(rt, pv).items()):
            print("%3d -> %-4s %-40s size %d -> %s" % (k, v, rt[k]["csv"], rt[k]["size"],
                                                     pv[v]["size"] if v else "-"))
        return 0
    reg = retail_registry() if a.retail else preview_registry()
    for k, v in sorted(reg.items()):
        print("%3d %-40s %-40s size %4d refs %s" % (k, v["csv"], v["export"], v["size"], v["refs"]))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except SystemExit:
        raise
    except BaseException as e:  # noqa: BLE001
        import traceback
        traceback.print_exc()
        print("UNMEASURED: crashed (%s)" % e)
        sys.exit(3)

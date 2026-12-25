#!/usr/bin/env python3
"""Generate the table of real (area, id) white-tail lizard points from retail NICO.DAT.

Small animals are points in each area's path file (`path/*_small.path` and the named ones), magic
"qath", which NICO.DAT carries in the stage group's resource section. The file header holds the area
at +0x1C and the layout-point table's offset at +0x28; the table is u32 count, a 0x10-byte header,
then 0x30-byte points: +0x14 s16 type (a row of SH_SmallAnimalTypeDEFAULT, 0x34 bytes), +0x16 s16 max
live, +0x18 s16 flag count, +0x1A s16 first flag id. A point is flag-tracked when its type row has a
non-zero word at +0x0C, the test searchObjectsInRangeVU0 and getSmallAnimalSaveTypePos make; those
points own the ids first..first+count-1 below 64, each one gex bit (area * 64 + id).

Reads the disc data only, so the result covers every area, resident or not. Stdout is a report; with
--out the table is written as a C++ include (temp file + os.replace).

    python tools/gen_lizard_point_table.py [--nico F | --iso ISO --base-sector N] [--out F.inc]
Exit: 0 ok / 2 failed check / 3 UNMEASURED (input absent).
"""
import argparse
import collections
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import local_paths  # noqa: E402
from build_nico_manifest import parse_header_bytes  # noqa: E402
from dump_nico_module import parse  # noqa: E402

SECTOR = 2048
RETAIL_ISO = local_paths.retail_iso()
RETAIL_BASE_SECTOR = 2762
MAGIC = b"qath"
TYPE_ROW = 0x34
POINT = 0x30


def u32(d, o):
    return struct.unpack_from("<I", d, o)[0]


def s16(d, o):
    return struct.unpack_from("<h", d, o)[0]


def read_type_rows(f, base):
    """The rows of SH_SmallAnimalTypeDEFAULT, from the root-segment module that defines it."""
    f.seek(base)
    hdr = f.read(0x10)
    sector, size = u32(hdr, 8), u32(hdr, 0xC)
    f.seek(base + sector * SECTOR)
    d = f.read(size)
    n = u32(d, 0)
    off = 4 + 16 * n
    for i in range(n):
        skip = u32(d, 4 + 16 * i + 8)
        nl, bs = struct.unpack_from("<2I", d, off)
        blob = d[off + 8 + nl : off + 8 + nl + bs]
        off += skip
        if b"_SmallAnimalTypeDEFAULT" not in blob:
            continue
        _, sections, syms, _ = parse(blob)
        for s in syms:
            if s["name"] == "_SmallAnimalTypeDEFAULT":
                sect = [x for x in sections if x["idx"] == s["sect"]][0]
                count = s["size"] // TYPE_ROW
                start = sect["file_off"] + s["addr"]
                return [blob[start + k * TYPE_ROW : start + (k + 1) * TYPE_ROW] for k in range(count)]
    raise ValueError("SH_SmallAnimalTypeDEFAULT not found in the root segment")


def scan_paths(f, base, groups):
    """(area, tuple of raw point bytes) of each distinct path file, with the groups that carry it."""
    out = {}
    for g, (sector, size) in enumerate(groups):
        if size == 0:
            continue
        f.seek(base + sector * SECTOR)
        blob = f.read(size)
        i = 0
        while True:
            i = blob.find(MAGIC, i)
            if i < 0:
                break
            at = i
            i += 4
            if at + 0x40 > len(blob):
                continue
            area = u32(blob, at + 0x1C)
            layout = u32(blob, at + 0x28)
            if layout == 0:
                continue
            if area >= 100:
                print("  skipped: group %d +0x%x area %d" % (g, at, area))
                continue
            head = at + layout
            if head + 0x10 > len(blob):
                continue
            count = u32(blob, head)
            if count == 0 or count > 4096 or head + 0x10 + count * POINT > len(blob):
                continue
            points = tuple(blob[head + 0x10 + k * POINT : head + 0x10 + (k + 1) * POINT] for k in range(count))
            out.setdefault((area, points), []).append(g)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--nico")
    ap.add_argument("--iso", default=RETAIL_ISO)
    ap.add_argument("--base-sector", type=int, default=RETAIL_BASE_SECTOR)
    ap.add_argument("--out")
    a = ap.parse_args()

    path, base = (a.nico, 0) if a.nico else (a.iso, a.base_sector * SECTOR)
    if not os.path.isfile(path):
        print("UNMEASURED: %s not found (--iso ISO, or --nico NICO.DAT)" % path)
        return 3

    with open(path, "rb") as f:
        f.seek(base)
        groups = parse_header_bytes(f.read(0x80000))["group_offsets"]
        rows = read_type_rows(f, base)
        print("SmallAnimalType rows: %d" % len(rows))
        tracked = [i for i, r in enumerate(rows) if u32(r, 0xC) != 0]
        print("flag-tracked types (+0x0C != 0):", tracked)
        files = scan_paths(f, base, groups)

    print("distinct path files with layout points: %d" % len(files))
    per_area = collections.defaultdict(set)
    sources = collections.defaultdict(set)
    types_seen = collections.Counter()
    for (area, points), grs in files.items():
        for p in points:
            t = s16(p, 0x14)
            if t < 0 or t >= len(rows) or u32(rows[t], 0xC) == 0:
                continue
            n, first = s16(p, 0x18), s16(p, 0x1A)
            types_seen[t] += 1
            for s in range(n):
                fid = first + s
                if 0 <= fid < 64:
                    per_area[area].add(fid)
                    sources[(area, fid)].update(grs)

    pairs = sorted((area, fid) for area, ids in per_area.items() for fid in ids)
    print("tracked points by type:", dict(sorted(types_seen.items())))
    print("areas with tracked points: %d" % len(per_area))
    print("(area, id) pairs: %d" % len(pairs))
    for area in sorted(per_area):
        print("  area %3d: %s" % (area, sorted(per_area[area])))
    if not pairs:
        print("FAIL: no pairs found")
        return 2

    if a.out:
        lines = [
            "// Generated by tools/gen_lizard_point_table.py from retail NICO.DAT: do not edit.",
            "// Every (area, id) a flag-tracked small-animal point owns.",
        ]
        lines += ["    {%d, %d}," % p for p in pairs]
        tmp = a.out + ".tmp"
        with open(tmp, "w", newline="\n") as o:
            o.write("\n".join(lines) + "\n")
        os.replace(tmp, a.out)
        print("wrote %s" % a.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

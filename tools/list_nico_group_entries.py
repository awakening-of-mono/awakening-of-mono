#!/usr/bin/env python3
"""List the TOC entries of NICO.DAT stage groups, or find an entry by its TOC name_hash.

Works on a loose NICO.DAT or on one embedded in an ISO (--base-sector). The full retail
NICO.DAT is inside the EU retail ISO at sector 2762 (`isos/retail/NICO.DAT` is a truncated
1 GiB copy).

Group blob: u32 count; count x {u32 type_flags, u32 name_hash, u32 entry_size, u32 field3};
then per entry [u32 nameLen (incl. NUL)][u32 xffSize][name][xff2]. entry_size == 8 + nameLen +
xffSize. name_hash == make_hash("SH_" + TypeDefName + name), the entry's own SH_* symbol.

    python tools/list_nico_group_entries.py --group 38 [--nico F | --iso ISO --base-sector N]
    python tools/list_nico_group_entries.py --hash 0x5fe51245 [...]   (scans every group)
Exit: 0 ok / 1 hash not found / 3 UNMEASURED (input absent).
"""
import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import local_paths  # noqa: E402
from build_nico_manifest import parse_header_bytes  # noqa: E402

SECTOR = 2048
PREVIEW = local_paths.preview_nico()
RETAIL_ISO = local_paths.retail_iso()
RETAIL_BASE_SECTOR = 2762


def stage_groups(f, base):
    f.seek(base)
    hd = f.read(0x80000)
    return parse_header_bytes(hd)["group_offsets"]


def read_toc(f, base, sector):
    f.seek(base + sector * SECTOR)
    n = struct.unpack("<I", f.read(4))[0]
    if n > 10000:
        return []
    toc = [struct.unpack("<4I", f.read(16)) for _ in range(n)]
    out = []
    for t in toc:
        nl, xs = struct.unpack("<2I", f.read(8))
        name = f.read(nl).rstrip(b"\0").decode("latin1")
        f.seek(xs, 1)
        out.append((t, name))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--nico")
    ap.add_argument("--iso")
    ap.add_argument("--base-sector", type=int, default=0)
    ap.add_argument("--retail", action="store_true", help="shorthand for the EU ISO at sector 2762")
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--group", type=int)
    g.add_argument("--hash", type=lambda s: int(s, 0))
    a = ap.parse_args()
    if a.retail:
        path, base = RETAIL_ISO, RETAIL_BASE_SECTOR * SECTOR
    else:
        path, base = (a.iso or a.nico or PREVIEW), a.base_sector * SECTOR
    if not os.path.exists(path):
        print("UNMEASURED: not found: %s" % path)
        return 3
    with open(path, "rb") as f:
        groups = stage_groups(f, base)
        targets = [a.group] if a.group is not None else range(len(groups))
        found = False
        for gi in targets:
            for i, ((typ, h, size, f3), name) in enumerate(read_toc(f, base, groups[gi][0])):
                if a.hash is None or h == a.hash:
                    print("group %d entry %d type %d hash 0x%08x size %d field3 0x%x %s"
                          % (gi, i, typ, h, size, f3, name))
                    found = True
    return 0 if found else 1


if __name__ == "__main__":
    sys.exit(main())

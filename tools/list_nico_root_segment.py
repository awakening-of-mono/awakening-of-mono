#!/usr/bin/env python3
"""List the NICO.DAT ROOT SEGMENT: the modules sheetFsLoadRootSegment streams at boot.

The root segment is header category[1] (u32 sector @0x08, u32 size @0x0C of the 0x22000 header;
preview: sector 0xBC = file 0x5E000, size 0xC1661). Its stream is the processSegmentBlob
(MANAGER 0x402D54C8) format:

    u32 modCount; {u32 sheetId, u32 dataId, u32 blobSkip, u32 payloadSize}[modCount];
    per module: u32 nameLen, u32 blobSize, char name[nameLen], xff2 blob[blobSize]
                (blobSkip == 8 + nameLen + blobSize, asserted);
    then the PASS-3 payloads, sum(payloadSize) bytes, ending exactly at the category size.

Both invariants are ASSERTED, so a wrong parse fails instead of printing plausible junk.
For each module it prints the exported (sect != 0, named, global) and imported (sect 0) symbols.

    python tools/list_nico_root_segment.py [NICO.DAT] [--json out.json]
Exit: 0 parsed / 2 invariant failed / 3 UNMEASURED (NICO.DAT absent).
"""
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dump_nico_module import DEFAULT_NICO, parse  # noqa: E402

SECTOR = 2048


def u32(d, o):
    return struct.unpack_from("<I", d, o)[0]


def read_root_segment(path):
    with open(path, "rb") as f:
        hdr = f.read(0x10)
        sector, size = u32(hdr, 8), u32(hdr, 0xC)
        base = sector * SECTOR
        f.seek(base)
        d = f.read(size)
    if len(d) != size:
        raise ValueError("short read of category[1]")
    n = u32(d, 0)
    off = 4 + 16 * n
    mods = []
    for i in range(n):
        sid, did, skip, pay = struct.unpack_from("<4I", d, 4 + 16 * i)
        nl, bs = struct.unpack_from("<2I", d, off)
        if skip != 8 + nl + bs:
            raise ValueError("module %d: blobSkip 0x%x != 8+0x%x+0x%x" % (i, skip, nl, bs))
        name = d[off + 8:off + 8 + nl].split(b"\0")[0].decode("ascii", "replace")
        blob = d[off + 8 + nl:off + 8 + nl + bs]
        if blob[:4] != b"xff2":
            raise ValueError("module %d: no xff2 magic" % i)
        _, _, syms, _ = parse(blob)
        exports = [s["name"] for s in syms if s["sect"] != 0 and s["name"] and (s["info"] >> 4) == 1]
        imports = [s["name"] for s in syms if s["sect"] == 0 and s["name"]]
        mods.append(dict(index=i, sheetId=sid, dataId=did, name=name, fileOff=base + off + 8 + nl,
                         xffSize=bs, payload=pay, exports=exports, imports=imports))
        off += skip
    total = off + sum(m["payload"] for m in mods)
    if total != size:
        raise ValueError("stream ends at 0x%x, category size 0x%x" % (total, size))
    return dict(sector=sector, size=size, base=base, modules=mods)


def main():
    argv = sys.argv[1:]
    out = None
    if "--json" in argv:
        k = argv.index("--json")
        out = argv[k + 1]
        del argv[k:k + 2]
    path = argv[0] if argv else DEFAULT_NICO
    if not os.path.isfile(path):
        print("UNMEASURED: %s not found" % path)
        return 3
    try:
        seg = read_root_segment(path)
    except ValueError as e:
        print("FAIL: %s" % e)
        return 2
    print("root segment: sector 0x%x file 0x%x size 0x%x, %d modules"
          % (seg["sector"], seg["base"], seg["size"], len(seg["modules"])))
    for m in seg["modules"]:
        print("%2d sheetId=0x%02x dataId=0x%08x %s @0x%x size=0x%x payload=0x%x exports=%d imports=%d"
              % (m["index"], m["sheetId"], m["dataId"], m["name"], m["fileOff"], m["xffSize"],
                 m["payload"], len(m["exports"]), len(m["imports"])))
        for e in m["exports"]:
            print("      + " + e)
        for i in m["imports"]:
            print("      - " + i)
    if out:
        with open(out + ".tmp", "w") as f:
            json.dump(seg, f, indent=1)
        os.replace(out + ".tmp", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

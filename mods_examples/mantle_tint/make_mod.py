#!/usr/bin/env python3
"""Build mantle_tint's game files from the player's own NICO.DAT (nothing here ships game data).

    python mods_examples/mantle_tint/make_mod.py [--nico NICO.DAT] [--tint R,G,B] [--wear R,G,B] [OUT_DIR]

1. `tools/extract_mod_assets.py replace --group 102 OUT_DIR --name mantle`: Wander's cloak group (9 entries, 36 KB)
   into OUT_DIR/groups/mantle, mapped to group 102 in OUT_DIR/mod.json "replace_groups".
2. The cloak texture's 16 palette colours (nto/wanda_mantle_LV0_mip.nto) turned to shades of --tint
   (default 1.0,0.25,0.2: red), through tools/write_mod_assets.py's NTO form, alpha kept.
3. OUT_DIR/textures/<key>.png: one solid --wear colour (default 0.2,0.4,1.0) in place of Wander's tunic texture
   (group 100's nto/wanda_wear_LV0_mip.nto), named by its PCSX2 key (tools/hash_pcsx2_texture.py).
4. OUT_DIR/build.json: what was made, and the palette bytes before and after (the headless check's probe).
OUT_DIR defaults to this folder. Needs the `xxhash` and `numpy` modules.
"""
import argparse
import json
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
import extract_mod_assets as E  # noqa: E402
import hash_pcsx2_texture as H  # noqa: E402
import write_mod_assets as W  # noqa: E402
from pack_nico_group import parse_group_blob, parse_payload  # noqa: E402

CLOAK = "nto/wanda_mantle_LV0_mip.nto"
TUNIC = "nto/wanda_wear_LV0_mip.nto"


def colour(s):
    v = [float(x) for x in s.split(",")]
    if len(v) != 3 or not all(0.0 <= x <= 1.0 for x in v):
        raise argparse.ArgumentTypeError("R,G,B from 0 to 1")
    return v


def group_file(nico, group, path):
    for e in parse_group_blob(E.read_group(nico, group)):
        if e["payload"]:
            for s in parse_payload(e["payload"])["subs"]:
                if s["path"].rstrip(b"\0").decode("latin1") == path:
                    return s["data"]
    raise SystemExit("no %s in group %d" % (path, group))


def tinted(nto, tint):
    """The NTO with each palette entry's brightness carried by `tint`; returns (file, old palette, new palette)."""
    p = W.parse_nto(nto)
    blk = next(b for b in p["blocks"] if b["kind"] == "clut")
    raw = bytearray.fromhex(blk["data"])
    old = bytes(raw[:64])
    for i in range(0, 64, 4):
        r, g, b = raw[i:i + 3]
        lum = 0.299 * r + 0.587 * g + 0.114 * b
        raw[i:i + 3] = bytes(min(255, int(round(lum * t))) for t in tint)
    blk["data"] = raw.hex()
    return W.compose_nto(p), old, bytes(raw[:64])


def key_name(nto):
    t = H.parse_nto(nto)
    tex = next(h for v, h, _w, _h in H.texture_hashes(t) if v == "base")
    clut = H.clut_hashes(t)["clut"]
    bits = t["psm"] | (t["tw"] << 6) | (t["th"] << 10)
    return ("%x-%x-%08x" % (tex, clut, bits)) if clut else ("%x-%08x" % (tex, bits)), 1 << t["tw"], 1 << t["th"]


def solid_png(path, w, h, rgb):
    px = bytes(int(round(c * 255)) for c in rgb) + b"\xff"
    rows = b"".join(b"\0" + px * w for _ in range(h))

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", w, h, 8, 6, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", nargs="?", default=HERE)
    ap.add_argument("--nico", default=W.DEFAULT_NICO)
    ap.add_argument("--tint", type=colour, default=[1.0, 0.25, 0.2])
    ap.add_argument("--wear", type=colour, default=[0.2, 0.4, 1.0])
    a = ap.parse_args()
    if not os.path.exists(a.nico):
        print("UNMEASURED: no %s" % a.nico)
        return 3
    n, size, total = E.replace(a.nico, 102, a.out, "mantle", True, E.type_names(a.nico))
    gdir = os.path.join(a.out, "groups", "mantle")
    cloak = os.path.join(gdir, "files", *CLOAK.split("/"))
    with open(cloak, "rb") as f:
        new, old_pal, new_pal = tinted(f.read(), a.tint)
    with open(cloak, "wb") as f:
        f.write(new)
    changed, added, removed = E.diff(a.nico, 102, gdir)
    if changed != [CLOAK] or added or removed:
        raise SystemExit("unexpected difference from group 102: %s %s %s" % (changed, added, removed))
    key, w, h = key_name(group_file(a.nico, 100, TUNIC))
    tdir = os.path.join(a.out, "textures")
    os.makedirs(tdir, exist_ok=True)
    for old in os.listdir(tdir):
        if old.endswith(".png"):
            os.remove(os.path.join(tdir, old))
    solid_png(os.path.join(tdir, key + ".png"), w, h, a.wear)
    info = dict(group=102, entries=n, group_bytes=total, edited=CLOAK, palette_disc=old_pal.hex(),
                palette_mod=new_pal.hex(), texture=TUNIC, texture_key=key, texture_size=[w, h])
    with open(os.path.join(a.out, "build.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(info, indent=2) + "\n")
    print("%s: group 102 (%d entries, %d bytes) with %s re-coloured; textures/%s.png (%dx%d)" % (
        a.out, n, total, CLOAK, key, w, h))
    return 0


if __name__ == "__main__":
    sys.exit(main())

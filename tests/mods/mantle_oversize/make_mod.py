#!/usr/bin/env python3
"""Build the oversized-replacement test mod from the player's own NICO.DAT (nothing here ships game data).

    python tests/mods/mantle_oversize/make_mod.py [--nico NICO.DAT] [--pad BYTES] [OUT_DIR]

`tools/extract_mod_assets.py replace --group 102` into OUT_DIR/groups/mantle (Wander's cloak group, 36 KB), then
its payload files grown by --pad zero bytes in all, shared out evenly (default 48 MB: 12 MB a file, under the
packer's 16 MB a file, and more than the console's 32 MB of memory together, so the group can never fit). The game
refuses it when group 102 loads and reads the disc's group instead (src/kernel/io/mod_group_fit_backend.h); a small
--pad fits and loads. OUT_DIR defaults to this folder, whose mod.json is kept.
"""
import argparse
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "tools"))
import extract_mod_assets as E  # noqa: E402
import write_mod_assets as W  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", nargs="?", default=HERE)
    ap.add_argument("--nico", default=W.DEFAULT_NICO)
    ap.add_argument("--pad", type=int, default=48 * 1024 * 1024)
    a = ap.parse_args()
    if not os.path.exists(a.nico):
        print("UNMEASURED: no %s" % a.nico)
        return 3
    os.makedirs(a.out, exist_ok=True)
    mj = os.path.join(a.out, "mod.json")
    if not os.path.exists(mj):
        shutil.copyfile(os.path.join(HERE, "mod.json"), mj)
    E.replace(a.nico, 102, a.out, "mantle", True, E.type_names(a.nico))
    root = os.path.join(a.out, "groups", "mantle", "files")
    files = sorted(os.path.join(d, f) for d, _s, fs in os.walk(root) for f in fs)
    each = a.pad // len(files)
    for path in files:
        with open(path, "ab") as f:
            f.write(bytes(each))
    print("%s: group 102 with its %d payload files grown by %d bytes each (%d in all)" % (
        a.out, len(files), each, each * len(files)))
    return 0


if __name__ == "__main__":
    sys.exit(main())

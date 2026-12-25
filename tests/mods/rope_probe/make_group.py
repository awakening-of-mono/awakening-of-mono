#!/usr/bin/env python3
"""Build the rope probe's rope from the player's own game files (nothing of the game's is committed here).

    python tests/mods/rope_probe/make_group.py [--nico NICO.DAT]

mods_examples/shrine_rope's model and map (tools/make_rope_gltf.py), imported over Dormin's form as that mod's
make_mod.py imports it, into groups/rope (the object SHRINEROPE_P, its cloth chain in group.json "chains").
Exit: 0 ok / 2 failed / 3 no NICO.DAT.
"""
import argparse
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.join(HERE, "..", "..", "..")
EXAMPLE = os.path.join(REPO, "mods_examples", "shrine_rope")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--nico")
    a = ap.parse_args()
    tmp = os.path.join(HERE, "groups_build")
    cmd = [sys.executable, os.path.join(EXAMPLE, "make_mod.py"), tmp, "--tools", os.path.join(REPO, "tools")]
    if a.nico:
        cmd += ["--nico", a.nico]
    rc = subprocess.call(cmd)
    if rc:
        return rc
    src, out = os.path.join(tmp, "groups", "shrine_rope"), os.path.join(HERE, "groups", "rope")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    if os.path.exists(out):
        import shutil
        shutil.rmtree(out)
    os.replace(src, out)
    os.rmdir(os.path.join(tmp, "groups"))
    os.rmdir(tmp)
    chains = json.load(open(os.path.join(out, "group.json"), encoding="utf-8")).get("chains")
    print("%s: built; group.json chains %s" % (out, json.dumps(chains)))
    return 0 if chains else 2


if __name__ == "__main__":
    sys.exit(main())

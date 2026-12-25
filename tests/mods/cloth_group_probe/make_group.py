#!/usr/bin/env python3
"""Build the cloth group probe's colossus from the player's own game files (nothing of the game's is committed here).

    python tests/mods/cloth_group_probe/make_group.py [--nico NICO.DAT]

dip_fox (mods_examples/dip_fox/import/dip_fox.glb) imported as mods_examples/dip_fox/make_mod.py imports it, with
dip_fox's map plus the map's "chains" below, into groups/fox (the object DIPFOX_P). The import writes the chains as
group.json "chains", which the game side builds when the colossus spawns. Exit: 0 ok / 2 failed / 3 no NICO.DAT.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.join(HERE, "..", "..", "..")
TOOLS = os.path.join(REPO, "tools")
FOX = os.path.join(REPO, "mods_examples", "dip_fox", "import")
sys.path.insert(0, TOOLS)
import extract_mod_assets as E  # noqa: E402
import write_mod_assets as W  # noqa: E402
from pack_nico_group import parse_group_blob  # noqa: E402

DORMIN_GROUP = 136
DORMIN_OBJECT = "DORMIN_P"
# The tail's first four bones as one chain, the values the Blender check typed in the bone panel, and one collider
# (the hips' bone) so a group collider goes through the import too.
CHAINS = [{"from": "tail_01", "to": "tail_04", "nodes": 5, "stiffness": 0.5, "gravity": 2,
           "colliders": [{"from": "hips", "to": "spine", "radius": 0.8}]}]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--nico", default=W.DEFAULT_NICO)
    a = ap.parse_args()
    if not os.path.exists(a.nico):
        print("UNMEASURED: no %s" % a.nico)
        return 3
    tmp = tempfile.mkdtemp(prefix="cloth_group_")
    try:
        cfg = json.load(open(os.path.join(FOX, "dip_fox_map.json"), encoding="utf-8"))
        cfg["chains"] = CHAINS
        mp = os.path.join(tmp, "map.json")
        with open(mp, "w", encoding="utf-8") as f:
            json.dump(cfg, f, indent=1)
        blob = E.read_group(a.nico, DORMIN_GROUP)
        keep = E.closure(parse_group_blob(blob), DORMIN_OBJECT)
        tpl = os.path.join(tmp, "dormin")
        E.extract(blob, tpl, keep, E.type_names(a.nico),
                  "NICO.DAT group %d, gameobject %s and what it needs" % (DORMIN_GROUP, DORMIN_OBJECT))
        out = os.path.join(HERE, "groups", "fox")
        rc = subprocess.call([sys.executable, "-I", os.path.join(TOOLS, "import_gltf.py"),
                              os.path.join(FOX, "dip_fox.glb"), "--map", mp, "--template", tpl, "--out", out,
                              "--nico", a.nico])
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if rc:
        print("the import failed (exit %d)" % rc)
        return 2
    chains = json.load(open(os.path.join(out, "group.json"), encoding="utf-8")).get("chains")
    print("%s: built; group.json chains %s" % (out, json.dumps(chains)))
    return 0 if chains else 2


if __name__ == "__main__":
    sys.exit(main())

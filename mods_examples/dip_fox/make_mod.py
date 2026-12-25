#!/usr/bin/env python3
"""Build dip_fox's asset group from the player's own game files (nothing of the game's is committed here).

    python mods_examples/dip_fox/make_mod.py [--nico NICO.DAT] [--model MODEL.glb] [--regenerate] [OUT_DIR]

1. With --regenerate, tools/make_dip_fox_gltf.py writes import/dip_fox.glb again (the committed one is its output).
   --model takes another glTF instead: the same rig rebuilt in Blender (README.md, "Rebuilding it in Blender").
2. Dormin's giant form (NICO.DAT group 136, the game object DORMIN_P and what it needs) is extracted into a
   temporary folder: the template the import replaces the model, skeleton, motions and collision of.
3. tools/import_gltf.py imports the model with import/dip_fox_map.json into OUT_DIR/groups/dip_fox (the object
   DIPFOX_P). The game textures it draws by name are checked against the same NICO.DAT.
OUT_DIR defaults to this folder. Needs numpy and Pillow. Exit: 0 ok / 2 failed / 3 no NICO.DAT.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, "..", "..", "tools")
sys.path.insert(0, TOOLS)
import extract_mod_assets as E  # noqa: E402
import write_mod_assets as W  # noqa: E402
from pack_nico_group import parse_group_blob  # noqa: E402

DORMIN_GROUP = 136
DORMIN_OBJECT = "DORMIN_P"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", nargs="?", default=HERE)
    ap.add_argument("--nico", default=W.DEFAULT_NICO)
    ap.add_argument("--model", help="a glTF to import instead of import/dip_fox.glb")
    ap.add_argument("--regenerate", action="store_true", help="write import/dip_fox.glb again with the generator")
    a = ap.parse_args()
    if not os.path.exists(a.nico):
        print("UNMEASURED: no %s" % a.nico)
        return 3
    model = a.model or os.path.join(HERE, "import", "dip_fox.glb")
    if a.regenerate:
        if a.model:
            ap.error("--regenerate writes import/dip_fox.glb; leave out --model")
        subprocess.check_call([sys.executable, "-I", os.path.join(TOOLS, "make_dip_fox_gltf.py"), model])
    tmp = tempfile.mkdtemp(prefix="dip_fox_")
    try:
        blob = E.read_group(a.nico, DORMIN_GROUP)
        keep = E.closure(parse_group_blob(blob), DORMIN_OBJECT)
        tpl = os.path.join(tmp, "dormin")
        n, size = E.extract(blob, tpl, keep, E.type_names(a.nico),
                            "NICO.DAT group %d, gameobject %s and what it needs" % (DORMIN_GROUP, DORMIN_OBJECT))
        print("template: %d entries, %d bytes of files from group %d" % (n, size, DORMIN_GROUP))
        out = os.path.join(a.out, "groups", "dip_fox")
        rc = subprocess.call([sys.executable, "-I", os.path.join(TOOLS, "import_gltf.py"), model,
                              "--map", os.path.join(HERE, "import", "dip_fox_map.json"), "--template", tpl,
                              "--out", out, "--nico", a.nico])
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if rc:
        print("the import failed (exit %d)" % rc)
        return 2
    print("%s: built; the mod spawns DIPFOX_P from it" % out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

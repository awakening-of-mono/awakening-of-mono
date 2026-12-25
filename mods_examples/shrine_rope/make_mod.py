#!/usr/bin/env python3
"""Build shrine_rope's asset group from the player's own game files (nothing of the game's is in this folder).

    python make_mod.py [--nico NICO.DAT] [--model MODEL.glb] [--tools TOOLS_DIR] [OUT_DIR]

1. Dormin's giant form (NICO.DAT group 136, the game object DORMIN_P and what it needs) is extracted into a
   temporary folder: the template the import replaces the model, skeleton and motions of.
2. tools/import_gltf.py imports import/shrine_rope.glb (or --model) with import/shrine_rope_map.json into
   OUT_DIR/groups/shrine_rope (the object SHRINEROPE_P). The map's "chains" puts the game's cloth chain on the rope's
   bones (group.json "chains"), built when the rope spawns.
OUT_DIR defaults to this folder. TOOLS_DIR is the game's tools folder (default: found from here upward, or the
AOM_TOOLS environment variable). Needs numpy and Pillow. Exit: 0 ok / 2 failed / 3 no NICO.DAT.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
MOD = "shrine_rope"
DORMIN_GROUP = 136
DORMIN_OBJECT = "DORMIN_P"


def find_tools(given):
    for cand in [given, os.environ.get("AOM_TOOLS")]:
        if cand and os.path.exists(os.path.join(cand, "import_gltf.py")):
            return os.path.abspath(cand)
    d = HERE
    while True:
        if os.path.exists(os.path.join(d, "tools", "import_gltf.py")):
            return os.path.join(d, "tools")
        up = os.path.dirname(d)
        if up == d:
            return None
        d = up


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", nargs="?", default=HERE)
    ap.add_argument("--nico", help="the game's NICO.DAT (default: the tools' own default)")
    ap.add_argument("--model", help="a glTF to import instead of import/%s.glb" % MOD)
    ap.add_argument("--tools", help="the game's tools folder")
    a = ap.parse_args()
    tools = find_tools(a.tools)
    if not tools:
        ap.error("the game's tools folder was not found: pass --tools or set AOM_TOOLS")
    sys.path.insert(0, tools)
    import extract_mod_assets as E
    import write_mod_assets as W
    from pack_nico_group import parse_group_blob
    nico = a.nico or W.DEFAULT_NICO
    if not os.path.exists(nico):
        print("UNMEASURED: no %s (pass --nico)" % nico)
        return 3
    model = a.model or os.path.join(HERE, "import", MOD + ".glb")
    tmp = tempfile.mkdtemp(prefix=MOD + "_")
    try:
        blob = E.read_group(nico, DORMIN_GROUP)
        keep = E.closure(parse_group_blob(blob), DORMIN_OBJECT)
        tpl = os.path.join(tmp, "dormin")
        n, size = E.extract(blob, tpl, keep, E.type_names(nico),
                            "NICO.DAT group %d, gameobject %s and what it needs" % (DORMIN_GROUP, DORMIN_OBJECT))
        print("template: %d entries, %d bytes of files from group %d" % (n, size, DORMIN_GROUP))
        out = os.path.join(a.out, "groups", MOD)
        rc = subprocess.call([sys.executable, "-I", os.path.join(tools, "import_gltf.py"), model,
                              "--map", os.path.join(HERE, "import", MOD + "_map.json"), "--template", tpl,
                              "--out", out, "--nico", nico])
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if rc:
        print("the import failed (exit %d)" % rc)
        return 2
    print("%s: built; main.lua spawns SHRINEROPE_P from it" % out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

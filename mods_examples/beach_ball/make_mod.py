#!/usr/bin/env python3
"""Build beach_ball's asset group from the player's own game files (nothing of the game's is in this folder).

    python make_mod.py [--nico NICO.DAT] [--model MODEL.glb] [--tools TOOLS_DIR] [OUT_DIR]

tools/import_gltf.py --arena imports import/beach_ball.glb (or --model; made by tools/make_ball_gltf.py, a striped
ball of radius 1) as one new layout object, BEACH_BALL, into OUT_DIR/groups/beach_ball. The import takes its donor
(the shrine statue BOSS_STATUE1, NICO.DAT group 2347) from the player's own game files and replaces its model,
texture and collision. The ball's collision is switched off in the game: a ball never blocks anything.
OUT_DIR defaults to this folder. TOOLS_DIR is the game's tools folder (default: found from here upward, or the
AOM_TOOLS environment variable). Needs numpy. Exit: 0 ok / 2 failed / 3 no NICO.DAT.
"""
import argparse
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
MOD = "beach_ball"
OBJECT = "BEACH_BALL"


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
    import write_mod_assets as W
    nico = a.nico or W.DEFAULT_NICO
    if not os.path.exists(nico):
        print("UNMEASURED: no %s (pass --nico)" % nico)
        return 3
    model = a.model or os.path.join(HERE, "import", MOD + ".glb")
    out = os.path.join(a.out, "groups", MOD)
    rc = subprocess.call([sys.executable, "-I", os.path.join(tools, "import_gltf.py"), model, "--arena", "--name",
                          OBJECT, "--out", out, "--nico", nico, "--texture-size", "128"])
    if rc:
        print("the import failed (exit %d)" % rc)
        return 2
    print("%s: built; main.lua adds the ball with object %s" % (out, OBJECT))
    return 0


if __name__ == "__main__":
    sys.exit(main())

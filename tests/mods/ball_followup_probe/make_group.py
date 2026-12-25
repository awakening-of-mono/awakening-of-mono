#!/usr/bin/env python3
"""Build the ball follow-up probe's group from the player's own game files (nothing of the game's is committed here).

    python tests/mods/ball_followup_probe/make_group.py [--nico NICO.DAT]

groups/ball: mods_examples/beach_ball's ball (BEACH_BALL), imported as that mod's make_mod.py imports it.
Exit: 0 ok / 2 failed / 3 no NICO.DAT.
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
EXAMPLE = os.path.join(REPO, "mods_examples", "beach_ball")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--nico")
    a = ap.parse_args()
    tmp = os.path.join(HERE, "groups_build")
    os.makedirs(tmp, exist_ok=True)
    nico = ["--nico", a.nico] if a.nico else []
    rc = subprocess.call([sys.executable, os.path.join(EXAMPLE, "make_mod.py"), tmp, "--tools",
                          os.path.join(REPO, "tools")] + nico)
    if rc:
        return rc
    out = os.path.join(HERE, "groups", "ball")
    if os.path.exists(out):
        shutil.rmtree(out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    os.replace(os.path.join(tmp, "groups", "beach_ball"), out)
    shutil.rmtree(tmp)
    print("%s: group ball (BEACH_BALL) built" % out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

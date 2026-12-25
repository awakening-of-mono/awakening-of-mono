#!/usr/bin/env python3
"""Build the ball probe's two groups from the player's own game files (nothing of the game's is committed here).

    python tests/mods/ball_probe/make_group.py [--nico NICO.DAT]

groups/ball: mods_examples/beach_ball's ball (BEACH_BALL), imported as that mod's make_mod.py imports it.
groups/ramp: BALL_RAMP, a test piece for the slope and the wall: a stone wedge 4 wide and 8 long rising to 2.4 at its
back (a 16.7 degree slope), its back a vertical face 2.4 high, made here with tools/make_arena_gltf.py's mesh and
imported with tools/import_gltf.py --arena (the default donor, from the player's NICO.DAT). In glTF space the slope
rises along +z; the importer mirrors x.
Exit: 0 ok / 2 failed / 3 no NICO.DAT.
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
TOOLS = os.path.join(REPO, "tools")
EXAMPLE = os.path.join(REPO, "mods_examples", "beach_ball")
RAMP_W, RAMP_L, RAMP_H = 4.0, 8.0, 2.4


def ramp_glb(path):
    sys.path.insert(0, TOOLS)
    import make_arena_gltf as A
    m = A.Mesh()
    x0, x1, z0, z1 = -RAMP_W / 2, RAMP_W / 2, -RAMP_L / 2, RAMP_L / 2
    # the slope, from y 0 at z0 up to RAMP_H at z1, facing up and back along -z
    n = (0.0, RAMP_L, -RAMP_H)
    k = (n[1] ** 2 + n[2] ** 2) ** 0.5
    m.quad("stone", (x1, 0.0, z0), (-RAMP_W, 0.0, 0.0), (0.0, RAMP_H, RAMP_L), (0.0, n[1] / k, n[2] / k))
    # the back: a vertical face at z1 facing +z
    m.quad("stone", (x0, 0.0, z1), (RAMP_W, 0.0, 0.0), (0.0, RAMP_H, 0.0), (0.0, 0.0, 1.0))
    # the two sides, each a triangle facing out along x
    P, N, T, I = m.prims["stone"]
    for x, nx in ((x0, -1.0), (x1, 1.0)):
        base = len(P)
        P += [[x, 0.0, z0], [x, 0.0, z1], [x, RAMP_H, z1]]
        N += [[nx, 0.0, 0.0]] * 3
        T += [[0.0, 0.0], [RAMP_L / A.CELL, 0.0], [RAMP_L / A.CELL, RAMP_H / A.CELL]]
        I += [base, base + 1, base + 2] if nx < 0 else [base, base + 2, base + 1]
    A.write_glb(m, path)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--nico")
    a = ap.parse_args()
    tmp = os.path.join(HERE, "groups_build")
    os.makedirs(tmp, exist_ok=True)
    nico = ["--nico", a.nico] if a.nico else []
    rc = subprocess.call([sys.executable, os.path.join(EXAMPLE, "make_mod.py"), tmp, "--tools", TOOLS] + nico)
    if rc:
        return rc
    glb = os.path.join(tmp, "ball_ramp.glb")
    ramp_glb(glb)
    rc = subprocess.call([sys.executable, "-I", os.path.join(TOOLS, "import_gltf.py"), glb, "--arena", "--name",
                          "BALL_RAMP", "--out", os.path.join(tmp, "groups", "ramp")] + nico)
    if rc:
        print("the ramp's import failed (exit %d)" % rc)
        return 2
    out = os.path.join(HERE, "groups")
    os.makedirs(out, exist_ok=True)
    for src, dst in (("beach_ball", "ball"), ("ramp", "ramp")):
        d = os.path.join(out, dst)
        if os.path.exists(d):
            shutil.rmtree(d)
        os.replace(os.path.join(tmp, "groups", src), d)
    shutil.rmtree(tmp)
    print("%s: groups ball (BEACH_BALL) and ramp (BALL_RAMP) built" % out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

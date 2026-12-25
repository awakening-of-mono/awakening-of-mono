#!/usr/bin/env python3
"""Build the game-text test mod's text/en.txt from a plaintext text pack.

    python tests/mods/text_probe/make_mod.py PACK_DIR [OUT_DIR]

PACK_DIR is the OUT_DIR of tests/test_text_pack.cpp, which opens the packs with your disc. Every English subtitle (a C record
of category "subtitle") is replaced by "MOD <id>", so a headless run with AOM_DIAG_TEXT=1 shows in its
[text-probe] caption lines that the game drew the mod's string. OUT_DIR defaults to this folder.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    pack = os.path.join(sys.argv[1], "en.txt")
    out = sys.argv[2] if len(sys.argv) > 2 else HERE
    if not os.path.exists(pack):
        print("UNMEASURED: no %s" % pack)
        return 3
    lines = []
    for line in open(pack, encoding="utf-8"):
        f = line.rstrip("\n").split("\t")
        if len(f) >= 5 and f[0] == "C" and f[3] == "subtitle":
            key = "C:%s:%s" % (f[1], f[2])
            lines.append("%s\tMOD %s" % (key, key))
    os.makedirs(os.path.join(out, "text"), exist_ok=True)
    with open(os.path.join(out, "text", "en.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# Every English subtitle replaced (tests/mods/text_probe/make_mod.py).\n")
        f.write("\n".join(sorted(set(lines))) + "\n")
    print("%s: %d subtitles" % (os.path.join(out, "text", "en.txt"), len(set(lines))))
    return 0


if __name__ == "__main__":
    sys.exit(main())

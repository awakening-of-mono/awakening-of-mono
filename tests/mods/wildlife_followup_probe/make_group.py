#!/usr/bin/env python3
"""Build the wildlife follow-up probe's asset group from the player's own game files (nothing of the game's is committed).

    python tests/mods/wildlife_followup_probe/make_group.py [--nico NICO.DAT]

The lizard body of model C (NICO.DAT group 306, retail stage 421: the GameObject SMALL_GEX_BODY_C and what it needs) is
copied into groups/wtliz, with its look chain renamed so it loads beside the game's own: the GameObject
SMALL_MODGEX_BODY_C, its character def MODGEX_BODY_C and its model MODGEX_C. creatures.spawn's
model = {group = "wtliz", object = "SMALL_MODGEX_BODY_C"} takes it. Exit: 0 ok / 2 failed / 3 no NICO.DAT.
"""
import argparse
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, "..", "..", "..", "tools")
sys.path.insert(0, TOOLS)
import extract_mod_assets as E  # noqa: E402
import write_mod_assets as W  # noqa: E402
from pack_nico_group import parse_group_blob  # noqa: E402

GROUP = 306
OBJECT = "SMALL_GEX_BODY_C"
RENAME = {(17, "SMALL_GEX_BODY_C"): "SMALL_MODGEX_BODY_C", (100, "GEX_BODY_C"): "MODGEX_BODY_C",
          (117, "GEX_C"): "MODGEX_C"}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--nico", default=W.DEFAULT_NICO)
    a = ap.parse_args()
    if not os.path.exists(a.nico):
        print("UNMEASURED: no %s" % a.nico)
        return 3
    tmp = tempfile.mkdtemp(prefix="wtliz_")
    try:
        blob = E.read_group(a.nico, GROUP)
        ents = parse_group_blob(blob)
        keep = E.closure(ents, OBJECT)
        tpl = os.path.join(tmp, "copy")
        n, size = E.extract(blob, tpl, keep, E.type_names(a.nico),
                            "NICO.DAT group %d, gameobject %s and what it needs" % (GROUP, OBJECT))
        names = {}
        for e in (ents[i] for i in keep):
            new = RENAME.get((e["type"] & 0x3FF, e["name"]))
            if new is not None:
                names[(e["type"], e["name"])] = new
        if len(names) != len(RENAME):
            print("group %d does not hold the expected look chain: %s" % (GROUP, sorted(names.values())))
            return 2
        out = os.path.join(HERE, "groups", "wtliz")
        E.rename_group(tpl, out, names, {}, {}, source="make_group.py: NICO.DAT group %d, %s, look chain renamed"
                       % (GROUP, OBJECT))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("%s: %d entries, %d bytes; renamed %s" % (out, n, size, ", ".join(sorted(names.values()))))
    return 0


if __name__ == "__main__":
    sys.exit(main())

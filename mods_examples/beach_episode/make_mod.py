#!/usr/bin/env python3
"""Build beach_episode's asset groups from the player's own game files (nothing of the game's is in this folder).

    python make_mod.py [--nico NICO.DAT] [--tools TOOLS_DIR] [--music FILE] [OUT_DIR]

Six groups into OUT_DIR/groups:
  rope     tools/import_gltf.py puts import/beach_rope.glb (made by tools/make_rope_gltf.py --name beach_rope
           --length 11 --bones 14) with import/beach_rope_map.json over Dormin's giant form (NICO.DAT group 136, the game object
           DORMIN_P and what it needs, extracted to a temporary folder): the object BEACHROPE_P, the game's cloth
           chain on its bones, casting the colossi's skinned shadow (--shadow: a hull of the rope on Valus's
           ShadowObjDef, MINOTAUR_A_SHADOW, group 2191, named by BEACHROPE_P's +0x1C).
  pond     tools/dig_chip_pond.py digs the pond of data/pond.json into map chip 33,29's own ground: both detail
           models (on the chip's own model, with the area's textures) and the ground's collision. Three layout
           objects carry them: EPISODE_POND_L0 and EPISODE_POND_L1, whose models are the dug chip's two layers (main.lua
           serves them with terrain.replace; nothing places these two objects, so their models never draw as objects),
           and EPISODE_POND, whose collision is the dug ground (terrain.replace places it while the chip is near; its
           own model is a small floor the host keeps from drawing). The plants of data/plants.json are surfaces of the
           two dug models, taken from the game's own map chips (tools/chip_plants.py): seaweed on the bed and leaves on
           the water in the near model, ferns by the pond in both. The seaweed's and the leaves' textures take
           EPISODE_POND_L0's two texture slots, so they are loaded with the group.
  water    the pond's water surface: tools/make_arena_gltf.py --water outline --outline data/pond.json --repeats 1.4
           --style avion (the pond's outline one unit across, which water.add scales back over it) imported over
           the game's lake surface LAKESIDE_WATER_SURF (NICO.DAT group 213) as
           EPISODE_WATER with Avion's lake material: water_color under the two scrolling ripple layers and the fourth,
           ud_wave_f0 over ud_wave_f1, each at the game's density (water_color repeating every 15), by name only.
  ball     import/beach_ball.glb (tools/make_ball_gltf.py --gloss: shiny plastic, the sword's shine) as EPISODE_BALL,
           the ball table's model.
  lounger  import/lounger.glb (tools/make_lounger_gltf.py --yaw 270, the foot end to the west) as EPISODE_LOUNGER.
  umbrella import/umbrella.glb (tools/make_umbrella_gltf.py --toward 0, the canopy leaning to +z) as EPISODE_UMBRELLA.
Each other --arena import takes its donor (the shrine statue BOSS_STATUE1, NICO.DAT group 2347) from the player's own
game files and replaces its model, texture and collision. The ball, the lounger and the umbrella are imported with
--shadow: each casts the game's shadow from a hull of its own model, on a ShadowObjDef made on the placed fruit's
(FRUIT_SHADOW, group 256), lit by the game (the ball's shadow 2 long: its model is scaled to radius 0.6 in the game,
its shadow's length is not; the others twice their height). The dug ground is the game's: it stays in groups/ (never
committed or shipped); the mod carries only its recipe, data/pond.json.
--music FILE copies a music file of your own (an .mp3, .ogg or .wav; the README names the track the mod is made for)
into OUT_DIR/music as orchestral_beach with its own extension, replacing any earlier copy; main.lua plays it by the
pond. The file is only read, never moved or changed, and music/ is never committed or shipped.
OUT_DIR defaults to this folder. TOOLS_DIR is the game's tools folder (default: found from here upward, or the
AOM_TOOLS environment variable). Needs numpy and Pillow. Exit: 0 ok / 2 failed / 3 no NICO.DAT.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
RECIPE = os.path.join(HERE, "data", "pond.json")
PLANTS = os.path.join(HERE, "data", "plants.json")
DORMIN_GROUP = 136
DORMIN_OBJECT = "DORMIN_P"
# group, model, object, texture size, --shadow LENGTH ("" for twice the hull's height)
ARENAS = (("ball", "beach_ball.glb", "EPISODE_BALL", "128", "2"),
          ("lounger", "lounger.glb", "EPISODE_LOUNGER", "128", ""),
          ("umbrella", "umbrella.glb", "EPISODE_UMBRELLA", "128", ""))
LAKE_DONOR = ("213", "LAKESIDE_WATER_SURF")  # the game's placeable lake surface, the water's donor
WATER = "EPISODE_WATER"
POND = "EPISODE_POND"  # the dug ground's collision; EPISODE_POND_L0 / _L1 its two detail models
MUSIC_TRACK = "orchestral_beach"  # main.lua's track "beach_episode:orchestral_beach"
MUSIC_EXTS = (".mp3", ".ogg", ".wav")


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


def run(tools, script, *args):
    rc = subprocess.call([sys.executable, "-I", os.path.join(tools, script)] + list(args))
    if rc:
        print("%s %s failed (exit %d)" % (script, " ".join(os.path.basename(str(x)) for x in args[:1]), rc))
    return rc


def arena(tools, nico, model, name, out, size, shadow=None):
    extra = [] if shadow is None else ["--shadow"] + ([shadow] if shadow else [])
    return run(tools, "import_gltf.py", model, "--arena", "--name", name, "--out", out, "--nico", nico,
               "--texture-size", size, *extra)


def one_file(gdir, ext):
    """The group's one file of a kind (its model or its collision), by its path under files/."""
    man = json.load(open(os.path.join(gdir, "group.json"), encoding="utf-8"))
    paths = [s["path"] for e in man["entries"] for s in e.get("payload", {}).get("files", []) if s["path"].endswith(ext)]
    if len(paths) != 1:
        raise SystemExit("%s holds %d %s files, expected 1" % (gdir, len(paths), ext))
    return paths[0]


def merge(parts, out):
    """The groups `parts` into one group `out`: their entries in order, their defs and files side by side."""
    entries, names = [], set()
    for g in parts:
        man = json.load(open(os.path.join(g, "group.json"), encoding="utf-8"))
        for e in man["entries"]:
            key = (e["type"], e["name"])
            if key in names:
                raise SystemExit("two groups hold entry %s %s" % key)
            names.add(key)
            entries.append(e)
        for sub in ("defs", "files"):
            src = os.path.join(g, sub)
            for root, _dirs, files in os.walk(src):
                for f in files:
                    dst = os.path.join(out, sub, os.path.relpath(os.path.join(root, f), src))
                    if os.path.exists(dst):
                        raise SystemExit("two groups hold %s" % os.path.relpath(dst, out))
                    os.makedirs(os.path.dirname(dst), exist_ok=True)
                    shutil.copyfile(os.path.join(root, f), dst)
    man = dict(format=1, source="mods_examples/beach_episode/make_mod.py: the pond dug into chip 33,29 "
               "(tools/dig_chip_pond.py) on three renamed donor layout objects", entries=entries)
    with open(os.path.join(out, "group.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(man, f, indent=1)
        f.write("\n")


def build_water(tools, nico, out, tmp):
    surface = os.path.join(tmp, "water.glb")
    rc = run(tools, "make_arena_gltf.py", surface, "--water", "outline", "--outline", RECIPE, "--repeats", "1.4", "--style",
             "avion")
    if rc:
        return rc
    return run(tools, "import_gltf.py", surface, "--arena", "--name", WATER, "--template-group", LAKE_DONOR[0],
               "--template-object", LAKE_DONOR[1], "--out", out, "--nico", nico)


def build_rope(tools, nico, out, tmp):
    sys.path.insert(0, tools)
    import extract_mod_assets as E
    from pack_nico_group import parse_group_blob
    blob = E.read_group(nico, DORMIN_GROUP)
    keep = E.closure(parse_group_blob(blob), DORMIN_OBJECT)
    tpl = os.path.join(tmp, "dormin")
    n, size = E.extract(blob, tpl, keep, E.type_names(nico),
                        "NICO.DAT group %d, gameobject %s and what it needs" % (DORMIN_GROUP, DORMIN_OBJECT))
    print("rope template: %d entries, %d bytes of files from group %d" % (n, size, DORMIN_GROUP))
    return run(tools, "import_gltf.py", os.path.join(HERE, "import", "beach_rope.glb"), "--map",
               os.path.join(HERE, "import", "beach_rope_map.json"), "--template", tpl, "--out", out, "--nico", nico,
               "--shadow")


def build_pond(tools, nico, out, tmp):
    dug = os.path.join(tmp, "dug")
    rc = run(tools, "dig_chip_pond.py", RECIPE, dug, "--nico", nico, "--name", "pond", "--plants",
             PLANTS)
    if rc:
        return rc
    stub = os.path.join(tmp, "stub.glb")
    rc = run(tools, "make_arena_gltf.py", stub, "--set", "1,1", "--plinth", "0,0")
    if rc:
        return rc
    parts = []
    for name, src, ext in ((POND, "pond_col.clb", ".clb"), (POND + "_L0", "pond_lyr0.nmo", ".nmo"),
                           (POND + "_L1", "pond_lyr1.nmo", ".nmo")):
        g = os.path.join(tmp, name.lower())
        rc = arena(tools, nico, stub, name, g, "16")
        if rc:
            return rc
        shutil.copyfile(os.path.join(dug, src), os.path.join(g, "files", *one_file(g, ext).split("/")))
        for f in os.listdir(os.path.join(g, "files", "nto")):  # the plants' textures, in the object's own slots
            if os.path.exists(os.path.join(dug, f)):
                shutil.copyfile(os.path.join(dug, f), os.path.join(g, "files", "nto", f))
        parts.append(g)
    merge(parts, out)
    return 0


def copy_music(path, out):
    """The player's own music file into out/music as MUSIC_TRACK, keeping its extension; the source is only read."""
    ext = os.path.splitext(path)[1].lower()
    if ext not in MUSIC_EXTS:
        print("--music %s: the game reads %s files" % (path, ", ".join(MUSIC_EXTS)))
        return 2
    if not os.path.isfile(path):
        print("--music %s: no such file" % path)
        return 2
    folder = os.path.join(out, "music")
    dst = os.path.join(folder, MUSIC_TRACK + ext)
    if os.path.exists(dst) and os.path.samefile(path, dst):
        print("%s: already in place" % dst)
        return 0
    os.makedirs(folder, exist_ok=True)
    # one file of the track's name: the game takes an .ogg, then a .wav, before an .mp3
    for e in MUSIC_EXTS:
        old = os.path.join(folder, MUSIC_TRACK + e)
        if os.path.exists(old):
            os.remove(old)
    shutil.copyfile(path, dst)
    print("%s: copied; main.lua plays it by the pond" % dst)
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", nargs="?", default=HERE)
    ap.add_argument("--nico", help="the game's NICO.DAT (default: the tools' own default)")
    ap.add_argument("--tools", help="the game's tools folder")
    ap.add_argument("--music", help="a music file of your own for the pond (.mp3, .ogg or .wav), copied into music/")
    a = ap.parse_args()
    if a.music and copy_music(a.music, a.out):
        return 2
    tools = find_tools(a.tools)
    if not tools:
        ap.error("the game's tools folder was not found: pass --tools or set AOM_TOOLS")
    sys.path.insert(0, tools)
    import read_game_assets as G
    nico = a.nico or G.default_nico()
    if not os.path.exists(nico):
        print("UNMEASURED: no %s (pass --nico)" % nico)
        return 3
    groups = os.path.join(a.out, "groups")
    tmp = tempfile.mkdtemp(prefix="beach_episode_")
    try:
        for name in ("rope", "pond", "water") + tuple(a[0] for a in ARENAS):
            if os.path.exists(os.path.join(groups, name)):
                shutil.rmtree(os.path.join(groups, name))
        if build_rope(tools, nico, os.path.join(groups, "rope"), tmp):
            return 2
        print("%s: built; main.lua spawns BEACHROPE_P from it" % os.path.join(groups, "rope"))
        if build_pond(tools, nico, os.path.join(groups, "pond"), tmp):
            return 2
        print("%s: built; main.lua serves chip 33,29 from it" % os.path.join(groups, "pond"))
        if build_water(tools, nico, os.path.join(groups, "water"), tmp):
            return 2
        print("%s: built; main.lua draws the pond's water with %s" % (os.path.join(groups, "water"), WATER))
        for group, model, obj, size, shadow in ARENAS:
            if arena(tools, nico, os.path.join(HERE, "import", model), obj, os.path.join(groups, group), size, shadow):
                return 2
            print("%s: built; main.lua places %s" % (os.path.join(groups, group), obj))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Check the Blender add-on (tools/blender/aom_colossus): its Blender-free parts here, and in Blender with --blender.

    python tools/check_blender_addon.py [--template DIR] [--blender BLENDER_EXE --work DIR [--import]]

Without Blender (any Python with numpy and Pillow), against the samples:
  kinds       the add-on's surface kinds, weak-point limit, slot names and motion options equal
              tools/import_gltf.py's, and the slot table reads through `import_gltf.py --slots`
  maps        every sample map (dip_fox, fox_import, fox_colossus) read into the panel's spec and built back is equal
  fur         the fur colour worked out from dip_fox's fur image is its map's [76, 29, 21]
  guard       a .glb whose material previews a game texture: the check finds the game image in the raw export; the
              stripped file holds none, every accessor reads the same, and a plain material using that image is refused
  index       texindex reads an index.tsv and proposes the one stage holding every chosen texture
  ledges      the ledge preview's rule on dip_fox's rest mesh finds as many ledges as the import marks (a dry run
              of tools/import_gltf.py --report with --template, which also checks the report's keys and that a dry
              run writes nothing)
  rims        a rim's triangles paired into walls: both diagonals, a strip in one plane, a round rim, a triangle with
              no partner, two walls round a corner
  launch      the add-on's tool launcher passes the arguments and the Pillow folder through
  rig guard   dip_fox.glb against a stand-in template of its own joint positions: refused as is and moved as a whole,
              used joints left there named; with only its four unweighted tips left there, they are dropped and
              every kept node, inverse bind matrix, vertex and its joints read the same
  rig         (--template) the rig has the template's 79 nodes, node 0 its root, every node a parent but the root
With --blender, tools/blender/bg_check_aom_colossus.py runs inside that Blender (background, factory settings, a
user folder of its own under --work): the extension zip installed and enabled, material marks round-trip through
the glTF export, the panel rebuilds dip_fox_map.json, the template made and the rig added from NICO.DAT, and with
--import the one-button export and import of dip_fox compared byte for byte with the command line's, and a chain
set in the bone panel plus one as an edit bone's property carried through the export into the import's report and the
group's "chains", "Make the lower half grippable" on walls, triangles and the Stone Fox's rims with its undo, and a
material's Weak-point glow carried the same way into the group's "weak_textures".
Exit: 0 ok / 2 failed / 3 UNMEASURED (no template or NICO.DAT for a check that needs it).
"""
import argparse
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "blender"))
from aom_colossus.core import glb, kinds, ledges, mapfile, report, rig, rigguard, rims, runner, texindex  # noqa: E402

SAMPLES = [os.path.join(ROOT, "mods_examples", p) for p in (
    "dip_fox/import/dip_fox_map.json", "fox_import/import/fox_map.json", "fox_colossus/import/fox_colossus_map.json")]
DIP_GLB = os.path.join(ROOT, "mods_examples", "dip_fox", "import", "dip_fox.glb")
FAILS = []


def check(name, ok, detail=""):
    print("%s: %s%s" % ("ok" if ok else "FAIL", name, (" (%s)" % detail) if detail else ""))
    if not ok:
        FAILS.append(name)


def t_kinds():
    import import_gltf as I
    check("kinds equal the importer's", set(kinds.KINDS) == set(I.KINDS) and all(
        kinds.KINDS[k][1] == I.KINDS[k][1] for k in I.KINDS) and kinds.MAX_WEAK == I.MAX_WEAK)
    check("15 motion slots, the importer's", list(kinds.SLOT_NAMES) == list(I.SLOT_INFO))
    check("motion options equal the importer's", kinds.MOTION_OPTIONS == I.MOTION_OPTIONS)
    st = dict(surface="push_wall", climb=False, weak_point=None)
    before = {("skin", None): 0x2c09, ("fur", None): 0x3009, ("armor", None): 0x403, ("eye", None): 0x2c03,
              ("bone", None): 0x3403, ("skin", 3): 0x2c39, ("armor", 3): 0x433}
    same = all(I.attr_word(dict(surface=k, climb=I.KINDS[k][1], weak_point=w)) == v for (k, w), v in before.items())
    check("push wall: Phaedra's wall word 0x64000003, the fly wall's 0x68000003; the other kinds unchanged",
          I.attr_word(st) == 0x64000003 and I.attr_word(dict(st, surface="fly_wall")) == 0x68000003 and same,
          "0x%x" % I.attr_word(st))
    check("advanced fields: each replaces its bits; a whole word wins but a weak point keeps its PARTS",
          I.attr_word(dict(surface="armor", climb=False, weak_point=None, etc=14, action=28)) == 0x403 | 14 << 31 |
          28 << 26 and I.attr_word(dict(surface="skin", climb=True, weak_point=2, attribute="0x64000003")) ==
          0x64000023)
    kinds.SLOT_TABLE.clear()
    t = kinds.load_slot_table(lambda: runner.run(runner.slots_cmd(sys.executable, "", HERE), timeout=120))
    check("the slot table read through import_gltf.py --slots", len(t) == 15 and t["stand"]["host"] and
          t["add_tentacle"]["additive"] and t["add_tentacle"]["loop"] and not t["atk"]["loop"] and
          "UNKNOWN" not in json.dumps(t), kinds.SLOT_TABLE_ERROR)


def t_maps():
    for p in SAMPLES:
        if not os.path.exists(p):
            continue
        m = json.load(open(p, encoding="utf-8"))
        back = json.loads(json.dumps(mapfile.build_map(mapfile.spec_from_map(m))))
        check("map %s rebuilt equal" % os.path.basename(p), back == m,
              "" if back == m else str({k for k in set(m) | set(back) if m.get(k) != back.get(k)}))


def t_fur():
    import numpy as np
    import import_gltf as I
    g = I.Gltf(DIP_GLB)
    a = np.asarray(g.image(0).convert("RGB")).astype(float)
    want = json.load(open(SAMPLES[0], encoding="utf-8"))["fur"]["colour"]
    got = mapfile.fur_colour(a.reshape(-1, 3).mean(0))
    check("fur colour from dip_fox's image", got == want, "%s vs %s" % (got, want))


def _glb_with_game_preview(tmp):
    """dip_fox.glb with a new image (a stand-in for a game texture) that stone_legs (aom_game_texture sz_iwa_k5) draws as
    its base colour, and a textures folder whose sz_iwa_k5.png is that image."""
    import io
    from PIL import Image
    j, binc = glb.read_glb(DIP_GLB)
    im = Image.new("RGBA", (64, 64))
    im.putdata([((x * 4) & 255, (y * 4) & 255, 90, 255) for y in range(64) for x in range(64)])
    buf = io.BytesIO()
    im.save(buf, "PNG")
    data = buf.getvalue()
    binc = binc + b"\0" * (-len(binc) % 4)
    j["bufferViews"].append({"buffer": 0, "byteOffset": len(binc), "byteLength": len(data)})
    binc += data
    j["buffers"][0]["byteLength"] = len(binc)
    j["images"].append({"name": "preview", "mimeType": "image/png", "bufferView": len(j["bufferViews"]) - 1})
    j["textures"].append({"source": len(j["images"]) - 1})
    mi = next(i for i, m in enumerate(j["materials"]) if m["name"] == "stone_legs")
    j["materials"][mi]["pbrMetallicRoughness"]["baseColorTexture"] = {"index": len(j["textures"]) - 1}
    raw = os.path.join(tmp, "raw.glb")
    glb.write_glb(raw, j, binc)
    tdir = os.path.join(tmp, "textures")
    os.makedirs(tdir)
    open(os.path.join(tdir, "sz_iwa_k5.png"), "wb").write(data)
    return raw, tdir, j, mi


def t_guard():
    import import_gltf as I
    tmp = tempfile.mkdtemp(prefix="aom_guard_")
    try:
        raw, tdir, j, mi = _glb_with_game_preview(tmp)
        n, hits, _ = glb.check_no_game_images(raw, tdir)
        check("guard: the raw export holds the game image", any(f == "sz_iwa_k5.png" for _, f in hits), str(hits))
        clean = os.path.join(tmp, "clean.glb")
        done = glb.strip_game_images(raw, clean, ["sz_iwa_k5"])
        n, hits, by_pix = glb.check_no_game_images(clean, tdir)
        check("guard: the stripped file holds no game image", not hits and by_pix and len(done) == 1,
              "%d images, %d replaced, hits %s" % (n, len(done), hits))
        a, b = I.Gltf(raw), I.Gltf(clean)
        same = all((a.acc(i) == b.acc(i)).all() for i in range(len(a.j["accessors"])))
        check("guard: every accessor reads the same", same)
        check("guard: the fur image is kept", glb.image_bytes(*glb.read_glb(clean), 0) == glb.image_bytes(
            *glb.read_glb(raw), 0))
        j2, b2 = glb.read_glb(raw)
        fur = next(i for i, m in enumerate(j2["materials"]) if m["name"] == "fur_body")
        j2["materials"][fur]["pbrMetallicRoughness"]["baseColorTexture"] = dict(
            j2["materials"][mi]["pbrMetallicRoughness"]["baseColorTexture"])
        bad = os.path.join(tmp, "bad.glb")
        glb.write_glb(bad, j2, b2)
        try:
            glb.strip_game_images(bad, os.path.join(tmp, "bad_out.glb"), ["sz_iwa_k5"])
            check("guard: a plain material drawing a game image is refused", False)
        except ValueError as e:
            check("guard: a plain material drawing a game image is refused", "fur_body" in str(e))
        check("guard: nothing written on a refusal", not os.path.exists(os.path.join(tmp, "bad_out.glb")))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def t_index():
    tmp = tempfile.mkdtemp(prefix="aom_index_")
    try:
        with open(os.path.join(tmp, "index.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("\t".join(texindex.COLUMNS) + "\n")
            f.write("sz_iwa_k5\t128\t128\tPSMT4\tstone\t2191,2200\t217,219\tminotaur_A\n")
            f.write("sz_fur_a1\t128\t128\tPSMT4\tfur_shell\t2191\t217\tminotaur_A\n")
            f.write("boss_eye_a\t64\t64\tPSMT4\teye\t2191\t217,230\tminotaur_A,dormin_A\n")
        rows = texindex.read_index(tmp)
        st, missing, none = texindex.propose_stages(rows, ["sz_iwa_k5", "sz_fur_a1", "boss_eye_a", "nope"])
        check("index: read and stages proposed", len(rows) == 3 and st == [217] and missing == ["nope"] and not none,
              "%s %s %s" % (st, missing, none))
        check("index: filter by model", [r["name"] for r in texindex.filter_rows(rows, "dormin")] == ["boss_eye_a"])
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def t_ledges_and_report(template, nico):
    import numpy as np
    import import_gltf as I
    m = json.load(open(SAMPLES[0], encoding="utf-8"))
    g = I.Gltf(DIP_GLB)
    mnode = next(n for n in g.nodes if "mesh" in n and "skin" in n)
    verts, tris, clim = [], [], []
    for prim in g.j["meshes"][mnode["mesh"]]["primitives"]:
        pos = g.acc(prim["attributes"]["POSITION"])
        idx = g.acc(prim["indices"]).ravel() if "indices" in prim else np.arange(len(pos))
        st, _ = I.material_settings(g.j["materials"][prim["material"]], m, m.get("default_surface", "skin"))
        I.check_settings("m", st)
        base = len(verts)
        verts += [tuple(float(c) * m["scale"] for c in p) for p in pos]
        for k in range(0, len(idx), 3):
            tris.append(tuple(base + int(v) for v in idx[k:k + 3]))
            clim.append(st["climb"])
    found = ledges.find(verts, tris, clim, ledges.load_rule(HERE))
    if not template:
        print("UNMEASURED: ledges against the import (no --template)")
        return
    tmp = tempfile.mkdtemp(prefix="aom_dry_")
    try:
        out = os.path.join(tmp, "groups", "dip_fox")
        rep = os.path.join(tmp, "report.json")
        cmd = [sys.executable, os.path.join(HERE, "import_gltf.py"), DIP_GLB, "--map", SAMPLES[0], "--template",
               template, "--out", out, "--report", rep, "--dry-run"] + (["--nico", nico] if nico else [])
        p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        r = report.load(rep)
        check("dry run: exit 0 and nothing written", p.returncode == 0 and not os.path.exists(out),
              "exit %d" % p.returncode)
        check("report: verdicts and sections", report.ok(r) and all(k in r for k in (
            "materials", "ledges", "root", "textures", "game_textures", "texture_stages", "log")) and
            set(r["verdicts"]) >= {"VERIFY_VERDICT", "ROOT_HEIGHT"}, str(r.get("verdicts")))
        check("report: materials are dip_fox's seven", [x["name"] for x in r["materials"]] == [
            x["name"] for x in g.j["materials"]])
        check("report: texture_stages proposal holds 217", 217 in (r["texture_stages"] or []), str(r["texture_stages"]))
        check("ledge preview equals the import's ledges", len(found) == r["ledges"]["edges"],
              "%d vs %d" % (len(found), r["ledges"]["edges"]))
        rows = report.summary_rows(r)
        check("report rows", any(s == "Materials" and mat == "fur_body" for s, _, mat, _ in rows))
        bad = os.path.join(tmp, "bad_map.json")
        json.dump(dict(m, joints={"nope": "Bone_KOSI"}), open(bad, "w"))
        rep2 = os.path.join(tmp, "report2.json")
        p = subprocess.run(cmd[:4] + [bad] + cmd[5:10] + [rep2] + cmd[11:], stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT)
        r2 = report.load(rep2)
        check("report: a refused import carries its message", p.returncode != 0 and "missing node" in (
            r2.get("error") or ""), str(r2.get("error")))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def t_rims():
    import math
    any_ = lambda i, j: True  # noqa: E731

    def wall(a, b, h=1.0, flip=False):
        """Wall a-b, h high, as [lower triangle, upper triangle]."""
        c, d = (b[0], b[1], b[2] + h), (a[0], a[1], a[2] + h)
        return [[a, b, d], [b, c, d]] if flip else [[a, b, c], [a, c, d]]
    ok = all(rims.pair(w, any_) == [(0, 1)] and rims.lower(w) == 0 for w in (
        wall((0, 0, 0), (4, 0, 0)), wall((0, 0, 0), (4, 0, 0), flip=True), wall((0, 0, 0), (0, 9, 2), 0.5)))
    check("rims: two triangles are one wall, either diagonal, the lower one found, on a slanting wall too", ok)
    line = [(x, 0.0, 0.0) for x in (0, 1, 2, 3.5, 5)]
    ring = [(5 * math.cos(k * math.pi / 8), 5 * math.sin(k * math.pi / 8), 0.0) for k in range(16)]
    for name, pts in (("a strip in one plane", list(zip(line, line[1:]))),
                      ("a round rim", list(zip(ring, ring[1:] + ring[:1])))):
        t = [x for k, (a, b) in enumerate(pts) for x in wall(a, b, flip=k % 3 == 1)]
        got = rims.pair(t, any_)
        low = {(i, j)[rims.lower((t[i], t[j]))] for i, j in got}
        check("rims: %s: every wall's own lower half" % name, low == set(range(0, len(t), 2)), str(sorted(got)))
    a, b = wall((0, 0, 0), (2, 0, 0)), wall((2, 0, 0), (2, 2, 0))
    check("rims: no pair without a partner, round a corner, or against the materials",
          rims.pair(a[:1], any_) == [] and rims.pair([a[0], b[1]], any_) == [] and
          rims.pair(a, lambda i, j: False) == [])


def t_launch():
    tmp = tempfile.mkdtemp(prefix="aom_launch_")
    try:
        os.makedirs(os.path.join(tmp, "deps", "aom_probe_mod"))
        open(os.path.join(tmp, "deps", "aom_probe_mod", "__init__.py"), "w").write("X = 7\n")
        open(os.path.join(tmp, "probe_tool.py"), "w").write(
            "import sys, aom_probe_mod\nprint('ARGS', sys.argv[1:], aom_probe_mod.X, __name__)\nsys.exit(3)\n")
        rc, out = runner.run(runner.tool_cmd(sys.executable, os.path.join(tmp, "deps"), tmp, "probe_tool.py", "a b",
                                             "--x"))
        check("launcher passes arguments, deps and the exit code", rc == 3 and "ARGS ['a b', '--x'] 7 __main__" in out,
              out.strip())
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def t_rig_guard():
    import numpy as np
    import import_gltf as I
    g = I.Gltf(DIP_GLB)
    jm = json.load(open(SAMPLES[0], encoding="utf-8"))["joints"]
    js = rigguard._skin_joints(g)
    A = rigguard._armature_space(g, g.world_rest(), js)
    own = {jm[g.nodes[k]["name"]]: A[k][:3, 3].copy() for k in js if g.nodes[k]["name"] in jm}
    tips = {"front_tip_L", "front_tip_R", "hind_tip_L", "hind_tip_R"}
    inv = {v: k for k, v in jm.items()}
    tmp = tempfile.mkdtemp(prefix="aom_rigguard_")
    try:
        out = os.path.join(tmp, "out.glb")

        def refused(heads, keep=(), want=""):
            try:
                rigguard.guard(HERE, DIP_GLB, out, heads, jm, keep)
                return False
            except ValueError as e:
                return want in str(e) and not os.path.exists(out)
        check("rig guard: the template's rest pose is refused", refused(own, want="still Dormin's"))
        moved = {k: v * 1.3 + np.array([0.4, -0.2, 0.1]) for k, v in own.items()}
        check("rig guard: moved and scaled as a whole, refused", refused(moved, want="as a whole"))
        part = {k: (v if inv[k] in ("chest", "head") else v + 0.5) for k, v in own.items()}
        check("rig guard: used joints at the template's named", refused(part, want="chest, head"))
        check("rig guard: a foot at the template's is used", refused(
            {k: (v if inv[k] in tips else v + 0.5) for k, v in own.items()}, keep=["front_tip_L"], want="front_tip_L"))
        dropped = rigguard.guard(HERE, DIP_GLB, out, {k: (v if inv[k] in tips else v + 0.5) for k, v in own.items()},
                                 jm)
        h = I.Gltf(out)
        W0, W1 = g.world_rest(), h.world_rest()
        n0 = {n.get("name"): i for i, n in enumerate(g.nodes)}
        n1 = {n.get("name"): i for i, n in enumerate(h.nodes)}
        rest = max(float(np.abs(W0[n0[k]] - W1[n1[k]]).max()) for k in n1)
        s0, s1 = g.j["skins"][0], h.j["skins"][0]
        nm0 = [g.nodes[k]["name"] for k in s0["joints"]]
        nm1 = [h.nodes[k]["name"] for k in s1["joints"]]
        ib0, ib1 = g.acc(s0["inverseBindMatrices"]), h.acc(s1["inverseBindMatrices"])
        ibm = all((ib1[i] == ib0[nm0.index(n)]).all() for i, n in enumerate(nm1))
        same = True
        m0 = next(n for n in g.nodes if "skin" in n)
        m1 = next(n for n in h.nodes if "skin" in n)
        for p0, p1 in zip(g.j["meshes"][m0["mesh"]]["primitives"], h.j["meshes"][m1["mesh"]]["primitives"]):
            w = g.acc(p0["attributes"]["WEIGHTS_0"])
            a = np.array(nm0)[g.acc(p0["attributes"]["JOINTS_0"])]
            b = np.array(nm1)[h.acc(p1["attributes"]["JOINTS_0"])]
            same &= bool(((a == b) | (w == 0)).all())
            for k in p0["attributes"]:
                if not k.startswith("JOINTS"):
                    same &= bool((g.acc(p0["attributes"][k]) == h.acc(p1["attributes"][k])).all())
        check("rig guard: the unused tips dropped, the rest reads the same", set(dropped) == tips and
              not (tips & set(n1)) and rest < 1e-6 and ibm and same, "%s; rest %.2g" % (dropped, rest))
        check("rig guard: the map loses their rows", not tips & set(rigguard.map_without({"joints": jm}, dropped)[
            "joints"]))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def t_rig(template):
    if not template:
        print("UNMEASURED: rig (no --template)")
        return
    bones = rig.rig_bones(HERE, template)
    names = [b["name"] for b in bones]
    roots = [b for b in bones if b["parent"] < 0]
    low = min(min(b["head"][2], b["tail"][2]) for b in bones)
    check("rig: 79 nodes, one root Bone_KOSI", len(bones) == 79 and len(roots) == 1 and names[0] == "Bone_KOSI")
    check("rig: the feet stand near Blender's ground", -0.5 < low < 2.0, "lowest %.2f" % low)
    check("rig: notes for the feet", "feet" in kinds.node_note("Bone_TUMASAKI_L"))


def compare_dirs(a, b):
    """[relative paths that differ or are on one side only]."""
    import filecmp

    def walk(d):
        return {os.path.relpath(os.path.join(r, f), d) for r, _, fs in os.walk(d) for f in fs}
    fa, fb = walk(a), walk(b)
    return sorted((fa ^ fb) | {p for p in fa & fb if not filecmp.cmp(os.path.join(a, p), os.path.join(b, p),
                                                                       shallow=False)})


def anb_gap(a, b):
    """The largest difference between two groups' motion values (decoded), and how many differ."""
    import encode_mod_assets as E
    worst, n = 0.0, 0
    d = os.path.join(a, "files", "anim")
    for f in sorted(os.listdir(d)):
        x, y = open(os.path.join(d, f), "rb").read(), open(os.path.join(b, "files", "anim", f), "rb").read()
        if x == y:
            continue
        (_, ta), (_, tb) = E.decode_anb(x), E.decode_anb(y)
        for (_, p), (_, q) in zip(ta, tb):
            for u, v in zip(p, q):
                for c, e in zip(u, v):
                    if c != e:
                        n, worst = n + 1, max(worst, abs(c - e))
    return worst, n


def cli_vs_button(group, template, py, deps, a):
    """The button's group against tools/import_gltf.py run by hand on the .glb and map the button wrote, with the
    button's Python (Blender's, Pillow on PYTHONPATH): byte for byte. Measured, not pass/fail: the same command with
    this Python (another numpy), and with --baseline the group the committed dip_fox.glb imports to."""
    mod = os.path.dirname(os.path.dirname(group))
    name = os.path.basename(group)
    args = [os.path.join(HERE, "import_gltf.py"), os.path.join(mod, "import", name + ".glb"), "--map",
            os.path.join(mod, "import", name + "_map.json"), "--template", template] + (
        ["--nico", a.nico] if a.nico else [])
    n = sum(len(fs) for _, _, fs in os.walk(group))
    for label, exe, env in (("Blender's Python", py, dict(os.environ, PYTHONPATH=deps)),
                            ("this Python", sys.executable, None)):
        cli = os.path.join(a.work, "cli_%d" % (exe == sys.executable), "groups", name)
        p = subprocess.run([exe] + args + ["--out", cli], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env)
        diff = compare_dirs(group, cli) if p.returncode == 0 else ["(the command line failed: exit %d)" % p.returncode]
        if exe == py:
            check("one button vs the command line (%s): the same group byte for byte" % label, not diff,
                  "%d files" % n if not diff else ", ".join(diff[:8]))
        else:
            gap = anb_gap(group, cli) if p.returncode == 0 and all(x.startswith("files" + os.sep + "anim") for x in
                                                                    diff) else None
            print("measure: the command line with %s: %s" % (label, "byte-identical" if not diff else (
                "%d motion files differ, largest value difference %.3g (%d values)" % ((len(diff),) + gap) if gap
                else ", ".join(diff[:8]))))
    if a.baseline:
        d = compare_dirs(group, a.baseline)
        print("measure: the group from Blender's re-export against the committed dip_fox.glb's: %s" % (
            "byte-identical" if not d else "%d of %d files differ: %s" % (len(d), n, ", ".join(d[:12]))))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--baseline", help="with --import: the group the committed dip_fox.glb imports to, to measure "
                                       "what Blender's re-export changes")
    ap.add_argument("--template", help="Dormin's template group (extract_mod_assets.py extract --group 136 "
                                       "--object DORMIN_P)")
    ap.add_argument("--nico")
    ap.add_argument("--blender")
    ap.add_argument("--work", help="with --blender: a scratch folder (Blender's user folder, the mod, the template)")
    ap.add_argument("--import", dest="do_import", action="store_true",
                    help="with --blender: the export-and-import button against the command line")
    a = ap.parse_args()
    t_kinds()
    t_maps()
    t_fur()
    t_guard()
    t_index()
    t_rims()
    t_launch()
    t_rig_guard()
    t_rig(a.template)
    t_ledges_and_report(a.template, a.nico)
    if a.blender:
        if not a.work:
            ap.error("--blender needs --work")
        import package_blender_addon as P
        z = P.build(os.path.join(a.work, "dist"))
        env = dict(os.environ, BLENDER_USER_RESOURCES=os.path.join(a.work, "blender_user"))
        cmd = [a.blender, "-b", "--factory-startup", "--python-exit-code", "2", "--python",
               os.path.join(HERE, "blender", "bg_check_aom_colossus.py"), "--", "--zip", z, "--work", a.work,
               "--tools", HERE] + (["--nico", a.nico] if a.nico else []) + (["--import"] if a.do_import else [])
        p = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        text = p.stdout.decode("utf-8", "replace")
        for line in text.splitlines():
            if line.startswith(("ok:", "FAIL:", "UNMEASURED", "BG_", "Traceback", "  File", "Error")) or \
                    "Error" in line[:40]:
                print("  [blender] " + line)
        if p.returncode != 0 or "BG_CHECK: PASS" not in text:
            FAILS.append("blender (exit %d)" % p.returncode)
            open(os.path.join(a.work, "bg_check.log"), "w", encoding="utf-8").write(text)
        tag = {ln.split(": ", 1)[0]: ln.split(": ", 1)[1] for ln in text.splitlines() if ln.startswith("BG_") and
               ": " in ln}
        if a.do_import and "BG_BUTTON_GROUP" in tag:
            cli_vs_button(tag["BG_BUTTON_GROUP"], tag["BG_TEMPLATE"], tag["BG_PYTHON"], tag["BG_DEPS"], a)
    print("CHECK_BLENDER_ADDON: %s" % ("PASS" if not FAILS else "FAIL (%s)" % ", ".join(FAILS)))
    return 2 if FAILS else 0


if __name__ == "__main__":
    sys.exit(main())

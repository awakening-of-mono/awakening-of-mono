"""Import from game and the separate collision mesh, checked inside Blender (background). Nothing is rendered.

    blender -b --factory-startup --python-exit-code 2 --python tools/blender/bg_check_game_import.py -- \
        --zip ZIP --work DIR --tools TOOLS_DIR --nico NICO.DAT --template DORMIN_GROUP_DIR [--out-mod DIR]

Run with BLENDER_USER_RESOURCES set to a folder of its own (tools/check_blender_addon.py does the same). Checks:
- the game's list holds the colossi by name; Phaedra imports with its armature, visible mesh, the Collision collection
  (surface-marked materials) and its full motion set as actions (the motion-def's records, groups 147-149 too), and the collision follows the visible mesh when posed;
- an area (Phaedra's arena group and the world's kirins_hill ground collision) imports with static collision;
- the export guard refuses the game's objects (the add-on before export, the importer on a raw export);
- dip_fox (the sample) with a low-poly collision of its own (one box a bone, parented to the bone, in a `Collision`
  collection) exports and imports, and the written collision read back is that mesh (--out-mod: the group is kept
  there for a game run).
Prints ok/FAIL lines and BG_GAME_IMPORT: PASS or FAIL.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys

import bpy

FAILS = []


def check(name, ok, detail=""):
    print("%s: %s%s" % ("ok" if ok else "FAIL", name, (" (%s)" % detail) if detail else ""), flush=True)
    if not ok:
        FAILS.append(name)


def args():
    a = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--zip", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--tools", required=True)
    ap.add_argument("--nico", required=True)
    ap.add_argument("--template", required=True)
    ap.add_argument("--out-mod")
    return ap.parse_args(a)


def clear():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    for c in list(bpy.data.collections):
        bpy.data.collections.remove(c)
    for a in list(bpy.data.actions):
        bpy.data.actions.remove(a)


def nearest_mean(src, dst):
    from mathutils.kdtree import KDTree
    kd = KDTree(len(dst))
    for i, p in enumerate(dst):
        kd.insert(p, i)
    kd.balance()
    d = [kd.find(p)[2] for p in src]
    return sum(d) / max(1, len(d)), max(d)


def evaluated_verts(ob):
    dg = bpy.context.evaluated_depsgraph_get()
    e = ob.evaluated_get(dg)
    me = e.to_mesh()
    out = [e.matrix_world @ v.co for v in me.vertices]
    e.to_mesh_clear()
    return out


def t_colossus(pkg):
    r = bpy.ops.aom.game_catalog()
    sc = bpy.context.scene
    sc.aom_game_kind = "colossus"
    names = [it.label for it in sc.aom_game_items]
    check("list: the colossi by name", r == {"FINISHED"} and "Phaedra" in names and len(names) == 17, str(names))
    sc.aom_game_search = "phae"
    check("list: the search narrows it", [it.label for it in sc.aom_game_items] == ["Phaedra"])
    # The dialog's Name field: a search over the chosen kind from the cached list, each with its line.
    G = pkg.core.gamedata
    cat = G.cached_catalog(pkg.gameops.catalog_path(bpy.context))

    class Op:
        kind = "colossus"
    got = pkg.gameops._name_search(Op(), bpy.context, "phae")
    check("name search: the colossi by real name, with a line each", [v for v, _ in got] == ["Phaedra"] and
          "kirin_A" in got[0][1] and G.cached_catalog(pkg.gameops.catalog_path(bpy.context)) is cat, str(got))
    Op.kind = "area"
    check("name search: areas by id", any(v == "2236" for v, _ in pkg.gameops._name_search(Op(), bpy.context, "")))
    try:
        r, err = bpy.ops.aom.import_from_game(kind="colossus", name="Phaedr"), ""
    except RuntimeError as e:  # an operator's error report raises in a script
        r, err = {"CANCELLED"}, str(e)
    check("name search: a name not in the list is refused, the nearest named", r == {"CANCELLED"} and
          'No colossus named "Phaedr"' in err and "Phaedra" in err, err.strip())
    r = bpy.ops.aom.import_from_game(kind="colossus", name="Phaedra", motions=True)
    root = bpy.data.collections.get("Phaedra (game)")
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    col = next((c for c in bpy.data.collections if c.name.startswith("Collision")), None)
    vis = [o for o in root.objects if o.type == "MESH"] if root else []
    cols = list(col.objects) if col else []
    body = next((o for o in cols if o.name.endswith("kirin_A_coli")), None)
    check("Phaedra: imported", r == {"FINISHED"} and root is not None and arm is not None and len(vis) == 1 and
          body is not None, "%s, %d visible, collision %s" % (r, len(vis), [o.name for o in cols]))
    if body is None:
        return None
    check("Phaedra: 27 bones, collision 1962 triangles", len(arm.data.bones) == 27 and len(body.data.polygons) == 1962,
          "%d bones, %d triangles" % (len(arm.data.bones), len(body.data.polygons)))
    kinds = sorted({m.get("aom_surface") for m in body.data.materials})
    climb = sum(1 for m in body.data.materials if m.get("aom_climb"))
    check("Phaedra: collision materials carry the surface marks", kinds and None not in kinds and climb > 0,
          "kinds %s, %d of %d climbable" % (kinds, climb, len(body.data.materials)))
    marked = all(x.get(pkg.core.gamedata.MARK) for x in [root, arm, arm.data, body, body.data] + list(
        body.data.materials) + vis)
    check("Phaedra: everything marked as the game's", marked)
    acts = [a for a in bpy.data.actions if a.get(pkg.core.gamedata.MARK)]
    names = {a.name for a in acts}
    check("Phaedra: her full motion set as actions (75, the fight's from groups 147-149 too)", len(acts) == 75 and
          "game_phaedra_atack_leg_r_a" in names and "game_phaedra_death_loop" in names, "%d" % len(acts))
    # The collision follows the visible mesh: nearest distances at rest and in a pose of each motion.
    rest = nearest_mean(evaluated_verts(body), evaluated_verts(vis[0]))
    worst = rest
    for act in acts:
        arm.animation_data_create()
        arm.animation_data.action = act
        f0, f1 = act.frame_range
        bpy.context.scene.frame_set(int((f0 + f1) / 2))
        worst = max(worst, nearest_mean(evaluated_verts(body), evaluated_verts(vis[0])))
    arm.animation_data.action = None
    bpy.context.scene.frame_set(1)
    check("Phaedra: posed by its motions, the collision stays on the visible mesh",
          worst[0] < 3 * rest[0] + 0.05, "mean/max at rest %.3f/%.3f, worst posed %.3f/%.3f" % (rest + worst))
    return arm


def attr_roundtrip(name, a):
    """Every collision triangle of an imported colossus: its material's marks in Blender, read by the importer
    (material_settings, check_settings, attr_word) as a glTF material's extras, give back the triangle's own word;
    and how many words the kind and the advanced fields alone (no whole word) give back."""
    if a.tools not in sys.path:
        sys.path.insert(0, a.tools)
    import import_gltf as I
    root = bpy.data.collections.get("%s (game)" % name)
    tris = exact = fields_only = 0
    words, words_fields = set(), set()
    bad = []
    for ob in root.all_objects:
        if ob.type != "MESH" or not ob.name.split("_A_")[-1].replace(".001", "").endswith(("coli", "col")):
            continue
        per_mat = []
        for slot in ob.material_slots:
            m = slot.material
            ex = {k: m[k] for k in m.keys() if k.startswith("aom_") and not k.startswith("aom_game")}
            want = int(m["aom_game_attribute"], 16)
            st, _ = I.material_settings({"name": m.name, "extras": ex}, {}, "skin")
            I.check_settings(m.name, st)
            ex2 = {k: v for k, v in ex.items() if k != "aom_attribute"}
            st2, _ = I.material_settings({"name": m.name, "extras": ex2}, {}, "skin")
            I.check_settings(m.name, st2)
            per_mat.append((want, I.attr_word(st), I.attr_word(st2)))
            words.add(want)
            if I.attr_word(st2) == want:
                words_fields.add(want)
        for p in ob.data.polygons:
            want, got, got2 = per_mat[p.material_index]
            tris += 1
            exact += got == want
            fields_only += got2 == want
            if got != want and len(bad) < 3:
                bad.append("%s: 0x%x -> 0x%x" % (ob.name, want, got))
    check("%s: every collision triangle's attribute comes back through the importer from its marks" % name,
          tris > 0 and exact == tris, "%d/%d triangles, %d words; %s" % (exact, tris, len(words), bad))
    print("info: %s: the kind and fields alone give back %d of %d words (%d of %d triangles); the rest need the whole "
          "word (PARTS body regions, CAMERA, EVENT, weak bits)" % (name, len(words_fields), len(words), fields_only,
                                                                    tris), flush=True)


def t_guard(pkg, arm, a):
    ops = pkg.ops
    try:
        ops.prepare_export(bpy.context, arm, os.path.join(a.work, "phaedra.glb"), {"joints": {}})
        check("guard: the export of the game's model is refused", False, "exported")
    except RuntimeError as e:
        check("guard: the export of the game's model is refused", "game's own data" in str(e), str(e)[:120])
    raw = os.path.join(a.work, "raw_phaedra.glb")
    ops.export_glb(bpy.context, arm, raw)
    j = pkg.core.glb.read_glb(raw)[0]
    check("guard: a raw export carries the mark", bool(pkg.core.gamedata.marked_in_glb(j)))
    tpl = a.template
    p = subprocess.run(pkg.core.runner.tool_cmd(sys.executable, pkg.props.deps_dir(), a.tools, "import_gltf.py", raw,
                                                "--map", os.path.join(os.path.dirname(a.tools), "mods_examples",
                                                                      "dip_fox", "import", "dip_fox_map.json"),
                                                "--template", tpl, "--out", os.path.join(a.work, "x"), "--dry-run"),
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    out = p.stdout.decode("utf-8", "replace")
    check("guard: the importer refuses it too", p.returncode != 0 and "game's own data" in out, out.strip()[-160:])
    os.remove(raw)


def t_area(pkg):
    for name, want_vis in (("2236", True), ("world_kirins_hill", False)):
        r = bpy.ops.aom.import_from_game(kind="area", name=name, textures=want_vis)
        root = next((c for c in bpy.data.collections if c.get("aom_game_id") == name), None)
        cols = [o for c in (root.children if root else []) for o in c.objects]
        vis = [o for o in (root.objects if root else []) if o.type == "MESH"]
        static = all("aom_slip" in m for o in cols for m in o.data.materials)
        tris = sum(len(o.data.polygons) for o in cols)
        check("area %s: imported with its collision" % name, r == {"FINISHED"} and cols and static and
              (bool(vis) == want_vis), "%d collision meshes, %d triangles, %d visible" % (len(cols), tris, len(vis)))


def collision_boxes(arm, vis, coll):
    """One box a bone around the visible vertices weighted most to it, parented to the bone: a low-poly collision."""
    import bmesh
    from mathutils import Matrix, Vector
    groups = {g.index: g.name for g in vis.vertex_groups}
    pts = {}
    for v in vis.data.vertices:
        if not v.groups:
            continue
        g = max(v.groups, key=lambda x: x.weight)
        pts.setdefault(groups[g.group], []).append(vis.matrix_world @ v.co)
    mat = bpy.data.materials.new("fur_climb_collision")
    mat["aom_surface"], mat["aom_climb"] = "fur", True
    n = 0
    for bone, ps in sorted(pts.items()):
        if len(ps) < 8 or bone not in arm.data.bones:
            continue
        bm_ = arm.matrix_world @ arm.data.bones[bone].matrix_local
        inv = bm_.inverted()
        loc = [inv @ p for p in ps]
        lo = Vector([min(p[k] for p in loc) for k in range(3)])
        hi = Vector([max(p[k] for p in loc) for k in range(3)])
        me = bpy.data.meshes.new("col_" + bone)
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        for v in bm.verts:
            v.co = Vector([lo[k] + (v.co[k] + 0.5) * (hi[k] - lo[k]) for k in range(3)])
        bmesh.ops.triangulate(bm, faces=bm.faces[:])
        bm.to_mesh(me)
        bm.free()
        me.materials.append(mat)
        ob = bpy.data.objects.new("col_" + bone, me)
        coll.objects.link(ob)
        ob.parent = arm
        ob.parent_type = "BONE"
        ob.parent_bone = bone
        ob.matrix_world = bm_  # the box's local frame is the bone's
        n += 1
    return n


def t_separate(pkg, a):
    clear()
    dip = os.path.join(os.path.dirname(a.tools), "mods_examples", "dip_fox", "import")
    bpy.ops.import_scene.gltf(filepath=os.path.join(dip, "dip_fox.glb"), disable_bone_shape=True)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    vis = next(o for o in bpy.data.objects if o.type == "MESH" and o.find_armature() == arm)
    coll = bpy.data.collections.new("Collision")
    bpy.context.scene.collection.children.link(coll)
    bpy.context.view_layer.update()
    n = collision_boxes(arm, vis, coll)
    bpy.context.view_layer.update()
    want = 12 * n
    check("dip_fox: a collision of %d boxes made" % n, n >= 8)
    m = json.load(open(os.path.join(dip, "dip_fox_map.json"), encoding="utf-8"))
    glb_path = os.path.join(a.work, "dip_fox_col.glb")
    lines, dropped = pkg.ops.prepare_export(bpy.context, arm, glb_path, m)
    j = pkg.core.glb.read_glb(glb_path)[0]
    ncol = sum(1 for nd in j["nodes"] if (nd.get("extras") or {}).get("aom_collision"))
    check("dip_fox: the export marks the collision nodes", ncol == n, "%d of %d; %s" % (ncol, n, lines))
    mp = os.path.join(a.work, "dip_fox_map.json")
    json.dump(m, open(mp, "w", encoding="utf-8"))
    out = a.out_mod or os.path.join(a.work, "groups", "dip_fox")
    rep = os.path.join(a.work, "dip_fox_col_report.json")
    p = subprocess.run(pkg.core.runner.tool_cmd(sys.executable, pkg.props.deps_dir(), a.tools, "import_gltf.py",
                                                glb_path, "--map", mp, "--template", a.template, "--out", out,
                                                "--nico", a.nico, "--report", rep),
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    text = p.stdout.decode("utf-8", "replace")
    for ln in text.splitlines():
        if ln.startswith(("verify:", "collision", "VERIFY_VERDICT", "IMPORT_VERDICT", "error")):
            print("  [import] " + ln)
    r = json.load(open(rep, encoding="utf-8"))
    check("dip_fox: the import passes", p.returncode == 0, "exit %d %s" % (p.returncode, r.get("error")))
    check("dip_fox: the collision is the collision mesh", (r.get("collision_mesh") or {}).get("triangles") == want and
          "verify: collision read back: %d triangles (the collision mesh has %d)" % (want, want) in text and
          "PASS" in [ln for ln in text.splitlines() if ln.startswith("verify: collision read back")][0],
          str(r.get("collision_mesh", {}).get("triangles")))
    sys.path.insert(0, a.tools)
    import read_game_assets as RG
    d = RG.decode_clb(open(os.path.join(out, "files", m["files"]["clb"]), "rb").read())
    kinds = {RG.skin_kind(d["attrs"][t[3]])["surface"] for t in d["tris"]}
    climb = all(RG.skin_kind(d["attrs"][t[3]])["climb"] for t in d["tris"])
    check("dip_fox: read back, %d triangles, every one climbable fur" % want, len(d["tris"]) == want and
          kinds == {"fur"} and climb, "%d triangles, kinds %s" % (len(d["tris"]), kinds))
    print("BG_COLLISION_GROUP: %s" % out)


def main():
    a = args()
    bpy.ops.extensions.package_install_files(filepath=a.zip, repo="user_default", enable_on_install=True)
    mod_name = next((m for m in sys.modules if m.endswith(".aom_colossus") and m.startswith("bl_ext.")), None)
    check("the extension installs and enables", mod_name is not None and hasattr(bpy.ops.aom, "import_from_game"))
    if mod_name is None:
        return
    pkg = sys.modules[mod_name]
    p = bpy.context.preferences.addons[mod_name].preferences
    p.tools_dir, p.nico = a.tools, a.nico
    p.work_dir = os.path.join(a.work, "aom_colossus")
    p.textures_dir = os.path.join(a.work, "game_textures")
    p.assets_dir = os.path.join(a.work, "game_assets")
    r = bpy.ops.aom.install_pillow()
    check("Install Pillow and xxhash (the preferences button)", r == {"FINISHED"}, p.pillow_status)
    clear()
    arm = t_colossus(pkg)
    if arm is not None:
        attr_roundtrip("Phaedra", a)
        r = bpy.ops.aom.import_from_game(kind="colossus", name="Valus", motions=False, textures=False)
        check("Valus: imported", r == {"FINISHED"})
        attr_roundtrip("Valus", a)
        t_guard(pkg, arm, a)
    t_area(pkg)
    t_separate(pkg, a)
    print("BG_GAME_IMPORT: %s" % ("PASS" if not FAILS else "FAIL (%s)" % ", ".join(FAILS)), flush=True)


try:
    main()
except Exception:  # noqa: BLE001 - the check's verdict line must come out
    import traceback
    traceback.print_exc()
    FAILS.append("exception")
    print("BG_GAME_IMPORT: FAIL (exception)", flush=True)
if FAILS:
    sys.exit(2)

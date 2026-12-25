"""The add-on checked inside Blender (background). Run by tools/check_blender_addon.py --blender, which gives this
Blender a user folder of its own (BLENDER_USER_RESOURCES) so nothing of the user's Blender setup is touched.

    blender -b --factory-startup --python-exit-code 2 --python tools/blender/bg_check_aom_colossus.py -- \
        --zip ZIP --work DIR --tools TOOLS_DIR [--nico NICO.DAT] [--import]

Prints ok/FAIL lines and BG_CHECK: PASS or FAIL.
"""
import argparse
import glob
import json
import os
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
    ap.add_argument("--nico")
    ap.add_argument("--import", dest="do_import", action="store_true")
    return ap.parse_args(a)


def install(zip_path):
    """The zip installed as a user would (Install from Disk) into this Blender's own user folder, and enabled."""
    bpy.ops.extensions.package_install_files(filepath=zip_path, repo="user_default", enable_on_install=True)
    mod = next((m for m in sys.modules if m.endswith(".aom_colossus") and m.startswith("bl_ext.")), None)
    check("the extension installs and enables", mod is not None and hasattr(bpy.ops.aom, "export_import"), str(mod))
    return mod


def skin_box(rig_ob, bones):
    """A small box parented to the rig, its eight corners weighted to `bones` in turn (an armature modifier)."""
    import bmesh
    me = bpy.data.meshes.new("guard_box")
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=2.0)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new("guard_box", me)
    bpy.context.collection.objects.link(ob)
    ob.parent = rig_ob
    ob.modifiers.new("arm", "ARMATURE").object = rig_ob
    for i, v in enumerate(me.vertices):
        g = ob.vertex_groups.get(bones[i % len(bones)]) or ob.vertex_groups.new(name=bones[i % len(bones)])
        g.add([v.index], 1.0, "REPLACE")
    return ob


def rig_guard(pkg, rig_ob, tmp):
    """The template rig exported: refused at Dormin's rest pose (as built, and moved as a whole); once the weighted
    bones are fitted, the export holds them and leaves out every other bone still at Dormin's pose."""
    os.makedirs(tmp, exist_ok=True)
    used = ["Bone_KOSI", "Bone_HARA", "Bone_TUMASAKI_L", "Bone_TUMASAKI_R", "Bone_HAND_B_L", "Bone_HAND_B_R"]
    used = [b for b in used if b in rig_ob.data.bones]
    box = skin_box(rig_ob, used)
    ctx = bpy.context
    ctx.view_layer.objects.active = rig_ob
    out = os.path.join(tmp, "rig_guard.glb")

    def export():
        try:
            lines, dropped = pkg.ops.prepare_export(ctx, rig_ob, out)
            return None, dropped
        except ValueError as e:
            return str(e), None

    def edit(fn):
        ctx.view_layer.objects.active = rig_ob
        bpy.ops.object.mode_set(mode="EDIT")
        for e in rig_ob.data.edit_bones:
            fn(e)
        bpy.ops.object.mode_set(mode="OBJECT")
    if os.path.exists(out):
        os.remove(out)
    err, _ = export()
    check("rig guard: Dormin's unmodified rest pose is refused", err is not None and "still Dormin's" in err and
          not os.path.exists(out), str(err))
    edit(lambda e: (setattr(e, "head", e.head * 1.5 + pkg_vec(0.3)), setattr(e, "tail", e.tail * 1.5 + pkg_vec(0.3))))
    err, _ = export()
    check("rig guard: moved and scaled as a whole, still refused", err is not None and "as a whole" in err, str(err))
    edit(lambda e: (setattr(e, "head", (e.head - pkg_vec(0.3)) / 1.5), setattr(e, "tail", (e.tail - pkg_vec(0.3)) / 1.5)))
    edit(lambda e: e.name in used[:2] and (setattr(e, "head", e.head + pkg_vec(0.25)), setattr(e, "tail", e.tail + pkg_vec(0.25))))
    err, _ = export()
    check("rig guard: weighted bones left at Dormin's are named", err is not None and "Bone_TUMASAKI_L" in err and
          "Bone_KOSI" not in err, str(err))
    edit(lambda e: e.name in used[2:] and (setattr(e, "head", e.head + pkg_vec(0.25)), setattr(e, "tail", e.tail + pkg_vec(0.25))))
    err, dropped = export()
    j, _ = pkg.core.glb.read_glb(out) if err is None else ({}, None)
    names = {n.get("name") for n in j.get("nodes", [])}
    check("rig guard: fitted, the export holds only the fitted bones", err is None and set(used) <= names and
          len(dropped) == len(rig_ob.data.bones) - len(used) and not (names & set(dropped)),
          "%s; %s dropped" % (err, len(dropped or ())))
    bpy.data.objects.remove(box)


def pkg_vec(d):
    from mathutils import Vector
    return Vector((d, d * 0.5, d * 0.25))


SLOW = ("import sys, time\n"
        "n = int(sys.argv[1])\n"
        "for i in range(n):\n"
        "    print('step: Fake work', flush=True)\n"
        "    print('progress: %d/%d' % (i, n), flush=True)\n"
        "    print('line %d' % i, flush=True)\n"
        "    time.sleep(0.2)\n"
        "sys.exit(int(sys.argv[2]))\n")


def t_bundled(pkg, p, a):
    """The tools bundled in the zip: used when no Tools folder is set, and they run (the slot table; the game's list
    from NICO.DAT when given); none of the zip's files is game data."""
    import zipfile
    R = pkg.core.runner
    keep = p.tools_dir
    p.tools_dir = ""
    td = pkg.props.tools_dir()
    bundled = pkg.props.tools_bundled() and not pkg.props.tools_problem(td)
    rc, out = R.run(R.slots_cmd(sys.executable, pkg.props.deps_dir(), td), timeout=300)
    slots_ok = rc == 0 and '"add_tentacle"' in out
    listed = "no NICO.DAT"
    if a.nico:
        cache = os.path.join(a.work, "bundled_assets")
        rc2, out2 = R.run(pkg.core.gamedata.list_cmd(sys.executable, pkg.props.deps_dir(), td, a.nico,
                                                     os.path.join(cache, "catalog.json")), timeout=900)
        listed = "exit %d, %s" % (rc2, "Phaedra" in out2)
        slots_ok = slots_ok and rc2 == 0 and "Phaedra" in out2
    p.tools_dir = keep
    zf = zipfile.ZipFile(a.zip)
    names = zf.namelist()
    exts = {os.path.splitext(n)[1] for n in names}
    check("bundled tools: used with no Tools folder set, and they run", bundled and slots_ok,
          "%s; slots exit %d; list %s" % (td, rc, listed))
    check("the zip holds code only (.py .toml .md .txt), the tools among it", exts <= {".py", ".toml", ".md", ".txt"}
          and "tools/import_gltf.py" in names and "tools/read_game_assets.py" in names, ", ".join(sorted(exts)))


def t_jobs(pkg, a):
    """The background job runner on a fake slow tool: progress read as it runs while Blender keeps going (each poll
    returns at once), the cancel path, a failure's log, and success through the operator's done()."""
    import subprocess
    import time
    J, R = pkg.core.jobs, pkg.jobrun
    py = sys.executable
    done = []
    job = J.Job("Fake", [("one", [py, "-c", SLOW, "10", "0"]), ("two", [py, "-c", SLOW, "3", "0"])],
                R.log_path("bgcheck"))
    R.start(bpy.context, job, lambda ctx, j: done.append(1) or "fake done")
    worst, seen = 0.0, set()
    t0 = time.time()
    while R.tick(bpy.context):
        t = time.time()
        R.tick(bpy.context)
        worst = max(worst, time.time() - t)
        if job.total_n:
            seen.add((job.step_text, job.done_n))
        time.sleep(0.05)
    check("jobs: a slow tool runs in the background; each poll returns well under 0.2 s, progress read as it goes",
          worst < 0.2 and len(seen) >= 5 and done == [1] and R.LAST["ok"] and R.LAST["message"] == "fake done"
          and time.time() - t0 > 2.0, "worst poll %.4f s, %d progress points, %s" % (worst, len(seen), R.LAST))
    job = J.Job("Fake", [("one", [py, "-c", SLOW, "100", "0"])], R.log_path("bgcheck"))
    R.start(bpy.context, job, lambda ctx, j: "never")
    for _ in range(8):
        R.tick(bpy.context)
        time.sleep(0.1)
    proc = job.proc
    bpy.ops.aom.job_cancel()
    t = time.time()
    while R.tick(bpy.context):
        time.sleep(0.05)
    check("jobs: Cancel ends the tool's process and says so", proc.poll() is not None and R.LAST["cancelled"] and
          not R.LAST["ok"] and time.time() - t < 6 and R.CURRENT is None, "%s, exit %s" % (R.LAST, proc.poll()))
    job = J.Job("Fake", [("one", [py, "-c", SLOW, "2", "3"]), ("never", [py, "-c", SLOW, "1", "0"])],
                R.log_path("bgcheck"))
    R.start(bpy.context, job, lambda ctx, j: "never")
    while R.tick(bpy.context):
        time.sleep(0.05)
    txt = bpy.data.texts.get(R.LOG_TEXT)
    check("jobs: a failure names its step and exit, its whole log in a text block", not R.LAST["ok"] and
          "one failed (exit 3)" in R.LAST["message"] and txt is not None and "line 1" in txt.as_string() and
          job.index == 0, R.LAST["message"])
    R.start(bpy.context, J.Job("Fake", [("one", [py, "-c", SLOW, "50", "0"])], R.log_path("bgcheck")), None)
    try:
        R.start(bpy.context, J.Job("Fake 2", [("x", [py, "-c", "pass"])], R.log_path("bgcheck2")), None)
        second = "started"
    except RuntimeError as e:
        second = str(e)
    R.CURRENT.cancel()
    while R.tick(bpy.context):
        time.sleep(0.05)
    check("jobs: one at a time", second.startswith("Fake is still running"), second)
    del subprocess


class Lay:  # stands in for a panel's layout: every call returns another, so the draw runs end to end
    calls = []

    def __getattr__(self, name):
        def f(*args, **kw):
            Lay.calls.append((name, args, kw))
            return Lay()
        return f


def panel_draw(cls, context):
    """cls.draw on the stand-in layout. -> its labels' texts."""
    Lay.calls = []

    class Panel:
        layout = Lay()
    cls.draw(Panel(), context)
    return " | ".join(str(c[2].get("text", "")) for c in Lay.calls if c[0] == "label")


def t_chains(pkg, arm, st, a, panel_draw):
    """A chain set in the bone panel (the pose bone) and one as an edit bone's own custom property: both leave the
    add-on's export as their joints' extras aom_chain, and the export-and-import button's import writes them into the
    report and the group's "chains"."""
    pb = arm.pose.bones["tail_01"]
    pb.aom_chain_on = True
    pb.aom_chain_to = "tail_04"
    pb.aom_chain_nodes = 5
    pb.aom_chain_stiffness = 0.5
    pb.aom_chain_gravity = 2.0
    want1 = {"to": "tail_04", "nodes": 5, "stiffness": 0.5, "gravity": 2.0}
    check("chains: the bone panel writes the pose bone's aom_chain", pb["aom_chain"].to_dict() == want1,
          str(pb["aom_chain"].to_dict()))
    pb.aom_chain_gravity = -1.0
    check("chains: a value set back to -1 leaves the property", "gravity" not in pb["aom_chain"])
    pb.aom_chain_gravity = 2.0
    want2 = {"to": "tail_07", "colliders": [{"from": "hips", "to": "spine", "radius": 0.8}]}
    arm.data.bones["tail_05"]["aom_chain"] = want2
    bpy.context.view_layer.objects.active = arm
    arm.data.bones.active = arm.data.bones["tail_01"]
    texts = panel_draw(pkg.ui.AOM_PT_bone_chain, bpy.context)
    check("chains: the bone panel draws", "Pick the run's last bone" not in texts and "not below" not in texts, texts)
    tmp = os.path.join(a.work, "export_check")
    out = os.path.join(tmp, "chains.glb")
    pkg.ops.export_glb(bpy.context, arm, out)
    j, _ = pkg.core.glb.read_glb(out)
    ex = {n["name"]: (n.get("extras") or {}).get("aom_chain") for n in j["nodes"]}
    check("chains: the export carries both as the joints' extras (Blender %s)" % bpy.app.version_string,
          ex.get("tail_01") == want1 and ex.get("tail_05") == want2 and
          sum(1 for v in ex.values() if v is not None) == 2, str({k: v for k, v in ex.items() if v}))
    keep = st.mod_dir
    mod_dir = os.path.join(a.work, "mod_chains")
    st.mod_dir = mod_dir
    r = bpy.ops.aom.export_import(dry_run=False)
    rep = json.load(open(st.report_path, encoding="utf-8"))
    grp = json.load(open(os.path.join(mod_dir, "groups", "dip_fox", "group.json"), encoding="utf-8"))
    ch = rep.get("chains") or []
    by = {c["from"]: c for c in ch}
    print("BG_CHAINS: %s" % json.dumps(ch), flush=True)
    print("BG_GROUP_CHAINS: %s" % json.dumps(grp.get("chains")), flush=True)
    ok = (r == {"FINISHED"} and rep["exit"] == 0 and len(ch) == 2 and
          any(c.get("nodes") == 5 and c.get("stiffness") == 0.5 and c.get("gravity") == 2.0 and "colliders" not in c
              for c in ch) and
          any(len(c.get("colliders", [])) == 1 and c["colliders"][0]["radius"] == 0.8 and "nodes" not in c for c in ch)
          and grp.get("chains") and all(v == ch for v in grp["chains"].values()))
    check("chains: the button's import reads both into the report and the group's chains", ok,
          "%s; group %s" % (by, grp.get("chains")))
    st.mod_dir = keep
    pb.aom_chain_on = False
    del arm.data.bones["tail_05"]["aom_chain"]
    pkg.ops.export_glb(bpy.context, arm, out)
    j, _ = pkg.core.glb.read_glb(out)
    check("chains: unticked, the export carries none", not any("aom_chain" in (n.get("extras") or {})
                                                                for n in j["nodes"]))


def t_weak_texture(pkg, arm, st, a):
    """A material's Weak-point glow ticked in the material panel: the export carries it as the material's extras
    aom_weak_texture, and the export-and-import button's import writes the material's texture into the report and the
    group's "weak_textures" for its weak point."""
    m = bpy.data.materials["sigil_back"]
    m.aom_weak_texture = True
    check("weak texture: the panel writes the custom property", m.get("aom_weak_texture") is True, str(dict(m.items())))
    tmp = os.path.join(a.work, "export_check")
    out = os.path.join(tmp, "weak.glb")
    pkg.ops.export_glb(bpy.context, arm, out)
    j, _ = pkg.core.glb.read_glb(out)
    ex = {mm["name"]: (mm.get("extras") or {}).get("aom_weak_texture") for mm in j["materials"]}
    check("weak texture: the export carries it as the material's extras (Blender %s)" % bpy.app.version_string,
          ex.get("sigil_back") is True and sum(1 for v in ex.values() if v) == 1, str(ex))
    keep = st.mod_dir
    mod_dir = os.path.join(a.work, "mod_weak")
    st.mod_dir = mod_dir
    r = bpy.ops.aom.export_import(dry_run=False)
    rep = json.load(open(st.report_path, encoding="utf-8"))
    grp = json.load(open(os.path.join(mod_dir, "groups", "dip_fox", "group.json"), encoding="utf-8"))
    print("BG_WEAK_TEXTURES: %s" % json.dumps(rep.get("weak_textures")), flush=True)
    print("BG_GROUP_WEAK_TEXTURES: %s" % json.dumps(grp.get("weak_textures")), flush=True)
    want = {"1": ["weak_point_icon_01"]}
    check("weak texture: the button's import writes point 1's texture into the report and the group",
          r == {"FINISHED"} and rep["exit"] == 0 and rep.get("weak_textures") == want and
          grp.get("weak_textures") and all(v == want for v in grp["weak_textures"].values()),
          "%s; group %s" % (rep.get("weak_textures"), grp.get("weak_textures")))
    st.mod_dir = keep
    m.aom_weak_texture = False
    check("weak texture: unticked, the property is gone", "aom_weak_texture" not in m.keys())


def _said(call):
    """(what the call returns, what Blender's status message says)."""
    import tempfile
    sys.stdout.flush()
    keep = os.dup(1)
    with tempfile.TemporaryFile() as f:
        os.dup2(f.fileno(), 1)
        try:
            r = call()
        finally:
            sys.stdout.flush()
            os.dup2(keep, 1)
            os.close(keep)
        f.seek(0)
        return r, f.read().decode("utf-8", "replace").strip()


def t_grip_rim(pkg, a):
    """Make the lower half grippable, judged by the add-on's own ledge rule."""
    rule = pkg.core.ledges.load_rule(a.tools)
    armor = bpy.data.materials.new("rimtest_armor")
    armor["aom_surface"] = "armor"
    fur = bpy.data.materials.new("rimtest_fur")
    fur["aom_surface"] = "fur"
    P = [(0, 0, 0), (4, 0, 0), (4, 3, 0), (0, 3, 0), (0, 0, 1), (4, 0, 1), (4, 3, 1), (0, 3, 1),
         (-2, -2, 0), (6, -2, 0), (6, 5, 0), (-2, 5, 0)]
    walls = [(0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    top, floor = (4, 5, 6, 7), [(8, 9, 1, 0), (9, 10, 2, 1), (10, 11, 3, 2), (11, 8, 0, 3)]

    def tri(q, flip=False):
        return [(q[0], q[1], q[3]), (q[1], q[2], q[3])] if flip else [(q[0], q[1], q[2]), (q[0], q[2], q[3])]

    def model(name, verts, faces, mats):
        me = bpy.data.meshes.new(name)
        me.from_pydata(verts, [], faces)
        for m in (armor, fur):
            me.materials.append(m)
        me.polygons.foreach_set("material_index", mats)
        ob = bpy.data.objects.new(name, me)
        bpy.context.collection.objects.link(ob)
        return ob

    def edit(ob, pick):
        """ob alone in Edit Mode with the picked faces selected."""
        import bmesh
        for o in bpy.context.view_layer.objects:
            o.select_set(False)
        bpy.context.view_layer.objects.active = ob
        ob.select_set(True)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_mode(type="FACE")
        bm = bmesh.from_edit_mesh(ob.data)
        for f in bm.faces:
            f.select_set(False)
        for f in bm.faces:
            if pick(f):
                f.select_set(True)
        bm.select_flush_mode()
        bmesh.update_edit_mesh(ob.data)

    def press(ob, pick):
        edit(ob, pick)
        r = _said(lambda: bpy.ops.aom.grip_rim())
        bpy.ops.object.mode_set(mode="OBJECT")
        return r

    def found(ob, scale=1.0):
        """(ledges, reachable ones, grippable stone faces) by the add-on's rule."""
        me = ob.data
        me.calc_loop_triangles()
        mw = ob.matrix_world
        v = [mw @ x.co for x in me.vertices]
        clim = [pkg.ops._surface(ob.material_slots[t.material_index].material, None)[1] for t in me.loop_triangles]
        e = pkg.core.ledges.find([(p.x * scale, p.z * scale, -p.y * scale) for p in v],
                                 [tuple(t.vertices) for t in me.loop_triangles], clim, rule)
        grips = sum(1 for p in me.polygons if ob.material_slots[p.material_index].material.name.endswith("_grip"))
        return len(e), sum(1 for x in e if x[2]), grips

    def plate(name, cut):
        w = [t for k, q in enumerate(walls) for t in cut(k, q)]
        f = w + [top] + floor
        return model(name, P, f, [0] * (len(w) + 1) + [1] * 4)
    is_wall = lambda f: f.material_index == 0 and abs(f.normal.z) < 0.5  # noqa: E731
    quads = plate("rim_quads", lambda k, q: [q])
    before = found(quads)
    r, said = press(quads, is_wall)
    want = found(quads)
    check("grip rim: four-sided walls: no ledge reachable before, every one after",
          before == (4, 0, 0) and want == (4, 4, 4) and r == {"FINISHED"}, "%s -> %s; %s" % (before, want, said))
    tris = plate("rim_tris", lambda k, q: tri(q, k % 2 == 1))
    r, said = press(tris, is_wall)
    check("grip rim: the same walls as triangles give the same", found(tris) == want and r == {"FINISHED"} and
          "4 lower triangles" in said, "%s; %s" % (found(tris), said))
    r, said = press(tris, is_wall)
    check("grip rim: pressed again it changes nothing and says so", found(tris) == want and r == {"CANCELLED"} and
          "grippable already" in said, said)
    r, said = press(tris, lambda f: is_wall(f) and not tris.data.materials[f.material_index].name.endswith("_grip"))
    check("grip rim: upper halves alone, their lower halves done, stay", found(tris) == want and
          r == {"CANCELLED"} and "grippable already" in said, said)
    soup = [t for k, q in enumerate(walls) for t in tri(q, k == 2)] + tri(top) + [t for q in floor for t in tri(q)]
    loose = model("rim_loose", [P[i] for t in soup for i in t], [(k, k + 1, k + 2) for k in range(0, 3 * len(soup), 3)],
                  [0] * 10 + [1] * 8)
    r, said = press(loose, lambda f: True)
    check("grip rim: triangles with corners of their own, everything selected: the walls only", found(loose) == want and
          "2 with no lower half (level), 8 grippable already" in said, "%s; %s" % (found(loose), said))
    lone = plate("rim_lone", lambda k, q: tri(q))
    r, said = press(lone, lambda f: f.index == 0)
    check("grip rim: a triangle with no partner is left alone and named", found(lone) == (4, 0, 0) and
          r == {"CANCELLED"} and "1 with no second triangle" in said, "%s; %s" % (found(lone), said))
    r, said = press(lone, lambda f: f.index in (0, 1, 2))
    check("grip rim: a wall and a triangle with no partner: the wall made, the triangle named",
          found(lone)[2] == 1 and "1 lower triangle made" in said and "1 with no second triangle" in said,
          "%s; %s" % (found(lone), said))

    # Undo, as the button's own step.
    for name, cut in (("four-sided", lambda k, q: [q]), ("triangles", lambda k, q: tri(q))):
        plate("rim_undo_" + name, cut)
        edit(bpy.data.objects["rim_undo_" + name], is_wall)
        n = len(bpy.data.objects["rim_undo_" + name].data.polygons)
        bpy.ops.ed.undo_push(message="before")
        _said(lambda: bpy.ops.aom.grip_rim("EXEC_DEFAULT", True))
        bpy.context.active_object.update_from_editmode()
        mid = found(bpy.context.active_object)
        _said(lambda: bpy.ops.ed.undo())
        ob = bpy.data.objects["rim_undo_" + name]
        if bpy.context.mode == "EDIT_MESH":
            bpy.ops.object.mode_set(mode="OBJECT")
        check("grip rim: one undo takes it back (%s)" % name, mid == want and found(ob) == (4, 0, 0) and
              len(ob.data.polygons) == n, "%s -> %s, slots %s" % (mid, found(ob), [s.name for s in ob.material_slots]))

    shipped = glob.glob(os.path.join(os.path.dirname(os.path.abspath(a.tools)), "mods_examples", "*", "import",
                                     "fox_colossus.glb"))
    if not shipped:
        print("skipped: grip rim on the Stone Fox (no fox_colossus.glb in mods_examples)", flush=True)
        for o in [o for o in bpy.data.objects if o.name.startswith("rim_")]:
            bpy.data.objects.remove(o)
        return
    # The Stone Fox as it ships, its grippable halves made plain stone again, then the button on all its plates.
    old = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=shipped[0])
    new = [o for o in bpy.data.objects if o not in old]
    fox = max((o for o in new if o.type == "MESH"), key=lambda o: len(o.data.polygons))
    names = [s.material.name for s in fox.material_slots]
    plain, grip = names.index("armor_plates"), names.index("armor_grip")
    ships = found(fox, 0.26)
    made = {p.index for p in fox.data.polygons if p.material_index == grip}
    for i in made:
        fox.data.polygons[i].material_index = plain
    before = found(fox, 0.26)

    def at(i, k):
        me = fox.data
        return tuple(round(c, 3) for c in me.vertices[me.polygons[i].vertices[k]].co)
    diagonals = {(at(i, 0), at(i, 2)) for i in made}  # the generator's halves meet on their first and last corners
    uppers = {p.index for p in fox.data.polygons if p.material_index == plain and p.index not in made and any(
        (at(p.index, k), at(p.index, (k + 1) % 3)) in diagonals for k in range(3))}
    r, said = press(fox, lambda f: f.index in made or f.index in uppers)
    after = found(fox, 0.26)
    got = {p.index for p in fox.data.polygons if fox.material_slots[p.material_index].name == "armor_plates_grip"}
    print("BG_GRIP_FOX: before %s after %s shipped %s; the generator's halves %d, the button's %d of %d selected, both %d; %s" % (
        before, after, ships, len(made), len(got), len(made) + len(uppers), len(made & got), said), flush=True)
    check("grip rim: the Stone Fox's rims: no ledge lost, and no more out of reach than as shipped (the mask's)",
          after[0] == before[0] and after[0] - after[1] == ships[0] - ships[1] < before[0] - before[1], "%s -> %s, shipped %s" % (before, after, ships))
    for o in new + [o for o in bpy.data.objects if o.name.startswith("rim_")]:
        bpy.data.objects.remove(o)


def main():
    a = args()
    repo = os.path.dirname(os.path.abspath(a.tools))
    dip = os.path.join(repo, "mods_examples", "dip_fox", "import")
    mod_name = install(a.zip)
    if mod_name is None:
        return
    core = sys.modules[mod_name + ".core.glb"]
    pkg = sys.modules[mod_name]
    p = bpy.context.preferences.addons[mod_name].preferences
    p.tools_dir = a.tools
    p.nico = a.nico or ""
    p.work_dir = os.path.join(a.work, "aom_colossus")
    p.textures_dir = os.path.join(a.work, "game_textures")
    check("prefs: the tools folder is found", pkg.props.tools_dir() == a.tools, pkg.props.tools_dir())
    # First use: each path checked as it is set, the sidebar's checklist, and a clear error that opens the preferences.
    p.tools_dir = os.path.join(a.work, "not_tools")
    p.nico = os.path.join(a.work, "nope.dat")
    checks = {w: ok for w, ok, _ in pkg.props.setup_checks()}
    try:
        pkg.ops._tool_env(bpy.context)
        raised = ""
    except pkg.props.SetupError as e:
        raised = str(e)
    check("setup: wrong paths are named as they are set, in the checklist and in the error",
          p.tools_check.startswith("no such folder") and p.nico_check == "no such file" and
          not checks["Tools folder"] and not checks["NICO.DAT"] and raised.startswith("Tools folder: no such folder"),
          "%s | %s | %s" % (p.tools_check, p.nico_check, raised))
    p.tools_dir = os.path.dirname(a.tools)  # the repository's root picked: its tools folder is filled in
    filled = p.tools_dir
    p.tools_dir = a.tools
    p.nico = os.path.dirname(a.nico) if a.nico else ""  # the game's folder picked: its NICO.DAT
    nico_filled = p.nico
    p.nico = a.nico or ""
    check("setup: a repository or game folder picked fills in the tools folder and NICO.DAT",
          os.path.normcase(filled) == os.path.normcase(a.tools) and (not a.nico or os.path.normcase(nico_filled) ==
                                                                     os.path.normcase(a.nico)),
          "%s | %s" % (filled, nico_filled))
    checks = {w: ok for w, ok, _ in pkg.props.setup_checks()}
    check("setup: set right, the checks pass", p.tools_check == "" and checks["Tools folder"] and
          (checks["NICO.DAT"] or not a.nico), str(checks))

    t_jobs(pkg, a)
    t_bundled(pkg, p, a)

    # Pillow: the preferences' button installs it into the add-on's own folder (this Blender's user folder).
    r = bpy.ops.aom.install_pillow()
    check("Install Pillow (the preferences button)", r == {"FINISHED"} and p.pillow_status.startswith("Pillow"),
          p.pillow_status)

    # Material marks: the panel's properties write the importer's custom properties, and the export carries them.
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    bpy.ops.import_scene.gltf(filepath=os.path.join(dip, "dip_fox.glb"), disable_bone_shape=True)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    m = bpy.data.materials["stone_head"]
    before = {k: m[k] for k in m.keys()}
    m.aom_kind = "rock"
    m.aom_climb = "YES"
    m.aom_weak_point = 3
    m.aom_death_mask = True
    check("marks: the panel writes the custom properties", m["aom_surface"] == "rock" and m["aom_climb"] is True and
          m["aom_weak_point"] == 3 and m["aom_death_mask"] is True, str(dict(m.items())))
    m.aom_kind, m.aom_climb, m.aom_weak_point, m.aom_death_mask = "stone", "DEFAULT", 0, False
    after = {k: m[k] for k in m.keys()}
    check("marks: set back, the properties are as before", after == before, "%s vs %s" % (after, before))

    # The panel rebuilds dip_fox_map.json (opened into the panel, built back from the panel's settings).
    bpy.context.view_layer.objects.active = arm
    st = arm.aom_colossus
    st.name = "dip_fox"
    bpy.ops.aom.read_map(filepath=os.path.join(dip, "dip_fox_map.json"))
    want = json.load(open(os.path.join(dip, "dip_fox_map.json"), encoding="utf-8"))
    got = json.loads(json.dumps(pkg.core.mapfile.build_map(pkg.props.settings_to_spec(st))))
    check("map: the panel rebuilds dip_fox_map.json", got == want,
          "" if got == want else str({k for k in set(want) | set(got) if want.get(k) != got.get(k)}))
    check("map: 15 motion rows, the actions found", len(st.motions) == 15 and all(
        r.action in bpy.data.actions for r in st.motions if r.action))

    # The export: the marks round-trip, and nothing of the add-on's own settings is in the file.
    tmp = os.path.join(a.work, "export_check")
    os.makedirs(tmp, exist_ok=True)
    out = os.path.join(tmp, "rt.glb")
    pkg.ops.export_glb(bpy.context, arm, out)
    j0, _ = core.read_glb(os.path.join(dip, "dip_fox.glb"))
    j1, _ = core.read_glb(out)
    ex0 = {mm["name"]: mm.get("extras") for mm in j0["materials"]}
    ex1 = {mm["name"]: mm.get("extras") for mm in j1["materials"]}
    check("export: every material's marks round-trip", ex0 == ex1)
    leaked = [n.get("name") for n in j1["nodes"] if "aom_colossus" in (n.get("extras") or {})]
    check("export: Blender writes the panel's settings as the armature's extras", bool(leaked))
    core.strip_game_images(out, out + ".clean.glb")
    j2, _ = core.read_glb(out + ".clean.glb")
    check("export: the guard drops them", "aom_colossus" not in json.dumps(j2))
    check("export: the nine motions as animations", sorted(x["name"] for x in j1["animations"]) == sorted(
        x["name"] for x in j0["animations"]))

    # Motions: the slot table read through the importer, and an action's options exported as its animation's extras.
    table = pkg.ops.slot_table(bpy.context, reload=True, wait=True)
    check("motions: the slot table from import_gltf.py --slots", len(table) == 15 and table["stand"]["host"] and
          table["add_tentacle"]["additive"] and not table["atk"]["loop"],
          pkg.core.kinds.SLOT_TABLE_ERROR if not table else "")
    act = bpy.data.actions[j0["animations"][0]["name"]]
    act.aom_motion_loop, act.aom_motion_rate, act.aom_motion_blend_out = "NO", 0.5, 8
    act.aom_motion_ik, act.aom_motion_like = "YES", "squat_loop"
    want_x = {"aom_loop": False, "aom_rate": 0.5, "aom_blend_out": 8, "aom_ik": True, "aom_like": "squat_loop"}
    check("motions: the panel writes the action's options", {k: act[k] for k in want_x} == want_x and
          pkg.props.motion_option_text(act) == "no loop, ik, blend_out 8, rate 0.5, like squat_loop",
          pkg.props.motion_option_text(act))
    pkg.ops.export_glb(bpy.context, arm, out)
    j3, _ = core.read_glb(out)
    ex = next((x.get("extras") or {} for x in j3["animations"] if x["name"] == act.name), {})
    check("motions: the options go out as the animation's extras", {k: ex.get(k) for k in want_x} == want_x, str(ex))

    panel_draw(pkg.ui.AOM_PT_motions, bpy.context)
    texts = " | ".join(str(c[2].get("text", "")) for c in Lay.calls if c[0] == "label")
    props_ok = all(hasattr(act, c[1][1]) for c in Lay.calls if c[0] == "prop" and c[1] and c[1][0] is act)
    check("motions: the panel shows each slot's purpose and flags and every action's options",
          "Played by the game object's default motion" in texts and "loops, the host plays it" in texts and
          act.name in texts and "UNKNOWN" not in texts and props_ok, texts[:300])
    act.aom_motion_loop, act.aom_motion_rate, act.aom_motion_blend_out = "DEFAULT", 0.0, -1
    act.aom_motion_ik, act.aom_motion_like = "DEFAULT", "DEFAULT"
    check("motions: set back, no option left on the action", not any(k.startswith("aom_") for k in act.keys()),
          str(list(act.keys())))

    # Game texture picker and guard: the game's stone exported from NICO.DAT, linked as stone_legs' preview.
    if a.nico and os.path.exists(a.nico):
        bpy.ops.aom.export_textures(model="minotaur_A")
        names = [e.name for e in st.tex_entries]
        check("textures: exported and indexed", "sz_iwa_k5" in names, "%d entries" % len(names))
        bpy.context.view_layer.objects.active = next(o for o in bpy.data.objects if o.type == "MESH")
        mesh = bpy.context.view_layer.objects.active
        mesh.active_material_index = [s.material.name for s in mesh.material_slots].index("stone_legs")
        bpy.ops.aom.use_game_texture(name="sz_iwa_k5")
        img = pkg.ops._base_image(bpy.data.materials["stone_legs"])
        check("textures: the preview is linked, not packed", img is not None and not img.packed_file and
              os.path.basename(img.filepath) == "sz_iwa_k5.png")
        bpy.context.view_layer.objects.active = arm
        raw = os.path.join(tmp, "raw.glb")
        pkg.ops.export_glb(bpy.context, arm, raw)
        n, hits, _ = core.check_no_game_images(raw, p.textures_dir)
        check("guard: Blender's export embeds the game image", bool(hits), str(hits))
        clean = os.path.join(tmp, "guarded.glb")
        lines, _ = pkg.ops.prepare_export(bpy.context, arm, clean)
        n, hits, by_pix = core.check_no_game_images(clean, p.textures_dir)
        check("guard: the add-on's export holds no game image", not hits and by_pix, "; ".join(lines))
        if not a.do_import:  # keep the scene as dip_fox's for the byte comparison below
            pass
        img.user_clear()
        bpy.data.images.remove(img)
    else:
        print("UNMEASURED: textures and guard in Blender (no --nico)")

    # Template and rig from the player's own game.
    if a.nico and os.path.exists(a.nico):
        r = bpy.ops.aom.build_template()
        tpl = pkg.props.template_dir()
        check("template: made from NICO.DAT", r == {"FINISHED"} and os.path.exists(os.path.join(tpl, "group.json")))
        r = bpy.ops.aom.add_rig()
        rig_ob = bpy.context.view_layer.objects.active
        rs = rig_ob.aom_colossus
        check("rig: 79 bones, joints and feet filled", r == {"FINISHED"} and len(rig_ob.data.bones) == 79 and
              len(rs.joints) == 79 and len(rs.feet) == 4 and len(rs.motions) == 15,
              "%d bones %d joints %d feet" % (len(rig_ob.data.bones), len(rs.joints), len(rs.feet)))
        check("rig: one root, Bone_KOSI", [b.name for b in rig_ob.data.bones if b.parent is None] == ["Bone_KOSI"])
        rig_guard(pkg, rig_ob, os.path.join(a.work, "export_check"))
        bpy.data.objects.remove(rig_ob)
    else:
        print("UNMEASURED: template and rig (no --nico)")

    # Ledge preview against the import's count, and the one button against the command line.
    if a.do_import and a.nico:
        bpy.context.view_layer.objects.active = arm
        lines = pkg.ops.ledge_lines(bpy.context, arm)
        mod_dir = os.path.join(a.work, "mod")
        st.mod_dir = mod_dir
        r = bpy.ops.aom.export_import(dry_run=False)
        rep = json.load(open(st.report_path, encoding="utf-8"))
        check("button: the import passes", r == {"FINISHED"} and rep["exit"] == 0 and not rep["error"],
              str(rep.get("verdicts")))
        check("button: the report is shown", len(st.report) > 5 and any(x.material == "fur_body" for x in st.report))
        check("ledge preview equals the import's ledges", len(lines) == rep["ledges"]["edges"],
              "%d vs %d" % (len(lines), rep["ledges"]["edges"]))
        mp = json.load(open(os.path.join(mod_dir, "import", "dip_fox_map.json"), encoding="utf-8"))
        check("button: the map written equals dip_fox_map.json", mp == json.load(open(
            os.path.join(dip, "dip_fox_map.json"), encoding="utf-8")))
        print("BG_BUTTON_GROUP: %s" % os.path.join(mod_dir, "groups", "dip_fox"), flush=True)
        print("BG_TEMPLATE: %s" % pkg.props.template_dir(), flush=True)
        print("BG_PYTHON: %s" % sys.executable, flush=True)
        print("BG_DEPS: %s" % pkg.props.deps_dir(), flush=True)
        t_chains(pkg, arm, st, a, panel_draw)
        t_weak_texture(pkg, arm, st, a)
    else:
        print("UNMEASURED: the export-and-import button (needs --import and --nico)")
    t_grip_rim(pkg, a)  # last: its undo drops every object reference taken before it
    print("BG_CHECK: %s" % ("PASS" if not FAILS else "FAIL (%s)" % ", ".join(FAILS)), flush=True)


try:
    main()
except Exception:
    import traceback
    traceback.print_exc()
    print("BG_CHECK: FAIL (exception)", flush=True)
    sys.exit(2)
if FAILS:
    sys.exit(2)

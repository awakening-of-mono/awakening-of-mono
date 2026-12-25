"""The add-on's operators."""
import json
import os
import shutil
import tempfile

import bpy
from bpy.props import BoolProperty, IntProperty, StringProperty

from . import jobrun, props
from .core import gamedata, glb, jobs, kinds, ledges, mapfile, report, rig, rigguard, rims, runner, texindex


def _settings(context):
    ob = props.colossus_object(context)
    return ob, (ob.aom_colossus if ob else None)


class _NeedsColossus:
    @classmethod
    def poll(cls, context):
        return props.colossus_object(context) is not None


# ------------------------------------------------------------------------------- preferences: Pillow

def _pillow_done(context, job):
    p = props.prefs(context)
    words = (job.lines[-1] if job.lines else "").split()
    msg = "Pillow %s, numpy %s, xxhash %s" % tuple(words[:3]) if len(words) >= 3 else "checked"
    if p:
        p.pillow_status = msg
    props.forget_packages()
    return msg


def pillow_job():
    py, deps = runner.default_python(), props.deps_dir()
    return jobs.Job("Install Pillow and xxhash", [
        ("pip: installing Pillow and xxhash", runner.install_cmd(py, deps)),
        ("Checking", runner.has_pillow_cmd(py, deps))], jobrun.log_path("pip"))


class AOM_OT_install_pillow(jobrun.JobOperator, bpy.types.Operator):
    """Install Pillow and xxhash into a folder of the add-on's own that Blender's Python reads (needs the internet
    once); runs in the background, with its progress in the sidebar and here"""
    bl_idname = "aom.install_pillow"
    bl_label = "Install Pillow and xxhash"

    def job(self, context):
        return pillow_job()

    def done(self, context, job):
        return _pillow_done(context, job)


class AOM_OT_check_pillow(jobrun.JobOperator, bpy.types.Operator):
    """Check that the tools' Python has numpy, Pillow and xxhash"""
    bl_idname = "aom.check_pillow"
    bl_label = "Check"

    def job(self, context):
        return jobs.Job("Check Pillow and xxhash", [("Checking", runner.has_pillow_cmd(
            runner.default_python(), props.deps_dir()))], jobrun.log_path("check"))

    def done(self, context, job):
        return _pillow_done(context, job)


# ------------------------------------------------------------------------------- the template

def _tool_env(context):
    td = props.tools_dir(context)
    tp = props.tools_problem(td)
    if tp:
        raise props.need_setup("Tools folder: " + tp)
    return runner.default_python(), props.deps_dir(), td


class AOM_OT_setup_wizard(bpy.types.Operator):
    """Set up the Colossus add-on: the tools folder, NICO.DAT, the folders it writes to, Pillow and xxhash"""
    bl_idname = "aom.setup_wizard"
    bl_label = "Set up the Colossus add-on"

    def invoke(self, context, event):
        SETUP["shown"] = True
        if not props.packages_ok() and not jobrun.busy() and not props.tools_problem(props.tools_dir(context)):
            try:  # what the tools need, installed at once (the window shows its progress)
                jobrun.start_detached(context, pillow_job(), _pillow_done)
            except (RuntimeError, OSError):
                pass
        kw = dict(width=560)
        try:
            return context.window_manager.invoke_props_dialog(self, title=self.bl_label, confirm_text="Done", **kw)
        except TypeError:  # an older Blender's dialog takes no title or button text
            return context.window_manager.invoke_props_dialog(self, **kw)

    def draw(self, context):
        p = props.prefs(context)
        lay = self.layout
        if p is None:
            lay.label(text="The add-on's preferences are not available")
            return
        lay.label(text="Needed once: your game's NICO.DAT. Pick it with the file button; it is checked as you set it.")
        lay.label(text="Cancel leaves it for later (the sidebar's Set up button opens this again).")
        col = lay.column()
        tp = props.tools_problem(props.tools_dir(context))
        rows = [("nico", props.nico_problem(props.nico_path(context)))]
        if tp or not props.tools_bundled(context):
            rows.insert(0, ("tools_dir", tp))
        for prop, problem in rows:
            col.prop(p, prop)
            col.label(text=problem or "found", icon="ERROR" if problem else "CHECKMARK")
        col.separator()
        col.label(text="Where the add-on writes (outside any mod; the defaults are fine):")
        for prop in ("work_dir", "textures_dir", "assets_dir"):
            col.prop(p, prop)
        box = lay.box()
        ok = props.packages_ok()
        box.label(text="Pillow and xxhash: %s" % ("installed" if ok else "not installed (needs the internet once)"),
                  icon="CHECKMARK" if ok else "ERROR")
        if not ok:
            row = box.row()
            row.enabled = not jobrun.busy()
            row.operator("aom.install_pillow", text="Install them now", icon="IMPORT")
        jobrun.draw_job(box)

    def execute(self, context):
        missing = [w for w, ok, _ in props.setup_checks(context)[:3] if not ok]
        if missing:
            self.report({"WARNING"}, "Still missing: %s (the sidebar's Set up button opens this again)" %
                        ", ".join(missing))
        else:
            self.report({"INFO"}, "Set up: next, Make the template from the game (sidebar, Colossus)")
        return {"FINISHED"}


SETUP = {"shown": False}


def _setup_needed():
    return not all(ok for _w, ok, _d in props.setup_checks()[:3])


def show_setup_once():
    """Opens the setup window after the UI is up (a timer), once a session, when a path or Pillow is missing."""
    if SETUP["shown"] or bpy.app.background:
        return None
    wm = bpy.context.window_manager
    if not wm.windows:
        return 1.0  # no window yet: try again
    try:
        if not _setup_needed():
            return None
        win = wm.windows[0]
        area = next((a for a in win.screen.areas if a.type == "VIEW_3D"), win.screen.areas[0])
        with bpy.context.temp_override(window=win, area=area, screen=win.screen):
            bpy.ops.aom.setup_wizard("INVOKE_DEFAULT")
    except (RuntimeError, AttributeError, StopIteration, IndexError):
        return 2.0
    return None


@bpy.app.handlers.persistent
def _on_load(_dummy):
    if not SETUP["shown"] and not bpy.app.timers.is_registered(show_setup_once):
        bpy.app.timers.register(show_setup_once, first_interval=1.0)


class AOM_OT_setup(bpy.types.Operator):
    """Open the add-on's preferences: the tools folder, NICO.DAT, and the Pillow and xxhash install"""
    bl_idname = "aom.setup"
    bl_label = "Set up"

    def execute(self, context):
        if context.window is not None and not bpy.app.background:
            return bpy.ops.aom.setup_wizard("INVOKE_DEFAULT")
        props.open_setup()
        return {"FINISHED"}


class AOM_OT_build_template(jobrun.JobOperator, bpy.types.Operator):
    """Make the template from your own copy of the game: Dormin's giant form (group 136, DORMIN_P), into the work
    folder. Nothing of the game's is in the add-on"""
    bl_idname = "aom.build_template"
    bl_label = "Make the template from the game"

    def job(self, context):
        py, deps, td = _tool_env(context)
        nico = props.nico_path(context)
        npb = props.nico_problem(nico)
        if npb:
            raise props.need_setup("NICO.DAT: " + npb)
        out = props.template_dir(context)
        os.makedirs(os.path.dirname(out), exist_ok=True)
        return jobs.Job("Make the template", [
            ("Clearing the old template", runner.rmtree_cmd(py, out)),
            ("Extracting Dormin's giant form from NICO.DAT", runner.template_cmd(py, deps, td, out, nico))],
            jobrun.log_path("template"))

    def done(self, context, job):
        return "Template made in %s" % props.template_dir(context)


class AOM_OT_add_rig(bpy.types.Operator):
    """Add an armature whose bones carry the template's node names, at its rest pose (from your game's template)"""
    bl_idname = "aom.add_rig"
    bl_label = "Add colossus rig"
    bl_options = {"REGISTER", "UNDO"}

    def execute(self, context):
        try:
            _py, _deps, td = _tool_env(context)
        except RuntimeError as e:
            self.report({"ERROR"}, str(e))
            return {"CANCELLED"}
        tpl = props.template_dir(context)
        if not os.path.exists(os.path.join(tpl, "files", kinds.TEMPLATE_FILES["skb"])):
            self.report({"ERROR"}, "Make the template first (Colossus panel, Template)")
            return {"CANCELLED"}
        bones = rig.rig_bones(td, tpl)
        ob = build_rig(context, bones)
        st = ob.aom_colossus
        st.template_nodes = ",".join(b["name"] for b in bones)
        fill_joints(st, ob)
        st.feet.clear()
        for n in ("Bone_HAND_B_L", "Bone_HAND_B_R", "Bone_TUMASAKI_L", "Bone_TUMASAKI_R"):
            if n in ob.data.bones:
                st.feet.add().name = n
        props.ensure_motion_rows(st)
        self.report({"INFO"}, "%d bones; joints and feet filled" % len(bones))
        return {"FINISHED"}


def build_rig(context, bones, name="colossus_rig"):
    """An armature object of `bones` (rig.rig_bones), linked to the scene and made active."""
    arm = bpy.data.armatures.new(name)
    ob = bpy.data.objects.new(name, arm)
    context.collection.objects.link(ob)
    for o in context.view_layer.objects:
        o.select_set(False)
    context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    eb = {}
    for b in bones:
        e = arm.edit_bones.new(b["name"])
        e.head, e.tail = b["head"], b["tail"]
        eb[b["index"]] = e
    for b in bones:
        if b["parent"] >= 0:
            eb[b["index"]].parent = eb[b["parent"]]
    bpy.ops.object.mode_set(mode="OBJECT")
    return ob


def fill_joints(st, ob):
    """Joints rows for every bone named as a template node (the rig's), keeping rows already set."""
    nodes = set(filter(None, st.template_nodes.split(",")))
    have = {j.bone for j in st.joints}
    for b in ob.data.bones:
        if b.name in have:
            continue
        if b.name in nodes or (not nodes and b.name.startswith("Bone_")):
            r = st.joints.add()
            r.bone = r.node = b.name


class AOM_OT_fill_joints(_NeedsColossus, bpy.types.Operator):
    """Add a joint row for every bone named as a template node"""
    bl_idname = "aom.fill_joints"
    bl_label = "Joints from bone names"
    bl_options = {"REGISTER", "UNDO"}

    def execute(self, context):
        ob, st = _settings(context)
        fill_joints(st, ob)
        return {"FINISHED"}


class AOM_OT_load_template_nodes(_NeedsColossus, bpy.types.Operator):
    """Read the template's node names (for the joints' notes and checks)"""
    bl_idname = "aom.load_template_nodes"
    bl_label = "Read the template's nodes"

    def execute(self, context):
        ob, st = _settings(context)
        try:
            _py, _deps, td = _tool_env(context)
            st.template_nodes = ",".join(rig.node_names(td, props.template_dir(context)))
        except (RuntimeError, OSError) as e:
            self.report({"ERROR"}, str(e))
            return {"CANCELLED"}
        return {"FINISHED"}


# ------------------------------------------------------------------------------- lists

class AOM_OT_list_edit(_NeedsColossus, bpy.types.Operator):
    """Add or remove a row"""
    bl_idname = "aom.list_edit"
    bl_label = "Edit list"
    bl_options = {"REGISTER", "UNDO"}
    prop: StringProperty()
    index: IntProperty(default=-1)
    add: BoolProperty(default=True)

    def execute(self, context):
        ob, st = _settings(context)
        coll = getattr(st, self.prop)
        if self.add:
            coll.add()
        elif 0 <= self.index < len(coll):
            coll.remove(self.index)
        return {"FINISHED"}


# ------------------------------------------------------------------------------- the map

def _paths(st):
    mod = bpy.path.abspath(st.mod_dir) if st.mod_dir else ""
    if not mod:
        raise RuntimeError("Set the mod folder")
    return (os.path.join(mod, "import", st.name + ".glb"), os.path.join(mod, "import", st.name + "_map.json"),
            os.path.join(mod, "groups", st.name))


class AOM_OT_read_map(_NeedsColossus, bpy.types.Operator):
    """Fill the panel from a map file (an import map such as dip_fox_map.json)"""
    bl_idname = "aom.read_map"
    bl_label = "Open a map"
    filepath: StringProperty(subtype="FILE_PATH")
    filter_glob: StringProperty(default="*.json", options={"HIDDEN"})

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {"RUNNING_MODAL"}

    def execute(self, context):
        ob, st = _settings(context)
        with open(self.filepath, encoding="utf-8") as f:
            m = json.load(f)
        props.spec_to_settings(mapfile.spec_from_map(m, st.name), st)
        return {"FINISHED"}


class AOM_OT_write_map(_NeedsColossus, bpy.types.Operator):
    """Write the map file into the mod's import folder"""
    bl_idname = "aom.write_map"
    bl_label = "Write the map"

    def execute(self, context):
        ob, st = _settings(context)
        try:
            _glb, mp, _out = _paths(st)
            write_map(st, mp)
        except (RuntimeError, ValueError) as e:
            self.report({"ERROR"}, str(e))
            return {"CANCELLED"}
        self.report({"INFO"}, mp)
        return {"FINISHED"}


def write_map(st, path, m=None):
    if m is None:
        m = mapfile.build_map(props.settings_to_spec(st))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + ".tmp", "w", encoding="utf-8", newline="\n") as f:
        f.write(mapfile.dumps(m))
    os.replace(path + ".tmp", path)
    return m


# ------------------------------------------------------------------------------- materials

def _base_image(mat):
    if not mat or not mat.use_nodes:
        return None
    for n in mat.node_tree.nodes:
        if n.type == "BSDF_PRINCIPLED":
            for link in n.inputs["Base Color"].links:
                if link.from_node.type == "TEX_IMAGE" and link.from_node.image:
                    return link.from_node.image
    return None


class AOM_OT_fur_colour(_NeedsColossus, bpy.types.Operator):
    """Work the fur shells' colour out from the fur image: the body's 0x43 times the image's mean over 96.8"""
    bl_idname = "aom.fur_colour"
    bl_label = "From the fur image"
    bl_options = {"REGISTER", "UNDO"}

    def execute(self, context):
        import numpy as np
        ob, st = _settings(context)
        counts = {}
        for child in ob.children:
            if child.type != "MESH":
                continue
            for p in child.data.polygons:
                if p.material_index < len(child.material_slots):
                    m = child.material_slots[p.material_index].material
                    if m and (m.get(kinds.P_SURFACE) == "fur" or m.name.lower().startswith("fur")) and \
                            _base_image(m) is not None:
                        counts[m] = counts.get(m, 0) + 1
        if not counts:
            self.report({"ERROR"}, "No fur material with a Base Color image")
            return {"CANCELLED"}
        img = _base_image(max(counts, key=counts.get))
        px = np.empty(len(img.pixels), dtype=np.float32)
        img.pixels.foreach_get(px)
        px = px.reshape(-1, 4)[:, :3]
        if img.colorspace_settings.name == "sRGB":  # Blender holds linear floats; the game reads the file's bytes
            px = np.where(px <= 0.0031308, px * 12.92, 1.055 * np.power(np.clip(px, 0, None), 1 / 2.4) - 0.055)
        mean = px.mean(0) * 255.0
        st.fur_use_colour = True
        st.fur_colour = mapfile.fur_colour(mean)
        self.report({"INFO"}, "colour %s from %s" % (list(st.fur_colour), img.name))
        return {"FINISHED"}


class AOM_OT_grip_rim(bpy.types.Operator):
    """Of each selected wall, one four-sided face or two triangles, give the lower triangle a climbable copy of its
    material, so a climber below a rim finds the ledge above it"""
    bl_idname = "aom.grip_rim"
    bl_label = "Make the lower half grippable"
    bl_options = {"REGISTER", "UNDO"}

    @classmethod
    def poll(cls, context):
        return context.mode == "EDIT_MESH"

    def execute(self, context):
        import bmesh
        ob, st = context.edit_object, _settings(context)[1]
        me, mw = ob.data, ob.matrix_world
        bm = bmesh.from_edit_mesh(me)
        slots = [s.material for s in ob.material_slots]
        surf = [_surface(m, st) for m in slots]
        faces = [f for f in bm.faces if f.select]
        if not faces:
            self.report({"ERROR"}, "Select the rim's faces")
            return {"CANCELLED"}

        def corners(f):
            return [tuple(mw @ v.co) for v in f.verts]
        left = dict.fromkeys(("alone", "level", "climbable", "bare"), 0)
        walls, halves = [], []  # faces to split; triangles to pair
        for f in faces:
            i = f.material_index
            if i >= len(slots) or slots[i] is None:
                left["bare"] += 1
            elif surf[i][1]:
                left["climbable"] += 1
            elif not -0.998 < rims.normal(corners(f))[2] < rims.TOP:  # a top, or level and facing down
                left["level"] += 1
            else:
                (halves if len(f.verts) == 3 else walls).append(f)
        # A half whose other half is grippable already is done, selected or not: without it here, two upper halves
        # side by side would pass for one wall.
        n_own = len(halves)

        def grip_of(a, b):
            """Slot b's material is a grippable copy of slot a's: named so, or of the same hard kind."""
            return surf[b][1] and slots[b] is not None and (slots[b].name == slots[a].name + "_grip" or (
                surf[a][0] == surf[b][0] and not kinds.KINDS.get(surf[a][0], ("", True))[1]))
        grips = {b for a in {f.material_index for f in halves} for b in range(len(slots)) if grip_of(a, b)}
        halves += [f for f in bm.faces if len(f.verts) == 3 and f.material_index in grips]
        tris = [corners(f) for f in halves]

        def may_join(i, j):
            a, b = halves[i].material_index, halves[j].material_index
            if i < n_own and j < n_own:
                return a == b
            return (i < n_own or j < n_own) and (grip_of(a, b) if i < n_own else grip_of(b, a))
        low, paired = [], 0
        for i, j in rims.pair(tris, may_join):
            if max(i, j) >= n_own:
                left["climbable"] += 1
                paired += 1
                continue
            paired += 2
            k = rims.lower((tris[i], tris[j]))
            if k is None:
                left["level"] += 2
            else:
                low.append(halves[(i, j)[k]])
        left["alone"] = n_own - paired
        if walls:
            res = bmesh.ops.triangulate(bm, faces=walls)
            groups = {}
            for f in res["faces"]:
                groups.setdefault(res["face_map"].get(f, f), []).append(f)
            for g in groups.values():
                k = rims.lower([corners(f) for f in g])
                if k is None:
                    left["level"] += 1
                else:
                    low.append(g[k])
        made = {}
        for f in low:
            mat = slots[f.material_index]
            if mat not in made:
                grip = bpy.data.materials.get(mat.name + "_grip")
                if grip is None:
                    grip = mat.copy()
                    grip.name = mat.name + "_grip"
                grip[kinds.P_CLIMB] = True
                if all(s.material != grip for s in ob.material_slots):
                    me.materials.append(grip)
                made[mat] = next(i for i, s in enumerate(ob.material_slots) if s.material == grip)
            f.material_index = made[mat]
        if low or walls:
            bmesh.update_edit_mesh(me)
        why = ", ".join("%d %s" % (left[k], words) for k, words in (
            ("alone", "with no second triangle that makes a wall with it (select both halves)"),
            ("level", "with no lower half (level)"),
            ("climbable", "grippable already"),
            ("bare", "without a material")) if left[k])
        if not low:
            self.report({"WARNING"}, "Nothing changed. Faces left alone: " + why)
            return {"CANCELLED"}
        self.report({"WARNING"} if left["alone"] or left["bare"] else {"INFO"},
                    "%d lower triangle%s made grippable%s" % (len(low), "" if len(low) == 1 else "s",
                                                              ". Faces left alone: " + why if why else ""))
        return {"FINISHED"}


class AOM_OT_select_material(bpy.types.Operator):
    """Select this material's faces"""
    bl_idname = "aom.select_material"
    bl_label = "Select"
    material: StringProperty()

    def execute(self, context):
        ob, st = _settings(context)
        meshes = [c for c in ob.children if c.type == "MESH"] if ob else []
        for o in context.view_layer.objects:
            o.select_set(False)
        for me_ob in meshes:
            idx = [i for i, s in enumerate(me_ob.material_slots) if s.material and s.material.name == self.material]
            if not idx:
                continue
            if context.mode != "OBJECT":
                bpy.ops.object.mode_set(mode="OBJECT")
            me_ob.select_set(True)
            context.view_layer.objects.active = me_ob
            me_ob.active_material_index = idx[0]
            for p in me_ob.data.polygons:
                p.select = p.material_index in idx
            bpy.ops.object.mode_set(mode="EDIT")
            return {"FINISHED"}
        self.report({"WARNING"}, "No mesh of the colossus uses %s" % self.material)
        return {"CANCELLED"}


# ------------------------------------------------------------------------------- game textures

class AOM_OT_export_textures(jobrun.JobOperator, bpy.types.Operator):
    """Write the game's textures as images from your own copy of the game, to the game textures folder (outside any
    mod). Filter by a model's name, or leave empty for every texture"""
    bl_idname = "aom.export_textures"
    bl_label = "Export game textures"
    model: StringProperty(name="Model", description="Part of a game model's name: minotaur_A (Valus), dormin_A ...")

    def invoke(self, context, event):
        return context.window_manager.invoke_props_dialog(self)

    def job(self, context):
        py, deps, td = _tool_env(context)
        cmd = runner.textures_cmd(py, deps, td, props.textures_dir(context), props.nico_path(context),
                                  model=self.model)
        return jobs.Job("Export game textures", [("Exporting the game's textures", cmd)], jobrun.log_path("textures"))

    def done(self, context, job):
        ob, st = _settings(context)
        n = fill_textures(context, st) if st else 0
        return "%s; %d in the list" % (job.last_line or "exported", n)


# Previews of the exported textures: loaded a few at a time from a timer, never while a panel draws. Until its
# preview is in, a row shows a plain icon. Kept for the session (by file path).
_previews = None
_preview_queue = []


def _load_some_previews():
    global _previews
    import bpy.utils.previews
    if _previews is None:
        _previews = bpy.utils.previews.new()
    for _ in range(4):
        if not _preview_queue:
            return None
        path = _preview_queue.pop(0)
        if path not in _previews and os.path.exists(path):
            _previews.load(path, path, "IMAGE")
    for win in bpy.context.window_manager.windows:
        for area in win.screen.areas:
            if area.type == "VIEW_3D":
                area.tag_redraw()
    return 0.05 if _preview_queue else None


def preview_icon(path):
    """An icon of an exported game texture, or 0 while it loads (in memory only; never packed into the .blend)."""
    if _previews is not None and path in _previews:
        return _previews[path].icon_id
    if path and path not in _preview_queue:
        _preview_queue.append(path)
        if not bpy.app.timers.is_registered(_load_some_previews):
            bpy.app.timers.register(_load_some_previews, first_interval=0.02)
    return 0


def free_previews():
    global _previews
    _preview_queue.clear()
    if bpy.app.timers.is_registered(_load_some_previews):
        bpy.app.timers.unregister(_load_some_previews)
    if _previews is not None:
        bpy.utils.previews.remove(_previews)
        _previews = None


def fill_textures(context, st):
    """The picker's list from the exported index (read once per change of index.tsv). -> rows listed."""
    rows = texindex.read_index(props.textures_dir(context))
    st.tex_entries.clear()
    for r in texindex.filter_rows(rows, st.tex_filter, st.tex_kind):
        e = st.tex_entries.add()
        e.name, e.kind, e.size = r["name"], r["kind"], "%dx%d" % (r["width"], r["height"])
        e.stages = ",".join(map(str, r["stages"]))
        e.models = ",".join(r["models"])
        e.file = r["file"] or ""
    return len(st.tex_entries)


class AOM_OT_load_textures(_NeedsColossus, bpy.types.Operator):
    """Read the exported game textures' index"""
    bl_idname = "aom.load_textures"
    bl_label = "Read the index"

    def execute(self, context):
        ob, st = _settings(context)
        try:
            fill_textures(context, st)
        except (OSError, ValueError) as e:
            self.report({"ERROR"}, "No index: export the game textures first (%s)" % e)
            return {"CANCELLED"}
        return {"FINISHED"}


class AOM_OT_use_game_texture(bpy.types.Operator):
    """Draw the active material with this game texture: its name goes in aom_game_texture (or aom_game_overlay) and
    the image is linked as the preview, never packed. The export puts a flat placeholder in its place"""
    bl_idname = "aom.use_game_texture"
    bl_label = "Use"
    bl_options = {"REGISTER", "UNDO"}
    name: StringProperty()
    overlay: BoolProperty(default=False)

    @classmethod
    def poll(cls, context):
        return context.object is not None and context.object.active_material is not None

    def execute(self, context):
        mat = context.object.active_material
        ob, st = _settings(context)
        entry = next((e for e in st.tex_entries if e.name == self.name), None) if st else None
        if self.overlay:
            mat[kinds.P_GAME_OVERLAY] = self.name
        else:
            mat[kinds.P_GAME_TEX] = self.name
        if entry and entry.file and os.path.exists(entry.file) and not self.overlay:
            img = bpy.data.images.load(entry.file, check_existing=True)
            if img.packed_file:
                img.unpack(method="REMOVE")
            mat.use_nodes = True
            nt = mat.node_tree
            bsdf = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
            if bsdf is not None:
                tex = next((ln.from_node for ln in bsdf.inputs["Base Color"].links
                            if ln.from_node.type == "TEX_IMAGE"), None)
                if tex is None:
                    tex = nt.nodes.new("ShaderNodeTexImage")
                    tex.location = (bsdf.location.x - 300, bsdf.location.y)
                    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
                tex.image = img
        return {"FINISHED"}


def used_game_textures(ob):
    names = []
    for child in ob.children:
        for s in getattr(child, "material_slots", ()):
            m = s.material
            for k in (kinds.P_GAME_TEX, kinds.P_GAME_OVERLAY):
                if m and m.get(k) and m[k] not in names:
                    names.append(m[k])
    st = ob.aom_colossus
    if st.fur and st.fur_texture_mode == "GAME" and st.fur_game and st.fur_game not in names:
        names.append(st.fur_game)
    return names


# ------------------------------------------------------------------------------- ledge preview

_ledge_draw = {"handle": None, "lines": []}


def ledge_lines(context, ob):
    """[(p, q, reachable)] in world space for the colossus's meshes in the rest pose."""
    inputs = ledge_inputs(context, ob)
    return ledge_compute(*inputs)


def ledge_compute(rule_dir, scale, verts, tris, clim):
    """The ledge rule on the gathered rest mesh; no bpy (runs in a thread)."""
    rule = ledges.load_rule(rule_dir)
    out = []
    for p, q, reach in ledges.find(verts, tris, clim, rule):
        out.append(((p[0] / scale, -p[2] / scale, p[1] / scale), (q[0] / scale, -q[2] / scale, q[1] / scale), reach))
    return out


def ledge_inputs(context, ob):
    """The rest mesh in glTF's frame, gathered on the main thread with foreach_get. -> (tools dir, scale, verts,
    tris, climbable)."""
    import numpy as np
    _py, _deps, td = _tool_env(context)
    st = ob.aom_colossus
    verts, tris, clim = [], [], []
    pose = ob.data.pose_position
    ob.data.pose_position = "REST"
    context.view_layer.update()
    try:
        dg = context.evaluated_depsgraph_get()
        for child in ob.children:
            if child.type != "MESH":
                continue
            ev = child.evaluated_get(dg)
            me = ev.to_mesh()
            try:
                me.calc_loop_triangles()
                co = np.empty(len(me.vertices) * 3, dtype=np.float64)
                me.vertices.foreach_get("co", co)
                co = co.reshape(-1, 3)
                mw = np.array(child.matrix_world, dtype=np.float64)
                w = co @ mw[:3, :3].T + mw[:3, 3]
                base = len(verts)
                verts.extend(zip((w[:, 0] * st.scale).tolist(), (w[:, 2] * st.scale).tolist(),
                                 (-w[:, 1] * st.scale).tolist()))  # Blender to glTF (Y up)
                tv = np.empty(len(me.loop_triangles) * 3, dtype=np.int64)
                me.loop_triangles.foreach_get("vertices", tv)
                mi = np.empty(len(me.loop_triangles), dtype=np.int64)
                me.loop_triangles.foreach_get("material_index", mi)
                tris.extend(tuple(t) for t in (tv.reshape(-1, 3) + base).tolist())
                by_slot = {}
                for slot in set(mi.tolist()):
                    m = child.material_slots[slot].material if slot < len(child.material_slots) else None
                    by_slot[slot] = _surface(m, st)[1]
                clim.extend(by_slot[k] for k in mi.tolist())
            finally:
                ev.to_mesh_clear()
    finally:
        ob.data.pose_position = pose
        context.view_layer.update()
    return td, st.scale, verts, tris, clim


def _surface(mat, st):
    """(kind, climb) of a material as the importer settles it: map default < name words < custom properties < the map's
    "materials" (in More map keys)."""
    kind, climb = st.default_surface if st else None, None
    name = mat.name if mat else ""
    for tok in name.lower().split("_"):
        if tok in kinds.KINDS:
            kind = tok
        elif tok in ("climb", "noclimb"):
            climb = tok == "climb"
        elif tok.startswith("weak") and tok[4:].isdigit():
            pass
        else:
            break
    if mat is not None:
        kind = mat.get(kinds.P_SURFACE, kind)
        if kinds.P_CLIMB in mat:
            climb = bool(mat[kinds.P_CLIMB])
        try:
            more = json.loads(st.extra_json) if st and st.extra_json.strip() else {}
            over = more.get("materials", {}).get(mat.name, {})
        except (ValueError, AttributeError):
            over = {}
        kind = over.get("surface", kind)
        if "climb" in over:
            climb = bool(over["climb"])
    if climb is None:
        climb = kinds.KINDS.get(kind, ("", kind is not None))[1]
    return kind, climb


def _draw_ledges():
    import gpu
    from gpu_extras.batch import batch_for_shader
    lines = _ledge_draw["lines"]
    if not lines:
        return
    sh = gpu.shader.from_builtin("UNIFORM_COLOR")
    gpu.state.line_width_set(3.0)
    gpu.state.depth_test_set("LESS_EQUAL")
    for reach, col in ((True, (1.0, 0.85, 0.1, 1.0)), (False, (1.0, 0.1, 0.1, 1.0))):
        pts = [p for a, b, r in lines if r == reach for p in (a, b)]
        if pts:
            b = batch_for_shader(sh, "LINES", {"pos": pts})
            sh.uniform_float("color", col)
            b.draw(sh)
    gpu.state.depth_test_set("NONE")
    gpu.state.line_width_set(1.0)


class AOM_OT_preview_ledges(_NeedsColossus, bpy.types.Operator):
    """Show the ledges the import will mark (rest pose): yellow, and red where no climbable face touches either side
    (a climber never finds it)"""
    bl_idname = "aom.preview_ledges"
    bl_label = "Preview ledges"
    clear: BoolProperty(default=False)

    def execute(self, context):
        import threading
        if self.clear:
            _ledge_draw["lines"] = []
        else:
            ob, st = _settings(context)
            if _ledge_draw.get("thread") is not None and _ledge_draw["thread"].is_alive():
                self.report({"WARNING"}, "The ledges are still being worked out")
                return {"CANCELLED"}
            try:
                inputs = ledge_inputs(context, ob)  # the mesh, on the main thread (bulk reads)
            except RuntimeError as e:
                self.report({"ERROR"}, str(e))
                return {"CANCELLED"}
            box = {}

            def work():
                try:
                    box["lines"] = ledge_compute(*inputs)
                except Exception as e:  # noqa: BLE001 - reported on the main thread
                    box["error"] = str(e)
            t = threading.Thread(target=work, daemon=True)
            _ledge_draw["thread"], _ledge_draw["box"] = t, box
            t.start()
            if bpy.app.background:
                t.join()
                return self._show(context, box)
            bpy.app.timers.register(lambda: _ledges_poll(), first_interval=0.1)
            self.report({"INFO"}, "Working out the ledges ...")
            return {"FINISHED"}
        _ledges_redraw(context)
        return {"FINISHED"}

    def _show(self, context, box):
        ok, msg = _ledges_take(box)
        self.report({"INFO"} if ok else {"ERROR"}, msg)
        return {"FINISHED"} if ok else {"CANCELLED"}


def _ledges_take(box):
    if "error" in box:
        return False, "Ledges: %s" % box["error"]
    _ledge_draw["lines"] = box.get("lines", [])
    n = len(_ledge_draw["lines"])
    bad = sum(1 for _a, _b, r in _ledge_draw["lines"] if not r)
    if _ledge_draw["handle"] is None and not bpy.app.background:
        _ledge_draw["handle"] = bpy.types.SpaceView3D.draw_handler_add(_draw_ledges, (), "WINDOW", "POST_VIEW")
    return True, "%d ledge edges, %d no climbable face touches" % (n, bad)


def _ledges_redraw(context=None):
    for win in bpy.context.window_manager.windows:
        for area in win.screen.areas:
            if area.type == "VIEW_3D":
                area.tag_redraw()


def _ledges_poll():
    t = _ledge_draw.get("thread")
    if t is not None and t.is_alive():
        return 0.1
    ok, msg = _ledges_take(_ledge_draw.get("box") or {})
    jobrun.set_note(msg, ok)
    _ledges_redraw()
    return None


def remove_ledge_draw():
    if _ledge_draw["handle"] is not None:
        bpy.types.SpaceView3D.draw_handler_remove(_ledge_draw["handle"], "WINDOW")
        _ledge_draw["handle"] = None


# ------------------------------------------------------------------------------- export, import, report

EXPORT_OPTIONS = dict(export_format="GLB", export_extras=True, use_selection=True, export_animations=True,
                      export_animation_mode="ACTIONS", export_yup=True, export_skins=True, export_apply=False,
                      export_morph=False, export_def_bones=False, export_leaf_bone=False, export_cameras=False,
                      export_lights=False, export_force_sampling=True, export_optimize_animation_size=False,
                      export_image_format="AUTO", export_materials="EXPORT")


def export_glb(context, ob, path):
    """The armature and its meshes as a .glb at path (custom properties on: the importer reads them)."""
    sel = [o for o in context.view_layer.objects if o.select_get()]
    act = context.view_layer.objects.active
    if context.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    for o in context.view_layer.objects:
        o.select_set(False)
    ob.select_set(True)
    for c in ob.children_recursive:
        if c.type == "MESH":
            c.select_set(True)
    context.view_layer.objects.active = ob
    try:
        bpy.ops.export_scene.gltf(filepath=path, **EXPORT_OPTIONS)
    finally:
        for o in context.view_layer.objects:
            o.select_set(o in sel)
        context.view_layer.objects.active = act
    chain_extras(ob, path)


def _plain(v):
    """An ID property value as plain JSON values (groups, arrays and lists of groups)."""
    if hasattr(v, "to_dict"):
        v = v.to_dict()
    elif hasattr(v, "to_list"):
        v = v.to_list()
    if isinstance(v, dict):
        return {str(k): _plain(x) for k, x in v.items()}
    if isinstance(v, (list, tuple)):
        return [_plain(x) for x in v]
    return v


def bone_chain(ob, name):
    """A bone's aom_chain as a dict: the pose bone's (the panel's), else the edit bone's custom property; or None."""
    for owner in (ob.pose.bones.get(name), ob.data.bones.get(name)):
        v = owner.get(props.CHAIN_KEY) if owner is not None else None
        if v is not None:
            return _plain(v)
    return None


def chain_extras(ob, path):
    """Each joint's extras aom_chain set from its bone in the .glb at path: Blender 5.3's exporter carries only the pose
    bone's custom properties (5.0's only the edit bone's), and Custom Properties in Edit mode writes the edit bone's.
    -> how many joints carry one."""
    j, binc = glb.read_glb(path)
    n, changed = 0, False
    for node in j.get("nodes", []):
        name = node.get("name")
        if name not in ob.data.bones:
            continue
        want = bone_chain(ob, name)
        ex = node.get("extras") if isinstance(node.get("extras"), dict) else {}
        if want is None and props.CHAIN_KEY in ex:
            del ex[props.CHAIN_KEY]
            changed = True
        elif want is not None:
            n += 1
            if ex.get(props.CHAIN_KEY) != want:
                ex[props.CHAIN_KEY] = want
                changed = True
        if ex:
            node["extras"] = ex
        else:
            node.pop("extras", None)
    if changed:
        glb.write_glb(path, j, binc)
    return n


def map_keeps(m):
    """The joints the map itself needs: the feet and the IK legs."""
    return list(m.get("feet") or []) + [n for leg in m.get("ik_legs") or [] for n in leg]


def prepare_export(context, ob, glb_path, m=None):
    """Exports, drops the template rig's unused joints and refuses one still at Dormin's rest pose (rigguard), strips
    the game preview images, checks; the file lands at glb_path only once clean. m: the map (default the panel's).
    -> ([lines] what the guards did, [joints dropped])."""
    st = ob.aom_colossus
    tdir = props.textures_dir(context)
    tpl = props.template_dir(context)
    if m is None:
        m = mapfile.build_map(props.settings_to_spec(st))
    from . import gameops
    held = gameops.game_data_in(ob)
    if held:
        raise RuntimeError("the export holds the game's own data (Import from game), never shipped: %s" % ", ".join(
            "%s %s" % h for h in held[:6]))
    ncol = gameops.mark_collision_objects(ob)
    tmpd = tempfile.mkdtemp(prefix="aom_export_")
    dropped = []
    try:
        raw = os.path.join(tmpd, "raw.glb")
        export_glb(context, ob, raw)
        held = gamedata.marked_in_glb(glb.read_glb(raw)[0])
        if held:
            raise RuntimeError("the exported file holds the game's own data, never shipped: %s" % ", ".join(
                "%s %s" % h for h in held[:6]))
        if os.path.exists(os.path.join(tpl, "files", kinds.TEMPLATE_FILES["skb"])):
            _py, _deps, td = _tool_env(context)
            fitted = os.path.join(tmpd, "fitted.glb")
            dropped = rigguard.guard(td, raw, fitted, rigguard.template_heads(td, tpl), m.get("joints"), map_keeps(m))
            raw = fitted
        names = used_game_textures(ob)
        try:
            names += [r["name"] for r in texindex.read_index(tdir)]
        except (OSError, ValueError):
            pass
        clean = os.path.join(tmpd, "clean.glb")
        done = glb.strip_game_images(raw, clean, names)
        n, hits, by_pixels = glb.check_no_game_images(clean, tdir)
        if hits:
            raise RuntimeError("the export still holds game images: %s" % ", ".join("%d (%s)" % h for h in hits))
        os.makedirs(os.path.dirname(glb_path), exist_ok=True)
        shutil.move(clean, glb_path)
    finally:
        shutil.rmtree(tmpd, ignore_errors=True)
    lines = ["game preview image %d replaced by a placeholder: %s" % d for d in done]
    lines.append("guard: %d images in the .glb, none is a game texture (%s)" % (
        n, "compared by pixels" if by_pixels else "compared by bytes: install Pillow to compare pixels"))
    if ncol:
        lines.append("collision: %d meshes in a Collision collection marked as the collision" % ncol)
    if dropped:
        lines.append("rig: %d unused bones still at Dormin's rest pose left out: %s" % (len(dropped), ", ".join(dropped)))
    return lines, dropped


def show_report(st, path, guard_lines=()):
    st.report.clear()
    for line in guard_lines:
        r = st.report.add()
        r.section, r.text = "Export", line
    try:
        rep = report.load(path)
    except (OSError, ValueError) as e:
        r = st.report.add()
        r.section, r.text, r.problem = "Result", "No report: %s" % e, True
        return None
    for sec, text, mat, bad in report.summary_rows(rep):
        r = st.report.add()
        r.section, r.text, r.material, r.problem = sec, text, mat or "", bad
    st.report_path = path
    txt = bpy.data.texts.get("aom_import_log") or bpy.data.texts.new("aom_import_log")
    txt.clear()
    txt.write("\n".join(rep.get("log") or []) + "\n")
    return rep


class AOM_OT_export_import(_NeedsColossus, jobrun.JobOperator, bpy.types.Operator):
    """Export the glTF (game texture previews replaced by placeholders), write the map, run tools/import_gltf.py into
    the mod's groups folder and show its report; the import runs in the background"""
    bl_idname = "aom.export_import"
    bl_label = "Export and import"
    dry_run: BoolProperty(name="Check only", default=False,
                          description="Run the import and its checks without writing the group")

    def job(self, context):
        ob, st = _settings(context)
        py, deps, td = _tool_env(context)
        tpl = props.template_dir(context)
        if not os.path.exists(os.path.join(tpl, "group.json")):
            raise RuntimeError("Make the template first (Colossus panel, Template)")
        glb_path, map_path, out = _paths(st)
        props.ensure_motion_rows(st)
        m = mapfile.build_map(props.settings_to_spec(st))
        guard, dropped = prepare_export(context, ob, glb_path, m)
        write_map(st, map_path, rigguard.map_without(m, dropped))
        rep = os.path.join(tempfile.gettempdir(), "aom_import_%s.json" % st.name)
        if os.path.exists(rep):
            os.remove(rep)
        cmd = runner.import_cmd(py, deps, td, glb_path, map_path, tpl, out, props.nico_path(context), rep,
                                dry_run=self.dry_run)
        job = jobs.Job("Check only" if self.dry_run else "Export and import",
                       [("Importing %s (tools/import_gltf.py)" % os.path.basename(glb_path), cmd)],
                       jobrun.log_path("import"))
        job.guard, job.report_path, job.out = guard, rep, out
        return job

    def done(self, context, job):
        ob, st = _settings(context)
        rep = show_report(st, job.report_path, job.guard)
        for area in (context.screen.areas if context.screen else ()):
            area.tag_redraw()
        if rep is None:
            raise RuntimeError("the import wrote no report")
        if not report.ok(rep):
            raise RuntimeError("the import's checks FAILED: see the report in the Export and import panel")
        return ("checks passed (nothing written)" if self.dry_run else
                "passed: the group is in %s (the report is in the Export and import panel)" % job.out)


_slot_thread = {"t": None}


def _slot_redraw():
    if _slot_thread["t"] is not None and _slot_thread["t"].is_alive():
        return 0.2
    for win in bpy.context.window_manager.windows:
        for area in win.screen.areas:
            if area.type == "VIEW_3D":
                area.tag_redraw()
    return None


def slot_table(context=None, reload=False, wait=False):
    """The importer's slot table (kinds.load_slot_table), read once a session through `import_gltf.py --slots` in a
    thread; {} until it is in (kinds.SLOT_TABLE_ERROR says "reading"). wait=True reads it now."""
    import threading
    if reload:
        kinds.SLOT_TABLE.clear()
    if kinds.SLOT_TABLE:
        return kinds.SLOT_TABLE
    td = props.tools_dir(context)
    if props.tools_problem(td):
        kinds.SLOT_TABLE_ERROR = "the tools folder is not set (Set up)"
        return {}
    cmd = runner.slots_cmd(runner.default_python(), props.deps_dir(), td)
    t = _slot_thread["t"]
    if t is None or not t.is_alive():
        kinds.SLOT_TABLE_ERROR = "reading the slot table ..."
        t = threading.Thread(target=kinds.load_slot_table, args=(lambda: runner.run(cmd, timeout=120),),
                             daemon=True)
        _slot_thread["t"] = t
        t.start()
        if not bpy.app.background:
            bpy.app.timers.register(_slot_redraw, first_interval=0.2)
    if wait:
        t.join(130)
    return kinds.SLOT_TABLE


class AOM_OT_read_slots(bpy.types.Operator):
    """Read the motion slots' table again from the importer (tools/import_gltf.py --slots)"""
    bl_idname = "aom.read_slots"
    bl_label = "Read the slot table"

    def execute(self, context):
        if not slot_table(context, reload=True, wait=True):
            self.report({"ERROR"}, "slot table: %s" % kinds.SLOT_TABLE_ERROR)
            return {"CANCELLED"}
        return {"FINISHED"}


CLASSES = (AOM_OT_setup_wizard, AOM_OT_setup, AOM_OT_read_slots, AOM_OT_install_pillow, AOM_OT_check_pillow, AOM_OT_build_template, AOM_OT_add_rig, AOM_OT_fill_joints,
           AOM_OT_load_template_nodes, AOM_OT_list_edit, AOM_OT_read_map, AOM_OT_write_map, AOM_OT_fur_colour,
           AOM_OT_grip_rim, AOM_OT_select_material, AOM_OT_export_textures, AOM_OT_load_textures,
           AOM_OT_use_game_texture, AOM_OT_preview_ledges, AOM_OT_export_import)


def register():
    for c in CLASSES:
        bpy.utils.register_class(c)
    if not bpy.app.background:
        bpy.app.timers.register(show_setup_once, first_interval=1.0)
        bpy.app.handlers.load_post.append(_on_load)


def unregister():
    if _on_load in bpy.app.handlers.load_post:
        bpy.app.handlers.load_post.remove(_on_load)
    if bpy.app.timers.is_registered(show_setup_once):
        bpy.app.timers.unregister(show_setup_once)
    remove_ledge_draw()
    free_previews()
    for c in reversed(CLASSES):
        bpy.utils.unregister_class(c)

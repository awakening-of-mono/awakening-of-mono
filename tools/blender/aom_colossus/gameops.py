"""Import from game: a game colossus, character, prop or area into the scene for reference and fitting, from the
player's own copy of the game, marked so no export ever ships it (core/gamedata.py). Also the collision toggle and
the export-side guard."""
import os

import bpy
from bpy.props import BoolProperty, EnumProperty, IntProperty, StringProperty
from mathutils import Matrix, Quaternion

from . import jobrun, props
from .core import gamedata, jobs, runner

KIND_ITEMS = [("colossus", "Colossi", "The sixteen colossi and Dormin"),
              ("character", "Characters", "Every other skinned model: the player, the horse, the girl ..."),
              ("prop", "Props", "A static model with its collision"),
              ("area", "Areas", "The world's ground collision by region, and the stage groups' models and collision"),
              ("terrain", "Map chips", "The open world's streamed ground, one 100 x 100 chip: its near and middle "
               "detail models and the collision under it, in world positions")]


class AOM_GameItem(bpy.types.PropertyGroup):
    id: StringProperty()
    label: StringProperty()
    group: IntProperty()


def _env(context):
    td = props.tools_dir(context)
    tp = props.tools_problem(td)
    if tp:
        raise props.need_setup("Tools folder: " + tp)
    nico = props.nico_path(context)
    npb = props.nico_problem(nico)
    if npb:
        raise props.need_setup("NICO.DAT: " + npb)
    return runner.default_python(), props.deps_dir(), td, nico


def assets_dir(context):
    p = props.prefs(context)
    d = getattr(p, "assets_dir", "") if p else ""
    return bpy.path.abspath(d) if d else gamedata.DEFAULT_ASSETS


def catalog_path(context):
    return os.path.join(assets_dir(context), "catalog.json")


def fill_list(context):
    sc = context.scene
    sc.aom_game_items.clear()
    try:
        cat = gamedata.load_catalog(catalog_path(context))
    except (OSError, ValueError):
        return 0
    for it in gamedata.search(cat, sc.aom_game_kind, sc.aom_game_search):
        r = sc.aom_game_items.add()
        r.id, r.label, r.group = it["id"], it["name"], int(it["group"])
    sc.aom_game_index = min(sc.aom_game_index, max(0, len(sc.aom_game_items) - 1))
    return len(sc.aom_game_items)


def _search_update(self, context):
    fill_list(context)


def catalog_job(context):
    """The job that reads the game's list into the catalog file (read_game_assets.py list --json; cached by the
    tool for this NICO.DAT). Raises RuntimeError on a setup problem."""
    py, deps, td, nico = _env(context)
    os.makedirs(assets_dir(context), exist_ok=True)
    cmd = gamedata.list_cmd(py, deps, td, nico, catalog_path(context), assets_dir(context))
    return jobs.Job("Read the game's list", [("Reading the game's list", cmd)], jobrun.log_path("list"))


# The name field's list, read in the background the first time the dialog opens (not as the one running job, so an
# import can start while it loads): {"job": Job or None, "error": str}.
_names = {"job": None, "error": ""}


def _poll_names():
    job = _names["job"]
    if job is None:
        return None
    st = job.poll()
    if st == jobs.RUNNING:
        return 0.3
    _names["job"] = None
    _names["error"] = "" if st == jobs.DONE else job.message
    try:
        fill_list(bpy.context)
    except (AttributeError, RuntimeError):
        pass
    return None


def load_names(context):
    """Starts reading the game's list in the background unless it is cached or already being read."""
    if gamedata.cached_catalog(catalog_path(context)) or _names["job"] is not None:
        return
    try:
        _names["job"] = catalog_job(context).start()
    except (RuntimeError, OSError) as e:
        _names["error"] = str(e)
        return
    if bpy.app.background:
        _names["job"].wait()
        _poll_names()
    else:
        bpy.app.timers.register(_poll_names, first_interval=0.3)


def _name_search(self, context, edit_text):
    """The names of the chosen kind from the cached catalog, each with its line; while the list is read, a note."""
    cat = gamedata.cached_catalog(catalog_path(context))
    if not cat:
        if _names["job"] is not None:
            return [("loading names...", "the game's list is being read from NICO.DAT; type again in a moment")]
        return [("no names", _names["error"] or "the game's list is not read yet")]
    return gamedata.name_items(cat, self.kind, edit_text)


class AOM_OT_game_catalog(jobrun.JobOperator, bpy.types.Operator):
    """Read the list of the game's colossi, characters, props and areas from your own copy of the game"""
    bl_idname = "aom.game_catalog"
    bl_label = "Read the game's list"

    def job(self, context):
        return catalog_job(context)

    def done(self, context, job):
        return "%d listed" % fill_list(context)


def _mark(idb):
    idb[gamedata.MARK] = True
    return idb


def _material(name, m, textures, asset_dir):
    mat = _mark(bpy.data.materials.new(name))
    mat.use_nodes = True
    bsdf = next((n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    if m.get("surface"):  # a collision surface: the add-on's marks, as the importer reads them
        mat["aom_surface"] = m["surface"]
        mat["aom_climb"] = bool(m.get("climb"))
        if m.get("static"):
            mat["aom_slip"] = bool(m.get("slip"))
            mat["aom_ledge"] = bool(m.get("ledge", True))
        mat["aom_game_attribute"] = m.get("attribute", "")
        mat["aom_game_parts"] = int(m.get("parts", 0))
        if m.get("attribute"):  # the whole word, which the importer writes as it is, and its fields to read
            mat["aom_attribute"] = m["attribute"]
            for k in ("action", "etc", "cam_opt", "dp"):
                if m.get(k):
                    mat["aom_" + k] = int(m[k])
        col = gamedata.KIND_COLOURS.get(m["surface"], (0.6, 0.6, 0.6, 1))
        mat.diffuse_color = col
        if bsdf is not None:
            bsdf.inputs["Base Color"].default_value = col
    tex = m.get("texture")
    if tex and tex in textures and bsdf is not None:
        path = os.path.join(asset_dir, textures[tex])
        img = bpy.data.images.get(tex) or bpy.data.images.load(path, check_existing=True)
        img.name = tex
        _mark(img)
        node = mat.node_tree.nodes.new("ShaderNodeTexImage")
        node.image = img
        mat.node_tree.links.new(node.outputs["Color"], bsdf.inputs["Base Color"])
        mat.node_tree.links.new(node.outputs["Alpha"], bsdf.inputs["Alpha"])
    return mat


def _mesh_object(me_js, coll, arm, textures, asset_dir, prefix):
    me = _mark(bpy.data.meshes.new(prefix + me_js["name"]))
    me.from_pydata([tuple(v) for v in me_js["verts"]], [], [tuple(t) for t in me_js["tris"]])
    for m in me_js["materials"]:
        me.materials.append(_material(prefix + m["name"], m, textures, asset_dir))
    if me_js["tri_material"]:
        me.polygons.foreach_set("material_index", me_js["tri_material"])
    if me_js.get("uvs"):
        uv = me.uv_layers.new(name="UVMap")
        flat = [c for tri in me_js["uvs"] for corner in tri for c in corner]
        uv.data.foreach_set("uv", flat)
    me.update()
    ob = _mark(bpy.data.objects.new(prefix + me_js["name"], me))
    coll.objects.link(ob)
    if me_js["role"] == "collision":
        ob[gamedata.P_COLLISION] = True
        ob.display_type = "SOLID"
        ob.show_wire = True
    if me_js.get("lod"):  # a map chip's middle-ring model: there to compare, hidden
        ob.hide_set(True)
        ob.hide_render = True
    if arm is not None and me_js.get("weights"):
        groups = {}
        for vi, ws in enumerate(me_js["weights"]):
            for bone, w in ws:
                g = groups.get(bone) or ob.vertex_groups.new(name=bone)
                groups[bone] = g
                g.add([vi], float(w), "ADD")
        ob.parent = arm
        mod = ob.modifiers.new("Armature", "ARMATURE")
        mod.object = arm
    elif arm is not None:
        ob.parent = arm
    return ob


def _armature(asset, coll, prefix):
    ad = _mark(bpy.data.armatures.new(prefix + asset["model"]))
    arm = _mark(bpy.data.objects.new(prefix + asset["model"], ad))
    coll.objects.link(arm)
    vl = bpy.context.view_layer
    vl.objects.active = arm
    for o in vl.objects:
        o.select_set(o == arm)
    bpy.ops.object.mode_set(mode="EDIT")
    heads = [Matrix(b["matrix"]).to_translation() for b in asset["bones"]]
    span = max((max(abs(h[k]) for h in heads) for k in range(3)), default=1.0) or 1.0
    ebs = []
    for i, b in enumerate(asset["bones"]):
        eb = ad.edit_bones.new(b["name"])
        kids = [heads[j] for j, c in enumerate(asset["bones"]) if c["parent"] == i and (heads[j] - heads[i]).length
                > 1e-4]
        eb.head = (0, 0, 0)
        eb.tail = (0, 1, 0)
        eb.matrix = Matrix(b["matrix"])
        eb.length = min((k - heads[i]).length for k in kids) if kids else 0.03 * span
        ebs.append(eb)
    for i, b in enumerate(asset["bones"]):
        if b["parent"] >= 0:
            ebs[i].parent = ebs[b["parent"]]
    bpy.ops.object.mode_set(mode="OBJECT")
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
    return arm


def _keys_bulk(act, arm, bone, rots):
    """The bone's rotation keys, one F-curve per channel filled at once. False when this Blender lacks the call."""
    ensure = getattr(act, "fcurve_ensure_for_datablock", None)
    if ensure is None:
        return False
    path = 'pose.bones["%s"].rotation_quaternion' % bone.replace('"', '\\"')
    n = len(rots)
    for c in range(4):
        fc = ensure(arm, path, index=c, group_name=bone)
        fc.keyframe_points.add(n)
        co = [0.0] * (2 * n)
        for f, q in enumerate(rots):
            co[2 * f], co[2 * f + 1] = float(f + 1), float(q[c])
        fc.keyframe_points.foreach_set("co", co)
        fc.keyframe_points.foreach_set("interpolation", [1] * n)  # LINEAR: the game blends poses linearly
        fc.update()
    return True


def _actions(asset, arm, prefix):
    made = []
    bones = asset["bones"]
    for mo in asset.get("motions") or []:
        act = _mark(bpy.data.actions.new(prefix + mo["name"]))
        act.use_fake_user = True
        if arm.animation_data is None:
            arm.animation_data_create()
        arm.animation_data.action = act
        bulk = True
        for i, rots in enumerate(mo["rotations"]):
            if rots and arm.pose.bones.get(bones[i]["name"]) is not None and bulk:
                bulk = _keys_bulk(act, arm, bones[i]["name"], rots)
                if bulk:
                    continue
            if not rots:
                continue
            pb = arm.pose.bones.get(bones[i]["name"])
            if pb is None:
                continue
            for f, q in enumerate(rots):
                pb.rotation_quaternion = Quaternion(q)
                pb.keyframe_insert("rotation_quaternion", frame=f + 1)
        made.append(act)
    if arm.animation_data is not None:
        arm.animation_data.action = None
    for pb in arm.pose.bones:
        pb.rotation_quaternion = (1, 0, 0, 0)
    return made


def build(context, asset, asset_dir):
    """The scene objects of an asset read from the game: one collection marked as game data, the visible meshes, an
    armature when it has bones, a `Collision` collection with the collision meshes (surface-marked materials), and
    actions for the motions. -> the collection."""
    prefix = "game_%s_" % asset["id"]
    root = _mark(bpy.data.collections.new("%s (game)" % asset["name"]))
    root["aom_game_id"] = asset["id"]
    context.scene.collection.children.link(root)
    col = _mark(bpy.data.collections.new("%s %s" % (gamedata.COLLECTION, asset["id"])))
    root.children.link(col)
    arm = _armature(asset, root, prefix) if asset.get("bones") else None
    textures = asset.get("textures") or {}
    for me in asset["meshes"]:
        _mesh_object(me, col if me["role"] == "collision" else root, arm, textures, asset_dir, prefix)
    if arm is not None:
        _actions(asset, arm, prefix)
    return root


class AOM_OT_import_from_game(jobrun.JobOperator, bpy.types.Operator):
    """Import a colossus, character, prop or area from your own copy of the game, for reference and fitting. It is
    marked as the game's: an export that holds any of it is refused"""
    bl_idname = "aom.import_from_game"
    bl_label = "Import from game"
    bl_options = {"REGISTER", "UNDO"}
    kind: EnumProperty(name="Kind", items=KIND_ITEMS)
    name: StringProperty(name="Name", search=_name_search, search_options={"SUGGESTION"},
                         description="The name or id in the game's list (Phaedra, player_A, 2236 ...): type to search "
                         "the chosen kind")
    motions: BoolProperty(name="Motions", default=False, description="Also the motions, as actions")
    textures: BoolProperty(name="Textures", default=True)

    def invoke(self, context, event):
        sc = context.scene
        if 0 <= sc.aom_game_index < len(sc.aom_game_items):
            it = sc.aom_game_items[sc.aom_game_index]
            self.kind, self.name = sc.aom_game_kind, it.label if sc.aom_game_kind == "colossus" else it.id
        load_names(context)  # in the background: the dialog opens at once, the name field says "loading names..."
        return context.window_manager.invoke_props_dialog(self)

    def job(self, context):
        cat = gamedata.cached_catalog(catalog_path(context))
        kind_label = dict((k, l) for k, l, _ in KIND_ITEMS)[self.kind]
        if not self.name.strip() or self.name in ("loading names...", "no names"):
            raise RuntimeError("Name: pick one of the %s (type in the field to search)" % kind_label.lower())
        if cat and gamedata.find_item(cat, self.kind, self.name) is None:
            near = [v for v, _ in gamedata.name_items(cat, self.kind, self.name.strip()[:3])][:5]
            raise RuntimeError("No %s named \"%s\" in the game's list%s" % (
                kind_label.lower().rstrip("s") if self.kind != "colossus" else "colossus", self.name,
                ("; did you mean " + ", ".join(near) + "?") if near else "; type in the field to search it"))
        py, deps, td, nico = _env(context)
        cmd = gamedata.read_cmd(py, deps, td, nico, self.kind, self.name, assets_dir(context), self.motions,
                                self.textures)
        return jobs.Job("Import %s from the game" % self.name, [("Reading %s" % self.name, cmd)],
                        jobrun.log_path("read"))

    def done(self, context, job):
        line = next((ln for ln in reversed(job.lines) if ln.startswith("bones ")), "")
        if not line:
            raise RuntimeError("the reader wrote no asset (see the log)")
        ident = line.rsplit("-> ", 1)[-1].strip()
        asset = gamedata.load_asset(ident)
        if context.mode != "OBJECT":
            bpy.ops.object.mode_set(mode="OBJECT")
        root = build(context, asset, os.path.dirname(ident))
        acts = len(asset.get("motions") or [])
        return ("%s: %d objects%s into the collection \"%s\" (the game's: never exported); its files in %s" % (
            asset["name"], len(root.all_objects), ", %d actions" % acts if acts else "", root.name,
            os.path.dirname(ident)))


class AOM_OT_toggle_collision(bpy.types.Operator):
    """Mark the selected meshes as the model's collision (or unmark them): the importer builds the game's collision
    from these meshes only, and the visible mesh then only draws"""
    bl_idname = "aom.toggle_collision"
    bl_label = "Collision mesh"
    bl_options = {"REGISTER", "UNDO"}
    on: BoolProperty(default=True)

    def execute(self, context):
        n = 0
        for ob in context.selected_objects:
            if ob.type == "MESH":
                ob[gamedata.P_COLLISION] = bool(self.on)
                n += 1
        self.report({"INFO"}, "%d meshes %s" % (n, "marked collision" if self.on else "unmarked"))
        return {"FINISHED"}


def game_data_in(ob):
    """What of the game's an export of `ob` (the armature and its meshes) would carry: [(kind, name)]."""
    found = []
    obs = [ob] + list(ob.children_recursive)
    for o in obs:
        if o.get(gamedata.MARK):
            found.append(("object", o.name))
        data = getattr(o, "data", None)
        if data is not None and data.get(gamedata.MARK):
            found.append(("data", data.name))
        for slot in getattr(o, "material_slots", ()):
            m = slot.material
            if m is None:
                continue
            if m.get(gamedata.MARK):
                found.append(("material", m.name))
            if m.use_nodes and m.node_tree:
                for n in m.node_tree.nodes:
                    img = getattr(n, "image", None)
                    if img is not None and img.get(gamedata.MARK):
                        found.append(("image", img.name))
    for a in bpy.data.actions:
        if a.get(gamedata.MARK) and ob.type == "ARMATURE" and ob.animation_data is not None and \
                ob.animation_data.action == a:
            found.append(("action", a.name))
    return found


def mark_collision_objects(ob):
    """Writes P_COLLISION on the meshes under `ob` that sit in a `Collision` collection, so the export carries it."""
    n = 0
    for o in ob.children_recursive:
        if o.type == "MESH" and any(gamedata.is_collision_collection(c.name) for c in o.users_collection):
            o[gamedata.P_COLLISION] = True
            n += 1
    return n


class AOM_UL_game(bpy.types.UIList):
    def draw_item(self, context, layout, data, item, icon, active_data, active_propname, index):
        layout.label(text=item.label, icon="OUTLINER_OB_ARMATURE" if context.scene.aom_game_kind in (
            "colossus", "character") else "MESH_DATA")


class AOM_PT_game(bpy.types.Panel):
    bl_label = "Import from game"
    bl_space_type = "VIEW_3D"
    bl_region_type = "UI"
    bl_category = "Colossus"
    bl_options = {"DEFAULT_CLOSED"}

    def draw(self, context):
        sc = context.scene
        lay = self.layout
        lay.label(text="From your own copy, for reference: never exported", icon="INFO")
        lay.operator("aom.game_catalog", icon="FILE_REFRESH")
        lay.prop(sc, "aom_game_kind", expand=True)
        lay.prop(sc, "aom_game_search", icon="VIEWZOOM", text="")
        lay.template_list("AOM_UL_game", "", sc, "aom_game_items", sc, "aom_game_index", rows=6)
        lay.operator("aom.import_from_game", icon="IMPORT")
        box = lay.box()
        box.label(text="Collision of your model")
        row = box.row()
        row.operator("aom.toggle_collision", text="Mark collision", icon="MOD_PHYSICS").on = True
        row.operator("aom.toggle_collision", text="Unmark", icon="X").on = False
        ob = context.active_object
        if ob is not None and ob.type == "MESH":
            on = bool(ob.get(gamedata.P_COLLISION)) or any(gamedata.is_collision_collection(c.name)
                                                           for c in ob.users_collection)
            box.label(text="%s: %s" % (ob.name, "collision" if on else "drawn"),
                      icon="MOD_PHYSICS" if on else "MESH_DATA")


def menu_import(self, context):
    self.layout.operator("aom.import_from_game", text="Awakening of Mono: from the game")


CLASSES = (AOM_GameItem, AOM_OT_game_catalog, AOM_OT_import_from_game, AOM_OT_toggle_collision, AOM_UL_game,
           AOM_PT_game)


def register():
    for c in CLASSES:
        bpy.utils.register_class(c)
    bpy.types.Scene.aom_game_items = bpy.props.CollectionProperty(type=AOM_GameItem)
    bpy.types.Scene.aom_game_index = IntProperty()
    bpy.types.Scene.aom_game_kind = EnumProperty(name="Kind", items=KIND_ITEMS, update=_search_update)
    bpy.types.Scene.aom_game_search = StringProperty(name="Search", update=_search_update,
                                                     options={"TEXTEDIT_UPDATE"})
    bpy.types.TOPBAR_MT_file_import.append(menu_import)


def unregister():
    bpy.types.TOPBAR_MT_file_import.remove(menu_import)
    for k in ("aom_game_search", "aom_game_kind", "aom_game_index", "aom_game_items"):
        delattr(bpy.types.Scene, k)
    for c in reversed(CLASSES):
        bpy.utils.unregister_class(c)

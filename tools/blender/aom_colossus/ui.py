"""The add-on's panels: the 3D view's sidebar tab "Colossus", the material's marks in Material Properties and a
bone's chain in Bone Properties."""
import os

import bpy

from . import jobrun, ops, props
from .core import gamedata, kinds, texindex

SECTION_ICONS = {"Result": "INFO", "Verdicts": "CHECKMARK", "Model": "MESH_DATA", "Materials": "MATERIAL",
                 "Ledges": "EDGESEL", "Root heights": "ARMATURE_DATA", "Textures": "TEXTURE", "Export": "EXPORT"}


def draw_preferences(p, layout):
    col = layout.column()
    col.prop(p, "tools_dir")
    tp = props.tools_problem(props.tools_dir())
    col.label(text=("Tools: " + tp) if tp else "Tools: %s" % (
        "bundled with the add-on" if props.tools_bundled() else props.tools_dir()),
        icon="ERROR" if tp else "CHECKMARK")
    col.prop(p, "nico")
    npb = props.nico_problem(props.nico_path())
    col.label(text=("NICO.DAT: " + npb) if npb else "NICO.DAT: found", icon="ERROR" if npb else "CHECKMARK")
    col.prop(p, "work_dir")
    col.prop(p, "textures_dir")
    col.prop(p, "assets_dir")
    box = layout.box()
    box.label(text="The tools run with Blender's own Python, which has numpy; they also need Pillow and xxhash.")
    row = box.row()
    row.enabled = not jobrun.busy()
    row.operator("aom.install_pillow", icon="IMPORT")
    row.operator("aom.check_pillow", icon="CHECKMARK")
    if p.pillow_status:
        box.label(text=p.pillow_status)
    jobrun.draw_job(layout)


class AOM_PT_material(bpy.types.Panel):
    bl_label = "Colossus surface"
    bl_space_type = "PROPERTIES"
    bl_region_type = "WINDOW"
    bl_context = "material"

    @classmethod
    def poll(cls, context):
        return context.material is not None

    def draw(self, context):
        m = context.material
        col = self.layout.column()
        col.prop(m, "aom_kind")
        col.prop(m, "aom_climb")
        col.prop(m, "aom_weak_point")
        row = col.row()
        row.prop(m, "aom_overlay")
        row.prop(m, "aom_death_mask")
        row = col.row()
        row.enabled = m.aom_weak_point > 0
        row.prop(m, "aom_weak_texture")
        col.prop(m, "aom_game_texture")
        col.prop(m, "aom_game_overlay")
        img = ops._base_image(m)
        if m.aom_game_texture and img is not None and img.packed_file:
            col.label(text="The preview image is packed into the .blend: unpack it", icon="ERROR")
        if context.mode == "EDIT_MESH":
            col.operator("aom.grip_rim", icon="HAND")
        box = self.layout.box()
        box.label(text="Collision attribute, advanced (-1: the kind's)")
        for prop, table in (("aom_action", kinds.ACTIONS), ("aom_etc", kinds.ETCS), ("aom_cam_opt", kinds.CAM_OPTS)):
            row = box.row()
            row.prop(m, prop)
            v = getattr(m, prop)
            row.label(text=props.field_name(table, v) if v >= 0 else "")
        box.prop(m, "aom_dp")
        box.prop(m, "aom_attribute")


class _ColossusPanel:
    bl_space_type = "VIEW_3D"
    bl_region_type = "UI"
    bl_category = "Colossus"

    @classmethod
    def poll(cls, context):
        return props.colossus_object(context) is not None


def _chain_bone(context):
    """The active bone's pose bone, in every mode (Edit mode's bone is found by name)."""
    ob = getattr(context, "object", None)
    if ob is None or ob.type != "ARMATURE":
        return None
    b = (getattr(context, "active_pose_bone", None) or getattr(context, "bone", None) or
         getattr(context, "edit_bone", None) or ob.data.bones.active)
    return ob.pose.bones.get(b.name) if b is not None else None


class AOM_PT_bone_chain(bpy.types.Panel):
    bl_label = "Colossus chain"
    bl_space_type = "PROPERTIES"
    bl_region_type = "WINDOW"
    bl_context = "bone"

    @classmethod
    def poll(cls, context):
        return _chain_bone(context) is not None

    def draw_header(self, context):
        self.layout.prop(_chain_bone(context), "aom_chain_on", text="")

    def draw(self, context):
        pb = _chain_bone(context)
        col = self.layout.column()
        if not pb.aom_chain_on:
            col.label(text="Tick to swing this bone and the ones below it (hair, a tail, a hanging chain)")
            return
        col.prop_search(pb, "aom_chain_to", context.object.data, "bones")
        to = context.object.data.bones.get(pb.aom_chain_to) if pb.aom_chain_to else None
        if to is None:
            col.label(text="Pick the run's last bone", icon="ERROR")
        else:
            k = to
            while k is not None and k.name != pb.name:
                k = k.parent
            if k is None:
                col.label(text="%s is not below %s" % (to.name, pb.name), icon="ERROR")
        col.prop(pb, "aom_chain_nodes")
        col.label(text="-1: the default (Agro's long chains)")
        for key, _, _ in props.CHAIN_VALUES:
            col.prop(pb, "aom_chain_" + key)
        c = pb.get(props.CHAIN_KEY)
        n = len(c.get("colliders") or []) if c is not None else 0
        col.label(text=("%d colliders (in the custom property aom_chain or the map's chains)" % n) if n else
                  "Colliders: in the custom property aom_chain or the map's chains")


class AOM_PT_main(bpy.types.Panel):
    bl_label = "Colossus"
    bl_space_type = "VIEW_3D"
    bl_region_type = "UI"
    bl_category = "Colossus"

    def draw(self, context):
        lay = self.layout
        checks = props.setup_checks(context)
        box = lay.box()
        if not all(ok for _, ok, _ in checks):
            box.label(text="Before you start:")
        for what, ok, detail in checks:
            box.label(text=what if ok else "%s: %s" % (what, detail), icon="CHECKMARK" if ok else "ERROR")
        if not all(ok for _, ok, _ in checks[:3]):
            box.operator("aom.setup", icon="PREFERENCES")
        box.operator("aom.build_template", icon="FILE_REFRESH")
        box.operator("aom.add_rig", icon="ARMATURE_DATA")
        ob = props.colossus_object(context)
        if ob is None:
            lay.label(text="Select the colossus's armature or mesh")
            return
        st = ob.aom_colossus
        col = lay.column()
        col.label(text=ob.name, icon="OUTLINER_OB_ARMATURE")
        col.prop(st, "name")
        col.prop(st, "mod_dir")
        col.prop(st, "rename_to")
        col.prop(st, "about")
        row = col.row()
        row.prop(st, "scale")
        row.prop(st, "fps")
        row = col.row()
        row.operator("aom.read_map", icon="FILE_FOLDER")
        row.operator("aom.write_map", icon="FILE_TICK")


class AOM_PT_joints(_ColossusPanel, bpy.types.Panel):
    bl_label = "Joints"
    bl_parent_id = "AOM_PT_main"
    bl_options = {"DEFAULT_CLOSED"}

    def draw(self, context):
        ob = props.colossus_object(context)
        st = ob.aom_colossus
        lay = self.layout
        row = lay.row()
        row.operator("aom.fill_joints", icon="BONE_DATA")
        row.operator("aom.load_template_nodes", icon="FILE_REFRESH")
        nodes = set(filter(None, st.template_nodes.split(",")))
        for i, j in enumerate(st.joints):
            row = lay.row(align=True)
            row.prop_search(j, "bone", ob.data, "bones", text="")
            row.prop(j, "node", text="")
            rm = row.operator("aom.list_edit", text="", icon="X")
            rm.prop, rm.index, rm.add = "joints", i, False
            if j.node:
                bad = nodes and j.node not in nodes
                lay.label(text=("not a template node" if bad else kinds.node_note(j.node)),
                          icon="ERROR" if bad else "BLANK1")
        add = lay.operator("aom.list_edit", text="Add a joint", icon="ADD")
        add.prop, add.add = "joints", True
        if not any(j.node == "Bone_KOSI" for j in st.joints):
            lay.label(text="Map a joint to Bone_KOSI, the template's root", icon="ERROR")


class AOM_PT_motions(_ColossusPanel, bpy.types.Panel):
    bl_label = "Motions"
    bl_parent_id = "AOM_PT_main"
    bl_options = {"DEFAULT_CLOSED"}

    def draw(self, context):
        ob = props.colossus_object(context)
        st = ob.aom_colossus
        lay = self.layout
        table = ops.slot_table(context)
        row = lay.row()
        row.label(text="Slots: the template's 15 records, played by the game's own rows by index")
        row.operator("aom.read_slots", text="", icon="FILE_REFRESH")
        if not table:
            reading = kinds.SLOT_TABLE_ERROR.startswith("reading")
            lay.label(text=kinds.SLOT_TABLE_ERROR if reading else "No slot table: %s" % kinds.SLOT_TABLE_ERROR,
                      icon="SORTTIME" if reading else "ERROR")
        if len(st.motions) != len(kinds.SLOT_NAMES):
            lay.label(text="Add the rig or open a map to list the 15 slots")
        slotted = set()
        for r in st.motions:
            s = table.get(r.slot)
            box = lay.box()
            row = box.row()
            row.label(text=r.slot, icon="LOOP_FORWARDS" if s and s["loop"] else "PLAY")
            row.prop_search(r, "action", bpy.data, "actions", text="")
            if r.action:
                slotted.add(r.action)
            if s:
                box.label(text=kinds.slot_flags(s), icon="ERROR" if s["host"] and not r.action else "BLANK1")
                _wrapped(box, "Played by " + s["plays"])
        lay.label(text="An empty slot holds the rest pose (additive slots) or stand's. A loop's last pose must "
                   "repeat its first.")
        lay.separator()
        lay.label(text="Every action is also a motion of its own, played by its name (colossus.motion):")
        own = [a for a in bpy.data.actions if not a.get(gamedata.MARK)]
        if not own:
            lay.label(text="No actions yet")
        for a in own:
            box = lay.box()
            row = box.row()
            row.label(text=a.name, icon="ACTION")
            row.label(text="slot " + ", ".join(r.slot for r in st.motions if r.action == a.name)
                      if a.name in slotted else "named")
            col = box.column(align=True)
            row = col.row(align=True)
            row.prop(a, "aom_motion_loop", text="")
            row.prop(a, "aom_motion_ik", text="")
            row.prop(a, "aom_motion_look", text="")
            row = col.row(align=True)
            row.prop(a, "aom_motion_rate")
            row.prop(a, "aom_motion_like", text="")
            row = col.row(align=True)
            row.prop(a, "aom_motion_blend_in")
            row.prop(a, "aom_motion_blend_out")
        if any(a.get(gamedata.MARK) for a in bpy.data.actions):
            lay.label(text="The game's own actions (Import from game) are reference only and not listed",
                      icon="INFO")


def _wrapped(lay, text, width=70):
    line = ""
    for w in text.split():
        if line and len(line) + 1 + len(w) > width:
            lay.label(text=line)
            line = w
        else:
            line = (line + " " + w).strip()
    if line:
        lay.label(text=line)


class AOM_PT_body(_ColossusPanel, bpy.types.Panel):
    bl_label = "Body"
    bl_parent_id = "AOM_PT_main"
    bl_options = {"DEFAULT_CLOSED"}

    def draw(self, context):
        ob = props.colossus_object(context)
        st = ob.aom_colossus
        lay = self.layout
        col = lay.column()
        col.prop(st, "default_surface")
        col.prop(st, "surface")
        for i, r in enumerate(st.surfaces):
            row = col.row(align=True)
            row.prop(r, "kind", text="")
            row.prop(r, "record")
            rm = row.operator("aom.list_edit", text="", icon="X")
            rm.prop, rm.index, rm.add = "surfaces", i, False
        add = col.operator("aom.list_edit", text="A kind drawn otherwise", icon="ADD")
        add.prop, add.add = "surfaces", True
        col.separator()
        col.label(text="Clear flags (template record, bits)")
        for i, r in enumerate(st.clear_flags):
            row = col.row(align=True)
            row.prop(r, "record")
            row.prop(r, "flags")
            rm = row.operator("aom.list_edit", text="", icon="X")
            rm.prop, rm.index, rm.add = "clear_flags", i, False
        add = col.operator("aom.list_edit", text="Clear flags", icon="ADD")
        add.prop, add.add = "clear_flags", True
        col.separator()
        row = col.row()
        row.prop(st, "ledges")
        row.operator("aom.preview_ledges", icon="EDGESEL").clear = False
        row.operator("aom.preview_ledges", text="", icon="X").clear = True
        col.separator()
        col.label(text="Feet: the nodes it stands on (colossus.spawn feet)")
        for i, f in enumerate(st.feet):
            row = col.row(align=True)
            row.prop_search(f, "name", ob.data, "bones", text="")
            rm = row.operator("aom.list_edit", text="", icon="X")
            rm.prop, rm.index, rm.add = "feet", i, False
        add = col.operator("aom.list_edit", text="A foot", icon="ADD")
        add.prop, add.add = "feet", True
        col.separator()
        col.label(text="Leg IK: upper, lower (bent at rest), foot[, toe]")
        for i, leg in enumerate(st.ik_legs):
            box = col.box()
            row = box.row(align=True)
            for k in ("upper", "lower", "foot", "toe"):
                row.prop_search(leg, k, ob.data, "bones", text="")
            rm = row.operator("aom.list_edit", text="", icon="X")
            rm.prop, rm.index, rm.add = "ik_legs", i, False
        add = col.operator("aom.list_edit", text="A leg", icon="ADD")
        add.prop, add.add = "ik_legs", True
        if st.ik_legs:
            col.prop(st, "ik_use")
            if st.ik_use:
                col.prop(st, "ik_spawn_scale")
                col.prop(st, "ik_motions")
        col.separator()
        col.prop(st, "extra_json")


class AOM_PT_fur(_ColossusPanel, bpy.types.Panel):
    bl_label = "Fur shells"
    bl_parent_id = "AOM_PT_main"
    bl_options = {"DEFAULT_CLOSED"}

    def draw_header(self, context):
        self.layout.prop(props.colossus_object(context).aom_colossus, "fur", text="")

    def draw(self, context):
        st = props.colossus_object(context).aom_colossus
        col = self.layout.column()
        col.active = st.fur
        col.prop(st, "fur_shells")
        col.prop(st, "fur_length")
        col.prop(st, "fur_record")
        col.prop(st, "fur_texture_mode")
        if st.fur_texture_mode == "GAME":
            col.prop(st, "fur_game")
        else:
            col.prop(st, "fur_slot")
            col.prop(st, "fur_file")
            col.prop(st, "fur_size")
            col.prop(st, "fur_tex_name")
        row = col.row()
        row.prop(st, "fur_use_colour")
        sub = row.row()
        sub.active = st.fur_use_colour
        sub.prop(st, "fur_colour", text="")
        col.operator("aom.fur_colour", icon="EYEDROPPER")
        for use, val in (("fur_use_coverage", "fur_coverage"), ("fur_use_tint", "fur_tint")):
            row = col.row()
            row.prop(st, use)
            sub = row.row()
            sub.active = getattr(st, use)
            sub.prop(st, val, text="")


class AOM_PT_textures(_ColossusPanel, bpy.types.Panel):
    bl_label = "Textures"
    bl_parent_id = "AOM_PT_main"
    bl_options = {"DEFAULT_CLOSED"}

    def draw(self, context):
        ob = props.colossus_object(context)
        st = ob.aom_colossus
        lay = self.layout
        lay.label(text="Your own images (each its own texture in the game)")
        for i, t in enumerate(st.textures):
            box = lay.box()
            row = box.row(align=True)
            row.prop_search(t, "image", bpy.data, "images", text="")
            rm = row.operator("aom.list_edit", text="", icon="X")
            rm.prop, rm.index, rm.add = "textures", i, False
            row = box.row(align=True)
            row.prop(t, "index")
            row.prop(t, "size")
            row.prop(t, "tex_name")
        add = lay.operator("aom.list_edit", text="An image", icon="ADD")
        add.prop, add.add = "textures", True


class AOM_UL_game_textures(bpy.types.UIList):
    def draw_item(self, context, layout, data, item, icon, active_data, active_propname, index):
        ic = ops.preview_icon(item.file) if item.file else 0  # 0 while it loads (a timer loads a few at a time)
        row = layout.row()
        if ic:
            row.label(text=item.name, icon_value=ic)
        else:
            row.label(text=item.name, icon="TEXTURE")
        row.label(text="%s %s" % (item.kind, item.size))
        row.label(text="stages %s" % (item.stages or "none"))


class AOM_PT_game_textures(_ColossusPanel, bpy.types.Panel):
    bl_label = "Game textures"
    bl_parent_id = "AOM_PT_main"
    bl_options = {"DEFAULT_CLOSED"}

    def draw(self, context):
        ob = props.colossus_object(context)
        st = ob.aom_colossus
        lay = self.layout
        lay.label(text=props.textures_dir(context), icon="FILE_FOLDER")
        row = lay.row()
        row.operator("aom.export_textures", icon="EXPORT")
        row.operator("aom.load_textures", icon="FILE_REFRESH")
        row = lay.row()
        row.prop(st, "tex_filter", text="")
        row.prop(st, "tex_kind", text="")
        lay.template_list("AOM_UL_game_textures", "", st, "tex_entries", st, "tex_index", rows=6)
        if 0 <= st.tex_index < len(st.tex_entries):
            e = st.tex_entries[st.tex_index]
            ic = ops.preview_icon(e.file) if e.file else 0
            if ic:
                lay.template_icon(icon_value=ic, scale=6.0)
            elif e.file:
                lay.label(text="loading the preview ...", icon="SORTTIME")
            lay.label(text="%s: %s, %s; models %s" % (e.name, e.kind, e.size, e.models or "none"))
            row = lay.row()
            u = row.operator("aom.use_game_texture", text="Base colour of the active material")
            u.name, u.overlay = e.name, False
            u = row.operator("aom.use_game_texture", text="Overlay")
            u.name, u.overlay = e.name, True
        used = ops.used_game_textures(ob)
        if used:
            try:
                rows = texindex.read_index(props.textures_dir(context))
                stages, missing, none = texindex.propose_stages(rows, used)
            except (OSError, ValueError):
                stages, missing, none = [], used, []
            lay.label(text="Used: %s" % ", ".join(used))
            if stages:
                lay.label(text="texture_stages = { %d }   (any of %s)" % (stages[0], ", ".join(map(str, stages))),
                          icon="CHECKMARK")
            elif not missing:
                lay.label(text="No one stage holds them all: prefer textures of one colossus", icon="ERROR")
            if missing:
                lay.label(text="Not in the index: %s" % ", ".join(missing), icon="QUESTION")


class AOM_PT_export(_ColossusPanel, bpy.types.Panel):
    bl_label = "Export and import"
    bl_parent_id = "AOM_PT_main"

    def draw(self, context):
        ob = props.colossus_object(context)
        st = ob.aom_colossus
        lay = self.layout
        row = lay.row()
        row.scale_y = 1.4
        row.operator("aom.export_import", icon="EXPORT").dry_run = False
        row.operator("aom.export_import", text="Check only", icon="VIEWZOOM").dry_run = True
        sec = None
        for r in st.report:
            if r.section != sec:
                sec = r.section
                lay.label(text=sec, icon=SECTION_ICONS.get(sec, "DOT"))
            row = lay.row()
            row.alert = r.problem
            if r.material and not r.text.startswith("  "):
                row.operator("aom.select_material", text="", icon="RESTRICT_SELECT_OFF").material = r.material
            row.label(text=r.text)
        if st.report:
            lay.label(text="The full log is the text block aom_import_log")


CLASSES = (AOM_PT_material, AOM_PT_bone_chain, AOM_PT_main, AOM_PT_joints, AOM_PT_motions, AOM_PT_body, AOM_PT_fur, AOM_PT_textures,
           AOM_UL_game_textures, AOM_PT_game_textures, AOM_PT_export)


def register():
    for c in CLASSES:
        bpy.utils.register_class(c)


def unregister():
    for c in reversed(CLASSES):
        bpy.utils.unregister_class(c)

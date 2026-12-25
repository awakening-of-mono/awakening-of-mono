"""The add-on's settings: the material marks (as the custom properties the importer reads), the colossus's map
settings on its armature object, and the preferences."""
import json
import os

import bpy
from bpy.props import (BoolProperty, CollectionProperty, EnumProperty, FloatProperty, FloatVectorProperty,
                       IntProperty, IntVectorProperty, PointerProperty, StringProperty)

from .core import kinds, mapfile, runner

KIND_ITEMS = [("NONE", "From the name", "The material's name or the map's default surface decides")] + [
    (k, k, v[0] + (", climbable" if v[1] else ", not climbable")) for k, v in kinds.KINDS.items()]
KIND_ONLY_ITEMS = [(k, k, v[0]) for k, v in kinds.KINDS.items()]


# ------------------------------------------------------------------------------- material marks
# Virtual properties: each reads and writes the aom_* custom property itself, so the glTF export's "Include, Custom
# Properties" carries exactly what the importer reads and nothing of the add-on's own.

def _getter(key, default):
    def get(self):
        return self.get(key, default)
    return get


def _kind_get(self):
    v = self.get(kinds.P_SURFACE)
    return 0 if v not in kinds.KINDS else 1 + list(kinds.KINDS).index(v)


def _kind_set(self, i):
    if i == 0:
        self.pop(kinds.P_SURFACE, None)
    else:
        self[kinds.P_SURFACE] = list(kinds.KINDS)[i - 1]


def _climb_get(self):
    v = self.get(kinds.P_CLIMB)
    return 0 if v is None else (1 if bool(v) else 2)


def _climb_set(self, i):
    if i == 0:
        self.pop(kinds.P_CLIMB, None)
    else:
        self[kinds.P_CLIMB] = i == 1


def _int_prop(key):
    def get(self):
        return int(self.get(key, 0) or 0)

    def set_(self, v):
        if v:
            self[key] = int(v)
        else:
            self.pop(key, None)
    return get, set_


def _bool_prop(key):
    def get(self):
        return bool(self.get(key, False))

    def set_(self, v):
        if v:
            self[key] = True
        else:
            self.pop(key, None)
    return get, set_


def _str_prop(key):
    def get(self):
        return str(self.get(key, "") or "")

    def set_(self, v):
        v = v.strip()
        if v:
            self[key] = v
        else:
            self.pop(key, None)
    return get, set_


def _field_prop(key):
    """A whole-number attribute field: -1 unset (the importer keeps the kind's value)."""
    def get(self):
        v = self.get(key)
        return -1 if v is None else int(v)

    def set_(self, v):
        if v < 0:
            self.pop(key, None)
        else:
            self[key] = int(v)
    return get, set_


def field_name(table, v):
    """The game's name of a field value from kinds' tables, or its number."""
    return table[v][0] if v in table else ("unset" if v < 0 else "%d (not used on the colossi)" % v)


def register_material_props():
    T = bpy.types.Material
    g, s = _field_prop(kinds.P_ACTION)
    T.aom_action = IntProperty(name="Action", min=-1, max=31, get=g, set=s,
                               description="ACTION (bits 26-30): -1 the kind's; 25 push wall, 28 horse slip, 29 "
                               "two-hand edge ... (the label names it)")
    g, s = _field_prop(kinds.P_ETC)
    T.aom_etc = IntProperty(name="Etc", min=-1, max=31, get=g, set=s,
                            description="ETC (bits 31-35): -1 none; 14 the sword bounces, 7 arrows pass, 20 danger floor")
    g, s = _field_prop(kinds.P_CAM_OPT)
    T.aom_cam_opt = IntProperty(name="Camera option", min=-1, max=15, get=g, set=s,
                                description="CAM_OPT (bits 42-45): -1 none; 1 the camera's ray passes through")
    g, s = _field_prop(kinds.P_DP)
    T.aom_dp = IntProperty(name="DP", min=-1, max=127, get=g, set=s,
                           description="DP (bits 47-53): -1 none; 73, 82, 83 and 68 occur on the colossi")
    g, s = _str_prop(kinds.P_ATTRIBUTE)
    T.aom_attribute = StringProperty(name="Whole word", get=g, set=s,
                                     description="A whole 64-bit attribute word (0x64000003) written as it is, over "
                                     "the kind and the fields (a weak point still sets its PARTS)")
    T.aom_kind = EnumProperty(name="Kind", items=KIND_ITEMS, get=_kind_get, set=_kind_set,
                              description="What the part is made of (aom_surface)")
    T.aom_climb = EnumProperty(name="Climbable", items=[
        ("DEFAULT", "As the kind", "Skin and fur are climbable, the hard kinds are not"),
        ("YES", "Climbable", "The player can grab it (aom_climb true)"),
        ("NO", "Not climbable", "The player slips off (aom_climb false)")], get=_climb_get, set=_climb_set)
    g, s = _int_prop(kinds.P_WEAK)
    T.aom_weak_point = IntProperty(name="Weak point", min=0, max=kinds.MAX_WEAK, get=g, set=s,
                                   description="0: none; 1 to 12: the weak point the mod opens by that number")
    g, s = _bool_prop(kinds.P_OVERLAY)
    T.aom_overlay = BoolProperty(name="Overlay", get=g, set=s, description="The Occlusion image on the second UV "
                                 "map is a second texture drawn over the base colour (moss, dirt)")
    g, s = _bool_prop(kinds.P_DEATH)
    T.aom_death_mask = BoolProperty(name="Death mask", get=g, set=s,
                                    description="The black blood of the colossus's death spreads over this material")
    g, s = _bool_prop(kinds.P_WEAK_TEX)
    T.aom_weak_texture = BoolProperty(name="Weak-point glow", get=g, set=s,
                                      description="This material's textures (base colour, then overlay) glow with its "
                                      "weak point: shown as the sword's light nears, flared and faded once the point "
                                      "is cleared. Needs a weak point")
    g, s = _str_prop(kinds.P_GAME_TEX)
    T.aom_game_texture = StringProperty(name="Game texture", get=g, set=s,
                                        description="One of the game's textures, by name, drawn instead of the "
                                        "material's image (the image is only your preview)")
    g, s = _str_prop(kinds.P_GAME_OVERLAY)
    T.aom_game_overlay = StringProperty(name="Game overlay", get=g, set=s,
                                        description="One of the game's textures drawn as the second texture")


def unregister_material_props():
    for k in ("aom_kind", "aom_climb", "aom_weak_point", "aom_overlay", "aom_death_mask", "aom_weak_texture",
              "aom_game_texture", "aom_game_overlay", "aom_action", "aom_etc", "aom_cam_opt", "aom_dp", "aom_attribute"):
        if hasattr(bpy.types.Material, k):
            delattr(bpy.types.Material, k)


# ------------------------------------------------------------------------------- motion options
# On the action, as the importer reads them from the glTF animation's extras (kinds.ACTION_PROPS); unset means the
# importer's default (a slot's own way, or the stand-like record of `like`).

def _tri_prop(key):
    def get(self):
        v = self.get(key)
        return 0 if v is None else (1 if bool(v) else 2)

    def set_(self, i):
        if i == 0:
            self.pop(key, None)
        else:
            self[key] = i == 1
    return get, set_


def _num_prop(key, unset):
    def get(self):
        v = self.get(key)
        return unset if v is None else float(v)

    def set_(self, v):
        if v == unset or (unset == -1.0 and v < 0):
            self.pop(key, None)
        else:
            self[key] = int(v) if float(v).is_integer() else round(float(v), 4)
    return get, set_


def _like_get(self):
    v = self.get("aom_like")
    return 0 if v not in kinds.SLOT_NAMES else 1 + kinds.SLOT_NAMES.index(v)


def _like_set(self, i):
    if i == 0:
        self.pop("aom_like", None)
    else:
        self["aom_like"] = kinds.SLOT_NAMES[i - 1]


def register_action_props():
    T = bpy.types.Action
    g, s = _tri_prop("aom_loop")
    T.aom_motion_loop = EnumProperty(name="Loop", items=[
        ("DEFAULT", "Default", "A slot runs as the game runs it; a named motion as its `like` slot"),
        ("YES", "Loops", "aom_loop true: it repeats; its last pose must repeat its first"),
        ("NO", "Once", "aom_loop false: it plays once and blends back")], get=g, set=s)
    g, s = _tri_prop("aom_ik")
    T.aom_motion_ik = EnumProperty(name="Leg IK", items=[
        ("DEFAULT", "Default", "The map's ik motions decide"),
        ("YES", "Feet on the ground", "aom_ik true: the leg IK fits its feet to the ground"),
        ("NO", "Off", "aom_ik false")], get=g, set=s)
    g, s = _tri_prop("aom_look")
    T.aom_motion_look = EnumProperty(name="Look", items=[
        ("DEFAULT", "Gaze may turn the head", "A mod's colossus.look_at turns the head on top of this motion"),
        ("YES", "Gaze on", "aom_look true"),
        ("NO", "Authored head", "aom_look false: while it plays the gaze lets go and the head moves as authored")],
        get=g, set=s)
    g, s = _num_prop("aom_rate", 0.0)
    T.aom_motion_rate = FloatProperty(name="Rate", min=0.0, max=8.0, get=g, set=s, precision=3,
                                      description="aom_rate: its speed, 1 = the game's 30 poses a second; 0: default")
    g, s = _num_prop("aom_blend_in", -1.0)
    T.aom_motion_blend_in = FloatProperty(name="Blend in", min=-1.0, max=600.0, get=g, set=s,
                                          description="aom_blend_in: frames blended from the motion before; -1: "
                                          "default")
    g, s = _num_prop("aom_blend_out", -1.0)
    T.aom_motion_blend_out = FloatProperty(name="Blend out", min=-1.0, max=600.0, get=g, set=s,
                                           description="aom_blend_out: frames blended into the next; -1: default")
    T.aom_motion_like = EnumProperty(name="Like", items=[("DEFAULT", "stand (default)", "")] + [
        (n, n, "Its record is a copy of this slot's") for n in kinds.SLOT_NAMES], get=_like_get, set=_like_set,
        description="aom_like: the slot whose record a named motion copies")


# ------------------------------------------------------------------------------- chains
# On the pose bone, as the custom property group aom_chain the importer reads from the joint's extras
# (tools/import_gltf.py chain_specs). The export writes it into the joint's extras itself (ops.chain_extras): Blender's
# glTF exporter carries only the pose bone's custom properties, and one set in Edit mode lands on the edit bone.

CHAIN_KEY = "aom_chain"
CHAIN_VALUES = (("pull", 0.1, "How strongly the run is pulled toward where the motion puts its tip"),
                ("stiffness", 0.2, "How far down the run that pull reaches: higher keeps the motion's line"),
                ("damping", 0.0, "0 to 1: the share of its speed a point loses each step"),
                ("gravity", 1.0, "Gravity's share"),
                ("wind", 0.2, "The game wind's share"))


def _chain(self):
    v = self.get(CHAIN_KEY)
    return v if v is not None and hasattr(v, "keys") else None


def _chain_on_get(self):
    return _chain(self) is not None


def _chain_on_set(self, v):
    if v and _chain(self) is None:
        self[CHAIN_KEY] = {}
    elif not v:
        self.pop(CHAIN_KEY, None)


def _chain_field(key, unset, kind):
    def get(self):
        c = _chain(self)
        v = None if c is None else c.get(key)
        return unset if v is None else kind(v)

    def set_(self, v):
        c = _chain(self)
        if c is None:
            self[CHAIN_KEY] = {}
            c = self[CHAIN_KEY]
        if kind is str:
            v = v.strip()
        if v == unset or (kind is float and v < 0):
            c.pop(key, None)
        else:
            c[key] = round(float(v), 4) if kind is float else v
    return get, set_


def register_chain_props():
    T = bpy.types.PoseBone
    T.aom_chain_on = BoolProperty(name="Chain from this bone", get=_chain_on_get, set=_chain_on_set,
                                  description="This bone and the ones below it down to the last bone swing through "
                                  "the game's cloth simulation (aom_chain)")
    g, s = _chain_field("to", "", str)
    T.aom_chain_to = StringProperty(name="Last bone", get=g, set=s,
                                    description="The run's last bone; each bone from this one down to it is the "
                                    "parent of the next")
    g, s = _chain_field("nodes", 0, int)
    T.aom_chain_nodes = IntProperty(name="Points", min=0, max=64, get=g, set=s,
                                    description="Simulated points along the run, 2 to 64; 0: one a bone and the tip")
    for key, default, desc in CHAIN_VALUES:
        g, s = _chain_field(key, -1.0, float)
        setattr(T, "aom_chain_" + key, FloatProperty(name=key.capitalize(), min=-1.0, max=100.0, get=g, set=s,
                                                     precision=3, description="%s; -1: the default, %g" % (
                                                         desc, default)))


CHAIN_RNA = ("aom_chain_on", "aom_chain_to", "aom_chain_nodes") + tuple("aom_chain_" + k for k, _, _ in CHAIN_VALUES)


def unregister_chain_props():
    for k in CHAIN_RNA:
        if hasattr(bpy.types.PoseBone, k):
            delattr(bpy.types.PoseBone, k)


ACTION_RNA = ("aom_motion_loop", "aom_motion_ik", "aom_motion_look", "aom_motion_rate", "aom_motion_blend_in", "aom_motion_blend_out",
              "aom_motion_like")


def unregister_action_props():
    for k in ACTION_RNA:
        if hasattr(bpy.types.Action, k):
            delattr(bpy.types.Action, k)


def motion_option_text(act):
    """The action's set options as the importer reads them, e.g. "loop, rate 0.5, blend_out 8", or ""."""
    out = []
    for o in kinds.MOTION_OPTIONS:
        v = act.get("aom_" + o)
        if v is None:
            continue
        if o in ("loop", "ik", "look"):
            out.append(o if v else "no " + o)
        else:
            out.append("%s %s" % (o, v))
    return ", ".join(out)


# ------------------------------------------------------------------------------- colossus settings

def _actions_items(self, context):
    return [(a.name, a.name, "") for a in bpy.data.actions]


class AOM_JointRow(bpy.types.PropertyGroup):
    bone: StringProperty(name="Bone", description="A bone of the armature (its glTF joint)")
    node: StringProperty(name="Node", description="The template node it drives (Dormin's node name)")


class AOM_MotionRow(bpy.types.PropertyGroup):
    slot: StringProperty(name="Slot")
    action: StringProperty(name="Action", description="The action that fills this slot; empty: the rest pose")


class AOM_NameRow(bpy.types.PropertyGroup):
    name: StringProperty(name="Name")


class AOM_LegRow(bpy.types.PropertyGroup):
    upper: StringProperty(name="Upper")
    lower: StringProperty(name="Lower", description="The knee or elbow that bends")
    foot: StringProperty(name="Foot")
    toe: StringProperty(name="Toe", description="Optional: a toe below the foot that turns to the ground's slope")


class AOM_TextureRow(bpy.types.PropertyGroup):
    image: StringProperty(name="Image", description="The glTF image's name (Blender's image name)")
    index: IntProperty(name="Slot", default=-1, min=-1, description="The template texture slot; -1: chosen by the "
                       "import")
    size: IntProperty(name="Size", default=0, min=0, max=512, description="Edge in texels; 0: 256 or the image's")
    tex_name: StringProperty(name="Name", description="The texture's name in the game (pick one no game texture has)")


class AOM_KindRecord(bpy.types.PropertyGroup):
    kind: EnumProperty(name="Kind", items=KIND_ONLY_ITEMS)
    record: IntProperty(name="Surface", min=0, description="The template's surface record the kind is drawn with")


class AOM_FlagRow(bpy.types.PropertyGroup):
    record: IntProperty(name="Record", min=0)
    flags: StringProperty(name="Bits", default="0x01000000")


class AOM_ReportRow(bpy.types.PropertyGroup):
    section: StringProperty()
    text: StringProperty()
    material: StringProperty()
    problem: BoolProperty()


class AOM_TextureEntry(bpy.types.PropertyGroup):
    name: StringProperty()
    kind: StringProperty()
    size: StringProperty()
    stages: StringProperty()
    models: StringProperty()
    file: StringProperty()


class AOM_ColossusSettings(bpy.types.PropertyGroup):
    name: StringProperty(name="Name", default="my_colossus",
                         description="The group's folder name in the mod (groups/<name>); textures are named after it")
    mod_dir: StringProperty(name="Mod folder", subtype="DIR_PATH",
                            description="The mod's folder: the model and map go to import/, the group to groups/")
    about: StringProperty(name="About", description="A line about the model, kept in the map")
    rename_to: StringProperty(name="Rename DORMIN to", default="",
                              description="The game object becomes <this>_P (empty: the name in capitals)")
    scale: FloatProperty(name="Scale", default=1.0, min=0.0001, description="Blender units to game model units")
    fps: IntProperty(name="Poses a second", default=30, min=1, max=120)
    surface: IntProperty(name="Body surface", default=2, min=0,
                         description="The template's surface record every kind is drawn with unless listed below")
    surfaces: CollectionProperty(type=AOM_KindRecord)
    default_surface: EnumProperty(name="Unmarked", items=KIND_ONLY_ITEMS, default="skin",
                                  description="The kind of a material that names none")
    textures: CollectionProperty(type=AOM_TextureRow)
    fur: BoolProperty(name="Fur shells", default=False)
    fur_shells: IntProperty(name="Shells", default=3, min=1, max=8)
    fur_length: FloatProperty(name="Length", default=0.16, min=0.0, precision=3,
                              description="How far out the last layer sits, in model units")
    fur_record: IntProperty(name="Record", default=0, min=0,
                            description="The template's surface that draws the layers (Dormin's beard, 0)")
    fur_texture_mode: EnumProperty(name="Shell texture", items=[
        ("GAME", "Game texture", "One of the game's shell textures by name (sz_fur_a1)"),
        ("SLOT", "Own slot", "A template texture slot made from the fur image")], default="GAME")
    fur_game: StringProperty(name="Game texture", default="sz_fur_a1")
    fur_slot: IntProperty(name="Slot", default=1, min=0)
    fur_file: StringProperty(name="File", description="The slot's file (optional)")
    fur_size: IntProperty(name="Size", default=256, min=8, max=512)
    fur_tex_name: StringProperty(name="Name")
    fur_use_colour: BoolProperty(name="Colour", default=False)
    fur_colour: IntVectorProperty(name="Colour", size=3, min=0, max=255, default=(67, 67, 67),
                                  description="The shells' vertex colour, 128 the texel's own")
    fur_use_coverage: BoolProperty(name="Coverage", default=False)
    fur_coverage: FloatVectorProperty(name="Coverage", size=3, min=0.0, max=1.0, default=(0.75, 0.5, 0.25))
    fur_use_tint: BoolProperty(name="Tint", default=False)
    fur_tint: FloatVectorProperty(name="Tint", size=3, min=0.0, max=2.0, default=(0.75, 0.875, 1.0))
    clear_flags: CollectionProperty(type=AOM_FlagRow)
    ledges: BoolProperty(name="Ledges", default=False, description="Mark the ledges of the stone parts")
    feet: CollectionProperty(type=AOM_NameRow)
    joints: CollectionProperty(type=AOM_JointRow)
    joints_index: IntProperty()
    ik_legs: CollectionProperty(type=AOM_LegRow)
    ik_use: BoolProperty(name="IK options", default=False)
    ik_spawn_scale: FloatProperty(name="Spawn scale", default=1.0, min=0.001)
    ik_motions: StringProperty(name="Motions", description="Slots whose feet fit the ground, comma separated; empty: "
                               "every imported one")
    motions: CollectionProperty(type=AOM_MotionRow)
    extra_json: StringProperty(name="More map keys", description="Map keys the panel has no field for, as JSON")
    report: CollectionProperty(type=AOM_ReportRow)
    report_path: StringProperty()
    tex_filter: StringProperty(name="Filter", options={"TEXTEDIT_UPDATE"})
    tex_kind: EnumProperty(name="Kind", items=[("", "Any kind", "")] + [(k, k, "") for k in (
        "fur_shell", "fur", "stone", "overlay", "eye", "glow", "skin", "other")])
    tex_entries: CollectionProperty(type=AOM_TextureEntry)
    tex_index: IntProperty()
    template_nodes: StringProperty(description="The template's node names, comma separated, once it is built")


CLASSES = (AOM_JointRow, AOM_MotionRow, AOM_NameRow, AOM_LegRow, AOM_TextureRow, AOM_KindRecord, AOM_FlagRow,
           AOM_ReportRow, AOM_TextureEntry, AOM_ColossusSettings)


def _r(v):
    return round(float(v), 6)


def ensure_motion_rows(st):
    have = {r.slot for r in st.motions}
    for s in kinds.SLOT_NAMES:
        if s not in have:
            st.motions.add().slot = s


def settings_to_spec(st):
    """The panel's settings as a mapfile spec."""
    extra = json.loads(st.extra_json) if st.extra_json.strip() else {}
    if not isinstance(extra, dict):
        raise ValueError("More map keys: not a JSON object")
    rename = {kinds.TEMPLATE_TOKEN: (st.rename_to or st.name).upper()}
    rename.update(extra.pop("rename", {}))
    spec = mapfile.empty_spec(st.name)
    fur = None
    if st.fur:
        tex = {"game": st.fur_game} if st.fur_texture_mode == "GAME" else dict(
            [("index", st.fur_slot)] + ([("file", st.fur_file)] if st.fur_file else []) + [("size", st.fur_size)]
            + ([("name", st.fur_tex_name)] if st.fur_tex_name else []))
        fur = dict(shells=st.fur_shells, length=_r(st.fur_length), record=st.fur_record, texture=tex)
        if st.fur_use_coverage:
            fur["coverage"] = [_r(v) for v in st.fur_coverage]
        if st.fur_use_tint:
            fur["tint"] = [_r(v) for v in st.fur_tint]
        if st.fur_use_colour:
            fur["colour"] = list(st.fur_colour)
    ik = None
    if st.ik_use:
        ik = {"spawn_scale": _r(st.ik_spawn_scale)}
        ms = [m.strip() for m in st.ik_motions.split(",") if m.strip()]
        if ms:
            ik["motions"] = ms
        ik.update(extra.pop("ik_extra", {}))
    else:
        extra.pop("ik_extra", None)
    spec.update(
        about=st.about, rename=rename, scale=_r(st.scale), fps=st.fps, surface=st.surface,
        surfaces={r.kind: r.record for r in st.surfaces}, default_surface=st.default_surface,
        textures=[{k: v for k, v in (("image", t.image), ("index", t.index), ("size", t.size), ("name", t.tex_name))
                   if v not in ("", -1, 0) or (k == "index" and v == 0)} for t in st.textures],
        fur=fur, clear_flags={str(r.record): r.flags for r in st.clear_flags}, ledges=st.ledges,
        feet=[f.name for f in st.feet], joints=[(j.bone, j.node) for j in st.joints],
        ik_legs=[[x for x in (l.upper, l.lower, l.foot, l.toe) if x] for l in st.ik_legs], ik=ik,
        motions={r.slot: r.action or "rest" for r in st.motions}, extra=extra)
    return spec


def spec_to_settings(spec, st):
    """Fills the panel from a mapfile spec (an opened map)."""
    st.about = spec.get("about", "")
    extra = dict(spec.get("extra") or {})
    rename = dict(spec.get("rename") or {})
    st.rename_to = rename.pop(kinds.TEMPLATE_TOKEN, "")
    if rename:
        extra["rename"] = rename
    st.scale = float(spec.get("scale", 1.0))
    st.fps = int(spec.get("fps", 30))
    st.surface = int(spec.get("surface", 0))
    st.surfaces.clear()
    for k, v in (spec.get("surfaces") or {}).items():
        r = st.surfaces.add()
        r.kind, r.record = k, int(v)
    st.default_surface = spec.get("default_surface", "skin")
    st.textures.clear()
    for t in spec.get("textures") or []:
        r = st.textures.add()
        r.image = str(t.get("image", ""))
        r.index = int(t.get("index", -1))
        r.size = int(t.get("size", 0))
        r.tex_name = t.get("name", "")
    fur = spec.get("fur")
    st.fur = bool(fur)
    if fur:
        st.fur_shells = int(fur.get("shells", 3))
        st.fur_length = float(fur.get("length", 0.16))
        st.fur_record = int(fur.get("record", 0))
        tex = fur.get("texture") or {}
        st.fur_texture_mode = "GAME" if tex.get("game") else "SLOT"
        st.fur_game = tex.get("game", "sz_fur_a1")
        st.fur_slot = int(tex.get("index", 1))
        st.fur_file = tex.get("file", "")
        st.fur_size = int(tex.get("size", 256))
        st.fur_tex_name = tex.get("name", "")
        st.fur_use_colour = "colour" in fur
        if "colour" in fur:
            st.fur_colour = fur["colour"]
        st.fur_use_coverage = "coverage" in fur
        if "coverage" in fur:
            st.fur_coverage = fur["coverage"]
        st.fur_use_tint = "tint" in fur
        if "tint" in fur:
            st.fur_tint = fur["tint"]
    st.clear_flags.clear()
    for k, v in (spec.get("clear_flags") or {}).items():
        r = st.clear_flags.add()
        r.record, r.flags = int(k), str(v)
    st.ledges = bool(spec.get("ledges"))
    st.feet.clear()
    for f in spec.get("feet") or []:
        st.feet.add().name = f
    st.joints.clear()
    for b, n in spec.get("joints") or []:
        r = st.joints.add()
        r.bone, r.node = b, n
    st.ik_legs.clear()
    for leg in spec.get("ik_legs") or []:
        r = st.ik_legs.add()
        r.upper, r.lower, r.foot = leg[:3]
        r.toe = leg[3] if len(leg) > 3 else ""
    ik = spec.get("ik")
    st.ik_use = bool(ik)
    if ik:
        st.ik_spawn_scale = float(ik.get("spawn_scale", 1.0))
        st.ik_motions = ", ".join(ik.get("motions", []))
        for k in ik:
            if k not in ("spawn_scale", "motions"):
                extra.setdefault("ik_extra", {})[k] = ik[k]
    st.motions.clear()
    for s in kinds.SLOT_NAMES:
        r = st.motions.add()
        r.slot = s
        v = (spec.get("motions") or {}).get(s, "rest")
        r.action = "" if v == "rest" else v
    st.extra_json = json.dumps(extra) if extra else ""


def colossus_object(context):
    """The armature the panel edits: the active object, its armature parent or its armature modifier's."""
    ob = context.active_object
    if ob is None:
        return None
    if ob.type == "ARMATURE":
        return ob
    if ob.parent is not None and ob.parent.type == "ARMATURE":
        return ob.parent
    for m in getattr(ob, "modifiers", ()):
        if m.type == "ARMATURE" and m.object is not None:
            return m.object
    return None


# ------------------------------------------------------------------------------- preferences

def deps_dir():
    """The add-on's own folder for Pillow (outside Blender's install, which is often not writable)."""
    try:
        return bpy.utils.extension_path_user(__package__, path="site-packages", create=True)
    except (ValueError, AttributeError):  # run as a legacy add-on or from a script: the user's scripts folder
        return bpy.utils.user_resource("SCRIPTS", path=os.path.join("aom_colossus", "site-packages"), create=True)


TOOL_FILES = ("read_game_assets.py", "import_gltf.py")


def tools_problem(d):
    """Why d is not the tools folder, or ""."""
    if not d:
        return "not set: the project's tools folder"
    if not os.path.isdir(d):
        return "no such folder"
    missing = [f for f in TOOL_FILES if not os.path.exists(os.path.join(d, f))]
    return ("not the tools folder: %s is not in it" % ", ".join(missing)) if missing else ""


def nico_problem(f):
    """Why f is not a NICO.DAT, or ""."""
    if not f:
        return "not set: NICO.DAT from your own copy of the game"
    if not os.path.isfile(f):
        return "no such file"
    if os.path.basename(f).upper() != "NICO.DAT":
        return "pick the file named NICO.DAT"
    return ""


def _importable(mod):
    import importlib.util
    try:
        return importlib.util.find_spec(mod) is not None
    except (ImportError, ValueError):
        return False


_packages = {}


def forget_packages():
    _packages.clear()


def packages_ok():
    """Pillow and xxhash in the add-on's own folder (or Blender's Python): a look at the folder, no Python started;
    kept until an install or check runs (the sidebar draws it)."""
    if "ok" not in _packages:
        d = deps_dir()
        names = set(os.listdir(d)) if d and os.path.isdir(d) else set()
        _packages["ok"] = all(any(n.startswith(m) for n in names) or _importable(m) for m in ("PIL", "xxhash"))
    return _packages["ok"]


def setup_checks(context=None):
    """The first-use checklist: [(what, ok, detail)] for the tools folder, NICO.DAT, Pillow and xxhash, the template."""
    td = tools_dir(context)
    tp = tools_problem(td)
    nico = nico_path(context)
    npb = nico_problem(nico)
    pk = packages_ok()
    tpl = os.path.exists(os.path.join(template_dir(context), "group.json"))
    return [("Tools folder", not tp, tp or td), ("NICO.DAT", not npb, npb or nico),
            ("Pillow and xxhash", pk, "installed" if pk else "not installed: the preferences' Install button"),
            ("Template", tpl, "made" if tpl else "not made yet: Make the template from the game")]


def open_setup():
    """Shows the add-on's preferences, where the paths are set; nothing without a window (a background run)."""
    try:
        bpy.ops.screen.userpref_show(section="ADDONS")
        bpy.ops.preferences.addon_show(module=__package__)
    except (RuntimeError, AttributeError, TypeError):
        pass


class SetupError(RuntimeError):
    """A path the add-on needs is not set; the message says which, and the preferences are opened."""


def need_setup(msg):
    open_setup()
    return SetupError(msg + " (opened the add-on's preferences: set it there)")


def find_tools_near(path):
    """The tools folder for a picked path: itself, its `tools` child (the repository's root picked), or a folder
    above it (a file inside the repository picked). "" when none."""
    if not path:
        return ""
    d = os.path.abspath(path if os.path.isdir(path) else os.path.dirname(path))
    if not tools_problem(os.path.join(d, "tools")):
        return os.path.join(d, "tools")
    return runner.find_tools_dir(d)


def _check_tools(self, context):
    d = bpy.path.abspath(self.tools_dir) if self.tools_dir else ""
    if tools_problem(d):
        near = find_tools_near(d)
        if near and os.path.normcase(near) != os.path.normcase(d):
            self.tools_dir = near  # the repository (or a folder in it) picked: its tools folder; this runs again
            return
    self.tools_check = tools_problem(d)


def _check_nico(self, context):
    f = bpy.path.abspath(self.nico) if self.nico else ""
    if f and os.path.isdir(f) and os.path.isfile(os.path.join(f, "NICO.DAT")):
        self.nico = os.path.join(f, "NICO.DAT")  # the game's folder picked: its NICO.DAT; this runs again
        return
    self.nico_check = nico_problem(f)


class AOM_Preferences(bpy.types.AddonPreferences):
    bl_idname = __package__

    tools_dir: StringProperty(name="Tools folder (developers)", subtype="DIR_PATH", update=_check_tools,
                              description="Optional: a checkout's tools folder to run instead of the tools bundled "
                              "with the add-on (it holds read_game_assets.py and import_gltf.py)")
    nico: StringProperty(name="NICO.DAT", subtype="FILE_PATH", update=_check_nico,
                         description="NICO.DAT from your own copy of the game")
    tools_check: StringProperty(default="")
    nico_check: StringProperty(default="")
    work_dir: StringProperty(name="Work folder", subtype="DIR_PATH",
                             default=os.path.join(os.path.expanduser("~"), "aom_colossus"),
                             description="Where the template made from your game goes (never inside a mod)")
    textures_dir: StringProperty(name="Game textures", subtype="DIR_PATH",
                                 default=os.path.join(os.path.expanduser("~"), "aom_game_textures"),
                                 description="The folder tools/export_game_textures.py writes")
    assets_dir: StringProperty(name="Game assets", subtype="DIR_PATH",
                               default=os.path.join(os.path.expanduser("~"), "aom_game_assets"),
                               description="Where Import from game reads the game's files to (outside any checkout)")
    pillow_status: StringProperty(default="")

    def draw(self, context):
        from . import ui
        ui.draw_preferences(self, self.layout)


def prefs(context=None):
    ctx = context or bpy.context
    p = ctx.preferences.addons.get(__package__)
    return p.preferences if p else None


BUNDLED_TOOLS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "tools")


def tools_dir(context=None):
    """The tools the add-on runs: the preferences' Tools folder when set (a developer's checkout), else the copy
    bundled in the add-on's zip (tools/), else the repository's when the add-on runs from it."""
    p = prefs(context)
    d = bpy.path.abspath(p.tools_dir) if p and p.tools_dir else ""
    if d:
        return d
    if not tools_problem(BUNDLED_TOOLS):
        return BUNDLED_TOOLS
    return runner.find_tools_dir(os.path.dirname(os.path.abspath(__file__)))


def tools_bundled(context=None):
    return os.path.normcase(tools_dir(context)) == os.path.normcase(BUNDLED_TOOLS)


def nico_path(context=None):
    p = prefs(context)
    if p and p.nico:
        return bpy.path.abspath(p.nico)
    d = os.environ.get("AOM_DISC_DIR")
    return os.path.join(d, "NICO.DAT") if d else ""


def work_dir(context=None):
    p = prefs(context)
    return bpy.path.abspath(p.work_dir) if p and p.work_dir else os.path.join(os.path.expanduser("~"), "aom_colossus")


def textures_dir(context=None):
    p = prefs(context)
    return bpy.path.abspath(p.textures_dir) if p and p.textures_dir else os.path.join(
        os.path.expanduser("~"), "aom_game_textures")


def template_dir(context=None):
    return os.path.join(work_dir(context), "template", "dormin")


def register():
    for c in CLASSES:
        bpy.utils.register_class(c)
    bpy.utils.register_class(AOM_Preferences)
    bpy.types.Object.aom_colossus = PointerProperty(type=AOM_ColossusSettings)
    register_material_props()
    register_action_props()
    register_chain_props()


def unregister():
    unregister_chain_props()
    unregister_action_props()
    unregister_material_props()
    del bpy.types.Object.aom_colossus
    bpy.utils.unregister_class(AOM_Preferences)
    for c in reversed(CLASSES):
        bpy.utils.unregister_class(c)

"""The import's map file (tools/import_gltf.py --map) from the add-on's settings, and back. No bpy here.

A spec is a plain dict of what the panel holds; build_map turns it into the map the importer reads, spec_from_map
reads a map back into a spec (so an existing map can be opened in the panel). Keys the panel has no field for
(materials, nodes, a fur block's levels or seed ...) ride along in spec["extra"] and are written back unchanged.
"""
import collections
import json

from . import kinds

# The map's keys in the order they are written (dip_fox_map.json's).
ORDER = ("about", "files", "rename", "scale", "fps", "surface", "surfaces", "default_surface", "materials", "nodes",
         "texture", "textures", "fur", "clear_flags", "ledges", "feet", "joints", "ik_legs", "ik", "motions")
FUR_KEYS = ("shells", "length", "record", "texture", "coverage", "tint", "colour")
# The import's vertex colour for the body (0x43) and the mean grey of the game's shell texture: the fur shells' vertex
# colour is the fur image's mean colour times 0x43 over 96.8 (mods_examples/dip_fox/README.md, "The fur shells").
FUR_GREY, FUR_SHELL_MEAN = 0x43, 96.8


def fur_colour(mean_rgb):
    """The fur block's "colour" for a fur image whose mean colour (0..255 RGB) is mean_rgb."""
    return [max(0, min(255, int(round(FUR_GREY * c / FUR_SHELL_MEAN)))) for c in mean_rgb[:3]]


def empty_spec(name="my_colossus"):
    return dict(about="", name=name, files=dict(kinds.TEMPLATE_FILES), rename={kinds.TEMPLATE_TOKEN: name.upper()},
                scale=1.0, fps=30, surface=2, surfaces={}, default_surface="skin", textures=[], fur=None,
                clear_flags={}, ledges=False, feet=[], joints=[], ik_legs=[], ik=None,
                motions={s: "rest" for s in kinds.SLOT_NAMES}, extra={})


def _num(v):
    return int(v) if float(v).is_integer() and not isinstance(v, float) else float(v)


def build_map(spec):
    """The importer's map (an OrderedDict) for a spec. Raises ValueError on what the importer would refuse."""
    m = {}
    if spec.get("about"):
        m["about"] = spec["about"]
    m["files"] = dict(spec.get("files") or kinds.TEMPLATE_FILES)
    if spec.get("rename"):
        m["rename"] = dict(spec["rename"])
    m["scale"] = float(spec.get("scale", 1.0))
    m["fps"] = _num(spec.get("fps", 30))
    m["surface"] = int(spec.get("surface", 2))
    if spec.get("surfaces"):
        bad = [k for k in spec["surfaces"] if k not in kinds.KINDS]
        if bad:
            raise ValueError("surfaces: %s is not a surface kind" % ", ".join(bad))
        m["surfaces"] = {k: int(v) for k, v in spec["surfaces"].items()}
    ds = spec.get("default_surface", "skin")
    if ds not in kinds.KINDS:
        raise ValueError("default surface %r is not a surface kind" % ds)
    m["default_surface"] = ds
    if spec.get("textures"):
        m["textures"] = [dict(t) for t in spec["textures"]]
    fur = spec.get("fur")
    if fur:
        f = {k: fur[k] for k in FUR_KEYS if fur.get(k) is not None}
        tex = f.get("texture") or {}
        if not tex.get("game") and "index" not in tex:
            raise ValueError("fur: give the shells a game texture or a texture slot")
        m["fur"] = f
    if spec.get("clear_flags"):
        m["clear_flags"] = {str(k): v for k, v in spec["clear_flags"].items()}
    if spec.get("ledges"):
        m["ledges"] = True
    if spec.get("feet"):
        m["feet"] = list(spec["feet"])
    joints = spec.get("joints") or []
    seen = {}
    for bone, node in joints:
        if not bone or not node:
            raise ValueError("joints: a row without a bone or a node")
        if node in seen.values():
            raise ValueError("joints: node %s is given twice" % node)
        if bone in seen:
            raise ValueError("joints: bone %s is given twice" % bone)
        seen[bone] = node
    if not seen:
        raise ValueError("joints: map at least the root joint to %s" % "Bone_KOSI")
    m["joints"] = seen
    if spec.get("ik_legs"):
        for leg in spec["ik_legs"]:
            if len(leg) not in (3, 4) or not all(leg):
                raise ValueError("ik_legs: a leg is three or four joints (upper, lower, foot[, toe])")
        m["ik_legs"] = [list(leg) for leg in spec["ik_legs"]]
        if spec.get("ik"):
            m["ik"] = dict(spec["ik"])
    motions = spec.get("motions") or {}
    unknown = [s for s in motions if s not in kinds.SLOT_NAMES]
    if unknown:
        raise ValueError("motions: %s is not one of the 15 slots" % ", ".join(unknown))
    m["motions"] = {s: motions.get(s) or "rest" for s in kinds.SLOT_NAMES}
    for k, v in (spec.get("extra") or {}).items():
        if k == "fur_extra":
            if "fur" in m:
                m["fur"].update(v)
        elif k not in m:
            m[k] = v
    out = collections.OrderedDict()
    for k in ORDER:
        if k in m:
            out[k] = m[k]
    for k in m:
        if k not in out:
            out[k] = m[k]
    if "fur" in out:
        fo = collections.OrderedDict((k, out["fur"][k]) for k in FUR_KEYS if k in out["fur"])
        fo.update((k, v) for k, v in out["fur"].items() if k not in fo)
        out["fur"] = fo
    return out


def spec_from_map(m, name=None):
    """A spec holding everything in map m (the inverse of build_map)."""
    s = empty_spec(name or "colossus")
    s["about"] = m.get("about", "")
    s["files"] = dict(m.get("files") or kinds.TEMPLATE_FILES)
    s["rename"] = dict(m.get("rename") or {})
    s["scale"] = m.get("scale", 1.0)
    s["fps"] = m.get("fps", 30)
    s["surface"] = m.get("surface", 0)
    s["surfaces"] = dict(m.get("surfaces") or {})
    s["default_surface"] = m.get("default_surface", "skin")
    s["textures"] = [dict(t) for t in (m.get("textures") or [])]
    extra = {}
    if m.get("fur"):
        s["fur"] = {k: m["fur"][k] for k in FUR_KEYS if k in m["fur"]}
        rest = {k: v for k, v in m["fur"].items() if k not in FUR_KEYS}
        if rest:
            extra["fur_extra"] = rest
    s["clear_flags"] = dict(m.get("clear_flags") or {})
    s["ledges"] = bool(m.get("ledges"))
    s["feet"] = list(m.get("feet") or [])
    s["joints"] = list((m.get("joints") or {}).items())
    s["ik_legs"] = [list(leg) for leg in (m.get("ik_legs") or [])]
    s["ik"] = dict(m["ik"]) if m.get("ik") else None
    s["motions"] = {k: m.get("motions", {}).get(k, "rest") for k in kinds.SLOT_NAMES}
    known = set(ORDER) - {"materials", "nodes", "texture"}
    for k, v in m.items():
        if k not in known:
            extra[k] = v
    s["extra"] = extra
    return s


def dumps(m):
    return json.dumps(m, indent=1) + "\n"

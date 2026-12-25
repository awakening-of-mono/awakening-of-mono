"""Import from game and the game-data guard. No bpy here.

Import from game runs tools/read_game_assets.py with Blender's Python: it reads a colossus, character, prop, area or
map chip from the player's own NICO.DAT into a folder outside any checkout (asset.json and the textures) and the
add-on builds the scene from it. Everything built is marked MARK (a custom property on the collection, objects, meshes, armature,
materials, images and actions): it is the player's reference copy, and an export holding any of it is refused, here
and again by the importer (import_gltf.refuse_game_data).

Collision: every mesh in a collection named COLLECTION (or with the object toggle P_COLLISION) is the model's
collision; the export writes P_COLLISION on its glTF node and the importer builds the game's collision from those
meshes only (import_gltf.collision_source), the visible mesh then only draws.
"""
import json
import os

from . import runner

MARK = "aom_game_data"
P_COLLISION = "aom_collision"
COLLECTION = "Collision"
KINDS = ("colossus", "character", "prop", "area", "terrain")
DEFAULT_ASSETS = os.path.join(os.path.expanduser("~"), "aom_game_assets")
# Viewport colours of the collision materials by surface kind (RGBA), so the climbable parts read at a glance.
KIND_COLOURS = {
    "push_wall": (0.16, 0.78, 1.0, 1), "fly_wall": (0.16, 0.55, 1.0, 1),"skin": (0.85, 0.55, 0.45, 1), "fur": (0.75, 0.6, 0.35, 1), "armor": (0.45, 0.45, 0.5, 1),
                "stone": (0.5, 0.5, 0.5, 1), "rock": (0.45, 0.4, 0.35, 1), "metal": (0.6, 0.65, 0.7, 1),
                "wood": (0.55, 0.4, 0.25, 1), "bone": (0.9, 0.88, 0.8, 1), "eye": (0.9, 0.2, 0.2, 1),
                "grass": (0.35, 0.6, 0.3, 1), "gravel": (0.55, 0.52, 0.48, 1), "soil": (0.45, 0.33, 0.22, 1),
                "sand": (0.8, 0.72, 0.5, 1)}


def list_cmd(python, deps_dir, tools_dir, nico, out_json, cache_dir=None):
    cmd = runner.tool_cmd(python, deps_dir, tools_dir, "read_game_assets.py", "list", "--json", out_json, "--out",
                          cache_dir or os.path.dirname(out_json))
    return cmd + (["--nico", nico] if nico else [])


def read_cmd(python, deps_dir, tools_dir, nico, kind, name, out, motions=False, textures=True):
    cmd = runner.tool_cmd(python, deps_dir, tools_dir, "read_game_assets.py", "read", "--kind", kind, "--name", name,
                          "--out", out)
    if motions:
        cmd.append("--motions")
    if not textures:
        cmd.append("--no-textures")
    return cmd + (["--nico", nico] if nico else [])


def load_catalog(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def load_asset(path):
    with open(path, encoding="utf-8") as f:
        a = json.load(f)
    if not isinstance(a.get("meshes"), list):
        raise ValueError("%s is not an asset read from the game" % path)
    return a


_CACHE = {}  # catalog path -> (mtime, catalog)


def cached_catalog(path):
    """The catalog at path, read once and again only when the file changes; {} when there is none."""
    try:
        mt = os.path.getmtime(path)
    except OSError:
        return {}
    hit = _CACHE.get(path)
    if hit is None or hit[0] != mt:
        hit = (mt, load_catalog(path))
        _CACHE[path] = hit
    return hit[1]


def item_value(kind, it):
    """What the name field takes for an item: a colossus's real name, else its id (read_game_assets.py find)."""
    return it["name"] if kind == "colossus" else it["id"]


def name_items(catalog, kind, text):
    """[(value, description)] of the kind's items matching text, for a StringProperty search."""
    return [(item_value(kind, it), it.get("info") or it["name"]) for it in search(catalog, kind, text)]


def find_item(catalog, kind, name):
    """The catalog item a typed name means (id, name or the field's value, any case), or None."""
    key = (name or "").strip().lower()
    for it in catalog.get(kind, []):
        if key in (it["id"].lower(), it["name"].lower()):
            return it
    return None


def search(catalog, kind, text):
    t = (text or "").lower()
    return [it for it in catalog.get(kind, []) if t in ("%s %s" % (it["id"], it["name"])).lower()]


def marked_in_glb(j):
    """[(kind, name)] of everything in a glTF's JSON carrying the game-data mark in its extras."""
    out = []
    for kind in ("scenes", "nodes", "meshes", "materials", "images", "textures", "animations", "skins"):
        for i, it in enumerate(j.get(kind, [])):
            if (it.get("extras") or {}).get(MARK):
                out.append((kind[:-1], it.get("name", str(i))))
    return out


def is_collision_collection(name):
    return name.split(".")[0].strip().lower() == COLLECTION.lower()

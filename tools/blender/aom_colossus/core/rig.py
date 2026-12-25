"""The template rig: Dormin's skeleton, read from the template group the player extracted from their own game.
No bpy here; the add-on ships none of it (no names beyond kinds.NODE_NOTES, no positions).

rig_bones reads skel/dormin_A.skb with the importer's own reader (import_gltf.read_skb, target_world) and returns
each node in Blender's frame (Z up), placed as the importer would read it back: the game's X mirrored, the root at
the skeleton's root height so the lowest point of the body sits at Blender's ground. A node with no parent other
than node 0 (Dormin's HARA) is put under node 0, since the importer needs every mapped joint to have a mapped
ancestor.
"""
import importlib
import os
import sys

from . import kinds


def _tools(tools_dir):
    if tools_dir not in sys.path:
        sys.path.insert(0, tools_dir)
    return importlib.import_module("import_gltf")


def game_to_blender(p, root_y):
    """A game-space point (X mirrored from glTF, Y up, relative to the root) to Blender (Z up)."""
    gx, gy, gz = -p[0], p[1] + root_y, p[2]  # glTF space
    return (gx, -gz, gy)


def rig_bones(tools_dir, template_dir):
    """[dict(index, name, parent, head, tail, note)] in node order; positions in Blender space, model units."""
    I = _tools(tools_dir)
    skb = os.path.join(template_dir, "files", kinds.TEMPLATE_FILES["skb"])
    nodes, root, _opts = I.read_skb(open(skb, "rb").read())
    tw = I.target_world(nodes)
    heads = [game_to_blender([float(v) for v in tw[i][:3, 3]], float(root[1])) for i in range(len(nodes))]
    parent = [n["parent"] if (n["parent"] >= 0 or i == 0) else 0 for i, n in enumerate(nodes)]
    kids = {}
    for i, p in enumerate(parent):
        if p >= 0:
            kids.setdefault(p, []).append(i)
    out = []
    for i, n in enumerate(nodes):
        h = heads[i]
        ch = [heads[k] for k in kids.get(i, ()) if _dist(heads[k], h) > 1e-3]
        if len(ch) == 1:
            tail = ch[0]
        else:  # a leaf or a fork: a short bone on along its parent's direction, else up
            d = (0.0, 0.0, 1.0)
            if parent[i] >= 0 and _dist(h, heads[parent[i]]) > 1e-3:
                ph = heads[parent[i]]
                ln = _dist(h, ph)
                d = tuple((h[k] - ph[k]) / ln for k in range(3))
            size = 0.5
            tail = tuple(h[k] + d[k] * size for k in range(3))
        out.append(dict(index=i, name=n["name"], parent=parent[i], head=h, tail=tail, note=kinds.node_note(n["name"])))
    return out


def _dist(a, b):
    return sum((a[k] - b[k]) ** 2 for k in range(3)) ** 0.5


def node_names(tools_dir, template_dir):
    return [b["name"] for b in rig_bones(tools_dir, template_dir)]

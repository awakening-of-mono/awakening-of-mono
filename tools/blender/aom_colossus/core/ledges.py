"""The ledge preview: the importer's ledge rule run on the model in its rest pose, in Blender. No bpy here.

The rule is the importer's own (tools/encode_mod_assets.py ledge_edges, as import_gltf.skinned_ledges calls it):
a convex edge where a top (normal y >= 0.7) meets a side (normal y <= 0.5), both faces not climbable. Positions are
welded as the importer welds them. A ledge is reachable when one of its two faces shares an edge with a climbable
face: a climber finds a ledge only on the surface the hands hold or on one next to it.
"""
import importlib
import sys


def load_rule(tools_dir):
    if tools_dir not in sys.path:
        sys.path.insert(0, tools_dir)
    return importlib.import_module("encode_mod_assets").ledge_edges


def find(verts, tris, climbable, rule):
    """verts: [(x, y, z)] with y up (glTF's frame, the model's own scale); tris: [(a, b, c)] outward winding
    (counter-clockwise seen from outside); climbable: [bool] per triangle; rule: ledge_edges.
    -> [(p, q, reachable)] one per ledge edge, p and q its end positions."""
    key, pid = {}, []
    for v in verts:
        k = tuple(round(float(c), 5) for c in v)
        pid.append(key.setdefault(k, len(key)))
    pos = [None] * len(key)
    for k, i in key.items():
        pos[i] = k
    qt, keep = [], []
    for t, (a, b, c) in enumerate(tris):
        q = (pid[a], pid[b], pid[c])
        if len(set(q)) == 3:
            qt.append(q)
            keep.append(t)
    clim = [bool(climbable[t]) for t in keep]
    edge_of = {}
    for t, q in enumerate(qt):
        for e in range(3):
            edge_of.setdefault((q[e], q[(e + 1) % 3]), []).append(t)
    links = []
    for q in qt:
        row = []
        for e in range(3):
            nb = edge_of.get((q[(e + 1) % 3], q[e]))
            row.append((nb[0],) if nb else None)
        links.append(row)
    found = rule(pos, qt, links, allow=lambda t: not clim[t])
    near = [any(nb is not None and clim[nb[0]] for nb in links[t]) for t in range(len(qt))]
    out, seen = [], set()
    for t, e in sorted(found):
        q = qt[t]
        a, b = q[e], q[(e + 1) % 3]
        k = (min(a, b), max(a, b))
        if k in seen:
            continue
        seen.add(k)
        other = (edge_of.get((b, a)) or [None])[0]
        reach = near[t] or (other is not None and near[other])
        out.append((pos[a], pos[b], reach))
    return out

"""The rig guard: an exported .glb carries only the modder's own bone positions, never the template's. No bpy here.

The template rig (rig.rig_bones) is Dormin's real skeleton, built from the player's own game for fitting in Blender.
On export (user decision 2026-11-17):
- an export whose rest pose is still Dormin's is refused: every joint that names a template node (by the map's
  "joints", else by its own name) at the template's position, or all of them the template's moved, turned or scaled
  as a whole;
- a joint left at its template position that nothing uses (no vertex weight, no motion of its own, not a foot, an IK
  leg or the root) is dropped from the file, its children re-parented with their rest unchanged;
- a joint the model uses that is still at its template position is refused by name: fit it to the model.
Positions are compared in the armature's own space (glTF, Y up), where the rig was built.
"""
import numpy as np

from . import glb, rig


def template_heads(tools_dir, template_dir):
    """{template node name: its rig head in the armature's glTF space (Y up)}."""
    return {b["name"]: np.array((b["head"][0], b["head"][2], -b["head"][1]), float)
            for b in rig.rig_bones(tools_dir, template_dir)}


def _local(I, g, i):
    t, q, s = g.trs(i)
    m = np.eye(4)
    m[:3, :3] = I.qmat(q) @ np.diag(s)
    m[:3, 3] = t
    return m


def _skin_joints(g):
    js = []
    for sk in g.j.get("skins", []):
        js += [k for k in sk["joints"] if k not in js]
    return js


def _armature_space(g, W, joints):
    """{joint node: 4x4 rest matrix relative to the node above the topmost joints (the armature)}."""
    top = {g.parent.get(k) for k in joints if g.parent.get(k) not in joints}
    base = np.linalg.inv(W[top.pop()]) if len(top) == 1 and None not in top else np.eye(4)
    return {k: base @ W[k] for k in joints}


def _weighted(g):
    """{skin joint index (per skin) with a vertex weight above zero}: {(skin, joint index)}."""
    used = set()
    for ni, n in enumerate(g.nodes):
        if "mesh" not in n or "skin" not in n:
            continue
        for prim in g.j["meshes"][n["mesh"]]["primitives"]:
            a = prim["attributes"]
            k = 0
            while "JOINTS_%d" % k in a:
                jj, ww = g.acc(a["JOINTS_%d" % k]), g.acc(a["WEIGHTS_%d" % k])
                for idx in np.unique(jj[ww > 0]):
                    used.add((n["skin"], int(idx)))
                k += 1
    return used


def _animated(I, g):
    """Nodes a motion moves away from their rest: any sampled value off the node's own TRS."""
    out = set()
    for an in g.j.get("animations", []):
        for ch in an["channels"]:
            node, path = ch["target"].get("node"), ch["target"]["path"]
            if node is None or node in out or path not in ("translation", "rotation", "scale"):
                continue
            vals = g.acc(an["samplers"][ch["sampler"]]["output"])
            t, q, s = g.trs(node)
            rest = {"translation": t, "rotation": q, "scale": s}[path]
            d = np.abs(vals - rest).max() if path != "rotation" else np.minimum(
                np.abs(vals - rest).max(axis=1), np.abs(vals + rest).max(axis=1)).max()
            if d > 1e-5:
                out.add(node)
    return out


def similarity_gap(a, b):
    """The RMS distance left after the best move, turn and uniform scale of b onto a (Umeyama), over b's size."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    ca, cb = a - a.mean(0), b - b.mean(0)
    size = np.sqrt((cb ** 2).sum(1).mean())
    if len(a) < 3 or size < 1e-9:
        return float("inf")
    u, s, vt = np.linalg.svd(ca.T @ cb)
    d = np.sign(np.linalg.det(u @ vt))
    s[-1] *= d
    u[:, -1] *= d
    r = u @ vt
    k = s.sum() / (cb ** 2).sum()
    return float(np.sqrt(((ca - k * (cb @ r.T)) ** 2).sum(1).mean()) / (k * size))


def check(tools_dir, path, heads, joints_map=None, keep=()):
    """Which joints of path's .glb sit at the template's positions, and which of those the model uses.
    joints_map {glTF joint: template node}; keep: names the map needs (feet, IK legs).
    -> dict(nodes={joint node: template node}, at_template=[node], used=[node], drop=[node], whole=bool, names)."""
    I = rig._tools(tools_dir)
    g = I.Gltf(path)
    joints = _skin_joints(g)
    if not joints:
        raise ValueError("the export has no skinned mesh: skin the model to the rig")
    W = g.world_rest()
    A = _armature_space(g, W, joints)
    jm = joints_map or {}
    nodes = {}
    for k in joints:
        name = g.nodes[k].get("name")
        tn = jm.get(name, name)
        if tn in heads:
            nodes[k] = tn
    ext = np.ptp(np.array(list(heads.values())), axis=0).max() if heads else 1.0
    tol = max(1e-4, 1e-5 * ext)
    at = [k for k, tn in nodes.items() if np.linalg.norm(A[k][:3, 3] - heads[tn]) <= tol]
    whole = len(nodes) >= 3 and similarity_gap([A[k][:3, 3] for k in nodes], [heads[nodes[k]] for k in nodes]) < 1e-4
    weighted = _weighted(g)
    used_nodes = {g.j["skins"][s]["joints"][i] for s, i in weighted}
    used_nodes |= _animated(I, g)
    names = {g.nodes[k].get("name"): k for k in joints}
    for n in keep:
        for cand in (n, next((gn for gn, tn in jm.items() if tn == n), None)):
            if cand in names:
                used_nodes.add(names[cand])
    roots = [k for k in joints if g.parent.get(k) not in joints]
    used_nodes |= set(roots)
    used = [k for k in at if k in used_nodes]
    drop = [k for k in at if k not in used_nodes]
    return dict(nodes=nodes, at_template=at, used=used, drop=drop, whole=bool(whole or (nodes and len(at) == len(nodes))),
                name=lambda k: g.nodes[k].get("name"), g=g)


def refusal(res):
    """The message for an export that still holds the template's positions, or None."""
    nm = res["name"]
    if res["whole"]:
        return ("The rig's rest pose is still Dormin's (the template's), %s. Fit the bones to your model in Edit Mode "
                "first: an export writes only your own bone positions, never the game's" % (
                    "moved, turned or scaled as a whole" if len(res["at_template"]) < len(res["nodes"]) else
                    "unmodified"))
    if res["used"]:
        return ("These bones are used by the model but still sit where Dormin's are: %s. Fit them to your model in "
                "Edit Mode (an export writes only your own bone positions, never the game's)" % ", ".join(
                    sorted(nm(k) for k in res["used"])))
    return None


def _pack(arr, ctype):
    dt = {5121: "u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[ctype]
    return np.ascontiguousarray(arr, dtype=dt).tobytes()


def drop_joints(I, src, dst, drop):
    """src's .glb written to dst without the joint nodes `drop` (each unweighted and unanimated): their children
    re-parented with the dropped rest folded in, the skins' joints, inverse bind matrices and the meshes' JOINTS_n
    renumbered, the motions' channels on them removed. -> how many were dropped."""
    j, binc = glb.read_glb(src)
    g = I.Gltf(src)
    drop = set(drop)
    if not drop:
        glb.write_glb(dst, j, binc)
        return 0
    nodes = j["nodes"]
    parent = dict(g.parent)

    def depth(k):
        d = 0
        while k in parent:
            k, d = parent[k], d + 1
        return d
    order = sorted(drop, key=depth)  # top-down: a dropped child of a dropped node sees its parent folded in
    local = {}
    for k in order:
        lk = local.get(k, _local(I, g, k))
        for c in nodes[k].get("children", []):
            m = lk @ local.get(c, _local(I, g, c))
            local[c] = m
            parent[c] = parent.get(k)
            p = parent.get(k)
            if p is not None:
                nodes[p].setdefault("children", []).append(c)
        if parent.get(k) is not None:
            nodes[parent[k]]["children"] = [c for c in nodes[parent[k]]["children"] if c != k]
    for c, m in local.items():
        if c in drop:
            continue
        sc = np.linalg.norm(m[:3, :3], axis=0)
        n = nodes[c]
        n.pop("matrix", None)
        n["translation"] = [float(v) for v in m[:3, 3]]
        n["rotation"] = [float(v) for v in I.matq(m[:3, :3] / sc)]
        if np.abs(sc - 1).max() > 1e-6:
            n["scale"] = [float(v) for v in sc]
        else:
            n.pop("scale", None)
    remap, new = {}, []
    for i, n in enumerate(nodes):
        if i not in drop:
            remap[i] = len(new)
            new.append(n)
    for n in new:
        if "children" in n:
            n["children"] = [remap[c] for c in n["children"] if c not in drop]
            if not n["children"]:
                del n["children"]
    j["nodes"] = new
    for sc in j.get("scenes", []):
        sc["nodes"] = [remap[k] for k in sc.get("nodes", []) if k not in drop]
    replace = {}
    views_used = {}
    for a in j.get("accessors", []):
        if "bufferView" in a:
            views_used[a["bufferView"]] = views_used.get(a["bufferView"], 0) + 1

    def rewrite(acc_i, data):
        a = j["accessors"][acc_i]
        bv = j["bufferViews"][a["bufferView"]]
        if views_used[a["bufferView"]] != 1 or a.get("byteOffset", 0) or bv.get("byteStride") or a.get("sparse"):
            raise ValueError("unexpected accessor layout in the export (accessor %d)" % acc_i)
        replace[a["bufferView"]] = data
    jmaps = []
    for si, sk in enumerate(j.get("skins", [])):
        keep_i = [i for i, k in enumerate(sk["joints"]) if k not in drop]
        jm = np.zeros(len(sk["joints"]), np.int64)
        for new_i, old_i in enumerate(keep_i):
            jm[old_i] = new_i
        jmaps.append(jm)
        if "inverseBindMatrices" in sk:
            ibm = g.acc(sk["inverseBindMatrices"])
            rewrite(sk["inverseBindMatrices"], _pack(ibm[keep_i], 5126))
            j["accessors"][sk["inverseBindMatrices"]]["count"] = len(keep_i)
        sk["joints"] = [remap[sk["joints"][i]] for i in keep_i]
        if "skeleton" in sk:
            sk["skeleton"] = remap.get(sk["skeleton"], sk["joints"][0])
    done = set()
    for n in new:
        if "mesh" not in n or "skin" not in n:
            continue
        jm = jmaps[n["skin"]]
        for prim in j["meshes"][n["mesh"]]["primitives"]:
            k = 0
            while "JOINTS_%d" % k in prim["attributes"]:
                ai = prim["attributes"]["JOINTS_%d" % k]
                if ai not in done:
                    done.add(ai)
                    jj = g.acc(ai)
                    rewrite(ai, _pack(jm[jj], j["accessors"][ai]["componentType"]))
                k += 1
    for an in j.get("animations", []):
        chans = [c for c in an["channels"] if c["target"].get("node") not in drop]
        smap, samplers = {}, []
        for c in chans:
            if c["sampler"] not in smap:
                smap[c["sampler"]] = len(samplers)
                samplers.append(an["samplers"][c["sampler"]])
            c["sampler"] = smap[c["sampler"]]
            if "node" in c["target"]:
                c["target"]["node"] = remap[c["target"]["node"]]
        an["channels"], an["samplers"] = chans, samplers
    j["animations"] = [an for an in j.get("animations", []) if an["channels"]] or j.get("animations", [])
    if not j.get("animations"):
        j.pop("animations", None)
    if replace:
        binc = glb._relayout(j, binc, replace)
    glb.write_glb(dst, j, binc)
    return len(drop)


def guard(tools_dir, src, dst, heads, joints_map=None, keep=()):
    """check, then refuse (ValueError, nothing written) or write dst without the unused template joints.
    -> [names dropped]."""
    res = check(tools_dir, src, heads, joints_map, keep)
    msg = refusal(res)
    if msg:
        raise ValueError(msg)
    names = sorted(res["name"](k) for k in res["drop"])
    drop_joints(rig._tools(tools_dir), src, dst, res["drop"])
    return names


def map_without(m, dropped):
    """The map with the dropped joints' rows removed (their nodes stay the template's, zero length)."""
    if not dropped:
        return m
    out = dict(m)
    out["joints"] = {k: v for k, v in m.get("joints", {}).items() if k not in set(dropped)}
    return out

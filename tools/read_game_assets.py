#!/usr/bin/env python3
"""Read a game asset from the player's own NICO.DAT for reference in Blender: model, skeleton, collision, textures,
motions. The Blender add-on (tools/blender/aom_colossus, Import from game) runs it and builds the scene from its output.

    python tools/read_game_assets.py list [--kind colossus|character|prop|area|terrain] [--search TEXT] [--nico F]
    python tools/read_game_assets.py read --kind colossus --name Phaedra --out DIR [--motions] [--no-textures]
    python tools/read_game_assets.py read --kind area --name 2236 --out DIR
    python tools/read_game_assets.py read --kind terrain --name chip_31_28 --out DIR
    python tools/read_game_assets.py measure [--name Dormin --name Phaedra ...]   collision against the visible model
    python tools/read_game_assets.py measure --kind terrain --name chip_31_28 ...   a chip as the game streams it
    python tools/read_game_assets.py --self-test

Kinds (`list` prints each with its id; `read --name` takes the id or the name):
  colossus   the 16 colossi by their names (Valus .. Malus) and Dormin: the model, its skeleton, every collision file
             of the model (`<model>_coli` the body, `_weak_coli`, `_wall_col`, ...) and optionally its motions:
             every record of its motion-defs, whose animobj rows sit in other groups too (model_motions)
  character  every other skinned model (player_A, horse_A, girl_A, guard_A ...)
  prop       a static model (an NMO with no skeleton) with the static collision of the same entry, if any
  area       a stage group: every static model and static collision in it, as placed in their files (the colossus
             arenas, the shrine and the stage pieces), and world_<region>: an area's 16 ground collision pieces
  terrain    a map chip of the open world, chip_X_Z (0..59 each): its two detail layers' models (layer 1 marked
             "lod": 1), its textures and the area collision pieces reaching into its square, all in world positions.
             `measure --kind terrain --name chip_X_Z` prints each layer
             as the host loader builds it, the line a headless run's terrain.watch logs for the same chip.

`read` writes DIR/<id>/asset.json and DIR/<id>/textures/<name>.png. DIR (default ~/aom_game_assets, outside any
checkout) inside a git checkout or with a `mods` folder in its path is refused: these are the game's own files, never
committed or shipped in a mod; the add-on marks everything it builds from them and its export refuses them.

asset.json, in Blender's frame (Z up, the game's X mirrored as the importer reads glTF, model units):
  kind, id, name, model, group, source
  bones      [{name, parent, matrix (4x4 rest, armature space, row-major)}] or []
  meshes     [{name, role ("visible" | "collision"), file, verts [[x, y, z]], tris [[a, b, c]], uvs (per corner
             [[u, v] x 3] or null), weights ([[[bone, w], ...]] per vertex, or null), tri_material [i],
             materials [{name, texture, surface, climb, slip, ledge, weak_point, attribute, parts, materi, action}]}]
  textures   {name: file}
  motions    [{name, frames, rotations: [[w, x, y, z] x frames] per bone or null (rest)}]: each pose bone's rotation
             relative to its rest, in Blender's frame
Collision triangles carry the game's attribute word decoded (import_gltf's KINDS and the arena's kinds): a skinned
collision's MATERI to the add-on's surface kinds, climbable when BOSS or GRIP is set and SLIP is not; a static
collision's MATERI to the arena kinds, `climb` the GRIP bit, `slip` ACTION 22, `ledge` false on ACTION 6.
Exit: 0 ok / 2 failed / 3 UNMEASURED (NICO.DAT absent).
"""
import argparse
import collections
import json
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_nico_manifest import parse_header_bytes  # noqa: E402
from pack_nico_group import parse_group_blob, parse_payload  # noqa: E402
from write_mod_assets import Xff  # noqa: E402

ENC = "latin1"
DEFAULT_OUT = os.path.join(os.path.expanduser("~"), "aom_game_assets")
# The colossi in game order: (name, boss code as the boss table names it, model). Dormin is the ending's playable form.
COLOSSI = (("Valus", "MINOTOUR", "minotaur_A"), ("Quadratus", "MAMMOTH", "boss_A"), ("Gaius", "KNIGHT", "knight_A"),
           ("Phaedra", "KIRIN", "kirin_A"), ("Avion", "BIRD", "bird_A"), ("Barba", "MINOTOUR_B", "minotaur_B"),
           ("Hydrus", "EEL", "eel_B"), ("Kuromori", "YAMORI_B", "yamori_B"), ("Basaran", "TORTOISE", "kame_A"),
           ("Dirge", "NARGA", "narga_A"), ("Celosia", "LEO", "leo_A"), ("Pelagia", "POSEIDON", "poseidon_A"),
           ("Phalanx", "SNAKE_C", "snake_C"), ("Cenobia", "CERBERUS", "cerberus_A"), ("Argus", "MINOTOUR_C",
                                                                                      "minotaur_C"),
           ("Malus", "EVIS", "buddha_A"), ("Dormin", "DORMIN", "dormin_A"))
SKIN_MATERI = {1: "stone", 3: "metal", 4: "rock", 7: "wood", 11: "skin", 12: "fur", 13: "bone"}
AREA_MATERI = {1: "stone", 2: "grass", 3: "metal", 4: "rock", 5: "gravel", 6: "soil", 7: "wood", 8: "sand"}
ATTR_BOSS, ATTR_SLIP, ATTR_GRIP, ATTR_DAMAGE = 0x1, 0x2, 0x4, 0x8
ACT_EDGE_NO_HANG, ACT_ABSOLUTE_SLIP2 = 6, 22


def default_nico():
    d = os.environ.get("AOM_DISC_DIR")
    if d and os.path.exists(os.path.join(d, "NICO.DAT")):
        return os.path.join(d, "NICO.DAT")
    from write_mod_assets import DEFAULT_NICO
    return DEFAULT_NICO


# ------------------------------------------------------------------------------------------------ disc


# The PAL disc's archive is NICO.DAT followed by XAB .. XAE on consecutive sectors (NicoDisc,
# src/kernel/io/nico_overlay_backend.h); 727 of its 2356 stage groups and every map chip lie past NICO.DAT's 1 GB.
SPAN = ("XAB", "XAC", "XAD", "XAE")


class Disc:
    """The disc's groups, read on demand: {path: bytes} of a group's payload files and its entries."""

    def __init__(self, nico):
        self.nico = nico
        d = os.path.dirname(os.path.abspath(nico))
        self.parts = [(nico, os.path.getsize(nico))]
        for n in SPAN:
            p = os.path.join(d, n)
            if not os.path.exists(p):
                break
            self.parts.append((p, os.path.getsize(p)))
        with open(nico, "rb") as f:
            self.head = f.read(0x30000)
        self.hdr = parse_header_bytes(self.head, 1)
        normal, langs = self.hdr["group_count_normal"], self.hdr["records"][0]["tex_languages"]
        # A language texture group is read in its first language's copy (as export_game_textures does).
        self.groups = list(range(normal)) + [normal + k * langs for k in range(self.hdr["tex_group_count"])]
        self._cache = {}
        self._fh = {}

    def read(self, off, n):
        """n bytes at byte offset off of the archive span (short past its end)."""
        out = bytearray()
        for p, size in self.parts:
            if off >= size:
                off -= size
                continue
            f = self._fh.get(p)
            if f is None:
                f = self._fh[p] = open(p, "rb")
            f.seek(off)
            out += f.read(n - len(out))
            off = 0
            if len(out) >= n:
                break
        return bytes(out)

    def entries(self, gi):
        if gi not in self._cache:
            sec, sz = self.hdr["group_offsets"][gi]
            ents = []
            if sz:
                blob = self.read(sec * 2048, sz)
                try:
                    for e in parse_group_blob(blob):
                        subs = []
                        if e["payload"]:
                            try:
                                subs = [(s["path"].rstrip(b"\0").decode(ENC), s["data"])
                                        for s in parse_payload(e["payload"])["subs"]]
                            except (ValueError, struct.error):
                                subs = []
                        ents.append(dict(type=e["type"] & 0x3FF, name=e["name"], hash=e["hash"], xff=e["xff"],
                                         files=subs))
                except (ValueError, struct.error):
                    ents = []
            if len(self._cache) > 8:
                self._cache.pop(next(iter(self._cache)))
            self._cache[gi] = ents
        return self._cache[gi]

    def groups_of(self, h):
        """The groups holding an entry of hash h (the whole disc indexed once, hashes only)."""
        if not hasattr(self, "_by_hash"):
            self._by_hash = collections.defaultdict(list)
            for gi in self.groups:
                sec, sz = self.hdr["group_offsets"][gi]
                if not sz:
                    continue
                n = struct.unpack("<I", self.read(sec * 2048, 4))[0]
                toc = self.read(sec * 2048 + 4, 16 * n)  # (type, hash, size, payload size) per entry
                for i in range(n):
                    self._by_hash[struct.unpack_from("<I", toc, 16 * i + 4)[0]].append(gi)
        return self._by_hash.get(h, [])

    def entry(self, h):
        """(group, entry) of hash h, the first group holding it, or (None, None)."""
        for gi in self.groups_of(h):
            for e in self.entries(gi):
                if e["hash"] == h:
                    return gi, e
        return None, None

    def files(self, gi):
        out = {}
        for e in self.entries(gi):
            for p, d in e["files"]:
                out.setdefault(p, d)
        return out


CACHE_VERSION = 2  # bump when the catalog or asset.json layout changes: older caches are read again


def step(text, done=None, total=None):
    """A progress line the Blender add-on shows (core/jobs.py): `step: <text>` and `progress: <done>/<total>`."""
    print("step: %s" % text, flush=True)
    if total:
        progress(done or 0, total)


def progress(done, total):
    print("progress: %d/%d" % (done, total), flush=True)


def disc_stamp(disc):
    st = os.stat(disc.nico)
    return [os.path.abspath(disc.nico), st.st_size, st.st_mtime_ns, CACHE_VERSION]


def catalog_cached(disc, cache_dir):
    """catalog(disc), kept in cache_dir/catalog_full.json for this NICO.DAT (by path, size and time)."""
    path = os.path.join(cache_dir, "catalog_full.json")
    stamp = disc_stamp(disc)
    try:
        with open(path, encoding="utf-8") as f:
            c = json.load(f)
        if c.get("stamp") == stamp:
            step("The game's list (cached)")
            return c["catalog"]
    except (OSError, ValueError, KeyError):
        pass
    cat = catalog(disc)
    os.makedirs(cache_dir, exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(dict(stamp=stamp, catalog=cat), f)
    os.replace(tmp, path)
    return json.loads(json.dumps(cat))  # as the cache gives it back (tuples as lists)


def catalog(disc):
    """{kind: [dict(id, name, model, group, files...)]} over every group."""
    first = {}  # path -> first group holding it
    holders = collections.defaultdict(set)  # path -> every group holding it
    entry_of = {}  # (group, path) -> entry name
    clb_of_entry = collections.defaultdict(list)  # (group, entry name) -> clb paths
    group_static = collections.defaultdict(lambda: dict(nmo=[], clb=[]))
    step("Reading the NICO.DAT index", 0, len(disc.groups))
    for k, gi in enumerate(disc.groups):
        if k % 50 == 0:
            progress(k, len(disc.groups))
        for e in disc.entries(gi):
            for p, _ in e["files"]:
                first.setdefault(p, gi)
                holders[p].add(gi)
                entry_of[(gi, p)] = e["name"]
                if p.endswith(".clb"):
                    clb_of_entry[(gi, e["name"])].append(p)
        disc._cache.clear()
    skel = {}
    for p in first:
        if p.startswith("skel/") and p.endswith(".skb"):
            m = os.path.basename(p)[:-4]
            both = sorted(holders[p] & holders.get("nmo/%s.nmo" % m, set()))
            full = [g for g in both if g in holders.get("col/%s_coli.clb" % m, set())]
            skel[m] = (full or both or [first[p]])[0]
    out = dict(colossus=[], character=[], prop=[], area=[], terrain=[])
    col_models = set()
    for name, code, model in COLOSSI:
        gi = skel.get(model)
        if gi is None or "nmo/%s.nmo" % model not in first:
            continue
        col_models.add(model)
        out["colossus"].append(dict(id=name.lower(), name=name, code=code, model=model, group=gi))
    for model, gi in sorted(skel.items()):
        if model in col_models or "nmo/%s.nmo" % model not in first:
            continue
        out["character"].append(dict(id=model, name=model, model=model, group=gi))
    for p, gi in sorted(first.items()):
        if not p.endswith(".nmo") or os.path.basename(p)[:-4] in skel:
            continue
        ent = entry_of[(gi, p)]
        out["prop"].append(dict(id=os.path.basename(p)[:-4], name=ent, model=p, group=gi,
                                clb=sorted(clb_of_entry.get((gi, ent), []))))
    for (gi, p), ent in entry_of.items():
        stem = os.path.basename(p)[:-4]
        if p.endswith(".nmo") and stem not in skel:
            group_static[gi]["nmo"].append(p)
        elif p.endswith(".clb") and not any(stem.startswith(m + "_") for m in skel):
            group_static[gi]["clb"].append(p)
    # The seamless world's ground collision: 16 pieces a region (col_div16/<region>_col_div16_NN.clb), one group each.
    regions = collections.defaultdict(list)
    for gi in sorted(group_static):
        s = group_static[gi]
        div = [c for c in s["clb"] if c.startswith("col_div16/")]
        for c in div:
            regions[os.path.basename(c).rsplit("_col_div16_", 1)[0]].append((gi, c))
        rest = [c for c in s["clb"] if c not in div]
        if not rest:
            continue
        label = ", ".join(sorted({os.path.basename(c)[:-4].replace("_col", "") for c in rest})[:4])
        out["area"].append(dict(id=str(gi), name="group %d: %s" % (gi, label), group=gi,
                                parts=[(gi, p) for p in sorted(set(s["nmo"]) | set(rest))]))
    for r, parts in sorted(regions.items(), reverse=True):
        out["area"].insert(0, dict(id="world_" + r, name="world %s: the ground's collision (%d pieces)" % (
            r, len(parts)), group=parts[0][0], parts=sorted(set(parts))))
    out["terrain"] = terrain_catalog(disc)
    return out


def item_info(kind, it):
    """A short line about a listed item, for the add-on's name search."""
    if kind == "terrain":
        return "%s, layer 0 %d KB, layer 1 %d KB" % (it["name"], it["bytes"][0] // 1024, it["bytes"][1] // 1024)
    if kind == "colossus":
        return "%s, model %s, group %d" % (it.get("code", ""), it["model"], it["group"])
    if kind == "character":
        return "skinned model, group %d" % it["group"]
    if kind == "prop":
        return "%s, group %d%s" % (it["name"], it["group"], ", with collision" if it.get("clb") else "")
    return it["name"]


def find(cat, kind, name):
    key = str(name).lower()
    for it in cat[kind]:
        if key in (it["id"].lower(), it["name"].lower(), it.get("model", "").lower(), it.get("code", "").lower()):
            return it
    raise SystemExit("no %s named %s (python tools/read_game_assets.py list --kind %s)" % (kind, name, kind))


# ------------------------------------------------------------------------------------------------ decoders


def cstr(b, o):
    return b[o:b.index(b"\0", o)].decode(ENC)


def read_skb(x):
    """(nodes [dict(name, parent, t, q)], root offset): import_gltf.read_skb's reading, no numpy."""
    c = Xff(x)
    R = c.rodata
    n, table = struct.unpack_from("<II", R, c.entry + 4)
    root = struct.unpack_from("<3f", R, c.entry + 0x10)
    nodes = []
    for i in range(n):
        f = struct.unpack_from("<Iiif4f4f3if", R, table + 64 * i)
        nodes.append(dict(name=cstr(R, f[0]), t=f[4:7], q=f[8:12], parent=f[14]))
    return nodes, root


def qmat(q):
    """The rotation matrix of a stored quaternion (x, y, z, w), stored as the conjugate (encode_mod_assets)."""
    x, y, z, w = -q[0], -q[1], -q[2], q[3]
    return [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
            [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
            [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]


def m4(r, t):
    return [r[0] + [t[0]], r[1] + [t[1]], r[2] + [t[2]], [0.0, 0.0, 0.0, 1.0]]


def mmul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def mapply(m, p, w=1.0):
    return [m[i][0] * p[0] + m[i][1] * p[1] + m[i][2] * p[2] + m[i][3] * w for i in range(3)]


def worlds(nodes, qs=None):
    out = [None] * len(nodes)

    def w(i):
        if out[i] is None:
            n = nodes[i]
            m = m4(qmat(qs[i] if qs else n["q"]), n["t"])
            out[i] = mmul(w(n["parent"]), m) if n["parent"] >= 0 else m
        return out[i]
    for i in range(len(nodes)):
        w(i)
    return out


def nmo_tables(x):
    """(texture names, [surface (name, texture index or -1)], [geometry (lod, surface)]) of an NMO."""
    c = Xff(x)
    R = c.rodata
    tex_off, tex_n = struct.unpack_from("<2I", R, c.entry + 0x40)
    srf_off, srf_n = struct.unpack_from("<2I", R, c.entry + 0x50)
    geo, gcnt = struct.unpack_from("<2I", R, c.entry + 0x60)
    tex = [cstr(R, struct.unpack_from("<I", R, tex_off + 32 * i + 4)[0]) for i in range(tex_n)]
    srf = []
    for i in range(srf_n):
        o = srf_off + 288 * i
        t, = struct.unpack_from("<i", R, o + 0x2C)
        srf.append((cstr(R, struct.unpack_from("<I", R, o + 0xC)[0]), t if 0 <= t < tex_n else -1))
    geos = [struct.unpack_from("<5I", R, geo + 32 * i)[1:3] for i in range(gcnt)]
    return tex, srf, geos


def nmo_skinned_strips(x):
    """encode_mod_assets.decode_nmo_strips, tolerating the empty strips retail packets carry (an MSCNT after only a
    start state: minotaur_A's second surface)."""
    import encode_mod_assets as E
    c = Xff(x)
    R = c.rodata
    geo, gcnt = struct.unpack_from("<2I", R, c.entry + 0x60)
    out = []
    for gi in range(gcnt):
        size, _lod, surf, _nb, p = struct.unpack_from("<5I", R, geo + 32 * gi)
        end = p + size
        p += 12
        strips, cur = [], {}
        while p < end:
            imm, num, cmd = struct.unpack_from("<HBB", R, p)
            p += 4
            if cmd == 0 and imm == 0 and num == 0:
                break
            if cmd == 0x6C and num == 1:
                p += 16
            elif cmd == 0x68:
                cur["p"] = [struct.unpack_from("<3f", R, p + 12 * k) for k in range(num)]
                p += 12 * num
            elif cmd == 0x6D and imm & 0xFF == 3:
                cur["uv"] = [tuple(a / 4096 for a in struct.unpack_from("<2h", R, p + 8 * k)) for k in range(num)]
                p += 8 * num
            elif cmd == 0x6D:
                p += 8 * num
            elif cmd == 0x65:
                cur["uv"] = [tuple(a / 4096 for a in struct.unpack_from("<2h", R, p + 4 * k)) for k in range(num)]
                p += 4 * num
            elif cmd == 0x6E:
                p += 4 * num
            elif cmd == 0x6C:
                sk = []
                for k in range(num):
                    f = struct.unpack_from("<3fI", R, p + 16 * k)
                    sk.append([(int(math.floor(a)), a - math.floor(a)) for a in f[:3] if a != 0.0])
                cur["s"] = sk
                p += 16 * num
            elif cmd == 0x17:
                if cur.get("p") and cur.get("s"):
                    uv = cur.get("uv") or [(0.0, 0.0)] * len(cur["p"])
                    strips.append([(a, None, b, c_) for a, b, c_ in zip(cur["p"], uv, cur["s"])])
                cur = {}
        out.append((surf, strips))
    del E
    return out


def nmo_mesh(x, skinned):
    """The model's finest level of detail as triangles: (positions, uvs per corner, skin per position or None,
    triangles, surface per triangle, texture names, surfaces). Strip triangle j is (j, j+1, j+2), odd ones
    reversed (import_gltf.strip_tris); a triangle with a repeated corner is the strip's join and is left out."""
    import encode_mod_assets as E
    tex, srf, geos = nmo_tables(x)
    lod0 = min((g[0] for g in geos), default=0)
    dec = nmo_skinned_strips(x) if skinned else E.decode_nmo_vif(x)
    P, SK, T, TS, UV = [], [], [], [], []
    key = {}
    for gi, (surf, strips) in enumerate(dec):
        if geos[gi][0] != lod0:
            continue
        for s in strips:
            ids, uvs = [], []
            for v in s:
                if skinned:
                    p, _n, uv, sk = v
                    k = (tuple(round(a, 5) for a in p), tuple(sorted((b, round(w, 4)) for b, w in sk)))
                else:
                    p, uv = v["p"], v["uv"]
                    sk = None
                    k = tuple(round(a, 5) for a in p)
                if k not in key:
                    key[k] = len(P)
                    P.append(tuple(p))
                    SK.append(sk)
                ids.append(key[k])
                uvs.append(tuple(uv) if uv else (0.0, 0.0))
            for j in range(len(ids) - 2):
                a, b, c = (j, j + 1, j + 2) if j % 2 == 0 else (j + 2, j + 1, j)
                if len({ids[a], ids[b], ids[c]}) < 3:
                    continue
                T.append((ids[a], ids[b], ids[c]))
                UV.append((uvs[a], uvs[b], uvs[c]))
                TS.append(surf)
    return P, UV, (SK if skinned else None), T, TS, tex, srf


def decode_clb(x):
    """Any collision file as triangles in its rest pose: dict(static, corners [[(node, (x, y, z, w)) ...] per corner],
    tris [(a, b, c, attribute index)], attrs [64-bit words], ledges count, tri_ledges [(edge a-b, b-c, c-a a ledge) per
    tri]). A skinned (full) group's vertex is
    node-local with x y z times its weight; a dependent surface's corner is a group vertex or the sum of an
    influence's weighted copies (collGetVertexPoints3Full); a compact group's vertex is 16-bit, scaled by its compress
    record (collGetVertexPoints3Comp)."""
    c = Xff(x)
    R = c.rodata
    h = c.entry
    _w00, gc, gt, ni, nd, ia, da = struct.unpack_from("<iiIiiII", R, h)
    tree, = struct.unpack_from("<I", R, h + 0x1C)
    ac, at = struct.unpack_from("<iI", R, h + 0x30)
    attrs = [struct.unpack_from("<Q", R, at + 16 * i)[0] for i in range(ac)]
    corners, tris, ledges, tri_ledges = [], [], 0, []
    cid = {}

    def corner(terms):
        k = tuple((g, tuple(round(v, 6) for v in q)) for g, q in terms)
        if k not in cid:
            cid[k] = len(corners)
            corners.append(terms)
        return cid[k]
    gverts = []
    for gi in range(gc):
        o = gt + 0x90 * gi
        nv, vp, compact, short = struct.unpack_from("<iIBB", R, o)
        comp, ns, sp, _bp = struct.unpack_from("<IiII", R, o + 0xC)
        if compact:
            off = struct.unpack_from("<4f", R, comp)
            sc = struct.unpack_from("<4f", R, comp + 16)
            V = [tuple(struct.unpack_from("<3h", R, vp + 6 * i)[k] / 32768.0 * sc[k] + off[k] for k in range(3)) + (1.0,)
                 for i in range(nv)]
        else:
            V = [struct.unpack_from("<4f", R, vp + 16 * i) for i in range(nv)]
        gverts.append(V)
        for i in range(ns):
            if short:
                s = struct.unpack_from("<10H", R, sp + 0x14 * i)
                a, v = s[0], s[1:4]
                fl = tuple(bool(s[4 + 2 * k] not in (0, 0x8000) and s[4 + 2 * k] & 0x7FFF) for k in range(3))
            else:
                s = struct.unpack_from("<3I" + "iIi" * 3 + "i", R, sp + 0x34 * i)
                v, a = s[:3], s[12]
                fl = tuple(s[3 + 3 * k] != 0 for k in range(3))
            ledges += sum(fl)
            tri_ledges.append(fl)
            tris.append(tuple(corner([(gi, V[k])]) for k in v) + (a,))
    infl = []
    for k in range(ni):
        r, = struct.unpack_from("<I", R, ia + 4 * k)
        n, = struct.unpack_from("<i", R, r)
        infl.append([struct.unpack_from("<iI", R, r + 4 + 8 * j) for j in range(n)])
    for k in range(nd):
        d = struct.unpack_from("<6i" + "iIi" * 3 + "i", R, da + 0x40 * k)
        cs = []
        for j in range(3):
            g, v = d[2 * j], d[2 * j + 1]
            terms = [(g, gverts[g][v])] if g >= 0 else [(gg, gverts[gg][vv]) for gg, vv in infl[v]]
            cs.append(corner(terms))
        fl = tuple(d[6 + 3 * m] != 0 for m in range(3))
        ledges += sum(fl)
        tri_ledges.append(fl)
        tris.append(tuple(cs) + (d[15],))
    return dict(static=bool(tree) or gc == 1, corners=corners, tris=tris, attrs=attrs, ledges=ledges // 2,
                tri_ledges=tri_ledges, groups=gc, influences=ni, deps=nd)


def skin_kind(word):
    """A skinned collision attribute as the add-on's marks (import_gltf.attr_word read back)."""
    materi = word >> 10 & 0x1F
    slip = bool(word & ATTR_SLIP)
    climb = bool(word & (ATTR_BOSS | ATTR_GRIP)) and not slip
    kind = SKIN_MATERI.get(materi, "skin" if climb else "stone")
    if kind == "stone" and word & ATTR_BOSS:
        kind = "armor"
    action = word >> 26 & 0x1F
    if materi == 0 and action in (25, 26):  # the *_wall_col push walls (import_gltf.KIND_ACTION)
        kind = "push_wall" if action == 25 else "fly_wall"
    return dict(surface=kind, climb=climb, slip=slip, ledge=True, parts=word >> 4 & 0x3F, materi=materi,
                action=action, etc=word >> 31 & 0x1F, cam_opt=word >> 42 & 0xF, dp=word >> 47 & 0x7F)


def area_kind(word):
    """A static collision attribute as the arena import's marks (import_gltf.arena_attr_word read back)."""
    materi, act = word >> 10 & 0x1F, word >> 26 & 0x1F
    return dict(surface=AREA_MATERI.get(materi, "stone"), climb=bool(word & ATTR_GRIP), slip=act == ACT_ABSOLUTE_SLIP2,
                ledge=act != ACT_EDGE_NO_HANG, parts=word >> 4 & 0x3F, materi=materi, action=act)


# ------------------------------------------------------------------------------------------------ to Blender's frame


def to_blender(p, lift=0.0):
    """A game-space point to Blender (rig.game_to_blender): glTF mirrors the game's X, Blender is Z up."""
    return [-p[0], -p[2], p[1] + lift]


C = [[-1.0, 0.0, 0.0], [0.0, 0.0, -1.0], [0.0, 1.0, 0.0]]  # game -> Blender (det -1: a rotation stays proper)


def conj3(r):
    """C r C^T."""
    cr = [[sum(C[i][k] * r[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
    return [[sum(cr[i][k] * C[j][k] for k in range(3)) for j in range(3)] for i in range(3)]


def mat_quat(r):
    """(w, x, y, z) of a rotation matrix."""
    tr = r[0][0] + r[1][1] + r[2][2]
    if tr > 0:
        s = math.sqrt(tr + 1.0) * 2
        q = (0.25 * s, (r[2][1] - r[1][2]) / s, (r[0][2] - r[2][0]) / s, (r[1][0] - r[0][1]) / s)
    elif r[0][0] > r[1][1] and r[0][0] > r[2][2]:
        s = math.sqrt(1.0 + r[0][0] - r[1][1] - r[2][2]) * 2
        q = ((r[2][1] - r[1][2]) / s, 0.25 * s, (r[0][1] + r[1][0]) / s, (r[0][2] + r[2][0]) / s)
    elif r[1][1] > r[2][2]:
        s = math.sqrt(1.0 + r[1][1] - r[0][0] - r[2][2]) * 2
        q = ((r[0][2] - r[2][0]) / s, (r[0][1] + r[1][0]) / s, 0.25 * s, (r[1][2] + r[2][1]) / s)
    else:
        s = math.sqrt(1.0 + r[2][2] - r[0][0] - r[1][1]) * 2
        q = ((r[1][0] - r[0][1]) / s, (r[0][2] + r[2][0]) / s, (r[1][2] + r[2][1]) / s, 0.25 * s)
    n = math.sqrt(sum(a * a for a in q))
    return [a / n for a in q]


def rot3(m):
    return [row[:3] for row in m[:3]]


def t3(r):
    return [[r[j][i] for j in range(3)] for i in range(3)]


def m3mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


# ------------------------------------------------------------------------------------------------ readers


def materials_of(kinds, words, prefix, static):
    mats, idx = [], {}
    for a, w in enumerate(words):
        k = kinds(w)
        name = "%s_%s%s_%x" % (prefix, k["surface"], "_climb" if k["climb"] else "_slip" if k["slip"] else "", w)
        idx[a] = len(mats)
        mats.append(dict(name=name, texture=None, weak_point=None, attribute="0x%x" % w, static=static, **k))
    return mats, idx


def collision_mesh(path, x, lift, bone_names):
    d = decode_clb(x)
    static = d["static"]
    mats, idx = materials_of(area_kind if static else skin_kind, d["attrs"], "col", static)
    verts, weights = [], []
    rest = getattr(collision_mesh, "rest", None)
    for terms in d["corners"]:
        if static or rest is None:
            p = [sum(q[k] for _, q in terms) for k in range(3)]
            verts.append(to_blender(p, lift))
            weights.append(None)
        else:
            p = [0.0, 0.0, 0.0]
            for g, q in terms:
                wp = mapply(rest[g], q[:3], q[3])
                p = [p[k] + wp[k] for k in range(3)]
            verts.append(to_blender(p, lift))
            weights.append([[bone_names[g], float(q[3])] for g, q in terms])
    tris = [[t[0], t[1], t[2]] for t in d["tris"]]
    return dict(name=os.path.basename(path)[:-4], role="collision", file=path, verts=verts, tris=tris, uvs=None,
                weights=None if static else weights, tri_material=[idx.get(t[3], 0) for t in d["tris"]],
                materials=mats, info=dict(groups=d["groups"], influences=d["influences"], dependent=d["deps"],
                                          ledges=d["ledges"], static=static))


def visible_mesh(path, x, skinned, lift, bone_names):
    P, UV, SK, T, TS, tex, srf = nmo_mesh(x, skinned)
    mats, idx = [], {}
    for s in sorted(set(TS)):
        nm, ti = srf[s] if s < len(srf) else ("surface%d" % s, -1)
        idx[s] = len(mats)
        mats.append(dict(name=nm, texture=tex[ti] if ti >= 0 else None, surface=None, climb=None, weak_point=None))
    return dict(name=os.path.basename(path)[:-4], role="visible", file=path, verts=[to_blender(p, lift) for p in P],
                tris=[list(t) for t in T], uvs=[[[u, 1.0 - v] for u, v in c] for c in UV],
                weights=None if SK is None else [[[bone_names[b], float(w)] for b, w in sk] for sk in SK],
                tri_material=[idx[s] for s in TS], materials=mats)


def bones_json(nodes, lift):
    W = worlds(nodes)
    out = []
    for i, n in enumerate(nodes):
        r = conj3(rot3(W[i]))
        t = to_blender([W[i][k][3] for k in range(3)], lift)
        out.append(dict(name=n["name"], parent=n["parent"], matrix=[r[0] + [t[0]], r[1] + [t[1]], r[2] + [t[2]],
                                                                    [0.0, 0.0, 0.0, 1.0]]))
    return out


def motions_json(nodes, anbs):
    """Each motion as pose-bone rotations relative to the rest: the game's local rotation against the rest's local
    rotation, both conjugated into Blender's frame (the bones' rest matrices are the nodes' own, bones_json)."""
    import encode_mod_assets as E
    rest_l = [qmat(n["q"]) for n in nodes]
    out = []
    for name, x in anbs:
        frames, tracks = E.decode_anb(x)
        rots = []
        for i in range(len(nodes)):
            keys = tracks[i][1] if i < len(tracks) else None
            if not keys or all(max(abs(a - b) for a, b in zip(k, nodes[i]["q"])) < 1e-6 for k in keys):
                rots.append(None)
                continue
            rl = t3(rest_l[i])
            rots.append([mat_quat(conj3(m3mul(rl, qmat(k)))) for k in keys])
        out.append(dict(name=name, frames=frames, rotations=rots))
    return out


def textures(disc, gi, names, out_dir, log):
    """Writes each named texture's PNG; finds it in the group, else anywhere on the disc. -> {name: file}."""
    import export_game_textures as G
    try:
        import PIL  # noqa: F401
        import xxhash  # noqa: F401
    except ImportError:
        log("textures: left out (they need Pillow and xxhash: the add-on's preferences, Install Pillow)")
        return {}
    want = set(n for n in names if n)
    got = {}

    def take(files):
        for p, d in files.items():
            if not p.endswith(".nto"):
                continue
            inf = G.nto_info(d)
            if inf and inf[0] in want and inf[0] not in got:
                got[inf[0]] = d
    take(disc.files(gi))
    if want - set(got):
        step("Textures: searching the disc for %d more" % len(want - set(got)))
        tex, _ = G.scan(disc.nico, log=lambda *a: None)
        for n in want - set(got):
            if n in tex:
                got[n] = tex[n]["nto"]
    os.makedirs(os.path.join(out_dir, "textures"), exist_ok=True)
    out = {}
    for k, (n, d) in enumerate(sorted(got.items())):
        step("Textures: %s" % n, k, len(got))
        im = G.decode_rgba(d)
        if im is None:
            log("texture %s: not PSMT4/PSMT8, left out" % n)
            continue
        f = os.path.join("textures", n + ".png")
        im.save(os.path.join(out_dir, f), "PNG")
        out[n] = f
    for n in sorted(want - set(got)):
        log("texture %s: not found on the disc" % n)
    return out


def read_skinned(disc, it, motions=False):
    gi, model = it["group"], it["model"]
    fs = disc.files(gi)
    nodes, root = read_skb(fs["skel/%s.skb" % model])
    lift = float(root[1])
    names = [n["name"] for n in nodes]
    collision_mesh.rest = worlds(nodes)
    meshes = [visible_mesh("nmo/%s.nmo" % model, fs["nmo/%s.nmo" % model], True, lift, names)]
    for p in sorted(fs):
        if p.startswith("col/%s_" % model) and p.endswith(".clb"):
            stem = os.path.basename(p)[len(model) + 1:-4]
            if "_" in stem.replace("_coli", "").replace("_col", "") and not stem.startswith(("weak", "wall", "chain")):
                continue  # a separate part's collision (kirin_A_hashigo_r_col): its own skeleton
            meshes.append(collision_mesh(p, fs[p], lift, names))
    collision_mesh.rest = None
    if motions:
        step("Finding %s's motions" % it["name"])
    anbs = model_motions(disc, gi, model, len(nodes)) if motions else []
    if anbs:
        step("Decoding %d motions" % len(anbs))
    return dict(kind=it.get("kind"), id=it["id"], name=it["name"], model=model, group=gi, bones=bones_json(nodes, lift),
                meshes=meshes, motions=motions_json(nodes, anbs) if anbs else [])


def model_motions(disc, gi, model, n_nodes, log=print):
    """The model's full motion set: the records of every motion-def (type 30) in its group name animobj rows by hash,
    and those animobj entries sit in other groups too (Phaedra's group 2236 holds only KIRIN_STANDBY; KIRIN_BOOT,
    KIRIN_COMMON and KIRIN_DEATH are groups 147-149), so each is looked up on the whole disc and its ANB files read
    in record order. A motion-def whose animations do not fit the model's skeleton (a part with its own, Phaedra's
    ladder) is left out; ANBs of the group no record names come last. -> [(name, ANB bytes)]."""
    import import_gltf as I
    import pack_nico_group as P
    import encode_mod_assets as E
    pre = "anim/%s_" % model
    out, seen = [], set()

    def take(path, x):
        if path in seen or not path.startswith(pre) or not path.endswith(".anb"):
            return
        seen.add(path)
        out.append((path[len(pre):-4], x))
    for e in disc.entries(gi):
        if e["type"] != 30:
            continue
        try:
            recs = P.portable_records(e["xff"], I.MOTION_SIZE, I.MOTION_REFS, I.MOTION_FREFS)
        except (P.PackError, struct.error, ValueError, IndexError):
            continue
        cand, where = [], set()
        for r in recs:
            a = r[I.MK_ANIM // 4]
            if a[0] != "A":
                continue
            g2, ao = disc.entry(a[1])
            if ao is None or a[3] >= len(ao["files"]):
                continue
            where.add(g2)
            cand.append(ao["files"][a[3]])
        if not cand or not all(p.startswith(pre) for p, _ in cand):
            continue
        if len(E.decode_anb(cand[0][1])[1]) != n_nodes:
            log("motions of %s: %s's animations do not fit the skeleton (a part of its own), left out" % (
                model, e["name"]))
            continue
        for p, x in cand:
            take(p, x)
        log("motions of %s: %s, %d records, from groups %s" % (model, e["name"], len(recs),
                                                                 ", ".join(str(g) for g in sorted(where))))
    for p, x in sorted(disc.files(gi).items()):
        if p.startswith(pre) and p.endswith(".anb") and len(E.decode_anb(x)[1]) == n_nodes:
            take(p, x)
    return out


def read_static(disc, it, log=print):
    """A prop (its model and the static collision of its entry) or an area (every part: (group, path))."""
    gi = it["group"]
    parts = it.get("parts") or [(gi, it["model"])] + [(gi, c) for c in it.get("clb", [])]
    meshes = []
    for g, p in parts:
        x = disc.files(g).get(p)
        try:
            if p.endswith(".nmo"):
                meshes.append(visible_mesh(p, x, False, 0.0, []))
            else:
                m = collision_mesh(p, x, 0.0, [])
                if m["weights"] is None:
                    meshes.append(m)
        except (ValueError, struct.error, KeyError, IndexError, TypeError) as e:
            log("%s: not read (%s)" % (p, e))
    return dict(kind=it.get("kind"), id=it["id"], name=it["name"], model=it.get("model", ""), group=gi, bones=[],
                meshes=meshes, motions=[])


# ------------------------------------------------------------------------------------------------ terrain
# The seamless world's visible ground. The NICO header's map-file table
# (sheetFsLoadIndexTables, after the segment definitions) names one world, "test": a 60 x 60 grid of chips, each
# chip a record per layer (dataType 0 = layer 0, the near detail, `*_lyr0.nmo`; dataType 1 = layer 1, the middle
# ring, `*_lyr1.nmo`) stored twice, row-major (blockType 0, index z * 60 + x) and column-major (blockType 1, x * 60 +
# z), so a line of chips along either axis is one read (modifyGridTileStatesLine). A chip record, as
# sheetFileMapLoadCallback reads it: kind, x, z (12 bytes); kind 0 is an empty cell; else data id (the stage texture
# set), name length, bytes to skip, payload size (16 bytes), the name, the skip, then the payload: one static NMO
# xff, the bytes loadCdSeamlessStageFile reads. Vertices are world positions. Its textures are in the
# stagetexseg_def groups; its collision is the region's col_div16 pieces (150 x 150 each, their own stages), not part
# of the chip.

CHIP = 100.0
LAYER_DATATYPE = (0, 1)  # layer -> the map table's dataType


def map_worlds(disc):
    """The map-file table: [dict(name, counts, tables {(dataType, blockType): [(sector, size)]}, areas)]."""
    if hasattr(disc, "_maps"):
        return disc._maps
    h, off = disc.head, disc.hdr["records_end"]

    def i32(o):
        return struct.unpack_from("<i", h, o)[0]
    worlds = []
    n = i32(off)
    off += 4
    for _ in range(n):
        bl = i32(off)
        name = h[off + 4:off + 4 + bl].rstrip(b"\0").decode(ENC)
        off += 4 + bl
        counts = [i32(off), i32(off + 4), i32(off + 8)]
        off += 12
        tables = {}
        for dt, cnt in ((2, counts[0]), (1, counts[1]), (0, counts[2])):
            for bt in (0, 1):
                tables[(dt, bt)] = [struct.unpack_from("<2I", h, off + 8 * j) for j in range(cnt)]
                off += 8 * cnt
        na = i32(off)
        areas = [struct.unpack_from("<3i", h, off + 4 + 12 * j) for j in range(na)]
        off += 4 + 12 * na
        worlds.append(dict(name=name, counts=counts, tables=tables, areas=areas))
    disc._maps = worlds
    return worlds


def chip_record(disc, layer, x, z, with_payload=True):
    """The chip record at (x, z) of a layer: dict(kind, x, z, id, name, size, xff) or dict(kind=0) for an empty cell."""
    w = map_worlds(disc)[0]
    sec, size = w["tables"][(LAYER_DATATYPE[layer], 0)][z * 60 + x]
    head = disc.read(sec * 2048, min(size, 0x800))
    kind, cx, cz = struct.unpack_from("<3i", head, 0)
    if kind == 0:
        return dict(kind=0, x=cx, z=cz, size=size)
    did, bl, skip, pl = struct.unpack_from("<4I", head, 12)
    rec = dict(kind=kind, x=cx, z=cz, id=did, name=head[28:28 + bl].rstrip(b"\0").decode(ENC), size=size, payload=pl)
    if with_payload:
        rec["xff"] = disc.read(sec * 2048 + 28 + bl + skip, pl)
    return rec


def chip_region(name):
    """`nmo/home_home_m03_m03_lyr0.nmo` -> home: the region whose col_div16 pieces hold the collision."""
    return os.path.basename(name).split("_")[0]


def terrain_catalog(disc):
    """One item a chip that has a model in either layer: id chip_X_Z."""
    out = []
    step("Reading the world's map chips", 0, 60)
    for z in range(60):
        progress(z, 60)
        for x in range(60):
            recs = [chip_record(disc, layer, x, z, False) for layer in (0, 1)]
            if not any(r["kind"] for r in recs):
                continue
            nm = next(os.path.basename(r["name"])[:-9] for r in recs if r["kind"])
            out.append(dict(id="chip_%d_%d" % (x, z), name="%s (chip %d, %d)" % (nm, x, z), group=-1, x=x, z=z,
                            region=chip_region(nm), layers=[r.get("name") for r in recs],
                            bytes=[r.get("payload", 0) for r in recs]))
    return out


def stage_textures(disc):
    """{texture name: [(group, nto bytes)]} of the stagetexseg_def groups (the stage texture sets chips draw with)."""
    if hasattr(disc, "_stex"):
        return disc._stex
    import export_game_textures as G
    rec = next(r for r in disc.hdr["records"] if r["name"] == "stagetexseg_def")
    out = collections.defaultdict(list)
    for gi, (sec, sz) in enumerate(rec["group_offsets"]):
        if not sz:
            continue
        try:
            ents = parse_group_blob(disc.read(sec * 2048, sz))
        except (ValueError, struct.error):
            continue
        for e in ents:
            if not e["payload"]:
                continue
            for sub in parse_payload(e["payload"])["subs"]:
                if b".nto" in sub["path"]:
                    inf = G.nto_info(sub["data"])
                    if inf:
                        out[inf[0]].append((gi, sub["data"]))
    disc._stex = out
    return out


def chip_textures(disc, names, out_dir, log):
    """The chip's textures as PNGs, each from the stage texture set holding most of them. -> {name: file}."""
    import export_game_textures as G
    try:
        import PIL  # noqa: F401
    except ImportError:
        log("textures: left out (they need Pillow: the add-on's preferences, Install Pillow)")
        return {}
    st = stage_textures(disc)
    want = sorted(set(n for n in names if n))
    votes = collections.Counter(g for n in want for g, _ in st.get(n, []))
    os.makedirs(os.path.join(out_dir, "textures"), exist_ok=True)
    out = {}
    for k, n in enumerate(want):
        step("Textures: %s" % n, k, len(want))
        cands = st.get(n) or []
        if not cands:
            log("texture %s: not in the stage texture sets" % n)
            continue
        im = G.decode_rgba(max(cands, key=lambda c: votes[c[0]])[1])
        if im is None:
            log("texture %s: not PSMT4/PSMT8, left out" % n)
            continue
        f = os.path.join("textures", n + ".png")
        im.save(os.path.join(out_dir, f), "PNG")
        out[n] = f
    return out


def strip_stats(x):
    """The model as the host loader builds it (loadNmoRelocated, emitVifSubStrip): every geometry entry of every LOD,
    strips of at least 3 vertices, a strip triangle dropped when two of its corners are the same position.
    -> dict(triangles, vertices, bounds [min, max] in the game's frame, textures)."""
    import encode_mod_assets as E
    tex, _srf, _geos = nmo_tables(x)
    tris = verts = 0
    lo, hi = [math.inf] * 3, [-math.inf] * 3
    for _surf, strips in E.decode_nmo_vif(x):
        for st in strips:
            P = [tuple(v["p"]) for v in st]
            if len(P) < 3:
                continue
            verts += len(P)
            for p in P:
                lo = [min(a, b) for a, b in zip(lo, p)]
                hi = [max(a, b) for a, b in zip(hi, p)]
            tris += sum(1 for j in range(len(P) - 2) if P[j] != P[j + 2] and P[j] != P[j + 1] and P[j + 1] != P[j + 2])
    return dict(triangles=tris, vertices=verts, bounds=[lo, hi], textures=tex)


def chip_rect(x, z, cat_item=None):
    """The chip's square in the game's X and Z, (x0, x1, z0, z1): measured from the chips' own vertices (the grid's
    chip (x, z) spans X 3000 - 100 (x + 1) .. 3000 - 100 x and Z the same in z)."""
    return 3000 - CHIP * (x + 1), 3000 - CHIP * x, 3000 - CHIP * (z + 1), 3000 - CHIP * z


def area_of_chip(x, z):
    """The 600 x 600 area (10 x 10, 6 x 6 chips each) holding chip (x, z), as GetStageContext numbers it: column
    a % 10 = x / 6 (the square's letter), row a / 10 = 9 - z / 6 (its digit); the chips' names agree (chip 0, 0 is
    `a9_si_...`)."""
    return (9 - z // 6) * 10 + x // 6


def area_centre(a):
    """YattsukeGetSeamlessAreaCenter: (X, Z) of area a. A region's col_div16 pieces are in its area's frame."""
    return 2700.0 - (a % 10) * 600.0, (a // 10) * 600.0 - 2700.0


def chip_collision(disc, cat, it, log):
    """The col_div16 pieces of the chip's area and its neighbours' with a triangle corner inside the chip's square,
    each whole and moved to the world (a piece is 150 x 150 of its area's 600 x 600 and does not follow the chip
    grid)."""
    x0, x1, z0, z1 = chip_rect(it["x"], it["z"])
    regions = {}
    for o in cat["terrain"]:
        if abs(o["x"] - it["x"]) <= 1 and abs(o["z"] - it["z"]) <= 1:
            regions.setdefault(o["region"], area_of_chip(o["x"], o["z"]))
    meshes, seen = [], set()
    for r, a in sorted(regions.items()):
        area = next((ar for ar in cat["area"] if ar["id"] == "world_" + r), None)
        cx, cz = area_centre(a)
        for g, p in (area or {}).get("parts", []):
            if p in seen:  # a piece some regions' groups hold twice
                continue
            seen.add(p)
            try:
                m = collision_mesh(p, disc.files(g)[p], 0.0, [])
            except (ValueError, struct.error, KeyError, IndexError) as e:
                log("%s: not read (%s)" % (p, e))
                continue
            # Blender's frame holds (-X, -Z, Y) (to_blender).
            m["verts"] = [[v[0] - cx, v[1] - cz, v[2]] for v in m["verts"]]
            m["info"]["area"] = a
            if any(x0 <= -v[0] <= x1 and z0 <= -v[1] <= z1 for v in m["verts"]):
                meshes.append(m)
    return meshes


def read_terrain(disc, cat, it, log=print):
    """A chip: its two layers' models (layer 1 marked lod 1) and the collision pieces under it."""
    meshes, stats = [], []
    for layer in (0, 1):
        r = chip_record(disc, layer, it["x"], it["z"])
        if not r["kind"]:
            continue
        m = visible_mesh(r["name"], r["xff"], False, 0.0, [])
        m["lod"] = layer
        meshes.append(m)
        st = strip_stats(r["xff"])
        stats.append(dict(layer=layer, name=r["name"], triangles=st["triangles"], vertices=st["vertices"],
                          bounds=st["bounds"]))
    step("Finding the collision under the chip")
    meshes += chip_collision(disc, cat, it, log)
    return dict(kind="terrain", id=it["id"], name=it["name"], model="", group=-1, bones=[], meshes=meshes, motions=[],
                chip=dict(x=it["x"], z=it["z"], rect=chip_rect(it["x"], it["z"]), layers=stats))


def parse_chip(name):
    """chip_30_30, 30_30 or 30,30 -> (30, 30)."""
    t = str(name).lower().replace("chip_", "").replace(",", "_").replace(" ", "").split("_")
    try:
        x, z = int(t[0]), int(t[1])
    except (ValueError, IndexError):
        raise SystemExit("a chip is named chip_X_Z (0..59 each): %s" % name)
    if not (0 <= x < 60 and 0 <= z < 60):
        raise SystemExit("chip %s: x and z are 0..59" % name)
    return x, z


def measure_terrain(disc, names, cat=None, log=print):
    """Per chip and layer: the model as the host loader builds it, to set beside the `[mod-terrain]` line a headless
    run logs for the same chip; with the catalog, also how far the layer-0
    model's vertices lie from the collision pieces under the chip (moved to the world by their area's centre)."""
    import numpy as np
    rows = []
    for nm in names:
        x, z = parse_chip(nm)
        if cat is not None:
            it = next((o for o in cat["terrain"] if (o["x"], o["z"]) == (x, z)), None)
            r0 = chip_record(disc, 0, x, z)
            if it and r0["kind"]:
                VP = np.array(visible_mesh(r0["name"], r0["xff"], False, 0.0, [])["verts"])
                cols = chip_collision(disc, cat, it, lambda *a: None)
                if cols:
                    C = [np.array(m["verts"])[np.array(m["tris"])] for m in cols]
                    T = np.concatenate(C)
                    d = _pt_tri_dist(VP, T[:, 0], T[:, 1], T[:, 2])
                    log("[terrain-measure] chip %d,%d collision: %s; layer-0 vertices to it: mean %.3f, p95 %.3f, max "
                        "%.3f" % (x, z, ", ".join("%s (area %d, %d triangles)" % (m["name"], m["info"]["area"],
                                                                                 len(m["tris"])) for m in cols),
                                  d.mean(), np.percentile(d, 95), d.max()))
        for layer in (0, 1):
            r = chip_record(disc, layer, x, z)
            if not r["kind"]:
                log("[terrain-measure] chip %d,%d layer %d: empty" % (x, z, layer))
                continue
            st = strip_stats(r["xff"])
            rows.append(collections.OrderedDict(chip=[x, z], layer=layer, name=r["name"], bytes=r["payload"],
                                                triangles=st["triangles"], vertices=st["vertices"],
                                                bounds=st["bounds"], textures=st["textures"]))
            log("[terrain-measure] chip %d,%d layer %d %s: %d bytes, %d triangles, %d vertices, bounds (%.2f, %.2f, "
                "%.2f)..(%.2f, %.2f, %.2f), %d textures" % ((x, z, layer, os.path.basename(r["name"]), r["payload"],
                                                              st["triangles"], st["vertices"]) + tuple(st["bounds"][0])
                                                             + tuple(st["bounds"][1]) + (len(st["textures"]),)))
    return rows


# ------------------------------------------------------------------------------------------------ placed objects
# An area's placed objects are the rows of its stages' StageLayout sheets
# (type 93): `<SQ>_COMMON_LAYOUT`, `<SQ>_SUB..._COMMON_LAYOUT...` and the 16 ground pieces' `STAGE_<SQ>_n`, SQ the
# square name (letter a % 10, digit a / 10). A row names a GameObject (17), whose +0 names the object's def and +0x10
# its GameObjectStatus row (a saved flag: shown, broken). loadStageObjectVisible places it at the area's centre +
# (-x, y, -z) of the row, turned by the row's Euler degrees (YXZ, y negated).

SHEETS = {93: (76, [4, 12, 16, 60]), 17: (20, [0, 16]), 97: (24, [4, 8, 12, 16, 20]), 98: (24, [4, 8, 12, 16]),
          96: (52, [8, 12, 16, 20, 44, 48]), 117: (64, [12, 16]), 119: (80, []),
          101: (116, [4, 8, 12, 16, 24, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96])}
DEF_KINDS = {97: "layout", 98: "alias layout", 96: "script layout", 101: "script animation", 100: "script character",
             111: "lws orient", 94: "path", 150: "camera", 76: "event script", 70: "sound", 6: "ambient light",
             242: "player motion", 153: "camera offset", 203: "area effect", 126: "light", 17: "game object"}


def area_square(a):
    return "%c%d" % (ord("A") + a % 10, a // 10)


def area_of_square(sq):
    sq = sq.upper()
    return (int(sq[1:]) * 10 + ord(sq[0]) - ord("A")) if len(sq) >= 2 and sq[0] in "ABCDEFGHIJ" else None


def stage_index(disc, cache_dir):
    """{StageLayout name: group} over the disc (type 93 entries), kept in cache_dir/stage_index.json."""
    path = os.path.join(cache_dir, "stage_index.json")
    stamp = disc_stamp(disc)
    try:
        with open(path, encoding="utf-8") as f:
            c = json.load(f)
        if c.get("stamp") == stamp:
            return c["index"]
    except (OSError, ValueError, KeyError):
        pass
    step("Indexing the stage layouts", 0, len(disc.groups))
    idx = {}
    for k, gi in enumerate(disc.groups):
        if k % 50 == 0:
            progress(k, len(disc.groups))
        sec, sz = disc.hdr["group_offsets"][gi]
        if not sz:
            continue
        n = struct.unpack("<I", disc.read(sec * 2048, 4))[0]
        toc = disc.read(sec * 2048 + 4, 16 * n)
        if not any(struct.unpack_from("<I", toc, 16 * i)[0] & 0x3FF == 93 for i in range(n)):
            continue
        for e in disc.entries(gi):
            if e["type"] == 93:
                idx.setdefault(e["name"], gi)
        disc._cache.clear()
    os.makedirs(cache_dir, exist_ok=True)
    with open(path + ".tmp", "w", encoding="utf-8") as f:
        json.dump(dict(stamp=stamp, index=idx), f)
    os.replace(path + ".tmp", path)
    return idx


def area_stages(index, a):
    sq = area_square(a)
    import re
    pat = re.compile(r"^(STAGE_%s_\d+.*|%s_?SUB.*|%s_COMMON_LAYOUT|%s_\d+_SUB_COMMON_LAYOUT\d*)$" % ((sq,) * 4))
    return sorted((n, gi) for n, gi in index.items() if pat.match(n))


class Sheets:
    """Decoded defs of the disc by entry hash: records with strings and refs ((type, hash, row) for refs)."""

    def __init__(self, disc):
        self.disc = disc
        self.memo = {}

    def get(self, h, gi=None):
        if h in self.memo:
            return self.memo[h]
        e = None
        if gi is not None:
            e = next((x for x in self.disc.entries(gi) if x["hash"] == h), None)
        if e is None:
            gi, e = self.disc.entry(h)
        out = None
        if e is not None:
            from pack_nico_group import def_content
            out = dict(type=e["type"], name=e["name"], group=gi, recs=None)
            if e["type"] in SHEETS:
                size, refs = SHEETS[e["type"]]
                try:
                    c = def_content(e["xff"], size, refs)
                    out["recs"] = [[("S", v[1].decode(ENC, "replace")) if isinstance(v, tuple) and v[0] == "S" else
                                    ("A", v[1][2] & 0x3FF, v[1][1], v[2]) if isinstance(v, tuple) else v for v in r]
                                   for r in c["recs"]]
                except (ValueError, KeyError, IndexError, struct.error):
                    out["recs"] = None
        self.memo[h] = out
        return out

    def row(self, ref, gi=None):
        """(sheet, row record) of a ("A", type, hash, row) ref."""
        if not isinstance(ref, tuple) or ref[0] != "A":
            return None, None
        s = self.get(ref[2], gi)
        if s is None or not s["recs"] or ref[3] >= len(s["recs"]):
            return s, None
        return s, s["recs"][ref[3]]


def f32(v):
    return struct.unpack("<f", struct.pack("<I", v & 0xFFFFFFFF))[0] if isinstance(v, int) else 0.0


def sval(v):
    return v[1] if isinstance(v, tuple) and v[0] == "S" else ""


def describe_def(sh, kind_type, rec, gi):
    """kind, def part name, model path, collision path, animation of a def row."""
    model = coll = anim = ""
    part = sval(rec[0]) if rec else ""
    if rec is None:
        return part, model, coll, anim
    if kind_type in (97, 98):
        _, d = sh.row(rec[1], gi)
        model = sval(d[0]) if d else ""
        _, c = sh.row(rec[4], gi)
        coll = sval(c[0]) if c else ""
    elif kind_type == 96:
        _, d = sh.row(rec[2], gi)
        model = sval(d[0]) if d else ""
        _, c = sh.row(rec[5], gi)
        coll = sval(c[0]) if c else ""
    elif kind_type == 101:
        a = rec[1]
        anim = sh.get(a[2], gi)["name"] if isinstance(a, tuple) and sh.get(a[2], gi) else ""
        ls, lr = sh.row(rec[10], gi)  # +0x28: the layout def the animation drives
        if lr is not None and ls is not None:
            p2, model, coll, _ = describe_def(sh, ls["type"], lr, gi)
            part = "%s (%s %s)" % (part, ls["name"], p2)
    return part, model, coll, anim


def placed_objects(disc, a, cache_dir, sh=None):
    """Every StageLayout row of area a's stages: dict(stage, row, enabled, object, kind, def, part, model,
    collision, animation, status, pos, rot, scale)."""
    sh = sh or Sheets(disc)
    base = area_centre(a)
    out = []
    for stage, gi in area_stages(stage_index(disc, cache_dir), a):
        lay = next((e for e in disc.entries(gi) if e["type"] == 93 and e["name"] == stage), None)
        if lay is None:
            continue
        s = sh.get(lay["hash"], gi)
        for i, r in enumerate(s["recs"] or []):
            gsheet, grow = sh.row(r[1], gi)
            obj = gsheet["name"] if gsheet else "?"
            kind, dname, part, model, coll, anim, status = "?", "", "", "", "", "", None
            if grow is not None:
                ds, drow = sh.row(grow[0], gi)
                if ds is not None:
                    kind, dname = DEF_KINDS.get(ds["type"], "type %d" % ds["type"]), ds["name"]
                    part, model, coll, anim = describe_def(sh, ds["type"], drow, gi)
                if isinstance(grow[4], tuple):
                    status = grow[4][3]
            px, py, pz = f32(r[6]), f32(r[7]), f32(r[8])
            out.append(dict(stage=stage, row=i, enabled=r[0], object=obj, kind=kind, def_name=dname, part=part,
                            model=model, collision=coll, animation=anim, status=status,
                            pos=[round(base[0] - px, 3), round(py, 3), round(base[1] - pz, 3)],
                            rot=[round(f32(r[9]), 3), round(f32(r[10]), 3), round(f32(r[11]), 3)],
                            scale=[round(f32(r[12]), 3), round(f32(r[13]), 3), round(f32(r[14]), 3)],
                            breakable=bool(anim and "DESTRUCT" in anim.upper())))
        disc._cache.clear()
    return out


def placed_line(o):
    return "%-24s %2d %-28s %-16s %-40s x %.2f y %.2f z %.2f rot %.1f %.1f %.1f%s%s%s" % (
        o["stage"], o["row"], o["object"], o["kind"], (o["def_name"] + " " + o["part"]).strip()[:40], o["pos"][0],
        o["pos"][1], o["pos"][2], o["rot"][0], o["rot"][1], o["rot"][2],
        " model " + o["model"] if o["model"] else "", " collision " + o["collision"] if o["collision"] else "",
        (" status %d" % o["status"]) if o["status"] is not None else "") + (" BREAKABLE" if o["breakable"] else "") + \
        ("" if o["enabled"] else " (script-placed)")


def inside_checkout(path):
    p = os.path.abspath(path)
    while True:
        if os.path.exists(os.path.join(p, ".git")):
            return p
        up = os.path.dirname(p)
        if up == p:
            return None
        p = up


def check_out_dir(out):
    parts = [s.lower() for s in os.path.normpath(os.path.abspath(out)).replace("\\", "/").split("/")]
    if "mods" in parts or "mods_examples" in parts:
        raise SystemExit("--out %s: the game's files never go in a mod folder" % out)
    co = inside_checkout(out)
    if co:
        raise SystemExit("--out %s is inside the checkout %s; pick a folder outside it" % (out, co))


def read(disc, kind, name, out, motions=False, with_textures=True, log=print):
    check_out_dir(out)
    cat = catalog_cached(disc, out)
    it = dict(find(cat, kind, name), kind=kind)
    d = os.path.join(out, it["id"])
    stamp = disc_stamp(disc) + [kind, bool(motions), bool(with_textures)]
    try:  # read before from this NICO.DAT with these options: the files are there
        with open(os.path.join(d, "asset.json"), encoding="utf-8") as f:
            asset = json.load(f)
        if asset.get("stamp") == stamp and all(os.path.exists(os.path.join(d, t))
                                               for t in (asset.get("textures") or {}).values()):
            step("Read before (cached)")
            log("cached: %s, read before from the same NICO.DAT" % it["name"])
            log("bones %d, motions %d, textures %d -> %s" % (len(asset["bones"]), len(asset["motions"]),
                                                            len(asset["textures"]), os.path.join(d, "asset.json")))
            return asset
    except (OSError, ValueError):
        pass
    step("Decoding %s's model, skeleton and collision" % it["name"])
    if kind == "terrain":
        asset = read_terrain(disc, cat, it, log)
    elif kind in ("colossus", "character"):
        asset = read_skinned(disc, it, motions)
    else:
        asset = read_static(disc, it)
    os.makedirs(d, exist_ok=True)
    asset["source"] = os.path.basename(disc.nico)
    asset["stamp"] = stamp
    names = [m["texture"] for me in asset["meshes"] for m in me["materials"] if me["role"] == "visible"]
    if with_textures:
        step("Textures", 0, len(set(n for n in names if n)))
    if not with_textures:
        asset["textures"] = {}
    elif kind == "terrain":
        asset["textures"] = chip_textures(disc, names, d, log)
    else:
        asset["textures"] = textures(disc, it["group"], names, d, log)
    step("Writing asset.json")
    tmp = os.path.join(d, "asset.json.tmp")
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        json.dump(asset, f, separators=(",", ":"))
    os.replace(tmp, os.path.join(d, "asset.json"))
    for m in asset["meshes"]:
        log("%s %s: %d triangles, %d vertices, %d materials%s" % (
            m["role"], m["name"], len(m["tris"]), len(m["verts"]), len(m["materials"]),
            "" if m["role"] == "visible" else " (%s)" % ", ".join("%s=%s" % kv for kv in m["info"].items())))
    log("bones %d, motions %d, textures %d -> %s" % (len(asset["bones"]), len(asset["motions"]),
                                                    len(asset["textures"]), os.path.join(d, "asset.json")))
    return asset


# ------------------------------------------------------------------------------------------------ measure


def _pt_tri_dist(P, A, B, Cc):
    """Distance of each point in P (n, 3) to the nearest of triangles (A, B, C) (m, 3), chunked; numpy."""
    import numpy as np
    best = np.full(len(P), np.inf)
    AB, AC = B - A, Cc - A
    step = max(1, 2000000 // max(1, len(A)))
    for o in range(0, len(P), step):
        p = P[o:o + step, None, :]
        ap = p - A
        d1, d2 = (AB * ap).sum(-1), (AC * ap).sum(-1)
        bp = p - B
        d3, d4 = (AB * bp).sum(-1), (AC * bp).sum(-1)
        cp = p - Cc
        d5, d6 = (AB * cp).sum(-1), (AC * cp).sum(-1)
        va = d3 * d6 - d5 * d4
        vb = d5 * d2 - d1 * d6
        vc = d1 * d4 - d3 * d2
        den = va + vb + vc
        den = np.where(np.abs(den) < 1e-20, 1e-20, den)
        v = np.clip(vb / den, 0, 1)
        w = np.clip(vc / den, 0, 1)
        # Inside the face: the barycentric point; else the nearest point on the three edges.
        inside = (va >= 0) & (vb >= 0) & (vc >= 0)
        q = A + v[..., None] * AB + w[..., None] * AC
        dist = np.linalg.norm(p - q, axis=-1)

        def seg(a, b):
            ab = b - a
            t = np.clip(((p - a) * ab).sum(-1) / np.maximum((ab * ab).sum(-1), 1e-20), 0, 1)
            return np.linalg.norm(p - (a + t[..., None] * ab), axis=-1)
        edge = np.minimum(np.minimum(seg(A, B), seg(B, Cc)), seg(Cc, A))
        dist = np.where(inside, dist, edge)
        best[o:o + step] = np.minimum(best[o:o + step], dist.min(1))
    return best


def measure(disc, names, log=print):
    """Per colossus: the body collision's triangles and vertices against the visible model's, and the distances
    each way at rest (collision corners to the model's surface, model vertices to the collision's surface)."""
    import numpy as np
    cat = catalog(disc)
    rows = []
    for nm in names:
        it = dict(find(cat, "colossus", nm), kind="colossus")
        a = read_skinned(disc, it)
        vis = a["meshes"][0]
        body = [m for m in a["meshes"] if m["role"] == "collision" and m["name"] == it["model"] + "_coli"]
        if not body:
            log("%s: no body collision" % nm)
            continue
        col = body[0]
        VP, CP = np.array(vis["verts"]), np.array(col["verts"])
        VT, CT = np.array(vis["tris"]), np.array(col["tris"])
        c2v = _pt_tri_dist(CP, VP[VT[:, 0]], VP[VT[:, 1]], VP[VT[:, 2]])
        v2c = _pt_tri_dist(VP, CP[CT[:, 0]], CP[CT[:, 1]], CP[CT[:, 2]])
        size = float(np.ptp(VP, axis=0).max())
        # Corners that are a visible vertex's position (to 1e-3 of the body's size).
        vk = {tuple(np.round(p / (size * 1e-3)).astype(int)) for p in VP}
        same = sum(1 for p in CP if tuple(np.round(p / (size * 1e-3)).astype(int)) in vk)
        row = collections.OrderedDict(
            name=it["name"], model=it["model"], visible_triangles=len(VT), visible_vertices=len(VP),
            collision_file=col["file"], collision_triangles=len(CT), collision_vertices=len(CP),
            ratio=round(len(CT) / max(1, len(VT)), 3), size=round(size, 2),
            corners_on_a_visible_vertex=same, collision_to_model_max=round(float(c2v.max()), 4),
            collision_to_model_mean=round(float(c2v.mean()), 4), model_to_collision_max=round(float(v2c.max()), 4),
            model_to_collision_p95=round(float(np.percentile(v2c, 95)), 4),
            model_to_collision_mean=round(float(v2c.mean()), 4))
        rows.append(row)
        log(json.dumps(row))
    return rows


# ------------------------------------------------------------------------------------------------ main


def self_test(nico):
    if not os.path.exists(nico):
        print("UNMEASURED: no NICO.DAT at %s" % nico)
        return 3
    disc = Disc(nico)
    cat = catalog(disc)
    fails = 0
    for kind, n in (("colossus", 17), ("character", 20), ("prop", 500), ("area", 50), ("terrain", 2262)):
        ok = len(cat[kind]) >= n
        print("%s: %d listed%s" % (kind, len(cat[kind]), "" if ok else " (FAIL: fewer than %d)" % n))
        fails += not ok
    # A chip as a headless run's terrain.watch logged it.
    st = strip_stats(chip_record(disc, 0, 30, 27)["xff"])
    ok = (st["triangles"], st["vertices"]) == (1019, 2564)
    print("%s: chip 30,27 layer 0 %d triangles, %d vertices (1019, 2564 as the game streamed it)" % (
        "ok" if ok else "FAIL", st["triangles"], st["vertices"]))
    fails += not ok
    a = read_skinned(disc, dict(find(cat, "colossus", "Dormin"), kind="colossus"))
    vis, col = a["meshes"][0], a["meshes"][1]
    n_attr = len(decode_clb(disc.files(136)["col/dormin_A_coli.clb"])["attrs"])
    ok = len(a["bones"]) == 79 and len(col["tris"]) == 403 + 1493 and len(col["materials"]) == n_attr and vis["tris"]
    print("%s: Dormin %d bones, %d visible triangles, collision %d triangles (403 + 1493)" % (
        "ok" if ok else "FAIL", len(a["bones"]), len(vis["tris"]), len(col["tris"])))
    fails += not ok
    # The collision's rest corners lie on the visible model's skinned surface region: bounds within 10%.
    import numpy as np
    vb, cb = np.ptp(np.array(vis["verts"]), 0), np.ptp(np.array(col["verts"]), 0)
    ok = bool(np.all(np.abs(vb - cb) < 0.1 * vb.max()))
    print("%s: Dormin collision extents %s against the model's %s" % ("ok" if ok else "FAIL", np.round(cb, 2),
                                                                       np.round(vb, 2)))
    fails += not ok
    # Phaedra's fight motions sit outside her group (KIRIN_COMMON, group 148); her ladder's two are its own skeleton.
    ph = find(cat, "colossus", "Phaedra")
    nodes, _ = read_skb(disc.files(ph["group"])["skel/kirin_A.skb"])
    mo = [n for n, _ in model_motions(disc, ph["group"], "kirin_A", len(nodes), log=lambda *a: None)]
    ok = len(mo) == 75 and "atack_leg_r_a" in mo and "death_loop" in mo and not any("hashigo" in n for n in mo)
    print("%s: Phaedra %d motions (75: the motion-def's records across groups 147-149 and 2236, no ladder)" % (
        "ok" if ok else "FAIL", len(mo)))
    fails += not ok
    for word, want in ((0x9 | 11 << 10, ("skin", True)), (0x403, ("armor", False)), (0x3009, ("fur", True))):
        k = skin_kind(word)
        ok = (k["surface"], k["climb"]) == want
        print("%s: attribute 0x%x -> %s climb %s" % ("ok" if ok else "FAIL", word, k["surface"], k["climb"]))
        fails += not ok
    try:
        check_out_dir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "x"))
        print("FAIL: an --out inside the checkout was accepted")
        fails += 1
    except SystemExit:
        print("ok: an --out inside the checkout is refused")
    print("self-test %s" % ("FAIL" if fails else "ok"))
    return 2 if fails else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("cmd", nargs="?", choices=("list", "read", "measure"))
    ap.add_argument("--nico", default=None)
    ap.add_argument("--kind", choices=("colossus", "character", "prop", "area", "terrain", "placed"))
    ap.add_argument("--area", action="append", help="list --kind placed: an area, 0..99 or its square (F4)")
    ap.add_argument("--near", help="list --kind placed: X,Z[,R] in the game's frame (R default 150)")
    ap.add_argument("--name", action="append")
    ap.add_argument("--search", default="")
    ap.add_argument("--out", default=DEFAULT_OUT)
    ap.add_argument("--motions", action="store_true")
    ap.add_argument("--no-textures", action="store_true")
    ap.add_argument("--json", help="list/measure: also write the result as JSON to this file")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    nico = a.nico or default_nico()
    try:
        if a.self_test:
            return self_test(nico)
        if not os.path.exists(nico):
            print("UNMEASURED: no NICO.DAT at %s (--nico, or AOM_DISC_DIR)" % nico)
            return 3
        disc = Disc(nico)
        if a.cmd == "list" and a.kind == "placed":
            check_out_dir(a.out)
            near = [float(v) for v in a.near.split(",")] if a.near else None
            areas = set()
            for v in a.area or []:
                areas.add(int(v) if v.isdigit() else area_of_square(v))
            if near:
                r = near[2] if len(near) > 2 else 150.0
                for x in (near[0] - r, near[0] + r):
                    for z in (near[1] - r, near[1] + r):
                        areas.add(min(9, max(0, int((3000 - x) // 600))) + 10 * min(9, max(0, int((z + 3000) // 600))))
            if not areas:
                raise SystemExit("list --kind placed needs --area or --near")
            sh = Sheets(disc)
            rows = []
            for ar in sorted(x for x in areas if x is not None and 0 <= x < 100):
                rows += [dict(o, area=ar) for o in placed_objects(disc, ar, a.out, sh)]
            if near:
                r = near[2] if len(near) > 2 else 150.0
                rows = [o for o in rows if math.hypot(o["pos"][0] - near[0], o["pos"][2] - near[1]) <= r]
            for o in rows:
                print(placed_line(o))
            if a.json:
                with open(a.json, "w", encoding="utf-8") as f:
                    json.dump(rows, f, indent=1)
            return 0
        if a.cmd == "list":
            check_out_dir(a.out)
            cat = catalog_cached(disc, a.out)
            res = {k: [it for it in v if a.search.lower() in (it["id"] + " " + it["name"]).lower()]
                   for k, v in cat.items() if not a.kind or k == a.kind}
            for k, v in res.items():
                for it in v:
                    print("%s\t%s\t%s\t%s" % (k, it["id"], it["name"], item_info(k, it) if k == "terrain" else
                                              "group %d" % it["group"]))
            if a.json:
                with open(a.json, "w", encoding="utf-8") as f:
                    json.dump({k: [dict(id=it["id"], name=it["name"], group=it["group"], info=item_info(k, it))
                                   for it in v] for k, v in res.items()}, f)
            return 0
        if a.cmd == "read":
            if not a.kind or not a.name:
                raise SystemExit("read needs --kind and --name")
            read(disc, a.kind, a.name[0], a.out, a.motions, not a.no_textures)
            step("Done")
            return 0
        if a.cmd == "measure":
            if a.kind == "terrain":
                check_out_dir(a.out)
                rows = measure_terrain(disc, a.name or ["chip_30_30"], catalog_cached(disc, a.out))
            else:
                rows = measure(disc, a.name or ["Dormin", "Valus", "Phaedra"])
            if a.json:
                with open(a.json, "w", encoding="utf-8") as f:
                    json.dump(rows, f, indent=1)
            return 0
        ap.print_help()
        return 2
    except SystemExit as e:
        print("error: %s" % e)
        return 2


if __name__ == "__main__":
    sys.exit(main())

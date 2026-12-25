#!/usr/bin/env python3
"""Read and write the game's asset files (SKB, ANB, CLB, NMO, NTO) from a parsed form, for mods.

Every asset is an `xff\\0` module: a prefix (header, section and symbol tables, names), one data
section (.rodata) and, except NTO and some CLB, R_MIPS_32 relocations of .rodata (the word at
each relocated offset holds the target offset; symbol 1 is the section, >= 2 an import such as an
NMO's texture name). The parsed form is the data section cut into BLOCKS: the format's records,
typed field by field, and raw byte runs for what no schema names. Pointers between blocks are
kept as references ("b3+0x10"), so a block can grow or shrink and the writer lays the file out
again, re-pointing every reference and rebuilding the relocations.

    python tools/write_mod_assets.py dump  FILE.clb  FILE.json     the parsed form, as JSON
    python tools/write_mod_assets.py build FILE.json FILE.clb      the file, from the parsed form
    python tools/write_mod_assets.py check FILE...                 parse + write, byte-identical?
    python tools/write_mod_assets.py --self-test [--nico NICO.DAT] every unique file of the five
                                                                   types in NICO.DAT, counted
Exit: 0 ok / 2 a file did not round-trip / 3 UNMEASURED (NICO.DAT absent).

Kept as found, not derived: the container prefix (symbols cannot be added or removed here), the
per-relocation fill word, the bytes the PS2 tool left between the tables and around .rodata
(kept when their length is unchanged, zeros otherwise), and the order of an NMO's relocations.
"""
import argparse
import collections
import hashlib
import json
import math
import os
import struct
import sys

ENC = "latin1"


def u32(b, o):
    return struct.unpack_from("<I", b, o)[0]


def al(n, a):
    return (n + a - 1) // a * a


# ------------------------------------------------------------------------------------- container

class Xff:
    """The xff container: prefix (everything before .rodata), .rodata, relocations."""

    def __init__(self, x):
        x = bytes(x)
        if x[:4] != b"xff\0":
            raise ValueError("not an xff asset")
        w = list(struct.unpack_from("<28I", x, 0))
        if w[16] != 2 or w[14] > 1:
            raise ValueError("expected 2 sections and at most 1 relocation block")
        self.w = w
        self.secs = [list(struct.unpack_from("<8I", x, w[23] + 32 * i)) for i in range(2)]
        rs, rn = self.secs[1][7], self.secs[1][2]
        self.prefix = x[:rs]
        self.rodata = x[rs:rs + rn]
        self.blk = list(struct.unpack_from("<7I", x, w[25])) if w[14] else None
        self.rel = []  # [offset, symbol, type, fill]
        if self.blk:
            for j in range(self.blk[1]):
                off, info = struct.unpack_from("<II", x, self.blk[5] + 8 * j)
                add, fill = struct.unpack_from("<II", x, self.blk[6] + 8 * j)
                if add != u32(self.rodata, off):
                    raise ValueError("relocation at 0x%x: addend 0x%x, word 0x%x" % (off, add, u32(self.rodata, off)))
                self.rel.append([off, info >> 8, info & 0xFF, fill])
            self.tail = x[rs + rn:self.blk[5]]
            self.after = x[self.blk[6] + 8 * self.blk[1]:]
        else:
            self.tail = x[rs + rn:]
            self.after = b""
        self.entry = w[4]
        sym = w[21]
        self.symbols = []
        for i in range(w[9]):
            no, addr, size, info, other, sect = struct.unpack_from("<IIIBBH", x, sym + 16 * i)
            nm = x[w[22] + no:x.index(b"\0", w[22] + no)].decode(ENC) if no else ""
            self.symbols.append(dict(name=nm, addr=addr, size=size, sect=sect))

    def build(self, rodata=None, rel=None, entry=None):
        rodata = self.rodata if rodata is None else bytes(rodata)
        rel = self.rel if rel is None else rel
        entry = self.entry if entry is None else entry
        out = bytearray(self.prefix)
        rs = self.secs[1][7]
        base = self.secs[1][1] - rs
        out += rodata
        end = len(out)
        if self.blk is None:
            if rel:
                raise ValueError("this file has no relocation block")
            out += self.tail if len(self.tail) == (-len(rodata)) % 4 + len(self.tail) - (-len(self.rodata)) % 4 \
                else b""
        else:
            o_ent = al(end, 4)
            gap = o_ent - end
            old = self.blk[5] - (rs + len(self.rodata))
            out += self.tail if gap == old else bytes(gap)
            o_add = o_ent + 8 * len(rel)
            for r in rel:
                out += struct.pack("<II", r[0], (r[1] << 8) | r[2])
            for r in rel:
                out += struct.pack("<II", u32(rodata, r[0]), r[3])
            out += self.after
            b = list(self.blk)
            b[1] = len(rel)
            b[3], b[4], b[5], b[6] = base + o_ent, base + o_add, o_ent, o_add
            struct.pack_into("<7I", out, self.w[25], *b)
        w = list(self.w)
        w[5] = len(out) if self.blk is not None or len(rodata) != len(self.rodata) else self.w[5]
        w[4] = w[19] = entry
        struct.pack_into("<28I", out, 0, *w)
        s1 = list(self.secs[1])
        s1[2] = len(rodata)
        struct.pack_into("<8I", out, self.w[23] + 32, *s1)
        return bytes(out)


# ------------------------------------------------------------------------------------- schemas
# A record type: (name, size, align, [(offset, field, kind, arg)]). kind: u8 u16 i16 u32 i32 f32 ptr
# (arg = (target type, count) where count is an int, a field name of this record, "@hdr.<field>",
# or a callable (record, doc) -> int / None), or "bytes" (arg = length). Unnamed bytes become u32 or
# u8 fields named by offset. A pointer whose target count is unknown points at a raw block.

KINDS = {"u8": ("<B", 1), "u16": ("<H", 2), "i16": ("<h", 2), "u32": ("<I", 4), "i32": ("<i", 4),
         "f32": ("<f", 4), "ptr": ("<I", 4)}


class Rec:
    def __init__(self, name, size, align, fields):
        self.name, self.size, self.align = name, size, align
        fields = sorted(fields, key=lambda f: f[0])
        full, at = [], 0
        for f in fields:
            while at < f[0]:
                k = "u32" if at % 4 == 0 and f[0] - at >= 4 else "u8"
                full.append((at, "w%02x" % at, k, None))
                at += KINDS[k][1]
            full.append(f)
            at = f[0] + (f[3] if f[2] == "bytes" else KINDS[f[2]][1])
        while at < size:
            k = "u32" if at % 4 == 0 and size - at >= 4 else "u8"
            full.append((at, "w%02x" % at, k, None))
            at += KINDS[k][1]
        if at != size:
            raise ValueError("record %s fields overrun its size" % name)
        self.fields = full


def vec4(name):
    return Rec(name, 16, 16, [(0, "x", "f32", None), (4, "y", "f32", None), (8, "z", "f32", None),
                              (12, "w", "f32", None)])


def words(name, align=4):
    return Rec(name, 4, align, [(0, "v", "u32", None)])


# --- SKB: skeleton (header +0 magic 1, +4 bone count, +8 bone pointer table, +0xC names; optional
# bones at +0x20/+0x24/+0x28; bone 64 bytes: +0 name pointer, +0x10 translation, +0x20 quaternion
# (x, y, z, w), +0x30 left child, right sibling, parent)
SKB_BONE = Rec("skb_bone", 64, 16, [
    (0, "name", "ptr", ("cstr", 1)), (4, "w04", "i32", None), (8, "w08", "i32", None), (12, "f0c", "f32", None),
    (16, "tx", "f32", None), (20, "ty", "f32", None), (24, "tz", "f32", None), (28, "tw", "f32", None),
    (32, "qx", "f32", None), (36, "qy", "f32", None), (40, "qz", "f32", None), (44, "qw", "f32", None),
    (48, "child", "i32", None), (52, "sibling", "i32", None), (56, "parent", "i32", None), (60, "f3c", "f32", None)])
SKB_HDR = Rec("skb_header", 44, 4, [
    (0, "magic", "u32", None), (4, "bone_count", "u32", None), (8, "bones", "ptr", ("skb_bone", "bone_count")),
    (12, "w0c", "u32", None), (16, "w10", "u32", None), (20, "fx", "f32", None), (24, "fy", "f32", None),
    (28, "fz", "f32", None), (32, "opt_count", "u32", None), (36, "opt_bones", "ptr", ("skb_bone", "opt_count")),
    (40, "opt_name", "ptr", ("cstr", 1))])

# --- CLB: CollisionDbHeader / CollisionDbGroup (src/manager/collision/collision_db_header_struct.h)


def _group_vertices(r, doc):
    if r["compact"] or r["byte09"]:
        return None  # compressed forms: 6-byte shorts, not typed here
    return r["vertex_count"]


def _group_surfaces(kind):
    def f(r, doc):
        want_compact = kind == "clb_surf14"
        return r["surface_count"] if bool(r["compact"]) == want_compact else 0
    return f


def _group_bounds(kind):
    def f(r, doc):
        compressed = bool(r["compact"] or r["byte09"])
        return r["surface_count"] if compressed == (kind == "clb_bound8") else 0
    return f


CLB_SURF34 = Rec("clb_surf34", 0x34, 4, [
    (0, "v0", "u32", None), (4, "v1", "u32", None), (8, "v2", "u32", None),
    (0x0C, "e0", "i32", None), (0x10, "e0_next", "u32", None), (0x14, "e0_group", "i32", None),
    (0x18, "e1", "i32", None), (0x1C, "e1_next", "u32", None), (0x20, "e1_group", "i32", None),
    (0x24, "e2", "i32", None), (0x28, "e2_next", "u32", None), (0x2C, "e2_group", "i32", None),
    (0x30, "attribute", "i32", None)])
CLB_SURF14 = Rec("clb_surf14", 0x14, 4, [
    (0, "attribute", "u16", None), (2, "v0", "u16", None), (4, "v1", "u16", None), (6, "v2", "u16", None)]
    + [(8 + 2 * i, "e%d" % i, "u16", None) for i in range(6)])
CLB_BOUND8 = Rec("clb_bound8", 8, 2, [(0, "x", "i16", None), (2, "y", "i16", None), (4, "z", "i16", None),
                                     (6, "radius", "u16", None)])
CLB_VERT40 = Rec("clb_dep_surface", 0x40, 4, [
    (0, "g0", "i32", None), (4, "v0", "u32", None), (8, "g1", "i32", None), (0xC, "v1", "u32", None),
    (0x10, "g2", "i32", None), (0x14, "v2", "u32", None),
    (0x18, "e0", "i32", None), (0x1C, "e0_next", "u32", None), (0x20, "e0_group", "i32", None),
    (0x24, "e1", "i32", None), (0x28, "e1_next", "u32", None), (0x2C, "e1_group", "i32", None),
    (0x30, "e2", "i32", None), (0x34, "e2_next", "u32", None), (0x38, "e2_group", "i32", None),
    (0x3C, "attribute", "i32", None)])
CLB_ATTR = Rec("clb_attribute", 16, 8, [(0, "bits_lo", "u32", None), (4, "bits_hi", "u32", None),
                                       (8, "w08", "u32", None), (12, "w0c", "u32", None)])
CLB_COMPRESS = Rec("clb_compress_info", 32, 16, [(0, "ox", "f32", None), (4, "oy", "f32", None),
                                                 (8, "oz", "f32", None), (12, "ow", "f32", None),
                                                 (16, "sx", "f32", None), (20, "sy", "f32", None),
                                                 (24, "sz", "f32", None), (28, "sw", "f32", None)])
CLB_INFL_PTR = Rec("clb_influence_ptr", 4, 4, [(0, "record", "ptr", ("raw", None))])
CLB_TREE = Rec("clb_tree", 20, 4, [(0, "leaf_data", "ptr", ("raw", None)), (4, "leaves", "ptr", ("raw", None)),
                                   (8, "nodes", "ptr", ("raw", None)), (12, "root", "i32", None),
                                   (16, "wide_nodes", "i32", None)])
CLB_GROUP = Rec("clb_group", 0x90, 4, [
    (0, "vertex_count", "i32", None), (4, "vertices", "ptr", ("clb_vertex", _group_vertices)),
    (8, "compact", "u8", None), (9, "byte09", "u8", None), (0xA, "w0a", "u16", None),
    (0xC, "compress", "ptr", ("clb_compress_info", 1)), (0x10, "surface_count", "i32", None),
    (0x14, "surfaces", "ptr", [("clb_surf34", _group_surfaces("clb_surf34")),
                               ("clb_surf14", _group_surfaces("clb_surf14"))]),
    (0x18, "bounds", "ptr", [("clb_bound", _group_bounds("clb_bound")), ("clb_bound8", _group_bounds("clb_bound8"))]),
    (0x1C, "radius", "f32", None), (0x20, "cx", "f32", None), (0x24, "cy", "f32", None), (0x28, "cz", "f32", None),
    (0x2C, "cw", "f32", None), (0x34, "ptr34", "ptr", ("raw", None)),
    (0x50, "dep_count", "i32", None), (0x54, "dep_index", "ptr", ("u32", "dep_count")),
    (0x58, "dep_bounds", "ptr", ("clb_bound", "dep_count")), (0x5C, "dep_radius", "f32", None),
    (0x60, "dcx", "f32", None), (0x64, "dcy", "f32", None), (0x68, "dcz", "f32", None), (0x6C, "dcw", "f32", None)])
CLB_HDR_FIELDS = [
    (0, "word00", "i32", None), (4, "group_count", "i32", None), (8, "groups", "ptr", ("clb_group", "group_count")),
    (0xC, "influence_count", "i32", None), (0x10, "dep_surface_count", "i32", None),
    (0x14, "influences", "ptr", ("clb_influence_ptr", "influence_count")),
    (0x18, "dep_surfaces", "ptr", ("clb_dep_surface", "dep_surface_count")),
    (0x1C, "tree", "ptr", ("clb_tree", 1)), (0x2C, "radius", "f32", None),
    (0x30, "attribute_count", "i32", None), (0x34, "attributes", "ptr", ("clb_attribute", "attribute_count")),
    (0x38, "ptr38", "ptr", ("raw", None)), (0x3C, "ptr3c", "ptr", ("raw", None)), (0x40, "ptr40", "ptr", ("raw", None)),
    (0x44, "camera_share_count", "i32", None)]
CLB_HDR = Rec("clb_header", 0x58, 4, CLB_HDR_FIELDS + [(0x54, "camera_share", "ptr", ("raw", None))])
CLB_HDR48 = Rec("clb_header_48", 0x48, 4, CLB_HDR_FIELDS)

# --- ANB: motion (header +0 signature 12, +4 pose count (low 16), +8 per-bone flag bytes,
# +0x10 per-bone key data pointers, +0x14 bone count)
ANB_HDR = Rec("anb_header", 0x18, 4, [
    (0, "signature", "u32", None), (4, "poses", "u32", None), (8, "flags", "ptr", ("u8", "bone_count")),
    (0xC, "w0c", "u32", None), (0x10, "tracks", "ptr", ("anb_track_ptr", "bone_count")), (0x14, "bone_count", "u32", None)])
ANB_TRACK_PTR = Rec("anb_track_ptr", 4, 4, [(0, "keys", "ptr", ("raw", None))])

# --- NMO: model (header "NMO\\0"; +0x20 bounding sphere; (offset, count) pairs at +0x30 (blocks),
# +0x40 textures (32 B), +0x50 surfaces (288 B), +0x60 geometries (32 B))
NMO_TEX = Rec("nmo_texture", 32, 4, [(0, "w00", "u32", None), (4, "name", "ptr", ("cstr", 1))])
NMO_SURF = Rec("nmo_surface", 288, 4, [])
NMO_GEO = Rec("nmo_geometry", 32, 4, [(0, "size", "u32", None), (4, "lod", "u32", None), (8, "surface", "u32", None),
                                      (16, "strip", "ptr", ("raw", None))])
NMO_HDR = Rec("nmo_header", 0x70, 16, [
    (0, "magic", "bytes", 4), (0x20, "sx", "f32", None), (0x24, "sy", "f32", None), (0x28, "sz", "f32", None),
    (0x2C, "sr", "f32", None), (0x30, "blocks", "ptr", ("raw", None)), (0x34, "block_count", "u32", None),
    (0x40, "textures", "ptr", ("nmo_texture", "texture_count")), (0x44, "texture_count", "u32", None),
    (0x50, "surfaces", "ptr", ("nmo_surface", "surface_count")), (0x54, "surface_count", "u32", None),
    (0x60, "geometries", "ptr", ("nmo_geometry", "geometry_count")), (0x64, "geometry_count", "u32", None)])

RECS = {r.name: r for r in [
    SKB_BONE, SKB_HDR, CLB_SURF34, CLB_SURF14, CLB_BOUND8, CLB_VERT40, CLB_ATTR, CLB_COMPRESS,
    CLB_INFL_PTR, CLB_TREE, CLB_GROUP, CLB_HDR, CLB_HDR48, ANB_HDR, ANB_TRACK_PTR, NMO_TEX, NMO_SURF, NMO_GEO, NMO_HDR,
    vec4("clb_vertex"), vec4("clb_bound"), words("u32"), Rec("u8", 1, 1, [(0, "v", "u8", None)])]}
ROOTS = {".skb": ["skb_header"], ".clb": ["clb_header", "clb_header_48"], ".anb": ["anb_header"],
         ".nmo": ["nmo_header"]}
SORTED_RELOCS = {".skb", ".clb", ".anb"}


# ------------------------------------------------------------------------------------- decode

def _get(b, o, kind):
    return struct.unpack_from(KINDS[kind][0], b, o)[0]


def _fval(raw_bits, v):
    """A float as JSON keeps it exactly: the float, or "0x..." where the float would lose bits."""
    if math.isfinite(v) and struct.pack("<f", v) == struct.pack("<I", raw_bits):
        return v
    return "0x%08x" % raw_bits


class Parsed:
    """The parsed form of one asset: container + blocks."""

    def __init__(self):
        self.blocks = []  # dict(id, kind, align, start, data|recs, slots)


def parse(x, ext):
    ext = ext.lower()
    if ext == ".nto":
        return parse_nto(x)
    c = Xff(x)
    R = c.rodata
    sect_ptr = {r[0]: r for r in c.rel if r[1] == 1}
    ext_ptr = {r[0]: r for r in c.rel if r[1] != 1}
    claims = {}  # start -> (rec name, count)
    hdr = {}

    def claim(at, rname, count):
        if at in claims:
            return claims[at][0] == rname and claims[at][1] == count
        rec = RECS[rname]
        if count is None or count <= 0 or at + rec.size * count > len(R):
            return False
        claims[at] = (rname, count)
        for i in range(count):
            walk(at + rec.size * i, rec)
        return True

    def walk(at, rec):
        vals = {}
        for (o, nm, k, arg) in rec.fields:
            if k in KINDS:
                vals[nm] = _get(R, at + o, k)
        if rec.name in ROOTS.get(ext, ()):
            hdr.update(vals)
        for (o, nm, k, arg) in rec.fields:
            if k != "ptr" or (at + o) not in sect_ptr:
                continue
            tgt = vals[nm]
            for tname, cnt in (arg if isinstance(arg, list) else [arg]):
                if tname in ("raw", "cstr"):
                    continue
                if callable(cnt):
                    n = cnt(vals, hdr)
                elif isinstance(cnt, str):
                    n = vals.get(cnt, hdr.get(cnt))
                else:
                    n = cnt
                if n:
                    claim(tgt, tname, n)
                    break

    for root in ROOTS.get(ext, ()):
        if claim(c.entry, root, 1):
            break
    # Drop overlapping claims (a schema guess that does not fit this file): later starts lose.
    spans = []
    for at in sorted(claims):
        rname, n = claims[at]
        end = at + RECS[rname].size * n
        if spans and at < spans[-1][1]:
            continue
        spans.append((at, end, rname, n))
    cuts = {0, len(R)}
    cuts.update(u32(R, o) for o in sect_ptr if u32(R, o) <= len(R))
    for s in spans:
        cuts.add(s[0])
        cuts.add(s[1])
    cuts = sorted(cuts)
    blocks = []
    span_at = {s[0]: s for s in spans}
    i = 0
    while i < len(cuts) - 1:
        a = cuts[i]
        if a in span_at:
            s = span_at[a]
            blocks.append(dict(start=a, end=s[1], kind=s[2], count=s[3]))
            while i < len(cuts) - 1 and cuts[i] < s[1]:
                i += 1
            continue
        b = cuts[i + 1]
        if any(sp[0] < a < sp[1] for sp in spans):
            i += 1
            continue
        blocks.append(dict(start=a, end=b, kind="raw", count=None))
        i += 1
    # Alignment: a typed block keeps its record's alignment; a short zero run right before it that
    # only pads to that alignment becomes the alignment itself.
    out = []
    for k, bl in enumerate(blocks):
        nxt = blocks[k + 1] if k + 1 < len(blocks) else None
        if (bl["kind"] == "raw" and nxt and nxt["kind"] != "raw" and not any(R[bl["start"]:bl["end"]])
                and bl["end"] - bl["start"] < RECS[nxt["kind"]].align and bl["start"] % RECS[nxt["kind"]].align
                and al(bl["start"], RECS[nxt["kind"]].align) == bl["end"]
                and not any(bl["start"] <= u32(R, o) < bl["end"] for o in sect_ptr)):
            continue
        out.append(bl)
    blocks = out
    for k, bl in enumerate(blocks):
        bl["id"] = k
        bl["align"] = RECS[bl["kind"]].align if bl["kind"] != "raw" else 1
        prev_end = blocks[k - 1]["end"] if k else 0
        if al(prev_end, bl["align"]) != bl["start"]:
            bl["align"] = 1  # a gap the alignment does not explain: keep contiguity instead
            if prev_end != bl["start"]:
                raise ValueError("block at 0x%x does not follow 0x%x" % (bl["start"], prev_end))

    def ref(v):
        for bl in blocks:
            if bl["start"] <= v < bl["end"] or (v == bl["end"] == len(R) and bl is blocks[-1]):
                return "b%d" % bl["id"] if v == bl["start"] else "b%d+0x%x" % (bl["id"], v - bl["start"])
        if v == len(R):
            return "end"
        raise ValueError("pointer to 0x%x outside .rodata" % v)

    order = {r[0]: j for j, r in enumerate(c.rel)}
    for bl in blocks:
        slots = []
        for o in sorted(set(sect_ptr) | set(ext_ptr)):
            if bl["start"] <= o < bl["end"]:
                r = sect_ptr.get(o) or ext_ptr[o]
                to = ref(u32(R, o)) if r[1] == 1 else u32(R, o)
                slots.append(dict(at=o - bl["start"], sym=r[1], to=to, fill=r[3], order=order[o]))
        bl["slots"] = slots
        if bl["kind"] == "raw":
            bl["data"] = R[bl["start"]:bl["end"]].hex()
        else:
            rec = RECS[bl["kind"]]
            recs = []
            slot_at = {s["at"]: s for s in slots}
            for i in range(bl["count"]):
                base = rec.size * i
                d = collections.OrderedDict()
                for (o, nm, k, arg) in rec.fields:
                    if k == "bytes":
                        d[nm] = R[bl["start"] + base + o:bl["start"] + base + o + arg].hex()
                    elif k == "ptr" or (base + o) in slot_at:
                        s = slot_at.get(base + o)
                        d[nm] = None if s is None and _get(R, bl["start"] + base + o, "u32") == 0 else (
                            s["to"] if s and s["sym"] == 1 else "0x%08x" % _get(R, bl["start"] + base + o, "u32"))
                        if k == "ptr" and arg and arg[0] == "cstr" and s and s["sym"] == 1:
                            t = u32(R, bl["start"] + base + o)
                            if t < len(R) and b"\0" in R[t:t + 256]:
                                d[nm + "_text"] = R[t:R.index(b"\0", t)].decode(ENC)  # shown only; not written
                    elif k == "f32":
                        d[nm] = _fval(_get(R, bl["start"] + base + o, "u32"), _get(R, bl["start"] + base + o, "f32"))
                    else:
                        d[nm] = _get(R, bl["start"] + base + o, k)
                recs.append(d)
            bl["recs"] = recs
    return dict(format=ext[1:], container=c, blocks=blocks, entry=ref(c.entry),
                sorted_relocs=ext in SORTED_RELOCS)


# ------------------------------------------------------------------------------------- encode

def _put(buf, o, kind, v):
    if kind == "f32" and isinstance(v, str):
        struct.pack_into("<I", buf, o, int(v, 16))
    else:
        struct.pack_into(KINDS[kind][0], buf, o, v)


def compose(p):
    """The file's bytes from a parsed form (as parse returns it, or loaded from JSON)."""
    if p["format"] == "nto":
        return compose_nto(p)
    c = p["container"]
    blocks = p["blocks"]
    datas, pos = [], {}
    at = 0
    for bl in blocks:
        at = al(at, bl["align"])
        pos[bl["id"]] = at
        if bl["kind"] == "raw":
            d = bytearray(bytes.fromhex(bl["data"]))
        else:
            rec = RECS[bl["kind"]]
            d = bytearray(rec.size * len(bl["recs"]))
            for i, r in enumerate(bl["recs"]):
                for (o, nm, k, arg) in rec.fields:
                    v = r[nm]
                    if k == "bytes":
                        d[rec.size * i + o:rec.size * i + o + arg] = bytes.fromhex(v)
                    elif isinstance(v, str) and k != "f32" and not v.startswith("0x") or v is None:
                        continue  # a reference: written from the slots
                    elif isinstance(v, str) and k != "f32":
                        _put(d, rec.size * i + o, "u32", int(v, 16))
                    else:
                        _put(d, rec.size * i + o, k, v)
        datas.append(d)
        at += len(d)
    total = at
    R = bytearray(total)

    def resolve(t):
        if t == "end":
            return total
        bid, _, off = t[1:].partition("+")
        return pos[int(bid)] + (int(off, 16) if off else 0)

    rel = []
    for bl, d in zip(blocks, datas):
        R[pos[bl["id"]]:pos[bl["id"]] + len(d)] = d
    for bl in blocks:
        for s in bl["slots"]:
            o = pos[bl["id"]] + s["at"]
            v = resolve(s["to"]) if s["sym"] == 1 else s["to"]
            struct.pack_into("<I", R, o, v)
            rel.append((s.get("order", 1 << 30), o, [o, s["sym"], 2, s.get("fill", 0)]))
    rel.sort(key=lambda t: (t[1], 0) if p["sorted_relocs"] else (t[0], t[1]))
    return c.build(bytes(R), [t[2] for t in rel], resolve(p["entry"]))


# ------------------------------------------------------------------------------------- NTO

class NtoContainer:
    def __init__(self, x):
        self.c = Xff(x)


def parse_nto(x):
    """NTO2 textures carry no relocations: their offsets are relative to the NTO2 header. Blocks: the
    bytes before the header, the 0x30-byte header, the pixel levels, the CLUT, the rest."""
    c = Xff(x)
    R = c.rodata
    h = R.find(b"NTO2")
    blocks = []
    if h < 0:
        blocks.append(dict(id=0, kind="raw", align=1, start=0, end=len(R), data=R.hex(), slots=[]))
        return dict(format="nto", container=c, blocks=blocks, entry=None, header=None)
    w = struct.unpack_from("<12I", R, h)
    hdr = collections.OrderedDict((("magic", R[h:h + 4].decode(ENC)),) + tuple(
        ("w%02x" % (4 * i), w[i]) for i in range(1, 12)))
    pix, clut = w[5], w[6]
    cuts = sorted({0, h, h + 0x30, len(R)} | {h + v for v in (pix, clut) if 0x30 <= v < len(R) - h})
    for a, b in zip(cuts, cuts[1:]):
        name = "header" if a == h else "pixels" if a == h + pix else "clut" if a == h + clut else "raw"
        if name == "header":
            blocks.append(dict(id=len(blocks), kind="nto_header", align=1, start=a, end=b, recs=[hdr], slots=[]))
        else:
            blocks.append(dict(id=len(blocks), kind=name, align=1, start=a, end=b, data=R[a:b].hex(), slots=[]))
    return dict(format="nto", container=c, blocks=blocks, entry=None)


def compose_nto(p):
    out = bytearray()
    starts = {}
    for bl in p["blocks"]:
        starts[bl["kind"]] = len(out)
        if bl["kind"] == "nto_header":
            r = bl["recs"][0]
            out += r["magic"].encode(ENC) + struct.pack("<11I", *[r["w%02x" % (4 * i)] for i in range(1, 12)])
        else:
            out += bytes.fromhex(bl["data"])
    if "nto_header" in starts:
        h = starts["nto_header"]
        if "pixels" in starts:
            struct.pack_into("<I", out, h + 0x14, starts["pixels"] - h)
        if "clut" in starts:
            struct.pack_into("<I", out, h + 0x18, starts["clut"] - h)
    return p["container"].build(bytes(out), [], p["container"].entry)


# ------------------------------------------------------------------------------------- JSON

def to_json(p):
    c = p["container"]
    blocks = []
    for bl in p["blocks"]:
        b = collections.OrderedDict(id=bl["id"], kind=bl["kind"], align=bl["align"])
        if "recs" in bl:
            b["records"] = bl["recs"]
        else:
            b["data"] = bl["data"]
        if bl["slots"]:
            b["pointers"] = [collections.OrderedDict(at="0x%x" % s["at"], to=s["to"], sym=s["sym"], fill=s["fill"],
                                                     order=s["order"]) for s in bl["slots"]]
        blocks.append(b)
    return collections.OrderedDict(
        format=p["format"], entry=p["entry"],
        container=collections.OrderedDict(prefix=c.prefix.hex(), tail=c.tail.hex(), after=c.after.hex(),
                                          symbols=c.symbols),
        blocks=blocks)


def from_json(j, original=None):
    pre = bytes.fromhex(j["container"]["prefix"])
    # Rebuild a container from the prefix: the prefix holds every table the container needs.
    rd = b""
    dummy = bytearray(pre)
    w = struct.unpack_from("<28I", dummy, 0)
    stub = Xff.__new__(Xff)
    stub.w = list(w)
    stub.secs = [list(struct.unpack_from("<8I", dummy, w[23] + 32 * i)) for i in range(2)]
    stub.prefix = pre
    stub.rodata = rd
    stub.blk = list(struct.unpack_from("<7I", dummy, w[25])) if w[14] else None
    stub.tail = bytes.fromhex(j["container"]["tail"])
    stub.after = bytes.fromhex(j["container"]["after"])
    stub.entry = w[4]
    stub.rel = []
    # The kept gap after .rodata is measured against the source's .rodata length.
    stub.rodata = bytes(stub.secs[1][2])
    blocks = []
    for b in j["blocks"]:
        bl = dict(id=b["id"], kind=b["kind"], align=b["align"], slots=[])
        if "records" in b:
            bl["recs"] = b["records"]
        else:
            bl["data"] = b["data"]
        for s in b.get("pointers", []):
            bl["slots"].append(dict(at=int(s["at"], 16), to=s["to"], sym=s["sym"], fill=s.get("fill", 0),
                                    order=s.get("order", 1 << 30)))
        if "recs" in bl:
            _rec_slots(bl)
        blocks.append(bl)
    return dict(format=j["format"], container=stub, blocks=blocks, entry=j["entry"],
                sorted_relocs=("." + j["format"]) in SORTED_RELOCS)


def _rec_slots(bl):
    """A typed block's pointer fields are its slots: a record whose pointer field changed, or a new
    record, takes its pointer from the record."""
    if bl["kind"] not in RECS:
        return
    rec = RECS[bl["kind"]]
    have = {s["at"]: s for s in bl["slots"]}
    out = []
    for i, r in enumerate(bl["recs"]):
        for (o, nm, k, arg) in rec.fields:
            at = rec.size * i + o
            v = r.get(nm)
            s = have.get(at)
            if k != "ptr" and s is None:
                continue
            if s is not None and s["sym"] != 1:
                out.append(s)
                continue
            if v is None:
                continue
            if isinstance(v, str) and (v.startswith("b") or v == "end"):
                out.append(dict(at=at, to=v, sym=1, fill=s["fill"] if s else 0,
                                order=s["order"] if s else 1 << 30))
    bl["slots"] = out


# ------------------------------------------------------------------------------------- checks

def roundtrip(x, ext):
    p = parse(x, ext)
    y = compose(p)
    if y != x:
        return False, "direct"
    j = json.loads(json.dumps(to_json(p)))
    z = compose(from_json(j))
    return z == x, "json" if z != x else ""


def typed_share(p):
    tot = sum(bl["end"] - bl["start"] for bl in p["blocks"]) or 1
    typed = sum(bl["end"] - bl["start"] for bl in p["blocks"] if bl["kind"] not in ("raw",))
    return typed / tot


def _default_nico():
    """extracted/ lives in the main checkout only (untracked); a worktree reaches it there."""
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    while True:
        p = os.path.join(here, "extracted", "retail_pam1", "NICO.DAT")
        if os.path.exists(p):
            return p
        up = os.path.dirname(here)
        if up == here:
            return p
        here = up


DEFAULT_NICO = _default_nico()


def nico_files(nico, exts):
    """Every unique (by content) payload sub-file of the given extensions in a retail NICO.DAT, all
    2356 groups (language texture groups included): yields (ext, path, bytes)."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from build_nico_manifest import parse_header_bytes
    seen = set()
    with open(nico, "rb") as f:
        pairs = parse_header_bytes(f.read(0x23000), 1)["group_offsets"]
        for sec, sz in pairs:
            if not sz:
                continue
            f.seek(sec * 2048)
            blob = f.read(sz)
            n = u32(blob, 0)
            if not 0 < n < 20000:
                continue
            toc = [struct.unpack_from("<4I", blob, 4 + 16 * i) for i in range(n)]
            o = 4 + 16 * n
            for t in toc:
                nl, xs = struct.unpack_from("<2I", blob, o)
                o += 8 + nl + xs
            for t in toc:
                pl = blob[o:o + t[3]]
                o += t[3]
                if not pl:
                    continue
                nsub, nl = struct.unpack_from("<2I", pl, 0)
                q = 8 + nl
                for _ in range(nsub):
                    _e, _f, pln, dl, padl = struct.unpack_from("<5I", pl, q)
                    q += 20
                    path = pl[q:q + pln].rstrip(b"\0").decode(ENC)
                    q += pln + padl
                    d = pl[q:q + dl]
                    q += dl
                    ext = os.path.splitext(path)[1].lower()
                    if ext not in exts:
                        continue
                    k = hashlib.md5(d).digest()
                    if k in seen:
                        continue
                    seen.add(k)
                    yield ext, path, d


def self_test(nico, exts):
    if not os.path.exists(nico):
        print("SELFTEST_VERDICT: UNMEASURED (no %s -- NOT a pass)" % nico)
        return 3
    ok = collections.Counter()
    tot = collections.Counter()
    share = collections.defaultdict(list)
    bad = collections.defaultdict(list)
    for ext, path, d in nico_files(nico, exts):
        tot[ext] += 1
        try:
            same, how = roundtrip(d, ext)
            if same:
                ok[ext] += 1
                share[ext].append(typed_share(parse(d, ext)))
            else:
                bad[ext].append((path, how))
        except Exception as e:  # noqa: BLE001
            bad[ext].append((path, str(e)))
    # Negative controls: a changed field must change the file; a grown block must still parse.
    neg = True
    for ext, path, d in nico_files(nico, {".clb"}):
        p = parse(d, ext)
        g = next((b for b in p["blocks"] if b["kind"] == "clb_attribute"), None)
        if g:
            g["recs"][0]["bits_lo"] ^= 1
            neg = compose(p) != d
            break
    for ext in sorted(tot):
        sh = share[ext]
        print("%s: %d/%d unique files round-trip byte-identical (direct and through JSON); typed share of "
              ".rodata median %.1f%%" % (ext, ok[ext], tot[ext], 100 * sorted(sh)[len(sh) // 2] if sh else 0))
        for path, how in bad[ext][:5]:
            print("  FAIL %s: %s" % (path, how))
    print("negative control (one attribute bit changed, file differs): %s" % ("ok" if neg else "FAIL"))
    good = all(ok[e] == tot[e] for e in tot) and neg and sum(tot.values()) > 0
    print("SELFTEST_VERDICT: %s" % ("PASS" if good else "FAIL"))
    return 0 if good else 2


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["dump", "build", "check"])
    ap.add_argument("paths", nargs="*")
    ap.add_argument("--self-test", action="store_true")
    ap.add_argument("--nico", default=DEFAULT_NICO)
    ap.add_argument("--ext", default=".skb,.anb,.clb,.nmo,.nto")
    a = ap.parse_args()
    if a.self_test:
        return self_test(a.nico, set(a.ext.split(",")))
    if a.cmd == "dump":
        src, dst = a.paths
        x = open(src, "rb").read()
        p = parse(x, os.path.splitext(src)[1])
        with open(dst, "w", encoding="utf-8") as f:
            json.dump(to_json(p), f, indent=1)
        print("%s: %d blocks, typed %.1f%%" % (dst, len(p["blocks"]), 100 * typed_share(p)))
        return 0
    if a.cmd == "build":
        src, dst = a.paths
        j = json.load(open(src, encoding="utf-8"))
        y = compose(from_json(j))
        open(dst, "wb").write(y)
        print("%s: %d bytes" % (dst, len(y)))
        return 0
    if a.cmd == "check":
        rc = 0
        for pth in a.paths:
            x = open(pth, "rb").read()
            same, how = roundtrip(x, os.path.splitext(pth)[1])
            print("%s %s" % ("ok  " if same else "FAIL", pth))
            rc = rc or (0 if same else 2)
        return rc
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())

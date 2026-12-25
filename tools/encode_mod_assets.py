#!/usr/bin/env python3
"""Encode the game's asset formats (NMO, SKB, ANB, NTO, CLB) from model data, for imported art.

tools/write_mod_assets.py reads and writes a file the game already has; this module builds a new
one from vertices, bones, keys and pixels, for tools/import_gltf.py. Each encoder takes a TEMPLATE
file of the same type (the asset it replaces) for its xff container: the prefix and its symbol
table are kept, except that symbols can be renamed (rename_symbols): an NTO's exported texture name
and the NMO import of it; an NMO can take import symbols for texture records beyond the template's
(encode_nmo texture_add, add_import_symbols).

    python tools/encode_mod_assets.py --self-test     encode synthetic data, decode it back
Exit: 0 ok / 2 a check failed.

Conventions (game model space, measured on Dormin): a node's rotation is stored as the conjugate of
the usual quaternion; world = parent world x local, so a node-local point p is R p + t in its
parent's frame; collision vertices are node-local; outward faces are cross(b - a, c - a).
"""
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from write_mod_assets import Xff  # noqa: E402

ENC = "latin1"
MAX_BATCH = 20  # vertices per VIF batch: OFFSET 0x65 = a GIFtag + 20 vertices x 5 qw
TAG_WORDS = (0x2CA, 0x307)  # the GIFtag's high REGS word alternates batch by batch on every retail NMO
SKIN_COLOUR = bytes((0x43, 0x43, 0x43, 0x80))  # the median of the game's 16 colossi (0x19 to 0x59); 0x80 is the texel's own


class Ro:
    """A .rodata under construction: bytes plus the relocations of its pointer words."""

    def __init__(self):
        self.b = bytearray()
        self.rel = []

    def align(self, a):
        self.b += bytes((-len(self.b)) % a)
        return len(self.b)

    def put(self, data):
        o = len(self.b)
        self.b += data
        return o

    def ptr(self, at, target, sym=1):
        struct.pack_into("<I", self.b, at, target)
        self.rel.append([at, sym, 2, 0])

    def cstr(self, s):
        return self.put(s.encode(ENC) + b"\0")

    def build(self, template, entry):
        return template.build(bytes(self.b), sorted(self.rel), entry)


def _f32(v):
    return struct.unpack("<f", struct.pack("<f", v))[0]


def rename_symbols(x, renames):
    """The xff file x with symbols renamed ({old name: new name}): an NTO's exported texture name, an NMO's
    import of it. The name table is the last table of the prefix, so only .rodata and what follows it move;
    the prefix stays 16-byte aligned."""
    c = Xff(x)
    w = c.w
    names_at = w[22]
    if any(w[k] > names_at for k in (20, 21, 23, 24, 25, 26, 27) if w[k]):
        raise ValueError("the symbol names are not the prefix's last table")
    left = set(renames)
    raw = [struct.unpack_from("<I", c.prefix, w[21] + 16 * i)[0] for i in range(len(c.symbols))]
    first = min([o for o, s in zip(raw, c.symbols) if s["name"]] or [1])
    table = bytearray(c.prefix[names_at:names_at + first])  # the empty names some symbols point into
    offs = []
    for s in c.symbols:
        nm = s["name"]
        if nm in renames:
            left.discard(nm)
            nm = renames[nm]
        if not nm:
            offs.append(None)
            continue
        offs.append(len(table))
        table += nm.encode(ENC) + b"\0"
    if left:
        raise ValueError("no symbol named %s" % ", ".join(sorted(left)))
    prefix = bytearray(c.prefix[:names_at]) + table
    prefix += bytes((-len(prefix)) % 16)
    for i, o in enumerate(offs):
        if o is not None:
            struct.pack_into("<I", prefix, w[21] + 16 * i, o)
    delta = len(prefix) - len(c.prefix)
    c.prefix = bytes(prefix)
    c.secs[1][7] += delta
    c.secs[1][1] += delta
    if c.blk:
        c.blk[5] += delta
        c.blk[6] += delta
    out = bytearray(c.build())
    struct.pack_into("<I", out, 0x14, len(out))
    struct.pack_into("<8I", out, w[23] + 32, *c.secs[1][:2], len(c.rodata), *c.secs[1][3:])
    return bytes(out)


# ------------------------------------------------------------------------------------------ SKB

def encode_skb(template, bones, root_offset, opt_bones=()):
    """bones: [dict(name, parent, t=(x, y, z), q=(x, y, z, w) stored form)], in node order.
    opt_bones: [dict(name, parent, t, q)]. Their names are one block of strings: the header (+0x28) points at it
    and each option node's word 0 is its name's offset in it (MatchLayoutChildrenAgainstNameTables)."""
    c = Xff(template)
    n = len(bones)
    kids = [[] for _ in range(n)]
    roots = []
    for i, b in enumerate(bones):
        (kids[b["parent"]] if b["parent"] >= 0 else roots).append(i)
    child = [k[0] if k else -1 for k in kids]
    sib = [-1] * n
    for lst in kids + [roots]:
        for a, b in zip(lst, lst[1:]):
            sib[a] = b
    ro = Ro()
    names = [ro.cstr(b["name"]) for b in bones]
    ro.align(16)
    table = ro.put(bytes(64 * n))
    for i, b in enumerate(bones):
        o = table + 64 * i
        struct.pack_into("<Iiif4f4f3if", ro.b, o, 0, -1, -1, 0.0, *b["t"], 1.0, *b["q"], child[i], sib[i],
                         b["parent"], 0.0)
        ro.ptr(o, names[i])
    name_offs, blob = [], b""
    for b in opt_bones:
        name_offs.append(len(blob))
        blob += b["name"].encode("latin1") + b"\0"
    opt_name = ro.put(blob) if opt_bones else 0
    ro.align(16)
    opt = ro.put(bytes(64 * len(opt_bones)))
    for i, b in enumerate(opt_bones):
        # an option node's parent is at +0x30 (entityPerFrameUpdate reads it there; retail LEO's IK feet), -1 the root
        struct.pack_into("<Iiif4f4f3if", ro.b, opt + 64 * i, name_offs[i], 0, 0, 0.0, *b["t"], 1.0, *b["q"],
                         b["parent"], 0, 0, 0.0)
    ro.align(4)
    hdr = ro.put(bytes(44))
    struct.pack_into("<IIII4fI", ro.b, hdr, 1, n, 0, 0, *root_offset, 1.0, len(opt_bones))
    ro.ptr(hdr + 8, table)
    if opt_bones:
        ro.ptr(hdr + 0x24, opt)
        ro.ptr(hdr + 0x28, opt_name)
    return ro.build(c, hdr)


# ------------------------------------------------------------------------------------------ ANB

ANB_SCALE = 3.0518509e-05  # 2^-15 as the decoder's constant 0x38000100


def _q12_axis(vals):
    lo, hi = min(vals), max(vals)
    off = (lo + hi) / 2
    half = (hi - lo) / 2
    scale = half * 32768.0 / 32767.0 if half > 0 else 0.0
    return off, scale


def _quant(v, off, scale):
    if scale == 0:
        return 0
    return max(-32767, min(32767, int(round((v - off) / (scale * ANB_SCALE)))))


def decode_q12(e, axes):
    v = [e[k] * axes[k][1] * ANB_SCALE + axes[k][0] for k in range(3)]
    w = math.sqrt(max(0.0, 1.0 - sum(a * a for a in v)))
    return (v[0], v[1], v[2], -w if e[0] & 1 else w)


def encode_anb(template, tracks, frames, root=None, root_dir=None):
    """tracks: one per node, a (x, y, z, w) stored-form quaternion (constant) or a list of `frames` of
    them. Rotation only: type 0 (constant) or type 12 (three int16 per frame, scale + offset per axis,
    w rebuilt with its sign in bit 0 of x). No option node record, as Dormin's add_tentacle. root: None
    (no root translation track, header +0xC = 0) or `frames` (x, y, z) root positions, written as the
    compressed root track Dormin's walk carries (flags 0x8002: offset and scale per axis, three int16 per
    frame; extractMotionPositionVec3). root_dir: None or `frames` stored-form quaternions, the root's turn from the
    motion's start: the root direction track (header +0x20 its key type, +0x24 the track) GetMotionRootDirInfo reads
    and the root dynamics turn the object by, as Agro's turn motions carry it (horse_A_uma_turn_l_single: 90 degrees
    about +Y); written as type 12."""
    c = Xff(template)
    ro = Ro()
    root_head = None
    if root is not None:
        if len(root) != frames:
            raise ValueError("the root track has %d keys, not %d" % (len(root), frames))
        axes = [_q12_axis([p[k] for p in root]) for k in range(3)]
        ro.align(4)
        keys = ro.put(b"".join(struct.pack("<3h", *[_quant(p[k], *axes[k]) for k in range(3)]) for p in root))
        ro.align(4)
        root_head = ro.put(struct.pack("<6fI", axes[0][0], axes[0][1], axes[1][0], axes[1][1], axes[2][0],
                                       axes[2][1], 0))
        ro.ptr(root_head + 0x18, keys)
    def q12_track(qs):
        qs = [tuple(-a for a in q) if q[3] < 0 else tuple(q) for q in qs]
        axes = [_q12_axis([q[k] for q in qs]) for k in range(3)]
        ro.align(2)
        keys = ro.align(4)
        for q in qs:
            e = [_quant(q[k], *axes[k]) for k in range(3)]
            if e[0] & 1:  # bit 0 of x is w's sign: keep w >= 0
                e[0] += -1 if e[0] > 0 else 1
            ro.put(struct.pack("<3h", *e))
        ro.align(4)
        h = ro.put(struct.pack("<6fI", axes[0][0], axes[0][1], axes[1][0], axes[1][1], axes[2][0], axes[2][1], 0))
        ro.ptr(h + 0x18, keys)
        return h
    dir_head = None
    if root_dir is not None:
        if len(root_dir) != frames:
            raise ValueError("the root direction track has %d keys, not %d" % (len(root_dir), frames))
        dir_head = q12_track(root_dir)
    types, heads = [], []
    for tr in tracks:
        if isinstance(tr[0], (int, float)):
            ro.align(16)
            heads.append(ro.put(struct.pack("<4f", *tr)))
            types.append(0)
            continue
        if len(tr) != frames:
            raise ValueError("a track has %d keys, not %d" % (len(tr), frames))
        heads.append(q12_track(tr))
        types.append(12)
    ro.align(4)
    table = ro.put(bytes(4 * len(tracks)))
    for i, h in enumerate(heads):
        ro.ptr(table + 4 * i, h)
    flags = ro.put(bytes(types))
    ro.align(16)
    hdr = ro.put(bytes(0x44))
    struct.pack_into("<IIIIII", ro.b, hdr, 12, (frames & 0xFFFF) | (0x8002 if root_head else 0x8000) << 16, 0, 0,
                     0, len(tracks))
    ro.ptr(hdr + 0x08, flags)
    if root_head is not None:
        ro.ptr(hdr + 0x0C, root_head)
    ro.ptr(hdr + 0x10, table)
    ro.ptr(hdr + 0x1C, hdr)
    if dir_head is not None:
        struct.pack_into("<I", ro.b, hdr + 0x20, 12)
        ro.ptr(hdr + 0x24, dir_head)
    ro.ptr(hdr + 0x28, hdr)
    return ro.build(c, hdr)


def decode_anb(x):
    """[(type, [quaternion per frame])] per node, as decodeAnimKeyframeQuat reads types 0 and 12."""
    c = Xff(x)
    R = c.rodata
    h = c.entry
    sig, poses, fl, _w0c, tr, cnt = struct.unpack_from("<6I", R, h)
    frames = poses & 0xFFFF
    out = []
    for i in range(cnt):
        t = R[fl + i]
        md = struct.unpack_from("<I", R, tr + 4 * i)[0]
        if t == 0:
            out.append((0, [struct.unpack_from("<4f", R, md)] * frames))
        elif t == 12:
            ox, sx, oy, sy, oz, sz, p = struct.unpack_from("<6fI", R, md)
            out.append((12, [decode_q12(struct.unpack_from("<3h", R, p + 6 * f), ((ox, sx), (oy, sy), (oz, sz)))
                             for f in range(frames)]))
        else:
            out.append((t, None))
    return frames, out


def decode_anb_root_dir(x):
    """The root direction track, [stored-form quaternion per frame], or None (header +0x24 = 0); type 12 only."""
    c = Xff(x)
    R = c.rodata
    h = c.entry
    if len(R) < h + 0x28:  # a short header (a camera motion's)
        return None
    poses = struct.unpack_from("<I", R, h + 4)[0]
    fmt, md = struct.unpack_from("<iI", R, h + 0x20)
    if md == 0:
        return None
    if fmt != 12:
        raise ValueError("root direction key type %d" % fmt)
    ox, sx, oy, sy, oz, sz, p = struct.unpack_from("<6fI", R, md)
    return [decode_q12(struct.unpack_from("<3h", R, p + 6 * f), ((ox, sx), (oy, sy), (oz, sz)))
            for f in range(poses & 0xFFFF)]


def decode_anb_root(x):
    """The root translation track, [(x, y, z) per frame], or None (header +0xC = 0); flags 0 (one vec3) and 2
    (compressed) as extractMotionPositionVec3 reads them, else a float vec3 per frame."""
    c = Xff(x)
    R = c.rodata
    h = c.entry
    _sig, poses, _fl, rt = struct.unpack_from("<4I", R, h)
    if rt == 0:
        return None
    frames, kind = poses & 0xFFFF, (poses >> 16) & 0xF
    if kind == 0:
        return [struct.unpack_from("<3f", R, rt)] * frames
    if kind == 2:
        ox, sx, oy, sy, oz, sz, p = struct.unpack_from("<6fI", R, rt)
        return [tuple(e * s * ANB_SCALE + o for e, s, o in zip(struct.unpack_from("<3h", R, p + 6 * f),
                                                               (sx, sy, sz), (ox, oy, oz))) for f in range(frames)]
    return [struct.unpack_from("<3f", R, rt + 12 * f) for f in range(frames)]


# ------------------------------------------------------------------------------------------ NTO

def _csm1(i):
    """PSMT8 CLUT entries are stored in CSM1 order: within each 32, entries 8-15 and 16-23 swap."""
    s = i & 0x1F
    if 8 <= s < 16:
        s += 8
    elif 16 <= s < 24:
        s -= 8
    return (i & ~0x1F) | s


def encode_nto(template, width, height, indices, palette, name=None, file_name=None, alpha_test=None, scroll=None,
               clut_rotation=True, bits4=False, clut_cycle=None, sway=None):
    """A PSMT8 texture, one level, unswizzled. indices: width*height bytes, row-major from the top;
    palette: 256 (r, g, b, a) with a in GS units (0x80 = opaque). name: the exported texture name (an NMO
    imports it by that name), else the template's. The texture-parameter block and the trailing file name
    are kept; file_name replaces the trailing file name. alpha_test: (ATST, AREF, AFAIL) for the parameter
    block's +0x80..+0x88, the TEST the game sets with the texture (texTransResolve). scroll: (u, v) for the header's
    +0x28 / +0x2C, the steps updateTexturePaletteAnimation adds to the texture's ST row (times the phase, frames times
    the scale at +0x24), in 1/4096 of a repeat (the game's water_color carries 3, -3, ud_wave_add 5, 5); 0 stops it.
    sway: (u, v) for +0x30 / +0x34, how far the same function swings the ST row to and fro: v * (1 + cos) in u and
    v * (1 + sin) in v, 1/4096 of a repeat, over the periods at +0x48 / +0x4C in seconds (the game's leaves 20 to 50, of
    its fur only Dormin's ud_fur_a_ita4_min 1000, 300); 0 stops it. None keeps the template's.
    clut_rotation False zeroes the CLUT rotation's index step (+0x6C), so a template's palette rotation does not run
    over the new palette. bits4: a PSMT4 texture as the game's ripple textures are (indices 0..15, two a byte, low
    nibble first; 16 CLUT entries in order). clut_cycle: (first, last, hold, step) for +0x60..+0x6C, the window of
    CLUT entries updateTexturePaletteAnimation rotates, the frames each step holds and the index step (the game's
    ud_wave_add carries 1, 15, 3, -1); the blend word at +0x70 stays the template's."""
    c = Xff(template)
    R = c.rodata
    h = R.find(b"NTO2")
    if h != 0:
        raise ValueError("template NTO2 header is not at .rodata 0")
    if width & (width - 1) or height & (height - 1) or len(indices) != width * height:
        raise ValueError("texture must be a power of two and match its index count")
    w = struct.unpack_from("<12I", R, 0)
    pix_old, clut_old = w[5], w[6]
    params = R[0x30:pix_old]
    if alpha_test is not None:
        params = bytearray(params)
        struct.pack_into("<3I", params, 0x80 - 0x30, *alpha_test)
        params = bytes(params)
    if not clut_rotation:
        params = bytearray(params)
        struct.pack_into("<i", params, 0x6C - 0x30, 0)
        params = bytes(params)
    if clut_cycle is not None:
        params = bytearray(params)
        struct.pack_into("<4i", params, 0x60 - 0x30, *clut_cycle)
        params = bytes(params)
    if scroll is not None:
        w = list(w)
        w[10], w[11] = (int(v) & 0xFFFFFFFF for v in scroll)
    if sway is not None:
        params = struct.pack("<2i", *sway) + bytes(params)[8:]
    gs_old = w[7]
    old_psm = gs_old & 0xFF
    clut_len = {0x14: 64, 0x13: 1024}[old_psm]
    trailer = R[clut_old + clut_len:]
    if file_name is not None:
        pre = len(trailer) - len(trailer.lstrip(b"\0"))
        old = trailer[pre:trailer.index(b"\0", pre)] if b"\0" in trailer[pre:] else trailer[pre:]
        if not old:
            raise ValueError("the template NTO has no trailing file name")
        new = trailer[:pre] + file_name.encode(ENC) + b"\0"
        trailer = new + bytes((-len(new)) % 4)
    if bits4:
        if any(i > 15 for i in indices):
            raise ValueError("a 4-bit texture's indices are 0..15")
        pixels = bytes(indices[k] | indices[k + 1] << 4 for k in range(0, len(indices), 2))
        clut = bytearray(64)
        for i, col in enumerate(palette[:16]):
            clut[4 * i:4 * i + 4] = bytes(col)
        psm = 0x14
    else:
        pixels = bytes(indices)
        clut = bytearray(1024)
        for i, col in enumerate(palette[:256]):
            clut[4 * _csm1(i):4 * _csm1(i) + 4] = bytes(col)
        psm = 0x13
    gs = psm | 1 << 12 | int(math.log2(width)) << 16 | int(math.log2(height)) << 20
    pix = 0x30 + len(params)
    hdr = struct.pack("<4s11I", b"NTO2", w[1], w[2], w[3], w[4], pix, pix + len(pixels), gs, w[8], w[9], w[10],
                      w[11])
    out = c.build(hdr + params + pixels + bytes(clut) + trailer, [], c.entry)
    exported = [s["name"] for s in c.symbols if s["name"]]
    return rename_symbols(out, {exported[0]: name}) if name and exported and name != exported[0] else out


# ------------------------------------------------------------------------------------------ NMO

def _skin_word(bone, w):
    v = _f32(bone + w)
    if math.floor(v) > bone:  # bone + 1.0 rounds up to the next bone: take the float below it
        v = struct.unpack("<f", struct.pack("<I", struct.unpack("<I", struct.pack("<f", float(bone + 1)))[0] - 1))[0]
    return v


def st_unpack(s, two):
    """A batch's ST UNPACK into slot 3: V2-16 (s, t), or with `two` V4-16 (s, t, s2, t2), the second set in the Z/W
    lanes, where the host loader (parseVifStrip) and the retail kind-2 surfaces carry a second pass's coordinates."""
    q = [max(-32768, min(32767, int(round(a * 4096)))) for v in s for a in (v["uv"] + (v["uv2"] if two else ()))]
    return struct.pack("<I", (0x6D008003 if two else 0x65008003) | len(s) << 16) + struct.pack("<%dh" % len(q), *q)


def vif_skinned_packet(strips):
    """One geometry entry's VIF packet. strips: [[vertex]] with each strip <= 20 vertices; a vertex is
    dict(p=(x, y, z), n=(x, y, z), uv=(s, t), skin=[(bone, weight)] (1..3, weights summing to 1)), and uv2=(s, t)
    on every vertex of a kind-2 surface's packet (st_unpack)."""
    out = bytearray(struct.pack("<III", 0x01000105, 0x03000200, 0x02000065))
    two = any("uv2" in v for s in strips for v in s)
    for k, s in enumerate(strips):
        n = len(s)
        if not 3 <= n <= MAX_BATCH:
            raise ValueError("a batch has %d vertices" % n)
        tag_lo = n | 1 << 15 | 1 << 46 | 0x5C << 47 | 3 << 60
        out += struct.pack("<I", 0x6C018000) + struct.pack("<QII", tag_lo, 0x412, TAG_WORDS[k & 1])
        out += struct.pack("<I", 0x68008001 | n << 16)
        for v in s:
            out += struct.pack("<3f", *v["p"])
        out += struct.pack("<I", 0x6D008002 | n << 16)
        for v in s:
            out += struct.pack("<4h", *[max(-32767, min(32767, int(round(a * 4096)))) for a in v["n"]], 0)
        out += struct.pack("<I", 0x05000001)
        out += st_unpack(s, two)
        out += struct.pack("<I", 0x05000000)
        out += struct.pack("<I", 0x6E00C004 | n << 16)
        for v in s:
            out += v.get("rgba", SKIN_COLOUR)
        out += struct.pack("<I", 0x6C00C005 | n << 16)
        for v in s:
            sk = sorted(v["skin"], key=lambda t: -t[1])[:3]
            words = [_skin_word(b, w) for b, w in sk] + [0.0] * (3 - len(sk))
            out += struct.pack("<3fI", *words, len(sk))
        out += struct.pack("<I", 0x17000000)
    out += bytes((-len(out)) % 16)
    return bytes(out)


def add_import_symbols(x, names, like):
    """The NMO xff x with one import symbol per name appended (a copy of symbol `like`'s entry under the new name,
    and a word in the import list before the symbol table), as convert_character_to_player.add_textures appends a
    texture's global: relocations x already holds against symbol len(symbols) + k resolve to names[k]."""
    from nmo_file import Nmo
    n = Nmo(x)
    str_end = n._strtab_end() - n.w[22]
    n.pre_tail, n.str_tail = b"", b""
    for nm in names:
        si = len(n.syms)
        sym = list(n.syms[like])
        sym[0] = str_end + len(n.str_tail)
        n.str_tail += nm.encode(ENC) + b"\0"
        n.syms.append(sym)
        n.names.append(nm.encode(ENC))
        n.pre_tail += struct.pack("<I", si)
    return n.build()


def second_texture(rec, slot):
    """A surface record drawn in two passes (kind 2 at +0x1C, the second texture slot at +0x3C), as the retail stone's
    moss and dirt overlays are. The second pass blends by the record's ALPHA_2 and wraps by its CLAMP_2, the A+D
    entries with register ids 0x43 / 0x09; a record without them cannot take a second texture."""
    ids = [struct.unpack_from("<I", rec, a + 8)[0] for a in range(0x80, 0x100, 0x10)]
    if 0x43 not in ids or 0x09 not in ids:
        raise ValueError("the surface record has no ALPHA_2 / CLAMP_2 for a second pass")
    struct.pack_into("<I", rec, 0x1C, 2)
    struct.pack_into("<i", rec, 0x3C, slot)


def encode_nmo(template, geometries, surface_src, texture_dims=None, bound_pad=1.25, texture_names=None,
               packet=None, names=None, texture_add=()):
    """geometries: [dict(surface=i, strips=[[vertex]])]; surface_src: for each new surface, the index of the
    template surface record it copies (texture index, GS registers, name), or dict(src=index, texture=slot,
    clear=flag bits, set=flag bits, texture2=slot, single=True) to draw it with another texture slot, without the
    clear and with the set +0x18 flag bits (texture2: a second pass, second_texture; its geometry's vertices carry
    uv2; single: one pass, kind 1 and no second slot, as a retail one-texture record, where the template's record
    draws a second texture the new surface does not have). texture_dims: {texture index:
    (w, h)} for a replaced texture; texture_names: {texture index: name} renames that record and the symbol it
    imports (the NTO must export the same name). The template's other texture records and imports are kept.
    packet: the geometry entry's VIF packet from its strips (default vif_skinned_packet); with one, entry +0xC is the
    entry's number from 1, as retail static models have it. names: dict(surfaces=[name per new surface],
    model=the model's name string) in place of the template's. texture_add: [dict(src=template texture index,
    name, dims=(w, h))], texture records appended after the template's (indices from its count up): a copy of record
    src with its index (+0x18 low half), size and name, importing a new symbol `name` (the NTO that exports it must
    be loaded with the model)."""
    c = Xff(template)
    R = c.rodata
    th = c.entry
    tmpl_hdr = bytearray(R[th:th + 0x80])
    tex_off, tex_n = struct.unpack_from("<2I", R, th + 0x40)
    srf_off, _ = struct.unpack_from("<2I", R, th + 0x50)
    name_ptr = struct.unpack_from("<I", R, th + 0x70)[0]
    rel_at = {r[0]: r for r in c.rel}

    def cstr_at(o):
        return R[o:R.index(b"\0", o)].decode(ENC)

    ro = Ro()
    geo_recs = []
    allp = []
    for g in geometries:
        ro.align(16)
        pk = (packet or vif_skinned_packet)(g["strips"])
        at = ro.put(pk)
        tri = sum(len(s) - 2 for s in g["strips"])
        nb = len({b for s in g["strips"] for v in s for b, _ in v["skin"]}) if packet is None else len(geo_recs) + 1
        geo_recs.append((len(pk), g["surface"], nb, at, tri, len(g["strips"])))
        allp += [v["p"] for s in g["strips"] for v in s]
    lo = [min(p[k] for p in allp) for k in range(3)]
    hi = [max(p[k] for p in allp) for k in range(3)]
    cen = [(a + b) / 2 for a, b in zip(lo, hi)]
    rad = max(math.dist(p, cen) for p in allp) * bound_pad
    grow = [(b - a) * (bound_pad - 1) / 2 for a, b in zip(lo, hi)]
    lo = [a - e for a, e in zip(lo, grow)]
    hi = [b + e for b, e in zip(hi, grow)]
    ro.align(16)
    tree = ro.put(struct.pack("<8f4i", *lo, 1.0, *hi, 1.0, -1, -1, len(allp), 0))
    # Texture records: the template's, imports and all; a replaced texture's size word updated.
    tex = ro.put(bytes(32 * (tex_n + len(texture_add))))
    tex_names = []
    renames = {}
    nsym = len(c.symbols)
    for i in range(tex_n):
        o = tex_off + 32 * i
        rec = bytearray(R[o:o + 32])
        if texture_dims and i in texture_dims:
            struct.pack_into("<HH", rec, 0x1C, *texture_dims[i])
        ro.b[tex + 32 * i:tex + 32 * i + 32] = rec
        for k in range(0, 32, 4):
            r = rel_at.get(o + k)
            if r and r[1] != 1:
                ro.ptr(tex + 32 * i + k, 0, r[1])
        tex_names.append(cstr_at(struct.unpack_from("<I", R, o + 4)[0]))
        if texture_names and i in texture_names:
            imp = [r[1] for k, r in rel_at.items() if o <= k < o + 32 and r[1] != 1]
            if len(imp) != 1:
                raise ValueError("texture %d: expected one import" % i)
            renames[c.symbols[imp[0]]["name"]] = texture_names[i]
            tex_names[-1] = texture_names[i]
    like = None
    for k, ad in enumerate(texture_add):
        i, o = tex_n + k, tex_off + 32 * ad["src"]
        rec = bytearray(ad["rec"] if ad.get("rec") is not None else R[o:o + 32])
        imp = [k2 for k2, r in rel_at.items() if o <= k2 < o + 32 and r[1] != 1]
        if len(imp) != 1 or imp[0] != o + 0x10:
            raise ValueError("texture %d: expected one import at +0x10" % ad["src"])
        like = rel_at[imp[0]][1] if like is None else like
        struct.pack_into("<I", rec, 0x10, 0)
        struct.pack_into("<I", rec, 0x18, (struct.unpack_from("<I", rec, 0x18)[0] & 0xFFFF0000) | i)
        struct.pack_into("<HH", rec, 0x1C, *ad["dims"])
        ro.b[tex + 32 * i:tex + 32 * i + 32] = rec
        ro.ptr(tex + 32 * i + 0x10, 0, nsym + k)
        tex_names.append(ad["name"])
    srf = ro.put(bytes(288 * len(surface_src)))
    srf_names = []
    for i, si in enumerate(surface_src):
        tex_index, clear, setf, tex2, raw, single, words = None, 0, 0, None, None, False, {}
        if isinstance(si, dict):
            si, tex_index, clear, setf, tex2, raw, single, words = (si["src"], si.get("texture"), si.get("clear", 0),
                                                                    si.get("set", 0), si.get("texture2"), si.get("raw"),
                                                                    si.get("single", False), si.get("words", {}))
        o = srf_off + 288 * si
        rec = bytearray(raw if raw is not None else R[o:o + 288])
        if tex_index is not None:
            struct.pack_into("<i", rec, 0x2C, tex_index)
        if tex2 is not None:
            second_texture(rec, tex2)
        elif single:
            struct.pack_into("<i", rec, 0x1C, 1)
            struct.pack_into("<i", rec, 0x3C, 0)
        if clear or setf:
            struct.pack_into("<I", rec, 0x18, (struct.unpack_from("<I", rec, 0x18)[0] & ~clear | setf) & 0xFFFFFFFF)
        for off, v in sorted(words.items()):
            struct.pack_into("<I", rec, off, v & 0xFFFFFFFF)
        tri = sum(g[4] for g in geo_recs if g[1] == i)
        bat = sum(g[5] for g in geo_recs if g[1] == i)
        struct.pack_into("<II", rec, 4, tri, bat)
        ro.b[srf + 288 * i:srf + 288 * i + 288] = rec
        srf_names.append(cstr_at(struct.unpack_from("<I", R, o + 0xC)[0]))
    geo = ro.put(bytes(32 * len(geo_recs)))
    for i, (size, surface, nb, at, tri, bat) in enumerate(geo_recs):
        struct.pack_into("<8I", ro.b, geo + 32 * i, size, 0, surface, nb, 0, tri, bat, 0)
        ro.ptr(geo + 32 * i + 0x10, at)
    ro.put(bytes(32))
    ro.align(16)
    hdr = ro.put(bytes(tmpl_hdr))
    struct.pack_into("<4f", ro.b, hdr + 0x20, *cen, rad)
    struct.pack_into("<4I", ro.b, hdr + 0x30, 0, 0, 0, 0)
    struct.pack_into("<I", ro.b, hdr + 0x44, tex_n + len(texture_add))
    struct.pack_into("<I", ro.b, hdr + 0x54, len(surface_src))
    struct.pack_into("<I", ro.b, hdr + 0x64, len(geo_recs))
    ro.ptr(hdr + 0x30, tree)
    ro.ptr(hdr + 0x40, tex)
    ro.ptr(hdr + 0x50, srf)
    ro.ptr(hdr + 0x60, geo)
    for i, s in enumerate(tex_names):
        ro.ptr(tex + 32 * i + 4, ro.cstr(s))
    if names and names.get("surfaces"):
        srf_names = list(names["surfaces"])
    for i, s in enumerate(srf_names):
        ro.ptr(srf + 288 * i + 0xC, ro.cstr(s))
    ro.ptr(hdr + 0x70, ro.cstr(names["model"] if names and names.get("model") else cstr_at(name_ptr)))
    out = ro.build(c, hdr)
    out = rename_symbols(out, renames) if renames else out
    return add_import_symbols(out, [ad["name"] for ad in texture_add], like) if texture_add else out


MAX_STATIC_BATCH = 40  # vertices per static VIF batch: the most any retail static NMO packs (OFFSET 0xA1 holds 40 x 4 qw)
STATIC_COLOUR = bytes((0x80, 0x80, 0x80, 0x80))  # GS modulate 1.0


def static_tag(template):
    """(STCYCL/BASE/OFFSET head words, GIFtag low word without NLOOP, GIFtag word 3) of a static template NMO's first
    geometry entry: retail static models open each packet with STCYCL 0x103 (unlit: position, ST, colour) or 0x104
    (lit: a normal in slot 2), BASE 0x03000000, OFFSET 0x020000A1, and every batch's GIFtag is NLOOP | EOP | PRE |
    PRIM | NREG 3 with REGS 0x412 (ST, RGBAQ, XYZF2); PRIM (0x7C on most: strip, Gouraud, texture, fog, blend) and
    the tag's last word are the template's."""
    c = Xff(template)
    R = c.rodata
    geo = struct.unpack_from("<I", R, c.entry + 0x60)[0]
    p = struct.unpack_from("<I", R, geo + 0x10)[0]
    head = struct.unpack_from("<3I", R, p)
    if head[0] & 0xFFFF00FF not in (0x01000003, 0x01000004) or struct.unpack_from("<I", R, p + 12)[0] != 0x6C018000:
        raise ValueError("the template's first packet is not a static one (STCYCL 0x%x)" % head[0])
    lo, regs, w3 = struct.unpack_from("<QII", R, p + 16)
    return head, lo & ~0x7FFF, w3


def vif_static_packet(strips, tag, lit=False):
    """One static geometry entry's VIF packet. strips: [[vertex]] of at most 40 vertices; a vertex is dict(p=(x, y, z),
    uv=(s, t), rgba=4 bytes (GS units, 0x80 = 1.0), n=(x, y, z) when lit). Unlit (STCYCL 0x103): V4-32 GIFtag @0,
    V3-32 positions @1, STMOD 1, V2-16 ST @2 (x4096), STMOD 0, V4-8 colour @3 (unsigned), MSCNT. Lit (0x104): V3-32
    normals @2 and ST, colour one slot up. uv2=(s, t) on every vertex of a kind-2 surface's packet: the ST UNPACK is
    V4-16 with the second set in the Z/W lanes, as lakeside_water_surf.nmo's ripple surfaces carry it."""
    head, tag_lo, w3 = tag
    cyc = 4 if lit else 3
    two = any("uv2" in v for s in strips for v in s)
    out = bytearray(struct.pack("<3I", (head[0] & ~0xFF) | cyc, head[1], head[2]))
    for s in strips:
        n = len(s)
        if not 3 <= n <= MAX_STATIC_BATCH:
            raise ValueError("a batch has %d vertices" % n)
        out += struct.pack("<I", 0x6C018000) + struct.pack("<QII", tag_lo | n | 1 << 15, 0x412, w3)
        out += struct.pack("<I", 0x68008001 | n << 16)
        for v in s:
            out += struct.pack("<3f", *v["p"])
        if lit:
            out += struct.pack("<I", 0x68008002 | n << 16)
            for v in s:
                out += struct.pack("<3f", *v["n"])
        out += struct.pack("<I", 0x05000001)
        out += struct.pack("<I", (0x6D008000 if two else 0x65008000) | (cyc - 1) | n << 16)
        for v in s:
            uv = [int(round(a * 4096)) for a in tuple(v["uv"]) + (tuple(v["uv2"]) if two else ())]
            if not all(-32768 <= a <= 32767 for a in uv):
                raise ValueError("ST %r is outside the +-8 a 16-bit ST holds" % ((v["uv"], v.get("uv2")),))
            out += struct.pack("<%dh" % len(uv), *uv)
        out += struct.pack("<I", 0x05000000)
        out += struct.pack("<I", 0x6E00C000 | cyc | n << 16)
        for v in s:
            out += bytes(v.get("rgba", STATIC_COLOUR))
        out += struct.pack("<I", 0x17000000)
    out += bytes((-len(out)) % 16)
    return bytes(out)


def encode_nmo_static(template, geometries, surface_src, texture_dims=None, texture_names=None, lit=False, names=None,
                      texture_add=()):
    """A static (non-skinned) model on a static template NMO (its header flags, surface records and texture records
    are kept as encode_nmo keeps a skinned one's). geometries: [dict(surface=i, strips=[[vertex]])], vertices as
    vif_static_packet takes them; texture_add as encode_nmo takes it."""
    c = Xff(template)
    if struct.unpack_from("<I", c.rodata, c.entry + 0x18)[0] & 1:
        raise ValueError("the template NMO is skinned")
    tag = static_tag(template)
    return encode_nmo(template, geometries, surface_src, texture_dims, 1.0, texture_names,
                      packet=lambda strips: vif_static_packet(strips, tag, lit), names=names, texture_add=texture_add)


def decode_nmo_vif(x):
    """[(surface, [strip of dict(p, n, uv, rgba)])] per geometry entry, read as parseVifStrip
    (src/manager/asset/nmo_loader.h) reads a packet: the STCYCL cycle sets the slots (3: position, ST, colour; 4: a
    V3-32 normal in slot 2; 5: skinned), 0x65 / ST-slot 0x6D is ST x 1/4096, 0x6D elsewhere a 16-bit normal, 0x6E the
    colour, MSCNT closes a strip, a zero word ends the packet."""
    c = Xff(x)
    R = c.rodata
    geo, gcnt = struct.unpack_from("<2I", R, c.entry + 0x60)
    out = []
    for gi in range(gcnt):
        size, _lod, surf, _nb, p = struct.unpack_from("<5I", R, geo + 32 * gi)
        end = p + size
        cycle = R[p] if R[p + 3] == 1 and R[p + 2] == 0 else 0
        q = p + 12
        strips, cur = [], {}

        def close():
            if cur.get("p"):
                m = len(cur["p"])
                strips.append([dict(p=cur["p"][i], n=cur["n"][i] if "n" in cur else None,
                                    uv=cur["uv"][i] if "uv" in cur else None,
                                    rgba=cur["c"][i] if "c" in cur else None,
                                    **({"uv2": cur["uv2"][i]} if "uv2" in cur else {})) for i in range(m)])
        while q < end - 3:
            a, b, cnt, d = R[q], R[q + 1], R[q + 2], R[q + 3]
            q += 4
            if d == 0 and a == 0 and b == 0 and cnt == 0:
                break
            if d <= 5 and cnt == 0 and d != 0:
                if d == 1:
                    cycle = a
                continue
            if d == 0x17 and cnt == 0:
                close()
                cur = {}
            elif d == 0x6D and a == (2 if cycle == 3 else 3):
                cur["uv"] = [tuple(v / 4096 for v in struct.unpack_from("<2h", R, q + 8 * i)) for i in range(cnt)]
                cur["uv2"] = [tuple(v / 4096 for v in struct.unpack_from("<2h", R, q + 8 * i + 4)) for i in range(cnt)]
                q += 8 * cnt
            elif d == 0x65:
                cur["uv"] = [tuple(v / 4096 for v in struct.unpack_from("<2h", R, q + 4 * i)) for i in range(cnt)]
                q += 4 * cnt
            elif d == 0x68:
                vals = [struct.unpack_from("<3f", R, q + 12 * i) for i in range(cnt)]
                if a == 1:
                    cur["p"] = vals
                elif a == 2 and cycle >= 4:
                    cur["n"] = vals
                q += 12 * cnt
            elif d == 0x6C:
                q += 16 * cnt
            elif d == 0x6D:
                cur["n"] = [tuple(v / 4096 for v in struct.unpack_from("<3h", R, q + 8 * i)) for i in range(cnt)]
                q += 8 * cnt
            elif d == 0x6E:
                cur["c"] = [bytes(R[q + 4 * i:q + 4 * i + 4]) for i in range(cnt)]
                q += 4 * cnt
        close()
        out.append((surf, strips))
    return out


def decode_nmo_strips(x):
    """[(surface, [strip of (position, normal, uv, [(bone, weight)])])] per geometry entry, read the way
    nmo_loader.h reads a skinned packet."""
    c = Xff(x)
    R = c.rodata
    h = c.entry
    geo, gcnt = struct.unpack_from("<2I", R, h + 0x60)
    out = []
    for gi in range(gcnt):
        size, _lod, surf, _nb, p, _tri, _bat, _ = struct.unpack_from("<8I", R, geo + 32 * gi)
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
            elif cmd == 0x6D and imm & 0xFF == 3:  # ST with a second set (st_unpack)
                cur["uv"] = [tuple(a / 4096 for a in struct.unpack_from("<2h", R, p + 8 * k)) for k in range(num)]
                p += 8 * num
            elif cmd == 0x6D:
                cur["n"] = [tuple(a / 4096 for a in struct.unpack_from("<3h", R, p + 8 * k)) for k in range(num)]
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
                strips.append(list(zip(cur["p"], cur["n"], cur["uv"], cur["s"])))
                cur = {}
        out.append((surf, strips))
    return out


# ------------------------------------------------------------------------------------------ NSO

MAX_HULL_BATCH = 40  # positions per rigid hull batch: OFFSET 0xA1 holds a header and up to 160
MAX_SKIN_HULL_BATCH = 20  # per skinned batch: OFFSET 0x65 holds a header and up to 50 position-weight pairs


def _nso_parts(template):
    """(Xff, packet offset, packet size, header bytes) of an NSO whose packet sits at .rodata 0, its 32-byte header
    after it (the header's +0x10 relocated to the packet)."""
    c = Xff(template)
    R = c.rodata
    pk, size = struct.unpack_from("<2I", R, c.entry + 0x10)
    if R[c.entry:c.entry + 4] != b"NSO\0" or pk != 0 or len(R) - c.entry != 0x20:
        raise ValueError("the template is not an NSO with its packet at .rodata 0 and a 32-byte header after it")
    if not any(r[0] == c.entry + 0x10 and r[1] == 1 for r in c.rel):
        raise ValueError("the template's header +0x10 is not relocated to its packet")
    return c, pk, size, bytes(R[c.entry:])


def nso_packet(template, strips):
    """A shadow hull's VIF packet in the template's form: its FLUSH, STCYCL, BASE and OFFSET, then per strip a
    one-quadword header (0x8000 | n, then the template's GIFtag words: PRIM and REGS of the prisms the shadow-volume
    microcode emits, the last word alternating as the template's) UNPACKed V4-32 to TOPS, n V3-32 positions to TOPS
    + 1 and, skinned (the template's STCYCL CL 2 WL 1, nso/minotaur_A_shadow.nso), n V4-32 weights to TOPS + 2
    interleaved with them (bone + weight in x, y, z as the NMO's skin records, the count in w), MSCALF 0 for the first
    strip and MSCNT after, then FLUSH. strips: [[(x, y, z)]] rigid (nso/fruit_H_shadow.nso) or [[((x, y, z),
    [(bone, weight)])]] skinned, each 3 to MAX_HULL_BATCH (MAX_SKIN_HULL_BATCH) long, wound as the game draws a strip
    (strip_tris)."""
    c, pk, size, hdr = _nso_parts(template)
    skinned = struct.unpack_from("<I", hdr, 8)[0] != 0
    R = c.rodata
    head = struct.unpack_from("<4I", R, pk)
    if head[0] != 0x11000000 or head[1] & 0xFFFF00FF != 0x01000000 | (2 if skinned else 1)             or (head[2] >> 24) != 3 or (head[3] >> 24) != 2:
        raise ValueError("the template packet does not open FLUSH, STCYCL, BASE, OFFSET")
    hw, q = [], pk + 16
    while q < pk + size and len(hw) < 2:  # the first two batch headers: the GIFtag words, the alternation
        w = struct.unpack_from("<I", R, q)[0]
        cmd, num = (w >> 24) & 0x7F, (w >> 16) & 0xFF
        if cmd == 0x6C and num == 1:
            hw.append(struct.unpack_from("<4I", R, q + 4))
        if cmd >= 0x60:
            vn, vl = (cmd >> 2) & 3, cmd & 3
            q += 4 + (((num or 256) * (vn + 1) * (32 >> vl) // 8) + 3) // 4 * 4
        else:
            q += 4
    if len(hw) != 2 or hw[0][1:3] != hw[1][1:3] or any(h[0] & 0xFFFF8000 != 0x8000 for h in hw):
        raise ValueError("the template has not two batches of one GIFtag")
    cap = MAX_SKIN_HULL_BATCH if skinned else MAX_HULL_BATCH
    out = bytearray(struct.pack("<4I", *head))
    for i, s in enumerate(strips):
        n = len(s)
        if not 3 <= n <= cap:
            raise ValueError("a hull strip has %d positions" % n)
        out += struct.pack("<I", 0x6C018000) + struct.pack("<4I", 0x8000 | n, hw[0][1], hw[0][2], hw[i % 2][3])
        out += struct.pack("<I", 0x68008001 | n << 16)
        for v in s:
            out += struct.pack("<3f", *(v[0] if skinned else v))
        if skinned:
            out += struct.pack("<I", 0x6C00C002 | n << 16)
            for _p, sk in s:
                sk = list(sk)[:3]  # in the given order (the game keeps its own; the importer sorts)
                out += struct.pack("<3fI", *([_skin_word(b, w) for b, w in sk] + [0.0] * (3 - len(sk))), len(sk))
        out += struct.pack("<I", 0x15000000 if i == 0 else 0x17000000)
    out += struct.pack("<I", 0x11000000)
    out += bytes((-len(out)) % 16)
    return bytes(out)


def encode_nso(template, strips, name):
    """A shadow hull (.nso) on a template NSO of its kind (rigid or skinned, nso_packet): the template's header and
    container kept, the packet replaced, the header's +0x14 the packet's bytes, the exported header symbol renamed to
    `name` (the file's own name, as the game's: fruit_H_shadow.nso) and moved with the header."""
    c, _pk, _size, hdr = _nso_parts(template)
    pkt = nso_packet(template, strips)
    old = c.entry
    rodata = bytearray(pkt + hdr)
    struct.pack_into("<I", rodata, len(pkt) + 0x14, len(pkt))
    rel = [[r[0] - old + len(pkt) if r[0] >= old else r[0]] + list(r[1:]) for r in c.rel]
    out = bytearray(c.build(rodata, rel, len(pkt)))
    syms = [i for i, s in enumerate(c.symbols) if s["name"] and s["sect"] == 1 and s["addr"] == old]
    if len(syms) != 1:
        raise ValueError("the template does not export its header once")
    struct.pack_into("<I", out, c.w[21] + 16 * syms[0] + 4, len(pkt))
    if c.w[24]:
        struct.pack_into("<I", out, c.w[24] + 4 * syms[0], len(pkt))
    return rename_symbols(bytes(out), {c.symbols[syms[0]]["name"]: name})


def decode_nso(x):
    """A shadow hull's strips as the walk reads its packet: [[(x, y, z)]] per batch (the V3-32 positions after each
    one-quadword header), whether it is skinned, and a skinned one's [[[(bone, weight)]]] (its V4-32 records)."""
    c = Xff(x)
    R = c.rodata
    pk, size = struct.unpack_from("<2I", R, c.entry + 0x10)
    skinned = struct.unpack_from("<I", R, c.entry + 8)[0] != 0
    strips, skins, q = [], [], pk
    while q < pk + size:
        w = struct.unpack_from("<I", R, q)[0]
        cmd, num = (w >> 24) & 0x7F, (w >> 16) & 0xFF
        if cmd >= 0x60:
            n, vn, vl = num or 256, (cmd >> 2) & 3, cmd & 3
            if cmd == 0x6C and n == 1:
                strips.append([])
                skins.append([])
            elif cmd == 0x68:
                strips[-1].extend(struct.unpack_from("<3f", R, q + 4 + 12 * k) for k in range(n))
            elif cmd == 0x6C:
                for k in range(n):
                    f = struct.unpack_from("<3fI", R, q + 4 + 16 * k)
                    skins[-1].append([(int(math.floor(a)), a - math.floor(a)) for a in f[:f[3]]])
            q += 4 + ((n * (vn + 1) * (32 >> vl) // 8) + 3) // 4 * 4
        else:
            q += 4
    return strips, skinned, skins


# ------------------------------------------------------------------------------------------ CLB

def encode_clb(template, groups, attributes, radius):
    """A skinned collision set with every triangle rigid to one node (no dependent surfaces, no
    influences: the form of col/obj_bat_A_coli.clb). groups: one per skeleton node, dict(verts=[(x, y, z)]
    node-local, tris=[dict(v=(a, b, c), edges=[(next surface, next group) or None] x 3, attribute)]);
    an edge's neighbour is a surface of a group, (surface, group) -> stored as group | 0x80000000.
    attributes: [16-byte records]."""
    c = Xff(template)
    ro = Ro()
    placed = []
    for g in groups:
        if not g["tris"]:
            placed.append(None)
            continue
        V = g["verts"]
        ro.align(16)
        va = ro.put(b"".join(struct.pack("<4f", *v, 1.0) for v in V))
        ba = ro.put(bytes(16 * len(g["tris"])))
        for i, t in enumerate(g["tris"]):
            pts = [V[k] for k in t["v"]]
            cen = [sum(p[k] for p in pts) / 3 for k in range(3)]
            struct.pack_into("<4f", ro.b, ba + 16 * i, *cen, max(math.dist(p, cen) for p in pts))
        ro.align(4)
        sa = ro.put(bytes(0x34 * len(g["tris"])))
        for i, t in enumerate(g["tris"]):
            e = []
            for nb in t["edges"]:
                e += [0, 0xFFFFFFFF, -1] if nb is None else [0, nb[0], nb[1] | -0x80000000]
            struct.pack_into("<3I" + "iIi" * 3 + "i", ro.b, sa + 0x34 * i, *t["v"], *e, t.get("attribute", 0))
        lo = [min(v[k] for v in V) for k in range(3)]
        hi = [max(v[k] for v in V) for k in range(3)]
        cen = [(a + b) / 2 for a, b in zip(lo, hi)]
        placed.append((va, ba, sa, cen, max(math.dist(v, cen) for v in V), len(V), len(g["tris"])))
    ro.align(16)
    gt = ro.put(bytes(0x90 * len(groups)))
    after = ro.align(8)
    att = ro.put(b"".join(bytes(a) for a in attributes))
    for i, p in enumerate(placed):
        o = gt + 0x90 * i
        if p is None:
            struct.pack_into("<f", ro.b, o + 0x1C, -1.0)
            struct.pack_into("<f", ro.b, o + 0x5C, -1.0)
            continue
        va, ba, sa, cen, rad, nv, nt = p
        struct.pack_into("<i", ro.b, o, nv)
        struct.pack_into("<i", ro.b, o + 0x10, nt)
        struct.pack_into("<5f", ro.b, o + 0x1C, rad, *cen, 1.0)
        struct.pack_into("<5f", ro.b, o + 0x5C, 0.0, 0.0, 0.0, 0.0, 1.0)
        ro.ptr(o + 0x04, va)
        ro.ptr(o + 0x14, sa)
        ro.ptr(o + 0x18, ba)
        ro.ptr(o + 0x54, sa + 0x34 * nt if sa + 0x34 * nt < gt else gt)
        ro.ptr(o + 0x58, sa)
    hdr = ro.align(4)
    ro.put(bytes(0x48))
    struct.pack_into("<iiiii", ro.b, hdr, 5, len(groups), 0, 0, 0)
    struct.pack_into("<fi", ro.b, hdr + 0x2C, radius, len(attributes))
    ro.ptr(hdr + 0x08, gt)
    ro.ptr(hdr + 0x14, after)
    ro.ptr(hdr + 0x18, after)
    ro.ptr(hdr + 0x34, att)
    return ro.build(c, hdr)


# A ledge on a skinned (full) surface: an edge's first word not 0 (GetCollisionDBEdgeInfoNext3). Retail colossi flag
# with 0xFFFFFFFF (all 362 to 980 flagged edges of minotaur_A, boss_A, kirin_A, buddha_A ..., on both halves, mostly
# on BOSS | SLIP armour); Dormin flags none.
SKINNED_LEDGE = -1


def encode_clb_skinned(template, groups, deps, influences, attributes, radius):
    """A skinned collision set in Dormin's form: triangles whose corners all follow one node are surfaces of
    that node's group; the rest are dependent surfaces whose corners follow their own nodes or are blended
    across several (influences), so a bending joint keeps its triangles joined.
      groups: one per skeleton node, dict(verts=[(x, y, z, w)] node-local, x y z already times w (w = 1 for a
        corner that follows the node alone, the influence's weight otherwise), tris=[dict(v=(a, b, c),
        edges=[link or None] x 3, attribute)], deps=[dependent surface numbers this group owns],
        dep_bounds=[(x, y, z, r)] node-local, one per owned surface)
      deps: [dict(refs=[(group, vertex) or (-1, influence)] x 3, edges, attribute)]
      influences: [[(group, vertex), ...]]: a blended corner is the sum of those transformed vertices
      a link: ("local", surface, group) or ("dep", entry in the owner's list, owner group)
      a surface's optional "ledges": the edge numbers flagged SKINNED_LEDGE
    Edge e runs from corner e to corner e + 1 (GetCollisionEdgePointerOtherSideDBData)."""
    c = Xff(template)
    ro = Ro()

    def edge_words(edges, ledges=()):
        e = []
        for k, nb in enumerate(edges):
            fl = SKINNED_LEDGE if k in ledges else 0
            if nb is None:
                e += [fl, 0xFFFFFFFF, -1]
            elif nb[0] == "local":
                e += [fl, nb[1], nb[2] | -0x80000000]
            else:
                e += [fl, nb[1], nb[2]]
        return e
    placed = []
    for g in groups:
        V = g["verts"]
        if not V:
            placed.append(None)
            continue
        P = [(v[0] / v[3], v[1] / v[3], v[2] / v[3]) for v in V]
        ro.align(16)
        va = ro.put(b"".join(struct.pack("<4f", *v) for v in V))
        ba = ro.put(bytes(16 * len(g["tris"])))
        for i, t in enumerate(g["tris"]):
            pts = [P[k] for k in t["v"]]
            cen = [sum(p[k] for p in pts) / 3 for k in range(3)]
            struct.pack_into("<4f", ro.b, ba + 16 * i, *cen, max(math.dist(p, cen) for p in pts))
        ro.align(4)
        sa = ro.put(bytes(0x34 * len(g["tris"])))
        for i, t in enumerate(g["tris"]):
            struct.pack_into("<3I" + "iIi" * 3 + "i", ro.b, sa + 0x34 * i, *t["v"],
                             *edge_words(t["edges"], t.get("ledges", ())), t.get("attribute", 0))
        dl = ro.put(struct.pack("<%dI" % len(g["deps"]), *g["deps"]))
        ro.align(16)
        db = ro.put(b"".join(struct.pack("<4f", *b) for b in g["dep_bounds"]))
        lo = [min(p[k] for p in P) for k in range(3)]
        hi = [max(p[k] for p in P) for k in range(3)]
        cen = [(a + b) / 2 for a, b in zip(lo, hi)]
        if g["dep_bounds"]:
            dlo = [min(b[k] - b[3] for b in g["dep_bounds"]) for k in range(3)]
            dhi = [max(b[k] + b[3] for b in g["dep_bounds"]) for k in range(3)]
            dcen = [(a + b) / 2 for a, b in zip(dlo, dhi)]
            drad = max(math.dist(b[:3], dcen) + b[3] for b in g["dep_bounds"])
        else:
            dcen, drad = [0.0, 0.0, 0.0], -1.0
        placed.append((va, ba, sa, cen, max(math.dist(p, cen) for p in P), len(V), len(g["tris"]), dl,
                       len(g["deps"]), db, dcen, drad))
    ro.align(4)
    da = ro.put(bytes(0x40 * len(deps)))
    for i, d in enumerate(deps):
        refs = [x for r in d["refs"] for x in r]
        struct.pack_into("<6i" + "iIi" * 3 + "i", ro.b, da + 0x40 * i, *refs,
                         *edge_words(d["edges"], d.get("ledges", ())), d.get("attribute", 0))
    irecs = []
    for inf in influences:
        irecs.append(ro.put(struct.pack("<i", len(inf)) + b"".join(struct.pack("<iI", *r) for r in inf)))
    ro.align(4)
    ia = ro.put(bytes(4 * len(influences)))
    for i, r in enumerate(irecs):
        ro.ptr(ia + 4 * i, r)
    ro.align(16)
    gt = ro.put(bytes(0x90 * len(groups)))
    after = ro.align(8)
    att = ro.put(b"".join(bytes(a) for a in attributes))
    for i, p in enumerate(placed):
        o = gt + 0x90 * i
        if p is None:
            struct.pack_into("<f", ro.b, o + 0x1C, -1.0)
            struct.pack_into("<f", ro.b, o + 0x5C, -1.0)
            continue
        va, ba, sa, cen, rad, nv, nt, dl, nd, db, dcen, drad = p
        struct.pack_into("<i", ro.b, o, nv)
        struct.pack_into("<i", ro.b, o + 0x10, nt)
        struct.pack_into("<5f", ro.b, o + 0x1C, rad, *cen, 1.0)
        struct.pack_into("<i", ro.b, o + 0x50, nd)
        struct.pack_into("<5f", ro.b, o + 0x5C, drad, *dcen, 1.0)
        ro.ptr(o + 0x04, va)
        ro.ptr(o + 0x14, sa)
        ro.ptr(o + 0x18, ba)
        ro.ptr(o + 0x54, dl)
        ro.ptr(o + 0x58, db)
    hdr = ro.align(4)
    ro.put(bytes(0x48))
    struct.pack_into("<iiiii", ro.b, hdr, 5, len(groups), 0, len(influences), len(deps))
    struct.pack_into("<fi", ro.b, hdr + 0x2C, radius, len(attributes))
    ro.ptr(hdr + 0x08, gt)
    ro.ptr(hdr + 0x14, ia if influences else after)
    ro.ptr(hdr + 0x18, da if deps else after)
    ro.ptr(hdr + 0x34, att)
    return ro.build(c, hdr)


def link_edges(tris):
    """Neighbours across shared edges. tris: [(group, surface index, (a, b, c) global vertex keys)]; edge e
    runs from vertex e to vertex e + 1. Returns, per triangle, three (surface, group) or None."""
    owner = {}
    for t, (g, s, v) in enumerate(tris):
        for e in range(3):
            owner.setdefault((v[e], v[(e + 1) % 3]), []).append(t)
    out = []
    for g, s, v in tris:
        row = []
        for e in range(3):
            nb = owner.get((v[(e + 1) % 3], v[e]))
            row.append((tris[nb[0]][1], tris[nb[0]][0]) if nb else None)
        out.append(row)
    return out


# ------------------------------------------------------------------------------------------ static CLB
# The form of every retail static collision with a tree (719 of 719 measured): ONE group, compact (+8 = 1) and short
# (+9 = 1), so surfaces are 0x14 records (u16 attribute index, three u16 vertex indices, three (u16 flag, u16 surface)
# edges), vertices three int16 each and bounds four 16-bit words, all scaled by the group's compress record; the tree
# descriptor (header +0x1C) has +0x10 = 0, so ClipCollisionDirect and collTestSphereCapsuleTree take 8-byte nodes, and
# header word00 = 5 (>= 3) picks the byte-count leaves (clipCollDirectTestLeafU8U24, leafTriListByte).
#   compress  (ox, oy, oz, 0, sx, sy, sz, sw): vertex = q / 32768 * s + o (collGetVertexPoints3Comp), o the box centre,
#             s the half extent x 32768/32767; sw = 2 (sx + sy + sz) scales the bound radius
#   bound     (x, y, z, r): the centroid in the vertex frame, radius (r >> 1) / 32768 * sw
#             (getLayoutClassCollisionIndepSurfBoundary)
#   edge      flag + neighbour surface, or 0x8000 + 0xFFFF for none (GetCollisionDBNext3Direct). A flag of 0x7FFF
#             marks a ledge: charrootdyn_detectCharEdge hangs only from edges whose flag's low 15 bits are not 0
#             (GetCollisionDBEdgeInfoNext3). Retail flags 14,516 edges 0x7FFF, every one on both of its halves, 12,776
#             of them convex, mostly a floor (plane y 1.0) meeting a wall (plane y 0.0); 54,041 other convex right
#             angles stay 0, so a ledge is chosen, not any convex edge (ledge_edges picks them)
#   group     bound = (box centre, farthest vertex); +0x54 / +0x58 point at the group table / surfaces (count 0)
#   header    radius = |group centre| + group radius (the ClipCollisionDirect object gate); +0x14 / +0x18 point at the
#             attribute table (counts 0)
#   tree      (+0 u16 surface ids, +4 u32 leaves: count | first id << 8, +8 nodes, +0xC root, +0x10 = 0)
#   node      (plane f32, word): axis bits 0-1, lo child bits 2-15 (bit 16: a leaf), hi child bits 17-30 (bit 31: a
#             leaf); lo is the side coordinate <= plane, hi the side >= plane
# Leaves (retail): surface ids sorted, leaf data contiguous in leaf order, mostly 8 to 16 surfaces a leaf (max 63).

CLB_LEAF_MAX = 16
ATTR_GRIP = 4  # GRIP, bit 2: checkGeoCollisionStatus takes a surface as gripped when GRIP or BOSS is set and SLIP is not
EDGE_NONE = (0x8000, 0xFFFF)
EDGE_LEDGE = 0x7FFF
LEDGE_TOP_Y, LEDGE_SIDE_Y = 0.7, 0.5


def _r32(v):
    return struct.unpack("<f", struct.pack("<f", v))[0]


def quantise_static(verts):
    """(offset, scale, [int16 x3], [decoded (x, y, z)]) in the compress form."""
    lo = [min(v[k] for v in verts) for k in range(3)]
    hi = [max(v[k] for v in verts) for k in range(3)]
    off = [_r32((a + b) / 2) for a, b in zip(lo, hi)]
    sc = [_r32(max((b - a) / 2, 1e-6) * 32768.0 / 32767.0) for a, b in zip(lo, hi)]
    q, dec = [], []
    for v in verts:
        qi = tuple(max(-32767, min(32767, int(round((v[k] - off[k]) / sc[k] * 32768.0)))) for k in range(3))
        q.append(qi)
        dec.append(tuple(_r32(_r32(qi[k] / 32768.0 * sc[k]) + off[k]) for k in range(3)))
    return off, sc, q, dec


def _tri_box(p, lo, hi, eps):
    """Triangle p against box [lo, hi] (separating axes: box faces, triangle normal, edge crosses)."""
    c = [(a + b) / 2 for a, b in zip(lo, hi)]
    h = [(b - a) / 2 + eps for a, b in zip(lo, hi)]
    v = [[p[i][k] - c[k] for k in range(3)] for i in range(3)]
    for k in range(3):
        if min(x[k] for x in v) > h[k] or max(x[k] for x in v) < -h[k]:
            return False
    e = [[v[(i + 1) % 3][k] - v[i][k] for k in range(3)] for i in range(3)]

    def cross(a, b):
        return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
    axes = [cross(e[0], e[1])]
    for ei in e:
        for k in range(3):
            u = [0.0, 0.0, 0.0]
            u[k] = 1.0
            axes.append(cross(u, ei))
    for a in axes:
        if abs(a[0]) + abs(a[1]) + abs(a[2]) < 1e-12:
            continue
        pr = [sum(a[k] * x[k] for k in range(3)) for x in v]
        r = sum(h[k] * abs(a[k]) for k in range(3))
        if min(pr) > r or max(pr) < -r:
            return False
    return True


def build_bsp(dec, tris, leaf_max=CLB_LEAF_MAX, max_depth=40):
    """An axis-aligned BSP over the decoded triangles: (nodes [(plane, axis, lo, lo_leaf, hi, hi_leaf)], root, leaves
    [[surface ids]]). A surface goes into every leaf whose cell its triangle touches, so a walker that clips the
    segment at each plane meets every surface the segment can hit. Planes are stored as f32 and cells use that value."""
    pts = [[dec[i] for i in t[:3]] for t in tris]
    lo = [min(v[k] for v in dec) for k in range(3)]
    hi = [max(v[k] for v in dec) for k in range(3)]
    size = max(b - a for a, b in zip(lo, hi)) or 1.0
    eps = size * 1e-5
    nodes, leaves = [], []

    def leaf(ids):
        if len(ids) > 255:
            raise ValueError("a leaf holds %d surfaces (255 at most)" % len(ids))
        leaves.append(sorted(ids))
        return len(leaves) - 1

    def split_ids(ids, clo, chi):
        return [i for i in ids if _tri_box(pts[i], clo, chi, eps)]

    def make(ids, clo, chi, depth):
        if len(ids) <= leaf_max or depth >= max_depth:
            return True, leaf(ids)
        ext = [b - a for a, b in zip(clo, chi)]
        best = None
        for ax in sorted(range(3), key=lambda k: -ext[k]):
            if ext[ax] <= eps * 4:
                continue
            cs = sorted(sum(p[ax] for p in pts[i]) / 3 for i in ids)
            for cand in (cs[len(cs) // 2], (clo[ax] + chi[ax]) / 2):
                pl = _r32(min(max(cand, clo[ax] + ext[ax] * 0.05), chi[ax] - ext[ax] * 0.05))
                a_hi = list(chi)
                a_hi[ax] = pl
                b_lo = list(clo)
                b_lo[ax] = pl
                la, lb = split_ids(ids, clo, a_hi), split_ids(ids, b_lo, chi)
                cost = max(len(la), len(lb)) + 0.25 * (len(la) + len(lb) - len(ids))
                if max(len(la), len(lb)) < len(ids) and (best is None or cost < best[0]):
                    best = (cost, ax, pl, la, lb, a_hi, b_lo)
            if best is not None:
                break
        if best is None:
            return True, leaf(ids)
        _, ax, pl, la, lb, a_hi, b_lo = best
        me = len(nodes)
        nodes.append(None)
        l_leaf, l_idx = make(la, clo, a_hi, depth + 1)
        h_leaf, h_idx = make(lb, b_lo, chi, depth + 1)
        nodes[me] = (pl, ax, l_idx, l_leaf, h_idx, h_leaf)
        return False, me

    is_leaf, root = make(list(range(len(tris))), lo, hi, 0)
    if is_leaf:  # the walkers start at a node: one plane through the middle, the same surfaces both sides
        ext = [b - a for a, b in zip(lo, hi)]
        ax = max(range(3), key=lambda k: ext[k])
        nodes.append((_r32((lo[ax] + hi[ax]) / 2), ax, root, True, leaf(leaves[root]), True))
        root = len(nodes) - 1
    if len(nodes) >= 1 << 14 or len(leaves) >= 1 << 14:
        raise ValueError("the tree has %d nodes and %d leaves (16383 at most)" % (len(nodes), len(leaves)))
    return nodes, root, leaves


def _unit_normal(verts, t):
    a, b, c = (verts[k] for k in t[:3])
    u = [b[k] - a[k] for k in range(3)]
    v = [c[k] - a[k] for k in range(3)]
    n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
    ln = math.sqrt(sum(x * x for x in n)) or 1.0
    return [x / ln for x in n]


def ledge_edges(verts, tris, links, allow=None):
    """The edges to flag as ledges: (triangle, edge) pairs, both halves of each. An edge is a ledge when it is
    convex, one side is a top (plane y >= LEDGE_TOP_Y) and the other a side (plane y <= LEDGE_SIDE_Y), as retail's
    flagged edges mostly are; allow(triangle) false on either side leaves it out (noledge)."""
    ns = [_unit_normal(verts, t) for t in tris]
    out = set()
    for i, t in enumerate(tris):
        for e in range(3):
            nb = links[i][e]
            if nb is None:
                continue
            j = nb[0]
            if allow is not None and not (allow(i) and allow(j)):
                continue
            far = [k for k in tris[j][:3] if k not in (t[e], t[(e + 1) % 3])]
            if not far:
                continue
            a = verts[t[0]]
            o = verts[far[0]]
            if sum(ns[i][k] * (o[k] - a[k]) for k in range(3)) >= -1e-5:  # the far corner in front: not convex
                continue
            ys = sorted((ns[i][1], ns[j][1]))
            if ys[1] >= LEDGE_TOP_Y and ys[0] <= LEDGE_SIDE_Y:
                out.add((i, e))
    return out


def encode_clb_static(template, verts, tris, attributes, leaf_max=CLB_LEAF_MAX, info=None, ledges=()):
    """A static collision in the retail tree form (see above). verts: [(x, y, z)] model space; tris: [(a, b, c,
    attribute index)] with outward winding cross(b - a, c - a); attributes: [64-bit attribute words] (the table the
    surfaces index, 16 bytes each). Edges are linked across shared edges (link_edges). ledges: (triangle, edge) pairs
    flagged EDGE_LEDGE, with their other halves (ledge_edges picks them). info, a dict, receives counts."""
    if len(verts) > 0xFFFF or len(tris) > 0xFFFF:
        raise ValueError("%d vertices, %d triangles: 65535 at most" % (len(verts), len(tris)))
    c = Xff(template)
    off, sc, q, dec = quantise_static(verts)
    sw = _r32(2 * (sc[0] + sc[1] + sc[2]))
    links = link_edges([(0, i, tuple(t[:3])) for i, t in enumerate(tris)])
    flagged = set()
    for i, e in ledges:
        nb = links[i][e]
        if nb is None:
            raise ValueError("triangle %d edge %d: a ledge needs a surface on both sides" % (i, e))
        t, u = tris[i], tris[nb[0]]
        k = [m for m in range(3) if (u[m], u[(m + 1) % 3]) == (t[(e + 1) % 3], t[e])][0]
        flagged |= {(i, e), (nb[0], k)}
    nodes, root, leaves = build_bsp(dec, tris, leaf_max)
    ro = Ro()
    ro.align(16)
    comp = ro.put(struct.pack("<8f", off[0], off[1], off[2], 0.0, sc[0], sc[1], sc[2], sw))
    va = ro.put(b"".join(struct.pack("<3h", *v) for v in q))
    ro.align(2)
    ba = ro.put(bytes(8 * len(tris)))
    for i, t in enumerate(tris):
        p = [dec[k] for k in t[:3]]
        cen = [sum(x[k] for x in p) / 3 for k in range(3)]
        cq = [max(-32767, min(32767, int(round((cen[k] - off[k]) / sc[k] * 32768.0)))) for k in range(3)]
        cd = [_r32(cq[k] / 32768.0 * sc[k]) + off[k] for k in range(3)]
        r = max(math.dist(x, cd) for x in p)
        rq = min(0xFFFF, int(math.ceil(r / sw * 65536.0)) + 2)
        struct.pack_into("<3hH", ro.b, ba + 8 * i, *cq, rq)
    ro.align(4)
    sa = ro.put(bytes(0x14 * len(tris)))
    for i, t in enumerate(tris):
        e = []
        for k, nb in enumerate(links[i]):
            e += list(EDGE_NONE) if nb is None else [EDGE_LEDGE if (i, k) in flagged else 0, nb[0]]
        struct.pack_into("<10H", ro.b, sa + 0x14 * i, t[3], *t[:3], *e)
    ro.align(4)
    gt = ro.put(bytes(0x90))
    gcen = off
    grad = _r32(max(math.dist(v, gcen) for v in dec))
    struct.pack_into("<iIBBHIiII5f", ro.b, gt, len(verts), 0, 1, 1, 0, 0, len(tris), 0, 0, grad, *gcen, 1.0)
    struct.pack_into("<f", ro.b, gt + 0x6C, 1.0)
    ro.ptr(gt + 0x04, va)
    ro.ptr(gt + 0x0C, comp)
    ro.ptr(gt + 0x14, sa)
    ro.ptr(gt + 0x18, ba)
    ro.ptr(gt + 0x54, gt)
    ro.ptr(gt + 0x58, sa)
    ro.align(8)
    att = ro.put(b"".join(struct.pack("<QII", w, 0, 0) for w in attributes))
    ld = ro.put(b"".join(struct.pack("<%dH" % len(l), *l) for l in leaves))
    ro.align(4)
    lv = ro.put(bytes(4 * len(leaves)))
    first = 0
    for i, l in enumerate(leaves):
        if first >= 1 << 24:
            raise ValueError("leaf data past 24 bits")
        struct.pack_into("<I", ro.b, lv + 4 * i, len(l) | first << 8)
        first += len(l)
    nd = ro.put(bytes(8 * len(nodes)))
    depth = {}
    for i, (pl, ax, a, al_, b, bl) in enumerate(nodes):
        struct.pack_into("<fI", ro.b, nd + 8 * i, pl, ax | a << 2 | int(al_) << 16 | b << 17 | int(bl) << 31)
    tree = ro.put(bytes(32))
    struct.pack_into("<i", ro.b, tree + 0xC, root)
    ro.ptr(tree + 0, ld)
    ro.ptr(tree + 4, lv)
    ro.ptr(tree + 8, nd)
    hdr = ro.align(16)
    ro.put(bytes(0x48))
    hrad = _r32(math.sqrt(sum(x * x for x in gcen)) + grad)
    struct.pack_into("<iiIiiII", ro.b, hdr, 5, 1, 0, 0, 0, 0, 0)
    struct.pack_into("<fi", ro.b, hdr + 0x2C, hrad, len(attributes))
    ro.ptr(hdr + 0x08, gt)
    ro.ptr(hdr + 0x14, att)
    ro.ptr(hdr + 0x18, att)
    ro.ptr(hdr + 0x1C, tree)
    ro.ptr(hdr + 0x34, att)
    if info is not None:

        def dep(i, d):
            pl, ax, a, al_, b, bl = nodes[i]
            return max(d + 1 if al_ else dep(a, d + 1), d + 1 if bl else dep(b, d + 1))
        info.update(triangles=len(tris), vertices=len(verts), leaves=len(leaves), nodes=len(nodes),
                    depth=dep(root, 0), max_leaf=max(map(len, leaves)), leaf_refs=sum(map(len, leaves)),
                    open_edges=sum(1 for row in links for e in row if e is None), ledges=len(flagged) // 2)
    out = ro.build(c, hdr)
    if info is not None:
        info["bytes"] = len(out)
    return out


def decode_clb_static(x):
    """A tree-form static CLB read as the game reads it: decoded vertices, surfaces (attribute index, three vertices,
    three (flag, neighbour) edges), bounds (x, y, z, r), attribute words, the plane of each surface as
    collTestSphereCapsuleTree's cache holds it, and the tree arrays."""
    c = Xff(x)
    R = c.rodata
    h = c.entry
    w00, gc, gp = struct.unpack_from("<iiI", R, h)
    tree, = struct.unpack_from("<I", R, h + 0x1C)
    ac, at = struct.unpack_from("<iI", R, h + 0x30)
    nv, vp, compact, short = struct.unpack_from("<iIBB", R, gp)
    comp, ns, sp, bp = struct.unpack_from("<IiII", R, gp + 0xC)
    if gc != 1 or not (compact and short) or not tree:
        raise ValueError("not the static tree form (groups %d, compact %d, short %d, tree 0x%x)" % (gc, compact, short,
                                                                                                    tree))
    off = struct.unpack_from("<4f", R, comp)
    sc = struct.unpack_from("<4f", R, comp + 16)
    V = []
    for i in range(nv):
        qv = struct.unpack_from("<3h", R, vp + 6 * i)
        V.append(tuple(qv[k] / 32768.0 * sc[k] + off[k] for k in range(3)))
    S = [struct.unpack_from("<10H", R, sp + 0x14 * i) for i in range(ns)]
    B = []
    for i in range(ns):
        bx = struct.unpack_from("<3hH", R, bp + 8 * i)
        B.append(tuple(bx[k] / 32768.0 * sc[k] + off[k] for k in range(3)) + ((bx[3] >> 1) / 32768.0 * sc[3],))
    P = []
    for s in S:
        v0, v1, v2 = (V[k] for k in s[1:4])
        e0 = [v0[k] - v1[k] for k in range(3)]
        e1 = [v1[k] - v2[k] for k in range(3)]
        n = [e0[1] * e1[2] - e1[1] * e0[2], e0[2] * e1[0] - e1[2] * e0[0], e0[0] * e1[1] - e1[0] * e0[1]]
        ln = math.sqrt(sum(a * a for a in n)) or 1.0
        n = [a / ln for a in n]
        P.append((n[0], n[1], n[2], -sum(n[k] * v0[k] for k in range(3))))
    A = [struct.unpack_from("<Q", R, at + 16 * i)[0] for i in range(ac)]
    T = struct.unpack_from("<IIIii", R, tree)
    return dict(R=R, word00=w00, V=V, S=S, B=B, P=P, A=A, T=T, scale=sc, offset=off)


# --- the game's walkers over the 8-byte node tree, line for line (scale 1, identity node matrices).

def _seg_tri(d, s, a, b):
    """Stand-in for ClipCollisionDB's surface test: the segment a->b crossing surface s from its front (start at or
    in front of the plane, end at or behind it), inside the triangle. -> the hit point or None."""
    pl = d["P"][s]
    sa = sum(pl[k] * a[k] for k in range(3)) + pl[3]
    sb = sum(pl[k] * b[k] for k in range(3)) + pl[3]
    if sa < 0.0 or 0.0 < sb or sa == sb:
        return None
    t = sa / (sa - sb)
    p = [a[k] + (b[k] - a[k]) * t for k in range(3)]
    v = [d["V"][k] for k in d["S"][s][1:4]]
    for i in range(3):
        e = [v[(i + 1) % 3][k] - v[i][k] for k in range(3)]
        w = [p[k] - v[i][k] for k in range(3)]
        cr = [e[1] * w[2] - e[2] * w[1], e[2] * w[0] - e[0] * w[2], e[0] * w[1] - e[1] * w[0]]
        if sum(cr[k] * pl[k] for k in range(3)) < -1e-7:
            return None
    return p


def _split(x, y, t):
    """The walkers' VU0 lerp: dst.xyz = x * t + y * (1 - t)."""
    return [x[k] * t + y[k] * (1.0 - t) for k in range(3)]


class SegmentQuery:
    """ClipCollisionDirect's tree path for one object (clip_collision_direct_dispatch.h): the 8-byte node walk
    (clipCollDirectTraverseBspU8U24 and its two visitors, clip_collision_direct_bsp_u8u24.h) and the byte-count leaf
    (clipCollDirectTestLeafU8U24, gamecore/player/clip_coll_direct_leaf_tests.h), config 0 (forward test only)."""

    def __init__(self, d, a, b):
        self.d, self.R = d, d["R"]
        self.ld, self.lv, self.nd, self.root, self.wide = d["T"]
        self.pos, self.ray = list(a), list(b)
        self.depth = math.dist(a, b)
        self.dir = [(b[k] - a[k]) / (self.depth or 1.0) for k in range(3)]
        self.out = None  # (surface, hit point)
        self.leaves_visited = 0

    def run(self):
        node = self.nd + 8 * self.root
        return self.traverse(self.pos, self.ray, node)

    def word(self, node):
        return struct.unpack_from("<fI", self.R, node)

    def traverse(self, segA, segB, node):  # clipCollDirectTraverseBspU8U24
        axis = self.word(node)[1] & 3
        if segB[axis] <= segA[axis]:
            r = self.visit_hi(segA, segB, node)
            if r == 0:
                r = self.visit_lo(segA, segB, node)
        else:
            r = self.visit_lo(segA, segB, node)
            if r == 0:
                r = self.visit_hi(segA, segB, node)
        return 1 if r else 0

    def visit_lo(self, segA, segB, node):  # clipCollDirectVisitLoBspU8U24
        plane, word = self.word(node)
        axis = word & 3
        p = plane
        a, b = segA[axis], segB[axis]
        aLo, bLo = a <= p, b <= p
        if not aLo and not bLo:
            return 0
        lo = (word >> 2) & 0x3FFF
        if (word >> 16) & 1:
            return self.leaf(segA, segB, lo)
        child = self.nd + lo * 8
        if not aLo:
            return self.traverse(_split(segA, segB, (p - b) / (a - b)), segB, child)
        if not bLo:
            return self.traverse(segA, _split(segB, segA, (p - a) / (b - a)), child)
        return self.traverse(segA, segB, child)

    def visit_hi(self, segA, segB, node):  # clipCollDirectVisitHiBspU8U24
        plane, word = self.word(node)
        axis = word & 3
        p = plane
        a, b = segA[axis], segB[axis]
        aHi, bHi = p <= a, p <= b
        if not aHi and not bHi:
            return 0
        hi = (word >> 17) & 0x3FFF
        if word >> 31:
            return self.leaf(segA, segB, hi)
        child = self.nd + hi * 8
        if not aHi:
            return self.traverse(_split(segB, segA, (p - a) / (b - a)), segB, child)
        if not bHi:
            return self.traverse(segA, _split(segA, segB, (p - b) / (a - b)), child)
        return self.traverse(segA, segB, child)

    def leaf(self, segA, segB, idx):  # clipCollDirectTestLeafU8U24
        self.leaves_visited += 1
        w = struct.unpack_from("<I", self.R, self.lv + 4 * idx)[0]
        entryOff, count = w >> 8, w & 0xFF
        if count == 0:
            return 0
        clipA, clipB = list(segA), list(segB)
        hit = 0
        for i in range(count):
            s = struct.unpack_from("<H", self.R, self.ld + 2 * (entryOff + i))[0]
            bx = self.d["B"][s]
            rad = bx[3]
            rel = [bx[k] - self.pos[k] for k in range(3)]
            lz = sum(rel[k] * self.dir[k] for k in range(3))
            lr2 = sum(r * r for r in rel) - lz * lz
            if not lr2 < rad * rad:
                continue
            if not (-rad < lz < self.depth + rad):
                continue
            p = _seg_tri(self.d, s, clipA, clipB)
            if p is None:
                continue
            self.out = (s, p)
            clipB = p
            hit = 1
        return hit


def segment_brute(d, a, b):
    """Every surface tested over the whole segment: the nearest hit (surface, point) or None."""
    best = None
    for s in range(len(d["S"])):
        p = _seg_tri(d, s, a, b)
        if p is not None:
            t = math.dist(a, p)
            if best is None or t < best[0]:
                best = (t, s, p)
    return None if best is None else best[1:]


def _sphere_surface(d, s, c, r):
    """leafTriListByte's surface test: bound sphere within reach, then |signed plane distance| < r."""
    bx = d["B"][s]
    if not sum((bx[k] - c[k]) ** 2 for k in range(3)) < (bx[3] + r) ** 2:
        return False
    pl = d["P"][s]
    return abs(sum(pl[k] * c[k] for k in range(3)) + pl[3]) < r


def sphere_tree(d, c, r):
    """collTestSphereCapsuleTree's 8-byte root and walkNodes8 (coll_test_sphere_capsule.h) with leafTriListByte:
    the surfaces a sphere query collects (each once: CheckCollisionFinderExistData)."""
    R = d["R"]
    ld, lv, nd, root, wide = d["T"]
    found = []
    sphere = list(c) + [r]

    def leaf(idx):
        w = struct.unpack_from("<I", R, lv + 4 * idx)[0]
        for k in range(w & 0xFF):
            s = struct.unpack_from("<H", R, ld + 2 * ((w >> 8) + k))[0]
            if _sphere_surface(d, s, c, r) and s not in found:
                found.append(s)

    def walk(idx):  # walkNodes8
        while True:
            rad = sphere[3]
            f1, packed = struct.unpack_from("<fI", R, nd + 8 * idx)
            cc = sphere[packed & 3]
            if cc <= f1 + rad:
                li = (packed >> 2) & 0x3FFF
                if (packed >> 16) & 1:
                    leaf(li)
                else:
                    walk(li)
            if not f1 - rad <= cc:
                return
            ri = (packed >> 17) & 0x3FFF
            if packed < 0x80000000:
                idx = ri
                continue
            leaf(ri)
            return

    f1, packed = struct.unpack_from("<fI", R, nd + 8 * root)  # the root, inline in collTestSphereCapsuleTree
    cc = sphere[packed & 3]
    if cc <= f1 + r:
        li = (packed >> 2) & 0x3FFF
        leaf(li) if (packed >> 16) & 1 else walk(li)
    if f1 - r <= cc:
        ri = (packed >> 17) & 0x3FFF
        leaf(ri) if packed >= 0x80000000 else walk(ri)
    return found


def _tri_dist(p, a, b, c):
    """Distance from point p to triangle abc."""
    def sub(u, v):
        return [u[k] - v[k] for k in range(3)]

    def dot(u, v):
        return sum(u[k] * v[k] for k in range(3))
    ab, ac, ap = sub(b, a), sub(c, a), sub(p, a)
    d1, d2 = dot(ab, ap), dot(ac, ap)
    if d1 <= 0 and d2 <= 0:
        return math.dist(p, a)
    bp = sub(p, b)
    d3, d4 = dot(ab, bp), dot(ac, bp)
    if d3 >= 0 and d4 <= d3:
        return math.dist(p, b)
    vc = d1 * d4 - d3 * d2
    if vc <= 0 and d1 >= 0 and d3 <= 0:
        t = d1 / (d1 - d3)
        return math.dist(p, [a[k] + ab[k] * t for k in range(3)])
    cp = sub(p, c)
    d5, d6 = dot(ab, cp), dot(ac, cp)
    if d6 >= 0 and d5 <= d6:
        return math.dist(p, c)
    vb = d5 * d2 - d1 * d6
    if vb <= 0 and d2 >= 0 and d6 <= 0:
        t = d2 / (d2 - d6)
        return math.dist(p, [a[k] + ac[k] * t for k in range(3)])
    va = d3 * d6 - d5 * d4
    if va <= 0 and (d4 - d3) >= 0 and (d5 - d6) >= 0:
        t = (d4 - d3) / ((d4 - d3) + (d5 - d6))
        return math.dist(p, [b[k] + (c[k] - b[k]) * t for k in range(3)])
    den = 1.0 / (va + vb + vc)
    v, w = vb * den, vc * den
    return math.dist(p, [a[k] + ab[k] * v + ac[k] * w for k in range(3)])


def sphere_brute(d, c, r):
    """The surfaces a sphere touches (triangle within r of the centre) that the leaf test accepts: every one must be
    in what the tree walk collects."""
    return [s for s in range(len(d["S"])) if _sphere_surface(d, s, c, r)
            and _tri_dist(c, *(d["V"][k] for k in d["S"][s][1:4])) < r]


def check_static_clb(x, n=400, seed=1, misses=None):
    """The walkers against brute force on random segments and spheres in the file's box. -> dict(segments, exist (the
    walk finds a hit exactly when some surface is hit), hits, nearest (the walk's hit is the nearest one), spheres,
    sphere_ok (every surface a sphere touches is collected), leaves (mean leaves a segment visits)).
    A leaf is tested over the segment its PARENT node clipped (the visitors call the leaf before clipping at its own
    plane) and the first leaf in walk order with a hit ends the walk, so on retail files too the hit is not always the
    nearest; that it exists exactly when brute force finds one is what a correct tree guarantees."""
    import random
    d = decode_clb_static(x)
    rnd = random.Random(seed)
    lo = [min(v[k] for v in d["V"]) for k in range(3)]
    hi = [max(v[k] for v in d["V"]) for k in range(3)]
    pad = [(b - a) * 0.1 + 0.5 for a, b in zip(lo, hi)]

    def pt():
        return [rnd.uniform(lo[k] - pad[k], hi[k] + pad[k]) for k in range(3)]

    def near_surface():
        s = d["S"][rnd.randrange(len(d["S"]))]
        u, v = rnd.random(), rnd.random()
        if u + v > 1:
            u, v = 1 - u, 1 - v
        a, b, cc = (d["V"][k] for k in s[1:4])
        return [a[k] + (b[k] - a[k]) * u + (cc[k] - a[k]) * v for k in range(3)]
    exist = nearest = hits = leaves = 0
    for i in range(n):
        if i % 2:  # aimed through a surface point, so about half the segments hit
            m = near_surface()
            a = pt()
            b = [m[k] + (m[k] - a[k]) * rnd.uniform(0.05, 1.0) for k in range(3)]
        else:
            a, b = pt(), pt()
        q = SegmentQuery(d, a, b)
        q.run()
        bf = segment_brute(d, a, b)
        leaves += q.leaves_visited
        exist += (bf is None) == (q.out is None)
        if bf is not None:
            hits += 1
            near = q.out is not None and (q.out[0] == bf[0] or abs(math.dist(a, q.out[1]) - math.dist(a, bf[1])) < 1e-4)
            nearest += near
            if not near and misses is not None:
                misses.append((a, b, q.out, bf))
    sph_ok = 0
    ext = max(b - a for a, b in zip(lo, hi))
    for i in range(n):
        cpos = near_surface() if i % 2 else pt()
        r = rnd.uniform(0.2, 0.05 * ext + 1.0)
        sph_ok += set(sphere_brute(d, cpos, r)) <= set(sphere_tree(d, cpos, r))
    return dict(segments=n, exist=exist, hits=hits, nearest=nearest, spheres=n, sphere_ok=sph_ok,
                leaves=leaves / n)


# ------------------------------------------------------------------------------------------ self-test

def _template(ext):
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    sub = {".nmo": "nmo/dormin_A.nmo", ".skb": "skel/dormin_A.skb", ".anb": "anim/dormin_A_add_tentacle.anb",
           ".clb": "col/dormin_A_coli.clb", ".nto": "nto/hn_dormin_noise_bleu_C.nto"}[ext]
    p = os.path.join(here, "mods_examples", "dormin_assets", "groups", "dormin", "files", sub)
    return open(p, "rb").read() if os.path.exists(p) else None


def self_test():
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import write_mod_assets as W
    ok = True

    def check(name, cond, detail=""):
        nonlocal ok
        ok = ok and cond
        print("%s %s %s" % ("ok  " if cond else "FAIL", name, detail))

    if not all(_template(e) for e in (".nmo", ".skb", ".anb", ".clb", ".nto")):
        print("SELFTEST_VERDICT: UNMEASURED (mods_examples/dormin_assets templates absent -- NOT a pass)")
        return 3
    # SKB: a 3-node chain plus a second root.
    bones = [dict(name="Root", parent=-1, t=(0, 0, 0), q=(0, 0, 0, 1)),
             dict(name="A", parent=0, t=(0, 1, 0), q=(0, 0, 0.6, 0.8)),
             dict(name="B", parent=1, t=(0, 2, 0), q=(0, 0, 0, 1)),
             dict(name="C", parent=-1, t=(1, 0, 0), q=(0, 0, 0, 1))]
    x = encode_skb(_template(".skb"), bones, (0, 5, 0), [dict(name="OptBone_cam_base", parent=0, t=(0, 1, 2),
                                                               q=(0, 1, 0, 0))])
    p = W.parse(x, ".skb")
    recs = next(b for b in p["blocks"] if b["kind"] == "skb_bone")["recs"]
    check("skb parses with the 6a schema", [r["parent"] for r in recs] == [-1, 0, 1, -1]
          and [r["child"] for r in recs] == [1, 2, -1, -1] and recs[0]["sibling"] == 3, "")
    check("skb round-trips through write_mod_assets", W.roundtrip(x, ".skb")[0])
    # ANB: one constant and one animated track.
    keys = [(math.sin(f / 10) * 0.3, 0.1, -0.2) for f in range(31)]
    keys = [(a, b, cc, math.sqrt(1 - a * a - b * b - cc * cc)) for a, b, cc in keys]
    x = encode_anb(_template(".anb"), [(0, 0, 0, 1), keys], 31)
    frames, dec = decode_anb(x)
    err = max(max(abs(a - b) for a, b in zip(q, k)) for q, k in zip(dec[1][1], keys))
    check("anb decodes to its keys", frames == 31 and dec[0][0] == 0 and dec[1][0] == 12 and err < 1e-4,
          "max error %.2e" % err)
    check("anb round-trips through write_mod_assets", W.roundtrip(x, ".anb")[0])
    # NTO
    idx = bytes((i * 7) & 0xFF for i in range(64 * 64))
    pal = [(i, 255 - i, i // 2, 0x80) for i in range(256)]
    x = encode_nto(_template(".nto"), 64, 64, idx, pal)
    R = Xff(x).rodata
    hdr = struct.unpack_from("<12I", R, 0)
    clut = R[hdr[6]:hdr[6] + 1024]
    unsw = [clut[4 * _csm1(i):4 * _csm1(i) + 4] for i in range(256)]
    check("nto header, pixels and CLUT", hdr[7] & 0xFF == 0x13 and R[hdr[5]:hdr[6]] == idx
          and all(bytes(pal[i]) == unsw[i] for i in range(256)))
    check("nto round-trips through write_mod_assets", W.roundtrip(x, ".nto")[0])
    # NMO: a fan of 30 triangles as strips of up to 20.
    vs = [dict(p=(math.cos(i / 5), math.sin(i / 5), i * 0.1), n=(0, 0, 1), uv=(i / 40, 0.5), skin=[(i % 4, 1.0)])
          for i in range(40)]
    strips = [vs[0:20], vs[18:38], vs[36:40]]
    x = encode_nmo(_template(".nmo"), [dict(surface=0, strips=strips)], [2])
    dec = decode_nmo_strips(x)
    same = len(dec) == 1 and [len(s) for s in dec[0][1]] == [20, 20, 4] and all(
        abs(a[0][0] - b["p"][0]) < 1e-6 and a[3][0][0] == b["skin"][0][0] and abs(a[2][0] - b["uv"][0]) < 1e-3
        for sa, sb in zip(dec[0][1], strips) for a, b in zip(sa, sb))
    check("nmo strips decode to their vertices", same)
    check("nmo round-trips through write_mod_assets", W.roundtrip(x, ".nmo")[0])
    # A second UV set: V4-16 ST in slot 3, a kind-2 record with the second slot; without one the packet is unchanged.
    s2 = [[dict(v, uv2=(v["uv"][0] * 4, 0.25)) for v in s] for s in strips]
    x2 = encode_nmo(_template(".nmo"), [dict(surface=0, strips=s2)], [dict(src=2, texture2=0)])
    x2c = Xff(x2)
    r2 = struct.unpack_from("<I", x2c.rodata, x2c.entry + 0x50)[0]
    pk = vif_skinned_packet(s2)
    lanes = struct.unpack_from("<4h", pk, pk.index(struct.pack("<I", 0x6D148003)) + 4)
    check("a second uv set rides the st slot's z/w lanes of a kind-2 surface",
          decode_nmo_strips(x2) == dec and struct.unpack_from("<I", x2c.rodata, r2 + 0x1C)[0] == 2
          and struct.unpack_from("<i", x2c.rodata, r2 + 0x3C)[0] == 0 and lanes == (0, 2048, 0, 1024)
          and struct.pack("<I", 0x6D148003) not in vif_skinned_packet(strips) and W.roundtrip(x2, ".nmo")[0])
    # Texture names: the NMO's record and import and the NTO's export renamed together.
    x = encode_nmo(_template(".nmo"), [dict(surface=0, strips=strips)], [2], texture_names={2: "mod_test_texture"})
    t = encode_nto(_template(".nto"), 64, 64, idx, pal, name="mod_test_texture")
    xn, tn = Xff(x), Xff(t)
    imports = [xn.symbols[r[1]]["name"] for r in xn.rel if r[1] > 1]
    check("texture renamed in the nmo import and the nto export", "mod_test_texture" in imports
          and [s["name"] for s in tn.symbols if s["name"]] == ["mod_test_texture"]
          and decode_nmo_strips(x) == dec and W.roundtrip(x, ".nmo")[0] and W.roundtrip(t, ".nto")[0])
    # A texture record past the template's: its own import symbol, in the import list, and a surface drawing it.
    x = encode_nmo(_template(".nmo"), [dict(surface=0, strips=strips), dict(surface=1, strips=strips)],
                   [2, dict(src=2, texture=3)], texture_add=[dict(src=2, name="mod_test_added", dims=(32, 32))])
    xa = Xff(x)
    wa = struct.unpack_from("<28I", x, 0)
    ta_off, ta_n = struct.unpack_from("<2I", xa.rodata, xa.entry + 0x40)
    sa_off = struct.unpack_from("<I", xa.rodata, xa.entry + 0x50)[0]
    rec3 = [xa.symbols[r[1]]["name"] for r in xa.rel if r[0] == ta_off + 32 * 3 + 0x10]
    check("an added texture record imports its own symbol", ta_n == 4 and rec3 == ["mod_test_added"]
          and struct.unpack_from("<HH", xa.rodata, ta_off + 32 * 3 + 0x1C) == (32, 32)
          and struct.unpack_from("<I", xa.rodata, ta_off + 32 * 3 + 0x18)[0] & 0xFFFF == 3
          and len(xa.symbols) - 1 in struct.unpack_from("<%dI" % ((wa[21] - wa[20]) // 4), x, wa[20])
          and struct.unpack_from("<i", xa.rodata, sa_off + 288 + 0x2C)[0] == 3
          and W.roundtrip(x, ".nmo")[0], "%d records, record 3 imports %s" % (ta_n, rec3))
    o = _template(".nto")
    check("a rename back gives the template", rename_symbols(rename_symbols(o, {"hn_dormin_noise_bleu_C": "a_b"}),
                                                             {"a_b": "hn_dormin_noise_bleu_C"}) == o)
    # CLB: two groups, a quad split across them.
    verts = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    tris = [(0, 0, (0, 1, 2)), (1, 0, (0, 2, 3))]
    edges = link_edges(tris)
    check("edge links pair the shared edge", edges[0][2] == (0, 1) and edges[1][0] == (0, 0)
          and edges[0][0] is None)
    groups = [dict(verts=verts, tris=[dict(v=(0, 1, 2), edges=edges[0])]),
              dict(verts=verts, tris=[dict(v=(0, 2, 3), edges=edges[1])]), dict(verts=[], tris=[])]
    x = encode_clb(_template(".clb"), groups, [struct.pack("<4I", 9, 0, 0, 0)], 2.0)
    p = W.parse(x, ".clb")
    g = next(b for b in p["blocks"] if b["kind"] == "clb_group")["recs"]
    check("clb parses with the 6a schema", [r["surface_count"] for r in g] == [1, 1, 0] and g[2]["radius"] == -1.0)
    check("clb round-trips through write_mod_assets", W.roundtrip(x, ".clb")[0])
    # Skinned CLB: a quad across two nodes, one corner blended half and half.
    groups = [dict(verts=[(0, 0, 0, 1), (1, 0, 0, 1), (0.5, 0.5, 0, 0.5)], tris=[dict(v=(0, 1, 2), edges=[None,
               ("dep", 0, 1), None])], deps=[], dep_bounds=[]),
              dict(verts=[(1, 1, 0, 1), (0.5, 0.5, 0, 0.5)], tris=[], deps=[0], dep_bounds=[(0.7, 0.7, 0, 1.0)])]
    deps = [dict(refs=[(0, 1), (1, 0), (-1, 0)], edges=[None, None, ("local", 0, 0)])]
    x = encode_clb_skinned(_template(".clb"), groups, deps, [[(0, 2), (1, 1)]], [struct.pack("<4I", 9, 0, 0, 0)],
                           2.0)
    p = W.parse(x, ".clb")
    hdr = next(b for b in p["blocks"] if b["kind"] in ("clb_header", "clb_header_48"))["recs"][0]
    check("skinned clb parses: one dependent surface, one influence", hdr["dep_surface_count"] == 1
          and hdr["influence_count"] == 1)
    check("skinned clb round-trips through write_mod_assets", W.roundtrip(x, ".clb")[0])
    # Static CLB and NMO, against retail files: the game's walkers (ported above) must read a retail tree as brute
    # force over every surface does, before they judge a written one.
    if not os.path.exists(W.DEFAULT_NICO):
        print("SELFTEST_VERDICT: UNMEASURED (no %s for the static checks -- NOT a pass)" % W.DEFAULT_NICO)
        return 3
    retail_clb = ["col/parthenon_terrace_p1_2_col.clb", "col/narga_rock_col.clb", "col/ruins_poleB_before_col.clb",
                  "col/arena_boss_col.clb"]
    want = set(retail_clb) | {"nmo/narga_rock.nmo", "nmo/mino_a_statue.nmo", "col/mino_a_statue_colli.clb",
                              "nso/fruit_H_shadow.nso", "nso/minotaur_A_shadow.nso"}
    got = {}
    for _ext, path, d in W.nico_files(W.DEFAULT_NICO, {".clb", ".nmo", ".nso"}):
        if path in want:
            got[path] = d
            if len(got) == len(want):
                break
    if len(got) != len(want):
        print("SELFTEST_VERDICT: UNMEASURED (retail files %s not found -- NOT a pass)" % sorted(want - set(got)))
        return 3
    for path in retail_clb:
        r = check_static_clb(got[path], 300)
        check("retail %s: walkers agree with brute force" % path, r["exist"] == r["segments"]
              and r["sphere_ok"] == r["spheres"], "segments %d/%d (%d hit, %d nearest), spheres %d/%d, %.1f leaves a "
              "segment" % (r["exist"], r["segments"], r["hits"], r["nearest"], r["sphere_ok"], r["spheres"],
                           r["leaves"]))
    import random
    rnd = random.Random(3)
    n = 24
    verts = [(x * 2.0 - 24, rnd.uniform(0, 1.5), z * 2.0 - 24) for z in range(n + 1) for x in range(n + 1)]
    tris = []
    for z in range(n):
        for x in range(n):
            a = z * (n + 1) + x
            tris += [(a, a + n + 1, a + 1, 1), (a + 1, a + n + 1, a + n + 2, 0)]
    b0 = len(verts)  # a step block on the grid: 2 x 2 x 1.8, its walls a second attribute
    verts += [(x, y, z) for y in (0.0, 1.8) for z in (-1.0, 1.0) for x in (-1.0, 1.0)]
    quads = [(4, 5, 7, 6), (0, 4, 6, 2), (1, 3, 7, 5), (0, 1, 5, 4), (2, 6, 7, 3)]
    for q in quads:
        a, b, c, d = (b0 + k for k in q)
        tris += [(a, c, b, 2), (a, d, c, 2)]  # outward
    words = [0x400, 0x1000, 0x400 | ATTR_GRIP]
    info = {}
    links = link_edges([(0, i, tuple(t[:3])) for i, t in enumerate(tris)])
    led = ledge_edges(verts, tris, links)
    x = encode_clb_static(got["col/narga_rock_col.clb"], verts, tris, words, info=info, ledges=led)
    r = check_static_clb(x, 400)
    d = decode_clb_static(x)
    bound_ok = all(max(math.dist(d["V"][k], d["B"][i][:3]) for k in d["S"][i][1:4]) <= d["B"][i][3]
                   for i in range(len(d["S"])))
    qerr = max(math.dist(a, b) for a, b in zip(d["V"], verts))
    check("static clb: walkers agree with brute force on the written tree", r["exist"] == r["segments"]
          and r["sphere_ok"] == r["spheres"], "segments %d/%d (%d hit, %d nearest), spheres %d/%d; %d leaves, depth %d,"
          " at most %d a leaf" % (r["exist"], r["segments"], r["hits"], r["nearest"], r["sphere_ok"], r["spheres"],
                                  info["leaves"], info["depth"], info["max_leaf"]))
    check("static clb: decoded as written", bound_ok and qerr < 1e-3 and d["A"] == words and d["word00"] == 5
          and [s[0] for s in d["S"]] == [t[3] for t in tris] and [s[1:4] for s in d["S"]] == [t[:3] for t in tris],
          "vertices within %.5f, every bound holds its corners" % qerr)
    check("static clb round-trips through write_mod_assets", W.roundtrip(x, ".clb")[0])
    fl = {(i, e) for i, s_ in enumerate(d["S"]) for e in range(3) if s_[4 + 2 * e] == EDGE_LEDGE}
    check("static clb: the block's four top edges are ledges, flagged on both halves", info["ledges"] == 4
          and len(fl) == 8 and led <= fl, "%d ledges, %d flagged halves" % (info["ledges"], len(fl)))
    # Static NMO: the decoder reads retail static models where their collision is, then a written one gives back
    # its vertices.
    box = []
    for nm, cl in (("nmo/narga_rock.nmo", "col/narga_rock_col.clb"), ("nmo/mino_a_statue.nmo", None)):
        P = [v["p"] for _sf, st in decode_nmo_vif(got[nm]) for s_ in st for v in s_]
        box.append([min(p[k] for p in P) for k in range(3)] + [max(p[k] for p in P) for k in range(3)])
    cv = decode_clb_static(got["col/narga_rock_col.clb"])["V"]
    cbox = [min(p[k] for p in cv) for k in range(3)] + [max(p[k] for p in cv) for k in range(3)]
    gap = max(abs(a - b) for a, b in zip(box[0], cbox))
    check("retail nmo/narga_rock.nmo decodes onto its collision", gap < 0.01, "box gap %.4f" % gap)
    tpl = got["nmo/mino_a_statue.nmo"]
    vs = [dict(p=(math.cos(i / 5) * 3, i * 0.1, math.sin(i / 5) * 3), n=(0.6, 0.8, 0.0), uv=(i / 13 - 1.5, 0.25),
               rgba=bytes((i, 0x40, 0x60, 0x80))) for i in range(60)]
    strips = [vs[0:40], vs[38:60]]
    for lit in (False, True):
        x = encode_nmo_static(tpl, [dict(surface=0, strips=strips)], [0], lit=lit)
        dec = decode_nmo_vif(x)
        flat = [v for s_ in dec[0][1] for v in s_]
        src = [v for s_ in strips for v in s_]
        pe = max(max(abs(a - b) for a, b in zip(u["p"], w["p"])) for u, w in zip(flat, src))
        ue = max(max(abs(a - b) for a, b in zip(u["uv"], w["uv"])) for u, w in zip(flat, src))
        ne = max(max(abs(a - b) for a, b in zip(u["n"], w["n"])) for u, w in zip(flat, src)) if lit else 0.0
        check("static nmo (%s) decodes to its vertices" % ("lit" if lit else "unlit"), len(flat) == len(src)
              and pe < 1e-6 and ue <= 1.0 / 8192 and ne < 1e-6 and all(u["rgba"] == w["rgba"] for u, w in zip(flat, src))
              and W.roundtrip(x, ".nmo")[0], "position %.1e, ST %.1e, normal %.1e; round-trips" % (pe, ue, ne))
    # A static kind-2 surface's second UV set rides the ST slot's Z/W lanes (V4-16), decoded back as uv2.
    s2 = [[dict(v, uv2=(v["uv"][0] * 0.5, 0.75)) for v in st] for st in strips]
    x = encode_nmo_static(tpl, [dict(surface=0, strips=s2)], [0])
    flat = [v for s_ in decode_nmo_vif(x)[0][1] for v in s_]
    u2e = max(max(abs(a - b) for a, b in zip(u["uv2"], w["uv2"])) for u, w in zip(flat, [v for st in s2 for v in st]))
    check("static nmo second uv set decodes", u2e <= 1.0 / 8192 and W.roundtrip(x, ".nmo")[0], "%.1e" % u2e)
    # NSO: the placed fruit's rigid hull and Valus's skinned one rebuild byte-exact from their own strips; a written
    # one reads back renamed.
    mino = got["nso/minotaur_A_shadow.nso"]
    ms, msk, mskins = decode_nso(mino)
    check("skinned nso: the retail hull rebuilds byte-exact", msk and encode_nso(
        mino, [list(zip(a, b)) for a, b in zip(ms, mskins)], "minotaur_A_shadow.nso") == mino, "%d strips" % len(ms))
    fruit = got["nso/fruit_H_shadow.nso"]
    fs, fsk, _ = decode_nso(fruit)
    hull = encode_nso(fruit, [[(0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0.5)]] * 2, "test_shadow.nso")
    hs, hsk, _ = decode_nso(hull)
    check("rigid nso: the retail hull rebuilds byte-exact, a written one decodes",
          not fsk and encode_nso(fruit, fs, "fruit_H_shadow.nso") == fruit and not hsk
          and [len(s_) for s_ in hs] == [4, 4] and [sm["name"] for sm in Xff(hull).symbols][-1] == "test_shadow.nso"
          and W.roundtrip(hull, ".nso")[0], "%d retail strips" % len(fs))
    # NTO animation: the scroll steps in the header, the CLUT rotation's step cleared.
    x = encode_nto(_template(".nto"), 64, 64, idx, pal, scroll=(3, -3), clut_rotation=False)
    R = Xff(x).rodata
    check("nto scroll steps and cleared clut rotation", struct.unpack_from("<2i", R, 0x28) == (3, -3)
          and struct.unpack_from("<i", R, 0x6C)[0] == 0 and W.roundtrip(x, ".nto")[0])
    print("SELFTEST_VERDICT: %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 2


if __name__ == "__main__":
    if "--self-test" in sys.argv:
        sys.exit(self_test())
    print(__doc__)
    sys.exit(2)

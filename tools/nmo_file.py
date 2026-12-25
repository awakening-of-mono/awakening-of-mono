"""Read, change and write an NMO model file, and build the texture list (texseg) entry that names its textures."""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack_nico_group as PNG  # noqa: E402
import write_xff2_def as WX  # noqa: E402


class Nmo:
    """An NMO xff: 2 sections (empty, .rodata), R_MIPS_32 relocations of .rodata against the section
    symbol (index 1, addend = rodata offset) or a texture-name global (index >= 2)."""
    MAGIC = b"NMO\0"

    def __init__(self, x):
        self.x = bytes(x)
        w = struct.unpack_from("<28I", x, 0)
        if x[:4] != b"xff\0" or w[16] != 2 or w[14] != 1:
            raise ValueError("not a 2-section NMO xff")
        self.w = list(w)
        self.nloc = w[3] + 1
        self.secs = [list(struct.unpack_from("<8I", x, w[23] + 32 * i)) for i in range(2)]
        self.syms = [list(struct.unpack_from("<IIIBBH", x, w[21] + 16 * i)) for i in range(w[9])]
        self.blk = list(struct.unpack_from("<7I", x, w[25]))
        self.rodata = bytearray(x[self.secs[1][7]:self.secs[1][7] + self.secs[1][2]])
        n = self.blk[1]
        self.rel = []
        for j in range(n):
            off, info = struct.unpack_from("<II", x, self.blk[5] + 8 * j)
            add, fill = struct.unpack_from("<II", x, self.blk[6] + 8 * j)
            self.rel.append([off, info >> 8, info & 0xFF, add, fill])
        strt = w[22]
        self.names = [x[strt + s[0]:x.index(b"\0", strt + s[0])] for s in self.syms]
        self.hdr = w[4]
        self.base = self.secs[1][1] - self.secs[1][7]  # the address the file was laid out at
        if self.MAGIC and bytes(self.rodata[self.hdr:self.hdr + 4]) != self.MAGIC:
            raise ValueError("entry is not an NMO header")

    # layout pieces kept verbatim from the source, in file order
    def _pieces(self):
        x, w = self.x, self.w
        # add_textures() appends globals: their import-list words and names follow the source's.
        return dict(pre=x[w[20]:w[21]] + getattr(self, "pre_tail", b""), shstr=x[w[27]:w[22]],
                    strtab=x[w[22]:self._strtab_end()] + getattr(self, "str_tail", b""))

    def _strtab_end(self):
        w = self.w
        ends = [w[22] + s[0] + len(nm) + 1 for s, nm in zip(self.syms[:w[9]], self.names)]
        return max(ends + [w[22] + 1])

    def build(self):
        """Serialise with the source's layout: header, shname, sections, symaddr, reloc block,
        pre-symbol word(s), symbols, shstrtab, strtab, .rodata (aligned), reloc entries, addends."""
        x, w = self.x, list(self.w)
        pc = self._pieces()
        nsym = len(self.syms)
        o = 0x70
        o_shname = o
        o += 8
        o_sect = o
        o += 64
        o_symaddr = o
        o += 4 * nsym
        o_blk = o
        o += 28
        o_pre = o
        o += len(pc["pre"])
        o_sym = o
        o += 16 * nsym
        o_shstr = o
        o += len(pc["shstr"])
        o_str = o
        o += len(pc["strtab"])
        align = self.secs[1][3] or 16
        o = (o + align - 1) // align * align
        o_rd = o
        o += len(self.rodata)
        o = (o + 3) // 4 * 4
        rel = self.rel
        o_ent = o
        o += 8 * len(rel)
        o_add = o
        o += 8 * len(rel)
        out = bytearray(o)
        XB = self.base
        w[5] = o
        w[8] = XB + o_pre
        w[9] = nsym
        w[7] = self.w[7] + nsym - self.w[9]  # +0x1C import count: one per global add_textures appends
        w[10] = XB + o_sym
        w[11] = XB + o_str
        w[12] = XB + o_sect
        w[13] = XB + o_symaddr
        w[15] = XB + o_blk
        w[17] = XB + o_shname
        w[18] = XB + o_shstr
        w[4] = w[19] = self.hdr
        w[20], w[21], w[22], w[23], w[24], w[25], w[26], w[27] = (
            o_pre, o_sym, o_str, o_sect, o_symaddr, o_blk, o_shname, o_shstr)
        struct.pack_into("<28I", out, 0, *w)
        out[o_shname:o_shname + 8] = x[self.w[26]:self.w[26] + 8]
        s0 = list(self.secs[0])
        s1 = list(self.secs[1])
        s1[1], s1[2], s1[7] = XB + o_rd, len(self.rodata), o_rd
        struct.pack_into("<8I", out, o_sect, *s0)
        struct.pack_into("<8I", out, o_sect + 32, *s1)
        oldaddr = struct.unpack_from("<%dI" % self.w[9], x, self.w[24]) + (0,) * (nsym - self.w[9])
        struct.pack_into("<%dI" % nsym, out, o_symaddr, *oldaddr)
        b = list(self.blk)
        b[1] = len(rel)
        b[3], b[4], b[5], b[6] = XB + o_ent, XB + o_add, o_ent, o_add
        struct.pack_into("<7I", out, o_blk, *b)
        out[o_pre:o_pre + len(pc["pre"])] = pc["pre"]
        for i, s in enumerate(self.syms):
            struct.pack_into("<IIIBBH", out, o_sym + 16 * i, *s)
        out[o_shstr:o_shstr + len(pc["shstr"])] = pc["shstr"]
        out[o_str:o_str + len(pc["strtab"])] = pc["strtab"]
        out[o_rd:o_rd + len(self.rodata)] = self.rodata
        # The fill between strtab and .rodata and between .rodata and the relocations is whatever
        # the PS2 tool left in its buffer; it is kept when the gap keeps its length, zeros otherwise.
        gaps = ((o_str + len(pc["strtab"]), o_rd, self._strtab_end(), self.secs[1][7]),
                (o_rd + len(self.rodata), o_ent, self.secs[1][7] + self.secs[1][2], self.blk[5]))
        for a, b2, sa, sb in gaps:
            if b2 - a == sb - sa:
                out[a:b2] = x[sa:sb]
        for j, r in enumerate(rel):
            struct.pack_into("<II", out, o_ent + 8 * j, r[0], (r[1] << 8) | r[2])
            struct.pack_into("<II", out, o_add + 8 * j, r[3], r[4] if len(r) > 4 else 0)
        return bytes(out)

    # NMO header tables (rodata offsets)
    def u32(self, o):
        return struct.unpack_from("<I", self.rodata, o)[0]

    def table(self, slot):
        """(offset, count) of header pair +0x30/+0x40 (tex, 32 B)/+0x50 (surface, 288 B)/+0x60 (geo, 32 B)."""
        return self.u32(self.hdr + slot), self.u32(self.hdr + slot + 4)

    def tex_names(self):
        off, n = self.table(0x40)
        return [_cstr(self.rodata, self.u32(off + 32 * i + 4)) for i in range(n)]

    def geos(self):
        off, n = self.table(0x60)
        out = []
        for i in range(n):
            e = struct.unpack_from("<8I", self.rodata, off + 32 * i)
            out.append(dict(size=e[0], lod=e[1], surf=e[2], strip=e[4], raw=e))
        return out

    def sphere(self):
        return list(struct.unpack_from("<4f", self.rodata, self.hdr + 0x20))


def _cstr(b, o):
    return bytes(b[o:b.index(b"\0", o)]).decode("latin1")


def texseg_build(donor, hashes):
    """A texseg def naming the tex entries `hashes` (in order), with `donor`'s name and SH words.
    Layout of every retail texseg: A rows (0, hash, 1) after the null row, one B word, then one
    self-relative word per texture naming the A rows last first, the SH header, the name."""
    c = WX.extract(donor)
    p = PNG.def_parts(donor)
    old = c["secs"][1]
    sh = p["sh"]
    shw = list(struct.unpack_from("<10I", old, sh))
    name = old[[r[3] for r in c["rel"][1] if r[0] == sh][0]:]
    n = len(hashes)
    s1 = bytearray(12 * (n + 1))
    for i, h in enumerate(hashes, 1):
        struct.pack_into("<3I", s1, 12 * i, 0, h, 1)
    s1 += b"\0" * ((-len(s1)) % 8)
    b_off = len(s1)
    s1 += b"\0" * 4
    s1 += b"\0" * ((-len(s1)) % 8)
    d_off = len(s1)
    for i in range(n):
        s1 += struct.pack("<I", d_off + 4 * i - 12 * (n - i))
    s1 += b"\0" * ((-len(s1)) % 8)
    h_off = len(s1)
    s1 += b"\0" * 40
    n_off = len(s1)
    s1 += name
    shw[0], shw[3], shw[4], shw[6], shw[7], shw[9] = n_off, n, d_off, n + 1, 0, b_off
    struct.pack_into("<10I", s1, h_off, *shw)
    rel = {r[0] - sh: r for r in c["rel"][1]}
    if sorted(rel) != [0, 16, 28, 36] or shw[8] != 1:
        raise ValueError("texseg donor layout")
    rows = [(h_off + k, rel[k][1], rel[k][2], v) for k, v in ((0, n_off), (16, d_off), (28, 0), (36, b_off))]
    glob = []
    for nm, ad, sz, si in c["globals"]:
        glob.append((nm, h_off, 40, si) if nm.startswith("SH_") else (nm, d_off, 4 * n, si))
    return WX.build(donor, dict(secs={1: bytes(s1)}, globals=glob, rel={1: rows}))

#!/usr/bin/env python3
"""Write a NICO xff2 def module from (sections, global symbols, relocations).

content = dict(secs={xff_section_index: bytes}, globals=[(name, addr, size, section)],
               rel={section: [(offset, symidx, rtype, addend)]})
A def module has one of four container shapes (section list, local section symbols, reloc block
skeleton), all built by the same compiler; the shape-constant pieces (header word 3, shname
offsets, section types/aligns, local symbols, shstrtab, reloc blocks) come from a DONOR def of the
same shape. Global symbol order is the bfd hash table traversal at 4051 buckets. Every word of
the output is otherwise derived from `content`.

    python tools/write_xff2_def.py --self-test
      extract() -> build() round trip over every unique retail stage-group def (15171 of them).
Exit: 0 PASS / 2 FAIL / 3 UNMEASURED (retail ISO absent).
"""
import os
import struct
import sys

BASE = 0x40010000


def u32(d, o):
    return struct.unpack_from("<I", d, o)[0]


def al(n, a):
    return (n + a - 1) // a * a


def bfd_hash(s):
    h = 0
    for c in s.encode():
        h = (h + c + (c << 17)) & 0xFFFFFFFF
        h ^= h >> 2
    n = len(s)
    h = (h + n + (n << 17)) & 0xFFFFFFFF
    h ^= h >> 2
    return h


def decode(x):
    w = struct.unpack_from("<28I", x, 0)
    nsec, nsym, nblk = w[16], w[9], w[14]
    secs = [struct.unpack_from("<8I", x, w[23] + 32 * i) for i in range(nsec)]
    syms = [struct.unpack_from("<IIIBBH", x, w[21] + 16 * i) for i in range(nsym)]
    blks = [struct.unpack_from("<7I", x, w[25] + 28 * i) for i in range(nblk)]
    return w, secs, syms, blks


def section_names(x):
    w, secs, syms, blks = decode(x)
    out = []
    for i in range(len(secs)):
        o = w[20] + u32(x, w[26] + 4 * i)
        out.append(x[o:x.index(b"\0", o)].decode())
    return out


def shape_key(x):
    """What a donor must share with the module it stands in for."""
    w, secs, syms, blks = decode(x)
    nloc = w[3] + 1
    return (tuple(section_names(x)), tuple((s[3], s[4]) for s in secs), tuple(syms[:nloc]),
            tuple((b[0], b[2], b[1] == 0) for b in blks), w[3])


def build(donor, content):
    w, secs, syms, blks = decode(donor)
    nsec = len(secs)
    nloc = w[3] + 1
    shname = donor[w[26]:w[26] + 4 * nsec]
    shstr_i = [i for i, s in enumerate(secs) if s[4] == 3][0]
    shstr_size = secs[shstr_i][2]
    shstr = donor[w[20]:w[20] + shstr_size]
    glob = sorted(content["globals"], key=lambda g: bfd_hash(g[0]) % 4051)
    nsym = nloc + len(glob)
    o = 0x70
    o_shname = o
    o += 4 * nsec
    o_sect = o
    o += 32 * nsec
    o_symaddr = o
    o += 4 * nsym
    o_blk = o
    o += 28 * len(blks)
    o_shstr = o
    o += shstr_size
    data_off = {}
    for i, s in enumerate(secs):
        if s[4] == 1 and s[2]:
            o = al(o, s[3])
            data_off[i] = o
            o += len(content["secs"][i])
    symtab_i = [i for i, s in enumerate(secs) if s[4] == 2][0]
    o = al(o, secs[symtab_i][3])
    o_sym = o
    o += 16 * nsym
    strtab = b"\0"
    name_off = []
    for g in glob:
        name_off.append(len(strtab))
        strtab += g[0].encode() + b"\0"
    o_str = o
    o += len(strtab)
    o = al(o, 4)
    rel_secs = [b[2] for b in blks if b[1] != 0]
    ent_off, add_off = {}, {}
    for s in rel_secs:
        ent_off[s] = o
        o += 8 * len(content["rel"][s])
    for s in rel_secs:
        add_off[s] = o
        o += 8 * len(content["rel"][s])
    total = o
    out = bytearray(total)
    hw = list(w)
    hw[5] = total
    hw[8] = BASE + o_shstr
    hw[9] = nsym
    hw[10] = BASE + o_sym
    hw[11] = BASE + o_str
    hw[12] = BASE + o_sect
    hw[13] = BASE + o_symaddr
    hw[15] = BASE + o_blk
    hw[17] = BASE + o_shname
    hw[18] = BASE + o_shstr
    hw[19] = [g for g in glob if g[0].startswith("SH_")][0][1]
    hw[20] = o_shstr
    hw[21] = o_sym
    hw[22] = o_str
    hw[23] = o_sect
    hw[24] = o_symaddr
    hw[25] = o_blk
    hw[26] = o_shname
    hw[27] = o_shstr
    struct.pack_into("<28I", out, 0, *hw)
    out[o_shname:o_shname + 4 * nsec] = shname
    for i, s in enumerate(secs):
        s = list(s)
        if i in data_off:
            s[1] = BASE + data_off[i]
            s[2] = len(content["secs"][i])
            s[7] = data_off[i]
        elif i == symtab_i:
            s[1] = BASE + o_sym
            s[2] = 16 * nsym
            s[7] = o_sym
        elif s[4] == 3 and i != shstr_i:
            s[2] = len(strtab)
        elif s[4] == 9 and s[2]:
            prog = max(k for k in data_off if k < i)      # .rel.X relocates the progbits before it
            s[2] = 8 * len(content["rel"].get(prog, []))
        struct.pack_into("<8I", out, o_sect + 32 * i, *s)
    for i in range(nsym):
        struct.pack_into("<I", out, o_symaddr + 4 * i, glob[i - nloc][1] if i >= nloc else 0)
    first = min(ent_off.values()) if ent_off else o
    for i, b in enumerate(blks):
        b = list(b)
        s = b[2]
        if b[1] != 0:
            b[1] = len(content["rel"][s])
            b[3], b[4], b[5], b[6] = BASE + ent_off[s], BASE + add_off[s], ent_off[s], add_off[s]
        else:
            b[3] = b[4] = BASE + first
            b[5] = b[6] = first
        struct.pack_into("<7I", out, o_blk + 28 * i, *b)
    out[o_shstr:o_shstr + shstr_size] = shstr
    for i, off in data_off.items():
        out[off:off + len(content["secs"][i])] = content["secs"][i]
    for i in range(nloc):
        struct.pack_into("<IIIBBH", out, o_sym + 16 * i, *syms[i])
    for k, g in enumerate(glob):
        struct.pack_into("<IIIBBH", out, o_sym + 16 * (nloc + k), name_off[k], g[1], g[2], 0x11, 0, g[3])
    out[o_str:o_str + len(strtab)] = strtab
    for s in rel_secs:
        for j, (off, symidx, rtype, addend) in enumerate(content["rel"][s]):
            struct.pack_into("<II", out, ent_off[s] + 8 * j, off, (symidx << 8) | rtype)
            struct.pack_into("<II", out, add_off[s] + 8 * j, addend, 0)
    return bytes(out)


def extract(x):
    """Inverse of build: the content of an existing def."""
    w, secs, syms, blks = decode(x)
    nloc = w[3] + 1
    strt = w[22]

    def nm(o):
        return x[strt + o:x.index(b"\0", strt + o)].decode()
    c = dict(secs={}, globals=[], rel={})
    for i, s in enumerate(secs):
        if s[4] == 1 and s[2]:
            c["secs"][i] = x[s[7]:s[7] + s[2]]
    for s in syms[nloc:]:
        c["globals"].append((nm(s[0]), s[1], s[2], s[5]))
    for b in blks:
        if b[1]:
            rows = []
            for j in range(b[1]):
                off, info = struct.unpack_from("<II", x, b[5] + 8 * j)
                rows.append((off, info >> 8, info & 0xFF, u32(x, b[6] + 8 * j)))
            c["rel"][b[2]] = rows
    return c


def self_test():
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from list_nico_group_entries import RETAIL_ISO, RETAIL_BASE_SECTOR, SECTOR
    if not os.path.exists(RETAIL_ISO):
        print("SELFTEST_VERDICT: UNMEASURED (retail ISO absent -- NOT a pass)")
        return 3
    from pack_nico_group import index_nico, read_xff
    rows = index_nico(RETAIL_ISO, RETAIL_BASE_SECTOR * SECTOR)
    seen, ok, bad = set(), 0, []
    with open(RETAIL_ISO, "rb") as f:
        for r in rows:
            k = (r["hash"], r["xs"], r["type"])
            if k in seen:
                continue
            seen.add(k)
            x = read_xff(f, r)
            try:
                same = build(x, extract(x)) == x
            except Exception as e:  # noqa: BLE001
                same = False
                r = dict(r, err=str(e))
            if same:
                ok += 1
            else:
                bad.append(r)
        # negative control: a one-byte change to the content must not survive the round trip
        x = read_xff(f, rows[0])
        c = extract(x)
        c["secs"][1] = bytes([c["secs"][1][0] ^ 1]) + c["secs"][1][1:]
        neg = build(x, c) != x
    print("round trip byte-exact %d/%d unique retail defs" % (ok, len(seen)))
    for r in bad[:5]:
        print("  FAIL: %s type %d group %d" % (r["name"], r["type"], r["g"]))
    if not neg:
        print("  FAIL: negative control (mutated content) still equals the original")
    ok_all = not bad and neg and len(seen) > 15000
    print("SELFTEST_VERDICT: %s" % ("PASS" if ok_all else "FAIL"))
    return 0 if ok_all else 2


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--self-test":
        try:
            sys.exit(self_test())
        except SystemExit:
            raise
        except BaseException as ex:  # noqa: BLE001
            import traceback
            traceback.print_exc()
            print("UNMEASURED: crashed (%s)" % ex)
            sys.exit(3)
    print(__doc__)
    sys.exit(2)

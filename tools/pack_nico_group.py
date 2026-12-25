#!/usr/bin/env python3
"""Parse and write NICO.DAT stage groups, and rewrite the entries (defs) in them.

Group blob: u32 n; n x {u32 type_id, u32 name_hash, u32 entry_size, u32 field3};
n x [u32 nameLen (incl. NUL)][u32 xffSize][name][xff2 def]  (entry_size = 8 + nameLen + xffSize);
then the PASS-3 payloads in TOC order, field3 bytes each (field3 = payload size, 0 = none).
Payload: u32 nSub, u32 nameLen, name, then per sub. RETAIL sub = {u32 elem, u32 field, u32 pathLen,
u32 dataLen, u32 padLen, path, pad, data}, data 2048-aligned relative to the GROUP start; PREVIEW
sub = {elem, field, pathLen, dataLen, path, data}, no pad (all 32259 preview payloads; the reader
is func_0x402d54c8, MANAGER 0x402D54C8, reached from sheetFileLoadSegmentIndex and
sheetFileLoadRootSegment, which reads 4 words per sub).

    python tools/pack_nico_group.py --self-test
reads and rewrites the groups and defs of the discs, and measures each preview record layout rule (PREVIEW_LAYOUT)
over the defs both releases hold.
Exit: 0 ok / 2 failed check / 3 UNMEASURED (an input absent).
"""
import argparse
import collections
import difflib
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_nico_manifest import parse_category_record  # noqa: E402
from list_nico_group_entries import PREVIEW, RETAIL_ISO, RETAIL_BASE_SECTOR, SECTOR  # noqa: E402

DATA_ALIGN = 2048


class ArchiveFile:
    """The disc folder's archive as one file to read: NICO.DAT, then XAB, XAC, ... beside it, each on the sector after
    the last (NicoDisc, src/kernel/io/nico_overlay_backend.h). A NICO.DAT with no XAB beside it is the whole archive."""

    def __init__(self, path):
        folder = os.path.dirname(os.path.abspath(path))
        self.parts, self.pos, start = [], 0, 0
        for p in [path] + [os.path.join(folder, "XA" + chr(c)) for c in range(ord("B"), ord("Z") + 1)]:
            if not os.path.exists(p):
                break
            size = os.path.getsize(p)
            self.parts.append((open(p, "rb"), start, size))
            start = (start + size + SECTOR - 1) // SECTOR * SECTOR

    def seek(self, off, whence=0):
        self.pos = off + (self.pos if whence == 1 else 0)
        return self.pos

    def tell(self):
        return self.pos

    def read(self, n):
        out = bytearray()
        for f, start, size in self.parts:
            at = self.pos + len(out)
            if len(out) >= n or at >= start + size:
                continue
            if at < start:  # the pad to the next sector
                out += bytes(min(n - len(out), start - at))
                at = self.pos + len(out)
            f.seek(at - start)
            out += f.read(min(n - len(out), start + size - at))
        self.pos += len(out)
        return bytes(out)

    def close(self):
        for f, _, _ in self.parts:
            f.close()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()


def stage_groups(f, base):
    f.seek(base)
    hd = f.read(0x80000)
    start = hd.index(b"stagetexseg_def\0") + len(b"stagetexseg_def\0")
    return parse_category_record(hd, start)[0]["group_offsets"]


def index_nico(path, base):
    """Every stage/tex group entry: dict(g, i, type, hash, size, f3, name, off, xs, poff)."""
    rows = []
    with ArchiveFile(path) if base == 0 else open(path, "rb") as f:
        groups = stage_groups(f, base)
        for gi, (sec, gsz) in enumerate(groups):
            g0 = base + sec * SECTOR
            f.seek(g0)
            n = struct.unpack("<I", f.read(4))[0]
            if n == 0 or n > 10000:
                continue
            toc = [struct.unpack("<4I", f.read(16)) for _ in range(n)]
            grow = []
            for i, t in enumerate(toc):
                nl, xs = struct.unpack("<2I", f.read(8))
                name = f.read(nl).rstrip(b"\0").decode("latin1")
                off = f.tell()
                f.seek(xs, 1)
                grow.append(dict(g=gi, i=i, type=t[0], hash=t[1], size=t[2], f3=t[3], name=name,
                                 off=off, xs=xs, gstart=g0, gsize=gsz))
            p = f.tell()
            for r in grow:
                r["poff"] = p
                p += r["f3"]
            rows += grow
    return rows


def read_xff(f, r):
    f.seek(r["off"])
    return f.read(r["xs"])


def read_payload(f, r):
    f.seek(r["poff"])
    return f.read(r["f3"])


def read_group(path, base, gi):
    with open(path, "rb") as f:
        sec, size = stage_groups(f, base)[gi]
        f.seek(base + sec * SECTOR)
        return f.read(size)


def parse_payload(p, fmt="retail"):
    """-> dict(name=raw name bytes, subs=[dict(elem, field, path=raw bytes, data, pad=raw bytes)]).
    fmt "retail": 5-word sub header (padLen, data 2048-aligned in the group); "preview": 4 words,
    no pad (preview NICO.DAT, 32259/32259 payloads)."""
    nsub, nl = struct.unpack_from("<2I", p, 0)
    o = 8 + nl
    out = dict(name=p[8:8 + nl], subs=[])
    for _ in range(nsub):
        if fmt == "retail":
            elem, field, pl, dl, padl = struct.unpack_from("<5I", p, o)
            o += 20
        else:
            elem, field, pl, dl = struct.unpack_from("<4I", p, o)
            padl = 0
            o += 16
        path = p[o:o + pl]
        o += pl
        pad = p[o:o + padl]
        o += padl
        out["subs"].append(dict(elem=elem, field=field, path=path, data=p[o:o + dl], pad=pad))
        o += dl
    if o != len(p):
        raise ValueError("payload parse ended at %d of %d" % (o, len(p)))
    return out


def write_payload(pl, start, fmt="retail"):
    """pl as parse_payload returns (pad recomputed); start = payload offset in the group."""
    b = bytearray(struct.pack("<2I", len(pl["subs"]), len(pl["name"])) + pl["name"])
    for s in pl["subs"]:
        if fmt == "retail":
            here = start + len(b) + 20 + len(s["path"])
            padl = (-here) % DATA_ALIGN
            b += struct.pack("<5I", s["elem"], s["field"], len(s["path"]), len(s["data"]), padl)
            b += s["path"] + b"\0" * padl + s["data"]
        else:
            b += struct.pack("<4I", s["elem"], s["field"], len(s["path"]), len(s["data"]))
            b += s["path"] + s["data"]
    return bytes(b)


def parse_group_blob(blob):
    """-> [dict(type, hash, size, f3, name, xff, payload)] (payload raw bytes, b'' when none)."""
    n = struct.unpack_from("<I", blob, 0)[0]
    toc = [struct.unpack_from("<4I", blob, 4 + 16 * i) for i in range(n)]
    o = 4 + 16 * n
    ents = []
    for t in toc:
        nl, xs = struct.unpack_from("<2I", blob, o)
        ents.append(dict(type=t[0], hash=t[1], size=t[2], f3=t[3], name_raw=blob[o + 8:o + 8 + nl],
                         name=blob[o + 8:o + 8 + nl].rstrip(b"\0").decode("latin1"),
                         xff=blob[o + 8 + nl:o + 8 + nl + xs]))
        o += 8 + nl + xs
    for e in ents:
        e["payload"] = blob[o:o + e["f3"]]
        e["poff"] = o
        o += e["f3"]
    if o != len(blob):
        raise ValueError("group parse ended at %d of %d" % (o, len(blob)))
    return ents


def write_group_blob(ents, fmt="retail"):
    """ents: [dict(type, hash, name (str) or name_raw, xff, pl (parse_payload dict) or None)]."""
    n = len(ents)
    raws = [e.get("name_raw") or (e["name"].encode("latin1") + b"\0") for e in ents]
    body = bytearray()
    for e, nm in zip(ents, raws):
        body += struct.pack("<2I", len(nm), len(e["xff"])) + nm + e["xff"]
    pos = 4 + 16 * n + len(body)
    pays = []
    for e in ents:
        p = write_payload(e["pl"], pos, fmt) if e.get("pl") else b""
        pays.append(p)
        pos += len(p)
    out = bytearray(struct.pack("<I", n))
    for e, nm, p in zip(ents, raws, pays):
        out += struct.pack("<4I", e["type"], e["hash"], 8 + len(nm) + len(e["xff"]), len(p))
    out += body
    for p in pays:
        out += p
    return bytes(out)


def remap_ref_types(x, tmap):
    """Rewrite the type id (bits 0-9 of word 2) of every A-table row of a def; A is at sect1+0
    with SH word 6 rows of {0, hash, type | flag<<10 | idx<<11}. -> (bytes, [unmapped ids])."""
    from write_xff2_def import decode, extract
    w, secs, syms, blks = decode(x)
    c = extract(x)
    sh = [g for g in c["globals"] if g[0].startswith("SH_")][0]
    s1 = secs[1][7]
    nA = struct.unpack_from("<I", x, s1 + sh[1] + 24)[0]
    y = bytearray(x)
    miss = []
    for i in range(1, nA):
        o = s1 + 12 * i + 8
        v = struct.unpack_from("<I", y, o)[0]
        t = v & 0x3FF
        if tmap.get(t) is None:
            miss.append(t)
            continue
        struct.pack_into("<I", y, o, (v & ~0x3FF) | tmap[t])
    return bytes(y), miss


# ------------------------------------------------------------ retail -> preview record layout

F32_MINUS_ONE = 0xBF800000


def _fix_colobj(r, p):
    p[0xC] &= ~0x10000          # retail-only flag: set in 790/790 retail records, 0 in preview


def _fix_script_animation(r, p):
    p[0x14] = (r[0x14] >> 8) & 0xFF


def _fix_script_char(r, p):
    if r[0x78] == F32_MINUS_ONE:  # retail default -1.0 <-> preview holds the +0x64 value (116/116)
        p[0x78] = r[0x64]


RETAIL_ONLY_CONTROL_KINDS = (0x35, 0x52, 0x5C, 0x64)


def retail_control_kind(k):
    """Retail control-def row kind (+0) -> the preview kind, None for a retail-only kind. The row
    evaluator switches on it: retail MANAGER 0x4024CF20 (kinds 2..0x83, table 0x40327080),
    preview 0x40248830 (2..0x7F, table 0x40317630). Aligned case body by case body, the cases
    differing only in charClass offsets; retail inserted 0x35, 0x52, 0x5C and 0x64. The status
    evaluator (retail 0x4024EC80 / preview 0x4024A4A8) agrees: its 0x51 test is preview's 0x50."""
    if k in RETAIL_ONLY_CONTROL_KINDS:
        return None
    if k < 0x35:
        return k
    return k - (1 if k < 0x52 else 2 if k < 0x5C else 3 if k < 0x64 else 4)


def _fix_control_def(r, p):
    k = retail_control_kind(r[0])
    if k is None:
        raise PackError("control-def kind 0x%x is retail-only (no preview evaluator case)" % r[0])
    p[0] = k


def _fix_motion_kind(r, p):
    # +0x68/+0x6c bitfields, measured bit by bit on the 850 PLAYER/HORSE PHMotionKind rows the two
    # builds share (aligned by the animation at +0x50; --self-test repeats it):
    #   +0x68: bits 0..14 stay, except retail bit 7; retail bits 18..31 are preview bits 16..29
    #     (18 is set only in MotionKind defs). Retail bits 7, 15 and 16 have no preview bit
    #     (preview never sets 7, 15 or 16) and are dropped; retail 17 is never set and is refused.
    #   +0x6c: bits 0..5 stay; retail bits 6..16 are preview bits 7..17.
    # UNRECOVERABLE: preview +0x6c bit 6 has no retail bit (set in 824/850 shared rows, and in
    # preview rows whose retail word lacks bit 9 too). Choice: set it, the majority value.
    if r[0x68] & 0x00020000 or r[0x6C] & ~0x1FFF7:
        raise PackError("motion-def +0x68/+0x6c 0x%08x 0x%08x outside the measured bitfield map"
                        % (r[0x68], r[0x6C]))
    p[0x68] = (r[0x68] & 0x7F7F) | ((r[0x68] >> 2) & 0x3FFF0000)
    p[0x6C] = (r[0x6C] & 0x3F) | ((r[0x6C] & 0x1FFC0) << 1) | 0x40


# MotionKind / PHMotionKind (one struct, 220 bytes retail / 236 preview). Preview adds 5 words
# after +0x90 (+0x94 is 1.0f in 409/409 shared records, +0x98 a ref, null in all). Function slots:
# retail calls 5 entry callbacks at +0x94..+0xA4 (callEntryFunc, MANAGER 0x40258460, loop count 4)
# and 2 leave callbacks at +0xA8/+0xAC (DebugCallCharacterObjMotionLeaveFunc 0x402580A8, addiu
# 0xa8, count 1); preview calls 4 entry callbacks at +0xA8..+0xB4 (FUN_4024d878 0x4024D884, count
# 3) and 2 leave callbacks at +0xB8/+0xBC (DebugCallCharacterObjMotionLeaveFunc 0x40253538, addiu
# 0xb8). So retail entry 5 (+0xA4) has no preview slot and is dropped (refused where set); the
# leave pair moves with the following words. Later words move by +0x10.
MOTION_KIND_LAYOUT = dict(insert={0x94: (0x3F800000, 0, 0, 0, 0)}, drop=(0xA4,), fix=_fix_motion_kind)

# Per retail csv name: retail record words the preview struct lacks, and a per-record fix
# (retail words {offset: u32}, preview words {offset: u32}). Measured by --self-test over every
# def both builds hold under one name; ref and function-ref slots are checked against both type
# descriptors.
PREVIEW_LAYOUT = {
    "dispobj_def": dict(drop=(0x34, 0x3C)),
    "colobj_def": dict(fix=_fix_colobj),
    "objtype_script_animation": dict(fix=_fix_script_animation),
    "objtype_script_char": dict(drop=(0x164,), fix=_fix_script_char),
    "control-def": dict(fix=_fix_control_def),
    # {max HP, max grip, HP, grip}, kept whole: handleFruitTailReward is ported RETAIL (GAMECORE
    # 0x40177358, which reads +0/+4/+8/+0xC). Preview's record is {max HP, max grip}; a FoodParam
    # holds one record, so the preview stride never indexes past it.
    "food_param": dict(keep_retail=True),
    "motion-def": MOTION_KIND_LAYOUT,
    "ph_motion_def": MOTION_KIND_LAYOUT,
}


def descriptor_slots(path, base=0):
    """{csv: (struct size, ref offsets, function-ref offsets)} from a NICO.DAT's type descriptors
    (words [3], [4]/[5] and [8]/[9]; [8]/[9] are the slots FUN_402d6a38 rewrites through the
    import table, MANAGER 0x40126BEC..C2C)."""
    from list_nico_sheet_types import read_boot
    from dump_nico_module import parse as parse_xff
    d = read_boot(path, base)
    o = 0
    while d[o + 4:o + 8] == b"xff2":
        o += 4 + struct.unpack_from("<I", d, o)[0]
    n = struct.unpack_from("<I", d, o)[0]
    o += 4
    out = {}
    for _ in range(n):
        nl, xs = struct.unpack_from("<2I", d, o)
        csv = d[o + 8:o + 8 + nl].split(b"\0")[0].decode()
        x = d[o + 8 + nl:o + 8 + nl + xs]
        h, sec, syms, blk = parse_xff(x)
        s1 = [s for s in sec if s["idx"] == 1][0]
        dd = x[s1["file_off"]:s1["file_off"] + s1["size"]]
        e = [s for s in syms if s["name"].startswith("_") and s["sect"] == 1][0]["addr"]
        relo = {r[0]: r[3] for b in blk if b["sect"] == 1 for r in b["rows"]}
        w = struct.unpack_from("<10I", dd, e)

        def arr(k, cnt):
            p = relo.get(e + 4 * k)
            return list(struct.unpack_from("<%dI" % cnt, dd, p)) if cnt and p is not None else []
        out[csv] = (w[3], arr(5, w[4]), arr(9, w[8]))
        o += 8 + nl + xs
    return out


def preview_layout_plan(csv, rslots, pslots, rule=None):
    """-> (keep = per preview word its retail word offset, or None for a word preview adds;
    added = {preview offset: u32} for those; fix) or None when the type has no rule and its
    descriptors agree. Raises PackError when the slots of the two descriptors do not map.
    rule: use this layout rule instead of PREVIEW_LAYOUT's (the self-test's negative control)."""
    rs, ps = rslots[csv], pslots[csv]
    rule = rule or PREVIEW_LAYOUT.get(csv)
    if rule is not None and rule.get("keep_retail"):
        return None
    if rule is None:
        if rs != ps:
            raise PackError("%s: retail/preview descriptors differ %r / %r and no layout rule" % (csv, rs, ps))
        return None
    keep, added = [], {}
    for k in range(0, rs[0], 4):
        for v in rule.get("insert", {}).get(k, ()):
            added[4 * len(keep)] = v
            keep.append(None)
        if k not in rule.get("drop", ()):
            keep.append(k)
    if 4 * len(keep) != ps[0]:
        raise PackError("%s: %d preview words, preview struct is %d bytes" % (csv, len(keep), ps[0]))
    for i in (1, 2):
        mapped = sorted([4 * keep.index(k) for k in rs[i] if k in keep]
                        + [o for o in ps[i] if keep[o // 4] is None and added[o] == 0])
        if mapped != ps[i]:
            raise PackError("%s: retail slots %r map to %r, preview descriptor has %r" % (csv, rs[i], mapped, ps[i]))
    return keep, added, rule.get("fix")


def to_preview_layout(x, export, plan, rslots, csv, strict=True, bad=None):
    """Rewrite a retail-layout def to the preview record layout: record words per plan, then
    every later object of sect 1 moved by the change (8-aligned, as the compiler places them),
    relocation offsets/addends, symbol addresses and the self-relative ref words with it.
    strict: refuse to drop a word that is a set ref or function slot (acceptance passes False).
    bad: a dict -> a record the fix or the strict check refuses is converted anyway (fix
    skipped) and recorded as {record index: reason} instead of failing the def."""
    from write_xff2_def import build, decode, extract
    keep, added, fix = plan
    sr, refs, frefs = rslots[csv]
    sp = 4 * len(keep)
    c = extract(x)
    w, secs, syms, blks = decode(x)
    nloc = w[3] + 1
    g = [q for q in c["globals"] if q[0].startswith(export) and q[3] == 1]
    if len(g) != 1 or g[0][2] % sr:
        raise PackError("%s: record array symbol %r" % (export, g))
    o, n = g[0][1], g[0][2] // sr
    end_r, end_p = o + n * sr, o + n * sp
    delta = al8(end_p) - al8(end_r)

    def M(off):
        if off < o:
            return off
        if off < end_r:
            i, k = divmod(off - o, sr)
            if k & ~3 not in keep:
                raise PackError("%s: offset 0x%x is in a dropped word" % (export, off))
            return o + i * sp + 4 * keep.index(k & ~3) + (k & 3)
        if off < al8(end_r):
            raise PackError("%s: offset 0x%x is in the padding after the records" % (export, off))
        return off + delta
    ro = c["secs"][1]
    rel1 = {q[0] for q in c["rel"].get(1, [])}
    new = bytearray(ro[:o])
    for i in range(n):
        a = o + i * sr
        r = {k: struct.unpack_from("<I", ro, a + k)[0] for k in range(0, sr, 4)}
        for k in range(0, sr, 4):
            if k not in keep and (a + k in rel1 or (strict and r[k] and (k in refs or k in frefs))):
                why = "%s record %d: dropped word +0x%x is a relocation or a set slot" % (export, i, k)
                if bad is None or a + k in rel1:
                    raise PackError(why)
                bad.setdefault(i, why)
        p = {4 * j: (added[4 * j] if k is None else r[k]) for j, k in enumerate(keep)}
        for k in refs:
            if k in keep and r[k]:
                # self-relative: (row << 18) | (field - A row); sect 1 can exceed 64 KiB (PLAYER)
                arow = a + k - (r[k] & 0x3FFFF)
                p[4 * keep.index(k)] = (r[k] & ~0x3FFFF) | ((M(a + k) - arow) & 0x3FFFF)
        if fix:
            try:
                fix(r, p)
            except PackError as e:
                if bad is None:
                    raise
                bad.setdefault(i, str(e))
        new += struct.pack("<%dI" % (sp // 4), *[p[4 * j] & 0xFFFFFFFF for j in range(sp // 4)])
    new += b"\0" * (al8(end_p) - len(new))
    new += ro[al8(end_r):]
    sec1_syms = {i for i in range(nloc) if syms[i][5] == 1}
    gsect = {nloc + i: q[3] for i, q in enumerate(sorted(c["globals"], key=lambda q: bfd_key(q[0])))}
    secs = dict(c["secs"])
    secs[1] = new
    rel = {}
    for s, rows in c["rel"].items():
        out = []
        if s != 1:
            secs[s] = bytearray(secs[s])
        for off, si, rt, add in rows:
            off2 = M(off) if s == 1 else off
            if si in sec1_syms:
                na = M(add)
                if struct.unpack_from("<I", secs[s], off2)[0] == add:   # REL: the word holds the addend
                    struct.pack_into("<I", secs[s], off2, na)
                add = na
            elif gsect.get(si) == 1:
                raise PackError("%s: relocation against a global symbol of sect 1" % export)
            out.append((off2, si, rt, add))
        rel[s] = out
    secs = {k: bytes(v) for k, v in secs.items()}
    glob = [(nm, M(a) if s == 1 else a, n * sp if nm == g[0][0] else sz, s) for nm, a, sz, s in c["globals"]]
    return build(x, dict(secs=secs, globals=glob, rel=rel))


def def_content(x, size, refs):
    """Placement-free content of a def: SH words, A rows, B rows, records (relocated word ->
    the c-string it points at, ref word -> (A row, flags)), cells -> record index."""
    from write_xff2_def import decode, extract
    c = extract(x)
    w, secs, syms, blks = decode(x)
    secsym = {i: syms[i][5] for i in range(w[3] + 1)}
    S = c["secs"]
    rel = {(s, off): (secsym.get(si), add) for s, rows in c["rel"].items() for off, si, rt, add in rows}

    def cstr(sec, a):
        return S[sec][a:S[sec].index(b"\0", a)]
    sh = [g for g in c["globals"] if g[0].startswith("SH_")][0]
    shw = struct.unpack_from("<10I", S[1], sh[1])
    A = [struct.unpack_from("<3I", S[1], 12 * j) for j in range(shw[6])]
    B = ([struct.unpack_from("<I", S[1], rel[(1, sh[1] + 36)][1] + 4 * j)[0] for j in range(shw[8])]
         if shw[8] else [])
    d = rel[(1, sh[1] + 16)][1]
    recs = []
    for i in range(shw[3]):
        r = []
        for k in range(0, size, 4):
            o = d + i * size + k
            v = struct.unpack_from("<I", S[1], o)[0]
            if (1, o) in rel:
                r.append(("S", cstr(*rel[(1, o)])))
            elif k in refs and v:
                r.append(("A", A[(o - (v & 0x3FFFF)) // 12], v >> 18))
            else:
                r.append(v)
        recs.append(r)
    cells = sorted((g[0], (rel[(4, g[1])][1] - d) // size) for g in c["globals"] if g[3] == 4 and (4, g[1]) in rel)
    return dict(head=(shw[1], shw[2], cstr(*rel[(1, sh[1])])), A=A, B=B, recs=recs, cells=cells)


def preview_layout_acceptance(rrows, prows, tmap, log=print):
    """Convert the retail copy of every def preview also holds (same name, same type) and compare
    with preview's copy: byte-exact, equal up to object placement, or a content revision (the
    differing record fields are listed). A refused conversion fails."""
    from list_nico_sheet_types import retail_registry, preview_registry
    rreg, preg = retail_registry(), preview_registry()
    rsl = descriptor_slots(RETAIL_ISO, RETAIL_BASE_SECTOR * SECTOR)
    psl = descriptor_slots(PREVIEW, 0)
    pby = collections.defaultdict(list)
    for r in prows:
        pby[(r["type"], r["hash"], r["name"])].append(r)
    fails = []
    with open(RETAIL_ISO, "rb") as fr, open(PREVIEW, "rb") as fp:
        for t, rt in sorted(rreg.items()):
            if rt["csv"] not in PREVIEW_LAYOUT or PREVIEW_LAYOUT[rt["csv"]].get("keep_retail"):
                continue
            pt, csv = tmap[t], rt["csv"]
            plan = preview_layout_plan(csv, rsl, psl)
            size, refs = psl[csv][0], psl[csv][1]
            seen, n = set(), collections.Counter()
            why = collections.Counter()
            for r in rrows:
                k = (pt, r["hash"], r["name"])
                if r["type"] != t or k not in pby or k in seen:
                    continue
                seen.add(k)
                pq = {read_xff(fp, q) for q in pby[k]}
                rx = [remap_ref_types(read_xff(fr, q), tmap)[0] for q in rrows if q["type"] == t and q["hash"] == r["hash"]]
                try:
                    ys = [to_preview_layout(q, rt["export"], plan, rsl, csv) for q in rx]
                except PackError as e:
                    if "retail-only" in str(e):
                        n["refused: a retail-only value"] += 1
                        continue
                    if "set slot" not in str(e):
                        n["refused"] += 1
                        fails.append("%s %s: %s" % (csv, r["name"], e))
                        continue
                    why["a dropped retail-only slot is set"] += 1
                    ys = [to_preview_layout(q, rt["export"], plan, rsl, csv, strict=False) for q in rx]
                if any(y in pq for y in ys):
                    n["byte-exact"] += 1
                    continue
                a, b = def_content(ys[0], size, refs), def_content(sorted(pq)[0], size, refs)
                if a == b:
                    n["equal up to placement"] += 1
                    continue
                n["content revised"] += 1
                for f in ("head", "A", "B", "cells"):
                    why[f] += a[f] != b[f]
                if len(a["recs"]) != len(b["recs"]):
                    why["record count"] += 1
                    continue
                for ra, rb in zip(a["recs"], b["recs"]):
                    for j, (u, v) in enumerate(zip(ra, rb)):
                        why["+0x%x" % (4 * j)] += u != v
            log("preview layout %-26s %d defs: %s; revised: %s" % (
                csv, len(seen), ", ".join("%s %d" % kv for kv in n.items()),
                ", ".join("%s %d" % kv for kv in why.most_common() if kv[1])))
            if not n["byte-exact"] and csv not in ALIGN_KEY:
                fails.append("%s: no def converts byte-exact" % csv)
    return fails


# Words the MotionKind rule maps rather than copies: the two bitfields and the 8 function slots.
MOTION_SLOTS = (0xA8, 0xAC, 0xB0, 0xB4, 0xB8, 0xBC, 0xDC, 0xE0)
MOTION_LEAVE = (0xB8, 0xBC)


def motion_row_acceptance(rrows, prows, tmap, log=print):
    """Every motion def (ALIGN_KEY csv) both builds hold: convert the retail copy, align its rows
    with preview's by the animation record at +0x50, and compare row by row.
    Bitfields: each preview bit of +0x68/+0x6C, converted, agrees with preview in at least as many
    rows as the best-agreeing raw retail bit, and in >= 90% (both revisions also edit the flags;
    +0x6C bit 6, the UNRECOVERABLE choice, is reported only).
    Function slots: where both builds set a slot, the converted slot names preview's function at
    least as often as any raw retail slot does (revisions add and move callbacks), and the two
    leave slots +0xB8/+0xBC agree in every such row. Negative control: the earlier slot map
    (retail +0xAC dropped, so retail entry 5 and leave 1 land in +0xB8/+0xBC) with the bitfields
    copied raw must fail both tests."""
    from list_nico_sheet_types import retail_registry, preview_registry
    rreg, preg = retail_registry(), preview_registry()
    rsl = descriptor_slots(RETAIL_ISO, RETAIL_BASE_SECTOR * SECTOR)
    psl = descriptor_slots(PREVIEW, 0)
    old_rule = dict(MOTION_KIND_LAYOUT, drop=(0xAC,), fix=lambda r, p: None)   # bitfields copied raw
    rby, pby = collections.defaultdict(list), collections.defaultdict(list)
    for r in rrows:
        rby[r["hash"]].append(r)
    for r in prows:
        pby[r["hash"]].append(r)
    fails = []
    with open(RETAIL_ISO, "rb") as fr, open(PREVIEW, "rb") as fp:
        cache = {}

        def recs_of(f, by, reg, sl, h):
            if (f.name, h) not in cache:
                rs = by.get(h, [])
                csv = reg[rs[0]["type"]]["csv"] if rs else None
                cache[(f.name, h)] = (def_records(read_xff(f, rs[0]), *sl[csv]) if rs and csv in sl else [])
            return cache[(f.name, h)]

        def key(f, by, reg, sl, rec):
            w = rec[0x50 // 4]
            if not isinstance(w[0], int):
                return None
            R = recs_of(f, by, reg, sl, w[0])
            return str(R[w[1]]) if w[1] < len(R) else None
        for csv in ALIGN_KEY:
            for label, rule in (("map", None), ("negative control (old map)", old_rule)):
                pairs, ndefs = [], 0
                done = set()
                for r in rrows:
                    if rreg[r["type"]]["csv"] != csv or r["hash"] in done:
                        continue
                    ps = [q for q in pby.get(r["hash"], []) if preg[q["type"]]["csv"] == csv and q["name"] == r["name"]]
                    if not ps:
                        continue
                    done.add(r["hash"])
                    raw = read_xff(fr, r)
                    y = to_preview_layout(remap_ref_types(raw, tmap)[0], rreg[r["type"]]["export"],
                                          preview_layout_plan(csv, rsl, psl, rule), rsl, csv, strict=False, bad={})
                    a, b, rr = def_records(y, *psl[csv]), def_records(read_xff(fp, ps[0]), *psl[csv]), def_records(raw, *rsl[csv])
                    ka = [key(fr, rby, rreg, rsl, q) for q in rr]
                    kb = [key(fp, pby, preg, psl, q) for q in b]
                    ndefs += 1
                    sm = difflib.SequenceMatcher(None, ka, kb, autojunk=False)
                    for tag, i1, i2, j1, j2 in sm.get_opcodes():
                        if tag == "equal":
                            pairs += [(rr[i1 + q], a[i1 + q], b[j1 + q]) for q in range(i2 - i1)]
                n = len(pairs)
                bad = []
                worst = []
                for word in (0x68, 0x6C):
                    for bit in range(32):
                        conv = sum((c[word // 4][1] >> bit & 1) == (p[word // 4][1] >> bit & 1) for _, c, p in pairs)
                        best = max(sum((r_[word // 4][1] >> s & 1) == (p[word // 4][1] >> bit & 1) for r_, _, p in pairs)
                                   for s in range(32))
                        if (word, bit) == (0x6C, 6):
                            if rule is None:
                                log("motion rows %-14s +0x6c bit 6 (UNRECOVERABLE, set): agrees %d/%d" % (csv, conv, n))
                            continue
                        worst.append((conv - n, word, bit, conv))
                        if conv < best or conv < 0.9 * n:
                            bad.append("+0x%x bit %d %d/%d (a retail bit agrees %d)" % (word, bit, conv, n, best))
                worst.sort()
                log("motion rows %-14s %-27s %d defs, %d aligned rows; least-agreeing converted bits: %s%s" % (
                    csv, label, ndefs, n, ", ".join("+0x%x.%d %d" % (w, b_, c) for _, w, b_, c in worst[:4]),
                    "; %d bits FAIL" % len(bad) if bad else ""))
                sl_both, sl_eq, sl_best = collections.Counter(), collections.Counter(), collections.Counter()
                rfrefs = rsl[csv][2]
                for r_, c, p in pairs:
                    for off in MOTION_SLOTS:
                        u, v = c[off // 4], p[off // 4]
                        if u != ("v", 0) and v != ("v", 0):
                            sl_both[off] += 1
                            sl_eq[off] += u == v
                for off in MOTION_SLOTS:
                    sl_best[off] = max(sum(r_[t // 4] == p[off // 4] != ("v", 0) for r_, _, p in pairs) for t in rfrefs)
                slot_bad = [off for off in MOTION_SLOTS if sl_both[off] and
                            (sl_eq[off] < sl_best[off] or (off in MOTION_LEAVE and sl_eq[off] != sl_both[off]))]
                log("motion rows %-14s %-27s slots set in both builds, equal (best retail slot): %s%s" % (
                    csv, label, ", ".join("+0x%x %d/%d (%d)" % (o, sl_eq[o], sl_both[o], sl_best[o]) for o in MOTION_SLOTS),
                    "; FAILS at %s" % ["+0x%x" % o for o in slot_bad] if slot_bad else ""))
                if rule is None:
                    bad += ["slot +0x%x" % o for o in slot_bad]
                    if bad or not n:
                        fails.append("%s: aligned-row check fails: %s" % (csv, bad or "no aligned rows"))
                elif not bad or (not any(o in MOTION_LEAVE for o in slot_bad) and sum(sl_both[o] for o in MOTION_LEAVE)):
                    fails.append("%s: the negative control (old slot map, raw bitfields) passed" % csv)
    return fails


def rename_def(x, new):
    """Rename a def: its name string (where SH word 0 points: in sect 1, or a section of its own, as
    Dormin's skelobj, dispobj and colobj defs keep it in sect 4), the SH hash word
    (+4, makeHashValue("SH_" + Type + name)) and every global named after it. -> (xff, new hash).
    A name at the tail of its section is rewritten there; one inside it (strings after it: a skelfocus_def's
    node names) in place when the new one fits its slot (to the next 8-byte boundary, zeros only), else
    appended to the section with every pointer to the old one moved to it. The section is the one SH word 0's
    relocation symbol stands for; a name of no bytes, or one whose slot overlaps the A rows or the SH words, is
    refused."""
    from hash_symbols import make_hash
    from write_xff2_def import build, decode, extract
    c = extract(x)
    sh = [g for g in c["globals"] if g[0].startswith("SH_")][0]
    s1 = bytearray(c["secs"][1])
    a = [(q[1], q[3]) for q in c["rel"].get(1, []) if q[0] == sh[1]]
    w, _, syms, _ = decode(x)
    if len(a) != 1 or not 0 < a[0][0] <= w[3]:
        raise PackError("%s: SH word 0 is not relocated against a section" % sh[0])
    ns, a = syms[a[0][0]][5], [a[0][1]]
    if ns not in c["secs"] or b"\0" not in c["secs"][ns][a[0]:]:
        raise PackError("%s: SH word 0 does not point at a name" % sh[0])
    if ns != 1:
        return rename_def_own_section(x, c, sh, ns, a[0], new)
    end = s1.index(b"\0", a[0])
    old = bytes(s1[a[0]:end]).decode("latin1")
    if not old or not sh[0].endswith(old):
        raise PackError("%s: SH symbol does not end with the name %r" % (sh[0], old))
    keep = ((0, 12 * struct.unpack_from("<I", s1, sh[1] + 24)[0]), (sh[1], sh[1] + 40))
    if any(a[0] < hi and lo < al8(end + 1) for lo, hi in keep):
        raise PackError("%s: the name at sect 1 +0x%x overlaps the A rows or the SH words" % (sh[0], a[0]))
    tname = sh[0][3:len(sh[0]) - len(old)]
    nloc = decode(x)[0][3] + 1
    if any(si >= nloc for rows in c["rel"].values() for _, si, _, _ in rows):
        raise PackError("%s: relocation against a global (its index moves with the rename)" % sh[0])
    h = make_hash("SH_" + tname + new)
    nb = new.encode("latin1") + b"\0"
    rels = dict(c["rel"])
    if end == len(s1) - 1:
        s1 = s1[:a[0]] + nb
    else:
        slot = al8(end + 1) - a[0]
        if len(nb) <= slot and not any(s1[end + 1:a[0] + slot]):
            s1[a[0]:a[0] + slot] = nb + bytes(slot - len(nb))
        else:
            s1[a[0]:end + 1] = bytes(end + 1 - a[0])
            at = len(s1)
            s1 += nb
            rows = [list(q) for q in rels.get(1, [])]
            for q in rows:
                if q[1] == 1 and q[3] == a[0]:
                    q[3] = at
                    struct.pack_into("<I", s1, q[0], at)
            rels[1] = [tuple(q) for q in rows]
    struct.pack_into("<I", s1, sh[1] + 4, h)
    secs = dict(c["secs"])
    secs[1] = bytes(s1)
    glob = [((nm[:len(nm) - len(old)] + new) if nm.endswith(old) else nm, ad, sz, s)
            for nm, ad, sz, s in c["globals"]]
    return build(x, dict(secs=secs, globals=glob, rel=rels)), h


def rename_def_own_section(x, c, sh, ns, at, new):
    """rename_def for a name that is the whole of section ns (no other word points into it)."""
    from hash_symbols import make_hash
    from write_xff2_def import build, decode
    sec = c["secs"][ns]
    end = sec.index(b"\0", at)
    w, _, syms, _ = decode(x)
    nloc = w[3] + 1
    if at != 0 or end != len(sec) - 1 or any(q[1] < nloc and syms[q[1]][5] == ns and q[0] != sh[1]
                                             for rows in c["rel"].values() for q in rows):
        raise PackError("%s: the name's section %d holds more than the name" % (sh[0], ns))
    old = bytes(sec[:end]).decode("latin1")
    if not old or not sh[0].endswith(old):
        raise PackError("%s: SH symbol does not end with the name %r" % (sh[0], old))
    if any(si >= nloc for rows in c["rel"].values() for _, si, _, _ in rows):
        raise PackError("%s: relocation against a global (its index moves with the rename)" % sh[0])
    h = make_hash("SH_" + sh[0][3:len(sh[0]) - len(old)] + new)
    s1 = bytearray(c["secs"][1])
    struct.pack_into("<I", s1, sh[1] + 4, h)
    secs = dict(c["secs"])
    secs[1] = bytes(s1)
    secs[ns] = new.encode("latin1") + b"\0"
    glob = [((nm[:len(nm) - len(old)] + new) if nm.endswith(old) else nm, ad, sz, s)
            for nm, ad, sz, s in c["globals"]]
    return build(x, dict(secs=secs, globals=glob, rel=dict(c["rel"]))), h


def al8(n):
    return (n + 7) & ~7


def bfd_key(name):
    from write_xff2_def import bfd_hash
    return bfd_hash(name) % 4051


def entries_from_blob(blob, tmap=None, fmt="retail"):
    """Parsed group (payload format fmt) -> write_group_blob input, optionally with type ids mapped."""
    out = []
    for e in parse_group_blob(blob):
        x, t = e["xff"], e["type"]
        if tmap is not None:
            x, _ = remap_ref_types(x, tmap)
            t = tmap[t]
        out.append(dict(type=t, hash=e["hash"], name_raw=e["name_raw"], xff=x,
                        pl=parse_payload(e["payload"], fmt) if e["f3"] else None))
    return out


# ---------------------------------------------------------------------------------- self-test


def self_test():
    for p in (RETAIL_ISO, PREVIEW):
        if not os.path.exists(p):
            print("SELFTEST_VERDICT: UNMEASURED (%s absent -- NOT a pass)" % p)
            return 3
    fails = []
    rb = RETAIL_BASE_SECTOR * SECTOR
    rows = index_nico(RETAIL_ISO, rb)
    # 1. group size identity and payload regeneration
    by_g = collections.defaultdict(list)
    for r in rows:
        by_g[r["g"]].append(r)
    bad_size = sum(1 for g, rs in by_g.items()
                   if 4 + 16 * len(rs) + sum(r["size"] + r["f3"] for r in rs) != rs[0]["gsize"])
    if bad_size:
        fails.append("%d groups whose size != 4 + 16n + sum(entry_size) + sum(field3)" % bad_size)
    rnd = random.Random(7)
    S = rnd.sample([r for r in rows if r["f3"]], 3000)
    ok = 0
    with open(RETAIL_ISO, "rb") as f:
        for r in S:
            p = read_payload(f, r)
            pl = parse_payload(p)
            if write_payload(pl, r["poff"] - r["gstart"]) == p and all(s["pad"].count(0) == len(s["pad"])
                                                                       for s in pl["subs"]):
                ok += 1
    prow = index_nico(PREVIEW, 0)
    okp = 0
    with open(PREVIEW, "rb") as f:
        for r in rnd.sample([r for r in prow if r["f3"]], 3000):
            p = read_payload(f, r)
            if write_payload(parse_payload(p, "preview"), r["poff"] - r["gstart"], "preview") == p:
                okp += 1
    print("payload regeneration byte-exact: retail format %d/3000, preview format %d/3000 sampled"
          % (ok, okp))
    if ok != 3000 or okp != 3000:
        fails.append("payload regeneration %d/3000 retail, %d/3000 preview" % (ok, okp))
    # 2. group round trip (parse -> regenerate every payload -> write), 24 groups + the largest
    sizes = sorted(by_g, key=lambda g: by_g[g][0]["gsize"])
    pick = sorted(set(rnd.sample(sorted(by_g), 23) + [sizes[-1], 38]))
    ok = 0
    for g in pick:
        blob = read_group(RETAIL_ISO, rb, g)
        if write_group_blob(entries_from_blob(blob)) == blob:
            ok += 1
        else:
            fails.append("group %d does not round-trip" % g)
    print("group round trip byte-exact %d/%d (incl. largest group %d, %d bytes)"
          % (ok, len(pick), sizes[-1], by_g[sizes[-1]][0]["gsize"]))
    # negative control: one changed payload byte must show
    blob = read_group(RETAIL_ISO, rb, 38)
    ents = entries_from_blob(blob)
    e = next(e for e in ents if e["pl"])
    e["pl"]["subs"][0]["data"] = bytes([e["pl"]["subs"][0]["data"][0] ^ 1]) + e["pl"]["subs"][0]["data"][1:]
    if write_group_blob(ents) == blob:
        fails.append("negative control: mutated payload still equals the group")
    # 3. preview-id output against a preview group holding the same entries
    from list_nico_sheet_types import preview_registry, retail_registry, type_map
    tmap = type_map(retail_registry(), preview_registry())
    pg = collections.defaultdict(list)
    for r in prow:
        pg[r["g"]].append(r)
    pkey = {tuple((r["hash"], r["name"]) for r in rs): g for g, rs in pg.items()}
    pairs = [(g, pkey[k]) for g, rs in by_g.items()
             for k in [tuple((r["hash"], r["name"]) for r in rs)] if k in pkey]
    same = same_pay = 0
    diff = []
    for gr, gp in pairs:
        rblob = read_group(RETAIL_ISO, rb, gr)
        pblob = read_group(PREVIEW, 0, gp)
        try:
            out = write_group_blob(entries_from_blob(rblob, tmap), "preview")
        except (KeyError, TypeError):
            out = None
        if out == pblob:
            same += 1
            same_pay += any(r["f3"] for r in by_g[gr])
            continue
        # A differing pair must differ in an entry's content (def after the id remap, or payload
        # data); a pair whose every entry matches and still differs is a packer defect.
        pe = parse_group_blob(pblob)
        why = collections.Counter()
        for re_, pe_ in zip(entries_from_blob(rblob, tmap), pe):
            if re_["xff"] != pe_["xff"]:
                why["def"] += 1
            pd = [s["data"] for s in re_["pl"]["subs"]] if re_["pl"] else []
            qd = [s["data"] for s in parse_payload(pe_["payload"], "preview")["subs"]] if pe_["f3"] else []
            if pd != qd:
                why["payload"] += 1
        if not why:
            fails.append("retail group %d / preview group %d: every entry matches, blob differs" % (gr, gp))
        diff.append(why)
    agg = collections.Counter(k for w in diff for k in w if w[k])
    print("retail/preview group pairs with identical entry lists: %d; preview-target pack == preview "
          "group: %d/%d (%d of them carry payloads); the %d others each hold a differing entry (pairs with a differing def %d, "
          "with a differing payload %d)" % (len(pairs), same, len(pairs), same_pay, len(diff), agg["def"], agg["payload"]))
    if not pairs or not same_pay:
        fails.append("no retail group packs to its preview counterpart byte-exact")
    # 4. retail -> preview record layout over every def both builds hold under one name
    fails += preview_layout_acceptance(rows, prow, tmap)
    fails += motion_row_acceptance(rows, prow, tmap)
    fails += edit_def_selftest(prow)
    # 5. rename_def: every preview StageConf renamed away and back is byte-exact, and the SH hash
    # it writes is the TOC hash of the def that carries that name
    ok = n = 0
    preg = preview_registry()
    with open(PREVIEW, "rb") as f:
        for r in prow:
            if preg[r["type"]]["csv"] != "stage_conf":
                continue
            n += 1
            x = read_xff(f, r)
            y, h1 = rename_def(x, "Q" + r["name"])
            z, h2 = rename_def(y, r["name"])
            ok += z == x and h2 == r["hash"] and h1 != r["hash"]
    print("rename_def round trip over preview StageConf defs: %d/%d" % (ok, n))
    if not n or ok != n:
        fails.append("rename_def round trip %d/%d" % (ok, n))
    # 6. rename_def on every unique retail def whose name has a section of its own (Dormin's colobj, dispobj,
    # skelobj, skelfocus, se-package): renamed away and back is byte-exact and sect 1 changes only in the SH hash
    # word. Negative control: SH word 0 relocated against sect 1 (a zero word at the A rows) is refused.
    from write_xff2_def import decode as xdecode, extract as xextract
    ok = n = neg = refused = 0
    seen = set()
    with open(RETAIL_ISO, "rb") as f:
        for r in rows:
            if (r["hash"], r["xs"]) in seen:
                continue
            seen.add((r["hash"], r["xs"]))
            x = read_xff(f, r)
            c = xextract(x)
            shs = [g for g in c["globals"] if g[0].startswith("SH_")]
            q = [q for q in c["rel"].get(1, []) if shs and q[0] == shs[0][1]]
            w, _, syms, _ = xdecode(x)
            if len(q) != 1 or not 0 < q[0][1] <= w[3] or syms[q[0][1]][5] == 1:
                continue
            try:
                y, h1 = rename_def(x, "Q" + r["name"])
            except PackError:
                refused += 1    # the section holds more than the name: refused, never written over
                continue
            n += 1
            z, h2 = rename_def(y, r["name"])
            s1x, s1y = xextract(x)["secs"][1], xextract(y)["secs"][1]
            same1 = len(s1x) == len(s1y) and all(s1x[i] == s1y[i] for i in range(len(s1x))
                                                 if not shs[0][1] + 4 <= i < shs[0][1] + 8)
            # Two globals in one bfd bucket keep the order they are given (KITE's dispobj): the same content.
            cz, cx = xextract(z), xextract(x)
            back = z == x or (cz["secs"] == cx["secs"] and cz["rel"] == cx["rel"] and
                              sorted(cz["globals"]) == sorted(cx["globals"]))
            ok += back and h2 == r["hash"] and h1 != r["hash"] and same1
            if n == 1:
                bad = dict(c)
                bad["rel"] = dict(c["rel"])
                bad["rel"][1] = [(o, 1 if o == shs[0][1] else si, t, ad) for o, si, t, ad in c["rel"][1]]
                from write_xff2_def import build as xbuild
                try:
                    rename_def(xbuild(x, bad), "QQ")
                except PackError:
                    neg = 1
    print("rename_def round trip over retail defs whose name has its own section: %d/%d (%d more refused: the "
          "section holds more than the name); sect-1 negative control refused: %d" % (ok, n, refused, neg))
    if not n or ok != n or not neg:
        fails.append("rename_def own-section round trip %d/%d, negative control %d" % (ok, n, neg))
    for m in fails:
        print("  FAIL: " + m)
    print("SELFTEST_VERDICT: %s" % ("FAIL" if fails else "PASS"))
    return 2 if fails else 0


def def_parts(x):
    """-> dict(s1, count, def_off, A=[(0, hash, type word)], rel1={offset: symidx}, secs, syms) of a def."""
    from write_xff2_def import decode, extract
    w, secs, syms, blks = decode(x)
    c = extract(x)
    sh = [g for g in c["globals"] if g[0].startswith("SH_")][0]
    s1 = secs[1][7]
    shw = struct.unpack_from("<10I", x, s1 + sh[1])
    A = [struct.unpack_from("<3I", x, s1 + 12 * i) for i in range(shw[6])]
    rel1 = {r[0]: r for r in c["rel"].get(1, [])}
    B = (list(struct.unpack_from("<%dI" % shw[8], c["secs"][1], rel1[sh[1] + 36][3]))
         if shw[8] and sh[1] + 36 in rel1 else [])
    return dict(s1=s1, count=shw[3], def_off=shw[4], A=A, B=B, secs=c["secs"], syms=syms,
                rel1={k: r[1] for k, r in rel1.items()}, sh=sh[1], c=c)


def def_record_refs(x, size, roffs):
    """Reference fields of a def: [(file offset, A-row index, row index)]. A PS2 reference is the
    self-relative u32 (row << 18 | field - A-row); the runtime reads it the same way
    (initAnimDefSegOneElement, MANAGER 0x4027A2C0: back = v & 0x3ffff, row = v >> 18 & 0xfff)."""
    p = def_parts(x)
    out = []
    for i in range(p["count"]):
        for o in roffs:
            fa = p["def_off"] + i * size + o
            v = struct.unpack_from("<I", x, p["s1"] + fa)[0]
            if v == 0:
                continue
            j, rem = divmod(fa - (v & 0x3FFFF), 12)
            if rem or not 0 < j < len(p["A"]):
                raise PackError("reference at +0x%x does not land on an A row" % fa)
            out.append((p["s1"] + fa, j, (v >> 18) & 0xFFF))
    return out


def def_records(x, size, roffs, froffs=()):
    """Placement-free content of each record: a reference field -> (target hash, row), a
    relocated word -> ("S", the c-string it points at), a set function slot (froffs; the value
    indexes the def's B table of function-name hashes) -> ("F", hash), any other word -> ("v", u32)."""
    p = def_parts(x)
    refs = collections.defaultdict(dict)
    for off, j, row in def_record_refs(x, size, roffs):
        rel = off - p["s1"] - p["def_off"]
        refs[rel // size][rel % size] = (p["A"][j][1], row)
    out = []
    for i in range(p["count"]):
        a = p["def_off"] + i * size
        w = struct.unpack_from("<%dI" % (size // 4), x, p["s1"] + a)
        rec = []
        for k in range(size // 4):
            if 4 * k in roffs:
                rec.append(refs[i].get(4 * k, ("v", w[k])))
            elif 4 * k in froffs and w[k]:
                rec.append(("F", p["B"][w[k]] if w[k] < len(p["B"]) else ("bad index", w[k])))
            elif a + 4 * k in p["rel1"]:
                d = p["secs"].get(p["syms"][p["rel1"][a + 4 * k]][5], b"")
                rec.append(("S", d[w[k]:d.index(b"\0", w[k])] if b"\0" in d[w[k]:] else w[k]))
            else:
                rec.append(("v", w[k]))
        out.append(tuple(rec))
    return out


# ------------------------------------------------------------------- cross-revision rows, graft


def _cstr(b, a):
    return bytes(b[a:b.index(b"\0", a)])


def portable_records(x, size, refs, frefs):
    """Records of a def as word specs edit_def can place in another def: ("v", u32), ("S", bytes),
    ("A", target hash, A-row type word, row) for a set reference, ("F", function hash) for a set
    function slot."""
    p = def_parts(x)
    out = []
    for i in range(p["count"]):
        a = p["def_off"] + i * size
        w = struct.unpack_from("<%dI" % (size // 4), x, p["s1"] + a)
        rec = []
        for k in range(size // 4):
            o, v = a + 4 * k, w[k]
            if 4 * k in refs and v:
                j, rem = divmod(o - (v & 0x3FFFF), 12)
                if rem or not 0 < j < len(p["A"]):
                    raise PackError("record %d +0x%x: reference does not land on an A row" % (i, 4 * k))
                rec.append(("A", p["A"][j][1], p["A"][j][2], (v >> 18) & 0xFFF))
            elif 4 * k in frefs and v:
                if v >= len(p["B"]):
                    raise PackError("record %d +0x%x: function index %d past the B table" % (i, 4 * k, v))
                rec.append(("F", p["B"][v]))
            elif o in p["rel1"]:
                rec.append(("S", _cstr(p["secs"][p["syms"][p["rel1"][o]][5]], v)))
            else:
                rec.append(("v", v))
        out.append(tuple(rec))
    return out


def def_cells(x, size):
    """[(cell symbol, record index)]: the .sdata globals a def exports, each relocated to a record."""
    p = def_parts(x)
    c = p["c"]
    rel4 = {q[0]: q[3] for q in c["rel"].get(4, [])}
    return sorted((g[0], (rel4[g[1]] - p["def_off"]) // size) for g in c["globals"]
                  if g[3] == 4 and g[1] in rel4 and rel4[g[1]] >= p["def_off"])


def spec_content(w):
    """A portable word as def_records shows it."""
    return (w[1], w[3]) if w[0] == "A" else w


def edit_def(x, size, refs, frefs, inserts=None, sets=None):
    """Add records to a def and fill words of its records. inserts: {k: [portable records]}, placed
    before old record k (0 <= k <= count; count appends); sets: {(old record, offset): spec} for a
    word that is 0 and not relocated. The A rows, B entries (function hashes) and strings the new
    words need are added at the end of the A table, the end of the B table and before the records.
    Every object of sect 1 after an insertion point moves by a multiple of 8, and relocations,
    symbols, the SH header and the self-relative reference words move with it. The result is
    checked: def_records of every old record is unchanged apart from `sets`, the new ones equal
    their specs."""
    from write_xff2_def import build, decode
    inserts = {k: list(v) for k, v in (inserts or {}).items() if v}
    sets = dict(sets or {})
    p = def_parts(x)
    c = p["c"]
    w, secs, syms, blks = decode(x)
    nloc = w[3] + 1
    S1 = c["secs"][1]
    sh, d, n = p["sh"], p["def_off"], p["count"]
    nA, nB = len(p["A"]), len(p["B"])
    if any(si >= nloc for rows in c["rel"].values() for _, si, _, _ in rows):
        raise PackError("edit_def: a relocation against a global symbol")
    if any(not 0 <= k <= n for k in inserts):
        raise PackError("edit_def: insertion point outside 0..%d" % n)
    sec1sym = [i for i in range(1, nloc) if syms[i][5] == 1][0]
    rel1 = {q[0]: q for q in c["rel"].get(1, [])}
    bofs = rel1[sh + 36][3] if nB else None
    akey = {}
    for j in range(1, nA):
        akey.setdefault((p["A"][j][1], p["A"][j][2] & 0x3FF), j)
    bidx = {h: i for i, h in enumerate(p["B"]) if i}
    newA, newB, strs = [], [], collections.OrderedDict()
    specs = [s for recs in inserts.values() for r in recs for s in r] + list(sets.values())
    for s in specs:
        if s[0] == "A" and (s[1], s[2] & 0x3FF) not in akey:
            akey[(s[1], s[2] & 0x3FF)] = nA + len(newA)
            newA.append(s[1:3])
        elif s[0] == "F" and s[1] not in bidx:
            if not nB:
                raise PackError("edit_def: no B table for function 0x%08x" % s[1])
            bidx[s[1]] = nB + len(newB)
            newB.append(s[1])
        elif s[0] == "S" and s[1] not in strs:
            strs[s[1]] = sum(len(v) + 1 for v in strs)
    for (i, off), s in sets.items():
        o = d + i * size + off
        if struct.unpack_from("<I", S1, o)[0] or o in rel1:
            raise PackError("edit_def: record %d +0x%x is set; only an empty word is filled" % (i, off))

    def pad8(b):
        return bytes(b) + b"\0" * (-len(b) % 8)
    chunks = []          # (position in the old sect 1, order at one position, bytes, tag)
    if newA:
        chunks.append((12 * nA, 0, pad8(b"".join(struct.pack("<3I", 0, h, tw) for h, tw in newA)), "A"))
    if newB:
        chunks.append((bofs + 4 * nB, 1, pad8(struct.pack("<%dI" % len(newB), *newB)), "B"))
    if strs:
        chunks.append((d, 2, pad8(b"".join(k + b"\0" for k in strs)), "S"))
    added = sum(len(v) for v in inserts.values())
    for k, recs in sorted(inserts.items()):
        body = b"\0" * (size * len(recs))
        if k == n:
            body += b"\0" * (-(size * added) % 8)
        chunks.append((d + k * size, 3, body, ("R", k)))
    if added and n not in inserts:
        chunks.append((d + n * size, 3, b"\0" * (-(size * added) % 8), ("R", n)))
    chunks.sort(key=lambda q: (q[0], q[1]))

    def M(off):
        return off + sum(len(q[2]) for q in chunks if q[0] <= off)
    new = bytearray()
    prev, at = 0, {}
    for pos, _, body, tag in chunks:
        new += S1[prev:pos]
        at[tag] = len(new)
        new += body
        prev = pos
    new += S1[prev:]
    newcount = n + added
    start = at[("R", 0)] if 0 in inserts else M(d)      # the record array's new start

    def put(o, v):
        struct.pack_into("<I", new, o, v & 0xFFFFFFFF)
    newrel = []

    def encode(o, s):
        if s[0] == "v":
            put(o, s[1])
        elif s[0] == "F":
            put(o, bidx[s[1]])
        elif s[0] == "S":
            a = at["S"] + strs[s[1]]
            put(o, a)
            newrel.append((o, sec1sym, 2, a))
        else:
            j = akey[(s[1], s[2] & 0x3FF)]
            back = o - 12 * j
            if not 0 < back <= 0x3FFFF or s[3] > 0xFFF:
                raise PackError("edit_def: reference at 0x%x out of encoding range" % o)
            put(o, (s[3] << 18) | back)
    for i in range(n):
        for k in refs:
            o = d + i * size + k
            v = struct.unpack_from("<I", S1, o)[0]
            if v:
                arow = o - (v & 0x3FFFF)
                put(M(o), (v & ~0x3FFFF) | (M(o) - arow))
    for (i, off), s in sets.items():
        encode(M(d + i * size + off), s)
    for k, recs in inserts.items():
        base = at[("R", k)]
        for q, rec in enumerate(recs):
            if len(rec) != size // 4:
                raise PackError("edit_def: record of %d words for a %d-byte struct" % (len(rec), size))
            for kk, s in enumerate(rec):
                encode(base + q * size + 4 * kk, s)
    nsh = M(sh)
    struct.pack_into("<I", new, nsh + 12, newcount)
    struct.pack_into("<I", new, nsh + 24, nA + len(newA))
    struct.pack_into("<I", new, nsh + 32, nB + len(newB))
    secs_out = dict(c["secs"])
    for s in secs_out:
        if s != 1:
            secs_out[s] = bytearray(secs_out[s])
    secs_out[1] = new
    rel = {}
    for s, rows in c["rel"].items():
        out = []
        for off, si, rt, add in rows:
            off2 = M(off) if s == 1 else off
            if syms[si][5] == 1:
                na = start if (s, off) == (1, sh + 16) else M(add)
                if struct.unpack_from("<I", secs_out[s], off2)[0] == add:
                    struct.pack_into("<I", secs_out[s], off2, na)
                add = na
            out.append((off2, si, rt, add))
        rel[s] = out
    if newrel:
        if 1 not in rel or not rel[1]:
            raise PackError("edit_def: the def has no sect-1 relocation block for a new string")
        rel[1] = sorted(rel[1] + newrel, key=lambda q: q[0])
    glob = []
    for nm, a, sz, s in c["globals"]:
        if s == 1 and a == d:
            glob.append((nm, start, sz + size * added, s))
        else:
            glob.append((nm, M(a) if s == 1 else a, sz, s))
    y = build(x, dict(secs={k: bytes(v) for k, v in secs_out.items()}, globals=glob, rel=rel))
    # check
    old = def_records(x, size, refs, frefs)
    got = def_records(y, size, refs, frefs)
    want = [list(r) for r in old]
    for (i, off), s in sets.items():
        want[i][off // 4] = spec_content(s)
    seq = []
    for i in range(n + 1):
        seq += [[spec_content(s) for s in r] for r in inserts.get(i, [])]
        if i < n:
            seq.append(want[i])
    if [list(r) for r in got] != seq:
        bad = [i for i, (a, b) in enumerate(zip(got, seq)) if list(a) != b]
        raise PackError("edit_def: rebuilt def disagrees with its specification at records %s" % bad[:5])
    return y


def make_def(donor, name, size, records, refs=(), frefs=(), cells=None):
    """A new def named `name` holding exactly `records` (portable records, as edit_def takes), in the container
    shape of `donor`, a def of the same sheet type. Sect 1 is laid out as the compiler lays a def: A table, B table,
    strings, records, SH header, name, each block 8-aligned. The donor's SH type word and the .sdata cells that point
    at its records are kept, renamed with the def; `cells` ({donor global: new name}) renames a cell whose name does
    not end with the donor's (ControlMode_DEMOCHAR_DEFAULT). -> (xff, SH hash). The result is checked with
    def_records."""
    from hash_symbols import make_hash
    from write_xff2_def import build, decode
    p = def_parts(donor)
    c = p["c"]
    w, secs, syms, blks = decode(donor)
    nloc = w[3] + 1
    if any(si >= nloc for rows in c["rel"].values() for _, si, _, _ in rows):
        raise PackError("make_def: a relocation against a global symbol")
    sec1sym = [i for i in range(1, nloc) if syms[i][5] == 1][0]
    S1 = c["secs"][1]
    sh = p["sh"]
    shw = struct.unpack_from("<10I", S1, sh)
    old = _cstr(S1, shw[0])
    shname = [g for g in c["globals"] if g[0].startswith("SH_")][0][0]
    if not shname.endswith(old.decode("latin1")):
        raise PackError("make_def: SH symbol %s does not end with the def name" % shname)
    tname = shname[3:len(shname) - len(old)]
    # The compiler emits the A rows and the B entries in reverse order of first use (every retail def checked).
    auses, buses, strs = [], [], collections.OrderedDict()
    for r in records:
        if len(r) != size // 4:
            raise PackError("make_def: record of %d words for a %d-byte struct" % (len(r), size))
        for s in r:
            if s[0] == "A" and (s[1], s[2]) not in auses:
                auses.append((s[1], s[2]))
            elif s[0] == "F" and s[1] not in buses:
                buses.append(s[1])
            elif s[0] == "S" and s[1] not in strs:
                strs[s[1]] = sum(len(v) + 1 for v in strs)
    arows = [(0, 0, 0)] + [(0, hh, tw) for hh, tw in reversed(auses)]
    akey = {(a[1], a[2] & 0x3FF): j for j, a in enumerate(arows) if j}
    bhash = [0] + list(reversed(buses))
    bidx = {hh: j for j, hh in enumerate(bhash) if j}
    if bidx and not p["B"]:
        raise PackError("make_def: the donor has no B table for function slots")

    def pad8(b):
        return bytearray(b) + b"\0" * (-len(b) % 8)
    new = pad8(b"".join(struct.pack("<3I", *a) for a in arows))
    bofs = len(new) if p["B"] else 0
    if p["B"]:
        new += pad8(struct.pack("<%dI" % len(bhash), *bhash))
    sofs = len(new)
    new += pad8(b"".join(k + b"\0" for k in strs))
    recs = len(new)
    new += pad8(bytes(size * len(records)))
    nsh = len(new)
    new += bytes(40)
    nname = len(new)
    new += name.encode("latin1") + b"\0"
    rel1 = []
    for i, r in enumerate(records):
        for k, s in enumerate(r):
            o = recs + i * size + 4 * k
            if s[0] == "v":
                v = s[1]
            elif s[0] == "F":
                v = bidx[s[1]]
            elif s[0] == "S":
                v = sofs + strs[s[1]]
                rel1.append((o, sec1sym, 2, v))
            else:
                back = o - 12 * akey[(s[1], s[2] & 0x3FF)]
                if not 0 < back <= 0x3FFFF or s[3] > 0xFFF:
                    raise PackError("make_def: reference at 0x%x out of encoding range" % o)
                v = (s[3] << 18) | back
            struct.pack_into("<I", new, o, v & 0xFFFFFFFF)
    h = make_hash("SH_" + tname + name)
    struct.pack_into("<10I", new, nsh, nname, h, shw[2], len(records), recs, shw[5], len(arows), 0, len(bhash)
                     if p["B"] else shw[8], bofs)
    sh_targets = {0: nname, 16: recs, 28: 0, 36: bofs}
    for off, si, rt, add in c["rel"].get(1, []):
        if sh <= off < sh + 40:
            if off - sh not in sh_targets:
                raise PackError("make_def: SH +0x%x relocated, not a known pointer" % (off - sh))
            rel1.append((nsh + off - sh, si, rt, sh_targets[off - sh]))
        elif not (p["def_off"] <= off < p["def_off"] + p["count"] * size):
            raise PackError("make_def: a donor relocation at 0x%x outside the records and SH" % off)
    secs_out = {k: bytearray(v) for k, v in c["secs"].items()}
    secs_out[1] = new
    rel = {1: sorted(rel1, key=lambda q: q[0])}
    for s, rows in c["rel"].items():
        if s == 1:
            continue
        out = []
        for off, si, rt, add in rows:
            if syms[si][5] == 1:
                k, rem = divmod(add - p["def_off"], size)
                if rem or not 0 <= k < len(records):
                    raise PackError("make_def: sect %d cell points at donor record %d, past the new records" % (s, k))
                na = recs + k * size
                if struct.unpack_from("<I", secs_out[s], off)[0] == add:
                    struct.pack_into("<I", secs_out[s], off, na)
                add = na
            out.append((off, si, rt, add))
        rel[s] = out
    oname = old.decode("latin1")
    glob = []
    for nm, a, sz, s in c["globals"]:
        nm2 = nm[:len(nm) - len(oname)] + name if nm.endswith(oname) else (cells or {}).get(nm, nm)
        if s == 1 and a == p["def_off"]:
            glob.append((nm2, recs, size * len(records), s))
        elif s == 1 and a == sh:
            glob.append((nm2, nsh, sz, s))
        elif s == 1:
            raise PackError("make_def: donor global %s in sect 1 is neither the records nor SH" % nm)
        else:
            glob.append((nm2, a, sz, s))
    y = build(donor, dict(secs={k: bytes(v) for k, v in secs_out.items()}, globals=glob, rel=rel))
    got = def_records(y, size, list(refs), list(frefs))
    want = [[spec_content(s) for s in r] for r in records]
    if [list(r) for r in got] != want:
        bad = [i for i, (a, b) in enumerate(zip(got, want)) if list(a) != b]
        raise PackError("make_def: rebuilt def disagrees with its records at %s" % bad[:5])
    return y, h


def edit_def_selftest(prows, log=print):
    """edit_def on preview defs of the grafted kinds: an empty edit is byte-exact; appending (and,
    for a control-assign, inserting) records that need a new A row, B entry and string keeps
    every old record (edit_def's own check) and the result decodes (def_record_refs)."""
    from list_nico_sheet_types import preview_registry
    preg = preview_registry()
    psl = descriptor_slots(PREVIEW, 0)
    want = {"control-mode", "control-def", "control-assign", "ph_motion_def", "ph_motion_orient",
            "else_orient_def", "animobj_def", "eff-def", "motion-orient-def"}
    seen, fails = collections.Counter(), []
    ident = edits = 0
    with open(PREVIEW, "rb") as f:
        for r in prows:
            csv = preg[r["type"]]["csv"]
            if csv not in want or seen[csv] >= 3:
                continue
            x = read_xff(f, r)
            size, refs, frefs = psl[csv]
            p = def_parts(x)
            if not p["count"]:
                continue
            seen[csv] += 1
            try:
                ident += edit_def(x, size, refs, frefs) == x
                rec = list(portable_records(x, size, refs, frefs)[0])
                for k in range(len(rec)):
                    if 4 * k in refs:
                        rec[k] = ("A", 0x12345678, r["type"], 3)       # a new A row
                        break
                for k in range(len(rec)):
                    if 4 * k in frefs and p["B"]:
                        rec[k] = ("F", 0x9ABCDEF0)                    # a new B entry
                        break
                for k in range(len(rec)):
                    if rec[k][0] == "S":
                        rec[k] = ("S", b"grafted row")              # a new string
                        break
                ins = {p["count"]: [tuple(rec), tuple(rec)]}
                if csv == "control-assign" and p["count"] > 1:
                    ins[0] = ins[1] = [tuple(rec)]
                y = edit_def(x, size, refs, frefs, ins)
                def_record_refs(y, size, refs)
                edits += def_parts(y)["count"] == p["count"] + sum(len(v) for v in ins.values())
            except PackError as e:
                fails.append("edit_def %s %s: %s" % (csv, r["name"], e))
    n = sum(seen.values())
    log("edit_def over %d preview defs of %d kinds: empty edit byte-exact %d/%d, records added and decoded %d/%d"
        % (n, len(seen), ident, n, edits, n))
    if not n or ident != n or edits != n:
        fails.append("edit_def self-test %d/%d byte-exact, %d/%d edits" % (ident, n, edits, n))
    return fails


# A reference into these is decided by aligning the two builds' rows on the record the +0x50
# animation reference names (both builds revised the rows' other words).
ALIGN_KEY = {"ph_motion_def": 0x50, "motion-def": 0x50}
class PackError(Exception):
    pass


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    if a.self_test:
        return self_test()
    ap.print_usage()
    return 2


if __name__ == "__main__":
    try:
        sys.exit(main())
    except SystemExit:
        raise
    except BaseException as ex:  # noqa: BLE001
        import traceback
        traceback.print_exc()
        print("UNMEASURED: crashed (%s)" % ex)
        sys.exit(3)

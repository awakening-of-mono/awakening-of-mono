#!/usr/bin/env python3
"""Dump the NICO.DAT xff2 module that DEFINES a symbol: sections, symbol table, relocations.

NICO.DAT is a packed stream of UNALIGNED `xff2` modules (the def/param modules this tool
reads can only be read from NICO.DAT itself).

This is the instrument behind the `ScriptSpriteMenuObjDef_*` / `SkelFocusDef_*` / `FsEffect_*`
derivations in src/link/link_globals.cpp.  Every one of those names is a sect=0 SHN_UNDEF import
in GAMECORE.XFF with sym.addr 0 and addend 0 -- it appears in NONE of the 13 module symbol tables
in tools/, so NICO.DAT is the only oracle that can say what the cell holds.  What it holds is
typically a 4-byte cell whose stored word is a RELOCATION ADDEND against the module's own sect-1
SECTION symbol, i.e. `sect-1 load base + addend`: a load-time pointer with NO static absolute.
0 is then the DERIVED un-linked import word, not a chosen value.

    python tools/dump_nico_module.py --name ScriptSpriteMenuObjDef_SPRITE_CHOOSE_LANGUAGE_LAYOUT
    python tools/dump_nico_module.py --offset 0x45F2CC78
    python tools/dump_nico_module.py --self-test
    python tools/dump_nico_module.py --retail --name SCRConditionGameObjAddMotionCheck

--retail reads the PAL disc's NICO.DAT, which spans NICO.DAT + XAB..XAE (an ISO9660 file stops at 4 GB),
as one stream; offsets are into that stream.

--name scans the whole 2.7 GB file (~1-3 min) and reports EVERY hit; NICO.DAT stores a duplicate
copy of most modules, so two hits for one name is normal and they must parse identically.

Exit codes: 0 found / 1 not found / 2 usage or unreadable input / 3 UNMEASURED.
--self-test: 0 PASS / 2 FAIL / 3 UNMEASURED (NICO.DAT absent -- NOT a pass).
"""
import argparse
import os
import struct
import sys
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import local_paths  # noqa: E402

DEFAULT_NICO = local_paths.preview_nico()
RETAIL_NICO = local_paths.retail_nico()
SPAN_FILES = ["NICO.DAT", "XAB", "XAC", "XAD", "XAE"]
BACK = 0x200000          # how far back of a hit a module header may start
CHUNK = 64 << 20

RTYPE = {2: "R_MIPS_32", 3: "R_MIPS_REL32", 4: "R_MIPS_26", 5: "R_MIPS_HI16", 6: "R_MIPS_LO16"}

# The recorded control: ScriptSpriteMenuObjDef_SPRITE_PAUSE, derived in commit 178c4d504.
# The test OWNS this subject -- it is a fact about NICO.DAT, so it cannot rot as the tree changes.
SELFTEST_NAME = b"ScriptSpriteMenuObjDef_SPRITE_PAUSE"
SELFTEST_EXPECT = dict(module=0x1DE17F43, size=0x52C, sym_count=13, sym_idx=11,
                       sect=4, addr=0x00, sym_size=4, stored=0x40)
SELFTEST_ABSENT = b"ScriptSpriteMenuObjDef_SPRITE_NOT_A_REAL_MENU_XYZZY"


def u32(d, o):
    return struct.unpack_from("<I", d, o)[0]


class Span:
    """NICO.DAT plus its continuation files (XAB, XAC, ...) read as one stream."""

    def __init__(self, first):
        d = os.path.dirname(first)
        self.parts = []
        for n in SPAN_FILES:
            p = os.path.join(d, n)
            if not os.path.exists(p):
                break
            self.parts.append((p, os.path.getsize(p)))
        self.size = sum(sz for _, sz in self.parts)
        self.pos = 0

    def __enter__(self):
        return self

    def __exit__(self, *a):
        return False

    def seek(self, pos):
        self.pos = pos

    def read(self, n):
        out, base = [], 0
        for p, sz in self.parts:
            if n <= 0:
                break
            if self.pos < base + sz:
                with open(p, "rb") as f:
                    f.seek(self.pos - base)
                    b = f.read(min(n, base + sz - self.pos))
                out.append(b)
                self.pos += len(b)
                n -= len(b)
            base += sz
        return b"".join(out)


SPAN = False


def open_nico(path):
    return Span(path) if SPAN else open(path, "rb")


def nico_size(path):
    return Span(path).size if SPAN else os.path.getsize(path)


def scan(path, needles):
    """Byte-scan for each needle. Raw bytes, so EUC-JP content cannot make a name read as absent."""
    hits = {n: [] for n in needles}
    maxn = max(len(n) for n in needles)
    total = nico_size(path)
    with open_nico(path) as f:
        base, tail = 0, b""
        while True:
            buf = f.read(CHUNK)
            if not buf:
                break
            data = tail + buf
            dbase = base - len(tail)
            for n in needles:
                i = data.find(n)
                while i >= 0:
                    hits[n].append(dbase + i)
                    i = data.find(n, i + 1)
            base += len(buf)
            tail = data[-(maxn - 1):] if maxn > 1 else b""
            sys.stderr.write("\r  scanning %.1f%%" % (100.0 * base / total))
            sys.stderr.flush()
    sys.stderr.write("\r" + " " * 24 + "\r")
    return hits


def find_module(path, hit):
    """Return (module_offset, size) of the xff2 module whose extent covers `hit`."""
    lo = max(0, hit - BACK)
    with open_nico(path) as f:
        f.seek(lo)
        blob = f.read(hit - lo + 8)
        cands, start = [], 0
        while True:
            i = blob.find(b"xff2", start)
            if i < 0:
                break
            cands.append(lo + i)
            start = i + 1
        for m in reversed(cands):
            f.seek(m)
            hdr = f.read(0x80)
            if len(hdr) < 0x80 or u32(hdr, 4) != 0 or u32(hdr, 8) != 0:
                continue
            size = u32(hdr, 0x14)
            if not (0 < size <= 64 * 1024 * 1024) or not (m <= hit < m + size):
                continue
            f.seek(m)
            return m, size, f.read(size)
    return None, None, None


def parse(d):
    """Header offsets are those of a standalone .XFF."""
    h = dict(sym_count=u32(d, 0x24), reloc_count=u32(d, 0x38), sect_count=u32(d, 0x40),
             sym_off=u32(d, 0x54), symstr_off=u32(d, 0x58), sect_off=u32(d, 0x5C),
             reloc_off=u32(d, 0x64))
    sections = []
    for i in range(h["sect_count"]):
        o = h["sect_off"] + i * 0x20
        if o + 0x20 > len(d):
            break
        mem, fil, size, align, stype, flags, moved, offs = struct.unpack_from("<8I", d, o)
        sections.append(dict(idx=i, size=size, align=align, type=stype, file_off=offs))

    def sname(no):
        if no == 0:
            return ""
        p = h["symstr_off"] + no
        return d[p:d.index(b"\x00", p)].decode("ascii", "replace") if p < len(d) else "<oob>"

    syms = []
    for i in range(h["sym_count"]):
        e = h["sym_off"] + i * 0x10
        if e + 0x10 > len(d):
            break
        syms.append(dict(i=i, name=sname(u32(d, e)), addr=u32(d, e + 4), size=u32(d, e + 8),
                         info=d[e + 0xC], sect=struct.unpack_from("<H", d, e + 0xE)[0]))

    blocks = []
    for ri in range(h["reloc_count"]):
        o = h["reloc_off"] + ri * 0x1C
        if o + 0x1C > len(d):
            break
        nrent, rsect, ents = u32(d, o + 4), u32(d, o + 8), u32(d, o + 0x14)
        sfo = next((s["file_off"] for s in sections if s["idx"] == rsect), None)
        rows = []
        for k in range(nrent):
            eo = ents + k * 8
            if eo + 8 > len(d):
                break
            roff, rinfo = struct.unpack_from("<2I", d, eo)
            stored = u32(d, sfo + roff) if (sfo and sfo + roff + 4 <= len(d)) else None
            rows.append((roff, rinfo & 0xFF, rinfo >> 8, stored))
        blocks.append(dict(idx=ri, sect=rsect, nrent=nrent, rows=rows))
    return h, sections, syms, blocks


def report(path, hit, want):
    m, size, d = find_module(path, hit)
    if m is None:
        print("  NO ENCLOSING xff2 MODULE for 0x%X" % hit)
        return False
    h, sections, syms, blocks = parse(d)
    print("module @ 0x%X  size 0x%X   (hit at +0x%X)" % (m, size, hit - m))
    print("  sym_count=%d reloc_blocks=%d sect_count=%d" %
          (h["sym_count"], h["reloc_count"], h["sect_count"]))
    for s in sections:
        print("    sect %2d  type=%d size=0x%-6X align=0x%-4X file_off=0x%X" %
              (s["idx"], s["type"], s["size"], s["align"], s["file_off"]))
    print("  --- symbols ---")
    for s in syms:
        mark = "  <<<" if (want and want in s["name"]) else ""
        print("    [%3d] sect=%-5d addr=0x%08X size=0x%-6X %s%s" %
              (s["i"], s["sect"], s["addr"], s["size"], s["name"], mark))
    print("  --- relocations ---")
    for b in blocks:
        print("    block %d: sect=%d nrent=%d" % (b["idx"], b["sect"], b["nrent"]))
        for roff, rt, rsym, stored in b["rows"]:
            nm = syms[rsym]["name"] if rsym < len(syms) else "<oob>"
            print("        +0x%-6X %-13s sym=%-4d %-46s stored=%s" %
                  (roff, RTYPE.get(rt, "type%d" % rt), rsym, nm,
                   "0x%08X" % stored if stored is not None else "?"))
    return True


def self_test(path):
    if not os.path.exists(path):
        print("SELFTEST_VERDICT: UNMEASURED (NICO.DAT not at %s -- this is NOT a pass)" % path)
        return 3
    hits = scan(path, [SELFTEST_NAME, SELFTEST_ABSENT])
    fails = []
    if hits[SELFTEST_ABSENT]:
        fails.append("negative control matched %d time(s)" % len(hits[SELFTEST_ABSENT]))
    if not hits[SELFTEST_NAME]:
        fails.append("positive control %s not found" % SELFTEST_NAME.decode())
    else:
        m, size, d = find_module(path, hits[SELFTEST_NAME][0])
        if m is None:
            fails.append("positive control has no enclosing module")
        else:
            h, _, syms, blocks = parse(d)
            e = SELFTEST_EXPECT
            got = dict(module=m, size=size, sym_count=h["sym_count"])
            s = syms[e["sym_idx"]] if e["sym_idx"] < len(syms) else None
            if s is not None:
                got.update(sym_idx=s["i"], sect=s["sect"], addr=s["addr"], sym_size=s["size"])
                if s["name"] != SELFTEST_NAME.decode():
                    fails.append("sym %d is %r, expected %r" %
                                 (e["sym_idx"], s["name"], SELFTEST_NAME.decode()))
            stored = next((r[3] for b in blocks if b["sect"] == e["sect"] for r in b["rows"]
                           if r[0] == e["addr"]), None)
            got["stored"] = stored
            for k, v in e.items():
                if got.get(k) != v:
                    fails.append("%s: got %r expected %r" % (k, got.get(k), v))
    for f in fails:
        print("  FAIL: %s" % f)
    print("SELFTEST_VERDICT: %s" % ("FAIL" if fails else "PASS"))
    return 2 if fails else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--nico", default=DEFAULT_NICO)
    ap.add_argument("--name", help="symbol name to locate (full-file byte scan)")
    ap.add_argument("--offset", help="byte offset inside the module, hex or decimal")
    ap.add_argument("--self-test", action="store_true")
    ap.add_argument("--retail", action="store_true",
                    help="read the retail PAL NICO.DAT and its XAB..XAE continuation as one stream")
    a = ap.parse_args()
    if a.retail:
        global SPAN
        SPAN = True
        if a.nico == DEFAULT_NICO:
            a.nico = RETAIL_NICO

    if a.self_test:
        return self_test(a.nico)
    if not a.name and not a.offset:
        ap.print_usage(sys.stderr)
        sys.stderr.write("dump_nico_module: need --name, --offset or --self-test\n")
        return 2
    if not os.path.exists(a.nico):
        sys.stderr.write("dump_nico_module: cannot read %s\n" % a.nico)
        return 2

    if a.offset:
        return 0 if report(a.nico, int(a.offset, 0), a.name) else 1

    needle = a.name.encode("ascii")
    hits = scan(a.nico, [needle])[needle]
    if not hits:
        print("%s: 0 hits in %s" % (a.name, a.nico))
        return 1
    print("%s: %d hit(s) -- %s" % (a.name, len(hits), ", ".join("0x%X" % h for h in hits)))
    ok = False
    for hno in hits:
        print()
        ok |= report(a.nico, hno, a.name)
    return 0 if ok else 1


if __name__ == "__main__":
    # A crash must not exit with a result code: an unhandled traceback used to leave 1, which reads
    # exactly like "symbol not found" -- the answer every caller of this tool is hoping to refute.
    try:
        sys.exit(main())
    except SystemExit:
        raise
    except BaseException:
        traceback.print_exc()
        sys.stderr.write("dump_nico_module: UNMEASURED (crashed)\n")
        sys.exit(3)

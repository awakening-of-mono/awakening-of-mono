#!/usr/bin/env python3
"""Compute MakeStrHashValue (KERNEL 0x4001E1C8) over a symbol table and
optionally reverse a list of hashes to names.

makeHashValue: two interleaved passes (even indices, then odd):
    hash = hash*77 + ((signed char)str[i] - 0x2D)   (mod 2^32)
NULL / empty -> 0.

Usage:
  python tools/hash_symbols.py <symbols.txt> [hash1 hash2 ...]
    no hashes -> print hash for every symbol
    with hashes (hex like 0x......) -> print the matching name(s)
"""
import sys, re

def make_hash(s: str) -> int:
    if not s or s == "NULL":
        return 0
    h = 0
    b = s.encode('latin-1', 'replace')
    n = len(b)
    for outer in range(2):
        i = outer
        while i < n:
            prod = (h * 77) & 0xFFFFFFFF
            c = b[i]
            if c >= 128:
                c -= 256          # sign-extend (signed char)
            h = (prod + ((c - 45) & 0xFFFFFFFF)) & 0xFFFFFFFF
            i += 2
    return h

def load_symbols(path):
    """Parse 'Name = 0xADDR;' lines (and 'Name 0xADDR' forms)."""
    out = {}
    rx = re.compile(r'^\s*([A-Za-z_][A-Za-z0-9_]*)\s*[= ]\s*(0x[0-9A-Fa-f]+)')
    with open(path, 'r', errors='replace') as f:
        for line in f:
            m = rx.match(line)
            if m:
                out[m.group(1)] = int(m.group(2), 16)
    return out

def main():
    if len(sys.argv) < 2:
        print(__doc__); return
    syms = load_symbols(sys.argv[1])
    # build hash -> [(name, addr)]
    hmap = {}
    for name, addr in syms.items():
        hmap.setdefault(make_hash(name), []).append((name, addr))
    targets = sys.argv[2:]
    if not targets:
        for name, addr in sorted(syms.items()):
            print(f"0x{make_hash(name):08x}  {name} = 0x{addr:08x}")
        print(f"# {len(syms)} symbols", file=sys.stderr)
        return
    for t in targets:
        h = int(t, 16)
        hits = hmap.get(h)
        if hits:
            for name, addr in hits:
                print(f"0x{h:08x} -> {name} = 0x{addr:08x}")
        else:
            print(f"0x{h:08x} -> (no GAMECORE symbol matches)")

if __name__ == "__main__":
    main()

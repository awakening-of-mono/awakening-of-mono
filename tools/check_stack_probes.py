#!/usr/bin/env python3
"""Refuse a Windows x64 exe whose functions make room for a large frame without a stack probe (__chkstk).

    python tools/check_stack_probes.py EXE

Without the probe the first use of a frame over a page can miss the guard page, and the game dies there. MSVC leaves the
probes out of the whole program when /LTCG links one library compiled with /Gs<large>. The functions are the ones .pdata
lists; `sub rsp, imm32` of a page or more in the prologue is what a missing probe looks like, as a probed one is
`mov eax, imm32; call __chkstk; sub rsp, rax`.
Exit code: 0 none, 1 some.
"""
import struct
import sys

PAGE = 4096


def main():
    with open(sys.argv[1], 'rb') as f:
        d = f.read()
    pe = struct.unpack_from('<I', d, 60)[0]
    count, opt = struct.unpack_from('<H', d, pe + 6)[0], pe + 24
    table = opt + struct.unpack_from('<H', d, pe + 20)[0]
    sections = [struct.unpack_from('<8sIIII', d, table + 40 * i) for i in range(count)]

    def at(rva):
        for _, size, va, raw, offset in sections:
            if va <= rva < va + min(size, raw):
                return rva - va + offset
        sys.exit('%s: nothing at RVA %#x' % (sys.argv[1], rva))

    rva, size = struct.unpack_from('<II', d, opt + 112 + 8 * 3)  # the exception directory
    if size < 12 * 100:
        sys.exit('%s: no function table' % sys.argv[1])
    bad, first = [], at(rva)
    for i in range(first, first + size, 12):
        begin, _, unwind = struct.unpack_from('<III', d, i)
        info = at(unwind)
        prologue = d[at(begin):at(begin) + d[info + 1]]
        p = prologue.find(b'\x48\x81\xec')
        if d[info] >> 3 & 4 or p < 0 or p + 7 > len(prologue):  # 4: a chained part of another function
            continue
        frame = struct.unpack_from('<I', prologue, p + 3)[0]
        if frame >= PAGE:
            bad.append((frame, begin))
    print('%d functions, %d with a frame of a page or more and no stack probe' % (size // 12, len(bad)))
    for frame, begin in sorted(bad, reverse=True)[:10]:
        print('  RVA %#x: %d bytes' % (begin, frame))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())

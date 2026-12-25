"""Read one of the game's three XFF modules (KERNEL, GAMECORE, MANAGER) off a disc folder: its sections at the addresses
the game loads them to, its symbols and its relocations."""
import os
import struct

MODULES = ('KERNEL', 'GAMECORE', 'MANAGER')
BASES = {'KERNEL': 0x40000000, 'GAMECORE': 0x40100000, 'MANAGER': 0x40200000}
SHN_ABS = 65521


def load(disc, m):
    # Section layout identical to xff2RelocateInPlace / xff2RegisterExports (src/kernel/isys/xff2_reloc.h).
    base = BASES[m]
    d = open(os.path.join(disc, m + '.XFF'), 'rb').read()
    u = lambda o: struct.unpack_from('<I', d, o)[0]
    if d[:4] != b'xff2':
        raise SystemExit('%s.XFF: not an xff2 module' % m)
    sects = []
    for i in range(u(0x40)):
        _, _, size, align, ty, _, _, fo = struct.unpack_from('<8I', d, u(0x5c) + i * 0x20)
        sects.append(dict(idx=i, size=size, type=ty, file_off=fo, align=max(align, 1)))
    sv = {}
    cur = 0
    passes = (lambda s: s['type'] == 1 and s['size'] > 0 and s['file_off'] > 0,
              lambda s: s['type'] == 1 and s['size'] > 0)
    for keep in passes:
        for s in sects:
            if keep(s) and s['idx'] not in sv:
                a = max(s['align'], 16)
                cur = (cur + a - 1) & ~(a - 1)
                sv[s['idx']] = base + cur
                cur += s['size']
    syms = []
    so, ss = u(0x54), u(0x58)
    for i in range(u(0x24)):
        no, a, sz, info, _, sec = struct.unpack_from('<IIIBBH', d, so + i * 16)
        name = ''
        if no > 0:
            e = d.index(b'\0', ss + no)
            name = d[ss + no:e].decode('latin-1')
        va = sv[sec] + a if sec in sv else (a if sec == SHN_ABS else None)
        syms.append(dict(i=i, name=name, addr=a, size=sz, info=info, sect=sec, va=va))
    recs = []
    for ti in range(u(0x38)):
        rt, n, sect, _, _, ro, wo = struct.unpack_from('<7I', d, u(0x64) + ti * 0x1c)
        if sect not in sv:
            continue
        sfo = sects[sect]['file_off']
        for k in range(n):
            ra, ty = struct.unpack_from('<II', d, ro + k * 8)
            recs.append(dict(t=ti, P=sv[sect] + ra, type=ty & 0xff, sym=ty >> 8, A=u(wo + k * 8),
                             instr=u(sfo + ra)))
    text = sects[1]
    return dict(m=m, d=d, sects=sects, sv=sv, syms=syms, recs=recs,
                text=(sv[1], sv[1] + text['size']), text_off=text['file_off'])

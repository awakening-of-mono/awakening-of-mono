#!/usr/bin/env python3
"""Compute PCSX2's texture-replacement key for an NTO2 texture and look it up in a pack.

Key format and hash rules are PCSX2's own, for its texture-replacement file names.
The NTO2 parse mirrors src/manager/asset/nto_loader.h (header fields, per-level swizzle flag,
CLUT after the pixel data). The texel hash is computed from the texture alone, as the GS blocks
it occupies would hold it; nothing else in VRAM is modelled.

For each texture it prints the keys for each first level K (base / lodK) alone and with the
rest of the chain (mips / lodK+), with the file's CLUT, and with --pack reports which keys, and
which texture hashes alone, appear among the pack's file names. Region (CLAMP) keys and run-time
CLUTs are not modelled.

Usage: python -I tools/hash_pcsx2_texture.py [--pack DIR] [--quiet] FILE_OR_DIR...
       python -I tools/hash_pcsx2_texture.py --scan [--pack DIR] --quiet NICO.DAT XAB XAC XAD XAE
Needs the `xxhash` and `numpy` modules.
Measured 2026-10-30, retail archive scan vs the Sad Origami SCES-53326 pack: 1006 of 1405 pack
files hit by key; every hit was cross-checked as a filename match, so a false hit would need an
XXH3-64 collision.
"""
import argparse
import os
import re
import struct

import numpy as np
import xxhash

BLOCK4 = [[0, 2, 8, 10], [1, 3, 9, 11], [4, 6, 12, 14], [5, 7, 13, 15],
          [16, 18, 24, 26], [17, 19, 25, 27], [20, 22, 28, 30], [21, 23, 29, 31]]
BLOCK8 = [[0, 1, 4, 5, 16, 17, 20, 21], [2, 3, 6, 7, 18, 19, 22, 23],
          [8, 9, 12, 13, 24, 25, 28, 29], [10, 11, 14, 15, 26, 27, 30, 31]]
BLOCK32 = BLOCK8
COL32 = [[0, 1, 4, 5, 8, 9, 12, 13], [2, 3, 6, 7, 10, 11, 14, 15], [16, 17, 20, 21, 24, 25, 28, 29],
         [18, 19, 22, 23, 26, 27, 30, 31], [32, 33, 36, 37, 40, 41, 44, 45], [34, 35, 38, 39, 42, 43, 46, 47],
         [48, 49, 52, 53, 56, 57, 60, 61], [50, 51, 54, 55, 58, 59, 62, 63]]


def _col8():
    # Byte index within a 16x16 PSMT8 block (PCSX2 GSTables columnTable8).
    t = [[0] * 16 for _ in range(16)]
    rows = [
        [0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54],
        [8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62],
        [33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23],
        [41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31]]
    for y in range(16):
        base = (y // 4) * 64
        for x in range(16):
            t[y][x] = rows[y % 4][x] + base
    # Rows 4-7 and 12-15 swap the two column halves (odd column groups).
    for y in range(16):
        if (y // 4) % 2 == 1:
            t[y] = [rows[y % 4][(x + 4) % 8 + (x // 8) * 8] + (y // 4) * 64 for x in range(16)]
    return t


COL8 = _col8()


def _col4():
    t = [[0] * 32 for _ in range(16)]
    rows = [
        [0, 8, 32, 40, 64, 72, 96, 104, 2, 10, 34, 42, 66, 74, 98, 106,
         4, 12, 36, 44, 68, 76, 100, 108, 6, 14, 38, 46, 70, 78, 102, 110],
        [16, 24, 48, 56, 80, 88, 112, 120, 18, 26, 50, 58, 82, 90, 114, 122,
         20, 28, 52, 60, 84, 92, 116, 124, 22, 30, 54, 62, 86, 94, 118, 126],
        [65, 73, 97, 105, 1, 9, 33, 41, 67, 75, 99, 107, 3, 11, 35, 43,
         69, 77, 101, 109, 5, 13, 37, 45, 71, 79, 103, 111, 7, 15, 39, 47],
        [81, 89, 113, 121, 17, 25, 49, 57, 83, 91, 115, 123, 19, 27, 51, 59,
         85, 93, 117, 125, 21, 29, 53, 61, 87, 95, 119, 127, 23, 31, 55, 63]]
    for y in range(16):
        g = y // 4
        for x in range(32):
            if g % 2 == 0:
                t[y][x] = rows[y % 4][x] + g * 128
            else:
                t[y][x] = rows[y % 4][(x + 4) % 8 + (x // 8) * 8] + g * 128
    return t


COL4 = _col4()

# Self-check against the tables in src/manager/asset/gs_swizzle_backend.h (spot rows).
assert COL8[4][:4] == [96, 100, 112, 116] and COL8[15][:4] == [201, 205, 217, 221]
assert COL4[4][:4] == [192, 200, 224, 232] and COL4[15][-1] == 511 and COL4[2][:4] == [65, 73, 97, 105]


BPP = {0x14: 4, 0x13: 8, 0x00: 32}
BS = {0x14: (32, 16), 0x13: (16, 16), 0x00: (8, 8)}


def _addr32(x, y, bw_pg):
    page = (y >> 5) * bw_pg + (x >> 6)
    return page * 2048 + _B32[(y >> 3) & 3, (x & 63) >> 3] * 64 + _C32[y & 7, x & 7]


def _addr8(x, y, bw_pg):
    page = (y >> 6) * bw_pg + (x >> 7)
    return page * 8192 + _B8[((y & 63) >> 4) & 3, (x & 127) >> 4] * 256 + _C8[y & 15, x & 15]


def _addr4(x, y, bw_pg):
    page = (y >> 7) * bw_pg + (x >> 7)
    return page * 16384 + _B4[((y & 127) >> 4) & 7, (x & 127) >> 5] * 512 + _C4[y & 15, x & 31]


_B32 = np.array(BLOCK32, dtype=np.int64)
_C32 = np.array(COL32, dtype=np.int64)
_B8 = np.array(BLOCK8, dtype=np.int64)
_C8 = np.array(COL8, dtype=np.int64)
_B4 = np.array(BLOCK4, dtype=np.int64)
_C4 = np.array(COL4, dtype=np.int64)


def upload_ct32(src, rrw):
    """VRAM bytes after the game's PSMCT32 upload of `src` as a rrw-wide rect (nto_loader.h)."""
    nwords = len(src) // 4
    dbw = max(1, rrw // 64)
    rrh = (nwords + rrw - 1) // rrw
    vram = np.zeros(((rrh + 31) // 32) * dbw * 2048, dtype=np.uint32)
    i = np.arange(nwords, dtype=np.int64)
    a = _addr32(i % rrw, i // rrw, dbw)
    ok = a < len(vram)
    vram[a[ok]] = np.frombuffer(src[:nwords * 4], dtype='<u4')[ok]
    return vram.view(np.uint8)


def level_indices(src, w, h, psm, swizzled):
    """Per-texel CLUT indices of one level, row-major (nto_loader.h levelIndices)."""
    n = w * h
    src = bytes(src)
    if swizzled:
        vram = upload_ct32(src, w // 2)
        bw = max(1, w // 128)
        y, x = np.divmod(np.arange(n, dtype=np.int64), w)
        if psm == 0x14:
            a = _addr4(x, y, bw)
            b = np.zeros(n, dtype=np.uint8)
            ok = (a >> 1) < len(vram)
            b[ok] = vram[(a >> 1)[ok]]
            return np.where(a & 1, b >> 4, b & 15).astype(np.uint8)
        a = _addr8(x, y, bw)
        out = np.zeros(n, dtype=np.uint8)
        ok = a < len(vram)
        out[ok] = vram[a[ok]]
        return out
    raw = np.frombuffer(src, dtype=np.uint8)
    if psm == 0x13:
        out = np.zeros(n, dtype=np.uint8)
        out[:min(n, len(raw))] = raw[:n]
        return out
    nib = np.zeros(n, dtype=np.uint8)
    k = min(n, len(raw) * 2)
    both = np.stack([raw & 15, raw >> 4], axis=1).reshape(-1)
    nib[:k] = both[:k]
    return nib


_PERM = {}


def block_perm(psm, w, h):
    """Position of each texel (row-major) in the raw block stream: byte for T8, nibble for T4."""
    key = (psm, w, h)
    if key not in _PERM:
        bsx, bsy = BS[psm]
        y, x = np.divmod(np.arange(w * h, dtype=np.int64), w)
        bi = (y // bsy) * (w // bsx) + x // bsx
        if psm == 0x13:
            _PERM[key] = bi * 256 + _C8[y % 16, x % 16]
        elif psm == 0x14:
            _PERM[key] = bi * 512 + _C4[y % 16, x % 32]
        else:
            _PERM[key] = bi * 64 + _C32[y % 8, x % 8]
    return _PERM[key]


def parse_nto(data):
    pos = data.find(b'NTO2')
    if pos < 0 or pos + 32 > len(data):
        return None
    clut_off, pix_off, gs = struct.unpack_from('<III', data, pos + 0x14)
    psm = gs & 0xFF
    tw = (gs >> 16) & 0xF
    th = (gs >> 20) & 0xF
    levels = max(1, (gs >> 12) & 0xF)
    flags = (gs >> 24) & 0xFF
    mmin = struct.unpack_from('<I', data, pos + 0x78)[0] if pos + 0x7C <= len(data) else 1
    pix = data[pos + clut_off:min(len(data), pos + pix_off)]
    rem = data[pos + pix_off:]
    full = 64 if psm == 0x14 else (1024 if psm == 0x13 else 0)
    s = rem.rfind(b'.nto')
    end = len(rem)
    if s >= 0:
        end = s
        z = rem.rfind(b'\0', 0, s)
        if z >= 0:
            end = z
        if end < full:
            end = s
    clut = bytes(rem[:min(end, full)])
    return dict(psm=psm, tw=tw, th=th, levels=levels, flags=flags, mmin=mmin, pix=pix, clut=clut)


def level_bytes(t, lv, off):
    w = max(1, (1 << t['tw']) >> lv)
    h = max(1, (1 << t['th']) >> lv)
    nbytes = w * h * BPP[t['psm']] // 8
    return w, h, t['pix'][off:off + nbytes], nbytes


def hash_level(st, t, w, h, src, lv):
    """Feed one level into the XXH3 stream as HashTextureLevel does (no region)."""
    psm = t['psm']
    bsx, bsy = BS[psm]
    if psm == 0x00:
        words = np.frombuffer(bytes(src).ljust(w * h * 4, b'\0'), dtype='<u4')
        if w < bsx or h < bsy:
            st.update(words.tobytes())
            return
        out = np.zeros(w * h, dtype='<u4')
        out[block_perm(psm, w, h)] = words
        st.update(out.tobytes())
        return
    idx = level_indices(src, w, h, psm, bool((t['flags'] >> lv) & 1))
    if w < bsx or h < bsy:
        st.update(idx.tobytes())  # rtxP: one index byte per texel, row by row
        return
    if psm == 0x13:
        out = np.zeros(w * h, dtype=np.uint8)
        out[block_perm(psm, w, h)] = idx
        st.update(out.tobytes())
        return
    nib = np.zeros(w * h, dtype=np.uint8)
    nib[block_perm(psm, w, h)] = idx
    st.update((nib[0::2] | (nib[1::2] << 4)).astype(np.uint8).tobytes())


def texture_hashes(t):
    """[(variant, TEX0Hash, tw, th)]: 'base' = level 0 alone (HWMipmap off or no mipmap draw),
    'mips' = levels 0..MXL (HWMipmap on), 'lodK' / 'lodK+' = the same with level K as the base,
    for a mipmap draw whose LOD skips the larger levels (GSRendererHW.cpp:3438-3442)."""
    lv_data = []
    off = 0
    for lv in range(t['levels']):
        w, h, src, n = level_bytes(t, lv, off)
        if lv > 0 and off + n > len(t['pix']):
            break
        lv_data.append((w, h, src))
        off += n
    out = []
    for first in range(len(lv_data)):
        tag = 'base' if first == 0 else 'lod%d' % first
        st = xxhash.xxh3_64()
        w, h, src = lv_data[first]
        hash_level(st, t, w, h, src, first)
        out.append((tag, st.intdigest(), max(0, t['tw'] - first), max(0, t['th'] - first)))
        if first + 1 < len(lv_data):
            for lv in range(first + 1, len(lv_data)):
                w, h, src = lv_data[lv]
                hash_level(st, t, w, h, src, lv)
            out.append(('mips' if first == 0 else tag + '+', st.intdigest(), out[-1][2], out[-1][3]))
    return out


def csm1_index_order(clut):
    """T8 CLUT as stored (CSM1, 16x16 CT32 raster) -> 256 entries in index order."""
    e = [clut[i * 4:i * 4 + 4].ljust(4, b'\0') for i in range(256)]
    out = [b''] * 256
    for i in range(256):
        sub = i & 0x1F
        if 8 <= sub < 16:
            s = (i & ~0x1F) | (sub + 8)
        elif 16 <= sub < 24:
            s = (i & ~0x1F) | (sub - 8)
        else:
            s = i
        out[i] = e[s]
    return b''.join(out)


def clut_hashes(t):
    if t['psm'] == 0x14:
        return {'clut': xxhash.xxh3_64_intdigest(t['clut'].ljust(64, b'\0'))}
    if t['psm'] == 0x13:
        c = t['clut'].ljust(1024, b'\0')
        return {'clut': xxhash.xxh3_64_intdigest(csm1_index_order(c)),
                'clut_stored': xxhash.xxh3_64_intdigest(c)}
    return {'clut': 0}


NAME = re.compile(r'^([0-9a-f]{1,16})(?:-([0-9a-f]{1,16}))?(?:-r[0-9a-fx]+)?-([0-9a-f]{8})\.(?:dds|png)$', re.I)


def load_pack(root):
    keys, texes = {}, {}
    for dp, _, fn in os.walk(root):
        for f in fn:
            m = NAME.match(f)
            if not m:
                continue
            tex = int(m.group(1), 16)
            clut = int(m.group(2), 16) if m.group(2) else 0
            bits = int(m.group(3), 16) & ~(1 << 14)
            keys.setdefault((tex, clut, bits), os.path.join(dp, f))
            texes.setdefault(tex, os.path.join(dp, f))
    return keys, texes


def parse_nto_at(mm, pos):
    """parse_nto for an NTO2 header found in a raw archive: the CLUT is taken as the full 64/1024
    bytes after the pixel data, with no file end to trim against."""
    if pos + 0x98 > len(mm):
        return None
    clut_off, pix_off, gs = struct.unpack_from('<III', mm, pos + 0x14)
    psm = gs & 0xFF
    tw, th = (gs >> 16) & 0xF, (gs >> 20) & 0xF
    if psm not in BPP or tw > 10 or th > 10 or not (0 < clut_off < pix_off < (8 << 20)):
        return None
    full = 64 if psm == 0x14 else (1024 if psm == 0x13 else 0)
    if pos + pix_off + full > len(mm):
        return None
    base = (1 << tw) * (1 << th) * BPP[psm] // 8
    if pix_off - clut_off < base:
        return None
    return dict(psm=psm, tw=tw, th=th, levels=max(1, (gs >> 12) & 0xF), flags=(gs >> 24) & 0xFF,
                mmin=struct.unpack_from('<I', mm, pos + 0x78)[0], pix=bytes(mm[pos + clut_off:pos + pix_off]),
                clut=bytes(mm[pos + pix_off:pos + pix_off + full]))


def iter_scan(paths):
    import mmap
    for path in paths:
        with open(path, 'rb') as fh:
            mm = mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ)
            pos = mm.find(b'NTO2')
            while pos >= 0:
                t = parse_nto_at(mm, pos)
                if t:
                    yield '%s@%x' % (os.path.basename(path), pos), t
                pos = mm.find(b'NTO2', pos + 4)


def iter_files(paths):
    files = []
    for p in paths:
        if os.path.isdir(p):
            files += [os.path.join(p, f) for f in sorted(os.listdir(p)) if f.lower().endswith('.nto')]
        else:
            files.append(p)
    for path in files:
        with open(path, 'rb') as fh:
            yield os.path.basename(path), parse_nto(fh.read())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('paths', nargs='+')
    ap.add_argument('--pack')
    ap.add_argument('--scan', action='store_true',
                    help='paths are raw archives (NICO.DAT, XAB..): hash every NTO2 header found in them')
    ap.add_argument('--quiet', action='store_true', help='print only hits and the summary')
    a = ap.parse_args()
    keys, texes = load_pack(a.pack) if a.pack else ({}, {})
    stats = dict(textures=0, duplicates=0, unsupported=0, key_hit=0, tex_hit=0)
    variant_hits = {}
    matched = set()
    seen = set()
    for label, t in (iter_scan(a.paths) if a.scan else iter_files(a.paths)):
        if not t or t['psm'] not in BPP:
            stats['unsupported'] += 1
            continue
        ident = xxhash.xxh3_64_intdigest(t['pix'] + t['clut'] + bytes([t['psm'], t['tw'], t['th'], t['flags']]))
        if ident in seen:
            stats['duplicates'] += 1
            continue
        seen.add(ident)
        stats['textures'] += 1
        ch = clut_hashes(t)
        key_hit = tex_hit = False
        lines = []
        for tv, tex, tw, th in texture_hashes(t):
            bits = t['psm'] | (tw << 6) | (th << 10)
            for cv, clut in ch.items():
                name = '%x-%x-%08x' % (tex, clut, bits) if clut else '%x-%08x' % (tex, bits)
                hit = keys.get((tex, clut, bits))
                if hit:
                    key_hit = True
                    matched.add(hit)
                    variant_hits[(tv, cv)] = variant_hits.get((tv, cv), 0) + 1
                lines.append('  %-6s %-11s %s%s' % (tv, cv, name, ('  KEY HIT ' + os.path.relpath(hit, a.pack)) if hit else ''))
            if tex in texes:
                tex_hit = True
                lines.append('  %-6s texture hash in pack: %s' % (tv, os.path.relpath(texes[tex], a.pack)))
        stats['key_hit'] += key_hit
        stats['tex_hit'] += tex_hit
        if not a.quiet or key_hit or tex_hit:
            print('%s  psm=%02x %dx%d levels=%d mmin=%d swz=%02x' % (label, t['psm'], 1 << t['tw'], 1 << t['th'],
                  t['levels'], t['mmin'], t['flags']))
            print('\n'.join(lines))
    if a.pack:
        stats['pack_keys'] = len(keys)
        stats['pack_files_matched'] = len(matched)
    print('summary', stats, 'hits by (texture variant, clut variant):', variant_hits)


if __name__ == '__main__':
    main()

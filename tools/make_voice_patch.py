#!/usr/bin/env python3
"""Byte-range patch from the disc's com_v.bd to a converted one, and its apply/verify.

Format (all integers little-endian):
  0   8  magic "AOMVPAT1"
  8   4  source size          12  4  source CRC32 (zlib/IEEE)   16 20  source SHA-1
  36  4  target size          40  4  target CRC32               44 20  target SHA-1
  64  4  range count N
  68  ... N x { u32 offset, u32 length, length bytes }, offsets ascending, non-overlapping
Ranges are runs of differing bytes, merged across equal gaps shorter than 9 bytes (a range header
costs 8). Apply refuses a source whose size/CRC32/SHA-1 differ, and checks the target the same way.

Usage: python tools/make_voice_patch.py make SRC.bd DST.bd OUT.patch
       python tools/make_voice_patch.py apply SRC.bd IN.patch OUT.bd
       python tools/make_voice_patch.py verify SRC.bd DST.bd IN.patch
(SRC.bd may be "disc": com_v.bd is then read from NICO.DAT, see extract_se_bank.py)
"""
import hashlib
import os
import struct
import sys
import zlib

MAGIC = b"AOMVPAT1"
HEAD = struct.Struct("<8sII20sII20sI")
MERGE_GAP = 9


def digest(b):
    return len(b), zlib.crc32(b) & 0xFFFFFFFF, hashlib.sha1(b).digest()


def make(src, dst):
    assert len(src) == len(dst), "com_v.bd must keep its size"
    ranges, i, n = [], 0, len(src)
    while i < n:
        if src[i] == dst[i]:
            i += 1
            continue
        j = i
        while j < n:
            if src[j] != dst[j]:
                j += 1
                continue
            k = j
            while k < n and k - j < MERGE_GAP and src[k] == dst[k]:
                k += 1
            if k < n and k - j < MERGE_GAP:
                j = k
            else:
                break
        ranges.append((i, j - i))
        i = j
    out = bytearray(HEAD.pack(MAGIC, *digest(src), *digest(dst), len(ranges)))
    for off, ln in ranges:
        out += struct.pack("<II", off, ln) + dst[off : off + ln]
    return bytes(out)


def apply(src, patch):
    magic, ssz, scrc, ssha, tsz, tcrc, tsha, count = HEAD.unpack_from(patch, 0)
    if magic != MAGIC:
        raise ValueError("not a voice patch")
    if digest(src) != (ssz, scrc, ssha):
        raise ValueError("source does not match the patch (size/CRC32/SHA-1)")
    out = bytearray(src)
    out.extend(b"\0" * max(0, tsz - len(out)))
    del out[tsz:]
    p = HEAD.size
    last = 0
    for _ in range(count):
        off, ln = struct.unpack_from("<II", patch, p)
        p += 8
        if off < last or off + ln > tsz or p + ln > len(patch):
            raise ValueError("bad range")
        out[off : off + ln] = patch[p : p + ln]
        p += ln
        last = off + ln
    if p != len(patch):
        raise ValueError("trailing bytes")
    out = bytes(out)
    if digest(out) != (tsz, tcrc, tsha):
        raise ValueError("result does not match the target (size/CRC32/SHA-1)")
    return out


def load(path):
    if path == "disc":
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import local_paths
        from extract_se_bank import Disc

        return bytes(Disc(local_paths.disc_dir()).find_file("sound/se/com_v.bd"))
    with open(path, "rb") as f:
        return f.read()


def main():
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    if cmd == "make" and len(sys.argv) == 5:
        src, dst = load(sys.argv[2]), load(sys.argv[3])
        patch = make(src, dst)
        assert apply(src, patch) == dst
        with open(sys.argv[4], "wb") as f:
            f.write(patch)
        print("%s: %d bytes, %d ranges" % (sys.argv[4], len(patch), HEAD.unpack_from(patch, 0)[-1]))
    elif cmd == "apply" and len(sys.argv) == 5:
        out = apply(load(sys.argv[2]), load(sys.argv[3]))
        with open(sys.argv[4], "wb") as f:
            f.write(out)
        print("%s: %d bytes" % (sys.argv[4], len(out)))
    elif cmd == "verify" and len(sys.argv) == 5:
        ok = apply(load(sys.argv[2]), load(sys.argv[4])) == load(sys.argv[3])
        print("byte-identical" if ok else "MISMATCH")
        sys.exit(0 if ok else 1)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()

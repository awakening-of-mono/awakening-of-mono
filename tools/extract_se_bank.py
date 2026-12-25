#!/usr/bin/env python3
"""Extract an SE bank (sound/se/<bank>.hd + .bd) from the retail disc and decode its samples.

The HD is the SG2 "SShd" header (KERNEL Sg2VabParseHeader): six chunk offsets at +0x10, the
SE-program chunk at +0x24. A program is 8 bytes ([6] low note, [7] high note) followed by one
16-byte split per note: [2] centre note, [3] signed fine, [4..5] SSA in 8-byte units, [6..9]
ADSR, [11] volume, [15] flags (bit 0 loop). The BD is raw SPU2 ADPCM; a sample at its centre
note plays at 44100 Hz (sg2iopCmdSetVoicePitch scales the pitch table by 441/480).

Usage:
  python tools/extract_se_bank.py com_v [--disc DIR] [--wav OUTDIR] [--list]
"""
import argparse
import mmap
import os
import struct
import sys
import wave

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import local_paths  # noqa: E402

PARTS = ["NICO.DAT", "XAB", "XAC", "XAD", "XAE"]
SECTOR = 0x800  # sheet-file entry: 16-byte header and name, the data at the next sector
FILTERS = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))


class Disc:
    def __init__(self, disc_dir):
        self.maps = []
        for p in PARTS:
            path = os.path.join(disc_dir, p)
            if os.path.exists(path):
                f = open(path, "rb")
                self.maps.append(mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ))
        if not self.maps:
            raise SystemExit("no NICO.DAT in %s: give --disc, or set AOM_DISC_DIR" % disc_dir)

    def find_file(self, name):
        """First sheet-file entry named `name` whose header size field is plausible."""
        needle = name.encode() + b"\x00"
        for m in self.maps:
            i = m.find(needle)
            while i != -1:
                if i >= 16:
                    _idx, name_len, size, _x = struct.unpack("<4I", m[i - 16 : i])
                    if name_len == len(needle) and 0 < size < 64 << 20:
                        at = (i + len(needle) + SECTOR - 1) & ~(SECTOR - 1)
                        return m[at : at + size]
                i = m.find(needle, i + 1)
        raise SystemExit("not found: " + name)


def decode_adpcm(bd, start, stop_at_end=True, max_blocks=1 << 20):
    """Decode SPU2 ADPCM from byte offset `start` until the block whose flags have bit 0."""
    out = []
    h1 = h2 = 0
    pos = start
    loop_start = None
    for _ in range(max_blocks):
        if pos + 16 > len(bd):
            break
        blk = bd[pos : pos + 16]
        shift = blk[0] & 0x0F
        filt = min(blk[0] >> 4, 4)
        flags = blk[1]
        if flags & 4 and loop_start is None:
            loop_start = (pos - start) // 16 * 28
        k0, k1 = FILTERS[filt]
        for b in blk[2:]:
            for nib in (b & 0x0F, b >> 4):
                s = (nib << 12) & 0xFFFF
                if s & 0x8000:
                    s -= 0x10000
                s >>= shift
                s += (h1 * k0 + h2 * k1 + 32) >> 6
                s = max(-32768, min(32767, s))
                h2, h1 = h1, s
                out.append(s)
        pos += 16
        if stop_at_end and flags & 1:
            break
    return np.array(out, dtype=np.int16), loop_start, (pos - start)


def parse_hd(hd):
    if hd[12:16] != b"SShd":
        raise SystemExit("bad HD magic")
    offs = struct.unpack("<6i", hd[0x10:0x28])
    sp = offs[5]
    count = struct.unpack("<H", hd[sp : sp + 2])[0]
    progs = []
    for pi in range(count + 1):
        o = struct.unpack("<H", hd[sp + 2 + pi * 2 : sp + 4 + pi * 2])[0]
        if o == 0xFFFF:
            continue
        e = sp + o
        lo, hi = hd[e + 6], hd[e + 7]
        splits = []
        for n in range(lo, hi + 1):
            s = hd[e + 8 + (n - lo) * 16 : e + 24 + (n - lo) * 16]
            splits.append(
                dict(note=n, centre=s[2], fine=struct.unpack("b", s[3:4])[0],
                     ssa=struct.unpack("<H", s[4:6])[0] * 8, vol=s[11], flags=s[15]))
        progs.append(dict(index=pi, vol=hd[e + 1], lo=lo, hi=hi, splits=splits))
    return dict(hd_size=struct.unpack("<I", hd[0:4])[0], bd_size=struct.unpack("<I", hd[4:8])[0],
                chunks=offs, progs=progs)


def effective_rate(note, centre, fine):
    """The rate the sample plays at when keyed on its own note (pitch table: 16 steps a semitone)."""
    return int(round(44100 * 2.0 ** ((note - centre) / 12.0 + fine / 192.0)))


def write_wav(path, pcm, rate=44100):
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(pcm.astype("<i2").tobytes())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("bank")
    ap.add_argument("--disc", default=local_paths.disc_dir())
    ap.add_argument("--wav", help="write one .wav per unique sample here")
    ap.add_argument("--list", action="store_true")
    a = ap.parse_args()
    disc = Disc(a.disc)
    hd = disc.find_file("sound/se/%s.hd" % a.bank)
    info = parse_hd(hd)
    bd = disc.find_file("sound/se/%s.bd" % a.bank)
    print("hd %d bytes, bd %d bytes (header says %d), %d programs"
          % (len(hd), len(bd), info["bd_size"], len(info["progs"])))
    seen = {}
    for p in info["progs"]:
        for s in p["splits"]:
            key = s["ssa"]
            if key not in seen:
                pcm, loop, nbytes = decode_adpcm(bd, key)
                rate = effective_rate(s["note"], s["centre"], s["fine"])
                seen[key] = (pcm, loop, nbytes, p["index"], s["note"], rate)
            if a.list:
                pcm, loop, nbytes = seen[key][:3]
                print("prog %d note %3d centre %3d fine %+3d ssa 0x%06x %6d smp %5d Hz %s vol %3d flags %02x"
                      % (p["index"], s["note"], s["centre"], s["fine"], key, len(pcm), seen[key][5],
                         "loop@%d" % loop if loop is not None else "-", s["vol"], s["flags"]))
    print("%d unique samples" % len(seen))
    if a.wav:
        os.makedirs(a.wav, exist_ok=True)
        for key, (pcm, loop, nbytes, pi, note, rate) in sorted(seen.items()):
            write_wav(os.path.join(a.wav, "%s_p%d_n%d_%06x.wav" % (a.bank, pi, note, key)), pcm, rate)


if __name__ == "__main__":
    main()

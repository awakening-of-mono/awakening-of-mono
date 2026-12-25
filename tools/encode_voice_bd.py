#!/usr/bin/env python3
"""Rebuild sound/se/com_v.bd from replacement voice PCM at the identical size (192144 bytes).

Input: a directory of <ssa>.npy files (int16, the sample's native rate, exactly the original
sample count). Each sample is re-encoded to PS-ADPCM over the same
blocks with the original per-block flag bytes; the leading all-zero block and the trailing flag-7
block stay byte-identical. Samples with no .npy keep their original bytes.

--listen DIR also writes the listening set: for each clip, clip_p<p>_n<n>__orig.wav and
clip_p<p>_n<n>__<name>.wav decoded from the new BD, each with 0.3 s of leading silence (players and
Bluetooth outputs swallow the first ~0.1 s of a file that starts at once), plus
audition__<name>.wav / audition__orig.wav (all clips at 44.1 kHz, 0.4 s gaps).

Usage: python tools/encode_voice_bd.py PCMDIR OUT.bd [--listen DIR --name dub]
"""
import argparse
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import local_paths  # noqa: E402
from extract_se_bank import Disc, decode_adpcm, effective_rate, parse_hd, write_wav  # noqa: E402
from repitch_voice import encode_adpcm, resample  # noqa: E402

CLIPS = "1:42,2:45,3:55,4:41,5:32,5:49,5:66,0:50"
LEAD = 0.3


def build(bd, ssas, pcmdir):
    out = bytearray(bd)
    for ssa in ssas:
        pcm, _, nbytes = decode_adpcm(bd, ssa)
        path = os.path.join(pcmdir, "%06d.npy" % ssa)
        if not os.path.exists(path):
            continue
        z = np.load(path).astype(np.int64)
        assert len(z) == len(pcm), (ssa, len(z), len(pcm))
        if np.array_equal(z, pcm):
            continue  # 18 of 55 originals re-encode to other, PCM-identical (filter, shift) picks
        z[:28] = 0  # block 0 is all zero on the disc; keep it so
        flags = [bd[ssa + 16 * k + 1] for k in range(nbytes // 16)]
        enc = encode_adpcm(z, flags)
        assert len(enc) == nbytes
        out[ssa : ssa + nbytes] = enc
    assert len(out) == len(bd)
    return bytes(out)


def listen(bd_old, bd_new, info, rates, outdir, name):
    os.makedirs(outdir, exist_ok=True)
    gap = np.zeros(int(0.4 * 44100))
    aud = {"orig": [], name: []}
    for spec in CLIPS.split(","):
        pi, note = (int(v) for v in spec.split(":"))
        prog = next(p for p in info["progs"] if p["index"] == pi)
        s = next(s for s in prog["splits"] if s["note"] == note)
        rate = rates[s["ssa"]]
        lead = np.zeros(int(LEAD * rate), dtype=np.int16)
        for tag, bd in (("orig", bd_old), (name, bd_new)):
            pcm, _, _ = decode_adpcm(bd, s["ssa"])
            write_wav(os.path.join(outdir, "clip_p%d_n%d__%s.wav" % (pi, note, tag)), np.concatenate((lead, pcm)), rate)
            aud[tag] += [resample(pcm.astype(np.float64), rate / 44100.0), gap]
    for tag, parts in aud.items():
        pcm = np.concatenate([np.zeros(int(LEAD * 44100))] + parts)
        write_wav(os.path.join(outdir, "audition__%s.wav" % tag), np.clip(np.round(pcm), -32768, 32767).astype(np.int16), 44100)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pcmdir")
    ap.add_argument("out")
    ap.add_argument("--disc", default=local_paths.disc_dir())
    ap.add_argument("--listen")
    ap.add_argument("--name", default="new")
    a = ap.parse_args()
    disc = Disc(a.disc)
    info = parse_hd(disc.find_file("sound/se/com_v.hd"))
    bd = bytes(disc.find_file("sound/se/com_v.bd"))
    rates = {}
    for p in info["progs"]:
        for s in p["splits"]:
            rates.setdefault(s["ssa"], effective_rate(s["note"], s["centre"], s["fine"]))
    new = build(bd, sorted(rates), a.pcmdir)
    with open(a.out, "wb") as f:
        f.write(new)
    print("%s: %d bytes, %d bytes differ" % (a.out, len(new), sum(x != y for x, y in zip(bd, new))))
    if a.listen:
        listen(bd, new, info, rates, a.listen, a.name)


if __name__ == "__main__":
    main()

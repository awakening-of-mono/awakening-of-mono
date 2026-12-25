#!/usr/bin/env python3
"""Pixel differences between two AOM_SHOT_FRAMES shot sets, frame by frame.

    python -I tools/diff_shots.py DIR_A PREFIX_A DIR_B PREFIX_B [--sbs OUTDIR] [--frames F,F,...]

A shot set is DIR/PREFIX_f<frame>.png as AOM_SHOT_FRAMES writes it. For every frame both sets hold it prints the
share of pixels whose largest channel difference (RGB) is over 0, over 8 and over 32 levels, and the largest
difference. --sbs writes OUTDIR/sbs_<frame>.png: A | B | the difference amplified 8 times.

Run it on two runs of the same build and settings as well: that is the noise floor a comparison is read against
(OP1 --cutscene-fast on D3D11 differs by a few pixels at 1 level between two runs of one exe).

Exit: 0 every frame of either set was compared; 1 a frame is in one set only or does not decode; 2 nothing
compared.
"""
import argparse
import os
import re
import sys

import numpy as np
from PIL import Image


def frames_of(d, prefix):
    pat = re.compile(re.escape(prefix) + r"_f(\d+)\.png$")
    out = {}
    for n in os.listdir(d) if os.path.isdir(d) else []:
        m = pat.match(n)
        if m:
            out[int(m.group(1))] = os.path.join(d, n)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("dir_a")
    ap.add_argument("prefix_a")
    ap.add_argument("dir_b")
    ap.add_argument("prefix_b")
    ap.add_argument("--sbs", help="write side-by-side PNGs here")
    ap.add_argument("--frames", help="only these frames (comma separated)")
    a = ap.parse_args()
    fa, fb = frames_of(a.dir_a, a.prefix_a), frames_of(a.dir_b, a.prefix_b)
    want = sorted(set(fa) | set(fb))
    if a.frames:
        want = [int(f) for f in a.frames.split(",")]
    if a.sbs:
        os.makedirs(a.sbs, exist_ok=True)
    print(f"A = {a.prefix_a} ({a.dir_a}), B = {a.prefix_b} ({a.dir_b})")
    print(f"{'frame':>6}  {'size':>9}  {'> 0':>7}  {'> 8':>7}  {'> 32':>7}  max")
    compared, bad = 0, 0
    for f in want:
        if f not in fa or f not in fb:
            print(f"{f:>6}  missing in {'A' if f not in fa else 'B'}")
            bad += 1
            continue
        try:
            A = np.asarray(Image.open(fa[f]).convert("RGB"), dtype=np.int16)
            B = np.asarray(Image.open(fb[f]).convert("RGB"), dtype=np.int16)
        except OSError as e:
            print(f"{f:>6}  unreadable: {e}")
            bad += 1
            continue
        if A.shape != B.shape:
            print(f"{f:>6}  sizes differ: {A.shape[1]}x{A.shape[0]} against {B.shape[1]}x{B.shape[0]}")
            bad += 1
            continue
        d = np.abs(A - B).max(axis=2)
        n = d.size
        over = [100.0 * np.count_nonzero(d > t) / n for t in (0, 8, 32)]
        print(f"{f:>6}  {A.shape[1]}x{A.shape[0]}  {over[0]:6.2f}%  {over[1]:6.2f}%  {over[2]:6.2f}%  {int(d.max())}")
        compared += 1
        if a.sbs:
            amp = np.clip(d * 8, 0, 255).astype(np.uint8)
            row = np.concatenate([A.astype(np.uint8), B.astype(np.uint8), np.stack([amp] * 3, axis=2)], axis=1)
            Image.fromarray(row).save(os.path.join(a.sbs, f"sbs_{f}.png"))
    if compared == 0:
        print("nothing compared")
        return 2
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())

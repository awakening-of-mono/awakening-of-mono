#!/usr/bin/env python3
"""Prototype: re-pitch Wander's voice samples (sound/se/com_v) toward a young female voice.

Transform = formant shift by resampling (factor ALPHA), then TD-PSOLA that scales the pitch by
BETA/ALPHA and stretches time by ALPHA, so the output has the original length (same ADPCM block
count, the HD needs no change). The result is re-encoded to PS-ADPCM with the original block flags
and decoded again, so the .wav is what the SPU2 would play.

Written for a later C++ twin: only + - * / and floor, a polynomial window, no FFT, no libm
transcendental in the output path (pitch is tracked with a time-domain YIN).

Usage: python tools/repitch_voice.py OUTDIR [--alpha 1.12 --beta 1.5] [--samples p1_n42,...]
"""
import argparse
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import local_paths  # noqa: E402
from extract_se_bank import Disc, decode_adpcm, effective_rate, parse_hd, write_wav  # noqa: E402

FILTERS = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))


def window(n):
    """Polynomial raised-cosine stand-in: w(t) = (1 - t^2)^2 on t in [-1, 1]."""
    t = (np.arange(n) - (n - 1) / 2.0) / ((n - 1) / 2.0 if n > 1 else 1.0)
    return (1.0 - t * t) ** 2


def lowpass(x, cutoff):
    """FIR low-pass, cutoff as a fraction of Nyquist; sinc from a fixed series, polynomial window."""
    if cutoff >= 1.0:
        return x
    half = 32
    k = np.arange(-half, half + 1, dtype=np.float64)
    arg = np.pi * cutoff * k
    sinc = np.ones_like(arg)
    nz = k != 0
    sinc[nz] = np.sin(arg[nz]) / arg[nz]  # C++ twin: tabulate this kernel once per (cutoff) as data
    h = cutoff * sinc * window(2 * half + 1)
    h /= h.sum()
    return np.convolve(x, h, mode="same")


def resample(x, ratio):
    """Read x at positions n*ratio with Catmull-Rom interpolation (ratio > 1 shortens)."""
    n_out = int(len(x) / ratio)
    pos = np.arange(n_out) * ratio
    i = np.floor(pos).astype(int)
    f = pos - i
    xp = np.concatenate(([x[0]], x, [x[-1], x[-1], x[-1]]))
    p0, p1, p2, p3 = xp[i], xp[i + 1], xp[i + 2], xp[i + 3]
    return p1 + 0.5 * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0)))


def yin_periods(x, rate, fmin=120.0, fmax=1100.0, hop=None, thresh=0.2):
    """Per-hop period in samples (0 = unvoiced); time-domain YIN, the same sums a C++ loop would do."""
    w = int(0.025 * rate)
    hop = hop or max(1, int(0.005 * rate))
    tmin, tmax = int(rate / fmax), min(w - 1, int(rate / fmin))
    out = []
    for s in range(0, len(x), hop):
        fr = x[s : s + 2 * w]
        if len(fr) < w + tmax + 1 or np.mean(fr[:w] ** 2) < 1e-6:
            out.append(0.0)
            continue
        d = np.zeros(tmax + 1)
        for t in range(1, tmax + 1):
            e = fr[:w] - fr[t : t + w]
            d[t] = np.dot(e, e)
        cs = np.cumsum(d[1:])
        cm = np.ones_like(d)
        cm[1:] = d[1:] * np.arange(1, tmax + 1) / np.maximum(cs, 1e-12)
        tau = 0
        for t in range(tmin, tmax):
            if cm[t] < thresh:
                while t + 1 < tmax and cm[t + 1] < cm[t]:
                    t += 1
                tau = t
                break
        out.append(float(tau))
    return np.array(out), hop


def clean_periods(per, gap=3):
    """Undo octave jumps against the local median, bridge short unvoiced gaps, drop 1-2 hop islands."""
    p = per.copy()
    n = len(p)
    for i in range(n):
        if p[i] <= 0:
            continue
        nb = sorted(v for v in p[max(0, i - 4) : i + 5] if v > 0)
        med = nb[len(nb) // 2]
        if abs(2 * p[i] - med) < 0.2 * med:
            p[i] *= 2
        elif abs(p[i] - 2 * med) < 0.4 * med:
            p[i] /= 2
    i = 0
    while i < n:  # bridge gaps of <= gap hops between voiced hops
        if p[i] <= 0:
            j = i
            while j < n and p[j] <= 0:
                j += 1
            if 0 < i and j < n and j - i <= gap:
                for k in range(i, j):
                    p[k] = p[i - 1] + (p[j] - p[i - 1]) * (k - i + 1) / (j - i + 1)
            i = j
        else:
            j = i
            while j < n and p[j] > 0:
                j += 1
            if j - i <= 2:
                p[i:j] = 0
            i = j
    return p


def psola(x, rate, pitch, stretch):
    """TD-PSOLA: pitch factor `pitch`, output length len(x)*stretch."""
    per, hop = yin_periods(x, rate)
    per = clean_periods(per)
    uv =max(2, int(0.008 * rate))  # pseudo-period for unvoiced stretches

    def period_at(n):
        k = min(len(per) - 1, n // hop)
        return per[k] if per[k] > 0 else 0.0

    # analysis marks: step by the local period, snapped to the largest x (one polarity) within +-T/4 when voiced
    marks = []
    n = 0
    while n < len(x):
        T = period_at(n)
        if T > 0:
            lo, hi = max(0, n - int(T / 4)), min(len(x), n + int(T / 4) + 1)
            n = lo + int(np.argmax(x[lo:hi]))
            marks.append((n, T))
            n += max(1, int(round(T)))
        else:
            marks.append((n, 0.0))
            n += uv
    marks = np.array(marks, dtype=np.float64)

    n_out = int(round(len(x) * stretch))
    y = np.zeros(n_out + 4 * rate // 100)
    wsum = np.zeros_like(y)
    t = 0.0
    while t < n_out:
        src = t / stretch
        j = int(np.argmin(np.abs(marks[:, 0] - src)))
        c, T = int(marks[j, 0]), marks[j, 1]
        voiced = T > 0
        L = int(round(T)) if voiced else uv
        g0, g1 = max(0, c - L), min(len(x), c + L + 1)
        grain = x[g0:g1]
        win = window(2 * L + 1)[g0 - (c - L) : g0 - (c - L) + len(grain)]
        o = int(round(t)) - (c - g0)
        a, b = max(0, o), min(len(y), o + len(grain))
        if b > a:
            y[a:b] += (grain * win)[a - o : b - o]
            wsum[a:b] += win[a - o : b - o]
        t += (T / pitch) if voiced else uv
    y = y[:n_out] / np.maximum(wsum[:n_out], 0.1)
    return y


def transform(x, rate, alpha, beta):
    xf = lowpass(x, 1.0 / alpha)
    y = resample(xf, alpha)  # formants and pitch up by alpha, length / alpha
    z = psola(y, rate, beta / alpha, alpha)  # pitch to beta overall, length back to len(x)
    if len(z) < len(x):
        z = np.concatenate((z, np.zeros(len(x) - len(z))))
    z = z[: len(x)]
    rx, rz = np.sqrt(np.mean(x * x)), np.sqrt(np.mean(z * z))
    if rz > 0:
        z *= rx / rz
    return z


def encode_adpcm(pcm, flags):
    """Brute-force PS-ADPCM encoder: per 28-sample block the (filter, shift) with the least error."""
    out = bytearray()
    h1 = h2 = 0
    pcm = np.concatenate((pcm, np.zeros((-len(pcm)) % 28, dtype=np.int64))).astype(np.int64)
    for bi in range(len(pcm) // 28):
        blk = pcm[bi * 28 : bi * 28 + 28]
        best = None
        for fi, (k0, k1) in enumerate(FILTERS):
            for sh in range(13):
                a1, a2, err, nibs = h1, h2, 0, []
                for s in blk:
                    pred = (a1 * k0 + a2 * k1 + 32) >> 6
                    r = int(s) - pred
                    q = (r * (1 << sh) + (1 << 11)) >> 12
                    q = max(-8, min(7, q))
                    v = ((q << 12) >> sh) + pred
                    v = max(-32768, min(32767, v))
                    err += (int(s) - v) ** 2
                    nibs.append(q & 0xF)
                    a2, a1 = a1, v
                if best is None or err < best[0]:
                    best = (err, fi, sh, nibs, a1, a2)
        _, fi, sh, nibs, h1, h2 = best
        out.append((fi << 4) | sh)
        out.append(flags[bi] if bi < len(flags) else 0)
        for k in range(0, 28, 2):
            out.append(nibs[k] | (nibs[k + 1] << 4))
    return bytes(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("outdir")
    ap.add_argument("--disc", default=local_paths.disc_dir())
    ap.add_argument("--variants", default="A:1.12:1.50,B:1.18:1.70")
    ap.add_argument("--samples", default="1:42,2:45,3:55,4:41,5:32,5:49,5:66,0:50")
    a = ap.parse_args()
    os.makedirs(a.outdir, exist_ok=True)
    disc = Disc(a.disc)
    info = parse_hd(disc.find_file("sound/se/com_v.hd"))
    bd = disc.find_file("sound/se/com_v.bd")
    variants = [(v.split(":")[0], float(v.split(":")[1]), float(v.split(":")[2])) for v in a.variants.split(",")]
    for spec in a.samples.split(","):
        pi, note = (int(v) for v in spec.split(":"))
        prog = next(p for p in info["progs"] if p["index"] == pi)
        s = next(s for s in prog["splits"] if s["note"] == note)
        pcm, _loop, nbytes = decode_adpcm(bd, s["ssa"])
        flags = [bd[s["ssa"] + 16 * k + 1] for k in range(nbytes // 16)]
        rate = effective_rate(note, s["centre"], s["fine"])
        stem = "wander_p%d_n%d" % (pi, note)
        write_wav(os.path.join(a.outdir, stem + "_0orig.wav"), pcm, rate)
        x = pcm.astype(np.float64) / 32768.0
        for name, alpha, beta in variants:
            z = transform(x, rate, alpha, beta)
            zi = np.clip(np.round(z * 32768.0), -32768, 32767).astype(np.int64)
            enc = encode_adpcm(zi, flags)
            assert len(enc) == nbytes, (len(enc), nbytes)
            dec, _, _ = decode_adpcm(enc, 0)
            write_wav(os.path.join(a.outdir, "%s_%s_f%.2f_p%.2f.wav" % (stem, name, alpha, beta)), dec, rate)
        print(stem, rate, len(pcm), "blocks", nbytes // 16)


if __name__ == "__main__":
    main()

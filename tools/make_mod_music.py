#!/usr/bin/env python3
"""Make and check music files for a mod's music/ folder.

The game converts a mod's WAV or OGG itself when a track is first used (music.define, music.play, a look's music,
fight_music or sound). This tool makes test tones and measures sound, so a track can be checked against what the game
played:

    python tools/make_mod_music.py tone OUT.wav [--notes 330:1,440:1,550:1] [--loop-start 1] [--loop-end 3]
                                                [--rate 22050] [--channels 1] [--amp 0.4]
        A WAV of sine notes (Hz:seconds, each faded in and out over 10 ms), with a smpl loop when --loop-start is
        given (--loop-end: the end of the file by default). A note of 0 Hz is silence.
    python tools/make_mod_music.py envelope FILE [--raw48k] [--window 0.1] [--freqs 330,440,550] [--from S] [--to S]
        Per window: the RMS level (0..1 of full scale) and each frequency's amplitude (Goertzel), of a WAV or of a raw
        48 kHz stereo s16 capture (--raw48k: AOM_SPU2_DUMP's output).
    python tools/make_mod_music.py --self-test

Exit: 0 ok / 2 a check failed or bad input.
"""
import argparse
import math
import struct
import sys


def write_wav(path, frames, rate, channels, loop=None):
    """frames: list of per-channel float tuples in -1..1. loop: (start, end) in frames, end exclusive."""
    data = bytearray()
    for fr in frames:
        for c in range(channels):
            v = max(-1.0, min(1.0, fr[c]))
            data += struct.pack("<h", int(round(v * 32767)))
    chunks = [b"fmt " + struct.pack("<IHHIIHH", 16, 1, channels, rate, rate * channels * 2, channels * 2, 16)]
    if loop is not None:
        smpl = struct.pack("<9I", 0, 0, int(round(1e9 / rate)), 60, 0, 0, 0, 1, 0)
        smpl += struct.pack("<6I", 0, 0, loop[0], loop[1] - 1, 0, 0)
        chunks.append(b"smpl" + struct.pack("<I", len(smpl)) + smpl)
    chunks.append(b"data" + struct.pack("<I", len(data)) + bytes(data))
    body = b"WAVE" + b"".join(chunks)
    with open(path, "wb") as f:
        f.write(b"RIFF" + struct.pack("<I", len(body)) + body)


def read_wav(path):
    """(rate, channels, [per-channel float lists], loop or None)."""
    b = open(path, "rb").read()
    if b[:4] != b"RIFF" or b[8:12] != b"WAVE":
        raise ValueError("%s is not a WAV" % path)
    at, fmt, data, loop = 12, None, None, None
    while at + 8 <= len(b):
        cid, size = b[at:at + 4], struct.unpack_from("<I", b, at + 4)[0]
        body = b[at + 8:at + 8 + size]
        if cid == b"fmt ":
            fmt = struct.unpack_from("<HHIIHH", body)
        elif cid == b"data":
            data = body
        elif cid == b"smpl" and len(body) >= 60 and struct.unpack_from("<I", body, 28)[0] >= 1:
            s, e = struct.unpack_from("<II", body, 36 + 8)
            loop = (s, e + 1)
        at += 8 + size + (size & 1)
    if fmt is None or data is None or fmt[0] != 1 or fmt[5] != 16:
        raise ValueError("%s: only 16-bit PCM WAVs are read here" % path)
    ch, rate = fmt[1], fmt[2]
    n = len(data) // (2 * ch)
    vals = struct.unpack("<%dh" % (n * ch), data[:n * ch * 2])
    return rate, ch, [[vals[i * ch + c] / 32768.0 for i in range(n)] for c in range(ch)], loop


def read_raw48k(path):
    b = open(path, "rb").read()
    n = len(b) // 4
    vals = struct.unpack("<%dh" % (n * 2), b[:n * 4])
    return 48000, 2, [[vals[2 * i] / 32768.0 for i in range(n)], [vals[2 * i + 1] / 32768.0 for i in range(n)]], None


def tone_frames(notes, rate, channels, amp):
    frames, phase, edge = [], 0.0, max(1, int(rate * 0.010))
    for hz, secs in notes:
        n = int(round(secs * rate))
        for i in range(n):
            g = min(1.0, i / edge, (n - 1 - i) / edge) if n > 2 * edge else 1.0
            v = amp * g * math.sin(phase) if hz > 0 else 0.0
            phase += 2 * math.pi * hz / rate
            frames.append(tuple([v] * channels))
        phase = 0.0
    return frames


def goertzel(x, rate, hz):
    """The amplitude (0..1 of full scale) of a sine at hz in x."""
    if not x:
        return 0.0
    w = 2 * math.pi * hz / rate
    k = 2 * math.cos(w)
    s1 = s2 = 0.0
    for v in x:
        s0 = v + k * s1 - s2
        s2, s1 = s1, s0
    p = s1 * s1 + s2 * s2 - k * s1 * s2
    return 2 * math.sqrt(max(p, 0.0)) / len(x)


def envelope(chans, rate, window, freqs, t0=0.0, t1=None):
    mono = [sum(c[i] for c in chans) / len(chans) for i in range(len(chans[0]))]
    w = max(1, int(window * rate))
    start = int(t0 * rate)
    end = len(mono) if t1 is None else min(len(mono), int(t1 * rate))
    rows = []
    for a in range(start, end - w + 1, w):
        seg = mono[a:a + w]
        rms = math.sqrt(sum(v * v for v in seg) / len(seg))
        rows.append((a / rate, rms, [goertzel(seg, rate, f) for f in freqs]))
    return rows


def parse_notes(s):
    out = []
    for part in s.split(","):
        hz, _, secs = part.partition(":")
        out.append((float(hz), float(secs)))
    return out


def self_test():
    import os
    import tempfile
    d = tempfile.mkdtemp(prefix="aom_music_selftest_")
    p = os.path.join(d, "t.wav")
    notes = [(330, 1.0), (440, 1.0), (550, 1.0)]
    write_wav(p, tone_frames(notes, 22050, 1, 0.4), 22050, 1, loop=(22050, 66150))
    rate, ch, chans, loop = read_wav(p)
    ok = rate == 22050 and ch == 1 and loop == (22050, 66150) and len(chans[0]) == 66150
    rows = envelope(chans, rate, 0.25, [330, 440, 550])
    for t, rms, amps in rows:
        mid = t + 0.125
        want = 0 if mid < 1 else (1 if mid < 2 else 2)
        ok = ok and amps.index(max(amps)) == want and abs(amps[want] - 0.4) < 0.05 and abs(rms - 0.4 / math.sqrt(2)) < 0.03
    os.remove(p)
    os.rmdir(d)
    print("self-test: %s (%d windows)" % ("PASS" if ok else "FAIL", len(rows)))
    return 0 if ok else 2


def main():
    if "--self-test" in sys.argv[1:]:
        return self_test()
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    t = sub.add_parser("tone")
    t.add_argument("out")
    t.add_argument("--notes", default="330:1,440:1,550:1")
    t.add_argument("--loop-start", type=float)
    t.add_argument("--loop-end", type=float)
    t.add_argument("--rate", type=int, default=22050)
    t.add_argument("--channels", type=int, default=1, choices=(1, 2))
    t.add_argument("--amp", type=float, default=0.4)
    e = sub.add_parser("envelope")
    e.add_argument("file")
    e.add_argument("--raw48k", action="store_true")
    e.add_argument("--window", type=float, default=0.1)
    e.add_argument("--freqs", default="330,440,550")
    e.add_argument("--from", dest="t0", type=float, default=0.0)
    e.add_argument("--to", dest="t1", type=float)
    a = ap.parse_args()
    if a.cmd == "tone":
        notes = parse_notes(a.notes)
        frames = tone_frames(notes, a.rate, a.channels, a.amp)
        loop = None
        if a.loop_start is not None:
            ls = int(round(a.loop_start * a.rate))
            le = len(frames) if a.loop_end is None else int(round(a.loop_end * a.rate))
            if not 0 <= ls < le <= len(frames):
                print("the loop must lie inside the notes")
                return 2
            loop = (ls, le)
        write_wav(a.out, frames, a.rate, a.channels, loop)
        print("%s: %.3f s, %d Hz, %d channel(s)%s" % (a.out, len(frames) / a.rate, a.rate, a.channels,
                                                       ", loop %.3f s to %.3f s" % (loop[0] / a.rate, loop[1] / a.rate)
                                                       if loop else ""))
        return 0
    freqs = [float(f) for f in a.freqs.split(",") if f]
    try:
        rate, ch, chans, loop = read_raw48k(a.file) if a.raw48k else read_wav(a.file)
    except (OSError, ValueError) as ex:
        print(ex)
        return 2
    print("%s: %.3f s, %d Hz, %d channel(s)%s" % (a.file, len(chans[0]) / rate, rate, ch,
                                                   ", loop %.3f s to %.3f s" % (loop[0] / rate, loop[1] / rate)
                                                   if loop else ""))
    print("time_s rms " + " ".join("hz%g" % f for f in freqs))
    for t0, rms, amps in envelope(chans, rate, a.window, freqs, a.t0, a.t1):
        print("%.2f %.4f %s" % (t0, rms, " ".join("%.4f" % x for x in amps)))
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Wander's voice bank (sound/se/com_v.bd) as one track, and back: for a dub or a voice conversion done
outside the repo.

  python tools/voice_track.py export OUT.wav [--disc DIR]
      Every one of the bank's 55 samples at the rate it plays in game, resampled to 44100 Hz mono,
      in SSA order, 1 s of silence before each. OUT.json beside it holds where each one sits.
  python tools/voice_track.py import NEW.wav OUT.json PCMDIR [--keep-level]
      Cuts NEW.wav (the converted track, same layout) at the same places and writes PCMDIR/<ssa>.npy at
      each sample's own rate and exact length, for tools/encode_voice_bd.py. A track whose length
      changed a little is scaled to fit. Each clip's loudness is matched to the original's
      (x0.25..x4) unless --keep-level.
  python tools/voice_track.py page OUT.html
      A recording page (tools/data/dub_page/template.html) with every clip embedded: play Wander's,
      record a take, compare, export the takes as a .zip. It holds the disc's audio: keep it local.
  python tools/voice_track.py takes TAKES.zip PCMDIR [--keep-level]
      The page's export as PCMDIR/<ssa>.npy: each take at its clip's rate, cut or padded to its length,
      never stretched. A clip with no take keeps Wander's.

Then: encode_voice_bd.py PCMDIR com_v_dub.bd; make_voice_patch.py make disc com_v_dub.bd com_v.patch;
the patch goes in tools/data/mono_voice/.
"""
import argparse
import base64
import io
import json
import os
import sys
import wave
import zipfile

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import local_paths  # noqa: E402
from extract_se_bank import Disc, decode_adpcm, effective_rate, parse_hd, write_wav  # noqa: E402
from repitch_voice import resample  # noqa: E402

RATE = 44100
GAP = 1.0


def bank(disc_dir, progs=None):
    disc = Disc(disc_dir)
    info = parse_hd(disc.find_file("sound/se/com_v.hd"))
    bd = bytes(disc.find_file("sound/se/com_v.bd"))
    rates = {}
    for p in info["progs"]:
        for s in p["splits"]:
            rates.setdefault(s["ssa"], effective_rate(s["note"], s["centre"], s["fine"]))
            if progs is not None:
                progs.setdefault(s["ssa"], set()).add(p["index"])
    return bd, rates


def fit(x, n):
    """x resampled to exactly n samples."""
    if len(x) == n:
        return x.astype(np.float64)
    y = resample(x.astype(np.float64), len(x) / float(n))
    return np.concatenate((y, np.zeros(max(0, n - len(y)))))[:n]


def read_wav(path):
    with wave.open(path if isinstance(path, str) else io.BytesIO(path), "rb") as w:
        ch, width, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(n)
    if width == 2:
        x = np.frombuffer(raw, "<i2").astype(np.float64)
    elif width == 3:
        b = np.frombuffer(raw, np.uint8).reshape(-1, 3).astype(np.int32)
        x = ((b[:, 0] | (b[:, 1] << 8) | (b[:, 2] << 16)) << 8 >> 8).astype(np.float64) / 256.0
    elif width == 4:
        x = np.frombuffer(raw, "<i4").astype(np.float64) / 65536.0
    else:
        sys.exit("%s: %d-byte samples; save it as 16-bit PCM .wav" % (path, width))
    x = x.reshape(-1, ch).mean(axis=1)
    return fit(x, int(round(len(x) * RATE / float(rate)))) if rate != RATE else x


def export(a):
    bd, rates = bank(a.disc)
    gap = np.zeros(int(GAP * RATE))
    parts, clips, at = [], [], 0
    for ssa in sorted(rates):
        pcm, _, _ = decode_adpcm(bd, ssa)
        x = fit(pcm, int(round(len(pcm) * RATE / float(rates[ssa]))))
        at += len(gap)
        clips.append(dict(ssa=ssa, start=at, length=len(x), rate=rates[ssa], samples=len(pcm)))
        parts += [gap, x]
        at += len(x)
    parts.append(gap)
    track = np.clip(np.round(np.concatenate(parts)), -32768, 32767).astype(np.int16)
    write_wav(a.out, track, RATE)
    meta = os.path.splitext(a.out)[0] + ".json"
    with open(meta, "w") as f:
        json.dump(dict(rate=RATE, total=len(track), clips=clips), f, indent=1)
    print("%s: %d clips, %.1f s; layout in %s" % (a.out, len(clips), len(track) / float(RATE), meta))


def rms(x):
    return float(np.sqrt(np.mean(np.square(x)))) if len(x) else 0.0


def import_(a):
    with open(a.json) as f:
        meta = json.load(f)
    x = read_wav(a.wav)
    scale = len(x) / float(meta["total"])
    if abs(scale - 1.0) > 0.002:
        print("the track is %.2f%% %s than the original; positions scaled to fit"
              % (abs(scale - 1) * 100, "longer" if scale > 1 else "shorter"))
    bd, _ = bank(a.disc)
    os.makedirs(a.pcmdir, exist_ok=True)
    for c in meta["clips"]:
        s, n = int(round(c["start"] * scale)), int(round(c["length"] * scale))
        seg = x[s : s + n]
        y = fit(seg, c["samples"])
        if not a.keep_level:
            ref = rms(decode_adpcm(bd, c["ssa"])[0].astype(np.float64))
            got = rms(y)
            if got > 0:
                y *= min(4.0, max(0.25, ref / got))
        np.save(os.path.join(a.pcmdir, "%06d.npy" % c["ssa"]), np.clip(np.round(y), -32768, 32767).astype(np.int16))
    print("%s: %d clips written" % (a.pcmdir, len(meta["clips"])))


def page(a):
    progs = {}
    bd, rates = bank(a.disc, progs)
    clips = []
    for ssa in sorted(rates):
        pcm, _, _ = decode_adpcm(bd, ssa)
        x = np.clip(np.round(fit(pcm, int(round(len(pcm) * RATE / float(rates[ssa]))))), -32768, 32767).astype("<i2")
        p = progs[ssa]
        kind = "Breath" if p == {0} else "Long call" if p == {5} else "Grunt"
        clips.append(dict(ssa=ssa, kind=kind, n=len(x), dur=len(x) / float(RATE), b64=base64.b64encode(x.tobytes()).decode()))
    tpl = os.path.join(os.path.dirname(os.path.abspath(__file__)), "data", "dub_page", "template.html")
    with io.open(tpl, encoding="utf-8") as f:
        html = f.read()
    assert html.count("/*CLIPS*/[]") == 1
    with io.open(a.out, "w", encoding="utf-8") as f:
        f.write(html.replace("/*CLIPS*/[]", json.dumps(clips)))
    print("%s: %d clips" % (a.out, len(clips)))


def takes(a):
    bd, rates = bank(a.disc)
    os.makedirs(a.pcmdir, exist_ok=True)
    n = 0
    with zipfile.ZipFile(a.zip) as z:
        for t in json.loads(z.read("takes.json"))["takes"]:
            ssa = int(t["ssa"])
            ref = decode_adpcm(bd, ssa)[0].astype(np.float64)
            x = read_wav(z.read(t["file"]))
            y = fit(x, int(round(len(x) * rates[ssa] / float(RATE))))
            y = np.concatenate((y, np.zeros(max(0, len(ref) - len(y)))))[: len(ref)]
            fade = min(len(y), int(0.01 * rates[ssa]))
            if fade:
                y[-fade:] *= np.linspace(1.0, 0.0, fade)
            if not a.keep_level and rms(y) > 0:
                y *= min(4.0, max(0.25, rms(ref) / rms(y)))
            np.save(os.path.join(a.pcmdir, "%06d.npy" % ssa), np.clip(np.round(y), -32768, 32767).astype(np.int16))
            n += 1
    print("%s: %d takes written; %d clips keep Wander's" % (a.pcmdir, n, len(rates) - n))


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    disc = local_paths.disc_dir()
    e = sub.add_parser("export")
    e.add_argument("out")
    e.add_argument("--disc", default=disc)
    i = sub.add_parser("import")
    i.add_argument("wav")
    i.add_argument("json")
    i.add_argument("pcmdir")
    i.add_argument("--keep-level", action="store_true")
    i.add_argument("--disc", default=disc)
    g = sub.add_parser("page")
    g.add_argument("out")
    g.add_argument("--disc", default=disc)
    k = sub.add_parser("takes")
    k.add_argument("zip")
    k.add_argument("pcmdir")
    k.add_argument("--keep-level", action="store_true")
    k.add_argument("--disc", default=disc)
    a = ap.parse_args()
    dict(export=export, page=page, takes=takes)[a.cmd](a) if a.cmd != "import" else import_(a)


if __name__ == "__main__":
    main()

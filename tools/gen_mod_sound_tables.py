#!/usr/bin/env python3
"""Generate src/kernel/platform/mod_sound_tables_backend.h from the player's retail NICO.DAT: the game's music and
ambient sound as the mod `music` table and a look's `music` / `sound` fields name them.

  python tools/gen_mod_sound_tables.py [--nico PATH] [--out PATH] [--check]

Read from the disc:
  - every AdpcmSeq_<name> the archive holds (a byte scan, as tools/dump_nico_module.py --name does): its name, and
    whether it lies in the boot data (resident from the start) or in a stage group (resident with that group);
  - every square's ambient set: the `_AdpcmOrientENV_<square>` sheet of group 201..249 (the kind-2 `_AdpcmPackage`
    envBgmAttributeDispatch walks), each 0x50-byte record's stream (the record's +0x4C name), its flag byte (+0x44:
    bits 2-3 the reverb rule, bits 4-6 the ground key), its four volume bytes (+0x45..+0x48, one per wind level),
    start delay (+0x20), fade-in step (+0x24), end type and value (+0x34, +0x38) and fade-out step (+0x3C);
  - every colossus fight's music list: the orient sheet named as the colossus stage's kind-1 `_AdpcmPackage` (its
    second list, bgmPackageTickProc's priority 3; the first, priority 4, is the colossus's voices), in order.

--check writes nothing and exits 1 when the header differs. Exit 0 written / up to date, 1 stale, 3 UNMEASURED (no disc).
"""
import argparse
import os
import re
import struct
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "tools"))
OUT = os.path.join(REPO, "src", "kernel", "platform", "mod_sound_tables_backend.h")
BOOT_END = 0x200000  # the boot data's modules end well before this offset of NICO.DAT
REC = 0x50
# The colossus stages' kind-1 packages (group: package name, colossus), measured by name in tools/read_game_assets.py's
# COLOSSI order.
FIGHTS = (("MINOTOUR_A", "valus"), ("MAMMMOTH", "quadratus"), ("KNIGHT", "gaius"), ("KIRIN", "phaedra"),
          ("BIRD", "avion"), ("MINOTOUR_B", "barba"), ("EEL", "hydrus"), ("YAMORI_B", "kuromori"),
          ("KAME", "basaran"), ("NARGA", "dirge"), ("LEO", "celosia"), ("POSEIDON", "pelagia"),
          ("SNAKE", "phalanx"), ("CERBERUS", "cenobia"), ("MINOTOUR_C", "argus"), ("BUDDHA", "malus"))


def seq_names(nico):
    pat = re.compile(rb"AdpcmSeq_[A-Za-z0-9_]+")
    found = {}
    ch = 64 << 20
    with open(nico, "rb") as f:
        off = 0
        while True:
            f.seek(off)
            b = f.read(ch + 256)
            if not b:
                break
            for m in pat.finditer(b):
                if m.start() < ch:
                    n = m.group().decode()[9:]
                    found[n] = min(found.get(n, off + m.start()), off + m.start())
            off += ch
    return {n: o < BOOT_END for n, o in found.items()}


def orient_records(xff):
    """[(name, raw 0x50 bytes)] of an orient sheet module."""
    import dump_nico_module as dnm
    h, secs, syms, blocks = dnm.parse(xff)
    data = {s["idx"]: xff[s["file_off"]:s["file_off"] + s["size"]] for s in secs if s["type"] == 1 and s["file_off"]}
    sheet = next(s for s in syms if s["name"].startswith("_AdpcmOrient"))
    sect = data[sheet["sect"]]
    relocs = {}
    for b in blocks:
        for off, _t, si, stored in b["rows"]:
            if b["sect"] == sheet["sect"]:
                relocs[off] = (syms[si]["sect"] if si < len(syms) else None, stored)
    out = []
    for k in range(sheet["size"] // REC):
        at = sheet["addr"] + k * REC
        raw = sect[at:at + REC]
        tsect, stored = relocs.get(at + 0x4C, (None, None))
        name = ""
        if tsect in data and stored is not None:
            s = data[tsect]
            name = s[stored:s.index(b"\0", stored)].decode("latin1")
        out.append((name, raw))
    return out


def scan(nico):
    import read_game_assets as rga
    disc = rga.Disc(nico)
    envs, fights = {}, {}
    want_fight = {p for p, _ in FIGHTS}
    for gi in list(range(201, 250)) + list(range(2180, 2280)):
        for e in disc.entries(gi):
            n = e["name"].rstrip(b"\0").decode("latin1") if isinstance(e["name"], bytes) else e["name"]
            if e["type"] != 71 or not e["xff"]:
                continue
            if n.startswith("ENV_") and 201 <= gi <= 249:
                envs[n[4:]] = orient_records(bytes(e["xff"]))
            elif n in want_fight and n not in fights:
                fights[n] = orient_records(bytes(e["xff"]))
        disc._cache.clear()
    return envs, fights


def area_of(square):
    return (int(square[1:]) * 10) + (ord(square[0]) - ord("A"))


def fl(v):
    t = "%g" % v
    return (t if ("." in t or "e" in t) else t + ".0") + "f"


def cstr(s):
    return '"%s"' % s.replace("\\", "\\\\").replace('"', '\\"')


def render(names, envs, fights):
    f32 = lambda raw, o: struct.unpack_from("<f", raw, o)[0]
    i32 = lambda raw, o: struct.unpack_from("<i", raw, o)[0]
    ambient = sorted({n for recs in envs.values() for n, _ in recs})
    music = sorted({n for recs in fights.values() for n, _ in recs})
    L = ["#pragma once",
         "// Generated by tools/gen_mod_sound_tables.py from the retail PAL NICO.DAT; do not edit. The game's music and",
         "// ambient sound by name: data only.",
         "#include <cstdint>", "", "namespace kernel {", "namespace platform {", "",
         "// Every AdpcmSeq_<name> on the disc; `boot`: in the boot data, resident from the start (else with a stage group).",
         "struct SoundSeqName {", "    const char* name;", "    bool boot;", "};",
         "inline constexpr SoundSeqName kSoundSeqNames[] = {"]
    for n in sorted(names, key=str.lower):
        L.append("    {%s, %s}," % (cstr(n), "true" if names[n] else "false"))
    L += ["};", "",
          "// One record of a square's ambient set (_AdpcmOrientENV_<square>), the fields envBgmAttributeDispatch and the",
          "// channel tick read: +0x44 flags (bits 2-3 reverb rule, bits 4-6 ground key), +0x45..+0x48 volume per wind level,",
          "// +0x20 start delay, +0x24 fade-in step, +0x34/+0x38 end type and value, +0x3C fade-out step.",
          "struct SoundEnvRecord {", "    const char* seq;", "    std::uint8_t flags;", "    std::uint8_t vol[4];",
          "    float startDelay, volRate;", "    std::int32_t endType;", "    float endValue, fadeTime;", "};",
          "struct SoundEnvSet {", "    const char* square;", "    int area;", "    int first, count;  // in kSoundEnvRecords",
          "};", "inline constexpr SoundEnvRecord kSoundEnvRecords[] = {"]
    sets = []
    k = 0
    for sq in sorted(envs, key=lambda s: area_of(s)):
        recs = envs[sq]
        sets.append((sq, area_of(sq), k, len(recs)))
        for n, raw in recs:
            L.append("    {%s, 0x%02x, {%d, %d, %d, %d}, %s, %s, %d, %s, %s}," % (
                cstr(n), raw[0x44], raw[0x45], raw[0x46], raw[0x47], raw[0x48], fl(f32(raw, 0x20)), fl(f32(raw, 0x24)),
                i32(raw, 0x34), fl(f32(raw, 0x38)), fl(f32(raw, 0x3C))))
            k += 1
    L += ["};", "inline constexpr SoundEnvSet kSoundEnvSets[] = {"]
    for sq, a, first, cnt in sets:
        L.append("    {%s, %d, %d, %d}," % (cstr(sq), a, first, cnt))
    L += ["};", "",
          "// A colossus fight's music list: its stage's kind-1 _AdpcmPackage's second list (priority 3), in order.",
          "struct SoundFightList {", "    const char* colossus;", "    const char* package;", "    const char* tracks[8];",
          "};", "inline constexpr SoundFightList kSoundFights[] = {"]
    for pkg, col in FIGHTS:
        tr = [n for n, _ in fights.get(pkg, [])][:8]
        L.append("    {%s, %s, {%s}}," % (cstr(col), cstr(pkg), ", ".join(cstr(t) for t in tr)))
    L += ["};", "", "}  // namespace platform", "}  // namespace kernel", ""]
    return "\n".join(L), len(ambient), len(music)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--nico")
    ap.add_argument("--out", default=OUT)
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    import read_game_assets as rga
    nico = a.nico or rga.default_nico()
    if not nico or not os.path.exists(nico):
        print("UNMEASURED: no NICO.DAT (pass --nico or set AOM_DISC_DIR)")
        return 3
    names = seq_names(nico)
    envs, fights = scan(nico)
    text, n_amb, n_mus = render(names, envs, fights)
    if len(envs) < 40 or len(fights) < 16:
        print("refused: %d ambient sets, %d fight lists read (expected 49 and 16)" % (len(envs), len(fights)))
        return 1
    old = open(a.out, encoding="utf-8").read() if os.path.exists(a.out) else None
    if a.check:
        print("up to date" if old == text else "stale: rerun without --check")
        return 0 if old == text else 1
    with open(a.out + ".tmp", "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    os.replace(a.out + ".tmp", a.out)
    print("wrote %s: %d stream names, %d ambient sets (%d streams), %d fight lists (%d tracks)" % (
        a.out, len(names), len(envs), n_amb, len(fights), n_mus))
    return 0


if __name__ == "__main__":
    sys.exit(main())

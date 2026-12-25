#!/usr/bin/env python3
"""Write the game's textures as PNG from the player's own NICO.DAT, to preview them in Blender.

    python tools/export_game_textures.py [--nico NICO.DAT] [--out DIR] [--model minotaur_A] [--group N]
                                         [--stage N] [--name "sz_fur_*"] [--kind fur_shell] [--index-only]
    python tools/export_game_textures.py --self-test

Each texture is a texlist_def's NTO in a disc group; its name is the NTO's exported symbol, the name an imported
model's material gives as aom_game_texture (tools/import_gltf.py) so the game draws it from the player's copy.
DIR (default ~/aom_game_textures, outside any checkout) gets one <name>.png per texture (the base level, CLUT
alpha 0..128 scaled to 0..255) and index.json + index.tsv: per texture its size and format, the groups that hold
it and the stage segments that load them, the models that draw it with their surface names, and a kind guessed
from those names (fur_shell, fur, eye, glow, overlay, stone, skin, other). A DIR inside a git checkout or with a
`mods` folder in its path is refused: the images are the game's and are never committed or shipped in a mod.

Filters (all optional, combined with AND): --model (a model the texture is drawn by, e.g. minotaur_A, Valus;
substring, any case), --group / --stage (held by that disc group / loaded by that stage segment), --name (fnmatch
pattern), --kind. --index-only writes the index without images.
Exit: 0 ok / 2 failed / 3 UNMEASURED (NICO.DAT absent).
"""
import argparse
import collections
import fnmatch
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_nico_manifest import parse_header_bytes, resolve_category  # noqa: E402
from pack_nico_group import parse_group_blob, parse_payload  # noqa: E402
from write_mod_assets import Xff  # noqa: E402

ENC = "latin1"
DEFAULT_OUT = os.path.join(os.path.expanduser("~"), "aom_game_textures")
PSM_NAMES = {0x00: "PSMCT32", 0x01: "PSMCT24", 0x02: "PSMCT16", 0x13: "PSMT8", 0x14: "PSMT4"}


def default_nico():
    d = os.environ.get("AOM_DISC_DIR")
    if d and os.path.exists(os.path.join(d, "NICO.DAT")):
        return os.path.join(d, "NICO.DAT")
    from write_mod_assets import DEFAULT_NICO
    return DEFAULT_NICO


def cstr(b, o):
    return b[o:b.index(b"\0", o)].decode(ENC)


def nto_info(x):
    """(exported name, w, h, psm) of an NTO file, or None."""
    try:
        c = Xff(x)
    except (ValueError, struct.error):
        return None
    names = [s["name"] for s in c.symbols if s["name"]]
    r = c.rodata
    if len(names) != 1 or r[:4] != b"NTO2":
        return None
    gs = struct.unpack_from("<I", r, 0x1C)[0]
    return names[0], 1 << (gs >> 16 & 0xF), 1 << (gs >> 20 & 0xF), gs & 0xFF


def nmo_textures(x):
    """An NMO's texture uses: [(texture name, surface name, role)] with role "base" (+0x2C) or "second" (+0x3C of a
    kind-2 surface)."""
    try:
        c = Xff(x)
    except (ValueError, struct.error):
        return []
    r = c.rodata
    try:
        tex_off, tex_n = struct.unpack_from("<2I", r, c.entry + 0x40)
        srf_off, srf_n = struct.unpack_from("<2I", r, c.entry + 0x50)
        tex = [cstr(r, struct.unpack_from("<I", r, tex_off + 32 * i + 4)[0]) for i in range(tex_n)]
        out = []
        for i in range(srf_n):
            o = srf_off + 288 * i
            name = cstr(r, struct.unpack_from("<I", r, o + 0xC)[0])
            kind, = struct.unpack_from("<I", r, o + 0x1C)
            t1, = struct.unpack_from("<i", r, o + 0x2C)
            t2, = struct.unpack_from("<i", r, o + 0x3C)
            if 0 <= t1 < tex_n:
                out.append((tex[t1], name, "base"))
            if kind == 2 and 0 <= t2 < tex_n:
                out.append((tex[t2], name, "second"))
        return out
    except (ValueError, struct.error, IndexError):
        return []


def guess_kind(name, uses):
    """A kind from the texture's name and the surfaces that draw it."""
    n = name.lower()
    srfs = [s.lower() for _, s, _ in uses]
    roles = {r for _, _, r in uses}
    if any(k in n for k in ("weak", "jakuten", "trigger", "_eff")):
        return "glow"
    if "eye" in n:
        return "eye"
    if any("_fur0" in s and "weak" not in s and not s.endswith("_fur00") for s in srfs) or \
            fnmatch.fnmatch(n, "sz_fur_a[0-9]"):
        return "fur_shell"
    if any("weak" in s or "_eff" in s for s in srfs):
        return "glow"
    if any("eye" in s for s in srfs):
        return "eye"
    if roles == {"second"} or any(k in n for k in ("yogore", "_sdw", "shadow", "kasure", "_ware", "koke", "moss")):
        return "overlay"
    if "fur" in n or "hige" in n or any("fur" in s or "_ita" in s or "hige" in s for s in srfs):
        return "fur"
    if any(k in n for k in ("iwa", "stone", "ishi", "rock", "hone", "bone")) or \
            any(k in s for s in srfs for k in ("iwa", "stone", "armor", "yoroi", "hone", "kara")):
        return "stone"
    if any(k in n for k in ("hifu", "skin", "noise")) or any("hifu" in s or "skin" in s for s in srfs):
        return "skin"
    return "other"


def model_key(path):
    return os.path.splitext(os.path.basename(path))[0]


def scan(nico, log=print):
    """Every texture of the disc's groups: {name: dict(w, h, psm, groups, nto (bytes), uses)} plus {group: [stage
    segments]}. A language texture group (one copy per disc language; most colossi's textures and models are in one)
    is read in its first language's copy, and its number is that copy's flat group index."""
    with open(nico, "rb") as f:
        hdr = parse_header_bytes(f.read(0x23000), 1)
        stage = hdr["records"][0]
        seg_of = collections.defaultdict(list)
        for cat in range(stage["count"]):
            gi = resolve_category(stage, cat, 1)
            if gi >= 0:
                seg_of[gi].append(cat)
        tex = {}
        uses = collections.defaultdict(set)
        normal, langs = hdr["group_count_normal"], stage["tex_languages"]
        for gi in list(range(normal)) + [normal + k * langs for k in range(hdr["tex_group_count"])]:
            sec, sz = hdr["group_offsets"][gi]
            if not sz:
                continue
            f.seek(sec * 2048)
            blob = f.read(sz)
            try:
                ents = parse_group_blob(blob)
            except (ValueError, struct.error):
                continue
            for e in ents:
                if not e["payload"]:
                    continue
                try:
                    pl = parse_payload(e["payload"])
                except (ValueError, struct.error):
                    continue
                for s in pl["subs"]:
                    path = s["path"].rstrip(b"\0").decode(ENC)
                    ext = os.path.splitext(path)[1].lower()
                    if ext == ".nto" and e["type"] & 0x3FF == 1:
                        inf = nto_info(s["data"])
                        if inf is None:
                            continue
                        name, w, h, psm = inf
                        t = tex.setdefault(name, dict(w=w, h=h, psm=psm, groups=[], nto=s["data"], path=path))
                        if gi not in t["groups"]:
                            t["groups"].append(gi)
                    elif ext == ".nmo":
                        for tn, srf, role in nmo_textures(s["data"]):
                            uses[tn].add((model_key(path), srf, role))
    for name, t in tex.items():
        t["uses"] = sorted(uses.get(name, ()))
    return tex, dict(seg_of)


def decode_rgba(nto):
    """An NTO's base level as a PIL RGBA image (hash_pcsx2_texture's decode, which mirrors nto_loader.h)."""
    import numpy as np
    from PIL import Image
    from hash_pcsx2_texture import parse_nto, level_indices, csm1_index_order
    t = parse_nto(nto)
    if t is None or t["psm"] not in (0x13, 0x14):
        return None
    w, h = 1 << t["tw"], 1 << t["th"]
    nbytes = w * h * (8 if t["psm"] == 0x13 else 4) // 8
    idx = level_indices(t["pix"][:nbytes], w, h, t["psm"], bool(t["flags"] & 1))
    n = 256 if t["psm"] == 0x13 else 16
    clut = t["clut"].ljust(4 * n, b"\0")
    if t["psm"] == 0x13:
        clut = csm1_index_order(clut)
    pal = np.frombuffer(clut[:4 * n], dtype=np.uint8).reshape(n, 4).astype(np.uint16)
    pal[:, 3] = np.minimum(pal[:, 3] * 2, 255)
    return Image.fromarray(pal[idx].astype(np.uint8).reshape(h, w, 4), "RGBA")


def inside_checkout(path):
    p = os.path.abspath(path)
    while True:
        if os.path.exists(os.path.join(p, ".git")):
            return p
        up = os.path.dirname(p)
        if up == p:
            return None
        p = up


def check_out_dir(out):
    parts = [s.lower() for s in os.path.normpath(os.path.abspath(out)).replace("\\", "/").split("/")]
    if "mods" in parts or "mods_examples" in parts:
        raise SystemExit("--out %s: the game's images never go in a mod folder" % out)
    co = inside_checkout(out)
    if co:
        raise SystemExit("--out %s is inside the checkout %s; pick a folder outside it" % (out, co))


def select(tex, seg_of, a):
    out = []
    for name in sorted(tex, key=str.lower):
        t = tex[name]
        if a.name and not fnmatch.fnmatch(name.lower(), a.name.lower()):
            continue
        if a.group is not None and a.group not in t["groups"]:
            continue
        if a.stage is not None and not any(a.stage in seg_of.get(g, ()) for g in t["groups"]):
            continue
        if a.model and not any(a.model.lower() in m.lower() for m, _, _ in t["uses"]):
            continue
        t["kind"] = guess_kind(name, t["uses"])
        if a.kind and t["kind"] != a.kind:
            continue
        out.append(name)
    return out


MODEL_ALIASES = {"valus": "minotaur_A", "dormin": "dormin_A"}


def run(a):
    if not os.path.exists(a.nico):
        print("UNMEASURED: no NICO.DAT at %s (--nico, or AOM_DISC_DIR)" % a.nico)
        return 3
    check_out_dir(a.out)
    if a.model:
        a.model = MODEL_ALIASES.get(a.model.lower(), a.model)
    tex, seg_of = scan(a.nico)
    names = select(tex, seg_of, a)
    os.makedirs(a.out, exist_ok=True)
    rows, bad = [], 0
    for name in names:
        t = tex[name]
        models = sorted({m for m, _, _ in t["uses"]})
        row = collections.OrderedDict(
            name=name, width=t["w"], height=t["h"], format=PSM_NAMES.get(t["psm"], "0x%02x" % t["psm"]),
            kind=t["kind"], groups=t["groups"], stages=sorted({s for g in t["groups"] for s in seg_of.get(g, ())}),
            models=models, surfaces=["%s:%s%s" % (m, s, "" if r == "base" else " (second pass)")
                                     for m, s, r in t["uses"]], file=None)
        if not a.index_only:
            im = decode_rgba(t["nto"])
            if im is None:
                bad += 1
            else:
                row["file"] = name + ".png"
                tmp = os.path.join(a.out, name + ".png.tmp")
                im.save(tmp, "PNG")
                os.replace(tmp, os.path.join(a.out, name + ".png"))
        rows.append(row)
    with open(os.path.join(a.out, "index.json.tmp"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(dict(source=os.path.basename(a.nico), textures=rows), f, indent=1)
    os.replace(os.path.join(a.out, "index.json.tmp"), os.path.join(a.out, "index.json"))
    with open(os.path.join(a.out, "index.tsv.tmp"), "w", encoding="utf-8", newline="\n") as f:
        f.write("name\twidth\theight\tformat\tkind\tgroups\tstages\tmodels\n")
        for r in rows:
            f.write("%s\t%d\t%d\t%s\t%s\t%s\t%s\t%s\n" % (
                r["name"], r["width"], r["height"], r["format"], r["kind"], ",".join(map(str, r["groups"])),
                ",".join(map(str, r["stages"])), ",".join(r["models"])))
    os.replace(os.path.join(a.out, "index.tsv.tmp"), os.path.join(a.out, "index.tsv"))
    print("%d of %d textures%s -> %s%s" % (len(rows), len(tex), "" if a.index_only else " written",
                                           a.out, "; %d not decoded (not PSMT4/PSMT8)" % bad if bad else ""))
    return 0


def self_test(nico):
    if not os.path.exists(nico):
        print("UNMEASURED: no NICO.DAT at %s" % nico)
        return 3
    tex, seg_of = scan(nico)
    fails = 0
    for name, want in (("sz_fur_a1", "fur_shell"), ("hn_dormin_eye02", "eye")):
        t = tex.get(name)
        if t is None:
            print("FAIL: %s not found" % name)
            fails += 1
            continue
        k = guess_kind(name, t["uses"])
        im = decode_rgba(t["nto"])
        ok = k == want and im is not None and im.size == (t["w"], t["h"]) and t["groups"]
        print("%s: %s %dx%d groups %s kind %s, decoded %s" % ("ok" if ok else "FAIL", name, t["w"], t["h"],
                                                               t["groups"], k, im is not None))
        fails += not ok
    try:
        check_out_dir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "x"))
        print("FAIL: an --out inside the checkout was accepted")
        fails += 1
    except SystemExit:
        pass
    print("%d textures scanned; self-test %s" % (len(tex), "FAIL" if fails else "ok"))
    return 2 if fails else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--nico", default=None)
    ap.add_argument("--out", default=DEFAULT_OUT)
    ap.add_argument("--model")
    ap.add_argument("--group", type=int)
    ap.add_argument("--stage", type=int)
    ap.add_argument("--name")
    ap.add_argument("--kind", choices=("fur_shell", "fur", "eye", "glow", "overlay", "stone", "skin", "other"))
    ap.add_argument("--index-only", action="store_true")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    a.nico = a.nico or default_nico()
    try:
        return self_test(a.nico) if a.self_test else run(a)
    except SystemExit as e:
        print("error: %s" % e)
        return 2


if __name__ == "__main__":
    sys.exit(main())

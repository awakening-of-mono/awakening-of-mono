#!/usr/bin/env python3
"""Extract every sprite-menu part cell, caption page and sprite-tex page from the RETAIL NICO.DAT.

The PAL NICO.DAT lives in the EU ISO at sector 2762 (`isos/retail/NICO.DAT` is a 1 GiB truncation;
the sprite groups lie past it). Retail header: the stage category's `texGrpCnt` counts LANGUAGE
SEGMENTS, each with 5 (sector, size) pairs, one per sceScf code 1 EN, 2 FR, 3 ES, 4 DE, 5 IT. So
there are `grpCnt + 5 * texGrpCnt` groups, and language group gi has code `(gi - grpCnt) % 5 + 1`.

Within a group: TOC + `[nameLen][xffSize][name][xff2]` entries, then a tail whose NTO2-bearing
xff modules appear in TOC order of the type-1 (TexListDef) entries. A def's import record is
`[ptr][hash][typeword]`; a packed ref word w at offset o names the record at `o - (w & 0x3ffff)`,
and `hash == MakeStrHashValue("SH_" + TypeDefName + name)`, which is also the TOC name_hash.
`(typeword >> 11) & 0xF` is the language kind (0 = any, else the sceScf code).

SpriteMenuPartsDef (128 B; layout from un_createSpriteFromPartRecord): +0 packed tex ref,
+4 MakeStrHashValue(part name), +28/+32 x,y, +36/+40 scale, +44/+48 u0,v0, +52/+56 w,h,
+60..+72 RGBA (128 = 1.0), +76 rotation, +80 blend selector.

    python tools/extract_text_sprite_cells.py --out DIR [--iso ISO] [--base-sector N] [--no-png]
Writes DIR/pages/*.png (whole textures), DIR/cells/<partsdef>/*.png (one crop per part) and
DIR/cells.json. Exit: 0 ok / 2 failed check / 3 UNMEASURED (ISO absent).
"""
import argparse
import hashlib
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from list_nico_group_entries import RETAIL_ISO, RETAIL_BASE_SECTOR, SECTOR  # noqa: E402
from dump_nico_module import parse as parse_xff  # noqa: E402
from hash_symbols import make_hash  # noqa: E402
from nto2ppm import convert_nto2  # noqa: E402

LANG = {0: "any", 1: "EN", 2: "FR", 3: "ES", 4: "DE", 5: "IT"}
T_TEX, T_SPRTEX, T_MENU, T_LAYER, T_PARTS, T_CAPTION, T_TEXCTX = 0x1, 0x67, 0x68, 0x69, 0x6A, 0x6C, 0x6D


def u32(d, o):
    return struct.unpack_from("<I", d, o)[0]


def f32(d, o):
    return struct.unpack_from("<f", d, o)[0]


def all_groups(f, base):
    f.seek(base)
    hd = f.read(0x80000)
    start = hd.index(b"stagetexseg_def\0") + 16
    cnt = u32(hd, start)
    tend = start + 4 + 2 * cnt
    grp, tex = struct.unpack_from("<2I", hd, tend)
    pos = tend + 8
    return [struct.unpack_from("<2I", hd, pos + 8 * i) for i in range(grp + 5 * tex)], grp


def read_group(f, base, sector, size):
    f.seek(base + sector * SECTOR)
    blob = f.read(size)
    n = u32(blob, 0)
    toc = [struct.unpack_from("<4I", blob, 4 + 16 * i) for i in range(n)]
    pos = 4 + 16 * n
    ents = []
    for t in toc:
        nl, xs = struct.unpack_from("<2I", blob, pos)
        name = blob[pos + 8:pos + 8 + nl].rstrip(b"\0").decode("latin1")
        ents.append(dict(type=t[0], hash=t[1], name=name, xff=blob[pos + 8 + nl:pos + 8 + nl + xs]))
        pos += 8 + nl + xs
    # NTO2 xff modules in the tail, in order
    ntos, p = [], pos
    while p + 0x20 <= len(blob):
        if blob[p:p + 4] in (b"xff2", b"xff\0") and u32(blob, p + 4) == 0 and u32(blob, p + 8) == 0:
            sz = u32(blob, p + 0x14)
            if 0 < sz <= len(blob) - p:
                if b"NTO2" in blob[p:p + sz]:
                    ntos.append(blob[p:p + sz])
                p += sz
                continue
        q = [x for x in (blob.find(b"xff2", p + 1), blob.find(b"xff\0", p + 1)) if x >= 0]
        if not q:
            break
        p = min(q)
    texents = [e for e in ents if e["type"] == T_TEX]
    if len(texents) != len(ntos):
        raise RuntimeError("group at sector %d: %d TexListDef entries but %d NTO2 modules"
                           % (sector, len(texents), len(ntos)))
    for e, x in zip(texents, ntos):
        stem = e["name"][4:] if e["name"].startswith("tex_") else e["name"]
        if not x[:x.rfind(b".nto")].endswith(stem.encode("latin1")):
            raise RuntimeError("NTO order mismatch: %s" % e["name"])
        e["nto"] = x
    return ents


class Def:
    """One sheet def module: sect-1 bytes, symbols, sect-4 export words."""

    def __init__(self, x):
        h, secs, syms, blocks = parse_xff(x)
        s1 = [s for s in secs if s["idx"] == 1][0]
        self.d = x[s1["file_off"]:s1["file_off"] + s1["size"]]
        s4 = [s for s in secs if s["idx"] == 4]
        self.d4 = x[s4[0]["file_off"]:s4[0]["file_off"] + s4[0]["size"]] if s4 and s4[0]["size"] else b""
        self.syms = syms

    def struct_sym(self, prefix):
        return [s for s in self.syms if s["sect"] == 1 and s["name"].startswith(prefix)][0]

    def exports(self, prefix):
        """[(suffix, sect-1 offset)] for sect-4 symbols named prefix*."""
        return sorted(((s["name"][len(prefix):], u32(self.d4, s["addr"]))
                       for s in self.syms if s["sect"] == 4 and s["name"].startswith(prefix)),
                      key=lambda t: t[1])

    def ref(self, o):
        """Packed ref at sect-1 offset o -> (hash, type id, language kind) or None."""
        back = u32(self.d, o) & 0x3FFFF
        if not back:
            return None
        r = o - back
        tw = u32(self.d, r + 8)
        return u32(self.d, r + 4), tw & 0x7FF, (tw >> 11) & 0xF


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--iso", default=RETAIL_ISO)
    ap.add_argument("--base-sector", type=int, default=RETAIL_BASE_SECTOR)
    ap.add_argument("--no-png", action="store_true")
    a = ap.parse_args()
    if not os.path.exists(a.iso):
        print("UNMEASURED: not found: %s" % a.iso)
        return 3
    base = a.base_sector * SECTOR
    f = open(a.iso, "rb")
    groups, ngrp = all_groups(f, base)

    tex = {}      # hash -> dict(name, nto, groups)
    defs = {}     # hash -> dict(type, name, def, groups, md5)
    nent = 0
    tex_all = set()
    for gi, (sec, size) in enumerate(groups):
        lang_groups = gi >= ngrp
        if not lang_groups:
            # stage groups: count textures only (no sprite defs live there; checked below)
            f.seek(base + sec * SECTOR)
            n = u32(f.read(4), 0)
            toc = [struct.unpack("<4I", f.read(16)) for _ in range(n)]
            nent += n
            for t in toc:
                if t[0] == T_TEX:
                    tex_all.add(t[1])
                if t[0] in (T_SPRTEX, T_MENU, T_LAYER, T_PARTS, T_CAPTION, T_TEXCTX):
                    print("FAIL: sprite def type 0x%x in stage group %d" % (t[0], gi))
                    return 2
            continue
        code = (gi - ngrp) % 5 + 1
        ents = read_group(f, base, sec, size)
        nent += len(ents)
        for e in ents:
            if e["type"] == T_TEX:
                tex_all.add(e["hash"])
                t = tex.setdefault(e["hash"], dict(name=e["name"], md5=hashlib.md5(e["nto"]).hexdigest(),
                                                   nto=e["nto"], groups=[]))
                if t["md5"] != hashlib.md5(e["nto"]).hexdigest():
                    t.setdefault("variants", []).append(gi)
                t["groups"].append([gi, LANG[code]])
            elif e["type"] in (T_SPRTEX, T_MENU, T_LAYER, T_PARTS, T_CAPTION, T_TEXCTX):
                dd = defs.setdefault(e["hash"], dict(type=e["type"], name=e["name"], xff=e["xff"],
                                                     md5=hashlib.md5(e["xff"]).hexdigest(), groups=[]))
                if dd["md5"] != hashlib.md5(e["xff"]).hexdigest():
                    dd.setdefault("variants", []).append(gi)
                dd["groups"].append([gi, LANG[code]])

    def texinfo(h):
        t = tex.get(h)
        return (t["name"] if t else None)

    # menus -> layer defs, layer defs -> (layer, parts def)
    owner_layerdef = {}   # layerdef hash -> [(menu, kind)]
    owner_parts = {}      # partsdef hash -> [(layerdef name, layer name)]
    for h, dd in defs.items():
        D = Def(dd["xff"])
        if dd["type"] == T_MENU:
            o = D.struct_sym("_ScriptSpriteMenuObjDef")["addr"]
            for k in range(5):
                r = D.ref(o + 4 + 4 * k)
                if r:
                    owner_layerdef.setdefault(r[0], []).append((dd["name"], LANG[r[2]]))
        elif dd["type"] == T_LAYER:
            for lname, o in D.exports("SpriteMenuLayerDef_%s_" % dd["name"]):
                r = D.ref(o)
                if r:
                    owner_parts.setdefault(r[0], []).append((dd["name"], lname))

    cells, pages = [], {}
    os.makedirs(os.path.join(a.out, "pages"), exist_ok=True)
    os.makedirs(os.path.join(a.out, "cells"), exist_ok=True)
    decoded = {}

    def page(h):
        if h in decoded:
            return decoded[h]
        t = tex.get(h)
        img = None
        if t is not None:
            res = convert_nto2(t["nto"])
            if res is not None:
                px, w, hgt, info = res
                from PIL import Image
                img = Image.frombytes("RGBA", (w, hgt), bytes(px))
                fn = "pages/%s_%08x.png" % (t["name"], h)
                if not a.no_png:
                    img.save(os.path.join(a.out, fn))
                pages[h] = dict(texture=t["name"], tex_hash="0x%08x" % h, width=w, height=hgt,
                                psm="0x%02x" % info["psm"], png=fn, groups=t["groups"],
                                variants=t.get("variants", []))
        decoded[h] = img
        return img

    for h, dd in sorted(defs.items(), key=lambda kv: kv[1]["name"]):
        D = Def(dd["xff"])
        if dd["type"] == T_PARTS:
            st = D.struct_sym("_SpriteMenuPartsDef")
            names = dict((o, n) for n, o in D.exports("SpriteMenuPartsDef_%s_" % dd["name"]))
            for i in range(st["size"] // 128):
                o = st["addr"] + 128 * i
                r = D.ref(o)
                th = r[0] if r else 0
                rect = [f32(D.d, o + 44 + 4 * k) for k in range(4)]
                rgba = [f32(D.d, o + 60 + 4 * k) for k in range(4)]
                pname = names.get(o, "#%d" % i)
                c = dict(kind="menu_part", parts_def=dd["name"], parts_def_hash="0x%08x" % h, index=i,
                         part=pname, part_hash="0x%08x" % u32(D.d, o + 4),
                         part_hash_ok=(u32(D.d, o + 4) == make_hash(pname)),
                         tex_hash="0x%08x" % th, texture=texinfo(th), tex_lang_kind=LANG[r[2]] if r else None,
                         u=rect[0], v=rect[1], w=rect[2], h=rect[3],
                         x=f32(D.d, o + 28), y=f32(D.d, o + 32), sx=f32(D.d, o + 36), sy=f32(D.d, o + 40),
                         rgba=rgba, rot=f32(D.d, o + 76), blend=u32(D.d, o + 80),
                         groups=dd["groups"], owners=owner_parts.get(h, []))
                c["menus"] = sorted(set(m for ld, _ in c["owners"] for m in
                                        ["%s[%s]" % mm for lh, ldd in defs.items() if ldd["name"] == ld
                                         for mm in owner_layerdef.get(lh, [])]))
                img = page(th) if th else None
                if img is not None and rect[2] > 0 and rect[3] > 0:
                    box = (int(rect[0]), int(rect[1]), int(rect[0] + rect[2]), int(rect[1] + rect[3]))
                    crop = img.crop(box)
                    c["crop_md5"] = hashlib.md5(crop.tobytes()).hexdigest()
                    c["crop_alpha_nonzero"] = crop.getchannel("A").getbbox() is not None
                    fn = "cells/%s/%02d_%s.png" % (dd["name"], i, pname)
                    if not a.no_png:
                        os.makedirs(os.path.join(a.out, "cells", dd["name"]), exist_ok=True)
                        crop.save(os.path.join(a.out, fn))
                    c["png"] = fn
                cells.append(c)
        elif dd["type"] == T_CAPTION:
            st = D.struct_sym("_SSpriteCaptionTable")
            for i in range(st["size"] // 24):
                o = st["addr"] + 24 * i
                r = D.ref(o)
                ctx = defs.get(r[0]) if r else None
                row, posy = D.d[o + 5], struct.unpack_from("<H", D.d, o + 6)[0]
                langs = []
                if ctx:
                    C = Def(ctx["xff"])
                    co = C.struct_sym("_TexContextDef")["addr"]
                    for k in range(5):
                        rr = C.ref(co + 4 * k)
                        if rr:
                            img = page(rr[0])
                            fn = None
                            if img is not None:
                                fn = "captions/%s_%02d_%s_row%d.png" % (dd["name"], i, LANG[k + 1], row)
                                if not a.no_png:
                                    os.makedirs(os.path.join(a.out, "captions"), exist_ok=True)
                                    img.crop((0, 64 * row, img.width, 64 * row + 64)).save(os.path.join(a.out, fn))
                            langs.append(dict(lang=LANG[k + 1], tex_hash="0x%08x" % rr[0],
                                              texture=texinfo(rr[0]), page_png=pages.get(rr[0], {}).get("png"),
                                              strip_png=fn))
                # Entry: +0 packed tex_context ref, +4 u8 (1 in every entry), +5 u8 row of 64-px strip,
                # +6 u16 screen y (the caption quad is drawn from v = 64*row to 64*row + 64, full width).
                cells.append(dict(kind="caption", caption=dd["name"], caption_hash="0x%08x" % h, index=i,
                                  tex_context=ctx["name"] if ctx else None, b4=D.d[o + 4], row=row, pos_y=posy,
                                  start=f32(D.d, o + 8), end=f32(D.d, o + 12), fade_in=f32(D.d, o + 16),
                                  fade_out=f32(D.d, o + 20), v0=64 * row, v1=64 * row + 64,
                                  per_language=langs, groups=dd["groups"]))
        elif dd["type"] == T_SPRTEX:
            st = D.struct_sym("_SpriteTexDef")
            o = st["addr"]
            r = D.ref(o)
            ctx = defs.get(r[0]) if r else None
            langs = []
            if ctx:
                C = Def(ctx["xff"])
                co = C.struct_sym("_TexContextDef")["addr"]
                for k in range(5):
                    rr = C.ref(co + 4 * k)
                    if rr:
                        page(rr[0])
                        langs.append(dict(lang=LANG[k + 1], tex_hash="0x%08x" % rr[0], texture=texinfo(rr[0]),
                                          png=pages.get(rr[0], {}).get("png")))
            cells.append(dict(kind="sprite_tex", sprite_tex=dd["name"], index=0,
                              tex_context=ctx["name"] if ctx else None,
                              rect=[f32(D.d, o + 0x24 + 4 * k) for k in range(4)], per_language=langs,
                              groups=dd["groups"]))

    # language-group textures no def above references: decode as pages for inspection
    used = set(pages)
    unref = [h for h in tex if h not in used]
    for h in unref:
        page(h)
    summary = dict(
        iso=a.iso, base_sector=a.base_sector, groups=len(groups), stage_groups=ngrp,
        language_groups=len(groups) - ngrp, toc_entries=nent, texture_names_on_disc=len(tex_all),
        language_group_textures=len(tex), pages_decoded=len(pages),
        pages_unreferenced=len(unref),
        defs={("0x%x" % t): sum(1 for d in defs.values() if d["type"] == t)
              for t in (T_SPRTEX, T_MENU, T_LAYER, T_PARTS, T_CAPTION, T_TEXCTX)},
        menu_part_cells=sum(1 for c in cells if c["kind"] == "menu_part"),
        caption_entries=sum(1 for c in cells if c["kind"] == "caption"),
        sprite_tex_defs=sum(1 for c in cells if c["kind"] == "sprite_tex"),
        part_hash_mismatch=sum(1 for c in cells if c["kind"] == "menu_part" and not c["part_hash_ok"]),
    )
    with open(os.path.join(a.out, "cells.json"), "w") as fo:
        json.dump(dict(summary=summary, pages=list(pages.values()), cells=cells), fo, indent=1)
    print(json.dumps(summary, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main())

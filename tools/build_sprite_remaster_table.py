#!/usr/bin/env python3
"""Write src/manager/sprite/sprite_remaster_cells.inc: the page cells the sprite remaster redraws.

    python tools/build_sprite_remaster_table.py --cells DIR [--text-table JSON] [--check]

DIR is the output of `tools/extract_text_sprite_cells.py --out DIR` (cells.json and pages/*.png) over the retail
ISO. A cell is a (texture, rect) some part of a family below samples; the family is chosen by part name, so every
language page of a widget comes in through its own part records. Cells of one page and family that overlap or
abut share one canvas, so the window's nine cannot seam; each keeps its own row, since a quad is redrawn only when
its UV rect is one of these part rects. A cell whose art is empty is left out, since the art draws nothing there.

Checks, each a failure: a family with no cell, two table rects of one page that intersect, a text cell of
--text-table (the maintainers' list of the disc's text cells; without it this check is skipped) inside a table rect, and a language page of a family missing
(every family below has a page in all five languages but those in SHARED, which have one page). A WHOLE family is
one cell covering its page. Another part whose cell lies
inside a canvas is printed: it is not a member, so it keeps the art.
Shape names come from shape_name(), which build_sprite_remaster_shapes.py also uses, so the two .inc files agree.
--check compares the generated text with the file instead of writing it. Exit: 0 ok / 1 differs / 2 failed check.
"""
import argparse
import hashlib
import json
import os
import re
import struct
import sys

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "src", "manager", "sprite", "sprite_remaster_cells.inc")

# family: part names (regex, whole name). Approved shapes per family: dev/aom_sprite_preview/make_preview.py.
FAMILIES = {
    "window": r"MAKEWINDOW_(TL|TC|TR|ML|MC|MR|BL|BC|BR)",
    "arrow": r"(GO|SAVE|TITLE_MENU|PAUSE_GAME|SAVE_MENU|BOOT|REPLAYMODE|TIMEATTACK)_CURSOR",
    "page_arrow": r"OPTIONS_(MENU_CURSOR2?|SLIDER_CURSOR2?|CURSOR_UP_OFF2?)",
    "box_off": r"PAUSE_0CHACKBOX_OFF",
    "box_on": r"PAUSE_0CHACKBOX_ON",
    "option_box": r"OPTION_BRIGHT_[WC]\d\d",
    "aspect_box": r"OPTIONS_ASPECT(169|43)_child",
    "slider": r"OPTIONS_SLIDER_(CAMCONTSPEED|BRIGHTNESS)",
    "corners": r"OPTIONS_SCR_POSITION_CURSOR(_child[1-4])?",
    "ta_check": r"TIMEATTACK_CHECK",
    "title_arrow": r"TITLE_CURSOR",
    "bonus_arrow": r"BONUS_ALART_CURSOR",
    "cfg_arrow": r"OPTIONS_(ACTION|ATTACK|HANG|HORSE_CONT|JUMP)_child2"
                 r"|OPTIONS_(ARMS_CHANGE2?|BOSS_TARGET|CAMERA_RESET|CAMERA_ZOOM)_child3",
    "lang_arrow": r"CHOOSE_CURSOR",
    "meter": r"MEMOCA_ACS_METER_(WAKU|MASK)_(LEFT|RIGHT|CENTER_sizeaffect)",
    "meter_fill": r"MEMOCA_ACS_METER_BAR(_BLUR)?_sizeaffect",
    "logo": r"PAL_TITLE_LOGO[12]",
    "bar_frame": r"(PLAYER|BOSS)_LIFE_WAKU_(CENTER|L_END|R_END)",
    "bar_back": r"(PLAYER|BOSS)_LIFE_MASK_(CENTER|L_END|R_END)",
}
# Families whose cells keep a canvas each though they abut: the save meter's pieces and its two fill layers are drawn
# apart, so a canvas shared with a neighbour on the page would filter its edge into the wrong piece.
APART = {"meter", "meter_fill"}
LANG_SUFFIX = re.compile(r"_(uk|fr|it|ge|sp)$", re.I)
# Pages no part record names, drawn whole (spriteDrawSprite of the map markers, the SPRTEX_WEAPON sprite): family: page.
WHOLE = {"map_cursor": "tex_map_cursor", "map_cone": "tex_map_cursor_vector", "arms_panel": "tex_arms_icon_bg"}
# Families on one page shared by every language.
SHARED = {"window", "logo", "bar_frame", "bar_back", "lang_arrow", "meter", "meter_fill"} | set(WHOLE)
# Families the text table's text cells may lie in: the title logo's letters are a picture, smoothed from the art.
TEXT_OK = {"logo"}
# The life bars: each part is its own canvas, since the bar's backing centre abuts its end cells on the page but not on
# screen. A centre is drawn with CLAMP REGION_REPEAT (the chain tables' wms 3), so the screen only ever shows its first
# period and SpriteBackend::draw cuts it into one quad per period: the table holds that period, marked tile.
BARS = {"bar_frame", "bar_back"}


def repeat_period(extent):
    """spriteSetGsBlendRegs' REGION_REPEAT mask for a part extent, plus one."""
    k = 0
    if extent > 2:
        k = 1
        v = 2
        while v < 11 and (1 << v) < extent:
            k = v
            v += 1
    return 1 << k


def load(cells_dir):
    d = json.load(open(os.path.join(cells_dir, "cells.json"), encoding="utf-8"))
    pages = {p["texture"]: p for p in d["pages"]}
    return d, pages


def page_pixels(cells_dir, page):
    return np.array(Image.open(os.path.join(cells_dir, page["png"])).convert("RGBA"))


def shape_name(family, crop):
    """The shape a cell is drawn with: its family and the art it covers, so equal art shares one canvas."""
    size = crop.shape[:2]
    # A side over 255 texels (the title logo) as two 16-bit words; the names of the smaller ones stay as they were.
    size = bytes(size) if max(size) < 256 else struct.pack("<2H", *size)
    h = hashlib.md5(np.ascontiguousarray(crop).tobytes() + size).hexdigest()[:8]
    return "%s_%s" % (family, h)


def entries(cells_dir, text_table=None):
    """[{page, texture, family, rect (u, v, w, h), parts, crop}] sorted by page then rect; raises on a failed check."""
    d, pages = load(cells_dir)
    by_rect = {}  # (texture, rect) -> set(part)
    for c in d["cells"]:
        if c["kind"] != "menu_part" or not c["texture"] or c["w"] <= 0 or c["h"] <= 0:
            continue
        r = tuple(int(round(c[k])) for k in ("u", "v", "w", "h"))
        by_rect.setdefault((c["texture"], r), set()).add(c["part"])
    picked = {}  # (texture, family) -> [rect]
    for (tex, r), parts in by_rect.items():
        fams = {f for f, rx in FAMILIES.items() for p in parts if re.fullmatch(rx, p)}
        if len(fams) > 1:
            raise SystemExit("FAIL: %s %s is in families %s" % (tex, r, sorted(fams)))
        if fams:
            picked.setdefault((tex, fams.pop()), []).append(r)
    for fam, tex in WHOLE.items():
        if tex not in pages:
            raise SystemExit("FAIL: no page %s for %s" % (tex, fam))
        r = (0, 0, pages[tex]["width"], pages[tex]["height"])
        by_rect.setdefault((tex, r), set()).add(fam)
        picked.setdefault((tex, fam), []).append(r)
    out = []
    pix = {}
    for (tex, fam), rects in sorted(picked.items()):
        tile = set()
        if fam in BARS:
            for i, r in enumerate(rects):
                if all(re.fullmatch(r"\w+_CENTER", p) for p in by_rect[(tex, r)]):
                    if r[0] != 0:
                        raise SystemExit("FAIL: %s %s: a repeating centre must start at u 0" % (tex, r))
                    cut = (r[0], r[1], repeat_period(r[2]), r[3])
                    by_rect[(tex, cut)] = by_rect[(tex, r)]
                    rects[i] = cut
                    tile.add(cut)
        merged = [[r[0], r[1], r[0] + r[2], r[1] + r[3]] for r in sorted(rects)]
        joined = fam not in BARS and fam not in APART
        while joined:
            joined = False
            for i in range(len(merged)):
                for j in range(i + 1, len(merged)):
                    m, b = merged[i], merged[j]
                    if b[0] <= m[2] and m[0] <= b[2] and b[1] <= m[3] and m[1] <= b[3]:
                        merged[i] = [min(m[0], b[0]), min(m[1], b[1]), max(m[2], b[2]), max(m[3], b[3])]
                        del merged[j]
                        joined = True
                        break
                if joined:
                    break
        if tex not in pix:
            pix[tex] = page_pixels(cells_dir, pages[tex])
        for m in merged:
            crop = pix[tex][m[1]:m[3], m[0]:m[2]]
            rect = (m[0], m[1], m[2] - m[0], m[3] - m[1])
            members = sorted(r for r in rects
                             if m[0] <= r[0] and r[0] + r[2] <= m[2] and m[1] <= r[1] and r[1] + r[3] <= m[3])
            parts = sorted(set().union(*(by_rect[(tex, r)] for r in members)))
            if crop[..., 3].max() == 0:
                print("left out, empty art: %s %s %s" % (tex, rect, ",".join(parts)))
                continue
            stem = tex[4:] if tex.startswith("tex_") else tex
            out.append(dict(page=stem, texture=tex, family=fam, rect=rect, members=members, parts=parts, crop=crop,
                            tile=rect in tile, pixels=pix[tex]))
    out.sort(key=lambda e: (e["page"], e["rect"]))

    fail = []
    for fam in list(FAMILIES) + list(WHOLE):
        # An English page may carry no suffix (bonus_font).
        langs = {(LANG_SUFFIX.search(e["page"]).group(1) if LANG_SUFFIX.search(e["page"]) else "uk").lower()
                 for e in out if e["family"] == fam}
        if fam in SHARED:
            if not any(e["family"] == fam for e in out):
                fail.append("no cell for %s" % fam)
        elif langs != {"uk", "fr", "it", "ge", "sp"}:
            fail.append("family %s has language pages %s" % (fam, sorted(langs)))
    text = json.load(open(text_table, encoding="utf-8"))["ui_cells"] if text_table else []
    others = [(t, r, ps) for (t, r), ps in by_rect.items()]
    for e in out:
        u, v, w, h = e["rect"]

        def inside(r):
            return u <= r[0] and r[0] + r[2] <= u + w and v <= r[1] and r[1] + r[3] <= v + h

        for f in out:
            if f is not e and f["texture"] == e["texture"]:
                a, b, c_, d_ = f["rect"]
                if a < u + w and u < a + c_ and b < v + h and v < b + d_:
                    fail.append("%s: %s and %s intersect" % (e["texture"], e["rect"], f["rect"]))
        for t in text:
            if t["kind"] == "text" and t["texture"] == e["texture"] and e["family"] not in TEXT_OK:
                r = [int(round(x)) for x in t["rect"]]
                if inside(r):
                    fail.append("%s %s holds text cell %s %s" % (e["texture"], e["rect"], r, t["id"]))
        for t, r, ps in others:
            if t == e["texture"] and inside(r) and not set(ps) <= set(e["parts"]):
                cr = pix[t][r[1]:r[1] + r[3], r[0]:r[0] + r[2]]
                if cr[..., 3].max() > 0:
                    print("note: %s %s also holds %s %s, which is not a member and keeps the art"
                          % (t, e["rect"], r, ",".join(sorted(ps))))
    if fail:
        raise SystemExit("FAIL:\n  " + "\n  ".join(fail))
    return out


def render(es):
    lines = ["// Generated by tools/build_sprite_remaster_table.py from the retail part records; do not edit.",
             "// page (the NTO header's name); u, v, w, h: a part's rect; then the rect of the canvas holding it; shape;",
             "// tile. All in texels of the page."]
    lines.append("inline constexpr Cell kCells[] = {")
    for e in es:
        for r in e["members"]:
            lines.append('    {"%s", %d, %d, %d, %d, %d, %d, %d, %d, %s, %d},'
                         % ((e["page"],) + tuple(r) + e["rect"] + ("Shape_" + shape_name(e["family"], e["crop"]),
                                                                   int(e["tile"]))))
    lines.append("};")
    return "\n".join(lines) + "\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cells", required=True)
    ap.add_argument("--text-table")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    if not a.text_table:
        print("note: no --text-table, so no check for text cells inside the rects")
    es = entries(a.cells, a.text_table)
    counts = {}
    for e in es:
        counts[e["family"]] = counts.get(e["family"], 0) + 1
    print("cells %d on %d pages: %s" % (len(es), len({e["page"] for e in es}),
                                         ", ".join("%s %d" % kv for kv in sorted(counts.items()))))
    text = render(es)
    if a.check:
        same = os.path.exists(OUT) and open(OUT, encoding="utf-8").read() == text
        print("same" if same else "DIFFERS: %s" % OUT)
        return 0 if same else 1
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("wrote %s" % OUT)
    return 0


if __name__ == "__main__":
    sys.exit(main())

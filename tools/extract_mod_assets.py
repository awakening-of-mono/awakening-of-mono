#!/usr/bin/env python3
"""Extract a NICO.DAT group into a mod's folder, one file per asset, and pack it back.

    python tools/extract_mod_assets.py extract --group 136 --object DORMIN_P OUT_DIR [--nico NICO.DAT]
    python tools/extract_mod_assets.py extract --group 136 --all OUT_DIR
    python tools/extract_mod_assets.py replace --group 102 MOD_DIR [--name mantle] [--force]
    python tools/extract_mod_assets.py replace --tex 114 [--lang 2] MOD_DIR [--name menu]
    python tools/extract_mod_assets.py pack GROUP_DIR OUT.bin       the group blob the game builds
    python tools/extract_mod_assets.py diff --group 102 GROUP_DIR   the files that differ from the disc's group
    python tools/extract_mod_assets.py diff --tex 114 [--lang 2] GROUP_DIR
    python tools/extract_mod_assets.py --self-test                   extract + pack == the disc's bytes

replace takes every entry of disc group N into MOD_DIR/groups/NAME (default group<N>) and maps N to NAME in
MOD_DIR/mod.json "replace_groups" (a minimal mod.json is written if there is none). At startup the game packs that
folder and reads it in place of group N; edit its files (tools/write_mod_assets.py) and restart to see a change.
--tex N does the same for language texture group N (a group with one copy per disc language, 1 to 5: English,
French, German, Italian, Spanish) into "replace_tex_groups": without --lang it takes language 1's copy and maps "N"
(every language reads it); with --lang L it takes language L's and maps "N.L". diff --tex compares with that copy.

--object takes the entries a GameObject needs: the GameObject def, every def its A tables name by
hash (transitively, within the group), and the texture defs its models import by name. --all takes
every entry. Entries keep the group's order (texture defs ahead of the models that import them).

Layout of GROUP_DIR (the game reads the same layout at startup, src/kernel/io/mod_groups_backend.h):
    group.json                      entries in group order: type word, name, hash, def file, payload
    defs/<sheet type>/<name>.xff2   one sheet def (xff2 module) per entry
    files/<game path>               one file per payload sub-file, at the path the game names it by
                                    (nmo/dormin_A.nmo, skel/dormin_A.skb, anim/..., col/..., nto/...)
The asset files are the game's own formats; tools/write_mod_assets.py dumps one to JSON and builds
it back.
Exit: 0 ok / 2 failed / 3 UNMEASURED (NICO.DAT absent).
"""
import argparse
import collections
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_nico_manifest import parse_header_bytes  # noqa: E402
from pack_nico_group import parse_group_blob, parse_payload, def_parts  # noqa: E402
import write_mod_assets as W  # noqa: E402

ENC = "latin1"
DATA_ALIGN = 2048
FORMAT = 1


def type_names(nico):
    """Sheet type id -> csv name, from the boot data (tools/list_nico_sheet_types.py)."""
    import list_nico_sheet_types as L
    return {i: r["csv"] for i, r in L.load_registry(nico, 0).items()}


TEX_LANGUAGES = 5


def read_span(nico, off, n):
    """n bytes at byte offset off of the archive. The disc folder's archive is NICO.DAT followed by XAB, XAC, ...
    (an ISO9660 file stops at 4 GB), each part on the sector after the last, as the game reads it (NicoDisc,
    src/kernel/io/nico_overlay_backend.h); the combined file (extracted/retail_pam1/NICO.DAT) is one part."""
    d = os.path.dirname(os.path.abspath(nico))
    parts, start = [], 0
    for p in [nico] + [os.path.join(d, "XA" + chr(c)) for c in range(ord("B"), ord("Z") + 1)]:
        if not os.path.exists(p):
            break
        size = os.path.getsize(p)
        parts.append((p, start, size))
        start = (start + size + DATA_ALIGN - 1) // DATA_ALIGN * DATA_ALIGN
    out = bytearray()
    for p, at, size in parts:
        if len(out) >= n or off + len(out) >= at + size:
            continue
        if off + len(out) < at:  # the sectors' pad after the last part
            out += bytes(min(n - len(out), at - (off + len(out))))
        with open(p, "rb") as f:
            f.seek(off + len(out) - at)
            out += f.read(min(n - len(out), at + size - (off + len(out))))
    if len(out) < n:
        raise SystemExit("%s: %d bytes at 0x%x reach past the archive's end (%d part(s))" % (nico, n, off, len(parts)))
    return bytes(out)


def read_group(nico, g, tex_lang=None):
    """Disc group g; with tex_lang (1..5), language texture group g's copy for that language."""
    with open(nico, "rb") as f:
        hdr = parse_header_bytes(f.read(0x23000), 1)
    pairs = hdr["group_offsets"]
    if tex_lang is not None:
        if not 0 <= g < hdr["tex_group_count"] or not 1 <= tex_lang <= TEX_LANGUAGES:
            raise SystemExit("no language texture group %d language %d (the disc has 0..%d, languages 1..%d)" % (
                g, tex_lang, hdr["tex_group_count"] - 1, TEX_LANGUAGES))
        g = hdr["group_count_normal"] + g * TEX_LANGUAGES + tex_lang - 1
    sec, sz = pairs[g]
    return read_span(nico, sec * 2048, sz)


def closure(ents, obj):
    """Indices of the entries GameObject `obj` needs, in group order."""
    byh = collections.defaultdict(list)
    for i, e in enumerate(ents):
        byh[e["hash"]].append(i)
    start = [i for i, e in enumerate(ents) if e["type"] & 0x3FF == 17 and e["name"] == obj]
    if not start:
        raise SystemExit("no GameObject %s in the group" % obj)
    seen, todo = set(start), list(start)
    tex = {e["name"]: i for i, e in enumerate(ents) if e["type"] & 0x3FF == 1}
    while todo:
        i = todo.pop()
        e = ents[i]
        for (_z, h, _tw) in def_parts(e["xff"])["A"][1:]:
            for j in byh.get(h, ()):
                if j not in seen:
                    seen.add(j)
                    todo.append(j)
        if e["payload"]:
            for s in parse_payload(e["payload"])["subs"]:
                if s["path"].rstrip(b"\0").endswith(b".nmo"):
                    for sym in W.Xff(s["data"]).symbols[2:]:
                        j = tex.get("tex_" + sym["name"])
                        if j is not None and j not in seen:
                            seen.add(j)
                            todo.append(j)
    return sorted(seen)


def safe(name):
    return "".join(c if c.isalnum() or c in "_-." else "_" for c in name)


def extract(blob, out, keep, tnames, source):
    ents = parse_group_blob(blob)
    os.makedirs(out, exist_ok=True)
    entries, written = [], {}
    for i in keep:
        e = ents[i]
        tid = e["type"] & 0x3FF
        tdir = safe(tnames.get(tid, "type%d" % tid))
        dpath = "defs/%s/%s.xff2" % (tdir, safe(e["name"]))
        if dpath in written:
            dpath = "defs/%s/%s_%08x.xff2" % (tdir, safe(e["name"]), e["hash"])
        written[dpath] = e["xff"]
        ent = collections.OrderedDict(type=e["type"], name=e["name"], hash="0x%08x" % e["hash"], def_=dpath)
        if e["name_raw"] != e["name"].encode(ENC) + b"\0":
            ent["name_raw"] = e["name_raw"].hex()
        if e["payload"]:
            pl = parse_payload(e["payload"])
            files = []
            for s in pl["subs"]:
                path = s["path"].rstrip(b"\0").decode(ENC)
                f = collections.OrderedDict(path=path, elem=s["elem"], field=s["field"])
                if s["path"] != path.encode(ENC) + b"\0":
                    f["path_raw"] = s["path"].hex()
                fp = "files/" + path
                if fp in written and written[fp] != s["data"]:
                    raise SystemExit("two different files at %s" % path)
                written[fp] = s["data"]
                files.append(f)
            ent["payload"] = collections.OrderedDict(name=pl["name"].rstrip(b"\0").decode(ENC), files=files)
            if pl["name"] != pl["name"].rstrip(b"\0") + b"\0":
                ent["payload"]["name_raw"] = pl["name"].hex()
        entries.append(ent)
    for rel, data in written.items():
        p = os.path.join(out, *rel.split("/"))
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "wb") as f:
            f.write(data)
    man = collections.OrderedDict(format=FORMAT, source=source, entries=entries)
    with open(os.path.join(out, "group.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(man, indent=1).replace('"def_"', '"def"') + "\n")
    return len(entries), sum(len(d) for d in written.values())


def pack(gdir):
    """The group blob from GROUP_DIR: TOC, defs, then payloads with each file 2048-aligned in the group."""
    man = json.load(open(os.path.join(gdir, "group.json"), encoding="utf-8"))
    if man.get("format") != FORMAT:
        raise SystemExit("%s: group.json format %r, expected %d" % (gdir, man.get("format"), FORMAT))

    def rd(rel):
        with open(os.path.join(gdir, *rel.split("/")), "rb") as f:
            return f.read()
    ents = man["entries"]
    names = [bytes.fromhex(e["name_raw"]) if "name_raw" in e else e["name"].encode(ENC) + b"\0" for e in ents]
    xffs = [rd(e["def"]) for e in ents]
    body = bytearray()
    for nm, x in zip(names, xffs):
        body += struct.pack("<2I", len(nm), len(x)) + nm + x
    pos = 4 + 16 * len(ents) + len(body)
    pays = []
    for e in ents:
        p = bytearray()
        if "payload" in e:
            pl = e["payload"]
            pn = bytes.fromhex(pl["name_raw"]) if "name_raw" in pl else pl["name"].encode(ENC) + b"\0"
            p += struct.pack("<2I", len(pl["files"]), len(pn)) + pn
            for s in pl["files"]:
                path = bytes.fromhex(s["path_raw"]) if "path_raw" in s else s["path"].encode(ENC) + b"\0"
                data = rd("files/" + s["path"])
                here = pos + len(p) + 20 + len(path)
                padl = (-here) % DATA_ALIGN
                p += struct.pack("<5I", s["elem"], s["field"], len(path), len(data), padl) + path + bytes(padl) + data
        pays.append(bytes(p))
        pos += len(p)
    out = bytearray(struct.pack("<I", len(ents)))
    for e, nm, x, p in zip(ents, names, xffs, pays):
        out += struct.pack("<4I", e["type"], int(e["hash"], 16), 8 + len(nm) + len(x), len(p))
    out += body
    for p in pays:
        out += p
    return bytes(out)


def replace(nico, group, mod_dir, name, force, tnames, tex=False, lang=None):
    """Disc group `group` whole into MOD_DIR/groups/NAME, and "replace_groups" {"group": NAME} in its mod.json; with
    tex, language texture group `group` (language `lang`, else language 1's copy for all five) into
    "replace_tex_groups"."""
    import re
    import shutil
    if not re.fullmatch(r"[a-z0-9_]{1,64}", name):
        raise SystemExit("--name must be 1 to 64 of a-z, 0-9 and _: %r" % name)
    gdir = os.path.join(mod_dir, "groups", name)
    if os.path.exists(gdir):
        if not force:
            raise SystemExit("%s exists; --force replaces it" % gdir)
        shutil.rmtree(gdir)
    blob = read_group(nico, group, (lang or 1) if tex else None)
    ents = parse_group_blob(blob)
    what = ("language texture group %d (language %d)" % (group, lang or 1)) if tex else "group %d" % group
    n, size = extract(blob, gdir, list(range(len(ents))), tnames,
                      "retail NICO.DAT %s, all entries, as a replacement" % what)
    if pack(gdir) != blob:
        raise SystemExit("%s does not pack back to %s's bytes" % (gdir, what))
    mj = os.path.join(mod_dir, "mod.json")
    if os.path.exists(mj):
        with open(mj, encoding="utf-8-sig") as f:
            man = json.load(f, object_pairs_hook=collections.OrderedDict)
    else:
        mid = os.path.basename(os.path.normpath(mod_dir))
        if not re.fullmatch(r"[a-z0-9_]{1,64}", mid):
            raise SystemExit("no mod.json, and the folder name %r is not a mod id" % mid)
        man = collections.OrderedDict(id=mid, name=mid, version="0.1.0", author="", api=2)
    field = "replace_tex_groups" if tex else "replace_groups"
    key = str(group) + (".%d" % lang if tex and lang else "")
    rg = man.get(field) or collections.OrderedDict()
    for k, v in list(rg.items()):
        if v == name and k != key:
            raise SystemExit("mod.json already maps %s to %s" % (k, name))
        if tex and k != key and k.split(".")[0] == str(group) and ("." not in k or not lang):
            raise SystemExit("mod.json already maps %s, which overlaps %s" % (k, key))
    rg[key] = name
    man[field] = collections.OrderedDict(sorted(rg.items(), key=lambda kv: tuple(int(x) for x in kv[0].split("."))))
    with open(mj + ".tmp", "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(man, indent=2) + "\n")
    os.replace(mj + ".tmp", mj)
    return n, size, len(blob)


def diff(nico, group, gdir, tex_lang=None):
    """(changed, added, removed) game paths and defs of GROUP_DIR against disc group `group` (with tex_lang, that
    language's copy of language texture group `group`)."""
    import tempfile
    with tempfile.TemporaryDirectory() as t:
        blob = read_group(nico, group, tex_lang)
        extract(blob, t, list(range(len(parse_group_blob(blob)))), {}, "diff")
        mine = json.load(open(os.path.join(gdir, "group.json"), encoding="utf-8"))
        disc = json.load(open(os.path.join(t, "group.json"), encoding="utf-8"))

        def files(man, root):
            out = {}
            for e in man["entries"]:
                with open(os.path.join(root, *e["def"].split("/")), "rb") as f:
                    out["def %s" % e["name"]] = f.read()
                for s in e.get("payload", {}).get("files", []):
                    with open(os.path.join(root, "files", *s["path"].split("/")), "rb") as f:
                        out[s["path"]] = f.read()
            return out
        a, b = files(disc, t), files(mine, gdir)
    changed = sorted(k for k in a if k in b and a[k] != b[k])
    return changed, sorted(set(b) - set(a)), sorted(set(a) - set(b))


def replace_def_strings(x, strings):
    """A def with the c-strings its section relocations point at replaced ({old: new}): a payload path or a layout's
    model name. A new string that fits the old one's slot (to the next 8-byte boundary, zeros only) is written there;
    a longer one is appended to the section and the pointer word and its addend move to it. The def's own name (the
    tail of the section) is rename_def's."""
    from write_xff2_def import build, extract
    c = extract(x)
    s1 = bytearray(c["secs"][1])
    rel = [list(r) for r in c["rel"].get(1, [])]
    tail = len(s1)
    done = set()
    for r in rel:
        a = r[3]
        if r[1] != 1 or a >= len(s1) or b"\0" not in s1[a:]:
            continue
        old = bytes(s1[a:s1.index(b"\0", a)]).decode("latin1")
        if old not in strings or (a, old) in done or a + len(old) + 1 >= tail:
            continue
        new = strings[old].encode("latin1") + b"\0"
        slot = al8(a + len(old) + 1) - a
        if len(new) <= slot and not any(s1[a + len(old) + 1:a + slot]):
            s1[a:a + slot] = new + bytes(slot - len(new))
            done.add((a, strings[old]))
            continue
        s1[a:a + len(old) + 1] = bytes(len(old) + 1)
        at = len(s1)
        s1 += new
        for q in rel:
            if q[1] == 1 and q[3] == a:
                q[3] = at
                struct.pack_into("<I", s1, q[0], at)
        done.add((at, strings[old]))
    secs = dict(c["secs"])
    secs[1] = bytes(s1)
    rels = dict(c["rel"])
    rels[1] = [tuple(r) for r in rel]
    return build(x, dict(secs=secs, globals=c["globals"], rel=rels))


def al8(n):
    return (n + 7) & ~7


def rename_group(gdir, out, names, strings, paths, source=None):
    """Copy GROUP_DIR to OUT with entries renamed. names: {entry name or (type, name): new name} (the def's name, SH
    hash and globals: rename_def; every A row in the group naming a renamed hash follows it), strings: {old: new}
    c-strings inside the defs (payload paths, a layout's model name), paths: {old file path: new} for the payload
    files (the files are copied under their new paths). The payload name follows its entry's name; source replaces
    the manifest's "source" line. -> the new manifest."""
    import shutil
    from pack_nico_group import rename_def, def_parts
    man = json.load(open(os.path.join(gdir, "group.json"), encoding="utf-8"))
    if os.path.exists(out):
        shutil.rmtree(out)
    os.makedirs(out)
    if source is not None:
        man["source"] = source
    hmap, xffs = {}, []
    for e in man["entries"]:
        x = open(os.path.join(gdir, *e["def"].split("/")), "rb").read()
        new = names.get((e["type"], e["name"]), names.get(e["name"]))
        if new is not None:
            x, h = rename_def(x, new)
            hmap[int(e["hash"], 16)] = h
            e["hash"] = "0x%08x" % h
            e["def"] = "%s/%s.xff2" % (e["def"].rsplit("/", 1)[0], safe(new))
            e["name"] = new
            e.pop("name_raw", None)
        xffs.append(replace_def_strings(x, strings) if strings else x)
    for i, (e, x) in enumerate(zip(man["entries"], xffs)):
        p = def_parts(x)
        y = bytearray(x)
        for j, (_z, h, _tw) in enumerate(p["A"]):
            if j and h in hmap:
                struct.pack_into("<I", y, p["s1"] + 12 * j + 4, hmap[h])
        dst = os.path.join(out, *e["def"].split("/"))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, "wb") as f:
            f.write(bytes(y))
        if "payload" in e:
            e["payload"]["name"] = e["name"]
            e["payload"].pop("name_raw", None)
            for fr in e["payload"]["files"]:
                src = os.path.join(gdir, "files", *fr["path"].split("/"))
                fr["path"] = paths.get(fr["path"], fr["path"])
                fr.pop("path_raw", None)
                dstf = os.path.join(out, "files", *fr["path"].split("/"))
                os.makedirs(os.path.dirname(dstf), exist_ok=True)
                shutil.copyfile(src, dstf)
    with open(os.path.join(out, "group.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(man, indent=1) + "\n")
    return man


def named_elsewhere(gdir):
    """Every hash the A rows of a group folder's defs name that the group does not hold."""
    from pack_nico_group import def_parts
    man = json.load(open(os.path.join(gdir, "group.json"), encoding="utf-8"))
    held = {int(e["hash"], 16) for e in man["entries"]}
    return {h for e in man["entries"] for j, (_z, h, _tw) in enumerate(
        def_parts(open(os.path.join(gdir, *e["def"].split("/")), "rb").read())["A"]) if j and h not in held}


def boot_hashes(nico):
    """MakeStrHashValue of every symbol the boot data (the root segment) exports."""
    from list_nico_root_segment import read_root_segment
    from hash_symbols import make_hash
    return {make_hash(n) for m in read_root_segment(nico)["modules"] for n in m["exports"]}


def check_group(gdir, donor_names, nico, log=print, elsewhere=(), game_textures=()):
    """A renamed group checked on its own: every def rebuilds byte-exact (write_xff2_def), every A row names an entry
    of the group, a boot-data export or a hash of `elsewhere` (what the group's template names: a character's closure
    names the player's resident defs too), every NMO import is an NTO export of the group or one of `game_textures`
    (game textures an import draws by name, from another loaded group), no donor name is left in any def, file or the
    manifest, and the group packs. -> the number of failures."""
    from pack_nico_group import def_parts
    from write_xff2_def import build, extract
    man = json.load(open(os.path.join(gdir, "group.json"), encoding="utf-8"))
    boot = boot_hashes(nico)
    have = {int(e["hash"], 16) for e in man["entries"]}
    fails = 0
    rebuilt = rows = outside = 0
    exports, imports = set(), set()
    blobs = {"group.json": open(os.path.join(gdir, "group.json"), "rb").read()}
    for e in man["entries"]:
        x = open(os.path.join(gdir, *e["def"].split("/")), "rb").read()
        blobs[e["def"]] = x
        rebuilt += build(x, extract(x)) == x
        for j, (_z, h, _tw) in enumerate(def_parts(x)["A"]):
            if not j:
                continue
            rows += 1
            if h not in have:
                if h in boot or h in elsewhere:
                    outside += 1
                else:
                    log("FAIL %s: A row %d names 0x%08x, held neither by the group nor the boot data" % (e["name"], j, h))
                    fails += 1
        for fr in (e.get("payload") or {}).get("files", []):
            d = open(os.path.join(gdir, "files", *fr["path"].split("/")), "rb").read()
            blobs[fr["path"]] = d
            if fr["path"].endswith(".nto"):
                exports |= {s["name"] for s in W.Xff(d).symbols if s["name"]}
            if fr["path"].endswith(".nmo"):
                imports |= {s["name"] for s in W.Xff(d).symbols[2:] if s["name"]}
    if rebuilt != len(man["entries"]):
        log("FAIL: %d of %d defs rebuild byte-exact" % (rebuilt, len(man["entries"])))
        fails += 1
    if imports - exports - set(game_textures):
        log("FAIL: NMO imports %s have no NTO in the group" % sorted(imports - exports - set(game_textures)))
        fails += 1
    left = []
    for tok in donor_names:
        t = tok.lower().encode("latin1")
        left += ["%s in %s" % (tok, k) for k, b in blobs.items() if t in b.lower()]
    if left:
        log("FAIL: donor names left: %s" % "; ".join(left[:12]))
        fails += 1
    pack(gdir)
    log("group %s: %d entries, %d/%d defs rebuild byte-exact, %d A rows (%d to the boot data or elsewhere, the rest "
        "in the group), NMO imports %s all exported, %d donor names checked, none left" % (
            gdir, len(man["entries"]), rebuilt, len(man["entries"]), rows, outside, sorted(imports), len(donor_names))
        if not fails else "group %s: %d failures" % (gdir, fails))
    return fails


def subset_blob(blob, keep):
    """The disc's own encoding of a subset of a group's entries, for the self-test."""
    from pack_nico_group import write_group_blob
    ents = parse_group_blob(blob)
    sel = []
    for i in keep:
        e = ents[i]
        sel.append(dict(type=e["type"], hash=e["hash"], name_raw=e["name_raw"], xff=e["xff"],
                        pl=parse_payload(e["payload"]) if e["payload"] else None))
    return write_group_blob(sel)


def self_test(nico, tmp):
    if not os.path.exists(nico):
        print("SELFTEST_VERDICT: UNMEASURED (no %s -- NOT a pass)" % nico)
        return 3
    import shutil
    ok = True
    tn = type_names(nico)
    for g, obj in ((136, None), (136, "DORMIN_P"), (99, None)):
        blob = read_group(nico, g)
        ents = parse_group_blob(blob)
        keep = list(range(len(ents))) if obj is None else closure(ents, obj)
        d = os.path.join(tmp, "g%d_%s" % (g, obj or "all"))
        shutil.rmtree(d, ignore_errors=True)
        n, size = extract(blob, d, keep, tn, "self-test")
        got = pack(d)
        want = blob if obj is None else subset_blob(blob, keep)
        same = got == want
        ok = ok and same
        print("group %d %s: %d entries, %d bytes of files; pack %s the %s" % (
            g, obj or "all", n, size, "==" if same else "!=", "disc's group" if obj is None else "subset"))
        shutil.rmtree(d, ignore_errors=True)
    d = os.path.join(tmp, "g102_replace")
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    with open(os.path.join(d, "mod.json"), "w", encoding="utf-8") as f:
        f.write('{"id": "g102_replace", "name": "t", "version": "0.1.0", "author": "", "api": 2}\n')
    n, size, total = replace(nico, 102, d, "mantle", False, tn)
    man = json.load(open(os.path.join(d, "mod.json"), encoding="utf-8"))
    changed, added, removed = diff(nico, 102, os.path.join(d, "groups", "mantle"))
    same = man.get("replace_groups") == {"102": "mantle"} and not (changed or added or removed)
    ok = ok and same
    print("group 102 replace: %d entries, %d bytes; mod.json %s, diff %d/%d/%d" % (
        n, total, man.get("replace_groups"), len(changed), len(added), len(removed)))
    shutil.rmtree(d, ignore_errors=True)
    d = os.path.join(tmp, "tex_replace")
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    with open(os.path.join(d, "mod.json"), "w", encoding="utf-8") as f:
        f.write('{"id": "tex_replace", "name": "t", "version": "0.1.0", "author": "", "api": 2}\n')
    n, size, total = replace(nico, 114, d, "menu_fr", False, tn, True, 2)
    man = json.load(open(os.path.join(d, "mod.json"), encoding="utf-8"))
    changed, added, removed = diff(nico, 114, os.path.join(d, "groups", "menu_fr"), 2)
    same = man.get("replace_tex_groups") == {"114.2": "menu_fr"} and not (changed or added or removed)
    ok = ok and same
    print("language texture group 114 language 2 replace: %d entries, %d bytes; mod.json %s, diff %d/%d/%d" % (
        n, total, man.get("replace_tex_groups"), len(changed), len(added), len(removed)))
    shutil.rmtree(d, ignore_errors=True)
    print("SELFTEST_VERDICT: %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 2


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["extract", "pack", "replace", "diff"])
    ap.add_argument("paths", nargs="*")
    ap.add_argument("--group", type=int)
    ap.add_argument("--tex", type=int, help="a language texture group instead of --group")
    ap.add_argument("--lang", type=int, choices=range(1, 6), help="with --tex: one disc language, 1 to 5")
    ap.add_argument("--object")
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--name")
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--nico", default=W.DEFAULT_NICO)
    ap.add_argument("--self-test", action="store_true")
    ap.add_argument("--tmp", default=os.environ.get("TEMP", "."))
    a = ap.parse_args()
    if a.self_test:
        return self_test(a.nico, a.tmp)
    if a.cmd == "extract":
        if a.group is None or not (a.object or a.all) or len(a.paths) != 1:
            ap.error("extract needs --group, --object or --all, and OUT_DIR")
        blob = read_group(a.nico, a.group)
        ents = parse_group_blob(blob)
        keep = list(range(len(ents))) if a.all else closure(ents, a.object)
        src = "retail NICO.DAT group %d, %s" % (a.group, "all entries" if a.all else "gameobject %s and what it needs"
                                                % a.object)
        n, size = extract(blob, a.paths[0], keep, type_names(a.nico), src)
        print("%s: %d entries, %d bytes of files" % (a.paths[0], n, size))
        return 0
    if a.lang is not None and a.tex is None:
        ap.error("--lang goes with --tex")
    if a.cmd == "replace":
        if (a.group is None) == (a.tex is None) or len(a.paths) != 1:
            ap.error("replace needs --group or --tex, and MOD_DIR")
        if not os.path.exists(a.nico):
            print("UNMEASURED: no %s" % a.nico)
            return 3
        tex = a.tex is not None
        g = a.tex if tex else a.group
        name = a.name or ("tex%d" % g if tex else "group%d" % g)
        n, size, total = replace(a.nico, g, a.paths[0], name, a.force, type_names(a.nico), tex, a.lang)
        key = str(g) + (".%d" % a.lang if a.lang else "")
        print("%s: %s %d, %d entries, %d bytes of files (%d packed); mod.json %s %s -> %s" % (
            os.path.join(a.paths[0], "groups", name), "language texture group" if tex else "group", g, n, size, total,
            "replace_tex_groups" if tex else "replace_groups", key, name))
        return 0
    if a.cmd == "diff":
        if (a.group is None) == (a.tex is None) or len(a.paths) != 1:
            ap.error("diff needs --group or --tex, and GROUP_DIR")
        tex = a.tex is not None
        g = a.tex if tex else a.group
        changed, added, removed = diff(a.nico, g, a.paths[0], (a.lang or 1) if tex else None)
        for tag, lst in (("changed", changed), ("added", added), ("removed", removed)):
            for k in lst:
                print("%s %s" % (tag, k))
        print("%d changed, %d added, %d removed against %s %d" % (
            len(changed), len(added), len(removed), "language texture group" if tex else "group", g))
        return 0
    if a.cmd == "pack":
        gdir, out = a.paths
        b = pack(gdir)
        with open(out, "wb") as f:
            f.write(b)
        print("%s: %d bytes" % (out, len(b)))
        return 0
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())

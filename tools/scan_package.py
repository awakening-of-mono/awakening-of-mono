#!/usr/bin/env python3
"""Reads a finished package back and refuses anything that must not reach a player.

  python -I tools/scan_package.py <package.zip | package.apk | package.tar.gz> [private folder ...]

Every entry's name must be one the kind of package is made of (ALLOWED), so no save, setting, log, disc file or
character cache gets in; a data file must be what its extension says; and no entry may name a folder of the
build machine (a home folder, this user's folder, a private folder given, such as the checkout), in ASCII or UTF-16.
A Windows release ships its PDBs (tools/pdb_paths.py takes the folders out of them): then each exe must have the PDB of its
own link, named as the exe names it.
The encrypted game-over images must all be there, as their index.json lists them, and so must the map art, the Japanese
title logo and the seven encrypted text packs, whose bytes must be random-looking. A plaintext text pack is not a file of the package.
Exit 0 clean, 1 refused with each finding. Used by package_windows.sh, package_linux.sh and android/apk/build.sh.
"""
import json
import os
import re
import struct
import sys
import tarfile
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pdb_paths  # noqa: E402
from check_oss_snapshot import looks_random  # noqa: E402

LANGUAGES = ("en", "fr", "de", "es", "it", "ja", "mul")  # the encrypted text packs
MAP_ART = ("map_all", "map_bg", "smoke_rend_set")
ASSETS = (rf"assets/(text/(OFL-[\w-]+\.txt|[\w-]+\.ttf|index\.json|({'|'.join(LANGUAGES)})\.bin)|achievements/\w+\.png"
          r"|licenses/(LICENSE-[\w-]+|THIRD_PARTY_NOTICES)\.txt|gameover/(index\.json|game_over_bg_\w+\.bin)"
          rf"|map/({'|'.join(MAP_ART)})\.dds|title/title_logo_ja\.png)")
EXES = r"awakening_of_mono"
ALLOWED = {
    ".zip": rf"[^/]+/({EXES}\.(exe|pdb)|README\.txt|{ASSETS})",
    ".tar.gz": rf"[^/]+/(AppRun|README\.txt|\.DirIcon|awakening-of-mono\.(png|desktop)|usr/bin/({EXES}|{ASSETS})"
               r"|usr/lib/[\w.+-]+\.so[.\d]*|usr/share/(applications/awakening-of-mono\.desktop"
               r"|icons/hicolor/256x256/apps/awakening-of-mono\.png))",
    ".apk": r"AndroidManifest\.xml|resources\.arsc|classes\d*\.dex|res/mipmap-[\w-]+/\w+\.(png|xml)"
            r"|META-INF/(MANIFEST\.MF|\w+\.(SF|RSA|EC))|lib/arm64-v8a/(libmain|libVkLayer_khronos_validation)\.so"
            rf"|assets/{ASSETS}",
}
MAGIC = {"exe": b"MZ", "png": b"\x89PNG", "ttf": b"\0\1\0\0", "so": b"\x7fELF", "dex": b"dex\n",
         "pdb": pdb_paths.MAGIC, "dds": b"DDS "}


def entries(path):
    if path.endswith(".tar.gz"):
        with tarfile.open(path) as t:
            for m in t:
                if not m.isdir():
                    # A link's target is read as its content.
                    yield m.name, t.extractfile(m).read() if m.isfile() else m.linkname.encode()
    else:
        with zipfile.ZipFile(path) as z:
            for i in z.infolist():
                if not i.is_dir():
                    yield i.filename, z.read(i)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    path = sys.argv[1]
    kind = next((k for k in ALLOWED if path.removesuffix(".part").endswith(k)), None)
    if not kind:
        sys.exit(f"scan_package: {path}: not a .zip, .apk or .tar.gz")
    allowed = re.compile(ALLOWED[kind])
    user = os.path.basename(os.path.expanduser("~"))
    private = [re.escape(p.rstrip("/\\").encode()).replace(b"/", rb"[\\/]+") for p in sys.argv[2:]]
    private += [rb"[a-z]:[\\/]+users[\\/]", rb"/home/(?!horagai/)\w", rb"/mnt/[a-z]/", rb"[\\/]" + re.escape(user.encode()) + rb"[\\/]"]
    # /home/horagai/ is a string of the PS2 game itself.
    folder = re.compile(rb"(?:" + rb"|".join(private) + rb")[^\0\r\n]*", re.I)
    bad, listing, images, texts, sizes, exes, pdbs = [], [], None, {}, {}, {}, {}
    for name, data in entries(path):
        ext = name.rsplit(".", 1)[-1]
        listing.append(f"{len(data):>10}  {name}")
        sizes[name.rsplit("/", 1)[-1]] = len(data)
        if name.endswith("assets/gameover/index.json"):
            images = [i["name"] + ".bin" for i in json.loads(data)["images"]]
        if name.endswith("assets/text/index.json"):
            texts = {i["name"]: i["bytes"] + 16 for i in json.loads(data)["images"]}   # the tag is 16 bytes
        if not allowed.fullmatch(name):
            bad.append(f"{name}: not a file of the package")
        elif name.endswith(".DirIcon"):
            pass
        elif not data.startswith(MAGIC.get(ext, b"")) or (ext == "txt" and b"\0" in data):
            bad.append(f"{name}: not what its name says")
        elif "assets/text/" in name and ext == "bin" and not looks_random(data):
            bad.append(f"{name}: a text pack that is not encrypted")
        if ext == "exe":
            exes[name[:-4]] = data
        elif ext == "pdb":
            try:
                pdbs[name[:-4]] = pdb_paths.identity(data)
                streams = pdb_paths.streams(data)
                if any(streams[4][a:b].strip(b"x") for a, b in pdb_paths.command_lines(streams[4])):
                    bad.append(f"{name}: holds the compiler's command lines")
                data = b"\0".join([data, *streams])
            except (ValueError, IndexError, struct.error):
                bad.append(f"{name}: not a readable PDB")
            # In a decorated wide string, ?$AA is the empty half of a character.
            hits = re.findall(pdb_paths.DECORATED, data.replace(b"?$AA", b""), re.I)
            bad += [f"{name}: {h.decode('latin1')}" for h in sorted(set(hits))[:5]]
        hits = folder.findall(data) + folder.findall(data.replace(b"\0", b""))
        bad += [f"{name}: {h[:160].decode('latin1')}" for h in sorted(set(hits))[:5]]
    for name in exes.keys() | pdbs.keys() if pdbs else ():
        guid, age = pdbs.get(name, (b"", 0))
        record = b"RSDS" + guid + struct.pack("<I", age) + name.rsplit("/", 1)[-1].encode() + b".pdb\0"
        if name not in pdbs or record not in exes.get(name, b""):
            bad.append(f"{name}: the exe and the PDB are not a pair")
    if not images:
        bad.append("assets/gameover/index.json: missing, or it lists no image")
    bad += [f"assets/gameover/{i}: listed in index.json, but missing or empty" for i in images or [] if not sizes.get(i)]
    bad += [f"assets/map/{m}.dds: missing or empty" for m in MAP_ART if not sizes.get(m + ".dds")]
    if not sizes.get("title_logo_ja.png"):
        bad.append("assets/title/title_logo_ja.png: missing or empty")
    if texts is None or set(texts) != set(LANGUAGES):
        bad.append(f"assets/text/index.json: missing, or it does not list exactly {', '.join(LANGUAGES)}")
    bad += [f"assets/text/{t}.bin: missing, empty or cut short" for t, n in (texts or {}).items()
            if sizes.get(t + ".bin") != n]
    if bad:
        sys.exit("scan_package: the package is refused:\n  " + "\n  ".join(bad))
    print("\n".join(listing) + f"\nscan_package: {len(listing)} files, nothing private")


if __name__ == "__main__":
    main()

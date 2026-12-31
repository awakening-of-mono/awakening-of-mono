#!/usr/bin/env python3
"""The profile (.pgd) of the Windows build, between the PC with the disc that makes it and a build without the disc.

  python -I tools/pgo_profile.py pack IN.pgd OUT.pgd.xz [private folder ...]
      A .pgd is a PDB-shaped file that names every object and the linker's command line by full path. pack masks the
      private folders and every C:\\Users\\<name> in it (tools/pdb_paths.py; the length stays), refuses a result that
      still names one or this user, and compresses it. Prints the SHA-256 for tools/data/pgo_profile.txt.
  python -I tools/pgo_profile.py pin KEY [PIN FILE]
      The value of `KEY = value` in the pin file, empty when there is none.
  python -I tools/pgo_profile.py unpack IN.pgd.xz OUT.pgd SHA256
  python -I tools/pgo_profile.py check LINK_LOG [least %, default 85]
      The linker takes an old or foreign profile in silence, and gives a program without any tuning only a warning
      (C4961). check reads what it says about the profile it used, and refuses no word of it or less than the given share of
      the trained program's work ("instructions"): a few changed hot functions hardly move the number of functions.
Exit 0, or 1 with the reason.
"""
import getpass
import hashlib
import lzma
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pdb_paths  # noqa: E402

PIN = os.path.join(os.path.dirname(os.path.abspath(__file__)), "data", "pgo_profile.txt")
USED = re.compile(r"(\d+) of (\d+) (functions|instructions) \(\s*[\d.]+%\) were optimized using profile data")


def read(path):
    with open(path, "rb") as f:
        return f.read()


def write(path, data):
    with open(path, "wb") as f:
        f.write(data)


def wide(text):
    return text.encode("utf-16-le")


def mask(data, folders):
    """pdb_paths.mask, then the same in the UTF-16 texts, which only a .pgd has: its folder and the command line."""
    data = pdb_paths.mask(data, folders)
    names = [r"[\\/]+".join(re.escape(p) for p in re.split(r"[\\/]+", f.rstrip("/\\"))) for f in folders]
    folder = re.compile("|".join(names + [r"[a-z]:[\\/]+users[\\/]+[^\\/\0\r\n\"]+"]), re.I)
    size, all_streams, _ = pdb_paths.layout(data)
    out = bytearray(data)
    for (blocks, _), stream in zip(all_streams, pdb_paths.streams(data)):
        stream = bytearray(stream)
        for m in re.finditer(rb"(?:[ -~]\0){4,}", bytes(stream)):
            text = m[0].decode("utf-16-le")
            stream[m.start():m.end()] = wide(folder.sub(lambda f: f[0][:2] + re.sub(r"[^\\/]", "x", f[0][2:]), text))
        for i, b in enumerate(blocks):
            part = stream[i * size:(i + 1) * size]
            out[b * size:b * size + len(part)] = part
    return bytes(out)


def leaks(data, folders):
    """What is still private: a home folder, a private folder or the name of this user."""
    found = []
    pieces = [data] + pdb_paths.streams(data)
    # The user's name counts as a folder's name only: a short one can be part of any word.
    names = [(getpass.getuser(), r"[\\/]", r"[\\/]")] + [(f.rstrip("/\\"), "", "") for f in folders]
    for name, before, after in names:
        text = before + r"[\\/]+".join(re.escape(p) for p in re.split(r"[\\/]+", name)) + after
        look = re.compile(text.encode(), re.I)
        if any(look.search(p) or look.search(p.replace(b"\0", b"")) for p in pieces):
            found.append(name)
    home = rb"[a-z]:[\\/]+users[\\/]+(?!x+[\\/])[^\\/\0]"
    if any(re.search(home, p, re.I) or re.search(home, p.replace(b"\0", b""), re.I) for p in pieces):
        found.append("a folder under Users")
    return sorted(set(found))


def pack(source, target, *folders):
    data = mask(read(source), folders)
    found = leaks(data, folders)
    if found:
        sys.exit("pgo_profile: the profile still names " + ", ".join(found))
    packed = lzma.compress(data, preset=9)
    write(target, packed)
    print(f"{target}: {len(data)} bytes, {len(packed)} packed\nsha256 = {hashlib.sha256(packed).hexdigest()}")


def pin(key, path=PIN):
    with open(path, encoding="utf-8") as f:
        found = re.search(rf"^{re.escape(key)}[ \t]*=[ \t]*(\S*)[ \t]*$", f.read(), re.M)
    sys.stdout.write((found[1] if found else "") + "\n")


def unpack(source, target, sha256):
    packed = read(source)
    if hashlib.sha256(packed).hexdigest() != sha256.lower():
        sys.exit(f"pgo_profile: {source} is not the file with the SHA-256 {sha256}")
    write(target, lzma.decompress(packed))


def check(log, least="85"):
    text = read(log).decode("utf-8", "replace")
    if "C4961" in text:
        sys.exit("pgo_profile: the linker found no counts in the profile (C4961): the program is not tuned")
    share = {}
    for part, whole, kind in USED.findall(text):  # the last link of the log counts
        share[kind] = 100 * int(part) / max(int(whole), 1)
        print(f"{part} of {whole} {kind} ({share[kind]:.1f}%) used the profile")
    if len(share) != 2:
        sys.exit("pgo_profile: the linker does not say that it used a profile")
    if share["instructions"] < float(least):
        sys.exit(f"pgo_profile: only {share['instructions']:.1f}% of the work, not {least}%: make a new profile")


if __name__ == "__main__":
    command = {"pack": pack, "pin": pin, "unpack": unpack, "check": check}.get(sys.argv[1] if len(sys.argv) > 1 else "")
    if not command:
        sys.exit(__doc__)
    sys.stdout.reconfigure(newline="\n")  # read by shell scripts
    try:
        command(*sys.argv[2:])
    except (OSError, ValueError, TypeError, lzma.LZMAError) as e:
        sys.exit(f"pgo_profile: {e}")

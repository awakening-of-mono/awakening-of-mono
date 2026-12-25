#!/usr/bin/env python3
"""Package the Blender add-on (tools/blender/aom_colossus) as a Blender extension zip.

    python tools/package_blender_addon.py [--out DIR] [--blender BLENDER_EXE]

Writes DIR/aom_colossus-<version>.zip (default DIR: dist/ in the checkout, untracked): the add-on's files at the
zip's root, as Blender's "Install from Disk" takes them, without __pycache__, and in its tools/ folder the repository's
Python tools the add-on runs (TOOLS and every tools/ module they import, found by reading their imports), so a modder
needs no checkout. With --blender, Blender's own `--command extension validate` checks the zip too. The zip holds
code only, never anything of the game's: only .py, .toml, .md and .txt files go in, and a bundled tool with a literal
longer than LITERAL_MAX (a table of data rather than code) stops the packaging.
Exit: 0 ok / 2 failed.
"""
import argparse
import os
import re
import subprocess
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "blender", "aom_colossus")
SKIP_DIRS = {"__pycache__", "tests"}
KEEP_EXT = {".py", ".toml", ".md", ".txt"}
# The tools the add-on starts (core/runner.py, core/gamedata.py, core/ledges.py); their tools/ imports come along.
TOOLS = ("import_gltf", "encode_mod_assets", "read_game_assets", "export_game_textures", "extract_mod_assets",
         "pack_nico_group", "hash_pcsx2_texture")
LITERAL_MAX = 16384


def version():
    m = re.search(r'^version\s*=\s*"([^"]+)"', open(os.path.join(SRC, "blender_manifest.toml"), encoding="utf-8").read(),
                  re.M)
    if not m:
        raise SystemExit("blender_manifest.toml has no version")
    return m.group(1)


def files():
    out = []
    for d, dirs, fs in os.walk(SRC):
        dirs[:] = sorted(x for x in dirs if x not in SKIP_DIRS)
        for f in sorted(fs):
            if os.path.splitext(f)[1] in KEEP_EXT:
                p = os.path.join(d, f)
                out.append((p, os.path.relpath(p, SRC).replace(os.sep, "/")))
    return out


def tool_closure():
    """TOOLS and every tools/ module they import (at any depth, lazy imports and import_module("x") included)."""
    import ast
    seen, todo = set(), list(TOOLS)
    while todo:
        m = todo.pop()
        p = os.path.join(HERE, m + ".py")
        if m in seen or not os.path.exists(p):
            continue
        seen.add(m)
        for n in ast.walk(ast.parse(open(p, encoding="utf-8").read(), p)):
            names = []
            if isinstance(n, ast.Import):
                names = [a.name.split(".")[0] for a in n.names]
            elif isinstance(n, ast.ImportFrom) and n.module and n.level == 0:
                names = [n.module.split(".")[0]]
            elif isinstance(n, ast.Call) and getattr(n.func, "attr", "") == "import_module" and n.args and \
                    isinstance(n.args[0], ast.Constant) and isinstance(n.args[0].value, str):
                names = [n.args[0].value]
            todo.extend(x for x in names if x not in seen)
    return sorted(seen)


def check_code_only(path):
    """Refuses a tool holding a literal longer than LITERAL_MAX (data, not code)."""
    import ast
    for n in ast.walk(ast.parse(open(path, encoding="utf-8").read(), path)):
        if isinstance(n, ast.Constant) and isinstance(n.value, (str, bytes)) and len(n.value) > LITERAL_MAX:
            raise SystemExit("%s: a %d-character literal (line %d): not bundled" % (path, len(n.value), n.lineno))


def bundled_tools():
    out = []
    for m in tool_closure():
        p = os.path.join(HERE, m + ".py")
        check_code_only(p)
        out.append((p, "tools/%s.py" % m))
    return out


def build(out_dir):
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, "aom_colossus-%s.zip" % version())
    with zipfile.ZipFile(path + ".tmp", "w", zipfile.ZIP_DEFLATED) as z:
        for src, arc in files() + bundled_tools():
            info = zipfile.ZipInfo(arc, date_time=(2026, 1, 1, 0, 0, 0))  # fixed: the same files, the same zip
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, open(src, "rb").read())
    os.replace(path + ".tmp", path)
    return path


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(os.path.dirname(HERE), "dist"))
    ap.add_argument("--blender", help="validate the zip with this Blender (5.3 or later)")
    a = ap.parse_args()
    path = build(a.out)
    print("%s: %d files (%d bundled tools), %d bytes" % (path, len(files()) + len(bundled_tools()),
                                                         len(bundled_tools()), os.path.getsize(path)))
    if a.blender:
        p = subprocess.run([a.blender, "--factory-startup", "--command", "extension", "validate", path],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        text = p.stdout.decode("utf-8", "replace").strip()
        print(text.splitlines()[-1] if text else "(no output)")
        if p.returncode != 0:
            print(text)
            return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())

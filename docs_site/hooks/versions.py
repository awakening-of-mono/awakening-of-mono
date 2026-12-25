"""MkDocs hook: the game and mod API versions in the header (overrides/partials/header.html).

The game version is what the game itself reports to mods (modsGameVersion): the latest v* tag, without the v, as
CMakeLists.txt finds it. The API version is kModApiVersion in src/kernel/platform/mod_lua_backend.h.
"""
import os
import re
import subprocess

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), '..', '..'))


def on_config(config):
    try:
        tag = subprocess.check_output(['git', 'describe', '--tags', '--abbrev=0', '--match', 'v[0-9]*'], cwd=ROOT,
                                      text=True, stderr=subprocess.DEVNULL).strip()
    except (OSError, subprocess.CalledProcessError):
        tag = 'v0.0.0'
    with open(os.path.join(ROOT, 'src', 'kernel', 'platform', 'mod_lua_backend.h'), encoding='utf-8') as f:
        m = re.search(r'kModApiVersion\s*=\s*(\d+)', f.read())
    if not m:
        raise SystemExit('versions.py: kModApiVersion not found in mod_lua_backend.h')
    config['extra']['aom_game_version'] = tag[1:] if tag.startswith('v') else tag
    config['extra']['aom_api_version'] = m.group(1)
    return config

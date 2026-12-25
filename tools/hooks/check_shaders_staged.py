#!/usr/bin/env python3
"""git pre-commit / pre-merge-commit hook: refuse a commit that leaves a compiled shader stale or header-less.

When the commit touches src/shaders/ (a .sc, a varying def, smaa_bgfx.sh, compiled/*.h) or third_party/smaa/,
this runs tools/check_shader_provenance.py --staged: every compiled header's recorded inputs hash against the
sources as the commit will hold them, read from the index git hands the hook. Hashing only; no shaderc.

Run by tools/hooks/check_staged.py, which tools/hooks/pre-commit and pre-merge-commit call.
Exit 0 allow / 1 refuse. No bgfx source on disk (check exit 2) or a checker crash allows with a note.
"""
import os
import subprocess
import sys

CHECK = 'tools/check_shader_provenance.py'


def git(*args):
    return subprocess.run(('git',) + args, capture_output=True, check=True).stdout


def is_input(p):
    return p.startswith(('src/shaders/', 'third_party/smaa/')) or p in (
        CHECK, 'tools/patches/bgfx_shaderc_conservative_depth.patch', 'cmake/bgfx_pin.cmake')


def main():
    top = git('rev-parse', '--show-toplevel').decode().strip()
    os.chdir(top)
    if not os.path.isfile(CHECK):
        return 0
    head = subprocess.run(['git', 'rev-parse', '-q', '--verify', 'HEAD'], capture_output=True).returncode == 0
    if head:
        changed = git('diff', '--cached', '--name-only', '-z', 'HEAD').decode().split('\0')
        if not any(is_input(p) for p in changed if p):
            return 0
    r = subprocess.run([sys.executable, CHECK, '--staged'], capture_output=True, text=True)
    if r.returncode == 0:
        return 0
    out = (r.stdout + r.stderr).strip()
    if r.returncode == 2 or 'Traceback' in r.stderr:
        sys.stderr.write('pre-commit: compiled shaders not checked:\n%s\n' % out)
        return 0
    sys.stderr.write(
        'Refused: this commit leaves a compiled shader that does not match its source:\n%s\n'
        'Fix, from %s: rebuild each named shader (it rewrites all three headers), e.g.\n'
        '  bash tools/build_shader.sh <name>.sc [varying_*.def.sc]\n'
        '  git add src/shaders/compiled/<name>.*.h\n'
        'then run the same git command again; with `git commit -F <msgfile> -- <paths>`, add the\n'
        'headers to the paths. Never edit a compiled header by hand.\n' % (out, top))
    return 1


if __name__ == '__main__':
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as e:
        sys.stderr.write('pre-commit: shader provenance check skipped (%s)\n' % e)
        sys.exit(0)

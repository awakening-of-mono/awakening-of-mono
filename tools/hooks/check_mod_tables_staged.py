#!/usr/bin/env python3
"""git pre-commit / pre-merge-commit hook: refuse a commit that leaves mod_data_tables_backend.h stale.

src/kernel/platform/mod_data_tables_backend.h names struct fields by their C++ names, so a field rename that
does not regenerate it breaks the build. When the commit touches an input of tools/gen_mod_data_tables.py,
this runs its --check --staged: inputs and header as the commit will hold them, read from the index git hands
the hook (for `git commit -- <paths>`, the temporary one).

Run by tools/hooks/check_staged.py, which tools/hooks/pre-commit and pre-merge-commit call.
Exit 0 allow / 1 refuse. An unreadable input (generator exit 2) or a generator crash allows with a note.
"""
import os
import subprocess
import sys

HEADER = 'src/kernel/platform/mod_data_tables_backend.h'
INPUT_FILES = ('docs/reference/data_cell_names.tsv', 'docs/reference/data_cell_scalar_types.tsv',
               'tools/mod_struct_views.txt', 'tools/gen_mod_data_tables.py', 'tools/xff_module.py',
               'docs/reference/data_cell_symbol_sizes.tsv')


def git(*args):
    return subprocess.run(('git',) + args, capture_output=True, check=True).stdout


def is_input(p):
    return p in INPUT_FILES or (p.startswith('src/') and p.endswith(('.h', '.cpp', '.inc')))


def main():
    top = git('rev-parse', '--show-toplevel').decode().strip()
    os.chdir(top)
    if not os.path.isfile('tools/gen_mod_data_tables.py'):
        return 0
    head = subprocess.run(['git', 'rev-parse', '-q', '--verify', 'HEAD'], capture_output=True).returncode == 0
    if head:
        changed = git('diff', '--cached', '--name-only', '-z', 'HEAD').decode().split('\0')
        if not any(is_input(p) for p in changed if p):
            return 0
    r = subprocess.run([sys.executable, 'tools/gen_mod_data_tables.py', '--check', '--staged'],
                       capture_output=True, text=True)
    if r.returncode == 0:
        return 0
    out = (r.stdout + r.stderr).strip()
    if r.returncode == 2 or 'Traceback' in r.stderr:
        sys.stderr.write('pre-commit: %s not checked:\n%s\n' % (HEADER, out))
        return 0
    if 'STALE' in out:
        sys.stderr.write(
            'Refused: this commit leaves %s stale. It names struct fields by their C++ names, so the\n'
            'build breaks until it is regenerated. Fix, from %s:\n'
            '  python tools/gen_mod_data_tables.py\n'
            '  git add %s\n'
            'then run the same git command again; with `git commit -F <msgfile> -- <paths>`, add\n'
            '%s to the paths.\n' % (HEADER, top, HEADER, HEADER))
    else:
        sys.stderr.write('Refused: tools/gen_mod_data_tables.py cannot build %s from this commit:\n%s\n'
                         'Fix the struct or tools/mod_struct_views.txt it names, then run\n'
                         '  python tools/gen_mod_data_tables.py\n'
                         '  git add %s\n' % (HEADER, out, HEADER))
    return 1


if __name__ == '__main__':
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as e:
        sys.stderr.write('pre-commit: mod table check skipped (%s)\n' % e)
        sys.exit(0)

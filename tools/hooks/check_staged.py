#!/usr/bin/env python3
"""git pre-commit / pre-merge-commit entry point: every staged-content check, each one's verdict kept.

  check_mod_tables_staged.py   mod_data_tables_backend.h regenerated after a struct field rename
  check_mod_hooks_staged.py    AOM_MOD_HOOK / UPGRADED mods lines match the code and the generated table
  check_mod_annotations_staged.py  mods_sdk/annotations/ (LuaLS definitions) regenerated after a binding change
  check_mod_docs_staged.py     docs_site/docs/reference/ (mod documentation pages) regenerated after the same
  check_shaders_staged.py      src/shaders/compiled/*.h rebuilt (tools/build_shader.sh) after a shader input change

Installed by tools/hooks/pre-commit and tools/hooks/pre-merge-commit (copy both into .git/hooks/).
Exit 0 allow / 1 refuse when any check refuses.
"""
import os
import subprocess
import sys

CHECKS = ('check_mod_tables_staged.py', 'check_mod_hooks_staged.py', 'check_mod_annotations_staged.py',
          'check_mod_docs_staged.py', 'check_shaders_staged.py')


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    rc = 0
    for c in CHECKS:
        p = os.path.join(here, c)
        if os.path.isfile(p) and subprocess.run([sys.executable, p]).returncode != 0:
            rc = 1
    return rc


if __name__ == '__main__':
    sys.exit(main())

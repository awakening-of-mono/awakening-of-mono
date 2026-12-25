#!/usr/bin/env python
"""Verify every quoted #include in a file (or tree) actually resolves.

Wrong include depth is the cheapest and most repeated defect in agent-written
ports here -- four separate instances in one day, each costing a full build
cycle to discover, because the agent cannot compile and so cannot see it.

Two shapes, both from the same root cause -- agents reason about paths from the
REPOSITORY ROOT (how they navigate with grep/ls), while a quoted #include
resolves relative to the INCLUDING FILE:

  * repo-rooted:  #include "src/kernel/math/vu0_intrinsics.h"
  * off-by-one:   #include "../kernel/..." from src/gamecore/boss/  (needs ../../)
                  #include "../nico/..."   from src/gamecore/       (needs no ../)

Usage:
    python tools/check_include_paths.py <file-or-dir> [...]      # report
    python tools/check_include_paths.py --fix <file-or-dir> [...] # repair unambiguous cases

--fix only rewrites when exactly ONE candidate resolves, so it cannot pick the
wrong file when two directories share a basename. Anything ambiguous is reported
and left alone.
"""
import io, os, re, sys

sys.stdout.reconfigure(encoding='utf-8', errors='replace')

INC = re.compile(r'^(\s*#\s*include\s+")([^"]+)(".*)$')


def candidates(inc):
    """Plausible repairs, most conservative first."""
    yield inc
    yield re.sub(r'^src/', '../../', inc)          # repo-rooted from src/a/b/
    yield re.sub(r'^src/', '../', inc)             # repo-rooted from src/a/
    yield re.sub(r'^src/[^/]+/', '', inc)          # repo-rooted, same subtree
    if inc.startswith('../'):
        yield inc[3:]                              # one ../ too many
    yield '../' + inc                              # one ../ too few


def check(path, fix=False):
    base = os.path.dirname(path)
    raw = io.open(path, 'rb').read()
    nl = '\r\n' if b'\r\n' in raw else '\n'
    lines = raw.decode('utf-8', 'replace').split(nl)
    bad, fixed = [], 0
    for i, line in enumerate(lines):
        m = INC.match(line)
        if not m:
            continue
        inc = m.group(2)
        if os.path.exists(os.path.normpath(os.path.join(base, inc))):
            continue
        hits = []
        for cand in candidates(inc):
            if cand != inc and os.path.exists(os.path.normpath(os.path.join(base, cand))):
                if cand not in hits:
                    hits.append(cand)
        if fix and len(hits) == 1:
            lines[i] = m.group(1) + hits[0] + m.group(3)
            print("  FIXED %s: %s -> %s" % (path, inc, hits[0]))
            fixed += 1
        else:
            bad.append((i + 1, inc, hits))
    if fixed:
        io.open(path, 'wb').write(nl.join(lines).encode('utf-8'))
    for ln, inc, hits in bad:
        note = ("candidates: " + ", ".join(hits)) if hits else "no candidate found"
        print("  BAD   %s:%d  %s  (%s)" % (path, ln, inc, note))
    return len(bad), fixed


def main():
    args = sys.argv[1:]
    fix = '--fix' in args
    args = [a for a in args if a != '--fix']
    if not args:
        print(__doc__)
        return 2
    files = []
    for a in args:
        if os.path.isdir(a):
            for root, _, names in os.walk(a):
                files += [os.path.join(root, n) for n in names
                          if n.endswith(('.h', '.hpp', '.cpp', '.cc'))]
        else:
            files.append(a)
    total_bad = total_fixed = 0
    for f in files:
        b, fx = check(f, fix)
        total_bad += b
        total_fixed += fx
    print("checked %d file(s): %d unresolved include(s), %d fixed"
          % (len(files), total_bad, total_fixed))
    return 1 if total_bad else 0


if __name__ == '__main__':
    sys.exit(main())

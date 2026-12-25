#!/usr/bin/env python3
"""Every struct view, field and cell name the repo's own Lua mods use must exist in the generated views.

    python tools/check_mod_lua_names.py [--staged] [--no-git-renames] [--selftest]

A restruct rename changes the generated views (src/kernel/platform/mod_data_tables_backend.h, and from it
mods_sdk/annotations/views.lua + cells.lua) but not the Lua that uses the old name, and Lua only finds out when the
line runs: tests/mods/data_test read `header.word08` for a day after it became `typeAndState`. This reads the
annotations as the oracle and the Lua under tests/mods/, mods_examples/ and mods_sdk/template/ as the subject.

Checked: `cell.X` and `mem.cell_info("X")` (a cell), `struct.X(` and `struct.fields("X")` (a view), `.f` chains on a
typed root (`cell.X`, `struct.X(...)`, a variable assigned one of those once and never anything else in its file),
`[i]` on an aom.Array<View>, and the field string of `struct.address(v, "f")` / `struct.deref(v, "f")` on a typed v.
A name missing from the views is reported with the rename the history records, from the TSVs with struct, old_name and
new_name columns in the folder AOM_RENAME_RECORDS names (if it is set) and, unless --no-git-renames, from the `AOM_MOD_FIELD` and cell
rows replaced in git log -p of the generated tables.
Not checked: a line calling `fails(` (data_test's expected-error helper) or ending `-- names: expected missing`;
a `struct.fields("X")` or `mem.cell_info("X")` compared `== nil` (a test that X is absent);
anything reached through an untyped value (a deref result, a function's return, a parameter).

--staged reads the Lua and the annotations from the git index (the pre-commit hook).
Called by tools/gen_mod_docs.py --check. Exit 0 clean, 1 a missing name, 2 UNMEASURED (no annotations or no Lua).
"""
import argparse
import csv
import glob
import os
import re
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VIEWS = 'mods_sdk/annotations/views.lua'
CELLS = 'mods_sdk/annotations/cells.lua'
TABLES = 'src/kernel/platform/mod_data_tables_backend.h'
LUA_ROOTS = ('tests/mods/', 'mods_examples/', 'mods_sdk/template/')
STRUCT_LIB = {'address', 'size', 'name', 'deref', 'fields'}
IGNORE_MARK = re.compile(r'--\s*names:\s*expected missing\s*$')
ID = r'[A-Za-z_]\w*'


class Reader:
    def __init__(self, staged):
        self.staged = staged

    def read(self, rel):
        if self.staged:
            r = subprocess.run(['git', 'show', ':' + rel], cwd=REPO, capture_output=True)
            return r.stdout.decode('utf-8', 'replace') if r.returncode == 0 else None
        p = os.path.join(REPO, rel)
        return open(p, encoding='utf-8', errors='replace').read() if os.path.isfile(p) else None

    def lua_files(self):
        if self.staged:
            out = subprocess.run(['git', 'ls-files', '-z', '--'] + list(LUA_ROOTS), cwd=REPO, capture_output=True,
                                 check=True).stdout.decode('utf-8')
            return sorted(p for p in out.split('\0') if p.endswith('.lua'))
        found = []
        for root in LUA_ROOTS:
            found += glob.glob(os.path.join(REPO, root, '**', '*.lua'), recursive=True)
        return sorted(os.path.relpath(p, REPO).replace('\\', '/') for p in found)


def parse_annotations(views_text, cells_text):
    """{view: {field: type}}, {cell: type}. A type is a view name, 'Array<T>' or a scalar word; an untyped cell
    (in aom.CellName, not in aom.Cells) is 'unknown'."""
    views, cur = {}, None
    for line in views_text.splitlines():
        m = re.match(r'---@class aom\.(\w+)\s*:\s*aom\.Ref\b', line)
        if m:
            cur = views.setdefault(m.group(1), {})
            continue
        m = re.match(r'---@field (\w+) (\S+)', line)
        if m and cur is not None:
            cur[m.group(1)] = re.sub(r'aom\.', '', m.group(2))
        elif not line.startswith('---'):
            cur = None
    cells, in_cells, in_alias = {}, False, False
    for line in cells_text.splitlines():
        if re.match(r'---@alias aom\.CellName\b', line):
            in_alias = True
            continue
        if in_alias:
            m = re.match(r'---\| "(\w+)"', line)
            if m:
                cells.setdefault(m.group(1), 'unknown')
                continue
            in_alias = False
        if re.match(r'---@class aom\.Cells\b', line):
            in_cells = True
            continue
        if in_cells:
            m = re.match(r'---@field (\w+) (\S+)', line)
            if m:
                cells[m.group(1)] = re.sub(r'aom\.', '', m.group(2))
            elif not line.startswith('---'):
                in_cells = False
    return views, cells


def rename_records(reader, use_git):
    """{(struct, old): new} and {old cell: new cell} from the restruct TSVs and the generated tables' history."""
    fields, cells = {}, {}
    records = os.environ.get('AOM_RENAME_RECORDS')
    for p in sorted(glob.glob(os.path.join(REPO, records, '*.tsv'))) if records else []:
        with open(p, encoding='utf-8', errors='replace', newline='') as f:
            rows = csv.reader(f, delimiter='\t')
            head = next(rows, None) or []
            if not {'struct', 'old_name', 'new_name'} <= set(head):
                continue
            s, o, n = head.index('struct'), head.index('old_name'), head.index('new_name')
            for r in rows:
                if len(r) > max(s, o, n) and r[o] and r[n] and r[o] != r[n]:
                    fields[(r[s].split('::')[-1], r[o])] = r[n]
    if use_git:
        r = subprocess.run(['git', 'log', '-p', '-U0', '--format=tformat:commit %h', '--', TABLES], cwd=REPO,
                           capture_output=True)
        if r.returncode == 0:
            fld = re.compile(r'^([-+])\s*AOM_MOD_FIELD\((?:::)?(?:\w+::)*(\w+),\s*(\w+)\)')
            cel = re.compile(r'^([-+])\s*\{"(\w+)", ::cell::')
            minus_f, minus_c = [], []
            # git log is newest first; a hunk's - lines are the old names, its + lines the new ones.
            for line in r.stdout.decode('utf-8', 'replace').splitlines():
                if line.startswith('@@'):
                    minus_f, minus_c = [], []
                    continue
                m = fld.match(line)
                if m:
                    if m.group(1) == '-':
                        minus_f.append((m.group(2), m.group(3)))
                    elif minus_f:
                        st, old = minus_f.pop(0)
                        if st == m.group(2) and old != m.group(3):
                            fields.setdefault((st, old), m.group(3))
                    continue
                m = cel.match(line)
                if m:
                    if m.group(1) == '-':
                        minus_c.append(m.group(2))
                    elif minus_c:
                        old = minus_c.pop(0)
                        if old != m.group(2):
                            cells.setdefault(old, m.group(2))
    return fields, cells


def follow(table, key, exists):
    """Walk old -> new until a name that exists (or a cycle)."""
    seen = set()
    while key in table and key not in seen:
        seen.add(key)
        new = table[key]
        if exists(new):
            return new
        key = (key[0], new) if isinstance(key, tuple) else new
    return None


def strip_lua(text):
    """Comments removed and string contents blanked, line structure kept; strings kept in a parallel copy."""
    out_code, out_str = [], []
    i, n = 0, len(text)
    code, strs = [], []
    while i < n:
        c = text[i]
        if text.startswith('--', i):
            m = re.match(r'--\[(=*)\[', text[i:])
            if m:
                end = text.find(']' + m.group(1) + ']', i)
                end = n if end < 0 else end + len(m.group(1)) + 2
            else:
                end = text.find('\n', i)
                end = n if end < 0 else end
            seg = re.sub(r'[^\n]', ' ', text[i:end])
            code.append(seg)
            strs.append(seg)
            i = end
            continue
        m = re.match(r'\[(=*)\[', text[i:])
        if m:
            end = text.find(']' + m.group(1) + ']', i)
            end = n if end < 0 else end + len(m.group(1)) + 2
            seg = text[i:end]
            code.append(re.sub(r'[^\n]', ' ', seg))
            strs.append(seg)
            i = end
            continue
        if c in '"\'':
            j = i + 1
            while j < n and text[j] != c and text[j] != '\n':
                j += 2 if text[j] == '\\' else 1
            seg = text[i:j + 1]
            code.append(c + ' ' * (len(seg) - 2) + c if len(seg) >= 2 else seg)
            strs.append(seg)
            i = j + 1
            continue
        code.append(c)
        strs.append(c)
        i += 1
    return ''.join(code), ''.join(strs)


class Checker:
    def __init__(self, views, cells, field_renames, cell_renames):
        self.views, self.cells = views, cells
        self.field_renames, self.cell_renames = field_renames, cell_renames
        self.problems = []

    def report(self, path, lineno, what, hint):
        line = '%s:%d: %s%s' % (path, lineno, what, ('; renamed ' + hint) if hint else '')
        if line not in self.problems:
            self.problems.append(line)

    def missing_field(self, path, lineno, view, field):
        new = follow(self.field_renames, (view, field), lambda f: f in self.views.get(view, {}))
        self.report(path, lineno, '%s has no field %s' % (view, field), '%s -> %s' % (field, new) if new else '')

    def missing_cell(self, path, lineno, cell):
        new = follow(self.cell_renames, cell, lambda c: c in self.cells)
        self.report(path, lineno, 'no cell named %s' % cell, '%s -> %s' % (cell, new) if new else '')

    def element(self, t):
        m = re.fullmatch(r'Array<(\w+)>', t or '')
        return m.group(1) if m else None

    def walk(self, path, lineno, t, rest):
        """Type t, then the .f / [i] steps at the start of rest. Returns the final type or None."""
        pos = 0
        while t:
            m = re.match(r'\s*\.\s*(' + ID + r')', rest[pos:])
            if m:
                if t not in self.views:
                    return None
                f = m.group(1)
                if f not in self.views[t]:
                    self.missing_field(path, lineno, t, f)
                    return None
                t, pos = self.views[t][f], pos + m.end()
                continue
            if re.match(r'\s*\[', rest[pos:]):
                depth, j = 0, pos
                while j < len(rest):
                    if rest[j] == '[':
                        depth += 1
                    elif rest[j] == ']':
                        depth -= 1
                        if depth == 0:
                            break
                    j += 1
                t, pos = self.element(t), j + 1
                continue
            break
        return t

    def root(self, path, lineno, code, start, types):
        """The type of the typed root expression at code[start:], with the length it covers, or (None, 0)."""
        m = re.match(r'cell\s*\.\s*(' + ID + r')', code[start:])
        if m:
            name = m.group(1)
            if name not in self.cells:
                self.missing_cell(path, lineno, name)
                return None, m.end()
            return self.cells[name], m.end()
        m = re.match(r'struct\s*\.\s*(' + ID + r')\s*\(', code[start:])
        if m:
            name = m.group(1)
            if name in STRUCT_LIB:
                return None, 0
            depth, j = 1, start + m.end()
            while j < len(code) and depth:
                depth += {'(': 1, ')': -1}.get(code[j], 0)
                j += 1
            if name not in self.views:
                self.report(path, lineno, 'no struct view named %s' % name, '')
                return None, j - start
            return name, j - start
        m = re.match(ID, code[start:])
        if m and types.get(m.group(0)) not in (None, '?'):
            return types[m.group(0)], m.end()
        return None, 0

    def expr_type(self, path, lineno, code, start, types):
        t, ln = self.root(path, lineno, code, start, types)
        if not t:
            return None, ln
        rest = code[start + ln:]
        # walk() reports; re-walking the same text would report twice, so measure the span quietly first.
        end = re.match(r'(?:\s*\.\s*' + ID + r'|\s*\[[^\]]*\])*', rest).end()
        return self.walk(path, lineno, t, rest[:end]), ln + end

    def check_file(self, path, text):
        code, strs = strip_lua(text)
        code_lines, str_lines, raw_lines = code.split('\n'), strs.split('\n'), text.split('\n')
        skip = {i for i, l in enumerate(code_lines)
                if re.search(r'\bfails\s*\(', l) or IGNORE_MARK.search(raw_lines[i])}
        # Variable types: one typed assignment and no other binding of that name in the file.
        quiet = Checker(self.views, self.cells, {}, {})
        types, bound = {}, {}
        for i, l in enumerate(code_lines):
            for m in re.finditer(r'(?:\blocal\s+)?\b(' + ID + r')\s*=(?!=)\s*', l):
                if m.start() > 0 and l[m.start() - 1] in '.:':
                    continue
                name = m.group(1)
                t, ln = quiet.expr_type(path, i + 1, l, m.end(), types)
                tail = l[m.end() + ln:].strip()
                typed = t in self.views or (t and t.startswith('Array<'))
                kind = t if typed and ln and (not tail or tail[0] in ',;)' or tail.startswith('end')) else '?'
                bound.setdefault(name, set()).add(kind)
            for m in re.finditer(r'\bfunction\b[^(]*\(([^)]*)\)', l):
                for p in re.findall(ID, m.group(1)):
                    bound.setdefault(p, set()).add('?')
            for m in re.finditer(r'\bfor\b(.*?)\bin\b', l):
                for p in re.findall(ID, m.group(1)):
                    bound.setdefault(p, set()).add('?')
            for m in re.finditer(r'\blocal\s+((?:' + ID + r'\s*,\s*)+' + ID + r')\s*=', l):
                for p in re.findall(ID, m.group(1)):
                    bound.setdefault(p, set()).add('?')
            for m in re.finditer(r'\blocal\s+(' + ID + r')\s*$', l):
                bound.setdefault(m.group(1), set()).add('?')
            for name, kinds in bound.items():
                types[name] = next(iter(kinds)) if len(kinds) == 1 else '?'
        types = {k: next(iter(v)) for k, v in bound.items() if len(v) == 1 and '?' not in v}
        for i, l in enumerate(code_lines):
            if i in skip:
                continue
            ln = i + 1
            for m in re.finditer(r'(?<![\w.:])(?=(?:cell|struct|' + ID + r')\b)', l):
                start = m.start()
                if start > 0 and l[start - 1] in '.:':
                    continue
                word = re.match(ID, l[start:]).group(0)
                if word not in ('cell', 'struct') and word not in types:
                    continue
                self.expr_type(path, ln, l, start, types)
            s = str_lines[i]
            for m in re.finditer(r'\bstruct\s*\.\s*(address|deref)\s*\(', l):
                inner_start = m.end()
                t, span = quiet.expr_type(path, ln, l, inner_start, types)
                after = l[inner_start + span:]
                fm = re.match(r'\s*,\s*["\']', after)
                if not (t in self.views and span and fm):
                    continue
                q = inner_start + span + fm.end() - 1
                name = re.match(r'["\'](\w*)["\']', s[q:])
                if name and name.group(1) not in self.views[t]:
                    self.missing_field(path, ln, t, name.group(1))
            # A lookup compared `== nil` tests that the name is absent; that is not a use.
            absent = r'(?!\s*\)\s*==\s*nil)'
            for m in re.finditer(r'\bstruct\s*\.\s*fields\s*\(\s*["\'](\w+)["\']' + absent, s):
                if m.group(1) not in self.views:
                    self.report(path, ln, 'no struct view named %s' % m.group(1), '')
            for m in re.finditer(r'\bmem\s*\.\s*cell_info\s*\(\s*["\'](\w+)["\']' + absent, s):
                if m.group(1) not in self.cells:
                    self.missing_cell(path, ln, m.group(1))


def selftest():
    views_text = ('---@class aom.Obj: aom.Ref\n---@field header aom.Hdr\n---@field list aom.Array<aom.Hdr>\n\n'
                  '---@class aom.Hdr: aom.Ref\n---@field typeAndState integer\n---@field type integer\n')
    cells_text = ('---@alias aom.CellName\n---| "gv"\n---| "n"\n---| "raw"\n\n'
                  '---@class aom.Cells\n---@field gv aom.Obj\n---@field n integer\n')
    views, cells = parse_annotations(views_text, cells_text)
    lua = '\n'.join([
        'local o = struct.Obj(1)',                         # 1
        'local x = o.header.word08',                       # 2 bad, renamed
        'local y = o.header.type + cell.n',                # 3 ok
        'local z = cell.gv.list[2].nope',                  # 4 bad
        'fails("x", function() return o.header.zz end)',   # 5 skipped
        'local w = struct.address(o, "header")',           # 6 ok
        'local v = struct.deref(o.header, "word08")',      # 7 bad, renamed
        'local u = cell.oldCell',                          # 8 bad, renamed
        '-- o.header.inComment',                           # 9 ok
        'print("o.header.inString")',                      # 10 ok
        'local q = struct.Nope(3)',                        # 11 bad
        'local r = o.header.qq -- names: expected missing',  # 12 skipped
        'assert(struct.fields("Gone") == nil and mem.cell_info("gone") == nil)',  # 13 ok
        'local function f(o) return o.anything end',       # 14 o rebound: untyped
    ])
    c = Checker(views, cells, {('Hdr', 'word08'): 'typeAndState'}, {'oldCell': 'n'})
    c.check_file('t.lua', lua)
    got = [p.split(':', 2)[1] for p in c.problems]
    # Line 14 rebinds o as a parameter, so o is untyped in the whole file and lines 2 and 7 are not reached.
    want_untyped = ['4', '8', '11']
    ok = got == want_untyped
    c2 = Checker(views, cells, {('Hdr', 'word08'): 'typeAndState'}, {'oldCell': 'n'})
    c2.check_file('t.lua', lua.rsplit('\n', 1)[0])
    got2 = [p.split(':', 2)[1] for p in c2.problems]
    ok = ok and got2 == ['2', '4', '7', '8', '11'] and 'word08 -> typeAndState' in c2.problems[0] \
        and 'oldCell -> n' in c2.problems[3]
    print('selftest %s: %s | %s' % ('PASS' if ok else 'FAIL', got, c2.problems))
    return 0 if ok else 3


def run(staged=False, use_git=True, out=sys.stdout):
    reader = Reader(staged)
    vt, ct = reader.read(VIEWS), reader.read(CELLS)
    if not vt or not ct:
        out.write('UNMEASURED: %s or %s missing\n' % (VIEWS, CELLS))
        return 2
    views, cells = parse_annotations(vt, ct)
    files = reader.lua_files()
    if not views or not cells or not files:
        out.write('UNMEASURED: %d views, %d cells, %d Lua files\n' % (len(views), len(cells), len(files)))
        return 2
    fr, cr = rename_records(reader, use_git)
    c = Checker(views, cells, fr, cr)
    for p in files:
        c.check_file(p, reader.read(p) or '')
    for p in c.problems:
        out.write('MISSING: %s\n' % p)
    out.write('%d Lua files against %d views and %d cells: %d missing name(s)\n'
              % (len(files), len(views), len(cells), len(c.problems)))
    return 1 if c.problems else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--staged', action='store_true', help='read the Lua and the annotations from the git index')
    ap.add_argument('--no-git-renames', action='store_true', help='rename hints from the TSVs only')
    ap.add_argument('--selftest', action='store_true')
    a = ap.parse_args()
    if a.selftest:
        return selftest()
    return run(a.staged, not a.no_git_renames)


if __name__ == '__main__':
    sys.exit(main())

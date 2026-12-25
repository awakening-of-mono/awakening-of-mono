"""The mod binding library: definitions by namespace scope, type classification, may-yield, the table writer.

The maintainers' hook tool uses it to put the hook lines in and write the two generated headers
(src/kernel/platform/mod_hook_ids_backend.h, mod_bindings_backend.h); tools/gen_mod_lua_annotations.py uses its parser.

  python tools/gen_mod_bindings.py --report [--list-blocked N]   what every ported function needs to be bound,
                                                                 by this module's own text classification
                                                                 (the list of them: AOM_TRACKING_DB, or
                                                                 without it the banners in src/)
  python tools/gen_mod_bindings.py --why-yields                  the call path behind each listed "may yield"

Each definition is found by walking the namespace scopes of its file, so `gamecore::setPlayerHp` is named as the
compiler sees it, and its signature gives the argument names. The argument and return types are not translated
here: the generated table hands `&::ns::name` to templates in mod_binding_backend.h, which marshal ints, floats,
bools, pointers (a struct view when the pointee has one), references and function pointers (an address), and fail
the build on anything else.

Liveness: a definition counts only in a file the build compiled, read from MSBuild's CL.read tlogs in
--build-dir (default: the first of build_mods, build_fast, build that has them). Without tlogs every file counts,
and the tool says so.

May yield: a body that reaches `yieldThread(`, `sleepThread(` or `SwitchToFiber(` through calls by name. This is
an over-approximation (names, not overloads) that cannot see calls through function pointers or the name
registry; game.call refuses these functions.
"""
import argparse, collections, glob, os, re, sqlite3, sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(REPO, 'src')
LIST = os.path.join(REPO, 'tools', 'mod_hook_list.txt')
VIEWS_LIST = os.path.join(REPO, 'tools', 'mod_struct_views.txt')
DATA_TABLES = os.path.join(SRC, 'kernel', 'platform', 'mod_data_tables_backend.h')
OUT_IDS = os.path.join(SRC, 'kernel', 'platform', 'mod_hook_ids_backend.h')
OUT_TABLE = os.path.join(SRC, 'kernel', 'platform', 'mod_bindings_backend.h')
DB = os.environ.get('AOM_TRACKING_DB')  # the maintainers' list of ported functions
UPGRADED = '// UPGRADED: mods -- {name} is hookable'
YIELD_ROOTS = ('yieldThread', 'sleepThread', 'SwitchToFiber')
# The error-recovery jump never comes back to its caller, so reaching it is not a yield a caller resumes from.
# Nor does a crash report's writer run a game thread: it reaches one only by the names of its callees.
NOT_YIELDS = {'iosJumpRecoverPoint', 'writeCrashReport'}

# ---------------------------------------------------------------- source text

_BLANK = re.compile(r'R"([^(\s]{0,16})\((?:.|\n)*?\)\1"|//[^\n]*|/\*(?:.|\n)*?\*/|"(?:\\.|[^"\\\n])*"|'
                    r"'(?:\\.|[^'\\\n])*'")
_PP = re.compile(r'^[ \t]*#(?:[^\n]*\\\n)*[^\n]*', re.M)
_IF0 = re.compile(r'^[ \t]*#[ \t]*if[ \t]+0\b(?:.|\n)*?^[ \t]*#[ \t]*endif\b', re.M)


def _blank_keep_lines(m):
    s = m.group(0)
    if s[0] in '"\'' or s.startswith('R"'):
        q = s[0] if s[0] in '"\'' else '"'
        inner = re.sub(r'[^\n]', ' ', s[1:-1] if s[0] in '"\'' else s[2:-1])
        return q + inner + q if s[0] in '"\'' else ' "' + inner + '"'
    return re.sub(r'[^\n]', ' ', s)


def blank(text):
    """Comments, literals and preprocessor lines become spaces, offsets and newlines kept."""
    code = _BLANK.sub(_blank_keep_lines, text)
    code = _IF0.sub(lambda m: re.sub(r'[^\n]', ' ', m.group(0)), code)
    return _PP.sub(lambda m: re.sub(r'[^\n]', ' ', m.group(0)), code)


def match_brace(code, i):
    """code[i] == '{': the index just past its matching '}', or len(code)."""
    depth = 0
    for m in re.compile(r'[{}]').finditer(code, i):
        depth += 1 if m.group(0) == '{' else -1
        if depth == 0:
            return m.end()
    return len(code)


def split_top(s, sep=','):
    out, depth, cur = [], 0, []
    for c in s:
        if c in '(<[{':
            depth += 1
        elif c in ')>]}':
            depth -= 1
        if c == sep and depth == 0:
            out.append(''.join(cur))
            cur = []
        else:
            cur.append(c)
    out.append(''.join(cur))
    return [x.strip() for x in out]


# ---------------------------------------------------------------- definitions

Def = collections.namedtuple('Def', 'file line scope name qual ret params text_params inline template member '
                                    'variadic body_open body_end sig_start')
_SPECIFIERS = re.compile(r'(?:\b(?:inline|static|extern|constexpr|__forceinline|__inline|friend|virtual|explicit|'
                         r'__declspec\s*\([^)]*\)|AOM_\w+)|\[\[[^\]]*\]\])\s*')
_TYPE_KW = re.compile(r'^(?:template\s*<.*>\s*)?(?:typedef\s+)?(?:struct|class|union|enum)\b')
_NAME_BEFORE_PAREN = re.compile(r'((?:[A-Za-z_]\w*\s*::\s*)*~?[A-Za-z_]\w*)\s*$')
NOT_FUNCS = {'if', 'for', 'while', 'switch', 'return', 'sizeof', 'decltype', 'alignof', 'static_assert',
             'catch', 'operator', 'defined', 'noexcept', 'throw', 'new', 'delete', '__declspec', 'alignas'}


def parse_file(path, rel, decls=None):
    """-> (defs, typedefs, structs): free-function definitions with their namespace scope. `decls`, a list, also
    gets the namespace-scope function declarations (prototypes), as Defs whose body is empty."""
    with open(path, 'rb') as f:
        text = f.read().decode('utf-8', 'replace')
    return parse_file_text(text, rel, decls)


def parse_file_text(text, rel, decls=None):
    code = blank(text)
    line_of = _LineIndex(code)
    defs, typedefs, structs = [], {}, set()
    scope = []          # namespace names ('' = anonymous, None = extern "C")
    stack = []          # what each open brace at scope level is: 'ns'
    i, n = 0, len(code)
    stmt_start = 0
    token = re.compile(r'[{};()]')
    while True:
        m = token.search(code, i)
        if not m:
            break
        c, j = m.group(0), m.start()
        if c == '(':
            # skip a balanced parenthesis group
            depth, k = 0, j
            while k < n:
                if code[k] == '(':
                    depth += 1
                elif code[k] == ')':
                    depth -= 1
                    if depth == 0:
                        break
                k += 1
            i = k + 1
            continue
        if c == ')':
            i = j + 1
            continue
        stmt = code[stmt_start:j].strip()
        if c == ';':
            _note_typedef(stmt, typedefs)
            if decls is not None and '(' in stmt and not stmt.startswith(('typedef', 'using', 'return')):
                d = _function_def(stmt, code, stmt_start, j, j, scope, rel, line_of)
                if d:
                    decls.append(d)
            stmt_start = i = j + 1
            continue
        if c == '}':
            if stack:
                stack.pop()
                scope.pop()
            stmt_start = i = j + 1
            continue
        # '{'
        mns = re.match(r'^(?:inline\s+)?namespace\s*([\w:]*)\s*$', stmt)
        if mns:
            parts = [p for p in mns.group(1).split('::') if p] or ['']
            # a nested `namespace a::b {` closes with one brace
            stack.append('ns')
            scope.append('::'.join(parts))
            stmt_start = i = j + 1
            continue
        if re.match(r'^extern\s*"\s*"\s*$', stmt):
            stack.append('ns')
            scope.append(None)
            stmt_start = i = j + 1
            continue
        end = match_brace(code, j)
        if _TYPE_KW.match(stmt) and '(' not in stmt.split('{')[0]:
            ms = re.match(r'^(?:template\s*<.*>\s*)?(?:typedef\s+)?(?:struct|class|union|enum(?:\s+class)?)\s+'
                          r'(?:__declspec\s*\([^)]*\)\s*)?(?:alignas\s*\([^)]*\)\s*)?(\w+)', stmt)
            if ms:
                structs.add(ms.group(1))
            # a `struct X {...} y;` / `typedef struct {...} Y;` ends at its ';'
            k = end
            semi = re.compile(r'[;{}]').search(code, k)
            if semi and semi.group(0) == ';':
                tail = code[k:semi.start()].strip()
                if stmt.startswith('typedef') and re.match(r'^\w+$', tail):
                    structs.add(tail)
                stmt_start = i = semi.end()
            else:
                stmt_start = i = end
            continue
        d = _function_def(stmt, code, stmt_start, j, end, scope, rel, line_of)
        if d:
            defs.append(d)
            stmt_start = i = end
            continue
        # initializer `T x = {...};`, lambda, or something unparsed: skip the braces and the rest of the statement
        stmt_start = stmt_start  # keep the statement open: `= {...};` ends at ';'
        i = end
        if '=' in stmt or stmt == '' or stmt.endswith(']') or stmt.endswith(')') is False:
            pass
    return defs, typedefs, structs


class _LineIndex:
    def __init__(self, code):
        self.starts = [0] + [m.end() for m in re.finditer('\n', code)]

    def __call__(self, off):
        import bisect
        return bisect.bisect_right(self.starts, off)


def _note_typedef(stmt, typedefs):
    m = re.match(r'^typedef\s+(.+?)\s*\b(\w+)\s*$', stmt)
    if m and '(' not in stmt:
        typedefs[m.group(2)] = m.group(1)
        return
    m = re.match(r'^using\s+(\w+)\s*=\s*(.+)$', stmt)
    if m:
        typedefs[m.group(1)] = m.group(2).strip()


def _function_def(stmt, code, s0, brace, end, scope, rel, line_of):
    if None in scope:
        pass
    if '(' not in stmt or '=' in stmt.split('(')[0]:
        return None
    # the parameter list: the last top-level (...) group, allowing trailing specifiers and `-> T`
    body = stmt
    body = re.sub(r'\s*->\s*[^()]*$', '', body)
    body = re.sub(r'(\s*\b(const|noexcept|override|final|volatile)\b(\s*\([^()]*\))?)+\s*$', '', body)
    if not body.endswith(')'):
        return None
    depth, k = 0, len(body) - 1
    while k >= 0:
        if body[k] == ')':
            depth += 1
        elif body[k] == '(':
            depth -= 1
            if depth == 0:
                break
        k -= 1
    if k < 0:
        return None
    head, params = body[:k], body[k + 1:-1]
    mn = _NAME_BEFORE_PAREN.search(head)
    if not mn:
        return None
    qname = re.sub(r'\s+', '', mn.group(1))
    simple = qname.split('::')[-1]
    if simple in NOT_FUNCS or simple.startswith('~'):
        return None
    pre = head[:mn.start()].strip()
    if re.search(r'\boperator\s*$', pre) or 'operator' in qname:
        return None
    template = bool(re.match(r'^template\b', pre))
    pre_nt = re.sub(r'^template\s*<.*?>\s*', '', pre, flags=re.S) if template else pre
    inline = bool(re.search(r'\b(inline|__forceinline|constexpr)\b', pre_nt))
    ret = _SPECIFIERS.sub('', pre_nt).strip()
    if not ret or re.search(r'[;{}=]', ret) or ret in ('return', 'else', 'do', 'case', 'goto'):
        return None
    if re.search(r'\b(return|else|throw|case|new|delete)\b', ret):
        return None
    ns = [p for p in scope if p is not None]
    qual_ns = '::'.join(p for p in ns if p)
    anon = '' in ns
    member = '::' in qname
    full = '::'.join(x for x in (qual_ns, qname) if x)
    plist = [] if params.strip() in ('', 'void') else split_top(params)
    return Def(rel, line_of(s0 + len(code[s0:brace]) - len(code[s0:brace].lstrip()) if False else
                            _first_nonspace(code, s0)), ('<anon>' if anon else qual_ns), simple, full, ret,
               plist, params, inline, template, member, any(p.strip() == '...' for p in plist), brace, end, s0)


def _first_nonspace(code, s0):
    k = s0
    while k < len(code) and code[k].isspace():
        k += 1
    return k


def scan_tree(live=None):
    defs, typedefs, structs = [], {}, set()
    for dirpath, _d, files in os.walk(SRC):
        for fn in files:
            if not fn.endswith(('.h', '.hpp', '.cpp', '.inl')):
                continue
            p = os.path.join(dirpath, fn)
            rel = os.path.relpath(p, REPO).replace('\\', '/')
            ds, td, st = parse_file(p, rel)
            for d in ds:
                defs.append(d)
            typedefs.update(td)
            structs |= st
    return defs, typedefs, structs


# ---------------------------------------------------------------- liveness

def live_files(build_dir):
    dirs = [build_dir] if build_dir else [os.path.join(REPO, d) for d in ('build_mods', 'build_fast', 'build')]
    for b in dirs:
        tlogs = glob.glob(os.path.join(b, 'awakening_of_mono*.dir', '*', '*.tlog', 'CL.read.*.tlog'))
        if not tlogs:
            continue
        live = set()
        for t in tlogs:
            raw = open(t, 'rb').read()
            txt = raw.decode('utf-16', 'replace') if raw[:2] in (b'\xff\xfe', b'\xfe\xff') else raw.decode('utf-8', 'replace')
            for line in txt.splitlines():
                line = line.strip().lstrip('^')
                if not line:
                    continue
                for part in line.split('|'):
                    q = os.path.normcase(os.path.normpath(part))
                    live.add(q)
        return live, b
    return None, None


def is_live(live, rel):
    if live is None:
        return True
    return os.path.normcase(os.path.normpath(os.path.join(REPO, rel))) in live


# ---------------------------------------------------------------- types

SCALARS = {'void', 'bool', 'char', 'short', 'int', 'long', 'float', 'double', 'signed', 'unsigned',
           'int8_t', 'uint8_t', 'int16_t', 'uint16_t', 'int32_t', 'uint32_t', 'int64_t', 'uint64_t',
           'intptr_t', 'uintptr_t', 'size_t', 'ptrdiff_t', 's8', 'u8', 's16', 'u16', 's32', 'u32', 's64', 'u64',
           'f32', 'f64', 'u_int', 'u_long', 'u_char', 'u_short', 'uint', 'ulong', 'BOOL', 'wchar_t', '__int64'}


TYPE_KEYWORDS = {'void', 'bool', 'char', 'short', 'int', 'long', 'float', 'double', 'signed', 'unsigned', 'wchar_t',
                 '__int64', 'char16_t', 'char32_t'}


def resolve_type(t, typedefs, depth=0):
    t = re.sub(r'\s+', ' ', t.replace('std::', '').replace('::', ' :: ')).strip()
    t = re.sub(r' :: ', '::', t)
    t = re.sub(r'^::', '', t)
    words = [w for w in re.findall(r'[A-Za-z_][\w:]*', t) if w not in ('const', 'volatile', 'struct', 'class',
                                                                       'union', 'enum', 'typename')]
    if len(words) == 1 and depth < 8:
        last = words[0].split('::')[-1]
        if last in typedefs and last not in SCALARS:
            inner = typedefs[last]
            suffix = re.sub(r'^[^*&]*', '', t)
            return resolve_type(inner + suffix, typedefs, depth + 1)
    return t


def classify(t, typedefs, enums, views, structs):
    """-> (kind, detail) where kind is ok/view/address or blocked:<reason>."""
    t = resolve_type(t, typedefs)
    if '(' in t:
        return 'blocked', 'function pointer'
    if '[' in t:
        return 'blocked', 'array parameter'
    if '<' in t:
        base = t.split('<')[0].split('::')[-1].strip()
        if t.rstrip().endswith(('*', '&')):
            return 'address', t
        return 'blocked', 'template type by value: ' + base
    stars = t.count('*')
    ref = t.rstrip().endswith('&') and not t.rstrip().endswith('&&')
    if t.rstrip().endswith('&&'):
        return 'blocked', 'rvalue reference'
    words = [w for w in re.findall(r'[A-Za-z_][\w:]*', t) if w not in ('const', 'volatile', 'struct', 'class',
                                                                       'union', 'enum', 'typename')]
    base = words[-1].split('::')[-1] if words else ''
    if stars or ref:
        if stars == 1 and base in views:
            return 'view', base
        return 'address', t
    if all(w.split('::')[-1] in SCALARS for w in words) and words:
        return 'ok', t
    if base in enums:
        return 'ok', t
    if base in ('__m128', '__m128i', 'Vec4', 'vec4', 'Quat', 'Matrix', 'VU0Vector', 'sceVu0FVECTOR'):
        return 'blocked', 'SIMD or vector by value: ' + base
    if base in structs or base in views:
        return 'blocked', 'struct by value: ' + base
    return 'blocked', 'unknown type: ' + base


def param_name(p):
    p = re.sub(r'\s*=\s*.*$', '', p).strip()
    m = re.match(r'^[^()]*\(\s*[*&]\s*([A-Za-z_]\w*)\s*\)\s*[\[(]', p)
    if m:
        return m.group(1)
    m = re.search(r'([A-Za-z_]\w*)\s*(\[[^\]]*\])*\s*$', p)
    if not m:
        return None
    name = m.group(1)
    rest = p[:m.start()].strip()
    if not rest or rest.endswith('::') or rest in ('const', 'volatile', 'unsigned', 'signed', 'struct', 'enum'):
        return None
    # `unsigned int`, `long long`, `const char`: a keyword after the type is part of it; a typedef name such as
    # `s8` after a whole type (`uint32_t s8`) is the parameter's name
    if name in TYPE_KEYWORDS or (name in SCALARS and re.fullmatch(r'(?:(?:const|volatile|unsigned|signed|short|long)\s*)+',
                                                                   rest)):
        return None
    return name


def param_type(p):
    p = re.sub(r'\s*=\s*.*$', '', p).strip()
    n = param_name(p)
    if n is None:
        return p
    m = re.match(r'^([^()]*)\(\s*([*&])\s*' + re.escape(n) + r'\s*\)\s*\[', p)
    if m:
        return m.group(1).strip() + ' ' + m.group(2)
    return re.sub(r'\b' + re.escape(n) + r'\s*$', '', p).strip()


def load_views():
    names = set()
    if os.path.exists(DATA_TABLES):
        for m in re.finditer(r'ModViewId<::[\w:]*?(\w+)>', open(DATA_TABLES, encoding='utf-8').read()):
            names.add(m.group(1))
    return names


def collect_enums():
    enums = set()
    pat = re.compile(r'\benum\s+(?:class\s+|struct\s+)?(\w+)')
    for dirpath, _d, files in os.walk(SRC):
        for fn in files:
            if fn.endswith(('.h', '.cpp')):
                with open(os.path.join(dirpath, fn), 'rb') as f:
                    for m in pat.finditer(f.read().decode('utf-8', 'replace')):
                        enums.add(m.group(1))
    return enums


def assess(d, typedefs, enums, views, structs):
    """-> list of blocker strings ([] = bindable)."""
    why = []
    if d.template:
        why.append('template function')
    if d.member:
        why.append('member function')
    if d.scope == '<anon>':
        why.append('in an anonymous namespace')
    if d.variadic:
        why.append('variadic')
    ret = d.ret
    if ret.startswith('auto') or 'decltype' in ret:
        why.append('deduced return type')
    else:
        k, det = classify(ret, typedefs, enums, views, structs)
        if k == 'blocked':
            why.append('returns ' + det)
    for p in d.params:
        if p.strip() == '...':
            continue
        if param_name(p) is None:
            why.append('unnamed parameter')
            continue
        k, det = classify(param_type(p), typedefs, enums, views, structs)
        if k == 'blocked':
            why.append(det)
    return why


# ---------------------------------------------------------------- yields

_CALL = re.compile(r'\b([A-Za-z_]\w*)\s*\(')
# a call by name; `obj.f(` and `p->f(` (a member of some other type that shares the name) are skipped by the caller
_FREE_CALL = _CALL


def may_yield(defs_by_name, code_of):
    """Names whose body reaches a yield root through calls by name."""
    callers = collections.defaultdict(set)
    roots = set()
    for name, ds in defs_by_name.items():
        for d in ds:
            if name in NOT_YIELDS:
                continue
            body = code_of(d)
            if any(r in set(_CALL.findall(body)) for r in YIELD_ROOTS):
                roots.add(name)
            for m in _FREE_CALL.finditer(body):
                k = m.start(1) - 1
                while k >= 0 and body[k].isspace():
                    k -= 1
                if k >= 0 and (body[k] == '.' or (body[k] == '>' and k > 0 and body[k - 1] == '-')):
                    continue
                callers[m.group(1)].add(name)
    via = {r: None for r in roots}
    work = collections.deque(sorted(roots))
    while work:
        x = work.popleft()
        for c in sorted(callers.get(x, ())):
            if c not in via:
                via[c] = x
                work.append(c)
    return via


def yield_path(via, name):
    out = [name]
    while via.get(out[-1]) is not None and len(out) < 40:
        out.append(via[out[-1]])
    return ' -> '.join(out)


# ---------------------------------------------------------------- list file and outputs

def load_list():
    rows = []
    for raw in open(LIST, encoding='utf-8'):
        line = raw.split('#', 1)[0].strip()
        if not line:
            continue
        parts = line.split()
        rows.append((parts[0], set(parts[1:])))
    return rows


def choose(name, defs_by_qual, defs_by_name, live):
    """The one live definition for a list entry, or (None, reason)."""
    cands = defs_by_qual.get(name) if '::' in name else defs_by_name.get(name)
    if not cands:
        return None, 'no definition found'
    live_c = [d for d in cands if is_live(live, d.file) and not d.member and d.scope != '<anon>']
    if not live_c:
        return None, 'no definition in a compiled file (%s)' % ', '.join(sorted({d.file for d in cands}))
    quals = sorted({d.qual for d in live_c})
    if len(quals) > 1:
        return None, 'several live definitions: ' + ', '.join(quals)
    sigs = {re.sub(r'\s+', ' ', d.text_params) for d in live_c}
    if len(live_c) > 1:
        return None, 'defined %d times in compiled files: %s' % (
            len(live_c), ', '.join('%s:%d' % (d.file, d.line) for d in live_c))
    return live_c[0], None


def view_types():
    """The struct types mod_data_tables_backend.h gives a view, qualified as it names them."""
    if not os.path.exists(DATA_TABLES):
        return []
    return re.findall(r'template <> struct ModViewId<(::[\w:]+)>', open(DATA_TABLES, encoding='utf-8').read())


def render(enabled):
    ids = ['// Generated from tools/mod_hook_list.txt. Do not edit.',
           '#pragma once', '', 'namespace aom_mod_id {', 'enum : int {']
    for k, e in enumerate(enabled):
        ids.append('    %s = %d,' % (e['id'], k))
    ids += ['};', 'inline constexpr int kCount = %d;' % len(enabled), '}  // namespace aom_mod_id', '']
    tab = ['// Generated from tools/mod_hook_list.txt, tools/mod_hot_list.txt',
           '// and mod_data_tables_backend.h. Do not edit. Included once, by main.cpp.',
           '#pragma once', '', '#include <iterator>', '', '#include "mod_binding_backend.h"',
           '#include "mod_data_tables_backend.h"', '',
           'namespace kernel {', 'namespace platform {', 'namespace modhook {', '',
           '// clang-format off', 'inline const BindingRow kBindings[] = {']
    for e in enabled:
        flags = ' | '.join(f for f, on in (('kFlagYields', e['yields']), ('kFlagHot', e['hot'])) if on) or '0'
        tab.append('    AOM_MOD_BINDING(%s, "%s", %s),' % (e['id'], ','.join(e['args']), flags))
    tab += ['};', '', '// The struct view of each pointee type the hook lines registered, then the table.',
            'inline void registerGeneratedBindings() {']
    for t in view_types():
        tab.append('    ViewSlot<%s>::id = static_cast<std::int16_t>(moddata::ModViewId<%s>::value);' % (t, t))
    tab += ['    registerBindings(kBindings, std::size(kBindings));', '}', '// clang-format on', '',
            '}  // namespace modhook', '}  // namespace platform', '}  // namespace kernel', '']
    return '\n'.join(ids), '\n'.join(tab)


def db_ported():
    if not DB or not os.path.isfile(DB):
        raise SystemExit('set AOM_TRACKING_DB to the list of ported functions (now: %s)' % DB)
    con = sqlite3.connect('file:%s?mode=ro' % DB.replace('\\', '/'), uri=True)
    rows = con.execute("select name, display_name, aliases, module from functions where status='ported'").fetchall()
    con.close()
    return rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--build-dir')
    ap.add_argument('--report', action='store_true')
    ap.add_argument('--list-blocked', type=int, default=0)
    ap.add_argument('--why-yields', action='store_true', help='print the call path behind each "may yield" listed')
    a = ap.parse_args()

    live, bdir = live_files(a.build_dir)
    print('liveness: ' + ('%d files from the tlogs of %s' % (len(live), bdir) if live is not None else
                          'NO tlogs found, every file counts as compiled'))
    defs, typedefs, structs = scan_tree()
    enums = collect_enums()
    views = load_views()
    by_name, by_qual = collections.defaultdict(list), collections.defaultdict(list)
    for d in defs:
        by_name[d.name].append(d)
        by_qual[d.qual].append(d)
    print('definitions: %d (%d names)' % (len(defs), len(by_name)))

    texts = {}

    def code_of(d):
        if d.file not in texts:
            with open(os.path.join(REPO, d.file), 'rb') as f:
                texts[d.file] = blank(f.read().decode('utf-8', 'replace'))
        return texts[d.file][d.body_open:d.body_end]

    live_by_name = collections.defaultdict(list)
    for d in defs:
        if is_live(live, d.file):
            live_by_name[d.name].append(d)
    yields = may_yield(live_by_name, code_of)
    if a.why_yields:
        for name, _flags in load_list():
            simple = name.split('::')[-1]
            if simple in yields:
                print('  ' + yield_path(yields, simple))
    if a.report:
        report(defs, live, typedefs, enums, views, structs, yields, a.list_blocked)
    return 0


def banner_ported():
    """The rows of db_ported() as far as the `Exact port of <name>` banners in src/ give them."""
    names = set()
    for path in glob.glob(os.path.join(SRC, '**', '*'), recursive=True):
        if path.endswith(('.h', '.cpp', '.inc')):
            with open(path, encoding='utf-8', errors='replace') as f:
                names.update(re.findall(r'// Exact port of ([A-Za-z_]\w*)', f.read()))
    return [(name, None, None, None) for name in sorted(names)]


def report(defs, live, typedefs, enums, views, structs, yields, list_blocked):
    rows = db_ported() if DB else banner_ported()
    by_name = collections.defaultdict(list)
    for d in defs:
        by_name[d.name].append(d)
    tally = collections.Counter()
    blockers = collections.Counter()
    examples = collections.defaultdict(list)
    ok_yield = 0
    for name, disp, aliases, module in rows:
        cands = []
        for n in [name, disp] + (aliases or '').replace(';', ',').split(','):
            n = (n or '').strip()
            if not n:
                continue
            for v in (n, n[3:] if n.startswith('un_') else None):
                if v and v in by_name:
                    cands = by_name[v]
                    break
            if cands:
                break
        if not cands:
            tally['no definition found by its name'] += 1
            examples['no definition found by its name'].append(name)
            continue
        live_c = [d for d in cands if is_live(live, d.file)]
        if not live_c:
            tally['not compiled'] += 1
            continue
        free = [d for d in live_c if not d.member and d.scope != '<anon>']
        if len({d.qual for d in free}) > 1 or len(free) > 1:
            tally['several live definitions (overloads or copies)'] += 1
            examples['several live definitions (overloads or copies)'].append(name)
            continue
        d = free[0] if free else live_c[0]
        why = assess(d, typedefs, enums, views, structs)
        if why:
            tally['blocked by its types or form'] += 1
            for w in set(re.sub(r': .*', '', x) for x in why):
                blockers[w] += 1
                examples[w].append('%s (%s)' % (name, '; '.join(why)))
            continue
        tally['bindable'] += 1
        if d.name in yields:
            ok_yield += 1
    total = len(rows)
    print('\nported functions: %d' % total)
    for k, v in tally.most_common():
        print('  %-48s %5d  %5.1f%%' % (k, v, 100.0 * v / total))
    print('  of the bindable, may yield (no game.call):      %5d' % ok_yield)
    print('blockers among "blocked by its types or form" (a function can have several):')
    for k, v in blockers.most_common():
        print('  %-48s %5d' % (k, v))
    if list_blocked:
        for k in list(blockers) + ['no definition found by its name', 'several live definitions (overloads or copies)']:
            print('\n%s:' % k)
            for x in examples[k][:list_blocked]:
                print('   ', x)


if __name__ == '__main__':
    sys.exit(main())

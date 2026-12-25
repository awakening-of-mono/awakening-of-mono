"""Check that a tree may be published: the public repository, or a snapshot cut from the private one.

    python tools/check_oss_snapshot.py [TREE] [--gitleaks EXE] [--private-terms FILE] [--tsv OUT] [--skip RULE ...]
    python tools/check_oss_snapshot.py --selftest [--gitleaks EXE]
    python tools/check_oss_snapshot.py --fetch-gitleaks DIR
    python tools/check_oss_snapshot.py --write-text-hashes SOURCE_TREE

TREE defaults to the checkout this file is in. The files checked are the tracked ones and the untracked ones git does
not ignore; without a .git folder, all of them. What may be there is tools/data/oss_allowlist.txt.

Rules:
  unlisted       a path outside the allowlist, a submodule without an https address, a listed root file that is missing
  formats        a game file by its extension or its first bytes, and an encrypted file that is not random bytes
  raw-tables     a text file that holds over 1024 numbers in lines of nothing else, or a long run of encoded bytes
  game-text      a run of words from the game's own text, or many names of its staff roll (hashes in
                 tools/data/oss_game_text_hashes.txt)
  personal       home folders, personal checkout paths and email addresses
  private-terms  the words of --private-terms, or of the environment variable AOM_PRIVATE_TERMS (one per line)
  secrets        gitleaks
  mips           more than 3 MIPS instructions in a row
  links          a link, a mentioned repository path, or a file a Python script imports or opens, that the tree does
                 not hold
  size           a file over 2 MiB

A rule that could not run prints UNMEASURED and the check fails. --skip names a rule left out on purpose; the verdict
says so. Exit code: 0 clean, 1 findings, 2 a rule is unmeasured (whatever the others found), 3 wrong use.
"""
import argparse
import collections
import functools
import hashlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import urllib.request
import zipfile
import zlib

RULES = ('unlisted', 'formats', 'raw-tables', 'game-text', 'personal', 'private-terms', 'secrets', 'mips', 'links',
         'size')
ALLOWLIST = 'tools/data/oss_allowlist.txt'
TEXT_HASHES = 'tools/data/oss_game_text_hashes.txt'
SIZE_LIMIT = 2 * 1024 * 1024

GITLEAKS_VERSION = '8.30.1'
GITLEAKS_ASSETS = {
    'win32': ('windows_x64.zip', 'd29144deff3a68aa93ced33dddf84b7fdc26070add4aa0f4513094c8332afc4e'),
    'linux': ('linux_x64.tar.gz', '551f6fc83ea457d62a0d98237cbad105af8d557003051f41f3e7ca7b3f2470eb'),
}


class Unmeasured(Exception):
    pass


# ---------------------------------------------------------------- the allowlist

def glob_regex(glob):
    out = ''
    i = 0
    while i < len(glob):
        if glob.startswith('**/', i):
            out += '(?:.*/)?'
            i += 3
        elif glob.startswith('**', i):
            out += '.*'
            i += 2
        elif glob[i] == '*':
            out += '[^/]*'
            i += 1
        else:
            out += re.escape(glob[i])
            i += 1
    return re.compile(out + r'\Z')


class Allowlist:
    def __init__(self, text):
        self.include, self.exclude, self.excepted = [], [], collections.defaultdict(list)
        self.overlay = {}
        self.include_globs = []
        for number, line in enumerate(text.splitlines(), 1):
            line = re.split(r'\s{2,}#', line)[0].strip()
            if not line or line.startswith('#'):
                continue
            kind, _, rest = line.partition(' ')
            rest = rest.strip()
            if kind == '+' and rest:
                self.include.append(glob_regex(rest))
                self.include_globs.append(rest)
            elif kind == '-' and rest:
                self.exclude.append(glob_regex(rest))
            elif kind in ('@', '@?') and rest:
                self.overlay[rest] = kind == '@'
            elif kind == '=' and rest.split(' ')[0] in RULES and ' ' in rest:
                rule, glob = rest.split(None, 1)
                self.excepted[rule].append(glob_regex(glob))
            else:
                raise ValueError('%s line %d: cannot read %r' % (ALLOWLIST, number, line))
        if not self.include:
            raise ValueError('%s lists nothing' % ALLOWLIST)

    def exports(self, path):
        """Is this tracked file of the private repository public (the overlay aside)?"""
        return any(r.match(path) for r in self.include) and not any(r.match(path) for r in self.exclude)

    def holds(self, path):
        return path in self.overlay or self.exports(path)

    def skips(self, rule, path):
        return any(r.match(path) for r in self.excepted[rule])


# ---------------------------------------------------------------- the tree

def git(tree, *args):
    return subprocess.run(['git', '-c', 'core.quotepath=off', '-C', tree] + list(args), stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, check=True).stdout.decode('utf-8', 'surrogateescape')


class Tree:
    def __init__(self, root):
        self.root = os.path.abspath(root)
        self.submodules = []
        if os.path.exists(os.path.join(self.root, '.git')):
            self.files = []
            for entry in git(self.root, 'ls-files', '-s', '-z').split('\0'):
                if entry:
                    meta, path = entry.split('\t', 1)
                    (self.submodules if meta.startswith('160000') else self.files).append(path)
            self.files += [p for p in git(self.root, 'ls-files', '-o', '--exclude-standard', '-z').split('\0') if p]
        else:
            self.files = []
            for folder, _, names in os.walk(self.root):
                for name in names:
                    self.files.append(os.path.relpath(os.path.join(folder, name), self.root).replace(os.sep, '/'))
        self.files = sorted(set(self.files))
        self.folders = set()
        for path in self.files + self.submodules:
            while '/' in path:
                path = path.rsplit('/', 1)[0]
                self.folders.add(path)
        self.known = set(self.files) | self.folders | set(self.submodules)
        self._texts = {}

    def read(self, path):
        with open(os.path.join(self.root, path), 'rb') as f:
            return f.read()

    def text(self, path):
        """The file as text, or None for a binary one."""
        if path not in self._texts:
            data = self.read(path)
            self._texts[path] = None if b'\0' in data[:8192] else data.decode('utf-8', 'replace')
        return self._texts[path]


class Report:
    def __init__(self):
        self.findings = collections.defaultdict(list)   # rule -> (kind, path, line, detail)
        self.unmeasured = {}
        self.seconds = {}

    def add(self, rule, kind, path, line, detail):
        self.findings[rule].append((kind, path, line, detail))


def line_of(text, offset):
    return text.count('\n', 0, offset) + 1


# ---------------------------------------------------------------- rules

def check_unlisted(tree, allow, report, options):
    for path in tree.files:
        if not allow.holds(path):
            report.add('unlisted', 'path', path, 0, 'not in the allowlist')
    for path, required in allow.overlay.items():
        if required and path not in tree.known:
            report.add('unlisted', 'missing', path, 0, 'a public root file that is not written yet')
    declared = {}
    if '.gitmodules' in tree.known:
        text = tree.text('.gitmodules') or ''
        for block in re.split(r'(?m)^\[submodule', text)[1:]:
            path, url = (re.search(r'(?m)^\s*%s\s*=\s*(\S+)' % key, block) for key in ('path', 'url'))
            if path:
                declared[path.group(1)] = url.group(1) if url else ''
    for path in tree.submodules:
        if not allow.holds(path):
            report.add('unlisted', 'path', path, 0, 'a submodule that is not in the allowlist')
        if not declared.get(path, '').startswith('https://'):
            report.add('unlisted', 'submodule', path, 0, 'no https address in .gitmodules')


GAME_EXTENSIONS = set(('elf bin cap iso img xff xff2 nmo nto npe anb clb skb bd hd vag vab tm2 tim2 p2c p2o p2s ctxr '
                       'cmdl weightinfo psarc irx obj dat bak db sqlite keystore jks').split())
GAME_MAGIC = (
    (b'\x7fELF', 'ELF program'), (b'xff2', 'xff2 group'), (b'xff\0', 'game asset (xff)'), (b'XFF', 'XFF module'),
    (b'TIM2', 'TIM2 texture'), (b'PS2O', 'PS2O model'), (b'MODL', 'PS3 model'), (b'\x02\0\0\xff\0', 'PS3 texture'),
    (b'VAGp', 'VAG sound'), (b'pGAV', 'VAG sound'), (b'IECSsreV', 'SCEI sound bank'), (b'PSAR', 'PS3 archive'),
    (b'\x3e\xbe\x7b\0', 'particle file (npe)'), (b'SDCP', 'memory capture'), (b'SQLite format 3', 'database'),
)
TABLE_LIMIT = 1024
NOT_NUMBERS = {ord(c): None for c in '0123456789abcdefABCDEFxXuUlL.,-+{}() \t\r;'}
ENCODED = re.compile(r'(?:\\x[0-9a-fA-F]{2}){1024,}|(?<![A-Za-z0-9+/])[A-Za-z0-9+/]{4096,}')


def looks_random(data):
    """Encrypted bytes do not compress, in any part of the file. Too short to tell counts as not random."""
    block = 1 << 20
    return len(data) >= 1024 and all(len(zlib.compress(data[i:i + block], 1)) >= len(data[i:i + block])
                                     for i in range(0, len(data), block))


def check_formats(tree, allow, report, options):
    for path in tree.files:
        data = tree.read(path)
        if allow.skips('formats', path):
            if not looks_random(data):
                report.add('formats', 'plain', path, 0, 'listed as encrypted, and its bytes are not random')
            continue
        name = path.rsplit('/', 1)[-1]
        extension = name.rsplit('.', 1)[-1].lower() if '.' in name else ''
        magic = next((what for start, what in GAME_MAGIC if data.startswith(start)), None)
        if magic is None and data[0x8001:0x8006] == b'CD001':
            magic = 'disc image'
        if magic:
            report.add('formats', 'magic', path, 0, magic)
        elif extension in GAME_EXTENSIONS:
            report.add('formats', 'extension', path, 0, '.' + extension)


def check_raw_tables(tree, allow, report, options):
    for path in tree.files:
        text = None if allow.skips('raw-tables', path) else tree.text(path)
        if text is None:
            continue
        numbers = first = 0
        for number, line in enumerate(text.split('\n'), 1):
            line = line.split('//')[0]
            if line.count(',') >= 4 and not line.translate(NOT_NUMBERS):
                numbers += line.count(',')
                first = first or number
        if numbers >= TABLE_LIMIT:
            report.add('raw-tables', 'numbers', path, first, '%d numbers' % numbers)
        found = ENCODED.search(text)
        if found:
            report.add('raw-tables', 'encoded', path, line_of(text, found.start()), 'a long run of encoded bytes')


WORD = re.compile(r"[^\W_]+")
CJK = re.compile(r'[\u3040-\u30ff\u3400-\u9fff\uff66-\uff9f]+')
WORDS, CHARS, NAMES = 6, 12, 8
# Between two words of one sentence: quotes, comment marks and escapes of line breaks, never code.
BREAKS = re.compile(r'\\[nrt]|\{[A-Z_]+\}')


def shingles(text):
    """(hash, offset) of every run of WORDS words, none with a digit in it, and of CHARS Japanese characters."""
    text = BREAKS.sub(lambda m: ' ' * len(m.group(0)), text)
    run = []
    for m in WORD.finditer(text):
        word = m.group(0)
        if not word.isalpha():
            run = []
            continue
        run.append((word, m.start()))
        if len(run) >= WORDS:
            run = run[-WORDS:]
            key = ' '.join([w for w, _ in run]).lower()
            yield hashlib.blake2b(key.encode(), digest_size=8).hexdigest(), run[0][1]
    chars = [(c, m.start() + i) for m in CJK.finditer(text) for i, c in enumerate(m.group(0))]
    for i in range(len(chars) - CHARS + 1):
        key = ''.join(c for c, _ in chars[i:i + CHARS])
        yield hashlib.blake2b(key.encode(), digest_size=8).hexdigest(), chars[i][1]


def name_pairs(text):
    """(hash, offset) of every two capitalised words in a row, a "_" or a space between them."""
    for m in re.finditer(r'(?<![^\W_])(?=([^\W\d_]+)[ _]([^\W\d_]+))', text):
        if m.group(1)[0].isupper() and m.group(2)[0].isupper():
            yield hashlib.blake2b(('%s %s' % m.groups()).lower().encode(), digest_size=8).hexdigest(), m.start()


def check_game_text(tree, allow, report, options):
    source = os.path.join(options.data_root, TEXT_HASHES)
    if not os.path.exists(source):
        raise Unmeasured('%s is missing' % TEXT_HASHES)
    with open(source, encoding='ascii') as f:
        hashes = {line.strip() for line in f if line.strip() and not line.startswith('#')}
    if len(hashes) < options.min_text_hashes:
        raise Unmeasured('%s holds %d hashes, too few to be the game text' % (TEXT_HASHES, len(hashes)))
    for path in tree.files:
        if path == TEXT_HASHES or allow.skips('game-text', path):
            continue
        text = tree.text(path)
        if text is None:
            continue
        hits = [offset for value, offset in shingles(text) if value in hashes]
        if hits:
            line = line_of(text, hits[0])
            report.add('game-text', 'text', path, line, '%d runs of the game\'s words' % len(hits))
        hits = {value: offset for value, offset in name_pairs(text) if value in hashes}
        if len(hits) >= NAMES:
            report.add('game-text', 'staff', path, line_of(text, min(hits.values())), '%d names of the staff roll' % len(hits))


PERSONAL = (
    ('home', re.compile(r'(?i)(?:\b[a-z]:|/mnt/[a-z]|(?<![\w.])/[a-z])[\\/]+Users[\\/]+(?!public\b|default\b|you\b|name\b|'
                        r'user\b|me\b)[\w.-]+')),
    ('home', re.compile(r'(?<![\w.])/home/(?!user\b|runner\b|you\b|name\b)[\w.-]+')),
    ('checkout', re.compile(r'(?i)\bDocuments[\\/]+(?:dev|isos)\b')),
    ('email', re.compile(r'\b[\w.+-]+@(?:[A-Za-z0-9][\w-]*\.)+[A-Za-z]{2,}\b')),
)
PUBLIC_EMAIL = re.compile(r'(?i)(?:@users\.noreply\.github\.com|^noreply@|@example\.(?:com|org|net)|^git@github\.com)$|'
                          r'^noreply@|\.(?:png|webp|jpg|svg|service)$')


def check_personal(tree, allow, report, options):
    for path in tree.files:
        text = None if allow.skips('personal', path) else tree.text(path)
        if text is None:
            continue
        for kind, pattern in PERSONAL:
            for m in pattern.finditer(text):
                if kind != 'email' or not PUBLIC_EMAIL.search(m.group(0)):
                    report.add('personal', kind, path, line_of(text, m.start()), m.group(0))


def check_private_terms(tree, allow, report, options):
    if options.private_terms:
        with open(options.private_terms, encoding='utf-8') as f:
            source = f.read()
    else:
        source = os.environ.get('AOM_PRIVATE_TERMS', '')
    terms = [t.strip().lower() for t in source.splitlines() if t.strip() and not t.startswith('#')]
    if not terms:
        raise Unmeasured('no --private-terms file and no AOM_PRIVATE_TERMS')
    encoded = [(t, [t.encode(), t.encode('utf-16-le')]) for t in terms]
    for path in tree.files:
        data = tree.read(path).lower()
        for term, forms in encoded:
            at = [data.find(form) for form in forms]
            at = [a for a in at if a >= 0]
            if at or term in path.lower():
                line = data.count(b'\n', 0, min(at)) + 1 if at else 0
                report.add('private-terms', 'term', path, line, '%dx %s' % (max(data.count(f) for f in forms), term))


def check_secrets(tree, allow, report, options):
    exe = options.gitleaks or shutil.which('gitleaks')
    if not exe or not os.path.exists(exe):
        raise Unmeasured('no gitleaks (--gitleaks EXE, or --fetch-gitleaks DIR to get it)')
    with tempfile.TemporaryDirectory() as folder:
        out = os.path.join(folder, 'gitleaks.json')
        run = subprocess.run([exe, 'dir', tree.root, '--no-banner', '--redact', '--exit-code', '9', '--report-format',
                              'json', '--report-path', out], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if run.returncode not in (0, 9) or not os.path.exists(out):
            raise Unmeasured('gitleaks exit code %d: %s' % (run.returncode, run.stdout.decode('utf-8', 'replace')[-300:]))
        with open(out, encoding='utf-8') as f:
            leaks = json.load(f) or []
    if (run.returncode == 9) != bool(leaks):
        raise Unmeasured('gitleaks exit code and report disagree')
    for leak in leaks:
        path = os.path.relpath(leak['File'], tree.root).replace(os.sep, '/')
        report.add('secrets', leak['RuleID'], path, leak['StartLine'], leak['Description'])


REGISTER = r'\$?(?:zero|at|v[01]|a[0-3]|t[0-9]|s[0-8]|k[01]|gp|sp|fp|ra|f[0-3]?[0-9]|vf[0-9]{1,2}|vi[0-9]{1,2})\b'
MNEMONIC = re.compile(
    r'l[bhwdq]u?|lwu|l[wd][lr]|s[bhwdq]|s[wd][lr]|lwc1|swc1|[ls]qc2|lui|li|la|d?addi?u?|d?subu?|andi?|xori?|ori?|nor|'
    r'slti?u?|d?s[lr][la]v?(?:32)?|multu?1?|divu?1?|mf(?:hi|lo)1?|mt(?:hi|lo)1?|mov[nz]|move|negu?|not|b(?:eq|ne)z?l?|'
    r'b[lg][te]z(?:al)?l?|jr|jalr|[cq]?[mc][tf]c[012](?:\.n?i)?|(?:add|sub|mul|div|abs|neg|mov|sqrt|madda?|msuba?|adda|suba|'
    r'mula|cvt|c)\.\w+(?:\.\w+)?|v(?:add|sub|mul|madd|msub|opm|max|mini|move|mr32|nop|sqrt|rsqrt|div|waitq|ftoi|itof|clip|abs|'
    r'lq|sq|mtir|mfir|iadd|isub|iand|ior|ilw|isw|callms)[a-z0-9]*(?:\.[a-z]+)?|'
    r'p(?:add|sub|and|x?or|nor|ext|pac|cpy|mf|mt|sll|srl|sra|cgt|ceq|max|min|int|rev|exc|rot|mul|madd|div|lzcw)[a-z0-9]*')
OPERATION = re.compile(r'(?<![\w.])([a-z][a-z0-9.]*)[ \t]+' + REGISTER + r'(?=\s*(?:,|\(|$|;|`|\)))')
JUMP = re.compile(r'(?<![\w.])(?:jal?[ \t]+0x[0-9a-fA-F]{5,}|nop\b(?!\w)|syscall\b(?=\s*$))')
is_mnemonic = functools.lru_cache(None)(lambda word: MNEMONIC.fullmatch(word) is not None)


def instructions(line):
    return sum(is_mnemonic(m.group(1)) for m in OPERATION.finditer(line)) + len(JUMP.findall(line))


MIPS_RUN = 3


def check_mips(tree, allow, report, options):
    for path in tree.files:
        text = None if allow.skips('mips', path) else tree.text(path)
        if text is None:
            continue
        # Runs of commented lines, and runs of lines that each hold a statement with its instruction beside it.
        runs = {'listing': [], 'beside code': []}
        run = start = 0
        listing = False
        for number, line in enumerate(text.split('\n') + [''], 1):
            found = instructions(line) if len(line) < 5000 else 0
            if found:
                start = start if run else number
                run += found
                listing = listing or not re.match(r'\s*[^\s/*#-].*?//', line)
                continue
            if run > MIPS_RUN:
                runs['listing' if listing else 'beside code'].append((run, start))
            run, listing = 0, False
        for kind, found in runs.items():
            if found:
                longest = max(r for r, _ in found)
                if kind == 'listing':
                    kind += ' over 10' if longest > 10 else ' 4 to 10'
                report.add('mips', kind, path, found[0][1], '%d instructions in %d runs, the longest %d'
                           % (sum(r for r, _ in found), len(found), longest))


MARKDOWN_LINK = re.compile(r'\]\(\s*<?([^)\s>]+)>?[^)]*\)|(?:href|src)="([^"]+)"|^\[[^\]]+\]:\s*(\S+)', re.M)
SNIPPET = re.compile(r'^\s*--8<--\s+"([^":]+)', re.M)
MENTION = re.compile(r'(?<![\w./\\$}>-])((?:src|tools|docs|docs_site|tests|mods|mods_examples|mods_sdk|cmake|packaging|'
                     r'third_party|scratch|pine|\.github|\.claude)/[\w./+-]*\.[A-Za-z][A-Za-z0-9_]*)(?![\w*{<-])')
# A path put together in a script, one string for each folder. After another named folder it is a part of a longer path.
JOINED = re.compile(r'''(?<!\w['"], )(?<!\w['"],)['"](src|tools|docs|tests|mods_sdk|mods_examples)['"]((?:\s*,\s*['"][\w.-]+['"])+)''')
IMPORT = re.compile(r'^[ \t]*(?:from[ \t]+(\w+)[\w.]*[ \t]+import\b|import[ \t]+(\w+(?:[ \t]*,[ \t]*\w+)*)[ \t]*'
                    r'(?:#.*|;.*|as \w+.*|\.[\w.]+.*)?$)', re.M)
THIRD_PARTY_MODULES = set('PIL numpy scipy cv2 bpy bmesh mathutils bpy_extras addon_utils capstone moderngl glfw '
                          'gpu gpu_extras xxhash mkdocs material fontTools psutil OpenGL sdl2 pygltflib Crypto '
                          'cryptography'.split())


def normal(path):
    return os.path.normpath(path).replace(os.sep, '/')


def check_links(tree, allow, report, options):
    populated = {s: os.path.isdir(os.path.join(tree.root, s)) and bool(os.listdir(os.path.join(tree.root, s)))
                 for s in tree.submodules}
    unread = set()
    modules = {p.rsplit('/', 1)[-1] for p in tree.folders} | {p.rsplit('/', 1)[-1][:-3] for p in tree.files if p.endswith('.py')}

    def there(target):
        target = normal(target)
        for submodule, filled in populated.items():
            if target.startswith(submodule + '/'):
                if not filled:
                    unread.add(submodule)
                    return True
                return os.path.exists(os.path.join(tree.root, target))
        # A made-up path in an example, or a path inside a mod's own folder.
        return target in tree.known or target == '.' or target.endswith('/x.md') or any(
            m + '/' + target in tree.known for m in mods)

    mods = [p.rsplit('/', 1)[0] for p in tree.files if p.endswith('/mod.json')]
    for path in tree.files:
        text = None if allow.skips('links', path) or path == ALLOWLIST else tree.text(path)
        if text is None:
            continue
        folder = path.rsplit('/', 1)[0] if '/' in path else '.'
        if path.endswith(('.md', '.html')):
            # A code block shows text, it does not link.
            prose = re.sub(r'(?ms)^(\s*)(```|~~~).*?^\1\2|`[^`\n]*`', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text)
            for m in MARKDOWN_LINK.finditer(prose):
                target = (m.group(1) or m.group(2) or m.group(3)).split('#')[0].split('?')[0]
                if not target or re.match(r'[a-z][a-z+.-]*:|//|[{$]', target) or '{{' in target or '{%' in target:
                    continue
                bases = [folder]
                if target.startswith('/'):
                    target, bases = target.lstrip('/'), ['.', 'docs_site/docs']
                if path.startswith('docs_site/') and path.endswith('.html'):
                    bases.append('docs_site/docs')
                if not any(there(b + '/' + target) for b in bases):
                    report.add('links', 'link', path, line_of(text, m.start()), target)
            for m in SNIPPET.finditer(text):
                if not any(there(b + '/' + m.group(1)) for b in ('.', 'docs_site', 'docs_site/docs')):
                    report.add('links', 'link', path, line_of(text, m.start()), 'snippet ' + m.group(1))
        for m in MENTION.finditer(text):
            target = m.group(1)
            if not any(there(b + '/' + target) for b in ('.', folder, 'docs_site', 'docs_site/docs')):
                report.add('links', 'mention', path, line_of(text, m.start()), target)
        if path.endswith('.py'):
            for m in JOINED.finditer(text):
                target = '/'.join([m.group(1)] + re.findall(r'[\w.-]+', m.group(2)))
                if re.search(r'\.[A-Za-z]\w*$', target) and not there(target):
                    report.add('links', 'load', path, line_of(text, m.start()), target)
            for m in IMPORT.finditer(text):
                for name in re.split(r'\s*,\s*', m.group(1) or m.group(2)):
                    if name in sys.stdlib_module_names or name in THIRD_PARTY_MODULES or name == '__future__':
                        continue
                    if name not in modules:
                        report.add('links', 'import', path, line_of(text, m.start()), name)
    if unread:
        raise Unmeasured('links into %s: the submodule is not checked out' % ', '.join(sorted(unread)))


def check_size(tree, allow, report, options):
    for path in tree.files:
        size = os.path.getsize(os.path.join(tree.root, path))
        if size > SIZE_LIMIT and not allow.skips('size', path):
            report.add('size', 'large', path, 0, '%.1f MiB' % (size / 1048576))


CHECKS = dict(zip(RULES, (check_unlisted, check_formats, check_raw_tables, check_game_text, check_personal, check_private_terms,
                          check_secrets, check_mips, check_links, check_size)))


def run_checks(root, options):
    report = Report()
    tree = Tree(root)
    if not tree.files:
        raise ValueError('%s holds no files' % root)
    with open(os.path.join(options.data_root, ALLOWLIST), encoding='utf-8') as f:
        allow = Allowlist(f.read())
    for rule in RULES:
        if rule in options.skip:
            continue
        began = time.monotonic()
        try:
            CHECKS[rule](tree, allow, report, options)
        except Unmeasured as why:
            report.unmeasured[rule] = str(why)
        except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
            report.unmeasured[rule] = '%s: %s' % (type(error).__name__, error)
        report.seconds[rule] = time.monotonic() - began
        if options.progress:
            print('%s: %.0f s' % (rule, report.seconds[rule]), file=sys.stderr, flush=True)
    return tree, report


def print_report(tree, report, options):
    for rule in RULES:
        found = report.findings[rule]
        state = 'SKIPPED' if rule in options.skip else 'UNMEASURED' if rule in report.unmeasured else \
            'FAIL' if found else 'ok'
        print('%-14s %-10s %5d findings in %4d files' % (rule, state, len(found), len({f[1] for f in found})))
        if rule in report.unmeasured:
            print('    ' + report.unmeasured[rule])
        kinds = collections.defaultdict(list)
        for finding in found:
            kinds[finding[0]].append(finding)
        for kind, entries in sorted(kinds.items()):
            print('    %s: %d in %d files' % (kind, len(entries), len({e[1] for e in entries})))
            for _, path, line, detail in entries[:options.show]:
                print('        %s%s  %s' % (path, ':%d' % line if line else '', detail))
    if options.tsv:
        with open(options.tsv, 'w', encoding='utf-8', newline='\n') as f:
            f.write('rule\tkind\tpath\tline\tdetail\n')
            for rule in RULES:
                for kind, path, line, detail in report.findings[rule]:
                    f.write('%s\t%s\t%s\t%d\t%s\n' % (rule, kind, path, line, re.sub(r'\s+', ' ', detail)))
    failed = [r for r in RULES if report.findings[r]]
    verdict = 'UNMEASURED: ' + ', '.join(report.unmeasured) if report.unmeasured else 'FAIL' if failed else 'PASS'
    if report.unmeasured and failed:
        verdict += '; FAIL: ' + ', '.join(failed)
    if options.skip:
        verdict += ' (skipped: %s)' % ', '.join(options.skip)
    print('%d files, %d submodules. %s' % (len(tree.files), len(tree.submodules), verdict))
    return 2 if report.unmeasured else 1 if failed else 0


# ---------------------------------------------------------------- the game text hashes

TEXT_SOURCES = ('text_sprites_retail_2026_10_23', 'subtitles_ja_aligned_2026_10_23', 'text_ja_hints_menus_2026_10_23')
STAFF_ROLL = 'text_staff_roll_retail_2026_10_25.json'
TEXT_KEYS = ('text', 'en', 'ja', 'ja_preview_original')


def strings_of(value, key=None):
    if isinstance(value, dict):
        for k, v in value.items():
            if not (k == 'ja' and value.get('source') == 'translated'):   # the port's own translation
                yield from strings_of(v, k)
    elif isinstance(value, list):
        for v in value:
            yield from strings_of(v, key)
    elif isinstance(value, str) and key in TEXT_KEYS:
        yield value


def write_text_hashes(source):
    """From the private repository's transcriptions of the disc's text; only the hashes are public."""
    hashes = set()
    for name in TEXT_SOURCES:
        with open(os.path.join(source, 'docs/reference', name + '.json'), encoding='utf-8') as f:
            data = json.load(f)
        before = len(hashes)
        for text in strings_of(data):
            hashes.update(value for value, _ in shingles(text))
        print('%s: %d hashes' % (name, len(hashes) - before))
    with open(os.path.join(source, 'docs/reference', STAFF_ROLL), encoding='utf-8') as f:
        roll = json.load(f)
    before = len(hashes)
    for entry in roll['entries']:
        hashes.update(value for value, _ in name_pairs(entry['raw']))
    print('%s: %d hashes' % (STAFF_ROLL, len(hashes) - before))
    with open(TEXT_HASHES, 'w', encoding='ascii', newline='\n') as f:
        f.write('# Hashes of the runs of %d words and of %d Japanese characters in the text on the disc,\n'
                '# and of its staff roll\'s names.\n' % (WORDS, CHARS))
        f.write('# Written by tools/check_oss_snapshot.py --write-text-hashes.\n')
        f.writelines(h + '\n' for h in sorted(hashes))
    print('%s: %d hashes' % (TEXT_HASHES, len(hashes)))


# ---------------------------------------------------------------- gitleaks

def fetch_gitleaks(folder):
    asset, digest = GITLEAKS_ASSETS[sys.platform]
    url = 'https://github.com/gitleaks/gitleaks/releases/download/v%s/gitleaks_%s_%s' % (
        GITLEAKS_VERSION, GITLEAKS_VERSION, asset)
    with urllib.request.urlopen(url, timeout=120) as response:
        data = response.read()
    if hashlib.sha256(data).hexdigest() != digest:
        sys.exit('gitleaks: the SHA-256 of %s is not the pinned one; nothing was unpacked' % url)
    name = 'gitleaks.exe' if sys.platform == 'win32' else 'gitleaks'
    os.makedirs(folder, exist_ok=True)
    out = os.path.join(folder, name)
    if asset.endswith('.zip'):
        program = zipfile.ZipFile(io.BytesIO(data)).read(name)
    else:
        program = tarfile.open(fileobj=io.BytesIO(data)).extractfile(name).read()
    with open(out, 'wb') as f:
        f.write(program)
    os.chmod(out, 0o755)
    print(out)


# ---------------------------------------------------------------- the self-test

def selftest(options):
    """Each rule on a clean tree and on one planted case at a time. The cases are put together here, so that this file
    does not hold any of them."""
    account = 'some' + 'body'
    instructions = ['lw v0,0x10(a0)', 'addiu v0,v0,0x1', 'sw v0,0x10(a0)', 'jr ra']
    secret = 'token = "ghp' + '_' + hashlib.sha256(b'aom selftest').hexdigest()[:36] + '"\n'
    sentence = 'the brave clerk filed seven green forms before lunch'
    japanese = '\u3042\u3044\u3046\u3048\u304a\u304b\u304d\u304f\u3051\u3053\u3055\u3057\u3059'
    table = ('0x12, ' * 16 + '// +0\n') * (TABLE_LIMIT // 16)
    staff = ['Ab%s Cd%s' % (c, c) for c in 'abcdefgh']
    PACK = 'tools/data/gameover/' + 'game_over_bg_x.bin'
    TEXT = 'tools/data/text/' + 'mul.bin'
    ok, header = 'src/' + 'ok.h', 'src/' + 'a.h'
    # (rule, kind, path, contents, must it fire[, a mod folder that has tests/route.json])
    cases = [
        ('unlisted', 'path', 'notes.txt', 'hello\n', True),
        ('unlisted', 'path', 'mods_examples/fox_import/' + 'main.lua', 'x = 1\n', True),
        ('unlisted', 'missing', None, 'LICENSE', True),
        ('unlisted', 'submodule', '.gitmodules', '[submodule "m"]\n\tpath = src/m\n\turl = ../m\n', True),
        ('formats', 'extension', 'src/' + 'a.nmo', 'nothing', True),
        ('formats', 'plain', PACK, b'picture ' * 20000, True),
        ('formats', 'plain', PACK, os.urandom(200000), False),
        ('formats', 'plain', TEXT, b'#aom-text-pack 1\nlang\tmul\n' + b'M\tline\ttext\n' * 200, True),
        ('formats', 'plain', TEXT, os.urandom(900), True),
        ('formats', 'plain', TEXT, os.urandom(1925), False),
        ('unlisted', 'path', 'tools/data/text/' + 'mul.txt', 'M\tline\ttext\n', True),
        ('raw-tables', 'numbers', header, 'const unsigned char k[] = {\n' + table + '};\n', True),
        ('raw-tables', 'encoded', header, 'const char* k = "' + 'QUJD' * 1200 + '";\n', True),
        ('raw-tables', 'numbers', header, 'const float k[] = {0x12, 0x13, 0x14};\n', False),
        ('game-text', 'text', header, '// The brave clerk\n// filed "seven\\ngreen" forms.\n', True),
        ('game-text', 'text', header, '// ' + japanese + '\n', True),
        ('game-text', 'text', header, '// The brave clerk filed nothing.\n', False),
        ('game-text', 'staff', header, '\n'.join(staff).replace(' ', '_'), True),
        ('game-text', 'staff', header, '\n'.join(staff[:5]), False),
        ('personal', 'home', header, '// C:' + '\\Users\\' + account + '\\x\n', True),
        ('personal', 'home', header, '// "C:' + '\\\\Users\\\\' + account + '\\\\x"\n', True),
        ('personal', 'home', header, '// /c' + '/Users/' + account + '/x\n', True),
        ('personal', 'home', header, '// /home' + '/' + account + '/x\n', True),
        ('personal', 'checkout', header, '// ~/Documents' + '/dev/x\n', True),
        ('personal', 'email', header, '// ' + account + '@' + 'mail.net\n', True),
        ('personal', 'email', header, '// 1+a@users.noreply.github.com\n', False),
        ('private-terms', 'term', header, '// by Zebra' + 'Quux\n', True),
        ('private-terms', 'term', header, ('by Zebra' + 'Quux').encode('utf-16-le'), True),
        ('secrets', None, 'src/' + 'a.py', secret, True),
        ('mips', 'listing 4 to 10', header, ''.join('// 0x40101010: %s\n' % i for i in instructions), True),
        ('mips', 'listing 4 to 10', header, '// ' + '; '.join(instructions) + '\n', True),
        ('mips', 'listing over 10', header, ''.join('// %s\n' % i for i in instructions * 3), True),
        ('mips', 'listing 4 to 10', header, ''.join('// %s\n' % i for i in instructions[:3]), False),
        ('mips', 'beside code', header, ''.join('f();  // %s\n' % i for i in instructions), True),
        ('links', 'link', 'docs/online_protocol.md', '[a](missing.md)\n', True),
        ('links', 'link', 'docs/online_protocol.md', '[a](../' + ok + '#L1) [b](https://example.com/x.md)\n', False),
        ('links', 'link', 'docs_site/docs/' + 'a.md', '--8<-- "tests/mods/' + 'gone/main.lua:part"\n', True),
        ('links', 'mention', header, '// see docs/' + 'gone.md\n', True),
        ('links', 'mention', header, '// see ' + ok + ' and https://example.com/docs/x.md\n', False),
        ('links', 'import', 'tools/import_gltf.py', 'import os\nfrom gone' + '_module import x\n', True),
        ('links', 'load', 'tools/import_gltf.py', "p = join(ROOT, 'tools" + "', 'gone.py')\n", True),
        ('links', 'load', 'tools/import_gltf.py', "p = join(ROOT, '..', 'docs" + "', 'gone.md')\n", True),
        ('links', 'load', 'tools/import_gltf.py', "p = join(deps, 'bgfx', 'src" + "', 'gone.sh')\n", False),
        ('links', 'mention', header, '// see docs_site/' + 'docs/x.md\n', False),
        ('links', 'mention', header, '// see tests/' + 'route.json\n', True),
        ('links', 'mention', header, '// see tests/' + 'route.json\n', False, 'mods_examples/a'),
        ('size', 'large', header, '\n' * (SIZE_LIMIT + 1), True),
    ]
    cases += [('formats', 'magic', 'src/' + 'a.txt', start + b'\1' * 64, True) for start, _ in GAME_MAGIC]
    cases.append(('formats', 'magic', 'src/' + 'a.txt', b'\1' * 0x8001 + b'CD001', True))
    failures = 0
    with tempfile.TemporaryDirectory(prefix='aom_oss_selftest_') as work:
        with open(os.path.join(options.data_root, ALLOWLIST), encoding='utf-8') as f:
            allow_text = f.read()
        data_root = os.path.join(work, 'data')
        os.makedirs(os.path.join(data_root, 'tools', 'data'))
        with open(os.path.join(data_root, ALLOWLIST), 'w', encoding='utf-8') as f:
            f.write(allow_text)
        with open(os.path.join(data_root, TEXT_HASHES), 'w', encoding='ascii') as f:
            f.writelines(v + '\n' for s in (sentence, japanese) for v, _ in shingles(s))
            f.writelines(v + '\n' for s in staff for v, _ in name_pairs(s))
        terms = os.path.join(work, 'terms.txt')
        with open(terms, 'w', encoding='utf-8') as f:
            f.write('# a comment\nzebra' + 'quux\n')
        inner = argparse.Namespace(data_root=data_root, gitleaks=options.gitleaks, private_terms=terms, skip=[],
                                   min_text_hashes=1, show=3, progress=False, tsv=None)

        def build(number, path=None, contents=None, drop=None, submodule=False, mod=None):
            root = os.path.join(work, 'tree%d' % number)
            files = {p: 'x\n' for p, required in Allowlist(allow_text).overlay.items() if required}
            files['src/' + 'ok.h'] = '#pragma once\n'
            files.pop(drop, None)
            if mod:
                files[mod + '/mod.json'] = files[mod + '/tests/route.json'] = '{}\n'
            if path:
                files[path] = contents
            for name, value in files.items():
                full = os.path.join(root, name)
                os.makedirs(os.path.dirname(full), exist_ok=True)
                with open(full, 'wb') as f:
                    f.write(value if isinstance(value, bytes) else value.encode('utf-8'))
            if submodule:
                git(root, 'init', '-q')
                git(root, '-c', 'core.autocrlf=false', 'add', '-A')
                git(root, 'update-index', '--add', '--cacheinfo', '160000,%s,src/m' % ('1' * 40))
            return root

        def expect(name, good, got):
            nonlocal failures
            failures += not good
            print('%-4s %s%s' % ('ok' if good else 'BAD', name, '' if good else '  got ' + got))

        def summary(report):
            return str({r: f for r, f in report.findings.items() if f}) + str(report.unmeasured)

        _, report = run_checks(build(0), inner)
        expect('a clean tree passes every rule', not any(report.findings.values()) and not report.unmeasured,
               summary(report))
        for number, (rule, kind, path, contents, fires, *mod) in enumerate(cases, 1):
            root = build(number, path, contents, contents if path is None else None, kind == 'submodule', *mod)
            # One gitleaks run takes a second, so it runs on its own cases only.
            _, report = run_checks(root, argparse.Namespace(**dict(vars(inner), skip=[] if rule == 'secrets' else
                                                                   ['secrets'])))
            found = [f for f in report.findings[rule] if kind in (None, f[0])]
            clean = not any(report.findings.values())
            label = '%s/%s %s' % (rule, kind or '*', 'fires' if fires else 'stays quiet')
            expect(label, not report.unmeasured and (bool(found) if fires else clean), summary(report))
        # A rule without its input.
        root = build(len(cases) + 1)
        for rule, change in (('secrets', {'gitleaks': os.path.join(work, 'none.exe')}), ('private-terms', {'private_terms': None}),
                             ('game-text', {'min_text_hashes': 1000})):
            changed = argparse.Namespace(**dict(vars(inner), **change))
            os.environ.pop('AOM_PRIVATE_TERMS', None)
            tree, report = run_checks(root, changed)
            sink, sys.stdout = sys.stdout, io.StringIO()
            try:
                code = print_report(tree, report, changed)
            finally:
                sys.stdout = sink
            expect('%s without its input is UNMEASURED, exit code 2' % rule, list(report.unmeasured) == [rule] and code == 2,
                   summary(report) + str(code))
        root = build(len(cases) + 2, 'docs/online_protocol.md', '[a](../src/m/' + 'a.png)\n', submodule=True)
        _, report = run_checks(root, inner)
        expect('a link into an empty submodule is UNMEASURED', 'links' in report.unmeasured, summary(report))
        for folder, _, names in os.walk(work):
            for name in names:
                os.chmod(os.path.join(folder, name), 0o666)   # git's objects are read-only, which stops Windows
    print('selftest: %s' % ('%d BAD' % failures if failures else 'all ok'))
    return 1 if failures else 0


def main():
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('tree', nargs='?', default=here)
    parser.add_argument('--gitleaks')
    parser.add_argument('--private-terms')
    parser.add_argument('--tsv')
    parser.add_argument('--show', type=int, default=5, help='findings printed per kind')
    parser.add_argument('--progress', action='store_true', help='the time of each rule, on stderr')
    parser.add_argument('--skip', action='append', default=[], choices=RULES)
    parser.add_argument('--selftest', action='store_true')
    parser.add_argument('--fetch-gitleaks', metavar='DIR')
    parser.add_argument('--write-text-hashes', metavar='SOURCE_TREE')
    options = parser.parse_args()
    options.data_root, options.min_text_hashes = here, 4000
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding='utf-8', errors='replace')
    if options.fetch_gitleaks:
        return fetch_gitleaks(options.fetch_gitleaks)
    if options.write_text_hashes:
        os.chdir(here)
        return write_text_hashes(options.write_text_hashes)
    if options.selftest:
        return selftest(options)
    if not os.path.isdir(options.tree):
        print('no folder %s' % options.tree)
        return 3
    tree, report = run_checks(options.tree, options)
    return print_report(tree, report, options)


if __name__ == '__main__':
    sys.exit(main())

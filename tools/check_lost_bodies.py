#!/usr/bin/env python3
"""Addresses that HAD a ported body at some earlier commit and have NONE now.

A duplicate-collapse campaign removes bodies by design, and a green build says nothing about
whether one of them was the LAST body for its address: the compiler only complains when something
still CALLS the removed function, and most of this tree is not emitted. So after any wave of
removals, the question "did we lose a port" has to be asked directly.

    python tools/check_lost_bodies.py <base-commit> [--all]

Reports every `0x…` that the base commit had a banner+body for and HEAD does not. Each hit is
either a real lost body (restore it) or an address whose banner was corrected to a different
number (fine — the body still exists, under the right address now).

MEASURED 2026-09-02 over 634 changed files and ~60 deliberate removals: 17 addresses flagged,
**zero real losses**, every one checked by hand. Most had a body under a DIFFERENT name -- a
collapse keeps the SURVIVOR's name, and the survivor's banner often carries a different address
than the one that was removed, so this tool cannot see the link. The rest were deliberate
fake-port removals, where the address is now honestly unported (0x402C1298's empty stub, and a
boss-script name sitting over a ray-intersection body at 0x401B5D40).

⇒ A hit here is a QUESTION, not a finding -- but it is the only question a green build cannot
answer, because the compiler complains about a removed body only when something still CALLS it,
and most of this tree is never emitted.

⚠ TWO BLIND SPOTS, both found by checking the tool's own output rather than trusting it:
  * the backward window must clear a LONG banner. bgm.h's bgmChkStandbyComplete banner lists all
    17 instructions, so its definition sits ~20 lines below the address line. A 20-line window
    reported it lost. Now 60.
  * a definition's parameter list SPANS LINES here often enough that a line-anchored regex is
    useless -- `int rayPolygonIntersect(uint8_t* outHit, const float* point0,` wraps. The DEFN
    pattern below is applied to the whole file with re.S, not per line. A single-line grep for
    the same thing reported 18 of 18 missing, including one visibly present two lines away.

⚠ THIRD BLIND SPOT, found 2026-09-02 and NOT fixed: the banner text must fit on ONE line.
`// Exact port of processSecondControllerCameraRotation / DB row FUN_40100af0` followed by
`// (PREVIEW GAMECORE 0x40100AF0..0x40100F08, ...)` on the NEXT line reads as a loss, because the
pattern requires `exact port of ... (` within a single line. Fixing it properly means scanning the
whole comment block and risks mis-attributing an address mentioned in prose to the body below, so
the caveat is cheaper than the fix -- but know that a hit can be this, and check the brace.

✅ SECOND BLIND SPOT, FIXED 2026-09-02: the address is not always the first thing after `(`.
Banners here read `(PREVIEW GAMECORE 0x40100AF0..)`, `(MANAGER retail 0x4021e338)` and
`(0x401B5D40, image 0x400C14B8)`. Anchoring the address to the paren missed all of those and
reported PRESENT bodies as lost. Widening it took the tool's coverage from 3246 addresses to
**5078** -- a 36% blind spot, on a check whose whole job is to notice absences. The identical
regex defect had already produced 10 phantom "unported" addresses in an earlier pass.

MEASURED 2026-09-25 (exit 0 none lost / 1 lost / 3 UNMEASURED): peak working set ~40 MB on
53c6a96f0; a base scan takes ~30 s (was ~300 s: one `git show` spawn per file). The old
per-file `git show rev:path` also failed SILENTLY with "Filename too long" from a deep cwd,
dropping 3 files and 15 addresses from the base (7604 for 7619). Back-test: two bodies deleted
from a 53c6a96f0 checkout (Sg2ModClose; FUN_40269ea0, whose parameter list holds a `;` inside a
block comment) are both reported LOST, exit 1.

⚠ Uses the same nearest-banner attribution as check_duplicate_ports.py, and for the same reason:
scanning FORWARD from a banner to the next definition maps N stacked banners onto ONE body, which
both invents duplicates and credits addresses with bodies they do not own. That direction bug was
found on 2026-09-02 after two agents independently reported most of a batch as detector noise.
"""
import bisect
import io
import os
import re
import subprocess
import sys
from collections import defaultdict

sys.stdout.reconfigure(encoding='utf-8', errors='replace')

# The address is NOT always the first thing after `(`. Banners in this tree read
# `(PREVIEW GAMECORE 0x40100AF0..)`, `(MANAGER retail 0x4021e338)`, `(0x401B5D40, image ...)`.
# Requiring it immediately after the paren missed those and reported PRESENT bodies as lost --
# the same regex defect once produced 10 phantom 'unported' addresses. Scan the whole
# parenthesised group and take the first 0x40xxxxxx in it instead.
# Banner phrasings measured in src/ 2026-09-03: 'Exact port of' 8458, 'Faithful port of' 38,
# 'FAITHFUL 1:1 RE' 17, 'Exact ports of' 10, 'EXACT <n>-insn RE' 4. The literal 'exact port of'
# missed ~69 banners, and at least one of them hid a genuine THIRD body for 0x402384f8.
BANNER = re.compile(
    r'(?:exact ports? (?:of|\()|faithful port of|faithful 1:1 re|exact \d+-insn re'
    r'|host equivalent of|pc replacement for)'
    r'[^(\n]*\(([^)\n]*)', re.I)
# ⭐ `host equivalent of` / `pc replacement for` ADDED 2026-09-04, and the omission was a real
# blind spot: a rule-4(a) host equivalent IS the body this tree has for that address, and CLAUDE.md
# sanctions it as the correct outcome for PS2 hardware -- but the census could not see one, so
# every such address read as having NO body. Measured: **7045 -> 7097 attributed, +52**, across 26
# files (sceCdRead 0x400326A0, iosPadTickProc 0x40005688, isysGetGroupSrhNext 0x40019F60 ...).
# Three were sampled and all three head real, disasm-cited bodies.
# 🛑 The fix is here, NOT in the banners. An agent that hit this correctly REFUSED to relabel two
# host equivalents "Exact port of" to satisfy the regex -- `platform_backend.h` carries an explicit
# BANNER CORRECTED note moving away from exactly that mislabelling. Pleasing a tool by writing
# false provenance is the worse trade.
ADDR_IN = re.compile(r'(0x40[0-9a-fA-F]{6})')
# The banner HEADLINE alone, without requiring a parenthesised group.
# ⚠ MUST list the same alternatives as BANNER. A first version omitted the `exact port (`
# form and so SKIPPED lines like `// Exact port (raw MIPS 0x400b0cd0).` -- which BANNER did
# match -- silently LOSING 7 attributions the old code had. Caught by diffing the attributed
# SET before and after, not by the totals: the count rose by 566 while 7 rows quietly moved.
#
# ⚠ MEASURED CAVEAT, 2026-09-05 -- a reported "move" can be an ARTEFACT, not a relocation.
# Both scanners keep ONE attribution per address in a dict, so for an address with bodies in two
# or three files the winner depends on ITERATION ORDER -- and scan_commit walks the git tree while
# scan_worktree uses os.walk, which are different orders. A clean relocation of ONE body was
# accompanied by SIX spurious "moved" lines (0x4011b938, 0x401373c8, 0x40161978, 0x40289148,
# 0x402acdd0, 0x402b3190), none of which the commit touched; every one is a pre-existing
# duplicate-address row. ⇒ Before believing a "move", check whether that address has more than one
# body (`check_duplicate_ports.py`, or grep the ADDRESS). ⚠ And note 0x40161978 is one of
# CLAUDE.md's confirmed GAMECORE/MANAGER collisions, so it is plausibly two REAL functions rather
# than a duplicate at all -- which this tool cannot distinguish either.
HEADLINE = re.compile(r'(?:exact ports? (?:of|\()|faithful port of|faithful 1:1 re'
                     r'|exact \d+-insn re|host equivalent of|pc replacement for)', re.I)
# ⚠ A banner phrase is not always a CLAIM. This tree writes de-claims and quotations in the same
# vocabulary -- `NOT a port of`, `The other port of`, `Body-less "Exact port of"`, `the banner
# claimed "Exact port of"`. Attributing those credits a body to an address its own comment is
# denying. 8 such lines exist; they are excluded here.
DENIAL = re.compile(r'\b(not a port|not the port|the other port|body-less|banner claimed|was bannered|de-claim|no longer|incorrectly|falsely)', re.I)
DEFN = re.compile(r'^[^\S\n]*(?:(?:inline|static|extern|constexpr|virtual)\s+)*'
                  r'(?:""\s+|"C"\s+)?(?:::)?[A-Za-z_][\w:<>,\s*&]*?\b([A-Za-z_]\w*)\s*'
                  r'\([^;{]*\)\s*(?:(?:const|noexcept|override|final)\s*)*\{')
# Same shape as DEFN, but matched over the WHOLE text with re.M, so a signature WRAPPED across
# lines is still found (an 8-parameter, nine-line signature was invisible before OR after a
# re-port, so dropping its banner never read as a loss). The parameter span is capped so the
# negated class cannot run away across unrelated code when a brace is missing.
DEFN_MULTI = re.compile(DEFN.pattern.replace(chr(92) + '([^;{]*' + chr(92) + ')',
# Cap raised 800 -> 4000 chars 2026-09-03: an 811-char parameter span in
# scr_condition_send_damage.h fell out of the census entirely. NOT widened past the ')'
# to allow a trailing comment before the '{' -- that was tried and REGRESSED the count
# 6077 -> 5956, because a greedy [^{] run swallows a declaration plus the next definition
# into ONE non-overlapping match, so several bodies vanish per match.
                                             chr(92) + '([^;{]{0,4000}' + chr(92) + ')'), re.M)


def _neutralize_semicolons_in_block_comments(text):
    """Replace ';' with ' ' INSIDE /* ... */ spans only, preserving every offset.

    DEFN_MULTI's parameter span is `[^;{]{0,4000}`, so a definition whose parameter list carries
    an inline block comment containing a semicolon is not in the census's definition set AT ALL.
    Measured 2026-09-04: `FUN_40269ea0` and `FUN_4026ae78` were invisible for exactly this
    reason, and their banners therefore could never be attributed no matter how they were
    written -- which reads identically to "the banner is wrong".

    🛑 This is deliberately NOT a widening of the regex. The docstring above records that
    widening past the ')' to allow a trailing comment was tried on 2026-09-03 and REGRESSED the
    count 6077 -> 5956, because a greedy [^{] run swallows a declaration plus the next definition
    into ONE non-overlapping match. Neutralising only the semicolons inside block comments
    changes no span boundary and cannot merge two definitions: '{' is still excluded.

    Line comments are untouched, so banner text -- including MIPS disassembly that uses ';' as
    its comment character -- is preserved exactly. Offsets are preserved because every replaced
    character is one character wide, which the caller's bisect over line starts depends on.

    One regex pass, not a per-character list(text): that list held 8 bytes per source character.
    Output measured byte-identical to the old state machine over every src/ file of 53c6a96f0.
    """
    return _COMMENT.sub(lambda m: m.group(0).replace(';', ' ') if m.group(0)[1] == '*'
                        else m.group(0), text)


# Leftmost-first alternation reproduces the old state machine: a `//` run ends at the newline,
# a `/*` run at the first `*/` after its opener, or at end of text if unterminated.
_COMMENT = re.compile(r'//[^\n]*|/\*.*?(?:\*/|\Z)', re.S)


def attribute(lines):
    """Every address whose banner sits directly above a definition, with that definition's name."""
    found = {}
    trailing_only = {}
    text = _neutralize_semicolons_in_block_comments(chr(10).join(lines))
    starts, pos = [], 0
    for _ln in lines:
        starts.append(pos)
        pos += len(_ln) + 1
    for d in DEFN_MULTI.finditer(text):
        j = bisect.bisect_right(starts, d.start()) - 1
        k = j - 1
        nearest = None
        fallback = None
        # The numeric bound is a runaway guard ONLY. The loop already stops at the first
        # non-comment, non-blank line above, which is the true boundary of a definition's own
        # comment block -- so any smaller number just TRUNCATES long RE blocks and hides the
        # port. Measured 2026-09-03: 60 hid a 77-line block; 140 still hid chooseNTSCorPALScript,
        # whose banner sits 188 lines above its definition.
        while k >= 0 and k > j - 1000:
            prev = lines[k]
            if not prev.strip():
                k -= 1
                continue
            # A `namespace X {` line legitimately sits between a banner and its body; treating it
            # as the end of the block hid a verified port in scr_condition_send_damage.h.
            if prev.lstrip().startswith('namespace ') and prev.rstrip().endswith('{'):
                k -= 1
                continue
            if not prev.lstrip().startswith('//'):
                break
            # PASS 1 (authoritative): an address inside the banner's parenthesised group.
            # This is the original behaviour and it WINS wherever it fires.
            # 🛑 DENIAL applies HERE TOO. It guarded passes 2 and 3 but not this one --
            # the authoritative pass -- so a line that QUOTES another file's banner
            # verbatim was read exactly as a claim. Measured 2026-09-04: a quotation in
            # game_main_loop_script_control_and_numeric_helpers.h STOLE 0x40202480 from
            # the real MANAGER body in extend.h, and masked 0x401C3558 at the same time.
            # The test is per-LINE, not per-block, so it fires only when the denial and
            # the banner phrase share a line -- narrow enough not to disarm a real banner
            # that merely sits near a retraction.
            mb = BANNER.search(prev)
            if mb and nearest is None and not DENIAL.search(prev):
                ma = ADDR_IN.search(mb.group(1))
                if ma:
                    nearest = ma.group(1).lower()
            # PASS 2 (fallback, recorded separately): a banner HEADLINE whose address sits outside
            # the parens -- `@ PREVIEW 0x401211D0:`, `-- PREVIEW GAMECORE 0x401D96A8`,
            # `, RETAIL 0x401F7DB8 --`. 17.6% of banners here are shaped that way (1505 of 8528),
            # 697 of them carrying a usable address, and that blindness is how a real duplicate
            # hid tonight.
            #
            # ⚠ IT IS DELIBERATELY SUBORDINATE, because every attempt to let it compete LOST
            # correct attributions -- 7, then 5, then 26 with a character-offset cutoff, then 6
            # with a paren-depth test. A mis-attribution is the exact defect this tool exists to
            # find, so coverage never outranks it. Applied only when pass 1 found nothing anywhere
            # in the walk, it is additive BY CONSTRUCTION: measured 6120 -> 6688, 0 lost.
            if nearest is None and fallback is None and not DENIAL.search(prev):
                _hm = HEADLINE.search(prev)
                if _hm is not None and (prev.count('(', 0, _hm.start())
                                        <= prev.count(')', 0, _hm.start())):
                    ma2 = ADDR_IN.search(prev)
                    if ma2:
                        fallback = ma2.group(1).lower()
            k -= 1
        # PASS 3 (last resort): the address as a TRAILING COMMENT on the signature line
        # itself -- `inline void f(int x) {   // 0x4012B51C..B534`.  This is the
        # link_bridges.h house style and appears 133 times in the live set.
        #
        # It is safe in a way the other unhandled shapes are NOT.  A trailing comment is
        # lexically attached to THIS definition, so it cannot belong to anything else.  The
        # two remaining shapes -- a comment block separated from the body by an interposed
        # DECLARATION (198 bodies) or by a `namespace X {` line (32) -- were measured and
        # DELIBERATELY LEFT UNHANDLED: that block may be the DECLARATION's banner rather
        # than the body's, and a mis-attribution is the exact defect this tool exists to
        # find.  Coverage never outranks correctness here.
        #
        # Subordinate to both earlier passes, so it is additive by construction.
        trailing = None
        if nearest is None and fallback is None:
            _sig = lines[j] if j < len(lines) else ''
            if '//' in _sig:
                _t = _sig.split('//', 1)[1]
                if not DENIAL.search(_t):
                    _ma3 = ADDR_IN.search(_t)
                    if _ma3:
                        trailing = _ma3.group(1).lower()
        # ⚠ PASS 3 IS COLLECTED SEPARATELY AND MERGED LAST, never mixed into the main map.
        # Mixing it in changed which body 54 addresses were credited to -- purely by file
        # order, since `setdefault` gives the address to whoever is scanned first. Several of
        # those handed the address to an `aom_co_*` REROUTE WRAPPER instead of the real port.
        # Presence was unaffected (the census only asks whether an address HAS a body), but the
        # output is also how a reader LOCATES that body, so crediting a wrapper is a real
        # regression. Merged at the end, pass 3 can only ADD addresses nobody else claimed.
        if nearest or fallback:
            found.setdefault(nearest or fallback, d.group(1))
        elif trailing:
            trailing_only.setdefault(trailing, d.group(1))
    # Returned SEPARATELY so the caller can merge every file's pass-1/2 result before any
    # file's pass-3 result. Merging per-file is not enough: a pass-3 hit in an EARLY file
    # still beat a real banner in a LATER one, which is how 53 addresses ended up credited
    # to reroute wrappers on the first attempt.
    return found, trailing_only


def scan_worktree():
    out = {}
    deferred = {}
    for root, dirs, files in os.walk('src'):
        dirs[:] = [d for d in dirs if d != '.git']
        for fn in files:
            if not fn.endswith(('.h', '.cpp', '.hpp')):
                continue
            p = os.path.join(root, fn).replace(os.sep, '/')
            lines = io.open(p, encoding='utf-8', errors='replace').read().split('\n')
            primary, trailing = attribute(lines)
            for a, n in primary.items():
                out.setdefault(a, '%s:%s' % (p, n))
            for a, n in trailing.items():
                deferred.setdefault(a, '%s:%s' % (p, n))
    for a, n in deferred.items():
        out.setdefault(a, n)
    return out


def scan_commit(rev):
    listing = subprocess.run(['git', 'ls-tree', '-r', '--name-only', rev, 'src'],
                             capture_output=True, text=True)
    # A bad revision makes ls-tree fail with EMPTY stdout. Reading only .stdout turned
    # that into "this commit had 0 bodies", which then subtracts to 0 LOST -- a clean
    # exit over nothing. Same defect as c95dfd03c's in check_partial_removals.
    if listing.returncode != 0:
        raise RuntimeError('git ls-tree failed for %r: %s'
                           % (rev, (listing.stderr or '').strip().split(chr(10))[:1]))
    files = [p for p in listing.stdout.split('\n') if p.endswith(('.h', '.cpp', '.hpp'))]
    out = {}
    deferred = {}
    # ONE `git cat-file --batch` process streams the blobs, one held at a time. It replaced a
    # `git show` subprocess per file (1936 spawns, ~260 s of a 300 s run); each spawn is a fresh
    # commit-charge request, and a silently empty stdout from a failed one read as "no bodies".
    cat = subprocess.Popen(['git', 'cat-file', '--batch'], stdin=subprocess.PIPE,
                           stdout=subprocess.PIPE)
    try:
        for p in files:
            cat.stdin.write(('%s:%s\n' % (rev, p)).encode('utf-8'))
            cat.stdin.flush()
            header = cat.stdout.readline().decode('utf-8', 'replace').split()
            if len(header) != 3 or header[1] != 'blob':
                raise RuntimeError('git cat-file could not read %s:%s (%s)'
                                   % (rev, p, ' '.join(header) or 'no reply'))
            size = int(header[2])
            data = cat.stdout.read(size)
            cat.stdout.read(1)
            if len(data) != size:
                raise RuntimeError('git cat-file returned %d of %d bytes for %s'
                                   % (len(data), size, p))
            # Same decoding as the old `git show` pipe: universal newlines, then split.
            blob = data.decode('utf-8', 'replace').replace('\r\n', '\n').replace('\r', '\n')
            del data
            primary, trailing = attribute(blob.split(chr(10)))
            for a, n in primary.items():
                out.setdefault(a, '%s:%s' % (p, n))
            for a, n in trailing.items():
                deferred.setdefault(a, '%s:%s' % (p, n))
    finally:
        cat.stdin.close()
        cat.wait()
    for a, n in deferred.items():
        out.setdefault(a, n)
    return out


# ---------------------------------------------------------------------------
# --orphans: the blind spot this tool has in the OTHER direction.
#
# attribute() stops its walk-back at the first non-comment, non-blank line, which is correct --
# every attempt to relax it LOST correct attributions, and a mis-attribution is the defect this
# tool exists to find. The cost is that a banner separated from its definition by so much as one
# declaration is attributed to NOTHING, silently.
#
# That is not hypothetical in either direction. Measured 2026-09-08: a newly ported body with
# three `inline` forward declarations between its banner and its definition left the census at
# 7401 -> 7401 while a 42-canary positive control proved every statement of it was compiled.
# Moving the banner adjacent gave 7401 -> 7402, no other change. The same shape has also produced
# a FALSE `LOST` line, so it costs in both directions and neither is visible in the default run.
#
# This mode reports every banner address that no definition anywhere claims, bucketed by what the
# first real line below the banner actually is. It changes nothing about the LOST computation.
#
# ⚠ WHAT IT CANNOT SEE: a banner whose address IS claimed by some other definition -- a
# mis-attribution -- is invisible here by construction, because the address is in the map. This
# mode answers "does any body claim this address", never "does the RIGHT body claim it".
ORPHAN_DECL = re.compile(r'^\s*(?:(?:inline|static|extern|constexpr|virtual|\[\[noreturn\]\])\s+)*'
                         r'[A-Za-z_][\w:<>,\s\*&]*\b[A-Za-z_]\w*\s*\([^;{]*\)\s*(?:const\s*)?;')
ORPHAN_DATA = re.compile(r'^\s*(?:inline\s+)?(?:const\s+|constexpr\s+|static\s+)*'
                         r'[A-Za-z_][\w:]*\s+\w+\s*(?:\[|=)')

BUCKETS = [
    ('A', 'file-header banner (first real line below is a preprocessor directive)'),
    ('B', 'scope opener between banner and body (namespace / extern "C" { )'),
    ('C', 'DECLARATION between banner and body -- THE ATTRIBUTION GAP, actionable'),
    ('D', 'data object, not a function -- a banner over a table is not a body'),
    ('E', 'other'),
]


def find_orphans(attributed):
    """Banner addresses that no definition anywhere claims, with the line that broke the walk."""
    rows = []
    for root, dirs, files in os.walk('src'):
        dirs[:] = [d for d in dirs if d != '.git']
        for fn in files:
            if not fn.endswith(('.h', '.cpp', '.hpp')):
                continue
            p = os.path.join(root, fn).replace(os.sep, '/')
            lines = io.open(p, encoding='utf-8', errors='replace').read().split(chr(10))
            for i, l in enumerate(lines):
                if not l.lstrip().startswith('//'):
                    continue
                mb = BANNER.search(l)
                if not mb or DENIAL.search(l):
                    continue
                ma = ADDR_IN.search(mb.group(1))
                if not ma:
                    continue
                addr = ma.group(1).lower()
                if addr in attributed:
                    continue
                j = i + 1
                while j < len(lines) and (not lines[j].strip()
                                          or lines[j].lstrip().startswith('//')):
                    j += 1
                nxt = lines[j].strip() if j < len(lines) else '<eof>'
                if nxt.startswith('#'):
                    b = 'A'
                elif nxt.startswith('namespace ') or nxt.startswith('extern "C" {') or nxt == '{':
                    b = 'B'
                elif ORPHAN_DECL.search(nxt):
                    b = 'C'
                elif ORPHAN_DATA.match(nxt):
                    b = 'D'
                else:
                    b = 'E'
                near = ''
                if b == 'C':
                    # Does ANY definition follow IN THIS FILE? C1 says the body is almost
                    # certainly right there and only the banner is detached; C2 says the banner
                    # sits over a declaration with nothing behind it in this file.
                    # ⚠ C1 is "SOME definition follows", not "THIS address's definition" -- two
                    # banners stacked over one body both count C1, and two do in this tree today
                    # (collision/root_dynamics/collision.h:236 and :241).
                    # ⚠ THE WINDOW WAS 80 LINES AND THAT WAS WRONG: measured 2026-09-08 it gave
                    # C1 26 / C2 4, and THREE of those four were window artefacts -- a banner
                    # whose comment block carries a full disassembly is longer than 80 lines on
                    # its own. Rest-of-file gives 29 / 1, and 200 gives the same, so the window
                    # was the whole difference. A cutoff that hides two thirds of a bucket is not
                    # a performance knob.
                    tail = chr(10).join(lines[i + 1:])
                    hit = DEFN_MULTI.search(tail)
                    near = hit.group(1) if hit else ''
                    # ⚠ AND A DEFINITION FOLLOWING IS NOT ENOUGH. If ANOTHER banner sits between
                    # this one and that definition, the definition is that other banner's body and
                    # this banner is documenting the declaration deliberately -- the shape
                    # collision/object_collisiondb.h:13 spells out ("the EMITTED body for this
                    # address is ... vu0_ports/dynclose_re_lastmile_adapters.h:274"). Measured
                    # 2026-09-08: 5 of 26 C1 rows are this, so the actionable set is 21, not 26.
                    if near and any(BANNER.search(l) and not DENIAL.search(l)
                                    for l in tail[:hit.start()].split(chr(10))
                                    if l.lstrip().startswith('//')):
                        near = '~' + near
                    # A DELIBERATE detachment. Two files here document their own gap and say in
                    # prose that closing it would be WRONG -- character_obj.h:82 spells out that
                    # its headline is a misnomer for a three-cast ABI adapter and that "the
                    # address belongs where the block itself sends it". Marked, not listed.
                    elif near and any(DENIAL.search(l)
                                      for l in tail[:hit.start()].split(chr(10))
                                      if l.lstrip().startswith('//')):
                        near = '!' + near
                rows.append((b, p, i + 1, addr, nxt[:96], near))
    return rows


def report_orphans(show_all):
    attributed = scan_worktree()
    rows = find_orphans(attributed)
    print('addresses claimed by a definition : %d' % len(attributed))
    print('banner addresses claimed by NONE  : %d' % len(rows))
    print()
    for key, why in BUCKETS:
        n = len([r for r in rows if r[0] == key])
        print('  %s  %-72s %d' % (key, why, n))
    c1 = len([r for r in rows if r[0] == 'C' and r[5]
              and not r[5].startswith('~') and not r[5].startswith('!')])
    c1x = len([r for r in rows if r[0] == 'C' and r[5].startswith('~')])
    c1d = len([r for r in rows if r[0] == 'C' and r[5].startswith('!')])
    c2 = len([r for r in rows if r[0] == 'C' and not r[5]])
    print('       C1  definition follows, no banner between -- ACTIONABLE                %d' % c1)
    print('       C1x another banner intervenes -- this banner documents the DECLARATION %d' % c1x)
    print('       C1d the gap is DELIBERATE and the file says so in prose -- do not close  %d' % c1d)
    print('       C2  no definition follows in this file                                 %d' % c2)
    print('          ⚠ C1x and C2 are NOT phantoms and NOT gaps. The benign shape is a banner')
    print('            deliberately placed over a cross-reference declaration whose canonical')
    print('            body lives elsewhere -- animation/script_anim_access_switch.h:14 and')
    print('            collision/object_collisiondb.h:13 both say exactly that in prose.')
    print()
    print('Bucket C is the one to act on: the body is usually right there, and every census that')
    print('keys on a banner is blind to it. Move the banner adjacent to its definition and put the')
    print('forward declarations ABOVE the banner.')
    print()
    picked = ([r for r in rows if r[0] == 'C' and r[5]
               and not r[5].startswith('~') and not r[5].startswith('!')]
              if not show_all else rows)
    for b, p, ln, a, nxt, near in picked:
        tag = ''
        if b == 'C':
            tag = ('2' if not near else '1x' if near.startswith('~')
                   else '1d' if near.startswith('!') else '1')
        print('  [%s%s] %s:%d   %s' % (b, tag, p, ln, a))
        print('        first real line below: %s' % nxt)
        if near:
            print('        definition below: %s%s' % (near.lstrip('~!'),
                  "   (another banner intervenes -- not this address's body)"
                  if near.startswith('~') else ''))
    return 0


def unmeasured(msg):
    print('UNMEASURED: %s' % msg)
    return 3


def self_test():
    """The hostile-input arm. Its subjects are an option string and an all-zero SHA --
    both owned by this test, neither a fact about the tree, so it cannot rot."""
    ok = True
    here = os.path.abspath(__file__)
    for label, arg in (('an option in the commit slot', '--help'),
                       ('a SHA git cannot resolve', '0' * 40)):
        r = subprocess.run([sys.executable, here, arg], capture_output=True,
                           text=True, encoding='utf-8', errors='replace')
        good = r.returncode == 3 and 'UNMEASURED' in r.stdout
        print('  %-40s exit %d  %s' % (label, r.returncode, 'OK' if good else
                                       'FAIL -- %r' % r.stdout[-160:]))
        ok = ok and good
    print('LOSTBODIES_SELFTEST: %s' % ('PASS' if ok else 'FAIL'))
    return 0 if ok else 2


def main():
    if '--self-test' in sys.argv:
        return self_test()
    if '--orphans' in sys.argv:
        return report_orphans('--all' in sys.argv)
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    base = sys.argv[1]

    # 🛑 THIS TOOL PRINTED "LOST (had a body, now none) : 0" AND EXITED 0 FOR ANY
    # UNUSABLE ARGUMENT. Measured 2026-09-22 with `--help`: scan_commit's git call
    # failed silently, `before` was empty, and an empty set minus anything is empty.
    # The reported number is not small because nothing was lost -- nothing was read.
    if base.startswith('-'):
        return unmeasured('%r is an option, not a base commit' % base)
    probe = subprocess.run(['git', 'rev-parse', '--verify', '--quiet',
                            '%s^{commit}' % base], capture_output=True, text=True)
    if probe.returncode != 0:
        return unmeasured('%r does not resolve to a commit' % base)

    before = scan_commit(base)
    if not before:
        # A valid commit with no banner+body under src/ judges nothing either -- the
        # difference against HEAD is empty by construction, not by evidence.
        return unmeasured('%s has no banner-attributed body under src/ at all'
                          % base[:9])
    after = scan_worktree()
    lost = sorted(set(before) - set(after))
    print('addresses with a body at %s : %d' % (base[:9], len(before)))
    print('addresses with a body now      : %d' % len(after))
    print('LOST (had a body, now none)    : %d' % len(lost))
    print()
    for a in (lost if '--all' in sys.argv else lost[:40]):
        print('   %s   was %s' % (a, before[a]))
    if len(lost) > 40 and '--all' not in sys.argv:
        print('   ... %d more (--all)' % (len(lost) - 40))
    print()
    print('Each hit is a lost body OR an address whose banner was corrected to a different')
    print('number. Check the second before restoring: a corrected banner is not a loss.')
    return 1 if lost else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except MemoryError:
        # Measured 2026-09-25: this tool peaks at ~40 MB. Its one recorded MemoryError fell
        # between two Windows low-virtual-memory events (System log, Id 2004) while a svchost
        # held ~92 GB of commit -- the MACHINE was out, not the tool. Re-run once it recovers.
        print('UNMEASURED: MemoryError: the system is out of commit charge; this tool needs ~40 MB')
        sys.exit(3)
    except Exception as _e:                      # noqa: BLE001
        # 3 = UNMEASURED. A traceback would exit 1, which is this tool's code for
        # 'lost bodies found' -- a crash must never be readable as a result.
        print('UNMEASURED: %s: %s' % (type(_e).__name__, _e))
        sys.exit(3)

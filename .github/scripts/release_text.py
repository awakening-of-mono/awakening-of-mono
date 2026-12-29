"""The texts and checks of a release, for .github/workflows/release.yml. Standard library only; posts nothing.

    python release_text.py check --tag v1.2.3             refuses a tag that must not be released, prints its facts
    python release_text.py notes --tag v1.2.3 --out FILE  the GitHub Release's text
    python release_text.py draft --tag v1.2.3 --out FILE  the announcement (JSON) for announce.py; --summary FILE shows it

Run in a checkout with full history. The text comes from the tag's section of CHANGELOG.md. A release needs its own
section with a date; a pre-release (v1.2.3-rc.1) may use "Unreleased", and its announcement lists only what was added
since the pre-release before it. `check` writes version, prerelease and previous to $GITHUB_OUTPUT when it is set.
"""
import argparse
import difflib
import json
import os
import re
import subprocess
import sys

REPO = os.environ.get('GITHUB_REPOSITORY') or 'awakening-of-mono/awakening-of-mono'
CHANGELOG = os.environ.get('AOM_CHANGELOG', 'CHANGELOG.md')
API_FILE = 'src/kernel/platform/mod_lua_backend.h'
NUMBER = r'(?:0|[1-9][0-9]*)'
PART = r'(?:%s|[0-9]*[A-Za-z-][0-9A-Za-z-]*)' % NUMBER
# Strict SemVer, as the game's updater reads it, without build metadata.
TAG = re.compile(r'v{0}\.{0}\.{0}(-{1}(?:\.{1})*)?'.format(NUMBER, PART))
DISCORD_LIMIT = 2000
REDDIT_TITLE_LIMIT = 300
REDDIT_LIMIT = 40000
NEEDS = 'You need your own copy of the European PlayStation 2 disc (SCES-53326). The game is not included.'
# 1.1.0-rc.1 is the first version with the updater. The option names are those of options_ui_strings.h.
TESTING = ('This is a test version, so it may have problems. Please report them here: %s\n\n'
           'How to get it:\n\n'
           '- If you have 1.1.0-rc.1 or later: open Options from the title menu, turn on **Pre-release Versions** on the '
           'General tab and choose **Check Now**.\n'
           '- If you have an older version, or none: download it from the release page.')


class Refused(Exception):
    pass


def git(*args):
    run = subprocess.run(['git'] + list(args), capture_output=True, text=True, encoding='utf-8')
    return run.stdout.strip() if run.returncode == 0 else None


def parse_tag(tag):
    m = TAG.fullmatch(tag)
    if not m:
        raise Refused('%s is not a version tag such as v1.2.3 or v1.2.3-rc.1' % tag)
    return tag[1:], bool(m.group(1))


def section(text, version, prerelease):
    """The body of the version's section, without its heading."""
    found = {}
    for part in re.split(r'(?m)^## ', text.replace('\r\n', '\n'))[1:]:
        heading, _, body = part.partition('\n')
        m = re.match(r'\[([^\]]+)\](.*)', heading)
        if m:
            found[m.group(1)] = (m.group(2).strip(), body.strip())
    name = version
    if version not in found and prerelease:
        name = 'Unreleased'
    if name not in found:
        raise Refused('%s has no section "## [%s]"' % (CHANGELOG, version))
    rest, body = found[name]
    if not prerelease and not re.fullmatch(r'- \d{4}-\d\d-\d\d', rest):
        raise Refused('the section of %s needs its date: "## [%s] - YYYY-MM-DD"' % (version, version))
    if not any(not e.startswith('#') for e in entries(without_comments(body))):
        raise Refused('the section "%s" of %s is empty' % (name, CHANGELOG))
    return body


def without_comments(body):
    return re.sub(r'(?s)<!--.*?(?:-->|$)', '', body).strip()


def absolute_links(body, tag):
    return re.sub(r'\]\((?!https?://|#|mailto:)([^)\s]+)\)', r'](https://github.com/%s/blob/%s/\1)' % (REPO, tag), body)


def previous_release(tag):
    """The newest full release before the tag; a pre-release is never the one compared with."""
    return git('describe', '--tags', '--abbrev=0', '--match', 'v[0-9]*', '--exclude', '*-*', tag + '^')


def previous_prerelease(tag):
    """The newest pre-release of the same version before the tag."""
    return git('describe', '--tags', '--abbrev=0', '--match', tag.split('-')[0] + '-*', tag + '^')


def entries(body):
    """The section's lines, each with the indented lines that belong to it."""
    return re.findall(r'(?m)^\S.*(?:\n[ \t]+\S.*)*', body)


def added(body, before):
    """The entries of body that before does not have, under their headings; '' when there are none."""
    old, new = entries(before), entries(body)
    # Only an entry that is gone can have been reworded, so two similar entries side by side both count.
    gone = [e for e in old if e not in new]
    out, headings = [], []
    for e in new:
        level = len(e) - len(e.lstrip('#'))
        if level:
            headings = [h for h in headings if h[0] < level] + [(level, e)]
        elif e not in old and not any(difflib.SequenceMatcher(None, g, e, False).ratio() >= 0.8 for g in gone):
            for _, h in headings:
                out += ['', h, '']
            headings = []
            out.append(e)
    return re.sub(r'\n{3,}', '\n\n', '\n'.join(out)).strip()


def prerelease_changes(tag):
    """What a pre-release's announcement lists: the news since the last one, or the whole section if there is none."""
    version, _ = parse_tag(tag)
    with open(CHANGELOG, encoding='utf-8') as f:
        body = without_comments(section(f.read(), version, True))
    earlier = previous_prerelease(tag)
    if earlier:
        try:
            news = added(body, section(git('show', '%s:%s' % (earlier, CHANGELOG)) or '', earlier[1:], True))
        except Refused:  # the earlier one has no text to compare with
            news = ''
        if news:
            return 'New since %s:\n\n%s' % (earlier[1:], absolute_links(news, tag))
    return 'Changes in %s so far:\n\n%s' % (version.split('-')[0], absolute_links(body, tag))


def api_version(ref):
    text = git('show', '%s:%s' % (ref, API_FILE))
    m = re.search(r'\bkModApiVersion\s*=\s*(\d+)\s*;', text or '')
    return int(m.group(1)) if m else None


def api_line(tag, previous):
    now = api_version(tag)
    if now is None:
        raise Refused('no kModApiVersion in %s at %s' % (API_FILE, tag))
    before = api_version(previous) if previous else None
    changes = 'https://github.com/%s/blob/%s/docs_site/docs/reference/api_changes.md' % (REPO, tag)
    if before is None:
        return 'Mod API: %d.' % now
    if before == now:
        return 'Mod API: %d (unchanged).' % now
    if now < before:
        raise Refused('the mod API went down, from %d at %s to %d' % (before, previous, now))
    return 'Mod API: %d (was %d). [What changed for mods](%s)' % (now, before, changes)


def release_url(tag):
    return 'https://github.com/%s/releases/tag/%s' % (REPO, tag)


def load(tag):
    version, prerelease = parse_tag(tag)
    with open(CHANGELOG, encoding='utf-8') as f:
        body = absolute_links(section(f.read(), version, prerelease), tag)
    return version, prerelease, body


def addons_line(version, tag):
    line = ('For mod makers: `awakening_of_mono-{0}-blender-addon.zip` is the '
            '[Blender add-on](docs_site/docs/authoring-blender.md#the-add-on), and `awakening_of_mono-{0}-vscode.vsix` is the '
            '[VS Code extension](docs_site/docs/getting-started/vscode.md).')
    return absolute_links(line.format(version), tag)


def notes(tag):
    version, _, body = load(tag)
    return '\n'.join([
        body, '', '---', '', api_line(tag, previous_release(tag)), '', addons_line(version, tag), '', NEEDS, '',
        'The builds are not signed, so Windows shows a warning: choose **More info**, then **Run anyway**. To check a file, '
        'compare it with `SHA256SUMS.txt` or run `gh attestation verify <the file> --repo %s`.' % REPO, ''])


def size(text):
    """Characters as Discord and the Reddit app count them at most: one outside the basic plane is two."""
    return len(text.encode('utf-16-le')) // 2


def shortened(body, room):
    """The body in whole lines, at most room characters long."""
    if size(body) <= room:
        return body
    more = '\n- ... and more in the full notes'
    lines, used = [], size(more)
    for line in body.split('\n'):
        if used + size(line) + 1 > room:
            break
        lines.append(line)
        used += size(line) + 1
    # No code block left open, which would swallow the rest of the post.
    while sum(line.lstrip().startswith('```') for line in lines) % 2:
        lines.pop()
    # No heading left with nothing under it.
    while lines and (not lines[-1].strip() or re.fullmatch(r'\*\*.+\*\*|#+ .+', lines[-1])):
        lines.pop()
    return '\n'.join(lines) + more


def without_mentions(text):
    """The same to a reader, but Discord finds no mention: a zero-width space after the @. A backslash would not do, as
    Discord looks for @everyone in the raw text."""
    return re.sub(r'(?i)@(?=everyone|here|[!&]?\d)', '@\u200b', text)


def discord_text(tag, version, body, api, news='is out', intro=''):
    # Plain bullets: a link would unfold into a preview, and a heading would be larger than the news itself.
    body = re.sub(r'!?\[([^\]]+)\]\([^)]+\)', r'\1', body)
    body = re.sub(r'(?m)^#+ (.+)$', r'**\1**', body)
    body = without_mentions(re.sub(r'\n{3,}', '\n\n', body))
    # The first line notifies the whole server; announce.py allows that mention.
    head = '@everyone\n**Awakening of Mono %s %s**\n\n%s' % (version, news, intro)
    tail = '\n\n%s\n%s\n\nDownload and full notes: %s' % (re.sub(r' \[.*', '', api), NEEDS, release_url(tag))
    return head + shortened(body, DISCORD_LIMIT - size(head) - size(tail)) + tail


def draft(tag):
    version, prerelease, body = load(tag)
    news, intro, discord_intro = 'is out', '', ''
    if prerelease:
        body = prerelease_changes(tag)
        issues = 'https://github.com/%s/issues' % REPO
        news, intro = 'is ready for testing', TESTING % issues + '\n\n---\n\n'
        # In <>, so that Discord shows no preview of the page.
        discord_intro = (TESTING % ('<%s>' % issues)).replace(':\n\n-', ':\n-') + '\n\n'
    body = without_comments(body)
    api = api_line(tag, previous_release(tag))
    tail = '\n\n---\n\n%s\n\n%s\n\n[Download and release notes](%s)\n' % (api, NEEDS, release_url(tag))
    reddit = intro + shortened(body, REDDIT_LIMIT - size(intro) - size(tail)) + tail
    return {'tag': tag, 'discord': {'content': discord_text(tag, version, body, api, news, discord_intro)},
            'reddit': {'title': ('Awakening of Mono %s %s' % (version, news))[:REDDIT_TITLE_LIMIT], 'body': reddit}}


def fenced(text):
    fence = '```'
    while fence in text:
        fence += '`'
    return '%stext\n%s\n%s' % (fence, text, fence)


def summary(d):
    return '\n'.join([
        '# Announcement of %s: the next job posts it' % d['tag'], '',
        'The job "Announce on Discord and Reddit" posts these two texts now, and says there if one could not be posted.', '',
        '## Discord, #announcements (%d of %d characters)' % (len(d['discord']['content']), DISCORD_LIMIT), '',
        fenced(d['discord']['content']), '', '## Reddit', '', 'Title: `%s`' % d['reddit']['title'], '',
        fenced(d['reddit']['body']), ''])


def write(path, text):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)


def main(argv):
    p = argparse.ArgumentParser()
    p.add_argument('command', choices=('check', 'notes', 'draft'))
    p.add_argument('--tag', required=True)
    p.add_argument('--main', default='origin/main', help='the branch a released commit must be on')
    p.add_argument('--out')
    p.add_argument('--summary')
    o = p.parse_args(argv)
    try:
        if o.command == 'check':
            version, prerelease, _ = load(o.tag)
            commit = git('rev-parse', '--verify', o.tag + '^{commit}')
            if not commit:
                raise Refused('no tag %s here' % o.tag)
            if git('merge-base', '--is-ancestor', commit, o.main) is None:
                raise Refused('%s is not on %s' % (o.tag, o.main))
            draft(o.tag)  # a text that cannot be announced stops the release before anything is public
            previous = previous_release(o.tag) or ''
            facts = 'version=%s\nprerelease=%s\nprevious=%s\n' % (version, str(prerelease).lower(), previous)
            print(facts + api_line(o.tag, previous))
            if os.environ.get('GITHUB_OUTPUT'):
                with open(os.environ['GITHUB_OUTPUT'], 'a', encoding='utf-8') as f:
                    f.write(facts)
        elif not o.out:
            p.error('--out is needed')
        elif o.command == 'notes':
            write(o.out, notes(o.tag))
        else:
            d = draft(o.tag)
            write(o.out, json.dumps(d, ensure_ascii=False, indent=1))
            if o.summary:
                with open(o.summary, 'a', encoding='utf-8') as f:
                    f.write(summary(d))
    except (Refused, OSError) as e:
        print('::error::%s' % e)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

"""The texts and checks of a release, for .github/workflows/release.yml. Standard library only; posts nothing.

    python release_text.py check --tag v1.2.3             refuses a tag that must not be released, prints its facts
    python release_text.py notes --tag v1.2.3 --out FILE  the GitHub Release's text
    python release_text.py draft --tag v1.2.3 --out FILE  the announcement (JSON) for announce.py; --summary FILE shows it

Run in a checkout with full history. The text comes from the tag's section of CHANGELOG.md. A release needs its own
section with a date; a pre-release (v1.2.3-rc.1) may use "Unreleased". `check` writes version, prerelease and previous to
$GITHUB_OUTPUT when it is set.
"""
import argparse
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
NEEDS = 'You need your own copy of the European PlayStation 2 disc (SCES-53326). The game is not included.'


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
    if not body:
        raise Refused('the section "%s" of %s is empty' % (name, CHANGELOG))
    return body


def absolute_links(body, tag):
    return re.sub(r'\]\((?!https?://|#|mailto:)([^)\s]+)\)', r'](https://github.com/%s/blob/%s/\1)' % (REPO, tag), body)


def previous_release(tag):
    """The newest full release before the tag; a pre-release is never the one compared with."""
    return git('describe', '--tags', '--abbrev=0', '--match', 'v[0-9]*', '--exclude', '*-*', tag + '^')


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


def notes(tag):
    _, _, body = load(tag)
    return '\n'.join([
        body, '', '---', '', api_line(tag, previous_release(tag)), '', NEEDS, '',
        'The builds are not signed, so Windows shows a warning: choose **More info**, then **Run anyway**. To check a file, '
        'compare it with `SHA256SUMS.txt` or run `gh attestation verify <the file> --repo %s`.' % REPO, ''])


def discord_text(tag, version, body, api):
    # Plain bullets: a link would unfold into a preview, and a heading would be larger than the news itself.
    body = re.sub(r'\[([^\]]+)\]\([^)]+\)', r'\1', body)
    body = re.sub(r'(?m)^#+ (.+)$', r'**\1**', body)
    body = re.sub(r'\n{3,}', '\n\n', body)
    head = '**Awakening of Mono %s is out**\n\n' % version
    tail = '\n\n%s\n%s\n\nDownload and full notes: %s' % (re.sub(r' \[.*', '', api), NEEDS, release_url(tag))
    more = '\n- ... and more in the full notes'
    room = DISCORD_LIMIT - len(head) - len(tail)
    if len(body) > room:
        lines, used = [], len(more)
        for line in body.split('\n'):
            if used + len(line) + 1 > room:
                break
            lines.append(line)
            used += len(line) + 1
        # No heading left with nothing under it.
        while lines and (not lines[-1].strip() or re.fullmatch(r'\*\*.+\*\*', lines[-1])):
            lines.pop()
        body = '\n'.join(lines) + more
    return head + body + tail


def draft(tag):
    version, prerelease, body = load(tag)
    if prerelease:
        raise Refused('%s is a pre-release: pre-releases are not announced' % tag)
    api = api_line(tag, previous_release(tag))
    reddit = '%s\n\n---\n\n%s\n\n%s\n\n[Download and release notes](%s)\n' % (body, api, NEEDS, release_url(tag))
    return {'tag': tag, 'discord': {'content': discord_text(tag, version, body, api)},
            'reddit': {'title': ('Awakening of Mono %s is out' % version)[:REDDIT_TITLE_LIMIT], 'body': reddit}}


def fenced(text):
    fence = '```'
    while fence in text:
        fence += '`'
    return '%stext\n%s\n%s' % (fence, text, fence)


def summary(d):
    return '\n'.join([
        '# Announcement of %s: waiting for your approval' % d['tag'], '',
        'Nothing is posted yet. Read both texts, then approve the **announcements** environment on this run to post them.',
        'To change a text, reject it and write the posts by hand.', '',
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

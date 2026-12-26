"""Posts one announcement (release_text.py draft) to one place, at most once. Standard library only.

    python announce.py discord|reddit FILE [--dry-run]

The record of what was posted is a commit status on the released commit, "announce/<place>/<tag>":

    none, failure   not posted: post it
    success         posted: a rerun does nothing
    pending, error  a run started and nobody knows if the post went out: stop and ask a person

"pending" is written before posting, so a run that dies half way never leads to a second post. A refusal by the other side
(HTTP 4xx, or no connection at all) is "failure", which a rerun may try again; a timeout or HTTP 5xx is "error".

Environment: GITHUB_TOKEN (statuses: write), GITHUB_REPOSITORY, AOM_COMMIT; for discord DISCORD_WEBHOOK_URL; for reddit
REDDIT_ENDPOINT_URL and REDDIT_ENDPOINT_TOKEN, a Devvit app's external endpoint. Without those two, reddit says so and
leaves the post to a person. --dry-run reads the record and prints the request, without its address, and sends nothing.
Exit code: 0 posted, already posted, or left to a person; 1 not posted or not known.
"""
import argparse
import json
import os
import socket
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

AGENT = 'awakening-of-mono-release (https://github.com/awakening-of-mono/awakening-of-mono)'
TIMEOUT = 30


class NotSent(Exception):
    """The post certainly did not go out."""


class Unknown(Exception):
    """The post may have gone out."""


class NoRedirect(urllib.request.HTTPRedirectHandler):
    # A redirected POST would become a GET, and would take the token to another address.
    def redirect_request(self, *args):
        return None


OPENER = urllib.request.build_opener(NoRedirect)


def request(method, url, body=None, headers=None):
    data = None if body is None else json.dumps(body).encode('utf-8')
    head = {'User-Agent': AGENT, 'Accept': 'application/json', 'Content-Type': 'application/json'}
    head.update(headers or {})
    with OPENER.open(urllib.request.Request(url, data, head, method=method), timeout=TIMEOUT) as r:
        text = r.read().decode('utf-8', 'replace')
    return json.loads(text) if text.strip() else {}


def send(url, body, headers=None, sleep=time.sleep):
    """POST; raises NotSent or Unknown. Neither message holds the address, which is a secret."""
    for attempt in range(3):
        try:
            return request('POST', url, body, headers)
        except urllib.error.HTTPError as e:
            if e.code == 429 and attempt < 2:
                try:
                    wait = float(e.headers.get('Retry-After') or 5)
                except ValueError:
                    wait = 5.0
                sleep(min(max(wait, 1.0), 60.0))
                continue
            said = e.read(500).decode('utf-8', 'replace')
            raise (NotSent if 300 <= e.code < 500 and e.code != 408 else Unknown)('HTTP %d: %s' % (e.code, said))
        except urllib.error.URLError as e:
            if isinstance(e.reason, (ConnectionRefusedError, socket.gaierror)):
                raise NotSent('no connection: %s' % type(e.reason).__name__)
            raise Unknown('connection lost: %s' % type(e.reason).__name__)
        except (OSError, ValueError) as e:
            raise Unknown('no clear answer: %s' % type(e).__name__)


def secret_url(name, right_host):
    url = os.environ.get(name, '')
    u = urllib.parse.urlsplit(url)
    # AOM_ANNOUNCE_TEST: announce_test.py's server on this machine.
    if os.environ.get('AOM_ANNOUNCE_TEST') and u.hostname == '127.0.0.1':
        return url
    if u.scheme != 'https' or not right_host(u.hostname or '', u.path):
        raise NotSent('the secret %s is not set, or is not the right kind of address' % name)
    return url


def post_discord(draft, dry):
    url = secret_url('DISCORD_WEBHOOK_URL', lambda h, p: h == 'discord.com' and p.startswith('/api/webhooks/'))
    # For the text's first line. release_text.py has made any other @everyone or @here harmless; roles and users stay off.
    body = {'content': draft['discord']['content'], 'allowed_mentions': {'parse': ['everyone']}}
    if not body['content'].strip():
        raise NotSent('the text is empty')
    if len(body['content']) > 2000:
        raise NotSent('the text is over 2000 characters')
    if dry:
        return body, None, None
    answer = send(url.split('?')[0] + '?wait=true', body)
    silent = answer.get('mention_everyone') is False
    return 'message %s' % answer.get('id', '?'), None, 'the post is up, but it notified nobody' if silent else None


def post_reddit(draft, dry):
    url = secret_url('REDDIT_ENDPOINT_URL', lambda h, p: h.endswith('-external.devvit.net') and p.startswith('/external/'))
    body = {'id': draft['tag'], 'title': draft['reddit']['title'], 'body': draft['reddit']['body']}
    if not body['title'].strip() or not body['body'].strip():
        raise NotSent('the text is empty')
    if len(body['title']) > 300 or len(body['body']) > 40000:
        raise NotSent('the title is over 300 characters or the text over 40000')
    if dry:
        return body, None, None
    answer = send(url, body, {'Authorization': 'bearer ' + os.environ.get('REDDIT_ENDPOINT_TOKEN', '')})
    link = answer.get('url') or ''
    if answer.get('status') not in ('posted', 'exists'):
        raise Unknown('the Reddit app answered without a status')
    return 'post %s' % answer['status'], link if link.startswith('https://www.reddit.com/') else None, None


class Record:
    def __init__(self, place, tag):
        self.context = 'announce/%s/%s' % (place, tag)
        api = os.environ.get('GITHUB_API_URL', 'https://api.github.com')
        self.repo, self.commit = os.environ['GITHUB_REPOSITORY'], os.environ['AOM_COMMIT']
        self.base = '%s/repos/%s' % (api, self.repo)
        self.head = {'Authorization': 'Bearer ' + os.environ['GITHUB_TOKEN'], 'X-GitHub-Api-Version': '2022-11-28'}
        self.run = '%s/%s/actions/runs/%s' % (os.environ.get('GITHUB_SERVER_URL', 'https://github.com'), self.repo,
                                              os.environ.get('GITHUB_RUN_ID', '0'))

    def read(self):
        for page in range(1, 11):
            # Newest first.
            found = request('GET', '%s/commits/%s/statuses?per_page=100&page=%d' % (self.base, self.commit, page),
                            headers=self.head)
            for s in found:
                if s['context'] == self.context:
                    return s['state']
            if len(found) < 100:
                return None
        raise Unknown('too many commit statuses to read')

    def write(self, state, text, link=None):
        request('POST', '%s/statuses/%s' % (self.base, self.commit), headers=self.head,
                body={'state': state, 'context': self.context, 'description': text[:140], 'target_url': link or self.run})

    def by_hand(self, state):
        return "gh api repos/%s/statuses/%s -f state=%s -f context=%s -f description='set by hand'" % (
            self.repo, self.commit, state, self.context)


def say(line):
    print(line)
    if os.environ.get('GITHUB_STEP_SUMMARY'):
        with open(os.environ['GITHUB_STEP_SUMMARY'], 'a', encoding='utf-8') as f:
            f.write(line.replace('::error::', '').replace('::warning::', '') + '\n\n')


def main(argv):
    p = argparse.ArgumentParser()
    p.add_argument('place', choices=('discord', 'reddit'))
    p.add_argument('file')
    p.add_argument('--dry-run', action='store_true')
    o = p.parse_args(argv)
    with open(o.file, encoding='utf-8') as f:
        draft = json.load(f)
    post = post_discord if o.place == 'discord' else post_reddit
    if o.place == 'reddit' and not os.environ.get('REDDIT_ENDPOINT_URL'):
        say('::warning::Reddit: no app is set up (REDDIT_ENDPOINT_URL). Post the text above by hand.')
        return 0
    record = Record(o.place, draft['tag'])
    try:
        state = record.read()
    except (OSError, ValueError, Unknown) as e:
        say('::error::%s: could not read the record, so nothing was posted (%s)' % (o.place, type(e).__name__))
        return 1
    if state == 'success':
        say('%s: %s was already announced. Nothing posted.' % (o.place, draft['tag']))
        return 0
    if state in ('pending', 'error'):
        say('::error::%s: an earlier run may have posted this. Look there first. If the post is there: `%s`. If it is not: '
            '`%s`, then run this job again.' % (o.place, record.by_hand('success'), record.by_hand('failure')))
        return 1
    try:
        if o.dry_run:
            print(json.dumps(post(draft, True)[0], ensure_ascii=False, indent=1))
            say('%s: dry run, nothing posted.' % o.place)
            return 0
        record.write('pending', 'Posting')
    except NotSent as e:
        say('::error::%s: %s' % (o.place, e))
        return 1
    except (OSError, ValueError) as e:
        say('::error::%s: could not write the record, so nothing was posted (%s)' % (o.place, type(e).__name__))
        return 1
    warning = None
    try:
        what, link, warning = post(draft, False)
        state, text = 'success', 'Posted: ' + what
    except NotSent as e:
        state, text, link = 'failure', 'Not posted. %s' % e, None
    except Unknown as e:
        state, text, link = 'error', 'Not known if it was posted. %s' % e, None
    try:
        record.write(state, text, link)
    except (OSError, ValueError):
        say('::error::%s: %s. The record could not be written; it still says pending.' % (o.place, text))
        return 1
    if warning:
        say('::warning::%s: %s' % (o.place, warning))
    say(('%s: %s' if state == 'success' else '::error::%s: %s') % (o.place, text))
    return 0 if state == 'success' else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

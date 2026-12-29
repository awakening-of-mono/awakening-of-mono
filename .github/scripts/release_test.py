"""Tests of release_text.py and announce.py. Everything stays on this machine: python .github/scripts/release_test.py"""
import contextlib
import http.server
import io
import json
import os
import subprocess
import sys
import tempfile
import threading
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import announce  # noqa: E402
import release_text as rt  # noqa: E402

LOG = '''# Changelog

## [Unreleased]

- Next thing

## [1.1.0] - 2027-01-02

### Added

- A thing, see [the page](docs_site/docs/x.md) and [out](https://example.com)
- @everyone look

### Fixed

- A bug

## [1.0.0] - not released

First.
'''


class Texts(unittest.TestCase):
    def test_tags(self):
        self.assertEqual(rt.parse_tag('v1.2.3'), ('1.2.3', False))
        self.assertEqual(rt.parse_tag('v1.2.3-rc.1'), ('1.2.3-rc.1', True))
        for good in ('v0.0.0', 'v1.2.3-0', 'v1.2.3-10.0', 'v1.2.3-01a', 'v1.2.3-0-1', 'v1.2.3--', 'v1.2.3-rc-2.x'):
            self.assertEqual(rt.parse_tag(good), (good[1:], '-' in good))
        for bad in ('1.2.3', 'v1.2', 'v01.2.3', 'v1.02.3', 'v1.2.3-', 'v1.2.3;x', 'v1.2.3\n', 'v1.2.3-01', 'v1.2.3-rc.01',
                    'v1.2.3-rc.00', 'v1.2.3-rc.', 'v1.2.3-rc..1', 'v1.2.3+1', 'v1.2.3-rc.1+1', 'v1.2.\u0663'):
            with self.assertRaises(rt.Refused):
                rt.parse_tag(bad)

    def test_sections(self):
        body = rt.section(LOG, '1.1.0', False)
        self.assertTrue(body.startswith('### Added') and body.endswith('- A bug'))
        self.assertEqual(rt.section(LOG, '1.2.0-rc.1', True), '- Next thing')
        for version in ('1.0.0', '1.2.0'):  # no date; no section
            with self.assertRaises(rt.Refused):
                rt.section(LOG, version, False)

    def test_links(self):
        out = rt.absolute_links('[a](x/y.md) [b](https://e.com) [c](#d)', 'v1.0.0')
        self.assertEqual(out, '[a](https://github.com/%s/blob/v1.0.0/x/y.md) [b](https://e.com) [c](#d)' % rt.REPO)

    def test_discord_limit(self):
        long = '### Added\n\n' + '\n'.join('- line %d %s' % (i, 'x' * 60) for i in range(80)) + '\n\n### Fixed\n\n- z'
        text = rt.discord_text('v1.1.0', '1.1.0', long, 'Mod API: 2 (unchanged).')
        self.assertLessEqual(len(text), rt.DISCORD_LIMIT)
        self.assertGreater(len(text), 1800)
        self.assertIn('and more in the full notes', text)
        self.assertTrue(text.startswith('@everyone\n**Awakening of Mono 1.1.0 is out**\n'))
        self.assertTrue(text.endswith('/releases/tag/v1.1.0'))

    def test_only_the_first_line_mentions(self):
        body = '- @everyone @here @Everyone\n- <@12> <@!12> <@&12> @[every](x)one\n- me@example.com https://e.com/@name'
        first, rest = rt.discord_text('v1.1.0', '1.1.0', body, 'Mod API: 2.').split('\n', 1)
        self.assertEqual(first, '@everyone')
        self.assertNotRegex(rest, r'(?i)@(everyone|here|[!&]?\d)')
        self.assertIn('- @everyone @here @Everyone\n- <@12> <@!12> <@&12> @everyone\n- me', rest.replace('\u200b', ''))
        self.assertIn('- me@example.com https://e.com/@name\n', rest)
        for n in range(1700, 1900):  # the added characters count too
            text = rt.discord_text('v1.1.0', '1.1.0', '- @here\n' * 20 + '- ' + 'x' * (n - 160), 'Mod API: 2.')
            self.assertLessEqual(len(text), rt.DISCORD_LIMIT)

    def test_no_text_is_refused(self):
        for body in ('', '### Added\n\n### Fixed', '<!-- - later -->', '### Added\n\n<!--\n- later\n-->', '<!-- - open'):
            with self.assertRaises(rt.Refused):
                rt.section('## [Unreleased]\n\n%s\n\n## [1.0.0] - 2027-01-01\n\n- x\n' % body, '1.1.0-rc.1', True)

    def test_shortened(self):
        self.assertEqual(rt.shortened('- a\n- b', 7), '- a\n- b')
        long = '- a\n\n```\n' + 'code\n' * 50 + '```\n\n- b'
        self.assertEqual(rt.shortened(long, 150), '- a\n- ... and more in the full notes')
        self.assertEqual(rt.shortened('- a\n\n### Fixed\n\n- ' + 'x' * 100, 60), '- a\n- ... and more in the full notes')
        for char in ('x', '\U0001F600'):  # the second counts twice
            text = rt.shortened('\n'.join('- ' + char * 60 for _ in range(1000)), rt.REDDIT_LIMIT)
            self.assertTrue(39000 < len(text.encode('utf-16-le')) // 2 <= rt.REDDIT_LIMIT)

    def test_added(self):
        before = '### Added\n\n- One\n- Two, see [What it says](P.md) in the game\n\n### Fixed\n\n- Three\n  more of three'
        self.assertEqual(rt.added(before, before), '')
        after = before.replace('[What it says]', '[what it says]') + '\n- Four\n  more of four\n\n### Other\n\n- Three'
        self.assertEqual(rt.added(after, before), '### Fixed\n\n- Four\n  more of four\n\n### Other\n\n- Three')
        # Similar to an entry that is still there: news.
        self.assertEqual(rt.added('- Fixed a crash on Linux\n- Fixed a crash on Windows', '- Fixed a crash on Linux'),
                         '- Fixed a crash on Windows')

    def test_whole_run_in_a_repository(self):
        with tempfile.TemporaryDirectory() as d:
            def git(*a):
                subprocess.run(['git', '-c', 'user.name=t', '-c', 'user.email=t@example.com', '-c', 'commit.gpgsign=false',
                                '-c', 'tag.gpgsign=false', '-C', d] + list(a), check=True, capture_output=True)

            def put(path, text):
                os.makedirs(os.path.dirname(os.path.join(d, path)) or d, exist_ok=True)
                with open(os.path.join(d, path), 'w', encoding='utf-8') as f:
                    f.write(text)

            def run(*a, **env):
                return subprocess.run([sys.executable, os.path.join(HERE, 'release_text.py')] + list(a), cwd=d, text=True,
                                      encoding='utf-8', capture_output=True, env=dict(os.environ, **env))
            git('init', '-q', '-b', 'main')
            put('CHANGELOG.md', LOG)
            put(rt.API_FILE, 'inline constexpr int kModApiVersion = 2;\n')
            git('add', '.')
            git('commit', '-qm', 'a')
            git('tag', 'v1.0.0')
            put(rt.API_FILE, 'inline constexpr int kModApiVersion = 3;\n')
            git('commit', '-qam', 'b')
            git('tag', 'v1.1.0-rc.1')
            git('commit', '-q', '--allow-empty', '-m', 'c')
            git('tag', 'v1.1.0')
            r = run('check', '--tag', 'v1.1.0', '--main', 'main', GITHUB_OUTPUT=os.path.join(d, 'out'))
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            with open(os.path.join(d, 'out')) as f:
                self.assertEqual(f.read(), 'version=1.1.0\nprerelease=false\nprevious=v1.0.0\n')
            self.assertIn('Mod API: 3 (was 2)', r.stdout)
            self.assertEqual(run('check', '--tag', 'v1.0.0', '--main', 'main').returncode, 1)  # not dated
            self.assertEqual(run('check', '--tag', 'v1.1.0', '--main', 'v1.0.0').returncode, 1)  # not on main
            r = run('draft', '--tag', 'v1.1.0', '--out', 'a.json', '--summary', 's.md')
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            with open(os.path.join(d, 'a.json'), encoding='utf-8') as f:
                a = json.load(f)
            self.assertIn('Mod API: 3 (was 2).', a['discord']['content'])
            self.assertIn('blob/v1.1.0/docs_site/docs/x.md', a['reddit']['body'])
            self.assertEqual(a['reddit']['title'], 'Awakening of Mono 1.1.0 is out')
            self.assertTrue(a['discord']['content'].startswith('@everyone\n**Awakening of Mono 1.1.0 is out**\n\n**Added**'))
            self.assertIn('- @\u200beveryone look', a['discord']['content'])
            self.assertIn('- @everyone look', a['reddit']['body'])  # the changelog's own words, a mention of nobody there
            self.assertEqual(a['reddit']['body'].count('@everyone'), 1)
            self.assertNotIn('test version', json.dumps(a))
            self.assertEqual(run('notes', '--tag', 'v1.1.0', '--out', 'n.md').returncode, 0)
            with open(os.path.join(d, 'n.md'), encoding='utf-8') as f:
                n = f.read()
            for part in ('`awakening_of_mono-1.1.0-blender-addon.zip`', '`awakening_of_mono-1.1.0-vscode.vsix`',
                         'blob/v1.1.0/docs_site/docs/authoring-blender.md#the-add-on)',
                         'blob/v1.1.0/docs_site/docs/getting-started/vscode.md)'):
                self.assertIn(part, n)
                self.assertNotIn(part, json.dumps(a))  # the announcement is for players

            def announced(tag):
                r = run('draft', '--tag', tag, '--out', 'p.json', '--summary', 's.md')
                self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
                with open(os.path.join(d, 'p.json'), encoding='utf-8') as f:
                    p = json.load(f)
                self.assertEqual((p['tag'], p['reddit']['title']),
                                 (tag, 'Awakening of Mono %s is ready for testing' % tag[1:]))
                for text in (p['discord']['content'], p['reddit']['body']):
                    for part in ('test version', '/issues', 'Pre-release Versions', 'Check Now', 'releases/tag/' + tag):
                        self.assertIn(part, text)
                    self.assertNotIn('is out', text)
                self.assertLessEqual(len(p['discord']['content']), rt.DISCORD_LIMIT)
                self.assertTrue(p['discord']['content'].startswith('@everyone\n**Awakening of Mono %s ' % tag[1:]))
                self.assertNotIn('@everyone', p['reddit']['title'] + p['reddit']['body'])
                return p['discord']['content'], p['reddit']['body']

            def tagged(tag, log):
                put('CHANGELOG.md', log)
                git('commit', '-q', '--allow-empty', '-am', tag)
                git('tag', tag)
            tagged('v1.2.0-rc.1', LOG)
            for text in announced('v1.2.0-rc.1'):  # the first one of its version: the whole section
                self.assertIn('Changes in 1.2.0 so far:\n\n- Next thing\n', text)
            tagged('v1.2.0-rc.2', LOG.replace('- Next thing', '- Next thing\n- Newer, see [it](x.md)'))
            discord, reddit = announced('v1.2.0-rc.2')
            self.assertIn('New since 1.2.0-rc.1:\n\n- Newer, see it\n', discord)
            self.assertIn('New since 1.2.0-rc.1:\n\n- Newer, see [it](https://github.com/%s/blob/v1.2.0-rc.2/x.md)\n' % rt.REPO,
                          reddit)
            self.assertNotIn('Next thing', discord + reddit)
            tagged('v1.2.0-rc.3', LOG.replace('- Next thing', '- Next thing\n- Newer, see [it](x.md)\n<!-- note -->'))
            for text in announced('v1.2.0-rc.3'):  # nothing was added that a reader sees
                self.assertIn('Changes in 1.2.0 so far:\n\n- Next thing\n- Newer', text)
            many = '\n'.join('- line %d %s' % (i, 'x' * 60) for i in range(80))
            tagged('v1.2.0-rc.4', LOG.replace('- Next thing', many + '\n<!-- hidden -->'))
            discord, reddit = announced('v1.2.0-rc.4')
            self.assertIn('and more in the full notes', discord)
            self.assertNotIn('hidden', discord + reddit)
            tagged('v1.3.0-rc.1', LOG.replace('- Next thing', '### Fixed'))
            for command in (('check', '--main', 'main'), ('draft', '--out', 'e.json')):  # headings only
                self.assertEqual(run(*command, '--tag', 'v1.3.0-rc.1').returncode, 1)
            self.assertFalse(os.path.exists(os.path.join(d, 'e.json')))


class Fake(http.server.BaseHTTPRequestHandler):
    """GitHub's statuses, a Discord webhook and the Reddit app, on this machine."""
    def log_message(self, *a):
        pass

    def answer(self, code, body, **head):
        self.send_response(code)
        for k, v in head.items():
            self.send_header(k.replace('_', '-'), v)
        self.end_headers()
        self.wfile.write(json.dumps(body).encode())

    def do_GET(self):
        self.answer(200, self.server.statuses[::-1])

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        if '/statuses/' in self.path:
            if self.server.lose and body['state'] != 'pending':
                return self.answer(502, {})
            self.server.statuses.append(body)
            return self.answer(201, body)
        code = self.server.codes.pop(0) if self.server.codes else 200
        self.server.posts.append((self.path, body, self.headers.get('Authorization')))
        if code == 429:
            return self.answer(429, {}, Retry_After='0')
        self.answer(code, {'id': '1', 'mention_everyone': self.server.notifies, 'status': 'posted', 'url': 'https://www.reddit.com/r/x/1'} if code == 200 else {})


class Posting(unittest.TestCase):
    def setUp(self):
        self.s = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Fake)
        self.s.statuses, self.s.posts, self.s.codes, self.s.lose = [], [], [], False
        self.s.notifies = True
        threading.Thread(target=self.s.serve_forever, daemon=True).start()
        base = 'http://127.0.0.1:%d' % self.s.server_port
        self.old = dict(os.environ)
        os.environ.pop('GITHUB_STEP_SUMMARY', None)
        os.environ.update(AOM_ANNOUNCE_TEST='1', GITHUB_API_URL=base, GITHUB_REPOSITORY='o/r', AOM_COMMIT='abc',
                          GITHUB_TOKEN='t', DISCORD_WEBHOOK_URL=base + '/hook-SECRET', REDDIT_ENDPOINT_URL=base + '/reddit',
                          REDDIT_ENDPOINT_TOKEN='TOKEN')
        fd, self.file = tempfile.mkstemp(suffix='.json')
        with os.fdopen(fd, 'w') as f:
            json.dump({'tag': 'v1.1.0', 'discord': {'content': 'hi @everyone'}, 'reddit': {'title': 'T', 'body': 'B'}}, f)
        self.sleep, announce.time.sleep = announce.time.sleep, lambda s: None

    def tearDown(self):
        announce.time.sleep = self.sleep
        self.s.shutdown()
        self.s.server_close()
        os.environ.clear()
        os.environ.update(self.old)
        os.remove(self.file)

    def run_it(self, place, *more):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = announce.main([place, self.file] + list(more))
        self.assertNotIn('SECRET', out.getvalue())
        self.assertNotIn('TOKEN', out.getvalue())
        self.said = out.getvalue()
        return code

    def states(self):
        return [(s['context'], s['state']) for s in self.s.statuses]

    def test_posts_once(self):
        self.assertEqual([self.run_it('discord'), self.run_it('discord')], [0, 0])
        self.assertEqual(len(self.s.posts), 1)
        self.assertEqual(self.s.posts[0][1]['allowed_mentions'], {'parse': ['everyone']})
        self.assertEqual(self.states(), [('announce/discord/v1.1.0', 'pending'), ('announce/discord/v1.1.0', 'success')])

    def test_prerelease_has_its_own_record(self):
        self.assertEqual(self.run_it('reddit'), 0)
        with open(self.file, 'w') as f:
            json.dump({'tag': 'v1.1.0-rc.3', 'discord': {'content': 'hi'}, 'reddit': {'title': 'T', 'body': 'B'}}, f)
        self.assertEqual([self.run_it('reddit'), self.run_it('reddit')], [0, 0])
        self.assertEqual([p[1]['id'] for p in self.s.posts], ['v1.1.0', 'v1.1.0-rc.3'])
        self.assertEqual(self.states()[-1], ('announce/reddit/v1.1.0-rc.3', 'success'))

    def test_empty_or_too_long_is_not_sent(self):
        for text, title in ((' ', 'T'), ('x' * 40001, 'T'), ('x', ' '), ('x', 'T' * 301)):
            with open(self.file, 'w') as f:
                json.dump({'tag': 'v1.1.0', 'discord': {'content': text}, 'reddit': {'title': title, 'body': text}}, f)
            self.assertEqual(self.run_it('reddit'), 1)
            if text != 'x':
                self.assertEqual(self.run_it('discord'), 1)
        self.assertEqual(self.s.posts, [])
        self.assertEqual({s for _, s in self.states()}, {'pending', 'failure'})

    def test_notified_nobody_is_a_warning(self):
        self.assertEqual(self.run_it('discord'), 0)
        self.assertNotIn('::warning::', self.said)
        self.s.statuses, self.s.notifies = [], False
        self.assertEqual(self.run_it('discord'), 0)
        self.assertIn('::warning::discord: the post is up, but it notified nobody', self.said)
        self.assertEqual(self.states()[-1][1], 'success')
        self.assertEqual(self.run_it('discord'), 0)
        self.assertEqual(len(self.s.posts), 2)  # the rerun posted nothing
        self.assertEqual(self.run_it('reddit'), 0)
        self.assertNotIn('::warning::', self.said)

    def test_places_are_apart(self):
        self.s.codes = [404]
        self.assertEqual([self.run_it('discord'), self.run_it('reddit')], [1, 0])
        self.assertEqual(self.s.posts[1][2], 'bearer TOKEN')
        self.assertEqual(self.s.statuses[-1]['target_url'], 'https://www.reddit.com/r/x/1')
        self.assertEqual([self.run_it('discord'), self.run_it('reddit')], [0, 0])  # the rerun posts only the missing one
        self.assertEqual([p[0] for p in self.s.posts], ['/hook-SECRET?wait=true', '/reddit', '/hook-SECRET?wait=true'])

    def test_unclear_answer_stops_a_rerun(self):
        self.s.codes = [502]
        self.assertEqual([self.run_it('discord'), self.run_it('discord')], [1, 1])
        self.assertEqual(len(self.s.posts), 1)

    def test_posted_but_record_lost_stops_a_rerun(self):
        self.s.lose = True
        self.assertEqual([self.run_it('discord'), self.run_it('discord')], [1, 1])
        self.assertEqual(len(self.s.posts), 1)

    def test_rate_limit_is_waited_out(self):
        self.s.codes = [429, 200]
        self.assertEqual(self.run_it('discord'), 0)
        self.assertEqual(len(self.s.posts), 2)

    def test_no_connection_may_be_tried_again(self):
        os.environ['DISCORD_WEBHOOK_URL'] = 'http://127.0.0.1:1/x'
        self.assertEqual(self.run_it('discord'), 1)
        self.assertEqual(self.states()[-1][1], 'failure')

    def test_wrong_address_is_refused(self):
        for url in ('', 'http://discord.com/api/webhooks/1/a', 'https://discord.com.evil.example/api/webhooks/1/a'):
            os.environ['DISCORD_WEBHOOK_URL'] = url
            self.assertEqual(self.run_it('discord'), 1)
        self.assertEqual(self.s.posts, [])

    def test_no_reddit_app_leaves_it_to_a_person(self):
        del os.environ['REDDIT_ENDPOINT_URL']
        self.assertEqual(self.run_it('reddit'), 0)
        self.assertEqual((self.s.posts, self.s.statuses), ([], []))

    def test_dry_run_sends_nothing(self):
        self.assertEqual([self.run_it('discord', '--dry-run'), self.run_it('reddit', '--dry-run')], [0, 0])
        self.assertEqual((self.s.posts, self.s.statuses), ([], []))


if __name__ == '__main__':
    unittest.main()

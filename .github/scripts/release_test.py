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
        self.assertTrue(text.endswith('/releases/tag/v1.1.0'))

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
            self.assertEqual(run('draft', '--tag', 'v1.1.0-rc.1', '--out', 'x').returncode, 1)  # never announced
            r = run('draft', '--tag', 'v1.1.0', '--out', 'a.json', '--summary', 's.md')
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            with open(os.path.join(d, 'a.json'), encoding='utf-8') as f:
                a = json.load(f)
            self.assertIn('Mod API: 3 (was 2).', a['discord']['content'])
            self.assertIn('blob/v1.1.0/docs_site/docs/x.md', a['reddit']['body'])
            self.assertEqual(run('notes', '--tag', 'v1.1.0', '--out', 'n.md').returncode, 0)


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
        self.answer(code, {'id': '1', 'status': 'posted', 'url': 'https://www.reddit.com/r/x/1'} if code == 200 else {})


class Posting(unittest.TestCase):
    def setUp(self):
        self.s = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Fake)
        self.s.statuses, self.s.posts, self.s.codes, self.s.lose = [], [], [], False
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
        return code

    def states(self):
        return [(s['context'], s['state']) for s in self.s.statuses]

    def test_posts_once(self):
        self.assertEqual([self.run_it('discord'), self.run_it('discord')], [0, 0])
        self.assertEqual(len(self.s.posts), 1)
        self.assertEqual(self.s.posts[0][1]['allowed_mentions'], {'parse': []})
        self.assertEqual(self.states(), [('announce/discord/v1.1.0', 'pending'), ('announce/discord/v1.1.0', 'success')])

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

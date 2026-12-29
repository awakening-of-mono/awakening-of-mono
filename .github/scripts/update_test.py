"""Tests of update_manifest.py and update_key.py, with throwaway keys: python .github/scripts/update_test.py"""
import contextlib
import glob
import hashlib
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import release_text as rt  # noqa: E402
import update_key  # noqa: E402
import update_manifest as um  # noqa: E402

LOG = '''# Changelog

## [Unreleased]

- Next thing

## [1.1.0] - 2027-01-02

### Added

- A "thing" \\ caf\u00e9 \u65e5\u672c, see [the page](docs_site/docs/x.md)
'''


class Updates(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        self.temp = self.path('temp')  # where sign() puts the key for a moment
        os.mkdir(self.temp)
        self.old_temp, tempfile.tempdir = tempfile.tempdir, self.temp
        self.addCleanup(setattr, tempfile, 'tempdir', self.old_temp)
        self.files = self.path('files')
        os.mkdir(self.files)
        self.put('log.md', LOG.encode())
        self.addCleanup(setattr, rt, 'CHANGELOG', rt.CHANGELOG)
        rt.CHANGELOG = self.path('log.md')
        self.addCleanup(os.environ.pop, um.KEY_VARIABLE, None)
        os.environ.pop(um.KEY_VARIABLE, None)
        self.keys = self.path('keys.inc')

    def path(self, name):
        return os.path.join(self.dir.name, name)

    def put(self, name, data):
        with open(self.path(name), 'wb') as f:
            f.write(data)

    def packages(self, version):
        for ending in um.FILES.values():
            self.put('files/awakening_of_mono-%s-%s' % (version, ending), ending.encode() * 1000)

    def run_it(self, main, *args):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = main(list(args) + ['--keys', self.keys])
        return code, out.getvalue()

    def manifest(self, *args):
        code, out = self.run_it(um.main, *args)
        self.assertNotIn('PRIVATE', out)
        return code, out

    def key(self, name):
        """A new throwaway key; returns its line for the list."""
        code, out = self.run_it(update_key.main, 'create', '--key', self.path(name))
        self.assertEqual(code, 0, out)
        self.assertNotIn('PRIVATE', out)
        return out[out.index('    {'):]

    def secret(self, name):
        with open(self.path(name)) as f:
            os.environ[um.KEY_VARIABLE] = f.read()

    def signed(self):
        self.packages('1.1.0')
        self.assertEqual(self.manifest('write', '--tag', 'v1.1.0', '--files', self.files)[0], 0)
        self.assertEqual(self.manifest('sign', '--files', self.files)[0], 0)
        self.assertEqual(os.listdir(self.temp), [])

    def verify(self):
        return self.manifest('verify', '--files', self.files)[0]

    def test_manifest(self):
        self.packages('1.1.0')
        for ending in ('blender-addon.zip', 'vscode.vsix'):  # beside the packages, and not for the updater
            self.put('files/awakening_of_mono-1.1.0-' + ending, b'x')
        self.assertEqual(self.manifest('write', '--tag', 'v1.1.0', '--files', self.files)[0], 0)
        with open(self.path('files/update.json'), encoding='utf-8') as f:
            m = json.load(f)
        self.assertEqual(list(m), ['format', 'version', 'tag', 'prerelease', 'date', 'page', 'notes', 'files'])
        self.assertEqual((m['format'], m['version'], m['tag'], m['prerelease'], m['date']),
                         (1, '1.1.0', 'v1.1.0', False, '2027-01-02'))
        self.assertEqual(m['page'], 'https://github.com/%s/releases/tag/v1.1.0' % rt.REPO)
        self.assertIn('- A "thing" \\ caf\u00e9 \u65e5\u672c, see [the page](https://', m['notes'])
        self.assertEqual(sorted(m['files']), sorted(um.FILES))
        zip_ = m['files']['windows-x86_64-zip']
        data = b'windows-x86_64.zip' * 1000
        name = 'awakening_of_mono-1.1.0-windows-x86_64.zip'
        self.assertEqual(zip_, {'name': name, 'size': len(data), 'sha256': hashlib.sha256(data).hexdigest(),
                                'url': 'https://github.com/%s/releases/download/v1.1.0/%s' % (rt.REPO, name)})

    def test_prerelease(self):
        self.packages('1.2.0-rc.1')
        code, out = self.manifest('write', '--tag', 'v1.2.0-rc.1', '--files', self.files)
        self.assertEqual(code, 0, out)
        m = json.loads(out)
        self.assertEqual((m['version'], m['prerelease'], m['notes']), ('1.2.0-rc.1', True, '- Next thing'))
        self.assertRegex(m['date'], r'^\d{4}-\d\d-\d\d$')

    def test_missing_or_empty_package(self):
        self.packages('1.1.0')
        apk = 'files/awakening_of_mono-1.1.0-android-arm64.apk'
        self.put(apk, b'')
        self.assertEqual(self.manifest('write', '--tag', 'v1.1.0', '--files', self.files)[0], 1)
        os.remove(self.path(apk))
        self.assertEqual(self.manifest('write', '--tag', 'v1.1.0', '--files', self.files)[0], 1)
        self.assertFalse(os.path.exists(self.path('files/update.json')))

    def test_too_long(self):
        self.packages('1.1.0')
        self.put('log.md', b'## [1.1.0] - 2027-01-02\n\n' + b'x' * um.SIZE_LIMIT)
        self.assertEqual(self.manifest('write', '--tag', 'v1.1.0', '--files', self.files)[0], 1)

    def test_sign_and_verify(self):
        self.put('keys.inc', b'// The keys.\n' + self.key('a.pem').encode())
        self.secret('a.pem')
        self.signed()
        self.assertEqual(self.verify(), 0)
        with open(self.path('files/update.json'), 'rb') as f:
            good = f.read()
        for bad in (good.replace(b'1.1.0', b'1.1.1', 1), good + b'\n', good.replace(b'\n', b'\r\n'), b''):
            self.put('files/update.json', bad)
            self.assertEqual(self.verify(), 1)
        self.put('files/update.json', good)
        self.assertEqual(self.verify(), 0)
        with open(self.path('files/update.json.sig'), 'rb') as f:
            signature = f.read()
        self.assertEqual(len(signature), 64)
        for bad in (bytes([signature[0] ^ 1]) + signature[1:], signature[:-1], signature + b'\n', bytes(64)):
            self.put('files/update.json.sig', bad)
            self.assertEqual(self.verify(), 1)

    def test_secret_with_windows_line_ends(self):
        self.put('keys.inc', self.key('a.pem').encode())
        self.secret('a.pem')
        os.environ[um.KEY_VARIABLE] = '\r\n'.join(os.environ[um.KEY_VARIABLE].split('\n'))
        self.signed()
        self.assertEqual(self.verify(), 0)

    def test_two_keys(self):
        a, b = self.key('a.pem'), self.key('b.pem')
        self.key('other.pem')
        self.put('keys.inc', (a + b).encode())
        for name, code in (('a.pem', 0), ('b.pem', 0), ('other.pem', 1)):
            self.secret(name)
            self.signed()
            self.assertEqual(self.verify(), code)
            self.assertEqual(self.run_it(update_key.main, 'check', '--key', self.path(name))[0], code)

    def test_no_secret_or_a_wrong_one(self):
        self.put('files/update.json', b'{}')
        code, out = self.manifest('sign', '--files', self.files)
        self.assertEqual(code, 1)
        self.assertIn('Set the secret UPDATE_SIGNING_KEY', out)
        rsa = subprocess.run(['openssl', 'genpkey', '-algorithm', 'RSA'], capture_output=True, text=True).stdout
        self.assertIn('PRIVATE', rsa)
        for wrong in ('SECRETWORD', rsa):
            os.environ[um.KEY_VARIABLE] = wrong
            code, out = self.manifest('sign', '--files', self.files)
            self.assertEqual(code, 1)
            self.assertNotIn('SECRETWORD', out)
            self.assertEqual(os.listdir(self.temp), [])
        self.assertEqual(glob.glob(self.path('files/*.sig')), [])

    def test_key_list(self):
        good = self.key('a.pem')
        zero = '{' + '0x00, ' * 32 + '},\n'
        self.assertEqual(self.manifest('check-keys')[0], 1)  # no file
        for text, code in ((good, 0), ('', 1), (zero, 1), (good + zero, 1), (good + good, 1), ('// ' + good, 1),
                           (good.replace('0x', '', 1), 1), ('{0x01, 0x02},', 1), (good + 'x', 1)):
            self.put('keys.inc', text.encode())
            self.assertEqual(self.manifest('check-keys')[0], code, text)

    def test_low_order_keys(self):
        p, d = um.P, -121665 * pow(121666, -1, um.P) % um.P

        def add(a, b):
            (x1, y1), (x2, y2) = a, b
            t = d * x1 * x2 * y1 * y2
            return ((x1 * y2 + x2 * y1) * pow(1 + t, -1, p) % p, (y1 * y2 + x1 * x2) * pow(1 - t, -1, p) % p)

        def point(y):
            u, v = (y * y - 1) % p, (d * y * y + 1) % p
            x = pow(u * pow(v, -1, p), (p + 3) // 8, p)
            if (v * x * x - u) % p:
                x = x * pow(2, (p - 1) // 4, p) % p
            self.assertEqual((v * x * x - u) % p, 0)
            return x, y % p

        points = set()
        for y in um.LOW_ORDER:
            x, y = point(y)
            q = (x, y)
            for _ in range(3):
                q = add(q, q)
            self.assertEqual(q, (0, 1))
            points |= {(x, y), (-x % p, y)}
        self.assertEqual(len(points), 8)  # all there are
        ys = [y + n for y in um.LOW_ORDER for n in (0, p) if y + n < 2 ** 255]
        self.assertEqual(len(ys), 7)
        for y in ys:
            for sign in (0, 1 << 255):
                key = (y + sign).to_bytes(32, 'little')
                self.assertTrue(um.low_order(key))
                self.put('keys.inc', update_key.line(key).encode())
                self.assertEqual(self.manifest('check-keys')[0], 1)
        # The base point has a large order, and so has a key of openssl's.
        self.put('keys.inc', update_key.line(b'\x58' + b'\x66' * 31).encode())
        self.assertEqual(self.manifest('check-keys')[0], 0)
        self.put('keys.inc', self.key('a.pem').encode())
        self.assertEqual(self.manifest('check-keys')[0], 0)

    def test_key_file_of_low_order(self):
        class Answer:
            returncode, stdout = 0, um.DER_HEAD + bytes([1]) + bytes(31)
        self.addCleanup(setattr, um, 'openssl', um.openssl)
        um.openssl = lambda *args: Answer
        self.assertEqual(self.run_it(update_key.main, 'public', '--key', 'x')[0], 1)

    def test_key_is_never_replaced_or_made_in_a_checkout(self):
        self.key('a.pem')
        with open(self.path('a.pem')) as f:
            before = f.read()
        self.assertEqual(self.run_it(update_key.main, 'create', '--key', self.path('a.pem'))[0], 1)
        with open(self.path('a.pem')) as f:
            self.assertEqual(f.read(), before)
        subprocess.run(['git', 'init', '-q', self.path('repo')], check=True)
        inside = self.path('repo/b.pem')
        self.assertEqual(self.run_it(update_key.main, 'create', '--key', inside)[0], 1)
        self.assertFalse(os.path.exists(inside))


if __name__ == '__main__':
    unittest.main()

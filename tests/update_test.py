"""A whole update against a server on this machine: python tests/update_test.py TEST_UPDATE [TEST_UPDATE_RELEASE]

test_update stands in for the game: it is installed as one with a player's files beside it, finds the newer version,
downloads it (through a redirect to another host name), swaps the files, itself included, and starts the new one. Then
what must not be installed, and leaving the game while a request hangs. Needs openssl 3. The key is made for the run.
"""
import hashlib
import http.server
import io
import json
import os
import shutil
import socket
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import zipfile

WINDOWS = os.name == 'nt'
PLAYER = {'saves/page01/save.dat': b'save', 'game_data/NICO.DAT': b'disc', 'characters/mono/a.bin': b'character',
          'mods/m/mod': b'{}', 'texture_packs/p/t.dds': b'texture', 'Screenshots/1.png': b'photo',
          'aom_settings.ini': b'language = 1\n'}
STATE = ['Idle', 'Checking', 'UpToDate', 'Available', 'Downloading', 'Verifying', 'Ready', 'WaitingForPermission',
         'WaitingForInstaller', 'Failed']
FAIL = ['None', 'Offline', 'Untrusted', 'Server', 'Signature', 'NewerFormat', 'Damaged', 'NoSpace', 'NotWritable',
        'NoPackage', 'Busy', 'NotAllowed', 'Install']
failures = []


def check(ok, what):
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)
    if not ok:
        failures.append(what)


class Server(http.server.ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self):
        super().__init__(('127.0.0.1', 0), Handler)
        self.files, self.asked, self.agents = {}, [], set()
        threading.Thread(target=self.serve_forever, daemon=True).start()

    def handle_error(self, request, client_address):
        pass  # a game that left


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        s = self.server
        s.asked.append(self.path)
        s.agents.add(self.headers.get('User-Agent'))
        s.headers = dict(self.headers)
        body = s.files.get(self.path)
        if body is None:
            return self.send_error(404)
        if isinstance(body, str):
            self.send_response(302)
            self.send_header('Location', body)
            self.send_header('Content-Length', '0')
            return self.end_headers()
        kind, data = body if isinstance(body, tuple) else ('plain', body)
        if kind == 'error':
            return self.send_error(data)
        if kind == 'continue':
            while True:
                self.wfile.write(b'HTTP/1.1 100 Continue\r\n\r\n' * 1000)
        self.send_response(200)
        if kind == 'chunked':
            self.protocol_version = 'HTTP/1.1'
        self.send_header(*(('Transfer-Encoding', 'chunked') if kind == 'chunked' else ('Content-Length', str(len(data)))))
        self.end_headers()
        if kind == 'chunked':
            for i in range(0, len(data), 1000):
                part = data[i:i + 1000]
                self.wfile.write(b'%x\r\n' % len(part) + part + b'\r\n')
            self.wfile.write(b'0\r\n\r\n')
        elif kind == 'drip':
            for i in range(len(data)):
                self.wfile.write(data[i:i + 1])
                time.sleep(0.3)
        elif kind == 'hang':
            self.wfile.write(data[:len(data) // 2])
            self.wfile.flush()
            time.sleep(30)
        elif kind == 'short':
            self.wfile.write(data[:len(data) // 2])
        else:
            self.wfile.write(data)


class Key:
    def __init__(self, folder, name):
        self.path = os.path.join(folder, name + '.pem')
        self.run('genpkey', '-algorithm', 'ED25519', '-out', self.path)
        self.public = self.run('pkey', '-in', self.path, '-pubout', '-outform', 'DER')[-32:].hex()

    @staticmethod
    def run(*args):
        return subprocess.run(('openssl',) + args, check=True, capture_output=True, stdin=subprocess.DEVNULL).stdout

    def sign(self, data):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 'data')
            write(path, data)
            return self.run('pkeyutl', '-sign', '-inkey', self.path, '-rawin', '-in', path)


def write(path, data, mode=0o644):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)
    os.chmod(path, mode)


def read(path):
    with open(path, 'rb') as f:
        return f.read()


def tree(root):
    out = {}
    for folder, _, names in os.walk(root):
        for n in names:
            p = os.path.join(folder, n)
            name = os.path.relpath(p, root).replace('\\', '/')
            out[name] = b'-> ' + os.readlink(p).encode() if os.path.islink(p) else read(p)
    return {n: d for n, d in out.items() if not n.startswith(('.aom_update', '.aom_files'))}


APPRUN = b'#!/bin/sh\nexec "$(dirname "$(readlink -f "$0")")/usr/bin/awakening_of_mono" "$@"\n'


def package(kind, program, version):
    """The files of one version, without the folder an archive has them in."""
    data = b'version ' + version.encode()
    if kind == 'windows-x86_64-zip':
        return {'awakening_of_mono.exe': program + data, 'README.txt': data, 'assets/text/en.bin': data * 5000}
    return {'AppRun': APPRUN, 'README.txt': data, 'usr/bin/awakening_of_mono': program + data,
            'usr/bin/assets/text/en.bin': data * 5000}


def archive(kind, files, version):
    out, top = io.BytesIO(), 'awakening_of_mono-%s/' % version
    if kind.endswith('zip'):
        with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
            for n, d in files.items():
                z.writestr(top + n, d)
    else:
        with tarfile.open(fileobj=out, mode='w:gz', format=tarfile.GNU_FORMAT) as t:
            for n, d in files.items():
                i = tarfile.TarInfo(top + n)
                i.size, i.mode = len(d), 0o755 if n in ('AppRun', 'usr/bin/awakening_of_mono') else 0o644
                t.addfile(i, io.BytesIO(d))
            i = tarfile.TarInfo(top + '.DirIcon')
            i.type, i.linkname = tarfile.SYMTYPE, 'README.txt'
            t.addfile(i)
    return out.getvalue()


class Run:
    """One installed copy, one server with one newer release, one start of the game."""

    def __init__(self, work, kind, exe, key):
        self.dir, self.kind, self.key = tempfile.mkdtemp(dir=work), kind, key
        self.exe = read(exe)
        self.server = Server()
        self.url = 'http://127.0.0.1:%d' % self.server.server_port
        self.env = {k: v for k, v in os.environ.items() if not k.startswith('AOM_')}
        self.root = os.path.join(self.dir, 'Mono é' if WINDOWS else 'Mono game')
        self.data = self.root + ('/usr/bin' if 'targz' in kind else '')
        if kind.endswith('appimage'):
            # An AppImage is a program with three bytes of its own in the ELF header's padding.
            image = lambda v: self.exe[:8] + b'AI\2' + self.exe[11:] + b'version ' + v.encode()
            self.program = os.path.join(self.dir, 'mount/usr/bin/awakening_of_mono')
            self.image = os.path.join(self.root, 'Mono.AppImage')
            write(self.program, self.exe, 0o755)
            write(self.image, image('1.0.0'), 0o755)
            self.env.update(APPIMAGE=self.image, APPDIR=os.path.join(self.dir, 'mount'))
            self.new, self.asset = {'Mono.AppImage': image('1.1.0')}, image('1.1.0')
        else:
            for n, d in package(kind, self.exe, '1.0.0').items():
                write(os.path.join(self.root, n), d, 0o755)
            self.program = os.path.join(self.data, 'awakening_of_mono' + ('.exe' if WINDOWS else ''))
            self.new = package(kind, self.exe, '1.1.0')
            self.asset = archive(kind, self.new, '1.1.0')
            if 'targz' in kind:
                self.new['.DirIcon'] = b'-> README.txt'
        for n, d in PLAYER.items():
            write(os.path.join(self.data, n), d)
        self.before = tree(self.root)
        self.publish('1.1.0')

    def publish(self, version, folder='/latest/download/', key=None, **changes):
        m = {'format': 1, 'version': version, 'tag': 'v' + version, 'prerelease': '-' in version, 'date': '2027-01-02',
             'page': 'https://github.com/awakening-of-mono/awakening-of-mono/releases/tag/v' + version, 'notes': '### New\n',
             'files': {self.kind: {'name': 'package', 'url': self.url + '/package', 'size': len(self.asset),
                                   'sha256': hashlib.sha256(self.asset).hexdigest()}}}
        m.update(changes)
        text = json.dumps(m).encode()
        f = self.server.files
        f[folder + 'update.json'], f[folder + 'update.json.sig'] = text, (key or self.key).sign(text)
        # GitHub sends the files to another host.
        f['/package'] = self.url.replace('127.0.0.1', 'localhost') + '/stored'
        f['/stored'] = self.asset

    def start(self, up_to='install', *args, **env):
        e = dict(self.env, AOM_UPDATE_URL=self.url, AOM_UPDATE_KEY=self.key.public, AOM_UPDATE_VERSION='1.0.0',
                 AOM_UPDATE_AUTORUN=up_to, **env)
        begin = time.monotonic()
        r = subprocess.run([self.program, '--game', *args], env=e, capture_output=True, text=True, timeout=120,
                           cwd=self.dir, creationflags=0x08000000 if WINDOWS else 0)
        self.seconds, self.out = time.monotonic() - begin, r.stdout
        self.log = r.stdout + r.stderr
        words = r.stdout.split()
        self.state, self.fail = STATE[int(words[5])], FAIL[int(words[7])]
        return self

    def end(self):
        self.server.shutdown()
        self.server.server_close()
        shutil.rmtree(self.dir, ignore_errors=True)

    def unchanged(self):
        return tree(self.root) == self.before

    def updated(self):
        return tree(self.root) == {**self.before, **self.new}


def main():
    exe = os.path.abspath(sys.argv[1])
    kinds = ['windows-x86_64-zip'] if WINDOWS else ['linux-x86_64-targz', 'linux-x86_64-appimage']
    work = tempfile.mkdtemp(prefix='aom_update_test_')
    try:
        key, other = Key(work, 'key'), Key(work, 'other')
        for kind in kinds:
            def case(what, change, state, fail='None', up_to='install', args=(), then=None, **env):
                r = Run(work, kind, exe, key)
                change(r)
                r.start(up_to, *args, **env)
                ok = (r.state, r.fail) == (state, fail) and r.unchanged() and (then is None or then(r))
                check(ok, '%s: %s' % (kind, what))
                if not ok:
                    print('      %s %s, unchanged %s\n%s' % (r.state, r.fail, r.unchanged(), r.log))
                r.end()

            r = Run(work, kind, exe, key).start()
            ok = r.updated() and 'swapped: 1' in r.out and 'second run' in r.out
            check(ok, kind + ': a whole update; the new version started and the player\'s files are as they were')
            if not ok:
                print(r.log, sorted(tree(r.root)))
            check(r.server.agents == {'AwakeningOfMono-Updater'} and '/stored' in r.server.asked and
                  not {'Cookie', 'Accept-Language', 'Referer'} & set(r.server.headers), kind + ': what a request tells')
            # Windows deletes no running program, and the one that swapped the files runs until the new one ends.
            subprocess.run([r.program, '--game'], env=r.env, capture_output=True,
                           creationflags=0x08000000 if WINDOWS else 0)
            check(not os.path.exists(os.path.join(r.root, '.aom_update')), kind + ': the start after it leaves nothing over')
            r.end()

            if 'appimage' in kind:
                # The mount folder of this test is a plain one, as after --appimage-extract-and-run.
                r = Run(work, kind, exe, key).start(AOM_TEST_LIST='extracted')
                ok = r.updated() and 'swapped: 1' in r.out and 'extracted 1' in r.out
                check(ok, kind + ': an AppImage that was started extracted tries and starts the new one so too')
                if not ok:
                    print(r.log)
                r.end()

            nothing = lambda r: None

            def edit(path, new):
                return lambda r: r.server.files.__setitem__(path, new(r.server.files[path]))
            latest = '/latest/download/update.json'
            case('only a check', nothing, 'Available', up_to='check', then=lambda r: '/package' not in r.server.asked)
            case('the same version', lambda r: r.publish('1.0.0'), 'UpToDate')
            case('an older version', lambda r: r.publish('0.9.0'), 'UpToDate')
            case('a pre-release in the stable channel', lambda r: r.publish('1.1.0-rc.1'), 'UpToDate')
            case('no update.json', lambda r: r.server.files.clear(), 'UpToDate')
            case('a changed manifest', edit(latest, lambda d: d.replace(b'1.1.0', b'1.1.1')), 'Failed', 'Signature')
            case('a manifest signed with another key', lambda r: r.publish('1.1.0', key=other), 'Failed', 'Signature')
            case('no signature', lambda r: r.server.files.pop(latest + '.sig'), 'Failed', 'Server')
            case('a signature that is too long', edit(latest + '.sig', lambda d: d + b'x'), 'Failed', 'Server')
            case('a manifest over 64 KiB', lambda r: r.publish('1.1.0', notes='x' * 65536), 'Failed', 'Server')
            case('a manifest close to it', lambda r: r.publish('1.1.0', notes='x' * 60000), 'Available', up_to='check')
            case('a newer format', lambda r: r.publish('1.1.0', format=2), 'Failed', 'NewerFormat')
            case('a server error', edit(latest, lambda d: ('error', 500)), 'Failed', 'Server')
            case('a redirect loop', edit(latest, lambda d: latest), 'Failed', 'Server')
            case('no package for this system', lambda r: r.publish('1.1.0', files={}), 'Available',
                 then=lambda r: 'ingame 0 why %d' % FAIL.index('NoPackage') in r.out)
            case('a changed package', edit('/stored', lambda d: d[:-9] + bytes([d[-9] ^ 1]) + d[-8:]), 'Failed', 'Damaged')
            def broken(r):
                program = r.exe[:5000]
                if 'appimage' in kind:
                    r.asset = program[:8] + b'AI\2' + program[11:]
                else:
                    r.asset = archive(kind, package(kind, program, '1.1.0'), '1.1.0')
                r.publish('1.1.0')
            case('a new version whose program cannot start', broken, 'Failed', 'Install')
            case('a new version that ends with an error', nothing, 'Failed', 'Install', AOM_TEST_LIST='fail')
            case('a longer package', edit('/stored', lambda d: d + b'x'), 'Failed', 'Damaged')
            case('a package cut short', edit('/stored', lambda d: ('short', d)), 'Failed', 'Offline')
            case('a chunked answer', edit('/stored', lambda d: ('chunked', d)), 'Ready', up_to='download')
            case('leaving without the finished download', nothing, 'Ready', up_to='download',
                 then=lambda r: 'package kept 0, free for another run 1' in r.out)
            case('leaving in a download that hangs', edit('/stored', lambda d: ('hang', d)), 'Downloading',
                 args=('quit', '1500'), then=lambda r: r.seconds < 5 and int(r.out.split(' ms\n')[0].split()[-1]) < 1100)
            case('leaving in a check that hangs', edit(latest, lambda d: ('hang', d)), 'Checking',
                 args=('quit', '1500'), then=lambda r: r.seconds < 5)
            # The answer that ends it differs: WinHTTP gives up at its own limit.
            case('a server that never comes to its answer', edit(latest, lambda d: ('continue', d)), 'Failed',
                 'Offline' if WINDOWS else 'Server', then=lambda r: r.seconds < 5)
            if kind == kinds[0]:
                case('a manifest that would take minutes', edit(latest, lambda d: ('drip', d)), 'Failed', 'Offline',
                     args=('quit', '65000'))
                r = Run(work, kind, exe, key)
                r.server.files['/drip'] = ('drip', b'x' * 40)
                results = []
                for limit in '2000', '0':
                    begin = time.monotonic()
                    get = subprocess.run([exe, '--get', r.url + '/drip', limit], capture_output=True, text=True,
                                         creationflags=0x08000000 if WINDOWS else 0)
                    results.append((get.returncode, int(time.monotonic() - begin) // 5))
                check(results == [(1, 0), (0, 2)], 'a time for the whole answer, and none: %s' % results)
                r.end()
            # A listening socket nobody answers on.
            silent = socket.create_server(('127.0.0.1', 0))
            case('leaving with a server that says nothing',
                 lambda r: setattr(r, 'url', 'http://127.0.0.1:%d' % silent.getsockname()[1]), 'Checking',
                 args=('quit', '1500'), then=lambda r: r.seconds < 5)
            port = silent.getsockname()[1]
            silent.close()
            case('no server', lambda r: setattr(r, 'url', 'http://127.0.0.1:%d' % port), 'Failed', 'Offline')

            def two(r):
                r.server.files.clear()
                r.server.files['/api/releases'] = json.dumps(
                    [{'tag_name': 'v1.0.0'}, {'tag_name': 'v1.2.0-rc.1', 'prerelease': True}, {'tag_name': 'v1.1.0'},
                     {'tag_name': 'v1.3.0-rc.1', 'prerelease': True}]).encode()
                r.publish('1.1.0', '/download/v1.1.0/')
                r.publish('1.2.0-rc.1', '/download/v1.2.0-rc.1/')
            newest = lambda v: lambda r: 'version %s ' % v in r.out
            case('the pre-release channel', two, 'Available', up_to='check', then=newest('1.2.0-rc.1'),
                 AOM_UPDATE_PRERELEASE='1')
            case('another release\'s manifest under a tag',
                 lambda r: (two(r), r.publish('1.1.0', '/download/v1.3.0-rc.1/')), 'Failed', 'Server',
                 AOM_UPDATE_PRERELEASE='1')
            case('the pre-release channel without its list',
                 lambda r: r.server.files.__setitem__('/api/releases', ('error', 403)), 'Available', up_to='check',
                 then=newest('1.1.0'), AOM_UPDATE_PRERELEASE='1')

            if not WINDOWS and os.geteuid() != 0:
                def closed(r):
                    os.chmod(r.root, 0o555)
                case('a folder that cannot be written', closed, 'Available',
                     then=lambda r: 'ingame 0 why %d' % FAIL.index('NotWritable') in r.out and not os.chmod(r.root, 0o755))

        # The checks of test_update itself, and an official release with the same environment.
        flags = 0x08000000 if WINDOWS else 0
        for program, env in [(exe, {})] + [(os.path.abspath(p), {'AOM_UPDATE_URL': 'http://127.0.0.1:%d' % port,
                                                                 'AOM_UPDATE_KEY': key.public}) for p in sys.argv[2:]]:
            clean = {k: v for k, v in os.environ.items() if not k.startswith('AOM_')}
            r = subprocess.run([program, work], env=dict(clean, **env), capture_output=True, text=True, creationflags=flags)
            check(r.returncode == 0, os.path.basename(program))
            if r.returncode:
                print(r.stdout, r.stderr)
            # test_update.cpp itself does not name this one.
            check((b'AOM_UPDATE_KEY' in read(program)) == (not env), 'only a developer\'s build knows the test key\'s variable')
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print('%d failed' % len(failures) if failures else 'update_test: ok')
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())

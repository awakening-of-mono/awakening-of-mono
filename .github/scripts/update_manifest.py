"""The signed update manifest of a release, for .github/workflows/release.yml. Standard library and openssl 3 only.

    python update_manifest.py check-keys                       refuses a list of public keys a release cannot be made with
    python update_manifest.py write --tag v1.2.3 --files DIR   DIR/update.json, from the packages in DIR and CHANGELOG.md
    python update_manifest.py sign --files DIR                 DIR/update.json.sig, with the key in $UPDATE_SIGNING_KEY
    python update_manifest.py verify --files DIR               refuses a signature that no public key of the game accepts

Run in a checkout of the tag. The signature is plain Ed25519, 64 bytes, over the exact bytes of update.json. The game
compiles in the same list of public keys that is read here. update_key.py makes a key pair.
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile

import release_text as rt

KEYS = 'src/kernel/platform/update_public_keys.inc'
KEY_VARIABLE = 'UPDATE_SIGNING_KEY'
MANIFEST = 'update.json'
SIGNATURE = MANIFEST + '.sig'
FORMAT = 1
SIZE_LIMIT = 64 * 1024  # the game refuses a longer one
FILES = {
    'windows-x86_64-zip': 'windows-x86_64.zip',
    'linux-x86_64-appimage': 'linux-x86_64.AppImage',
    'linux-x86_64-targz': 'linux-x86_64.tar.gz',
    'android-arm64-apk': 'android-arm64.apk',
}
# What comes before the 32 bytes of an Ed25519 public key in DER.
DER_HEAD = bytes.fromhex('302a300506032b6570032100')
# The y of the curve's eight points of low order: signatures for such a key can be made without any private key.
P = 2 ** 255 - 19
Y8 = 0x7a03ac9277fdc74ec6cc392cfa53202a0f67100d760b3cba4fd84d3d706a17c7
LOW_ORDER = {0, 1, P - 1, Y8, P - Y8}


def openssl(*args):
    env = {k: v for k, v in os.environ.items() if k != KEY_VARIABLE}
    try:
        return subprocess.run(('openssl',) + args, capture_output=True, env=env, stdin=subprocess.DEVNULL)
    except FileNotFoundError:
        raise rt.Refused('openssl is not installed, or not on the PATH')


def read(path):
    with open(path, 'rb') as f:
        return f.read()


def low_order(key):
    # Without the sign bit; modulo P, because a y may also be written as y + P.
    return (int.from_bytes(key, 'little') & (2 ** 255 - 1)) % P in LOW_ORDER


def public_keys(path):
    try:
        text = read(path).decode('utf-8')
    except FileNotFoundError:
        raise rt.Refused('no %s: it holds the public keys of the updates' % path)
    text = re.sub(r'//[^\n]*', '', text)
    keys = []
    for group in re.findall(r'\{([^{}]*)\}', text):
        numbers = [n.strip() for n in group.split(',') if n.strip()]
        if len(numbers) != 32 or not all(re.fullmatch(r'0x[0-9A-Fa-f]{2}', n) for n in numbers):
            raise rt.Refused('%s: a key is 32 bytes, each written as 0x00' % path)
        keys.append(bytes(int(n, 16) for n in numbers))
    if re.sub(r'\{[^{}]*\}|[\s,]', '', text):
        raise rt.Refused('%s holds something that is not a key' % path)
    if not keys:
        raise rt.Refused('%s holds no key' % path)
    if bytes(32) in keys:
        raise rt.Refused('%s still holds the all-zero placeholder: put the real public key there' % path)
    if any(low_order(k) for k in keys):
        raise rt.Refused('%s holds a point of low order, for which anyone can make signatures' % path)
    if len(set(keys)) != len(keys):
        raise rt.Refused('%s holds the same key twice' % path)
    return keys


def public_half(key_file):
    run = openssl('pkey', '-in', key_file, '-passin', 'pass:', '-pubout', '-outform', 'DER')
    if run.returncode or len(run.stdout) != 44 or not run.stdout.startswith(DER_HEAD):
        raise rt.Refused('this is not an Ed25519 private key in PEM form without a password')
    key = run.stdout[len(DER_HEAD):]
    if low_order(key):
        raise rt.Refused('the public half of this key has a low order: make another key')
    return key


def accepts(key, manifest, signature):
    with tempfile.TemporaryDirectory() as d:
        public = os.path.join(d, 'public.der')
        with open(public, 'wb') as f:
            f.write(DER_HEAD + key)
        return openssl('pkeyutl', '-verify', '-pubin', '-keyform', 'DER', '-inkey', public, '-rawin', '-in', manifest,
                       '-sigfile', signature).returncode == 0


def release_date(version):
    with open(rt.CHANGELOG, encoding='utf-8') as f:
        m = re.search(r'(?m)^## \[%s\] - (\d{4}-\d\d-\d\d)\s*$' % re.escape(version), f.read())
    date = m.group(1) if m else rt.git('log', '-1', '--format=%cs', 'HEAD')
    if not date:
        raise rt.Refused('no date for %s' % version)
    return date


def manifest(tag, folder):
    version, prerelease, notes = rt.load(tag)
    files = {}
    for key, ending in FILES.items():
        name = 'awakening_of_mono-%s-%s' % (version, ending)
        path = os.path.join(folder, name)
        if not os.path.isfile(path) or not os.path.getsize(path):
            raise rt.Refused('no %s, or it is empty' % name)
        with open(path, 'rb') as f:
            digest = hashlib.file_digest(f, 'sha256').hexdigest()
        files[key] = {'name': name, 'url': 'https://github.com/%s/releases/download/%s/%s' % (rt.REPO, tag, name),
                      'size': os.path.getsize(path), 'sha256': digest}
    return {'format': FORMAT, 'version': version, 'tag': tag, 'prerelease': prerelease, 'date': release_date(version),
            'page': rt.release_url(tag), 'notes': notes, 'files': files}


def write(tag, folder):
    text = json.dumps(manifest(tag, folder), ensure_ascii=False, indent=1) + '\n'
    size = len(text.encode('utf-8'))
    if size > SIZE_LIMIT:
        raise rt.Refused('%s has %d bytes, more than %d: shorten the changelog section' % (MANIFEST, size, SIZE_LIMIT))
    rt.write(os.path.join(folder, MANIFEST), text)
    print(text)


def sign(folder):
    key = os.environ.get(KEY_VARIABLE, '')
    if not key.strip():
        raise rt.Refused('Set the secret %s: the private key that signs the updates' % KEY_VARIABLE)
    fd, key_file = tempfile.mkstemp()  # readable by this user only
    try:
        with os.fdopen(fd, 'w', encoding='utf-8', newline='\n') as f:
            f.write(key.replace('\r', '').strip() + '\n')
        public_half(key_file)
        out = os.path.join(folder, SIGNATURE)
        run = openssl('pkeyutl', '-sign', '-inkey', key_file, '-rawin', '-in', os.path.join(folder, MANIFEST), '-out', out)
        if run.returncode or os.path.getsize(out) != 64:
            raise rt.Refused('openssl could not sign %s' % MANIFEST)
    finally:
        os.remove(key_file)
    print('Signed %s' % MANIFEST)


def verify(folder, keys):
    paths = [os.path.join(folder, n) for n in (MANIFEST, SIGNATURE)]
    if len(read(paths[1])) != 64:
        raise rt.Refused('%s is not 64 bytes' % SIGNATURE)
    for i, key in enumerate(keys):
        if accepts(key, *paths):
            print('%s is signed with public key %d of %d' % (MANIFEST, i + 1, len(keys)))
            return
    raise rt.Refused('no public key in the repository accepts the signature: the secret %s is another key, or %s changed '
                     'after it was signed' % (KEY_VARIABLE, MANIFEST))


def main(argv):
    p = argparse.ArgumentParser()
    p.add_argument('command', choices=('check-keys', 'write', 'sign', 'verify'))
    p.add_argument('--tag')
    p.add_argument('--files')
    p.add_argument('--keys', default=KEYS)
    o = p.parse_args(argv)
    if o.command != 'check-keys' and not o.files:
        p.error('--files is needed')
    if o.command == 'write' and not o.tag:
        p.error('--tag is needed')
    try:
        if o.command == 'check-keys':
            print('%d public key(s) for updates' % len(public_keys(o.keys)))
        elif o.command == 'write':
            write(o.tag, o.files)
        elif o.command == 'sign':
            sign(o.files)
        else:
            verify(o.files, public_keys(o.keys))
    except (rt.Refused, OSError) as e:
        print('::error::%s' % e)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

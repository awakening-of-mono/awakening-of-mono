"""Makes and checks the key pair that signs the updates. For the maintainer, on their own computer; needs openssl 3.

    python .github/scripts/update_key.py create --key FILE   a new private key in FILE, and its public half for the game
    python .github/scripts/update_key.py public --key FILE   the public half again
    python .github/scripts/update_key.py check --key FILE    does the game's list hold this key?

FILE is the private key, without a password. Whoever has it can sign an update that every installed game accepts. It is
never printed, and never made inside a Git checkout.
"""
import argparse
import os
import subprocess
import sys

import release_text as rt
import update_manifest as um


def line(key):
    rows = [', '.join('0x%02x' % b for b in key[i:i + 16]) for i in (0, 16)]
    return '    {%s,\n     %s},' % tuple(rows)


def create(path):
    folder = os.path.dirname(os.path.abspath(path))
    if not os.path.isdir(folder):
        raise rt.Refused('no folder %s' % folder)
    inside = subprocess.run(['git', '-C', folder, 'rev-parse', '--git-dir'], capture_output=True)
    if inside.returncode == 0:
        raise rt.Refused('%s is inside a Git checkout: choose another folder' % folder)
    # Never over an existing key.
    os.close(os.open(path, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600))
    if um.openssl('genpkey', '-algorithm', 'ED25519', '-out', path).returncode:
        os.remove(path)
        raise rt.Refused('openssl could not make the key; it has to be version 3')


def main(argv):
    p = argparse.ArgumentParser()
    p.add_argument('command', choices=('create', 'public', 'check'))
    p.add_argument('--key', required=True)
    p.add_argument('--keys', default=um.KEYS)
    o = p.parse_args(argv)
    try:
        if o.command == 'create':
            create(o.key)
        public = um.public_half(o.key)
        if o.command == 'check':
            keys = um.public_keys(o.keys)
            if public not in keys:
                raise rt.Refused('%s does not hold this key' % o.keys)
            print('This is key %d of %d in %s' % (keys.index(public) + 1, len(keys), o.keys))
        else:
            print('The public half, for %s:\n\n%s' % (um.KEYS, line(public)))
    except FileExistsError:
        print('error: %s exists already' % o.key)
        return 1
    except (rt.Refused, OSError) as e:
        print('error: %s' % e)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

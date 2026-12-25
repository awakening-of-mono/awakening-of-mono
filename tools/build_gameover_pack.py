#!/usr/bin/env python3
"""Build the encrypted game-over image pack.

    python -I tools/build_gameover_pack.py --images DIR [--disc DIR] --out DIR
    python -I tools/build_gameover_pack.py --test-vectors DIR

--images holds the approved PNGs, each named <texture name>.png (game_over_bg_knight.png). --disc is the
retail PAL disc folder (default AOM_DISC_DIR). --out receives index.json and <texture name>.bin.

The key of an image is BLAKE2b-256("aom-gameover-v1" || its NTO), the NTO being the texture's bytes on the
disc from its NTO2 header to the end of its CLUT (the 64 / 1024 bytes hash_pcsx2_texture.parse_nto_at reads
after the pixels; the file name that follows is left out). The disc holds five identical copies of each
game_over_bg_ texture, all in NICO.DAT; the first is the one named. The cipher is XChaCha20-Poly1305 as
Monocypher 4's crypto_aead_lock writes it (HChaCha20 subkey, then RFC 8439 ChaCha20-Poly1305 with nonce
0^4 || nonce[16:24], no additional data); a .bin is the ciphertext followed by its 16-byte tag. The index
carries each image's random 24-byte nonce and the BLAKE2b-256 of its PNG.

--test-vectors writes the round-trip set tests/test_gameover_pack.cpp decrypts: a random stand-in disc
(disc.bin), an index over it, random plaintexts (<name>.plain) and their .bin files.
Exit 0 ok / 1 failed / 3 UNMEASURED (an input absent).
"""
import argparse
import hashlib
import json
import mmap
import os
import struct
import sys

from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hash_pcsx2_texture as hp  # noqa: E402

CONTEXT = b"aom-gameover-v1"
PREFIX = b"game_over_bg_"
SPAN_FILES = ["NICO.DAT", "XAB", "XAC", "XAD", "XAE"]


def _rotl(v, c):
    return ((v << c) & 0xFFFFFFFF) | (v >> (32 - c))


def hchacha20(key, nonce16):
    s = [0x61707865, 0x3320646E, 0x79622D32, 0x6B206574] + list(struct.unpack("<8I", key)) + \
        list(struct.unpack("<4I", nonce16))

    def qr(a, b, c, d):
        s[a] = (s[a] + s[b]) & 0xFFFFFFFF
        s[d] = _rotl(s[d] ^ s[a], 16)
        s[c] = (s[c] + s[d]) & 0xFFFFFFFF
        s[b] = _rotl(s[b] ^ s[c], 12)
        s[a] = (s[a] + s[b]) & 0xFFFFFFFF
        s[d] = _rotl(s[d] ^ s[a], 8)
        s[c] = (s[c] + s[d]) & 0xFFFFFFFF
        s[b] = _rotl(s[b] ^ s[c], 7)

    for _ in range(10):
        qr(0, 4, 8, 12)
        qr(1, 5, 9, 13)
        qr(2, 6, 10, 14)
        qr(3, 7, 11, 15)
        qr(0, 5, 10, 15)
        qr(1, 6, 11, 12)
        qr(2, 7, 8, 13)
        qr(3, 4, 9, 14)
    return struct.pack("<8I", *(s[0:4] + s[12:16]))


# draft-irtf-cfrg-xchacha-03 section 2.2.1.
assert hchacha20(bytes(range(32)), bytes.fromhex("000000090000004a0000000031415927")) == bytes.fromhex(
    "82413b4227b27bfed30e42508a877d73a0f9e4d58a74a853c12ec41326d3ecdc")


def xchacha_lock(key, nonce, plain):
    """ciphertext || tag, as crypto_aead_lock writes them."""
    return ChaCha20Poly1305(hchacha20(key, nonce[:16])).encrypt(b"\0" * 4 + nonce[16:], plain, None)


def xchacha_unlock(key, nonce, sealed):
    return ChaCha20Poly1305(hchacha20(key, nonce[:16])).decrypt(b"\0" * 4 + nonce[16:], sealed, None)


def image_key(nto):
    return hashlib.blake2b(CONTEXT + nto, digest_size=32).digest()


def find_ntos(disc):
    """{texture name: (file, offset, size)} of the first copy of each game_over_bg_ NTO; every copy checked equal."""
    found, copies = {}, {}
    for fn in SPAN_FILES:
        path = os.path.join(disc, fn)
        if not os.path.isfile(path):
            continue
        with open(path, "rb") as fh:
            mm = mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ)
            p = mm.find(PREFIX)
            while p >= 0:
                end = mm.find(b"\0", p, p + 64)
                name = mm[p:end] if end > p else b""
                if name.endswith(b".nto") and mm[p - 1] != ord("/"):
                    h = mm.rfind(b"NTO2", max(0, p - 0x100000), p)
                    t = hp.parse_nto_at(mm, h) if h >= 0 else None
                    if t:
                        _, pix_off, _ = struct.unpack_from("<III", mm, h + 0x14)
                        if h + pix_off + len(t["clut"]) == p:
                            stem = name[:-4].decode("ascii")
                            body = bytes(mm[h:p])
                            copies.setdefault(stem, set()).add(hashlib.sha256(body).digest())
                            found.setdefault(stem, (fn, h, len(body)))
                p = mm.find(PREFIX, p + 1)
            mm.close()
    differ = [k for k, v in copies.items() if len(v) != 1]
    if differ:
        raise SystemExit("copies of %s differ on the disc" % ", ".join(sorted(differ)))
    return found


def read_at(disc, fn, off, size):
    with open(os.path.join(disc, fn), "rb") as fh:
        fh.seek(off)
        return fh.read(size)


def write_index(out, rows):
    lines = ['{"version": 1, "images": [']
    for i, r in enumerate(rows):
        lines.append("  " + json.dumps(r, separators=(", ", ": ")) + ("," if i + 1 < len(rows) else ""))
    lines.append("]}")
    tmp = os.path.join(out, "index.json.tmp")
    with open(tmp, "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    os.replace(tmp, os.path.join(out, "index.json"))


def seal(out, name, key, plain):
    nonce = os.urandom(24)
    sealed = xchacha_lock(key, nonce, plain)
    assert xchacha_unlock(key, nonce, sealed) == plain
    tmp = os.path.join(out, name + ".bin.tmp")
    with open(tmp, "wb") as f:
        f.write(sealed)
    os.replace(tmp, os.path.join(out, name + ".bin"))
    return nonce


def build(images, disc, out):
    if not os.path.isfile(os.path.join(disc, "NICO.DAT")):
        print("UNMEASURED: no NICO.DAT in %s" % disc)
        return 3
    pngs = sorted(f[:-4] for f in os.listdir(images) if f.lower().endswith(".png"))
    if not pngs:
        print("UNMEASURED: no .png in %s" % images)
        return 3
    ntos = find_ntos(disc)
    print("%d game_over_bg_ textures on the disc" % len(ntos))
    unknown = [n for n in pngs if n not in ntos]
    if unknown:
        print("FAIL: no texture on the disc named %s" % ", ".join(unknown))
        return 1
    os.makedirs(out, exist_ok=True)
    rows = []
    for name in pngs:
        fn, off, size = ntos[name]
        with open(os.path.join(images, name + ".png"), "rb") as f:
            plain = f.read()
        if plain[:8] != b"\x89PNG\r\n\x1a\n":
            print("FAIL: %s.png is not a PNG" % name)
            return 1
        nonce = seal(out, name, image_key(read_at(disc, fn, off, size)), plain)
        rows.append({"name": name, "file": fn, "offset": off, "size": size, "nonce": nonce.hex(),
                     "plain_blake2b": hashlib.blake2b(plain, digest_size=32).hexdigest(), "bytes": len(plain)})
        print("  %-26s %s@0x%x +%d  %d bytes" % (name, fn, off, size, len(plain)))
    write_index(out, rows)
    print("ok: %d images -> %s" % (len(rows), out))
    return 0


def test_vectors(out):
    os.makedirs(out, exist_ok=True)
    disc = os.urandom(65536)
    with open(os.path.join(out, "disc.bin"), "wb") as f:
        f.write(disc)
    rows = []
    for i, n in enumerate([0, 1, 15, 16, 17, 63, 64, 65, 4096, 100003]):
        name = "vec_%02d" % i
        off, size = 977 * (i + 1), 8432 if i % 2 == 0 else 1100
        plain = os.urandom(n)
        with open(os.path.join(out, name + ".plain"), "wb") as f:
            f.write(plain)
        nonce = seal(out, name, image_key(disc[off:off + size]), plain)
        rows.append({"name": name, "file": "disc.bin", "offset": off, "size": size, "nonce": nonce.hex(),
                     "plain_blake2b": hashlib.blake2b(plain, digest_size=32).hexdigest(), "bytes": n})
    write_index(out, rows)
    print("ok: %d vectors -> %s" % (len(rows), out))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--images")
    ap.add_argument("--disc", default=os.environ.get("AOM_DISC_DIR", ""))
    ap.add_argument("--out")
    ap.add_argument("--test-vectors", metavar="DIR")
    a = ap.parse_args()
    if a.test_vectors:
        return test_vectors(a.test_vectors)
    if not a.images or not a.out:
        ap.error("--images and --out are needed")
    if not a.disc:
        print("UNMEASURED: no --disc and no AOM_DISC_DIR")
        return 3
    return build(a.images, a.disc, a.out)


if __name__ == "__main__":
    sys.exit(main())

// Round trip of the game-over image pack: tools/build_gameover_pack.py --test-vectors DIR encrypts, this decrypts with
// src/kernel/io/gameover_crypt_backend.h, and every plaintext must come back byte for byte; a flipped ciphertext
// byte, a flipped tag byte and a key from other disc bytes must each be refused.
//   test_gameover_pack DIR        exit 0 ok / 1 failed / 3 UNMEASURED
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../src/kernel/io/gameover_crypt_backend.h"

static std::vector<uint8_t> readAll(const std::string& path, bool& ok) {
    std::ifstream f(path, std::ios::binary);
    ok = static_cast<bool>(f);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

int main(int argc, char** argv) {
    using namespace kernel::gameover;
    if (argc != 2) {
        std::fprintf(stdout, "UNMEASURED: usage test_gameover_pack DIR\n");
        return 3;
    }
    const std::string dir = argv[1];
    bool ok = false;
    const std::vector<uint8_t> idx = readAll(dir + "/index.json", ok);
    if (!ok) {
        std::fprintf(stdout, "UNMEASURED: no %s/index.json\n", dir.c_str());
        return 3;
    }
    const std::vector<Entry> entries = parseIndex(std::string(idx.begin(), idx.end()));
    if (entries.empty()) {
        std::fprintf(stdout, "UNMEASURED: no entries in the index\n");
        return 3;
    }
    int failed = 0;
    for (const Entry& e : entries) {
        const std::vector<uint8_t> disc = readAll(dir + "/" + e.file, ok);
        if (!ok || e.offset + e.size > disc.size()) {
            std::fprintf(stdout, "FAIL %s: no NTO bytes in %s\n", e.name.c_str(), e.file.c_str());
            ++failed;
            continue;
        }
        bool plainOk = false, sealedOk = false;
        const std::vector<uint8_t> want = readAll(dir + "/" + e.name + ".plain", plainOk);
        std::vector<uint8_t> sealed = readAll(dir + "/" + e.name + ".bin", sealedOk);
        if (!plainOk || !sealedOk) {
            std::fprintf(stdout, "FAIL %s: missing .plain or .bin\n", e.name.c_str());
            ++failed;
            continue;
        }
        uint8_t key[32];
        discKey(kKeyContext, disc.data() + e.offset, static_cast<size_t>(e.size), key);
        std::vector<uint8_t> got;
        const bool opened = unlock(e, key, sealed, got);
        const bool equal = opened && got == want;

        bool flipText = true, flipTag = true;
        if (sealed.size() > kMacBytes) {
            sealed[0] ^= 1;
            flipText = !unlock(e, key, sealed, got);
            sealed[0] ^= 1;
        }
        sealed.back() ^= 0x80;
        flipTag = !unlock(e, key, sealed, got);
        sealed.back() ^= 0x80;
        std::vector<uint8_t> other(disc.begin() + static_cast<long>(e.offset),
                                   disc.begin() + static_cast<long>(e.offset + e.size));
        other[other.size() / 2] ^= 1;
        uint8_t wrong[32];
        discKey(kKeyContext, other.data(), other.size(), wrong);
        const bool wrongDisc = !unlock(e, wrong, sealed, got);

        const bool pass = equal && flipText && flipTag && wrongDisc;
        std::fprintf(stdout, "%s %s: %zu bytes, decrypt %s, flipped text %s, flipped tag %s, other disc %s\n",
                     pass ? "ok  " : "FAIL", e.name.c_str(), want.size(), equal ? "equal" : "DIFFERS",
                     flipText ? "refused" : "ACCEPTED", flipTag ? "refused" : "ACCEPTED",
                     wrongDisc ? "refused" : "ACCEPTED");
        failed += pass ? 0 : 1;
    }
    std::fprintf(stdout, "%zu entries, %d failed\n", entries.size(), failed);
    return failed == 0 ? 0 : 1;
}

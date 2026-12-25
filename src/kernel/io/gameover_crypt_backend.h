#pragma once
// Host game-over image pack (PC upgrade, gameover_images; no PS2 equivalent):
// the index and the cipher, with no file or disc access.
// tools/build_gameover_pack.py writes what this reads; tests/test_gameover_pack.cpp checks the two agree.
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "monocypher.h"

namespace kernel {
namespace gameover {

constexpr char kKeyContext[] = "aom-gameover-v1";
constexpr size_t kMacBytes = 16;

struct Entry {
    std::string name;  // the texture's name, game_over_bg_<colossus>
    std::string file;  // the disc part holding its NTO
    uint64_t offset = 0, size = 0;
    uint8_t nonce[24] = {};
    std::string plainHash;  // BLAKE2b-256 of the PNG, lower-case hex
    uint64_t bytes = 0;
};

inline bool hexBytes(const std::string& hex, uint8_t* out, size_t n) {
    if (hex.size() != 2 * n)
        return false;
    for (size_t i = 0; i < n; ++i) {
        const std::string two = hex.substr(2 * i, 2);
        if (!std::isxdigit(static_cast<unsigned char>(two[0])) || !std::isxdigit(static_cast<unsigned char>(two[1])))
            return false;
        out[i] = static_cast<uint8_t>(std::strtoul(two.c_str(), nullptr, 16));
    }
    return true;
}

inline std::string hexOf(const uint8_t* p, size_t n) {
    static const char kDigits[] = "0123456789abcdef";
    std::string s(2 * n, '0');
    for (size_t i = 0; i < n; ++i) {
        s[2 * i] = kDigits[p[i] >> 4];
        s[2 * i + 1] = kDigits[p[i] & 15];
    }
    return s;
}

// index.json as the pack tool writes it: an "images" array of flat objects whose values are strings or unsigned
// integers. An entry missing a field, or with a name that is not a plain file name, is left out.
inline std::vector<Entry> parseIndex(const std::string& text) {
    std::vector<Entry> out;
    const size_t list = text.find("\"images\"");
    if (list == std::string::npos)
        return out;
    size_t at = text.find('[', list);
    while (at != std::string::npos) {
        const size_t open = text.find('{', at);
        const size_t close = open == std::string::npos ? std::string::npos : text.find('}', open);
        if (close == std::string::npos)
            break;
        Entry e;
        bool name = false, file = false, offset = false, size = false, nonce = false, hash = false;
        for (size_t p = open + 1; p < close;) {
            const size_t k0 = text.find('"', p);
            if (k0 == std::string::npos || k0 >= close)
                break;
            const size_t k1 = text.find('"', k0 + 1);
            const size_t colon = k1 == std::string::npos ? k1 : text.find(':', k1);
            if (colon == std::string::npos || colon >= close)
                break;
            const std::string key = text.substr(k0 + 1, k1 - k0 - 1);
            size_t v = colon + 1;
            while (v < close && std::isspace(static_cast<unsigned char>(text[v])))
                ++v;
            std::string str;
            uint64_t num = 0;
            bool isNum = false;
            if (v < close && text[v] == '"') {
                const size_t v1 = text.find('"', v + 1);
                if (v1 == std::string::npos || v1 >= close)
                    break;
                str = text.substr(v + 1, v1 - v - 1);
                p = v1 + 1;
            } else {
                size_t v1 = v;
                while (v1 < close && std::isdigit(static_cast<unsigned char>(text[v1])))
                    ++v1;
                if (v1 == v)
                    break;
                num = std::strtoull(text.substr(v, v1 - v).c_str(), nullptr, 10);
                isNum = true;
                p = v1;
            }
            if (key == "name" && !isNum)
                e.name = str, name = true;
            else if (key == "file" && !isNum)
                e.file = str, file = true;
            else if (key == "offset" && isNum)
                e.offset = num, offset = true;
            else if (key == "size" && isNum)
                e.size = num, size = true;
            else if (key == "nonce" && !isNum)
                nonce = hexBytes(str, e.nonce, sizeof e.nonce);
            else if (key == "plain_blake2b" && !isNum)
                e.plainHash = str, hash = str.size() == 64;
            else if (key == "bytes" && isNum)
                e.bytes = num;
        }
        bool plain = !e.name.empty() && e.name.size() < 64;
        for (char c : e.name)
            plain = plain && (std::isalnum(static_cast<unsigned char>(c)) || c == '_');
        if (name && file && offset && size && nonce && hash && plain && e.size > 0 && e.size <= (1u << 20))
            out.push_back(e);
        at = close + 1;
    }
    return out;
}

// BLAKE2b-256(context || the disc bytes the index names). The context keeps the keys of two packs apart.
inline void discKey(const std::string& context, const uint8_t* span, size_t n, uint8_t key[32]) {
    crypto_blake2b_ctx ctx;
    crypto_blake2b_init(&ctx, 32);
    crypto_blake2b_update(&ctx, reinterpret_cast<const uint8_t*>(context.data()), context.size());
    crypto_blake2b_update(&ctx, span, n);
    crypto_blake2b_final(&ctx, key);
}

// The plaintext of a .bin (ciphertext then its tag) whose tag and plaintext hash match; empty otherwise.
inline bool unlock(const Entry& e, const uint8_t key[32], const std::vector<uint8_t>& sealed,
                   std::vector<uint8_t>& out) {
    out.clear();
    if (sealed.size() < kMacBytes)
        return false;
    const size_t n = sealed.size() - kMacBytes;
    std::vector<uint8_t> plain(n);
    if (crypto_aead_unlock(plain.data(), sealed.data() + n, key, e.nonce, nullptr, 0, sealed.data(), n) != 0)
        return false;
    uint8_t hash[32];
    crypto_blake2b(hash, sizeof hash, plain.data(), plain.size());
    if (hexOf(hash, sizeof hash) != e.plainHash)
        return false;
    out = std::move(plain);
    return true;
}

}  // namespace gameover
}  // namespace kernel

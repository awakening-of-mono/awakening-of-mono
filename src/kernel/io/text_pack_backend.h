#pragma once
// Host text packs (no PS2 equivalent): assets/text/<lang>.bin holds the game's text, encrypted with a span of the
// player's disc as the key, as the game-over images are. Opened in memory only.
#include <SDL.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "disc_key_backend.h"

namespace kernel {
namespace textpack {

constexpr char kKeyContext[] = "aom-text-v1";

// The text of folder's pack `lang`; empty, with `why` set, when it has none or this disc does not open it.
inline std::string open(const std::filesystem::path& folder, const std::string& lang, std::string& why) {
    const auto read = [&folder](const std::string& name) {
        std::ifstream f(folder / name, std::ios::binary);
        return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    };
    const std::vector<uint8_t> index = read("index.json");
    for (const gameover::Entry& e : gameover::parseIndex(std::string(index.begin(), index.end()))) {
        if (e.name != lang)
            continue;
        std::vector<uint8_t> span, plain;
        if (!discKeySpan(nicoDisc(), e, span)) {
            why = "the disc has no key for it";
            return {};
        }
        uint8_t key[32];
        gameover::discKey(kKeyContext, span.data(), span.size(), key);
        if (!gameover::unlock(e, key, read(lang + ".bin"), plain)) {
            why = "it does not open with this disc (a different disc, or a damaged file)";
            return {};
        }
        return std::string(plain.begin(), plain.end());
    }
    why = "not in the pack index";
    return {};
}

}  // namespace textpack
}  // namespace kernel

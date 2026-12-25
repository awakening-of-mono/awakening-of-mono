#pragma once
// Host game-over image pack (PC upgrade, gameover_images; no PS2 equivalent):
// the shipped pack is assets/gameover/ beside the exe (index.json and
// one <name>.bin each); its images are decrypted with keys from the player's disc into gameover/ in the data location
// (the folder characters/ uses), at the first-start import after Mono, else on first use. A cached image is its PNG's
// alpha, decoded once (a PNG of this size takes seconds to decode): <name>.a8, "GOA8", u32 width, u32 height, then a
// byte per pixel, with <name>.id, the PNG's hash, beside it. An image whose tag fails on this disc is left out.
#include <SDL.h>
#include <bimg/decode.h>
#include <bx/allocator.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <system_error>
#include <vector>

#include "../platform/data_location_backend.h"
#include "character_cache_backend.h"
#include "disc_key_backend.h"
#include "gameover_crypt_backend.h"
#include "nico_overlay_backend.h"

namespace kernel {
namespace gameover {

namespace fs = std::filesystem;

// AOM_GAMEOVER_PACK (the environment only) names another pack folder.
inline fs::path packDir() {
    if (const char* env = std::getenv("AOM_GAMEOVER_PACK"); env && *env)
        return platform::dataPathFromUtf8(env);
    char* base = SDL_GetBasePath();
    const fs::path exeDir = platform::dataPathFromUtf8(base ? base : "");
    SDL_free(base);
    return exeDir / "assets" / "gameover";
}

// AOM_GAMEOVER_DIR (the environment only) names another cache folder, as AOM_CHARACTERS_DIR does for characters/.
inline fs::path cacheDir() {
    if (const char* env = std::getenv("AOM_GAMEOVER_DIR"); env && *env)
        return platform::dataPathFromUtf8(env);
    return platform::dataRoot() / "gameover";
}

inline bool readFile(const fs::path& p, std::vector<uint8_t>& out) {
    out.clear();
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    if (!f)
        return false;
    out.resize(static_cast<size_t>(f.tellg()));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return static_cast<bool>(f);
}

// The pack's index, read once a run.
inline const std::vector<Entry>& packIndex() {
    static const std::vector<Entry> entries = [] {
        std::vector<uint8_t> text;
        if (!readFile(packDir() / "index.json", text))
            return std::vector<Entry>{};
        std::vector<Entry> e = parseIndex(std::string(text.begin(), text.end()));
        std::fprintf(stderr, "[gameover] pack: %zu image(s) in %s\n", e.size(),
                     platform::dataPathToUtf8(packDir()).c_str());
        return e;
    }();
    return entries;
}

inline const Entry* packEntry(const std::string& name) {
    for (const Entry& e : packIndex())
        if (e.name == name)
            return &e;
    return nullptr;
}

inline bool cacheCurrent(const Entry& e, const fs::path& cache) {
    std::vector<uint8_t> id;
    std::error_code ec;
    return fs::is_regular_file(cache / (e.name + ".a8"), ec) && readFile(cache / (e.name + ".id"), id) &&
           std::string(id.begin(), id.end()) == e.plainHash;
}

inline bool writeFile(const fs::path& p, const std::vector<uint8_t>& bytes) {
    fs::path tmp = p;
    tmp += ".tmp";
    std::FILE* f = platform::dataOpen(tmp, "wb");
    if (!f)
        return false;
    const bool ok = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    std::error_code ec;
    if (std::fclose(f) != 0 || !ok) {
        fs::remove(tmp, ec);
        return false;
    }
    fs::rename(tmp, p, ec);
    if (ec)
        fs::remove(tmp, ec);
    return !ec;
}

// The cache file of a PNG's alpha; empty when it does not decode.
inline std::vector<uint8_t> alphaFile(const std::vector<uint8_t>& png) {
    static bx::DefaultAllocator s_alloc;
    bx::Error err;
    bimg::ImageContainer* const ic =
        bimg::imageParse(&s_alloc, png.data(), static_cast<uint32_t>(png.size()), bimg::TextureFormat::RGBA8, &err);
    if (ic == nullptr)
        return {};
    const uint32_t w = ic->m_width, h = ic->m_height;
    bimg::ImageMip mip;
    std::vector<uint8_t> out;
    if (w != 0 && h != 0 && bimg::imageGetRawData(*ic, 0, 0, ic->m_data, ic->m_size, mip) &&
        mip.m_size >= static_cast<size_t>(w) * h * 4) {
        out.resize(12 + static_cast<size_t>(w) * h);
        std::memcpy(out.data(), "GOA8", 4);
        std::memcpy(out.data() + 4, &w, 4);
        std::memcpy(out.data() + 8, &h, 4);
        for (size_t i = 0; i + 12 < out.size(); ++i)
            out[12 + i] = mip.m_data[i * 4 + 3];
    }
    bimg::imageFree(ic);
    return out;
}

// One entry decrypted with the key the disc gives into the cache. The NTO is read from the part named by the entry.
inline bool decryptInto(NicoDisc& disc, const Entry& e, const fs::path& cache) {
    std::vector<uint8_t> nto;
    if (!discKeySpan(disc, e, nto)) {
        std::fprintf(stderr, "[gameover] %s: no %s bytes on this disc\n", e.name.c_str(), e.file.c_str());
        return false;
    }
    uint8_t key[32];
    discKey(kKeyContext, nto.data(), nto.size(), key);
    std::vector<uint8_t> sealed, plain;
    if (!readFile(packDir() / (e.name + ".bin"), sealed)) {
        std::fprintf(stderr, "[gameover] %s: no %s.bin in the pack\n", e.name.c_str(), e.name.c_str());
        return false;
    }
    if (!unlock(e, key, sealed, plain)) {
        std::fprintf(stderr, "[gameover] %s: does not open with this disc (a different disc, or a damaged file)\n",
                     e.name.c_str());
        return false;
    }
    const std::vector<uint8_t> alpha = alphaFile(plain);
    if (alpha.empty()) {
        std::fprintf(stderr, "[gameover] %s: not a PNG the game reads\n", e.name.c_str());
        return false;
    }
    std::error_code ec;
    fs::create_directories(cache, ec);
    const std::vector<uint8_t> id(e.plainHash.begin(), e.plainHash.end());
    fs::remove(cache / (e.name + ".id"), ec);
    if (!writeFile(cache / (e.name + ".a8"), alpha) || !writeFile(cache / (e.name + ".id"), id)) {
        std::fprintf(stderr, "[gameover] %s: could not be written to %s\n", e.name.c_str(),
                     platform::dataPathToUtf8(cache).c_str());
        return false;
    }
    std::fprintf(stderr, "[gameover] %s: decrypted into %s\n", e.name.c_str(), platform::dataPathToUtf8(cache).c_str());
    return true;
}

// The first-start import's step after Mono: every entry not yet current in cache, from the imported disc at nico.
// progress gets (entries done, entries in all) before the first and after each one.
inline void installFromDisc(const std::string& nico, const fs::path& cache,
                            const std::function<void(size_t, size_t)>& progress) {
    const std::vector<Entry>& entries = packIndex();
    if (entries.empty())
        return;
    NicoDisc disc;
    if (!disc.open(nico) || disc.bootElf != "SCES_533.26") {
        disc.close();
        return;
    }
    size_t done = 0;
    progress(0, entries.size());
    for (const Entry& e : entries) {
        if (!cacheCurrent(e, cache))
            decryptInto(disc, e, cache);
        progress(++done, entries.size());
    }
    disc.close();
    std::fflush(stderr);
}

// The cached image of the texture `name`, decrypted now from the game's disc when the cache lacks it (a disc_dir set
// by hand, an import made before the pack); empty when the pack has none or this disc does not open it. Blocking; one
// attempt a run for each name. Any thread.
inline fs::path cachedImage(const std::string& name) {
    const Entry* const e = packEntry(name);
    if (!e)
        return {};
    static std::mutex mu;
    static std::set<std::string> refused;
    std::lock_guard<std::mutex> lock(mu);
    if (cacheCurrent(*e, cacheDir()))
        return cacheDir() / (name + ".a8");
    if (refused.count(name))
        return {};
    std::unique_ptr<NicoDisc> disc;
    if (nicoDisc().bootElf == "SCES_533.26" && !nicoDisc().parts.empty())
        disc = characterDiscCopy(nicoDisc());
    const bool ok = disc && decryptInto(*disc, *e, cacheDir());
    if (disc)
        disc->close();
    std::fflush(stderr);
    if (!ok) {
        refused.insert(name);
        return {};
    }
    return cacheDir() / (name + ".a8");
}

}  // namespace gameover
}  // namespace kernel

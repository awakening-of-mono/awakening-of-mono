#pragma once
// Host character cache (PC upgrade, player_character; no PS2 equivalent): the first start on a retail
// PAL disc builds characters/<name>/ in the data location (the folder nico_overlay_backend.h reads) from
// the disc on a low-priority thread with its own file handles. The folder is written as
// characters/.<name>.tmp, its stamp and overlay.txt last, then renamed into place; a folder still in
// use is swapped at the next start, before the overlay opens it. character_cache = 0: nothing runs.
#include <SDL.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <system_error>

#include "../platform/detached_worker_backend.h"
#include "../platform/settings_backend.h"
#include "character_convert_backend.h"
#include "character_voice_backend.h"
#include "nico_overlay_backend.h"

namespace kernel {

inline std::filesystem::path characterCacheRoot() {
    return NicoOverlay::charactersDir();
}

// Mono's recipe, her voice patch the one the build put beside the exe (assets/voices/mono/).
inline character::Recipe characterRecipe() {
    character::Recipe r = character::monoRecipe();
    char* base = SDL_GetBasePath();
    r.voicePatch = NicoOverlay::u8p(base ? base : "") / NicoOverlay::u8p(character::kVoicePatch);
    SDL_free(base);
    return r;
}

// characters/<name>/overlay.txt: the folder is complete (it is only ever renamed into place whole).
inline bool characterReady(const char* name) {
    std::error_code ec;
    return std::filesystem::is_regular_file(characterCacheRoot() / name / "overlay.txt", ec);
}

inline bool characterStampMatches(const std::filesystem::path& dir, const std::string& want) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(dir / "overlay.txt", ec))
        return false;
    std::ifstream f(dir / ".converter", std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return f && s.str() == want;
}

// The disc's parts reopened: the game's NicoDisc handles and lock are never shared.
inline std::unique_ptr<NicoDisc> characterDiscCopy(const NicoDisc& src) {
    auto d = std::make_unique<NicoDisc>();
    for (const NicoDisc::Part& p : src.parts) {
        std::FILE* f = nicoOpenRead(p.path);
        if (!f) {
            d->close();
            return nullptr;
        }
        d->parts.push_back({p.path, p.start, p.size, f});
    }
    d->path = src.path;
    d->bootElf = src.bootElf;
    d->total = src.total;
    return d;
}

struct CharacterCacheJob {
    character::Recipe recipe;
    std::filesystem::path dir, tmp;
    std::unique_ptr<NicoDisc> disc;
};

inline void characterCacheBuild(const std::unique_ptr<CharacterCacheJob>& job) {
    std::error_code ec;
    std::filesystem::remove_all(job->tmp, ec);
    NicoDisc* disc = job->disc.get();
    const std::string why = character::convert(
        job->recipe, [disc](uint64_t off, void* dst, size_t n) { return disc->read(off, dst, n); }, job->tmp,
        [](const std::string&) {});
    job->disc->close();
    const std::string& name = job->recipe.name;
    if (!why.empty()) {
        std::filesystem::remove_all(job->tmp, ec);
        std::fprintf(stderr, "[character] %s: not built from the disc: %s\n", name.c_str(), why.c_str());
    } else {
        std::filesystem::remove_all(job->dir, ec);
        if (!ec)
            std::filesystem::rename(job->tmp, job->dir, ec);
        if (ec)
            std::fprintf(stderr, "[character] %s: built from the disc; it replaces characters/%s at the next start\n",
                         name.c_str(), name.c_str());
        else
            std::fprintf(stderr, "[character] %s: built from the disc into characters/%s\n", name.c_str(),
                         name.c_str());
    }
    std::fflush(stderr);
}

inline int characterCacheThread(void* p) {
    std::unique_ptr<CharacterCacheJob> job(static_cast<CharacterCacheJob*>(p));
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    characterCacheBuild(job);
    job.reset();
    --platform::detachedWorkers();
    return 0;
}

// The first-start import's last step: the build in the foreground from the imported nico, into root. A failed build
// is only logged, and the game continues with Wander. character_cache = 0: nothing runs.
inline void characterCacheBuildNow(const std::string& nico, const std::filesystem::path& root) {
    const char* v = ::kernel::platform::setting("AOM_CHARACTER_CACHE");
    if (v && *v && std::strcmp(v, "0") == 0)
        return;
    auto job = std::make_unique<CharacterCacheJob>();
    job->disc = std::make_unique<NicoDisc>();
    if (!job->disc->open(nico) || job->disc->bootElf != "SCES_533.26") {
        job->disc->close();
        return;
    }
    job->recipe = characterRecipe();
    job->dir = root / job->recipe.name;
    job->tmp = root / ("." + job->recipe.name + ".tmp");
    std::error_code ec;
    std::filesystem::create_directories(root, ec);
    characterCacheBuild(job);
}

// initmanager, after the disc opens and before the overlay reads characters/: on a retail PAL disc with
// character_cache on, swap in a folder finished last run, else start the build when the folder is
// missing or its stamp is not this converter's.
inline void characterCacheStart() {
    const char* v = ::kernel::platform::setting("AOM_CHARACTER_CACHE");
    if (v && *v && std::strcmp(v, "0") == 0)
        return;
    const NicoDisc& disc = nicoDisc();
    if (disc.bootElf != "SCES_533.26" || disc.parts.empty())
        return;
    auto job = std::make_unique<CharacterCacheJob>();
    job->recipe = characterRecipe();
    const std::filesystem::path root = characterCacheRoot();
    job->dir = root / job->recipe.name;
    job->tmp = root / ("." + job->recipe.name + ".tmp");
    const std::string want = character::stamp(job->recipe);
    std::error_code ec;
    if (characterStampMatches(job->tmp, want)) {
        std::filesystem::remove_all(job->dir, ec);
        if (!ec)
            std::filesystem::rename(job->tmp, job->dir, ec);
    }
    if (characterStampMatches(job->dir, want))
        return;
    std::filesystem::create_directories(root, ec);
    job->disc = characterDiscCopy(disc);
    if (!job->disc)
        return;
    ++platform::detachedWorkers();
    SDL_Thread* t = SDL_CreateThread(characterCacheThread, "character-cache", job.get());
    if (!t) {
        --platform::detachedWorkers();
        job->disc->close();
        return;
    }
    job.release();
    SDL_DetachThread(t);
}

// --convert-character DIR: the conversion in the foreground into DIR, from disc_dir's NICO.DAT. -> exit code.
inline int characterConvertSelfTest(const char* out) {
    const char* discDir = ::kernel::platform::setting("AOM_DISC_DIR");
    const std::string nico = std::string(discDir && *discDir ? discDir : ".") + "/NICO.DAT";
    NicoDisc disc;
    if (!disc.open(nico)) {
        std::fprintf(stdout, "UNMEASURED: no %s\n", nico.c_str());
        return 3;
    }
    const uint64_t t0 = SDL_GetPerformanceCounter();
    const std::string why = character::convert(
        characterRecipe(), [&disc](uint64_t off, void* dst, size_t n) { return disc.read(off, dst, n); },
        std::filesystem::path(std::u8string(out, out + std::strlen(out))),
        [](const std::string& s) { std::fprintf(stdout, "  %s\n", s.c_str()); });
    const double ms = 1000.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0) /
                      static_cast<double>(SDL_GetPerformanceFrequency());
    disc.close();
    std::fprintf(stdout, "convert-character: %s (%.0f ms) -> %s\n", why.empty() ? "ok" : why.c_str(), ms, out);
    std::fflush(stdout);
    return why.empty() ? 0 : 1;
}

}  // namespace kernel

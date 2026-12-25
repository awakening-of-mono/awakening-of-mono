#pragma once
// Rider look (PC upgrade, settings skins + rider_look): with skins = 1,
// rider_look = corrupted plays the character in force at LV16 (the ending's look) and rider_look = clean at LV0 for
// the whole game. Wander's skins/wander_<look>/ is built in the data location from the disc
// (character::convertRiderLook) on a low-priority thread at start, as the character cache builds a character; a
// converted character's skins/<name>_<look>/ is built from its own folder (character::convertCharacterLook) at the
// player reload point (titleCharacterReloadPlayer) or at a pick, and the folder's overlay.txt repoints every level's
// player groups there or in play (link/bridges/skins_live_look.h). The character's own slots stay, so a converted character keeps its paths (skirt bones, cloak dresses) and
// Wander takes none. skins = 0 or rider_look = story: nothing is built or repointed.
#include <SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

#include "../platform/data_location_backend.h"
#include "../platform/detached_worker_backend.h"
#include "../platform/settings_backend.h"
#include "character_cache_backend.h"
#include "character_convert_backend.h"
#include "nico_overlay_backend.h"

namespace kernel {

// The looks with groups of their own; story is the disc's.
inline const char* const kRiderLooks[] = {"clean", "corrupted"};

inline bool skinsOn() {
    return ::kernel::platform::skins();
}

// `v` when it names one of kRiderLooks, else empty (the story's).
inline std::string riderLookOf(const char* v) {
    for (const char* look : kRiderLooks)
        if (v && std::strcmp(v, look) == 0)
            return look;
    return {};
}

// The rider look chosen for the game in play, kept with skins off too so a save keeps its look: the setting's at
// start, then the Skins window's pick or a loaded save's (character.dat).
inline std::string& riderLookChoice() {
    static std::string s = riderLookOf(::kernel::platform::setting("AOM_RIDER_LOOK"));
    return s;
}

// The rider look in force at the next player reload: one of kRiderLooks, or empty for the story's.
inline std::string riderLook() {
    if (!skinsOn())
        return {};
    return riderLookOf(riderLookChoice().c_str());
}

// AOM_SKINS_DIR (the environment only) names another folder.
inline std::filesystem::path skinsRoot() {
    const char* env = std::getenv("AOM_SKINS_DIR");
    if (env && *env)
        return NicoOverlay::u8p(env);
    return ::kernel::platform::dataRoot() / "skins";
}

inline std::filesystem::path riderLookFolder(const std::string& look, const std::string& who = "wander") {
    return skinsRoot() / (who + "_" + look);
}

// A converted character's .converter, or empty when its folder was not made by the character converter.
inline std::string characterConverterStamp(const std::string& who) {
    std::ifstream f(NicoOverlay::characterFolder(who) / ".converter", std::ios::binary);
    const std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return s.compare(0, 22, "aom-character-convert ") == 0 ? s : std::string();
}

// The look folder of converted character `who`, built from its folder first when missing or stale; empty when it
// cannot be.
inline std::filesystem::path characterLookFolder(const std::string& look, const std::string& who) {
    const std::string from = characterConverterStamp(who);
    if (from.empty()) {
        std::fprintf(stderr, "[skins] %s is not a converted character: the story look\n", who.c_str());
        return {};
    }
    const std::filesystem::path src = NicoOverlay::characterFolder(who);
    const std::string name = NicoOverlay::u8s(src.filename());
    const std::string want = character::characterLookStamp(look, name, from);
    const std::filesystem::path dir = riderLookFolder(look, name),
                                tmp = skinsRoot() / ("." + name + "_" + look + ".tmp");
    if (characterStampMatches(dir, want))
        return dir;
    std::error_code ec;
    std::filesystem::create_directories(skinsRoot(), ec);
    std::filesystem::remove_all(tmp, ec);
    const Uint32 t0 = SDL_GetTicks();
    const std::string why = character::convertCharacterLook(look, name, src, tmp, [](const std::string&) {});
    if (!why.empty()) {
        std::filesystem::remove_all(tmp, ec);
        std::fprintf(stderr, "[skins] %s %s: not built: %s; the story look\n", who.c_str(), look.c_str(), why.c_str());
        return {};
    }
    // A folder just written can be held a moment by another process (a virus scan): the move is tried again.
    for (int tries = 0; tries < 20; ++tries) {
        ec.clear();
        std::filesystem::remove_all(dir, ec);
        if (!ec)
            std::filesystem::rename(tmp, dir, ec);
        if (!ec)
            break;
        SDL_Delay(25);
    }
    std::fprintf(stderr, "[skins] %s %s: built from its character folder in %u ms%s%s\n", who.c_str(), look.c_str(),
                 static_cast<unsigned>(SDL_GetTicks() - t0), ec ? "; not moved in place: " : "",
                 ec ? ec.message().c_str() : "");
    return ec ? tmp : dir;
}

struct SkinsCacheJob {
    std::vector<std::string> looks;
    std::unique_ptr<NicoDisc> disc;
};

inline void skinsCacheBuild(const std::unique_ptr<SkinsCacheJob>& job) {
    NicoDisc* disc = job->disc.get();
    for (const std::string& look : job->looks) {
        const std::filesystem::path dir = riderLookFolder(look), tmp = skinsRoot() / (".wander_" + look + ".tmp");
        std::error_code ec;
        std::filesystem::remove_all(tmp, ec);
        const std::string why = character::convertRiderLook(
            look, [disc](uint64_t off, void* dst, size_t n) { return disc->read(off, dst, n); }, tmp,
            [](const std::string&) {});
        if (!why.empty()) {
            std::filesystem::remove_all(tmp, ec);
            std::fprintf(stderr, "[skins] %s: not built from the disc: %s\n", look.c_str(), why.c_str());
        } else {
            std::filesystem::remove_all(dir, ec);
            if (!ec)
                std::filesystem::rename(tmp, dir, ec);
            std::fprintf(stderr, "[skins] %s: built from the disc%s\n", look.c_str(),
                         ec ? "; it replaces the old folder at the next start" : "");
        }
        std::fflush(stderr);
    }
    job->disc->close();
}

inline int skinsCacheThread(void* p) {
    std::unique_ptr<SkinsCacheJob> job(static_cast<SkinsCacheJob*>(p));
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    skinsCacheBuild(job);
    job.reset();
    --platform::detachedWorkers();
    return 0;
}

// With skins on and a retail PAL disc: swap in `asked`'s folder finished last run, else build it when its folder is
// missing or its stamp is not this converter's. Each look is built at most once a run.
inline void skinsCacheEnsure(const std::string& asked) {
    if (!skinsOn() || riderLookOf(asked.c_str()).empty())
        return;
    static std::vector<std::string> started;
    for (const std::string& s : started)
        if (s == asked)
            return;
    const NicoDisc& disc = nicoDisc();
    if (disc.bootElf != "SCES_533.26" || disc.parts.empty())
        return;
    auto job = std::make_unique<SkinsCacheJob>();
    std::error_code ec;
    for (const char* look : kRiderLooks) {
        if (asked != look)
            continue;
        const std::filesystem::path dir = riderLookFolder(look),
                                    tmp = skinsRoot() / (std::string(".wander_") + look + ".tmp");
        const std::string want = character::riderLookStamp(look);
        if (characterStampMatches(tmp, want)) {
            std::filesystem::remove_all(dir, ec);
            if (!ec)
                std::filesystem::rename(tmp, dir, ec);
        }
        if (!characterStampMatches(dir, want))
            job->looks.push_back(look);
    }
    if (job->looks.empty())
        return;
    started.push_back(asked);
    std::fprintf(stderr, "[skins] %s: building from the disc\n", asked.c_str());
    std::fflush(stderr);
    std::filesystem::create_directories(skinsRoot(), ec);
    job->disc = characterDiscCopy(disc);
    if (!job->disc)
        return;
    ++platform::detachedWorkers();
    SDL_Thread* t = SDL_CreateThread(skinsCacheThread, "skins-cache", job.get());
    if (!t) {
        --platform::detachedWorkers();
        job->disc->close();
        return;
    }
    job.release();
    SDL_DetachThread(t);
}

// initmanager, beside characterCacheStart: the look in force at start. Only that look is built, so a start with the
// story look builds nothing; a look picked later, or a save's, is built when it is asked for.
inline void skinsCacheStart() {
    skinsCacheEnsure(riderLook());
}

// The folder riderLookApply would put in force now (empty: the story's), without building it; `ready` is false while
// that folder is not built for this converter.
inline std::filesystem::path riderLookTarget(bool& ready) {
    ready = true;
    const std::string look = riderLook();
    if (look.empty())
        return {};
    const std::string who = nicoOverlay().characterName();
    if (who.empty()) {
        const std::filesystem::path dir = riderLookFolder(look);
        ready = characterStampMatches(dir, character::riderLookStamp(look));
        return dir;
    }
    const std::string from = characterConverterStamp(who);
    if (from.empty())
        return {};
    const std::string name = NicoOverlay::u8s(NicoOverlay::characterFolder(who).filename());
    const std::filesystem::path dir = riderLookFolder(look, name);
    ready = characterStampMatches(dir, character::characterLookStamp(look, name, from));
    return dir;
}

// `look`'s folder (the chosen one by default) for the character in force is built, or its build started: a converted
// character's here
// (a few hundred ms), Wander's on the skins thread.
inline void riderLookPrepare(std::string look = riderLook()) {
    if (!skinsOn() || riderLookOf(look.c_str()).empty())
        return;
    const std::string who = nicoOverlay().characterName();
    if (who.empty())
        skinsCacheEnsure(look);
    else
        characterLookFolder(look, who);
}

// Player 2's rider look when P2 plays another character than P1 (from the co-op P2 pack): the setting's at start, then
// P2's Skins window pick or a co-op load's record. A same-character pair shares riderLookChoice.
inline std::string& riderLookChoiceP2() {
    static std::string s = riderLookOf(::kernel::platform::setting("AOM_RIDER_LOOK_P2"));
    return s;
}

inline std::string riderLookP2() {
    if (!skinsOn())
        return {};
    return riderLookOf(riderLookChoiceP2().c_str());
}

// The co-op P2 packs of `p2` beside `p1` ("wander" or a converted character's name), in two stages:
// skins/coop/<p2>_over_<p1>/player.bin (P2 and the sword case) and a
// parts pack of the groups `parts` (mantle, head, body) in `look` (empty: the story's). Returns the parts pack and
// sets `player`; `ready` is false while either is not built. With `build` they are built now (a Wander look folder is
// started on the skins thread and waited for); a build that failed is not tried again this run.
inline std::filesystem::path coopSplitPacks(const std::string& p1, const std::string& p2, const std::string& look,
                                            const int parts[3], std::filesystem::path& player, bool& ready,
                                            bool build) {
    ready = true;
    std::filesystem::path lookDir;
    if (!look.empty() && p2 == "wander") {
        lookDir = riderLookFolder(look);
        if (!characterStampMatches(lookDir, character::riderLookStamp(look))) {
            ready = false;
            if (build)
                skinsCacheEnsure(look);
        }
    } else if (!look.empty()) {
        const std::string from = characterConverterStamp(p2);
        if (from.empty()) {
            ready = false;
            return {};
        }
        const std::string name = NicoOverlay::u8s(NicoOverlay::characterFolder(p2).filename());
        lookDir = riderLookFolder(look, name);
        if (!characterStampMatches(lookDir, character::characterLookStamp(look, name, from)))
            ready = build && characterLookFolder(look, p2) == lookDir;
    }
    const std::filesystem::path dir = skinsRoot() / "coop" / (p2 + "_over_" + p1);
    player = dir / "player.bin";
    const std::filesystem::path pack =
        dir / ("parts_" + (look.empty() ? std::string("story") : look) + "_" + std::to_string(parts[0]) + "_" +
               std::to_string(parts[1]) + "_" + std::to_string(parts[2]) + ".bin");
    if (!ready)
        return pack;
    const auto stampOf = [](const std::string& who) {
        return who == "wander" ? std::string("the disc") : characterConverterStamp(who);
    };
    const auto read = [](const std::filesystem::path& p) {
        std::ifstream f(p, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    };
    const std::string wantPlayer = "aom-coop-split 1 " + p2 + " " + stampOf(p2) + " over " + p1 + " " + stampOf(p1);
    const std::string wantParts =
        wantPlayer + " look " + (lookDir.empty() ? std::string("story") : read(lookDir / ".converter"));
    std::filesystem::path playerStamp = player, partsStamp = pack;
    playerStamp += ".stamp";
    partsStamp += ".stamp";
    std::error_code ec;
    const bool havePlayer = read(playerStamp) == wantPlayer && std::filesystem::is_regular_file(player, ec);
    const bool haveParts = read(partsStamp) == wantParts && std::filesystem::is_regular_file(pack, ec);
    if (havePlayer && haveParts)
        return pack;
    ready = false;
    static std::vector<std::string> failed;  // builds that failed this run: not tried again
    const std::string key = NicoOverlay::u8s(pack) + "|" + wantParts;
    if (!build || std::find(failed.begin(), failed.end(), key) != failed.end())
        return pack;
    failed.push_back(key);
    const NicoDisc& disc = nicoDisc();
    std::unique_ptr<NicoDisc> copy = disc.bootElf == "SCES_533.26" ? characterDiscCopy(disc) : nullptr;
    if (!copy) {
        std::fprintf(stderr, "[skins] co-op %s packs: no retail PAL disc to build from\n", p2.c_str());
        return pack;
    }
    std::filesystem::create_directories(dir, ec);
    const Uint32 t0 = SDL_GetTicks();
    NicoDisc* d = copy.get();
    const std::filesystem::path p1Dir = p1 == "wander" ? std::filesystem::path() : NicoOverlay::characterFolder(p1);
    const std::filesystem::path p2Dir = p2 == "wander" ? std::filesystem::path() : NicoOverlay::characterFolder(p2);
    const std::string why =
        character::convertCoopSplitPacks([d](uint64_t off, void* dst, size_t n) { return d->read(off, dst, n); }, p1Dir,
                                         p2Dir, lookDir, parts, havePlayer ? std::filesystem::path() : player, pack);
    copy->close();
    if (why.empty()) {
        std::ofstream fp(playerStamp, std::ios::binary | std::ios::trunc);
        fp << wantPlayer;
        std::ofstream fq(partsStamp, std::ios::binary | std::ios::trunc);
        fq << wantParts;
        ready = static_cast<bool>(fp) && static_cast<bool>(fq);
    }
    if (ready)
        failed.pop_back();
    std::fprintf(stderr, "[skins] co-op %s packs beside %s, %s %d/%d/%d: %s in %u ms\n", p2.c_str(), p1.c_str(),
                 look.empty() ? "story" : look.c_str(), parts[0], parts[1], parts[2],
                 why.empty() ? (havePlayer ? "parts built" : "player and parts built") : why.c_str(),
                 static_cast<unsigned>(SDL_GetTicks() - t0));
    return pack;
}

// The one-stage co-op P2 pack of `p2` beside `p1` for a pair whose converted folder holds none (two converted
// characters, or a folder without the converter's p2_*.bin): skins/coop/<p2>_over_<p1>/story.bin.
// Empty while it is not built; with `build` it is built now,
// and a build that failed is not tried again this run.
inline std::filesystem::path coopStoryPack(const std::string& p1, const std::string& p2, bool build) {
    const auto stampOf = [](const std::string& who) {
        return who == "wander" ? std::string("the disc") : characterConverterStamp(who);
    };
    const std::string s1 = stampOf(p1), s2 = stampOf(p2);
    if (s1.empty() || s2.empty())
        return {};
    const std::filesystem::path dir = skinsRoot() / "coop" / (p2 + "_over_" + p1);
    const std::filesystem::path pack = dir / "story.bin";
    std::filesystem::path stampFile = pack;
    stampFile += ".stamp";
    const std::string want = "aom-coop-story 1 " + p2 + " " + s2 + " over " + p1 + " " + s1;
    std::ifstream sf(stampFile, std::ios::binary);
    const std::string have((std::istreambuf_iterator<char>(sf)), std::istreambuf_iterator<char>());
    sf.close();
    std::error_code ec;
    if (have == want && std::filesystem::is_regular_file(pack, ec))
        return pack;
    static std::vector<std::string> failed;  // builds that failed this run: not tried again
    const std::string key = NicoOverlay::u8s(pack) + "|" + want;
    if (!build || std::find(failed.begin(), failed.end(), key) != failed.end())
        return {};
    failed.push_back(key);
    const NicoDisc& disc = nicoDisc();
    std::unique_ptr<NicoDisc> copy = disc.bootElf == "SCES_533.26" ? characterDiscCopy(disc) : nullptr;
    if (!copy) {
        std::fprintf(stderr, "[skins] co-op %s pack beside %s: no retail PAL disc to build from\n", p2.c_str(),
                     p1.c_str());
        return {};
    }
    std::filesystem::create_directories(dir, ec);
    const Uint32 t0 = SDL_GetTicks();
    NicoDisc* d = copy.get();
    const std::string why =
        character::convertCoopPack([d](uint64_t off, void* dst, size_t n) { return d->read(off, dst, n); },
                                   NicoOverlay::characterFolder(p1), NicoOverlay::characterFolder(p2), pack);
    copy->close();
    bool ok = false;
    if (why.empty()) {
        std::ofstream fs(stampFile, std::ios::binary | std::ios::trunc);
        fs << want;
        ok = static_cast<bool>(fs);
    }
    if (ok)
        failed.pop_back();
    std::fprintf(stderr, "[skins] co-op %s pack beside %s: %s in %u ms\n", p2.c_str(), p1.c_str(),
                 why.empty() ? (ok ? "built" : "stamp not written") : why.c_str(),
                 static_cast<unsigned>(SDL_GetTicks() - t0));
    return ok ? pack : std::filesystem::path();
}

// The player reload point, after a loaded save's character came into force: the rider look chosen (riderLookChoice),
// for that character, comes into force on the virtual disc. Returns the header offsets of the pairs that changed
// (empty: the look in force is unchanged).
inline std::vector<uint32_t> riderLookApply() {
    const std::string look = riderLook();
    const std::string who = nicoOverlay().characterName();
    std::filesystem::path folder;
    if (!look.empty() && !who.empty()) {
        folder = characterLookFolder(look, who);
    } else if (!look.empty()) {
        folder = riderLookFolder(look);
        if (!characterStampMatches(folder, character::riderLookStamp(look))) {
            std::fprintf(stderr, "[skins] %s is not built yet: the story look\n", look.c_str());
            folder.clear();
        }
    }
    return nicoOverlay().setSkin(folder);
}

}  // namespace kernel

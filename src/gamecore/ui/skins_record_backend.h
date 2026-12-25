#pragma once
// Skins unlock record (PC extra, setting skins):
// aom_skins.dat beside the settings file, one record shared by
// every card, the co-op card included (as aom_unlocks.ini is). It holds the watermelon flag and, per character by name, the first-kill (Untouched) and clear (Possessed)
// flags. With skins=0 every query answers false and nothing is recorded.
#include <SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "../../kernel/io/nico_overlay_backend.h"
#include "../../kernel/pad/pad_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "achievements_backend.h"
#include "achievements_triggers_backend.h"

namespace gamecore {

inline bool aom_skinsEverySkinEarned();  // link/bridges/agro_coat.h

namespace skins_record {

inline constexpr std::uint32_t kMagic = 0x534D4F41u;  // "AOMS"
inline constexpr std::uint32_t kVersion = 1;
inline constexpr std::size_t kNameSize = 24;
inline constexpr std::uint32_t kFlagWatermelon = 1u << 0;
inline constexpr std::uint8_t kCharUntouched = 1u << 0, kCharPossessed = 1u << 1;

// aom_skins.dat: u32 magic, version, flags, character count; then per character a NUL-padded name and one flag byte
// (padded to 28 bytes).
struct FileEntry {
    char name[kNameSize];
    std::uint8_t flags;
    std::uint8_t pad[3];
};
static_assert(sizeof(FileEntry) == 28, "aom_skins.dat character entry is 28 bytes");

struct Entry {
    std::string name;
    std::uint8_t flags = 0;
};
struct Record {
    bool loaded = false;
    std::string path;  // empty: the run has no settings file, and nothing is recorded
    std::uint32_t flags = 0;
    std::vector<Entry> chars;
};
inline Record& record() {
    static Record r;
    return r;
}

inline bool enabled() {
    return ::kernel::platform::skins();
}

// AOM_SKINS_FILE, else aom_skins.dat beside the settings file; none when the run uses no settings file.
inline std::string filePath() {
    if (const char* f = std::getenv("AOM_SKINS_FILE"); f && *f)
        return ::kernel::platform::dataPathToUtf8(std::filesystem::path(f));
    const std::string& settings = ::kernel::platform::SettingsBackend::get().path;
    if (settings.empty())
        return {};
    return ::kernel::platform::dataPathToUtf8(::kernel::platform::dataPathFromUtf8(settings.c_str()).parent_path() /
                                              "aom_skins.dat");
}

// A character's key: lower case, empty (player_character unset) is Wander.
// Name invented: not in the binary
inline std::string keyOf(const std::string& character) {
    std::string k = character.empty() ? std::string("wander") : character;
    std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (k.size() >= kNameSize)
        k.resize(kNameSize - 1);
    return k;
}

inline Record& load() {
    Record& r = record();
    if (r.loaded)
        return r;
    r.loaded = true;
    r.path = filePath();
    if (r.path.empty())
        return r;
    const std::string& key = r.path;
    std::ifstream in(::kernel::platform::dataPathFromUtf8(key.c_str()), std::ios::binary);
    std::uint32_t head[4] = {};
    if (!in || !in.read(reinterpret_cast<char*>(head), sizeof head))
        return r;
    if (head[0] != kMagic || head[1] != kVersion) {
        SDL_Log("[skins] %s: not a version %u record, ignored", key.c_str(), kVersion);
        return r;
    }
    r.flags = head[2];
    for (std::uint32_t i = 0; i < head[3] && i < 256u; ++i) {
        FileEntry e{};
        if (!in.read(reinterpret_cast<char*>(&e), sizeof e))
            break;
        e.name[kNameSize - 1] = '\0';
        if (e.name[0] != '\0')
            r.chars.push_back(Entry{e.name, e.flags});
    }
    SDL_Log("[skins] record %s: watermelon %d, %zu characters", key.c_str(), (r.flags & kFlagWatermelon) ? 1 : 0,
            r.chars.size());
    return r;
}

inline void save() {
    const Record& r = record();
    if (r.path.empty())
        return;
    const std::filesystem::path path = ::kernel::platform::dataPathFromUtf8(r.path.c_str());
    std::error_code ec;
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        const std::uint32_t head[4] = {kMagic, kVersion, r.flags, static_cast<std::uint32_t>(r.chars.size())};
        out.write(reinterpret_cast<const char*>(head), sizeof head);
        for (const Entry& c : r.chars) {
            FileEntry e{};
            std::memcpy(e.name, c.name.data(), std::min(c.name.size(), kNameSize - 1));
            e.flags = c.flags;
            out.write(reinterpret_cast<const char*>(&e), sizeof e);
        }
        if (!out) {
            SDL_Log("[skins] cannot write %s", ::kernel::platform::dataPathToUtf8(tmp).c_str());
            return;
        }
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec)
        SDL_Log("[skins] cannot replace %s: %s", ::kernel::platform::dataPathToUtf8(path).c_str(),
                ec.message().c_str());
}

inline std::uint8_t charFlags(const std::string& character) {
    const std::string k = keyOf(character);
    for (const Entry& c : load().chars)
        if (c.name == k)
            return c.flags;
    return 0;
}

// Sets `bit` for `character`; true when it was not set before.
// Name invented: not in the binary
inline bool markChar(const std::string& character, std::uint8_t bit, const char* what) {
    if (!enabled())
        return false;
    Record& r = load();
    if (r.path.empty())
        return false;
    const std::string k = keyOf(character);
    auto it = std::find_if(r.chars.begin(), r.chars.end(), [&k](const Entry& c) { return c.name == k; });
    if (it == r.chars.end()) {
        r.chars.push_back(Entry{k, 0});
        it = r.chars.end() - 1;
    }
    if ((it->flags & bit) != 0)
        return false;
    it->flags |= bit;
    save();
    SDL_Log("[skins] %s unlocked for %s (%s)", what, k.c_str(), r.path.c_str());
    return true;
}

// ---- the API the Skins window and the other skins steps call ----

inline bool watermelonEaten() {
    return enabled() && (load().flags & kFlagWatermelon) != 0;
}

// Name invented: not in the binary
inline bool markWatermelonEaten() {
    if (!enabled())
        return false;
    Record& r = load();
    if (r.path.empty() || (r.flags & kFlagWatermelon) != 0)
        return false;
    r.flags |= kFlagWatermelon;
    save();
    SDL_Log("[skins] watermelon eaten: ICO mark unlocked (%s)", r.path.c_str());
    return true;
}

inline bool untouchedUnlocked(const std::string& character) {
    return enabled() && (charFlags(character) & kCharUntouched) != 0;
}

inline bool possessedUnlocked(const std::string& character) {
    return enabled() && (charFlags(character) & kCharPossessed) != 0;
}

// Name invented: not in the binary
inline bool markUntouched(const std::string& character) {
    return markChar(character, kCharUntouched, "Untouched");
}

// Name invented: not in the binary
inline bool markPossessed(const std::string& character) {
    return markChar(character, kCharPossessed, "Possessed");
}

// The characters in play: player 1's, and player 2's when it plays from its own pack (co-op, two characters).
// Name invented: not in the binary
inline std::vector<std::string> charactersInPlay() {
    std::vector<std::string> v{keyOf(::kernel::nicoOverlay().character)};
    if (coopMixedCharacters()) {
        const std::string p2 = keyOf(coopCharacter(1));
        if (p2 != v.front())
            v.push_back(p2);
    }
    return v;
}

// Every skin earned, after an event: the achievement, once.
// Name invented: not in the binary
inline void checkEverySkin() {
    if (aom_skinsEverySkinEarned())
        achievements::unlock(achievements::kEverySkin);
}

// Name invented: not in the binary
inline void creditFirstKill(const std::vector<std::string>& who) {
    for (const std::string& c : who)
        markUntouched(c);
    checkEverySkin();
}

// Name invented: not in the binary
inline void creditClear(const std::vector<std::string>& who) {
    for (const std::string& c : who) {
        markPossessed(c);
        if (c == "wander")
            achievements::unlock(achievements::kPossessedWander);
        else if (c == "mono")
            achievements::unlock(achievements::kPossessedMono);
    }
    checkEverySkin();
}

// Name invented: not in the binary
inline void creditWatermelon() {
    markWatermelonEaten();
    achievements::unlock(achievements::kWatermelon);
    checkEverySkin();
}

// The clear: achievements::clearTick's test with its own previous count (that tick runs only while achievements
// record).
// Name invented: not in the binary
inline void clearTick() {
    static std::int32_t was = 0;
    const std::int32_t now = gameClearCnt();
    const bool rose = ::gameflowState() == 4 && now > was;
    was = now;
    if (rose && enabled())
        creditClear(charactersInPlay());
}

#if AOM_DEBUG_TOOLS
// AOM_SKINS_EVENT=<pad tick>:<event>[@<character>+<character>][,...], event kill | clear | eat: the event's credit at
// that tick, past the game's own test (story kill of the first colossus, a clear, the watermelon), for testing.
// Without @ the characters in play are credited.
// Name invented: not in the binary
inline void debugEventTick() {
    static const std::string env = [] {
        const char* e = std::getenv("AOM_SKINS_EVENT");
        return e != nullptr ? std::string(e) : std::string();
    }();
    static std::size_t pos = 0;
    while (pos < env.size()) {
        const std::size_t colon = env.find(':', pos);
        if (colon == std::string::npos) {
            pos = env.size();
            return;
        }
        if (::kernel::pad_backend_detail::tickCount() < std::strtoul(env.c_str() + pos, nullptr, 10))
            return;
        const std::size_t end = std::min(env.find(',', colon), env.size());
        std::string ev = env.substr(colon + 1, end - colon - 1);
        std::vector<std::string> who;
        if (const std::size_t at = ev.find('@'); at != std::string::npos) {
            std::string list = ev.substr(at + 1);
            ev.resize(at);
            for (std::size_t s = 0; s <= list.size();) {
                const std::size_t plus = std::min(list.find('+', s), list.size());
                if (plus > s)
                    who.push_back(keyOf(list.substr(s, plus - s)));
                s = plus + 1;
            }
        } else {
            who = charactersInPlay();
        }
        SDL_Log("[skins] AOM_SKINS_EVENT %s (%zu characters)", ev.c_str(), who.size());
        if (enabled()) {
            if (ev == "kill")
                creditFirstKill(who);
            else if (ev == "clear")
                creditClear(who);
            else if (ev == "eat")
                creditWatermelon();
        }
        pos = end + 1;
    }
}
#endif

}  // namespace skins_record

// st_boss_dead's last decision (aom_bossRushAfterKill): the first colossus killed in the story unlocks Untouched for
// the characters in play.
// Name invented: not in the binary
inline void aom_skinsColossusKilled() {
    namespace sr = skins_record;
    if (!sr::enabled() || !achievements::storyMode() || bossRush::rowOf(deadBoss()) != 0)
        return;
    sr::creditFirstKill(sr::charactersInPlay());
}

// nico_setFruitsFlag, the eaten fruit's ids: the watermelon (step 5b) carries tree 0xFFFFFFFF and fruit -1, which
// fruitsFlagSet ignores.
// Name invented: not in the binary
inline void aom_skinsFruitEaten(std::uint32_t tree, std::uint32_t fruit) {
    if (tree != 0xFFFFFFFFu || fruit != 0xFFFFFFFFu || !skins_record::enabled())
        return;
    skins_record::creditWatermelon();
}

// runtime::frameBegin, after the achievements' ticks.
// Name invented: not in the binary
inline void aom_skinsTick() {
    skins_record::clearTick();
#if AOM_DEBUG_TOOLS
    skins_record::debugEventTick();
#endif
}

}  // namespace gamecore

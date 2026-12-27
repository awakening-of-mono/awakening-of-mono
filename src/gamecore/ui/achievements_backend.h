#pragma once
// Achievements (PC extra, setting achievements): the table, the store
// (aom_achievements.ini beside the settings file, the date earned of each achievement), unlock and the popup queue.
// The popup and the page are in achievements_ui_backend.h; this header needs nothing of the game, so a trigger can
// include it from any host file and call unlock(id).
#include <SDL.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../../kernel/platform/settings_backend.h"

namespace gamecore {
namespace achievements {

enum Tier { kBronze, kSilver, kGold, kPlatinum };

// In the page's order.
enum Id : int {
    kRitualComplete,
    kValus,
    kQuadratus,
    kGaius,
    kPhaedra,
    kAvion,
    kBarba,
    kHydrus,
    kKuromori,
    kBasaran,
    kDirge,
    kCelosia,
    kPelagia,
    kPhalanx,
    kCenobia,
    kArgus,
    kMalus,
    kPromiseKept,
    kHarderThanBefore,
    kTheGarden,
    kBorrowedWings,
    kHangInThere,
    kTimeWellSpent,
    kTimeRaider,
    kRiverRider,
    kStuntman,
    kHarvestSeason,
    kBeliever,
    kWhiteTailHunter,
    kUnbending,
    kIronGrip,
    kUnbroken,
    kWithoutRespite,
    kSideBySide,
    kTwoTravellers,
    kNotYet,
    kNoWayICanLose,
    kHerOwnJourney,
    kCaesar,
    kWatermelon,
    kPossessedWander,
    kPossessedMono,
    kEverySkin,
    kAwakeningOfMono,
    kEatMe,
    kDrinkMe,
    kTravellersDiary,
    kBullseye,
    kCount
};

struct Def {
    const char* key;  // the store's key, and the strings' ach_name_ / ach_desc_ suffix; no digits (the ini parser)
    Tier tier;
    bool secret;
};
inline constexpr Def kTable[kCount] = {
    {"ritual_complete", kPlatinum, false},
    {"valus", kBronze, false},
    {"quadratus", kBronze, false},
    {"gaius", kBronze, false},
    {"phaedra", kBronze, false},
    {"avion", kBronze, false},
    {"barba", kBronze, false},
    {"hydrus", kBronze, false},
    {"kuromori", kBronze, false},
    {"basaran", kBronze, false},
    {"dirge", kBronze, false},
    {"celosia", kBronze, false},
    {"pelagia", kBronze, false},
    {"phalanx", kBronze, false},
    {"cenobia", kBronze, false},
    {"argus", kBronze, false},
    {"malus", kBronze, false},
    {"promise_kept", kSilver, false},
    {"harder_than_before", kSilver, false},
    {"the_garden", kGold, true},
    {"borrowed_wings", kBronze, false},
    {"hang_in_there", kSilver, true},
    {"time_well_spent", kSilver, false},
    {"time_raider", kGold, false},
    {"river_rider", kBronze, false},
    {"stuntman", kSilver, false},
    {"harvest_season", kGold, false},
    {"believer", kSilver, false},
    {"white_tail_hunter", kGold, false},
    {"unbending", kGold, false},
    {"iron_grip", kGold, false},
    {"unbroken", kSilver, true},
    {"without_respite", kGold, true},
    {"side_by_side", kGold, true},
    {"two_travellers", kSilver, true},
    {"not_yet", kBronze, true},
    {"no_way_i_can_lose", kBronze, true},
    {"her_own_journey", kGold, true},
    {"caesar", kBronze, true},
    {"watermelon", kBronze, true},
    {"possessed_wander", kSilver, true},
    {"possessed_mono", kSilver, true},
    {"every_skin", kGold, true},
    {"awakening_of_mono", kPlatinum, true},
    {"eat_me", kBronze, true},
    {"drink_me", kBronze, true},
    {"travellers_diary", kSilver, true},
    {"bullseye", kBronze, true},
};

// Ritual Complete: the 30 other entries from the PS3 list.
constexpr int kRitualFirst = kValus, kRitualLast = kIronGrip;
// Awakening of Mono: the 12 other new entries.
constexpr int kAwakeningFirst = kUnbroken, kAwakeningLast = kEverySkin;
constexpr int kStuntCount = 10;

struct Store {
    bool loaded = false;
    std::string path;
    std::string date[kCount];  // YYYY-MM-DD; empty while not earned
    std::uint32_t stunts = 0;
    std::uint32_t savePoints = 0;    // Believer: bit n, a real save made at the save point of flag n + 1
    std::uint32_t photoColossi = 0;  // Traveller's Diary: bit = the colossus's story row, a photo that counted
};
inline Store& store() {
    static Store s;
    return s;
}

inline bool enabled() {
    return ::kernel::platform::achievements();
}

// Headless and hidden-window runs have no settings file: nothing is earned, shown or stored, so the gates cannot move.
inline bool recording() {
    return enabled() && !::kernel::platform::SettingsBackend::get().path.empty();
}

inline std::string filePath() {
    const std::string& settings = ::kernel::platform::SettingsBackend::get().path;
    if (settings.empty())
        return {};
    return ::kernel::platform::dataPathToUtf8(::kernel::platform::dataPathFromUtf8(settings.c_str()).parent_path() /
                                              "aom_achievements.ini");
}

inline void load() {
    Store& s = store();
    if (s.loaded)
        return;
    s.loaded = true;
    s.path = filePath();
    if (s.path.empty())
        return;
    std::ifstream in(::kernel::platform::dataPathFromUtf8(s.path.c_str()));
    std::string line;
    while (std::getline(in, line)) {
        char key[32] = {}, value[16] = {};
        if (std::sscanf(line.c_str(), " %31[a-z_] = %15s", key, value) != 2)
            continue;
        if (std::strcmp(key, "stunts") == 0) {
            s.stunts = static_cast<std::uint32_t>(std::strtoul(value, nullptr, 10));
            continue;
        }
        if (std::strcmp(key, "save_points") == 0) {
            s.savePoints = static_cast<std::uint32_t>(std::strtoul(value, nullptr, 10));
            continue;
        }
        if (std::strcmp(key, "photo_colossi") == 0) {
            s.photoColossi = static_cast<std::uint32_t>(std::strtoul(value, nullptr, 10));
            continue;
        }
        for (int i = 0; i < kCount; ++i)
            if (std::strcmp(key, kTable[i].key) == 0)
                s.date[i] = value;
    }
}

inline void save() {
    const Store& s = store();
    if (s.path.empty())
        return;
    const std::string tmp = s.path + ".tmp";
    {
        std::ofstream out(::kernel::platform::dataPathFromUtf8(tmp.c_str()), std::ios::trunc);
        if (out) {
            out << "# Achievements earned (setting achievements): the date of each.\n";
            for (int i = 0; i < kCount; ++i)
                if (!s.date[i].empty())
                    out << kTable[i].key << " = " << s.date[i] << '\n';
            out << "stunts = " << s.stunts << '\n';
            out << "save_points = " << s.savePoints << '\n';
            out << "photo_colossi = " << s.photoColossi << '\n';
        }
        if (!out) {
            SDL_Log("[achievements] cannot write %s", tmp.c_str());
            return;
        }
    }
    std::error_code ec;
    std::filesystem::rename(::kernel::platform::dataPathFromUtf8(tmp.c_str()),
                            ::kernel::platform::dataPathFromUtf8(s.path.c_str()), ec);
    if (ec)
        SDL_Log("[achievements] cannot replace %s: %s", s.path.c_str(), ec.message().c_str());
}

// Sticky for the run: a debug source was used, so nothing is earned until the next New Game or card load. The reason
// is logged once.
struct Taint {
    bool on = false;
    const char* reason = nullptr;
};
inline Taint& taintState() {
    static Taint t;
    return t;
}

// Name invented: not in the binary
inline void taint(const char* reason) {
    Taint& t = taintState();
    if (!t.on) {
        SDL_Log("[achievements] debug taint: %s (nothing is earned until the next New Game or card load)", reason);
        t.reason = reason;
    }
    t.on = true;
}

// Name invented: not in the binary
inline bool tainted() {
    return taintState().on;
}

// A New Game or a card load: a fresh record of play, the taint gone.
// Name invented: not in the binary
inline void clearTaint() {
    if (taintState().on)
        SDL_Log("[achievements] taint cleared");
    taintState() = Taint{};
}

inline std::vector<int>& queue() {
    static std::vector<int> q;
    return q;
}

inline bool earned(int id) {
    load();
    return id >= 0 && id < kCount && !store().date[id].empty();
}

// Today's date from the host clock.
inline std::string today() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char b[16];
    std::snprintf(b, sizeof b, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    return b;
}

inline bool allEarned(int first, int last) {
    for (int i = first; i <= last; ++i)
        if (!earned(i))
            return false;
    return true;
}

// The next achievement to show: platinum waits until nothing else is queued. -1 when none.
inline int takeQueued() {
    std::vector<int>& q = queue();
    if (q.empty())
        return -1;
    for (std::size_t k = 0; k < q.size(); ++k)
        if (kTable[q[k]].tier != kPlatinum) {
            const int id = q[k];
            q.erase(q.begin() + static_cast<std::ptrdiff_t>(k));
            return id;
        }
    const int id = q.front();
    q.erase(q.begin());
    return id;
}

inline void earn(int id, bool debug) {
    if (id < 0 || id >= kCount || !recording())
        return;
    load();
    Store& s = store();
    if (!s.date[id].empty())
        return;
    if (tainted() && !debug) {
        SDL_Log("[achievements] %s not earned: debug tools were used in this play (%s)", kTable[id].key,
                taintState().reason ? taintState().reason : "unknown");
        return;
    }
    s.date[id] = today();
    queue().push_back(id);
    SDL_Log("[achievements] earned %s (%s)", kTable[id].key, s.date[id].c_str());
    if (allEarned(kRitualFirst, kRitualLast) && id != kRitualComplete)
        earn(kRitualComplete, debug);
    if (allEarned(kAwakeningFirst, kAwakeningLast) && id != kAwakeningOfMono)
        earn(kAwakeningOfMono, debug);
    save();
}

// Earns one, stored at once. Refused with the setting off, in a run without a settings file, and after a debug source.
// Name invented: not in the binary
inline void unlock(int id) {
    earn(id, false);
}

// One of the 10 stunts seen (bit 0..9, kept across runs): Stuntman once all are.
// Name invented: not in the binary
inline void noteStunt(int bit) {
    if (bit < 0 || bit >= kStuntCount || !recording() || tainted())
        return;
    load();
    Store& s = store();
    if ((s.stunts >> bit) & 1u)
        return;
    s.stunts |= 1u << bit;
    save();
    if (s.stunts == (1u << kStuntCount) - 1u)
        unlock(kStuntman);
}

// A photo counted for the colossus of story row `row` (0..15, kept across runs): Traveller's Diary once all have.
// Name invented: not in the binary
inline void notePhotoColossus(int row) {
    if (row < 0 || row > kMalus - kValus || !recording() || tainted())
        return;
    load();
    Store& s = store();
    if ((s.photoColossi >> row) & 1u)
        return;
    s.photoColossi |= 1u << row;
    save();
    SDL_Log("[achievements] photo colossus row %d, mask 0x%04x", row, s.photoColossi);
    if (s.photoColossi == 0xFFFFu)
        unlock(kTravellersDiary);
}

// Her Own Journey: the current playthrough's story kills as Mono (bit = the colossus's story row). Kept per save in
// character.dat (save_character_backend.h).
// Name invented: not in the binary
inline std::uint32_t& monoKills() {
    static std::uint32_t k = 0;
    return k;
}
constexpr std::uint32_t kAllMonoKills = 0xFFFFu;

// The F1 debug menu's: a grant ignores the taint, the rest of unlock's guards stand.
// Name invented: not in the binary
inline void debugGrant(int id) {
    earn(id, true);
}

// Name invented: not in the binary
inline void debugResetAll() {
    if (!recording())
        return;
    load();
    Store& s = store();
    for (std::string& d : s.date)
        d.clear();
    s.stunts = 0;
    s.savePoints = 0;
    s.photoColossi = 0;
    queue().clear();
    save();
    SDL_Log("[achievements] all reset");
}

}  // namespace achievements
}  // namespace gamecore

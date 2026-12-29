#pragma once
// Stats (PC extra, setting stats): the counts of all play across every save, kept in aom_stats.ini beside the settings
// file (aom_stats_modded.ini with a mod on). The triggers are in stats_triggers_backend.h; this header needs nothing of
// the game, so any host file can include it and count.
#include <SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#include "../../kernel/platform/mod_lua_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "achievements_backend.h"

namespace gamecore {
namespace stats {

// Numbered as records' modes.
enum Mode : int { kNormal, kHard, kCoop, kCoopHard, kModes };
enum Kill : int { kStory, kReminiscence, kTimeAttack, kRush, kKills };
constexpr int kColossi = 16;  // by story row, 0 Valus

struct Store {
    double playTime[kModes] = {};                           // seconds
    double fastest[kModes] = {};                            // seconds; 0 none
    double distFoot = 0.0, distAgro = 0.0, distSwim = 0.0;  // metres
    double highestFall = 0.0;                               // metres
    double damageTaken = 0.0;
    double rideHawk = 0.0, rideFish = 0.0, underwater = 0.0, resistLight = 0.0;  // seconds
    double climbTime = 0.0, longestClimb = 0.0;                                  // seconds
    double strongestStab = 0.0;                                                  // percent
    double closestWin = -1.0;                                                    // percent; negative none
    double coopTime = 0.0;                                                       // seconds
    std::uint64_t deaths = 0, prayers = 0, fruit = 0, tails = 0, photos = 0;
    std::uint64_t agroCalls = 0, stunts = 0, agroFalls = 0;
    std::uint64_t stabs = 0, sigils = 0;
    std::uint64_t arrowsFired = 0, arrowsHit = 0, harpoonsThrown = 0, harpoonsHit = 0;
    std::uint64_t thrownOff = 0;
    std::uint64_t coopKills = 0, partnerRevived = 0, timesRevived = 0, timesDowned = 0;
    std::uint32_t shrines = 0;       // bit n: the save point of flag n + 1
    std::uint32_t specialItems = 0;  // bit n: special item n
    std::uint64_t kills[kColossi][kKills] = {};
    std::uint64_t colossusDeaths[kColossi] = {};
};

struct File {
    Store s;
    bool loaded = false;
    bool modded = false;
    bool dirty = false;
    bool samples = false;  // debugFillSamples' values are shown: nothing is counted or written
    std::string path;      // empty: nothing is recorded
};
inline File& file() {
    static File f;
    return f;
}

constexpr int kFileVersion = 1;

// Every single value and its key; no digits in a key (the ini parser), a digit after it is the colossus.
template <typename S, typename Fn> inline void eachValue(S& s, Fn&& fn) {
    static constexpr const char* kPlay[kModes] = {"play_time_normal", "play_time_hard", "play_time_coop",
                                                  "play_time_coop_hard"};
    static constexpr const char* kFastest[kModes] = {"fastest_normal", "fastest_hard", "fastest_coop",
                                                     "fastest_coop_hard"};
    for (int m = 0; m < kModes; ++m) {
        fn(kPlay[m], s.playTime[m]);
        fn(kFastest[m], s.fastest[m]);
    }
    fn("dist_foot", s.distFoot);
    fn("dist_agro", s.distAgro);
    fn("dist_swim", s.distSwim);
    fn("highest_fall", s.highestFall);
    fn("damage_taken", s.damageTaken);
    fn("ride_hawk", s.rideHawk);
    fn("ride_fish", s.rideFish);
    fn("underwater", s.underwater);
    fn("resist_light", s.resistLight);
    fn("climb_time", s.climbTime);
    fn("longest_climb", s.longestClimb);
    fn("strongest_stab", s.strongestStab);
    fn("closest_win", s.closestWin);
    fn("coop_time", s.coopTime);
    fn("deaths", s.deaths);
    fn("prayers", s.prayers);
    fn("fruit", s.fruit);
    fn("tails", s.tails);
    fn("photos", s.photos);
    fn("agro_calls", s.agroCalls);
    fn("stunts", s.stunts);
    fn("agro_falls", s.agroFalls);
    fn("stabs", s.stabs);
    fn("sigils", s.sigils);
    fn("arrows_fired", s.arrowsFired);
    fn("arrows_hit", s.arrowsHit);
    fn("harpoons_thrown", s.harpoonsThrown);
    fn("harpoons_hit", s.harpoonsHit);
    fn("thrown_off", s.thrownOff);
    fn("coop_kills", s.coopKills);
    fn("partner_revived", s.partnerRevived);
    fn("times_revived", s.timesRevived);
    fn("times_downed", s.timesDowned);
    fn("shrines", s.shrines);
    fn("special_items", s.specialItems);
}

template <typename S, typename Fn> inline void eachColossusValue(S& s, Fn&& fn) {
    static constexpr const char* kKill[kKills] = {"kills_story_", "kills_reminiscence_", "kills_time_attack_",
                                                  "kills_rush_"};
    for (int i = 0; i < kColossi; ++i) {
        for (int k = 0; k < kKills; ++k)
            fn(kKill[k], i, s.kills[i][k]);
        fn("deaths_", i, s.colossusDeaths[i]);
    }
}

inline void parse(const char* v, double& out) {
    out = std::strtod(v, nullptr);
}
inline void parse(const char* v, std::uint64_t& out) {
    out = std::strtoull(v, nullptr, 10);
}
inline void parse(const char* v, std::uint32_t& out) {
    out = static_cast<std::uint32_t>(std::strtoul(v, nullptr, 10));
}
inline std::string print(double v) {
    char b[64];
    std::snprintf(b, sizeof b, "%.3f", v);
    return b;
}
inline std::string print(std::uint64_t v) {
    return std::to_string(v);
}
inline std::string print(std::uint32_t v) {
    return std::to_string(v);
}

inline bool enabled() {
    return ::kernel::platform::stats();
}

// AOM_STATS_FILE, else aom_stats.ini beside the settings file; none when the run uses no settings file (headless and
// hidden-window runs), so the gates cannot move.
inline std::string filePath(bool modded) {
    if (const char* f = std::getenv("AOM_STATS_FILE"); f && *f)
        return ::kernel::platform::dataPathToUtf8(std::filesystem::path(f)) + (modded ? ".modded" : "");
    const std::string& settings = ::kernel::platform::SettingsBackend::get().path;
    if (settings.empty())
        return {};
    return ::kernel::platform::dataPathToUtf8(::kernel::platform::dataPathFromUtf8(settings.c_str()).parent_path() /
                                              (modded ? "aom_stats_modded.ini" : "aom_stats.ini"));
}

// Writes the file when a count changed since the last write.
// Name invented: not in the binary
inline void flush() {
    File& f = file();
    if (!f.loaded || !f.dirty || f.samples || f.path.empty())
        return;
    f.dirty = false;
    const std::string tmp = f.path + ".tmp";
    {
        std::ofstream out(::kernel::platform::dataPathFromUtf8(tmp.c_str()), std::ios::trunc);
        if (out) {
            out << "# Play stats (setting stats): times in seconds, distances in metres.\n";
            out << "stats_version = " << kFileVersion << '\n';
            eachValue(f.s, [&out](const char* key, const auto& v) { out << key << " = " << print(v) << '\n'; });
            eachColossusValue(f.s, [&out](const char* key, int i, const std::uint64_t& v) {
                if (v != 0)
                    out << key << i + 1 << " = " << v << '\n';
            });
            out.flush();
        }
        if (!out) {
            SDL_Log("[stats] cannot write %s", tmp.c_str());
            return;
        }
    }
    std::error_code ec;
    std::filesystem::rename(::kernel::platform::dataPathFromUtf8(tmp.c_str()),
                            ::kernel::platform::dataPathFromUtf8(f.path.c_str()), ec);
    if (ec)
        SDL_Log("[stats] cannot replace %s: %s", f.path.c_str(), ec.message().c_str());
}

// Reads the file once, and the other file when a mod is turned on or the last one off.
inline void load() {
    File& f = file();
    const bool modded = ::kernel::platform::modsInForce();
    if (f.loaded && (f.modded == modded || f.samples))
        return;
    flush();
    f = File{};
    f.loaded = true;
    f.modded = modded;
    f.path = filePath(modded);
    if (f.path.empty())
        return;
    const std::filesystem::path p = ::kernel::platform::dataPathFromUtf8(f.path.c_str());
    std::ifstream in(p);
    if (!in) {
        std::error_code ec;
        if (std::filesystem::exists(p, ec) || ec) {
            SDL_Log("[stats] cannot read %s: nothing is counted", f.path.c_str());
            f.path.clear();
        }
        return;
    }
    std::string line;
    while (std::getline(in, line)) {
        char key[32] = {}, value[32] = {};
        int n = 0;
        if (std::sscanf(line.c_str(), " %31[a-z_] = %31s", key, value) == 2)
            eachValue(f.s, [&](const char* k, auto& v) {
                if (std::strcmp(k, key) == 0)
                    parse(value, v);
            });
        else if (std::sscanf(line.c_str(), " %31[a-z_]%d = %31s", key, &n, value) == 3)
            eachColossusValue(f.s, [&](const char* k, int i, std::uint64_t& v) {
                if (i + 1 == n && std::strcmp(k, key) == 0)
                    parse(value, v);
            });
    }
}

// Name invented: not in the binary
inline const Store& view() {
    load();
    return file().s;
}

// AOM_STATS_DEBUG=1 counts in a play that used debug tools, for the tests of the counts.
inline bool countsTainted() {
#if defined(AOM_DEBUG_TOOLS) && AOM_DEBUG_TOOLS
    static const bool on = [] {
        const char* v = std::getenv("AOM_STATS_DEBUG");
        return v != nullptr && *v != '\0' && *v != '0';
    }();
    return on;
#else
    return false;
#endif
}

// Name invented: not in the binary
inline bool recording() {
    if (!enabled())
        return false;
    load();
    return !file().path.empty() && !file().samples && (!achievements::tainted() || countsTainted());
}

// The triggers' writes; each does nothing while recording() is false.
template <typename T, typename V> inline void add(T Store::* field, V n) {
    if (!recording() || !(n > V{}))
        return;
    file().s.*field += static_cast<T>(n);
    file().dirty = true;
}
inline void count(std::uint64_t Store::* field) {
    add(field, 1);
}
inline void addPlayTime(int mode, double seconds) {
    if (mode < 0 || mode >= kModes || !(seconds > 0.0) || !recording())
        return;
    file().s.playTime[mode] += seconds;
    file().dirty = true;
}
inline void raise(double Store::* field, double v) {
    if (!recording() || !(v > file().s.*field))
        return;
    file().s.*field = v;
    file().dirty = true;
}
inline void noteFastest(int mode, double seconds) {
    if (mode < 0 || mode >= kModes || !(seconds > 0.0) || !recording())
        return;
    double& best = file().s.fastest[mode];
    if (best > 0.0 && best <= seconds)
        return;
    best = seconds;
    file().dirty = true;
}
inline void noteWin(double percent) {
    if (percent < 0.0 || !recording())
        return;
    double& low = file().s.closestWin;
    if (low >= 0.0 && low <= percent)
        return;
    low = percent;
    file().dirty = true;
}
inline void noteBits(std::uint32_t Store::* field, std::uint32_t bits) {
    if (!recording() || (bits & ~(file().s.*field)) == 0)
        return;
    file().s.*field |= bits;
    file().dirty = true;
}
inline void noteKill(int row, int kind) {
    if (row < 0 || row >= kColossi || kind < 0 || kind >= kKills || !recording())
        return;
    ++file().s.kills[row][kind];
    file().dirty = true;
}
inline void noteColossusDeath(int row) {
    if (row < 0 || row >= kColossi || !recording())
        return;
    ++file().s.colossusDeaths[row];
    file().dirty = true;
}

// ---- what the window derives ----

inline std::uint64_t totalKills(int row) {
    std::uint64_t n = 0;
    for (const std::uint64_t k : view().kills[row])
        n += k;
    return n;
}
// Percent; negative while nothing was shot or thrown.
inline double accuracy() {
    const Store& s = view();
    const std::uint64_t shots = s.arrowsFired + s.harpoonsThrown;
    return shots == 0
               ? -1.0
               : std::min(100.0, 100.0 * static_cast<double>(s.arrowsHit + s.harpoonsHit) / static_cast<double>(shots));
}
// Colossus rows; -1 none. The earlier colossus wins a tie.
inline int mostDefeated() {
    int row = -1;
    for (int i = 0; i < kColossi; ++i)
        if (totalKills(i) > (row < 0 ? 0 : totalKills(row)))
            row = i;
    return row;
}
// A colossus not yet defeated is left out: the window keeps it hidden.
inline int deadliest() {
    const Store& s = view();
    int row = -1;
    for (int i = 0; i < kColossi; ++i)
        if (totalKills(i) > 0 && s.colossusDeaths[i] > (row < 0 ? 0 : s.colossusDeaths[row]))
            row = i;
    return row;
}

#if defined(AOM_DEBUG_TOOLS) && AOM_DEBUG_TOOLS
// Shows made-up counts, of an early game or of a long-played one, until debugReset; the file keeps the real ones.
// Name invented: not in the binary
inline void debugFillSamples(bool late) {
    load();
    flush();
    File& f = file();
    f.samples = true;
    f.dirty = false;
    Store s;
    s.playTime[kNormal] = late ? 183725.0 : 5025.0;
    s.distFoot = late ? 184250.0 : 3120.0;
    s.distAgro = late ? 612480.0 : 5410.0;
    s.distSwim = late ? 21360.0 : 145.0;
    s.highestFall = late ? 41.7 : 9.3;
    s.damageTaken = late ? 18422.0 : 310.0;
    s.climbTime = late ? 30125.0 : 402.0;
    s.longestClimb = late ? 312.0 : 74.0;
    s.strongestStab = late ? 34.0 : 21.0;
    s.closestWin = late ? 1.4 : 38.0;
    s.deaths = late ? 87 : 8;
    s.prayers = late ? 146 : 3;
    s.fruit = late ? 212 : 1;
    s.agroCalls = late ? 1840 : 26;
    s.stunts = late ? 322 : 2;
    s.agroFalls = late ? 41 : 1;
    s.stabs = late ? 1204 : 14;
    s.sigils = late ? 143 : 3;
    s.arrowsFired = late ? 3310 : 24;
    s.arrowsHit = late ? 1922 : 9;
    s.thrownOff = late ? 268 : 4;
    s.shrines = late ? 0x01FFFFFFu : 0x7u;
    s.kills[0][kStory] = 1;
    s.kills[1][kStory] = 1;
    s.colossusDeaths[1] = 2;
    s.colossusDeaths[2] = 5;
    if (late) {
        s.playTime[kHard] = 61240.0;
        s.playTime[kCoop] = 25210.0;
        s.playTime[kCoopHard] = 7384.0;
        s.fastest[kNormal] = 21843.0;
        s.fastest[kHard] = 16502.0;
        s.fastest[kCoop] = 23110.0;
        s.rideHawk = 418.0;
        s.rideFish = 266.0;
        s.underwater = 1312.0;
        s.resistLight = 143.0;
        s.coopTime = s.playTime[kCoop] + s.playTime[kCoopHard];
        s.tails = 178;
        s.photos = 64;
        s.harpoonsThrown = 47;
        s.harpoonsHit = 31;
        s.specialItems = 0x07FFFFFEu;
        s.coopKills = 19;
        s.partnerRevived = 12;
        s.timesRevived = 9;
        s.timesDowned = 15;
        for (int i = 0; i < kColossi; ++i) {
            const std::uint64_t n = static_cast<std::uint64_t>(i);
            s.kills[i][kStory] = 3 + n % 3;
            s.kills[i][kReminiscence] = n % 4;
            s.kills[i][kTimeAttack] = 2 + (n * 5) % 11;
            s.kills[i][kRush] = 1 + n % 2;
            s.colossusDeaths[i] = (n * 7) % 13;
        }
    }
    f.s = s;
}

// Ends the samples, the real counts back; without samples, sets every count to 0.
// Name invented: not in the binary
inline void debugReset() {
    File& f = file();
    if (f.samples) {
        f = File{};
        load();
        return;
    }
    load();
    f.s = Store{};
    f.dirty = true;
    flush();
}
#endif

}  // namespace stats
}  // namespace gamecore

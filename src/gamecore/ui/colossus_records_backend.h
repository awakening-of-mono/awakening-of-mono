#pragma once
// The Records page (PC upgrade, setting colossus_records):
// a tab per mode, Normal, Hard, Co-op and Co-op Hard (then Boss Rush's, once a clear unlocks it), each with one row per
// colossus, eight a page: its Time Attack best against its time limit with the beaten mark, and its story fight times,
// best and latest. Left / Right turn the page, the tab buttons change the tab. It opens from a row under Bonus
// Material's Gallery (ui/title_records_backend.h) and from a row of the gameplay pause list
// (ui/pause_save_ui_backend.h).
//
// The game keeps one Time Attack best per colossus, in the loaded game's mode, and none at the title, so the
// page reads its own copy: aom_records.ini beside the settings file, never the memory card. A loaded save's best times
// are taken into it under the save's mode, the lower kept, and each new best as the game stores it; not from the game's
// cells in between, which at the title hold the last save's whatever is chosen there. Story fight times are
// timed here, under the game's mode: from the end of the intro the colossus's boot plays (bossStatStartDemo) to its
// kill (st_boss_dead), in the save's play-time count (vschedGameTime), which stands still while a menu is open.
// With a mod on (cosmetic ones included) the records are kept apart, in aom_records_modded.ini, and the page and Boss
// Rush's table say Modded.
#include <SDL.h>
#include <bgfx/bgfx.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/host_menu_mouse_backend.h"
#include "../../kernel/platform/mod_lua_backend.h"
#include "../../kernel/platform/photo_album_entry_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "options_ui_strings.h"
#include "pause_save_ui_backend.h"
#include "../boss/boss_status_struct.h"
#include "../save/omake_stat_struct.h"

namespace manager {
inline void* texSearchMopByName(const char* name);  // tex/tex_object.h
inline void* spriteCreateObject(void* allocator, void* texData);
inline void spriteSetPosition(void* spriteObj, float x, float y);
inline void spriteSetScale(void* spriteObj, float scaleX, float scaleY);
inline void spriteSetRotation(void* spriteObj, float rotation);
inline void spriteSetColor(void* spriteObj, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
inline void spriteSetBlendMode(void* spriteObj, int32_t mode, int32_t srcFactor, int32_t dstFactor);
inline void spriteSetTextureCoordinateST(void* spriteObj, float s0, float t0, float width, float height);
inline void spriteDeleteObject(void* sprite);
inline int32_t mcGetGameClearFlag();  // save/mc_game_clear_flag.h
}  // namespace manager

namespace gamecore {

extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT
extern int DldSysUndefSymbol;
extern std::int32_t _gameWorkChk(int index);
inline bool aom_bossRushRunning();  // ui/boss_rush_backend.h: a Boss Rush's fights are not story fights
inline void achievementsOpenPause(std::uint32_t obj, std::uint32_t cls,
                                  std::uintptr_t done);  // ui/achievements_ui_backend.h
inline void statsOpenPause(std::uint32_t obj, std::uint32_t cls, std::uintptr_t done);  // ui/stats_ui_backend.h
inline void skinsWindowOpenPause(std::uint32_t obj, std::uint32_t cls,
                                 std::uintptr_t done);  // ui/skins_window_backend.h

namespace ngPopup {
inline ::manager::menuui::LegendItem directionItem(const std::string& label, bool vertical,
                                                   bool both);  // ui/new_game_popup_backend.h
}  // namespace ngPopup

namespace records {

namespace mui = ::manager::menuui;
using ::kernel::ps2mem::ps2ptr;
using pauseSaveUi::F;
using pauseSaveUi::W;

constexpr int kColossi = 16;  // SH_BossStatusDEFAULT rows; timeAttackBestTimes holds as many floats

inline bool enabled() {
    return ::kernel::platform::colossusRecords();
}

// AOM_DIAG_RECORDS=1: the fight clock and every record taken, on stderr.
inline bool diag() {
    static const bool on = [] {
        const char* v = std::getenv("AOM_DIAG_RECORDS");
        return v != nullptr && *v != '\0' && *v != '0';
    }();
    return on;
}

// ---- the records file ----

// The file's layout: 2 since the co-op difficulties. A file without the line (1) kept Co-op runs, played with what
// is now Co-op Hard's rules, as rush_best_coop_ and latest mode 2; they read as Co-op Hard. 3 since the story times per
// difficulty: Hard's are story_best_hard_ and story_latest_hard_, and story_best_ and story_latest_ are Normal's, so
// an older file's story times, which carry no difficulty, read as Normal's.
constexpr int kFileVersion = 3;
// The modes, numbered as bossRush::Mode.
constexpr int kNormal = 0, kHard = 1, kCoop = 2, kCoopHard = 3, kModes = 4;

struct Store {
    // Per mode; 0 none.
    float ta[kModes][kColossi] = {};      // Time Attack best
    float best[kModes][kColossi] = {};    // story fight, the best of every run
    float latest[kModes][kColossi] = {};  // story fight, the latest playthrough's
    // Boss Rush (ui/boss_rush_backend.h): the best complete run's fight times per mode, and the latest run's, with its
    // mode and how far it went (colossi defeated, 16 a complete run).
    float rushBest[kModes][kColossi] = {};
    float rushLatest[kColossi] = {};
    int rushLatestMode = -1;  // -1 no run yet
    int rushLatestDefeated = 0;
    bool loaded = false;
    bool modded = false;  // read from (and written to) the modded runs' file
    std::string path;
};
inline Store& store() {
    static Store s;
    return s;
}

// Records made with a mod on are kept apart.
inline bool moddedRuns() {
    return ::kernel::platform::modsInForce();
}

// AOM_RECORDS_FILE, else aom_records.ini beside the settings file; none when the run uses no settings file. With a mod
// on: AOM_RECORDS_FILE with ".modded" added, or aom_records_modded.ini.
inline std::string filePath(bool modded) {
    if (const char* f = std::getenv("AOM_RECORDS_FILE"); f && *f)
        return ::kernel::platform::dataPathToUtf8(std::filesystem::path(f)) + (modded ? ".modded" : "");
    const std::string& settings = ::kernel::platform::SettingsBackend::get().path;
    if (settings.empty())
        return {};
    return ::kernel::platform::dataPathToUtf8(::kernel::platform::dataPathFromUtf8(settings.c_str()).parent_path() /
                                              (modded ? "aom_records_modded.ini" : "aom_records.ini"));
}

// Reads the file once, and again from the other file when a mod is turned on or the last one off.
inline void load() {
    Store& s = store();
    const bool modded = moddedRuns();
    if (s.loaded && s.modded == modded)
        return;
    if (s.loaded) {
        s = Store{};
        if (diag())
            std::fprintf(stderr, "[records] %s runs' records now\n", modded ? "modded" : "unmodded");
    }
    s.loaded = true;
    s.modded = modded;
    s.path = filePath(modded);
    if (diag())
        std::fprintf(stderr, "[records] records file %s%s\n", s.path.empty() ? "(none)" : s.path.c_str(),
                     modded ? " (modded runs)" : "");
    if (s.path.empty())
        return;
    std::ifstream in(::kernel::platform::dataPathFromUtf8(s.path.c_str()));
    std::string line;
    int version = 1;
    while (std::getline(in, line)) {
        char key[32] = {};
        int n = 0;
        float v = 0.0f;
        if (std::sscanf(line.c_str(), " %31[a-z_] = %f", key, &v) == 2) {
            const std::string k = key;
            if (k == "records_version")
                version = static_cast<int>(v);
            else if (k == "rush_latest_mode")
                s.rushLatestMode = std::clamp(static_cast<int>(v), -1, kModes - 1);
            else if (k == "rush_latest_defeated")
                s.rushLatestDefeated = std::clamp(static_cast<int>(v), 0, kColossi);
            continue;
        }
        if (std::sscanf(line.c_str(), " %31[a-z_] %d = %f", key, &n, &v) != 3 || n < 1 || n > kColossi || !(v > 0.0f))
            continue;
        const std::string k = key;
        float* const at = k == "ta_normal_"                  ? &s.ta[0][n - 1]
                          : k == "ta_hard_"                  ? &s.ta[1][n - 1]
                          : k == "ta_coop_normal_"           ? &s.ta[2][n - 1]
                          : k == "ta_coop_hard_"             ? &s.ta[3][n - 1]
                          : k == "story_best_"               ? &s.best[0][n - 1]
                          : k == "story_latest_"             ? &s.latest[0][n - 1]
                          : k == "story_best_hard_"          ? &s.best[1][n - 1]
                          : k == "story_latest_hard_"        ? &s.latest[1][n - 1]
                          : k == "story_best_coop_normal_"   ? &s.best[2][n - 1]
                          : k == "story_best_coop_hard_"     ? &s.best[3][n - 1]
                          : k == "story_latest_coop_normal_" ? &s.latest[2][n - 1]
                          : k == "story_latest_coop_hard_"   ? &s.latest[3][n - 1]
                          : k == "rush_best_normal_"         ? &s.rushBest[0][n - 1]
                          : k == "rush_best_hard_"           ? &s.rushBest[1][n - 1]
                          : k == "rush_best_coop_normal_"    ? &s.rushBest[2][n - 1]
                          : k == "rush_best_coop_hard_"      ? &s.rushBest[3][n - 1]
                          : k == "rush_best_coop_"           ? &s.rushBest[3][n - 1]
                          : k == "rush_latest_"              ? &s.rushLatest[n - 1]
                                                             : nullptr;
        if (at != nullptr)
            *at = v;
    }
    if (version < 2 && s.rushLatestMode == 2)
        s.rushLatestMode = 3;
}

inline void save() {
    const Store& s = store();
    if (s.path.empty())
        return;
    const std::string tmp = s.path + ".tmp";
    {
        std::ofstream out(::kernel::platform::dataPathFromUtf8(tmp.c_str()), std::ios::trunc);
        if (!out)
            return;
        out << "# Colossus records (Records page). Seconds; a missing line is no time.\n";
        out << "records_version = " << kFileVersion << '\n';
        auto put = [&](const char* key, const float* v) {
            for (int i = 0; i < kColossi; ++i)
                if (v[i] > 0.0f) {
                    char b[64];
                    std::snprintf(b, sizeof b, "%s%d = %.2f\n", key, i + 1, v[i]);
                    out << b;
                }
        };
        put("ta_normal_", s.ta[0]);
        put("ta_hard_", s.ta[1]);
        put("ta_coop_normal_", s.ta[2]);
        put("ta_coop_hard_", s.ta[3]);
        put("story_best_", s.best[0]);
        put("story_latest_", s.latest[0]);
        put("story_best_hard_", s.best[1]);
        put("story_latest_hard_", s.latest[1]);
        put("story_best_coop_normal_", s.best[2]);
        put("story_latest_coop_normal_", s.latest[2]);
        put("story_best_coop_hard_", s.best[3]);
        put("story_latest_coop_hard_", s.latest[3]);
        put("rush_best_normal_", s.rushBest[0]);
        put("rush_best_hard_", s.rushBest[1]);
        put("rush_best_coop_normal_", s.rushBest[2]);
        put("rush_best_coop_hard_", s.rushBest[3]);
        if (s.rushLatestMode >= 0) {
            put("rush_latest_", s.rushLatest);
            out << "rush_latest_mode = " << s.rushLatestMode << '\n';
            out << "rush_latest_defeated = " << s.rushLatestDefeated << '\n';
        }
    }
    std::error_code ec;
    std::filesystem::rename(::kernel::platform::dataPathFromUtf8(tmp.c_str()),
                            ::kernel::platform::dataPathFromUtf8(s.path.c_str()), ec);
}

// ---- the game's data ----

// SH_BossStatusDEFAULT's rows (0xEC each) and their count; 0 while the import is unresolved.
inline std::uint32_t bossRows(int& count) {
    const std::uint32_t importBase = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));
    count = 0;
    if (importBase == 0 || importBase == static_cast<std::uint32_t>(DldSysUndefSymbol))
        return 0;
    count = std::min(*ps2ptr<std::int32_t>(importBase + 0x0Cu), kColossi);
    return count > 0 ? W(importBase + 0x10u) : 0u;
}

// A row's time limit in the mode (timeAttackInScript: +196 Normal, +200 Hard); 0 when unknown.
inline float limitOf(int i, int hard) {
    int n = 0;
    const std::uint32_t rows = bossRows(n);
    ::gamecore::BossStatus* const rowsObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(rows);
    return rows != 0 && i < n ? rowsObj[i].timeAttackLimit[hard != 0 ? 1 : 0] : 0.0f;
}
// A row's icon in boss_icon_set (timeAttackInScript and drawLoadMapIcons: +0x14 - 1); -1 when unknown.
inline int iconOf(int i) {
    int n = 0;
    const std::uint32_t rows = bossRows(n);
    ::gamecore::BossStatus* const rowsObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(rows);
    return rows != 0 && i < n ? rowsObj[i].iconSetNumber - 1 : -1;
}

// The pause word or a demo's hold (coop_second_pair.h held()).
inline bool playHeld() {
    return gcGlobal()->pauseGame != 0 || (::__gameMode() & 1) != 0;
}

inline std::int32_t playTime() {
    return vschedGameTime();
}
// VBlanks per second of the play-time count.
inline float playTimeRate() {
    return ::kernel::platform::displaymode() == 1 ? 50.0f : 60.0f;
}

// HOST CHOICE: a boot that holds no play within this many frames had no intro; the clock then starts.
constexpr int kIntroWaitFrames = 300;

struct Fight {
    int row = -1;  // the colossus being fought; -1 none
    bool held = false, running = false;
    int frames = 0;
    std::int32_t start = 0;
};
inline Fight& fight() {
    static Fight f;
    return f;
}
inline std::int32_t& alertWas() {
    static std::int32_t a = 0;
    return a;
}
inline std::int32_t& playTimeWas() {
    static std::int32_t t = 0;
    return t;
}

inline const char* modeName(int mode) {
    return mode == kCoopHard ? "co-op hard" : mode == kCoop ? "co-op" : mode == kHard ? "hard" : "normal";
}
// Both co-op difficulties play on the game's Hard Mode.
inline int coopMode() {
    return ::kernel::platform::coopHardDifficulty() ? kCoopHard : kCoop;
}
inline int playMode() {
    return ::kernel::platform::coopOn() ? coopMode() : gameHardMode() != 0 ? kHard : kNormal;
}

// Colossus i's Time Attack time in the mode, kept if it is the lower.
inline bool takeTimeAttack(int mode, int i, float t) {
    float& best = store().ta[mode][i];
    if (!(t > 0.0f) || !(t < 6000.0f) || (best > 0.0f && best <= t))
        return false;
    best = t;
    if (diag())
        std::fprintf(stderr, "[records] time attack %s %d: %.2f\n", modeName(mode), i + 1, t);
    return true;
}

}  // namespace records

// A card load read a save (result 0), after its co-op record: its best times, under its mode.
// Name invented: not in the binary
inline void aom_recordsSaveLoaded() {
    using namespace records;
    if (!enabled())
        return;
    load();
    const OmakeStat& stat = ::checkpointSaveImage()->omakeStat;
    static_assert(offsetof(OmakeStat, pad30) == cell::gamecore::timeAttackBestTimes - cell::gamecore::omakeStat &&
                  sizeof stat.pad30 == kColossi * sizeof(float));
    const int mode = ::kernel::platform::coopSession() ? coopMode() : stat.gameHardMode != 0 ? kHard : kNormal;
    float bests[kColossi];
    std::memcpy(bests, stat.pad30, sizeof bests);
    bool dirty = false;
    for (int i = 0; i < kColossi; ++i)
        dirty = takeTimeAttack(mode, i, bests[i]) || dirty;
    if (dirty)
        save();
}

// st_gameflow has stored a new Time Attack best.
// Name invented: not in the binary
inline void aom_recordsTimeAttackBest(float time) {
    using namespace records;
    if (!enabled() || gTimeAttackBestTimeBossIdx < 0 || gTimeAttackBestTimeBossIdx >= kColossi)
        return;
    load();
    if (takeTimeAttack(playMode(), gTimeAttackBestTimeBossIdx, time))
        save();
}

// bossStatStartDemo, through its host note (aom_coopNoteFightStart): a story fight against the active colossus
// starts once its intro has played.
inline void aom_recordsNoteFightStart() {
    using namespace records;
    if (!enabled() || ::gstatTimeAttackMode() != 0 || aom_bossRushRunning())
        return;
    const std::int32_t idx = _gameWorkChk(8);
    if (idx < 0 || idx >= kColossi)
        return;
    Fight& f = fight();
    f = Fight{};
    f.row = static_cast<int>(idx);
    if (diag())
        std::fprintf(stderr, "[records] fight %d booted at play time %d\n", f.row + 1, playTime());
}

// runtime::frameBegin: the fight clock run, a kill recorded.
inline void aom_recordsTick() {
    using namespace records;
    if (!enabled())
        return;
    load();
    Store& s = store();
    bool dirty = false;
    const std::int32_t now = playTime();
    const int mode = playMode();
    // A New Game sets the play time to 0 (st_opflow): a new playthrough, its mode's latest times cleared.
    if (now < playTimeWas() && now < 5 * 60 && !aom_bossRushRunning()) {
        for (float& t : s.latest[mode]) {
            dirty = dirty || t > 0.0f;
            t = 0.0f;
        }
        fight() = Fight{};
    }
    playTimeWas() = now;
    const std::int32_t alert = gameflowAlertDisable();
    Fight& f = fight();
    if (f.row >= 0 && ::gstatTimeAttackMode() != 0)
        f = Fight{};
    if (f.row >= 0 && !f.running) {
        const bool held = playHeld();
        if (!f.held) {
            f.held = held;
            if (!held && ++f.frames > kIntroWaitFrames)
                f.held = true;
        } else if (!held) {
            f.running = true;
            f.start = now;
            if (diag())
                std::fprintf(stderr, "[records] fight %d clock starts at play time %d\n", f.row + 1, now);
        }
    } else if (f.row >= 0 && now < f.start) {
        f = Fight{};
    } else if (f.row >= 0 && alert != 0 && alertWas() == 0) {
        const float t = static_cast<float>(now - f.start) / playTimeRate();
        if (t > 0.0f) {
            if (!(s.best[mode][f.row] > 0.0f) || t < s.best[mode][f.row])
                s.best[mode][f.row] = t;
            s.latest[mode][f.row] = t;
            dirty = true;
        }
        if (diag())
            std::fprintf(stderr, "[records] fight %d won in %.2f s (%s, play time %d..%d)\n", f.row + 1, t,
                         modeName(mode), f.start, now);
        f = Fight{};
    }
    alertWas() = alert;
    if (dirty)
        save();
}

namespace records {

// The game's time, as the Time Attack prompt shows it: minutes ' seconds " hundredths, at most 99'59"99.
inline std::string timeText(float t) {
    if (!(t > 0.0f))
        return "--'--\"--";
    const int c = std::min(599999, static_cast<int>(t * 100.0f));
    char b[16];
    std::snprintf(b, sizeof b, "%02d'%02d\"%02d", c / 6000, (c / 100) % 60, c % 100);
    return b;
}

// A colossus's icon from boss_icon_set (a 4 x 4 grid), centred at x, y, size high; a grey silhouette when dim.
// lit: the colour when not dim (0x80 the art as it is; more brightens it).
inline void drawBossIcon(int icon, float x, float y, float size, bool dim, float alpha, const mui::DrawCtx& ctx,
                         std::uint8_t lit = 0x80) {
    void* const mop = ::manager::texSearchMopByName(ps2ptr<const char>(cell::gamecore::strBossIconSet));
    if (mop == nullptr || icon < 0 || icon >= 16 || alpha * ctx.alpha <= 0.0f)
        return;
    void* const spr =
        ::manager::spriteCreateObject(reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::rootPtn)), mop);
    ::manager::Sprite* const sprObj =
        ::kernel::ps2mem::ps2ptr<::manager::Sprite>(reinterpret_cast<std::uintptr_t>(spr));
    if (spr == nullptr)
        return;
    const ::manager::Sprite* const s = sprObj;
    const float texW = s->texWidth > 0.0f ? s->texWidth : 256.0f;
    const std::uint8_t c = dim ? 0x18 : lit;
    ::manager::spriteSetColor(spr, c, c, c, dim ? 0x60 : 0x80);
    ::manager::spriteSetScale(spr, size / texW, size / texW);
    ::manager::spriteSetBlendMode(spr, 1, 0, 1);
    ::manager::spriteSetTextureCoordinateST(spr, static_cast<float>(icon % 4) * 0.25f,
                                            static_cast<float>(icon / 4) * 0.25f, 0.25f, 0.25f);
    ::manager::spriteSetPosition(spr, x, y);
    ::manager::spriteSetRotation(spr, 0.0f);
    ++::manager::getSpriteBackend().autofitExempt;
    ::manager::spriteDrawSprite(spr, 0.0f, 0.0f, alpha * ctx.alpha, 0x00ffffffu, 1.0f, 1.0f, 0.0f, ctx.dl, 4);
    --::manager::getSpriteBackend().autofitExempt;
    ::manager::spriteDeleteObject(spr);
}

inline float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float frameStep() {
    const float d = gcGlobal()->systemDelta;
    return d > 0.0f && d < 0.5f ? d : 1.0f / 60.0f;
}

// A window's fade at t seconds since it opened; closeAt: when it began to close, < 0 while open.
struct PopMotion {
    float alpha = 1.0f;
};
inline PopMotion popMotion(float t, float closeAt) {
    PopMotion m;
    const float in = std::clamp(t / kPopIn, 0.0f, 1.0f);
    const float out = closeAt < 0.0f ? 1.0f : 1.0f - std::clamp((t - closeAt) / kPopOut, 0.0f, 1.0f);
    m.alpha = std::min(in, out);
    return m;
}

// The tabs: the modes, then Boss Rush's once it is unlocked.
constexpr int kTabRush = kModes, kTabs = kModes + 1;
constexpr const char* kTabKeys[kTabs] = {"records_mode_normal", "records_mode_hard", "records_mode_coop",
                                         "records_mode_coop_hard", "records_boss_rush"};

constexpr int kPerPage = 8, kPages = kColossi / kPerPage;

// The Records page's state, and the Stats window's (ui/stats_ui_backend.h).
struct Page {
    const char* tag = "records";  // in the diagnostics
    bool open = false;
    int category = kNormal;
    int pageNo = 0;
    mui::MenuInputReader reader;
    void (*closed)() = nullptr;
    // The fade: seconds since it opened, when it began to close (< 0 while open), and whether the opening has
    // ended (input taken).
    float t = 0.0f, closeAt = -1.0f;
    bool ready = false;
    int hoverArrow = 0;  // -1 / 1: the mouse is over that page arrow
    std::vector<mui::LegendHit> legend;
    float tabX0[kTabs] = {}, tabX1[kTabs] = {};  // the tabs as drawn, for a click
};

// With boss_rush, once a clear unlocks it, as Extras' Boss Rush row (ui/title_records_backend.h).
inline bool rushShown() {
    return ::kernel::platform::bossRush() && ::manager::mcGetGameClearFlag() != 0;
}
inline int tabCount() {
    return rushShown() ? kTabs : kTabs - 1;
}
inline Page& page() {
    static Page p;
    return p;
}

inline std::string text(const char* key) {
    return pauseSaveText::text(key);
}

// The mark beside a time within its limit: a star where the menu font has one, else none.
inline std::string beatenMark(float lineH) {
    static const std::string kStar = "\xE2\x98\x85";
    return ::manager::textStringWidth(kStar, mui::menuTextLanguage(), lineH, true) > 0.0f ? kStar : std::string();
}

// Layout, in sprite coordinates (the display's centre the origin, as the Options page). The window, the title row and
// the small line are every Records-sized page's; the rows' pitch, icons and columns here are Boss Rush's result
// table's (ui/title_records_backend.h), sixteen rows in the same window.
constexpr float kX0 = -250.0f, kX1 = 250.0f, kY0 = -200.0f, kY1 = 150.0f;
constexpr float kTitleY = -182.0f, kPitch = 17.0f;
constexpr float kLine = ::manager::textRoleLine(::manager::TextRole::Table);
inline float headLine() {
    return ::manager::textRoleLine(::manager::TextRole::Table);
}
inline float titleLine() {
    return ::manager::textRoleLine(::manager::TextRole::Title);
}
constexpr float kIconX = -230.0f, kIcon = 15.0f;
constexpr float kGroupL = -212.0f, kGroupR = kX1 - 8.0f;
constexpr float kTitleX = kX0 + 16.0f;                                         // the title, left-aligned
constexpr float kTabsRight = kX1 - 16.0f, kTabGap = 18.0f, kTabGapMin = 6.0f;  // from the right

// The Records page's own rows. The icons take the left column; the two groups, Time Attack and Story, share the rest
// up to the right arrow evenly, each with its two columns either side of its centre.
constexpr float kRowLine = ::manager::textRoleLine(::manager::TextRole::Row);
constexpr float kGroupLine = ::manager::textRoleLine(::manager::TextRole::Option);  // and the tabs
constexpr float kColLine = ::manager::textRoleLine(::manager::TextRole::Heading);
constexpr float kGroupY = -157.0f, kColHeadY = -137.0f, kRow0 = -110.0f, kRowPitch = 33.6f;
constexpr float kRowIconX = -204.0f, kRowIcon = 24.0f;
constexpr float kRowsR = 232.0f, kGroupsL = -176.0f, kGroupW = (kRowsR - kGroupsL) / 2.0f;
constexpr float kColOff = 44.0f;  // a group's two columns, either side of its centre
constexpr float kMarkGap = 4.0f;  // a time to its beaten mark
constexpr float kPageArrowY = kRow0 + kRowPitch * static_cast<float>(kPerPage - 1) * 0.5f;
constexpr float rowY(int k) {
    return kRow0 + kRowPitch * static_cast<float>(k);
}
constexpr float groupX(int g) {
    return kGroupsL + kGroupW * (static_cast<float>(g) + 0.5f);
}
constexpr float colX(int g, int c) {
    return groupX(g) + (c == 0 ? -kColOff : kColOff);
}

// "Modded" after a title at kTitleX, while what is shown is the modded runs'. Where the title's row ends.
inline float drawModdedMark(const std::string& title, std::uint32_t ink, const mui::DrawCtx& ctx,
                            bool modded = store().modded) {
    const float end = kTitleX + std::max(0.0f, mui::textWidth(title, titleLine()));
    if (!modded)
        return end;
    const std::string mark = text("records_modded");
    mui::drawText(mark, end + 10.0f, kTitleY + 1.0f, headLine(), ink, mui::Align::Left, 0.75f, ctx);
    return end + 10.0f + std::max(0.0f, mui::textWidth(mark, headLine()));
}

inline mui::LegendItem tabsItem() {
    return {mui::LegendAction::Tabs, text("records_categories"), {}};
}

inline std::string fillCount(const char* key, int n) {
    std::string s = text(key);
    const std::size_t at = s.find("{n}");
    if (at != std::string::npos)
        s.replace(at, 3, std::to_string(n));
    return s;
}

// The tabs in a row ending at the page's right edge, in order, the shown one lit and the others dimmed, as the Options
// page's tabs; where they are goes into p for a click. Where they would reach the title, which ends at titleEnd, they
// stand closer, then shrink.
inline void drawTabRow(const std::vector<std::string>& names, const mui::DrawCtx& ctx, std::uint32_t ink, int cat,
                       float titleEnd, Page& p) {
    const int n = static_cast<int>(names.size());
    const float gaps = static_cast<float>(n - 1);
    float words = 0.0f;
    for (const std::string& t : names)
        words += std::max(0.0f, mui::textWidth(t, kGroupLine));
    const float room = kTabsRight - kTabGap - titleEnd;
    const float step = std::clamp((room - words) / gaps, kTabGapMin, kTabGap);
    const float line = kGroupLine * std::min(1.0f, (room - step * gaps) / std::max(1.0f, words));
    float x = kTabsRight;
    for (int k = n - 1; k >= 0; --k) {
        const std::string& t = names[static_cast<std::size_t>(k)];
        p.tabX1[k] = x;
        x -= std::max(0.0f, mui::textWidth(t, line));
        p.tabX0[k] = x;
        mui::drawText(t, x, kTitleY, line, ink, mui::Align::Left, k == cat ? 1.0f : 0.45f, ctx);
        x -= step;
    }
}

inline void drawTabs(const mui::DrawCtx& ctx, std::uint32_t ink, int cat, float titleEnd, Page& p) {
    std::vector<std::string> names;
    for (int k = 0; k < tabCount(); ++k)
        names.push_back(text(kTabKeys[k]));
    drawTabRow(names, ctx, ink, cat, titleEnd, p);
}

// ---- the page arrows ----

// Records' and Achievements' arrows to the page before and after, just inside the window's sides, centred on cy.
constexpr float kArrowX = 242.0f, kArrowH = 20.0f;
constexpr int kArrowShapeW = 28, kArrowShapeH = 96, kArrowPad = 12;  // the Options page arrow's shape
constexpr int kArrowTexW = kArrowShapeW + 2 * kArrowPad, kArrowTexH = kArrowShapeH + 2 * kArrowPad;
constexpr float kArrowScale = kArrowH / static_cast<float>(kArrowShapeH);

// -1 / 1: the arrow on that side is under x, y; 0: neither.
inline int pageArrowAt(float x, float y, float cy) {
    const float half = kArrowShapeW * 0.5f * kArrowScale + 8.0f, halfH = kArrowShapeH * 0.5f * kArrowScale + 8.0f;
    for (float at : {-kArrowX, kArrowX})
        ::kernel::touchpad::menuItem(at - half, cy - halfH, at + half, cy + halfH);
    if (std::abs(y - cy) > halfH)
        return 0;
    return std::abs(x + kArrowX) < half ? -1 : std::abs(x - kArrowX) < half ? 1 : 0;
}

// The Options page arrow's triangle and light without its shadow, which reads as a smudge over this page's window.
inline bgfx::TextureHandle plainArrowTexture() {
    static bgfx::TextureHandle s_tex = BGFX_INVALID_HANDLE;
    if (bgfx::isValid(s_tex))
        return s_tex;
    constexpr int kSub = 4;
    const float sw = kArrowShapeW, sh = kArrowShapeH, pad = kArrowPad;
    auto inside = [&](float x, float y) {
        x -= pad;
        y -= pad;
        return x >= 0.0f && y >= 0.0f && y <= sh && x <= sw * (1.0f - std::abs(y - sh * 0.5f) / (sh * 0.5f));
    };
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(kArrowTexW) * kArrowTexH * 4);
    for (int y = 0; y < kArrowTexH; ++y)
        for (int x = 0; x < kArrowTexW; ++x) {
            int n = 0;
            for (int j = 0; j < kSub; ++j)
                for (int i = 0; i < kSub; ++i)
                    n += inside(x + (i + 0.5f) / kSub, y + (j + 0.5f) / kSub) ? 1 : 0;
            const float lit = 1.0f - 0.2f * std::clamp((y - pad) / sh, 0.0f, 1.0f);
            std::uint8_t* const o = &rgba[(static_cast<std::size_t>(y) * kArrowTexW + x) * 4];
            o[0] = o[1] = o[2] = static_cast<std::uint8_t>(std::lround(255.0f * lit));
            o[3] = static_cast<std::uint8_t>(n * 255 / (kSub * kSub));
        }
    s_tex = bgfx::createTexture2D(kArrowTexW, kArrowTexH, false, 1, bgfx::TextureFormat::RGBA8,
                                  BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                  bgfx::copy(rgba.data(), static_cast<std::uint32_t>(rgba.size())));
    return s_tex;
}

inline void drawPageArrow(int d, float cy, float alpha, const mui::DrawCtx& ctx, bool hot) {
    const bgfx::TextureHandle tex = plainArrowTexture();
    if (!bgfx::isValid(tex))
        return;
    const float phase = static_cast<float>(SDL_GetTicks() % 1400u) / 1400.0f * 6.2831853f;
    const float a = hot ? 1.0f : 0.7f + 0.3f * (0.5f + 0.5f * std::cos(phase));
    const float u = kArrowScale * (hot ? 1.1f : 1.0f);
    const float cx = static_cast<float>(d) * kArrowX;
    const float hw = kArrowTexW * 0.5f * u, hh = kArrowTexH * 0.5f * u;
    mui::drawTexture(tex, cx - hw, cy - hh, cx + hw, cy + hh, alpha * a, ctx, d < 0);
}

inline void drawPageArrows(const Page& p, const mui::DrawCtx& ctx) {
    if (p.pageNo > 0)
        drawPageArrow(-1, kPageArrowY, 1.0f, ctx, p.hoverArrow < 0);
    if (p.pageNo + 1 < kPages)
        drawPageArrow(1, kPageArrowY, 1.0f, ctx, p.hoverArrow > 0);
}

// The Boss Rush category: each colossus's fight time in the best complete run of each mode (Normal, Hard, Co-op,
// Co-op Hard) and in the latest run, one column each; the latest run's head says its mode and how far it went. Its
// five heads keep the small line.
constexpr int kRushCols = kModes + 1;
constexpr float kRushL = -186.0f, kRushColW = (kRowsR - kRushL) / static_cast<float>(kRushCols);
constexpr float rushX(int c) {
    return kRushL + kRushColW * (static_cast<float>(c) + 0.5f);
}
inline void drawRush(const mui::DrawCtx& ctx, std::uint32_t ink, int pageNo) {
    const Store& s = store();
    const mui::Align C = mui::Align::Centre;
    const int lm = s.rushLatestMode;
    const float room = kRushColW - 6.0f;
    auto head = [&](const std::string& t, int c, float y) {
        const float w = mui::textWidth(t, headLine());
        mui::drawText(t, rushX(c), y, w > room ? headLine() * room / w : headLine(), ink, C, 1.0f, ctx);
    };
    for (int g = 0; g < kModes; ++g)
        head(text(kTabKeys[g]), g, kGroupY);
    // The latest run's head takes two lines where its mode does not fit beside it.
    const std::string latest = text("records_rush_latest");
    const std::string mode = lm < 0 ? std::string() : "(" + text(kTabKeys[std::min(lm, kModes - 1)]) + ")";
    const std::string oneLine = mode.empty() ? latest : latest + " " + mode;
    if (mode.empty() || mui::textWidth(oneLine, headLine()) <= room) {
        head(oneLine, kModes, kGroupY);
    } else {
        head(latest, kModes, kGroupY - headLine() * 0.5f);
        head(mode, kModes, kGroupY + headLine() * 0.5f);
    }
    for (int g = 0; g < kRushCols; ++g) {
        const std::string sub = g < kRushCols - 1 ? text("records_rush_best")
                                : lm >= 0         ? fillCount("records_rush_defeated", s.rushLatestDefeated)
                                                  : std::string();
        mui::drawText(sub, rushX(g), kColHeadY, headLine(), ink, C, 0.75f, ctx);
    }
    for (int k = 0; k < kPerPage; ++k) {
        const int i = pageNo * kPerPage + k;
        const float y = rowY(k);
        float t[kRushCols];
        for (int c = 0; c < kModes; ++c)
            t[c] = s.rushBest[c][i];
        t[kModes] = lm < 0 ? 0.0f : s.rushLatest[i];
        bool any = false;
        for (int c = 0; c < kRushCols; ++c)
            any = any || t[c] > 0.0f;
        drawBossIcon(iconOf(i), kRowIconX, y, kRowIcon, !any, 1.0f, ctx);
        for (int c = 0; c < kRushCols; ++c)
            mui::drawText(timeText(t[c]), rushX(c), y, kRowLine, ink, C, t[c] > 0.0f ? 1.0f : 0.45f, ctx);
    }
}

inline void showTab(Page& p, int tab) {
    if (tab == p.category)
        return;
    p.category = tab;
    mui::playSound("SeList_cursor");
    if (diag())
        std::fprintf(stderr, "[records] tab %s, page %d\n", tab == kTabRush ? "boss rush" : modeName(tab),
                     p.pageNo + 1);
}

inline void turnPage(Page& p, int dir) {
    const int to = p.pageNo + dir;
    if (to < 0 || to >= kPages) {
        if (diag())
            std::fprintf(stderr, "[%s] page %d is the %s\n", p.tag, p.pageNo + 1, dir < 0 ? "first" : "last");
        return;
    }
    p.pageNo = to;
    mui::playSound("SeList_cursor");
    if (diag())
        std::fprintf(stderr, "[%s] page %d\n", p.tag, p.pageNo + 1);
}

inline void beginClose(Page& p) {
    if (p.closeAt >= 0.0f)
        return;
    mui::playSound("SeList_cancel");
    p.closeAt = p.t;
    if (diag())
        std::fprintf(stderr, "[%s] page closing at %.2f s\n", p.tag, p.t);
}

// The mouse: a page arrow, a tab or a legend item clicked, and the wheel. show changes the tab; paged: the shown tab
// has pages.
inline void mouseInput(Page& p, const mui::MenuInput& in, int tabs, bool paged, void (*show)(Page&, int)) {
    for (int k = 0; k < tabs; ++k)
        ::kernel::touchpad::menuItem(p.tabX0[k] - 4.0f, kTitleY - kGroupLine * 0.5f - 2.0f, p.tabX1[k] + 4.0f,
                                     kTitleY + kGroupLine * 0.5f + 2.0f);
    if (in.mouseValid && paged) {
        const int edge = pageArrowAt(in.mouseX, in.mouseY, kPageArrowY);
        p.hoverArrow = (edge < 0 && p.pageNo > 0) || (edge > 0 && p.pageNo + 1 < kPages) ? edge : 0;
    }
    if (in.mousePressed) {
        if (p.hoverArrow != 0)
            turnPage(p, p.hoverArrow);
        for (int k = 0; k < tabs; ++k)
            if (in.mouseX >= p.tabX0[k] - 4.0f && in.mouseX <= p.tabX1[k] + 4.0f &&
                std::abs(in.mouseY - kTitleY) <= kGroupLine * 0.5f + 2.0f)
                show(p, k);
        for (const mui::LegendHit& h : p.legend)
            if (in.mouseX >= h.x0 && in.mouseX <= h.x1 && in.mouseY >= h.y0 && in.mouseY <= h.y1) {
                if (h.action == mui::LegendAction::Back)
                    beginClose(p);
                else if (h.action == mui::LegendAction::Tabs)
                    show(p, (p.category + 1) % tabs);
                else
                    turnPage(p, 1);
            }
    }
    auto& m = ::kernel::platform::hostMenuMouse();
    if (m.wheel != 0) {
        if (paged)
            turnPage(p, m.wheel > 0 ? -1 : 1);
        m.wheel = 0;
    }
}

inline void openPage(Page& p, void (*closed)()) {
    p.open = true;
    p.closed = closed;
    p.t = 0.0f;
    p.closeAt = -1.0f;
    p.ready = false;
    p.hoverArrow = 0;
    p.reader.poll(true);
    mui::playSound("SeList_decide");
    if (diag())
        std::fprintf(stderr, "[%s] page opened\n", p.tag);
}

// One frame of the open page's motion, and its end when the close has played; whether the page takes this frame's
// input. A press while it opens lands it at once.
inline bool stepPage(Page& p, const mui::MenuInput& in) {
    p.t += frameStep();
    if (p.closeAt >= 0.0f) {
        if (p.t - p.closeAt < kPopOut)
            return false;
        if (diag())
            std::fprintf(stderr, "[%s] page closed at %.2f s\n", p.tag, p.t);
        p.open = false;
        if (p.closed != nullptr)
            p.closed();
        return false;
    }
    if (p.ready)
        return true;
    if (in.back || in.confirm || in.left || in.right || in.tabPrev || in.tabNext) {
        p.t = std::max(p.t, kPopIn);
        p.ready = true;
        if (diag())
            std::fprintf(stderr, "[%s] page opening skipped\n", p.tag);
    } else if (p.t >= kPopIn) {
        p.ready = true;
        if (diag())
            std::fprintf(stderr, "[%s] page open at %.2f s (frame step %.4f)\n", p.tag, p.t, frameStep());
    }
    return false;
}

}  // namespace records

// Opens the page; `closed` runs when it is left.
// Name invented: not in the binary
inline void recordsOpen(void (*closed)()) {
    using namespace records;
    load();
    openPage(page(), closed);
}

// Name invented: not in the binary
inline bool recordsIsOpen() {
    return records::page().open;
}

// The page has opened and takes input (the AOM_BR_UI probe waits for it).
// Name invented: not in the binary
inline bool recordsReady() {
    const records::Page& p = records::page();
    return p.open && p.ready && p.closeAt < 0.0f;
}

// One frame of the open page: its motion; once it has opened, the tab buttons change the tab, Left / Right turn the
// page and Back (or decide) closes it.
// Name invented: not in the binary
inline void recordsInput() {
    using namespace records;
    Page& p = page();
    if (!p.open)
        return;
    const mui::MenuInput in = p.reader.poll(false);
    if (!stepPage(p, in))
        return;
    const int tabs = tabCount();
    p.category = std::clamp(p.category, 0, tabs - 1);
    if (in.tabPrev || in.tabNext)
        showTab(p, (p.category + (in.tabPrev ? tabs - 1 : 1)) % tabs);
    else if (in.left || in.right)
        turnPage(p, in.left ? -1 : 1);
    mouseInput(p, in, tabs, true, &showTab);
    if (in.back || in.confirm)
        beginClose(p);
}

// The page in the game's window and letters: ink the menu's letter colour, win its window parts.
// Name invented: not in the binary
inline void recordsDraw(const ::manager::menuui::DrawCtx& base, const ::manager::menuui::WindowParts& win,
                        std::uint32_t ink) {
    using namespace records;
    Page& p = page();
    if (!p.open)
        return;
    const PopMotion m = popMotion(p.t, p.closeAt);
    if (m.alpha <= 0.0f)
        return;
    mui::DrawCtx ctx = base;
    ctx.alpha *= m.alpha;
    const Store& s = store();
    const mui::Align C = mui::Align::Centre;
    mui::drawWindow(kX0, kY0, kX1, kY1, win, ink, ctx);
    mui::drawText(text("records_title"), kTitleX, kTitleY, titleLine(), ink, mui::Align::Left, 1.0f, ctx);
    const float titleEnd = drawModdedMark(text("records_title"), ink, ctx);
    const int cat = std::clamp(p.category, 0, tabCount() - 1);
    drawTabs(ctx, ink, cat, titleEnd, p);
    drawPageArrows(p, ctx);
    p.legend =
        mui::drawLegend({tabsItem(), ngPopup::directionItem(text("ach_page"), false, false), pauseSaveUi::backItem()},
                        pauseSaveUi::kLegendY, ink, ctx);
    if (cat == kTabRush) {
        drawRush(ctx, ink, p.pageNo);
        return;
    }
    const char* const groups[2] = {"records_ta", "records_story"};
    const char* const heads[2][2] = {{"records_best", "records_limit"}, {"records_best", "records_latest"}};
    for (int g = 0; g < 2; ++g) {
        mui::drawText(text(groups[g]), groupX(g), kGroupY, kGroupLine, ink, C, 1.0f, ctx);
        for (int c = 0; c < 2; ++c)
            mui::drawText(text(heads[g][c]), colX(g, c), kColHeadY, kColLine, ink, C, 0.75f, ctx);
    }
    const std::string mark = beatenMark(kRowLine);
    const float markX = colX(0, 0) + mui::textWidth("00'00\"00", kRowLine) * 0.5f + kMarkGap;
    for (int k = 0; k < kPerPage; ++k) {
        const int i = p.pageNo * kPerPage + k;
        const float y = rowY(k);
        const float t = s.ta[cat][i], lim = limitOf(i, cat != kNormal ? 1 : 0);
        const bool have = t > 0.0f;
        drawBossIcon(iconOf(i), kRowIconX, y, kRowIcon, !(have || s.best[cat][i] > 0.0f), 1.0f, ctx);
        mui::drawText(timeText(t), colX(0, 0), y, kRowLine, ink, C, have ? 1.0f : 0.45f, ctx);
        mui::drawText(timeText(lim), colX(0, 1), y, kRowLine, ink, C, 0.6f, ctx);
        if (have && lim > 0.0f && t <= lim)
            mui::drawText(mark, markX, y, kRowLine, ink, mui::Align::Left, 1.0f, ctx);
        const float story[2] = {s.best[cat][i], s.latest[cat][i]};
        for (int c = 0; c < 2; ++c)
            mui::drawText(timeText(story[c]), colX(1, c), y, kRowLine, ink, C, story[c] > 0.0f ? 1.0f : 0.45f, ctx);
    }
}

namespace records {
// The pause menu the page was opened from, and its work word the page's end sets (as the Options screen's).
struct PauseHost {
    std::uint32_t obj = 0, cls = 0;
    std::uintptr_t done = 0;
};
inline PauseHost& pauseHost() {
    static PauseHost h;
    return h;
}
inline void pauseClosed() {
    PauseHost& h = pauseHost();
    if (h.done != 0)
        *reinterpret_cast<std::uint32_t*>(h.done) = 1;
    h = PauseHost{};
}
}  // namespace records

// Decide on the pause list's Photos: the photo album on My Photos over the pause map; its close sets the pause's done
// word. With no album page to open, the word is set at once and the list comes back.
// Name invented: not in the binary
inline void photosOpenPause(std::uintptr_t done) {
    namespace pa = ::kernel::platform::photoAlbumEntry;
    auto closed = [done] {
        if (done != 0)
            *reinterpret_cast<std::uint32_t*>(done) = 1;
    };
    if (!pa::openAlbum(pa::AlbumTab::MyPhotos, pa::AlbumReturn::PauseMenu, closed))
        closed();
}

// Once per pause-script frame (pauseListDraw): the album's input and draw while the pause has it open.
// Name invented: not in the binary
inline void photoAlbumPauseFrame() {
    ::kernel::platform::photoAlbumEntry::albumFrame(::kernel::platform::photoAlbumEntry::AlbumReturn::PauseMenu);
}

// Decide on the pause list's Records (pauseMenuMainSelect): the page over the pause map.
// Name invented: not in the binary
inline void recordsOpenPause(std::uint32_t obj, std::uint32_t cls, std::uintptr_t done) {
    if (pauseListPhotosSelected()) {
        photosOpenPause(done);
        return;
    }
    if (pauseListStatsSelected()) {
        statsOpenPause(obj, cls, done);
        return;
    }
    if (pauseListAchievementsSelected()) {
        achievementsOpenPause(obj, cls, done);
        return;
    }
    if (pauseListSkinsSelected()) {
        skinsWindowOpenPause(obj, cls, done);
        return;
    }
    records::pauseHost() = {obj, cls, done};
    recordsOpen(&records::pauseClosed);
}

// Once per pause-script frame (pauseListDraw): the page's input and draw while the pause has it open.
// Name invented: not in the binary
inline void recordsPauseFrame() {
    using namespace records;
    const PauseHost h = pauseHost();
    if (h.obj == 0 || !page().open)
        return;
    recordsInput();
    if (!page().open)
        return;
    const std::uint32_t layer = pauseSaveUi::pauseListLayer(h.obj, h.cls);
    const pauseSaveUi::PauseItems it = pauseSaveUi::pauseItems(layer, false);
    recordsDraw(pauseSaveUi::ctxFor(layer, 1.0f, pauseSaveUi::cursorEntry(layer)), mui::windowParts(h.cls),
                mui::partInk(it.n > 0 ? it.entry[0] : 0u, 0xFFFFFFu));
}

// Records or the photo album is open over the pause list.
// Name invented: not in the binary
inline bool recordsPauseOpen() {
    namespace pa = ::kernel::platform::photoAlbumEntry;
    return (records::pauseHost().obj != 0 && records::page().open) || pa::albumOpenFrom(pa::AlbumReturn::PauseMenu);
}

}  // namespace gamecore

#include "boss_rush_backend.h"

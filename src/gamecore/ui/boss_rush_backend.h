#pragma once
// Boss Rush (PC extra, setting boss_rush): the sixteen
// colossi's Time Attacks back to back, in Normal, Hard, Co-op or Co-op Hard, from a row under Bonus Material once the
// game has been cleared.
//
// The run drives the game's own machinery: the title's New Game in the chosen mode (title_newfile /
// title_newfile_hard; both co-op modes are Hard in the title's co-op session, link/bridges/coop_session.h, Co-op Hard
// with the co-op difficulty's tougher colossi and extra sigils) with no opening
// loaded (aom_bossRushSkipOpening), then, the screen still black, each fight started as the idol's Time Attack starts
// it (time_attack_search's cells for the row, then time_attack_start). st_boss_dead hands its last decision here
// (aom_bossRushAfterKill): after the kill card and a fade to black, the next row's Time Attack instead of
// JUMP_HOKORA, and after the last one the run's table, then GAME_CANCEL (the title). The colossus's game-over image
// shows at the end of the arena load (aom_bossRushArenaLoaded). Past the limit the fight goes on, as in Time Attack. A
// death ends the attack (in Co-op, co-op's own: every player down or a bleed-out run out, link/bridges/coop_down.h)
// so the story's game-over menu comes up, the run's results over it: its Retry starts the run again from the
// shrine's checkpoint it returns to, its Quit leads to the title. Back from a run the title's opening skips as its
// Start skips it. Fight times are the Time Attack timer's, kept in aom_records.ini.
#include "time_attack_struct.h"
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/pad/pad_backend.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../kernel/platform/mod_lua_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/sprite/alert_redraw_backend.h"
#include "../omake/restored_items_backend.h"
#include "../player/coop_player_backend.h"
#include "achievements_backend.h"
#include "colossus_records_backend.h"
#include "controller_alert_backend.h"
#include "../boss/boss_status_struct.h"

namespace manager {
inline void scriptIntrSignal(std::uint32_t signalRec);
}
inline int32_t compel_end_lws_movie_mode_game_camera(void* cameraman);  // camera/game_camera.h

namespace gamecore {

inline void* get_main_cameraman();  // camera/cameraman_manager.h

inline void time_attack_start();         // ui/time_attack.h
inline void time_attack_end();           // ui/time_attack_end.h
inline float timeAttackTimeScriptEnd();  // ui/time_attack.h
inline float getBossIndexTimeAttackBestTime(int32_t bossIndex);
extern int32_t& gTimeAttackSekibanBossIdx;  // link/link_globals.cpp
extern int32_t& timeAttackKaisouSelect;
extern int32_t& gTimeAttackBestTimeBossIdx;
extern float& timeAttackBestTime;
int bossStatGetActiveBoss();  // boss/boss_state.h
inline std::uint64_t SCRGetFirstObj(std::uint32_t listAddr);
inline float getPlayerHp();  // player/player_hp_grip_power.h
inline void setPlayerHp(float hp);
inline float getPlayerMaxHp();
inline void setPlayerMaxHp(float maxHp);  // boot/set_player_max_hp.h
inline float getPlayerMaxGrip();
inline void setPlayerMaxGrip(float val);  // player/player_vitals.h
inline void setPlayerGrip(float val);
std::int32_t getGameHardMode();                                      // save/save_data.h
inline void scrRun();                                                // script/scr_condition.h
inline void fadeOut(float duration, int wait, int releaseGame);      // fade/fade_in_out.h
inline void title_newfile();                                         // ui/title_menu_items.h
inline void title_newfile_hard();                                    // same
void setNowLoadingMessageDisplayFlag(int flag);                      // effects/now_loading_effect.h
inline void aom_achievementsColossusKilled();                        // ui/achievements_triggers_backend.h
inline void aom_achievementsNewGame();                               // same
inline void aom_skinsColossusKilled();                               // ui/skins_record_backend.h
inline float getFadeValue();                                         // player/set_default_player_control_button.h
inline bool aom_netRush();                                           // link/bridges/net_rush.h
inline bool aom_netRushStarts();                                     // same
inline bool aom_netRushComesBack();                                  // same
inline void aom_bossRushResultDraw(float alpha, bool overGameOver);  // ui/title_records_backend.h

namespace bossRush {

using ::kernel::ps2mem::ps2ptr;
using records::kColossi;

// HOST CHOICE (user decision: a fixed partial heal between fights): a quarter of the max HP is given back on
// arriving at the next colossus, on top of the life the kill left; stamina (grip) is refilled.
constexpr float kHealFraction = 0.25f;
// HOST CHOICE: in Co-op, arriving at a colossus waits this long for player 2's respawn before the carry is applied.
constexpr int kCoopArriveWaitFrames = 300;

namespace coop = ::kernel::platform::coop;

// The records keep a mode's runs by this number (aom_records.ini, records::Store::rushBest).
enum Mode { kNormal = 0, kHard = 1, kCoop = 2, kCoopHard = 3, kModes = 4 };
inline bool isCoop(int mode) {
    return mode == kCoop || mode == kCoopHard;
}
inline const char* modeKey(int mode) {
    return mode == kCoopHard ? "records_mode_coop_hard"
           : mode == kCoop   ? "records_mode_coop"
           : mode == kHard   ? "records_mode_hard"
                             : "records_mode_normal";
}
inline const char* modeName(int mode) {
    return mode == kCoopHard ? "co-op hard" : mode == kCoop ? "co-op" : mode == kHard ? "hard" : "normal";
}

inline bool enabled() {
    return ::kernel::platform::bossRush();
}

// AOM_DIAG_BOSS_RUSH=1: the run's steps on stderr.
inline bool diag() {
    static const bool on = [] {
        const char* v = std::getenv("AOM_DIAG_BOSS_RUSH");
        return v != nullptr && *v != '\0' && *v != '0';
    }();
    return on;
}
#define AOM_BR_LOG(...)                                                                                                \
    do {                                                                                                               \
        if (::gamecore::bossRush::diag())                                                                              \
            std::fprintf(stderr, __VA_ARGS__);                                                                         \
    } while (0)

enum class Phase { Idle, NewGame, Shrine, Jumping, Fight, Killed, Dying, Abandoned, Leaving };

inline const char* phaseName(Phase p) {
    switch (p) {
    case Phase::Idle:
        return "idle";
    case Phase::NewGame:
        return "new game";
    case Phase::Shrine:
        return "shrine";
    case Phase::Jumping:
        return "jumping";
    case Phase::Fight:
        return "fight";
    case Phase::Killed:
        return "killed";
    case Phase::Dying:
        return "dying";
    case Phase::Abandoned:
        return "abandoned";
    case Phase::Leaving:
        return "leaving";
    }
    return "?";
}

struct Result {
    bool pending = false;  // to be shown at the title
    bool complete = false, newBest = false;
    int mode = 0, defeated = 0;
    float total = 0.0f;
    float split[kColossi] = {};
    // The mode's best complete run as it stood before this run's end, which may have replaced it.
    bool hadBest = false;
    float best[kColossi] = {};
    float bestTotal = 0.0f;
};

struct Run {
    Phase phase = Phase::Idle;
    int mode = 0;    // Mode
    int target = 0;  // the row being fought or jumped to
    int frames = 0;  // frames in the phase
    bool sawLeave = false;
    bool atLoopHead = false;  // st_gameflow's loop head has run (the state cell means something from there on)
    int total = 0;            // frames since the title's choice
    float split[kColossi] = {};
    int defeated = 0;
    int firstRow = 0;  // the first colossus fought (0; the debug probe AOM_BR_FROM starts later)
    // The fight: its colossus booted (bossStatStartDemo), the Time Attack timer counting, past its limit.
    bool booted = false, running = false, overLimit = false;
    bool online = false;  // shared with other players (link/bridges/net_rush.h), now or before: its times are not kept
    float clock = 0.0f, spent = 0.0f;  // online: the fight's clock, and what it showed before each return to the fight
    // Carried to the next arena: the life at the kill (taken before the kill scene, which gives life back to
    // full), per player ([1] in Co-op only).
    float hp[coop::kMaxPlayers] = {};
    bool carry = false;
    Result result;
};
inline Run& run() {
    static Run r;
    return r;
}

inline void setPhase(Phase p) {
    Run& r = run();
    AOM_BR_LOG("[boss-rush] %s -> %s (row %d, play time %d, frame %d of the run)\n", phaseName(r.phase), phaseName(p),
               r.target + 1, records::playTime(), r.total);
    r.phase = p;
    r.frames = 0;
}

inline std::int32_t gameflowState() {
    return ::gameflowState();
}
inline bool playerPresent() {
    return SCRGetFirstObj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))) != 0;
}
inline bool stageIdle() {
    return stageReloadRequest() == -1 && gcGlobal()->curStage >= 0;
}
// The active row's index in SH_BossStatusDEFAULT, -1 when none.
inline int activeRow() {
    int n = 0;
    const std::uint32_t rows = records::bossRows(n);
    const std::uint32_t row = static_cast<std::uint32_t>(bossStatGetActiveBoss());
    if (rows == 0 || row < rows || (row - rows) % std::uint32_t{sizeof(::gamecore::BossStatus)} != 0)
        return -1;
    const int i = static_cast<int>((row - rows) / std::uint32_t{sizeof(::gamecore::BossStatus)});
    return i < n ? i : -1;
}
inline int rowOf(std::int32_t rowAddr) {
    int n = 0;
    const std::uint32_t rows = records::bossRows(n);
    const std::uint32_t row = static_cast<std::uint32_t>(rowAddr);
    if (rows == 0 || row < rows || (row - rows) % std::uint32_t{sizeof(::gamecore::BossStatus)} != 0)
        return -1;
    const int i = static_cast<int>((row - rows) / std::uint32_t{sizeof(::gamecore::BossStatus)});
    return i < n ? i : -1;
}

inline void signal(const char* def) {
    namespace xi = ::kernel::xff_import;
    ::manager::scriptIntrSignal(xi::rd32(xi::resolveImport(def)));
}

inline std::int32_t timeAttackMode() {
    return ::gstatTimeAttackMode();
}
inline float taElapsed() {
    return g_TimeAttack()->timeAttackTimer;
}
inline float taLimit() {
    return g_TimeAttack()->timeLimit;
}
inline ::gamecore::BossStatus* rowAt(int row) {
    int n = 0;
    const std::uint32_t rows = records::bossRows(n);
    if (rows == 0 || row < 0 || row >= n)
        return nullptr;
    return ps2ptr<::gamecore::BossStatus>(rows + static_cast<std::uint32_t>(row) *
                                                     std::uint32_t{sizeof(::gamecore::BossStatus)});
}

// The row's Time Attack, started as the shrine idol starts it: time_attack_search's cells for that row (an idol of
// Time Attack, not of Reminiscence), then the TIME_ATTACK_IN question's Yes, time_attack_start.
inline void startTimeAttack(int row) {
    Run& r = run();
    ::gamecore::BossStatus* const status = rowAt(row);
    if (status == nullptr)
        return;
    r.target = row;
    r.sawLeave = false;
    r.booted = r.running = r.overLimit = false;
    r.clock = r.spent = 0.0f;
    setPhase(Phase::Jumping);
    reinterpret_cast<std::uint32_t&>(timeAttackBossStatus()) =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(status));
    gTimeAttackSekibanBossIdx = row;
    timeAttackKaisouSelect = 0;
    gTimeAttackBestTimeBossIdx = row;
    timeAttackBestTime = getBossIndexTimeAttackBestTime(row);
    gameflowStartMenuKaisou() = 0;
    AOM_BR_LOG("[boss-rush] time attack of colossus %d (time_attack_start), hard mode %d, limit %.0f s, mode %d\n",
               row + 1, getGameHardMode(), status->timeAttackLimit[getGameHardMode() != 0 ? 1 : 0], timeAttackMode());
    time_attack_start();
    AOM_BR_LOG("[boss-rush] time attack mode %d, entry stats (row +0xBC / +0xC0): max hp %.1f, grip %.1f\n",
               timeAttackMode(), getPlayerMaxHp(), getPlayerMaxGrip());
}

// Each player in play (player 1 alone outside Co-op), in its own context.
template <typename Fn> inline void eachPlayer(Fn&& fn) {
    if (isCoop(run().mode))
        coopForEachPlayer(fn);
    else
        fn(0);
}

// The run is over (complete or not): the latest run kept, a complete one compared with its mode's best. partial: the
// time of the fight it ended in, counted in its total only (its split stays a kill's).
inline void finish(bool complete, float partial = 0.0f) {
    Run& r = run();
    records::Store& s = records::store();
    records::load();
    float total = partial > 0.0f ? partial : 0.0f;
    for (int i = 0; i < kColossi; ++i)
        total += r.split[i];
    Result res;
    res.pending = true;
    res.complete = complete;
    res.mode = r.mode;
    res.defeated = r.defeated;
    res.total = total;
    std::copy(r.split, r.split + kColossi, res.split);
    std::copy(s.rushBest[r.mode], s.rushBest[r.mode] + kColossi, res.best);
    res.hadBest = true;
    for (int i = 0; i < kColossi; ++i) {
        res.hadBest = res.hadBest && res.best[i] > 0.0f;
        res.bestTotal += res.best[i];
    }
    if (complete) {
        restoredItemsUnlock(r.mode);
        achievements::unlock(isCoop(r.mode) || r.online ? achievements::kSideBySide
                             : r.mode == kHard          ? achievements::kWithoutRespite
                                                        : achievements::kUnbroken);
    }
    if (r.online) {
        res.hadBest = false;
    } else {
        if (complete && (!res.hadBest || total < res.bestTotal)) {
            std::copy(r.split, r.split + kColossi, s.rushBest[r.mode]);
            res.newBest = true;
        }
        std::copy(r.split, r.split + kColossi, s.rushLatest);
        s.rushLatestMode = r.mode;
        s.rushLatestDefeated = r.defeated;
        records::save();
    }
    r.result = res;
    AOM_BR_LOG("[boss-rush] run %s: %d/%d defeated, total %.2f s, %s%s, previous best %.2f s%s\n",
               complete ? "complete" : "over", r.defeated, kColossi, total, modeName(r.mode),
               res.newBest ? ", new best" : "", res.bestTotal, res.hadBest ? "" : " (none)");
}

// ---- after a kill: the run's results, then the next colossus's picture ----

namespace mui = ::manager::menuui;

// HOST CHOICE (user decision: a card after each kill but the last that closes itself after a few seconds or on a
// press): its time open in seconds of the menus' frame step, its window's fade the Records page's.
using records::frameStep;
using records::kPopIn;
using records::kPopOut;
using records::smooth;
constexpr float kPopShow = 4.0f;
// The card's lines: the header, this fight's time (the colossus's icon beside it), the run's total so far.
constexpr float kCardHeadLine = ::manager::textRoleLine(::manager::TextRole::Body);
constexpr float kCardTimeLine = ::manager::textRoleLine(::manager::TextRole::Display);
constexpr float kCardTotalLine = ::manager::textRoleLine(::manager::TextRole::Small);
constexpr float kCardIcon = 20.0f, kCardIconGap = 8.0f, kCardGap = 4.0f, kCardCy = -16.0f;
// HOST CHOICE (user decision: the image the colossus's kill shows pulses once and fades out before its fight): its
// timeline in seconds (in, pulse, hold, out), and the pulse's growth and brightening at its peak. Growing only ever
// crops it, so it keeps filling the screen.
constexpr float kPicIn = 0.2f, kPicPulse = 0.5f, kPicHold = 0.2f, kPicOut = 0.6f;
constexpr float kPicPulseScale = 0.06f, kPicPulseLit = 40.0f;
// HOST CHOICE: every game_over_bg_ palette is black, only its alpha varies (3..128): the image is a mask that darkens
// the scene behind it, so on the black of a load it has nothing to show. This pale grey stands in for that scene (the
// tone of the unmasked frame on the game-over screen, measured about 203, 204, 188 at its brightest).
constexpr std::uint8_t kPicPaperR = 190, kPicPaperG = 196, kPicPaperB = 180;
// The GO_BG_sizeaffect part as spriteMenuDrawLayer draws it (measured from the sprite object): its 128x128
// texture at the display's centre, these scales, this alpha.
constexpr float kGoBgScaleX = 4.8f, kGoBgScaleY = 4.2f, kGoBgTexels = 128.0f;
// The game draws it at alpha 0x60 over the scene; over the plain paper it takes the whole mask, so the picture reads.
constexpr std::uint8_t kPicMaskAlpha = 0x80;
// HOST CHOICE: frames for the now-loading ring to fade out before the image shows (measured gone by 42).
constexpr int kPicLoadingWaitFrames = 45;
// The fade to black after the popup, before the picture: Time Attack's end fade (st_gameflow state 5).
constexpr float kFadeToPicture = 1.0f;

// Over everything in play, framed with the controller alert's window parts (its class is resident in play).
inline mui::DrawCtx overlayCtx(float alpha) {
    mui::DrawCtx c;
    const std::uint32_t cls = controllerAlert::menuClass();
    const std::uint32_t layer = cls != 0 ? *ps2ptr<std::uint32_t>(cls) : 0u;
    c.dl = layer != 0 ? (ps2ptr<::manager::SpriteMenuLayer>(layer)->state >> ::manager::kSpriteLayerPriorityShift) &
                            ::manager::kSpriteLayerPriorityMask
                      : 4u;
    c.alpha = alpha;
    c.window = cls != 0 ? mui::windowParts(cls) : mui::WindowParts{};
    return c;
}

// The run's total so far: the fights defeated up to the one just finished.
inline float totalSoFar() {
    const Run& r = run();
    float total = 0.0f;
    for (int i = 0; i <= std::clamp(r.target, 0, kColossi - 1); ++i)
        total += r.split[i];
    return total;
}

// One frame of the kill card: the header, the fight just finished (its time large, the colossus's icon beside it),
// and the run's total so far. t: seconds since it opened; closeAt: when it began to close, < 0 while open.
inline void drawResults(float t, float closeAt) {
    const Run& r = run();
    const records::PopMotion m = records::popMotion(t, closeAt);
    if (m.alpha <= 0.0f)
        return;
    const mui::DrawCtx ctx = overlayCtx(m.alpha);
    const std::uint32_t ink = 0xFFFFFFu;
    const mui::Align C = mui::Align::Centre;
    const int row = std::clamp(r.target, 0, kColossi - 1);
    const std::string head = records::text("boss_rush_killed"), time = records::timeText(r.split[row]);
    const std::string total = records::text("boss_rush_total") + "  " + records::timeText(totalSoFar());
    const float timeW = mui::textWidth(time, kCardTimeLine), timeRowW = kCardIcon + kCardIconGap + timeW;
    mui::PopupContent c;
    c.placed = true;
    c.cy = kCardCy;
    c.w = std::max({mui::textWidth(head, kCardHeadLine), timeRowW, mui::textWidth(total, kCardTotalLine)});
    c.h = kCardHeadLine + kCardGap + kCardTimeLine + kCardGap + kCardTotalLine;
    const mui::PopupLaid::Rect b = mui::drawPopup({}, {}, -1, ink, ctx, mui::kPopupGameBottom, c).content;
    const float cx = (b.x0 + b.x1) * 0.5f;
    float y = b.y0 + kCardHeadLine * 0.5f;
    mui::drawText(head, cx, y, kCardHeadLine, ink, C, 1.0f, ctx);
    y += kCardHeadLine * 0.5f + kCardGap + kCardTimeLine * 0.5f;
    const float rowX = cx - timeRowW * 0.5f;
    records::drawBossIcon(records::iconOf(row), rowX + kCardIcon * 0.5f, y, kCardIcon, false, 1.0f, ctx);
    mui::drawText(time, rowX + kCardIcon + kCardIconGap, y, kCardTimeLine, ink, mui::Align::Left, 1.0f, ctx);
    y += kCardTimeLine * 0.5f + kCardGap + kCardTotalLine * 0.5f;
    mui::drawText(total, cx, y, kCardTotalLine, ink, C, 0.75f, ctx);
}

// In co-op the screen stays whole for the next frames (as the controller alert holds it), so an overlay is drawn
// once over the whole display, not in each half.
inline void wholeScreen() {
    if (::kernel::platform::coopOn())
        coop::view().hold = 2;
}

// Frames the image has shown; -1 while it is not.
inline int& pictureFrames() {
    static int f = -1;
    return f;
}

// Frames the results popup has been open; -1 while it is not.
inline int& resultsFrames() {
    static int f = -1;
    return f;
}

// The popup, held in st_boss_dead's tail until it has closed: by itself after kPopShow, or on a press.
inline void showResults() {
    mui::MenuInputReader reader;
    reader.poll(true);
    float t = 0.0f, closeAt = -1.0f;
    AOM_BR_LOG(
        "[boss-rush] results: kill card, colossus %d in %.2f s, total so far %.2f s, window parts %d, layer %u\n",
        run().target + 1, run().split[run().target], totalSoFar(), overlayCtx(1.0f).window.ok() ? 1 : 0,
        overlayCtx(1.0f).dl);
    for (resultsFrames() = 0;; ++resultsFrames()) {
        const mui::MenuInput in = reader.poll(false);
        if (closeAt < 0.0f && (t >= kPopShow || (t >= kPopIn && (in.confirm || in.back)))) {
            closeAt = t;
            if (t < kPopShow)
                mui::playSound("SeList_decide");
            AOM_BR_LOG("[boss-rush] results close at %.2f s (%s)\n", t, t >= kPopShow ? "timed" : "pressed");
        }
        if (closeAt >= 0.0f && t - closeAt >= kPopOut)
            break;
        drawResults(t, closeAt);
        wholeScreen();
        scrRun();
        t += frameStep();
    }
    resultsFrames() = -1;
}

// The row's image on the game-over screen: its BossStatus_ export, and the texture the game names after the colossus.
inline const char* gameOverImageOf(int row) {
    namespace xi = ::kernel::xff_import;
    static const struct {
        const char* status;
        const char* image;
    } kImages[kColossi] = {
        {"BossStatus_MINOTOUR", "game_over_bg_mino_a"},   {"BossStatus_MAMMOTH", "game_over_bg_mammoth"},
        {"BossStatus_KNIGHT", "game_over_bg_knight"},     {"BossStatus_KIRIN", "game_over_bg_kirin"},
        {"BossStatus_BIRD", "game_over_bg_bird"},         {"BossStatus_MINOTOUR_B", "game_over_bg_mino_b"},
        {"BossStatus_EEL", "game_over_bg_eel"},           {"BossStatus_YAMORI_B", "game_over_bg_yamori_b"},
        {"BossStatus_TORTOISE", "game_over_bg_kame"},     {"BossStatus_NARGA", "game_over_bg_narga"},
        {"BossStatus_LEO", "game_over_bg_leo"},           {"BossStatus_POSEIDON", "game_over_bg_poseidon"},
        {"BossStatus_SNAKE_C", "game_over_bg_snake"},     {"BossStatus_CERBERUS", "game_over_bg_cerberus"},
        {"BossStatus_MINOTOUR_C", "game_over_bg_mino_c"}, {"BossStatus_EVIS", "game_over_bg_evis"},
    };
    const auto status = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(rowAt(row)));
    for (const auto& k : kImages)
        if (xi::rd32(xi::resolveImport(k.status)) == status)
            return k.image;
    return nullptr;
}

// One frame of the image as the game-over screen's GO_BG_sizeaffect part draws it (grow 1 is that size), over the
// paper that fills the window; that size makes the sprite backend treat it as it does the game-over screen's.
inline void drawGameOverImage(void* mop, float grow, float lit, float alpha) {
    // On a window wider than the image (the part's own size is about 1.6:1) it grows to reach the window's sides.
    const ::kernel::GsVramBackend& gsv = ::kernel::getGsVramBackend();
    if (gsv.wideFrame()) {
        const float fbW = static_cast<float>(((gsv.displayScissor >> 16) & 0x7FF) + 1);
        const float shown = kGoBgScaleX * kGoBgTexels / fbW * gsv.frame43W();
        grow *= std::max(1.0f, (gsv.frame43W() + 2.0f * gsv.frame43X()) / shown);
    }
    const auto tone = [lit](std::uint8_t c) { return static_cast<std::uint32_t>(std::min(255.0f, c + lit)); };
    mui::drawFill(-400.0f, -300.0f, 400.0f, 300.0f, tone(kPicPaperR) << 16 | tone(kPicPaperG) << 8 | tone(kPicPaperB),
                  alpha * 2.0f, overlayCtx(1.0f));  // 2: opaque, an untextured quad's alpha is halved here
    void* const spr =
        ::manager::spriteCreateObject(reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::rootPtn)), mop);
    if (spr == nullptr)
        return;
    ::manager::spriteSetColor(spr, 0x80, 0x80, 0x80, kPicMaskAlpha);
    ::manager::spriteSetScale(spr, kGoBgScaleX * grow, kGoBgScaleY * grow);
    ::manager::spriteSetBlendMode(spr, 1, 0, 0);
    ::manager::spriteSetPriority(spr, 1);
    ::manager::spriteSetTextureCoordinateUV(spr, 0.0f, 0.0f, kGoBgTexels, kGoBgTexels);
    ::manager::spriteSetPosition(spr, 0.0f, 0.0f);
    ::manager::spriteSetRotation(spr, 0.0f);
    ::manager::spriteDrawSprite(spr, 0.0f, 0.0f, alpha, 0x00ffffffu, 1.0f, 1.0f, 0.0f, overlayCtx(1.0f).dl, 4);
    ::manager::spriteDeleteObject(spr);
}

// The image the colossus's kill shows, over the black screen: in, one pulse larger and brighter and back, out.
inline void showNextPicture(int row) {
    const char* const name = gameOverImageOf(row);
    void* mop = name != nullptr ? ::manager::texSearchMopByName(name) : nullptr;
    const bool own = mop != nullptr;
    if (!own)
        mop = ::manager::texSearchMopByName(ps2ptr<const char>(cell::gamecore::strGameOverBgDefault));
    AOM_BR_LOG("[boss-rush] picture of colossus %d: %s, %s\n", row + 1, name != nullptr ? name : "no name",
               own ? "loaded" : "not loaded, the game's default");
    if (mop == nullptr)
        return;
    setNowLoadingMessageDisplayFlag(0);
    for (int i = 0; i < kPicLoadingWaitFrames; ++i)
        scrRun();
    const float pulseEnd = kPicIn + kPicPulse, outAt = pulseEnd + kPicHold, end = outAt + kPicOut;
    int frames = 0;
    for (float t = 0.0f; t < end; t += frameStep(), ++frames) {
        const float a = t < kPicIn ? smooth(t / kPicIn) : t < outAt ? 1.0f : 1.0f - smooth((t - outAt) / kPicOut);
        const float p = t >= kPicIn && t < pulseEnd ? std::sin((t - kPicIn) / kPicPulse * 3.14159265f) : 0.0f;
        drawGameOverImage(mop, 1.0f + kPicPulseScale * p, kPicPulseLit * p, a);
        wholeScreen();
        pictureFrames() = frames;
        scrRun();
    }
    pictureFrames() = -1;
}

// Frames the results have shown on the game-over screen; -1 while they are not.
inline int& gameOverFrames() {
    static int f = -1;
    return f;
}

// The run's end after the last kill: the screen faded to black, then the run's table until a press.
inline void showFinalResult() {
    fadeOut(kFadeToPicture, 1, 0);
    mui::MenuInputReader reader;
    reader.poll(true);
    float t = 0.0f, closeAt = -1.0f;
    AOM_BR_LOG("[boss-rush] results: the run's table\n");
    for (resultsFrames() = 0;; ++resultsFrames()) {
        const mui::MenuInput in = reader.poll(false);
        if (closeAt < 0.0f && t >= kPopIn && (in.confirm || in.back)) {
            closeAt = t;
            mui::playSound("SeList_decide");
            AOM_BR_LOG("[boss-rush] results close at %.2f s\n", t);
        }
        if (closeAt >= 0.0f && t - closeAt >= kPopOut)
            break;
        aom_bossRushResultDraw(records::popMotion(t, closeAt).alpha, false);
        wholeScreen();
        scrRun();
        t += frameStep();
    }
    resultsFrames() = -1;
}

}  // namespace bossRush

// Between the title's New Game and the run's end (the records' story clock stands aside).
inline bool aom_bossRushRunning() {
    return bossRush::run().phase != bossRush::Phase::Idle;
}

// The game-over menu's Retry row, while a run's results show over it, and the pause menu's End Time Attack row and its
// question during a run.
inline std::string bossRushGroupText(const std::string& id) {
    const bossRush::Phase phase = bossRush::run().phase;
    if (phase == bossRush::Phase::Idle)
        return std::string();
    if (phase == bossRush::Phase::Dying && id == "gameover.retry")
        return records::text("boss_rush_retry");
    if (id == "ta.end")
        return records::text("boss_rush_end");
    if (id == "ta.end_q")
        return records::text("boss_rush_end_q");
    return std::string();
}

// The Time Attack timer's remaining-time line (the parts on the row of TIME_ATTACK_TIME's TIMEATTACK_REST_TIME: its
// label and the time), left out during a run: the limit does not end a fight there, so it would count on below zero.
// On the game-over screen the run's results stand in for its GO_GAMEOVER title.
inline bool bossRushHiddenPart(std::uint32_t layer, std::uint32_t part) {
    static const std::uint32_t timeLayer = ::kernel::MakeStrHashValue("TIME_ATTACK_TIME");
    static const std::uint32_t restPart = ::kernel::MakeStrHashValue("TIMEATTACK_REST_TIME");
    static const std::uint32_t overLayer = ::kernel::MakeStrHashValue("GAME_OVER");
    static const std::uint32_t overTitle = ::kernel::MakeStrHashValue("GO_GAMEOVER");
    namespace ar = ::manager::menuui::alertredraw;
    const bossRush::Phase phase = bossRush::run().phase;
    if (phase == bossRush::Phase::Dying && ar::W(ar::W(layer) + 4) == overLayer)
        return ar::W(part + 4) == overTitle;
    if (phase == bossRush::Phase::Idle || ar::W(ar::W(layer) + 4) != timeLayer)
        return false;
    const std::uint32_t rest = ar::entryOfHash(layer, restPart);
    return rest != 0 && ar::F(part + 32) == ar::F(ar::W(rest) + 32);
}

// The elapsed-time label, alone on the timer once the remaining-time row is hidden: laid out as Time Attack lays out
// the pair, so its time keeps the same distance from it.
inline bool bossRushRightLabel(const std::string& id) {
    return bossRush::run().phase != bossRush::Phase::Idle && id == "ta.running";
}

// The title (Bonus Material's Boss Rush row, a mode chosen): a New Game in that mode, the run's start.
inline void aom_bossRushStart(int mode) {
    using namespace bossRush;
    Run& r = run();
    r = Run{};
    r.mode = std::clamp(mode, 0, kModes - 1);
    setPhase(Phase::NewGame);
    ::manager::textmenu::groupTextOverride() = &bossRushGroupText;
    ::manager::menuui::hostHiddenPart() = &bossRushHiddenPart;
    ::manager::menuui::alertredraw::hostLayerText() = &bossRushGroupText;
    ::manager::textmenu::groupRightLabel() = &bossRushRightLabel;
    if (isCoop(r.mode))
        ::kernel::platform::coopHardDifficulty() = r.mode == kCoopHard;
    AOM_BR_LOG("[boss-rush] start: %s, co-op session %d\n", modeName(r.mode),
               ::kernel::platform::coopSession() ? 1 : 0);
    if (r.mode != kNormal)
        title_newfile_hard();
    else
        title_newfile();
}

// bossStatStartDemo (through aom_coopNoteFightStart): the colossus has booted its fight.
inline void aom_bossRushNoteFightStart() {
    using namespace bossRush;
    Run& r = run();
    if (r.phase != Phase::Fight && r.phase != Phase::Jumping)
        return;
    r.booted = true;
    AOM_BR_LOG("[boss-rush] colossus %d booted (active row %d) at play time %d, time attack mode %d\n", r.target + 1,
               activeRow() + 1, records::playTime(), timeAttackMode());
}

// The mods' title-list fights (boss/mod_fight_ui_backend.h): true once for a New Game with no opening.
inline bool (*&aom_hostSkipOpeningFn())() {
    static bool (*fn)() = nullptr;
    return fn;
}

// st_opflow's New Game, its state set up: true when the run takes the arm of OP2's Start skip with no OP2 loaded.
inline bool aom_bossRushSkipOpening() {
    using namespace bossRush;
    aom_achievementsNewGame();
    ::kernel::platform::modStateReplace({}, "new game");
    if (aom_hostSkipOpeningFn() != nullptr && aom_hostSkipOpeningFn()())
        return true;
    if (run().phase != Phase::NewGame)
        return false;
    setPhase(Phase::Shrine);
    return true;
}

// st_gameflow's loop head, before the fade in: true at a run's start, whose screen stays black into the first jump.
inline bool aom_bossRushSkipShrineFade() {
    using namespace bossRush;
    Run& r = run();
    if (r.phase != Phase::Shrine)
        return false;
    r.atLoopHead = true;
    return true;
}

// seamlessStageRetryRestart, the arena loaded, the screen black: the image of the colossus about to be fought,
// before every fight of a run (a Time Attack Retry included).
inline void aom_bossRushArenaLoaded() {
    using namespace bossRush;
    const Run& r = run();
    if (r.phase == Phase::Jumping || r.phase == Phase::Fight)
        showNextPicture(r.target);
}

// st_boss_dead's last decision, after the kill scene: true when the run takes it. `next` is the first colossus
// still alive (0: none).
inline bool aom_bossRushAfterKill(std::int32_t next) {
    using namespace bossRush;
    aom_achievementsColossusKilled();
    aom_skinsColossusKilled();
    Run& r = run();
    if (r.phase != Phase::Killed && r.phase != Phase::Fight)
        return false;
    if (r.phase == Phase::Fight) {  // no kill edge seen
        ++r.defeated;
        eachPlayer([&r](int p) { r.hp[p] = getPlayerHp(); });
        AOM_BR_LOG("[boss-rush] colossus %d killed with no kill edge seen\n", r.target + 1);
    }
    // Time Attack's end of a fight (st_gameflow state 5): the camera leaves the kill scene's LWS movie mode, the
    // timer is hidden and read. Its time is the fight's.
    ::compel_end_lws_movie_mode_game_camera(get_main_cameraman());
    const float t = timeAttackTimeScriptEnd() + r.spent;
    r.split[r.target] = t > 0.0f ? t : 0.0f;
    const int nextRow = next != 0 ? rowOf(next) : -1;
    r.carry = true;
    AOM_BR_LOG("[boss-rush] colossus %d defeated in %.2f s (time attack timer, limit %.0f s), hp %.1f / %.1f, next "
               "row %d\n",
               r.target + 1, t, taLimit(), r.hp[0], r.hp[1], nextRow + 1);
    if (nextRow < 0) {  // the run's end: no card, the run's table, then the title
        finish(r.defeated >= kColossi);
        time_attack_end();
        r.result.pending = false;
        showFinalResult();
        setPhase(Phase::Leaving);
        signal("ScrIntrDef_GAME_CANCEL");
        return true;
    }
    if (!r.online) {
        records::Store& s = records::store();  // the latest run so far, should the game stop here
        std::copy(r.split, r.split + kColossi, s.rushLatest);
        s.rushLatestMode = r.mode;
        s.rushLatestDefeated = r.defeated;
        records::save();
    }
    showResults();
    fadeOut(kFadeToPicture, 1, 0);
    startTimeAttack(nextRow);
    return true;
}

// runtime::frameBegin: the run's steps.
inline void aom_bossRushTick() {
    using namespace bossRush;
    Run& r = run();
    if (r.phase == Phase::Idle)
        return;
    ++r.frames;
    ++r.total;
    const std::int32_t st = gameflowState();
    if (st != 1 && st != 2)
        gameOverFrames() = -1;
    // A death (or Time Attack's own failure) ends the attack here, long before st_gameflow's game over reads the
    // mode, so the game-over menu is the story's (aom_bossRushGameOverFrame).
    auto died = [&r, st]() {
        AOM_BR_LOG("[boss-rush] game over at colossus %d (state %d, time attack mode %d)\n", r.target + 1, st,
                   timeAttackMode());
        const float elapsed = timeAttackTimeScriptEnd();
        time_attack_end();
        finish(false, elapsed);
        setPhase(Phase::Dying);
    };
    switch (r.phase) {
    case Phase::NewGame:
        return;
    case Phase::Shrine:
        if (r.atLoopHead && st == 0 && playerPresent() && stageIdle() && !records::playHeld() && aom_netRushStarts())
            startTimeAttack(r.firstRow);
        return;
    case Phase::Jumping: {
        if (st != 0) {
            r.sawLeave = true;
            return;
        }
        if (!r.sawLeave || !playerPresent())
            return;
        if (isCoop(r.mode) && coop::playerObject(1) == 0 && r.frames < kCoopArriveWaitFrames)
            return;
        // Time Attack's stats (the row's +0xBC / +0xC0, which the jump gave player 1) for every player; the life
        // carried from the last kill, plus the heal; stamina full.
        const ::gamecore::BossStatus* const status = rowAt(r.target);
        eachPlayer([&r, status](int p) {
            if (status != nullptr) {
                setPlayerMaxHp(status->fightMaxHp);
                setPlayerMaxGrip(status->fightMaxGrip);
            }
            if (r.carry) {
                const float heal = getPlayerMaxHp() * kHealFraction;
                setPlayerHp(std::min(getPlayerMaxHp(), r.hp[p] + heal));
                AOM_BR_LOG(
                    "[boss-rush] arrived at colossus %d: player %d hp %.1f + %.1f -> %.1f / %.1f, grip max %.1f\n",
                    r.target + 1, p + 1, r.hp[p], heal, getPlayerHp(), getPlayerMaxHp(), getPlayerMaxGrip());
            } else {
                AOM_BR_LOG("[boss-rush] arrived at colossus %d: player %d hp %.1f / %.1f, grip max %.1f\n",
                           r.target + 1, p + 1, getPlayerHp(), getPlayerMaxHp(), getPlayerMaxGrip());
            }
            setPlayerGrip(getPlayerMaxGrip());
        });
        AOM_BR_LOG("[boss-rush] time attack mode %d, limit %.0f s, elapsed %.2f\n", timeAttackMode(), taLimit(),
                   taElapsed());
        setPhase(Phase::Fight);
        return;
    }
    case Phase::Fight: {
        if (st == 2 && aom_netRushComesBack()) {  // Time Attack's own failure: the player left the fight's place
            ::gameflowState() = 0;                // until the signal is taken
            return;
        }
        if (st == 1 || st == 2) {
            died();
            return;
        }
        if (st == 6 || st == 9) {  // Time Attack's Retry (TIMEATTACK_RETRY -> state 9 -> time_attack_retry)
            AOM_BR_LOG("[boss-rush] colossus %d: time attack retry\n", r.target + 1);
            if (r.online)
                r.spent += r.clock;
            r.clock = 0.0f;
            r.booted = r.running = r.overLimit = false;
            setPhase(Phase::Jumping);
            r.sawLeave = true;
            return;
        }
        if (timeAttackMode() == 0) {  // Time Attack's End (its pause menu): back at the shrine's checkpoint
            AOM_BR_LOG("[boss-rush] colossus %d: time attack ended by its menu\n", r.target + 1);
            finish(false);
            setPhase(Phase::Abandoned);
            return;
        }
        r.clock = std::max(r.clock, timeAttackMode() == 2 ? taElapsed() : 0.0f);
        if (!r.running && timeAttackMode() == 2 && taElapsed() > 0.0f) {
            r.running = true;
            AOM_BR_LOG("[boss-rush] colossus %d: time attack timer running, limit %.0f s, frame %d of the run\n",
                       r.target + 1, taLimit(), r.total);
        }
        if (r.running && !r.overLimit && taElapsed() > taLimit()) {
            r.overLimit = true;
            AOM_BR_LOG("[boss-rush] colossus %d: past the limit (%.2f > %.0f s), the fight goes on\n", r.target + 1,
                       taElapsed(), taLimit());
        }
        if (gameflowAlertDisable() != 0) {  // st_boss_dead's first store
            ++r.defeated;
            eachPlayer([&r](int p) { r.hp[p] = getPlayerHp(); });
            AOM_BR_LOG("[boss-rush] colossus %d kill edge: timer %.2f s, hp %.1f / %.1f\n", r.target + 1, taElapsed(),
                       r.hp[0], r.hp[1]);
            setPhase(Phase::Killed);
        }
        return;
    }
    case Phase::Killed:
        if (st == 1 || st == 2)
            died();
        return;
    case Phase::Abandoned:
        // Back in play at the shrine, outside Time Attack: Quit Game's own signal, now for the title.
        if (st == 0 && playerPresent() && stageIdle() && !records::playHeld()) {
            setPhase(Phase::Leaving);
            signal("ScrIntrDef_GAME_CANCEL");
        }
        return;
    default:
        return;
    }
}

// gameover's loop, each frame before its state machine: in a run, the results over the game-over screen while its
// menu (Retry / Quit) idles; Retry starts the run again, Quit's confirmed fade leaves for the title.
inline void aom_bossRushGameOverFrame(std::int32_t menuState) {
    using namespace bossRush;
    Run& r = run();
    if (r.phase != Phase::Dying)
        return;
    // gameover's states: 0 its menu, 1 Retry chosen, 6 Quit confirmed.
    constexpr std::int32_t kMenu = 0, kRetry = 1, kQuit = 6;
    static float shown = 0.0f;
    int& f = gameOverFrames();
    if (f < 0)
        shown = 0.0f;
    ++f;
    if (menuState == kRetry) {
        const int mode = r.mode, first = r.firstRow;
        const Result result = r.result;
        const bool online = r.online;
        r = Run{};
        r.online = online;
        r.mode = mode;
        r.firstRow = first;
        r.defeated = first;
        r.result = result;
        r.result.pending = false;
        AOM_BR_LOG("[boss-rush] game over: Retry, the run again from colossus %d\n", first + 1);
        setPhase(Phase::Shrine);
        return;
    }
    if (menuState == kQuit && r.result.pending) {
        r.result.pending = false;
        AOM_BR_LOG("[boss-rush] game over: Quit\n");
    }
    const float step = frameStep() / kPopIn;
    shown = menuState == kMenu ? std::min(1.0f, shown + step) : std::max(0.0f, shown - step);
    if (shown > 0.0f) {
        aom_bossRushResultDraw(smooth(shown) * (1.0f - std::clamp(getFadeValue(), 0.0f, 1.0f)), true);
        wholeScreen();
    }
}

// demo_op1's skip test: back from a run's end, the title's opening skips as its Start skips it.
inline bool aom_bossRushSkipOp1() {
    const bossRush::Phase p = bossRush::run().phase;
    const bool skip = p == bossRush::Phase::Leaving || p == bossRush::Phase::Dying;
    if (skip)
        AOM_BR_LOG("[boss-rush] the title's opening skipped\n");
    return skip;
}

// titlemenu's start: the run, if any, has ended at the title.
inline void aom_bossRushAtTitle() {
    using namespace bossRush;
    Run& r = run();
    if (r.phase == Phase::Idle || r.phase == Phase::NewGame)
        return;
    if (r.phase != Phase::Leaving && r.phase != Phase::Dying)
        finish(false);  // left by Quit Game
    AOM_BR_LOG("[boss-rush] back at the title from %s\n", phaseName(r.phase));
    setPhase(Phase::Idle);
}

}  // namespace gamecore

#include "achievements_ui_backend.h"
#include "achievements_hard_backend.h"
#include "skins_record_backend.h"

#pragma once
#if AOM_DEBUG_TOOLS
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include <bgfx/bgfx.h>
#include "scene_select_backend.h"
#include "../kernel/platform/host_env_backend.h"
#include "../gamecore/boss/boss_status_struct.h"
#include "../manager/character/character_class_struct.h"
#include "../manager/geometry/layout_class_struct.h"
#include "../gamecore/ui/achievements_backend.h"

namespace manager {
::manager::CharacterClass* GetCharacterClass(std::uint8_t* obj);  // character/character_class_accessors.h
::manager::LayoutClass* GetLayoutClass(std::uint8_t* obj);
inline std::int32_t GetGeometryPointerObject(::manager::GeometryPointer* geo);
}  // namespace manager
namespace gamecore {
inline void gameflowGameOver();  // gameflow/gameflow_menu_scripts.h
inline void setPlayerHp(float hp);
inline float getPlayerHp();
inline void time_attack_begin();  // boot/time_attack_begin.h
}  // namespace gamecore

namespace aom::dbg {

// Forces the post-game state a cleared save gives, by writing the cells the game itself reads:
//   title  MANAGER mcGameClearFlag = 1: titlemenu shows TITLE_LAYOUT2, whose Hard item runs
//          title_newfile_hard
//   clear  gameClearCnt >= 1 in play, as a loaded clear save has it (New Game's omakeStatInit
//          zeroes it; not while a time attack runs, whose omakeStatInit zeroes it on purpose)
//   ta     MANAGER mcCompleteTimeAttack1 / 2 = 1 (both time attacks completed)
//   ico    GAMECORE mcExistIcoData = 1 (an ICO save found at boot; not in all)
// AOM_FORCE_UNLOCKS=1 | all | a comma list of title,clear,ta,hard,ico (hard: a Hard game in play, for the item lists; not in all). Nothing here writes the card; a save
// the player makes carries what is forced (header bits 0x200 / 0x400 / 0x800, the clear count in
// the game data), as a save after a real clear would.
struct PostGameForce {
    bool title = false, clear = false, ta = false, hard = false, ico = false;
    bool envRead = false;
    std::int32_t savedCard = -1, savedTa1 = -1, savedTa2 = -1, savedIco = -1;
};
inline PostGameForce& postGameForce() {
    static PostGameForce f;
    return f;
}

inline std::int32_t& pgCell(std::uint32_t a) {
    return *reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(a));
}

inline void postGameForceReadEnv() {
    PostGameForce& f = postGameForce();
    if (f.envRead)
        return;
    f.envRead = true;
    const char* e = std::getenv("AOM_FORCE_UNLOCKS");
    if (!e || !*e)
        return;
    if (std::strcmp(e, "1") == 0 || SDL_strcasecmp(e, "all") == 0) {
        f.title = f.clear = f.ta = true;
    } else {
        for (const char* p = e; *p;) {
            const char* c = std::strchr(p, ',');
            const std::size_t n = c ? static_cast<std::size_t>(c - p) : std::strlen(p);
            if (n == 5 && SDL_strncasecmp(p, "title", 5) == 0)
                f.title = true;
            else if (n == 5 && SDL_strncasecmp(p, "clear", 5) == 0)
                f.clear = true;
            else if (n == 2 && SDL_strncasecmp(p, "ta", 2) == 0)
                f.ta = true;
            else if (n == 4 && SDL_strncasecmp(p, "hard", 4) == 0)
                f.hard = true;
            else if (n == 3 && SDL_strncasecmp(p, "ico", 3) == 0)
                f.ico = true;
            else
                SDL_Log("[post-game] AOM_FORCE_UNLOCKS: unknown item '%.*s' (title, clear, ta, hard, ico)",
                        static_cast<int>(n), p);
            p += n + (c ? 1 : 0);
        }
    }
    SDL_Log("[post-game] AOM_FORCE_UNLOCKS=%s: title %d clear %d ta %d", e, f.title, f.clear, f.ta);
}

// A forced cell keeps the value it had before the force, and gets it back when the force is
// switched off.
inline void pgForceCell(bool on, std::uint32_t cell, std::int32_t& saved, const char* name) {
    std::int32_t& v = pgCell(cell);
    if (on) {
        if (saved < 0)
            saved = v;
        if (v != 1) {
            SDL_Log("[post-game] %s %d -> 1", name, v);
            v = 1;
        }
    } else if (saved >= 0) {
        if (v != saved)
            SDL_Log("[post-game] %s %d -> %d (force off)", name, v, saved);
        v = saved;
        saved = -1;
    }
}

// The MANAGER cells exist once that module is linked: its export resolves.
inline bool pgManagerLinked() {
    static bool linked = false;
    std::uint32_t a = 0;
    if (!linked)
        linked = ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("mcGetGameClearFlag"), a);
    return linked;
}

inline void postGameForceTick() {
    // AOM_FORCE_DEVICE=keyboard: the last-used device reads as the keyboard, for a headless capture of the key pictures.
    static const bool s_forceKeyboard = [] {
        const char* e = std::getenv("AOM_FORCE_DEVICE");
        return e != nullptr && SDL_strcasecmp(e, "keyboard") == 0;
    }();
    if (s_forceKeyboard)
        ::kernel::bindings::lastDeviceCell() = ::kernel::bindings::kDeviceKeyboardMouse;
    postGameForceReadEnv();
    PostGameForce& f = postGameForce();
    if (f.title || f.clear || f.ta || f.hard || f.ico)
        ::gamecore::achievements::taint("post-game force");
    if (!pgManagerLinked())
        return;
    pgForceCell(f.title, cell::manager::mcGameClearFlag, f.savedCard, "card game-clear flag");
    pgForceCell(f.ta, cell::manager::mcCompleteTimeAttack1, f.savedTa1, "card time attack 1 complete");
    pgForceCell(f.ta, cell::manager::mcCompleteTimeAttack2, f.savedTa2, "card time attack 2 complete");
    pgForceCell(f.ico, cell::gamecore::mcExistIcoData, f.savedIco, "ICO save found at boot");
    if (f.hard && pgCell(cell::gamecore::titleMenuOpen) == 0 && pgCell(cell::gamecore::gstatTimeAttackMode) == 0 &&
        sceneReady())
        pgCell(cell::gamecore::gameHardMode) = 1;
    if (f.clear && pgCell(cell::gamecore::gameClearCnt) == 0 && pgCell(cell::gamecore::titleMenuOpen) == 0 &&
        pgCell(cell::gamecore::gstatTimeAttackMode) == 0 && sceneReady()) {
        pgCell(cell::gamecore::gameClearCnt) = 1;
        SDL_Log("[post-game] clear count 0 -> 1 (hard mode %d)", pgCell(cell::gamecore::gameHardMode));
    }
}

// AOM_TA_LOG=1 (or any force): [ta-log] lines for the time-attack and post-game cells as they change,
// the timer every 120 frames while one runs, and the geometry object Wander stands on (its layout
// +0xF8 flags and +0x1A4 icon, what time_attack_search reads).
struct TaLog {
    bool on = false, read = false;
    std::int32_t mode = -99, phase = -99, kaisou = -99, row = -99, hard = -99, clear = -99, card = -99;
    std::uint32_t ground = 0xFFFFFFFFu;
    float best[32] = {};
    long frames = 0;
};
inline TaLog& taLog() {
    static TaLog t;
    return t;
}

inline float pgF(std::uint32_t a) {
    return *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(a));
}

inline std::int32_t taRowOfIcon(std::uint32_t icon);

inline void taLogTick() {
    TaLog& t = taLog();
    if (!t.read) {
        t.read = true;
        const PostGameForce& f = postGameForce();
        t.on = std::getenv("AOM_TA_LOG") != nullptr || f.title || f.clear || f.ta;
    }
    if (!t.on)
        return;
    ++t.frames;
    auto chg = [&](std::int32_t& was, std::int32_t now, const char* name) {
        if (was != now) {
            SDL_Log("[ta-log] frame %ld %s %d -> %d", t.frames, name, was, now);
            was = now;
        }
    };
    chg(t.mode, pgCell(cell::gamecore::gstatTimeAttackMode), "gstatTimeAttackMode");
    chg(t.phase, pgCell(cell::gamecore::g_TimeAttack + 4u), "g_TimeAttack+4 menu state");
    chg(t.kaisou, pgCell(cell::gamecore::gameflowStartMenuKaisou), "gameflowStartMenuKaisou");
    chg(t.row, pgCell(cell::gamecore::timeAttackBossStatus), "time attack boss row");
    chg(t.hard, pgCell(cell::gamecore::gameHardMode), "hard mode");
    chg(t.clear, pgCell(cell::gamecore::gameClearCnt), "clear count");
    chg(t.card, pgCell(cell::manager::mcGameClearFlag), "card game-clear flag");
    const std::int32_t n = bossSheetCount() < 32 ? bossSheetCount() : 32;
    for (std::int32_t i = 0; i < n; ++i) {
        const float b = pgF(cell::gamecore::timeAttackBestTimes + 4u * static_cast<std::uint32_t>(i));
        if (b != t.best[i]) {
            SDL_Log("[ta-log] frame %ld best time row %d: %.2f -> %.2f", t.frames, i, t.best[i], b);
            t.best[i] = b;
        }
    }
    if (t.mode != 0 && t.frames % 120 == 0)
        SDL_Log("[ta-log] frame %ld timer elapsed %.2f limit %.2f flags 0x%x", t.frames,
                pgF(cell::gamecore::g_TimeAttack + 0x18u), pgF(cell::gamecore::g_TimeAttack + 0x14u),
                static_cast<unsigned>(pgCell(cell::gamecore::g_TimeAttack + 0xCu)));
    const std::uint32_t obj = playerObj();
    std::uint32_t ground = 0;
    if (obj) {
        ::manager::CharacterClass* const ccObj =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
        ::manager::CharacterClass* const cc = ccObj;
        if (cc && ccObj->vColFindInfo.linked != 0)
            ground = static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(&cc->vColFindInfo.geometryPointer));
    }
    if (ground != t.ground) {
        t.ground = ground;
        std::uint32_t f8 = 0, icon = 0;
        if (ground) {
            const ::manager::LayoutClass* lc =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(ground));
            f8 = lc->geometryPointer.unused_38;
            icon = lc->ownerObj.addr;
        }
        float p[3] = {0, 0, 0};
        playerPos(p);
        SDL_Log("[ta-log] frame %ld ground object 0x%08x layout+0xF8 0x%08x +0x1A4 icon 0x%08x (boss row %d) at %.2f "
                "%.2f %.2f",
                t.frames, ground, f8, icon, taRowOfIcon(icon), p[0], p[1], p[2]);
    }
}

// AOM_TA_KILL_AFTER=<n>: n frames after a time attack's timer starts (gstatTimeAttackMode 2), the
// colossus is killed through SCRBossDebugDeath, as the Warp / Boss panel's Kill.
inline void taKillTick() {
    static long after = -2, running = 0;
    if (after == -2) {
        const char* e = std::getenv("AOM_TA_KILL_AFTER");
        after = e ? std::atol(e) : -1;
    }
    if (after < 0)
        return;
    if (pgCell(cell::gamecore::gstatTimeAttackMode) != 2) {
        running = 0;
        return;
    }
    if (++running != after)
        return;
    namespace B = ::manager::boss_panel_detail;
    const B::State s = B::read();
    SDL_Log("[ta-log] AOM_TA_KILL_AFTER %ld: SCRBossDebugDeath(0x%08x) life %.2f canKill %d", after, s.obj, s.life,
            B::canKill(s) ? 1 : 0);
    B::kill(s);
}

// A boss row's +0x28 / +0x2C link as bossStatGetFromIconGObj resolves it: the 18-bit back offset to
// the owner, then the owner's array (+0x10) at index bits 18..29 with its descriptor's (+0x8) stride.
inline std::uint32_t taIconOfRow(std::uint32_t row, std::uint32_t off) {
    const std::uint32_t node = row + off;
    const std::uint32_t word = wbRd32(node);
    const std::uint32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;
    if (!back)
        return 0;
    const std::uint32_t owner = wbRd32(node - back);
    if (!owner || owner == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) ||
        !::kernel::ps2mem::isMapped(owner, 0x14))
        return 0;
    const std::uint32_t desc = wbRd32(owner + 8u);
    if (!::kernel::ps2mem::isMapped(desc + 0xCu, 4))
        return 0;
    return wbRd32(owner + 0x10u) +
           ((word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * wbRd32(desc + 0xCu);
}

// AOM_TA_IDOLS=1: every boss row's two icon objects with their positions, checked every 300 frames
// in play and logged when the set of resolved icons changes.
inline void taIdolTick() {
    static int on = -1;
    static long frames = 0;
    static std::uint32_t lastSum = 0;
    if (on < 0)
        on = std::getenv("AOM_TA_IDOLS") ? 1 : 0;
    if (!on || ++frames % 300 != 0 || !sceneReady())
        return;
    const std::uint32_t rows = bossSheetRows();
    std::uint32_t sum = 0;
    for (std::int32_t i = 0; rows && i < bossSheetCount(); ++i)
        sum += taIconOfRow(rows + static_cast<std::uint32_t>(i) * std::uint32_t{sizeof(::gamecore::BossStatus)},
                           offsetof(::gamecore::BossStatus, sekibanIconGObj[0])) *
                   3u +
               taIconOfRow(rows + static_cast<std::uint32_t>(i) * std::uint32_t{sizeof(::gamecore::BossStatus)},
                           offsetof(::gamecore::BossStatus, sekibanIconGObj[1]));
    if (sum == lastSum)
        return;
    lastSum = sum;
    const std::int32_t lastStage = sceneCurrentStage();
    for (std::int32_t i = 0; rows && i < bossSheetCount(); ++i) {
        const std::uint32_t r = rows + static_cast<std::uint32_t>(i) * std::uint32_t{sizeof(::gamecore::BossStatus)};
        for (std::uint32_t off = offsetof(::gamecore::BossStatus, sekibanIconGObj[0]);
             off <= offsetof(::gamecore::BossStatus, sekibanIconGObj[1]); off += 4u) {
            const std::uint32_t icon = taIconOfRow(r, off);
            float p[3] = {0, 0, 0};
            if (icon && ::kernel::ps2mem::isMapped(icon, 0x100)) {
                const std::uint32_t lc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(icon))));
                const std::uint32_t pp = lc ? wbRd32(lc + 0x134u) : 0u;
                if (pp && ::kernel::ps2mem::isMapped(pp, 12))
                    std::memcpy(p, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(pp)), sizeof p);
            }
            SDL_Log("[ta-idol] stage %d row %d (boss %d) +0x%X icon 0x%08x at %.2f %.2f %.2f", lastStage, i,
                    sceneBossOfRow(i), off, icon, p[0], p[1], p[2]);
            // Float triples near the shrine (world -300, 11, -278) in the object and one pointer level down.
            auto scan = [&](std::uint32_t base, const char* via) {
                if (!base || !::kernel::ps2mem::isMapped(base, 0x400))
                    return;
                for (std::uint32_t k = 0; k + 12 <= 0x400u; k += 4) {
                    float v[3];
                    std::memcpy(v, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(base + k)), sizeof v);
                    if (std::fabs(v[0] + 300.0f) < 150.0f && std::fabs(v[2] + 278.0f) < 150.0f && v[1] > -60.0f &&
                        v[1] < 120.0f && v[0] != 0.0f && v[2] != 0.0f) {
                        SDL_Log("[ta-idol]   %s+0x%X: %.2f %.2f %.2f", via, k, v[0], v[1], v[2]);
                        return;
                    }
                }
            };
            scan(icon, "icon");
            char via[32];
            for (std::uint32_t k = 0; icon && k < 0x100u; k += 4) {
                const std::uint32_t q = wbRd32(icon + k);
                if (q >= ::kernel::ps2mem::HOST_REBASE + 0x01000000u &&
                    q < ::kernel::ps2mem::HOST_REBASE + 0x04000000u) {
                    std::snprintf(via, sizeof via, "*(icon+0x%X)", k);
                    scan(q, via);
                }
            }
        }
    }
}

// The boss row whose +0x28 / +0x2C icon is `icon`, or -1.
inline std::int32_t taRowOfIcon(std::uint32_t icon) {
    const std::uint32_t rows = bossSheetRows();
    for (std::int32_t i = 0; icon && rows && i < bossSheetCount(); ++i)
        for (std::uint32_t off = offsetof(::gamecore::BossStatus, sekibanIconGObj[0]);
             off <= offsetof(::gamecore::BossStatus, sekibanIconGObj[1]); off += 4u)
            if (taIconOfRow(rows + static_cast<std::uint32_t>(i) * std::uint32_t{sizeof(::gamecore::BossStatus)},
                            off) == icon)
                return i;
    return -1;
}

// Boss Rush probes (ui/boss_rush_backend.h):
//   AOM_BR_START=normal|hard|coop|coophard  the run starts from the title list, as its Extras choice starts it
//                              (coop: the co-op session begun first; its join screen is the UI's, AOM_BR_UI=coop)
//   AOM_BR_KILL_AFTER=<n>      n frames after each fight's clock starts, the colossus is killed (SCRBossDebugDeath)
//   AOM_BR_HURT_TO=<hp>        with it, Wander's life is set to hp just before each kill
//   AOM_BR_FROM=<k>            with AOM_BR_START, the run's first fight is the k-th colossus (earlier ones count
//                              as defeated, with no time)
//   AOM_BR_UI=records          through the pad to Extras' Records, both pages (Right / Left) of each of its tabs
//                              (R1), and Back
//   AOM_BR_UI_SHOT=<prefix>    with it, each step held 60 frames and shot: <prefix>_list_video.png (the list's
//                              first row), _list_records.png, _page_normal.png and _page_normal_2.png (its second page),
//                              the same for _page_hard, _page_coop, _page_coop_hard and _page_rush, the page's fade:
//                              _open_6.png, _close_6.png. With AOM_BR_UI=normal|hard|coop: _chooser.png, the mode
//                              choice on its mode before Cross
//   AOM_BR_DIE_AT=<k>          in the k-th colossus's fight, 120 frames after its clock starts, a game over
//                              (gameflowGameOver, as the co-op bleed-out raises it)
//   AOM_BR_SHOT=<prefix>,<every>,<max>  from each kill to 900 frames into the next fight, a shot every <every>
//                              frames (at most <max>): <prefix>_<n>.png, each logged with its phase
//   AOM_BR_PIC_SHOT=<prefix>   shots of the image before each fight (<prefix>_pic<k>_<frame>.png, frames 6, 21, 42,
//                              70), of the kill card and the last kill's table (<prefix>_pop<k>_<frame>.png, frames
//                              6, 60), of the results over the game-over menu (<prefix>_gameover<k>_<frame>.png,
//                              frames 6, 60, 200, 300, 330, 420), every 30th frame of the way back to the title
//                              (<prefix>_back_<n>.png) and of the result at the title (<prefix>_result_<frame>.png,
//                              frames 6, 40)
//   AOM_BR_GAMEOVER=<f>:<button>[,...]  on the game-over screen, the button (cross, circle, up, down, left, right,
//                              start) pressed f frames after the run's results first show there, each time
//   AOM_BR_FIGHT_PAD=<f>:<button>[,...]  in each fight, the button pressed f frames after its clock starts
//   AOM_BR_TRACE=<every>       over the same span, a line every <every> frames: gameflow state, screen fade,
//                              demo bar, now-loading effect, game mode, pause word
//   AOM_BR_SKIP_RESULTS=<n>    Cross n frames after each kill's results popup opens
//   AOM_BR_DOWN=<k>:<p>:<n>[,...]  in the k-th colossus's fight, n frames after its clock starts, player p's life is
//                              set to 0 in its own context (a co-op down, as AOM_COOP_DOWN_AT makes one)
//   AOM_BR_WOUND_TO=<hp>       60 frames into each fight's clock, life set to hp; then the life and the regeneration
//                              timer logged every 120 frames, and any rise of the life
inline void bossRushShotTick() {
    namespace R = ::gamecore::bossRush;
    if (static const char* const pic = std::getenv("AOM_BR_PIC_SHOT"); pic != nullptr) {
        const int pf = R::pictureFrames(), rf = R::resultsFrames(), gf = R::gameOverFrames();
        if (gf == 6 || gf == 60 || gf == 200 || gf == 300 || gf == 330 || gf == 420) {
            char path[600];
            std::snprintf(path, sizeof(path), "%s_gameover%d_%03d.png", pic, R::run().target + 1, gf);
            bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
            SDL_Log("[boss-rush] AOM_BR_PIC_SHOT %s", path);
        }
        const bool picShot = pf == 6 || pf == 21 || pf == 42 || pf == 70, popShot = rf == 6 || rf == 60;
        if (picShot || popShot) {
            char path[600];
            std::snprintf(path, sizeof(path), "%s_%s%d_%03d.png", pic, picShot ? "pic" : "pop", R::run().target + 1,
                          picShot ? pf : rf);
            bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
            SDL_Log("[boss-rush] AOM_BR_PIC_SHOT %s", path);
        }
        // The way back from a run's end: a shot every 30 frames from the game over's Quit or the table's close until
        // 300 frames after the title list is up (no opening between).
        static int back = -1, idleFor = 0;
        const R::Phase ph = R::run().phase;
        const int st = R::gameflowState();
        const bool leaving = ph == R::Phase::Leaving || (ph == R::Phase::Dying && !R::run().result.pending);
        if (leaving && back < 0)
            back = 0, idleFor = 0;
        if (back >= 0) {
            if (ph == R::Phase::Idle && ++idleFor > 300)
                back = -1;
            else if (back++ % 30 == 0) {
                char path[600];
                std::snprintf(path, sizeof(path), "%s_back_%04d.png", pic, back - 1);
                bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
                SDL_Log("[boss-rush] AOM_BR_PIC_SHOT %s (%s, state %d)", path, R::phaseName(ph), st);
            }
        }
        if (const int tf = ::gamecore::titleBossRushResultFrames(); tf == 6 || tf == 40) {
            char path[600];
            std::snprintf(path, sizeof(path), "%s_result_%03d.png", pic, tf);
            bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
            SDL_Log("[boss-rush] AOM_BR_PIC_SHOT %s", path);
        }
    }
    static int every = -1, maxShots = 0, taken = 0;
    static char prefix[512] = {};
    static long n = 0;
    if (every == -1) {
        every = 0;
        if (const char* e = std::getenv("AOM_BR_SHOT"))
            if (std::sscanf(e, "%511[^,],%d,%d", prefix, &every, &maxShots) != 3)
                every = 0;
    }
    const R::Run& r = R::run();
    const bool on =
        r.phase == R::Phase::Killed || r.phase == R::Phase::Jumping || (r.phase == R::Phase::Fight && r.frames < 900);
    static int traceEvery = -1;
    static long traceN = 0;
    if (traceEvery == -1)
        traceEvery = std::getenv("AOM_BR_TRACE") ? std::max(1, std::atoi(std::getenv("AOM_BR_TRACE"))) : 0;
    if (traceEvery > 0 && on && traceN++ % traceEvery == 0)
        SDL_Log("[boss-rush] trace %s colossus %d frame %d: state %d fade %.3f demo bar %.3f loading id %d st %d "
                "game mode %d pause %d",
                R::phaseName(r.phase), r.target + 1, r.frames, R::gameflowState(), screenFadeValue(),
                demoBarFadeValue(), pgCell(cell::gamecore::nowLoadingId), pgCell(cell::gamecore::nowLoadingState),
                pgCell(cell::gamecore::__gameMode),
                pgCell(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->pauseGame))));
    if (every <= 0 || taken >= maxShots || !on)
        return;
    if (n++ % every != 0)
        return;
    char path[600];
    std::snprintf(path, sizeof(path), "%s_%03d.png", prefix, taken++);
    bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
    SDL_Log("[boss-rush] AOM_BR_SHOT %s: %s, colossus %d, frame %d of the phase, gameflow state %d", path,
            R::phaseName(r.phase), r.target + 1, r.frames, R::gameflowState());
}

// A probe's "<f>:<button>[,...]" list in the environment variable var: the button pressed when the counter is f.
inline void bossRushPadAt(const char* var, long counter) {
    const char* const g = ::kernel::platform::hostGetEnv(var);
    for (const char* q = g != nullptr ? g : ""; *q != '\0';) {
        long at = 0;
        int used = 0;
        char button[16] = {};
        if (std::sscanf(q, "%ld:%15[a-z]%n", &at, button, &used) != 2)
            break;
        if (at == counter) {
            const std::string b = button;
            padInjectBits() = b == "circle"  ? ::kernel::PadButton::CIRCLE
                              : b == "up"    ? ::kernel::PadButton::UP
                              : b == "down"  ? ::kernel::PadButton::DOWN
                              : b == "left"  ? ::kernel::PadButton::LEFT
                              : b == "right" ? ::kernel::PadButton::RIGHT
                              : b == "start" ? ::kernel::PadButton::START
                                             : ::kernel::PadButton::CROSS;
            padInjectTicks() = 3;
            SDL_Log("[boss-rush] %s: %s at frame %ld", var, button, at);
        }
        q += used;
        if (*q == ',')
            ++q;
    }
}

inline void bossRushProbeTick() {
    bossRushShotTick();
    // AOM_BR_SKIP_RESULTS=<n>: Cross n frames after each results popup opens (its skip).
    static const long skipAt = std::getenv("AOM_BR_SKIP_RESULTS") ? std::atol(std::getenv("AOM_BR_SKIP_RESULTS")) : -1;
    if (skipAt > 0 && ::gamecore::bossRush::resultsFrames() == skipAt) {
        padInjectBits() = ::kernel::PadButton::CROSS;
        padInjectTicks() = 3;
        SDL_Log("[boss-rush] AOM_BR_SKIP_RESULTS: Cross at results frame %ld", skipAt);
    }
    namespace R = ::gamecore::bossRush;
    if (R::gameOverFrames() >= 0)
        bossRushPadAt("AOM_BR_GAMEOVER", R::gameOverFrames());
    static int mode = -2;
    static long killAfter = -1, dieAt = -1, running = 0;
    static float hurtTo = 0.0f;
    if (mode == -2) {
        if (const char* h = std::getenv("AOM_BR_HURT_TO"))
            hurtTo = static_cast<float>(std::atof(h));
        const char* s = std::getenv("AOM_BR_START");
        mode = !s                                   ? -1
               : SDL_strcasecmp(s, "hard") == 0     ? 1
               : SDL_strcasecmp(s, "coop") == 0     ? 2
               : SDL_strcasecmp(s, "coophard") == 0 ? 3
                                                    : 0;
        if (const char* k = std::getenv("AOM_BR_KILL_AFTER"))
            killAfter = std::atol(k);
        if (const char* d = std::getenv("AOM_BR_DIE_AT"))
            dieAt = std::atol(d);
    }
    R::Run& r = R::run();
    static long titleUp = 0;  // frames the title list has been up and taking the pad
    static unsigned drawnWas = 0;
    const unsigned drawn = ::gamecore::titleRecords::state().drawFrames;
    const bool titleRunning = drawn != drawnWas;
    drawnWas = drawn;
    if (titleRunning && pgCell(cell::gamecore::titleMenuOpen) == 1 && pgCell(cell::gamecore::titlePadOn) == 1 &&
        pgCell(cell::gamecore::titleBonusState) == 0)
        ++titleUp;
    else
        titleUp = 0;
    static long probeFrames = 0;
    if (mode >= 0 && ++probeFrames % 300 == 0)
        SDL_Log("[boss-rush] probe: title drawn %u running %d open %d pad %d bonus %d", drawn, titleRunning ? 1 : 0,
                pgCell(cell::gamecore::titleMenuOpen), pgCell(cell::gamecore::titlePadOn),
                pgCell(cell::gamecore::titleBonusState));
    if (mode >= 0 && r.phase == R::Phase::Idle && titleUp > 20) {
        SDL_Log("[boss-rush] AOM_BR_START %s", R::modeName(mode));
        ::gamecore::achievements::taint("AOM_BR_START");
        if (R::isCoop(mode))
            ::gamecore::aom_coopSessionBegin(false);
        ::gamecore::aom_bossRushStart(mode);
        mode = -1;
        if (const char* f = std::getenv("AOM_BR_FROM"); f && std::atoi(f) > 1 && std::atoi(f) <= 16) {
            r.firstRow = std::atoi(f) - 1;
            r.defeated = r.firstRow;  // the run counts as complete when it reaches the last colossus's kill
            SDL_Log("[boss-rush] AOM_BR_FROM %d: the run starts at colossus %d", std::atoi(f), r.firstRow + 1);
        }
    }
    // AOM_BR_UI=normal|hard|coop: the same start through the pad, as a player makes it: Down to Extras
    // (the title row whose decide is title_bonus), Cross, Up to Boss Rush (the bonus list's last slot), Cross,
    // Down once for Hard or twice for Co-op, Cross.
    static int ui = -2;
    static long uiWait = 0;
    static bool modeSet = false, uiDone = false;
    if (ui == -2) {
        const char* u = std::getenv("AOM_BR_UI");
        ui = !u                                   ? -1
             : SDL_strcasecmp(u, "hard") == 0     ? 1
             : SDL_strcasecmp(u, "records") == 0  ? 2
             : SDL_strcasecmp(u, "coop") == 0     ? 3
             : SDL_strcasecmp(u, "coophard") == 0 ? 4
                                                  : 0;
    }
    static int pageStep = 0;
    static const char* const shotPrefix = std::getenv("AOM_BR_UI_SHOT");
    static int shotWait = 0;
    // With AOM_BR_UI_SHOT, a step waits 60 frames, shot at the 50th; true once it may go on.
    auto shotStep = [&](const char* name, bool anyUi = false) {
        if (shotPrefix == nullptr || (ui != 2 && !anyUi))
            return true;
        if (++shotWait == 50) {
            char path[600];
            std::snprintf(path, sizeof(path), "%s_%s.png", shotPrefix, name);
            bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
            SDL_Log("[boss-rush] AOM_BR_UI_SHOT: %s", path);
        }
        if (shotWait < 60)
            return false;
        shotWait = 0;
        return true;
    };
    static bool shotVideo = false, shotRecords = false;
    // With it, the page's fade is shot too: _open_<n> n frames into its opening, _close_<n> into its close.
    if (shotPrefix != nullptr && ui == 2) {
        static int openFrames = -1, closeFrames = -1;
        const ::gamecore::records::Page& pg = ::gamecore::records::page();
        openFrames = !pg.open ? -1 : openFrames + 1;
        closeFrames = !pg.open || pg.closeAt < 0.0f ? -1 : closeFrames + 1;
        auto shoot = [](const char* what, int n) {
            char path[600];
            std::snprintf(path, sizeof(path), "%s_%s_%d.png", shotPrefix, what, n);
            bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
            SDL_Log("[boss-rush] AOM_BR_UI_SHOT: %s", path);
        };
        if (openFrames == 6)
            shoot("open", openFrames);
        if (closeFrames == 6)
            shoot("close", closeFrames);
    }
    if (ui >= 0 && !uiDone && r.phase == R::Phase::Idle && padInjectTicks() == 0 &&
        (++uiWait > 12 || (shotPrefix != nullptr && shotWait > 0))) {
        namespace T = ::gamecore::titleRecords;
        namespace C = ::gamecore::titleCoop;
        namespace nr = ::kernel::name_registry;
        const int bonus = pgCell(cell::gamecore::titleBonusState);
        const T::State& ts = T::state();
        std::uint16_t press = 0;
        const char* what = nullptr;
        if (bonus == 0 && titleUp > 20) {
            const std::uint32_t cls =
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(ts.self)));
            const std::uint32_t layer = C::listLayer(cls);
            const C::Rows rows = C::rowsOf(layer);
            const int at = C::menuRow(rows, layer);
            const bool onBonus =
                at < rows.n && nr::functionOf(wbRd32(wbRd32(rows.entry[at]) + 0x5Cu)) == nr::fn::gamecore::title_bonus;
            static bool rowsLogged = false;
            if (!rowsLogged) {
                rowsLogged = true;
                for (int k = 0; k < rows.n; ++k) {
                    const std::int32_t f = nr::functionOf(wbRd32(wbRd32(rows.entry[k]) + 0x5Cu));
                    SDL_Log("[boss-rush] AOM_BR_UI: title row %d id %d decide %s%s", k, rows.id[k],
                            f >= 0 ? nr::functionLabel(static_cast<std::uint32_t>(f)).c_str() : "?",
                            f == nr::fn::gamecore::title_bonus ? " (title_bonus)" : "");
                }
            }
            SDL_Log("[boss-rush] AOM_BR_UI: menu row %d of %d", at, rows.n);
            press = onBonus ? ::kernel::PadButton::CROSS : ::kernel::PadButton::DOWN;
            what = onBonus ? "cross (Extras)" : "down";
        } else if (ui == 2 && ::gamecore::recordsIsOpen()) {
            // The Records page, once it has opened: each step shot, then its press.
            if (!::gamecore::recordsReady())
                return;
            namespace PB = ::kernel::PadButton;
            struct Step {
                const char* shot;
                std::uint16_t press;
                const char* what;
            };
            static const Step kSteps[] = {{"page_normal", PB::RIGHT, "right (page 2)"},
                                          {"page_normal_2", PB::R1, "r1 (Hard tab)"},
                                          {"page_hard_2", PB::LEFT, "left (page 1)"},
                                          {"page_hard", PB::R1, "r1 (Co-op tab)"},
                                          {"page_coop", PB::RIGHT, "right (page 2)"},
                                          {"page_coop_2", PB::R1, "r1 (Co-op Hard tab)"},
                                          {"page_coop_hard_2", PB::LEFT, "left (page 1)"},
                                          {"page_coop_hard", PB::R1, "r1 (Boss Rush tab)"},
                                          {"page_rush", PB::RIGHT, "right (page 2)"},
                                          {"page_rush_2", PB::TRIANGLE | PB::CIRCLE, "back (leave the page)"}};
            const Step& step = kSteps[pageStep];
            if (!shotStep(step.shot))
                return;
            press = step.press, what = step.what;
            uiDone = ++pageStep == static_cast<int>(std::size(kSteps));
        } else if (bonus == 1 && !ts.chooser && ts.rows.n > 0) {
            const int want = ui == 2 ? ts.rows.n : ts.rows.n + T::hostRows().n - 1;  // Records, or Boss Rush
            const bool onIt = ts.selected && ts.sel == want &&
                              (ui == 2 || T::hostRows().kind[T::hostRows().n - 1] == T::Host::BossRush);
            if (!shotVideo) {
                if (!shotStep("list_video"))
                    return;
                shotVideo = true;
            }
            if (onIt && !shotRecords) {
                if (!shotStep("list_records"))
                    return;
                shotRecords = true;
            }
            press = onIt ? ::kernel::PadButton::CROSS : ::kernel::PadButton::UP;
            what = onIt ? (ui == 2 ? "cross (Records)" : "cross (Boss Rush)") : "up";
        } else if (ts.chooser && (ts.chooserT < ::gamecore::records::kPopIn || ts.chooserClose >= 0.0f)) {
            // The choice is still fading in (or out): it takes no press yet.
        } else if (ts.chooser && (ui == 1 || ui >= 3) && ts.mode != (ui == 1 ? 1 : ui - 1) && !modeSet) {
            press = ::kernel::PadButton::DOWN, what = "down (next mode)";
            modeSet = ts.mode + 1 == (ui == 1 ? 1 : ui - 1);
        } else if (ts.chooser) {
            if (!shotStep("chooser", true))
                return;
            press = ::kernel::PadButton::CROSS, what = "cross (start)";
            uiDone = true;
        }
        if (press != 0) {
            padInjectBits() = press;
            // The title menus move once per frame held; the host pages read a press that lasts past the pad tick.
            padInjectTicks() = (ts.chooser || ::gamecore::recordsIsOpen()) ? 3 : 1;
            uiWait = 0;
            SDL_Log("[boss-rush] AOM_BR_UI: %s (bonus state %d, chooser %d, host slot %d)", what, bonus,
                    ts.chooser ? 1 : 0, ts.selected ? ts.sel : -1);
        }
    }
    // With either start, a finished run's way back is hurried as a player would: Start every 90 frames through
    // the title's opening until the title list is up again (its result shown, then closed with Cross).
    static long backFrames = 0;
    if ((ui >= 0 || ::kernel::platform::hostGetEnv("AOM_BR_START")) && padInjectTicks() == 0) {
        const int st = R::gameflowState();
        const bool leaving = r.phase == R::Phase::Leaving || (r.phase == R::Phase::Dying && st != 1 && st != 2) ||
                             (r.phase == R::Phase::Idle && r.result.pending);
        if (leaving && titleUp == 0 && ++backFrames % 90 == 0) {
            padInjectBits() = ::kernel::PadButton::START;
            padInjectTicks() = 3;
            SDL_Log("[boss-rush] probe: Start (back to the title list)");
        } else if (::gamecore::titleRecords::state().result && titleUp > 30 && ++backFrames % 60 == 0) {
            padInjectBits() = ::kernel::PadButton::CROSS;
            padInjectTicks() = 3;
            SDL_Log("[boss-rush] probe: Cross (close the result)");
        }
    }
    if (r.phase != R::Phase::Fight || !r.running) {
        running = 0;
        return;
    }
    ++running;
    bossRushPadAt("AOM_BR_FIGHT_PAD", running);
    // AOM_BR_LIMIT_TO=<s>: the Time Attack limit cut to s seconds once its timer runs (time over sooner).
    static const float limitTo =
        std::getenv("AOM_BR_LIMIT_TO") ? static_cast<float>(std::atof(std::getenv("AOM_BR_LIMIT_TO"))) : 0.0f;
    if (limitTo > 0.0f && running == 1) {
        g_TimeAttack()->timeLimit = limitTo;
        SDL_Log("[boss-rush] AOM_BR_LIMIT_TO: time attack limit set to %.1f s", limitTo);
    }
    namespace B = ::manager::boss_panel_detail;
    if (const char* d = ::kernel::platform::hostGetEnv("AOM_BR_DOWN")) {
        for (const char* q = d; *q != '\0';) {
            int k = 0, who = 0, at = 0, used = 0;
            if (std::sscanf(q, "%d:%d:%d%n", &k, &who, &at, &used) != 3)
                break;
            if (k == r.target + 1 && at == running)
                ::gamecore::coopForEachPlayer([who](int p) {
                    if (p + 1 != who)
                        return;
                    SDL_Log("[boss-rush] AOM_BR_DOWN: player %d life %.1f -> 0", p + 1, ::gamecore::getPlayerHp());
                    ::gamecore::setPlayerHp(0.0f);
                });
            q += used;
            if (*q == ',')
                ++q;
        }
    }
    // AOM_BR_WOUND_TO=<hp>: 60 frames after each fight's clock starts, player 1's life is set to hp; from then on, a
    // line every 120 frames with the life and the natural regeneration's state (damage timer against its delay).
    static const float woundTo =
        std::getenv("AOM_BR_WOUND_TO") ? static_cast<float>(std::atof(std::getenv("AOM_BR_WOUND_TO"))) : 0.0f;
    static float hpWas = 0.0f;
    if (woundTo > 0.0f && running == 60) {
        ::gamecore::setPlayerHp(woundTo);
        hpWas = ::gamecore::getPlayerHp();
        SDL_Log("[boss-rush] AOM_BR_WOUND_TO: colossus %d, hp set to %.1f / %.1f", r.target + 1, hpWas,
                ::gamecore::getPlayerMaxHp());
    } else if (woundTo > 0.0f && running > 60) {
        const float hp = ::gamecore::getPlayerHp();
        if (hp > hpWas + 0.001f)
            SDL_Log("[boss-rush] hp rose at colossus %d frame %ld: %.2f -> %.2f", r.target + 1, running, hpWas, hp);
        hpWas = hp;
        if (running % 120 == 0)
            if (const std::uint32_t obj = playerObj(); obj != 0) {
                const auto* w = static_cast<const ::gamecore::PlayerWork*>(
                    ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)));
                const std::uint32_t pd = w != nullptr ? w->editWorkInitData.addr : 0u;
                SDL_Log(
                    "[boss-rush] hp colossus %d frame %ld: %.2f / %.2f, damage timer %.2f, regen delay %.2f "
                    "rate %.2f",
                    r.target + 1, running, hp, ::gamecore::getPlayerMaxHp(), w != nullptr ? w->damageTimer : -1.0f,
                    pd != 0 ? ::kernel::ps2mem::ps2ptr<::gamecore::PlayerEditWorkInitData>(pd)->hpRegenDelay : -1.0f,
                    pd != 0 ? ::kernel::ps2mem::ps2ptr<::gamecore::PlayerEditWorkInitData>(pd)->hpRegenRate : -1.0f);
            }
    }
    if (dieAt > 0 && r.target + 1 == dieAt && running == 120) {
        SDL_Log("[boss-rush] AOM_BR_DIE_AT %ld: gameflowGameOver", dieAt);
        ::gamecore::gameflowGameOver();
    } else if (killAfter > 0 && running == killAfter) {
        if (hurtTo > 0.0f) {
            ::gamecore::setPlayerHp(hurtTo);
            SDL_Log("[boss-rush] AOM_BR_HURT_TO: hp set to %.1f", ::gamecore::getPlayerHp());
        }
        const B::State s = B::read();
        SDL_Log("[boss-rush] AOM_BR_KILL_AFTER %ld: SCRBossDebugDeath(0x%08x) life %.2f canKill %d", killAfter, s.obj,
                s.life, B::canKill(s) ? 1 : 0);
        B::kill(s);
    } else if (killAfter > 0 && running > killAfter && (running - killAfter) % 300 == 0) {
        const B::State s = B::read();
        SDL_Log("[boss-rush] kill retry at +%ld: obj 0x%08x life %.2f canKill %d", running, s.obj, s.life,
                B::canKill(s) ? 1 : 0);
        B::kill(s);
    }
}

// AOM_TA_START=<tick>:<row>[:<kaisou>[:<menu>]]: from that tick, once st_gameflow is in its gameplay loop outside a
// demo (where the pray can happen; elsewhere the jump's state 6 is lost and the timer runs with no limit), a time attack
// of boss row <row> starts as the idol's pray and the Time Attack menu's Yes start it: the cells time_attack_search
// writes for that row (kaisou 1: Reminiscence Mode), then time_attack_start. Shows a co-op time attack without a
// cleared save. menu 1: time_attack_begin instead, the pray's own signal, so the start question (TIME_ATTACK_IN, or
// REPLAY_IN with kaisou 1) asks first; its def is only resident where the game would ask it.
inline void taStartTick() {
    static long at = -2, row = 0, kaisou = 0, menu = 0, frames = 0;
    if (at == -2) {
        const char* e = std::getenv("AOM_TA_START");
        at = -1;
        if (e != nullptr && std::sscanf(e, "%ld:%ld:%ld:%ld", &at, &row, &kaisou, &menu) < 2)
            at = -1;
    }
    if (at < 0 || ++frames < at)
        return;
    ::gamecore::achievements::taint("AOM_TA_START");
    const std::uint32_t rows = bossSheetRows();
    if (pgCell(cell::gamecore::gameflowState) != 0 || !sceneStartable() || rows == 0 || row < 0 ||
        row >= bossSheetCount() || playerObj() == 0)
        return;
    at = -1;
    const std::uint32_t r = rows + static_cast<std::uint32_t>(row) * std::uint32_t{sizeof(::gamecore::BossStatus)};
    ::gamecore::gTimeAttackSekibanBossIdx = static_cast<std::int32_t>(row);
    ::gamecore::timeAttackKaisouSelect = static_cast<std::int32_t>(kaisou);
    reinterpret_cast<std::uint32_t&>(timeAttackBossStatus()) = r;
    ::gamecore::gTimeAttackBestTimeBossIdx = static_cast<std::int32_t>(row);
    ::gamecore::timeAttackBestTime = ::gamecore::getBossIndexTimeAttackBestTime(static_cast<std::int32_t>(row));
    gameflowStartMenuKaisou() = static_cast<std::int32_t>(kaisou);
    SDL_Log("[ta-log] AOM_TA_START: time attack of boss row %ld (0x%08x) at tick %ld, best %.2f%s", row, r, frames,
            ::gamecore::timeAttackBestTime, menu ? ", start question first" : "");
    if (menu)
        ::gamecore::time_attack_begin();
    else
        ::gamecore::time_attack_start();
}

// AOM_ACH_GRANT=<pad tick>:<key>[,<pad tick>:<key>...]: a debug grant of that achievement at that tick, for a capture
// of the popup and the page. Needs AOM_SETTINGS_FILE in a hidden run (the store's guard).
inline void achievementGrantTick() {
    static const std::string env = [] {
        const char* e = std::getenv("AOM_ACH_GRANT");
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
        const std::string key = env.substr(colon + 1, end - colon - 1);
        namespace ach = ::gamecore::achievements;
        for (int i = 0; i < ach::kCount; ++i)
            if (key == ach::kTable[i].key)
                ach::debugGrant(i);
        pos = end + 1;
    }
}

// AOM_BOSS_KILL_AT=<n>: at the n-th frame of this tick, the live colossus is killed through SCRBossDebugDeath, as
// the Warp / Boss panel's Kill (reaching a colossus's death cutscene in a scripted run).
inline void bossKillAtTick() {
    static long at = -2, frames = 0;
    if (at == -2) {
        const char* e = std::getenv("AOM_BOSS_KILL_AT");
        at = e ? std::atol(e) : -1;
    }
    if (at < 0 || ++frames != at)
        return;
    namespace B = ::manager::boss_panel_detail;
    const B::State s = B::read();
    SDL_Log("[boss-kill] AOM_BOSS_KILL_AT %ld: SCRBossDebugDeath(0x%08x) life %.2f canKill %d", at, s.obj, s.life,
            B::canKill(s) ? 1 : 0);
    B::kill(s);
}

inline void postGameTick() {
    achievementGrantTick();
    taStartTick();
    bossRushProbeTick();
    postGameForceTick();
    taLogTick();
    taKillTick();
    bossKillAtTick();
    taIdolTick();
}

// Game menu rows: the three forces, on for this session only (no setting is saved).
inline void drawPostGameUnlockMenu() {
#if HAS_IMGUI
    PostGameForce& f = postGameForce();
    ImGui::TextDisabled("Post-game unlocks (PC debug, this session)");
    ImGuiDrv::MenuItem("Force card game-clear (Hard New Game)", nullptr, &f.title);
    ImGuiDrv::MenuItem("Force clear count >= 1", nullptr, &f.clear);
    ImGuiDrv::MenuItem("Force both time attacks complete", nullptr, &f.ta);
    ImGui::Separator();
    namespace ach = ::gamecore::achievements;
    ImGui::TextDisabled("Achievements (PC debug)");
    static int s_grant = 0;
    ImGuiDrv::SetNextItemWidth(170);
    ImGui::SliderInt("##achievement", &s_grant, 0, ach::kCount - 1, ach::kTable[s_grant].key);
    ImGui::SameLine();
    if (ImGui::SmallButton("Grant"))
        ach::debugGrant(s_grant);
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset all"))
        ach::debugResetAll();
#endif
}

}  // namespace aom::dbg
#endif

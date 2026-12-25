#pragma once
// Achievements' triggers that read the game (PC extra, setting achievements):
// colossus kills, clears, the state polls and the save points.
#include <cstdint>
#include "../save/save_point_struct.h"
#include <string>

#include "../../kernel/io/nico_overlay_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "achievements_backend.h"
#include "boss_rush_backend.h"
#include "memory_card_work_struct.h"

namespace gamecore {

inline bool nico_checkTreeAllFruitsAlreadyTaken(int treeId);  // nico/fruits_flags.h
inline std::int32_t _gameFlagChk(uint32_t id);                // gamestat/game_flags.h
inline int _omakeGetFlagChk(uint32_t flag);                   // gamestat/game_flags.h
inline std::string coopCharacter(int player);                 // link/bridges/coop_character.h
inline bool& coopMixedCharacters();                           // same
inline bool aom_skinsEverySkinEarned();                       // link/bridges/agro_coat.h

namespace achievements {

// Mono in play: player 1's character, or player 2's when it plays from its own pack. Any other P2 is P1's character.
// Name invented: not in the binary
inline bool playingAsMono() {
    return ::kernel::nicoOverlay().character == "mono" || (coopMixedCharacters() && coopCharacter(1) == "mono");
}

// The story's play: neither Time Attack nor Boss Rush.
// Name invented: not in the binary
inline bool storyMode() {
    return ::gstatTimeAttackMode() == 0 && !aom_bossRushRunning();
}

// The last save-point baseline, the flags of the state a load or New Game brought in, and whether that state already
// had all 25 (bit n: the point of flag n + 1).
struct SaveBaseline {
    std::uint32_t flags = 0;
    bool complete = false;
};
inline SaveBaseline& saveBaseline() {
    static SaveBaseline b;
    return b;
}

constexpr int kSavePoints = 25;
constexpr std::uint32_t kAllSavePoints = (1u << kSavePoints) - 1u;

// The ending sets flag 1 itself, so that point counts only from a save recorded there; the rest count as soon as a save
// held their flag.
// Name invented: not in the binary
inline bool allSavePoints(std::uint32_t flags, std::uint32_t recorded) {
    return ((flags & ~1u) | recorded) == kAllSavePoints;
}

// One state's false-to-true change during play is what earns it: a silent baseline after a New Game, a load and
// a Time Attack or Boss Rush.
enum State : std::uint32_t {
    kStNormalItems = 1u << 0,
    kStHardItems = 1u << 1,
    kStAllFruit = 1u << 2,
    kStMaxHp = 1u << 3,
    kStMaxGrip = 1u << 4,
    kStEverySkin = 1u << 5,
};

struct Poll {
    bool owed = true;   // a baseline is due at the next settled frame of play
    bool fresh = true;  // ... and it also renews the save-point baseline (a New Game or a load)
    int settle = 0;     // consecutive frames of play since the last that was not
    std::uint32_t prev = 0;
};
inline Poll& poll() {
    static Poll p;
    return p;
}

// HOST CHOICE: frames of unbroken play before a baseline is read, past any restore still running behind the loading
// screen.
constexpr int kBaselineSettleFrames = 30;

constexpr float kCapMaxHp = 570.0f, kCapMaxGrip = 700.0f;

inline std::uint32_t states() {
    static constexpr int kNormalItems[8] = {19, 6, 2, 27, 26, 3, 7, 18};
    static constexpr int kHardItems[8] = {20, 22, 26, 5, 27, 1, 24, 23};
    const auto all = [](const int (&ids)[8]) {
        for (const int id : ids)
            if (_omakeGetFlagChk(static_cast<std::uint32_t>(id)) == 0)
                return false;
        return true;
    };
    std::uint32_t s = 0;
    if (all(kNormalItems))
        s |= kStNormalItems;
    if (all(kHardItems))
        s |= kStHardItems;
    if (!::kernel::platform::coopOn()) {
        bool fruit = true;
        for (int tree = 2; tree <= 34 && fruit; ++tree)
            fruit = nico_checkTreeAllFruitsAlreadyTaken(tree);
        if (fruit)
            s |= kStAllFruit;
    }
    if (getPlayerMaxHp() >= kCapMaxHp)
        s |= kStMaxHp;
    if (getPlayerMaxGrip() >= kCapMaxGrip)
        s |= kStMaxGrip;
    if (aom_skinsEverySkinEarned())
        s |= kStEverySkin;
    return s;
}

// A New Game, a load or a Time Attack's end: the next play's state is what it brought in, not what it earned.
// Name invented: not in the binary
inline void owePollBaseline(bool fresh) {
    Poll& p = poll();
    p.owed = true;
    p.fresh = p.fresh || fresh;
    p.settle = 0;
}

inline std::uint32_t saveFlagsNow() {
    std::uint32_t f = 0;
    for (int flag = 1; flag <= kSavePoints; ++flag)
        if (_gameFlagChk(static_cast<std::uint32_t>(flag)) != 0)
            f |= 1u << (flag - 1);
    return f;
}

inline void pollTick() {
    Poll& p = poll();
    if (!storyMode()) {
        owePollBaseline(false);
        return;
    }
    if (titleMenuOpen() != 0 || ::gameflowState() != 0 || !bossRush::playerPresent() || !bossRush::stageIdle() ||
        ::kernel::platform::coop::activePlayer() != 0) {
        p.settle = 0;
        return;
    }
    if (p.owed) {
        if (records::playHeld() || ++p.settle < kBaselineSettleFrames)
            return;
        p.prev = states();
        p.owed = false;
        if (p.fresh) {
            SaveBaseline& b = saveBaseline();
            b.flags = saveFlagsNow();
            b.complete = allSavePoints(b.flags, store().savePoints);
            p.fresh = false;
        }
        SDL_Log("[achievements] baseline: states 0x%x, save flags 0x%x", p.prev, saveBaseline().flags);
        return;
    }
    const std::uint32_t now = states();
    const std::uint32_t rose = now & ~p.prev;
    p.prev = now;
    if (rose & kStNormalItems)
        unlock(kTimeWellSpent);
    if (rose & kStHardItems)
        unlock(kTimeRaider);
    if (rose & kStAllFruit)
        unlock(kHarvestSeason);
    if (rose & kStMaxHp)
        unlock(kUnbending);
    if (rose & kStMaxGrip)
        unlock(kIronGrip);
    if (rose & kStEverySkin)
        unlock(kEverySkin);
}

// gameClearCnt rises once per ending, in st_gameflow's state 4; a load or a New Game moves it outside that state.
inline void clearTick() {
    static std::int32_t was = 0;
    const std::int32_t now = gameClearCnt();
    const bool rose = ::gameflowState() == 4 && now > was;
    was = now;
    if (!rose)
        return;
    SDL_Log("[achievements] clear: count %d, hard %d, co-op session %d, Mono kills 0x%04x", now, getGameHardMode(),
            ::kernel::platform::coopSession() ? 1 : 0, monoKills());
    unlock(getGameHardMode() != 0 ? kHarderThanBefore : kPromiseKept);
    if (::kernel::platform::coopSession())
        unlock(kTwoTravellers);
    if (monoKills() == kAllMonoKills)
        unlock(kHerOwnJourney);
    monoKills() = 0;
}

}  // namespace achievements

// st_boss_dead's last decision (aom_bossRushAfterKill), the kill recorded: every kill, Time Attack and Boss Rush
// included.
// Name invented: not in the binary
inline void aom_achievementsColossusKilled() {
    namespace ach = achievements;
    if (!ach::recording())
        return;
    const int row = bossRush::rowOf(deadBoss());
    if (row < 0 || row > ach::kMalus - ach::kValus)
        return;
    const bool mono = ach::playingAsMono();
    if (mono)
        ach::unlock(ach::kNoWayICanLose);
    if (!ach::storyMode())
        return;
    ach::unlock(ach::kValus + row);
    if (mono && !ach::tainted())
        ach::monoKills() |= 1u << row;
    SDL_Log("[achievements] story kill: row %d, as Mono %d, Mono kills 0x%04x", row, mono ? 1 : 0, ach::monoKills());
}

// st_opflow's New Game (aom_bossRushSkipOpening), its state set up; a New Game+ and a Boss Rush's start pass too.
// Name invented: not in the binary
inline void aom_achievementsNewGame() {
    namespace ach = achievements;
    ach::owePollBaseline(true);
    ach::monoKills() = 0;
}

// A card load read a save (result 0).
// Name invented: not in the binary
inline void aom_achievementsLoaded() {
    achievements::owePollBaseline(true);
}

// A card save wrote a save (result 0): the save point the menu was opened from is a real save there. mcWork + 0x700 is
// the menu's save-point record, 0 from the debug tools' save; +4 its flag. The ending's own save (state 4, flag 1)
// does not count: that is the rule for flag 1.
// Name invented: not in the binary
inline void aom_achievementsSaved() {
    namespace ach = achievements;
    if (!ach::recording() || ::gameflowState() == 4 || !ach::storyMode())
        return;
    const std::uint32_t record = ::kernel::ps2mem::ps2ptr<MemoryCardWork>(cell::gamecore::mcWork)->savePointRecord;
    if (record == 0)
        return;
    const int flag = static_cast<int>(::kernel::ps2mem::ps2ptr<const ::gamecore::SavePoint>(record)->gameFlag);
    if (flag < 1 || flag > ach::kSavePoints)
        return;
    ach::load();
    ach::Store& s = ach::store();
    const std::uint32_t bit = 1u << (flag - 1);
    if ((s.savePoints & bit) == 0) {
        s.savePoints |= bit;
        ach::save();
    }
    const ach::SaveBaseline& b = ach::saveBaseline();
    const bool done = ach::allSavePoints(b.flags, s.savePoints);
    SDL_Log("[achievements] real save at flag %d: recorded 0x%x, load flags 0x%x%s", flag, s.savePoints, b.flags,
            done ? (b.complete ? ", already complete at the load" : ", complete") : "");
    if (done && !b.complete)
        ach::unlock(ach::kBeliever);
}

}  // namespace gamecore

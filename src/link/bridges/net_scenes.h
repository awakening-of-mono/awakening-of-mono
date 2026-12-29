#pragma once
// Online co-op (setting online; no PS2 equivalent): a colossus's scenes play for everyone: its entrance, its death and
// the return to the shrine. Each machine plays them itself, with its own player in them, and tells the others when one
// starts, is skipped or ends. The ending stays each machine's own.
//
// An entrance calls the players who have not seen it to the fight, by the game's own jump to a colossus. Who skips a
// scene skips it for all, and nobody stays in one much longer than the first who is through. The return to the shrine
// starts for a player who was away from the fight when it starts for those who were there, and its scene once all have
// answered the save question.
#include <cstdint>

#include "net_colossus.h"

namespace gamecore {
namespace net_scenes {

namespace net = ::kernel::net;
namespace coop = ::kernel::platform::coop;
using ::kernel::ps2mem::ps2ptr;

// kReturn: the way back to the shrine, with its loading and the save question; kShrine: the scene there.
enum Kind : std::uint8_t { kNone = 0, kEntrance = 1, kDeath = 2, kReturn = 3, kShrine = 4 };
enum Phase : std::uint8_t { kStarts = 0, kSkipped = 1, kEnds = 2, kReady = 3 };

struct Scene {
    std::uint8_t kind = kNone;
    std::uint8_t boss = net::kNoBoss;
    friend bool operator==(const Scene&, const Scene&) = default;
};

// HOST CHOICE: how long a player close behind the one who started the fight has to start it too, before the jump.
inline constexpr std::uint32_t kOwnStartMs = 1000;
// HOST CHOICE: how much longer than the first player's a scene may run.
inline constexpr std::uint32_t kLateMs = 5000;
// HOST CHOICE: a call to a fight, or a scene's end, that found no moment to act on in this time is dropped.
inline constexpr std::uint32_t kForgetMs = 60000;
// HOST CHOICE: a player away from a kill goes to the shrine alone when nobody else has gone there by then.
inline constexpr std::uint32_t kShrineWaitMs = 120000;
// HOST CHOICE: how long the scene at the shrine waits for the others' answers to the save question, and at least, so
// that word of their return can arrive.
inline constexpr std::uint32_t kSaveWaitMs = 30000, kSaveWaitLeastMs = 1000;
// HOST CHOICE: the game lets go of play this long at most between a jump and the scene, and between two of its cuts.
inline constexpr std::uint32_t kGapMs = 1000;
// HOST CHOICE: how long after a jump its entrance may take to start.
inline constexpr std::uint32_t kJumpMs = 15000;
inline constexpr std::uint32_t kPressReads = 4, kPressEveryMs = 700;

struct State {
    Scene now;
    int entrance = -1;  // the colossus whose fight started here, until its scene is over
    bool entranceHeld = false;
    std::uint32_t entranceSince = 0;
    bool startWas = false, pausedWas = false, skipTold = false;
    std::uint32_t pressedAt = 0;
    int called = -1;  // the colossus another player's fight started against
    std::uint32_t calledSince = 0;
    Scene over;  // the scene that is over for another player, and from when it is to end here
    std::uint32_t overSince = 0, overFrom = 0;
    Scene last;  // the last scene here
    std::uint32_t lastSince = 0, jumpedAt = 0;
    // By colossus: when the first other player's return to the shrine started, and by bit the network slots that
    // return, and that are through the save question.
    std::uint32_t shrine[16] = {};
    std::uint8_t returns[16] = {}, ready[16] = {};
    std::uint32_t readySince = 0;
};
inline State& state() {
    static State s;
    return s;
}

inline int indexOf(std::uint32_t row) {
    const std::uint32_t sheet = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));
    if (row == 0 || sheet == 0 || sheet == static_cast<std::uint32_t>(DldSysUndefSymbol))
        return -1;
    const std::uint32_t first = ps2ptr<::kernel::SheetHeader>(sheet)->dataAdrs;
    const std::uint32_t i = (row - first) / static_cast<std::uint32_t>(sizeof(BossStatus));
    return row >= first && i < 16 ? static_cast<int>(i) : -1;
}

inline Scene current(State& s, std::uint32_t now) {
    const std::int32_t flow = ::gameflowState();
    const bool scene = (::__gameMode() & 1) != 0;
    if (flow == kGameflowShrineJump)
        if (const int boss = indexOf(static_cast<std::uint32_t>(bossStatGetDeadBoss())); boss >= 0)
            return {static_cast<std::uint8_t>((::jumphokoraFlag() & 3u) == 1u ? kShrine : kReturn),
                    static_cast<std::uint8_t>(boss)};
    // After a jump to the colossus its fight starts before play does.
    if (flow != kGameflowPlay && flow != kGameflowSeamlessRetry) {
        s.entrance = -1;
        return {};
    }
    if (s.entrance >= 0) {
        if (scene) {
            s.entranceHeld = flow == kGameflowPlay;
            s.entranceSince = now;
        }
        if (net_puppet::elapsed(now, s.entranceSince) < (s.entranceHeld ? kGapMs : kLateMs))
            return {kEntrance, static_cast<std::uint8_t>(s.entrance)};
        s.entrance = -1;
        return {};
    }
    if (const std::uint32_t obj = coop::groupFirst(coop::kBossGroup); scene && obj != 0)
        if (const std::intptr_t work = SCRGetBossWork(ps2ptr<const char>(obj));
            work != 0 && !(reinterpret_cast<const BossWork*>(work)->life > 0.0f))
            if (const int boss = indexOf(static_cast<std::uint32_t>(bossStatGetActiveBoss())); boss >= 0)
                return {kDeath, static_cast<std::uint8_t>(boss)};
    return {};
}

inline const char* nameOf(std::uint8_t kind) {
    static const char* const k[] = {"no scene", "entrance", "death", "return", "shrine scene"};
    return kind < 5 ? k[kind] : "?";
}

// The scenes the game lets a player skip.
inline bool skippable(const Scene& scene) {
    return scene.kind == kEntrance || scene.kind == kShrine;
}

inline void forget(State& s, std::uint8_t boss) {
    s.shrine[boss] = 0;
    s.returns[boss] = s.ready[boss] = 0;
}

inline void tell(const Scene& scene, Phase phase) {
    static const char* const k[] = {"starts", "skipped", "ends", "ready"};
    SDL_Log("[net-scene] colossus %d %s %s here", scene.boss + 1, nameOf(scene.kind), k[phase]);
    net::SceneMsg m;
    m.slot = net::onlineLocalSlot();
    m.kind = scene.kind;
    m.colossus = scene.boss;
    m.phase = phase;
    net::onlineSendScene(m);
}

inline void hear(State& s, std::uint32_t now) {
    for (net::SceneMsg m; net::onlineNextScene(m);) {
        if (m.kind == kNone || m.kind > kShrine || m.colossus >= 16 || m.phase > kReady || m.slot >= net::kMaxPlayers)
            continue;
        const Scene scene{m.kind, m.colossus};
        if (m.phase == kStarts) {
            if (m.kind == kEntrance) {
                forget(s, m.colossus);
                s.called = m.colossus;
                s.calledSince = now;
            } else if (m.kind == kReturn) {
                s.shrine[m.colossus] = now | 1u;
                s.returns[m.colossus] |= static_cast<std::uint8_t>(1u << m.slot);
            }
            continue;
        }
        if (m.phase == kReady)
            s.ready[m.colossus] |= static_cast<std::uint8_t>(1u << m.slot);
        if (m.phase == kReady || !skippable(scene))
            continue;
        // One that is over here too: its next part, or its next time, is not to be cut short.
        if (!(s.now == scene) && s.last == scene && net_puppet::elapsed(now, s.lastSince) < kForgetMs)
            continue;
        const std::uint32_t from = m.phase == kSkipped ? now : now + kLateMs;
        if (!(s.over == scene) || static_cast<std::int32_t>(from - s.overFrom) < 0) {
            s.over = scene;
            s.overFrom = from;
            s.overSince = now;
        }
    }
}

// Another player's fight has started. A player who has seen this entrance, in a fight that runs or one left before,
// stays where it is, as does one whose story is at another colossus.
inline void answerCall(State& s, std::uint32_t now) {
    if (s.called < 0)
        return;
    BossStatus* const row = ps2ptr<BossStatus>(static_cast<std::uint32_t>(bossStatGetActiveBoss()));
    if (net_puppet::elapsed(now, s.calledSince) > kForgetMs || s.entrance >= 0 || gstatTimeAttackMode != 0 ||
        aom_netRush() || row == nullptr || _gameWorkChk(8) != s.called ||
        _gameFlagChk(static_cast<std::int32_t>(row->bootFlag)) != 0) {
        s.called = -1;
        return;
    }
    if (net_puppet::elapsed(now, s.calledSince) < kOwnStartMs || ::gameflowState() != kGameflowPlay ||
        !coopDown::played() || coop::isDown(0) || coop::groupFirst(coop::kPlayerGroup) == 0 ||
        stageReloadRequest() != -1 || SeamlessStageLoadComplete() == 0)
        return;
    SDL_Log("[net-scene] called to colossus %d", s.called + 1);
    s.called = -1;
    s.jumpedAt = now | 1u;
    ::manager::scriptIntrSignal(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_JUMP_SEKIBAN")));
}

// The jump waits for the entrance to start. A player who started the fight in the very tick of the jump has had it, and
// the colossus does not start it twice: the wait would last for ever.
inline void freeJump(State& s, std::uint32_t now) {
    if (s.jumpedAt == 0)
        return;
    if (s.now.kind == kEntrance ||
        (::gameflowState() == kGameflowPlay && net_puppet::elapsed(now, s.jumpedAt) > kJumpMs)) {
        s.jumpedAt = 0;
    } else if (net_puppet::elapsed(now, s.jumpedAt) > kJumpMs && ::gameflowState() == kGameflowSeamlessRetry &&
               gameflowBootBossWait() != 0 && stageReloadRequest() == -1 && SeamlessStageLoadComplete() != 0) {
        SDL_Log("[net-scene] no entrance after the jump: play goes on");
        gameflowBootBossWait() = 0;
        s.jumpedAt = 0;
    }
}

// The scene that is over for another player ends here too, by the game's own skip. Where the game does not let it be
// skipped it plays to its end.
inline void endWithOthers(State& s, std::uint32_t now) {
    if (s.over.kind == kNone)
        return;
    if (net_puppet::elapsed(now, s.overSince) > kForgetMs) {
        s.over = Scene{};
        return;
    }
    if (!(s.now == s.over) || static_cast<std::int32_t>(now - s.overFrom) < 0 || gcGlobal()->pauseGame != 0 ||
        (s.pressedAt != 0 && net_puppet::elapsed(now, s.pressedAt) < kPressEveryMs))
        return;
    // Between the parts of an entrance, and in the moment after it, play runs, where Start opens the pause menu.
    if (s.now.kind == kEntrance && (::__gameMode() & 1) == 0)
        return;
    if (s.pressedAt == 0)
        SDL_Log("[net-scene] colossus %d %s: over for another player, skipped here", s.now.boss + 1,
                nameOf(s.now.kind));
    s.pressedAt = now | 1u;
    ::kernel::hostPadPress().bits = ::kernel::PadButton::START;
    ::kernel::hostPadPress().ticks = kPressReads;
}

}  // namespace net_scenes

// bossStatStartDemo: this machine's player started the fight.
// Name invented: not in the binary
inline void aom_netFightStart() {
    namespace nx = net_scenes;
    nx::State& s = nx::state();
    if (!net_puppet::on() || ::kernel::platform::coop::activePlayer() != 0 ||
        (gstatTimeAttackMode != 0 && !aom_netRush()))
        return;
    s.entrance = nx::indexOf(static_cast<std::uint32_t>(bossStatGetActiveBoss()));
    s.entranceHeld = false;
    s.entranceSince = SDL_GetTicks();
}

// hearKills, for a player away from a colossus that fell: whether to go to the shrine now.
// Name invented: not in the binary
inline bool aom_netShrineCalls(int boss, std::uint32_t heardSince) {
    const net_scenes::State& s = net_scenes::state();
    return boss < 0 || boss >= 16 || s.shrine[boss] != 0 || net::onlineLocalSlot() >= net::kMaxPlayers ||
           net_puppet::elapsed(SDL_GetTicks(), heardSince) > net_scenes::kShrineWaitMs;
}

// gameFlowLoadStageBgmAndFade, each frame between the save question and the scene at the shrine: true while another
// player who returns there has not answered yet.
// Name invented: not in the binary
inline bool aom_netShrineWaits() {
    namespace nx = net_scenes;
    nx::State& s = nx::state();
    if (net::onlineLocalSlot() >= net::kMaxPlayers || s.now.boss >= 16) {
        s.readySince = 0;
        return false;
    }
    const std::uint32_t now = SDL_GetTicks();
    if (s.readySince == 0) {
        s.readySince = now | 1u;
        nx::tell({nx::kReturn, s.now.boss}, nx::kReady);
        setNowLoadingMessageDisplayFlag(1);
    }
    bool waits = net_puppet::elapsed(now, s.readySince) < nx::kSaveWaitLeastMs;
    for (int slot = 0; slot < net::kMaxPlayers; ++slot)
        waits = waits || (net::onlineSlotPresent(slot) && ((s.returns[s.now.boss] >> slot) & 1u) != 0 &&
                          ((s.ready[s.now.boss] >> slot) & 1u) == 0);
    if (waits && net_puppet::elapsed(now, s.readySince) < nx::kSaveWaitMs)
        return true;
    SDL_Log("[net-scene] shrine: the scene starts after %.1f s for %s",
            static_cast<float>(net_puppet::elapsed(now, s.readySince)) / 1000.0f,
            waits ? "a player who did not answer" : "all");
    s.readySince = 0;
    setNowLoadingMessageDisplayFlag(0);
    return false;
}

// aom_netFrame, once a tick.
// Name invented: not in the binary
inline void aom_netSceneFrame() {
    namespace nx = net_scenes;
    nx::State& s = nx::state();
    const std::uint32_t now = SDL_GetTicks();
    const nx::Scene was = s.now;
    s.now = nx::current(s, now);
    if (!(s.now == was)) {
        if (nx::skippable(was))
            nx::tell(was, nx::kEnds);
        if (s.over == was)
            s.over = nx::Scene{};
        if (was.kind != nx::kNone) {
            s.last = was;
            s.lastSince = now;
        }
        s.pressedAt = 0;
        s.skipTold = false;
        if (s.now.kind == nx::kEntrance)
            nx::forget(s, s.now.boss);
        if (s.now.kind != nx::kNone)
            nx::tell(s.now, nx::kStarts);
    }
    const bool start = (::manager::padManagerData()->state.held & ::kernel::kIosPadStart) != 0;
    // The skip itself holds the game, so what counts is that it ran before the press.
    if (start && !s.startWas && !s.pausedWas && nx::skippable(s.now) && !s.skipTold && s.pressedAt == 0) {
        s.skipTold = true;
        nx::tell(s.now, nx::kSkipped);
    }
    s.startWas = start;
    s.pausedWas = gcGlobal()->pauseGame != 0;
    nx::hear(s, now);
    if (net::onlineLocalSlot() >= net::kMaxPlayers)
        return;
    nx::answerCall(s, now);
    nx::freeJump(s, now);
    nx::endWithOthers(s, now);
}

}  // namespace gamecore

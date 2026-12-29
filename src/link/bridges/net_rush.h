#pragma once
// Online co-op (setting online; no PS2 equivalent): a Boss Rush for everyone (gamecore/ui/boss_rush_backend.h). The
// host starts it at the title, in Normal or Hard, and each guest's game starts the same run. Each machine goes through
// its own run, whose fights are shared as any other, and tells the others where it is: one that is behind, because it
// was still loading when the others won, skips to the colossus they are at, as does a guest who joins later.
//
// The run ends for all when nobody is left standing. A player whom nobody revives in time comes back to the same fight
// with the life an arrival gives to someone who had none left. The host's Retry starts the run again for everyone.
// The times are not kept: the records are of runs without help.
//
// When the host ends the run, the others go back to the title. When its game goes away with the connection, each goes on
// alone.
#include <algorithm>
#include <cstdint>

#include "net_look.h"
#include "net_wear.h"
#include "net_world.h"

namespace gamecore {

// The colossus of the run's fight has fallen here: a player who is down goes on to the next one with the others.
// Name invented: not in the binary
inline bool aom_netRushWon() {
    return aom_netRush() && bossRush::run().phase == bossRush::Phase::Killed;
}

namespace net_rush {

namespace net = ::kernel::net;
namespace coop = ::kernel::platform::coop;
using bossRush::Phase;
using ::kernel::ps2mem::ps2ptr;

// HOST CHOICE: how often a run is told of while nothing changes, how old such news may be, how long one that is behind
// goes on with its fight before it skips ahead, and how long a way back to the title may take before it is asked for
// again. And how long the run's start waits for the player to put on the mask and cloak chosen before.
inline constexpr std::uint32_t kTellMs = 1000, kOldMs = 6000, kBehindMs = 4000, kTitleMs = 8000, kDressMs = 8000;

struct State {
    bool mine = false;        // the run here is the shared one
    std::uint8_t serial = 0;  // its number, the host's count
    Phase was = Phase::Idle;
    bool complete = false;  // the last shared run here went to its end
    net::RushMsg of[net::kMaxPlayers];
    std::uint32_t heardAt[net::kMaxPlayers] = {};
    net::RushMsg told;
    std::uint32_t toldAt = 0, behindSince = 0, titleAt = 0, pressedAt = 0, dressSince = 0;
};
inline State& state() {
    static State s;
    return s;
}

// What another player's run is like; null for one who is not in one.
inline const net::RushMsg* runOf(int slot, std::uint32_t now) {
    const State& s = state();
    return slot != net::onlineSessionSlot() && s.heardAt[slot] != 0 &&
                   net_puppet::elapsed(now, s.heardAt[slot]) < kOldMs && (s.of[slot].flags & net::kRushRuns) != 0
               ? &s.of[slot]
               : nullptr;
}

inline bool playing() {
    return ::gameflowState() == kGameflowPlay && bossRush::playerPresent() && bossRush::stageIdle() &&
           coopDown::played();
}

// The clothes are loaded one after another by scripts, which a jump to a fight would cut short.
inline bool dressed() {
    if (net_wear::changing() || net_wear::state().busy || gcGlobal()->pauseGame != 0)
        return false;
    return !net::onlineLookChosen() || net_look::wearOf(net::onlineLook()) == net_puppet::ownWear();
}

inline bool colossusAlive() {
    const std::uint32_t obj = coop::groupFirst(coop::kBossGroup);
    const std::intptr_t work = obj != 0 ? SCRGetBossWork(ps2ptr<const char>(obj)) : 0;
    return work == 0 || reinterpret_cast<const BossWork*>(work)->life > 0.0f;
}

inline void toTitle(std::uint32_t now) {
    State& s = state();
    if (s.titleAt != 0 && net_puppet::elapsed(now, s.titleAt) < kTitleMs)
        return;
    s.titleAt = now | 1u;
    SDL_Log("[net-rush] back to the title");
    bossRush::signal("ScrIntrDef_GAME_CANCEL");
}

// This machine's run, for the others.
inline net::RushMsg describe() {
    const State& s = state();
    const bossRush::Run& r = bossRush::run();
    net::RushMsg m;
    m.slot = net::onlineSessionSlot();
    m.serial = s.serial;
    m.mode = static_cast<std::uint8_t>(r.mode);
    m.row = static_cast<std::uint8_t>(r.target);
    m.defeated = static_cast<std::uint8_t>(r.defeated);
    const bool runs = s.mine && r.phase != Phase::Idle && r.phase != Phase::Leaving && r.phase != Phase::Abandoned &&
                      r.defeated < records::kColossi;
    // On the way to a fight nobody is down: the word for one who was lasts until its player is made again.
    const bool stands = runs && r.phase != Phase::Dying && (r.phase != Phase::Fight || !coop::isDown(0));
    m.flags = static_cast<std::uint8_t>((runs ? net::kRushRuns : 0u) | (stands ? net::kRushStands : 0u) |
                                        (runs && r.phase == Phase::Dying ? net::kRushOver : 0u) |
                                        (stands && r.phase == Phase::Fight && r.running ? net::kRushFights : 0u));
    m.rules = net_world::ruleFlags();
    std::copy(r.split, r.split + records::kColossi, m.split);
    return m;
}

inline void tell(std::uint32_t now) {
    State& s = state();
    const net::RushMsg m = describe();
    if ((m.flags & net::kRushRuns) == 0 && (s.told.flags & net::kRushRuns) == 0)
        return;
    if (m == s.told && net_puppet::elapsed(now, s.toldAt) < kTellMs)
        return;
    s.told = m;
    s.toldAt = now;
    net::onlineSendRush(m);
}

inline void hear(std::uint32_t now) {
    State& s = state();
    for (net::RushMsg m; net::onlineNextRush(m);)
        if (m.slot < net::kMaxPlayers && m.slot != net::onlineSessionSlot() && m.row < records::kColossi) {
            s.of[m.slot] = m;
            s.heardAt[m.slot] = now | 1u;
        }
}

inline void takeRules(const net::RushMsg& host) {
    net_world::State& w = net_world::state();
    w.powers = (host.rules & net::kWorldPowers) != 0;
}

// The times of the colossi that fell before this machine's player came.
inline void takeTimes(const net::RushMsg& from) {
    bossRush::Run& r = bossRush::run();
    for (int i = 0; i < from.row; ++i)
        if (!(r.split[i] > 0.0f))
            r.split[i] = from.split[i];
}

// A guest's run, at the title: a New Game of the host's mode, whose first colossus is the one the host is at.
inline void begin(const net::RushMsg& host) {
    State& s = state();
    net_world::State& w = net_world::state();
    takeRules(host);
    const std::uint8_t c = net::onlineLook().character;
    if (net_look::characterThere(c))
        titleChar::switchInForce(net_wear::kCharacters[c]);
    w.entering = w.inside = w.dressed = true;
    w.hub = w.wants = w.asked = w.called = false;
    s.mine = true;
    s.serial = host.serial;
    s.complete = false;
    SDL_Log("[net-rush] joins the host's Boss Rush %d, mode %d, at colossus %d", host.serial, host.mode, host.row + 1);
    aom_bossRushStart(host.mode == bossRush::kHard ? bossRush::kHard : bossRush::kNormal);
    bossRush::Run& r = bossRush::run();
    r.online = true;
    r.firstRow = r.defeated = host.row;
    takeTimes(host);
}

// Another player is further on, and the colossus here still lives: this machine's player was not there when it fell.
inline void catchUp(std::uint32_t now) {
    State& s = state();
    bossRush::Run& r = bossRush::run();
    const net::RushMsg* ahead = nullptr;
    for (int slot = 0; slot < net::kMaxPlayers; ++slot)
        if (const net::RushMsg* const o = runOf(slot, now);
            o != nullptr && o->serial == s.serial && o->row > r.target && (ahead == nullptr || o->row > ahead->row))
            ahead = o;
    if (ahead == nullptr || r.phase != Phase::Fight || !playing() || !colossusAlive() || net_wear::changing() ||
        net_wear::state().busy) {
        s.behindSince = 0;
        return;
    }
    if (s.behindSince == 0)
        s.behindSince = now | 1u;
    if (net_puppet::elapsed(now, s.behindSince) < kBehindMs)
        return;
    s.behindSince = 0;
    SDL_Log("[net-rush] behind at colossus %d: skips to colossus %d", r.target + 1, ahead->row + 1);
    takeTimes(*ahead);
    r.hp[0] = getPlayerHp();
    r.carry = true;
    r.defeated = ahead->row;
    timeAttackTimeScriptEnd();
    bossRush::startTimeAttack(ahead->row);
}

// A colossus's entrance here while another player fights it already, as after a return to the fight, is cut short.
inline void joinFight(std::uint32_t now) {
    namespace nx = net_scenes;
    nx::State& scenes = nx::state();
    const bossRush::Run& r = bossRush::run();
    if (scenes.now.kind != nx::kEntrance || scenes.now.boss != r.target || scenes.over.kind != nx::kNone)
        return;
    for (int slot = 0; slot < net::kMaxPlayers; ++slot)
        if (const net::RushMsg* const o = runOf(slot, now);
            o != nullptr && o->serial == state().serial && o->row == r.target && (o->flags & net::kRushFights) != 0) {
            scenes.over = scenes.now;
            scenes.overFrom = now + nx::kLateMs;
            scenes.overSince = now;
            return;
        }
}

inline void hostFrame() {
    State& s = state();
    bossRush::Run& r = bossRush::run();
    const bool runs = aom_bossRushRunning();
    if (runs && (!s.mine || (s.was == Phase::Dying && r.phase == Phase::Shrine))) {
        s.mine = r.online = true;
        ++s.serial;
        SDL_Log("[net-rush] the Boss Rush %d here is everyone's, mode %d", s.serial, r.mode);
    }
}

inline void guestFrame(std::uint32_t now) {
    State& s = state();
    net_world::State& w = net_world::state();
    bossRush::Run& r = bossRush::run();
    const net::RushMsg* const host = runOf(0, now);
    const bool runs = aom_bossRushRunning();
    if (host != nullptr)
        takeRules(*host);
    if (!runs || !s.mine) {
        const bool again = host != nullptr && s.complete && host->serial == s.serial;
        if (host == nullptr || again || (host->flags & net::kRushOver) != 0 || !(w.wants || (w.inside && !w.hub)))
            return;
        w.wants = true;
        if (net_world::atTitleList())
            begin(*host);
        else if (opflowSelector() == 0)
            w.called = true;  // closes what is over the title's list
        else if (playing())
            toTitle(now);
        return;
    }
    if (host == nullptr) {
        // The host has ended the run: the game-over menu and the last table are left as they are. A fight ends as by
        // its pause menu's End, whose signal is the title's too: aom_bossRushTick goes on from there.
        if ((s.of[0].flags & net::kRushRuns) != 0 || net_puppet::elapsed(now, s.heardAt[0]) < kOldMs / 2)
            return;
        if (r.phase == Phase::Fight && playing()) {
            toTitle(now);
        } else if (r.phase == Phase::Shrine && r.atLoopHead) {
            bossRush::setPhase(Phase::Leaving);
            toTitle(now);
        }
        return;
    }
    if (host->serial == s.serial)
        return;
    // The host has started the run again.
    if (r.phase == Phase::Dying) {
        if (net_puppet::elapsed(now, s.pressedAt) >= net_scenes::kPressEveryMs && getFadeValue() == 0.0f) {
            s.pressedAt = now;
            ::kernel::hostPadPress().bits = ::kernel::PadButton::CROSS;  // the menu's Retry
            ::kernel::hostPadPress().ticks = net_scenes::kPressReads;
        }
    } else if (r.phase == Phase::Shrine) {
        s.serial = host->serial;
        r.firstRow = r.defeated = host->row;
    } else if (r.phase == Phase::Fight && playing()) {
        s.serial = host->serial;
        std::fill(r.split, r.split + records::kColossi, 0.0f);
        r.carry = false;
        r.defeated = host->row;
        timeAttackTimeScriptEnd();
        bossRush::startTimeAttack(host->row);
    }
}

}  // namespace net_rush

// The run here is one shared with the other players.
// Name invented: not in the binary
inline bool aom_netRush() {
    return net_rush::state().mine && aom_bossRushRunning() && net::onlineLocalSlot() < net::kMaxPlayers;
}

// The run's start, the shrine behind the black screen: false while a guest waits for the host to start its run.
// Name invented: not in the binary
inline bool aom_netRushStarts() {
    if (!aom_netRush())
        return true;
    if (std::uint32_t& since = net_rush::state().dressSince; !net_rush::dressed()) {
        if (since == 0)
            since = SDL_GetTicks() | 1u;
        if (net_puppet::elapsed(SDL_GetTicks(), since) < net_rush::kDressMs)
            return false;
    } else {
        since = 0;
    }
    if (net::onlineSessionSlot() == 0)
        return true;
    const net::RushMsg* const host = net_rush::runOf(0, SDL_GetTicks());
    if (host == nullptr || host->serial != net_rush::state().serial || (host->flags & net::kRushOver) != 0)
        return false;
    bossRush::run().firstRow = bossRush::run().defeated = host->row;
    net_rush::takeTimes(*host);
    return true;
}

// Someone else in the shared run is still up, here or on the way to a fight.
// Name invented: not in the binary
inline bool aom_netRushOthersStand() {
    const std::uint32_t now = SDL_GetTicks();
    for (int slot = 0; aom_netRush() && slot < net::kMaxPlayers; ++slot)
        if (const net::RushMsg* const o = net_rush::runOf(slot, now);
            o != nullptr && o->serial == net_rush::state().serial && (o->flags & net::kRushStands) != 0)
            return true;
    return false;
}

// Nobody revived this machine's player in time, or nobody was there to: with someone else still up it comes back to
// the fight, by Time Attack's own Retry.
// Name invented: not in the binary
inline bool aom_netRushComesBack() {
    if (!aom_netRushOthersStand())
        return false;
    SDL_Log("[net-rush] comes back to colossus %d", bossRush::run().target + 1);
    bossRush::run().hp[0] = 0.0f;
    bossRush::run().carry = true;
    bossRush::signal("ScrIntrDef_TIMEATTACK_RETRY");
    return true;
}

// aom_netFrame, once a tick.
// Name invented: not in the binary
inline void aom_netRushFrame() {
    namespace nr = net_rush;
    nr::State& s = nr::state();
    const std::uint32_t now = SDL_GetTicks();
    const bossRush::Run& r = bossRush::run();
    const std::uint8_t me = net::onlineSessionSlot();
    if (me >= net::kMaxPlayers) {
        s = nr::State{};
        return;
    }
    nr::hear(now);
    if (s.mine && r.phase == nr::Phase::Idle) {
        SDL_Log("[net-rush] the run here is over, %d defeated", r.defeated);
        s.mine = false;
        s.complete = r.defeated >= records::kColossi;
        // Its player waits for the host's next game, unless it left the run itself.
        net_world::state().wants = me != 0 && (s.complete || nr::runOf(0, now) == nullptr);
    }
    if (me == 0)
        nr::hostFrame();
    else
        nr::guestFrame(now);
    if (aom_netRush()) {
        nr::catchUp(now);
        nr::joinFight(now);
    }
    nr::tell(now);
    s.was = r.phase;
}

}  // namespace gamecore

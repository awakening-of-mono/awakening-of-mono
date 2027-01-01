#pragma once
// Split-screen co-op (PC upgrade, setting coop): a player whose own horse another player has whistles for the free one.
// A horse answers the player its thread runs as (the tag), at the end of that player's whistle, so the free horse gets
// the caller's tag for the call and its owner's back afterwards. The horse's own AI does the rest.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include "../../gamecore/motion/move_ctrl_work_struct.h"
#include "../../gamecore/script/character_work_struct.h"
#include "coop_horse_backend.h"

namespace gamecore {
void* GetSCRCharaAIWorkPtr(void* obj);
}

namespace kernel {
namespace platform {
namespace coop {

// Coming: until the horse stands. Beside: it stays the caller's while another player has the caller's own horse, since
// a horse walks after the player it answers from 25 units on, and its owner may be riding away.
enum class CallStage : std::uint8_t { None, Whistling, Coming, Beside };

struct HorseCall {
    CallStage stage = CallStage::None;
    std::uint32_t player = 0;
    std::uint32_t horse = 0;  // the horse lent to the caller; 0: the caller's own answers
    int owner = 0;
    std::uint32_t quiet = 0;        // the caller's own horse, kept from answering as well
    std::uint32_t whistleMode = 0;  // the caller's control mode while whistling
    int frames = 0;                 // since the whistle ended
    int stalled = 0;                // frames without coming nearer
    float nearest = 0.0f;
};

inline constexpr int kCallAnswerFrames = 30;
inline constexpr int kCallStallFrames = 600;

inline HorseCall* horseCalls() {
    static HorseCall s[kMaxPlayers];
    return s;
}

// Name invented: not in the binary
inline std::uint32_t slotHorse(int slot) {
    return slot == 0 ? groupFirst(kHorseGroup) : state().horseObj[slot];
}

// Name invented: not in the binary
inline bool runHorseAs(int owner, int player) {
    const std::uint32_t horse = slotHorse(owner);
    if (!runObjectAs(horse, player))
        return false;
    state().lentHorse[owner] = player != owner ? horse : 0u;
    return true;
}

// A horse answers as soon as it has no rider, while the other player is still getting on or off. During a whistle that
// the free horse answers, the caller's own horse then runs as that player.
// Name invented: not in the binary
inline void quietOwnHorse(int slot, bool quiet) {
    HorseCall& c = horseCalls()[slot];
    const std::uint32_t own = slotHorse(slot);
    int seat = -1;
    for (int p = 0; quiet && own != 0 && p < kMaxPlayers; ++p)
        if (p != slot && seats()[p].horse == own && horseUnder(seats()[p].player) != own)
            seat = p;
    if (seat >= 0 && runHorseAs(slot, seat)) {
        c.quiet = own;
        return;
    }
    if (c.quiet != 0 && c.quiet == own)
        runHorseAs(slot, slot);
    c.quiet = 0;
}

// Name invented: not in the binary
inline void returnHorse(HorseCall& c) {
    if (c.horse != 0 && slotHorse(c.owner) != c.horse) {
        state().lentHorse[c.owner] = 0;
    } else if (c.horse != 0) {
        runHorseAs(c.owner, c.owner);
        std::fprintf(stderr, "[coop-call] horse 0x%08x answers player %d again\n", c.horse, c.owner + 1);
    }
    c.horse = 0;
}

// The slot whose horse answers `slot`'s whistle when another player has the caller's own; -1 when the own horse is
// free or no other one is.
// Name invented: not in the binary
inline int freeHorseOwner(int slot) {
    const std::uint32_t player = slotPlayer(slot);
    if (!isLocal(slot) || !othersSeat(player, slotHorse(slot)))
        return -1;
    for (int p = 0; p < kMaxPlayers; ++p) {
        const std::uint32_t horse = slotHorse(p);
        bool lent = false;
        for (int k = 0; k < kMaxPlayers; ++k)
            lent |= k != slot && horseCalls()[k].horse == horse;
        if (p != slot && horse != 0 && isLocal(p) && !lent && !othersSeat(player, horse))
            return p;
    }
    return -1;
}

// Name invented: not in the binary
inline void chooseHorse(int slot) {
    HorseCall& c = horseCalls()[slot];
    const int owner = freeHorseOwner(slot);
    const std::uint32_t horse = owner >= 0 ? slotHorse(owner) : 0u;
    if (horse != c.horse) {
        returnHorse(c);
        if (horse != 0 && runHorseAs(owner, slot)) {
            c.horse = horse;
            c.owner = owner;
            std::fprintf(stderr, "[coop-call] horse 0x%08x of player %d answers player %d\n", horse, owner + 1,
                         slot + 1);
        }
    }
    quietOwnHorse(slot, c.horse != 0);
}

// SCRPlayerCallHorse: `player` begins to whistle. A horse lent to another player goes back to its owner first.
// Name invented: not in the binary
inline void horseCallBegin(std::uint32_t player) {
    if (player == 0 || !colossusRulesOn())
        return;
    for (int p = 0; p < kMaxPlayers; ++p) {
        if (slotPlayer(p) != player)
            continue;
        for (int k = 0; k < kMaxPlayers; ++k)
            if (k != p && horseCalls()[k].horse != 0 && horseCalls()[k].owner == p) {
                quietOwnHorse(k, false);
                returnHorse(horseCalls()[k]);
                horseCalls()[k] = HorseCall{};
            }
        HorseCall& c = horseCalls()[p];
        c.stage = CallStage::Whistling;
        c.player = player;
        c.whistleMode = 0;
        chooseHorse(p);
        return;
    }
}

// The lent horse still comes: it is going somewhere, and now and then nearer to the caller.
// Name invented: not in the binary
inline bool horseComes(HorseCall& c, ::manager::CharacterClass* caller) {
    ::manager::CharacterClass* const horse = riderClass(c.horse);
    const auto* const work =
        static_cast<const ::gamecore::HorseWork*>(::gamecore::GetSCRCharaAIWorkPtr(ps2mem::ps2ptr<void>(c.horse)));
    if (horse == nullptr || work == nullptr)
        return false;
    const auto* const move = reinterpret_cast<const ::gamecore::HorseCtrlWork*>(work->scrDataCtrlWork10.moveCtrlWork);
    if (++c.frames > kCallAnswerFrames && move->base.exec == 0)
        return false;
    const float* const a = ps2mem::ps2ptr<const float>(horse->layout.posPtr.addr);
    const float* const b = ps2mem::ps2ptr<const float>(caller->layout.posPtr.addr);
    const float dist = std::hypot(a[0] - b[0], a[2] - b[2]);
    if (c.frames == 1 || dist < c.nearest - 1.0f) {
        c.nearest = dist;
        c.stalled = 0;
    }
    return ++c.stalled <= kCallStallFrames;
}

// Once a frame, after seatTick. `drop`: a demo or a regroup places the players and horses itself; `held`: the game
// holds play.
// Name invented: not in the binary
inline void horseCallTick(bool drop, bool held) {
    for (int p = 0; p < kMaxPlayers; ++p) {
        HorseCall& c = horseCalls()[p];
        if (c.stage == CallStage::None)
            continue;
        ::manager::CharacterClass* const caller =
            colossusRulesOn() && slotPlayer(p) == c.player ? riderClass(c.player) : nullptr;
        if (drop || caller == nullptr || horseUnder(c.player) != 0 ||
            (c.horse != 0 && (slotHorse(c.owner) != c.horse || othersSeat(c.player, c.horse)))) {
            quietOwnHorse(p, false);
            returnHorse(c);
            c = HorseCall{};
            continue;
        }
        if (held)
            continue;
        if (c.stage == CallStage::Whistling) {
            const std::uint32_t mode = static_cast<std::uint32_t>(caller->controlMode);
            if (c.whistleMode == 0)
                c.whistleMode = mode;
            if (mode == c.whistleMode) {
                chooseHorse(p);
                continue;
            }
            quietOwnHorse(p, false);
            c.stage = c.horse != 0 ? CallStage::Coming : CallStage::None;
            c.frames = c.stalled = 0;
        }
        if (c.stage == CallStage::Coming && !horseComes(c, caller))
            c.stage = CallStage::Beside;
        if (c.stage == CallStage::Beside && !othersSeat(c.player, slotHorse(p))) {
            returnHorse(c);
            c = HorseCall{};
        }
    }
}

// The horse the active player's whistle calls, else `own`.
// Name invented: not in the binary
inline std::uint32_t calledHorse(std::uint32_t own) {
    const std::uint32_t horse = horseCalls()[activePlayer()].horse;
    return horse != 0 ? horse : own;
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel

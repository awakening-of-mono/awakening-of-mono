#pragma once
// Split-screen co-op (PC upgrade, setting coop): which player hit the colossus last. Read where the hit
// message is sent (SendCharaAttackMsg names the attacker).
#include <cstdint>
#include "../../gamecore/player/weapon/arrow_node_struct.h"
#include <cstdio>
#include "../kernel_decls.h"
#include "coop_context_backend.h"
#include "settings_backend.h"

namespace kernel {
namespace platform {
namespace coop {

inline constexpr std::uint32_t kBossGroup = cell::gamecore::gcGlobalVar + 0x2B8u;  // gcGlobalVar+0x2B8
inline constexpr std::uint32_t kArrowActive =
    cell::gamecore::arrowActiveList;  // the player arrows' active list {count, head, tail}

struct ColossusState {
    int lastHitter = -1;      // -1: nobody yet this fight
    std::uint32_t fight = 0;  // the boss group's first object when lastHitter was taken
    std::uint32_t ownHits = 0;             // the letters player 1 has sent to a colossus
    std::uint32_t hits[kMaxPlayers] = {};  // and those of every player
};

inline ColossusState& colossus() {
    static ColossusState s;
    return s;
}

// The faithful group's first live object (no player-context override).
inline std::uint32_t groupFirst(std::uint32_t groupId) {
    std::int32_t obj = 0;
    return ::kernel::isysGroupCollect(static_cast<std::int32_t>(groupId), &obj, 1) > 0 ? static_cast<std::uint32_t>(obj)
                                                                                       : 0u;
}

inline bool isColossus(std::uint32_t obj) {
    std::int32_t objs[16];
    const int n = ::kernel::isysGroupCollect(static_cast<std::int32_t>(kBossGroup), objs, 16);
    for (int i = 0; i < n && i < 16; ++i)
        if (static_cast<std::uint32_t>(objs[i]) == obj)
            return obj != 0;
    return false;
}

// A player besides player 1 is registered: the colossus rules apply.
inline bool colossusRulesOn() {
    if (!coopOn())
        return false;
    for (int p = 1; p < kMaxPlayers; ++p)
        if (state().playerObj[p] != 0)
            return true;
    return false;
}

// The last hitter of the fight in progress: -1 once the boss group's first object is another one.
inline int lastColossusHitter() {
    ColossusState& c = colossus();
    if (c.lastHitter >= 0 && c.fight != groupFirst(kBossGroup))
        c.lastHitter = -1;
    return c.lastHitter;
}

// SCRExecBossPreProcess: whose strike the colossus works out. It reads the charge and grip of the player in whose context
// it runs (calcDamageClassWeightOutput), and that is the player the colossus is after, not always the striker.
inline int colossusStriker(std::uint32_t obj) {
    const int hitter = colossusRulesOn() && isColossus(obj) ? lastColossusHitter() : -1;
    return hitter >= 0 ? hitter : activePlayer();
}

// The player an attack's sender belongs to: a player object, an object tagged to a player (P2's weapons and
// arrows), or one of player 1's untagged arrows; -1 for anything else.
inline int attackerPlayer(std::uint32_t attackObj) {
    if (attackObj == 0 || isColossus(attackObj))
        return -1;
    if (attackObj == groupFirst(kPlayerGroup))
        return 0;
    for (int p = 1; p < kMaxPlayers; ++p)
        if (state().playerObj[p] == attackObj)
            return p;
    if (const int p = playerOfObject(attackObj); p != 0)
        return p;
    std::uint32_t node = *::kernel::ps2mem::ps2ptr<std::uint32_t>(kArrowActive + 4u);
    for (int guard = 0; node != 0 && guard < 256; ++guard) {
        if (::kernel::ps2mem::ps2ptr<const ::gamecore::ArrowNode>(node)->layoutObj == attackObj)
            return 0;
        node = ::kernel::ps2mem::ps2ptr<const ::gamecore::ArrowNode>(node)->next.addr;
    }
    return -1;
}

// SendCharaAttackMsg, for each object the letter reaches.
inline void noteColossusHit(std::int32_t attackObj, std::int32_t target) {
    if (!colossusRulesOn() || !isColossus(static_cast<std::uint32_t>(target)))
        return;
    const int p = attackerPlayer(static_cast<std::uint32_t>(attackObj));
    if (p < 0)
        return;
    colossus().lastHitter = p;
    ++colossus().hits[p];
    colossus().ownHits += p == 0 ? 1u : 0u;
    colossus().fight = groupFirst(kBossGroup);
    std::fprintf(stderr, "[coop-boss] colossus 0x%08x hit by player %d (sender 0x%08x)\n",
                 static_cast<unsigned>(target), p + 1, static_cast<unsigned>(attackObj));
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel

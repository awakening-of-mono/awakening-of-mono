#pragma once
// Split-screen co-op (PC upgrade, setting coop): the colossus's target and toughness with two players.
#include <cstdint>
#include <cstdio>
#include "../../kernel/platform/coop_colossus_backend.h"
#include "../../kernel/platform/coop_down_backend.h"
#include "../player/coop_player_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../gamecore_cells_scalar.h"
#include "boss_chara_work_struct.h"

namespace manager {
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
}

namespace gamecore {

// Name invented: not in the binary
inline bool coopObjPos(std::uint32_t obj, float* out) {
    if (obj == 0)
        return false;
    const ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
    if (lc == nullptr)
        return false;
    const std::uint32_t pos = lc->posPtr.addr;
    if (pos == 0)
        return false;
    const float* const p = ::kernel::ps2mem::ps2ptr<const float>(pos);
    out[0] = p[0];
    out[1] = p[1];
    out[2] = p[2];
    return true;
}

inline std::intptr_t SCRGetBossWork(const char* obj);  // boss/boss_parts_damage.h

// Every colossus goes back to player 1's context (its death; st_boss_dead).
// Name invented: not in the binary
inline void coopReleaseColossi() {
    namespace coop = ::kernel::platform::coop;
    std::int32_t objs[16];
    const int n = ::kernel::isysGroupCollect(static_cast<std::int32_t>(coop::kBossGroup), objs, 16);
    for (int i = 0; i < n && i < 16; ++i) {
        const std::uint32_t o = static_cast<std::uint32_t>(objs[i]);
        if (coop::playerOfObject(o) != 0) {
            coopUntagObject(o);
            std::fprintf(stderr, "[coop-boss] colossus 0x%08x released to player 1 (dead)\n", static_cast<unsigned>(o));
        }
    }
}

// updateScriptDataSystem's target for colossus `obj`: the player who hit it last, else the nearest; a downed
// player is never the target while the partner is up, and a jump to the fight waits on player 1. The
// colossus is tagged to that player, so from its next wake its thread runs in that player's context and
// every SCRGetFirstObj(player group) on it answers the same object. `faithful` is returned unchanged with
// coop off, player 2 unregistered, or for anything not in the boss group.
// Name invented: not in the binary
inline std::uint32_t coopColossusTarget(std::uint32_t obj, std::uint32_t faithful) {
    namespace coop = ::kernel::platform::coop;
    if (!coop::colossusRulesOn()) {
        coop::colossus().lastHitter = -1;
        return faithful;
    }
    if (!coop::isColossus(obj))
        return faithful;
    // A dead colossus's death runs as in one player's game, in player 1's context.
    if (const std::intptr_t work = SCRGetBossWork(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(obj)));
        work != 0 && !(reinterpret_cast<const BossWork*>(work)->life > 0.0f)) {
        coopReleaseColossi();
        return faithful;
    }
    std::uint32_t players[coop::kMaxPlayers] = {coop::groupFirst(coop::kPlayerGroup)};
    for (int p = 1; p < coop::kMaxPlayers; ++p)
        players[p] = coop::state().playerObj[p];

    int chosen = coop::lastColossusHitter();
    const char* why = "hit it last";
    if (gameflowBootBossWait() != 0) {
        // The jump to a fight stays black until the colossus's script boots it, on conditions that hold where the jump
        // puts player 1 and need not hold beside.
        chosen = 0;
        why = "jumped to the fight";
    } else if (chosen < 0 || chosen >= coop::kMaxPlayers || players[chosen] == 0 || coop::isDown(chosen)) {
        why = "nearest";
        chosen = 0;
        float bp[3], pp[3];
        float best = -1.0f;
        if (coopObjPos(obj, bp)) {
            for (int p = 0; p < coop::kMaxPlayers; ++p) {
                if (coop::isDown(p) || !coopObjPos(players[p], pp))
                    continue;
                const float dx = pp[0] - bp[0], dy = pp[1] - bp[1], dz = pp[2] - bp[2];
                const float d = dx * dx + dy * dy + dz * dz;
                if (best < 0.0f || d < best) {
                    best = d;
                    chosen = p;
                }
            }
        }
    }
    if (players[chosen] == 0)
        return faithful;

    static std::uint32_t seen[8] = {};
    bool known = false;
    for (std::uint32_t& o : seen)
        known = known || o == obj;
    if (!known)
        for (std::uint32_t& o : seen)
            if (o == 0 || !coop::isColossus(o)) {
                o = obj;
                break;
            }
    if (coop::playerOfObject(obj) != chosen || !known) {
        if (chosen == 0)
            coopUntagObject(obj);
        else
            coopTagObject(obj, chosen);
        std::fprintf(stderr, "[coop-boss] colossus 0x%08x target -> player %d (%s) obj 0x%08x\n",
                     static_cast<unsigned>(obj), chosen + 1, why, static_cast<unsigned>(players[chosen]));
    }
    return players[chosen];
}

// updateAttackPowerDecay / IsBossDeathNextAttack: one strike's damage to a weak point, divided by
// coop_colossus_hp in Co-op Hard.
// Name invented: not in the binary
inline float coopColossusHit(float hit, bool applied) {
    if (!::kernel::platform::coopHardOn() || !(hit > 0.0f))
        return hit;
    const int pct = ::kernel::platform::coopColossusHpPercent();
    const float out = hit * 100.0f / static_cast<float>(pct);
    if (applied)
        std::fprintf(stderr, "[coop-boss] strike %.3f -> %.3f (coop_colossus_hp %d)\n", hit, out, pct);
    return out;
}

// arrowProjectileUpdateLoop's shooter for the arrow whose layout object is `arrowObj`.
// Name invented: not in the binary
inline std::uint32_t coopArrowShooter(std::uint32_t arrowObj, std::uint32_t faithful) {
    namespace coop = ::kernel::platform::coop;
    const int p = coop::playerOfObject(arrowObj);
    return (p != 0 && coop::playerObject(p) != 0) ? coop::playerObject(p) : faithful;
}

}  // namespace gamecore

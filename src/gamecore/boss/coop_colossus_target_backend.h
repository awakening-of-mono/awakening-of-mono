#pragma once
// Split-screen co-op (PC upgrade, setting coop): the colossus's target and toughness with two players.
#include <cstdint>
#include <cstdio>
#include "../../kernel/platform/coop_colossus_backend.h"
#include "../../kernel/platform/coop_down_backend.h"
#include "../player/coop_player_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../boot/gc_global_var_struct.h"
#include "boss_chara_work_struct.h"

namespace manager {
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
int32_t GetGeometryPointerObject(::manager::GeometryPointer* gp);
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

inline std::intptr_t SCRGetBossWork(const char* obj);           // boss/boss_parts_damage.h
inline std::uint32_t aom_netColossusTarget(std::uint32_t obj);  // link/bridges/net_colossus.h
inline bool aom_netAtFight(int slot);                           // same
inline void aom_netTargetMoves(int slot);                       // same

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

// A colossus has one mind and asks everything of one player, so with several it is after one of them at a time, for long
// enough to finish what it began.
struct ColossusMind {
    std::uint32_t obj = 0;
    int chosen = -1, rival = -1;
    float clock = 0.0f;  // the seconds of its brain; the others are on it
    float since = 0.0f, rivalSince = 0.0f, rodeAt = -1.0e9f, hitAt[::kernel::platform::coop::kMaxPlayers] = {};
    std::uint32_t hits[::kernel::platform::coop::kMaxPlayers] = {};
};

// HOST CHOICE: the seconds a hit keeps a colossus after its striker; those after which a nearer player can take its
// attention, and for which that player must have been nearer, by this share of the distance; and those in which a rider
// can lose its hold and find another.
inline constexpr float kHitHolds = 8.0f, kLeastStay = 6.0f, kNearerFor = 3.0f, kNearerBy = 0.7f, kRiderGrace = 1.5f;

inline ColossusMind& colossusMind(std::uint32_t obj) {
    namespace coop = ::kernel::platform::coop;
    static ColossusMind minds[8];
    ColossusMind* place = &minds[0];
    for (ColossusMind& m : minds) {
        if (m.obj == obj)
            return m;
        if (m.obj == 0 || !coop::isColossus(m.obj))
            place = &m;
    }
    *place = ColossusMind{};
    place->obj = obj;
    for (int p = 0; p < coop::kMaxPlayers; ++p) {
        place->hits[p] = coop::colossus().hits[p];
        place->hitAt[p] = -1.0e9f;
    }
    return *place;
}

// Name invented: not in the binary
inline bool coopRides(std::uint32_t player, std::uint32_t colossus) {
    ::manager::LayoutClass* const l =
        player != 0 ? ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(player)) : nullptr;
    return l != nullptr && l->hasGeometryPointer != 0 &&
           static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(&l->geometryPointer)) == colossus;
}

// updateScriptDataSystem's target for colossus `obj`. First whoever is on its body, then for a while whoever hit it,
// else the nearest; one it is after stays so until another has a better claim, and a downed player never is while
// another is up. The colossus is tagged to that player, so from its next wake its thread runs in that player's context
// and every SCRGetFirstObj(player group) on it answers the same object. `faithful` is returned unchanged with coop off,
// player 2 unregistered, or for anything not in the boss group.
// Name invented: not in the binary
inline std::uint32_t coopColossusTarget(std::uint32_t obj, std::uint32_t faithful) {
    namespace coop = ::kernel::platform::coop;
    if (!coop::colossusRulesOn()) {
        coop::colossus().lastHitter = -1;
        return faithful;
    }
    if (!coop::isColossus(obj))
        return faithful;
    if (const std::uint32_t target = aom_netColossusTarget(obj); target != 0)
        return target;
    // A dead colossus's death runs as in one player's game, in player 1's context.
    if (const std::intptr_t work = SCRGetBossWork(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(obj)));
        work != 0 && !(reinterpret_cast<const BossWork*>(work)->life > 0.0f)) {
        coopReleaseColossi();
        return faithful;
    }
    std::uint32_t players[coop::kMaxPlayers] = {coop::groupFirst(coop::kPlayerGroup)};
    for (int p = 1; p < coop::kMaxPlayers; ++p)
        players[p] = coop::state().playerObj[p];

    ColossusMind& m = colossusMind(obj);
    m.clock += gcGlobal()->gameDelta;
    bool here[coop::kMaxPlayers] = {};
    float far[coop::kMaxPlayers] = {}, bp[3] = {}, pp[3] = {};
    const bool placed = coopObjPos(obj, bp);
    for (int p = 0; p < coop::kMaxPlayers; ++p) {
        if (coop::colossus().hits[p] != m.hits[p]) {
            m.hits[p] = coop::colossus().hits[p];
            m.hitAt[p] = m.clock;
        }
        here[p] = players[p] != 0 && !coop::isDown(p) && aom_netAtFight(p) && coopObjPos(players[p], pp);
        for (int i = 0; placed && here[p] && i < 3; ++i)
            far[p] += (pp[i] - bp[i]) * (pp[i] - bp[i]);
    }
    int rider = -1, hitter = -1, nearest = -1;
    for (int p = 0; p < coop::kMaxPlayers; ++p) {
        if (!here[p])
            continue;
        if (coopRides(players[p], obj) && (rider < 0 || m.hitAt[p] > m.hitAt[rider]))
            rider = p;
        if (m.clock - m.hitAt[p] <= kHitHolds && (hitter < 0 || m.hitAt[p] > m.hitAt[hitter]))
            hitter = p;
        if (nearest < 0 || far[p] < far[nearest])
            nearest = p;
    }

    const int was = m.chosen;
    int next = was;
    const char* why = "";
    const bool stays = was >= 0 && here[was];
    const bool nearer = stays && nearest >= 0 && nearest != was && far[nearest] < kNearerBy * kNearerBy * far[was];
    if (!nearer || nearest != m.rival) {
        m.rival = nearer ? nearest : -1;
        m.rivalSince = m.clock;
    }
    if (stays && coopRides(players[was], obj)) {
        m.rodeAt = m.clock;
    } else if (rider >= 0) {
        next = rider;
        why = "rides it";
    } else if (stays && m.clock - m.rodeAt < kRiderGrace) {
    } else if (hitter >= 0 && hitter != was && !(stays && m.clock - m.hitAt[was] <= kHitHolds)) {
        next = hitter;
        why = "hit it";
    } else if (!stays) {
        if (nearest >= 0) {
            next = nearest;
            why = "nearest";
        }
    } else if (m.rival >= 0 && hitter < 0 && m.clock - m.rivalSince >= kNearerFor && m.clock - m.since >= kLeastStay) {
        next = m.rival;
        why = "nearer";
    }
    if (next < 0 || players[next] == 0) {
        m.chosen = -1;
        return faithful;
    }
    if (next != was) {
        std::fprintf(stderr, "[coop-boss] colossus 0x%08x target -> player %d (%s) after %.1f s obj 0x%08x\n",
                     static_cast<unsigned>(obj), next + 1, why, m.clock - m.since,
                     static_cast<unsigned>(players[next]));
        m.chosen = next;
        m.since = m.clock;
        m.rodeAt = -1.0e9f;
        m.rival = -1;
    }
    if (coop::playerOfObject(obj) != next) {
        if (next == 0)
            coopUntagObject(obj);
        else
            coopTagObject(obj, next);
    }
    aom_netTargetMoves(next);
    return players[next];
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

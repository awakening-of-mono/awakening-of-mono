#pragma once
// frame_interpolation (PC setting, no PS2 equivalent) across a heap garbage move: the rigid, skinned, cloth and shadow
// interpolation keys hold the addresses the tick queued its draws with, before the tick's garbage moves
// (aomcc_iosGarbageCallback), so they follow those moves once the tick has paired (GsMeshBackend::submitLayered),
// and the next tick's draws, queued at the new addresses, pair with them.
// AOM_GC_NO_FOLLOW leaves them behind; AOM_DIAG_GCFOLLOW logs what followed and, the tick after, how many followed
// rigid and skinned keys were drawn and paired. Host state only.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "rigid_interp_backend.h"
#include "skin_interp_backend.h"
#include "cloth_interp_backend.h"
#include "shadow_interp_backend.h"

namespace manager {

// A heap garbage move of an NMO or NSO module's XFF image, [lo, hi) to `to`.
struct GcMove {
    std::uint32_t lo, hi, to;
};

// Moves each entry of `m` whose key `to` changes to its new key, over the entry there (into `displaced` when a pair
// may point at it). Returns how many keys change; with `apply` false none moves.
template <class Map, class To>
std::uint32_t gcRekey(Map& m, To to, bool apply, std::vector<typename Map::node_type>* displaced = nullptr) {
    std::vector<typename Map::node_type> moved;
    std::uint32_t n = 0;
    for (auto it = m.begin(); it != m.end();) {
        const auto k = to(it->first);
        if (k == it->first) {
            ++it;
            continue;
        }
        ++n;
        if (!apply) {
            ++it;
            continue;
        }
        moved.push_back(m.extract(it++));
        moved.back().key() = k;
    }
    for (auto& node : moved) {
        if (auto at = m.find(node.key()); at != m.end()) {
            if (displaced)
                displaced->push_back(m.extract(at));
            else
                m.erase(at);
        }
        m.insert(std::move(node));
    }
    return n;
}

// After a tick's pairing: its garbage moves `moves` (one coop half's) applied to that half's keys, then cleared.
inline void gcFollowInterp(std::vector<GcMove>& moves, std::uint32_t tick, RigidInterp& rigid, SkinInterp& skin,
                           ClothInterp& cloth, ShadowInterp& shadows) {
    static const bool s_off = std::getenv("AOM_GC_NO_FOLLOW") != nullptr;
    static const bool s_diag = std::getenv("AOM_DIAG_GCFOLLOW") != nullptr;
    static std::vector<std::uint64_t> s_watchRigid, s_watchSkin;  // the keys followed last tick
    if (s_diag && (!s_watchRigid.empty() || !s_watchSkin.empty())) {
        std::uint32_t drawn[2] = {}, paired[2] = {};
        for (std::uint64_t k : s_watchRigid)
            if (auto it = rigid.views[rigid.view].map.find(k); it != rigid.views[rigid.view].map.end()) {
                ++drawn[0];
                paired[0] += it->second.pair >= 0 ? 1u : 0u;
            }
        for (std::uint64_t k : s_watchSkin)
            if (auto it = skin.views[skin.view].map.find(k); it != skin.views[skin.view].map.end()) {
                ++drawn[1];
                paired[1] += it->second.pair >= 0 ? 1u : 0u;
            }
        std::fprintf(stderr,
                     "[gc-follow] after tick=%u rigid followed=%zu drawn=%u paired=%u skin followed=%zu drawn=%u "
                     "paired=%u\n",
                     tick, s_watchRigid.size(), drawn[0], paired[0], s_watchSkin.size(), drawn[1], paired[1]);
        s_watchRigid.clear();
        s_watchSkin.clear();
    }
    if (moves.empty())
        return;
    std::uint32_t n[4] = {};
    for (const GcMove& mv : moves) {
        const auto at = [&mv](std::uint32_t a) { return a >= mv.lo && a < mv.hi ? a - mv.lo + mv.to : a; };
        const auto both = [&at](std::uint64_t k) {
            return static_cast<std::uint64_t>(at(static_cast<std::uint32_t>(k >> 32))) << 32 |
                   at(static_cast<std::uint32_t>(k));
        };
        const auto high = [&at](std::uint64_t k) {
            return static_cast<std::uint64_t>(at(static_cast<std::uint32_t>(k >> 32))) << 32 | (k & 0xffffffffu);
        };
        if (s_diag) {
            for (const auto& e : rigid.views[rigid.view].map)
                if (both(e.first) != e.first)
                    s_watchRigid.push_back(both(e.first));
            for (const auto& e : skin.views[skin.view].map)
                if (both(e.first) != e.first)
                    s_watchSkin.push_back(both(e.first));
        }
        for (int v = 0; v < ::kernel::CameraInterp::kViews; ++v) {
            n[0] += gcRekey(rigid.views[v].map, both, !s_off);
            n[1] += gcRekey(skin.views[v].map, both, !s_off, &skin.displaced);
            n[2] += gcRekey(cloth.views[v].map, at, !s_off);
            n[3] += gcRekey(shadows.views[v].map, high, !s_off);
        }
    }
    if (s_diag)
        std::fprintf(stderr, "[gc-follow] tick=%u moves=%zu rigid=%u skin=%u cloth=%u shadow=%u%s\n", tick,
                     moves.size(), n[0], n[1], n[2], n[3], s_off ? " (not followed)" : "");
    moves.clear();
}

}  // namespace manager

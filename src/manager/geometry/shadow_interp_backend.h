#pragma once
// Shadow volume caster interpolation (PC setting frame_interpolation, no PS2 equivalent).
// Each shadow batch of a held tick keeps its vertices' near and
// far ends in world space, keyed by (the data its chain last referenced, batch in the chain) per view player. A key drawn by
// the view's previous tick with as many vertices is drawn between the two at the rigid draws' alpha. Host state only.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <vector>
#include "../../kernel/render/camera_interp_backend.h"

namespace manager {

struct ShadowInterp {
    using Cam = ::kernel::CameraInterp;

    struct Noted {
        std::uint64_t key = 0;
        std::uint32_t handle = 0;  // the queued batch << 16 | the input in it
        std::vector<float> world;  // per vertex: near xyzw, far xyzw
    };
    struct Prev {
        std::vector<float> world;
        bool ambiguous = false;
    };
    struct ViewKeys {
        bool valid = false;
        std::uint32_t tick = 0;
        std::unordered_map<std::uint64_t, Prev> map;
    };

    ViewKeys views[Cam::kViews];
    std::vector<Noted> pending;
    std::uint32_t pendingFrame = 0;
    std::unordered_map<std::uint32_t, std::vector<float>> held;  // handle -> the view's previous tick's world

    struct Counts {
        std::uint32_t batches = 0, paired = 0, still = 0, fresh = 0, noPrev = 0, ambiguous = 0, shape = 0, jump = 0;
    } counts;

    static bool disabled() {
        static const bool s_off = std::getenv("AOM_INTERP_NO_SHADOWS") != nullptr;
        return s_off;
    }
    static std::uint64_t keyOf(std::uint32_t ref, std::uint32_t ordinal) {
        return (static_cast<std::uint64_t>(ref) << 32) | ordinal;
    }

    void note(std::uint32_t frameNo, Noted&& n) {
        if (pendingFrame != frameNo) {
            pending.clear();
            pendingFrame = frameNo;
        }
        pending.push_back(std::move(n));
    }

    void pairTick(std::uint32_t frameNo, bool requested, int view, std::uint32_t tick, std::uint32_t prevTick) {
        held.clear();
        counts = {};
        std::vector<Noted> cur;
        if (pendingFrame == frameNo)
            cur.swap(pending);
        pending.clear();
        if (!requested || disabled())
            return;
        view = std::clamp(view, 0, Cam::kViews - 1);
        ViewKeys& vk = views[view];
        const bool havePrev = vk.valid && vk.tick == prevTick && prevTick != 0;
        std::unordered_map<std::uint64_t, Prev> next;
        for (const Noted& n : cur) {
            auto [it, added] = next.try_emplace(n.key);
            if (added)
                it->second.world = n.world;
            else
                it->second.ambiguous = true;
        }
        for (const Noted& n : cur) {
            ++counts.batches;
            if (next[n.key].ambiguous) {
                ++counts.ambiguous;
                continue;
            }
            if (!havePrev) {
                ++counts.noPrev;
                continue;
            }
            const auto it = vk.map.find(n.key);
            if (it == vk.map.end()) {
                ++counts.fresh;
                continue;
            }
            const Prev& p = it->second;
            if (p.ambiguous || p.world.size() != n.world.size()) {
                ++counts.shape;
                continue;
            }
            if (p.world == n.world) {
                ++counts.still;
                continue;
            }
            float moved = 0.0f;
            for (std::size_t i = 0; i < n.world.size(); i += 4) {
                const float dx = n.world[i] - p.world[i], dy = n.world[i + 1] - p.world[i + 1],
                            dz = n.world[i + 2] - p.world[i + 2];
                moved = std::max(moved, dx * dx + dy * dy + dz * dz);
            }
            if (!(std::sqrt(moved) <= Cam::kCutMove)) {
                ++counts.jump;
                continue;
            }
            held[n.handle] = p.world;
            ++counts.paired;
        }
        vk.map.swap(next);
        vk.valid = true;
        vk.tick = tick;
        static const bool s_diag = std::getenv("AOM_DIAG_SHADOWINTERP") != nullptr;
        if (s_diag)
            std::fprintf(stderr,
                         "[shadow-interp] tick=%u view=%d batches=%u paired=%u still=%u fresh=%u noPrev=%u "
                         "ambiguous=%u shape=%u jump=%u\n",
                         tick, view, counts.batches, counts.paired, counts.still, counts.fresh, counts.noPrev,
                         counts.ambiguous, counts.shape, counts.jump);
    }

    const std::vector<float>* prevFor(std::uint32_t handle) const {
        const auto it = held.find(handle);
        return it == held.end() ? nullptr : &it->second;
    }
};

}  // namespace manager

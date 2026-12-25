#pragma once
// Particle interpolation (PC setting frame_interpolation, no PS2 equivalent).
// Each microcode-7 batch of a held tick keeps its
// records; a record whose position is the exact position of one live record of the particle pool is keyed by
// that pool index per view player. A key drawn by the view's previous tick with a smaller age is drawn between
// the two at the rigid draws' alpha. Host state only.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>
#include "../../kernel/render/camera_interp_backend.h"

namespace manager {

struct ParticleInterp {
    using Cam = ::kernel::CameraInterp;

    // One microcode-7 record: position + size, colour, and the sin/cos (or tail, modes 3 and 5) quadword.
    struct Rec {
        float pos[4], col[4], sc[4];
    };
    struct Noted {
        std::uint32_t slot = 0;  // ParticleVu1Backend::arena index
        std::int32_t mode = 0;
        std::vector<Rec> recs;
        std::vector<std::int32_t> ids;  // particle pool index, -1: none
        std::vector<float> ages;
    };
    struct Held {
        std::vector<Rec> prev;
        std::vector<std::uint8_t> has;
    };
    struct Prev {
        Rec r;
        float age = 0.0f;
        bool ambiguous = false;
    };
    struct ViewKeys {
        bool valid = false;
        std::uint32_t tick = 0;
        std::unordered_map<std::int32_t, Prev> map;
    };

    ViewKeys views[Cam::kViews];
    std::vector<Noted> pending;
    std::uint32_t pendingFrame = 0;
    std::unordered_map<std::uint32_t, Held> held;

    struct Counts {
        std::uint32_t recs = 0, noId = 0, paired = 0, still = 0, fresh = 0, noPrev = 0, ambiguous = 0, reborn = 0,
                      jump = 0;
    } counts;
    std::uint32_t blendedBatches = 0, refacedBatches = 0;

    static bool disabled() {
        static const bool s_off = std::getenv("AOM_INTERP_NO_PARTICLES") != nullptr;
        return s_off;
    }

    void note(std::uint32_t frameNo, Noted&& n) {
        if (pendingFrame != frameNo) {
            pending.clear();
            pendingFrame = frameNo;
        }
        pending.push_back(std::move(n));
    }

    // At the held tick's submission: pairs this tick's records with the view's keys from the tick the
    // camera's previous key came from. `requested` is the rigid draws' (the camera blends).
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
        std::unordered_map<std::int32_t, Prev> next;
        for (const Noted& n : cur)
            for (std::size_t i = 0; i < n.recs.size(); ++i) {
                if (n.ids[i] < 0)
                    continue;
                auto [it, added] = next.try_emplace(n.ids[i]);
                if (added) {
                    it->second.r = n.recs[i];
                    it->second.age = n.ages[i];
                } else if (std::memcmp(&it->second.r, &n.recs[i], sizeof(Rec)) != 0) {
                    it->second.ambiguous = true;
                }
            }
        static const char* const s_env = std::getenv("AOM_DIAG_PTCLINTERP");
        for (const Noted& n : cur) {
            Held h;
            bool any = false;
            for (std::size_t i = 0; i < n.recs.size(); ++i) {
                ++counts.recs;
                const std::int32_t id = n.ids[i];
                if (id < 0) {
                    ++counts.noId;
                    continue;
                }
                if (next[id].ambiguous) {
                    ++counts.ambiguous;
                    continue;
                }
                if (!havePrev) {
                    ++counts.noPrev;
                    continue;
                }
                const auto it = vk.map.find(id);
                if (it == vk.map.end()) {
                    ++counts.fresh;
                    continue;
                }
                const Prev& p = it->second;
                if (p.ambiguous) {
                    ++counts.ambiguous;
                    continue;
                }
                if (!(p.age < n.ages[i])) {
                    ++counts.reborn;
                    continue;
                }
                const Rec& r = n.recs[i];
                if (std::memcmp(&p.r, &r, sizeof(Rec)) == 0) {
                    ++counts.still;
                    continue;
                }
                const float dx = r.pos[0] - p.r.pos[0], dy = r.pos[1] - p.r.pos[1], dz = r.pos[2] - p.r.pos[2];
                if (!(std::sqrt(dx * dx + dy * dy + dz * dz) <= Cam::kCutMove)) {
                    ++counts.jump;
                    continue;
                }
                if (!any) {
                    h.prev.resize(n.recs.size());
                    h.has.assign(n.recs.size(), 0);
                    any = true;
                }
                h.prev[i] = p.r;
                h.has[i] = 1;
                ++counts.paired;
            }
            if (any)
                held[n.slot] = std::move(h);
        }
        vk.map.swap(next);
        vk.valid = true;
        vk.tick = tick;
        if (s_env != nullptr)
            std::fprintf(stderr,
                         "[ptcl-interp] tick=%u view=%d batches=%zu recs=%u paired=%u still=%u fresh=%u noPrev=%u "
                         "noId=%u ambiguous=%u reborn=%u jump=%u blendedBatches=%u refaced=%u\n",
                         tick, view, cur.size(), counts.recs, counts.paired, counts.still, counts.fresh, counts.noPrev,
                         counts.noId, counts.ambiguous, counts.reborn, counts.jump, blendedBatches, refacedBatches);
    }

    const Held* heldFor(std::uint32_t slot) const {
        const auto it = held.find(slot);
        return it == held.end() ? nullptr : &it->second;
    }

    // Record `r` between the view's previous tick (`p`) and this one at `t`. Mode 7's atlas cell (sc.zw) is
    // the tick's; modes 3 and 5 carry the streak's tail in sc.xyz, the others sin/cos in sc.xy.
    static Rec lerp(const Rec& p, const Rec& r, float t, std::int32_t mode) {
        Rec o = r;
        for (int k = 0; k < 4; ++k) {
            o.pos[k] = p.pos[k] + (r.pos[k] - p.pos[k]) * t;
            o.col[k] = p.col[k] + (r.col[k] - p.col[k]) * t;
        }
        if (mode == 3 || mode == 5) {
            for (int k = 0; k < 3; ++k)
                o.sc[k] = p.sc[k] + (r.sc[k] - p.sc[k]) * t;
        } else {
            const float s = p.sc[0] + (r.sc[0] - p.sc[0]) * t, c = p.sc[1] + (r.sc[1] - p.sc[1]) * t;
            const float la = std::sqrt(p.sc[0] * p.sc[0] + p.sc[1] * p.sc[1]);
            const float lb = std::sqrt(r.sc[0] * r.sc[0] + r.sc[1] * r.sc[1]);
            const float l = std::sqrt(s * s + c * c);
            if (l > 1.0e-6f) {
                const float k = (la + (lb - la) * t) / l;
                o.sc[0] = s * k;
                o.sc[1] = c * k;
            }
        }
        return o;
    }
};

}  // namespace manager

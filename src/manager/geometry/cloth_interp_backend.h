#pragma once
// Cloth vertex interpolation (PC setting frame_interpolation, no PS2 equivalent).
// Each meshDisp of a held tick copies its grid's positions and normals to world space, keyed by the
// mesh object per view player. A grid drawn by the view's previous tick with the same rows and columns
// is drawn between the two copies at the rigid draws' alpha. Host state only; the game's other flip
// buffer is never read.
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

struct ClothInterp {
    using Cam = ::kernel::CameraInterp;

    // World-space position xyz and normal xyz per vertex.
    struct Grid {
        std::uint32_t meshObj = 0;
        std::int32_t rows = 0, cols = 0;
        std::vector<float> world;
        std::vector<float> prev;  // the view's previous tick's `world`, empty when not paired
        bool ambiguous = false;   // displayed twice in one tick
    };
    struct ViewKeys {
        bool valid = false;
        std::uint32_t tick = 0;
        std::unordered_map<std::uint32_t, Grid> map;
    };

    ViewKeys views[Cam::kViews];
    std::vector<Grid> pending;  // this tick's meshDisp copies, in disp order
    std::uint32_t pendingFrame = 0;
    std::vector<Grid> held;  // the held tick's copies, paired
    std::uint32_t heldSerial = 0, pendingSerial = 1;

    struct Counts {
        std::uint32_t grids = 0, paired = 0, still = 0, fresh = 0, noPrev = 0, ambiguous = 0, shape = 0, jump = 0;
    } counts;
    std::uint32_t blendedDraws = 0;

    static bool disabled() {
        static const bool s_off = std::getenv("AOM_INTERP_NO_CLOTH") != nullptr;
        return s_off;
    }

    // From meshDisp: keeps the grid's drawn positions and normals, both mapped to world by `place`
    // (row vectors, the draw's transform). Returns the copy's index for the replay, -1 when not kept.
    std::int32_t note(std::uint32_t frameNo, std::uint32_t meshObj, std::int32_t rows, std::int32_t cols,
                      const float* pos, std::size_t posStride, const float* nrm, std::size_t nrmStride,
                      const float* place) {
        if (disabled())
            return -1;
        if (pendingFrame != frameNo) {
            pending.clear();
            pendingFrame = frameNo;
        }
        Grid g;
        g.meshObj = meshObj;
        g.rows = rows;
        g.cols = cols;
        const std::size_t n = static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols);
        g.world.resize(n * 6u);
        for (std::size_t i = 0; i < n; ++i) {
            const float* p = pos + i * posStride;
            const float* q = nrm + i * nrmStride;
            float* o = g.world.data() + i * 6u;
            for (int k = 0; k < 3; ++k) {
                o[k] = p[0] * place[k] + p[1] * place[4 + k] + p[2] * place[8 + k] + place[12 + k];
                o[3 + k] = q[0] * place[k] + q[1] * place[4 + k] + q[2] * place[8 + k];
            }
        }
        pending.push_back(std::move(g));
        return static_cast<std::int32_t>(pending.size() - 1);
    }
    std::uint32_t serialOfPending() const { return pendingSerial; }

    // At the held tick's submission: pairs this tick's copies with the view's copies from the tick
    // the camera's previous key came from. `requested` is the rigid draws' (the camera blends).
    void pairTick(std::uint32_t frameNo, bool requested, int view, std::uint32_t tick, std::uint32_t prevTick) {
        held.clear();
        heldSerial = pendingSerial++;
        counts = {};
        if (pendingFrame != frameNo)
            pending.clear();
        held.swap(pending);
        if (!requested || disabled()) {
            held.clear();
            return;
        }
        view = std::clamp(view, 0, Cam::kViews - 1);
        ViewKeys& vk = views[view];
        const bool havePrev = vk.valid && vk.tick == prevTick && prevTick != 0;
        std::unordered_map<std::uint32_t, std::size_t> seen;
        for (std::size_t i = 0; i < held.size(); ++i) {
            const auto [it, added] = seen.try_emplace(held[i].meshObj, i);
            if (!added) {
                held[i].ambiguous = true;
                held[it->second].ambiguous = true;
            }
        }
        static const char* const s_env = std::getenv("AOM_DIAG_CLOTHINTERP");
        static const bool s_diag = s_env != nullptr;
        static const bool s_pairs = s_env != nullptr && std::strcmp(s_env, "2") == 0;
        for (Grid& g : held) {
            ++counts.grids;
            if (g.ambiguous) {
                ++counts.ambiguous;
                continue;
            }
            if (!havePrev) {
                ++counts.noPrev;
                continue;
            }
            const auto it = vk.map.find(g.meshObj);
            if (it == vk.map.end()) {
                ++counts.fresh;
                continue;
            }
            const Grid& p = it->second;
            if (p.ambiguous || p.rows != g.rows || p.cols != g.cols || p.world.size() != g.world.size()) {
                ++counts.shape;
                continue;
            }
            if (p.world == g.world) {
                ++counts.still;
                continue;
            }
            float moved = 0.0f;
            for (std::size_t i = 0; i < g.world.size(); i += 6) {
                const float dx = g.world[i] - p.world[i], dy = g.world[i + 1] - p.world[i + 1],
                            dz = g.world[i + 2] - p.world[i + 2];
                moved = std::max(moved, dx * dx + dy * dy + dz * dz);
            }
            moved = std::sqrt(moved);
            if (!(moved <= Cam::kCutMove)) {
                ++counts.jump;
                continue;
            }
            g.prev = p.world;
            ++counts.paired;
            if (s_pairs)
                std::fprintf(stderr, "[cloth-interp] pair tick=%u mesh=0x%08x %dx%d moved=%.4f\n", tick,
                             static_cast<unsigned>(g.meshObj), g.rows, g.cols, moved);
        }
        vk.map.clear();
        for (const Grid& g : held) {
            auto [it, added] = vk.map.try_emplace(g.meshObj);
            if (added) {
                it->second.meshObj = g.meshObj;
                it->second.rows = g.rows;
                it->second.cols = g.cols;
                it->second.world = g.world;
            }
            it->second.ambiguous |= g.ambiguous || !added;
        }
        vk.valid = true;
        vk.tick = tick;
        if (s_diag)
            std::fprintf(stderr,
                         "[cloth-interp] tick=%u view=%d grids=%u still=%u paired=%u fresh=%u noPrev=%u ambiguous=%u "
                         "shape=%u jump=%u blendedDraws=%u\n",
                         tick, view, counts.grids, counts.still, counts.paired, counts.fresh, counts.noPrev,
                         counts.ambiguous, counts.shape, counts.jump, blendedDraws);
    }

    // The held tick's copy `idx` at `alpha`, back in its draw's record space (`placeInv`, the inverse of
    // the `place` it was noted with): writes positions to `pos` and normals to `nrm` with their strides.
    // False draws the tick's own vertices.
    bool blend(std::uint32_t serial, std::int32_t idx, float alpha, const float* placeInv, float* pos,
               std::size_t posStride, float* nrm, std::size_t nrmStride) {
        if (!(alpha < 1.0f) || serial != heldSerial || idx < 0 || static_cast<std::size_t>(idx) >= held.size())
            return false;
        const Grid& g = held[static_cast<std::size_t>(idx)];
        if (g.prev.empty())
            return false;
        const float t = std::max(alpha, 0.0f);
        const std::size_t n = g.world.size() / 6u;
        for (std::size_t i = 0; i < n; ++i) {
            const float* a = g.prev.data() + i * 6u;
            const float* b = g.world.data() + i * 6u;
            float w[6];
            for (int k = 0; k < 6; ++k)
                w[k] = a[k] + (b[k] - a[k]) * t;
            const float la = std::sqrt(a[3] * a[3] + a[4] * a[4] + a[5] * a[5]);
            const float lb = std::sqrt(b[3] * b[3] + b[4] * b[4] + b[5] * b[5]);
            const float lw = std::sqrt(w[3] * w[3] + w[4] * w[4] + w[5] * w[5]);
            if (lw > 1.0e-6f) {
                const float s = (la + (lb - la) * t) / lw;
                w[3] *= s;
                w[4] *= s;
                w[5] *= s;
            }
            float* p = pos + i * posStride;
            float* q = nrm + i * nrmStride;
            for (int k = 0; k < 3; ++k) {
                p[k] = w[0] * placeInv[k] + w[1] * placeInv[4 + k] + w[2] * placeInv[8 + k] + placeInv[12 + k];
                q[k] = w[3] * placeInv[k] + w[4] * placeInv[4 + k] + w[5] * placeInv[8 + k];
            }
        }
        static const char* const s_env = std::getenv("AOM_DIAG_CLOTHINTERP");
        if (s_env != nullptr && std::strcmp(s_env, "2") == 0) {
            const float* a = g.prev.data();
            const float* b = g.world.data();
            // `drawn` is in the draw's record space: world for cloth, the tick's camera space for the ribbon.
            std::fprintf(stderr,
                         "[cloth-interp] blend mesh=0x%08x alpha=%.3f v0 prev=(%.4f,%.4f,%.4f) tick=(%.4f,%.4f,%.4f) "
                         "drawn=(%.4f,%.4f,%.4f)\n",
                         static_cast<unsigned>(g.meshObj), t, a[0], a[1], a[2], b[0], b[1], b[2], pos[0], pos[1],
                         pos[2]);
        }
        ++blendedDraws;
        return true;
    }
};

inline ClothInterp& clothInterp() {
    static ClothInterp instance;
    return instance;
}

}  // namespace manager

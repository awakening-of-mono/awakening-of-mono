#pragma once
// Rigid model matrix interpolation (PC setting frame_interpolation, no PS2 equivalent).
// A rigid draw's world matrix is S x [R|t] (a scale per row, no shear). Each tick keys its view's rigid
// draws by (layout object, mesh resource); a draw keyed on the view's previous tick with another matrix
// is drawn between the two: R slerped, the row scales and t lerped. Host state only.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>
#include "../../kernel/render/camera_interp_backend.h"

namespace manager {

struct RigidInterp {
    using Cam = ::kernel::CameraInterp;
    using Mtx = std::array<float, 16>;

    struct Pose {
        float q[4];
        float s[3];
        float t[3];
        float n[16];  // the matrix with its rows normalised
        float det;
    };
    struct Pair {
        Pose a, b;
    };
    struct Entry {
        Mtx m;
        std::int32_t pair = -1;
        bool ambiguous = false;  // drawn with two matrices in one tick
    };
    struct ViewKeys {
        bool valid = false;
        std::uint32_t tick = 0;
        std::unordered_map<std::uint64_t, Entry> map;
    };

    ViewKeys views[Cam::kViews];
    std::unordered_map<std::uint64_t, Entry> next;
    std::vector<Pair> pairs;
    std::vector<Mtx> blended;
    float blendedAt = -1.0f;

    // Set by the runtime: whether the next tick keys its rigid draws, for which view and camera keys.
    bool requested = false;
    int view = 0;
    std::uint32_t tick = 0, prevTick = 0;
    // The alpha the held tick's draws are submitted at; 1 draws the tick's matrices.
    float alpha = 1.0f;

    struct Counts {
        std::uint32_t keys = 0, still = 0, paired = 0, fresh = 0, ambiguous = 0, nonRigid = 0, jump = 0, noPrev = 0;
    } counts;
    std::uint32_t blendedDraws = 0;  // AOM_DIAG_RIGIDINTERP

    static std::uint64_t keyOf(std::int32_t layoutObj, std::int32_t meshResource) {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(layoutObj)) << 32) |
               static_cast<std::uint32_t>(meshResource);
    }

    void request(int v, std::uint32_t t, std::uint32_t p) {
        requested = true;
        view = std::clamp(v, 0, Cam::kViews - 1);
        tick = t;
        prevTick = p;
    }

    void note(std::int32_t layoutObj, std::int32_t meshResource, const Mtx& m) {
        auto [it, added] = next.try_emplace(keyOf(layoutObj, meshResource));
        if (added)
            it->second.m = m;
        else if (it->second.m != m)
            it->second.ambiguous = true;
    }

    static bool decompose(const float* m, Pose& p) {
        if (m[3] != 0.0f || m[7] != 0.0f || m[11] != 0.0f || m[15] != 1.0f)
            return false;
        std::memset(p.n, 0, sizeof(p.n));
        p.n[15] = 1.0f;
        for (int i = 0; i < 3; ++i) {
            const float s = std::sqrt(m[i * 4] * m[i * 4] + m[i * 4 + 1] * m[i * 4 + 1] + m[i * 4 + 2] * m[i * 4 + 2]);
            if (!(s > 1.0e-6f) || !std::isfinite(s))
                return false;
            p.s[i] = s;
            for (int j = 0; j < 3; ++j)
                p.n[i * 4 + j] = m[i * 4 + j] / s;
            p.t[i] = m[12 + i];
        }
        if (!Cam::rigid(p.n, p.det))
            return false;
        float r[3][3];
        Cam::rotation(p.n, p.det, r);
        Cam::quatOf(r, p.q);
        return true;
    }

    // Pairs the keys noted for this tick with the view's keys from the camera's previous key, then
    // keeps them as the view's keys.
    void pairTick() {
        requested = false;
        counts = {};
        pairs.clear();
        blendedAt = -1.0f;
        ViewKeys& vk = views[view];
        const bool havePrev = vk.valid && vk.tick == prevTick && prevTick != 0;
        // AOM_DIAG_RIGIDINTERP: a line per tick; =2 also a line per pair.
        static const char* const s_env = std::getenv("AOM_DIAG_RIGIDINTERP");
        static const bool s_diag = s_env != nullptr;
        static const bool s_pairs = s_env != nullptr && std::strcmp(s_env, "2") == 0;
        for (auto& [k, e] : next) {
            ++counts.keys;
            if (e.ambiguous) {
                ++counts.ambiguous;
                continue;
            }
            if (!havePrev) {
                ++counts.noPrev;
                continue;
            }
            const auto it = vk.map.find(k);
            if (it == vk.map.end()) {
                ++counts.fresh;
                continue;
            }
            if (it->second.ambiguous) {
                ++counts.ambiguous;
                continue;
            }
            if (it->second.m == e.m) {
                ++counts.still;
                continue;
            }
            Pair pr;
            if (!decompose(it->second.m.data(), pr.a) || !decompose(e.m.data(), pr.b) ||
                (pr.a.det < 0.0f) != (pr.b.det < 0.0f)) {
                ++counts.nonRigid;
                if (s_diag && counts.nonRigid <= 4) {
                    const float* m = e.m.data();
                    std::fprintf(stderr,
                                 "[rigid-interp] nonrigid lc=0x%08x mesh=0x%08x rows=(%.4f %.4f %.4f %.4f | %.4f %.4f "
                                 "%.4f %.4f | %.4f %.4f %.4f %.4f | %.3f %.3f %.3f %.4f)\n",
                                 static_cast<unsigned>(k >> 32), static_cast<unsigned>(k & 0xffffffffu), m[0], m[1],
                                 m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9], m[10], m[11], m[12], m[13], m[14],
                                 m[15]);
                }
                continue;
            }
            const float dx = pr.b.t[0] - pr.a.t[0], dy = pr.b.t[1] - pr.a.t[1], dz = pr.b.t[2] - pr.a.t[2];
            if (!(std::sqrt(dx * dx + dy * dy + dz * dz) <= Cam::kCutMove) ||
                !(Cam::turnDeg(pr.a.n, pr.b.n) <= Cam::kCutTurnDeg)) {
                ++counts.jump;
                continue;
            }
            e.pair = static_cast<std::int32_t>(pairs.size());
            pairs.push_back(pr);
            ++counts.paired;
            if (s_pairs)
                std::fprintf(stderr, "[rigid-interp] pair tick=%u lc=0x%08x mesh=0x%08x moved=%.4f turned=%.3f\n", tick,
                             static_cast<unsigned>(k >> 32), static_cast<unsigned>(k & 0xffffffffu),
                             std::sqrt(dx * dx + dy * dy + dz * dz), Cam::turnDeg(pr.a.n, pr.b.n));
        }
        vk.map.swap(next);
        vk.valid = true;
        vk.tick = tick;
        next.clear();
        if (s_diag)
            std::fprintf(stderr,
                         "[rigid-interp] tick=%u view=%d keys=%u still=%u paired=%u fresh=%u noPrev=%u ambiguous=%u "
                         "nonRigid=%u jump=%u blendedDraws=%u\n",
                         tick, view, counts.keys, counts.still, counts.paired, counts.fresh, counts.noPrev,
                         counts.ambiguous, counts.nonRigid, counts.jump, blendedDraws);
    }

    std::int32_t pairOf(std::int32_t layoutObj, std::int32_t meshResource) const {
        const auto& map = views[view].map;
        const auto it = map.find(keyOf(layoutObj, meshResource));
        return it == map.end() ? -1 : it->second.pair;
    }

    static void compose(const Pair& p, float t, float* out) {
        float q[4], r[3][3];
        Cam::slerp(p.a.q, p.b.q, t, q);
        Cam::matOf(q, r);
        const bool neg = p.b.det < 0.0f;
        for (int i = 0; i < 3; ++i) {
            const float s = p.a.s[i] + (p.b.s[i] - p.a.s[i]) * t;
            for (int j = 0; j < 3; ++j)
                out[i * 4 + j] = r[i][j] * (j == 2 && neg ? -1.0f : 1.0f) * s;
            out[i * 4 + 3] = 0.0f;
            out[12 + i] = p.a.t[i] + (p.b.t[i] - p.a.t[i]) * t;
        }
        out[15] = 1.0f;
    }

    // The matrix a draw of pair `pair` is submitted with at the current alpha.
    const float* matrix(std::int32_t pair, const float* tickMtx) {
        if (pair < 0 || !(alpha < 1.0f))
            return tickMtx;
        if (blendedAt != alpha) {
            blended.resize(pairs.size());
            for (size_t k = 0; k < pairs.size(); ++k)
                compose(pairs[k], alpha, blended[k].data());
            blendedAt = alpha;
        }
        ++blendedDraws;
        return blended[static_cast<size_t>(pair)].data();
    }
};

}  // namespace manager

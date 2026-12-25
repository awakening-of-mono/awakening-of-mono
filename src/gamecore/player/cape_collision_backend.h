#pragma once
// Cape collision (PC upgrade, setting cape_collision; no PS2 equivalent). After the faithful
// nico_playerMantleOverBodyConstraint step, the mantle's free nodes are pushed out of capsules on Wander's arms,
// legs, shoulders and trunk and out of the step's own two torso cylinders again, with the step's segment-length
// clamp run between the pushes. The faithful step keeps only the two cylinders (radius 0.2) and clamps after its
// push, which leaves nodes inside; it has nothing for the limbs. Off, nothing here runs.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>
#include "../../debug/debug_hooks_backend.h"
#include "../../manager/geometry/geometry_pointer/cloth_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "player_mantle_cloth.h"

namespace gamecore {
namespace cape {

// Capsules on player_A bones. Limb radii: the 90th percentile of player_A.nmo's bind-pose vertex distances from
// the axis (vertices whose largest weight is the segment's bone) plus about 1 cm. The thigh starts 7 cm below
// the hip joint (above it the buttock, which the step's pelvis cylinder holds); the trunk is the back's depth
// behind the spine, not its width; the shoulder capsule spans JOWA_L..JOWA_R over the shoulder blades.
struct Capsule {
    uint8_t a, b;
    float r, from, ext;  // radius; start `from` past a toward b; run on `ext` past b
    const char* name;
};
inline constexpr Capsule kCapsules[] = {
    {1, 2, 0.105f, 0.07f, 0.0f, "thighL"},    {2, 3, 0.075f, 0.0f, 0.0f, "shinL"},
    {5, 6, 0.105f, 0.07f, 0.0f, "thighR"},    {6, 7, 0.075f, 0.0f, 0.0f, "shinR"},
    {14, 15, 0.073f, 0.0f, 0.0f, "uarmL"},    {15, 16, 0.055f, 0.0f, 0.06f, "farmL"},
    {22, 23, 0.073f, 0.0f, 0.0f, "uarmR"},    {23, 24, 0.055f, 0.0f, 0.06f, "farmR"},
    {14, 22, 0.08f, 0.0f, 0.0f, "shoulders"}, {0, 11, 0.065f, 0.0f, 0.0f, "trunk"},
};
inline constexpr int kNumCapsules = static_cast<int>(sizeof(kCapsules) / sizeof(kCapsules[0]));
inline constexpr int kPushRounds = 4;                  // pushes per node per pass, while one still moves it
inline constexpr int kIterations = 2;                  // push + clamp rounds before the last push
inline constexpr float kCylR = 0x1.9999980000000p-3f;  // the faithful step's cylinder radius (0x3e4ccccc)

struct M4 {
    float m[4][4];
};
inline void xform(const M4& a, const float* p, float* o) {  // row vector p (w 1) times a
    for (int j = 0; j < 3; ++j)
        o[j] = p[0] * a.m[0][j] + p[1] * a.m[1][j] + p[2] * a.m[2][j] + a.m[3][j];
}
inline M4 rigidInverse(const M4& a) {
    M4 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r.m[i][j] = a.m[j][i];
    for (int j = 0; j < 3; ++j)
        r.m[3][j] = -(a.m[3][0] * a.m[j][0] + a.m[3][1] * a.m[j][1] + a.m[3][2] * a.m[j][2]);
    r.m[3][3] = 1.0f;
    return r;
}

// The faithful step's two cylinder frames (its mA / mB at fr+0xa0 / fr+0xe0, translated to ptA / ptB) and
// their inverses, from the same palette and parameters.
struct Frames {
    M4 fwd[2], inv[2];
};
inline Frames cylinderFrames(const uint8_t* lc, const MantleClothParams* cp) {
    const uint32_t pal = reinterpret_cast<const ::manager::LayoutClass*>(lc)->nodeMatrices2.addr;
    const float f20 = static_cast<float>(cp->side) * 0x1.999998p-3f;
    Frames f{};
    const int bones[2] = {10, 0};
    for (int k = 0; k < 2; ++k) {
        M4 b;
        std::memcpy(&b, ::kernel::ps2mem::ps2ptr<uint8_t>(pal + static_cast<uint32_t>(bones[k]) * 0x40u), 64);
        const float z[3] = {0.0f, 0.0f, k == 0 ? cp->boneAOffsetZ : cp->boneBOffsetZ};
        xform(b, z, b.m[3]);
        const int16_t ang = k == 0 ? cp->boneARotX : cp->boneBRotX;
        const float c = ::kernel::iosGetTableCos(ang), s = ::kernel::iosGetTableSin(ang);
        M4 r = b;
        for (int j = 0; j < 4; ++j) {
            r.m[1][j] = c * b.m[1][j] + s * b.m[2][j];
            r.m[2][j] = -s * b.m[1][j] + c * b.m[2][j];
        }
        const float y[3] = {0.0f, (k == 0 ? cp->pushA : cp->pushB) - f20, 0.0f};
        xform(r, y, r.m[3]);
        f.fwd[k] = r;
        f.inv[k] = rigidInverse(r);
    }
    return f;
}

// The joints: lc+0x15c holds one world matrix per bone (row 3 the joint), as aomcc_cloth_legColliders reads it.
struct Seg {
    float a[3], ab[3], len2, r;
};
inline int capsuleSegments(const uint8_t* lc, Seg* out) {
    const uint32_t mats = reinterpret_cast<const ::manager::LayoutClass*>(lc)->nodeMatrices4.addr;
    if (mats < 0x10000u)
        return 0;
    auto joint = [&](int b) { return ::kernel::ps2mem::ps2ptr<float>(mats + static_cast<uint32_t>(b) * 0x40u) + 12; };
    int n = 0;
    for (const Capsule& c : kCapsules) {
        const float* a = joint(c.a);
        const float* b = joint(c.b);
        Seg& s = out[n];
        float d[3], d2 = 0.0f;
        for (int k = 0; k < 3; ++k) {
            d[k] = b[k] - a[k];
            d2 += d[k] * d[k];
        }
        const float len = std::sqrt(d2);
        if (len < 1e-4f)
            continue;
        const float span = len - c.from + c.ext;
        for (int k = 0; k < 3; ++k) {
            s.a[k] = a[k] + d[k] * (c.from / len);
            s.ab[k] = d[k] * (span / len);
        }
        s.len2 = span * span;
        s.r = c.r;
        ++n;
    }
    return n;
}

// Depth of p inside capsule s (<= 0 outside) and the surface point it is pushed to.
inline float capsuleDepth(const Seg& s, const float* p, float* onSurface) {
    float ap[3] = {p[0] - s.a[0], p[1] - s.a[1], p[2] - s.a[2]};
    float t = (ap[0] * s.ab[0] + ap[1] * s.ab[1] + ap[2] * s.ab[2]) / s.len2;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    float d[3] = {ap[0] - t * s.ab[0], ap[1] - t * s.ab[1], ap[2] - t * s.ab[2]};
    const float dist = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (dist >= s.r || dist < 1e-6f)
        return dist < 1e-6f ? 0.0f : s.r - dist;
    if (onSurface)
        for (int k = 0; k < 3; ++k)
            onSurface[k] = s.a[k] + t * s.ab[k] + d[k] * (s.r / dist);
    return s.r - dist;
}
inline float cylinderDepth(const Frames& f, int k, const float* p, float* onSurface) {
    float lp[3];
    xform(f.inv[k], p, lp);
    if (!(lp[2] < 0.0f))
        return 0.0f;
    const float r2 = lp[0] * lp[0] + lp[1] * lp[1];
    if (r2 >= kCylR * kCylR || r2 < 1e-12f)
        return 0.0f;
    const float rr = std::sqrt(r2);
    if (onSurface) {
        lp[0] *= kCylR / rr;
        lp[1] *= kCylR / rr;
        xform(f.fwd[k], lp, onSurface);
    }
    return kCylR - rr;
}

struct Chain {
    int rows = 0, cols = 0;
    uint32_t strands = 0;
    float rest = 0.0f;
    float* node(int r, int c) const {
        const uint32_t cur =
            static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::ClothStrand>(strands)[r].curPositions);
        return ::kernel::ps2mem::ps2ptr<float>(cur + static_cast<uint32_t>(c) * 16u);
    }
};
inline Chain chainOf(const uint8_t* clothNode) {
    Chain ch;
    const uint32_t def = *reinterpret_cast<const uint32_t*>(clothNode);
    ch.rows = ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(def)->strandCount;
    ch.cols = ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(def)->nodeCount;
    ch.strands = static_cast<uint32_t>(reinterpret_cast<const ::manager::ClothChain*>(clothNode)->strands);
    const uint32_t rowTable0 =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(def)->strandAnchorTable);
    ch.rest = *::kernel::ps2mem::ps2ptr<float>(rowTable0 + 4u);  // the step's segScale
    return ch;
}

// A converted character's dropped mantle (collapse_cls, character_convert_backend.cpp) hangs every strand
// from one point and draws nothing; pushing its nodes apart would give the collapsed mesh an area.
inline bool collapsed(const Chain& ch) {
    const float* a = ch.node(0, 0);
    for (int r = 1; r < ch.rows; ++r) {
        const float* b = ch.node(r, 0);
        const float d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > 1e-4f)
            return false;
    }
    return true;
}

inline void pushOut(const Chain& ch, const Frames& f, const Seg* segs, int nSegs) {
    for (int r = 0; r < ch.rows; ++r)
        for (int c = 1; c < ch.cols; ++c) {
            float* p = ch.node(r, c);
            // A node in the crease of two volumes is pushed from one into the other; a few rounds settle it there.
            for (int round = 0; round < kPushRounds; ++round) {
                bool moved = false;
                for (int k = 0; k < 2; ++k)
                    moved |= cylinderDepth(f, k, p, p) > 0.0f;
                for (int s = 0; s < nSegs; ++s)
                    moved |= capsuleDepth(segs[s], p, p) > 0.0f;
                if (!moved)
                    break;
            }
        }
}
// The step's own clamp: a node further than the rest length from the one above it is pulled back to it.
inline void clampLengths(const Chain& ch) {
    for (int r = 0; r < ch.rows; ++r)
        for (int c = 1; c < ch.cols; ++c) {
            const float* a = ch.node(r, c - 1);
            float* b = ch.node(r, c);
            const float d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
            const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            if (len > ch.rest && len > 1e-6f)
                for (int k = 0; k < 3; ++k)
                    b[k] = a[k] + d[k] * (ch.rest / len);
        }
}

inline void collide(uint8_t* clothNode, uint8_t* lc, const void* clothParams) {
    const MantleClothParams* const cp = static_cast<const MantleClothParams*>(clothParams);
    if (reinterpret_cast<const ::manager::LayoutClass*>(lc)->nodeMatrices2.addr < 0x10000u)
        return;
    // A cutscene's own cape collision (the demo-addition collisions) is left as the step made it.
    const int16_t side = cp->side;
    if ((side > 0 && mantleDemoCollisionPos() != 0) || (side < 0 && mantleDemoCollisionNeg() != 0))
        return;
    const Chain ch = chainOf(clothNode);
    if (ch.rows <= 1 || ch.cols <= 1 || !(ch.rest > 0.0f) || collapsed(ch))
        return;
    Seg segs[kNumCapsules];
    const int nSegs = capsuleSegments(lc, segs);
    const Frames f = cylinderFrames(lc, cp);
    for (int i = 0; i < kIterations; ++i) {
        pushOut(ch, f, segs, nSegs);
        clampLengths(ch);
    }
    pushOut(ch, f, segs, nSegs);
}

// AOM_DIAG_CAPE: one line per step, after it (and after collide when cape_collision is on): nodes deeper than
// 1 mm inside the step's cylinders and inside the capsules, the deepest of each, the per-capsule counts, and
// the mean second difference of the node positions (frame to frame), which shows a jitter.
inline void measureCollision(uint8_t* clothNode, uint8_t* lc, const void* clothParams, double collideUs) {
    const MantleClothParams* const cp = static_cast<const MantleClothParams*>(clothParams);
    if (reinterpret_cast<const ::manager::LayoutClass*>(lc)->nodeMatrices2.addr < 0x10000u)
        return;
    const Chain ch = chainOf(clothNode);
    if (ch.rows <= 1 || ch.cols <= 1 || collapsed(ch))
        return;
    Seg segs[kNumCapsules];
    const int nSegs = capsuleSegments(lc, segs);
    const Frames f = cylinderFrames(lc, cp);
    static int s_dumps = 0;
    if (s_dumps < 2 && nSegs > 0) {
        ++s_dumps;
        for (int s = 0; s < nSegs; ++s)
            AOM_DBG_ERR("[cape-seg] %s a=(%.3f,%.3f,%.3f) len=%.3f r=%.3f\n", kCapsules[s].name,
                        static_cast<double>(segs[s].a[0]), static_cast<double>(segs[s].a[1]),
                        static_cast<double>(segs[s].a[2]), static_cast<double>(std::sqrt(segs[s].len2)),
                        static_cast<double>(segs[s].r));
    }
    int nCyl = 0, nCap = 0, nTot = 0, per[kNumCapsules] = {};
    float maxCyl = 0.0f, maxCap = 0.0f;
    struct Hist {
        std::vector<float> p1, p2;
    };
    static std::unordered_map<const uint8_t*, Hist> s_hist;
    Hist& h = s_hist[clothNode];
    const size_t n = static_cast<size_t>(ch.rows) * static_cast<size_t>(ch.cols) * 3u;
    std::vector<float> now(n);
    double acc = 0.0;
    for (int r = 0; r < ch.rows; ++r)
        for (int c = 0; c < ch.cols; ++c) {
            const float* p = ch.node(r, c);
            const size_t o = (static_cast<size_t>(r) * ch.cols + c) * 3u;
            for (int k = 0; k < 3; ++k)
                now[o + k] = p[k];
            if (h.p2.size() == n) {
                float d2 = 0.0f;
                for (int k = 0; k < 3; ++k) {
                    const float a = p[k] - 2.0f * h.p1[o + k] + h.p2[o + k];
                    d2 += a * a;
                }
                acc += std::sqrt(d2);
            }
            if (c == 0)
                continue;
            ++nTot;
            const float dc = std::fmax(cylinderDepth(f, 0, p, nullptr), cylinderDepth(f, 1, p, nullptr));
            if (dc > 0.001f) {
                ++nCyl;
                maxCyl = std::fmax(maxCyl, dc);
            }
            float dk = 0.0f;
            for (int s = 0; s < nSegs; ++s) {
                const float d = capsuleDepth(segs[s], p, nullptr);
                if (d > 0.001f)
                    ++per[s];
                dk = std::fmax(dk, d);
            }
            if (dk > 0.001f) {
                ++nCap;
                maxCap = std::fmax(maxCap, dk);
            }
        }
    h.p2.swap(h.p1);
    h.p1.swap(now);
    char list[256];
    int w = 0;
    for (int s = 0; s < nSegs && w < 200; ++s)
        w += std::snprintf(list + w, sizeof(list) - w, "%s%d", s ? "," : "", per[s]);
    list[w] = 0;
    const uint32_t mats = reinterpret_cast<const ::manager::LayoutClass*>(lc)->nodeMatrices4.addr;
    AOM_DBG_ERR(
        "[cape] f=%lld side=%d nodes=%d cyl=%d max=%.4f cap=%d max=%.4f per=%s acc=%.5f segs=%d m4=%08x us=%.2f\n",
        static_cast<long long>(gcGlobal()->frameCount), cp->side, nTot, nCyl, static_cast<double>(maxCyl), nCap,
        static_cast<double>(maxCap), list, nTot ? acc / (static_cast<double>(ch.rows) * ch.cols) : 0.0, nSegs, mats,
        collideUs);
}

}  // namespace cape
}  // namespace gamecore

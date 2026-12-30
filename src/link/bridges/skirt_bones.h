// PC upgrade (player_character != wander): spring chains on bones the converter appends after the player's
// 29 (character_convert_backend.cpp): the ending's 24 SKIRT bones (six chains of four under KOSI,
// `--skirt bones`) and girl_A_hair's 32 strand bones (eight chains of four under KAO, `--hair bones`). No
// motion keys them, and the ending's are keyed per cut with no native routine behind them, so each chain
// here is verlet nodes at the joints and a tip, pulled toward the pose the bind gives them on the current
// anchor bone, carried with it, held to their segment lengths and a cone about the rest direction. The
// skirt is also pushed out of the thigh and shin capsules the cloth skirt used (cloth_dispatch.h); the
// hair's rest blends from KAO at the root to MUNE at the tip, so a raised head leaves the locks on her
// chest. The result is written to the bones' world matrices (lc+0x158) after GetMotionMatrix and before
// UpdateLayoutClassGeometry builds the palettes. A skeleton of 29 bones, or a game with no converted
// character in play, is never touched.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <utility>
#include "../../kernel/io/nico_overlay_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"

namespace manager {
int GAMEUTIL_get_motion_kind(int objHandle);  // gamecore/camera/cam.h
}  // namespace manager
namespace gamecore {
inline int32_t GAMEUTIL_get_player_obj();  // GAMECORE 0x40108BD0
}  // namespace gamecore

namespace aom_skirt {
struct State;
}
namespace aom_reach {
inline void sheath_on_skirt(uint8_t* cc, const aom_skirt::State& skirt);  // cutscene_reach.h
}

namespace aom_skirt {

using V3 = std::array<float, 3>;
constexpr int kMaxChains = 8, kLinks = 4, kNodes = kLinks + 1;

// In metres of the converted player (her joints x 0.8). thigh / shin: capsule radii; hip: the thigh
// capsule's reach above the hip joint; knee: the overlap at the knee (the cloth skirt's values x 0.8).
struct Params {
    float gravity = 9.8f;     // m/s^2
    float damping = 0.04f;    // share of the velocity lost per 1/60 s
    float stiffness = 0.03f;  // share of the way to the rest pose per 1/60 s, at the tip; x2 at the root
    float carryXZ = 0.8f, carryY = 0.95f;
    float cone = 60.0f;  // degrees off the rest direction a segment may swing (the ending run: 47-72 at the hem)
    float thigh = 0.096f, shin = 0.076f, hip = 0.08f, knee = 0.048f;
    float ring = 1.3f;        // a node may drift from the same node of the next chain round to this x its rest gap
    float frontRing = 1.05f;  // the same between the two front chains
    float coneHard = 95.0f;   // the most a leg's push may carry a segment off its rest direction
    float tip = 1.4f;         // the tip node, in segments past the last joint
    float follow = 0.0f;      // the tip's rest share on the follow bone (0 at the root, linear down the chain)
};

// One set of chains: bone names `fmt` (link number, side) in `sides`, the first link's parent `anchor`.
struct Rig {
    const char* fmt;
    const char* const* sides;
    int chains;
    const char* anchor;
    const char* follow;  // nullptr: the rest is on the anchor alone
    bool legs;           // the skirt's ring and leg capsules
    Params p;
};

constexpr const char* kSkirtSides[] = {"F_R", "F_L", "B_R", "B_L", "S_R", "S_L"};
constexpr const char* kHairSides[] = {"side_L",   "side_R",   "back_L",   "back_R",
                                      "back02_L", "back02_R", "back03_L", "back03_R"};

inline Params hairParams() {
    Params p;
    p.damping = 0.06f;
    p.stiffness = 0.05f;
    p.carryXZ = 1.0f;
    p.carryY = 1.0f;
    p.cone = 75.0f;
    p.tip = 1.0f;
    p.follow = 1.0f;
    return p;
}

struct Chain {
    int bone[kLinks];
};

struct State {
    uint32_t skel = 0;
    int chains = 0, anchor = -1, follow = -1;
    Chain chain[kMaxChains];
    V3 x[kMaxChains][kNodes], xp[kMaxChains][kNodes];
    V3 base{};
    bool live = false;
};

// std::fmax / std::fmin exactly as the UCRT computes them (a NaN yields the other operand, two the second; +0
// beats -0 in fmax, -0 in fmin), inline: MSVC calls fmaxf / fminf out of line, which was most of this file's cost.
inline float fmx(float a, float b) {
    if (a > b)
        return a;
    if (a < b)
        return b;
    if (a != a)
        return b;
    if (b != b)
        return a;
    return std::signbit(a) ? b : a;
}
inline float fmn(float a, float b) {
    if (a < b)
        return a;
    if (a > b)
        return b;
    if (a != a)
        return b;
    if (b != b)
        return a;
    return std::signbit(a) ? a : b;
}
inline V3 sub(const V3& a, const V3& b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
inline V3 add(const V3& a, const V3& b) {
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
inline V3 mul(const V3& a, float s) {
    return {a[0] * s, a[1] * s, a[2] * s};
}
inline float dot(const V3& a, const V3& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
inline V3 cross(const V3& a, const V3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
inline float len(const V3& a) {
    return std::sqrt(dot(a, a));
}
inline V3 unit(const V3& v) {
    const float l = len(v);
    return l > 1e-9f ? mul(v, 1.0f / l) : V3{0, 0, 0};
}

// Row-vector 4x4 (v' = v M, row 3 the translation), the palette's convention.
inline void mat_mul(const float* a, const float* b, float* o) {
    float t[16];
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            t[r * 4 + c] =
                a[r * 4] * b[c] + a[r * 4 + 1] * b[4 + c] + a[r * 4 + 2] * b[8 + c] + a[r * 4 + 3] * b[12 + c];
    std::memcpy(o, t, sizeof t);
}
inline bool mat_inv_affine(const float* m, float* o) {
    const float a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6], g = m[8], h = m[9], i = m[10];
    const float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    if (std::fabs(det) < 1e-12f)
        return false;
    const float k = 1.0f / det;
    const float r[9] = {(e * i - f * h) * k, (c * h - b * i) * k, (b * f - c * e) * k,
                        (f * g - d * i) * k, (a * i - c * g) * k, (c * d - a * f) * k,
                        (d * h - e * g) * k, (b * g - a * h) * k, (a * e - b * d) * k};
    for (int rr = 0; rr < 3; ++rr) {
        for (int cc = 0; cc < 3; ++cc)
            o[rr * 4 + cc] = r[rr * 3 + cc];
        o[rr * 4 + 3] = 0.0f;
    }
    for (int cc = 0; cc < 3; ++cc)
        o[12 + cc] = -(m[12] * r[cc] + m[13] * r[3 + cc] + m[14] * r[6 + cc]);
    o[15] = 1.0f;
    return true;
}
inline const float* mat_at(uint32_t base, int b) {
    return ::kernel::ps2mem::ps2ptr<float>(base + static_cast<uint32_t>(b) * 0x40u);
}
inline V3 row3(const float* m) {
    return {m[12], m[13], m[14]};
}

inline int bone_named(uint32_t rec, int32_t lo, int32_t n, const char* want) {
    for (int32_t b = lo; b < n; ++b) {
        const uint32_t nm = *::kernel::ps2mem::ps2ptr<uint32_t>(rec + static_cast<uint32_t>(b) * 0x40u);
        if (nm >= 0x10000u && std::strcmp(::kernel::ps2mem::ps2ptr<char>(nm), want) == 0)
            return b;
    }
    return -1;
}

// The rig's chains by name in the SKB's records (+0 name, +0x38 parent), top first; every chain or none.
inline int find_chains(uint32_t skel, const Rig& rig, State& st) {
    const int32_t n = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(skel)->nodeCount;
    const uint32_t rec = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(skel)->nodes;
    if (n <= 29 || n > 128 || rec < 0x10000u)
        return 0;
    st.anchor = bone_named(rec, 0, 29, rig.anchor);
    st.follow = rig.follow ? bone_named(rec, 0, 29, rig.follow) : -1;
    if (st.anchor < 0 || (rig.follow && st.follow < 0))
        return 0;
    for (int c = 0; c < rig.chains; ++c) {
        for (int l = 0; l < kLinks; ++l) {
            char want[32];
            std::snprintf(want, sizeof want, rig.fmt, l + 1, rig.sides[c]);
            const int b = bone_named(rec, 29, n, want);
            const int32_t parent = b < 0 ? -2 : ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonNode>(rec)[b].parent;
            if (b < 0 || parent != (l == 0 ? st.anchor : st.chain[c].bone[l - 1]))
                return 0;
            st.chain[c].bone[l] = b;
        }
    }
    return rig.chains;
}

// The capsule push with a side: `out` is the way the cloth faces at this point (out from the skirt's axis at
// rest). A point within r of the leg across `out`, and short of r out along it (or behind the leg), goes to
// r out along it: a point the leg has passed is put back in front of it, not pushed to the nearer side.
inline void push_leg_out(V3& p, V3 a, V3 b, float r, float ea, float eb, V3 out) {
    V3 z = sub(b, a);
    const float l = len(z);
    if (l < 1e-4f)
        return;
    z = mul(z, 1.0f / l);
    a = sub(a, mul(z, ea));
    const float t = dot(sub(p, a), z);
    if (t < 0.0f || t > l + ea + eb)
        return;
    out = sub(out, mul(z, dot(out, z)));
    const float ol = len(out);
    if (ol < 1e-4f)
        return;
    out = mul(out, 1.0f / ol);
    const V3 c = add(a, mul(z, t));
    V3 d = sub(p, c);
    d = sub(d, mul(z, dot(d, z)));
    const float side = dot(d, out);
    if (side >= r || len(sub(d, mul(out, side))) >= r)
        return;
    p = add(c, add(d, mul(out, r - side)));
}

inline V3 limit_cone(const V3& from, const V3& to, const V3& axis, float cosMax, float sinMax) {
    V3 d = sub(to, from);
    const float l = len(d);
    const float along = dot(d, axis);
    if (l < 1e-6f || along >= cosMax * l)
        return to;
    V3 perp = sub(d, mul(axis, along));
    const float pl = len(perp);
    return add(from, mul(add(mul(axis, cosMax), pl > 1e-6f ? mul(perp, sinMax / pl) : V3{0, 0, 0}), l));
}

// The 3x3 rotation taking unit u to unit v (row-vector use: rows of the result rotate as v' = v R).
inline void swing_rows(const V3& u, const V3& v, float* R) {
    const V3 ax = cross(u, v);
    const float s = len(ax), c = dot(u, v);
    if (s < 1e-6f) {
        for (int i = 0; i < 9; ++i)
            R[i] = (i % 4 == 0) ? 1.0f : 0.0f;
        return;
    }
    const V3 k = mul(ax, 1.0f / s);
    const float t = 1.0f - c;
    // column-vector Rodrigues M, stored transposed for v' = v R
    const float M[9] = {c + k[0] * k[0] * t,        k[0] * k[1] * t - k[2] * s, k[0] * k[2] * t + k[1] * s,
                        k[1] * k[0] * t + k[2] * s, c + k[1] * k[1] * t,        k[1] * k[2] * t - k[0] * s,
                        k[2] * k[0] * t - k[1] * s, k[2] * k[1] * t + k[0] * s, c + k[2] * k[2] * t};
    for (int r = 0; r < 3; ++r)
        for (int cc = 0; cc < 3; ++cc)
            R[r * 3 + cc] = M[cc * 3 + r];
}

inline const Rig* rigs(int& count) {
    static const std::array<Rig, 2> r = [] {
        Rig skirt{"Bone_SKIRT%02d_%s", kSkirtSides, 6, "Bone_KOSI", nullptr, true, Params{}};
        Rig hair{"Bone_hair%02d_%s", kHairSides, 8, "Bone_KAO", "Bone_MUNE", false, hairParams()};
        // AOM_SKIRT_PARAMS="damping,stiffness,cone,ring,frontRing", AOM_HAIR_PARAMS="damping,stiffness,cone,
        // follow": tuning knobs for the measurement runs.
        if (const char* e = std::getenv("AOM_SKIRT_PARAMS"))
            std::sscanf(e, "%f,%f,%f,%f,%f", &skirt.p.damping, &skirt.p.stiffness, &skirt.p.cone, &skirt.p.ring,
                        &skirt.p.frontRing);
        if (const char* e = std::getenv("AOM_HAIR_PARAMS"))
            std::sscanf(e, "%f,%f,%f,%f", &hair.p.damping, &hair.p.stiffness, &hair.p.cone, &hair.p.follow);
        return std::array<Rig, 2>{skirt, hair};
    }();
    count = static_cast<int>(r.size());
    return r.data();
}

// The bind pose of bone b on the current pose of bone `on` (lc+0x158), the object scale on the offset.
inline bool rest_on(uint32_t world, uint32_t invBind, int b, int on, float s, float* out) {
    float bind[16], rel[16], inv[16];
    if (!mat_inv_affine(mat_at(invBind, b), bind))
        return false;
    std::memcpy(inv, mat_at(invBind, on), 64);
    mat_mul(bind, inv, rel);
    for (int k = 12; k < 15; ++k)
        rel[k] *= s;
    mat_mul(rel, mat_at(world, on), out);
    return true;
}

// ---- the skirt: layers, once per frame in this order ----
// 1 target: each strand's root is rigid on the pelvis (KOSI); its hem is the bind hem on the pelvis turned
//   with the thighs (front strands their own thigh, sides partly, back strands both), set just outside the
//   leg capsules. Seated on Agro the targets blend to a drape: front strands over the thighs, back strands
//   down behind the saddle.
// 2 IK: FABRIK from the rigid root to the hem target, segment lengths kept, each joint held within
//   `bendMax` of its parent segment, joints kept outside the leg capsules (the strand bends round the
//   thigh and buttock). Stateless: it starts from the bind chain every frame. Standing, the strands are the
//   drape instead (drape_strands: each strand wrapped over the legs where they stand past their bind, at its
//   own angle round the skirt's axis); seated, the IK; blended by the seat.
// 3 sway: one critically damped spring per strand (a hem offset across the strand), driven by the
//   pelvis's acceleration, on a fixed 1/120 s step with the state interpolated to the frame; clamped to
//   `swayMax` so it never reaches a leg; a light gait sway while riding.
// 4 safety net: a joint still inside a leg capsule eases out over `easeTime`; the ease is an offset, not
//   a velocity.
// The mounted state is the game's own: the character class's riding horse (p_940, as
// GAMEUTIL_get_riding_horse_object reads it), blended in over `seatTime`.
struct SkirtParams {
    float thigh = 0.068f, shin = 0.058f;  // capsule radii: her mesh's thigh / shin p90 x 0.8, plus 1 cm
    float hip = 0.06f, knee = 0.04f;      // the thigh capsule's reach above the hip joint (buttock), knee overlap
    float margin = 0.015f;                // a hem target's clearance outside a capsule
    float front = 0.6f, side = 0.35f, back = 0.3f;  // thigh share of a strand's turn: own thigh / own / each
    float tip = 1.4f;                               // the hem node, in segments past SKIRT04 (girl_A_glow's hem)
    float bendMax = 35.0f;                          // degrees between neighbouring segments of a strand
    float swayHz = 0.8f;                            // the spring's natural frequency (critically damped)
    float swayGain = 0.012f;                        // hem offset (m) per m/s^2 of pelvis acceleration
    float swayMax = 12.0f;                          // degrees the sway may turn a strand
    float topLift = 70.0f;    // degrees a front or side strand's top segment may lift off its bind over a knee
    float midMargin = 0.01f;  // the skin between joints: extra clearance past the capsules (linear blend sag)
    float ikLag = 0.035f;     // seconds the IK pose lags in the pelvis's frame
    float ikLagIn = 0.2f;     // the same, for a joint moving in toward the skirt's axis
    float rideSway = 0.3f;    // the sway's share while riding
    float easeTime = 0.08f;   // seconds for the safety net to ease a point out
    float seatTime = 0.3f;    // seconds to blend into and out of the seated drape
    // the drape (standing): spheres along each leg, `radMargin` past the capsules; heights from `radTop` above the
    // waist down, every `radDy`; a strand takes the push within `radSec` (radians) of its angle, and further off
    // less `radK` (m per radian) past that
    float radMargin = 0.01f, radTop = 0.12f, radDy = 0.01f, radK = 0.6f, radSec = 0.26f;
};
constexpr int kRadThighN = 10, kRadShinN = 8, kRadS = 2 * (kRadThighN + kRadShinN), kRadNT = 48, kRadNY = 92;

struct SkirtState {
    V3 pelvis{}, pelvisV{};
    bool live = false;
    float acc = 0.0f;                      // the fixed-step accumulator
    V3 o[kMaxChains]{}, ov[kMaxChains]{};  // spring offset and velocity per strand
    V3 o0[kMaxChains]{};                   // the offset one fixed step back, for the interpolation
    V3 ease[kMaxChains][kNodes]{};         // the safety net's eased offsets
    float seat = 0.0f;                     // 0 standing .. 1 seated
    V3 ik[kMaxChains][kNodes]{};           // the followed IK pose, in the pelvis's frame
    V3 ringEase[kMaxChains][kNodes]{};     // the safety net's offsets for the cloth between neighbouring strands
    V3 lastHem[kMaxChains]{};              // the log's last hem, relative to the pelvis
    bool bindEnv = false;                  // envBind is filled
    float envBind[kRadNY][kRadNT]{};       // the bind legs' hung envelope (constant in the skirt's frame)
    float seg[kMaxChains][kLinks]{};       // the followed segment lengths (the gather shortens them)
};

// Spheres along each leg: the thigh from `hip` above the hip joint to `knee` past the knee, then the shin. `low`:
// whether the sphere is at or below the hip joint (not the buttock).
inline void leg_spheres(const V3 (*leg)[3], const SkirtParams& P, V3* c, float* r, bool* low = nullptr) {
    int n = 0;
    for (int g = 0; g < 2; ++g) {
        const V3 z = unit(sub(leg[g][1], leg[g][0]));
        const float l = len(sub(leg[g][1], leg[g][0]));
        for (int i = 0; i < kRadThighN; ++i) {
            const float t = -P.hip + (l + P.knee + P.hip) * static_cast<float>(i) / (kRadThighN - 1);
            c[n] = add(leg[g][0], mul(z, t));
            if (low)
                low[n] = t >= 0.0f;
            r[n++] = P.thigh + P.radMargin;
        }
        const V3 z2 = unit(sub(leg[g][2], leg[g][1]));
        const float l2 = len(sub(leg[g][2], leg[g][1]));
        for (int i = 0; i < kRadShinN; ++i) {
            c[n] = add(leg[g][1], mul(z2, l2 * static_cast<float>(i) / (kRadShinN - 1)));
            if (low)
                low[n] = true;
            r[n++] = P.shin + P.radMargin;
        }
    }
}

// The farthest the spheres reach from the axis along each angle at each height (the skirt's frame O, U, E1, E2),
// faded to 0 at a sphere's edge so it is continuous; `hung`: the max over every height at or above. Only the
// spheres in `use` (all when null), the first `rows` heights.
inline void leg_envelope(const V3* c, const float* r, const V3& O, const V3& U, const V3& E1, const V3& E2,
                         const SkirtParams& P, bool hung, float (*env)[kRadNT], const bool* use = nullptr,
                         int rows = kRadNY) {
    float cy[kRadS], d[kRadS], ph[kRadS];
    for (int i = 0; i < kRadS; ++i) {
        const V3 q = sub(c[i], O);
        cy[i] = dot(q, U);
        const float x = dot(q, E1), z = dot(q, E2);
        d[i] = std::sqrt(x * x + z * z);
        ph[i] = std::atan2(z, x);
    }
    for (int yi = 0; yi < rows; ++yi)
        for (int ti = 0; ti < kRadNT; ++ti)
            env[yi][ti] = 0.0f;
    // sphere by sphere: each angle's offset across the sphere once, then only the heights it reaches
    for (int i = 0; i < kRadS; ++i) {
        if (use && !use[i])
            continue;
        const float r2 = r[i] * r[i];
        const int y0 = std::max(static_cast<int>(std::ceil((P.radTop - cy[i] - r[i]) / P.radDy)) - 1, 0);
        for (int ti = 0; ti < kRadNT; ++ti) {
            const float th = -3.14159265f + 6.2831853f * static_cast<float>(ti) / kRadNT;
            const float a = th - ph[i];
            const float perp = d[i] * std::sin(a);
            if (perp * perp >= r2)
                continue;
            const float along = d[i] * std::cos(a);
            for (int yi = y0; yi < rows; ++yi) {
                const float dy = P.radTop - P.radDy * static_cast<float>(yi) - cy[i];
                if (dy > r[i])
                    continue;
                if (dy <= 0.0f) {  // at and below the centre every height takes the full section
                    const float h2 = r2 - perp * perp;
                    if (h2 > 0.0f) {
                        const float h = std::sqrt(h2);
                        const float v = fmx(along + h, 0.0f) * fmn(h / fmx(0.5f * std::sqrt(r2), 1e-6f), 1.0f);
                        for (; yi < rows; ++yi)
                            env[yi][ti] = fmx(env[yi][ti], v);
                    }
                    break;
                }
                const float rho2 = r2 - dy * dy;
                const float h2 = rho2 - perp * perp;
                if (h2 <= 0.0f)
                    continue;
                const float h = std::sqrt(h2);
                const float fade = fmn(h / fmx(0.5f * std::sqrt(rho2), 1e-6f), 1.0f);
                env[yi][ti] = fmx(env[yi][ti], fmx(along + h, 0.0f) * fade);
            }
        }
    }
    if (hung)
        for (int yi = 1; yi < rows; ++yi)
            for (int ti = 0; ti < kRadNT; ++ti)
                env[yi][ti] = fmx(env[yi][ti], env[yi - 1][ti]);
}

// The drape: each strand at its bind angle round the skirt's axis, in its (out, up) half-plane, from the rigid
// root along its bind line; where the legs stand past their bind envelope (the push) the strand is wrapped over
// them as a taut line (to the point it must turn out furthest to clear), then goes on along its bind line.
// Lengths are kept: a strand too short to clear an obstacle stops on the line toward it.
// The gather (off when ringMax is 0): see drape_strands. AOM_SKIRT_GATHER="ringMax,sMin,fall,exMin,passes,lift,topMin,
// segLag,segLagIn,liftFrom".
struct GatherParams {
    float ringMax = 1.0f, sMin = 0.25f, fall = 0.0f, exMin = 0.005f;
    int passes = 3;
    float lift = 2.0f;    // per metre the last wrap point stands past the bind line, the share the hang below it loses
    float topMin = 1.0f;  // the least share of its length the top segment (root to SKIRT02) keeps
    float segLag = 0.035f, segLagIn = 0.2f;  // seconds a segment's length lags shortening / lengthening
    float liftFrom =
        0.06f;  // the excess the hem lift and the ring gather fade in from (standing, the knees push 9-12 cm)
};
inline const GatherParams& gatherParams() {
    static const GatherParams g = [] {
        GatherParams p;
        if (const char* e = std::getenv("AOM_SKIRT_GATHER"))
            std::sscanf(e, "%f,%f,%f,%f,%d,%f,%f,%f,%f,%f", &p.ringMax, &p.sMin, &p.fall, &p.exMin, &p.passes, &p.lift,
                        &p.topMin, &p.segLag, &p.segLagIn, &p.liftFrom);
        return p;
    }();
    return g;
}

inline void drape_strands(const V3 (*K)[kNodes], const float (*L0)[kLinks], int C, const V3 (*leg)[3],
                          const V3 (*legRest)[3], const V3& axisO, const V3& U, const SkirtParams& P, SkirtState& sk,
                          V3 (*X)[kNodes], float (*Lc)[kLinks]) {
    const GatherParams& G = gatherParams();
    struct PS {
        int n;
        float r[13], y[13], t[kNodes];
        float wrapA, wrapEx;  // the arc length to the last wrap point and how far it stands past the bind line
    } path[kMaxChains];
    V3 e1 = sub(K[0][kLinks], axisO);
    e1 = unit(sub(e1, mul(U, dot(e1, U))));
    const V3 e2 = cross(U, e1);
    V3 sc[kRadS];
    float sr[kRadS];
    if (!sk.bindEnv) {
        leg_spheres(legRest, P, sc, sr);
        leg_envelope(sc, sr, axisO, U, e1, e2, P, true, sk.envBind);
        sk.bindEnv = true;
    }
    // above a strand's root (the rows over the lowest root) only the thigh at or below the hip joint pushes, and
    // only a front or side strand: the buttock there belongs to the waistband
    float yRoot = 1e9f;
    for (int c = 0; c < C; ++c)
        yRoot = fmn(yRoot, dot(sub(K[c][0], axisO), U));
    const int rowsUp = std::min(kRadNY, std::max(0, static_cast<int>((P.radTop - yRoot) / P.radDy) + 1));
    static float env[kRadNY][kRadNT], envUp[kRadNY][kRadNT];
    bool low[kRadS];
    leg_spheres(leg, P, sc, sr, low);
    leg_envelope(sc, sr, axisO, U, e1, e2, P, false, env);
    leg_envelope(sc, sr, axisO, U, e1, e2, P, false, envUp, low, rowsUp);
    float rowMax[kRadNY], rowMaxUp[kRadNY];  // a row no strand can take past 1e-4 is skipped below
    for (int yi = 0; yi < kRadNY; ++yi) {
        rowMax[yi] = rowMaxUp[yi] = 0.0f;
        for (int ti = 0; ti < kRadNT; ++ti) {
            env[yi][ti] = fmx(env[yi][ti] - sk.envBind[yi][ti], 0.0f);
            rowMax[yi] = fmx(rowMax[yi], env[yi][ti]);
            if (yi < rowsUp) {
                envUp[yi][ti] = fmx(envUp[yi][ti] - sk.envBind[yi][ti], 0.0f);
                rowMaxUp[yi] = fmx(rowMaxUp[yi], envUp[yi][ti]);
            }
        }
    }
    for (int c = 0; c < C; ++c) {
        float rs[kNodes], ys[kNodes];
        for (int j = 0; j < kNodes; ++j) {
            const V3 q = sub(K[c][j], axisO);
            ys[j] = dot(q, U);
            const float x = dot(q, e1), z = dot(q, e2);
            rs[j] = std::sqrt(x * x + z * z);
        }
        const V3 qh = sub(K[c][kLinks], axisO);
        const float th = std::atan2(dot(qh, e2), dot(qh, e1));
        // the obstacle points: at each height, the bind line pushed out by the most of any angle's push, less radK
        // per radian between
        auto rbind = [&](float y) {
            int j = 0;
            while (j < kLinks - 1 && y < ys[j + 1])
                ++j;
            return rs[j] + (y - ys[j]) * (rs[j + 1] - rs[j]) / (ys[j + 1] - ys[j]);
        };
        float qr[kRadNY], qy[kRadNY];
        bool qa[kRadNY];
        int nq = 0;
        const bool climbs = c < 2 || c >= 4;
        float pen[kRadNT];  // the falloff with the angle off the strand
        for (int ti = 0; ti < kRadNT; ++ti) {
            const float a = -3.14159265f + 6.2831853f * static_cast<float>(ti) / kRadNT;
            float da = std::fmod(a - th + 3.14159265f, 6.2831853f);
            if (da < 0.0f)
                da += 6.2831853f;
            pen[ti] = P.radK * fmx(std::fabs(da - 3.14159265f) - P.radSec, 0.0f);
        }
        for (int yi = 0; yi < kRadNY; ++yi) {
            const bool up = P.radTop - P.radDy * static_cast<float>(yi) > ys[0];
            if (up && (!climbs || yi >= rowsUp))
                continue;
            if ((up ? rowMaxUp[yi] : rowMax[yi]) <= 1e-4f)
                continue;
            const float (*E)[kRadNT] = up ? envUp : env;
            float best = 0.0f;
            for (int ti = 0; ti < kRadNT; ++ti)
                best = fmx(best, E[yi][ti] - pen[ti]);
            if (best > 1e-4f) {
                qy[nq] = P.radTop - P.radDy * static_cast<float>(yi);
                qr[nq] = rbind(qy[nq]) + best;
                qa[nq++] = true;
            }
        }
        float d0r = rs[kLinks] - rs[0], d0y = ys[kLinks] - ys[0];
        const float d0l = fmx(std::sqrt(d0r * d0r + d0y * d0y), 1e-6f);
        d0r /= d0l;
        d0y /= d0l;
        float total = 0.0f;
        for (int l = 0; l < kLinks; ++l)
            total += L0[c][l];
        float pr[13], py[13];
        int np = 0;
        float Pr = rs[0], Py = ys[0], left = total;
        pr[np] = Pr;
        py[np++] = Py;
        for (int it = 0; it < 10 && left > 1e-6f; ++it) {
            int k = -1;
            float bestA = 0.0f, bestD = 0.0f;
            for (int i = 0; i < nq; ++i) {
                const float vr = qr[i] - Pr, vy = qy[i] - Py;
                const float dist = std::sqrt(vr * vr + vy * vy);
                if (!qa[i] || dist <= 1e-3f)
                    continue;
                const float a = std::atan2(d0r * vy - d0y * vr, vr * d0r + vy * d0y);
                if (a > bestA) {
                    bestA = a;
                    bestD = dist;
                    k = i;
                }
            }
            if (k < 0)
                break;
            const float step = fmn(bestD, left);
            Pr += (qr[k] - Pr) / bestD * step;
            Py += (qy[k] - Py) / bestD * step;
            left -= step;
            pr[np] = Pr;
            py[np++] = Py;
            qa[k] = false;
        }
        path[c].wrapA = total - left;
        path[c].wrapEx = np > 1 ? fmx(Pr - rbind(Py), 0.0f) : 0.0f;
        if (left > 0.0f) {
            float tr = d0r, ty = d0y;
            if (G.fall > 0.0f && np > 1) {  // past the last wrap point the cloth hangs toward straight down
                const float w = G.fall * fmn(fmx(Pr - rbind(Py), 0.0f) / 0.05f, 1.0f);
                tr *= 1.0f - w;
                ty = ty * (1.0f - w) - w;
                const float tl = fmx(std::sqrt(tr * tr + ty * ty), 1e-6f);
                tr /= tl;
                ty /= tl;
            }
            pr[np] = Pr + tr * left;
            py[np++] = Py + ty * left;
        }
        PS& ps = path[c];
        ps.n = np;
        for (int i = 0; i < np; ++i) {
            ps.r[i] = pr[i];
            ps.y[i] = py[i];
        }
        for (int j = 0; j < kNodes; ++j) {
            const V3 qj = sub(K[c][j], axisO);
            ps.t[j] = std::atan2(dot(qj, e2), dot(qj, e1));  // each joint keeps its own bind angle
        }
    }
    // the point at arc length a along strand c's path, at joint j's bind angle
    const auto at = [&](int c, int j, float a, float* rOut = nullptr) {
        const PS& ps = path[c];
        float acc = 0.0f, r = ps.r[ps.n - 1], y = ps.y[ps.n - 1];
        for (int i = 0; i + 1 < ps.n; ++i) {
            const float sl = std::sqrt((ps.r[i + 1] - ps.r[i]) * (ps.r[i + 1] - ps.r[i]) +
                                       (ps.y[i + 1] - ps.y[i]) * (ps.y[i + 1] - ps.y[i]));
            if (a <= acc + sl || i + 2 == ps.n) {
                const float f = (fmn(a, acc + sl) - acc) / fmx(sl, 1e-9f);
                r = ps.r[i] + (ps.r[i + 1] - ps.r[i]) * f;
                y = ps.y[i] + (ps.y[i + 1] - ps.y[i]) * f;
                break;
            }
            acc += sl;
        }
        if (rOut)
            *rOut = r;
        return add(axisO, add(mul(U, y), mul(add(mul(e1, std::cos(ps.t[j])), mul(e2, std::sin(ps.t[j]))), r)));
    };
    float A[kMaxChains][kNodes];
    for (int c = 0; c < C; ++c) {
        A[c][0] = 0.0f;
        float cum = 0.0f;
        for (int j = 1; j < kNodes; ++j) {
            cum += L0[c][j - 1];
            A[c][j] = cum;
        }
    }
    // the gather: level by level from the top, a joint whose ring edges to its neighbours stand past `ringMax` x
    // their bind length slides back up its own path (its segment shortened down to `sMin` x), when it stands
    // further out past its bind line than the neighbour: the cloth bunches on a raised leg and the hem rides up
    if (G.ringMax > 0.0f && G.lift > 0.0f)  // the hang below the last wrap point gathered: the hem rides up
        for (int c = 0; c < C; ++c) {
            const float sq = fmx(1.0f - G.lift * fmx(path[c].wrapEx - G.liftFrom, 0.0f), G.sMin);
            for (int j = 1; j < kNodes; ++j)
                if (A[c][j] > path[c].wrapA)
                    A[c][j] = path[c].wrapA + (A[c][j] - path[c].wrapA) * sq;
        }
    if (G.ringMax > 0.0f && C == 6) {
        static constexpr int kRingG[6] = {0, 1, 5, 3, 2, 4};
        int nb[6][2];
        for (int r = 0; r < 6; ++r) {
            nb[kRingG[r]][0] = kRingG[(r + 5) % 6];
            nb[kRingG[r]][1] = kRingG[(r + 1) % 6];
        }
        float Lg[kMaxChains][kLinks];
        for (int c = 0; c < C; ++c)
            for (int l = 0; l < kLinks; ++l)
                Lg[c][l] = A[c][l + 1] - A[c][l];
        // how deep a point lies in the leg capsules: a gathered joint may not take the cloth to its neighbours or to
        // the joint above deeper into a leg than the ungathered one does
        const auto depth = [&](const V3& q) {
            float d = 0.0f;
            for (int g = 0; g < 2; ++g)
                for (int k = 0; k < 2; ++k) {
                    const V3 a = leg[g][k], b = leg[g][k + 1];
                    const float l = len(sub(b, a));
                    if (l < 1e-4f)
                        continue;
                    const V3 z = mul(sub(b, a), 1.0f / l);
                    const float ea = k == 0 ? P.hip : P.knee, eb = k == 0 ? P.knee : 0.0f;
                    const float t = fmn(fmx(dot(sub(q, a), z), -ea), l + eb);
                    d = fmx(d, (k == 0 ? P.thigh : P.shin) - len(sub(q, add(a, mul(z, t)))));
                }
            return d;
        };
        const auto cut = [&](const V3& q, const V3* p, int c, int j, const int* nbc) {
            float d = depth(mul(add(q, j == 1 ? K[c][0] : at(c, j - 1, A[c][j - 1])), 0.5f));
            for (int k = 0; k < 2; ++k)
                d = fmx(d, depth(mul(add(q, p[nbc[k]]), 0.5f)));
            return d;
        };
        for (int j = 1; j < kNodes; ++j) {
            V3 p[kMaxChains];
            float ex[kMaxChains];
            for (int c = 0; c < C; ++c) {
                A[c][j] = A[c][j - 1] + Lg[c][j - 1];
                float r;
                p[c] = at(c, j, A[c][j], &r);
                const V3 q = sub(K[c][j], axisO);
                ex[c] = r - len(sub(q, mul(U, dot(q, U))));
            }
            for (int pass = 0; pass < G.passes; ++pass)
                for (int c = 0; c < C; ++c) {
                    float worst = 0.0f;
                    for (int k = 0; k < 2; ++k) {
                        const int n = nb[c][k];
                        if (ex[c] > ex[n] + G.exMin)
                            worst = fmx(worst, len(sub(p[c], p[n])) / fmx(len(sub(K[c][j], K[n][j])), 1e-4f));
                    }
                    if (worst <= G.ringMax || ex[c] <= G.liftFrom)
                        continue;
                    const float cut0 = cut(p[c], p, c, j, nb[c]) + 1e-4f;
                    // the longest that brings the edges within ringMax (linear between samples), else the least
                    // stretched sample
                    float bestS = 1.0f, bestW = worst, prevS = 1.0f, prevW = worst;
                    const float sMin = j == 1 ? fmx(G.sMin, G.topMin) : G.sMin;
                    for (int i = 1; i <= 12 && sMin < 1.0f; ++i) {
                        const float s = 1.0f - (1.0f - sMin) * static_cast<float>(i) / 12.0f;
                        const V3 q = at(c, j, A[c][j - 1] + Lg[c][j - 1] * s);
                        if (cut(q, p, c, j, nb[c]) > cut0)
                            break;
                        float w = 0.0f;
                        for (int k = 0; k < 2; ++k) {
                            const int n = nb[c][k];
                            if (ex[c] > ex[n] + G.exMin)
                                w = fmx(w, len(sub(q, p[n])) / fmx(len(sub(K[c][j], K[n][j])), 1e-4f));
                        }
                        if (w <= G.ringMax) {
                            bestS = prevW > w ? s + (prevS - s) * (G.ringMax - w) / (prevW - w) : s;
                            break;
                        }
                        if (w < bestW - 1e-4f) {
                            bestW = w;
                            bestS = s;
                        }
                        prevS = s;
                        prevW = w;
                    }
                    // faded in over 5 cm past liftFrom of the joint's own excess: standing, the knees already push the
                    // front past the ring's bind girth
                    const float on = fmn(fmx((ex[c] - G.liftFrom) / 0.05f, 0.0f), 1.0f);
                    A[c][j] = A[c][j - 1] + Lg[c][j - 1] * (1.0f - on * (1.0f - bestS));
                    p[c] = at(c, j, A[c][j]);
                }
        }
    }
    for (int c = 0; c < C; ++c) {
        X[c][0] = K[c][0];
        for (int j = 1; j < kNodes; ++j)
            X[c][j] = at(c, j, A[c][j]);
        for (int l = 0; l < kLinks; ++l)
            Lc[c][l] = A[c][l + 1] - A[c][l];
    }
}

// p pushed out of the capsule a..b (lengthened by ea past a, eb past b), radius r, along `out` onto its
// surface, keeping the part across `out`: continuous, and a point the leg has passed comes back in front.
inline V3 out_of_capsule(V3 p, V3 a, V3 b, float r, float ea, float eb, V3 out) {
    V3 z = sub(b, a);
    const float l = len(z);
    if (l < 1e-4f)
        return p;
    z = mul(z, 1.0f / l);
    a = sub(a, mul(z, ea));
    const float t = dot(sub(p, a), z);
    if (t < 0.0f || t > l + ea + eb)
        return p;
    const V3 c = add(a, mul(z, t));
    V3 d = sub(p, c);
    d = sub(d, mul(z, dot(d, z)));
    if (dot(d, d) >= r * r)
        return p;
    out = sub(out, mul(z, dot(out, z)));
    const float ol = len(out);
    if (ol < 1e-4f)
        return p;
    out = mul(out, 1.0f / ol);
    const V3 across = sub(d, mul(out, dot(d, out)));
    const float al = len(across);
    const float along = std::sqrt(fmx(r * r - al * al, 0.0f));
    return add(c, add(across, mul(out, along)));
}

// The distance of p from the axis of the capsule a..b (lengthened by ea, eb), or a large value off its ends.
inline float axis_dist(const V3& p, V3 a, const V3& b, float ea, float eb) {
    V3 z = sub(b, a);
    const float l = len(z);
    if (l < 1e-4f)
        return 1e9f;
    z = mul(z, 1.0f / l);
    a = sub(a, mul(z, ea));
    const float t = dot(sub(p, a), z);
    if (t < 0.0f || t > l + ea + eb)
        return 1e9f;
    return len(sub(sub(p, a), mul(z, t)));
}

// A point between joints kept off the legs: each capsule's radius (plus `margin`) is capped at the clearance
// the same point has in the bind (`restP` against the bind legs `legR`), so where the skirt sits on her hips by
// design it is not pushed out, only kept from going deeper than that.
inline V3 mid_out(V3 m, const V3& restP, const V3 (*leg)[3], const V3 (*legR)[3], float thigh, float shin, float hip,
                  float knee, float margin, const V3& o) {
    for (int g = 0; g < 2; ++g) {
        const float rt = fmn(thigh + margin, axis_dist(restP, legR[g][0], legR[g][1], hip, knee));
        const float rs = fmn(shin + margin, axis_dist(restP, legR[g][1], legR[g][2], knee, 0.0f));
        m = out_of_capsule(m, leg[g][0], leg[g][1], rt, hip, knee, o);
        m = out_of_capsule(m, leg[g][1], leg[g][2], rs, knee, 0.0f, o);
    }
    return m;
}

// v turned about unit axis k by angle a (Rodrigues).
inline V3 turn(const V3& v, const V3& k, float a) {
    const float c = std::cos(a), s = std::sin(a);
    return add(add(mul(v, c), mul(cross(k, v), s)), mul(k, dot(k, v) * (1.0f - c)));
}
// v turned by `w` of the swing taking unit u onto unit t.
inline V3 swing_part(const V3& v, const V3& u, const V3& t, float w) {
    const V3 ax = cross(u, t);
    const float s = len(ax);
    if (s < 1e-6f || w == 0.0f)
        return v;
    return turn(v, mul(ax, 1.0f / s), w * std::atan2(s, dot(u, t)));
}

inline V3 out_of_round(const V3& p, const V3& a, const V3& b, float r) {
    const V3 d = sub(b, a);
    const float t = fmn(fmx(dot(sub(p, a), d) / fmx(dot(d, d), 1e-9f), 0.0f), 1.0f);
    const V3 q = add(a, mul(d, t)), o = sub(p, q);
    const float l = len(o);
    return l >= r || l < 1e-6f ? p : add(q, mul(o, r / l));
}

// The poses above hang the strands along the pelvis, which stands the skirt up like a tent once the body lies down.
// Lying, the cloth is on the legs instead: a front or side strand goes with its own leg as the bind sets it there, a
// back strand with both, drawn in to `slack` off the skin, and above the floor (taken from the body's lowest joint).
inline void lie_down(const V3 (*K)[kNodes], int C, uint32_t world, const V3 (*leg)[3], const V3 (*legRest)[3],
                     const SkirtParams& P, V3 (*X)[kNodes]) {
    float ground = 1e30f;
    for (int b = 0; b < 29; ++b)
        ground = fmn(ground, mat_at(world, b)[13]);
    ground -= 0.03f;
    static constexpr float kSeat[kNodes] = {1.0f, 0.9f, 0.5f, 0.0f, 0.0f};
    static constexpr int kOwn[6] = {1, 0, 1, 0, 1, 0};
    for (int c = 0; c < C; ++c)
        for (int j = 1; j < kNodes; ++j) {
            const float slack = 0.02f + 0.07f * (1.0f - static_cast<float>(j) / kLinks);
            const auto on_leg = [&](int g) {
                const V3 u = unit(sub(legRest[g][1], legRest[g][0])), t = unit(sub(leg[g][1], leg[g][0]));
                const V3 v = sub(K[c][j], legRest[g][0]);
                V3 p = add(leg[g][0], swing_part(v, u, t, 1.0f));
                const float below = dot(v, u) - len(sub(legRest[g][1], legRest[g][0]));
                const V3 u2 = swing_part(unit(sub(legRest[g][2], legRest[g][1])), u, t, 1.0f);
                const float w = fmn(fmx(below / 0.1f + 0.5f, 0.0f), 1.0f);
                p = add(leg[g][1], swing_part(sub(p, leg[g][1]), u2, unit(sub(leg[g][2], leg[g][1])), w));
                const V3 &a = w > 0.5f ? leg[g][1] : leg[g][0], &b = w > 0.5f ? leg[g][2] : leg[g][1];
                const float most = (w > 0.5f ? P.shin : P.thigh) + slack;
                const V3 ab = unit(sub(b, a)), q = add(a, mul(ab, dot(sub(p, a), ab)));
                const float l = len(sub(p, q));
                return l > most ? add(q, mul(sub(p, q), most / l)) : p;
            };
            V3 p = c == 2 || c == 3 ? mul(add(on_leg(0), on_leg(1)), 0.5f) : on_leg(kOwn[c % 6]);
            if (c == 2 || c == 3)  // the seat stays with the pelvis
                p = add(p, mul(sub(K[c][j], p), kSeat[j]));
            for (int g = 0; g < 2; ++g) {
                p = out_of_round(p, leg[g][0], leg[g][1], P.thigh);
                p = out_of_round(p, leg[g][1], leg[g][2], P.shin);
            }
            p[1] = fmx(p[1], ground);
            X[c][j] = p;
        }
}

inline void step_skirt(uint8_t* cc, State& st, SkirtState& sk) {
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    static const SkirtParams P;
    const uint32_t world = ccObj->layout.nodeMatrices2.addr;
    const uint32_t invBind = ccObj->initialInverseMatrices.addr;
    const int C = st.chains;
    const float s = ccObj->layout.scale[0];
    // bind of each joint on the current pelvis; K[c][4] the hem
    float rest[kMaxChains][kLinks][16];
    V3 K[kMaxChains][kNodes];
    for (int c = 0; c < C; ++c) {
        for (int l = 0; l < kLinks; ++l) {
            if (!rest_on(world, invBind, st.chain[c].bone[l], st.anchor, s, rest[c][l]))
                return;
            K[c][l] = row3(rest[c][l]);
        }
        K[c][kLinks] = add(K[c][kLinks - 1], mul(sub(K[c][kLinks - 1], K[c][kLinks - 2]), P.tip));
    }
    // the legs now and as the bind sets them on the pelvis: hip (MOMO), knee (SUNE), ankle (TOE); 0 left, 1 right
    static constexpr int kLeg[2][3] = {{1, 2, 3}, {5, 6, 7}};
    V3 leg[2][3], legRest[2][3];
    for (int g = 0; g < 2; ++g)
        for (int k = 0; k < 3; ++k) {
            float m[16];
            if (!rest_on(world, invBind, kLeg[g][k], st.anchor, s, m))
                return;
            leg[g][k] = row3(mat_at(world, kLeg[g][k]));
            legRest[g][k] = row3(m);
        }
    const V3 pelvis = row3(mat_at(world, st.anchor));
    V3 axisO{0, 0, 0}, hemC{0, 0, 0};
    for (int c = 0; c < C; ++c) {
        axisO = add(axisO, mul(K[c][0], 1.0f / C));
        hemC = add(hemC, mul(K[c][kLinks], 1.0f / C));
    }
    const V3 axisU = unit(sub(axisO, hemC));
    V3 out[kMaxChains];
    for (int c = 0; c < C; ++c) {
        const V3 q = sub(K[c][kLinks], axisO);
        out[c] = unit(sub(q, mul(axisU, dot(q, axisU))));
    }
    float L0[kMaxChains][kLinks];
    for (int c = 0; c < C; ++c)
        for (int l = 0; l < kLinks; ++l)
            L0[c][l] = len(sub(K[c][l + 1], K[c][l]));
    const float dtRaw = ccObj->preprocessDeltaTime;
    const float dt = fmn(fmx(dtRaw, 0.0f), 0.1f);

    // riding: the game's riding-horse cell, blended over seatTime
    const int32_t horse = ccObj->controlTarget;
    const uint32_t obj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cc)) - 0x90u;
    const bool riding = horse != 0 && static_cast<uint32_t>(horse) != obj;
    if (!sk.live)
        sk.seat = riding ? 1.0f : 0.0f;
    else if (dt > 0.0f)
        sk.seat = fmn(fmx(sk.seat + (riding ? dt : -dt) / P.seatTime, 0.0f), 1.0f);
    const float seat = sk.seat * sk.seat * (3.0f - 2.0f * sk.seat);

    // 1. targets. Strand c: 0 F_R, 1 F_L, 2 B_R, 3 B_L, 4 S_R, 5 S_L; leg 0 left, 1 right.
    static constexpr int kOwn[6] = {1, 0, 1, 0, 1, 0};
    V3 T[kMaxChains];
    for (int c = 0; c < C; ++c) {
        const bool front = c < 2, backS = c == 2 || c == 3;
        V3 h = K[c][kLinks];
        for (int g = 0; g < 2; ++g) {
            const float w = front ? (g == kOwn[c] ? P.front : 0.0f) : backS ? P.back : (g == kOwn[c] ? P.side : 0.0f);
            const float ws = front ? (g == kOwn[c] ? 1.0f : 0.0f) : backS ? 0.0f : (g == kOwn[c] ? 0.8f : 0.0f);
            const float wt = w + (ws - w) * seat;
            const V3 u = unit(sub(legRest[g][1], legRest[g][0])), t = unit(sub(leg[g][1], leg[g][0]));
            h = add(leg[g][0], swing_part(sub(h, leg[g][0]), u, t, wt));
        }
        if (backS && seat > 0.0f) {
            // seated, the back strands hang down behind the saddle
            const V3 down{0.0f, -1.0f, 0.0f};
            float total = 0.0f;
            for (int l = 0; l < kLinks; ++l)
                total += L0[c][l];
            const V3 drop = add(K[c][0], mul(unit(add(mul(out[c], 0.45f), down)), total * 0.97f));
            h = add(mul(h, 1.0f - seat), mul(drop, seat));
        }
        for (int g = 0; g < 2; ++g) {
            h = out_of_capsule(h, leg[g][0], leg[g][1], P.thigh + P.margin, P.hip, P.knee, out[c]);
            h = out_of_capsule(h, leg[g][1], leg[g][2], P.shin + P.margin, P.knee, 0.0f, out[c]);
        }
        T[c] = h;
    }

    // 3 (state first). sway: critically damped, driven by the pelvis's acceleration, fixed 1/120 s step
    constexpr float kStep = 1.0f / 120.0f;
    const V3 pv = (sk.live && dt > 0.0f) ? mul(sub(pelvis, sk.pelvis), 1.0f / dt) : V3{0, 0, 0};
    const bool jump = sk.live && len(sub(pelvis, sk.pelvis)) > 1.0f;
    const bool reset = !sk.live || jump;
    if (!sk.live || jump) {
        for (int c = 0; c < C; ++c) {
            sk.o[c] = sk.ov[c] = sk.o0[c] = V3{0, 0, 0};
            for (int j = 0; j < kNodes; ++j)
                sk.ease[c][j] = V3{0, 0, 0};
        }
        sk.acc = 0.0f;
        sk.pelvisV = V3{0, 0, 0};
    }
    const V3 accel = (sk.live && !jump && dt > 0.0f) ? mul(sub(pv, sk.pelvisV), 1.0f / dt) : V3{0, 0, 0};
    if (dt > 0.0f || !sk.live || jump) {  // a paused step keeps the pelvis's last speed
        sk.pelvisV = (sk.live && !jump) ? pv : V3{0, 0, 0};
        sk.pelvis = pelvis;
    }
    sk.live = true;
    const float w0 = 6.2831853f * P.swayHz;
    const float gain = P.swayGain * (1.0f - (1.0f - P.rideSway) * seat);
    float alpha = 1.0f;
    if (dt > 0.0f) {
        sk.acc += dt;
        while (sk.acc >= kStep) {
            sk.acc -= kStep;
            for (int c = 0; c < C; ++c) {
                sk.o0[c] = sk.o[c];
                const V3 drive = mul(accel, -gain * w0 * w0);
                const V3 a = sub(sub(drive, mul(sk.o[c], w0 * w0)), mul(sk.ov[c], 2.0f * w0));
                sk.ov[c] = add(sk.ov[c], mul(a, kStep));
                sk.o[c] = add(sk.o[c], mul(sk.ov[c], kStep));
            }
        }
        alpha = sk.acc / kStep;
    }

    // 2. IK (FABRIK) from the rigid root to the target, then the sway on top, then 4. the safety net
    const float cosB = std::cos(P.bendMax * 0.017453292f), sinB = std::sin(P.bendMax * 0.017453292f);
    const float ke = dt > 0.0f ? 1.0f - std::exp(-dt / P.easeTime) : 0.0f;
    const float kl = dt > 0.0f ? 1.0f - std::exp(-dt / P.ikLag) : 0.0f;
    V3 ax[3];
    for (int r = 0; r < 3; ++r)
        ax[r] = unit(V3{mat_at(world, st.anchor)[r * 4], mat_at(world, st.anchor)[r * 4 + 1],
                        mat_at(world, st.anchor)[r * 4 + 2]});
    V3 XR[kMaxChains][kNodes];
    float Lc[kMaxChains][kLinks];
    std::memcpy(Lc, L0, sizeof Lc);
    if (seat < 1.0f)
        drape_strands(K, L0, C, leg, legRest, axisO, axisU, P, sk, XR, Lc);
    // the segment lengths: the drape's gathered ones blended out by the seat, followed (shortening at segLag,
    // lengthening at segLagIn)
    const bool gather = gatherParams().ringMax > 0.0f;
    float (*Ls)[kLinks] = L0;
    if (gather) {
        const float kOut = dt > 0.0f ? 1.0f - std::exp(-dt / gatherParams().segLag) : 0.0f;
        const float kIn = dt > 0.0f ? 1.0f - std::exp(-dt / gatherParams().segLagIn) : 0.0f;
        for (int c = 0; c < C; ++c)
            for (int l = 0; l < kLinks; ++l) {
                const float want = L0[c][l] + (Lc[c][l] - L0[c][l]) * (1.0f - seat);
                sk.seg[c][l] = reset ? want : sk.seg[c][l] + (want - sk.seg[c][l]) * (want < sk.seg[c][l] ? kOut : kIn);
            }
        Ls = sk.seg;
    }
    V3 X[kMaxChains][kNodes];
    for (int c = 0; c < C; ++c) {
        V3* x = X[c];
        for (int j = 0; j < kNodes; ++j)
            x[j] = K[c][j];
        const V3 root = K[c][0];
        float total = 0.0f;
        for (int l = 0; l < kLinks; ++l)
            total += L0[c][l];
        V3 tgt = T[c];
        if (len(sub(tgt, root)) > total * 0.999f)
            tgt = add(root, mul(unit(sub(tgt, root)), total * 0.999f));
        for (int it = 0; it < (seat > 0.0f ? 6 : 0); ++it) {  // standing, the drape alone is kept
            x[kLinks] = tgt;
            for (int j = kLinks - 1; j >= 0; --j)
                x[j] = add(x[j + 1], mul(unit(sub(x[j], x[j + 1])), L0[c][j]));
            x[0] = root;
            for (int j = 1; j < kNodes; ++j) {
                const V3 parent = j == 1 ? unit(sub(K[c][1], K[c][0])) : unit(sub(x[j - 1], x[j - 2]));
                V3 p = add(x[j - 1], mul(unit(sub(x[j], x[j - 1])), L0[c][j - 1]));
                // the top segment hugs the hips (34 deg), but a front or side strand may lift over a raised knee
                const float top = (c < 2 || c >= 4) ? P.topLift * 0.017453292f : 0.6f;
                p = limit_cone(x[j - 1], p, parent, j == 1 ? std::cos(top) : cosB, j == 1 ? std::sin(top) : sinB);
                for (int g = 0; g < 2; ++g) {
                    p = out_of_capsule(p, leg[g][0], leg[g][1], P.thigh, P.hip, P.knee, out[c]);
                    p = out_of_capsule(p, leg[g][1], leg[g][2], P.shin, P.knee, 0.0f, out[c]);
                }
                // the skin between two joints follows the line between them: its middle is kept off the legs too
                // (`midMargin` past the capsules), the segment turned out about its upper joint
                const V3 m0 = mul(add(x[j - 1], p), 0.5f);
                const V3 m = mid_out(m0, mul(add(K[c][j - 1], K[c][j]), 0.5f), leg, legRest, P.thigh, P.shin, P.hip,
                                     P.knee, P.midMargin, out[c]);
                p = add(p, mul(sub(m, m0), 2.0f));
                x[j] = add(x[j - 1], mul(unit(sub(p, x[j - 1])), L0[c][j - 1]));
            }
        }
        // standing, the drape; seated, the IK's drape over the saddle; blended by the seat
        if (seat < 1.0f)
            for (int j = 1; j < kNodes; ++j)
                x[j] = add(x[j - 1],
                           mul(unit(sub(add(mul(XR[c][j], 1.0f - seat), mul(x[j], seat)), x[j - 1])), Ls[c][j - 1]));
        // The IK pose followed in the pelvis's frame with an `ikLag` time constant: where the solver gives a
        // joint a different answer from one frame to the next it glides there instead of popping.
        // Coming back in toward the skirt's axis it takes `ikLagIn`: the cloth clears a leg at once and settles slowly.
        for (int j = 1; j < kNodes; ++j) {
            const V3 d = sub(x[j], pelvis);
            const V3 loc{dot(d, ax[0]), dot(d, ax[1]), dot(d, ax[2])};
            float k = kl;
            if (!reset && dt > 0.0f) {
                const V3 cur = add(pelvis, add(add(mul(ax[0], sk.ik[c][j][0]), mul(ax[1], sk.ik[c][j][1])),
                                               mul(ax[2], sk.ik[c][j][2])));
                const V3 qn = sub(x[j], axisO), qc = sub(cur, axisO);
                if (len(sub(qn, mul(axisU, dot(qn, axisU)))) < len(sub(qc, mul(axisU, dot(qc, axisU)))))
                    k = 1.0f - std::exp(-dt / P.ikLagIn);
            }
            sk.ik[c][j] = reset ? loc : add(sk.ik[c][j], mul(sub(loc, sk.ik[c][j]), k));
            x[j] = add(pelvis,
                       add(add(mul(ax[0], sk.ik[c][j][0]), mul(ax[1], sk.ik[c][j][1])), mul(ax[2], sk.ik[c][j][2])));
        }
        for (int j = 1; j < kNodes; ++j)
            x[j] = add(x[j - 1], mul(unit(sub(x[j], x[j - 1])), Ls[c][j - 1]));
        // the sway turns the strand about its root, the offset taken across the strand and clamped
        const V3 o = add(mul(sk.o0[c], 1.0f - alpha), mul(sk.o[c], alpha));
        const V3 axisC = unit(sub(x[kLinks], x[0]));
        const V3 across = sub(o, mul(axisC, dot(o, axisC)));
        const float ang = fmn(len(across) / fmx(len(sub(x[kLinks], x[0])), 1e-3f), P.swayMax * 0.017453292f);
        if (ang > 1e-5f) {
            const V3 k = unit(cross(axisC, across));
            for (int j = 1; j < kNodes; ++j)
                x[j] = add(x[0], turn(sub(x[j], x[0]), k, ang));
        }
        // 4. the safety net: the push still needed, eased in as an offset; standing, the shortest way out of each
        // capsule (a joint draped over a raised thigh stays on top), seated along the strand's facing
        for (int j = 1; j < kNodes; ++j) {
            V3 p = x[j];
            for (int g = 0; g < 2; ++g) {
                p = out_of_capsule(p, leg[g][0], leg[g][1], P.thigh, P.hip, P.knee,
                                   seat < 1.0f ? sub(p, leg[g][0]) : out[c]);
                p = out_of_capsule(p, leg[g][1], leg[g][2], P.shin, P.knee, 0.0f,
                                   seat < 1.0f ? sub(p, leg[g][1]) : out[c]);
            }
            sk.ease[c][j] = add(sk.ease[c][j], mul(sub(sub(p, x[j]), sk.ease[c][j]), ke));
            x[j] = add(x[j], sk.ease[c][j]);
        }
        for (int j = 1; j < kNodes; ++j)
            x[j] = add(x[j - 1], mul(unit(sub(x[j], x[j - 1])), Ls[c][j - 1]));
    }
    // 4b. the cloth between neighbouring strands: the middle of each pair of joints at one height, kept off the
    // legs by the same eased offset (both joints move), lengths kept after
    static constexpr int kRing[6] = {0, 1, 5, 3, 2, 4};
    for (int r = 0; r < C; ++r) {
        const int a = kRing[r], b = kRing[(r + 1) % C];
        const V3 o = unit(add(out[a], out[b]));
        for (int j = 1; j < kNodes; ++j) {
            const V3 m0 = mul(add(X[a][j], X[b][j]), 0.5f);
            const V3 m = mid_out(m0, mul(add(K[a][j], K[b][j]), 0.5f), leg, legRest, P.thigh, P.shin, P.hip, P.knee,
                                 P.midMargin, o);
            if (reset)
                sk.ringEase[r][j] = V3{0, 0, 0};
            sk.ringEase[r][j] = add(sk.ringEase[r][j], mul(sub(sub(m, m0), sk.ringEase[r][j]), ke));
            X[a][j] = add(X[a][j], sk.ringEase[r][j]);
            X[b][j] = add(X[b][j], sk.ringEase[r][j]);
        }
    }
    for (int c = 0; c < C; ++c)
        for (int j = 1; j < kNodes; ++j)
            X[c][j] = add(X[c][j - 1], mul(unit(sub(X[c][j], X[c][j - 1])), Ls[c][j - 1]));

    // 5. a body lying down in a cutscene
    float lying = ccObj->demoMotionMode == 1 ? fmn(fmx((0.8f - axisU[1]) / 0.35f, 0.0f), 1.0f) : 0.0f;
    lying = lying * lying * (3.0f - 2.0f * lying) * (1.0f - seat);
    float full[kMaxChains][kLinks];
    if (lying > 0.0f) {
        V3 lie[kMaxChains][kNodes];
        lie_down(K, C, world, leg, legRest, P, lie);
        for (int c = 0; c < C; ++c)
            for (int j = 1; j < kNodes; ++j) {
                full[c][j - 1] = Ls[c][j - 1] + (L0[c][j - 1] - Ls[c][j - 1]) * lying;
                X[c][j] = add(X[c][j], mul(sub(lie[c][j], X[c][j]), lying));
            }
        Ls = full;
        for (int c = 0; c < C; ++c)
            for (int j = 1; j < kNodes; ++j)
                X[c][j] = add(X[c][j - 1], mul(unit(sub(X[c][j], X[c][j - 1])), Ls[c][j - 1]));
    }

    // the bones: each rest matrix swung from its bind segment onto the posed one, at the posed joint
    for (int c = 0; c < C; ++c)
        for (int l = 0; l < kLinks; ++l) {
            float S[9];
            const V3 dseg = unit(sub(X[c][l + 1], X[c][l]));
            swing_rows(unit(sub(K[c][l + 1], K[c][l])), dseg, S);
            const float* m = rest[c][l];
            float o[16];
            for (int r = 0; r < 3; ++r) {
                for (int k = 0; k < 3; ++k)
                    o[r * 4 + k] = m[r * 4] * S[k] + m[r * 4 + 1] * S[3 + k] + m[r * 4 + 2] * S[6 + k];
                o[r * 4 + 3] = 0.0f;
            }
            // a gathered segment squeezes its skin along the segment
            const float sq = Ls[c][l] / fmx(L0[c][l], 1e-6f) - 1.0f;
            if (gather && sq != 0.0f)
                for (int r = 0; r < 3; ++r) {
                    const float a = (o[r * 4] * dseg[0] + o[r * 4 + 1] * dseg[1] + o[r * 4 + 2] * dseg[2]) * sq;
                    for (int k = 0; k < 3; ++k)
                        o[r * 4 + k] += a * dseg[k];
                }
            o[12] = X[c][l][0];
            o[13] = X[c][l][1];
            o[14] = X[c][l][2];
            o[15] = 1.0f;
            std::memcpy(::kernel::ps2mem::ps2ptr<float>(world + static_cast<uint32_t>(st.chain[c].bone[l]) * 0x40u), o,
                        64);
        }
    // AOM_SKIRT_LOG=1: per call, the step, seat blend, each strand's hem angle off its bind (degrees), the second
    // joint's distance from its bind (cm), and the hem's move since the last call (cm)
    static const bool s_log = std::getenv("AOM_SKIRT_LOG") != nullptr;
    if (s_log) {
        static unsigned s_n = 0;
        std::fprintf(stderr, "[skirt-bones] n=%u cc=%p dt=%.4f seat=%.2f base=(%.3f,%.3f,%.3f) swing", s_n++,
                     static_cast<const void*>(cc), static_cast<double>(dtRaw), static_cast<double>(seat),
                     static_cast<double>(pelvis[0]), static_cast<double>(pelvis[1]), static_cast<double>(pelvis[2]));
        for (int c = 0; c < C; ++c) {
            const V3 u = sub(K[c][kLinks], K[c][0]), v = sub(X[c][kLinks], X[c][0]);
            const float cs = dot(u, v) / fmx(len(u) * len(v), 1e-9f);
            std::fprintf(stderr, " %.1f", static_cast<double>(std::acos(fmn(fmx(cs, -1.0f), 1.0f)) * 57.29578f));
        }
        std::fprintf(stderr, " top");
        for (int c = 0; c < C; ++c)
            std::fprintf(stderr, " %.1f", static_cast<double>(len(sub(X[c][1], K[c][1])) * 100.0f));
        std::fprintf(stderr, " hemrel");
        for (int c = 0; c < C; ++c)
            std::fprintf(stderr, " %.2f",
                         static_cast<double>(len(sub(sub(X[c][kLinks], pelvis), sk.lastHem[c])) * 100.0f));
        std::fprintf(stderr, "\n");
        for (int c = 0; c < C; ++c)
            sk.lastHem[c] = sub(X[c][kLinks], pelvis);
    }
    // AOM_SKIRT_DUMP=<file>: the whole skeleton per step, for measuring the skinned mesh offline:
    // "SKD1", bone count, the inverse binds (16 floats each), then per step the
    // motion kind, the step, the seat blend and each bone's world rows 0-3 (12 floats).
    static std::FILE* s_dump = [] {
        const char* e = std::getenv("AOM_SKIRT_DUMP");
        return e ? std::fopen(e, "wb") : nullptr;
    }();
    // the player only (a cutscene copy or a co-op partner is skipped)
    if (s_dump && static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cc)) - 0x90u ==
                      static_cast<uint32_t>(::gamecore::GAMEUTIL_get_player_obj())) {
        const int32_t n = ccObj->layout.nbNodes;
        static bool s_head = false;
        if (!s_head) {
            s_head = true;
            std::fwrite("SKD1", 1, 4, s_dump);
            std::fwrite(&n, 4, 1, s_dump);
            for (int32_t b = 0; b < n; ++b)
                std::fwrite(mat_at(invBind, b), 4, 16, s_dump);
        }
        const uint32_t obj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cc)) - 0x90u;
        const int32_t kind = ::manager::GAMEUTIL_get_motion_kind(static_cast<int>(obj));
        std::fwrite(&kind, 4, 1, s_dump);
        std::fwrite(&dtRaw, 4, 1, s_dump);
        std::fwrite(&seat, 4, 1, s_dump);
        for (int32_t b = 0; b < n; ++b) {
            const float* m = mat_at(world, b);
            const float r[12] = {m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10], m[12], m[13], m[14]};
            std::fwrite(r, 4, 12, s_dump);
        }
        std::fflush(s_dump);
    }
}

inline void step_rig(uint8_t* cc, const Rig& rig, State& st) {
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    const uint32_t world = ccObj->layout.nodeMatrices2.addr;
    const uint32_t invBind = ccObj->initialInverseMatrices.addr;
    const Params& p = rig.p;
    const int C = st.chains;
    const float s = ccObj->layout.scale[0];
    // rest[c][l]: the bind of each joint on the current anchor; R[c][j] the nodes' rest (the tip
    // extends the last segment), K[c][j] the same on the anchor alone (the rest matrices' own segments)
    float rest[kMaxChains][kLinks][16];
    V3 R[kMaxChains][kNodes], K[kMaxChains][kNodes];
    for (int c = 0; c < C; ++c) {
        for (int l = 0; l < kLinks; ++l) {
            if (!rest_on(world, invBind, st.chain[c].bone[l], st.anchor, s, rest[c][l]))
                return;
            K[c][l] = R[c][l] = row3(rest[c][l]);
            if (st.follow >= 0 && l > 0) {
                float f[16];
                if (!rest_on(world, invBind, st.chain[c].bone[l], st.follow, s, f))
                    return;
                const float w = p.follow * static_cast<float>(l) / kLinks;
                R[c][l] = add(mul(K[c][l], 1.0f - w), mul(row3(f), w));
            }
        }
        K[c][kLinks] = add(K[c][kLinks - 1], mul(sub(K[c][kLinks - 1], K[c][kLinks - 2]), p.tip));
        R[c][kLinks] = add(R[c][kLinks - 1], mul(sub(R[c][kLinks - 1], R[c][kLinks - 2]), p.tip));
    }
    const V3 base = row3(mat_at(world, st.anchor));
    // the skirt's axis: the waist centre and the direction from the hem centre up to it
    V3 axisO{0, 0, 0}, hem{0, 0, 0};
    for (int c = 0; c < C; ++c) {
        axisO = add(axisO, mul(R[c][0], 1.0f / C));
        hem = add(hem, mul(R[c][kLinks], 1.0f / C));
    }
    V3 axisU = sub(axisO, hem);
    axisU = mul(axisU, 1.0f / fmx(len(axisU), 1e-6f));
    V3 outR[kMaxChains][kNodes];
    for (int c = 0; c < C; ++c)
        for (int j = 0; j < kNodes; ++j) {
            const V3 q = sub(R[c][j], axisO);
            outR[c][j] = sub(q, mul(axisU, dot(q, axisU)));
        }
    const float dtRaw = ccObj->preprocessDeltaTime;
    // p_C2C is the step in seconds (0.015-0.017 in play; 0.45-0.5 under --cutscene-fast), in 1/60 s
    // sub-steps of at most four
    const float frames = fmn(fmx(dtRaw * 60.0f, 0.0f), 4.0f);
    V3 move = sub(base, st.base);
    if (!st.live || dot(move, move) > 1.0f) {
        for (int c = 0; c < C; ++c)
            for (int j = 0; j < kNodes; ++j)
                st.x[c][j] = st.xp[c][j] = R[c][j];
        move = {0, 0, 0};
        st.live = true;
    }
    st.base = base;
    const V3 carry = {move[0] * p.carryXZ, move[1] * p.carryY, move[2] * p.carryXZ};
    const int sub_steps = frames > 0.0f ? std::max(1, static_cast<int>(std::lround(frames))) : 0;  // paused: hold
    const float h = sub_steps ? frames / static_cast<float>(sub_steps) / 60.0f : 0.0f;
    const V3 gstep = {0.0f, -p.gravity * h * h, 0.0f};
    const float keep = std::pow(1.0f - p.damping, h * 60.0f);
    V3 leg[2][3];
    static constexpr int kLeg[2][3] = {{1, 2, 3}, {5, 6, 7}};
    for (int g = 0; g < 2; ++g)
        for (int k = 0; k < 3; ++k)
            leg[g][k] = row3(mat_at(world, kLeg[g][k]));
    const float cosMax = std::cos(p.cone * 0.017453292f), sinMax = std::sin(p.cone * 0.017453292f);
    const float cosHard = std::cos(p.coneHard * 0.017453292f), sinHard = std::sin(p.coneHard * 0.017453292f);
    for (int c = 0; c < C; ++c)
        for (int j = 0; j < kNodes; ++j) {
            st.x[c][j] = add(st.x[c][j], carry);
            st.xp[c][j] = add(st.xp[c][j], carry);
        }
    for (int it = 0; it < sub_steps; ++it) {
        for (int c = 0; c < C; ++c) {
            st.x[c][0] = st.xp[c][0] = R[c][0];
            for (int j = 1; j < kNodes; ++j) {
                const V3 v = mul(sub(st.x[c][j], st.xp[c][j]), keep);
                st.xp[c][j] = st.x[c][j];
                const float k = p.stiffness * (2.0f - static_cast<float>(j - 1) / (kNodes - 2)) * h * 60.0f;
                st.x[c][j] = add(add(add(st.x[c][j], v), gstep), mul(sub(R[c][j], st.x[c][j]), fmn(k, 1.0f)));
            }
        }
        for (int pass = 0; pass < 2; ++pass) {
            // Neighbours round the waist (front R, front L, side L, back L, back R, side R) may not drift apart
            // past `ring` x their rest gap (the two front chains `frontRing`), so the front cannot open round a leg.
            static constexpr int kRing[6] = {0, 1, 5, 3, 2, 4};
            if (rig.legs)
                for (int r = 0; r < C; ++r) {
                    const int a = kRing[r], b = kRing[(r + 1) % C];
                    for (int j = 1; j < kNodes; ++j) {
                        const float g = len(sub(R[a][j], R[b][j])) * (r == 0 ? p.frontRing : p.ring);
                        V3 d = sub(st.x[b][j], st.x[a][j]);
                        const float dl = len(d);
                        if (dl <= g || dl < 1e-6f)
                            continue;
                        const V3 fix = mul(d, 0.5f * (dl - g) / dl);
                        st.x[a][j] = add(st.x[a][j], fix);
                        st.x[b][j] = sub(st.x[b][j], fix);
                    }
                }
            // The cone about each rest segment before the legs: a raised knee may carry the front past it.
            for (int c = 0; c < C; ++c)
                for (int j = 1; j < kNodes; ++j) {
                    const V3 restSeg = sub(R[c][j], R[c][j - 1]);
                    const V3 axis = mul(restSeg, 1.0f / fmx(len(restSeg), 1e-6f));
                    st.x[c][j] = limit_cone(st.x[c][j - 1], st.x[c][j], axis, cosMax, sinMax);
                }
            if (rig.legs) {
                // The legs push the joints and the midpoints of the cloth between neighbouring chains, always
                // out from the skirt's axis: a point the leg has passed is put back in front of it, not behind.
                // The push moves the last positions too, so it carries the cloth without giving it speed.
                V3 pre[kMaxChains][kNodes];
                std::memcpy(pre, st.x, sizeof pre);
                for (int c = 0; c < C; ++c)
                    for (int j = 1; j < kNodes; ++j)
                        for (int g = 0; g < 2; ++g) {
                            push_leg_out(st.x[c][j], leg[g][0], leg[g][1], p.thigh, p.hip, p.knee, outR[c][j]);
                            push_leg_out(st.x[c][j], leg[g][1], leg[g][2], p.shin, p.knee, 0.0f, outR[c][j]);
                        }
                // the middle of each segment down a chain: its lower node takes the push
                for (int c = 0; c < C; ++c)
                    for (int j = 1; j < kNodes; ++j) {
                        const V3 m0 = mul(add(st.x[c][j - 1], st.x[c][j]), 0.5f);
                        V3 m = m0;
                        for (int g = 0; g < 2; ++g) {
                            push_leg_out(m, leg[g][0], leg[g][1], p.thigh, p.hip, p.knee, outR[c][j]);
                            push_leg_out(m, leg[g][1], leg[g][2], p.shin, p.knee, 0.0f, outR[c][j]);
                        }
                        st.x[c][j] = add(st.x[c][j], sub(m, m0));
                    }
                for (int r = 0; r < C; ++r) {
                    const int a = kRing[r], b = kRing[(r + 1) % C];
                    for (int j = 1; j < kNodes; ++j) {
                        const V3 m0 = mul(add(st.x[a][j], st.x[b][j]), 0.5f);
                        const V3 out = add(outR[a][j], outR[b][j]);
                        V3 m = m0;
                        for (int g = 0; g < 2; ++g) {
                            push_leg_out(m, leg[g][0], leg[g][1], p.thigh, p.hip, p.knee, out);
                            push_leg_out(m, leg[g][1], leg[g][2], p.shin, p.knee, 0.0f, out);
                        }
                        const V3 dm = sub(m, m0);
                        st.x[a][j] = add(st.x[a][j], dm);
                        st.x[b][j] = add(st.x[b][j], dm);
                    }
                }
                for (int c = 0; c < C; ++c)
                    for (int j = 1; j < kNodes; ++j)
                        st.xp[c][j] = add(st.xp[c][j], sub(st.x[c][j], pre[c][j]));
            }
            // Segment lengths last, along each segment's direction, so a leg's push outlasts the cone; no
            // segment past `coneHard` of its rest direction even so.
            for (int c = 0; c < C; ++c)
                for (int j = 1; j < kNodes; ++j) {
                    V3& x = st.x[c][j];
                    const V3 restSeg = sub(R[c][j], R[c][j - 1]);
                    x = limit_cone(st.x[c][j - 1], x, mul(restSeg, 1.0f / fmx(len(restSeg), 1e-6f)), cosHard, sinHard);
                    const float L0 = len(sub(K[c][j], K[c][j - 1]));
                    V3 d = sub(x, st.x[c][j - 1]);
                    const float dl = len(d);
                    if (dl > 1e-6f)
                        x = add(st.x[c][j - 1], mul(d, L0 / dl));
                }
        }
    }
    for (int c = 0; c < C; ++c)
        for (int l = 0; l < kLinks; ++l) {
            const V3 u0 = sub(K[c][l + 1], K[c][l]), v0 = sub(st.x[c][l + 1], st.x[c][l]);
            const float ul = len(u0), vl = len(v0);
            float S[9];
            swing_rows(mul(u0, 1.0f / fmx(ul, 1e-6f)), mul(v0, 1.0f / fmx(vl, 1e-6f)), S);
            const float* m = rest[c][l];
            float o[16];
            for (int r = 0; r < 3; ++r) {
                for (int k = 0; k < 3; ++k)
                    o[r * 4 + k] = m[r * 4] * S[k] + m[r * 4 + 1] * S[3 + k] + m[r * 4 + 2] * S[6 + k];
                o[r * 4 + 3] = 0.0f;
            }
            o[12] = st.x[c][l][0];
            o[13] = st.x[c][l][1];
            o[14] = st.x[c][l][2];
            o[15] = 1.0f;
            std::memcpy(::kernel::ps2mem::ps2ptr<float>(world + static_cast<uint32_t>(st.chain[c].bone[l]) * 0x40u), o,
                        64);
        }
    // AOM_SKIRT_LOG=1: per step, each chain's tip swing off its rest direction on the anchor alone, then (the
    // hair) each chain's root-to-tip angle from straight down, on the anchor alone and simulated (degrees)
    static const bool s_log = std::getenv("AOM_SKIRT_LOG") != nullptr;
    if (s_log) {
        static unsigned s_n = 0;
        const auto deg = [](const V3& u, const V3& v) {
            const float cs = dot(u, v) / fmx(len(u) * len(v), 1e-9f);
            return static_cast<double>(std::acos(fmn(fmx(cs, -1.0f), 1.0f)) * 57.29578f);
        };
        std::fprintf(stderr, "[%s-bones] n=%u cc=%p dt=%.3f base=(%.3f,%.3f,%.3f) swing", rig.legs ? "skirt" : "hair",
                     s_n++, static_cast<const void*>(cc), static_cast<double>(dtRaw), static_cast<double>(base[0]),
                     static_cast<double>(base[1]), static_cast<double>(base[2]));
        for (int c = 0; c < C; ++c)
            std::fprintf(stderr, " %.1f", deg(sub(K[c][kLinks], K[c][0]), sub(st.x[c][kLinks], st.x[c][0])));
        // the second node's distance from its rest (cm): how far the top of each chain stands off the body
        std::fprintf(stderr, " top");
        for (int c = 0; c < C; ++c)
            std::fprintf(stderr, " %.1f", static_cast<double>(len(sub(st.x[c][1], R[c][1])) * 100.0f));
        if (!rig.legs) {
            const V3 down{0.0f, -1.0f, 0.0f};
            std::fprintf(stderr, " down rigid/sim");
            for (int c = 0; c < C; ++c)
                std::fprintf(stderr, " %.0f/%.0f", deg(sub(K[c][kLinks], K[c][0]), down),
                             deg(sub(st.x[c][kLinks], st.x[c][0]), down));
        }
        std::fprintf(stderr, "\n");
    }
}

inline void step(uint8_t* cc) {
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    static std::map<std::pair<const uint8_t*, int>, State> s_state;
    const uint32_t skel = static_cast<const uint32_t>(ccObj->skeleton);
    const uint32_t world = ccObj->layout.nodeMatrices2.addr;
    const uint32_t invBind = ccObj->initialInverseMatrices.addr;
    if (skel < 0x10000u || world < 0x10000u || invBind < 0x10000u || ccObj->layout.nbNodes <= 29)
        return;
    int n = 0;
    const Rig* r = rigs(n);
    for (int i = 0; i < n; ++i) {
        State& st = s_state[{cc, i}];
        if (st.skel != skel) {
            st = State{};
            st.skel = skel;
            st.chains = find_chains(skel, r[i], st);
        }
        if (st.chains == 0)
            continue;
        if (r[i].legs) {
            static std::map<const uint8_t*, SkirtState> s_skirt;
            step_skirt(cc, st, s_skirt[cc]);
            aom_reach::sheath_on_skirt(cc, st);
        } else {
            step_rig(cc, r[i], st);
        }
    }
}

}  // namespace aom_skirt

// In ExecCharaGeometry after GetMotionMatrix, before UpdateLayoutClassGeometry.
extern "C" void aomcc_skirt_bones_step(uint8_t* cc) {
    if (!::kernel::nicoOverlay().convertedCharacterInPlay())
        return;
    aom_skirt::step(cc);
}

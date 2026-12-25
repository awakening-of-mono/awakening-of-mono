#pragma once
#include "../kernel_decls.h"

namespace kernel {
// Exact port of iosAbsVector (PREVIEW KERNEL 0x400118a8):
// UPGRADED: mods -- iosAbsVector is hookable
//   VU0 vabs: absolute value of all vector components.
//   Used by MANAGER ClipJudgeVolumeInfo.
inline void iosAbsVector(float* out, const float* in) {
    AOM_MOD_HOOK(iosAbsVector, out, in);
    using namespace vu0;
    vec4f v = load(in);
    vec4f absv = vabs(v);
    store(out, absv);
}

// Exact port of iosFmodf (RETAIL KERNEL 0x4000D568)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4000D2C0 -- the tail call to fmodf (0x4000D574), not the host libm
// UPGRADED: mods -- iosFmodf is hookable
inline float iosFmodf(float a, float b) {
    AOM_MOD_HOOK(iosFmodf, a, b);
    return kernel::fmodf(a, b);
}

// Exact port of iosGetACos (PREVIEW KERNEL 0x40011310):
// UPGRADED: mods -- iosGetACos is hookable
inline float iosGetACos(int32_t val) {
    AOM_MOD_HOOK(iosGetACos, val);
    const float x = static_cast<float>(val) * 4.656609819964075e-10f;  // 0x2ffffff5
    // powers built by repeated multiply, exactly as 0x40011364..0x400113a0 does
    const float x2 = x * x, x3 = x2 * x, x4 = x3 * x, x5 = x4 * x;
    const float x6 = x5 * x, x7 = x6 * x, x8 = x7 * x, x9 = x8 * x;
    float acc = 1.570796251296997f - x;      // 0x3fc90fda  pi/2
    acc -= x3 * 0.1666666567325592f;         // 0x3e2aaaaa  1/6
    acc -= x5 * 0.07499999552965164f;        // 0x3d999999  3/40
    acc -= x7 * 0.0446428544819355f;         // 0x3d36db6d  15/336
    return acc - x9 * 0.03038194216787815f;  // 0x3cf8e38d  35/1152
}

// Exact port of iosGetACosf (PREVIEW KERNEL 0x40011288):
// UPGRADED: mods -- iosGetACosf is hookable
inline float iosGetACosf(float val) {
    AOM_MOD_HOOK(iosGetACosf, val);
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    // Saturating as on the EE: |val| above ~1.9e4 overflows x9 to inf on the host, max-float there.
    // powers built by repeated multiply, in the same order as 0x400112c0..0x40011300
    const float x2 = ps2_fmul(val, val), x3 = ps2_fmul(x2, val), x4 = ps2_fmul(x3, val), x5 = ps2_fmul(x4, val);
    const float x6 = ps2_fmul(x5, val), x7 = ps2_fmul(x6, val), x8 = ps2_fmul(x7, val), x9 = ps2_fmul(x8, val);
    float acc = ps2_fsub(1.570796251296997f, val);             // 0x3fc90fda  pi/2
    acc = ps2_fsub(acc, ps2_fmul(x3, 0.1666666567325592f));    // 0x3e2aaaaa  1/6
    acc = ps2_fsub(acc, ps2_fmul(x5, 0.07499999552965164f));   // 0x3d999999  3/40
    acc = ps2_fsub(acc, ps2_fmul(x7, 0.0446428544819355f));    // 0x3d36db6d  15/336
    return ps2_fsub(acc, ps2_fmul(x9, 0.03038194216787815f));  // 0x3cf8e38d  35/1152
}

// Exact port of iosGetACosfExact (PREVIEW KERNEL 0x400113B0)
// UPGRADED: mods -- iosGetACosfExact is hookable
//   The out-of-range arms return literals: pi here is 0x40490FDA, one ulp below libm's acos(-1).
inline float iosGetACosfExact(float val) {
    AOM_MOD_HOOK(iosGetACosfExact, val);
    if (1.0f <= val)
        return 0.0f;  // 0x400113C4 c.ole.s ; f0 = 0
    if (val <= -1.0f)
        return 0x1.921fb4p+1f;  // 0x400113E4 c.ole.s ; f0 = 0x40490FDA
    return kernel::acosf(val);  // 0x400113F0 j acosf
}

// Exact port of iosGetASin (PREVIEW KERNEL 0x400114E8):
// UPGRADED: mods -- iosGetASin is hookable
//   UNRECOVERABLE: the PARAMETER is undecidable -- the body reads neither a0 nor f12, so its
//   type and even its existence leave no trace in the code. CHOICE: keep `float`, tie-breaker =
//   consistency with its sibling iosGetASinfExact (0x40011408), which does take a float.
inline float iosGetASin(float val) {
    AOM_MOD_HOOK(iosGetASin, val);
    return 0.0f;
}

// Exact port of iosGetASinfExact (PREVIEW KERNEL 0x40011408)
// UPGRADED: mods -- iosGetASinfExact is hookable
//   The out-of-range arms return +-0x3FC90FDA, one ulp below libm's asin(+-1).
inline float iosGetASinfExact(float val) {
    AOM_MOD_HOOK(iosGetASinfExact, val);
    if (1.0f <= val)
        return 0x1.921fb4p+0f;  // 0x40011424 c.ole.s ; f0 = 0x3FC90FDA
    if (val <= -1.0f)
        return -0x1.921fb4p+0f;  // 0x40011444 c.ole.s ; f0 = 0xBFC90FDA
    return kernel::asinf(val);   // 0x40011450 j asinf
}

// Exact port of iosGetATan2 (PREVIEW KERNEL 0x400114F8).  THE WHOLE FUNCTION IS THREE INSTRUCTIONS
// UPGRADED: mods -- iosGetATan2 is hookable
//   UNRECOVERABLE: the PARAMETERS are undecidable -- the body reads neither a0/a1 nor f12/f13,
//   so their types, order and even their existence leave no trace.  CHOICE: keep (float y,
//   float x), tie-breaker = consistency with iosGetATan2fExact, whose two floats ARE observed.
inline float iosGetATan2(float y, float x) {
    AOM_MOD_HOOK(iosGetATan2, y, x);
    return 0.0f;
}

// Exact port of iosGetATan2fExact (PREVIEW KERNEL 0x40011480):
// UPGRADED: mods -- iosGetATan2fExact is hookable
inline float iosGetATan2fExact(float y, float x) {
    AOM_MOD_HOOK(iosGetATan2fExact, y, x);
    // Preview version clamps:
    if (x > 1.0f)
        x = 1.0f;
    if (x < -1.0f)
        x = -1.0f;
    if (y > 1.0f)
        y = 1.0f;
    if (y < -1.0f)
        y = -1.0f;
    return kernel::atan2f(y, x);  // 0x40011D20 j atan2f
}

// Exact port of iosGetATan2fExact2 (RETAIL KERNEL 0x40011D28)
// UPGRADED: mods -- iosGetATan2fExact2 is hookable
inline float iosGetATan2fExact2(float y, float x) {
    AOM_MOD_HOOK(iosGetATan2fExact2, y, x);
    return kernel::atan2f(y, x);  // 0x40011D34 j atan2f
}

// Exact port of iosGetATanfExact (PREVIEW KERNEL 0x40011468)
// UPGRADED: mods -- iosGetATanfExact is hookable
// FIVE instructions
inline float iosGetATanfExact(float val) {
    AOM_MOD_HOOK(iosGetATanfExact, val);
    return kernel::atanf(val);
}

// Exact port of iosGetAlignSinCosf (PREVIEW KERNEL 0x40010DA0)
// UPGRADED: mods -- iosGetAlignSinCosf is hookable
inline void iosGetAlignSinCosf(float rad, float* outSin, float* outCos) {
    AOM_MOD_HOOK(iosGetAlignSinCosf, rad, outSin, outCos);
    float sc[4];             // 0x40010DB4 a0 = sp: the 16-byte scratch quadword
    iosGetSinCosf(sc, rad);  // 0x40010DB0 jal iosGetSinCosf -> { cos, sin, 0, 0 }
    *outSin = sc[1];
    *outCos = sc[0];
}

// Exact port of iosGetArbitraryUpVectorElement (PREVIEW KERNEL 0x40011900)
// UPGRADED: mods -- iosGetArbitraryUpVectorElement is hookable
//   out = (in x ref) x in, with no normalise. ref is picked on in.y against 0x3F34FDF3:
//   above it -Z (0x400330B0), below its negative +Z (0x40033060), otherwise +Y (0x40033050).
inline void iosGetArbitraryUpVectorElement(float* out, const float* in) {
    AOM_MOD_HOOK(iosGetArbitraryUpVectorElement, out, in);
    constexpr float kLimit = 0x1.69fbe6p-1f;  // 0x3F34FDF3
    const float* const kNegZ = ::ZUnitVectorInv;
    const float* const kPosZ = ::ZUnitVector;
    const float* const kPosY = ::YUnitVector;
    const float* ref;
    if (kLimit < in[1])
        ref = kNegZ;  // 0x40011910 c.olt.s f0,f1
    else if (in[1] < -kLimit)
        ref = kPosZ;  // 0x40011934 c.olt.s f1,f0
    else
        ref = kPosY;
    const float ix = in[0], iy = in[1], iz = in[2];
    const float cx = iy * ref[2] - ref[1] * iz;
    const float cy = iz * ref[0] - ref[2] * ix;
    const float cz = ix * ref[1] - ref[0] * iy;
    // 0x40011974 the same pair on (c, in) = c x in
    out[0] = cy * iz - iy * cz;
    out[1] = cz * ix - iz * cx;
    out[2] = cx * iy - ix * cy;
    out[3] = 0.0f;
}

// Exact port of iosGetCos (PREVIEW KERNEL 0x40011210)
// UPGRADED: mods -- iosGetCos is hookable
inline float iosGetCos(int32_t angle) {
    AOM_MOD_HOOK(iosGetCos, angle);
    constexpr float kQ31 = 0x1.ffffeap-32f;  // 0x2FFFFFF5
    constexpr float kPiDA = 0x1.921fb4p+1f;  // 0x40490FDA
    return iosGetCosf(static_cast<float>(angle) * kQ31 * kPiDA);
}

// Exact port of iosGetCosf (PREVIEW KERNEL 0x40011048)
// UPGRADED: mods -- iosGetCosf is hookable
inline float iosGetCosf(float rad) {
    AOM_MOD_HOOK(iosGetCosf, rad);
    // 0x40011054 / 0x4001106C / 0x400110C4 / 0x40011088: the four FP constants, by bit pattern.
    constexpr float kHalfPi = 0x1.921fb6p+0f;  // 0x3FC90FDB
    constexpr float kPi = 0x1.921fb6p+1f;      // 0x40490FDB
    constexpr float kNegPi = -0x1.921fb6p+1f;  // 0xC0490FDB
    constexpr float kTwoPi = 0x1.921fb6p+2f;   // 0x40C90FDB

    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    // Every step saturates as on the EE: a huge |rad| (MotSpdCtrl_Update's timer after a zero
    // decay time) gives a finite result there, where host float arithmetic gives inf - inf = NaN.
    // --- range reduction (0x40011060..0x40011108) -------------------------------------
    if (rad < 0.0f) {            // c.olt.s f12,f0 ; bc1f 0x400110C4
        if (!(kNegPi <= rad)) {  // c.ole.s f1,f12 ; bc1t 0x400110B8
            float t = ::vu0::ps2_div(ps2_fsub(ps2_fsub(0.0f, kNegPi), rad), kTwoPi);  // sub.s ; sub.s ; div.s
            t = static_cast<float>(::vu0::ps2_cvt_w_s(t));                            // cvt.w.s ; cvt.s.w
            rad = ps2_fadd(rad, ps2_fmul(t, kTwoPi));                                 // mul.s ; add.s
        }
    } else {
        if (!(rad < kPi)) {                                        // c.olt.s f12,f1 ; bc1t 0x4001110C
            float t = ::vu0::ps2_div(ps2_fadd(kPi, rad), kTwoPi);  // add.s f4,f1,f12 ; div.s
            t = static_cast<float>(::vu0::ps2_cvt_w_s(t));
            rad = ps2_fsub(rad, ps2_fmul(t, kTwoPi));  // mul.s ; sub.s
        }
    }
    const float t = (rad < 0.0f) ? ps2_fadd(kHalfPi, rad) : ps2_fsub(kHalfPi, rad);

    // --- VU0 evaluator (0x40011110..0x40011158) ----------------------------------------
    // vf16.w = t (vmr32.w), vf18.x = vf0.x + t, vf16.x = t*t, vf19 = coef * t, then the
    // per-lane x^2 ladder with the partial sums interleaved exactly as issued.
    float acc = ps2_fadd(0.0f, t);            // vaddbc.x.x vf18,vf0,vf16
    const float t2 = ps2_fmul(t, t);          // vmul.x vf16,vf16,vf16
    float lx = ps2_fmul(0x1.5d3828p-19f, t);  // vmulbc.xyzw.w vf19,vf15,vf16
    float ly = ps2_fmul(-0x1.9f643ep-13f, t);
    float lz = ps2_fmul(0x1.110e7cp-7f, t);
    float lw = ps2_fmul(-0x1.555548p-3f, t);
    lx = ps2_fmul(lx, t2);
    ly = ps2_fmul(ly, t2);
    lz = ps2_fmul(lz, t2);
    lw = ps2_fmul(lw, t2);  // vmulbc.xyzw.x vf19,vf19,vf16
    lx = ps2_fmul(lx, t2);
    ly = ps2_fmul(ly, t2);
    lz = ps2_fmul(lz, t2);    // vmulbc.xyz.x
    acc = ps2_fadd(acc, lw);  // vaddbc.x.w vf18,vf18,vf19
    lx = ps2_fmul(lx, t2);
    ly = ps2_fmul(ly, t2);    // vmulbc.xy.x
    acc = ps2_fadd(acc, lz);  // vaddbc.x.z
    lx = ps2_fmul(lx, t2);    // vmulbc.x.x
    acc = ps2_fadd(acc, ly);  // vaddbc.x.y
    acc = ps2_fadd(acc, lx);  // vaddbc.x.x
    return acc;               // qmfc2 a3,vf18 ; mov.s f0,f12
}

// Exact port of iosGetDRandomVector (PREVIEW KERNEL 0x40011868)
// UPGRADED: mods -- iosGetDRandomVector is hookable
//   One R-register advance per lane, then ((r-1) + (r-1)) - 1 in [-1,1).
// UNRECOVERABLE: out[3] is the stale vf5.w, as in iosGetRandomVector; same CHOICE (0.0f).
inline void iosGetDRandomVector(float* out) {
    AOM_MOD_HOOK(iosGetDRandomVector, out);
    const float x = vu0::vrnext() - 1.0f;  // 0x40011868 vrnext.x ; 0x40011874 vsubbc.xyz.w
    const float y = vu0::vrnext() - 1.0f;  // 0x4001186C vrnext.y
    const float z = vu0::vrnext() - 1.0f;  // 0x40011870 vrnext.z
    out[0] = (x + x) - 1.0f;               // 0x40011878 vadd.xyz ; 0x4001187C vsubbc.xyz.w
    out[1] = (y + y) - 1.0f;
    out[2] = (z + z) - 1.0f;
    out[3] = 0.0f;
}

// Exact port of iosGetExceptAxisVector (PREVIEW KERNEL 0x40011B40)
// UPGRADED: mods -- iosGetExceptAxisVector is hookable
inline void iosGetExceptAxisVector(float* out, const float* in, const float* axisVec) {
    AOM_MOD_HOOK(iosGetExceptAxisVector, out, in, axisVec);
    const float d = in[0] * axisVec[0] + in[1] * axisVec[1] + in[2] * axisVec[2];
    out[0] = in[0] - axisVec[0] * d;
    out[1] = in[1] - axisVec[1] * d;
    out[2] = in[2] - axisVec[2] * d;
    out[3] = in[3];  // vsub.xyz: w lane carried from in
}

// Exact port of iosGetInverseVectorXYZ (PREVIEW KERNEL 0x40011B18)
// UPGRADED: mods -- iosGetInverseVectorXYZ is hookable
//   xyz *= -1.0f and the w lane is in.w: `vmulbc.xyz.x` (0x40011B2C) never writes w.
inline void iosGetInverseVectorXYZ(float* out, const float* in) {
    AOM_MOD_HOOK(iosGetInverseVectorXYZ, out, in);
    const float w = in[3];
    out[0] = in[0] * -1.0f;
    out[1] = in[1] * -1.0f;
    out[2] = in[2] * -1.0f;
    out[3] = w;
}

// Exact port of iosGetLengthPointToLine (PREVIEW KERNEL 0x40011A60)
// UPGRADED: mods -- iosGetLengthPointToLine is hookable
//   Despite the name it returns a VECTOR: out = d * (((P.d) - (A.d)) / |d|^2) with d = B - A,
//   the projection of P - A onto the line.  |d|^2 is re-squared from vsqrt's Q (0x40011A88,
//   0x40011AE4), and the divide is an unguarded div.s.
inline void iosGetLengthPointToLine(float* out, const float* a, const float* b, const float* p) {
    AOM_MOD_HOOK(iosGetLengthPointToLine, out, a, b, p);
    const float dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2], dw = b[3] - a[3];
    const float len = vu0::vsqrt((dx * dx + dy * dy) + dz * dz);    // 0x40011A88 vsqrt Q,vf7w
    const float ad = ((0.0f + a[0] * dx) + a[1] * dy) + a[2] * dz;  // 0x40011AA8..B0
    const float pd = ((0.0f + p[0] * dx) + p[1] * dy) + p[2] * dz;  // 0x40011ACC..D4
    const float t = vu0::vdiv(-ad + pd, len * len);                 // 0x40011AE0..F4
    out[0] = dx * t;
    out[1] = dy * t;
    out[2] = dz * t;
    out[3] = dw * t;  // vmulbc.xyzw.x
}

// --- Random number generator (VU0 R register based) ---

// Exact port of iosInitRandom (RETAIL KERNEL 0x40012030)
// UPGRADED: mods -- iosInitRandom is hookable
inline void iosInitRandom(float seed) {
    AOM_MOD_HOOK(iosInitRandom, seed);
    using namespace vu0;
    const float vf6_x = seed + 1.0f;  // vaddbc.x.w vf6,vf5,vf0
    const float vf5_x = seed + seed;  // vadd.x vf5,vf5,vf5
    vrinit(vf5_x);
    vrxor(vf6_x);
}

// Exact port of iosGetRandom (RETAIL KERNEL 0x40012050)
// UPGRADED: mods -- iosGetRandom is hookable
inline float iosGetRandom() {
    AOM_MOD_HOOK(iosGetRandom);
    using namespace vu0;
    float vf5_x = 0.0f;
    for (int i = 0; i < 7; ++i)
        vf5_x = vrnext();
    vrinit(vf5_x);
    for (int i = 0; i < 7; ++i)
        vf5_x = vrnext();
    return vf5_x - 1.0f;  // vsubbc.x.w vf5,vf5,vf0
}

// Exact port of iosGetRandomVector (PREVIEW KERNEL 0x40011848)
// UPGRADED: mods -- iosGetRandomVector is hookable
//   ONE R-register advance per lane (vrnext.x / .y / .z), not iosGetRandom's fourteen, then
//   `vsubbc.xyz.w vf5,vf5,vf0` maps [1,2) to [0,1).
// UNRECOVERABLE: out[3].  The sqc2 stores vf5.w, which no instruction here writes -- it is
//   whatever the last VU0 user left in vf5, and the host has no model of vf5 across calls.
//   CHOICE: 0.0f, the value the host body has always stored there.
inline void iosGetRandomVector(float* out) {
    AOM_MOD_HOOK(iosGetRandomVector, out);
    const float x = vu0::vrnext();  // 0x40011848 vrnext.x vf5,R
    const float y = vu0::vrnext();  // 0x4001184C vrnext.y vf5,R
    const float z = vu0::vrnext();  // 0x40011850 vrnext.z vf5,R
    out[0] = x - 1.0f;
    out[1] = y - 1.0f;
    out[2] = z - 1.0f;
    out[3] = 0.0f;
}

// Exact port of iosGetRandomVector0 (PREVIEW KERNEL 0x40011890)
// UPGRADED: mods -- iosGetRandomVector0 is hookable
//   ONE advance written to all three lanes (vrnext.xyz), so x == y == z in [0,1); then
//   `vrxor R,vf5x` folds that value back into R.
// UNRECOVERABLE: out[3] is the stale vf5.w, as in iosGetRandomVector; same CHOICE (0.0f).
inline void iosGetRandomVector0(float* out) {
    AOM_MOD_HOOK(iosGetRandomVector0, out);
    const float v = vu0::vrnext() - 1.0f;  // 0x40011890 vrnext.xyz ; 0x40011894 vsubbc.xyz.w
    vu0::vrxor(v);                         // 0x40011898 vrxor R,vf5x
    out[0] = v;
    out[1] = v;
    out[2] = v;
    out[3] = 0.0f;
}

// Exact port of iosGetReflectVector (PREVIEW KERNEL 0x400118C0)
// UPGRADED: mods -- iosGetReflectVector is hookable
//   out = v - (n*dot)*2 over xyz; `vsub.xyz vf4,vf4,vf5` (0x400118E0) leaves v.w in the stored lane.
inline void iosGetReflectVector(float* out, const float* v, const float* n) {
    AOM_MOD_HOOK(iosGetReflectVector, out, v, n);
    const float dot = (v[0] * n[0] + v[1] * n[1]) + v[2] * n[2];
    const float vw = v[3];
    const float sx = (n[0] * dot) * 2.0f;  // vmulbc.xyz.x then vmulbc.xyz.w by vf6.w = 2
    const float sy = (n[1] * dot) * 2.0f;
    const float sz = (n[2] * dot) * 2.0f;
    out[0] = v[0] - sx;
    out[1] = v[1] - sy;
    out[2] = v[2] - sz;
    out[3] = vw;
}

// Exact port of iosGetRotXVector (PREVIEW KERNEL 0x4000C088):
// UPGRADED: mods -- iosGetRotXVector is hookable
inline void iosGetRotXVector(float* out, const float* in, float angle) {
    AOM_MOD_HOOK(iosGetRotXVector, out, in, angle);
    float sc[4];
    iosGetSinCosf(sc, angle);  // { cos, sin, 0, 0 }
    float sinA = sc[1];
    float cosA = sc[0];
    out[0] = in[0];
    out[1] = cosA * in[1] - sinA * in[2];
    out[2] = sinA * in[1] + cosA * in[2];
    out[3] = in[3];
}

// Exact port of iosGetRotYVector (PREVIEW KERNEL 0x4000C130):
// UPGRADED: mods -- iosGetRotYVector is hookable
inline void iosGetRotYVector(float* out, const float* in, float angle) {
    AOM_MOD_HOOK(iosGetRotYVector, out, in, angle);
    float sc[4];
    iosGetSinCosf(sc, angle);  // { cos, sin, 0, 0 }
    float sinA = sc[1];
    float cosA = sc[0];
    out[0] = cosA * in[0] + sinA * in[2];
    out[1] = in[1];
    out[2] = -sinA * in[0] + cosA * in[2];
    out[3] = in[3];
}

// Exact port of iosGetSin (PREVIEW KERNEL 0x400111D0)
// UPGRADED: mods -- iosGetSin is hookable
inline float iosGetSin(int32_t angle) {
    AOM_MOD_HOOK(iosGetSin, angle);
    constexpr float kQ31 = 0x1.ffffeap-32f;  // 0x2FFFFFF5
    constexpr float kPiDA = 0x1.921fb4p+1f;  // 0x40490FDA
    return iosGetSinf(static_cast<float>(angle) * kQ31 * kPiDA);
}

// Exact port of iosGetSinCos (PREVIEW KERNEL 0x40011190)
// UPGRADED: mods -- iosGetSinCos is hookable
inline void iosGetSinCos(float* out, int32_t angle) {
    AOM_MOD_HOOK(iosGetSinCos, out, angle);
    constexpr float kQ31 = 0x1.ffffeap-32f;  // 0x2FFFFFF5
    constexpr float kPiDA = 0x1.921fb4p+1f;  // 0x40490FDA
    // 0x400111C4 is a tail JUMP, so out is iosGetSinCosf's own a0 and its sqc2 IS this
    // function's store -- { cos, sin, 0, 0 }, all 16 bytes.  Nothing to add after it.
    iosGetSinCosf(out, static_cast<float>(angle) * kQ31 * kPiDA);
}

// Exact port of iosGetSinCosf (PREVIEW KERNEL 0x40010DD8)
// UPGRADED: mods -- iosGetSinCosf is hookable
//   UNRECOVERABLE: the PARAMETER ORDER.  PS2 EABI draws GPR and FP arguments from INDEPENDENT
//   pools -- `out` arrives in a0 and `rad` in f12 whichever the source listed first -- so
//   `f(float*, float)` and `f(float, float*)` compile to byte-identical PS2 code, and no call
//   site can disambiguate them either.  CHOICE: out first.  Tie-breaker: iosGetSinCos
//   (0x40011190) is already ported as (float* out, int32_t angle) and TAIL-JUMPS here at
//   0x400111C4, so the two cannot disagree about their own shared store; link_bridges.h's
//   C-linkage forwarder for this address and discharge.h's call sites are (out, rad) already.
//   ⚠ The pools are NOT independent on x64: this choice changes generated code, so every call
//   site must agree with it.
inline void iosGetSinCosf(float* out, float rad) {
    AOM_MOD_HOOK(iosGetSinCosf, out, rad);
    constexpr float kHalfPi = 0x1.921fb6p+0f;  // 0x3FC90FDB
    constexpr float kPi = 0x1.921fb6p+1f;      // 0x40490FDB
    constexpr float kNegPi = -0x1.921fb6p+1f;  // 0xC0490FDB
    constexpr float kTwoPi = 0x1.921fb6p+2f;   // 0x40C90FDB

    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    // Saturating as on the EE: a huge |rad| stays finite there, where host floats overflow to NaN.

    // --- range reduction (0x40010DF0..0x40010EA4), identical to iosGetCosf ---------------
    if (rad < 0.0f) {
        if (!(kNegPi <= rad)) {
            float t = ::vu0::ps2_div(ps2_fsub(ps2_fsub(0.0f, kNegPi), rad), kTwoPi);
            t = static_cast<float>(::vu0::ps2_cvt_w_s(t));
            rad = ps2_fadd(rad, ps2_fmul(t, kTwoPi));
        }
    } else {
        if (!(rad < kPi)) {
            float t = ::vu0::ps2_div(ps2_fadd(kPi, rad), kTwoPi);
            t = static_cast<float>(::vu0::ps2_cvt_w_s(t));
            rad = ps2_fsub(rad, ps2_fmul(t, kTwoPi));
        }
    }
    const bool negSin = (rad < 0.0f);  // a3 = 1 on the 0x40010E48 path
    const float t = negSin ? ps2_fadd(kHalfPi, rad) : ps2_fsub(kHalfPi, rad);

    // --- VU0 evaluator (0x40010EA8..0x40010EE4) ------------------------------------------
    float acc = ps2_fadd(0.0f, t);
    const float t2 = ps2_fmul(t, t);
    float lx = ps2_fmul(0x1.5d3828p-19f, t);   // 0x362E9C14  ~ +1/9!
    float ly = ps2_fmul(-0x1.9f643ep-13f, t);  // 0xB94FB21F  ~ -1/7!
    float lz = ps2_fmul(0x1.110e7cp-7f, t);    // 0x3C08873E  ~ +1/5!
    float lw = ps2_fmul(-0x1.555548p-3f, t);   // 0xBE2AAAA4  ~ -1/3!
    lx = ps2_fmul(lx, t2);
    ly = ps2_fmul(ly, t2);
    lz = ps2_fmul(lz, t2);
    lw = ps2_fmul(lw, t2);
    lx = ps2_fmul(lx, t2);
    ly = ps2_fmul(ly, t2);
    lz = ps2_fmul(lz, t2);
    acc = ps2_fadd(acc, lw);
    lx = ps2_fmul(lx, t2);
    ly = ps2_fmul(ly, t2);
    acc = ps2_fadd(acc, lz);
    lx = ps2_fmul(lx, t2);
    acc = ps2_fadd(acc, ly);
    acc = ps2_fadd(acc, lx);

    // --- sin from the cos via the Q pipe (0x40010EE8..0x40010F14) -------------------------
    const float cosv = ps2_fadd(0.0f, acc);                            // vaddbc.xy.x vf18,vf0,vf18
    const float q = vu0::vsqrt(ps2_fsub(1.0f, ps2_fmul(cosv, cosv)));  // vsubbc.w.x + vsqrt (takes |ft|)
    // --- the single sqc2 vf18,0(a0) at 0x40010F18: all 16 bytes ---------------------------
    out[0] = cosv;                                            // lane x
    out[1] = negSin ? ps2_fsub(0.0f, q) : ps2_fadd(0.0f, q);  // lane y: vsubq.y / vaddq.y
    out[2] = 0.0f;                                            // lanes z/w, zeroed at 0x40010EC0
    out[3] = 0.0f;
}

// Exact port of iosGetSinf (PREVIEW KERNEL 0x40010F28)
// UPGRADED: mods -- iosGetSinf is hookable
inline float iosGetSinf(float rad) {
    AOM_MOD_HOOK(iosGetSinf, rad);
    constexpr float kPi = 0x1.921fb6p+1f;      // 0x40490FDB
    constexpr float kNegPi = -0x1.921fb6p+1f;  // 0xC0490FDB
    constexpr float kTwoPi = 0x1.921fb6p+2f;   // 0x40C90FDB

    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    // Saturating as on the EE: a huge |rad| stays finite there, where host floats overflow to NaN.

    // --- range reduction (0x40010F34..0x40010FE0), identical to iosGetCosf ---------------
    if (rad < 0.0f) {
        if (!(kNegPi <= rad)) {
            float t = ::vu0::ps2_div(ps2_fsub(ps2_fsub(0.0f, kNegPi), rad), kTwoPi);
            t = static_cast<float>(::vu0::ps2_cvt_w_s(t));
            rad = ps2_fadd(rad, ps2_fmul(t, kTwoPi));
        }
    } else {
        if (!(rad < kPi)) {
            float t = ::vu0::ps2_div(ps2_fadd(kPi, rad), kTwoPi);
            t = static_cast<float>(::vu0::ps2_cvt_w_s(t));
            rad = ps2_fsub(rad, ps2_fmul(t, kTwoPi));
        }
    }
    const bool negate = !(rad < 0.0f);  // a3 == 0 on the 0x40010FE4 path
    const float t = negate ? ps2_fsub(0.0f, rad) : ps2_fadd(0.0f, rad);

    // --- VU0 evaluator (0x40010FEC..0x40011028) ------------------------------------------
    float acc = ps2_fadd(0.0f, t);
    const float t2 = ps2_fmul(t, t);
    float lx = ps2_fmul(0x1.5d3828p-19f, t);   // 0x362E9C14  ~ +1/9!
    float ly = ps2_fmul(-0x1.9f643ep-13f, t);  // 0xB94FB21F  ~ -1/7!
    float lz = ps2_fmul(0x1.110e7cp-7f, t);    // 0x3C08873E  ~ +1/5!
    float lw = ps2_fmul(-0x1.555548p-3f, t);   // 0xBE2AAAA4  ~ -1/3!
    lx = ps2_fmul(lx, t2);
    ly = ps2_fmul(ly, t2);
    lz = ps2_fmul(lz, t2);
    lw = ps2_fmul(lw, t2);
    lx = ps2_fmul(lx, t2);
    ly = ps2_fmul(ly, t2);
    lz = ps2_fmul(lz, t2);
    acc = ps2_fadd(acc, lw);
    lx = ps2_fmul(lx, t2);
    ly = ps2_fmul(ly, t2);
    acc = ps2_fadd(acc, lz);
    lx = ps2_fmul(lx, t2);
    acc = ps2_fadd(acc, ly);
    acc = ps2_fadd(acc, lx);
    if (negate)
        acc = ps2_fsub(0.0f, acc);  // 0x40011034 vsubbc.xyzw.x vf18,vf0,vf18
    return acc;
}

// Exact port of iosGetStabXYVector (PREVIEW KERNEL 0x400119F0):
// UPGRADED: mods -- iosGetStabXYVector is hookable
inline void iosGetStabXYVector(float* out, const float* in) {
    AOM_MOD_HOOK(iosGetStabXYVector, out, in);
    std::memmove(out, in, 16);  // lq/sq: out may alias in
    out[2] = 0.0f;
    using namespace ::vu0;
    const vec4f vf5 = load(out);
    vec4f vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
    vec4f acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    store(out, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));  // vrsqrt Q,vf0w,vf7w; vmulq.xyz
}

// Exact port of iosGetStabXZVector (PREVIEW KERNEL 0x400117A0)
// UPGRADED: mods -- iosGetStabXZVector is hookable
inline void iosGetStabXZVector(float* out, const float* in) {
    AOM_MOD_HOOK(iosGetStabXZVector, out, in);
    std::memmove(out, in, 16);  // lq/sq: out may alias in
    out[1] = 0.0f;
    using namespace ::vu0;
    const vec4f vf5 = load(out);
    vec4f vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
    vec4f acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    store(out, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));  // vrsqrt Q,vf0w,vf7w; vmulq.xyz
}

// Exact port of iosGetStabYZVector (PREVIEW KERNEL 0x40011A28):
// UPGRADED: mods -- iosGetStabYZVector is hookable
inline void iosGetStabYZVector(float* out, const float* in) {
    AOM_MOD_HOOK(iosGetStabYZVector, out, in);
    std::memmove(out, in, 16);  // lq/sq: out may alias in
    out[0] = 0.0f;
    using namespace ::vu0;
    const vec4f vf5 = load(out);
    vec4f vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
    vec4f acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    store(out, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));  // vrsqrt Q,vf0w,vf7w; vmulq.xyz
}

// Exact port of InitTableSinCos (PREVIEW KERNEL 0x400115C8):
// UPGRADED: mods -- InitTableSinCos is hookable
inline void InitTableSinCos() {
    AOM_MOD_HOOK(InitTableSinCos);
    SinCosTable& t = sinCosTable();
    if (t.initialized)
        return;  // already done (matches: bne v0,zero → return)

    constexpr float step = 6.103515625e-05f;  // 0x38800000 = 1/16384
    constexpr float threshold = 0.5f;         // 0x3f000000
    constexpr float halfPi = 1.5707963f;      // 0x3fc90fda

    for (int i = 0; i < IOS_SINCOS_TABLE_SIZE; i++) {
        float angle = static_cast<float>(i) * step;
        float rad = angle * halfPi;
        if (angle > threshold) {
            const float s = kernel::sinf(rad);            // 0x40011650
            t.sinTable[i] = kernel::sqrtf(1.0f - s * s);  // 0x40011658..88
        } else {
            t.sinTable[i] = kernel::cosf(rad);  // 0x40011690..98
        }
    }
    t.initialized = 1;
}

// Exact port of InitMath (RETAIL KERNEL 0x4000B580)
// UPGRADED: mods -- InitMath is hookable
inline void InitMath() {
    AOM_MOD_HOOK(InitMath);
    iosInitPushPosVuSema();
    // 4000b590..4000b5e4: VIF0 MARK/ERR cleared, VIF0 FBRST reset, VU0 reset (FBRST |= 2), then
    // STCYCL/STMASK/STMOD/ITOP sent to the VIF0 FIFO -- PS2 hardware; the host has no VIF0/VU0 unit.
    InitQuaternionDrive();
    InitTableSinCos();
}

// Exact port of iosGetTableCos (PREVIEW KERNEL 0x40011580):
// UPGRADED: mods -- iosGetTableCos is hookable
inline float iosGetTableCos(int16_t angle) {
    AOM_MOD_HOOK(iosGetTableCos, angle);
    InitTableSinCos();
    const SinCosTable& t = sinCosTable();
    int32_t a = static_cast<int16_t>(angle);
    if (a < 0)
        a = -a;
    bool negate = false;
    if (a >= 16384) {
        negate = true;
        a = 0x8000 - a;
    }
    float val = t.sinTable[a];
    return negate ? -val : val;
}

// Exact port of iosGetTableSin (PREVIEW KERNEL 0x40011530):
// UPGRADED: mods -- iosGetTableSin is hookable
inline float iosGetTableSin(int16_t angle) {
    AOM_MOD_HOOK(iosGetTableSin, angle);
    InitTableSinCos();
    const SinCosTable& t = sinCosTable();
    int32_t a = static_cast<int16_t>(angle + static_cast<int16_t>(0xC000));  // subtract quarter turn
    if (a < 0)
        a = -a;
    bool negate = false;
    if (a >= 16384) {
        negate = true;
        a = 0x8000 - a;
    }
    float val = t.sinTable[a];  // reuses sin table (which is actually cos table offset)
    return negate ? -val : val;
}

// Exact port of iosGetTan (PREVIEW KERNEL 0x40011250)
// UPGRADED: mods -- iosGetTan is hookable
inline float iosGetTan(int32_t angle) {
    AOM_MOD_HOOK(iosGetTan, angle);
    float sc[4];                          // the binary's 16-byte stack quadword
    iosGetSinCos(sc, angle);              // [cos, sin, 0, 0]
    return ::vu0::ps2_div(sc[1], sc[0]);  // div.s f0,f1,f0  == sin / cos
}

// Exact port of iosGetTanf (PREVIEW KERNEL 0x40011160)
// UPGRADED: mods -- iosGetTanf is hookable
inline float iosGetTanf(float rad) {
    AOM_MOD_HOOK(iosGetTanf, rad);
    float sc[4];                          // the binary's 16-byte stack quadword
    iosGetSinCosf(sc, rad);               // { cos, sin, 0, 0 }
    return ::vu0::ps2_div(sc[1], sc[0]);  // div.s f0,f1,f0  == sin / cos
}

// Exact port of iosPowf (RETAIL KERNEL 0x4000DD08)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4000DA60 -- the tail call to powf (0x4000DD14), not the host libm
// UPGRADED: mods -- iosPowf is hookable
inline float iosPowf(float base, float exp) {
    AOM_MOD_HOOK(iosPowf, base, exp);
    return kernel::powf(base, exp);
}

// Exact port of iosScaleColorTo255 (PREVIEW KERNEL 0x40011BE8):
// UPGRADED: mods -- iosScaleColorTo255 is hookable
inline void iosScaleColorTo255(float* out, const float* in) {
    AOM_MOD_HOOK(iosScaleColorTo255, out, in);
    constexpr float S = 255.0f / 128.0f;  // 1.9921875 (0x3FFF0000)
    out[0] = in[0] * S;
    out[1] = in[1] * S;
    out[2] = in[2] * S;
    out[3] = in[3] * S;
}

// Exact port of iosScaleColorToONE (PREVIEW KERNEL 0x40011C08):
// UPGRADED: mods -- iosScaleColorToONE is hookable
inline void iosScaleColorToONE(float* out, const float* in) {
    AOM_MOD_HOOK(iosScaleColorToONE, out, in);
    constexpr float S = 128.0f / 255.0f;  // 0.50196078 (0x3F008080)
    out[0] = in[0] * S;
    out[1] = in[1] * S;
    out[2] = in[2] * S;
    out[3] = in[3] * S;
}

}  // namespace kernel

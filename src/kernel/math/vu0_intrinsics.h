#pragma once

#include <cfloat>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <type_traits>
#include <utility>

// arm64: sse2neon maps the lane core onto NEON. It uses only bit ops, integer ops, double add/mul and conversions
// that are exact on these operands (no rcp/rsqrt/min/max), so the results stay bit-identical; test_vu0_simd checks.
#if defined(__aarch64__)
#include "sse2neon.h"
// sse2neon's own __int64 macro (int64_t, i.e. long) would clash with msvc_compat_backend.h's long long alias.
#undef __int64
#else
#include <emmintrin.h>
#endif

#include "ee_intrinsics.h"

// MSVC left the lane core below out of line in the main TU: two calls per lane op in skinning loops.
#if defined(_MSC_VER)
#define AOM_FORCEINLINE __forceinline
#else
#define AOM_FORCEINLINE inline __attribute__((always_inline))
#endif

namespace vu0 {

struct vec4f {
    float x, y, z, w;
};

struct vec4i {
    int32_t x, y, z, w;
};

// The constant register vf00 = { 0, 0, 0, 1 }
constexpr vec4f VF00 = {0.0f, 0.0f, 0.0f, 1.0f};

namespace detail_vu0 {
inline float bitsToFloat(uint32_t u) {
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}
inline uint32_t signBit(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u & 0x80000000u;
}
// Both units read an operand whose exponent is 0 (zero or denormal) as a signed zero.
inline bool isZero(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return (u & 0x7F800000u) == 0;
}
inline float signedMax(uint32_t sign) {
    return bitsToFloat(sign ? 0xFF7FFFFFu : 0x7F7FFFFFu);
}
inline uint32_t floatBits(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
// PCSX2 fpuDouble / vuDouble on an operand, and checkOverflow / checkUnderflow (COP1) or
// VU_MAC_UPDATE (VU0) on a result: exponent 0 is a signed zero, exponent 255 is +/-FLT_MAX.
AOM_FORCEINLINE float flushIn(float f) {
    if (isZero(f))
        return bitsToFloat(signBit(f));
    if (((floatBits(f) >> 23) & 0xFFu) == 0xFFu)
        return signedMax(signBit(f));
    return f;
}
// True when flushIn would change f; constant-evaluable, so ps2_div stays constexpr.
constexpr bool needsFlush(float f) {
    return !(f >= -FLT_MAX && f <= FLT_MAX) || (f != 0.0f && f > -FLT_MIN && f < FLT_MIN);
}
constexpr float flush(float f) {
    return needsFlush(f) ? flushIn(f) : f;
}
// `exact` is the exact result (a float sum or product always fits a double) or a double quotient or
// root. Round toward zero truncates the mantissa to 23 bits; outside the normal float range the
// result is a signed zero or +/-FLT_MAX.
AOM_FORCEINLINE float roundToZero(double exact) {
    const uint64_t u = __builtin_bit_cast(uint64_t, exact);
    const uint32_t exp = static_cast<uint32_t>(u >> 52) & 0x7FFu;
    if (exp - (1023u - 126u) > 253u) {
        const uint32_t sign = static_cast<uint32_t>(u >> 32) & 0x80000000u;
        return __builtin_bit_cast(float, exp < 1023u - 126u ? sign : (sign | 0x7F7FFFFFu));
    }
    return static_cast<float>(__builtin_bit_cast(double, u & ~uint64_t{0x1FFFFFFFu}));
}
}  // namespace detail_vu0

// COP1 add.s/sub.s/mul.s and the VU0 FMAC lanes share these. The adder keeps one guard bit: the
// smaller operand loses the bits shifted past it before the add (PCSX2 iFPUd.cpp FPU_ADD_SUB).
// UNRECOVERABLE for VU0: PCSX2's VU path applies only the >= 25 case (a gamefix), and the four
// hardware results it cites (VUops.cpp vuADD_TriAceHack) pass either way. Choice: the COP1 adder.
// The operand test is true only for exponent 0 or 255.
AOM_FORCEINLINE float ps2_fadd(float a, float b) {
    uint32_t ua = __builtin_bit_cast(uint32_t, a), ub = __builtin_bit_cast(uint32_t, b);
    if (((ua + 0x00800000u) & 0x7F800000u) <= 0x00800000u)
        ua = __builtin_bit_cast(uint32_t, detail_vu0::flushIn(a));
    if (((ub + 0x00800000u) & 0x7F800000u) <= 0x00800000u)
        ub = __builtin_bit_cast(uint32_t, detail_vu0::flushIn(b));
    const int32_t diff = static_cast<int32_t>((ua >> 23) & 0xFF) - static_cast<int32_t>((ub >> 23) & 0xFF);
    if (diff >= 25)
        ub &= 0x80000000u;
    else if (diff > 0)
        ub &= 0xFFFFFFFFu << (diff - 1);
    else if (diff <= -25)
        ua &= 0x80000000u;
    else if (diff < 0)
        ua &= 0xFFFFFFFFu << (-diff - 1);
    return detail_vu0::roundToZero(static_cast<double>(__builtin_bit_cast(float, ua)) +
                                   static_cast<double>(__builtin_bit_cast(float, ub)));
}
AOM_FORCEINLINE float ps2_fsub(float a, float b) {
    return ps2_fadd(a, __builtin_bit_cast(float, __builtin_bit_cast(uint32_t, b) ^ 0x80000000u));
}
// UNRECOVERABLE: the VU manual documents a 1-bit error in MUL (1*X != X for some X, e.g. 129.5)
// and PCSX2 notes COP1 MUL is sometimes 1 ulp below round-toward-zero; no source models the
// multiplier, so this is the round-toward-zero product.
AOM_FORCEINLINE float ps2_fmul(float a, float b) {
    uint32_t ua = __builtin_bit_cast(uint32_t, a), ub = __builtin_bit_cast(uint32_t, b);
    if (((ua + 0x00800000u) & 0x7F800000u) <= 0x00800000u)
        ua = __builtin_bit_cast(uint32_t, detail_vu0::flushIn(a));
    if (((ub + 0x00800000u) & 0x7F800000u) <= 0x00800000u)
        ub = __builtin_bit_cast(uint32_t, detail_vu0::flushIn(b));
    return detail_vu0::roundToZero(static_cast<double>(__builtin_bit_cast(float, ua)) *
                                   static_cast<double>(__builtin_bit_cast(float, ub)));
}

namespace detail_vu0 {
AOM_FORCEINLINE float vuAdd(float a, float b) {
    return ps2_fadd(a, b);
}
AOM_FORCEINLINE float vuSub(float a, float b) {
    return ps2_fsub(a, b);
}
AOM_FORCEINLINE float vuMul(float a, float b) {
    return ps2_fmul(a, b);
}
// MADD/MSUB round the product before the accumulate (microVU_Upper.inl mVU_FMACc/FMACd: MUL then ADD).
AOM_FORCEINLINE float vuMadd(float acc, float a, float b) {
    return ps2_fadd(acc, ps2_fmul(a, b));
}
AOM_FORCEINLINE float vuMsub(float acc, float a, float b) {
    return ps2_fsub(acc, ps2_fmul(a, b));
}

// The scalar lane core above on four SSE2 lanes, bit for bit (tests/test_vu0_simd.cpp). A scalar
// op stays scalar: lane 0 of the SSE2 form measured 0.4-0.9x of it.
AOM_FORCEINLINE __m128i flush4(__m128i u) {
    const __m128i e = _mm_and_si128(_mm_srli_epi32(u, 23), _mm_set1_epi32(0xFF));
    const __m128i max = _mm_cmpeq_epi32(e, _mm_set1_epi32(0xFF));
    const __m128i special = _mm_or_si128(_mm_cmpeq_epi32(e, _mm_setzero_si128()), max);
    return _mm_or_si128(_mm_andnot_si128(_mm_and_si128(special, _mm_set1_epi32(0x7FFFFFFF)), u),
                        _mm_and_si128(max, _mm_set1_epi32(0x7F7FFFFF)));
}
// roundToZero on four doubles; cvtpd_ps keeps the sign of an out-of-range lane.
AOM_FORCEINLINE __m128 roundToZero4(__m128d lo, __m128d hi) {
    const __m128d trunc =
        _mm_castsi128_pd(_mm_set_epi32(-1, static_cast<int>(0xE0000000u), -1, static_cast<int>(0xE0000000u)));
    const __m128 f = _mm_movelh_ps(_mm_cvtpd_ps(_mm_and_pd(lo, trunc)), _mm_cvtpd_ps(_mm_and_pd(hi, trunc)));
    const __m128i h = _mm_castps_si128(_mm_shuffle_ps(_mm_castpd_ps(lo), _mm_castpd_ps(hi), _MM_SHUFFLE(3, 1, 3, 1)));
    const __m128i e = _mm_and_si128(_mm_srli_epi32(h, 20), _mm_set1_epi32(0x7FF));
    const __m128i over = _mm_cmpgt_epi32(e, _mm_set1_epi32(1023 + 127));
    const __m128i special = _mm_or_si128(_mm_cmplt_epi32(e, _mm_set1_epi32(1023 - 126)), over);
    return _mm_castsi128_ps(
        _mm_or_si128(_mm_andnot_si128(_mm_and_si128(special, _mm_set1_epi32(0x7FFFFFFF)), _mm_castps_si128(f)),
                     _mm_and_si128(over, _mm_set1_epi32(0x7F7FFFFF))));
}
// The operand with the smaller exponent keeps one guard bit: it is cut by ~0 << (n - 1) for an exponent distance n of
// 1..24 (2^(n-1) built through the float exponent) and to its sign for n >= 25.
AOM_FORCEINLINE void align4(__m128i& ua, __m128i& ub) {
    const __m128i ex = _mm_set1_epi32(0x7F800000), zero = _mm_setzero_si128();
    const __m128i d = _mm_srai_epi32(_mm_sub_epi32(_mm_and_si128(ua, ex), _mm_and_si128(ub, ex)), 23);
    const __m128i neg = _mm_cmpgt_epi32(zero, d);
    const __m128i n = _mm_sub_epi32(_mm_xor_si128(d, neg), neg);
    const __m128i pow2 = _mm_cvttps_epi32(_mm_castsi128_ps(_mm_slli_epi32(_mm_add_epi32(n, _mm_set1_epi32(126)), 23)));
    const __m128i big = _mm_srli_epi32(_mm_cmpgt_epi32(n, _mm_set1_epi32(24)), 1);
    const __m128i keep = _mm_andnot_si128(big, _mm_sub_epi32(zero, pow2));
    ua = _mm_and_si128(ua, _mm_or_si128(keep, _mm_cmpgt_epi32(d, _mm_set1_epi32(-1))));
    ub = _mm_and_si128(ub, _mm_or_si128(keep, _mm_cmpgt_epi32(_mm_set1_epi32(1), d)));
}
// ps2_fadd, ps2_fsub and ps2_fmul on four lanes. addFlushed4: of operands flush4 leaves alone, as every result of
// these is (roundToZero4 returns no exponent 255 and no denormal).
AOM_FORCEINLINE __m128 addFlushed4(__m128 a, __m128 b) {
    __m128i ua = _mm_castps_si128(a), ub = _mm_castps_si128(b);
    align4(ua, ub);
    const __m128 fa = _mm_castsi128_ps(ua), fb = _mm_castsi128_ps(ub);
    return roundToZero4(_mm_add_pd(_mm_cvtps_pd(fa), _mm_cvtps_pd(fb)),
                        _mm_add_pd(_mm_cvtps_pd(_mm_movehl_ps(fa, fa)), _mm_cvtps_pd(_mm_movehl_ps(fb, fb))));
}
AOM_FORCEINLINE __m128 add4(__m128 a, __m128 b) {
    return addFlushed4(_mm_castsi128_ps(flush4(_mm_castps_si128(a))), _mm_castsi128_ps(flush4(_mm_castps_si128(b))));
}
AOM_FORCEINLINE __m128 sub4(__m128 a, __m128 b) {
    return add4(a, _mm_xor_ps(b, _mm_castsi128_ps(_mm_set1_epi32(static_cast<int>(0x80000000u)))));
}
AOM_FORCEINLINE __m128 mul4(__m128 a, __m128 b) {
    const __m128 fa = _mm_castsi128_ps(flush4(_mm_castps_si128(a))), fb = _mm_castsi128_ps(flush4(_mm_castps_si128(b)));
    return roundToZero4(_mm_mul_pd(_mm_cvtps_pd(fa), _mm_cvtps_pd(fb)),
                        _mm_mul_pd(_mm_cvtps_pd(_mm_movehl_ps(fa, fa)), _mm_cvtps_pd(_mm_movehl_ps(fb, fb))));
}
AOM_FORCEINLINE __m128 madd4(__m128 acc, __m128 a, __m128 b) {
    return addFlushed4(_mm_castsi128_ps(flush4(_mm_castps_si128(acc))), mul4(a, b));
}
// r0 * x + r1 * y + r2 * z + r3 * w: MULA, MADDA, MADDA, MADD.
AOM_FORCEINLINE __m128 rows4(__m128 r0, __m128 r1, __m128 r2, __m128 r3, __m128 x, __m128 y, __m128 z, __m128 w) {
    return addFlushed4(addFlushed4(addFlushed4(mul4(r0, x), mul4(r1, y)), mul4(r2, z)), mul4(r3, w));
}
#if defined(_M_X64) || defined(__x86_64__)
// rows4 for n vectors, out[i] = r0 * v[i].x + r1 * v[i].y + r2 * v[i].z + r3 * v[i].w, with the CPU itself rounding
// toward zero and flushing denormals: the same bits, as mulps / addps then give roundToZero4's result (overflow
// +-FLT_MAX, underflow +-0). Exponent 255, which they take as inf / NaN, goes through rows4. noinline, and the
// fences: no float operation may move across the mode changes.
#ifdef _MSC_VER
#pragma fenv_access(on)
#define AOM_VU0_FENCE(v) _ReadWriteBarrier()
__declspec(noinline)
#else
#define AOM_VU0_FENCE(v) __asm__ volatile("" : "+x"(v))
__attribute__((noinline))
#endif
inline void rows4n(float* out, const float* r0p, const float* r1p, const float* r2p, const float* r3p, const float* vp,
                   int n) {
    __m128 r0 = _mm_loadu_ps(r0p), r1 = _mm_loadu_ps(r1p), r2 = _mm_loadu_ps(r2p), r3 = _mm_loadu_ps(r3p);
    const __m128i ex = _mm_set1_epi32(0x7F800000);
    auto special = [&](__m128 f) { return _mm_cmpeq_epi32(_mm_and_si128(_mm_castps_si128(f), ex), ex); };
    const __m128i rowsBad =
        _mm_or_si128(_mm_or_si128(special(r0), special(r1)), _mm_or_si128(special(r2), special(r3)));
    const unsigned mode = _mm_getcsr();
    for (int i = 0; i < n; ++i, vp += 4, out += 4) {
        __m128 v = _mm_loadu_ps(vp);
        if (_mm_movemask_epi8(_mm_or_si128(rowsBad, special(v))) != 0) {
            _mm_storeu_ps(out, rows4(r0, r1, r2, r3, _mm_set1_ps(vp[0]), _mm_set1_ps(vp[1]), _mm_set1_ps(vp[2]),
                                     _mm_set1_ps(vp[3])));
            continue;
        }
        _mm_setcsr(mode | 0xE040u);  // round toward zero, flush to zero, denormals are zero
        AOM_VU0_FENCE(v);
        auto add = [](__m128 a, __m128 b) {
            __m128i ua = _mm_castps_si128(a), ub = _mm_castps_si128(b);
            align4(ua, ub);
            return _mm_add_ps(_mm_castsi128_ps(ua), _mm_castsi128_ps(ub));
        };
        __m128 acc = _mm_mul_ps(r0, _mm_shuffle_ps(v, v, _MM_SHUFFLE(0, 0, 0, 0)));
        acc = add(acc, _mm_mul_ps(r1, _mm_shuffle_ps(v, v, _MM_SHUFFLE(1, 1, 1, 1))));
        acc = add(acc, _mm_mul_ps(r2, _mm_shuffle_ps(v, v, _MM_SHUFFLE(2, 2, 2, 2))));
        acc = add(acc, _mm_mul_ps(r3, _mm_shuffle_ps(v, v, _MM_SHUFFLE(3, 3, 3, 3))));
        _mm_storeu_ps(out, acc);
        AOM_VU0_FENCE(acc);
        _mm_setcsr(mode);
    }
}
#ifdef _MSC_VER
#pragma fenv_access(off)
#endif
#undef AOM_VU0_FENCE
#elif defined(__aarch64__)
// The same with FPCR: RMode toward zero, and FZ, which flushes denormal operands and results to a zero of their sign, as
// MXCSR's two bits do. NEON intrinsics, as sse2neon's _mm_cvttps_epi32 and _mm_setcsr do more than the instruction.
// One pair of mode writes for all n vectors: an exponent 255 anywhere sends the whole call through rows4. The memory
// clobbers keep the loads of v after the first write and the stores before the second, and every float operation lies
// between the two.
__attribute__((noinline)) inline void rows4n(float* out, const float* r0p, const float* r1p, const float* r2p,
                                             const float* r3p, const float* vp, int n) {
    const float32x4_t r0 = vld1q_f32(r0p), r1 = vld1q_f32(r1p), r2 = vld1q_f32(r2p), r3 = vld1q_f32(r3p);
    const auto magnitude = [](float32x4_t f) { return vandq_u32(vreinterpretq_u32_f32(f), vdupq_n_u32(0x7FFFFFFFu)); };
    uint32x4_t top = vmaxq_u32(vmaxq_u32(magnitude(r0), magnitude(r1)), vmaxq_u32(magnitude(r2), magnitude(r3)));
    for (int i = 0; i < n; ++i)
        top = vmaxq_u32(top, magnitude(vld1q_f32(vp + 4 * i)));
    if (__builtin_expect(vmaxvq_u32(top) >= 0x7F800000u, 0)) {
        for (int i = 0; i < n; ++i, vp += 4, out += 4)
            _mm_storeu_ps(out, rows4(vreinterpretq_m128_f32(r0), vreinterpretq_m128_f32(r1), vreinterpretq_m128_f32(r2),
                                     vreinterpretq_m128_f32(r3), _mm_set1_ps(vp[0]), _mm_set1_ps(vp[1]),
                                     _mm_set1_ps(vp[2]), _mm_set1_ps(vp[3])));
        return;
    }
    // align4, then the add.
    const auto add = [](float32x4_t a, float32x4_t b) {
        const uint32x4_t ua = vreinterpretq_u32_f32(a), ub = vreinterpretq_u32_f32(b), ex = vdupq_n_u32(0x7F800000u);
        const uint32x4_t ea = vandq_u32(ua, ex), eb = vandq_u32(ub, ex);
        const int32x4_t d = vreinterpretq_s32_u32(vshrq_n_u32(vabdq_u32(ea, eb), 23));
        const uint32x4_t near = vshlq_u32(vdupq_n_u32(~0u), vsubq_s32(d, vdupq_n_s32(1)));
        const uint32x4_t keep = vbslq_u32(vcgtq_s32(d, vdupq_n_s32(24)), vdupq_n_u32(0x80000000u), near);
        return vaddq_f32(vreinterpretq_f32_u32(vandq_u32(ua, vorrq_u32(keep, vcgeq_u32(ea, eb)))),
                         vreinterpretq_f32_u32(vandq_u32(ub, vorrq_u32(keep, vcgeq_u32(eb, ea)))));
    };
    uint64_t mode;
    __asm__ volatile("mrs %0, fpcr" : "=r"(mode));
    __asm__ volatile("msr fpcr, %0" : : "r"(mode | 0x01C00000u) : "memory");
    for (int i = 0; i < n; ++i) {
        const float32x4_t v = vld1q_f32(vp + 4 * i);
        float32x4_t acc = vmulq_laneq_f32(r0, v, 0);
        acc = add(acc, vmulq_laneq_f32(r1, v, 1));
        acc = add(acc, vmulq_laneq_f32(r2, v, 2));
        acc = add(acc, vmulq_laneq_f32(r3, v, 3));
        vst1q_f32(out + 4 * i, acc);
    }
    __asm__ volatile("msr fpcr, %0" : : "r"(mode) : "memory");
}
#else
inline void rows4n(float* out, const float* r0p, const float* r1p, const float* r2p, const float* r3p, const float* vp,
                   int n) {
    const __m128 r0 = _mm_loadu_ps(r0p), r1 = _mm_loadu_ps(r1p), r2 = _mm_loadu_ps(r2p), r3 = _mm_loadu_ps(r3p);
    for (int i = 0; i < n; ++i, vp += 4, out += 4)
        _mm_storeu_ps(
            out, rows4(r0, r1, r2, r3, _mm_set1_ps(vp[0]), _mm_set1_ps(vp[1]), _mm_set1_ps(vp[2]), _mm_set1_ps(vp[3])));
}
#endif
AOM_FORCEINLINE __m128 msub4(__m128 acc, __m128 a, __m128 b) {
    return sub4(acc, mul4(a, b));
}
AOM_FORCEINLINE __m128 m128(const vec4f& v) {
    return _mm_loadu_ps(&v.x);
}
AOM_FORCEINLINE vec4f vec(__m128 m) {
    vec4f v;
    _mm_storeu_ps(&v.x, m);
    return v;
}
AOM_FORCEINLINE __m128 bc(float f) {
    return _mm_set1_ps(f);
}
AOM_FORCEINLINE __m128 xyzMask() {
    return _mm_castsi128_ps(_mm_set_epi32(0, -1, -1, -1));
}
// x, y, z from r; w from src.
AOM_FORCEINLINE __m128 keepW(__m128 r, __m128 src) {
    return _mm_or_ps(_mm_and_ps(xyzMask(), r), _mm_andnot_ps(xyzMask(), src));
}
AOM_FORCEINLINE __m128 zeroW(__m128 r) {
    return _mm_and_ps(xyzMask(), r);
}
AOM_FORCEINLINE __m128 setW(__m128 r, float w) {
    return _mm_shuffle_ps(r, _mm_shuffle_ps(r, _mm_set_ss(w), _MM_SHUFFLE(0, 0, 2, 2)), _MM_SHUFFLE(2, 0, 1, 0));
}
AOM_FORCEINLINE __m128 yzx(__m128 v) {
    return _mm_shuffle_ps(v, v, _MM_SHUFFLE(3, 0, 2, 1));
}
AOM_FORCEINLINE __m128 zxy(__m128 v) {
    return _mm_shuffle_ps(v, v, _MM_SHUFFLE(3, 1, 0, 2));
}
// x, y, z of the cross product; w is a.w*b.w - a.w*b.w.
AOM_FORCEINLINE __m128 cross4(__m128 a, __m128 b) {
    return sub4(mul4(yzx(a), zxy(b)), mul4(zxy(a), yzx(b)));
}
}  // namespace detail_vu0

// ==========================================
// Load / Store (lqc2 / sqc2)
// ==========================================

inline vec4f load(const void* addr) {
    vec4f v;
    std::memcpy(&v, addr, 16);
    return v;
}

inline void store(void* addr, vec4f v) {
    std::memcpy(addr, &v, 16);
}

inline vec4i load_i(const void* addr) {
    vec4i v;
    std::memcpy(&v, addr, 16);
    return v;
}

inline void store_i(void* addr, vec4i v) {
    std::memcpy(addr, &v, 16);
}

namespace detail_vu0 {
inline ee::Reg128 toGpr(vec4i v) {
    ee::Reg128 r;
    std::memcpy(r.ub, &v, 16);
    return r;
}
inline vec4i fromGpr(const ee::Reg128& r) {
    vec4i v;
    std::memcpy(&v, r.ub, 16);
    return v;
}
}  // namespace detail_vu0

// ==========================================
// Basic Arithmetic (component-wise)
// ==========================================

// vadd vfd, vfs, vft — component-wise add
inline vec4f vadd(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::add4(detail_vu0::m128(a), detail_vu0::m128(b)));
}

// vsub vfd, vfs, vft — component-wise subtract
inline vec4f vsub(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::sub4(detail_vu0::m128(a), detail_vu0::m128(b)));
}

// vmul vfd, vfs, vft — component-wise multiply
inline vec4f vmul(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::m128(b)));
}

inline vec4f vadd_xyz(vec4f a, vec4f b) {
    return detail_vu0::vec(
        detail_vu0::keepW(detail_vu0::add4(detail_vu0::m128(a), detail_vu0::m128(b)), detail_vu0::m128(a)));
}
inline vec4f vmulbc_xyz_x(vec4f a, vec4f b) {
    return detail_vu0::vec(
        detail_vu0::keepW(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.x)), detail_vu0::m128(a)));
}
inline vec4f vmulbc_xyz_y(vec4f a, vec4f b) {
    return detail_vu0::vec(
        detail_vu0::keepW(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.y)), detail_vu0::m128(a)));
}
inline vec4f vmulbc_xyz_z(vec4f a, vec4f b) {
    return detail_vu0::vec(
        detail_vu0::keepW(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.z)), detail_vu0::m128(a)));
}
inline vec4f vmulbc_xyz_w(vec4f a, vec4f b) {
    return detail_vu0::vec(
        detail_vu0::keepW(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.w)), detail_vu0::m128(a)));
}

inline vec4f vaddbc_xyz_w(vec4f a, vec4f b) {
    return detail_vu0::vec(
        detail_vu0::keepW(detail_vu0::add4(detail_vu0::m128(a), detail_vu0::bc(b.w)), detail_vu0::m128(a)));
}
inline vec4f vmaddbc_xyz_w(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::keepW(
        detail_vu0::madd4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::bc(b.w)), detail_vu0::m128(acc)));
}
inline vec4f vmsubbc_xyz_w(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::keepW(
        detail_vu0::msub4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::bc(b.w)), detail_vu0::m128(acc)));
}
inline vec4f vmadd_xyz(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::keepW(
        detail_vu0::madd4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::m128(b)), detail_vu0::m128(acc)));
}

// vaddbc.x vfd, vfs, vft — add vft.x to all components of vfs
inline vec4f vaddbc_x(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::add4(detail_vu0::m128(a), detail_vu0::bc(b.x)));
}
inline vec4f vaddbc_y(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::add4(detail_vu0::m128(a), detail_vu0::bc(b.y)));
}
inline vec4f vaddbc_z(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::add4(detail_vu0::m128(a), detail_vu0::bc(b.z)));
}
inline vec4f vaddbc_w(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::add4(detail_vu0::m128(a), detail_vu0::bc(b.w)));
}

inline vec4f vsubbc_x(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::sub4(detail_vu0::m128(a), detail_vu0::bc(b.x)));
}
inline vec4f vsubbc_y(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::sub4(detail_vu0::m128(a), detail_vu0::bc(b.y)));
}
inline vec4f vsubbc_z(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::sub4(detail_vu0::m128(a), detail_vu0::bc(b.z)));
}
inline vec4f vsubbc_w(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::sub4(detail_vu0::m128(a), detail_vu0::bc(b.w)));
}

inline vec4f vmulbc_x(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.x)));
}
inline vec4f vmulbc_y(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.y)));
}
inline vec4f vmulbc_z(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.z)));
}
inline vec4f vmulbc_w(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.w)));
}

inline vec4f vmaxbc_x(vec4f a, vec4f b) {
    float t = b.x;
    return {(a.x > t ? a.x : t), (a.y > t ? a.y : t), (a.z > t ? a.z : t), (a.w > t ? a.w : t)};
}
inline vec4f vmaxbc_y(vec4f a, vec4f b) {
    float t = b.y;
    return {(a.x > t ? a.x : t), (a.y > t ? a.y : t), (a.z > t ? a.z : t), (a.w > t ? a.w : t)};
}
inline vec4f vmaxbc_z(vec4f a, vec4f b) {
    float t = b.z;
    return {(a.x > t ? a.x : t), (a.y > t ? a.y : t), (a.z > t ? a.z : t), (a.w > t ? a.w : t)};
}
inline vec4f vmaxbc_w(vec4f a, vec4f b) {
    float t = b.w;
    return {(a.x > t ? a.x : t), (a.y > t ? a.y : t), (a.z > t ? a.z : t), (a.w > t ? a.w : t)};
}

inline vec4f vminibc_x(vec4f a, vec4f b) {
    float t = b.x;
    return {(a.x < t ? a.x : t), (a.y < t ? a.y : t), (a.z < t ? a.z : t), (a.w < t ? a.w : t)};
}
inline vec4f vminibc_y(vec4f a, vec4f b) {
    float t = b.y;
    return {(a.x < t ? a.x : t), (a.y < t ? a.y : t), (a.z < t ? a.z : t), (a.w < t ? a.w : t)};
}
inline vec4f vminibc_z(vec4f a, vec4f b) {
    float t = b.z;
    return {(a.x < t ? a.x : t), (a.y < t ? a.y : t), (a.z < t ? a.z : t), (a.w < t ? a.w : t)};
}
inline vec4f vminibc_w(vec4f a, vec4f b) {
    float t = b.w;
    return {(a.x < t ? a.x : t), (a.y < t ? a.y : t), (a.z < t ? a.z : t), (a.w < t ? a.w : t)};
}

// vmax vfd, vfs, vft — component-wise max
inline vec4f vmax(vec4f a, vec4f b) {
    return {(a.x > b.x ? a.x : b.x), (a.y > b.y ? a.y : b.y), (a.z > b.z ? a.z : b.z), (a.w > b.w ? a.w : b.w)};
}

// vmini vfd, vfs, vft — component-wise min
inline vec4f vmini(vec4f a, vec4f b) {
    return {(a.x < b.x ? a.x : b.x), (a.y < b.y ? a.y : b.y), (a.z < b.z ? a.z : b.z), (a.w < b.w ? a.w : b.w)};
}

// vabs vfd, vfs — component-wise absolute value
inline vec4f vabs(vec4f a) {
    return {(a.x < 0 ? -a.x : a.x), (a.y < 0 ? -a.y : a.y), (a.z < 0 ? -a.z : a.z), (a.w < 0 ? -a.w : a.w)};
}

// vmulabc.x ACC, vfs, vft — ACC = vfs * vft.x (broadcast)
inline vec4f vmulabc_x(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.x)));
}
inline vec4f vmulabc_y(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.y)));
}
inline vec4f vmulabc_z(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.z)));
}
inline vec4f vmulabc_w(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(b.w)));
}

// vmaddbc.x vfd, vfs, vft — fd = ACC + fs * ft.x
inline vec4f vmaddbc_x(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::madd4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::bc(b.x)));
}
inline vec4f vmaddbc_y(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::madd4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::bc(b.y)));
}
inline vec4f vmaddbc_z(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::madd4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::bc(b.z)));
}
inline vec4f vmaddbc_w(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::madd4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::bc(b.w)));
}

// vmadd vfd, vfs, vft — fd = ACC + fs * ft (component-wise)
inline vec4f vmadd(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::madd4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::m128(b)));
}

// vmaddabc.x ACC, vfs, vft — ACC += fs * ft.x (accumulate variant)
inline vec4f vmaddabc_x(vec4f acc, vec4f a, vec4f b) {
    return vmaddbc_x(acc, a, b);
}
inline vec4f vmaddabc_y(vec4f acc, vec4f a, vec4f b) {
    return vmaddbc_y(acc, a, b);
}
inline vec4f vmaddabc_z(vec4f acc, vec4f a, vec4f b) {
    return vmaddbc_z(acc, a, b);
}
inline vec4f vmaddabc_w(vec4f acc, vec4f a, vec4f b) {
    return vmaddbc_w(acc, a, b);
}

inline vec4f vaddabc_x(vec4f a, vec4f b) {
    return vaddbc_x(a, b);
}

// vmsub: fd = ACC - fs * ft
inline vec4f vmsub(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::msub4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::m128(b)));
}
inline vec4f vmsubbc_x(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::msub4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::bc(b.x)));
}
inline vec4f vmsubbc_y(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::msub4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::bc(b.y)));
}
inline vec4f vmsubbc_z(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::msub4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::bc(b.z)));
}
inline vec4f vmsubbc_w(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::msub4(detail_vu0::m128(acc), detail_vu0::m128(a), detail_vu0::bc(b.w)));
}

// vopmula: ACC.x = fs.y*ft.z, ACC.y = fs.z*ft.x, ACC.z = fs.x*ft.y
inline vec4f vopmula(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::zeroW(
        detail_vu0::mul4(detail_vu0::yzx(detail_vu0::m128(a)), detail_vu0::zxy(detail_vu0::m128(b)))));
}

// vopmsub: fd.x = ACC.x - fs.y*ft.z, etc (full cross product when combined with vopmula)
inline vec4f vopmsub(vec4f acc, vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::zeroW(detail_vu0::msub4(
        detail_vu0::m128(acc), detail_vu0::yzx(detail_vu0::m128(a)), detail_vu0::zxy(detail_vu0::m128(b)))));
}

// ==========================================
// Misc operations
// ==========================================

// vmr32: rotate components right by 1 (x=y, y=z, z=w, w=x)
inline vec4f vmr32(vec4f a) {
    return {a.y, a.z, a.w, a.x};
}

// vmove: copy register
inline vec4f vmove(vec4f a) {
    return a;
}

// vmove with field masks (partial component copy — dest is modified in-place conceptually)
// In actual VU0 assembly, vmove.y vfd,vfs updates only vfd.y = vfs.y, leaving vfd.{x,z,w} unchanged.
// For C++ simulation we return a new vector with the specified component(s) from src, others from dest.
inline vec4f vmove_x(vec4f dest, vec4f src) {
    return {src.x, dest.y, dest.z, dest.w};
}
inline vec4f vmove_y(vec4f dest, vec4f src) {
    return {dest.x, src.y, dest.z, dest.w};
}
inline vec4f vmove_z(vec4f dest, vec4f src) {
    return {dest.x, dest.y, src.z, dest.w};
}
inline vec4f vmove_w(vec4f dest, vec4f src) {
    return {dest.x, dest.y, dest.z, src.w};
}
inline vec4f vmove_yz(vec4f dest, vec4f src) {
    return {dest.x, src.y, src.z, dest.w};
}
inline vec4f vmove_xyz(vec4f dest, vec4f src) {
    return {src.x, src.y, src.z, dest.w};
}

// The MMI word ops on a vec4i view of the GPR; the instruction is defined once, in ee_intrinsics.h.
inline vec4i pextlw(vec4i s, vec4i t) {
    return detail_vu0::fromGpr(ee::pextlw(detail_vu0::toGpr(s), detail_vu0::toGpr(t)));
}
inline vec4i pextuw(vec4i s, vec4i t) {
    return detail_vu0::fromGpr(ee::pextuw(detail_vu0::toGpr(s), detail_vu0::toGpr(t)));
}
inline vec4i pcpyld(vec4i s, vec4i t) {
    return detail_vu0::fromGpr(ee::pcpyld(detail_vu0::toGpr(s), detail_vu0::toGpr(t)));
}
inline vec4i pcpyud(vec4i s, vec4i t) {
    return detail_vu0::fromGpr(ee::pcpyud(detail_vu0::toGpr(s), detail_vu0::toGpr(t)));
}

// ==========================================
// Q register operations (DIV/SQRT/RSQRT)
// ==========================================

// UNRECOVERABLE: PCSX2 (iFPUd.cpp header) measures PS2 DIV/SQRT/RSQRT landing between the
// round-toward-zero and round-away results; no source says which. Choice: round toward zero, the
// mode PCSX2 runs VU0 with (Pcsx2Config.cpp DEFAULT_VU_FP_CONTROL_REGISTER). A double quotient or
// root of floats rounds to the same float as the exact value.
inline float vsqrt(float ft) {
    return detail_vu0::roundToZero(std::sqrt(static_cast<double>(std::fabs(detail_vu0::flushIn(ft)))));
}

// vrsqrt: Q = fs / sqrt(|ft|).  Faithful _vuRSQRT zero-denominator clamp.
inline float vrsqrt(float fs, float ft) {
    fs = detail_vu0::flush(fs);
    ft = detail_vu0::flush(ft);
    if (detail_vu0::isZero(ft)) {
        const uint32_t sign = detail_vu0::signBit(fs) ^ detail_vu0::signBit(ft);
        if (!detail_vu0::isZero(fs))
            return detail_vu0::signedMax(sign);                            // ±FLT_MAX
        return detail_vu0::bitsToFloat(sign ? 0x80000000u : 0x00000000u);  // ±0.0
    }
    const float root = detail_vu0::roundToZero(std::sqrt(static_cast<double>(std::fabs(ft))));
    return detail_vu0::roundToZero(static_cast<double>(fs) / static_cast<double>(root));
}

// vdiv: Q = fs / ft.  Faithful _vuDIV zero-denominator clamp (±FLT_MAX, sign = sign(fs)^sign(ft)).
inline float vdiv(float fs, float ft) {
    fs = detail_vu0::flush(fs);
    ft = detail_vu0::flush(ft);
    if (detail_vu0::isZero(ft))
        return detail_vu0::signedMax(detail_vu0::signBit(fs) ^ detail_vu0::signBit(ft));  // ±FLT_MAX
    return detail_vu0::roundToZero(static_cast<double>(fs) / static_cast<double>(ft));
}

#if defined(AOM_PS2_DIV_AUDIT)
#define AOM_PS2_NONFLOAT_DIV [[deprecated("ps2_div_nonfloat")]]
#define AOM_PS2_NONFLOAT_SQRT [[deprecated("ps2_sqrt_nonfloat")]]
#else
#define AOM_PS2_NONFLOAT_DIV
#define AOM_PS2_NONFLOAT_SQRT
#endif
namespace detail_vu0 {
template <class A, class B> using quotient_t = decltype(std::declval<A>() / std::declval<B>());
template <class A, class B> constexpr bool is_float_div = std::is_same_v<quotient_t<A, B>, float>;
}
// div.s: a zero-exponent divisor gives ±FLT_MAX, sign = sign(fs)^sign(ft), 0/0 included.
template <class A, class B, std::enable_if_t<detail_vu0::is_float_div<A, B>, int> = 0>
constexpr float ps2_div(A a, B b) {
    const float fs = detail_vu0::flush(static_cast<float>(a));
    const float ft = detail_vu0::flush(static_cast<float>(b));
    if (-FLT_MIN < ft && ft < FLT_MIN)
        return detail_vu0::signedMax(detail_vu0::signBit(fs) ^ detail_vu0::signBit(ft));
    return detail_vu0::flush(fs / ft);
}
template <class A, class B, std::enable_if_t<!detail_vu0::is_float_div<A, B>, int> = 0>
AOM_PS2_NONFLOAT_DIV constexpr detail_vu0::quotient_t<A, B> ps2_div(A a, B b) {
    return a / b;
}
// sqrt.s: sqrt(|ft|); a zero-exponent operand gives a signed zero.
inline float ps2_sqrtf(float ft) {
    if (detail_vu0::isZero(ft))
        return detail_vu0::bitsToFloat(detail_vu0::signBit(ft));
    return std::sqrt(std::fabs(detail_vu0::flush(ft)));
}
template <class T, std::enable_if_t<std::is_same_v<T, float>, int> = 0> inline float ps2_sqrt(T ft) {
    return ps2_sqrtf(ft);
}
template <class T, std::enable_if_t<!std::is_same_v<T, float>, int> = 0>
AOM_PS2_NONFLOAT_SQRT inline auto ps2_sqrt(T x) -> decltype(std::sqrt(x)) {
    return std::sqrt(x);
}
// rsqrt.s: fs / sqrt(|ft|); a zero-exponent ft gives ±FLT_MAX with the sign of ft alone
// (PCSX2 RSQRT_S), unlike VU0 RSQRT's sign(fs)^sign(ft).
inline float ps2_rsqrt(float fs, float ft) {
    if (detail_vu0::isZero(ft))
        return detail_vu0::signedMax(detail_vu0::signBit(ft));
    return detail_vu0::flush(detail_vu0::flush(fs) / std::sqrt(std::fabs(detail_vu0::flush(ft))));
}

// cvt.w.s (PCSX2 FPU.cpp CVT_W): an exponent of 158 or more (|f| >= 2^31, inf/NaN patterns
// included) saturates by sign to 0x7FFFFFFF / 0x80000000; x64 cvttss2si gives 0x80000000 for both.
inline int32_t ps2_cvt_w_s(float f) {
    const uint32_t u = detail_vu0::floatBits(f);
    if ((u & 0x7F800000u) <= 0x4E800000u)
        return static_cast<int32_t>(f);
    return (u & 0x80000000u) ? INT32_MIN : INT32_MAX;
}

// vmulq: multiply all components by Q register value
inline vec4f vmulq(vec4f a, float q) {
    return detail_vu0::vec(detail_vu0::mul4(detail_vu0::m128(a), detail_vu0::bc(q)));
}

inline uint32_t vu0_R_register = 0x3f800000u;

inline float vrnext() {
    uint32_t x = (vu0_R_register >> 4) & 1u;
    uint32_t y = (vu0_R_register >> 22) & 1u;
    vu0_R_register <<= 1;
    vu0_R_register ^= x ^ y;
    vu0_R_register = (vu0_R_register & 0x007fffffu) | 0x3f800000u;
    float f;
    std::memcpy(&f, &vu0_R_register, 4);
    return f;
}

// vrinit R,vfs[fsf] — seed R from a float's mantissa (exponent forced to 0x3f8).
inline void vrinit(float s) {
    uint32_t bits;
    std::memcpy(&bits, &s, 4);
    vu0_R_register = 0x3f800000u | (bits & 0x007fffffu);
}

// vrxor R,vfs[fsf] — XOR R's mantissa with a float's mantissa (exponent stays 0x3f8).
inline void vrxor(float s) {
    uint32_t bits;
    std::memcpy(&bits, &s, 4);
    vu0_R_register = 0x3f800000u | ((vu0_R_register ^ bits) & 0x007fffffu);
}

// vrget R,vfd — read R (as float, in [1,2)) without advancing.
inline float vrget() {
    float f;
    std::memcpy(&f, &vu0_R_register, 4);
    return f;
}

// ==========================================
// Transfer between EE GPR and VU registers
// ==========================================

// qmfc2: move VU float register to EE GPR (extract scalar — usually .x)
inline float qmfc2_x(vec4f v) {
    return v.x;
}
inline float qmfc2_y(vec4f v) {
    return v.y;
}
inline float qmfc2_z(vec4f v) {
    return v.z;
}
inline float qmfc2_w(vec4f v) {
    return v.w;
}

// qmtc2: move EE GPR scalar into VU register (broadcast to .x, rest zeroed)
inline vec4f qmtc2(float s) {
    return {s, s, s, s};
}

// ==========================================
// Common VU0 instruction sequences (from PCSX2 VUops.cpp)
// ==========================================

// dot3: a.x*b.x + a.y*b.y + a.z*b.z
inline float dot3(vec4f a, vec4f b) {
    return detail_vu0::vuMadd(detail_vu0::vuMadd(detail_vu0::vuMul(a.x, b.x), a.y, b.y), a.z, b.z);
}

// dot4: a.x*b.x + a.y*b.y + a.z*b.z + a.w*b.w
inline float dot4(vec4f a, vec4f b) {
    return detail_vu0::vuMadd(detail_vu0::vuMadd(detail_vu0::vuMadd(detail_vu0::vuMul(a.x, b.x), a.y, b.y), a.z, b.z),
                              a.w, b.w);
}

// cross3: standard cross product
inline vec4f cross3(vec4f a, vec4f b) {
    return detail_vu0::vec(detail_vu0::zeroW(detail_vu0::cross4(detail_vu0::m128(a), detail_vu0::m128(b))));
}

// normalize3: vmul.xyz + the vmulabc.w dot, vrsqrt Q,vf0w,vf7w, vmulq.xyz (w kept). No zero guard:
// a zero-exponent sum gives Q = FLT_MAX, as on the VU.
inline vec4f normalize3(vec4f v) {
    return vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v))));
}

// length3: ||v.xyz||
inline float length3(vec4f v) {
    return vsqrt(detail_vu0::vuMadd(detail_vu0::vuMadd(detail_vu0::vuMul(v.x, v.x), v.y, v.y), v.z, v.z));
}

// lerp: a*(1-t) + b*t
inline vec4f lerp(vec4f a, vec4f b, float t) {
    using namespace detail_vu0;
    const float mt = vuSub(1.0f, t);
    return vec(madd4(mul4(m128(a), bc(mt)), m128(b), bc(t)));
}

// mat4_mul_vec4: multiply 4x4 matrix (4 row vectors) by vec4
// This is the common VU0 pattern: vmulabc.x + vmaddabc.y + vmaddabc.z + vmaddbc.w
inline vec4f mat4_mul_vec4(vec4f row0, vec4f row1, vec4f row2, vec4f row3, vec4f v) {
    vec4f out;
    detail_vu0::rows4n(&out.x, &row0.x, &row1.x, &row2.x, &row3.x, &v.x, 1);
    return out;
}

// quat_rotate: rotate vector by quaternion (Hamilton product)
// This is the vopmula/vopmsub + vmulbc + vadd pattern
inline vec4f quat_rotate(vec4f q, vec4f v) {
    using namespace detail_vu0;
    const __m128 vq = m128(q), vv = m128(v);
    const __m128 t = zeroW(mul4(cross4(vq, vv), bc(2.0f)));
    return vec(keepW(add4(madd4(vv, bc(q.w), t), cross4(vq, t)), vv));
}

// quat_mul: quaternion multiplication (Hamilton product)
// VU0 pattern: vmul.xyz + vaddbc chain (dot), vmulbc.w twice, vopmula+vopmsub (cross), vadd combine
inline vec4f quat_mul(vec4f a, vec4f b) {
    using namespace detail_vu0;
    const float dot_xyz = vuMadd(vuMadd(vuMul(a.x, b.x), a.y, b.y), a.z, b.z);
    const __m128 va = m128(a), vb = m128(b);
    const __m128 xyz = add4(madd4(mul4(bc(a.w), vb), bc(b.w), va), cross4(va, vb));
    return vec(setW(xyz, vuSub(vuMul(a.w, b.w), dot_xyz)));
}

// The inlined quaternion-to-rotation-matrix sequence: vaddbc.xyz.w vf12,vf0,vf0; vmr32.w vf14..16,vf0;
// vopmula/vmadd/vmaddbc/vmsubbc; vopmula+vmadd (vf17); vsub.xyz vf14; vmove.yz/.y/.z. r0..r2 = vf14..16.
inline void quat_matrix_rows(vec4f q, vec4f& r0, vec4f& r1, vec4f& r2) {
    const vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};
    vec4f acc = vopmula(q, vf12);
    const vec4f vf11 = vmove_xyz(q, vmadd(acc, VF00, VF00));
    const vec4f vf10 = vmadd(acc, vf11, vf12);
    const vec4f vf13 = vmul(vf11, vf10);
    acc = vopmula(vf11, vf10);
    vec4f vf15 = vmaddbc_xyz_w(acc, vf10, vf11);
    vec4f vf16 = vmsubbc_xyz_w(acc, vf10, vf11);
    acc = vopmula(vf13, vf12);
    vec4f vf17 = vmadd(acc, vf13, vf12);
    acc = vopmula(vf15, vf12);
    vf15 = vmove_xyz(vf15, vmadd(acc, VF00, VF00));
    vec4f vf14 = vmove_xyz(vec4f{0.0f, 0.0f, 0.0f, 0.0f}, vsub(vf12, vf17));
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);
    r0 = vf14;
    r1 = vf15;
    r2 = vf16;
}

inline void quat_rows(vec4f q, vec4f& r0, vec4f& r1, vec4f& r2) {
    quat_matrix_rows(q, r0, r1, r2);
}

// quat_rows followed by the row multiply vmulabc.x / vmaddabc.y / vmaddabc.z / vmaddbc.w vf10,vf0,v:
// v times the rows, i.e. the inverse of quat_rotate.
inline vec4f quat_matrix_mul(vec4f q, vec4f v) {
    vec4f r0, r1, r2;
    quat_rows(q, r0, r1, r2);
    vec4f acc = vmulabc_x(r0, v);
    acc = vmaddabc_y(acc, r1, v);
    acc = vmaddabc_z(acc, r2, v);
    const vec4f out = vmaddbc_w(acc, VF00, v);
    return {out.x, out.y, out.z, v.w};
}

// The inlined quaternion Z-axis sequence: vmul vf5=q*q; vmr32 x2 with vmul; vsubbc.z.x/.z.y;
// vaddbc.y.w; vsubbc.x.y; vsub.w; vadd.w (2); vmulbc.xyz.w; vaddbc.z.w.
inline vec4f quat_axis_z(vec4f q) {
    const vec4f vf5a = vmul(q, q);
    vec4f vf6 = vmr32(q);
    const vec4f vf7 = vmul(vf6, q);
    vf6 = vmr32(vf6);
    const vec4f vf8 = vmul(vf6, q);
    vf6.z = vsubbc_x(VF00, vf5a).z;
    vf6.z = vsubbc_y(vf6, vf5a).z;
    vf6.y = vaddbc_w(vf7, vf7).y;
    vf6.x = vsubbc_y(vf8, vf8).x;
    vf6.w = vsub(VF00, VF00).w;
    const vec4f vf5 = vmove_w(vf5a, vadd(VF00, VF00));
    vf6 = vmulbc_xyz_w(vf6, vf5);
    vf6.z = vaddbc_w(vf6, VF00).z;
    return vf6;
}

// The inlined quaternion Y-axis sequence: vmul vf5=q*q; vmr32 with vmul; vaddbc.z.y; vsubbc.z.w;
// vsubbc.y.x/.y.z; vaddbc.x.z; vsub.w; vadd.w; vmulbc.xyz.w; vaddbc.y.w.
inline vec4f quat_axis_y(vec4f q) {
    const vec4f vf5a = vmul(q, q);
    vec4f vf6 = vmr32(q);
    const vec4f vf7 = vmul(vf6, q);
    vf6.z = vaddbc_y(VF00, vf7).z;
    vf6.z = vsubbc_w(vf6, vf7).z;
    vf6.y = vsubbc_x(VF00, vf5a).y;
    vf6.y = vsubbc_z(vf6, vf5a).y;
    vf6.x = vaddbc_z(vf7, vf7).x;
    vf6.w = vsub(VF00, VF00).w;
    const vec4f vf5 = vmove_w(vf5a, vadd(VF00, VF00));
    vf6 = vmulbc_xyz_w(vf6, vf5);
    vf6.y = vaddbc_w(vf6, VF00).y;
    return vf6;
}

// The clipping flag register (cfc2 vc18): each vclipw shifts the previous three judgements up
// by 6 and puts its own in bits 0-5; 24 bits are kept.
inline uint32_t vu0_CF_register = 0;

// vclipw judgement bits: outside +w / -w on x, y, z.
inline constexpr uint32_t CLIP_POS_X = 0x01;
inline constexpr uint32_t CLIP_NEG_X = 0x02;
inline constexpr uint32_t CLIP_POS_Y = 0x04;
inline constexpr uint32_t CLIP_NEG_Y = 0x08;
inline constexpr uint32_t CLIP_POS_Z = 0x10;
inline constexpr uint32_t CLIP_NEG_Z = 0x20;
inline constexpr int CLIP_HISTORY_SHIFT = 6;
inline constexpr uint32_t CLIP_REGISTER_MASK = 0xFFFFFF;

inline uint32_t vclipw(vec4f v) {
    uint32_t flags = 0;
    float absw = fabsf(v.w);
    if (v.x > absw)
        flags |= CLIP_POS_X;
    if (v.x < -absw)
        flags |= CLIP_NEG_X;
    if (v.y > absw)
        flags |= CLIP_POS_Y;
    if (v.y < -absw)
        flags |= CLIP_NEG_Y;
    if (v.z > absw)
        flags |= CLIP_POS_Z;
    if (v.z < -absw)
        flags |= CLIP_NEG_Z;
    vu0_CF_register = ((vu0_CF_register << CLIP_HISTORY_SHIFT) | flags) & CLIP_REGISTER_MASK;
    return flags;
}

// ==========================================
// Matrix load helper (host VU0 intrinsic, not a PS2 function)
// ==========================================

inline void load_matrix4x4(vec4f* out, const void* addr) {
    const uint8_t* ptr = reinterpret_cast<const uint8_t*>(addr);
    out[0] = load(ptr + 0);
    out[1] = load(ptr + 16);
    out[2] = load(ptr + 32);
    out[3] = load(ptr + 48);
}

// vftoi0: float to int (scale factor 1.0)
// Used for direct float-to-int conversion without fixed-point scaling
inline vec4i vftoi0(vec4f v) {
    return {ps2_cvt_w_s(v.x), ps2_cvt_w_s(v.y), ps2_cvt_w_s(v.z), ps2_cvt_w_s(v.w)};
}

// vftoi4: float to int (scale factor 16.0)
// Converts float to 4-bit fixed-point integer (multiply by 16 then truncate)
inline vec4i vftoi4(vec4f v) {
    return {ps2_cvt_w_s(v.x * 16.0f), ps2_cvt_w_s(v.y * 16.0f), ps2_cvt_w_s(v.z * 16.0f), ps2_cvt_w_s(v.w * 16.0f)};
}

// vftoi12: float to int (scale factor 4096.0)
// Converts float to 12-bit fixed-point integer (multiply by 4096 then truncate)
inline vec4i vftoi12(vec4f v) {
    return {ps2_cvt_w_s(v.x * 4096.0f), ps2_cvt_w_s(v.y * 4096.0f), ps2_cvt_w_s(v.z * 4096.0f),
            ps2_cvt_w_s(v.w * 4096.0f)};
}

// vftoi15: float to int (scale factor 32768.0)
// Converts float to 15-bit fixed-point integer (multiply by 32768 then truncate)
inline vec4i vftoi15(vec4f v) {
    return {ps2_cvt_w_s(v.x * 32768.0f), ps2_cvt_w_s(v.y * 32768.0f), ps2_cvt_w_s(v.z * 32768.0f),
            ps2_cvt_w_s(v.w * 32768.0f)};
}

// ==========================================
// Integer-to-float conversion (vitof)
// ==========================================

// vitof0: int to float (scale factor 1.0)
// Direct integer-to-float conversion without fixed-point scaling
// An int above 2^24 in magnitude rounds toward zero, as the FMAC lanes do; the 2^-N scale is exact.
inline vec4f vitof0(vec4i v) {
    return {detail_vu0::roundToZero(v.x), detail_vu0::roundToZero(v.y), detail_vu0::roundToZero(v.z),
            detail_vu0::roundToZero(v.w)};
}

// vitof4: int to float (scale factor 1/16)
inline vec4f vitof4(vec4i v) {
    return {detail_vu0::roundToZero(v.x) * (1.0f / 16.0f), detail_vu0::roundToZero(v.y) * (1.0f / 16.0f),
            detail_vu0::roundToZero(v.z) * (1.0f / 16.0f), detail_vu0::roundToZero(v.w) * (1.0f / 16.0f)};
}

// vitof12: int to float (scale factor 1/4096)
inline vec4f vitof12(vec4i v) {
    return {detail_vu0::roundToZero(v.x) * (1.0f / 4096.0f), detail_vu0::roundToZero(v.y) * (1.0f / 4096.0f),
            detail_vu0::roundToZero(v.z) * (1.0f / 4096.0f), detail_vu0::roundToZero(v.w) * (1.0f / 4096.0f)};
}

// vitof15: int to float (scale factor 1/32768)
inline vec4f vitof15(vec4i v) {
    return {detail_vu0::roundToZero(v.x) * (1.0f / 32768.0f), detail_vu0::roundToZero(v.y) * (1.0f / 32768.0f),
            detail_vu0::roundToZero(v.z) * (1.0f / 32768.0f), detail_vu0::roundToZero(v.w) * (1.0f / 32768.0f)};
}

}  // namespace vu0

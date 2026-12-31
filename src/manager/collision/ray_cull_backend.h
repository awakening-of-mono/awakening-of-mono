#pragma once
// ClipCollisionDirectCallBack tests every surface sphere of an object against the ray's cylinder through one or two VU0
// matrix products. RayCull finds, in the host's own floats, the spheres that certainly fail that test; the others take
// it as they are. The bound: a VU0 product and add each lose less than 2^-22 of the larger operand (truncation, and the
// guard bit of ps2_fadd), so a row's result lies within 2^-18 of the sum of its terms' magnitudes, host rounding
// included. A NaN, an infinity (exponent 255) or an overflow makes every comparison below false: not culled.
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

class RayCull {
public:
    // `m`: four columns, m * (x, y, z, 1); the ray runs along +z from 0 to `depth`.
    RayCull(const float* m, float depth) : m_depth(depth) {
        const __m128 abs = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
        const __m128 least = _mm_castsi128_ps(_mm_set1_epi32(0x00800000)), most = _mm_set1_ps(1e8f);
        __m128 small = _mm_castsi128_ps(_mm_set1_epi32(-1));
        for (int i = 0; i < 4; ++i) {
            const __m128 c = _mm_loadu_ps(m + 4 * i), size = _mm_and_ps(c, abs);
            small = _mm_and_ps(small, _mm_cmplt_ps(size, most));
            m_c[i] = _mm_and_ps(c, _mm_cmpge_ps(size, least));  // VU0 reads a denormal as 0
        }
        // From 1e8 on, a denormal centre VU0 flushes would count: the NaN culls nothing.
        m_c[3] = _mm_or_ps(m_c[3], _mm_andnot_ps(small, _mm_castsi128_ps(_mm_set1_epi32(0x7FC00000))));
    }

    // !(x * x + y * y < r * r && -r < z && z < depth + r)
    bool missesCylinder(const float* centre, float r) const {
        float lo[4], hi[4];
        bounds(centre, lo, hi);
        return lo[0] * lo[0] + lo[1] * lo[1] > r * r * kOver || hi[2] < -r || lo[2] > m_depth + r;
    }
    // The same with the ray's ends round: `r2` the squared radius.
    bool missesCapsule(const float* centre, float r2) const {
        float lo[4], hi[4];
        bounds(centre, lo, hi);
        const float past = lo[2] - m_depth;
        return lo[0] * lo[0] + lo[1] * lo[1] > r2 * kOver || (hi[2] < 0.0f && hi[2] * hi[2] > r2 * kOver) ||
               (past > 0.0f && past * past > r2 * kOver);
    }

private:
    static constexpr float kOver = 1.0f + 1.0f / (1 << 20);
    // lo[0], lo[1]: the least |x| and |y|; lo[2], hi[2]: z's range.
    void bounds(const float* centre, float* lo, float* hi) const {
        const __m128 abs = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
        const __m128 a = _mm_mul_ps(m_c[0], _mm_set1_ps(centre[0])), b = _mm_mul_ps(m_c[1], _mm_set1_ps(centre[1])),
                     c = _mm_mul_ps(m_c[2], _mm_set1_ps(centre[2]));
        const __m128 v = _mm_add_ps(_mm_add_ps(_mm_add_ps(a, b), c), m_c[3]);
        const __m128 mag =
            _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_and_ps(a, abs), _mm_and_ps(b, abs)), _mm_and_ps(c, abs)),
                       _mm_and_ps(m_c[3], abs));
        // The constant: products VU0 flushes, of a denormal centre too.
        const __m128 err = _mm_add_ps(_mm_mul_ps(mag, _mm_set1_ps(1.0f / (1 << 18))), _mm_set1_ps(1e-30f));
        const __m128 size = _mm_sub_ps(_mm_and_ps(v, abs), err);
        const __m128 least = _mm_and_ps(size, _mm_cmpgt_ps(size, _mm_setzero_ps()));
        const __m128 below = _mm_sub_ps(v, err);
        // least.x, least.y, below.z
        _mm_storeu_ps(lo, _mm_shuffle_ps(least, below, _MM_SHUFFLE(3, 2, 1, 0)));
        _mm_storeu_ps(hi, _mm_add_ps(v, err));
    }

    __m128 m_c[4];
    float m_depth;
};

}  // namespace manager

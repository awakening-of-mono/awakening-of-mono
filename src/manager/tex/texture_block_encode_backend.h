#pragma once
// A fast BC1, BC2, BC3 and BC7 block encoder (PC only) for the smaller levels of a texture pack's files
// (texture_pack_levels_backend.h). BC7 uses modes 5 and 6 only: one pair of endpoints a block, found along its colours'
// main axis and refined once.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#ifdef __aarch64__
#include "sse2neon.h"
#ifdef __int64
#undef __int64
#endif
#else
#include <emmintrin.h>
#endif

namespace manager {
namespace texblock {

// 16 texels as floats, 0..255, in four lanes of four texels a channel, and how much each one's colour counts.
struct Block {
    __m128 c[4][4];
    __m128 weight[4];
    uint8_t alphaMin = 255, alphaMax = 0;
};
struct Ends {
    float e[2][4] = {};
};

inline float sum4(__m128 v) {
    const __m128 h = _mm_add_ps(v, _mm_movehl_ps(v, v));
    return _mm_cvtss_f32(_mm_add_ss(h, _mm_shuffle_ps(h, h, 1)));
}
inline float least4(__m128 v) {
    const __m128 h = _mm_min_ps(v, _mm_movehl_ps(v, v));
    return _mm_cvtss_f32(_mm_min_ss(h, _mm_shuffle_ps(h, h, 1)));
}
inline float most4(__m128 v) {
    const __m128 h = _mm_max_ps(v, _mm_movehl_ps(v, v));
    return _mm_cvtss_f32(_mm_max_ss(h, _mm_shuffle_ps(h, h, 1)));
}

// The texels of the 4x4 block at (bx, by) of a w x h RGBA8 level; past its edge the last ones repeat.
inline void readBlock(const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t bx, uint32_t by, Block& b) {
    __m128i lo = _mm_set1_epi8(-1), hi = _mm_setzero_si128();
    const __m128i byte = _mm_set1_epi32(255);
    for (uint32_t y = 0; y < 4; ++y) {
        const uint8_t* row = rgba + static_cast<size_t>(std::min(h - 1, by * 4 + y)) * w * 4;
        __m128i v;
        if (bx * 4 + 4 <= w) {
            v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(row + static_cast<size_t>(bx) * 16));
        } else {
            alignas(16) uint8_t t[16];
            for (uint32_t x = 0; x < 4; ++x)
                std::memcpy(t + x * 4, row + static_cast<size_t>(std::min(w - 1, bx * 4 + x)) * 4, 4);
            v = _mm_load_si128(reinterpret_cast<const __m128i*>(t));
        }
        lo = _mm_min_epu8(lo, v);
        hi = _mm_max_epu8(hi, v);
        b.c[0][y] = _mm_cvtepi32_ps(_mm_and_si128(v, byte));
        b.c[1][y] = _mm_cvtepi32_ps(_mm_and_si128(_mm_srli_epi32(v, 8), byte));
        b.c[2][y] = _mm_cvtepi32_ps(_mm_and_si128(_mm_srli_epi32(v, 16), byte));
        b.c[3][y] = _mm_cvtepi32_ps(_mm_srli_epi32(v, 24));
    }
    alignas(16) uint8_t l[16], m[16];
    _mm_store_si128(reinterpret_cast<__m128i*>(l), lo);
    _mm_store_si128(reinterpret_cast<__m128i*>(m), hi);
    b.alphaMin = std::min({l[3], l[7], l[11], l[15]});
    b.alphaMax = std::max({m[3], m[7], m[11], m[15]});
    for (int g = 0; g < 4; ++g)
        b.weight[g] = b.alphaMin == b.alphaMax
                          ? _mm_set1_ps(1.0f)
                          : _mm_mul_ps(_mm_max_ps(b.c[3][g], _mm_set1_ps(32.0f)), _mm_set1_ps(1.0f / 255.0f));
}

// The ends of the block's texels along their main axis, in the first `n` channels.
inline void axisEnds(const Block& b, int n, bool weighted, Ends& out) {
    float mean[4], lo[4], hi[4], total = 16.0f;
    if (weighted)
        total = sum4(_mm_add_ps(_mm_add_ps(b.weight[0], b.weight[1]), _mm_add_ps(b.weight[2], b.weight[3])));
    __m128 d[4][4];
    for (int c = 0; c < n; ++c) {
        const __m128* v = b.c[c];
        lo[c] = least4(_mm_min_ps(_mm_min_ps(v[0], v[1]), _mm_min_ps(v[2], v[3])));
        hi[c] = most4(_mm_max_ps(_mm_max_ps(v[0], v[1]), _mm_max_ps(v[2], v[3])));
        __m128 s = _mm_setzero_ps();
        for (int g = 0; g < 4; ++g)
            s = _mm_add_ps(s, weighted ? _mm_mul_ps(v[g], b.weight[g]) : v[g]);
        mean[c] = sum4(s) / total;
        const __m128 m = _mm_set1_ps(mean[c]);
        for (int g = 0; g < 4; ++g)
            d[c][g] = _mm_sub_ps(v[g], m);
    }
    float cov[4][4];
    for (int i = 0; i < n; ++i)
        for (int j = i; j < n; ++j) {
            __m128 s = _mm_setzero_ps();
            for (int g = 0; g < 4; ++g) {
                const __m128 p = _mm_mul_ps(d[i][g], d[j][g]);
                s = _mm_add_ps(s, weighted ? _mm_mul_ps(p, b.weight[g]) : p);
            }
            cov[i][j] = cov[j][i] = sum4(s);
        }
    // Power iteration from the widest channel's row.
    int widest = 0;
    for (int c = 1; c < n; ++c)
        if (cov[c][c] > cov[widest][widest])
            widest = c;
    float axis[4];
    std::copy(cov[widest], cov[widest] + n, axis);
    for (int k = 0; k <= 4; ++k) {
        float most = 0.0f, next[4];
        for (int c = 0; c < n; ++c)
            most = std::max(most, std::fabs(axis[c]));
        if (most < 1e-6f) {
            for (int c = 0; c < n; ++c)
                out.e[0][c] = out.e[1][c] = mean[c];
            return;
        }
        if (k == 4)
            break;
        for (int c = 0; c < n; ++c) {
            next[c] = 0.0f;
            for (int j = 0; j < n; ++j)
                next[c] += cov[c][j] * axis[j] / most;
        }
        std::copy(next, next + n, axis);
    }
    float len = 0.0f;
    for (int c = 0; c < n; ++c)
        len += axis[c] * axis[c];
    len = 1.0f / std::sqrt(len);
    __m128 tMin = _mm_set1_ps(1e9f), tMax = _mm_set1_ps(-1e9f);
    for (int g = 0; g < 4; ++g) {
        __m128 t = _mm_setzero_ps();
        for (int c = 0; c < n; ++c)
            t = _mm_add_ps(t, _mm_mul_ps(d[c][g], _mm_set1_ps(axis[c] * len)));
        tMin = _mm_min_ps(tMin, t);
        tMax = _mm_max_ps(tMax, t);
    }
    const float t0 = least4(tMin), t1 = most4(tMax);
    for (int c = 0; c < n; ++c) {
        out.e[0][c] = std::clamp(mean[c] + axis[c] * len * t0, lo[c], hi[c]);
        out.e[1][c] = std::clamp(mean[c] + axis[c] * len * t1, lo[c], hi[c]);
    }
}

// The ends that fit the texels best when each sits idx / last of the way between them. False: they share one step.
inline bool refineEnds(const Block& b, int n, bool weighted, const __m128 idx[4], int last, Ends& out) {
    const __m128 one = _mm_set1_ps(1.0f), step = _mm_set1_ps(1.0f / static_cast<float>(last));
    __m128 aa = _mm_setzero_ps(), ab = aa, bb = aa, u[4], t[4];
    for (int g = 0; g < 4; ++g) {
        const __m128 tt = _mm_mul_ps(idx[g], step), uu = _mm_sub_ps(one, tt);
        t[g] = weighted ? _mm_mul_ps(tt, b.weight[g]) : tt;
        u[g] = weighted ? _mm_mul_ps(uu, b.weight[g]) : uu;
        aa = _mm_add_ps(aa, _mm_mul_ps(u[g], uu));
        ab = _mm_add_ps(ab, _mm_mul_ps(u[g], tt));
        bb = _mm_add_ps(bb, _mm_mul_ps(t[g], tt));
    }
    const float A = sum4(aa), B = sum4(ab), C = sum4(bb), det = A * C - B * B;
    if (std::fabs(det) < 1e-4f)
        return false;
    for (int c = 0; c < n; ++c) {
        __m128 x = _mm_setzero_ps(), y = x;
        for (int g = 0; g < 4; ++g) {
            x = _mm_add_ps(x, _mm_mul_ps(b.c[c][g], u[g]));
            y = _mm_add_ps(y, _mm_mul_ps(b.c[c][g], t[g]));
        }
        const float X = sum4(x), Y = sum4(y);
        out.e[0][c] = std::clamp((X * C - Y * B) / det, 0.0f, 255.0f);
        out.e[1][c] = std::clamp((Y * A - X * B) / det, 0.0f, 255.0f);
    }
    return true;
}

// Each texel's nearest of `last` + 1 even steps between the stored ends; the squared error.
inline float indexTexels(const Block& b, int n, bool weighted, const Ends& s, int last, __m128 idx[4]) {
    float dd = 0.0f, d[4];
    for (int c = 0; c < n; ++c) {
        d[c] = s.e[1][c] - s.e[0][c];
        dd += d[c] * d[c];
    }
    const float scale = dd > 0.0f ? static_cast<float>(last) / dd : 0.0f;
    const __m128 top = _mm_set1_ps(static_cast<float>(last)), zero = _mm_setzero_ps();
    __m128 err = zero;
    for (int g = 0; g < 4; ++g) {
        __m128 t = zero;
        for (int c = 0; c < n; ++c)
            t = _mm_add_ps(t, _mm_mul_ps(_mm_sub_ps(b.c[c][g], _mm_set1_ps(s.e[0][c])), _mm_set1_ps(d[c] * scale)));
        idx[g] = _mm_cvtepi32_ps(_mm_cvtps_epi32(_mm_min_ps(_mm_max_ps(t, zero), top)));
        __m128 e = zero;
        for (int c = 0; c < n; ++c) {
            const __m128 at =
                _mm_add_ps(_mm_set1_ps(s.e[0][c]), _mm_mul_ps(idx[g], _mm_set1_ps(d[c] / static_cast<float>(last))));
            const __m128 q = _mm_sub_ps(b.c[c][g], at);
            e = _mm_add_ps(e, _mm_mul_ps(q, q));
        }
        err = _mm_add_ps(err, weighted ? _mm_mul_ps(e, b.weight[g]) : e);
    }
    return sum4(err);
}
inline void storeIndices(const __m128 idx[4], uint8_t out[16]) {
    const __m128i a = _mm_packs_epi32(_mm_cvtps_epi32(idx[0]), _mm_cvtps_epi32(idx[1])),
                  b = _mm_packs_epi32(_mm_cvtps_epi32(idx[2]), _mm_cvtps_epi32(idx[3]));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(out), _mm_packus_epi16(a, b));
}
inline void storeAlpha(const Block& b, uint8_t out[16]) {
    storeIndices(b.c[3], out);
}

// ---- BC7 ---------------------------------------------------------------------------------------

struct Bits128 {
    uint64_t q[2] = {0, 0};
    int at = 0;
    void put(uint32_t v, int n) {
        const int word = at >> 6, bit = at & 63;
        q[word] |= static_cast<uint64_t>(v) << bit;
        if (bit + n > 64)
            q[word + 1] |= static_cast<uint64_t>(v) >> (64 - bit);
        at += n;
    }
};

struct Mode6 {
    uint32_t e[2][4], p[2];
    __m128 at[4];
    uint8_t idx[16];
    float err = 1e30f;
};
inline void tryMode6(const Block& b, const Ends& want, bool opaque, Mode6& best) {
    Mode6 m;
    Ends stored;
    for (int k = 0; k < 2; ++k) {
        float least = 1e30f;
        for (uint32_t p = opaque ? 1 : 0; p < 2; ++p) {
            uint32_t q[4];
            float err = 0.0f;
            for (int c = 0; c < 4; ++c) {
                q[c] = static_cast<uint32_t>(
                    std::clamp((want.e[k][c] - static_cast<float>(p)) * 0.5f + 0.5f, 0.0f, 127.0f));
                const float d = static_cast<float>(q[c] * 2 + p) - want.e[k][c];
                err += d * d;
            }
            if (err < least) {
                least = err;
                m.p[k] = p;
                for (int c = 0; c < 4; ++c) {
                    m.e[k][c] = q[c];
                    stored.e[k][c] = static_cast<float>(q[c] * 2 + p);
                }
            }
        }
    }
    m.err = indexTexels(b, 4, false, stored, 15, m.at);
    if (m.err < best.err)
        best = m;
}
inline void writeMode6(Mode6& m, uint8_t out[16]) {
    storeIndices(m.at, m.idx);
    if (m.idx[0] & 8) {  // the first index has no top bit
        for (int c = 0; c < 4; ++c)
            std::swap(m.e[0][c], m.e[1][c]);
        std::swap(m.p[0], m.p[1]);
        for (uint8_t& i : m.idx)
            i = static_cast<uint8_t>(15 - i);
    }
    Bits128 o;
    o.put(0x40, 7);
    for (int c = 0; c < 4; ++c) {
        o.put(m.e[0][c], 7);
        o.put(m.e[1][c], 7);
    }
    o.put(m.p[0], 1);
    o.put(m.p[1], 1);
    for (int i = 0; i < 16; ++i)
        o.put(m.idx[i], i == 0 ? 3 : 4);
    std::memcpy(out, o.q, 16);
}

struct Mode5 {
    uint32_t e[2][3], a[2];
    __m128 at[4], aat[4];
    uint8_t idx[16], aidx[16];
    float err = 1e30f;
};
inline void tryMode5(const Block& b, const Ends& want, Mode5& best) {
    Mode5 m;
    Ends stored;
    for (int k = 0; k < 2; ++k)
        for (int c = 0; c < 3; ++c) {
            m.e[k][c] = static_cast<uint32_t>(std::clamp(want.e[k][c] * (127.0f / 255.0f) + 0.5f, 0.0f, 127.0f));
            stored.e[k][c] = static_cast<float>((m.e[k][c] << 1) | (m.e[k][c] >> 6));
        }
    m.err = indexTexels(b, 3, true, stored, 3, m.at);
    if (m.err < best.err)
        best = m;
}
// The alpha of a mode 5 block: its own ends and steps. The squared error.
inline float mode5Alpha(const Block& b, Mode5& m) {
    m.a[0] = b.alphaMin;
    m.a[1] = b.alphaMax;
    Block a;
    std::copy(b.c[3], b.c[3] + 4, a.c[0]);
    Ends s;
    s.e[0][0] = b.alphaMin;
    s.e[1][0] = b.alphaMax;
    return indexTexels(a, 1, false, s, 3, m.aat);
}
inline void writeMode5(Mode5& m, uint8_t out[16]) {
    storeIndices(m.at, m.idx);
    storeIndices(m.aat, m.aidx);
    if (m.idx[0] & 2) {
        for (int c = 0; c < 3; ++c)
            std::swap(m.e[0][c], m.e[1][c]);
        for (uint8_t& i : m.idx)
            i = static_cast<uint8_t>(3 - i);
    }
    if (m.aidx[0] & 2) {
        std::swap(m.a[0], m.a[1]);
        for (uint8_t& i : m.aidx)
            i = static_cast<uint8_t>(3 - i);
    }
    Bits128 o;
    o.put(0x20, 6);
    o.put(0, 2);
    for (int c = 0; c < 3; ++c) {
        o.put(m.e[0][c], 7);
        o.put(m.e[1][c], 7);
    }
    o.put(m.a[0], 8);
    o.put(m.a[1], 8);
    for (int i = 0; i < 16; ++i)
        o.put(m.idx[i], i == 0 ? 1 : 2);
    for (int i = 0; i < 16; ++i)
        o.put(m.aidx[i], i == 0 ? 1 : 2);
    std::memcpy(out, o.q, 16);
}

inline void encodeBc7(const Block& b, uint8_t out[16]) {
    const bool flatAlpha = b.alphaMin == b.alphaMax, opaque = b.alphaMin == 255;
    Mode6 m6;
    Ends e;
    axisEnds(b, 4, false, e);
    tryMode6(b, e, opaque, m6);
    if (m6.err > 0.0f && refineEnds(b, 4, false, m6.at, 15, e))
        tryMode6(b, e, opaque, m6);
    if (!flatAlpha && m6.err > 16.0f) {
        Mode5 m5;
        axisEnds(b, 3, true, e);
        tryMode5(b, e, m5);
        if (refineEnds(b, 3, true, m5.at, 3, e))
            tryMode5(b, e, m5);
        if (m5.err < m6.err && m5.err + mode5Alpha(b, m5) < m6.err) {
            writeMode5(m5, out);
            return;
        }
    }
    writeMode6(m6, out);
}

// ---- BC1, BC2, BC3 -----------------------------------------------------------------------------

struct Colour565 {
    uint16_t c[2];
    __m128 at[4];  // steps from c[0] to c[1]
    float err = 1e30f;
};
inline uint16_t to565(const float e[4]) {
    const uint32_t r = static_cast<uint32_t>(e[0] * (31.0f / 255.0f) + 0.5f),
                   g = static_cast<uint32_t>(e[1] * (63.0f / 255.0f) + 0.5f),
                   b = static_cast<uint32_t>(e[2] * (31.0f / 255.0f) + 0.5f);
    return static_cast<uint16_t>(r << 11 | g << 5 | b);
}
inline void from565(uint16_t c, float e[4]) {
    const int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
    e[0] = static_cast<float>((r << 3) | (r >> 2));
    e[1] = static_cast<float>((g << 2) | (g >> 4));
    e[2] = static_cast<float>((b << 3) | (b >> 2));
}
inline void tryColour(const Block& b, const Ends& want, int last, Colour565& best) {
    Colour565 m;
    Ends stored;
    for (int k = 0; k < 2; ++k) {
        m.c[k] = to565(want.e[k]);
        from565(m.c[k], stored.e[k]);
    }
    m.err = indexTexels(b, 3, true, stored, last, m.at);
    if (m.err < best.err)
        best = m;
}
inline Colour565 colourEnds(const Block& b, int last) {
    Colour565 m;
    Ends e;
    axisEnds(b, 3, true, e);
    tryColour(b, e, last, m);
    if (m.err > 0.0f && refineEnds(b, 3, true, m.at, last, e))
        tryColour(b, e, last, m);
    return m;
}
// Four colours, as BC2 and BC3 always read them and BC1 while its first colour is the larger number.
inline void encodeColour(const Block& b, uint8_t out[8]) {
    Colour565 m = colourEnds(b, 3);
    uint8_t idx[16];
    storeIndices(m.at, idx);
    static const uint8_t kUp[4] = {0, 2, 3, 1}, kDown[4] = {1, 3, 2, 0};
    const bool swap = m.c[0] < m.c[1];
    if (swap)
        std::swap(m.c[0], m.c[1]);
    uint32_t bits = 0;
    if (m.c[0] != m.c[1])
        for (int i = 0; i < 16; ++i)
            bits |= static_cast<uint32_t>((swap ? kDown : kUp)[idx[i]]) << (2 * i);
    std::memcpy(out, m.c, 4);
    std::memcpy(out + 4, &bits, 4);
}
// BC1 with its 1-bit alpha: a texel below half alpha is clear, the others take three colours.
inline void encodeBc1(const Block& b, uint8_t out[8]) {
    if (b.alphaMin >= 128) {
        encodeColour(b, out);
        return;
    }
    if (b.alphaMax < 128) {
        std::memset(out, 0, 4);
        std::memset(out + 4, 0xFF, 4);
        return;
    }
    Block s = b;
    for (int g = 0; g < 4; ++g)
        s.weight[g] = _mm_and_ps(_mm_cmpge_ps(b.c[3][g], _mm_set1_ps(128.0f)), _mm_set1_ps(1.0f));
    Colour565 m = colourEnds(s, 2);
    uint8_t idx[16], a[16];
    storeIndices(m.at, idx);
    storeAlpha(b, a);
    static const uint8_t kUp[3] = {0, 2, 1}, kDown[3] = {1, 2, 0};
    const bool swap = m.c[0] > m.c[1];
    if (swap)
        std::swap(m.c[0], m.c[1]);
    uint32_t bits = 0;
    for (int i = 0; i < 16; ++i)
        bits |= static_cast<uint32_t>(a[i] < 128 ? 3 : (swap ? kDown : kUp)[idx[i]]) << (2 * i);
    std::memcpy(out, m.c, 4);
    std::memcpy(out + 4, &bits, 4);
}

inline void encodeAlphaBc3(const Block& b, uint8_t out[8]) {
    uint8_t a[16];
    storeAlpha(b, a);
    int lo6 = 255, hi6 = 0;  // of the texels that are neither 0 nor 255
    for (int i = 0; i < 16; ++i) {
        if (a[i] != 0 && a[i] != 255) {
            lo6 = std::min<int>(lo6, a[i]);
            hi6 = std::max<int>(hi6, a[i]);
        }
    }
    auto pack = [&](uint32_t a0, uint32_t a1, const uint8_t idx[16]) {
        uint64_t bits = 0;
        for (int i = 0; i < 16; ++i)
            bits |= static_cast<uint64_t>(idx[i]) << (3 * i);
        out[0] = static_cast<uint8_t>(a0);
        out[1] = static_cast<uint8_t>(a1);
        for (int i = 0; i < 6; ++i)
            out[2 + i] = static_cast<uint8_t>(bits >> (8 * i));
    };
    const int lo = b.alphaMin, hi = b.alphaMax;
    uint8_t idx8[16], idx6[16];
    int err8 = 0, err6 = 0;
    for (int i = 0; i < 16; ++i) {
        const int t = hi > lo ? ((hi - a[i]) * 7 + (hi - lo) / 2) / (hi - lo) : 0;
        const int e = ((7 - t) * hi + t * lo) / 7 - a[i];
        idx8[i] = static_cast<uint8_t>(t == 0 ? 0 : (t == 7 ? 1 : t + 1));
        err8 += e * e;
    }
    if (hi == lo) {
        std::memset(idx8, 0, sizeof idx8);
        pack(static_cast<uint32_t>(hi), static_cast<uint32_t>(lo), idx8);
        return;
    }
    if (err8 != 0 && (lo == 0 || hi == 255)) {
        if (lo6 > hi6)
            lo6 = hi6 = 0;
        for (int i = 0; i < 16; ++i) {
            if (a[i] == 0 || a[i] == 255) {
                idx6[i] = a[i] == 0 ? 6 : 7;
                continue;
            }
            const int t = hi6 > lo6 ? ((a[i] - lo6) * 5 + (hi6 - lo6) / 2) / (hi6 - lo6) : 0;
            const int e = ((5 - t) * lo6 + t * hi6) / 5 - a[i];
            idx6[i] = static_cast<uint8_t>(t == 0 ? 0 : (t == 5 ? 1 : t + 1));
            err6 += e * e;
        }
        if (err6 < err8) {
            pack(static_cast<uint32_t>(lo6), static_cast<uint32_t>(hi6), idx6);
            return;
        }
    }
    pack(static_cast<uint32_t>(hi), static_cast<uint32_t>(lo), idx8);
}
inline void encodeBc3(const Block& b, uint8_t out[16]) {
    encodeAlphaBc3(b, out);
    encodeColour(b, out + 8);
}
inline void encodeBc2(const Block& b, uint8_t out[16]) {
    uint8_t a[16];
    storeAlpha(b, a);
    std::memset(out, 0, 8);
    for (int i = 0; i < 16; ++i)
        out[i / 2] |= static_cast<uint8_t>((a[i] * 15 + 127) / 255 << (4 * (i & 1)));
    encodeColour(b, out + 8);
}

// ---- smaller levels ----------------------------------------------------------------------------

// The RGBA8 level below a w x h one, at max(1, w / 2) x max(1, h / 2): each texel the mean of its 2x2, its colour
// weighted by alpha, so clear texels do not darken or tint a cut-out's edge.
inline void halveLevel(const uint8_t* src, uint32_t w, uint32_t h, uint8_t* dst) {
    const uint32_t nw = std::max(1u, w / 2), nh = std::max(1u, h / 2);
    const __m128i zero = _mm_setzero_si128(), two = _mm_set1_epi16(2);
    for (uint32_t y = 0; y < nh; ++y) {
        const uint8_t *r0 = src + static_cast<size_t>(y * 2) * w * 4,
                      *r1 = src + static_cast<size_t>(std::min(h - 1, y * 2 + 1)) * w * 4;
        for (uint32_t x = 0; x < nw; ++x, dst += 4) {
            uint8_t t[16];
            const size_t a = static_cast<size_t>(x) * 8, step = w > 1 ? 4 : 0;
            if (step) {
                std::memcpy(t, r0 + a, 8);
                std::memcpy(t + 8, r1 + a, 8);
            } else {
                for (int k = 0; k < 4; ++k)
                    std::memcpy(t + k * 4, k < 2 ? r0 : r1, 4);
            }
            const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(t)), lo = _mm_unpacklo_epi8(v, zero),
                          hi = _mm_unpackhi_epi8(v, zero);
            const uint32_t sum = static_cast<uint32_t>(t[3]) + t[7] + t[11] + t[15];
            if ((t[3] == t[7] && t[3] == t[11] && t[3] == t[15])) {
                const __m128i s = _mm_add_epi16(lo, hi), m = _mm_add_epi16(_mm_add_epi16(s, _mm_srli_si128(s, 8)), two);
                const int32_t px = _mm_cvtsi128_si32(_mm_packus_epi16(_mm_srli_epi16(m, 2), zero));
                std::memcpy(dst, &px, 4);
                continue;
            }
            const __m128i rg0 = _mm_unpacklo_epi16(lo, _mm_srli_si128(lo, 8)),
                          rg1 = _mm_unpacklo_epi16(hi, _mm_srli_si128(hi, 8));
            const __m128i a0 = _mm_set1_epi32(t[3] | t[7] << 16), a1 = _mm_set1_epi32(t[11] | t[15] << 16);
            const __m128i s = _mm_add_epi32(_mm_madd_epi16(rg0, a0), _mm_madd_epi16(rg1, a1));
            const __m128 q = _mm_mul_ps(_mm_cvtepi32_ps(s), _mm_set1_ps(1.0f / static_cast<float>(sum)));
            const __m128i px16 = _mm_packs_epi32(_mm_cvtps_epi32(q), zero);
            const int32_t px = _mm_cvtsi128_si32(_mm_packus_epi16(px16, zero));
            std::memcpy(dst, &px, 4);
            dst[3] = static_cast<uint8_t>((sum + 2) / 4);
        }
    }
}

}  // namespace texblock
}  // namespace manager

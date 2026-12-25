#pragma once
// texture_upscale: xBRZ or Lanczos-3 on a
// decoded RGBA8 level (GS alpha 0x80 already 0xFF). Pure functions with no state; caching by (texture,
// CLUT) is the caller's. Host only: nothing here exists in the binary.
#include <xbrz.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

// lanczosRgba8's passes in SSE2 on x86-64, NEON on arm64: the scalar code's float operations lane for lane (the build
// has -ffp-contract=off, so neither fuses a multiply-add), so the bytes are the scalar path's.
#ifndef AOM_UPSCALE_SIMD
#if defined(__aarch64__) || defined(_M_ARM64)
#define AOM_UPSCALE_SIMD 2
#elif defined(__SSE2__) || defined(_M_X64) || defined(_M_AMD64)
#define AOM_UPSCALE_SIMD 1
#else
#define AOM_UPSCALE_SIMD 0
#endif
#endif
#if AOM_UPSCALE_SIMD == 1
#include <emmintrin.h>
#elif AOM_UPSCALE_SIMD == 2
#include <arm_neon.h>
#endif

namespace manager {
namespace texture_upscale {

// AOM_UPSCALE_SIMD_PASSES=0: the scalar passes. AOM_UPSCALE_VERIFY=1 runs both and counts the textures whose bytes
// differ (verifyCounts).
inline bool simdPassesOn() {
    static const bool s_on = [] {
        const char* v = std::getenv("AOM_UPSCALE_SIMD_PASSES");
        return AOM_UPSCALE_SIMD != 0 && !(v && v[0] == '0');
    }();
    return s_on;
}
inline bool verifyOn() {
    static const bool s_on = [] {
        const char* v = std::getenv("AOM_UPSCALE_VERIFY");
        return v && v[0] == '1';
    }();
    return s_on;
}
struct VerifyCounts {
    std::atomic<uint32_t> compared{0}, differ{0};
    std::atomic<uint64_t> scalarUs{0}, simdUs{0};
};
inline VerifyCounts& verifyCounts() {
    static VerifyCounts s;
    return s;
}

// GS CLAMP WMS / WMT: REPEAT and REGION_REPEAT read as Repeat, CLAMP and REGION_CLAMP as Clamp.
enum class Edge : uint8_t { Clamp, Repeat };
enum class Method : uint8_t { Xbrz, Lanczos };

// Each alpha 0..255 to the nearest alpha present in `rgba`; a tie goes to the lower value.
inline std::array<uint8_t, 256> alphaSnapTable(const uint8_t* rgba, size_t pixels) {
    std::array<bool, 256> has{};
    for (size_t i = 0; i < pixels; ++i)
        has[rgba[i * 4 + 3]] = true;
    std::array<int, 256> lo{}, hi{};
    for (int v = 0, last = -1; v < 256; ++v)
        lo[v] = last = has[v] ? v : last;
    for (int v = 255, last = -1; v >= 0; --v)
        hi[v] = last = has[v] ? v : last;
    std::array<uint8_t, 256> t{};
    for (int v = 0; v < 256; ++v) {
        const int n = lo[v] < 0 ? hi[v] : hi[v] < 0 ? lo[v] : (v - lo[v] <= hi[v] - v ? lo[v] : hi[v]);
        t[v] = static_cast<uint8_t>(n < 0 ? v : n);
    }
    return t;
}

// `rgba` (w x h) scaled by `scale` (2..6) to scale*w x scale*h. Every output alpha is one the source
// has. The source is padded by 4 texels (xBRZ reads 2 around each texel) wrapped or clamped per axis,
// so the edges see what the GS samples there. `threads` 0 = one per hardware thread.
inline std::vector<uint8_t> upscaleRgba8(const uint8_t* rgba, uint32_t w, uint32_t h, int scale, Edge u, Edge v,
                                         unsigned threads = 1) {
    if (!rgba || w == 0 || h == 0)
        return {};
    scale = std::clamp(scale, 2, xbrz::SCALE_FACTOR_MAX);
    constexpr int kPad = 4;
    const int sw = static_cast<int>(w), sh = static_cast<int>(h);
    const int pw = sw + 2 * kPad, ph = sh + 2 * kPad;
    const std::array<uint8_t, 256> snap = alphaSnapTable(rgba, static_cast<size_t>(w) * h);
    bool oneAlpha = true;
    for (size_t i = 1; i < static_cast<size_t>(w) * h && oneAlpha; ++i)
        oneAlpha = rgba[i * 4 + 3] == rgba[3];

    auto at = [](int i, int n, Edge e) { return e == Edge::Repeat ? ((i % n) + n) % n : std::clamp(i, 0, n - 1); };
    std::vector<uint32_t> src(static_cast<size_t>(pw) * ph);
    for (int y = 0; y < ph; ++y) {
        const uint8_t* row = rgba + static_cast<size_t>(at(y - kPad, sh, v)) * sw * 4;
        for (int x = 0; x < pw; ++x) {
            const uint8_t* p = row + static_cast<size_t>(at(x - kPad, sw, u)) * 4;
            src[static_cast<size_t>(y) * pw + x] = static_cast<uint32_t>(oneAlpha ? 0xFF : p[3]) << 24 |
                                                   static_cast<uint32_t>(p[0]) << 16 |
                                                   static_cast<uint32_t>(p[1]) << 8 | p[2];
        }
    }

    // A texture with one alpha is scaled as opaque, so its colour analysis does not depend on that alpha.
    // argbUnbuffered: argb is about 1.6x faster but builds a static 64 MB table on first use (~330 ms).
    const xbrz::ColorFormat fmt = xbrz::ColorFormat::argbUnbuffered;
    std::vector<uint32_t> trg(static_cast<size_t>(pw) * scale * ph * scale);
    const unsigned hw = threads ? threads : std::max(1u, std::thread::hardware_concurrency());
    const int slices = std::clamp(static_cast<int>(hw), 1, std::max(1, ph / 16));
    const int rows = (ph + slices - 1) / slices;
    auto run = [&](int s) {
        xbrz::scale(static_cast<size_t>(scale), src.data(), trg.data(), pw, ph, fmt, xbrz::ScalerCfg(), s * rows,
                    std::min(ph, (s + 1) * rows));
    };
    std::vector<std::thread> pool;
    for (int s = 1; s < slices; ++s)
        pool.emplace_back(run, s);
    run(0);
    for (std::thread& t : pool)
        t.join();

    const size_t tw = static_cast<size_t>(pw) * scale, ow = static_cast<size_t>(w) * scale;
    const size_t oh = static_cast<size_t>(h) * scale;
    std::vector<uint8_t> out(ow * oh * 4);
    for (size_t y = 0; y < oh; ++y) {
        const uint32_t* s =
            trg.data() + (y + static_cast<size_t>(kPad) * scale) * tw + static_cast<size_t>(kPad) * scale;
        uint8_t* d = out.data() + y * ow * 4;
        for (size_t x = 0; x < ow; ++x, d += 4) {
            const uint32_t c = s[x];
            d[0] = static_cast<uint8_t>(c >> 16);
            d[1] = static_cast<uint8_t>(c >> 8);
            d[2] = static_cast<uint8_t>(c);
            d[3] = oneAlpha ? rgba[3] : snap[c >> 24];
        }
    }
    return out;
}

// `rgba` (w x h) scaled by `scale` (2..6) with Lanczos-3, as the Pillow Image.LANCZOS resize:
// on the stored (gamma) values, not linear light; each channel
// on its own, colour not weighted by alpha; the horizontal pass first, rounded to 8 bits between the
// passes. Taps past an edge wrap or clamp per axis, where Pillow drops them. Alpha is snapped as in
// upscaleRgba8. `threads` is unused; the signature is upscaleRgba8's.
inline std::vector<uint8_t> lanczosRgba8Passes(const uint8_t* rgba, uint32_t w, uint32_t h, int scale, Edge u, Edge v,
                                               bool simd);
inline std::vector<uint8_t> lanczosRgba8(const uint8_t* rgba, uint32_t w, uint32_t h, int scale, Edge u, Edge v,
                                         unsigned /*threads*/ = 1) {
    const bool simd = simdPassesOn();
    if (!verifyOn())
        return lanczosRgba8Passes(rgba, w, h, scale, u, v, simd);
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<uint8_t> a = lanczosRgba8Passes(rgba, w, h, scale, u, v, simd);
    const auto t1 = std::chrono::steady_clock::now();
    const std::vector<uint8_t> b = lanczosRgba8Passes(rgba, w, h, scale, u, v, !simd);
    const auto t2 = std::chrono::steady_clock::now();
    VerifyCounts& c = verifyCounts();
    auto us = [](auto d) {
        return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(d).count());
    };
    c.compared.fetch_add(1);
    (simd ? c.simdUs : c.scalarUs).fetch_add(us(t1 - t0));
    (simd ? c.scalarUs : c.simdUs).fetch_add(us(t2 - t1));
    if (a != b)
        c.differ.fetch_add(1);
    return a;
}

#if AOM_UPSCALE_SIMD == 1
using F4 = __m128;
// acc + w * q, rounded after the multiply and after the add as the scalar `acc += w * q`.
inline F4 madd4(F4 acc, float w, F4 q) {
    return _mm_add_ps(acc, _mm_mul_ps(_mm_set1_ps(w), q));
}
inline F4 zero4() {
    return _mm_setzero_ps();
}
// floor(x + 0.5) of each lane, as px8 takes it before the clamp; |x| stays far under 2^31 here.
inline __m128i floor4(F4 acc) {
    const __m128 x = _mm_add_ps(acc, _mm_set1_ps(0.5f));
    const __m128i t = _mm_cvttps_epi32(x);
    return _mm_add_epi32(t, _mm_castps_si128(_mm_cmpgt_ps(_mm_cvtepi32_ps(t), x)));
}
// px8 of four lanes, as the low four bytes; the saturating packs are the clamp to 0..255.
inline uint32_t px8x4(F4 acc) {
    const __m128i t = floor4(acc);
    const __m128i p = _mm_packs_epi32(t, t);
    return static_cast<uint32_t>(_mm_cvtsi128_si32(_mm_packus_epi16(p, p)));
}
inline void px8x16(uint8_t* d, F4 a0, F4 a1, F4 a2, F4 a3) {
    const __m128i lo = _mm_packs_epi32(floor4(a0), floor4(a1)), hi = _mm_packs_epi32(floor4(a2), floor4(a3));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(d), _mm_packus_epi16(lo, hi));
}
inline F4 texelF(const uint8_t* q) {
    uint32_t w;
    std::memcpy(&w, q, 4);
    const __m128i z = _mm_setzero_si128();
    return _mm_cvtepi32_ps(_mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128(static_cast<int>(w)), z), z));
}
inline void texelsF(const uint8_t* q, F4 f[4]) {
    const __m128i z = _mm_setzero_si128();
    const __m128i b = _mm_loadu_si128(reinterpret_cast<const __m128i*>(q));
    const __m128i l = _mm_unpacklo_epi8(b, z), h = _mm_unpackhi_epi8(b, z);
    f[0] = _mm_cvtepi32_ps(_mm_unpacklo_epi16(l, z));
    f[1] = _mm_cvtepi32_ps(_mm_unpackhi_epi16(l, z));
    f[2] = _mm_cvtepi32_ps(_mm_unpacklo_epi16(h, z));
    f[3] = _mm_cvtepi32_ps(_mm_unpackhi_epi16(h, z));
}
#elif AOM_UPSCALE_SIMD == 2
using F4 = float32x4_t;
inline F4 madd4(F4 acc, float w, F4 q) {
    return vaddq_f32(acc, vmulq_f32(vdupq_n_f32(w), q));
}
inline F4 zero4() {
    return vdupq_n_f32(0.0f);
}
inline int32x4_t floor4(F4 acc) {
    return vcvtq_s32_f32(vrndmq_f32(vaddq_f32(acc, vdupq_n_f32(0.5f))));
}
inline uint32_t px8x4(F4 acc) {
    const int16x4_t s = vqmovn_s32(floor4(acc));
    return vget_lane_u32(vreinterpret_u32_u8(vqmovun_s16(vcombine_s16(s, s))), 0);
}
inline void px8x16(uint8_t* d, F4 a0, F4 a1, F4 a2, F4 a3) {
    const int16x8_t lo = vcombine_s16(vqmovn_s32(floor4(a0)), vqmovn_s32(floor4(a1)));
    const int16x8_t hi = vcombine_s16(vqmovn_s32(floor4(a2)), vqmovn_s32(floor4(a3)));
    vst1q_u8(d, vcombine_u8(vqmovun_s16(lo), vqmovun_s16(hi)));
}
inline F4 texelF(const uint8_t* q) {
    uint32_t w;
    std::memcpy(&w, q, 4);
    return vcvtq_f32_u32(vmovl_u16(vget_low_u16(vmovl_u8(vreinterpret_u8_u32(vdup_n_u32(w))))));
}
inline void texelsF(const uint8_t* q, F4 f[4]) {
    const uint8x16_t b = vld1q_u8(q);
    const uint16x8_t l = vmovl_u8(vget_low_u8(b)), h = vmovl_u8(vget_high_u8(b));
    f[0] = vcvtq_f32_u32(vmovl_u16(vget_low_u16(l)));
    f[1] = vcvtq_f32_u32(vmovl_u16(vget_high_u16(l)));
    f[2] = vcvtq_f32_u32(vmovl_u16(vget_low_u16(h)));
    f[3] = vcvtq_f32_u32(vmovl_u16(vget_high_u16(h)));
}
#endif

inline std::vector<uint8_t> lanczosRgba8Passes(const uint8_t* rgba, uint32_t w, uint32_t h, int scale, Edge u, Edge v,
                                               [[maybe_unused]] bool simd) {
    if (!rgba || w == 0 || h == 0)
        return {};
    scale = std::clamp(scale, 2, 6);
    constexpr int kSupport = 3, kTaps = 2 * kSupport + 1;
    constexpr double kPi = 3.14159265358979323846;
    auto sinc = [&](double x) { return x == 0.0 ? 1.0 : std::sin(kPi * x) / (kPi * x); };
    // Per output texel o along an axis of n source texels: kTaps source indices and weights.
    auto taps = [&](int n, Edge e, std::vector<int>& idx, std::vector<float>& wt) {
        const int on = n * scale;
        idx.resize(static_cast<size_t>(on) * kTaps);
        wt.resize(static_cast<size_t>(on) * kTaps);
        for (int o = 0; o < on; ++o) {
            const double center = (o + 0.5) / scale;
            const int first = static_cast<int>(std::floor(center - kSupport + 0.5));
            double ws[kTaps], sum = 0.0;
            for (int t = 0; t < kTaps; ++t) {
                const double x = first + t + 0.5 - center;
                ws[t] = std::abs(x) < kSupport ? sinc(x) * sinc(x / kSupport) : 0.0;
                sum += ws[t];
            }
            for (int t = 0; t < kTaps; ++t) {
                const int i = first + t;
                idx[static_cast<size_t>(o) * kTaps + t] =
                    e == Edge::Repeat ? ((i % n) + n) % n : std::clamp(i, 0, n - 1);
                wt[static_cast<size_t>(o) * kTaps + t] = static_cast<float>(ws[t] / sum);
            }
        }
    };
    auto px8 = [](float x) { return static_cast<uint8_t>(std::clamp(std::floor(x + 0.5f), 0.0f, 255.0f)); };
    const int sw = static_cast<int>(w), sh = static_cast<int>(h);
    const int ow = sw * scale, oh = sh * scale;
    std::vector<int> xi, yi;
    std::vector<float> xw, yw;
    // With the SIMD passes, an axis's taps are made once per (size, scale, edge) and kept. Never destroyed: at exit
    // the texture jobs still run when the statics made after their pool go.
    static std::mutex& s_tapsMutex = *new std::mutex;
    static auto& s_taps = *new std::map<uint32_t, std::pair<std::vector<int>, std::vector<float>>>;
    auto tapsOf = [&](int n, Edge e, std::vector<int>& idx, std::vector<float>& wt) {
        if (!simd) {
            taps(n, e, idx, wt);
            return;
        }
        const uint32_t key = static_cast<uint32_t>(n) << 8 | static_cast<uint32_t>(scale) << 1 | (e == Edge::Repeat);
        {
            std::lock_guard<std::mutex> lk(s_tapsMutex);
            const auto it = s_taps.find(key);
            if (it != s_taps.end()) {
                idx = it->second.first;
                wt = it->second.second;
                return;
            }
        }
        taps(n, e, idx, wt);
        std::lock_guard<std::mutex> lk(s_tapsMutex);
        s_taps.emplace(key, std::make_pair(idx, wt));
    };
    tapsOf(sw, u, xi, xw);
    tapsOf(sh, v, yi, yw);

    std::vector<uint8_t> mid(static_cast<size_t>(ow) * sh * 4);
    const std::array<uint8_t, 256> snap = alphaSnapTable(rgba, static_cast<size_t>(w) * h);
    std::vector<uint8_t> out(static_cast<size_t>(ow) * oh * 4);
#if AOM_UPSCALE_SIMD != 0
    if (simd) {
        for (int y = 0; y < sh; ++y) {
            const uint8_t* row = rgba + static_cast<size_t>(y) * sw * 4;
            uint8_t* d = mid.data() + static_cast<size_t>(y) * ow * 4;
            for (int x = 0; x < ow; ++x, d += 4) {
                const int* ix = &xi[static_cast<size_t>(x) * kTaps];
                const float* wx = &xw[static_cast<size_t>(x) * kTaps];
                F4 acc = zero4();
                bool run = ix[0] + 8 <= sw;  // seven texels in a row, and an eighth to load with them
                for (int t = 1; t < kTaps && run; ++t)
                    run = ix[t] == ix[0] + t;
                if (run) {
                    F4 q[8];
                    texelsF(row + static_cast<size_t>(ix[0]) * 4, q);
                    texelsF(row + static_cast<size_t>(ix[0]) * 4 + 16, q + 4);
                    for (int t = 0; t < kTaps; ++t)
                        acc = madd4(acc, wx[t], q[t]);
                } else {
                    for (int t = 0; t < kTaps; ++t)
                        acc = madd4(acc, wx[t], texelF(row + static_cast<size_t>(ix[t]) * 4));
                }
                const uint32_t px = px8x4(acc);
                std::memcpy(d, &px, 4);
            }
        }
        const size_t rowBytes = static_cast<size_t>(ow) * 4;
        for (int y = 0; y < oh; ++y) {
            const uint8_t* rows[kTaps];
            float ws[kTaps];
            int n = 0;
            for (int t = 0; t < kTaps; ++t) {
                const float wy = yw[static_cast<size_t>(y) * kTaps + t];
                if (wy == 0.0f)
                    continue;
                rows[n] = mid.data() + static_cast<size_t>(yi[static_cast<size_t>(y) * kTaps + t]) * rowBytes;
                ws[n++] = wy;
            }
            uint8_t* d = out.data() + static_cast<size_t>(y) * rowBytes;
            size_t i = 0;
            for (; i + 16 <= rowBytes; i += 16) {
                F4 a[4] = {zero4(), zero4(), zero4(), zero4()}, q[4];
                for (int k = 0; k < n; ++k) {
                    texelsF(rows[k] + i, q);
                    for (int j = 0; j < 4; ++j)
                        a[j] = madd4(a[j], ws[k], q[j]);
                }
                px8x16(d + i, a[0], a[1], a[2], a[3]);
            }
            for (; i < rowBytes; i += 4) {
                F4 acc = zero4();
                for (int k = 0; k < n; ++k)
                    acc = madd4(acc, ws[k], texelF(rows[k] + i));
                const uint32_t px = px8x4(acc);
                std::memcpy(d + i, &px, 4);
            }
            for (size_t j = 3; j < rowBytes; j += 4)
                d[j] = snap[d[j]];
        }
        return out;
    }
#endif
    for (int y = 0; y < sh; ++y) {
        const uint8_t* row = rgba + static_cast<size_t>(y) * sw * 4;
        uint8_t* d = mid.data() + static_cast<size_t>(y) * ow * 4;
        for (int x = 0; x < ow; ++x, d += 4) {
            const int* ix = &xi[static_cast<size_t>(x) * kTaps];
            const float* wx = &xw[static_cast<size_t>(x) * kTaps];
            float acc[4] = {};
            for (int t = 0; t < kTaps; ++t) {
                const uint8_t* q = row + static_cast<size_t>(ix[t]) * 4;
                for (int c = 0; c < 4; ++c)
                    acc[c] += wx[t] * q[c];
            }
            for (int c = 0; c < 4; ++c)
                d[c] = px8(acc[c]);
        }
    }
    std::vector<float> acc(static_cast<size_t>(ow) * 4);
    for (int y = 0; y < oh; ++y) {
        std::fill(acc.begin(), acc.end(), 0.0f);
        for (int t = 0; t < kTaps; ++t) {
            const float wy = yw[static_cast<size_t>(y) * kTaps + t];
            if (wy == 0.0f)
                continue;
            const uint8_t* q = mid.data() + static_cast<size_t>(yi[static_cast<size_t>(y) * kTaps + t]) * ow * 4;
            for (size_t i = 0; i < acc.size(); ++i)
                acc[i] += wy * q[i];
        }
        uint8_t* d = out.data() + static_cast<size_t>(y) * ow * 4;
        for (size_t i = 0; i < acc.size(); i += 4) {
            d[i] = px8(acc[i]);
            d[i + 1] = px8(acc[i + 1]);
            d[i + 2] = px8(acc[i + 2]);
            d[i + 3] = snap[px8(acc[i + 3])];
        }
    }
    return out;
}

// `src` (sw x sh) area-averaged to dw x dh (dw <= sw, dh <= sh), colour weighted by alpha, alpha snapped.
inline std::vector<uint8_t> downsampleRgba8(const uint8_t* src, uint32_t sw, uint32_t sh, uint32_t dw, uint32_t dh,
                                            const std::array<uint8_t, 256>& snap) {
    std::vector<uint8_t> out(static_cast<size_t>(dw) * dh * 4);
    const double fx = static_cast<double>(sw) / dw, fy = static_cast<double>(sh) / dh;
    for (uint32_t y = 0; y < dh; ++y) {
        const double y0 = y * fy, y1 = std::min<double>(sh, y0 + fy);
        for (uint32_t x = 0; x < dw; ++x) {
            const double x0 = x * fx, x1 = std::min<double>(sw, x0 + fx);
            double acc[4] = {}, wsum = 0.0;
            for (uint32_t sy = static_cast<uint32_t>(y0); sy < sh && sy < y1; ++sy) {
                const double wy = std::min<double>(sy + 1, y1) - std::max<double>(sy, y0);
                for (uint32_t sx = static_cast<uint32_t>(x0); sx < sw && sx < x1; ++sx) {
                    const double wt = wy * (std::min<double>(sx + 1, x1) - std::max<double>(sx, x0));
                    const uint8_t* p = src + (static_cast<size_t>(sy) * sw + sx) * 4;
                    const double wa = wt * p[3];
                    acc[0] += wa * p[0];
                    acc[1] += wa * p[1];
                    acc[2] += wa * p[2];
                    acc[3] += wa;
                    wsum += wt;
                }
            }
            uint8_t* d = out.data() + (static_cast<size_t>(y) * dw + x) * 4;
            if (acc[3] > 0.0) {
                for (int c = 0; c < 3; ++c)
                    d[c] = static_cast<uint8_t>(std::min(255.0, acc[c] / acc[3] + 0.5));
            } else {
                const uint8_t* p =
                    src + (static_cast<size_t>(static_cast<uint32_t>(y0)) * sw + static_cast<uint32_t>(x0)) * 4;
                d[0] = p[0];
                d[1] = p[1];
                d[2] = p[2];
            }
            d[3] = snap[static_cast<uint8_t>(std::min(255.0, acc[3] / wsum + 0.5))];
        }
    }
    return out;
}

struct UpscaledChain {
    std::vector<uint8_t> chain;      // RGBA8, level 0 down to 1x1; always a mipped texture
    uint32_t width = 0, height = 0;  // host level-0 size; Tex.w/h and NtoTexture::width keep the PS2 size
    uint32_t lodOffset = 0;          // levels above the PS2 level 0: MXL += lodOffset, K += 16 * lodOffset
};

// `ps2Chain` is ModelRenderer::ntoTextureChain's: level 0 alone for a one-level texture, else the
// authored levels and the box tail to 1x1. The result is lodOffset = log2(P) upscaled levels (P x,
// P/2 x .. 2x) and then ps2Chain byte for byte, plus a tail to 1x1 for a one-level texture (never
// sampled: MXL stops at the PS2 level 0). P is `scale` when it is 2 or 4; 3 gives P = 2 and 5 or 6 give
// P = 4, the xBRZ result area-averaged down to P x, since only a power of two puts the PS2 level 0 on a
// whole mip level. MXL can pass the GS's 3-bit field, so the offset is applied outside TEX1.
inline UpscaledChain upscaleChain(const uint8_t* ps2Chain, size_t ps2Bytes, uint32_t w, uint32_t h, int scale, Edge u,
                                  Edge v, unsigned threads = 1, Method method = Method::Xbrz) {
    UpscaledChain r;
    const size_t base = static_cast<size_t>(w) * h * 4;
    if (!ps2Chain || w == 0 || h == 0 || ps2Bytes < base)
        return r;
    scale = std::clamp(scale, 2, xbrz::SCALE_FACTOR_MAX);
    const uint32_t p = scale >= 4 ? 4 : 2;
    r.lodOffset = p == 4 ? 2 : 1;
    r.width = w * p;
    r.height = h * p;
    const std::array<uint8_t, 256> snap = alphaSnapTable(ps2Chain, static_cast<size_t>(w) * h);

    std::vector<uint8_t> level = method == Method::Lanczos ? lanczosRgba8(ps2Chain, w, h, scale, u, v, threads)
                                                           : upscaleRgba8(ps2Chain, w, h, scale, u, v, threads);
    if (static_cast<uint32_t>(scale) != p)
        level = downsampleRgba8(level.data(), w * scale, h * scale, r.width, r.height, snap);
    uint32_t lw = r.width, lh = r.height;
    for (uint32_t m = 0; m < r.lodOffset; ++m) {
        r.chain.insert(r.chain.end(), level.begin(), level.end());
        if (m + 1 < r.lodOffset) {
            level = downsampleRgba8(level.data(), lw, lh, lw / 2, lh / 2, snap);
            lw /= 2;
            lh /= 2;
        }
    }
    r.chain.insert(r.chain.end(), ps2Chain, ps2Chain + ps2Bytes);
    if (ps2Bytes == base && (w > 1 || h > 1)) {
        level.assign(ps2Chain, ps2Chain + base);
        lw = w;
        lh = h;
        while (lw > 1 || lh > 1) {
            const uint32_t nw = std::max(1u, lw / 2), nh = std::max(1u, lh / 2);
            level = downsampleRgba8(level.data(), lw, lh, nw, nh, snap);
            r.chain.insert(r.chain.end(), level.begin(), level.end());
            lw = nw;
            lh = nh;
        }
    }
    return r;
}

}  // namespace texture_upscale
}  // namespace manager

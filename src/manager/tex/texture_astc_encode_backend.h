#pragma once
// A fast ASTC 4x4 block encoder (PC only), for graphics chips that sample no BC format
// (texture_pack_levels_backend.h). Every block has one pair of endpoints and a weight a texel; where alpha does not
// follow the colour, a second weight a texel for it. The colours of a BC1, BC2 or BC3 block under one alpha are taken
// over as they are: both formats put them at the same thirds between two ends.
#include <algorithm>
#include <cstdint>
#include <cstring>

#include "texture_block_encode_backend.h"

namespace manager {
namespace texastc {

using texblock::Block;
using texblock::Ends;

// ---- whole numbers in sequences (ASTC's integer sequence encoding, the ranges with a trit) -----

// The 8 bits of five trits, by t0 + 3 t1 + 9 t2 + 27 t3 + 81 t4; the smallest number where several decode to them, so
// trits left out at the end leave its top bits 0.
struct TritTable {
    uint8_t bits[243];
    TritTable() {
        std::memset(bits, 0, sizeof bits);
        for (int T = 255; T >= 0; --T) {
            int c, t[5];
            if (((T >> 2) & 7) == 7) {
                c = ((T >> 5) << 2) | (T & 3);
                t[3] = t[4] = 2;
            } else {
                c = T & 31;
                const bool two = ((T >> 5) & 3) == 3;
                t[4] = two ? 2 : T >> 7;
                t[3] = two ? T >> 7 : (T >> 5) & 3;
            }
            if ((c & 3) == 3) {
                t[2] = 2;
                t[1] = c >> 4;
                t[0] = ((c >> 2) & 2) | ((c >> 2) & ~(c >> 3) & 1);
            } else if (((c >> 2) & 3) == 3) {
                t[2] = t[1] = 2;
                t[0] = c & 3;
            } else {
                t[2] = c >> 4;
                t[1] = (c >> 2) & 3;
                t[0] = (c & 2) | (c & ~(c >> 1) & 1);
            }
            bits[t[0] + 3 * t[1] + 9 * t[2] + 27 * t[3] + 81 * t[4]] = static_cast<uint8_t>(T);
        }
    }
};
inline const TritTable& tritTable() {
    static const TritTable s;
    return s;
}

// The endpoint values of a range of 3 << n: `code` the number stored for the value nearest v, `value` what it stands
// for. n is 4 or 6.
struct Range {
    int n;
    uint8_t code[256], value[256];
    explicit Range(int bits) : n(bits) {
        int at[192];
        for (int c = 0; c < (3 << n); ++c) {
            const int m = c & ((1 << n) - 1), a = (m & 1) != 0 ? 0x1FF : 0;
            int b;
            if (n == 4) {
                const int dcb = m >> 1;
                b = dcb << 6 | dcb;
            } else {
                b = (m >> 1) << 4 | m >> 5;
            }
            const int t = ((c >> n) * (n == 4 ? 22 : 5) + b) ^ a;
            at[c] = (a & 0x80) | (t >> 2);
        }
        for (int v = 0; v < 256; ++v) {
            int best = 0;
            for (int c = 1; c < (3 << n); ++c)
                if (std::abs(at[c] - v) < std::abs(at[best] - v))
                    best = c;
            code[v] = static_cast<uint8_t>(best);
            value[v] = static_cast<uint8_t>(at[best]);
        }
    }
};
inline const Range& range48() {
    static const Range s(4);
    return s;
}
inline const Range& range192() {
    static const Range s(6);
    return s;
}

// Eight codes of `r` from bit 17 up.
inline void putCodes(texblock::Bits128& o, const Range& r, const uint8_t c[8]) {
    static const int kFrom[5] = {0, 2, 4, 5, 7}, kBits[5] = {2, 2, 1, 2, 1};
    const uint32_t low = (1u << r.n) - 1;
    for (int at = 0; at < 8; at += 5) {
        const int count = std::min(5, 8 - at);
        int five = 0;
        for (int i = count - 1; i >= 0; --i)
            five = five * 3 + (c[at + i] >> r.n);
        const uint32_t t = tritTable().bits[five];
        for (int i = 0; i < count; ++i) {
            o.put(c[at + i] & low, r.n);
            o.put((t >> kFrom[i]) & ((1u << kBits[i]) - 1), kBits[i]);
        }
    }
}

// ---- blocks ------------------------------------------------------------------------------------

// The block modes of a 4x4 grid of weights: 4 or 8 of them, and 4 in each of two planes.
inline constexpr uint32_t kWeights4 = 0x42, kWeights8 = 0x53, kTwoPlanes4 = 0x442;
inline constexpr uint32_t kRgb = 8, kRgba = 12;  // two ends as they are

inline uint64_t reversed(uint64_t v) {
    v = ((v >> 1) & 0x5555555555555555ull) | ((v & 0x5555555555555555ull) << 1);
    v = ((v >> 2) & 0x3333333333333333ull) | ((v & 0x3333333333333333ull) << 2);
    v = ((v >> 4) & 0x0F0F0F0F0F0F0F0Full) | ((v & 0x0F0F0F0F0F0F0F0Full) << 4);
    v = ((v >> 8) & 0x00FF00FF00FF00FFull) | ((v & 0x00FF00FF00FF00FFull) << 8);
    v = ((v >> 16) & 0x0000FFFF0000FFFFull) | ((v & 0x0000FFFF0000FFFFull) << 16);
    return v >> 32 | v << 32;
}

// `e`: the ends as decoded. A decoder reads ends whose second is the darker another way, so they are stored in order;
// `turned`: the weights count from the other end.
inline bool inOrder(uint32_t e[2][4]) {
    if (e[0][0] + e[0][1] + e[0][2] <= e[1][0] + e[1][1] + e[1][2])
        return false;
    for (int c = 0; c < 4; ++c)
        std::swap(e[0][c], e[1][c]);
    return true;
}
inline void head(texblock::Bits128& o, uint32_t mode, uint32_t ends) {
    o.put(mode, 11);
    o.put(0, 2);  // one partition
    o.put(ends, 4);
}

// The colours of the BC block `bc` under the one alpha `alpha`.
inline void fromColours(const uint8_t bc[8], uint8_t alpha, uint8_t out[16]) {
    uint32_t e[2][4], idx;
    for (int k = 0; k < 2; ++k) {
        const uint32_t c = bc[k * 2] | static_cast<uint32_t>(bc[k * 2 + 1]) << 8, r = c >> 11, g = (c >> 5) & 63,
                       b = c & 31;
        e[k][0] = r << 3 | r >> 2;
        e[k][1] = g << 2 | g >> 4;
        e[k][2] = b << 3 | b >> 2;
        e[k][3] = alpha;
    }
    std::memcpy(&idx, bc + 4, 4);
    // 0, 1, 2, 3 are 0, 3, 1 and 2 thirds of the way; turned, 3, 0, 2, 1.
    const uint32_t lo = idx & 0x55555555u, hi = (idx >> 1) & 0x55555555u;
    uint32_t w = (lo & ~hi) * 3 | (hi & ~lo) | (lo & hi) << 1;
    if (inOrder(e))
        w = ~w;
    texblock::Bits128 o;
    head(o, kWeights4, alpha == 255 ? kRgb : kRgba);
    for (int c = 0; c < (alpha == 255 ? 3 : 4); ++c) {
        o.put(e[0][c], 8);
        o.put(e[1][c], 8);
    }
    o.q[1] |= reversed(w);
    std::memcpy(out, o.q, 16);
}

struct Fit {
    uint32_t e[2][4];
    __m128 at[4];
    float err = 1e30f;
};
// `r` null: whole bytes.
inline void tryEnds(const Block& b, const Ends& want, int n, bool weighted, const Range* r, int last, Fit& best) {
    Fit f;
    Ends s;
    for (int k = 0; k < 2; ++k)
        for (int c = 0; c < n; ++c) {
            const uint32_t v = static_cast<uint32_t>(want.e[k][c] + 0.5f);
            f.e[k][c] = r ? r->value[v] : v;
            s.e[k][c] = static_cast<float>(f.e[k][c]);
        }
    f.err = texblock::indexTexels(b, n, weighted, s, last, f.at);
    if (f.err < best.err)
        best = f;
}
inline Fit fitEnds(const Block& b, int n, bool weighted, const Range* r, int last) {
    Fit f;
    Ends e;
    texblock::axisEnds(b, n, weighted, e);
    tryEnds(b, e, n, weighted, r, last, f);
    if (f.err > 0.0f && texblock::refineEnds(b, n, weighted, f.at, last, e))
        tryEnds(b, e, n, weighted, r, last, f);
    return f;
}

// Eight weights a texel for all channels.
inline void writeOnePlane(Fit& f, bool opaque, uint8_t out[16]) {
    uint8_t idx[16];
    texblock::storeIndices(f.at, idx);
    const uint32_t turn = inOrder(f.e) ? 7 : 0;
    texblock::Bits128 o;
    head(o, kWeights8, opaque ? kRgb : kRgba);
    if (opaque) {
        for (int c = 0; c < 3; ++c) {
            o.put(f.e[0][c], 8);
            o.put(f.e[1][c], 8);
        }
    } else {
        uint8_t codes[8];
        for (int c = 0; c < 4; ++c)
            for (int k = 0; k < 2; ++k)
                codes[c * 2 + k] = range192().code[f.e[k][c]];
        putCodes(o, range192(), codes);
    }
    uint64_t w = 0;
    for (int i = 0; i < 16; ++i)
        w |= static_cast<uint64_t>(idx[i] ^ turn) << (3 * i);
    o.q[1] |= reversed(w);
    std::memcpy(out, o.q, 16);
}
// Four weights a texel for the colour `f`, four for the alpha `a` (its channel 0).
inline void writeTwoPlanes(Fit& f, const Fit& a, uint8_t out[16]) {
    uint8_t idx[16], aidx[16], codes[8];
    texblock::storeIndices(f.at, idx);
    texblock::storeIndices(a.at, aidx);
    f.e[0][3] = f.e[1][3] = 0;
    const uint32_t turn = inOrder(f.e) ? 3 : 0;
    f.e[0][3] = a.e[0][0];
    f.e[1][3] = a.e[1][0];
    for (int c = 0; c < 4; ++c)
        for (int k = 0; k < 2; ++k)
            codes[c * 2 + k] = range48().code[f.e[k][c]];
    texblock::Bits128 o;
    head(o, kTwoPlanes4, kRgba);
    putCodes(o, range48(), codes);
    o.q[0] |= 3ull << 62;  // the second plane is alpha's
    uint64_t w = 0;
    for (int i = 0; i < 16; ++i)
        w |= static_cast<uint64_t>((idx[i] ^ turn) | static_cast<uint32_t>(aidx[i]) << 2) << (4 * i);
    o.q[1] = reversed(w);
    std::memcpy(out, o.q, 16);
}

inline void encode(const Block& b, uint8_t out[16]) {
    if (b.alphaMin == 255) {
        Fit f = fitEnds(b, 3, false, nullptr, 7);
        writeOnePlane(f, true, out);
        return;
    }
    Fit one = fitEnds(b, 4, false, &range192(), 7);
    if (b.alphaMin != b.alphaMax && one.err > 16.0f) {
        Fit two = fitEnds(b, 3, true, &range48(), 3);
        if (two.err < one.err) {
            Block a;
            std::copy(b.c[3], b.c[3] + 4, a.c[0]);
            Fit alpha = fitEnds(a, 1, false, &range48(), 3);
            if (two.err + alpha.err < one.err) {
                writeTwoPlanes(two, alpha, out);
                return;
            }
        }
    }
    writeOnePlane(one, false, out);
}

}  // namespace texastc
}  // namespace manager

#pragma once

#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>
#if defined(__aarch64__)
#include "sse2neon.h"
#undef __int64  // as kernel/math/vu0_intrinsics.h
#else
#include <emmintrin.h>
#endif

#include "../../manager/asset/gs_swizzle_backend.h"
#include "gs_psm.h"
#include "gs_hw_fields.h"

namespace kernel {
namespace gslm {

// TEX0 CLD: when the CLUT buffer is loaded, and which of CBP0/CBP1 it records.
enum : uint32_t {
    CLD_NONE = 0,
    CLD_LOAD = 1,
    CLD_LOAD_SET_CBP0 = 2,
    CLD_LOAD_SET_CBP1 = 3,
    CLD_LOAD_IF_NOT_CBP0 = 4,
    CLD_LOAD_IF_NOT_CBP1 = 5,
};

inline const uint8_t blockTable16[8][4] = {
    {0, 2, 8, 10},    {1, 3, 9, 11},    {4, 6, 12, 14},   {5, 7, 13, 15},
    {16, 18, 24, 26}, {17, 19, 25, 27}, {20, 22, 28, 30}, {21, 23, 29, 31},
};
inline const uint8_t blockTable16S[8][4] = {
    {0, 2, 16, 18}, {1, 3, 17, 19}, {8, 10, 24, 26},  {9, 11, 25, 27},
    {4, 6, 20, 22}, {5, 7, 21, 23}, {12, 14, 28, 30}, {13, 15, 29, 31},
};

// Page size in pixels of a PSM's layout: 8H/4HL/4HH live in CT32 pages.
inline void pageDims(uint32_t psm, uint32_t& pw, uint32_t& ph) {
    switch (psm) {
    case PSMCT16:
    case PSMCT16S:
        pw = 64;
        ph = 64;
        break;
    case PSMT8:
        pw = 128;
        ph = 64;
        break;
    case PSMT4:
        pw = 128;
        ph = 128;
        break;
    default:
        pw = 64;
        ph = 32;
        break;
    }
}

inline int bitsPerPixel(uint32_t psm) {
    switch (psm) {
    case PSMCT32:
        return 32;
    case PSMCT24:
        return 24;
    case PSMCT16:
    case PSMCT16S:
        return 16;
    case PSMT8:
    case PSMT8H:
        return 8;
    case PSMT4:
    case PSMT4HL:
    case PSMT4HH:
        return 4;
    default:
        return 0;
    }
}

struct LocalMemory {
    static constexpr uint32_t kWords = 1u << 20;       // 4 MB
    static constexpr uint32_t kPages = kWords / 2048;  // 512
    std::vector<uint32_t> w = std::vector<uint32_t>(kWords, 0);
    // Per page: 0 = no transfer ever wrote it, then bumped each time a write changes a word, so
    // the same texture uploaded again (every frame, texTransResolve) keeps its decode.
    std::vector<uint32_t> pageGen = std::vector<uint32_t>(kPages, 0);
    uint32_t transfers = 0, pixelsWritten = 0, unsupported = 0;
    uint64_t mut = 0;  // bumped by every write that changes a page and every CLUT load
    // Per page: the write clock (shared with GsVramBackend's render targets) at its last write,
    // so a texture read sees whichever of a transfer and a draw wrote its pages last.
    std::vector<uint64_t> pageClock = std::vector<uint64_t>(kPages, 0);
    uint64_t* clock = nullptr;

    // ---- addressing (block numbers wrap at 16384 blocks) --------------------------------------
    static uint32_t word32(uint32_t x, uint32_t y, uint32_t bp, uint32_t bw) {
        using namespace ::manager::gs_swizzle;
        const uint32_t blk = bp + (y & ~0x1Fu) * bw + ((x >> 1) & ~0x1Fu) + blockTable32[(y >> 3) & 3][(x >> 3) & 7];
        return ((blk & 0x3FFF) << 6) + columnTable32[y & 7][x & 7];
    }
    // Halfword address; a CT16 column is the CT32 column with the two halves of a word split by
    // x bit 3.
    static uint32_t half16(uint32_t x, uint32_t y, uint32_t bp, uint32_t bw, bool s) {
        using namespace ::manager::gs_swizzle;
        const uint8_t bt = s ? blockTable16S[(y >> 3) & 7][(x >> 4) & 3] : blockTable16[(y >> 3) & 7][(x >> 4) & 3];
        const uint32_t blk = bp + ((y >> 1) & ~0x1Fu) * bw + ((x >> 1) & ~0x1Fu) + bt;
        return ((blk & 0x3FFF) << 7) + columnTable32[y & 7][x & 7] * 2u + ((x >> 3) & 1);
    }
    static uint32_t byte8(uint32_t x, uint32_t y, uint32_t bp, uint32_t bw) {
        using namespace ::manager::gs_swizzle;
        const uint32_t blk =
            bp + ((y >> 1) & ~0x1Fu) * (bw >> 1) + ((x >> 2) & ~0x1Fu) + blockTable8[(y >> 4) & 3][(x >> 4) & 7];
        return ((blk & 0x3FFF) << 8) + columnTable8[y & 15][x & 15];
    }
    static uint32_t nibble4(uint32_t x, uint32_t y, uint32_t bp, uint32_t bw) {
        using namespace ::manager::gs_swizzle;
        const uint32_t blk =
            bp + ((y >> 2) & ~0x1Fu) * (bw >> 1) + ((x >> 2) & ~0x1Fu) + blockTable4[(y >> 4) & 7][(x >> 5) & 3];
        return ((blk & 0x3FFF) << 9) + columnTable4[y & 15][x & 31];
    }

    // frame_interpolation: the memory as it stood
    // at snapshot(), each page kept from its first write after it, so restoreSnapshot() copies back only
    // the pages written since.
    struct Snapshot {
        bool on = false;
        uint32_t epoch = 0;
        std::vector<uint32_t> words, pageEpoch, pages, pageGen;
        std::vector<uint64_t> pageClock;
        uint64_t mut = 0;
        uint32_t transfers = 0;
    } snap;
    void keepPage(uint32_t word, uint32_t before) {
        const uint32_t pg = (word >> 11) & (kPages - 1);
        if (snap.pageEpoch[pg] == snap.epoch)
            return;
        snap.pageEpoch[pg] = snap.epoch;
        std::memcpy(&snap.words[pg * 2048u], &w[pg * 2048u], 2048 * sizeof(uint32_t));
        snap.words[word] = before;
        snap.pages.push_back(pg);
    }
    void touch(uint32_t word, uint32_t before) {
        if (snap.on)
            keepPage(word, before);
        uint32_t& g = pageGen[(word >> 11) & (kPages - 1)];
        if (g == 0 || w[word] != before) {
            ++g;
            ++mut;
        }
        if (clock)
            pageClock[(word >> 11) & (kPages - 1)] = ++*clock;
    }

    // Raw pixel value in the PSM's own width.
    void writePixel(uint32_t psm, uint32_t bp, uint32_t bw, uint32_t x, uint32_t y, uint32_t v) {
        x &= 2047;
        y &= 2047;
        switch (psm) {
        case PSMCT32: {
            const uint32_t a = word32(x, y, bp, bw);
            const uint32_t o = w[a];
            w[a] = v;
            touch(a, o);
            break;
        }
        case PSMCT24: {
            const uint32_t a = word32(x, y, bp, bw);
            const uint32_t o = w[a];
            w[a] = (o & 0xFF000000u) | (v & 0xFFFFFF);
            touch(a, o);
            break;
        }
        case PSMCT16:
        case PSMCT16S: {
            const uint32_t h = half16(x, y, bp, bw, psm == PSMCT16S);
            uint32_t& d = w[h >> 1];
            const uint32_t o = d;
            d = (h & 1) ? ((d & 0xFFFFu) | (v << 16)) : ((d & 0xFFFF0000u) | (v & 0xFFFF));
            touch(h >> 1, o);
            break;
        }
        case PSMT8: {
            const uint32_t b = byte8(x, y, bp, bw);
            uint32_t& d = w[b >> 2];
            const uint32_t o = d;
            const uint32_t sh = (b & 3) * 8;
            d = (d & ~(0xFFu << sh)) | ((v & 0xFF) << sh);
            touch(b >> 2, o);
            break;
        }
        case PSMT4: {
            const uint32_t n = nibble4(x, y, bp, bw);
            uint32_t& d = w[n >> 3];
            const uint32_t o = d;
            const uint32_t sh = (n & 7) * 4;
            d = (d & ~(0xFu << sh)) | ((v & 0xF) << sh);
            touch(n >> 3, o);
            break;
        }
        case PSMT8H: {
            const uint32_t a = word32(x, y, bp, bw);
            const uint32_t o = w[a];
            w[a] = (o & 0x00FFFFFFu) | (v << 24);
            touch(a, o);
            break;
        }
        case PSMT4HL: {
            const uint32_t a = word32(x, y, bp, bw);
            const uint32_t o = w[a];
            w[a] = (o & 0xF0FFFFFFu) | ((v & 0xF) << 24);
            touch(a, o);
            break;
        }
        case PSMT4HH: {
            const uint32_t a = word32(x, y, bp, bw);
            const uint32_t o = w[a];
            w[a] = (o & 0x0FFFFFFFu) | ((v & 0xF) << 28);
            touch(a, o);
            break;
        }
        default:
            break;
        }
        ++pixelsWritten;
    }

    uint32_t readPixel(uint32_t psm, uint32_t bp, uint32_t bw, uint32_t x, uint32_t y) const {
        x &= 2047;
        y &= 2047;
        switch (psm) {
        case PSMCT32:
            return w[word32(x, y, bp, bw)];
        case PSMCT24:
            return w[word32(x, y, bp, bw)] & 0xFFFFFF;
        case PSMCT16:
        case PSMCT16S: {
            const uint32_t h = half16(x, y, bp, bw, psm == PSMCT16S);
            return (h & 1) ? (w[h >> 1] >> 16) : (w[h >> 1] & 0xFFFF);
        }
        case PSMT8: {
            const uint32_t b = byte8(x, y, bp, bw);
            return (w[b >> 2] >> ((b & 3) * 8)) & 0xFF;
        }
        case PSMT4: {
            const uint32_t n = nibble4(x, y, bp, bw);
            return (w[n >> 3] >> ((n & 7) * 4)) & 0xF;
        }
        case PSMT8H:
            return w[word32(x, y, bp, bw)] >> 24;
        case PSMT4HL:
            return (w[word32(x, y, bp, bw)] >> 24) & 0xF;
        case PSMT4HH:
            return w[word32(x, y, bp, bw)] >> 28;
        default:
            return 0;
        }
    }

    // ---- transfers ----------------------------------------------------------------------------
    struct Xfer {
        bool active = false;
        uint32_t psm = 0, bp = 0, bw = 0, sx = 0, sy = 0, rw = 0, rh = 0, x = 0, y = 0;
        uint64_t acc = 0;  // bits not yet consumed (CT24 pixels straddle 8-byte units)
        int accBits = 0;
    } xfer;

    // TRXDIR written: start (XDIR 0) or perform (XDIR 2) the transfer the registers describe.
    void trxdir(uint64_t bitbltbuf, uint64_t trxpos, uint64_t trxreg, uint64_t dir) {
        const uint32_t xdir = static_cast<uint32_t>(dir & 3);
        const uint32_t rw = static_cast<uint32_t>(trxreg & gsp1::TRXREG_MASK),
                       rh = static_cast<uint32_t>((trxreg >> gsp1::TRXREG_RRH_SHIFT) & gsp1::TRXREG_MASK);
        xfer = Xfer{};
        if (xdir == 0) {
            Xfer t;
            t.psm = static_cast<uint32_t>((bitbltbuf >> gsp1::BITBLTBUF_DPSM_SHIFT) & gsp1::BITBLTBUF_PSM_MASK);
            t.bp = static_cast<uint32_t>((bitbltbuf >> gsp1::BITBLTBUF_DBP_SHIFT) & gsp1::BITBLTBUF_BP_MASK);
            t.bw = static_cast<uint32_t>((bitbltbuf >> gsp1::BITBLTBUF_DBW_SHIFT) & gsp1::BITBLTBUF_BW_MASK);
            t.sx = static_cast<uint32_t>((trxpos >> gsp1::TRXPOS_DSAX_SHIFT) & gsp1::TRXPOS_COORD_MASK);
            t.sy = static_cast<uint32_t>((trxpos >> gsp1::TRXPOS_DSAY_SHIFT) & gsp1::TRXPOS_COORD_MASK);
            t.rw = rw;
            t.rh = rh;
            if (bitsPerPixel(t.psm) == 0 || rw == 0 || rh == 0) {
                ++unsupported;
                return;
            }
            t.active = true;
            xfer = t;
            ++transfers;
        } else if (xdir == 2) {
            const uint32_t spsm =
                static_cast<uint32_t>((bitbltbuf >> gsp1::BITBLTBUF_SPSM_SHIFT) & gsp1::BITBLTBUF_PSM_MASK);
            const uint32_t dpsm =
                static_cast<uint32_t>((bitbltbuf >> gsp1::BITBLTBUF_DPSM_SHIFT) & gsp1::BITBLTBUF_PSM_MASK);
            if (bitsPerPixel(spsm) == 0 || bitsPerPixel(dpsm) == 0) {
                ++unsupported;
                return;
            }
            const uint32_t sbp = static_cast<uint32_t>(bitbltbuf & gsp1::BITBLTBUF_BP_MASK),
                           sbw = static_cast<uint32_t>((bitbltbuf >> gsp1::BITBLTBUF_SBW_SHIFT) &
                                                       gsp1::BITBLTBUF_BW_MASK);
            const uint32_t dbp = static_cast<uint32_t>((bitbltbuf >> gsp1::BITBLTBUF_DBP_SHIFT) &
                                                       gsp1::BITBLTBUF_BP_MASK),
                           dbw = static_cast<uint32_t>((bitbltbuf >> gsp1::BITBLTBUF_DBW_SHIFT) &
                                                       gsp1::BITBLTBUF_BW_MASK);
            const uint32_t ssx = static_cast<uint32_t>(trxpos & gsp1::TRXPOS_COORD_MASK),
                           ssy = static_cast<uint32_t>((trxpos >> gsp1::TRXPOS_SSAY_SHIFT) & gsp1::TRXPOS_COORD_MASK);
            const uint32_t dsx = static_cast<uint32_t>((trxpos >> gsp1::TRXPOS_DSAX_SHIFT) & gsp1::TRXPOS_COORD_MASK),
                           dsy = static_cast<uint32_t>((trxpos >> gsp1::TRXPOS_DSAY_SHIFT) & gsp1::TRXPOS_COORD_MASK);
            std::vector<uint32_t> tmp(static_cast<size_t>(rw) * rh);
            for (uint32_t y = 0; y < rh; ++y)
                for (uint32_t x = 0; x < rw; ++x)
                    tmp[y * rw + x] = readPixel(spsm, sbp, sbw, ssx + x, ssy + y);
            for (uint32_t y = 0; y < rh; ++y)
                for (uint32_t x = 0; x < rw; ++x)
                    writePixel(dpsm, dbp, dbw, dsx + x, dsy + y, tmp[y * rw + x]);
            ++transfers;
        }
    }

    // IMAGE (or HWREG) data of the active host-to-local transfer, in 8-byte units, little endian.
    void data64(uint64_t v) {
        if (!xfer.active)
            return;
        const int bpp = bitsPerPixel(xfer.psm);
        int avail = 64;
        while (avail > 0 && xfer.active) {
            const int take = bpp - xfer.accBits;
            if (take > avail) {  // CT24: the rest of this unit starts a pixel
                xfer.acc |= (v >> (64 - avail)) << xfer.accBits;
                xfer.accBits += avail;
                break;
            }
            const uint64_t part = (v >> (64 - avail)) & ((take == 64) ? ~0ull : ((1ull << take) - 1));
            const uint32_t px = static_cast<uint32_t>(xfer.acc | (part << xfer.accBits));
            avail -= take;
            xfer.acc = 0;
            xfer.accBits = 0;
            writePixel(xfer.psm, xfer.bp, xfer.bw, xfer.sx + xfer.x, xfer.sy + xfer.y, px);
            if (++xfer.x == xfer.rw) {
                xfer.x = 0;
                if (++xfer.y == xfer.rh)
                    xfer.active = false;
            }
        }
    }

    // `units` 8-byte IMAGE units at p, as data64 for each. The 32/16/8/4-bit formats go a row at a
    // time with the row's half of the swizzle looked up once (PCSX2 GSLocalMemory's row tables); each
    // pixel still writes and touches as writePixel does, in the same order.
    void image(const uint8_t* p, size_t units) {
        if (!xfer.active)
            return;
        switch (xfer.psm) {
        case PSMCT32:
            imageBlocksRows<PSMCT32>(p, units);
            return;
        case PSMCT16:
            imageRows<PSMCT16>(p, units);
            return;
        case PSMCT16S:
            imageRows<PSMCT16S>(p, units);
            return;
        case PSMT8:
            imageRows<PSMT8>(p, units);
            return;
        case PSMT4:
            imageBlocksRows<PSMT4>(p, units);
            return;
        case PSMT8H:
            imageRows<PSMT8H>(p, units);
            return;
        case PSMT4HL:
            imageRows<PSMT4HL>(p, units);
            return;
        case PSMT4HH:
            imageRows<PSMT4HH>(p, units);
            return;
        default:
            for (size_t i = 0; i < units && xfer.active; ++i) {
                uint64_t v;
                std::memcpy(&v, p + 8 * i, 8);
                data64(v);
            }
            return;
        }
    }

    // One block's 64 words from its rows, `pitch` bytes apart: 8 x 8 CT32 pixels or 32 x 16 T4 pixels, in the places
    // columnTable32 / columnTable4 give each pixel.
    template <uint32_t PSM> static void swizzleBlock(__m128i* out, const uint8_t* src, size_t pitch) {
        const auto row = [&](size_t y, size_t x) {
            return _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + y * pitch + x));
        };
        for (size_t c = 0; c < 4; ++c, out += 4) {
            if constexpr (PSM == PSMCT32) {
                const __m128i a = row(2 * c, 0), b = row(2 * c + 1, 0), d = row(2 * c, 16), e = row(2 * c + 1, 16);
                out[0] = _mm_unpacklo_epi64(a, b);
                out[1] = _mm_unpackhi_epi64(a, b);
                out[2] = _mm_unpacklo_epi64(d, e);
                out[3] = _mm_unpackhi_epi64(d, e);
            } else {
                // Rows y and y + 2 share bytes, y in the low nibbles; two of the four rows have the halves of each
                // word swapped, the other two in every second column.
                __m128i r[4] = {row(4 * c, 0), row(4 * c + 1, 0), row(4 * c + 2, 0), row(4 * c + 3, 0)};
                for (size_t k = (c & 1) ? 0 : 2, n = 0; n < 2; ++k, ++n)
                    r[k] = _mm_or_si128(_mm_slli_epi32(r[k], 16), _mm_srli_epi32(r[k], 16));
                const __m128i low = _mm_set1_epi8(0x0F);
                const auto even = [&](__m128i a, __m128i b) {
                    return _mm_or_si128(_mm_and_si128(a, low), _mm_slli_epi16(_mm_and_si128(b, low), 4));
                };
                const auto odd = [&](__m128i a, __m128i b) {
                    return _mm_or_si128(_mm_and_si128(_mm_srli_epi16(a, 4), low), _mm_andnot_si128(low, b));
                };
                const auto bytes = [](__m128i v) {  // the 4 x 4 bytes transposed
                    v = _mm_unpacklo_epi8(v, _mm_srli_si128(v, 8));
                    return _mm_unpacklo_epi8(v, _mm_srli_si128(v, 8));
                };
                const __m128i a = bytes(even(r[0], r[2])), b = bytes(odd(r[0], r[2]));
                const __m128i d = bytes(even(r[1], r[3])), e = bytes(odd(r[1], r[3]));
                const __m128i ab0 = _mm_unpacklo_epi32(a, b), ab1 = _mm_unpackhi_epi32(a, b);
                const __m128i de0 = _mm_unpacklo_epi32(d, e), de1 = _mm_unpackhi_epi32(d, e);
                out[0] = _mm_unpacklo_epi64(ab0, de0);
                out[1] = _mm_unpackhi_epi64(ab0, de0);
                out[2] = _mm_unpacklo_epi64(ab1, de1);
                out[3] = _mm_unpackhi_epi64(ab1, de1);
            }
        }
    }

    // The rows of a block-aligned transfer that fill whole blocks, a row of blocks at a time, with the state imageRows
    // leaves: the clock and each page's entry at its last pixel in row order, a page's generation and mut bumped once
    // for each pixel that changes, and once for the first one ever written to a page. Returns the units it took.
    template <uint32_t PSM> size_t imageBlocks(const uint8_t* p, size_t units) {
        using namespace ::manager::gs_swizzle;
        constexpr uint32_t kW = PSM == PSMCT32 ? 8 : 32, kH = PSM == PSMCT32 ? 8 : 16;
        constexpr uint32_t kUnitPixels = PSM == PSMCT32 ? 2 : 16, kPageBlocks = PSM == PSMCT32 ? 8 : 4;
        const uint32_t rw = xfer.rw, sx = xfer.sx;
        if (xfer.x != 0 || rw % kW != 0 || sx % kW != 0 || sx + rw > 2048)
            return 0;
        const size_t pitch = rw / kUnitPixels * 8, rowUnits = static_cast<size_t>(rw / kUnitPixels) * kH;
        size_t u = 0;
        while (xfer.active && u + rowUnits <= units && xfer.y + kH <= xfer.rh && (xfer.sy + xfer.y) % kH == 0) {
            const uint32_t y = (xfer.sy + xfer.y) & 2047;
            const uint32_t rowBlk =
                PSM == PSMCT32 ? xfer.bp + (y & ~0x1Fu) * xfer.bw : xfer.bp + ((y >> 2) & ~0x1Fu) * (xfer.bw >> 1);
            const uint8_t* const bt = PSM == PSMCT32 ? blockTable32[(y >> 3) & 3] : blockTable4[(y >> 4) & 7];
            const uint64_t lastRow = clock ? *clock + static_cast<uint64_t>(rw) * (kH - 1) : 0;
            for (uint32_t x = 0; x < rw; x += kW) {
                const uint32_t col = (sx + x) / kW;
                const uint32_t blk = (rowBlk + (col / kPageBlocks) * 32 + bt[col % kPageBlocks]) & 0x3FFF;
                const uint32_t pg = blk >> 5;
                __m128i now[16];
                swizzleBlock<PSM>(now, p + u * 8 + static_cast<size_t>(x / kUnitPixels) * 8, pitch);
                uint32_t* const dst = &w[static_cast<size_t>(blk) << 6];
                const uint32_t before = dst[0];
                if (snap.on)
                    keepPage(blk << 6, before);
                __m128i sum = _mm_setzero_si128();
                for (size_t i = 0; i < 16; ++i) {
                    __m128i* const d = reinterpret_cast<__m128i*>(dst) + i;
                    const __m128i old = _mm_loadu_si128(d);
                    _mm_storeu_si128(d, now[i]);
                    if constexpr (PSM == PSMCT32) {
                        sum = _mm_add_epi32(sum, _mm_add_epi32(_mm_cmpeq_epi32(old, now[i]), _mm_set1_epi32(1)));
                    } else {
                        __m128i diff = _mm_xor_si128(old, now[i]);
                        diff = _mm_or_si128(diff, _mm_srli_epi16(diff, 1));
                        diff = _mm_and_si128(_mm_or_si128(diff, _mm_srli_epi16(diff, 2)), _mm_set1_epi8(0x11));
                        diff = _mm_and_si128(_mm_add_epi8(diff, _mm_srli_epi16(diff, 4)), _mm_set1_epi8(0x0F));
                        sum = _mm_add_epi32(sum, _mm_sad_epu8(diff, _mm_setzero_si128()));
                    }
                }
                alignas(16) uint32_t part[4];
                _mm_store_si128(reinterpret_cast<__m128i*>(part), sum);
                uint32_t changes = part[0] + part[1] + part[2] + part[3];
                const uint32_t firstMask = PSM == PSMCT32 ? ~0u : 0xFu;
                if (pageGen[pg] == 0 && ((before ^ dst[0]) & firstMask) == 0)
                    ++changes;
                pageGen[pg] += changes;
                mut += changes;
                if (clock)
                    pageClock[pg] = lastRow + x + kW;
            }
            if (clock)
                *clock += static_cast<uint64_t>(rw) * kH;
            pixelsWritten += rw * kH;
            u += rowUnits;
            xfer.y += kH;
            if (xfer.y == xfer.rh)
                xfer.active = false;
        }
        return u;
    }

    // The whole blocks with imageBlocks, the rest with imageRows.
    template <uint32_t PSM> void imageBlocksRows(const uint8_t* p, size_t units) {
        const size_t done = imageBlocks<PSM>(p, units);
        if (xfer.active && done < units)
            imageRows<PSM>(p + 8 * done, units - done);
    }

    template <uint32_t PSM> void imageRows(const uint8_t* p, size_t units) {
        using namespace ::manager::gs_swizzle;
        constexpr uint32_t kBits = PSM == PSMCT32                        ? 32
                                   : (PSM == PSMCT16 || PSM == PSMCT16S) ? 16
                                   : (PSM == PSMT8 || PSM == PSMT8H)     ? 8
                                                                         : 4;
        constexpr uint32_t kPerUnit = 64 / kBits;
        constexpr uint64_t kMask = kBits == 32 ? 0xFFFFFFFFull : ((1ull << kBits) - 1);
        const uint32_t bp = xfer.bp, bw = xfer.bw, sx = xfer.sx, rw = xfer.rw;
        size_t u = 0;
        uint32_t k = 0;
        uint64_t unit = 0;
        while (u < units) {
            const uint32_t y = (xfer.sy + xfer.y) & 2047;
            uint32_t rowBlk;
            const uint8_t* bt;
            if constexpr (PSM == PSMCT16 || PSM == PSMCT16S) {
                rowBlk = bp + ((y >> 1) & ~0x1Fu) * bw;
                bt = PSM == PSMCT16S ? blockTable16S[(y >> 3) & 7] : blockTable16[(y >> 3) & 7];
            } else if constexpr (PSM == PSMT8) {
                rowBlk = bp + ((y >> 1) & ~0x1Fu) * (bw >> 1);
                bt = blockTable8[(y >> 4) & 3];
            } else if constexpr (PSM == PSMT4) {
                rowBlk = bp + ((y >> 2) & ~0x1Fu) * (bw >> 1);
                bt = blockTable4[(y >> 4) & 7];
            } else {
                rowBlk = bp + (y & ~0x1Fu) * bw;
                bt = blockTable32[(y >> 3) & 3];
            }
            const uint8_t* const ct32 = columnTable32[y & 7];
            const uint8_t* const ct8 = columnTable8[y & 15];
            const uint16_t* const ct4 = columnTable4[y & 15];
            uint32_t x = xfer.x;
            for (; x < rw && u < units; ++x) {
                if (k == 0)
                    std::memcpy(&unit, p + 8 * u, 8);
                const uint32_t v = static_cast<uint32_t>((unit >> (k * kBits)) & kMask);
                if (++k == kPerUnit) {
                    k = 0;
                    ++u;
                }
                const uint32_t xx = (sx + x) & 2047;
                if constexpr (PSM == PSMCT16 || PSM == PSMCT16S) {
                    const uint32_t h = (((rowBlk + ((xx >> 1) & ~0x1Fu) + bt[(xx >> 4) & 3]) & 0x3FFF) << 7) +
                                       ct32[xx & 7] * 2u + ((xx >> 3) & 1);
                    uint32_t& d = w[h >> 1];
                    const uint32_t o = d;
                    d = (h & 1) ? ((d & 0xFFFFu) | (v << 16)) : ((d & 0xFFFF0000u) | (v & 0xFFFF));
                    touch(h >> 1, o);
                } else if constexpr (PSM == PSMT8) {
                    const uint32_t b =
                        (((rowBlk + ((xx >> 2) & ~0x1Fu) + bt[(xx >> 4) & 7]) & 0x3FFF) << 8) + ct8[xx & 15];
                    uint32_t& d = w[b >> 2];
                    const uint32_t o = d;
                    const uint32_t sh = (b & 3) * 8;
                    d = (d & ~(0xFFu << sh)) | ((v & 0xFF) << sh);
                    touch(b >> 2, o);
                } else if constexpr (PSM == PSMT4) {
                    const uint32_t n =
                        (((rowBlk + ((xx >> 2) & ~0x1Fu) + bt[(xx >> 5) & 3]) & 0x3FFF) << 9) + ct4[xx & 31];
                    uint32_t& d = w[n >> 3];
                    const uint32_t o = d;
                    const uint32_t sh = (n & 7) * 4;
                    d = (d & ~(0xFu << sh)) | ((v & 0xF) << sh);
                    touch(n >> 3, o);
                } else {
                    const uint32_t a =
                        (((rowBlk + ((xx >> 1) & ~0x1Fu) + bt[(xx >> 3) & 7]) & 0x3FFF) << 6) + ct32[xx & 7];
                    const uint32_t o = w[a];
                    if constexpr (PSM == PSMCT32)
                        w[a] = v;
                    else if constexpr (PSM == PSMT8H)
                        w[a] = (o & 0x00FFFFFFu) | (v << 24);
                    else if constexpr (PSM == PSMT4HL)
                        w[a] = (o & 0xF0FFFFFFu) | ((v & 0xF) << 24);
                    else
                        w[a] = (o & 0x0FFFFFFFu) | ((v & 0xF) << 28);
                    touch(a, o);
                }
            }
            pixelsWritten += x - xfer.x;
            if (x < rw) {
                xfer.x = x;
                return;
            }
            xfer.x = 0;
            if (++xfer.y == xfer.rh) {
                xfer.active = false;
                return;
            }
        }
    }

    // ---- CLUT buffer --------------------------------------------------------------------------
    // Entries as the CLUT holds them: CT32 colours, or CT16 values in the low 16 bits. CSA
    // offsets a 4-bit texture's 16 entries (0..15 for CT32, 0..31 for CT16).
    uint32_t clut[512] = {};
    uint32_t cbp0 = 0, cbp1 = 0;

    uint32_t snapClut[512] = {};
    uint32_t snapCbp0 = 0, snapCbp1 = 0;
    Xfer snapXfer;
    void snapshot() {
        if (snap.words.empty()) {
            snap.words.resize(kWords);
            snap.pageEpoch.assign(kPages, 0);
        }
        ++snap.epoch;
        snap.on = true;
        snap.pages.clear();
        snap.pageGen = pageGen;
        snap.pageClock = pageClock;
        snap.mut = mut;
        snap.transfers = transfers;
        std::memcpy(snapClut, clut, sizeof(clut));
        snapCbp0 = cbp0;
        snapCbp1 = cbp1;
        snapXfer = xfer;
    }
    void restoreSnapshot() {
        for (const uint32_t pg : snap.pages)
            std::memcpy(&w[pg * 2048u], &snap.words[pg * 2048u], 2048 * sizeof(uint32_t));
        pageGen = snap.pageGen;
        pageClock = snap.pageClock;
        mut = snap.mut;
        transfers = snap.transfers;
        std::memcpy(clut, snapClut, sizeof(clut));
        cbp0 = snapCbp0;
        cbp1 = snapCbp1;
        xfer = snapXfer;
    }
    void endSnapshot() { snap.on = false; }

    // TEX0 (or the TEX2 fields merged into it) written. CSM1 only: entry i sits at column
    // (i & 7) | ((i & 0x10) >> 1), row ((i >> 5) << 1) | ((i >> 3) & 1) of the CLUT image,
    // 16x16 for 8-bit indices and 8x2 for 4-bit ones.
    void texWrite(uint64_t tex0) {
        const uint32_t psm = static_cast<uint32_t>((tex0 >> gsp1::TEX0_PSM_SHIFT) & gsp1::TEX0_PSM_MASK);
        const uint32_t cbp = static_cast<uint32_t>((tex0 >> gsp1::TEX0_CBP_SHIFT) & gsp1::TEX0_CBP_MASK);
        const uint32_t cpsm = static_cast<uint32_t>((tex0 >> gsp1::TEX0_CPSM_SHIFT) & gsp1::TEX0_CPSM_MASK);
        const uint32_t csm = static_cast<uint32_t>((tex0 >> 55) & 1);
        const uint32_t csa = static_cast<uint32_t>((tex0 >> gsp1::TEX0_CSA_SHIFT) & gsp1::TEX0_CSA_MASK);
        const uint32_t cld = static_cast<uint32_t>((tex0 >> 61) & 7);
        const int bpp = bitsPerPixel(psm);
        if (bpp != 8 && bpp != 4)
            return;
        bool load = false;
        switch (cld) {
        case CLD_LOAD:
            load = true;
            break;
        case CLD_LOAD_SET_CBP0:
            load = true;
            cbp0 = cbp;
            break;
        case CLD_LOAD_SET_CBP1:
            load = true;
            cbp1 = cbp;
            break;
        case CLD_LOAD_IF_NOT_CBP0:
            if (cbp0 != cbp) {
                load = true;
                cbp0 = cbp;
            }
            break;
        case CLD_LOAD_IF_NOT_CBP1:
            if (cbp1 != cbp) {
                load = true;
                cbp1 = cbp;
            }
            break;
        default:
            break;
        }
        if (!load)
            return;
        if (csm != 0) {
            ++unsupported;
            return;
        }
        const uint32_t n = bpp == 8 ? 256 : 16;
        const uint32_t base = bpp == 8 ? 0 : (cpsm == PSMCT32 ? (csa & 15) * 16 : csa * 16);
        for (uint32_t i = 0; i < n; ++i) {
            const uint32_t x = (i & 7) | ((i & 0x10) >> 1);
            const uint32_t y = bpp == 8 ? (((i >> 5) << 1) | ((i >> 3) & 1)) : (i >> 3);
            clut[(base + i) & 511] = readPixel(cpsm, cbp, 1, x, y);
        }
        ++mut;
    }

    // ---- textures -----------------------------------------------------------------------------
    // Whether any page a TW x TH texture at TBP0 spans was written by a transfer.
    bool uploaded(uint64_t tex0, uint64_t* keyGen = nullptr) const {
        const uint32_t tbp = static_cast<uint32_t>(tex0 & gsp1::TEX0_TBP0_MASK);
        const uint32_t tbw = static_cast<uint32_t>((tex0 >> gsp1::TEX0_TBW_SHIFT) & gsp1::TEX0_TBW_MASK);
        const uint32_t psm = static_cast<uint32_t>((tex0 >> gsp1::TEX0_PSM_SHIFT) & gsp1::TEX0_PSM_MASK);
        const uint32_t tw = 1u << ((tex0 >> gsp1::TEX0_TW_SHIFT) & gsp1::TEX0_TWH_MASK),
                       th = 1u << ((tex0 >> gsp1::TEX0_TH_SHIFT) & gsp1::TEX0_TWH_MASK);
        if (bitsPerPixel(psm) == 0 || tw > 1024 || th > 1024)
            return false;
        uint32_t pw, ph;
        pageDims(psm, pw, ph);
        const uint32_t bwPages = pw == 128 ? ((tbw >> 1) ? (tbw >> 1) : 1) : (tbw ? tbw : 1);
        const uint32_t cols = (tw + pw - 1) / pw, rows = (th + ph - 1) / ph;
        uint64_t sum = 0;
        bool any = false;
        for (uint32_t r = 0; r < rows; ++r)
            for (uint32_t c = 0; c < cols; ++c) {
                const uint32_t pg = ((tbp >> 5) + r * bwPages + c) & (kPages - 1);
                if (pageGen[pg])
                    any = true;
                sum = sum * 1000003u + pageGen[pg];
            }
        if (keyGen)
            *keyGen = sum;
        return any;
    }

    // A digest of every word the TW x TH texture at TBP0 can read: its pages, plus the next page of
    // each row when TBP0 is not page-aligned. Pages that other textures stream through change
    // their generation every frame while holding the same bytes again when this texture is used.
    static uint64_t digestRound(uint64_t acc, uint64_t v) {
        acc += v * 0xC2B2AE3D27D4EB4Full;
        acc = (acc << 31) | (acc >> 33);
        return acc * 0x9E3779B185EBCA87ull;
    }
    uint64_t contentDigest(uint64_t tex0) const {
        const uint32_t tbp = static_cast<uint32_t>(tex0 & gsp1::TEX0_TBP0_MASK);
        const uint32_t tbw = static_cast<uint32_t>((tex0 >> gsp1::TEX0_TBW_SHIFT) & gsp1::TEX0_TBW_MASK);
        const uint32_t psm = static_cast<uint32_t>((tex0 >> gsp1::TEX0_PSM_SHIFT) & gsp1::TEX0_PSM_MASK);
        const uint32_t tw = 1u << ((tex0 >> gsp1::TEX0_TW_SHIFT) & gsp1::TEX0_TWH_MASK),
                       th = 1u << ((tex0 >> gsp1::TEX0_TH_SHIFT) & gsp1::TEX0_TWH_MASK);
        uint32_t pw, ph;
        pageDims(psm, pw, ph);
        const uint32_t bwPages = pw == 128 ? ((tbw >> 1) ? (tbw >> 1) : 1) : (tbw ? tbw : 1);
        const uint32_t cols = (tw + pw - 1) / pw + ((tbp & 31) ? 1u : 0u), rows = (th + ph - 1) / ph;
        uint64_t lane[4] = {0x9E3779B97F4A7C15ull, 0xC2B2AE3D27D4EB4Full, 0x165667B19E3779F9ull, 0x27D4EB2F165667C5ull};
        for (uint32_t r = 0; r < rows; ++r)
            for (uint32_t c = 0; c < cols; ++c) {
                const uint32_t pg = ((tbp >> 5) + r * bwPages + c) & (kPages - 1);
                const uint32_t* p = w.data() + static_cast<size_t>(pg) * 2048u;
                for (uint32_t i = 0; i < 2048; i += 8)
                    for (int k = 0; k < 4; ++k)
                        lane[k] = digestRound(lane[k], p[i + 2 * k] | (static_cast<uint64_t>(p[i + 2 * k + 1]) << 32));
                lane[0] = digestRound(lane[0], pg);
            }
        uint64_t h = 0;
        for (int k = 0; k < 4; ++k) {
            h ^= lane[k] + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
            h ^= h >> 31;
            h *= 0xBF58476D1CE4E5B9ull;
        }
        return h;
    }

    // The write clock of the latest transfer into any page the texture spans (0: none).
    uint64_t lastWrite(uint64_t tex0) const {
        const uint32_t tbp = static_cast<uint32_t>(tex0 & gsp1::TEX0_TBP0_MASK);
        const uint32_t tbw = static_cast<uint32_t>((tex0 >> gsp1::TEX0_TBW_SHIFT) & gsp1::TEX0_TBW_MASK);
        const uint32_t psm = static_cast<uint32_t>((tex0 >> gsp1::TEX0_PSM_SHIFT) & gsp1::TEX0_PSM_MASK);
        const uint32_t tw = 1u << ((tex0 >> gsp1::TEX0_TW_SHIFT) & gsp1::TEX0_TWH_MASK),
                       th = 1u << ((tex0 >> gsp1::TEX0_TH_SHIFT) & gsp1::TEX0_TWH_MASK);
        if (bitsPerPixel(psm) == 0 || tw > 1024 || th > 1024)
            return 0;
        uint32_t pw, ph;
        pageDims(psm, pw, ph);
        const uint32_t bwPages = pw == 128 ? ((tbw >> 1) ? (tbw >> 1) : 1) : (tbw ? tbw : 1);
        const uint32_t cols = (tw + pw - 1) / pw, rows = (th + ph - 1) / ph;
        uint64_t last = 0;
        for (uint32_t r = 0; r < rows; ++r)
            for (uint32_t c = 0; c < cols; ++c) {
                const uint64_t k = pageClock[((tbp >> 5) + r * bwPages + c) & (kPages - 1)];
                if (k > last)
                    last = k;
            }
        return last;
    }

    // Host RGBA8 (R in the low byte) of the TW x TH texture TEX0 names, GS alpha 0x80 -> 0xFF.
    // CT24 and 16-bit texels take their alpha from TEXA (TA0/TA1, AEM). `alphaHi`: every texel's GS
    // alpha, left empty unless one is above 0x80.
    void decode(uint64_t tex0, uint64_t texa, std::vector<uint32_t>& out, uint32_t& tw, uint32_t& th,
                std::vector<uint8_t>* alphaHi = nullptr) const {
        const uint32_t tbp = static_cast<uint32_t>(tex0 & gsp1::TEX0_TBP0_MASK);
        const uint32_t tbw = static_cast<uint32_t>((tex0 >> gsp1::TEX0_TBW_SHIFT) & gsp1::TEX0_TBW_MASK);
        const uint32_t psm = static_cast<uint32_t>((tex0 >> gsp1::TEX0_PSM_SHIFT) & gsp1::TEX0_PSM_MASK);
        const uint32_t cpsm = static_cast<uint32_t>((tex0 >> gsp1::TEX0_CPSM_SHIFT) & gsp1::TEX0_CPSM_MASK);
        const uint32_t csa = static_cast<uint32_t>((tex0 >> gsp1::TEX0_CSA_SHIFT) & gsp1::TEX0_CSA_MASK);
        const uint32_t clutBase = bitsPerPixel(psm) == 4 ? (cpsm == PSMCT32 ? (csa & 15) : csa) * 16 : 0;
        tw = 1u << ((tex0 >> gsp1::TEX0_TW_SHIFT) & gsp1::TEX0_TWH_MASK);
        th = 1u << ((tex0 >> gsp1::TEX0_TH_SHIFT) & gsp1::TEX0_TWH_MASK);
        if (tw > 1024)
            tw = 1024;
        if (th > 1024)
            th = 1024;
        const uint32_t ta0 = static_cast<uint32_t>(texa & gsp1::TEXA_TA0_MASK),
                       ta1 = static_cast<uint32_t>((texa >> gsp1::TEXA_TA1_SHIFT) & gsp1::TEXA_TA1_MASK);
        const bool aem = ((texa >> 15) & 1) != 0;
        auto a8 = [](uint32_t a) { return a >= 0x80 ? 0xFFu : a * 2; };
        auto from32 = [&](uint32_t c) { return c; };
        auto from24 = [&](uint32_t c) {
            const uint32_t a = (aem && (c & 0xFFFFFF) == 0) ? 0 : ta0;
            return (c & 0xFFFFFF) | (a << 24);
        };
        auto from16 = [&](uint32_t c) {
            const uint32_t r = (c & 0x1F) << 3, g = ((c >> 5) & 0x1F) << 3, b = ((c >> 10) & 0x1F) << 3;
            const uint32_t a = (c & 0x8000) ? ta1 : ((aem && (c & 0x7FFF) == 0) ? 0 : ta0);
            return r | (g << 8) | (b << 16) | (a << 24);
        };
        bool over = false;
        if (alphaHi)
            alphaHi->assign(static_cast<size_t>(tw) * th, 0);
        auto fromClut = [&](uint32_t idx) {
            const uint32_t e = clut[(clutBase + idx) & 511];
            return cpsm == PSMCT32 ? from32(e) : from16(e);
        };
        out.assign(static_cast<size_t>(tw) * th, 0);
        for (uint32_t y = 0; y < th; ++y)
            for (uint32_t x = 0; x < tw; ++x) {
                const uint32_t v = readPixel(psm, tbp, tbw, x, y);
                uint32_t c;
                switch (psm) {
                case PSMCT32:
                    c = from32(v);
                    break;
                case PSMCT24:
                    c = from24(v);
                    break;
                case PSMCT16:
                case PSMCT16S:
                    c = from16(v);
                    break;
                default:
                    c = fromClut(v);
                    break;
                }
                const size_t at = static_cast<size_t>(y) * tw + x;
                out[at] = (c & 0xFFFFFF) | (a8(c >> 24) << 24);
                over = over || (c >> 24) > 0x80;
                if (alphaHi)
                    (*alphaHi)[at] = static_cast<uint8_t>(c >> 24);
            }
        if (alphaHi && !over)
            alphaHi->clear();
    }
};

// A texture decoded from local memory at the moment a primitive used it.
struct Decoded {
    uint64_t key = 0;
    uint32_t w = 0, h = 0;
    std::vector<uint32_t> rgba;
    std::vector<uint8_t> alphaHi;  // GsLocalMemory::decode's
};

}  // namespace gslm
}  // namespace kernel

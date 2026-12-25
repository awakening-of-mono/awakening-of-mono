#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/math/ee_intrinsics.h"

namespace manager {

// UNRECOVERABLE: the C declaration of a0.  The binary only has a 32-bit pointer in a register,
// so `const int32_t*` and `uint32_t` compile to identical PS2 code.  CHOICE: `const int32_t*`,
// tie-breaker = the producer of these descriptors, mpegSetupBlockDescriptors (video/play_pss.h:869),
// already builds them as host `uint8_t*` (`mb16`/`mb8`), so a host pointer keeps the eventual
// wiring a single cast instead of a pointer-to-integer narrowing.  The descriptor's ADDRESS
// FIELDS stay 32-bit PS2 addresses and go through ps2ptr, per the page-0 rule.
//
// Each kernel is bounded at BOTH ends by measurement, not by a symbol: the sixteen entry points
// are the sixteen R_MIPS_32 addends stored at 0x403145F8 and 0x40314618 (sect 6, against the
// sect-1 section symbol), they interleave exactly in address order, and every one of the fifteen
// gaps between them is `jr ra` + nop + nop padding.  The last one is bounded above by an unnamed
// DMA function at 0x402EF598, not by _sceMpegSliceA0.

// Exact port of ipuLumaFullPelStore (RETAIL MANAGER 0x402FBBD8), unnamed FUN_402ee8a8, 28 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuLumaFullPelStore is hookable
// Luma, full-pel, store.
inline void ipuLumaFullPelStore(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuLumaFullPelStore, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const unsigned sa = ee::mtsab(static_cast<std::uint32_t>(desc[1]), 0);
    const std::int32_t dstStride = stride * 2;

    std::int32_t rows = desc[2];
    std::int64_t gate = -1;

    for (;;) {  // row loop head 0x402EE8CC
        const ee::Reg128 a = ee::lq(src1);
        const ee::Reg128 b = ee::lq(src2);
        --rows;
        src1 += static_cast<std::uint32_t>(stride);
        src2 += static_cast<std::uint32_t>(stride);
        const ee::Reg128 row = ee::qfsrv(b, a, sa);
        ee::sq(dst, ee::pextlb(z, row));
        ee::sq(dst + 16, ee::pextub(z, row));
        dst += static_cast<std::uint32_t>(dstStride);
        if (rows > 0)
            continue;

        src1 += 128;
        src2 += 128;
        rows = desc[3];
        const std::int64_t again = gate & static_cast<std::int64_t>(rows);
        gate = 0;
        if (again != 0)
            continue;
        return;
    }
}

// Exact port of ipuChromaFullPelStore (RETAIL MANAGER 0x402FBC50), unnamed FUN_402ee920, 36 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuChromaFullPelStore is hookable
// Chroma, full-pel, store.
inline void ipuChromaFullPelStore(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuChromaFullPelStore, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const std::int32_t dstStride = stride * 2;
    const unsigned sa = ee::mtsab(static_cast<std::uint32_t>(desc[1]), 0);
    std::int64_t plane = -1;

    for (;;) {  // plane head 0x402EE940
        std::int32_t rows = desc[2];
        std::int64_t gate = -1;

        for (;;) {  // row loop head 0x402EE948
            const ee::Reg128 a = {{ee::ld(src1)}};
            const ee::Reg128 b = {{ee::ld(src2)}};
            const ee::Reg128 pair = ee::pcpyld(b, a);
            const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
            ee::sq(dst, ee::pextlb(z, row));
            --rows;
            src1 += static_cast<std::uint32_t>(stride);
            dst += static_cast<std::uint32_t>(dstStride);
            src2 += static_cast<std::uint32_t>(stride);
            if (rows > 0)
                continue;

            src1 += 320;
            src2 += 320;
            rows = desc[3];
            const std::int64_t again = gate & static_cast<std::int64_t>(rows);
            gate = 0;
            if (again != 0)
                continue;
            break;
        }

        dst = static_cast<std::uint32_t>(desc[0]) + 128;
        src1 = static_cast<std::uint32_t>(desc[5]) + 64;
        src2 = static_cast<std::uint32_t>(desc[6]) + 64;
        if (plane == 0)
            return;
        plane = 0;
    }
}

// Exact port of ipuLumaHalfPelVStore (RETAIL MANAGER 0x402FBCE8), unnamed FUN_402ee9b8, 46 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuLumaHalfPelVStore is hookable
// Luma, half-pel vertical, store.
inline void ipuLumaHalfPelVStore(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuLumaHalfPelVStore, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    std::int32_t rows = desc[2];

    const ee::Reg128 one = ee::psrlh(ee::pnor(z, z), 15);
    const ee::Reg128 a0q = ee::lq(src1);
    const std::int32_t dstStride = stride * 2;
    const ee::Reg128 b0q = ee::lq(src2);
    const unsigned sa = ee::mtsab(static_cast<std::uint32_t>(desc[1]), 0);
    const ee::Reg128 row0 = ee::qfsrv(b0q, a0q, sa);

    ee::Reg128 prevLo = ee::pextlb(z, row0);
    std::int64_t gate = -1;
    bool skip = (rows == 0);
    ee::Reg128 prevHi = ee::pextub(z, row0);

    for (;;) {
        if (!skip) {
            for (;;) {  // row loop head 0x402EE9FC
                src1 += static_cast<std::uint32_t>(stride);
                src2 += static_cast<std::uint32_t>(stride);
                const ee::Reg128 a = ee::lq(src1);
                const ee::Reg128 b = ee::lq(src2);
                const ee::Reg128 row = ee::qfsrv(b, a, sa);
                const ee::Reg128 curLo = ee::pextlb(z, row);
                --rows;
                const ee::Reg128 curHi = ee::pextub(z, row);
                ee::Reg128 r0 = ee::paddh(prevLo, curLo);
                ee::Reg128 r1 = ee::paddh(prevHi, curHi);
                prevLo = curLo;
                prevHi = curHi;
                r0 = ee::psrlh(ee::paddh(r0, one), 1);
                r1 = ee::psrlh(ee::paddh(r1, one), 1);
                ee::sq(dst, r0);
                ee::sq(dst + 16, r1);
                dst += static_cast<std::uint32_t>(dstStride);
                if (rows > 0)
                    continue;
                break;
            }
        }
        skip = false;

        src1 += 128;  // tail 0x402EEA4C
        src2 += 128;
        rows = desc[3];
        const std::int64_t again = gate & static_cast<std::int64_t>(rows);
        gate = 0;
        if (again != 0)
            continue;
        return;
    }
}

// Exact port of ipuChromaHalfPelVStore (RETAIL MANAGER 0x402FBDA0), unnamed FUN_402eea70, 52 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuChromaHalfPelVStore is hookable
// Chroma, half-pel vertical, store.  t3 is a two-bit state word: bit 15 gates the second row
// pass, bit 0 the second chroma plane, and the plane head re-sets bit 15 but never bit 0.
inline void ipuChromaHalfPelVStore(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuChromaHalfPelVStore, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const ee::Reg128 one = ee::psrlh(ee::pnor(z, z), 15);
    std::uint32_t state = 1;
    const std::int32_t dstStride = stride * 2;
    const unsigned sa = ee::mtsab(static_cast<std::uint32_t>(desc[1]), 0);

    ee::Reg128 prev = z;

    for (;;) {  // plane head 0x402EEA98
        std::int32_t rows = desc[2];
        bool skip;
        {
            const ee::Reg128 a = {{ee::ld(src1)}};
            const ee::Reg128 b = {{ee::ld(src2)}};
            const ee::Reg128 pair = ee::pcpyld(b, a);
            const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
            state |= 0x8000u;
            skip = (rows == 0);
            prev = ee::pextlb(z, row);
        }

        for (;;) {
            if (!skip) {
                for (;;) {  // row loop head 0x402EEAB8
                    src1 += static_cast<std::uint32_t>(stride);
                    src2 += static_cast<std::uint32_t>(stride);
                    const ee::Reg128 a = {{ee::ld(src1)}};
                    const ee::Reg128 b = {{ee::ld(src2)}};
                    const ee::Reg128 pair = ee::pcpyld(b, a);
                    const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
                    const ee::Reg128 cur = ee::pextlb(z, row);
                    --rows;
                    const ee::Reg128 sum = ee::paddh(cur, prev);
                    prev = cur;
                    ee::sq(dst, ee::psrlh(ee::paddh(sum, one), 1));
                    dst += static_cast<std::uint32_t>(dstStride);
                    if (rows > 0)
                        continue;
                    break;
                }
            }
            skip = false;

            const std::uint64_t mask = ee::psrah(ee::Reg128{{state}}, 15).ud[0];  // tail 0x402EEAF4
            src1 += 320;
            rows = desc[3];
            src2 += 320;
            const std::uint64_t again = mask & static_cast<std::uint64_t>(static_cast<std::int64_t>(rows));
            state &= 0x7FFFu;
            if (again != 0)
                continue;
            break;
        }

        dst = static_cast<std::uint32_t>(desc[0]) + 128;
        src1 = static_cast<std::uint32_t>(desc[5]) + 64;
        src2 = static_cast<std::uint32_t>(desc[6]) + 64;
        const std::uint32_t nextPlane = state & 1u;
        state &= 0xFFFEu;
        if (nextPlane == 0)
            return;
    }
}

// Exact port of ipuLumaHalfPelHStore (RETAIL MANAGER 0x402FBE70), unnamed FUN_402eeb40, 44 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuLumaHalfPelHStore is hookable
// Luma, half-pel horizontal, store.
inline void ipuLumaHalfPelHStore(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuLumaHalfPelHStore, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const std::uint32_t shiftBytes = static_cast<std::uint32_t>(desc[1]);
    std::int32_t rows = desc[2];
    const ee::Reg128 one = ee::psrlh(ee::pnor(z, z), 15);
    const std::int32_t dstStride = stride * 2;
    std::int64_t gate = -1;

    for (;;) {  // row loop head 0x402EEB6C
        const ee::Reg128 a = ee::lq(src1);
        const ee::Reg128 b = ee::lq(src2);
        const unsigned sa = ee::mtsab(shiftBytes, 0);
        const ee::Reg128 row = ee::qfsrv(b, a, sa);
        ee::Reg128 next = ee::qfsrv(a, b, sa);
        ee::Reg128 lo = ee::pextlb(z, row);
        --rows;
        ee::Reg128 hi = ee::pextub(z, row);
        const unsigned sa1 = ee::mtsab(1, 0);
        next = ee::qfsrv(next, row, sa1);
        lo = ee::paddh(lo, ee::pextlb(z, next));
        hi = ee::paddh(hi, ee::pextub(z, next));
        ee::sq(dst, ee::psrlh(ee::paddh(lo, one), 1));
        ee::sq(dst + 16, ee::psrlh(ee::paddh(hi, one), 1));
        src1 += static_cast<std::uint32_t>(stride);
        src2 += static_cast<std::uint32_t>(stride);
        dst += static_cast<std::uint32_t>(dstStride);
        if (rows > 0)
            continue;

        src1 += 128;
        src2 += 128;
        rows = desc[3];
        const std::int64_t again = gate & static_cast<std::int64_t>(rows);
        gate = 0;
        if (again != 0)
            continue;
        return;
    }
}

// Exact port of ipuChromaHalfPelHStore (RETAIL MANAGER 0x402FBF20), unnamed FUN_402eebf0, 46 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuChromaHalfPelHStore is hookable
// Chroma, half-pel horizontal, store.
inline void ipuChromaHalfPelHStore(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuChromaHalfPelHStore, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const std::uint32_t shiftBytes = static_cast<std::uint32_t>(desc[1]);
    const ee::Reg128 one = ee::psrlh(ee::pnor(z, z), 15);
    std::int64_t plane = -1;
    const std::int32_t dstStride = stride * 2;

    for (;;) {  // plane head 0x402EEC18
        std::int32_t rows = desc[2];
        std::int64_t gate = -1;

        for (;;) {  // row loop head 0x402EEC20
            const ee::Reg128 a = {{ee::ld(src1)}};
            const ee::Reg128 b = {{ee::ld(src2)}};
            const ee::Reg128 pair = ee::pcpyld(b, a);
            const unsigned sa = ee::mtsab(shiftBytes, 0);
            const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
            const ee::Reg128 lo = ee::pextlb(z, row);
            --rows;
            src1 += static_cast<std::uint32_t>(stride);
            src2 += static_cast<std::uint32_t>(stride);
            const unsigned sa1 = ee::mtsab(1, 0);
            const ee::Reg128 next = ee::qfsrv(z, row, sa1);
            const ee::Reg128 sum = ee::paddh(lo, ee::pextlb(z, next));
            ee::sq(dst, ee::psrlh(ee::paddh(sum, one), 1));
            dst += static_cast<std::uint32_t>(dstStride);
            if (rows > 0)
                continue;

            src1 += 320;
            src2 += 320;
            rows = desc[3];
            const std::int64_t again = gate & static_cast<std::int64_t>(rows);
            gate = 0;
            if (again != 0)
                continue;
            break;
        }

        dst = static_cast<std::uint32_t>(desc[0]) + 128;
        src1 = static_cast<std::uint32_t>(desc[5]) + 64;
        src2 = static_cast<std::uint32_t>(desc[6]) + 64;
        if (plane == 0)
            return;
        plane = 0;
    }
}

// Exact port of ipuLumaHalfPelBothStore (RETAIL MANAGER 0x402FBFD8), unnamed FUN_402eeca8, 62 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuLumaHalfPelBothStore is hookable
// Luma, half-pel both axes, store.  Rounding constant is 2 and the shift is 2.
inline void ipuLumaHalfPelBothStore(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuLumaHalfPelBothStore, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const std::uint32_t shiftBytes = static_cast<std::uint32_t>(desc[1]);
    std::int32_t rows = desc[2];
    const ee::Reg128 two = ee::psllh(ee::psrlh(ee::pnor(z, z), 15), 1);

    ee::Reg128 prevLo;
    ee::Reg128 prevHi;
    std::int64_t gate = -1;
    bool skip;
    {
        const ee::Reg128 a = ee::lq(src1);
        const ee::Reg128 b = ee::lq(src2);
        const unsigned sa = ee::mtsab(shiftBytes, 0);
        const ee::Reg128 row = ee::qfsrv(b, a, sa);
        ee::Reg128 next = ee::qfsrv(a, b, sa);
        prevLo = ee::pextlb(z, row);
        prevHi = ee::pextub(z, row);
        const unsigned sa1 = ee::mtsab(1, 0);
        next = ee::qfsrv(next, row, sa1);
        prevLo = ee::paddh(prevLo, ee::pextlb(z, next));
        skip = (rows == 0);
        prevHi = ee::paddh(prevHi, ee::pextub(z, next));
    }

    for (;;) {
        if (!skip) {
            for (;;) {  // row loop head 0x402EED0C
                src1 += static_cast<std::uint32_t>(stride);
                src2 += static_cast<std::uint32_t>(stride);
                const ee::Reg128 a = ee::lq(src1);
                const ee::Reg128 b = ee::lq(src2);
                const unsigned sa = ee::mtsab(shiftBytes, 0);
                const ee::Reg128 row = ee::qfsrv(b, a, sa);
                ee::Reg128 next = ee::qfsrv(a, b, sa);
                ee::Reg128 curLo = ee::pextlb(z, row);
                --rows;
                ee::Reg128 curHi = ee::pextub(z, row);
                const unsigned sa1 = ee::mtsab(1, 0);
                next = ee::qfsrv(next, row, sa1);
                curLo = ee::paddh(curLo, ee::pextlb(z, next));
                curHi = ee::paddh(curHi, ee::pextub(z, next));
                ee::Reg128 r0 = ee::paddh(prevLo, curLo);
                ee::Reg128 r1 = ee::paddh(prevHi, curHi);
                prevLo = curLo;
                prevHi = curHi;
                r0 = ee::psrlh(ee::paddh(r0, two), 2);
                r1 = ee::psrlh(ee::paddh(r1, two), 2);
                ee::sq(dst, r0);
                ee::sq(dst + 16, r1);
                dst += static_cast<std::uint32_t>(stride * 2);
                if (rows > 0)
                    continue;
                break;
            }
        }
        skip = false;

        src1 += 128;  // tail 0x402EED80
        src2 += 128;
        rows = desc[3];
        const std::int64_t again = gate & static_cast<std::int64_t>(rows);
        gate = 0;
        if (again != 0)
            continue;
        return;
    }
}

// Exact port of ipuChromaHalfPelBothStore (RETAIL MANAGER 0x402FC0D0), unnamed FUN_402eeda0, 64 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuChromaHalfPelBothStore is hookable
// Chroma, half-pel both axes, store.  The prime step advances src1 only; src2 is advanced at
// the row-loop head, so both are one stride on by the first stored row.
inline void ipuChromaHalfPelBothStore(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuChromaHalfPelBothStore, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const std::uint32_t shiftBytes = static_cast<std::uint32_t>(desc[1]);
    const ee::Reg128 two = ee::psllh(ee::psrlh(ee::pnor(z, z), 15), 1);
    std::uint32_t state = 1;

    ee::Reg128 prev = z;

    for (;;) {  // plane head 0x402EEDC8
        std::int32_t rows = desc[2];
        bool skip;
        {
            const ee::Reg128 a = {{ee::ld(src1)}};
            const ee::Reg128 b = {{ee::ld(src2)}};
            const ee::Reg128 pair = ee::pcpyld(b, a);
            const unsigned sa = ee::mtsab(shiftBytes, 0);
            const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
            const ee::Reg128 lo = ee::pextlb(z, row);
            src1 += static_cast<std::uint32_t>(stride);
            state |= 0x8000u;
            const unsigned sa1 = ee::mtsab(1, 0);
            const ee::Reg128 next = ee::qfsrv(z, row, sa1);
            skip = (rows == 0);
            prev = ee::paddh(lo, ee::pextlb(z, next));
        }

        for (;;) {
            if (!skip) {
                for (;;) {  // row loop head 0x402EEE00
                    src2 += static_cast<std::uint32_t>(stride);
                    const ee::Reg128 a = {{ee::ld(src1)}};
                    const ee::Reg128 b = {{ee::ld(src2)}};
                    const ee::Reg128 pair = ee::pcpyld(b, a);
                    const unsigned sa = ee::mtsab(shiftBytes, 0);
                    const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
                    const ee::Reg128 lo = ee::pextlb(z, row);
                    --rows;
                    src1 += static_cast<std::uint32_t>(stride);
                    const unsigned sa1 = ee::mtsab(1, 0);
                    const ee::Reg128 next = ee::qfsrv(z, row, sa1);
                    const ee::Reg128 cur = ee::paddh(lo, ee::pextlb(z, next));
                    const ee::Reg128 sum = ee::paddh(cur, prev);
                    prev = cur;
                    ee::sq(dst, ee::psrlh(ee::paddh(sum, two), 2));
                    dst += static_cast<std::uint32_t>(stride * 2);
                    if (rows > 0)
                        continue;
                    break;
                }
            }
            skip = false;

            const std::uint64_t mask = ee::psrah(ee::Reg128{{state}}, 15).ud[0];  // tail 0x402EEE54
            src1 += 320;
            rows = desc[3];
            src2 += 320;
            const std::uint64_t again = mask & static_cast<std::uint64_t>(static_cast<std::int64_t>(rows));
            state &= 0x7FFFu;
            if (again != 0)
                continue;
            break;
        }

        dst = static_cast<std::uint32_t>(desc[0]) + 128;
        src1 = static_cast<std::uint32_t>(desc[5]) + 64;
        src2 = static_cast<std::uint32_t>(desc[6]) + 64;
        const std::uint32_t nextPlane = state & 1u;
        state &= 0xFFFEu;
        if (nextPlane == 0)
            return;
    }
}

// Exact port of ipuLumaFullPelAccum (RETAIL MANAGER 0x402FC1D0), unnamed FUN_402eeea0, 40 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuLumaFullPelAccum is hookable
// Luma, full-pel, accumulate into the destination.
inline void ipuLumaFullPelAccum(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuLumaFullPelAccum, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    std::int32_t rows = desc[2];
    const std::int32_t dstStride = stride * 2;
    std::int64_t gate = -1;
    const unsigned sa = ee::mtsab(static_cast<std::uint32_t>(desc[1]), 0);

    for (;;) {  // row loop head 0x402EEEC4
        const ee::Reg128 a = ee::lq(src1);
        const ee::Reg128 b = ee::lq(src2);
        const ee::Reg128 row = ee::qfsrv(b, a, sa);
        const ee::Reg128 lo = ee::pextlb(z, row);
        const ee::Reg128 hi = ee::pextub(z, row);
        const ee::Reg128 d0 = ee::paddh(ee::lq(dst), lo);
        const ee::Reg128 d1 = ee::paddh(ee::lq(dst + 16), hi);
        const ee::Reg128 one = ee::psrlh(ee::pnor(z, z), 15);
        ee::sq(dst, ee::psrlh(ee::paddh(d0, one), 1));
        ee::sq(dst + 16, ee::psrlh(ee::paddh(d1, one), 1));
        --rows;
        src1 += static_cast<std::uint32_t>(stride);
        dst += static_cast<std::uint32_t>(dstStride);
        src2 += static_cast<std::uint32_t>(stride);
        if (rows > 0)
            continue;

        src1 += 128;
        src2 += 128;
        rows = desc[3];
        const std::int64_t again = gate & static_cast<std::int64_t>(rows);
        gate = 0;
        if (again != 0)
            continue;
        return;
    }
}

// Exact port of ipuChromaFullPelAccum (RETAIL MANAGER 0x402FC270), unnamed FUN_402eef40, 44 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuChromaFullPelAccum is hookable
// Chroma, full-pel, accumulate.  The rounding bias is PCGTH-gated: +1 only in lanes whose sum
// is already positive.  That asymmetry is in the binary -- do not "fix" it to an unconditional +1.
inline void ipuChromaFullPelAccum(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuChromaFullPelAccum, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    std::int64_t plane = -1;
    const std::int32_t dstStride = stride * 2;
    const unsigned sa = ee::mtsab(static_cast<std::uint32_t>(desc[1]), 0);

    for (;;) {  // plane head 0x402EEF60
        std::int32_t rows = desc[2];
        std::int64_t gate = -1;

        for (;;) {  // row loop head 0x402EEF68
            const ee::Reg128 a = {{ee::ld(src1)}};
            const ee::Reg128 b = {{ee::ld(src2)}};
            const ee::Reg128 pair = ee::pcpyld(b, a);
            const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
            const ee::Reg128 lo = ee::pextlb(z, row);
            --rows;
            src1 += static_cast<std::uint32_t>(stride);
            src2 += static_cast<std::uint32_t>(stride);
            ee::Reg128 sum = ee::paddh(lo, ee::lq(dst));
            const ee::Reg128 bias = ee::psrlh(ee::pcgth(sum, z), 15);
            sum = ee::psrlh(ee::paddh(sum, bias), 1);
            ee::sq(dst, sum);
            dst += static_cast<std::uint32_t>(dstStride);
            if (rows > 0)
                continue;

            src1 += 320;
            src2 += 320;
            rows = desc[3];
            const std::int64_t again = gate & static_cast<std::int64_t>(rows);
            gate = 0;
            if (again != 0)
                continue;
            break;
        }

        dst = static_cast<std::uint32_t>(desc[0]) + 128;
        src1 = static_cast<std::uint32_t>(desc[5]) + 64;
        src2 = static_cast<std::uint32_t>(desc[6]) + 64;
        if (plane == 0)
            return;
        plane = 0;
    }
}

// Exact port of ipuLumaHalfPelVAccum (RETAIL MANAGER 0x402FC320), unnamed FUN_402eeff0, 56 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuLumaHalfPelVAccum is hookable
// Luma, half-pel vertical, accumulate.  The two halves round DIFFERENTLY: the low quadword takes
// an unconditional +1 (0x402EF084/88) and the high quadword a PCGTH-gated +1 (0x402EF08C..94).
// That asymmetry is in the binary.
inline void ipuLumaHalfPelVAccum(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuLumaHalfPelVAccum, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    std::int32_t rows = desc[2];
    const ee::Reg128 one = ee::psrlh(ee::pnor(z, z), 15);

    const ee::Reg128 a0q = ee::lq(src1);
    const ee::Reg128 b0q = ee::lq(src2);
    const unsigned sa = ee::mtsab(static_cast<std::uint32_t>(desc[1]), 0);
    const ee::Reg128 row0 = ee::qfsrv(b0q, a0q, sa);
    const std::int32_t dstStride = stride * 2;
    ee::Reg128 prevLo = ee::pextlb(z, row0);
    std::int64_t gate = -1;
    bool skip = (rows == 0);
    ee::Reg128 prevHi = ee::pextub(z, row0);

    for (;;) {
        if (!skip) {
            for (;;) {  // row loop head 0x402EF034
                src1 += static_cast<std::uint32_t>(stride);
                src2 += static_cast<std::uint32_t>(stride);
                const ee::Reg128 a = ee::lq(src1);
                const ee::Reg128 b = ee::lq(src2);
                const ee::Reg128 row = ee::qfsrv(b, a, sa);
                const ee::Reg128 curLo = ee::pextlb(z, row);
                --rows;
                const ee::Reg128 curHi = ee::pextub(z, row);
                ee::Reg128 r0 = ee::paddh(prevLo, curLo);
                ee::Reg128 r1 = ee::paddh(prevHi, curHi);
                prevLo = curLo;
                prevHi = curHi;
                r0 = ee::psrlh(ee::paddh(r0, one), 1);
                r1 = ee::psrlh(ee::paddh(r1, one), 1);
                r0 = ee::paddh(r0, ee::lq(dst));
                r1 = ee::paddh(r1, ee::lq(dst + 16));
                r0 = ee::psrlh(ee::paddh(r0, one), 1);
                r1 = ee::psrlh(ee::paddh(r1, ee::psrlh(ee::pcgth(r1, z), 15)), 1);
                ee::sq(dst, r0);
                ee::sq(dst + 16, r1);
                dst += static_cast<std::uint32_t>(dstStride);
                if (rows > 0)
                    continue;
                break;
            }
        }
        skip = false;

        src1 += 128;  // tail 0x402EF0AC
        src2 += 128;
        rows = desc[3];
        const std::int64_t again = gate & static_cast<std::int64_t>(rows);
        gate = 0;
        if (again != 0)
            continue;
        return;
    }
}

// Exact port of ipuChromaHalfPelVAccum (RETAIL MANAGER 0x402FC400), unnamed FUN_402ef0d0, 58 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuChromaHalfPelVAccum is hookable
// Chroma, half-pel vertical, accumulate.
inline void ipuChromaHalfPelVAccum(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuChromaHalfPelVAccum, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const ee::Reg128 one = ee::psrlh(ee::pnor(z, z), 15);
    std::uint32_t state = 1;
    const std::int32_t dstStride = stride * 2;
    const unsigned sa = ee::mtsab(static_cast<std::uint32_t>(desc[1]), 0);

    ee::Reg128 prev = z;

    for (;;) {  // plane head 0x402EF0F8
        std::int32_t rows = desc[2];
        bool skip;
        {
            const ee::Reg128 a = {{ee::ld(src1)}};
            const ee::Reg128 b = {{ee::ld(src2)}};
            const ee::Reg128 pair = ee::pcpyld(b, a);
            const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
            state |= 0x8000u;
            skip = (rows == 0);
            prev = ee::pextlb(z, row);
        }

        for (;;) {
            if (!skip) {
                for (;;) {  // row loop head 0x402EF118
                    src1 += static_cast<std::uint32_t>(stride);
                    src2 += static_cast<std::uint32_t>(stride);
                    const ee::Reg128 a = {{ee::ld(src1)}};
                    const ee::Reg128 b = {{ee::ld(src2)}};
                    const ee::Reg128 pair = ee::pcpyld(b, a);
                    const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
                    const ee::Reg128 cur = ee::pextlb(z, row);
                    --rows;
                    ee::Reg128 sum = ee::paddh(cur, prev);
                    prev = cur;
                    sum = ee::psrlh(ee::paddh(sum, one), 1);
                    sum = ee::paddh(sum, ee::lq(dst));
                    sum = ee::psrlh(ee::paddh(sum, ee::psrlh(ee::pcgth(sum, z), 15)), 1);
                    ee::sq(dst, sum);
                    dst += static_cast<std::uint32_t>(dstStride);
                    if (rows > 0)
                        continue;
                    break;
                }
            }
            skip = false;

            const std::uint64_t mask = ee::psrah(ee::Reg128{{state}}, 15).ud[0];  // tail 0x402EF16C
            src1 += 320;
            rows = desc[3];
            src2 += 320;
            const std::uint64_t again = mask & static_cast<std::uint64_t>(static_cast<std::int64_t>(rows));
            state &= 0x7FFFu;
            if (again != 0)
                continue;
            break;
        }

        dst = static_cast<std::uint32_t>(desc[0]) + 128;
        src1 = static_cast<std::uint32_t>(desc[5]) + 64;
        src2 = static_cast<std::uint32_t>(desc[6]) + 64;
        const std::uint32_t nextPlane = state & 1u;
        state &= 0xFFFEu;
        if (nextPlane == 0)
            return;
    }
}

// Exact port of ipuLumaHalfPelHAccum (RETAIL MANAGER 0x402FC4E8), unnamed FUN_402ef1b8, 54 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuLumaHalfPelHAccum is hookable
// Luma, half-pel horizontal, accumulate.  Same low/high rounding asymmetry as 0x402EEFF0.
inline void ipuLumaHalfPelHAccum(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuLumaHalfPelHAccum, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const std::uint32_t shiftBytes = static_cast<std::uint32_t>(desc[1]);
    std::int32_t rows = desc[2];
    const ee::Reg128 one = ee::psrlh(ee::pnor(z, z), 15);
    const std::int32_t dstStride = stride * 2;
    std::int64_t gate = -1;

    for (;;) {  // row loop head 0x402EF1E4
        const ee::Reg128 a = ee::lq(src1);
        const ee::Reg128 b = ee::lq(src2);
        const unsigned sa = ee::mtsab(shiftBytes, 0);
        const ee::Reg128 row = ee::qfsrv(b, a, sa);
        ee::Reg128 next = ee::qfsrv(a, b, sa);
        ee::Reg128 lo = ee::pextlb(z, row);
        --rows;
        ee::Reg128 hi = ee::pextub(z, row);
        const unsigned sa1 = ee::mtsab(1, 0);
        next = ee::qfsrv(next, row, sa1);
        lo = ee::paddh(lo, ee::pextlb(z, next));
        hi = ee::paddh(hi, ee::pextub(z, next));
        ee::Reg128 r0 = ee::psrlh(ee::paddh(lo, one), 1);
        ee::Reg128 r1 = ee::psrlh(ee::paddh(hi, one), 1);
        r0 = ee::paddh(r0, ee::lq(dst));
        r1 = ee::paddh(r1, ee::lq(dst + 16));
        r0 = ee::psrlh(ee::paddh(r0, one), 1);
        r1 = ee::psrlh(ee::paddh(r1, ee::psrlh(ee::pcgth(r1, z), 15)), 1);
        ee::sq(dst, r0);
        ee::sq(dst + 16, r1);
        src1 += static_cast<std::uint32_t>(stride);
        src2 += static_cast<std::uint32_t>(stride);
        dst += static_cast<std::uint32_t>(dstStride);
        if (rows > 0)
            continue;

        src1 += 128;
        src2 += 128;
        rows = desc[3];
        const std::int64_t again = gate & static_cast<std::int64_t>(rows);
        gate = 0;
        if (again != 0)
            continue;
        return;
    }
}

// Exact port of ipuChromaHalfPelHAccum (RETAIL MANAGER 0x402FC5C0), unnamed FUN_402ef290, 52 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuChromaHalfPelHAccum is hookable
// Chroma, half-pel horizontal, accumulate.
inline void ipuChromaHalfPelHAccum(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuChromaHalfPelHAccum, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const std::uint32_t shiftBytes = static_cast<std::uint32_t>(desc[1]);
    const ee::Reg128 one = ee::psrlh(ee::pnor(z, z), 15);
    std::int64_t plane = -1;
    const std::int32_t dstStride = stride * 2;

    for (;;) {  // plane head 0x402EF2B8
        std::int32_t rows = desc[2];
        std::int64_t gate = -1;

        for (;;) {  // row loop head 0x402EF2C0
            const ee::Reg128 a = {{ee::ld(src1)}};
            const ee::Reg128 b = {{ee::ld(src2)}};
            const ee::Reg128 pair = ee::pcpyld(b, a);
            const unsigned sa = ee::mtsab(shiftBytes, 0);
            const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
            const ee::Reg128 lo = ee::pextlb(z, row);
            --rows;
            src1 += static_cast<std::uint32_t>(stride);
            src2 += static_cast<std::uint32_t>(stride);
            const unsigned sa1 = ee::mtsab(1, 0);
            const ee::Reg128 next = ee::qfsrv(z, row, sa1);
            ee::Reg128 sum = ee::paddh(lo, ee::pextlb(z, next));
            sum = ee::psrlh(ee::paddh(sum, one), 1);
            sum = ee::paddh(sum, ee::lq(dst));
            sum = ee::psrlh(ee::paddh(sum, ee::psrlh(ee::pcgth(sum, z), 15)), 1);
            ee::sq(dst, sum);
            dst += static_cast<std::uint32_t>(dstStride);
            if (rows > 0)
                continue;

            src1 += 320;
            src2 += 320;
            rows = desc[3];
            const std::int64_t again = gate & static_cast<std::int64_t>(rows);
            gate = 0;
            if (again != 0)
                continue;
            break;
        }

        dst = static_cast<std::uint32_t>(desc[0]) + 128;
        src1 = static_cast<std::uint32_t>(desc[5]) + 64;
        src2 = static_cast<std::uint32_t>(desc[6]) + 64;
        if (plane == 0)
            return;
        plane = 0;
    }
}

// Exact port of ipuLumaHalfPelBothAccum (RETAIL MANAGER 0x402FC690), unnamed FUN_402ef360, 72 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuLumaHalfPelBothAccum is hookable
inline void ipuLumaHalfPelBothAccum(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuLumaHalfPelBothAccum, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const std::uint32_t shiftBytes = static_cast<std::uint32_t>(desc[1]);
    std::int32_t rows = desc[2];
    ee::Reg128 bias = ee::psllh(ee::psrlh(ee::pnor(z, z), 15), 1);

    ee::Reg128 prevLo;
    ee::Reg128 prevHi;
    std::int64_t gate = -1;
    bool skip;
    {
        const ee::Reg128 a = ee::lq(src1);
        const ee::Reg128 b = ee::lq(src2);
        const unsigned sa = ee::mtsab(shiftBytes, 0);
        const ee::Reg128 row = ee::qfsrv(b, a, sa);
        ee::Reg128 next = ee::qfsrv(a, b, sa);
        prevLo = ee::pextlb(z, row);
        prevHi = ee::pextub(z, row);
        const unsigned sa1 = ee::mtsab(1, 0);
        next = ee::qfsrv(next, row, sa1);
        prevLo = ee::paddh(prevLo, ee::pextlb(z, next));
        skip = (rows == 0);
        prevHi = ee::paddh(prevHi, ee::pextub(z, next));
    }

    for (;;) {
        if (!skip) {
            for (;;) {  // row loop head 0x402EF3C4
                src1 += static_cast<std::uint32_t>(stride);
                src2 += static_cast<std::uint32_t>(stride);
                const ee::Reg128 a = ee::lq(src1);
                const ee::Reg128 b = ee::lq(src2);
                const unsigned sa = ee::mtsab(shiftBytes, 0);
                const ee::Reg128 row = ee::qfsrv(b, a, sa);
                ee::Reg128 next = ee::qfsrv(a, b, sa);
                ee::Reg128 curLo = ee::pextlb(z, row);
                --rows;
                ee::Reg128 curHi = ee::pextub(z, row);
                const unsigned sa1 = ee::mtsab(1, 0);
                next = ee::qfsrv(next, row, sa1);
                curLo = ee::paddh(curLo, ee::pextlb(z, next));
                curHi = ee::paddh(curHi, ee::pextub(z, next));
                ee::Reg128 r0 = ee::paddh(prevLo, curLo);
                ee::Reg128 r1 = ee::paddh(prevHi, curHi);
                prevLo = curLo;
                prevHi = curHi;
                r0 = ee::psrlh(ee::paddh(r0, bias), 2);
                r1 = ee::psrlh(ee::paddh(r1, bias), 2);
                r0 = ee::paddh(r0, ee::lq(dst));
                r1 = ee::paddh(r1, ee::lq(dst + 16));
                bias = ee::psrlh(ee::pnor(z, z), 15);  // 0x402EF434/38 -- see the banner
                r0 = ee::psrlh(ee::paddh(r0, bias), 1);
                r1 = ee::psrlh(ee::paddh(r1, bias), 1);
                ee::sq(dst, r0);
                ee::sq(dst + 16, r1);
                dst += static_cast<std::uint32_t>(stride * 2);
                if (rows > 0)
                    continue;
                break;
            }
        }
        skip = false;

        src1 += 128;  // tail 0x402EF460
        src2 += 128;
        rows = desc[3];
        const std::int64_t again = gate & static_cast<std::int64_t>(rows);
        gate = 0;
        if (again != 0)
            continue;
        return;
    }
}

// Exact port of ipuChromaHalfPelBothAccum (RETAIL MANAGER 0x402FC7B0), unnamed FUN_402ef480, 70 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuChromaHalfPelBothAccum is hookable
// Chroma, half-pel both axes, accumulate.  Like 0x402EEDA0 the prime advances src1 only.
// Bounded above by the unnamed DMA function at 0x402EF598.
inline void ipuChromaHalfPelBothAccum(const std::int32_t* desc) {
    AOM_MOD_HOOK(ipuChromaHalfPelBothAccum, desc);
    const ee::Reg128 z{};

    std::uint32_t dst = static_cast<std::uint32_t>(desc[0]);
    std::uint32_t src1 = static_cast<std::uint32_t>(desc[5]);
    std::uint32_t src2 = static_cast<std::uint32_t>(desc[6]);
    const std::int32_t stride = desc[4];
    const std::uint32_t shiftBytes = static_cast<std::uint32_t>(desc[1]);
    const ee::Reg128 two = ee::psllh(ee::psrlh(ee::pnor(z, z), 15), 1);
    std::uint32_t state = 1;

    ee::Reg128 prev = z;

    for (;;) {  // plane head 0x402EF4A8
        std::int32_t rows = desc[2];
        bool skip;
        {
            const ee::Reg128 a = {{ee::ld(src1)}};
            const ee::Reg128 b = {{ee::ld(src2)}};
            const ee::Reg128 pair = ee::pcpyld(b, a);
            const unsigned sa = ee::mtsab(shiftBytes, 0);
            const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
            const ee::Reg128 lo = ee::pextlb(z, row);
            src1 += static_cast<std::uint32_t>(stride);
            state |= 0x8000u;
            const unsigned sa1 = ee::mtsab(1, 0);
            const ee::Reg128 next = ee::qfsrv(z, row, sa1);
            skip = (rows == 0);
            prev = ee::paddh(lo, ee::pextlb(z, next));
        }

        for (;;) {
            if (!skip) {
                for (;;) {  // row loop head 0x402EF4E0
                    src2 += static_cast<std::uint32_t>(stride);
                    const ee::Reg128 a = {{ee::ld(src1)}};
                    const ee::Reg128 b = {{ee::ld(src2)}};
                    const ee::Reg128 pair = ee::pcpyld(b, a);
                    const unsigned sa = ee::mtsab(shiftBytes, 0);
                    const ee::Reg128 row = ee::qfsrv(pair, pair, sa);
                    const ee::Reg128 lo = ee::pextlb(z, row);
                    --rows;
                    src1 += static_cast<std::uint32_t>(stride);
                    const unsigned sa1 = ee::mtsab(1, 0);
                    const ee::Reg128 next = ee::qfsrv(z, row, sa1);
                    const ee::Reg128 cur = ee::paddh(lo, ee::pextlb(z, next));
                    ee::Reg128 sum = ee::paddh(cur, prev);
                    prev = cur;
                    sum = ee::psrlh(ee::paddh(sum, two), 2);
                    sum = ee::paddh(sum, ee::lq(dst));
                    sum = ee::psrlh(ee::paddh(sum, ee::psrlh(ee::pcgth(sum, z), 15)), 1);
                    ee::sq(dst, sum);
                    dst += static_cast<std::uint32_t>(stride * 2);
                    if (rows > 0)
                        continue;
                    break;
                }
            }
            skip = false;

            const std::uint64_t mask = ee::psrah(ee::Reg128{{state}}, 15).ud[0];  // tail 0x402EF54C
            src1 += 320;
            rows = desc[3];
            src2 += 320;
            const std::uint64_t again = mask & static_cast<std::uint64_t>(static_cast<std::int64_t>(rows));
            state &= 0x7FFFu;
            if (again != 0)
                continue;
            break;
        }

        dst = static_cast<std::uint32_t>(desc[0]) + 128;
        src1 = static_cast<std::uint32_t>(desc[5]) + 64;
        src2 = static_cast<std::uint32_t>(desc[6]) + 64;
        const std::uint32_t nextPlane = state & 1u;
        state &= 0xFFFEu;
        if (nextPlane == 0)
            return;
    }
}

}  // namespace manager

#pragma once
#include <cstdint>
#include <cstring>

#include "../../kernel/math/ee_intrinsics.h"

namespace manager {

inline void _sceMpegError(int32_t mpegCtx, int32_t message);

// The 16-byte table at MANAGER sect=10 rodata 0x4031AE20, read out of
// MANAGER_relocated2.bin (file offset 0x11AE20).  Copied to the 96-byte frame at sp+0..15
// by the four ldl/ldr + sdl/sdr pairs in the prologue, then indexed by t9 at 0x4013A624.
alignas(8) static const std::uint8_t mpegDemuxIndexTable[16] = {0x00, 0x10, 0x08, 0x18, 0x08, 0x18, 0x10, 0x20,
                                                                0x18, 0x28, 0x20, 0x30, 0x20, 0x30, 0x28, 0x38};

// Exact port of sceMpegDemuxPssMain (PREVIEW MANAGER 0x402E9658)
// Name invented: not in the binary
// UPGRADED: mods -- sceMpegDemuxPssMain is hookable
// 1898 of 1898 instructions.  The extent bound, the arity evidence, the two relocation pairs
// and the correction of this file's old `sceMpegDemuxPss` misattribution are all in the block
// at the top of this file.
inline std::int32_t sceMpegDemuxPssMain(std::uint8_t* a0_mpegCtx, std::uint8_t* a1_bitReader,
                                        std::uint8_t* a2_outHeader) {
    AOM_MOD_HOOK(sceMpegDemuxPssMain, a0_mpegCtx, a1_bitReader, a2_outHeader);
    // ---- R5900 GPRs.  64-bit, because the bit buffer at a3+0 is drained with dsrl32. ----
    std::uint64_t v0 = 0, v1 = 0;
    std::uint64_t a0 = 0, a1 = 0, a2 = 0, a3 = 0;
    std::uint64_t t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0;
    std::uint64_t s0 = 0, s1 = 0, s2 = 0, s3 = 0;
    std::uint64_t t8 = 0, t9 = 0;
    std::uint64_t ra = 0;  // only ever round-tripped through sp+80 by the prologue/epilogue

    static thread_local const std::uintptr_t s_frameStorage = ::kernel::ps2mem::createPartition(96, 0x10);
    std::uint8_t* const frameStorage = reinterpret_cast<std::uint8_t*>(s_frameStorage);
    std::memset(frameStorage, 0, 96);
    std::uint64_t sp = reinterpret_cast<std::uint64_t>(&frameStorage[0]) + 96;

    a0 = reinterpret_cast<std::uint64_t>(a0_mpegCtx);
    a1 = reinterpret_cast<std::uint64_t>(a1_bitReader);
    a2 = reinterpret_cast<std::uint64_t>(a2_outHeader);

    sp = sp - 96;  // host frame arithmetic at pointer width
    a3 = a1;
    ee::sd(sp + 64, s3);
    a1 = static_cast<std::uint64_t>(
        cell::manager::pssDemuxWork);  // TRUE hi16 is 0x4032, not the 0x4031 the image holds:
    ee::sd(sp + 80, ra);
    s3 = a0;
    ee::sd(sp + 48, s2);
    ee::sd(sp + 32, s1);
    ee::sd(sp + 16, s0);
    v0 = ee::lw(a3 + 8);
    v1 = ee::ld(a3);
    ee::sw(a2 + 40, v0);
    t1 = reinterpret_cast<std::uint64_t>(&mpegDemuxIndexTable[0]);
    v0 = ee::ldl(v0, t1 + 7);
    // 40139690: 6d220000  ldr v0,0(t1)
    v0 = ee::ldr(v0, t1);
    // 40139694: 6924000f  ldl a0,15(t1)
    a0 = ee::ldl(a0, t1 + 15);
    // 40139698: 6d240008  ldr a0,8(t1)
    a0 = ee::ldr(a0, t1 + 8);
    // 4013969c: b3a20007  sdl v0,7(sp)
    ee::sdl(sp + 7, v0);
    // 401396a0: b7a20000  sdr v0,0(sp)
    ee::sdr(sp, v0);
    // 401396a4: b3a4000f  sdl a0,15(sp)
    ee::sdl(sp + 15, a0);
    // 401396a8: b7a40008  sdr a0,8(sp)
    ee::sdr(sp + 8, a0);
    v1 = v1 << 24;
    v0 = ee::lw(a3 + 24);
    ee::sd(a3, v1);
    v0 = ee::addiu(v0, -24);
    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
    ee::sw(a3 + 24, v0);
    if (v1 != 0) {
        t1 = ee::lw(a3 + 32);
        t2 = ee::ld(a3 + 8);
        do {
            a1 = ee::lw(a3 + 20);
            v0 = 56;
            t0 = ee::lw(a3 + 24);
            v1 = ee::lbu(a1);
            v0 = ee::subu(v0, t0);
            a0 = ee::ld(a3);
            // 401396e8: 00431814  dsllv v1,v1,v0
            v1 = v1 << (v0 & 63);
            a1 = ee::addiu(a1, 1);
            a0 = a0 | v1;
            v0 = (a1 < t1) ? 1u : 0u;
            ee::sd(a3, a0);
            ee::sw(a3 + 20, a1);
            if (v0 == 0) {
                v0 = ee::lw(a3 + 28);
                ee::sw(a3 + 20, v0);
            }
            v0 = ee::addiu(t0, 8);
            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
            ee::sw(a3 + 24, v0);
        } while (v1 != 0);
        v0 = ee::ld(a3);
    } else {
        t2 = ee::ld(a3 + 8);
        v0 = ee::ld(a3);
    }
    a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(24));
    v1 = ee::lw(a3 + 24);
    t0 = v0 >> 56;
    ee::sd(a3 + 8, a1);
    v1 = ee::addiu(v1, -8);
    v0 = v0 << 8;
    ee::sd(a3, v0);
    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
    ee::sw(a3 + 24, v1);
    if (a0 != 0) {
        t1 = ee::lw(a3 + 32);
        t2 = a1;
        t3 = t0 << 32;
        do {
            a1 = ee::lw(a3 + 20);
            v0 = 56;
            t0 = ee::lw(a3 + 24);
            v1 = ee::lbu(a1);
            v0 = ee::subu(v0, t0);
            a0 = ee::ld(a3);
            // 40139778: 00431814  dsllv v1,v1,v0
            v1 = v1 << (v0 & 63);
            a1 = ee::addiu(a1, 1);
            a0 = a0 | v1;
            v0 = (a1 < t1) ? 1u : 0u;
            ee::sd(a3, a0);
            ee::sw(a3 + 20, a1);
            if (v0 == 0) {
                v0 = ee::lw(a3 + 28);
                ee::sw(a3 + 20, v0);
            }
            v0 = ee::addiu(t0, 8);
            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
            ee::sw(a3 + 24, v0);
        } while (v1 != 0);
        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(8));
    } else {
        t2 = a1;
        t3 = t0 << 32;
        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(8));
    }
    v1 = ee::lw(a3 + 24);
    ee::sd(a3 + 8, v0);
    ee::sd(a2, t3);
    v1 = ee::addiu(v1, -16);
    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
    ee::sw(a3 + 24, v1);
    v0 = ee::ld(a3);
    t3 = v0 >> 48;
    v0 = v0 << 16;
    ee::sd(a3, v0);
    if (a0 != 0) {
        t1 = ee::lw(a3 + 32);
        t2 = ee::ld(a3 + 8);
        do {
            a1 = ee::lw(a3 + 20);
            v0 = 56;
            t0 = ee::lw(a3 + 24);
            v1 = ee::lbu(a1);
            v0 = ee::subu(v0, t0);
            a0 = ee::ld(a3);
            // 40139810: 00431814  dsllv v1,v1,v0
            v1 = v1 << (v0 & 63);
            a1 = ee::addiu(a1, 1);
            a0 = a0 | v1;
            v0 = (a1 < t1) ? 1u : 0u;
            ee::sd(a3, a0);
            ee::sw(a3 + 20, a1);
            if (v0 == 0) {
                v0 = ee::lw(a3 + 28);
                ee::sw(a3 + 20, v0);
            }
            v0 = ee::addiu(t0, 8);
            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
            ee::sw(a3 + 24, v0);
        } while (v1 != 0);
        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(16));
    } else {
        t2 = ee::ld(a3 + 8);
        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(16));
    }
    v1 = ee::addiu(0, -1);
    ee::sd(a3 + 8, v0);
    a0 = 0xbc00u;
    a0 = a0 << 24;
    ee::sw(a2 + 8, t3);
    a1 = ee::ld(a2);
    ee::sd(a2 + 16, v1);
    t1 = a1;
    const bool taken_40139874 = (a1 == a0);
    ee::sd(a2 + 24, v1);
    // The seven ids that send a1 to L_4013b13c.
    const bool taken_4013b13c = !taken_40139874 && [&]() {
        v0 = 0xbe00u;
        v0 = v0 << 24;
        if (a1 == v0)
            return true;
        v0 = 0xbf00u;
        v0 = v0 << 24;
        if (a1 == v0)
            return true;
        v0 = 0xf000u;
        v0 = v0 << 24;
        if (a1 == v0)
            return true;
        v0 = 0xf100u;
        v0 = v0 << 24;
        if (a1 == v0)
            return true;
        v0 = 0xff00u;
        v0 = v0 << 24;
        if (a1 == v0)
            return true;
        v0 = 0xf200u;
        v0 = v0 << 24;
        if (a1 == v0)
            return true;
        v0 = 0xf800u;
        v0 = v0 << 24;
        return a1 == v0;
    }();
    // The result; L_4013b3e0 returns 1.
    v0 = [&]() -> std::uint64_t {
        if (!taken_40139874 && !taken_4013b13c) {
            v0 = ee::ld(a3);
            v1 = ee::lw(a3 + 24);
            v0 = v0 << 2;
            v1 = ee::addiu(v1, -2);
            ee::sd(a3, v0);
            a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
            ee::sw(a3 + 24, v1);
            if (a0 != 0) {
                t1 = ee::lw(a3 + 32);
                t2 = ee::ld(a3 + 8);
                do {
                    a1 = ee::lw(a3 + 20);
                    v0 = 56;
                    t0 = ee::lw(a3 + 24);
                    v1 = ee::lbu(a1);
                    v0 = ee::subu(v0, t0);
                    a0 = ee::ld(a3);
                    // 40139930: 00431814  dsllv v1,v1,v0
                    v1 = v1 << (v0 & 63);
                    a1 = ee::addiu(a1, 1);
                    a0 = a0 | v1;
                    v0 = (a1 < t1) ? 1u : 0u;
                    ee::sd(a3, a0);
                    ee::sw(a3 + 20, a1);
                    if (v0 == 0) {
                        v0 = ee::lw(a3 + 28);
                        ee::sw(a3 + 20, v0);
                    }
                    v0 = ee::addiu(t0, 8);
                    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v0);
                } while (v1 != 0);
                v0 = ee::ld(a3);
            } else {
                t2 = ee::ld(a3 + 8);
                v0 = ee::ld(a3);
            }
            a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(2));
            v1 = ee::lw(a3 + 24);
            t3 = v0 >> 62;
            ee::sd(a3 + 8, a1);
            v1 = ee::addiu(v1, -2);
            v0 = v0 << 2;
            ee::sd(a3, v0);
            a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
            ee::sw(a3 + 24, v1);
            if (a0 != 0) {
                t1 = ee::lw(a3 + 32);
                t2 = a1;
                do {
                    a1 = ee::lw(a3 + 20);
                    v0 = 56;
                    t0 = ee::lw(a3 + 24);
                    v1 = ee::lbu(a1);
                    v0 = ee::subu(v0, t0);
                    a0 = ee::ld(a3);
                    // 401399c0: 00431814  dsllv v1,v1,v0
                    v1 = v1 << (v0 & 63);
                    a1 = ee::addiu(a1, 1);
                    a0 = a0 | v1;
                    v0 = (a1 < t1) ? 1u : 0u;
                    ee::sd(a3, a0);
                    ee::sw(a3 + 20, a1);
                    if (v0 == 0) {
                        v0 = ee::lw(a3 + 28);
                        ee::sw(a3 + 20, v0);
                    }
                    v0 = ee::addiu(t0, 8);
                    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v0);
                } while (v1 != 0);
                ee::sw(a2 + 12, t3);
            } else {
                t2 = a1;
                ee::sw(a2 + 12, t3);
            }
            a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(2));
            v0 = ee::ld(a3);
            v1 = ee::lw(a3 + 24);
            v0 = v0 << 4;
            ee::sd(a3 + 8, a1);
            v1 = ee::addiu(v1, -4);
            ee::sd(a3, v0);
            a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
            ee::sw(a3 + 24, v1);
            if (a0 != 0) {
                t1 = ee::lw(a3 + 32);
                t2 = a1;
                do {
                    a1 = ee::lw(a3 + 20);
                    v0 = 56;
                    t0 = ee::lw(a3 + 24);
                    v1 = ee::lbu(a1);
                    v0 = ee::subu(v0, t0);
                    a0 = ee::ld(a3);
                    // 40139a50: 00431814  dsllv v1,v1,v0
                    v1 = v1 << (v0 & 63);
                    a1 = ee::addiu(a1, 1);
                    a0 = a0 | v1;
                    v0 = (a1 < t1) ? 1u : 0u;
                    ee::sd(a3, a0);
                    ee::sw(a3 + 20, a1);
                    if (v0 == 0) {
                        v0 = ee::lw(a3 + 28);
                        ee::sw(a3 + 20, v0);
                    }
                    v0 = ee::addiu(t0, 8);
                    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v0);
                } while (v1 != 0);
                v0 = ee::ld(a3);
            } else {
                t2 = a1;
                v0 = ee::ld(a3);
            }
            a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(4));
            v1 = ee::lw(a3 + 24);
            t7 = v0 >> 62;
            ee::sd(a3 + 8, a1);
            v1 = ee::addiu(v1, -2);
            v0 = v0 << 2;
            ee::sd(a3, v0);
            a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
            ee::sw(a3 + 24, v1);
            if (a0 != 0) {
                t1 = ee::lw(a3 + 32);
                t2 = a1;
                t3 = t7 & 0x0002u;
                do {
                    a1 = ee::lw(a3 + 20);
                    v0 = 56;
                    t0 = ee::lw(a3 + 24);
                    v1 = ee::lbu(a1);
                    v0 = ee::subu(v0, t0);
                    a0 = ee::ld(a3);
                    // 40139ae0: 00431814  dsllv v1,v1,v0
                    v1 = v1 << (v0 & 63);
                    a1 = ee::addiu(a1, 1);
                    a0 = a0 | v1;
                    v0 = (a1 < t1) ? 1u : 0u;
                    ee::sd(a3, a0);
                    ee::sw(a3 + 20, a1);
                    if (v0 == 0) {
                        v0 = ee::lw(a3 + 28);
                        ee::sw(a3 + 20, v0);
                    }
                    v0 = ee::addiu(t0, 8);
                    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v0);
                } while (v1 != 0);
                v0 = ee::ld(a3);
            } else {
                t2 = a1;
                t3 = t7 & 0x0002u;
                v0 = ee::ld(a3);
            }
            a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(2));
            v1 = ee::lw(a3 + 24);
            s0 = v0 >> 63;
            ee::sd(a3 + 8, a1);
            v1 = ee::addiu(v1, -1);
            v0 = v0 << 1;
            ee::sd(a3, v0);
            a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
            ee::sw(a3 + 24, v1);
            if (a0 != 0) {
                t1 = ee::lw(a3 + 32);
                t2 = a1;
                do {
                    a1 = ee::lw(a3 + 20);
                    v0 = 56;
                    t0 = ee::lw(a3 + 24);
                    v1 = ee::lbu(a1);
                    v0 = ee::subu(v0, t0);
                    a0 = ee::ld(a3);
                    // 40139b70: 00431814  dsllv v1,v1,v0
                    v1 = v1 << (v0 & 63);
                    a1 = ee::addiu(a1, 1);
                    a0 = a0 | v1;
                    v0 = (a1 < t1) ? 1u : 0u;
                    ee::sd(a3, a0);
                    ee::sw(a3 + 20, a1);
                    if (v0 == 0) {
                        v0 = ee::lw(a3 + 28);
                        ee::sw(a3 + 20, v0);
                    }
                    v0 = ee::addiu(t0, 8);
                    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v0);
                } while (v1 != 0);
                v0 = ee::ld(a3);
            } else {
                t2 = a1;
                v0 = ee::ld(a3);
            }
            a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
            v1 = ee::lw(a3 + 24);
            t9 = v0 >> 60;
            ee::sd(a3 + 8, a1);
            v1 = ee::addiu(v1, -4);
            v0 = v0 << 4;
            ee::sd(a3, v0);
            a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
            ee::sw(a3 + 24, v1);
            if (a0 != 0) {
                t1 = ee::lw(a3 + 32);
                t2 = a1;
                do {
                    a1 = ee::lw(a3 + 20);
                    v0 = 56;
                    t0 = ee::lw(a3 + 24);
                    v1 = ee::lbu(a1);
                    v0 = ee::subu(v0, t0);
                    a0 = ee::ld(a3);
                    // 40139c00: 00431814  dsllv v1,v1,v0
                    v1 = v1 << (v0 & 63);
                    a1 = ee::addiu(a1, 1);
                    a0 = a0 | v1;
                    v0 = (a1 < t1) ? 1u : 0u;
                    ee::sd(a3, a0);
                    ee::sw(a3 + 20, a1);
                    if (v0 == 0) {
                        v0 = ee::lw(a3 + 28);
                        ee::sw(a3 + 20, v0);
                    }
                    v0 = ee::addiu(t0, 8);
                    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v0);
                } while (v1 != 0);
                v0 = ee::ld(a3);
            } else {
                t2 = a1;
                v0 = ee::ld(a3);
            }
            a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(4));
            v1 = ee::lw(a3 + 24);
            s1 = v0 >> 63;
            ee::sd(a3 + 8, a1);
            v1 = ee::addiu(v1, -1);
            v0 = v0 << 1;
            ee::sd(a3, v0);
            a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
            ee::sw(a3 + 24, v1);
            if (a0 != 0) {
                t1 = ee::lw(a3 + 32);
                t2 = a1;
                do {
                    a1 = ee::lw(a3 + 20);
                    v0 = 56;
                    t0 = ee::lw(a3 + 24);
                    v1 = ee::lbu(a1);
                    v0 = ee::subu(v0, t0);
                    a0 = ee::ld(a3);
                    // 40139c90: 00431814  dsllv v1,v1,v0
                    v1 = v1 << (v0 & 63);
                    a1 = ee::addiu(a1, 1);
                    a0 = a0 | v1;
                    v0 = (a1 < t1) ? 1u : 0u;
                    ee::sd(a3, a0);
                    ee::sw(a3 + 20, a1);
                    if (v0 == 0) {
                        v0 = ee::lw(a3 + 28);
                        ee::sw(a3 + 20, v0);
                    }
                    v0 = ee::addiu(t0, 8);
                    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v0);
                } while (v1 != 0);
                v0 = ee::ld(a3);
            } else {
                t2 = a1;
                v0 = ee::ld(a3);
            }
            a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
            v1 = ee::lw(a3 + 24);
            s2 = v0 >> 56;
            ee::sd(a3 + 8, a1);
            v1 = ee::addiu(v1, -8);
            v0 = v0 << 8;
            ee::sd(a3, v0);
            a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
            ee::sw(a3 + 24, v1);
            if (a0 != 0) {
                t1 = ee::lw(a3 + 32);
                t2 = a1;
                do {
                    a1 = ee::lw(a3 + 20);
                    v0 = 56;
                    t0 = ee::lw(a3 + 24);
                    v1 = ee::lbu(a1);
                    v0 = ee::subu(v0, t0);
                    a0 = ee::ld(a3);
                    // 40139d20: 00431814  dsllv v1,v1,v0
                    v1 = v1 << (v0 & 63);
                    a1 = ee::addiu(a1, 1);
                    a0 = a0 | v1;
                    v0 = (a1 < t1) ? 1u : 0u;
                    ee::sd(a3, a0);
                    ee::sw(a3 + 20, a1);
                    if (v0 == 0) {
                        v0 = ee::lw(a3 + 28);
                        ee::sw(a3 + 20, v0);
                    }
                    v0 = ee::addiu(t0, 8);
                    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v0);
                } while (v1 != 0);
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(8));
            } else {
                t2 = a1;
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(8));
            }
            t8 = a1 << 32;
            t8 = static_cast<std::uint64_t>(static_cast<std::int64_t>(t8) >> 32);
            ee::sd(a3 + 8, a1);
            if (t3 != 0) {
                v0 = ee::ld(a3);
                v1 = ee::lw(a3 + 24);
                v0 = v0 << 4;
                v1 = ee::addiu(v1, -4);
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = a1;
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 40139db8: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = ee::ld(a3);
                } else {
                    t2 = a1;
                    v0 = ee::ld(a3);
                }
                t0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(4));
                v1 = ee::lw(a3 + 24);
                a1 = v0 >> 61;
                ee::sd(a3 + 8, t0);
                v1 = ee::addiu(v1, -3);
                v0 = v0 << 3;
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = t0;
                    t5 = ee::srl(a1, 2);
                    t4 = ee::sll(a1, 30);
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 40139e50: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = ee::ld(a3);
                } else {
                    t2 = t0;
                    t5 = ee::srl(a1, 2);
                    t4 = ee::sll(a1, 30);
                    v0 = ee::ld(a3);
                }
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(3));
                v1 = ee::lw(a3 + 24);
                v0 = v0 << 1;
                ee::sd(a3 + 8, a1);
                v1 = ee::addiu(v1, -1);
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = a1;
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 40139ee0: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = ee::ld(a3);
                } else {
                    t2 = a1;
                    v0 = ee::ld(a3);
                }
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                v1 = ee::lw(a3 + 24);
                t0 = v0 >> 49;
                ee::sd(a3 + 8, a1);
                v1 = ee::addiu(v1, -15);
                v0 = v0 << 15;
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = a1;
                    t3 = ee::sll(t0, 15);
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 40139f70: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = ee::ld(a3);
                } else {
                    t2 = a1;
                    t3 = ee::sll(t0, 15);
                    v0 = ee::ld(a3);
                }
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(15));
                v1 = ee::lw(a3 + 24);
                v0 = v0 << 1;
                ee::sd(a3 + 8, a1);
                v1 = ee::addiu(v1, -1);
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = a1;
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013a000: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = ee::ld(a3);
                } else {
                    t2 = a1;
                    v0 = ee::ld(a3);
                }
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                v1 = ee::lw(a3 + 24);
                t6 = v0 >> 49;
                ee::sd(a3 + 8, a1);
                v1 = ee::addiu(v1, -15);
                v0 = v0 << 15;
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = a1;
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013a090: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = ee::ld(a3);
                } else {
                    t2 = a1;
                    v0 = ee::ld(a3);
                }
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(15));
                v1 = ee::lw(a3 + 24);
                v0 = v0 << 1;
                ee::sd(a3 + 8, a1);
                v1 = ee::addiu(v1, -1);
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = a1;
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013a118: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = t4 | t3;
                } else {
                    t2 = a1;
                    v0 = t4 | t3;
                }
                a0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                v0 = v0 | t6;
                v1 = t5 << 32;
                v0 = v0 << 32;
                ee::sd(a3 + 8, a0);
                v0 = v0 >> 32;
                v1 = v1 | v0;
                ee::sd(a2 + 16, v1);
            }
            v0 = 3;
            {
                const bool taken_4013a180 = (t7 != v0);
                v0 = 1;
                if (!taken_4013a180) {
                    v0 = ee::ld(a3);
                    v1 = ee::lw(a3 + 24);
                    v0 = v0 << 4;
                    v1 = ee::addiu(v1, -4);
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = ee::ld(a3 + 8);
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013a1c8: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = ee::ld(a3);
                    } else {
                        t2 = ee::ld(a3 + 8);
                        v0 = ee::ld(a3);
                    }
                    t0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(4));
                    v1 = ee::lw(a3 + 24);
                    a1 = v0 >> 61;
                    ee::sd(a3 + 8, t0);
                    v1 = ee::addiu(v1, -3);
                    v0 = v0 << 3;
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = t0;
                        t5 = ee::srl(a1, 2);
                        t4 = ee::sll(a1, 30);
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013a260: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = ee::ld(a3);
                    } else {
                        t2 = t0;
                        t5 = ee::srl(a1, 2);
                        t4 = ee::sll(a1, 30);
                        v0 = ee::ld(a3);
                    }
                    a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(3));
                    v1 = ee::lw(a3 + 24);
                    v0 = v0 << 1;
                    ee::sd(a3 + 8, a1);
                    v1 = ee::addiu(v1, -1);
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = a1;
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013a2f0: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = ee::ld(a3);
                    } else {
                        t2 = a1;
                        v0 = ee::ld(a3);
                    }
                    a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                    v1 = ee::lw(a3 + 24);
                    t0 = v0 >> 49;
                    ee::sd(a3 + 8, a1);
                    v1 = ee::addiu(v1, -15);
                    v0 = v0 << 15;
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = a1;
                        t3 = ee::sll(t0, 15);
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013a380: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = ee::ld(a3);
                    } else {
                        t2 = a1;
                        t3 = ee::sll(t0, 15);
                        v0 = ee::ld(a3);
                    }
                    a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(15));
                    v1 = ee::lw(a3 + 24);
                    v0 = v0 << 1;
                    ee::sd(a3 + 8, a1);
                    v1 = ee::addiu(v1, -1);
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = a1;
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013a410: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = ee::ld(a3);
                    } else {
                        t2 = a1;
                        v0 = ee::ld(a3);
                    }
                    a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                    v1 = ee::lw(a3 + 24);
                    t6 = v0 >> 49;
                    ee::sd(a3 + 8, a1);
                    v1 = ee::addiu(v1, -15);
                    v0 = v0 << 15;
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = a1;
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013a4a0: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = ee::ld(a3);
                    } else {
                        t2 = a1;
                        v0 = ee::ld(a3);
                    }
                    a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(15));
                    v1 = ee::lw(a3 + 24);
                    v0 = v0 << 1;
                    ee::sd(a3 + 8, a1);
                    v1 = ee::addiu(v1, -1);
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = a1;
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013a528: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = t4 | t3;
                    } else {
                        t2 = a1;
                        v0 = t4 | t3;
                    }
                    a0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                    v0 = v0 | t6;
                    v1 = t5 << 32;
                    v0 = v0 << 32;
                    ee::sd(a3 + 8, a0);
                    v0 = v0 >> 32;
                    v1 = v1 | v0;
                    ee::sd(a2 + 24, v1);
                    v0 = 1;
                }
            }
            if (s0 == v0) {
                v0 = ee::ld(a3);
                v1 = ee::lw(a3 + 24);
                v0 = v0 << 48;
                v1 = ee::addiu(v1, -48);
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = ee::ld(a3 + 8);
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013a5d8: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(48));
                } else {
                    t2 = ee::ld(a3 + 8);
                    v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(48));
                }
                ee::sd(a3 + 8, v0);
            }
            a0 = sp + t9;  // host frame address at pointer width (PS2 sp is 32-bit,
                           // so the ISA truncation is a no-op there)
            if (t9 != 0) {
                v1 = ee::ld(a3);
                a1 = ee::lbu(a0);
                v0 = ee::lw(a3 + 24);
                // 4013a634: 00a31814  dsllv v1,v1,a1
                v1 = v1 << (a1 & 63);
                v0 = ee::subu(v0, a1);
                ee::sd(a3, v1);
                a0 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v0);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t3 = a1;
                    t2 = ee::ld(a3 + 8);
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013a670: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = t2 + t3;
                } else {
                    t2 = ee::ld(a3 + 8);
                    t3 = a1;
                    v0 = t2 + t3;
                }
                ee::sd(a3 + 8, v0);
            }
            v0 = 1;
            t6 = t8;
            if (s1 == v0) {
                v0 = ee::ld(a3);
                v1 = ee::lw(a3 + 24);
                t3 = v0 >> 63;
                v1 = ee::addiu(v1, -1);
                v0 = v0 << 1;
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = ee::ld(a3 + 8);
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013a710: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = ee::ld(a3);
                } else {
                    t2 = ee::ld(a3 + 8);
                    v0 = ee::ld(a3);
                }
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                v1 = ee::lw(a3 + 24);
                t6 = v0 >> 63;
                ee::sd(a3 + 8, a1);
                v1 = ee::addiu(v1, -1);
                v0 = v0 << 1;
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = a1;
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013a7a0: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = ee::ld(a3);
                } else {
                    t2 = a1;
                    v0 = ee::ld(a3);
                }
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                v1 = ee::lw(a3 + 24);
                t5 = v0 >> 63;
                ee::sd(a3 + 8, a1);
                v1 = ee::addiu(v1, -1);
                v0 = v0 << 1;
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = a1;
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013a830: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = ee::ld(a3);
                } else {
                    t2 = a1;
                    v0 = ee::ld(a3);
                }
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                v1 = ee::lw(a3 + 24);
                t7 = v0 >> 63;
                ee::sd(a3 + 8, a1);
                v1 = ee::addiu(v1, -1);
                v0 = v0 << 1;
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = a1;
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013a8c0: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = ee::ld(a3);
                } else {
                    t2 = a1;
                    v0 = ee::ld(a3);
                }
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                v1 = ee::lw(a3 + 24);
                v0 = v0 << 3;
                ee::sd(a3 + 8, a1);
                v1 = ee::addiu(v1, -3);
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = a1;
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013a948: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = ee::ld(a3);
                } else {
                    t2 = a1;
                    v0 = ee::ld(a3);
                }
                a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(3));
                v1 = ee::lw(a3 + 24);
                t4 = v0 >> 63;
                ee::sd(a3 + 8, a1);
                v1 = ee::addiu(v1, -1);
                v0 = v0 << 1;
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t2 = a1;
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013a9d8: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                } else {
                    t2 = a1;
                    a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                }
                v0 = 1;
                ee::sd(a3 + 8, a1);
                if (t3 == v0) {
                    v0 = ee::ld(a3);
                    v1 = ee::lw(a3 + 24);
                    v0 = v0 << 48;
                    v1 = ee::addiu(v1, -48);
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = a1;
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013aa68: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = ee::ld(a3);
                    } else {
                        t2 = a1;
                        v0 = ee::ld(a3);
                    }
                    a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(48));
                    v1 = ee::lw(a3 + 24);
                    v0 = v0 << 48;
                    ee::sd(a3 + 8, a1);
                    v1 = ee::addiu(v1, -48);
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = a1;
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013aaf0: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = ee::ld(a3);
                    } else {
                        t2 = a1;
                        v0 = ee::ld(a3);
                    }
                    a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(48));
                    v1 = ee::lw(a3 + 24);
                    v0 = v0 << 32;
                    ee::sd(a3 + 8, a1);
                    v1 = ee::addiu(v1, -32);
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = a1;
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013ab78: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(32));
                    } else {
                        t2 = a1;
                        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(32));
                    }
                    ee::sd(a3 + 8, v0);
                    v0 = 1;
                }
                {
                    const bool taken_4013abc4 = (t6 != v0);
                    a1 = static_cast<std::uint64_t>(
                        cell::manager::pssDemuxWork);  // TRUE hi16 is 0x4032, not the 0x4031 the image holds:
                    // MANAGER.XFF 0x402eabc8 R_MIPS_HI16 / 0x402eabd4 R_MIPS_LO16, sym_idx=4 sect=10 symBase=0x40314740
                    // -> truetarget 0x4031AE30.  MANAGER_relocated2.bin applies the +1 carry from the
                    // ORIGINAL LO16 addend sign bit, so the image value is 0x10000 LOW here.
                    if (!taken_4013abc4) {
                        a0 = s3;
                        a1 = ee::addiu(a1, -20944);
                        _sceMpegError(static_cast<std::int32_t>(a0), static_cast<std::int32_t>(a1));
                        return 0;
                    }
                }
                t6 = t8;
                if (t5 == v0) {
                    v0 = ee::ld(a3);
                    v1 = ee::lw(a3 + 24);
                    v0 = v0 << 16;
                    v1 = ee::addiu(v1, -16);
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t6 = t8;
                        t2 = ee::ld(a3 + 8);
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013ac30: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(16));
                    } else {
                        t2 = ee::ld(a3 + 8);
                        t6 = t8;
                        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(16));
                    }
                    ee::sd(a3 + 8, v0);
                }
                v0 = 1;
                if (t7 == v0) {
                    v0 = ee::ld(a3);
                    v1 = ee::lw(a3 + 24);
                    v0 = v0 << 16;
                    v1 = ee::addiu(v1, -16);
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = ee::ld(a3 + 8);
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013acc8: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(16));
                    } else {
                        t2 = ee::ld(a3 + 8);
                        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(16));
                    }
                    ee::sd(a3 + 8, v0);
                    v0 = 1;
                }
                if (t4 == v0) {
                    v0 = ee::ld(a3);
                    v1 = ee::lw(a3 + 24);
                    v0 = v0 << 1;
                    v1 = ee::addiu(v1, -1);
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = ee::ld(a3 + 8);
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013ad60: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = ee::ld(a3);
                    } else {
                        t2 = ee::ld(a3 + 8);
                        v0 = ee::ld(a3);
                    }
                    a1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(1));
                    v1 = ee::lw(a3 + 24);
                    t4 = v0 >> 57;
                    ee::sd(a3 + 8, a1);
                    v1 = ee::addiu(v1, -7);
                    v0 = v0 << 7;
                    ee::sd(a3, v0);
                    a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v1);
                    if (a0 != 0) {
                        t1 = ee::lw(a3 + 32);
                        t2 = a1;
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013adf0: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(7));
                    } else {
                        t2 = a1;
                        v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(7));
                    }
                    a1 = 0;
                    ee::sd(a3 + 8, v0);
                    if (t4 != 0) {
                        t5 = 56;
                        do {
                            v0 = ee::ld(a3);
                            v1 = ee::lw(a3 + 24);
                            v0 = v0 << 8;
                            v1 = ee::addiu(v1, -8);
                            ee::sd(a3, v0);
                            a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v1);
                            if (a0 != 0) {
                                t1 = ee::lw(a3 + 32);
                                t3 = ee::addiu(a1, 1);
                                t2 = ee::ld(a3 + 8);
                                do {
                                    v1 = ee::lw(a3 + 20);
                                    t0 = ee::lw(a3 + 24);
                                    a0 = ee::lbu(v1);
                                    a1 = ee::ld(a3);
                                    v0 = ee::subu(t5, t0);
                                    // 4013ae8c: 00442014  dsllv a0,a0,v0
                                    a0 = a0 << (v0 & 63);
                                    v1 = ee::addiu(v1, 1);
                                    a1 = a1 | a0;
                                    v0 = (v1 < t1) ? 1u : 0u;
                                    ee::sd(a3, a1);
                                    ee::sw(a3 + 20, v1);
                                    if (v0 == 0) {
                                        v0 = ee::lw(a3 + 28);
                                        ee::sw(a3 + 20, v0);
                                    }
                                    v0 = ee::addiu(t0, 8);
                                    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                                    ee::sw(a3 + 24, v0);
                                } while (v1 != 0);
                                v1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(8));
                            } else {
                                t2 = ee::ld(a3 + 8);
                                t3 = ee::addiu(a1, 1);
                                v1 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(8));
                            }
                            a1 = t3;
                            v0 = (a1 < t4) ? 1u : 0u;
                            ee::sd(a3 + 8, v1);
                        } while (v0 != 0);
                    }
                }
            }
            t2 = ee::ld(a3 + 8);
            v0 = t2 - t6;
            v0 = v0 << 29;
            v0 = static_cast<std::uint64_t>(static_cast<std::int64_t>(v0) >> 32);
            v0 = ee::subu(s2, v0);
            {
                const bool taken_4013af00 = (v0 == 0);
                v0 = ee::sll(v0, 3);
                if (!taken_4013af00) {
                    a0 = ee::lw(a3 + 16);
                    v1 = v0 + t2;
                    t1 = ee::lw(a3 + 32);
                    v0 = v1 << 29;
                    v0 = static_cast<std::uint64_t>(static_cast<std::int64_t>(v0) >> 32);
                    ee::sd(a3, 0);
                    a0 = ee::addu(a0, v0);
                    ee::sw(a3 + 24, 0);
                    v0 = (a0 < t1) ? 1u : 0u;
                    ee::sd(a3 + 8, v1);
                    ee::sw(a3 + 20, a0);
                    if (v0 == 0) {
                        v0 = ee::lw(a3 + 36);
                        v0 = ee::subu(a0, v0);
                        ee::sw(a3 + 20, v0);
                    }
                    v0 = ee::lw(a3 + 24);
                    a0 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                    t2 = ee::ld(a3 + 8);
                    if (a0 != 0) {
                        do {
                            a1 = ee::lw(a3 + 20);
                            v0 = 56;
                            t0 = ee::lw(a3 + 24);
                            v1 = ee::lbu(a1);
                            v0 = ee::subu(v0, t0);
                            a0 = ee::ld(a3);
                            // 4013af70: 00431814  dsllv v1,v1,v0
                            v1 = v1 << (v0 & 63);
                            a1 = ee::addiu(a1, 1);
                            a0 = a0 | v1;
                            v0 = (a1 < t1) ? 1u : 0u;
                            ee::sd(a3, a0);
                            ee::sw(a3 + 20, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(a3 + 28);
                                ee::sw(a3 + 20, v0);
                            }
                            v0 = ee::addiu(t0, 8);
                            v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                            ee::sw(a3 + 24, v0);
                        } while (v1 != 0);
                        ee::sd(a3 + 8, t2);
                    } else {
                        ee::sd(a3 + 8, t2);
                    }
                }
            }
            v0 = ee::lw(a2 + 8);
            a0 = 0xbd00u;
            a0 = a0 << 24;
            v1 = ee::ld(a2);
            t0 = ee::subu(v0, s2);
            a1 = ee::addiu(t0, -3);
            ee::sw(a2 + 36, a1);
            v0 = ee::lw(a3 + 8);
            ee::sw(a2 + 32, v0);
            if (v1 == a0) {
                v0 = ee::ld(a3);
                v1 = ee::lw(a3 + 24);
                a1 = static_cast<std::uint64_t>(static_cast<std::int64_t>(v0) >> 32);
                v1 = ee::addiu(v1, -32);
                v0 = v0 << 32;
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t4 = a1 << 32;
                    t2 = ee::ld(a3 + 8);
                    t3 = ee::addiu(t0, -7);
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013b028: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(32));
                } else {
                    t2 = ee::ld(a3 + 8);
                    t4 = a1 << 32;
                    t3 = ee::addiu(t0, -7);
                    v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(32));
                }
                v1 = t4 >> 32;
                ee::sd(a3 + 8, v0);
                a1 = t3;
                v0 = ee::ld(a2);
                v0 = v0 | v1;
                ee::sd(a2, v0);
            }
            {
                const bool taken_4013b08c = (a1 == 0);
                v0 = ee::sll(a1, 3);
                if (taken_4013b08c)
                    return 1;
            }
            v1 = ee::ld(a3 + 8);
            a0 = ee::lw(a3 + 16);
            v1 = v0 + v1;
            t1 = ee::lw(a3 + 32);
            v0 = v1 << 29;
            v0 = static_cast<std::uint64_t>(static_cast<std::int64_t>(v0) >> 32);
            ee::sd(a3, 0);
            a0 = ee::addu(a0, v0);
            t0 = t1;
            ee::sw(a3 + 24, 0);
            v0 = (a0 < t0) ? 1u : 0u;
            ee::sd(a3 + 8, v1);
            ee::sw(a3 + 20, a0);
            if (v0 == 0) {
                v0 = ee::lw(a3 + 36);
                v0 = ee::subu(a0, v0);
                ee::sw(a3 + 20, v0);
            }
            v0 = ee::lw(a3 + 24);
            a0 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
            const bool taken_4013b0e0 = (a0 == 0);
            t2 = ee::ld(a3 + 8);
            if (!taken_4013b0e0) {
                do {
                    a1 = ee::lw(a3 + 20);
                    v0 = 56;
                    a2 = ee::lw(a3 + 24);
                    v1 = ee::lbu(a1);
                    v0 = ee::subu(v0, a2);
                    a0 = ee::ld(a3);
                    // 4013b100: 00431814  dsllv v1,v1,v0
                    v1 = v1 << (v0 & 63);
                    a1 = ee::addiu(a1, 1);
                    a0 = a0 | v1;
                    v0 = (a1 < t0) ? 1u : 0u;
                    ee::sd(a3, a0);
                    ee::sw(a3 + 20, a1);
                    if (v0 == 0) {
                        v0 = ee::lw(a3 + 28);
                        ee::sw(a3 + 20, v0);
                    }
                    v0 = ee::addiu(a2, 8);
                    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v0);
                } while (v1 != 0);
            }
            ee::sd(a3 + 8, t2);  // L_4013b3dc
            return 1;
        }
        // L_4013b13c: the 0xbf.. arm skips L_4013b1ac's reload of the same value.
        bool skip_4013b1ac = false;
        bool taken_4013b31c = false;
        if (taken_4013b13c) {
            v0 = 0xbc00u;
            v0 = v0 << 24;
            if (t1 != v0) {
                v0 = 0xbf00u;
                v0 = v0 << 24;
                skip_4013b1ac = (a1 == v0);
                if (!skip_4013b1ac) {
                    v0 = 0xf000u;
                    v0 = v0 << 24;
                    if (a1 != v0) {
                        v0 = 0xf100u;
                        v0 = v0 << 24;
                        if (a1 != v0) {
                            v0 = 0xff00u;
                            v0 = v0 << 24;
                            if (a1 != v0) {
                                v0 = 0xf200u;
                                v0 = v0 << 24;
                                if (a1 != v0) {
                                    v0 = 0xf800u;
                                    v0 = v0 << 24;
                                    taken_4013b31c = (a1 != v0);
                                }
                            }
                        }
                    }
                }
            }
        }
        if (!taken_4013b31c) {
            if (!skip_4013b1ac) {
                v0 = 0xbf00u;  // L_4013b1ac
                v0 = v0 << 24;
            }
            t0 = ee::lw(a2 + 8);
            if (t1 == v0) {
                v0 = ee::ld(a3);
                v1 = ee::lw(a3 + 24);
                a1 = static_cast<std::uint64_t>(static_cast<std::int64_t>(v0) >> 32);
                v1 = ee::addiu(v1, -32);
                v0 = v0 << 32;
                ee::sd(a3, v0);
                a0 = (static_cast<std::int64_t>(v1) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v1);
                if (a0 != 0) {
                    t1 = ee::lw(a3 + 32);
                    t4 = a1 << 32;
                    t2 = ee::ld(a3 + 8);
                    t3 = ee::addiu(t0, -4);
                    do {
                        a1 = ee::lw(a3 + 20);
                        v0 = 56;
                        t0 = ee::lw(a3 + 24);
                        v1 = ee::lbu(a1);
                        v0 = ee::subu(v0, t0);
                        a0 = ee::ld(a3);
                        // 4013b208: 00431814  dsllv v1,v1,v0
                        v1 = v1 << (v0 & 63);
                        a1 = ee::addiu(a1, 1);
                        a0 = a0 | v1;
                        v0 = (a1 < t1) ? 1u : 0u;
                        ee::sd(a3, a0);
                        ee::sw(a3 + 20, a1);
                        if (v0 == 0) {
                            v0 = ee::lw(a3 + 28);
                            ee::sw(a3 + 20, v0);
                        }
                        v0 = ee::addiu(t0, 8);
                        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                        ee::sw(a3 + 24, v0);
                    } while (v1 != 0);
                    v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(32));
                } else {
                    t2 = ee::ld(a3 + 8);
                    t4 = a1 << 32;
                    t3 = ee::addiu(t0, -4);
                    v0 = t2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(32));
                }
                v1 = t4 >> 32;
                ee::sd(a3 + 8, v0);
                t0 = t3;
                v0 = ee::ld(a2);
                v0 = v0 | v1;
                ee::sd(a2, v0);
            }
            {
                const bool taken_4013b26c = (t0 == 0);
                v0 = ee::sll(t0, 3);
                if (taken_4013b26c)
                    return 1;
            }
            v1 = ee::ld(a3 + 8);
            a0 = ee::lw(a3 + 16);
            v1 = v0 + v1;
            t1 = ee::lw(a3 + 32);
            v0 = v1 << 29;
            v0 = static_cast<std::uint64_t>(static_cast<std::int64_t>(v0) >> 32);
            ee::sd(a3, 0);
            a0 = ee::addu(a0, v0);
            t0 = t1;
            ee::sw(a3 + 24, 0);
            v0 = (a0 < t0) ? 1u : 0u;
            ee::sd(a3 + 8, v1);
            ee::sw(a3 + 20, a0);
            if (v0 == 0) {
                v0 = ee::lw(a3 + 36);
                v0 = ee::subu(a0, v0);
                ee::sw(a3 + 20, v0);
            }
            v0 = ee::lw(a3 + 24);
            a0 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
            const bool taken_4013b2c0 = (a0 == 0);
            t2 = ee::ld(a3 + 8);
            if (!taken_4013b2c0) {
                do {
                    a1 = ee::lw(a3 + 20);
                    v0 = 56;
                    a2 = ee::lw(a3 + 24);
                    v1 = ee::lbu(a1);
                    v0 = ee::subu(v0, a2);
                    a0 = ee::ld(a3);
                    // 4013b2e0: 00431814  dsllv v1,v1,v0
                    v1 = v1 << (v0 & 63);
                    a1 = ee::addiu(a1, 1);
                    a0 = a0 | v1;
                    v0 = (a1 < t0) ? 1u : 0u;
                    ee::sd(a3, a0);
                    ee::sw(a3 + 20, a1);
                    if (v0 == 0) {
                        v0 = ee::lw(a3 + 28);
                        ee::sw(a3 + 20, v0);
                    }
                    v0 = ee::addiu(a2, 8);
                    v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                    ee::sw(a3 + 24, v0);
                } while (v1 != 0);
            }
            ee::sd(a3 + 8, t2);  // L_4013b3dc
            return 1;
        }
        // L_4013b31c
        v0 = 0xbe00u;
        v0 = v0 << 24;
        {
            const bool taken_4013b324 = (a1 != v0);
            v0 = 1;
            if (taken_4013b324)
                return v0;
        }
        v1 = ee::lw(a2 + 8);
        {
            const bool taken_4013b330 = (v1 == 0);
            v1 = ee::sll(v1, 3);
            if (taken_4013b330)
                return v0;
        }
        v0 = ee::ld(a3 + 8);
        a0 = ee::lw(a3 + 16);
        v0 = v1 + v0;
        t0 = ee::lw(a3 + 32);
        v1 = v0 << 29;
        v1 = static_cast<std::uint64_t>(static_cast<std::int64_t>(v1) >> 32);
        ee::sd(a3, 0);
        a0 = ee::addu(a0, v1);
        ee::sw(a3 + 24, 0);
        ee::sd(a3 + 8, v0);
        v1 = (a0 < t0) ? 1u : 0u;
        ee::sw(a3 + 20, a0);
        if (v1 == 0) {
            v0 = ee::lw(a3 + 36);
            v0 = ee::subu(a0, v0);
            ee::sw(a3 + 20, v0);
        }
        v0 = ee::lw(a3 + 24);
        a0 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
        t2 = ee::ld(a3 + 8);
        if (a0 != 0) {
            do {
                a1 = ee::lw(a3 + 20);
                v0 = 56;
                a2 = ee::lw(a3 + 24);
                v1 = ee::lbu(a1);
                v0 = ee::subu(v0, a2);
                a0 = ee::ld(a3);
                // 4013b3a0: 00431814  dsllv v1,v1,v0
                v1 = v1 << (v0 & 63);
                a1 = ee::addiu(a1, 1);
                a0 = a0 | v1;
                v0 = (a1 < t0) ? 1u : 0u;
                ee::sd(a3, a0);
                ee::sw(a3 + 20, a1);
                if (v0 == 0) {
                    v0 = ee::lw(a3 + 28);
                    ee::sw(a3 + 20, v0);
                }
                v0 = ee::addiu(a2, 8);
                v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
                ee::sw(a3 + 24, v0);
            } while (v1 != 0);
        }
        ee::sd(a3 + 8, t2);  // L_4013b3dc
        return 1;
    }();
    ra = ee::ld(sp + 80);
    s3 = ee::ld(sp + 64);
    s2 = ee::ld(sp + 48);
    s1 = ee::ld(sp + 32);
    s0 = ee::ld(sp + 16);
    sp = sp + 96;  // host frame arithmetic at pointer width
    return static_cast<std::int32_t>(v0);
}

inline std::uint32_t pssParsePacketHeader(std::uint8_t* a0, std::uint8_t* a1_out);

// sceMpegAddStrCallback's callbacks, by PS2 code word (link/bridges/raw_code_word_seams.h).
extern "C" std::int64_t aomcc_mpeg_execStrCallback(std::uint32_t ps2CodeWord, std::uint64_t a0, std::uint64_t a1,
                                                   std::uint64_t a2);

// Exact port of sceMpegDemuxPssRing (PREVIEW MANAGER 0x402EB400)
// UPGRADED: mods -- sceMpegDemuxPssRing is hookable
inline std::int32_t sceMpegDemuxPssRing(void* mpegCtx, std::uint8_t* inBuffer, std::int32_t inSize,
                                        std::uint8_t* ringBuffer, std::int32_t ringSize) {
    AOM_MOD_HOOK(sceMpegDemuxPssRing, mpegCtx, inBuffer, inSize, ringBuffer, ringSize);
    std::uint64_t v0 = 0, v1 = 0, a0 = 0, a1 = 0, a2 = 0, a3 = 0, t0 = 0, t1 = 0;
    std::uint64_t s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, s8 = 0;
    std::uint64_t gp = 0, ra = 0;
    bool take = false;

    // The frame lives in the low-4GB arena: frame addresses pass through SE32'd 32-bit
    // register arithmetic (addiu/addu) and 4-byte stores, which a host stack address would not survive.
    static thread_local const std::uintptr_t s_frameStorage = ::kernel::ps2mem::createPartition(336, 0x10);
    std::uint8_t* const frameStorage = reinterpret_cast<std::uint8_t*>(s_frameStorage);
    std::memset(frameStorage, 0, 336);
    std::uint64_t sp = reinterpret_cast<std::uint64_t>(&frameStorage[0]) + 336;

    a0 = reinterpret_cast<std::uint64_t>(mpegCtx);
    a1 = reinterpret_cast<std::uint64_t>(inBuffer);
    a2 = static_cast<std::uint64_t>(static_cast<std::int64_t>(inSize));
    a3 = reinterpret_cast<std::uint64_t>(ringBuffer);
    t0 = static_cast<std::uint64_t>(static_cast<std::int64_t>(ringSize));

    // 4013b400-4013b484 prologue
    sp = sp - 336;  // host frame arithmetic at pointer width
    v0 = ee::addu(a3, t0);
    ee::sd(sp + 304, s8);
    t1 = v0;
    ee::sd(sp + 288, s7);
    s8 = 0;
    ee::sd(sp + 272, s6);
    s7 = a0;
    ee::sd(sp + 256, s5);
    s6 = ee::sll(a2, 3);  // inSize in BITS
    ee::sd(sp + 208, s2);
    s5 = 1;
    ee::sd(sp + 320, ra);
    s2 = sp + 48;
    ee::sd(sp + 224, s3);
    a2 = sp;
    ee::sd(sp + 192, s1);
    ee::sd(sp + 176, s0);
    ee::sd(sp + 240, s4);
    s4 = ee::lw(s7 + 64);
    v1 = ee::lw(s4 + 96);
    ee::sw(sp + 36, t0);
    ee::sw(sp + 164, v1);
    t0 = 56;
    ee::sw(sp + 20, a1);
    ee::sw(sp + 16, a1);
    ee::sw(sp + 160, 0);
    ee::sd(sp + 8, 0);
    ee::sw(sp + 28, a3);
    ee::sw(sp + 168, 0);
    ee::sw(sp + 32, v0);
    ee::sd(sp + 0, 0);
    ee::sw(sp + 172, 0);
    ee::sw(sp + 24, 0);

    // fill the 56-bit shifter one byte at a time, wrapping at the ring end
    do {
        a1 = ee::lw(a2 + 20);
        a3 = ee::lw(a2 + 24);
        v1 = ee::lbu(a1);
        a0 = ee::ld(a2 + 0);
        v0 = ee::subu(t0, a3);
        v1 = v1 << static_cast<unsigned>(v0 & 63u);
        a1 = ee::addiu(a1, 1);
        a0 = a0 | v1;
        v0 = (a1 < t1) ? 1u : 0u;
        ee::sd(a2 + 0, a0);
        ee::sw(a2 + 20, a1);
        if (v0 == 0) {
            v0 = ee::lw(a2 + 28);
            ee::sw(a2 + 20, v0);
        }
        v0 = ee::addiu(a3, 8);
        v1 = (static_cast<std::int64_t>(v0) < 57) ? 1u : 0u;
        ee::sw(a2 + 24, v0);
    } while (v1 != 0);

    a0 = ee::lw(s4 + 100);
    s1 = sp;
    ee::sd(a2 + 8, 0);
    s3 = 0;
    a2 = a0;
    if (!(static_cast<std::int64_t>(a0) <= 0)) {
        a1 = ee::ld(sp + 0);
        v1 = ee::lw(sp + 164);

        // find the 0xBDFF000000 (private-stream) entry in the callback table
        do {
            v0 = ee::sll(s3, 5);
            a0 = 0xbdffull;
            a0 = a0 << 24;
            v0 = ee::addu(v0, v1);
            v1 = ee::ld(v0 + 0);
            if (v1 == a0) {
                v1 = ee::lw(v0 + 24);
                ee::sw(sp + 172, v1);
                s8 = ee::lw(v0 + 16);
                v0 = ee::lw(v0 + 20);
                ee::sw(sp + 160, v0);
            }
            s3 = ee::addiu(s3, 1);
            if (s8 != 0)
                break;
            v0 = (static_cast<std::int64_t>(s3) < static_cast<std::int64_t>(a2)) ? 1u : 0u;
            v1 = ee::lw(sp + 164);
        } while (v0 != 0);
    } else {
        a1 = ee::ld(sp + 0);
    }
    v1 = static_cast<std::uint64_t>(static_cast<std::int64_t>(a1) >> 32);
    v0 = 442;  // 0x1BA, the PS pack start code
    a0 = s1;
    take = (v1 == v0);
    for (;;) {
        // L_4013b550, skipped on the first pass unless the stream opens on a pack header
        if (take) {
            a1 = s2;
            v0 = pssParsePacketHeader(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(a0)),
                                      ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(a1)));
            a1 = ee::ld(s1 + 0);
        }

        // L_4013b55c; true sends the packet to L_4013b794
        const bool at_4013b794 = [&]() {
            v1 = a1 >> 40;
            v0 = 1;
            if (v1 != v0) {
                a0 = ee::lw(s1 + 8);
                return true;
            }
            v1 = static_cast<std::uint64_t>(static_cast<std::int64_t>(a1) >> 32);
            v0 = 442;
            take = (v1 == v0);
            v0 = 441;  // 0x1B9, the PS end code
            if (take) {
                a0 = ee::lw(s1 + 8);  // L_4013b790
                return true;
            }
            take = (v1 == v0);
            a0 = ee::lw(s1 + 8);
            if (take)
                return true;

            v0 = (static_cast<std::int64_t>(a0) < static_cast<std::int64_t>(s6)) ? 1u : 0u;
            for (;;) {  // L_4013b588
                take = (v0 == 0);
                v0 = (static_cast<std::int64_t>(s6) < static_cast<std::int64_t>(a0)) ? 1u : 0u;
                if (take)
                    return false;
                take = (s5 == 0);
                a0 = s4;
                if (take)
                    return false;
                a1 = s1;
                a2 = s2 + 24;
                v0 = static_cast<std::uint64_t>(static_cast<std::int64_t>(
                    sceMpegDemuxPssMain(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(a0)),
                                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(a1)),
                                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(a2)))));
                a0 = ee::lw(s1 + 8);
                v0 = (static_cast<std::int64_t>(s6) < static_cast<std::int64_t>(a0)) ? 1u : 0u;
                if (v0 != 0) {
                    a1 = ee::ld(s1 + 0);
                } else {
                    a0 = ee::lw(s4 + 100);
                    s3 = 0;
                    a2 = a0;
                    if (!(static_cast<std::int64_t>(a0) <= 0)) {
                        a1 = ee::ld(s2 + 24);
                        v1 = ee::lw(sp + 164);

                        // match the parsed stream id against every registered callback entry
                        do {
                            v0 = ee::sll(s3, 5);
                            a3 = ee::addu(v0, v1);
                            v1 = ee::ld(a3 + 8);
                            v0 = ee::ld(a3 + 0);
                            v1 = a1 & v1;
                            if (v0 != v1) {
                                s3 = ee::addiu(s3, 1);
                            } else {
                                v1 = ee::lw(s2 + 64);
                                a1 = 6;
                                a0 = ee::lw(s1 + 16);
                                v0 = ee::lw(s1 + 32);
                                v1 = ee::sra(v1, 3);
                                a0 = ee::addu(a0, v1);
                                v0 = (a0 < v0) ? 1u : 0u;
                                ee::sw(sp + 128, a1);
                                if (v0 == 0) {
                                    v0 = ee::lw(s1 + 36);
                                    a0 = ee::subu(a0, v0);
                                }
                                ee::sw(sp + 132, a0);
                                v0 = ee::lw(s2 + 56);
                                a0 = ee::lw(s1 + 16);
                                v0 = ee::sra(v0, 3);
                                v1 = ee::lw(s1 + 32);
                                a1 = ee::addu(a0, v0);
                                v1 = (a1 < v1) ? 1u : 0u;
                                if (v1 != 0) {
                                    v0 = ee::ld(s2 + 40);
                                } else {
                                    v0 = ee::lw(s1 + 36);
                                    a1 = ee::subu(a1, v0);
                                    v0 = ee::ld(s2 + 40);
                                }
                                a0 = ee::lw(s2 + 60);
                                ee::sd(sp + 144, v0);
                                ee::sw(sp + 136, a1);
                                v1 = ee::ld(s2 + 48);
                                ee::sw(sp + 140, a0);
                                ee::sd(sp + 152, v1);
                                v0 = ee::lw(a3 + 24);
                                s0 = gp;
                                gp = v0;
                                a2 = ee::lw(a3 + 20);
                                a0 = s7;
                                v0 = ee::lw(a3 + 16);
                                a1 = sp + 128;
                                v0 = static_cast<std::uint64_t>(
                                    aomcc_mpeg_execStrCallback(static_cast<std::uint32_t>(v0), a0, a1, a2));
                                s5 = v0;
                                v0 = gp;
                                gp = s0;
                                a0 = ee::lw(s4 + 100);
                                break;
                            }
                            v0 = (static_cast<std::int64_t>(s3) < static_cast<std::int64_t>(a2)) ? 1u : 0u;
                            v1 = ee::lw(sp + 164);
                        } while (v0 != 0);
                    }
                    // no entry matched: fall back on the 0xBDFF000000 callback found in the first scan
                    if (s3 == a0) {
                        a1 = 6;
                        if (s8 != 0) {
                            v1 = ee::lw(s2 + 64);
                            a0 = ee::lw(s1 + 16);
                            v0 = ee::lw(s1 + 32);
                            v1 = ee::sra(v1, 3);
                            a0 = ee::addu(a0, v1);
                            v0 = (a0 < v0) ? 1u : 0u;
                            ee::sw(sp + 128, a1);
                            if (v0 == 0) {
                                v0 = ee::lw(s1 + 36);
                                a0 = ee::subu(a0, v0);
                            }
                            ee::sw(sp + 132, a0);
                            v0 = ee::lw(s2 + 56);
                            a0 = ee::lw(s1 + 16);
                            v0 = ee::sra(v0, 3);
                            v1 = ee::lw(s1 + 32);
                            a0 = ee::addu(a0, v0);
                            v1 = (a0 < v1) ? 1u : 0u;
                            if (v1 != 0) {
                                v0 = ee::ld(s2 + 40);
                            } else {
                                v0 = ee::lw(s1 + 36);
                                a0 = ee::subu(a0, v0);
                                v0 = ee::ld(s2 + 40);
                            }
                            v1 = ee::lw(s2 + 60);
                            ee::sd(sp + 144, v0);
                            ee::sw(sp + 136, a0);
                            v0 = ee::ld(s2 + 48);
                            ee::sw(sp + 140, v1);
                            ee::sd(sp + 152, v0);
                            v0 = ee::lw(sp + 172);
                            s0 = gp;
                            gp = v0;
                            a2 = ee::lw(sp + 160);
                            a0 = s7;
                            a1 = sp + 128;
                            v0 = static_cast<std::uint64_t>(
                                aomcc_mpeg_execStrCallback(static_cast<std::uint32_t>(s8), a0, a1, a2));
                            s5 = v0;
                            v0 = gp;
                            gp = s0;
                        }
                    }
                    take = (s5 == 0);
                    a0 = ee::lw(s1 + 8);
                    if (!take) {
                        v0 = ee::ld(s1 + 8);
                        v0 = v0 << 29;
                        v0 = static_cast<std::uint64_t>(static_cast<std::int64_t>(v0) >> 32);
                        ee::sw(sp + 168, v0);
                    }
                    a1 = ee::ld(s1 + 0);
                }
                v1 = 1;
                v0 = a1 >> 40;
                take = (v0 != v1);
                v0 = 442;
                if (take)
                    return true;
                v1 = static_cast<std::uint64_t>(static_cast<std::int64_t>(a1) >> 32);
                take = (v1 == v0);
                v0 = 441;
                if (take)
                    return true;
                take = (v1 != v0);
                v0 = (static_cast<std::int64_t>(a0) < static_cast<std::int64_t>(s6)) ? 1u : 0u;
                if (!take) {
                    v0 = (static_cast<std::int64_t>(s6) < static_cast<std::int64_t>(a0)) ? 1u : 0u;
                    return false;
                }
            }
        }();
        if (at_4013b794)
            v0 = (static_cast<std::int64_t>(s6) < static_cast<std::int64_t>(a0)) ? 1u : 0u;

        // L_4013b798
        take = (v0 != 0);
        v0 = 442;
        if (take)
            break;
        v1 = static_cast<std::uint64_t>(static_cast<std::int64_t>(a1) >> 32);
        take = (v1 == v0);
        a0 = s1;
        if (!take)
            break;
    }
    v0 = ee::lw(sp + 168);
    ra = ee::ld(sp + 320);
    s8 = ee::ld(sp + 304);
    s7 = ee::ld(sp + 288);
    s6 = ee::ld(sp + 272);
    s5 = ee::ld(sp + 256);
    s4 = ee::ld(sp + 240);
    s3 = ee::ld(sp + 224);
    s2 = ee::ld(sp + 208);
    s1 = ee::ld(sp + 192);
    s0 = ee::ld(sp + 176);
    sp = sp + 336;  // host frame arithmetic at pointer width
    return static_cast<std::int32_t>(v0);
}

}  // namespace manager

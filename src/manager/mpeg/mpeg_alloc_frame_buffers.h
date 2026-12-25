#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

inline void _sceMpegAlalcFree(int32_t allocCtx);
inline int32_t _sceMpegAlalcAlloc(int32_t mpegCtx, int32_t allocCtx, int32_t size, int32_t align);

// Exact port of mpegAllocFrameBuffers (PREVIEW MANAGER 0x402EF7D8)
// Name invented: not in the binary
// UPGRADED: mods -- mpegAllocFrameBuffers is hookable
//   MPEG buffer initialization and allocation function.
//   Initializes various MPEG-related fields in a structure, allocates buffers via _sceMpegAlalcAlloc,
//   and sets up buffer parameters. 196 instructions.
inline void mpegAllocFrameBuffers(uint32_t a0_base) {
    AOM_MOD_HOOK(mpegAllocFrameBuffers, a0_base);
    uint32_t s0, s1, s2, s3, s4, s5, s6, v0, v1, a0, a1, a2, a3, a4, a5, a6, a7, t0, t1, t2, at;

    // Prologue: sp -= 128, save registers
    s3 = a0_base;  // 4013f7e4: daddu s3,a0,zero

    s2 = *::kernel::ps2mem::ps2ptr<uint32_t>(s3 + 64);

    a1 = *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 2136);

    if (a1 == 0) {
        // Branch not taken - initialize fields
        // 4013f810-4013f830: Initialize various fields
        v0 = 1;
        v1 = 3;
        a0 = 5;

        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 388) = v1;  // 4013f81c
        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 396) = v0;  // 4013f820
        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 340) = a0;  // 4013f824
        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 332) = v0;  // 4013f828
        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 336) = v0;  // 4013f82c
        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 408) = v0;  // 4013f830
    }

    v0 = *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 308);

    v0 = (v0 + 15) >> 4;

    *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 316) = v0;

    // Branch based on a1; a nonzero +332 joins the a1 == 0 path at 4013f868.
    if (a1 != 0 && *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 332) == 0) {
        v0 = *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 312);
        v0 = ((v0 + 31) >> 5) << 1;
    } else {
        // 4013f868
        v0 = *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 312);
        v0 = (v0 + 15) >> 4;
    }

    *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 320) = v0;

    s5 = v0 << 4;

    v0 = *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 316);

    v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(s3 + 0);

    s4 = v0 << 4;

    s6 = 384;

    if (s4 == v1) {
        v0 = *::kernel::ps2mem::ps2ptr<uint32_t>(s3 + 4);

        if (s5 == v0) {
            // Epilogue and return
            return;
        }
    }

    s1 = s2 + 280;

    s0 = s5 * s6;

    *::kernel::ps2mem::ps2ptr<uint32_t>(s3 + 0) = s4;

    *::kernel::ps2mem::ps2ptr<uint32_t>(s3 + 4) = s5;

    a0 = s1;

    s0 = s4 * s0;

    s0 = s0 >> 8;
    _sceMpegAlalcFree(static_cast<int32_t>(a0));

    a0 = s2;
    a1 = s1;
    a2 = s0;
    a3 = 64;
    v0 = static_cast<uint32_t>(_sceMpegAlalcAlloc(static_cast<int32_t>(a0), static_cast<int32_t>(a1),
                                                  static_cast<int32_t>(a2), static_cast<int32_t>(a3)));

    *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 268) = v0;

    // Second allocation
    // 4013f8d0-4013f8e0: Set up args for second _sceMpegAlalcAlloc call
    a0 = s2;
    a1 = s1;
    a2 = s0;
    a3 = 64;
    v0 = static_cast<uint32_t>(_sceMpegAlalcAlloc(static_cast<int32_t>(a0), static_cast<int32_t>(a1),
                                                  static_cast<int32_t>(a2), static_cast<int32_t>(a3)));

    *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 272) = v0;

    // Third allocation
    // 4013f8e8-4013f8f8: Set up args for third _sceMpegAlalcAlloc call
    a1 = s1;
    a2 = s0;
    a0 = s2;
    a3 = 64;
    v0 = static_cast<uint32_t>(_sceMpegAlalcAlloc(static_cast<int32_t>(a0), static_cast<int32_t>(a1),
                                                  static_cast<int32_t>(a2), static_cast<int32_t>(a3)));

    t0 = v0;

    v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 2172);

    *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 276) = t0;

    if (v1 == 0) {
        a0 = *::kernel::ps2mem::ps2ptr<uint32_t>(s3 + 4);

        v0 = 0x0FFFFFFF;

        a2 = *::kernel::ps2mem::ps2ptr<uint32_t>(s3 + 0);

        a1 = *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 268);

        t0 = t0 & v0;

        a2 = a2 * a0;

        v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 272);

        a1 = a1 & v0;

        a3 = 0xFFFFFFFF;

        v1 = v1 & v0;

        a0 = 0x20000000;

        a1 = a1 | a0;

        v1 = v1 | a0;

        a3 = (static_cast<int32_t>(0xFFFFFFFF) < static_cast<int32_t>(a2)) ? 1 : 0;

        v0 = a2 + 511;

        if (a3 != 0)
            v0 = a2;

        t0 = t0 | a0;

        v0 = static_cast<int32_t>(v0) >> 9;

        // 4013f958-4013f98c: Store values to multiple offsets
        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 504) = a1;  // 4013f958
        v0 = v0 * s6;

        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 608) = v1;  // 4013f960
        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 816) = a1;  // 4013f964
        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 920) = v1;  // 4013f968
        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 712) = t0;  // 4013f96c

        a0 = t0 + v0;

        a1 = a1 + v0;

        v1 = v1 + v0;

        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 1128) = a1;  // 4013f97c
        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 1232) = v1;  // 4013f980
        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 1336) = a0;  // 4013f984

        *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 1024) = t0;  // 4013f98c (in delay slot)
    } else {
        v0 = 1;

        if (v1 == v0) {
            v0 = *::kernel::ps2mem::ps2ptr<uint32_t>(s3 + 4);

            a0 = 0xFFFFFFFF;

            v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(s3 + 0);

            a2 = *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 268);

            v1 = v1 * v0;

            a1 = *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 272);

            *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 504) = a2;  // 4013f9b4
            *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 608) = a1;  // 4013f9b8
            *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 816) = a2;  // 4013f9bc

            a0 = (static_cast<int32_t>(0xFFFFFFFF) < static_cast<int32_t>(v1)) ? 1 : 0;

            v0 = v1 + 511;

            if (a0 != 0)
                v0 = v1;

            *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 920) = a1;  // 4013f9cc

            v0 = static_cast<int32_t>(v0) >> 9;

            *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 712) = t0;  // 4013f9d4

            v0 = v0 * s6;

            *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 1024) = t0;  // 4013f9dc

            v1 = t0 + v0;

            a2 = a2 + v0;

            a1 = a1 + v0;

            *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 1128) = a2;  // 4013f9ec
            *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 1232) = a1;  // 4013f9f0
            *::kernel::ps2mem::ps2ptr<uint32_t>(s2 + 1336) = v1;  // 4013f9f4
        }
    }

    // 4013f998 delay slot: sra a2,s4,4 (executed before jump for v1!=1 path)
    // 4013f9fc common point: addiu v0,s2,504

    // Final initialization block (4013f9fc-4013fac4)
    // 4013f998 (delay slot): sra a2,s4,4
    a2 = static_cast<int32_t>(s4) >> 4;

    v0 = s2 + 504;

    a3 = static_cast<int32_t>(s5) >> 4;

    a0 = s5 >> 31;

    // 4013fa08-4013fa20: Store to v0 (s2+504) structure
    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 16) = a3;  // 4013fa08
    v1 = s2 + 608;                                      // 4013fa0c
    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 4) = s4;   // 4013fa10

    a0 = s5 + a0;

    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 8) = s5;  // 4013fa18

    t2 = static_cast<int32_t>(a0) >> 5;

    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 12) = a2;  // 4013fa20

    a0 = static_cast<int32_t>(a0) >> 1;

    // Fill remaining structures (s2+608, s2+712, s2+816, s2+920, s2+1024, s2+1128, s2+1232, s2+1336)
    // Repeating pattern with different base offsets
    *::kernel::ps2mem::ps2ptr<uint32_t>(v1 + 16) = a3;  // 4013fa28

    v0 = s2 + 712;                                     // 4013fa2c
    *::kernel::ps2mem::ps2ptr<uint32_t>(v1 + 4) = s4;  // 4013fa30

    a1 = s2 + 816;                                     // 4013fa34
    *::kernel::ps2mem::ps2ptr<uint32_t>(v1 + 8) = s5;  // 4013fa38

    t0 = s2 + 1128;                                     // 4013fa3c
    *::kernel::ps2mem::ps2ptr<uint32_t>(v1 + 12) = a2;  // 4013fa40

    t1 = s2 + 1232;                                     // 4013fa44
    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 16) = a3;  // 4013fa48

    v1 = s2 + 920;                                     // 4013fa4c
    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 4) = s4;  // 4013fa50

    a3 = s2 + 1024;                                     // 4013fa54
    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 8) = s5;   // 4013fa58
    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 12) = a2;  // 4013fa5c

    *::kernel::ps2mem::ps2ptr<uint32_t>(a1 + 16) = t2;  // 4013fa60

    v0 = s2 + 1336;                                     // 4013fa64
    *::kernel::ps2mem::ps2ptr<uint32_t>(a1 + 4) = s4;   // 4013fa68
    *::kernel::ps2mem::ps2ptr<uint32_t>(a1 + 8) = a0;   // 4013fa6c
    *::kernel::ps2mem::ps2ptr<uint32_t>(a1 + 12) = a2;  // 4013fa70

    *::kernel::ps2mem::ps2ptr<uint32_t>(v1 + 16) = t2;  // 4013fa74
    *::kernel::ps2mem::ps2ptr<uint32_t>(v1 + 4) = s4;   // 4013fa78
    *::kernel::ps2mem::ps2ptr<uint32_t>(v1 + 8) = a0;   // 4013fa7c
    *::kernel::ps2mem::ps2ptr<uint32_t>(v1 + 12) = a2;  // 4013fa80

    *::kernel::ps2mem::ps2ptr<uint32_t>(a3 + 16) = t2;  // 4013fa84
    *::kernel::ps2mem::ps2ptr<uint32_t>(a3 + 4) = s4;   // 4013fa88
    *::kernel::ps2mem::ps2ptr<uint32_t>(a3 + 8) = a0;   // 4013fa8c
    *::kernel::ps2mem::ps2ptr<uint32_t>(a3 + 12) = a2;  // 4013fa90

    *::kernel::ps2mem::ps2ptr<uint32_t>(t0 + 16) = t2;  // 4013fa94
    *::kernel::ps2mem::ps2ptr<uint32_t>(t0 + 4) = s4;   // 4013fa98
    *::kernel::ps2mem::ps2ptr<uint32_t>(t0 + 8) = a0;   // 4013fa9c
    *::kernel::ps2mem::ps2ptr<uint32_t>(t0 + 12) = a2;  // 4013faa0

    *::kernel::ps2mem::ps2ptr<uint32_t>(t1 + 16) = t2;  // 4013faa4
    *::kernel::ps2mem::ps2ptr<uint32_t>(t1 + 4) = s4;   // 4013faa8
    *::kernel::ps2mem::ps2ptr<uint32_t>(t1 + 8) = a0;   // 4013faac
    *::kernel::ps2mem::ps2ptr<uint32_t>(t1 + 12) = a2;  // 4013fab0

    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 4) = s4;   // 4013fab4
    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 8) = a0;   // 4013fab8
    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 16) = t2;  // 4013fabc
    *::kernel::ps2mem::ps2ptr<uint32_t>(v0 + 12) = a2;  // 4013fac0

    // Epilogue: restore registers and return (4013fac4-4013fae8)
}

}  // namespace manager

#pragma once
#include <cstdint>

namespace manager {

inline void _sceMpegError(int32_t mpegCtx, int32_t message);

// Exact port of mpegSkipMacroblocks (RETAIL MANAGER 0x402FB7E8)
// Name invented: not in the binary
// UPGRADED: mods -- mpegSkipMacroblocks is hookable
inline int32_t mpegSkipMacroblocks(uint8_t* mpegObj,   // a0
                                   uint32_t* outPtr1,  // a1
                                   uint32_t* outPtr2,  // a2
                                   uint32_t* outPtr3,  // a3
                                   uint32_t* flagsPtr  // t0 -> s0
) {
    AOM_MOD_HOOK(mpegSkipMacroblocks, mpegObj, outPtr1, outPtr2, outPtr3, flagsPtr);
    // Register declarations (declare once at function scope)
    uint32_t v0, v1, v2, v3, a0, a1, a2, a3, a4, a5;
    uint32_t t0, t1, t2, t3, t4, t5, t6, t7, t8, t9;
    uint32_t s0, s1, s2, s3, s4, s5, s6, s7;
    uint32_t ra;

    v1 = 320;

    // 4013e4cc: s0 = flagsPtr (save t0 arg)
    s0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(flagsPtr));

    // 4013e4c4, 4013e4d0: constants
    t1 = 1;
    t0 = 2;

    v0 = *reinterpret_cast<uint32_t*>(mpegObj + 2080);

    // 4013e4d8: t2 = v0 * 320   (R5900 3-operand mult: rd = t2, rs = v0, rt = v1)
    t2 = v0 * v1;

    v0 = t2 + static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(mpegObj));

    // 4013e4e0: *(v0 + 1756) = 1
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0 + 1756)) = t1;

    // 4013e4e4: *(mpegObj + 448) = 1
    *reinterpret_cast<uint32_t*>(mpegObj + 448) = t1;

    v0 = *reinterpret_cast<uint32_t*>(mpegObj + 352);

    // 4013e4ec: if (v0 != 2) goto 0x4013e508
    // Branch-likely: delay slot nullified when not taken
    if (v0 == t0) {
        // Branch taken (v0 == 2): delay slot nullified
        // 4013e4f4-4013e500: zero out outPtr1 fields
        outPtr1[0] = 0;
        outPtr1[5] = 0;  // offset 20
        outPtr1[4] = 0;  // offset 16
        outPtr1[1] = 0;  // offset 4
    }
    // 4013e504/4013e508: v1 = *(mpegObj + 388)
    v1 = *reinterpret_cast<uint32_t*>(mpegObj + 388);

    v0 = 3;

    // 4013e50c: if (v1 != 3) goto 0x4013e51c
    if (v1 == v0) {
        // Branch taken (v1 == 3):
        // 4013e514-4013e518: *outPtr2 = 2, goto 0x4013e530
        *outPtr2 = t0;
    } else {
        // 4013e510: *outPtr2 = 1 (delay slot when branch not taken)
        *outPtr2 = t1;

        // 4013e51c-4013e52c: Check if *(mpegObj+384) == 2
        v0 = *reinterpret_cast<uint32_t*>(mpegObj + 388);
        v0 = v0 ^ 2;
        v0 = (v0 < 1) ? 1 : 0;  // sltiu v0,v0,1
        outPtr3[0] = v0;
        outPtr3[1] = v0;  // offset 4
    }
    v1 = *reinterpret_cast<uint32_t*>(mpegObj + 352);

    v0 = 1;

    // 4013e538: if (v1 != 1) goto 0x4013e554
    if (v1 == v0) {
        a0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(mpegObj));
        a1 = cell::manager::mpegErrSkippedMbInIPicture;
        _sceMpegError(static_cast<int32_t>(a0), static_cast<int32_t>(a1));

        // 4013e54c: t1 = 0 (after call)
        t1 = 0;
    }
    // 4013e550/4013e554: v1 = *flagsPtr
    v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(s0));

    // 4013e554: a0 = -2 (0xFFFFFFFE)
    a0 = static_cast<uint32_t>(-2);

    v0 = t1;

    v1 = v1 & a0;

    // 4013e564: *flagsPtr = v1
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(s0)) = v1;

    // 4013e56c-4013e570: return v0
    return static_cast<int32_t>(v0);
}

}  // namespace manager

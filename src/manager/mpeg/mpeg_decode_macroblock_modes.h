#pragma once

#include <cstdint>

#include "ipu_start_from_ipu_dma.h"      // ipuStartFromIpuDma
#include "../video/mpeg_backend.h"       // _sceMpegWaitIpuIdle64, _sceMpegError, _sceMpegFlushBuf
#include "mpeg_decode_motion_vector.h"   // mpegDecodeMotionVector, _sceMpegNextBit
#include "mpeg_decode_motion_vectors.h"  // mpegDecodeMotionVectors

namespace manager {

// Exact port of mpegDecodeMacroblockModes (RETAIL MANAGER 0x402FABE0)
// Name invented: not in the binary
// UPGRADED: mods -- mpegDecodeMacroblockModes is hookable
inline std::int32_t mpegDecodeMacroblockModes(std::uint8_t* mpegObj, std::int32_t* mbTypeOut,
                                                 std::int32_t* mvFormatOut, std::int32_t* concealOut, std::int32_t* mv,
                                                 std::int32_t* mvFlags, std::int32_t* dmvOut) {
    AOM_MOD_HOOK(mpegDecodeMacroblockModes, mpegObj, mbTypeOut, mvFormatOut, concealOut, mv, mvFlags, dmvOut);
    const std::int32_t objAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(mpegObj));

    namespace ipu = ::kernel::ipu;
    // IPU_CTRL.PCT = the picture coding type, then VDEC of macroblock_type.
    ipu::mmioWrite32(0x10002010u,
                     (ipu::mmioRead32(0x10002010u) & 0xF8FFFFFFu) |
                         (static_cast<std::uint32_t>(*reinterpret_cast<std::int32_t*>(mpegObj + 352)) << 24));
    waitIpuIdle(mpegObj);
    ipu::mmioWrite32(0x10002000u, 0x34000000u);
    *reinterpret_cast<std::int32_t*>(mpegObj + 2088) = 0;
    *reinterpret_cast<std::int32_t*>(mpegObj + 2092) = static_cast<std::int32_t>(0x30000000u);
    const std::int64_t vdec = _sceMpegWaitIpuIdle64(objAddr);
    const std::int32_t ipuBp = static_cast<std::int32_t>(ipu::mmioRead32(0x10002020u));
    const std::int64_t ipuTop = static_cast<std::int64_t>(ipu::mmioRead64(0x10002030u));
    *reinterpret_cast<std::int32_t*>(mpegObj + 2120) = static_cast<std::int32_t>(ipuTop);               // 402ED974
    *reinterpret_cast<std::int32_t*>(mpegObj + 2124) = (ipuTop >= 0) ? 32 : ((0 - (ipuBp & 31)) & 31);  // 402ED978..98C
    *reinterpret_cast<std::int32_t*>(mpegObj + 300) = (static_cast<std::int32_t>(vdec) == 0) ? 1 : 0;   // 402ED99C/9A8
    const std::int32_t mbType =
        static_cast<std::int16_t>(static_cast<std::uint16_t>(static_cast<std::uint64_t>(vdec)));  // 402ED990/9A0/9A4
    *mbTypeOut = mbType;                                                                          // 402ED9B0

    if (mbType == 0) {                                        // 402ED9AC
        _sceMpegError(objAddr, static_cast<std::int32_t>(cell::manager::mpegErrMacroblockType));  // 402ED9BC
        *reinterpret_cast<std::int32_t*>(mpegObj + 300) = 1;  // 402ED9D0
        return 0;                                             // 402ED9C8/9CC
    }

    if ((mbType & 0x000C) != 0) {                                    // 402ED9D4/9D8
        if (*reinterpret_cast<std::int32_t*>(mpegObj + 388) == 3 &&  // 402ED9E0/9E4
            *reinterpret_cast<std::int32_t*>(mpegObj + 396) != 0) {  // 402ED9EC/9F0
            *mvFormatOut = 2;                                        // 402ED9FC
        } else {
            *mvFormatOut = _sceMpegNextBit(mpegObj, 2);  // 402EDA04/A10
        }
    } else if ((mbType & 0x0001) != 0) {                             // 402EDA14/A18
        if (*reinterpret_cast<std::int32_t*>(mpegObj + 400) != 0) {  // 402EDA20/A24
            *mvFormatOut = (*reinterpret_cast<std::int32_t*>(mpegObj + 388) == 3) ? 2 : 1;
            // 402EDA2C..A3C
        }
    }
    // *(obj+388) is re-read on every one of those paths (0x402EDA1C or 0x402EDA40) and nothing
    // above writes it, so one read stands for all three.
    const std::int32_t picStruct = *reinterpret_cast<std::int32_t*>(mpegObj + 388);
    const std::int32_t mvFormat = *mvFormatOut;  // 402EDA4C

    std::int32_t mode;                         // s2
    std::int32_t secondPass;                   // s4
    if (picStruct == 3) {                      // 402EDA48
        mode = (mvFormat == 1) ? 2 : 1;        // 402EDA50..A60
        secondPass = (mvFormat == 2) ? 1 : 0;  // 402EDA68
    } else {
        mode = (mvFormat == 2) ? 2 : 1;  // 402EDA6C..A7C
        secondPass = 0;                  // 402EDA74
    }
    const std::int32_t decodeDmv = (mvFormat == 3) ? 1 : 0;  // 402EDA80/A8C
    std::int32_t halveField = 0;                             // 402EDA84
    if (secondPass == 0) {                                   // 402EDA88
        halveField = (picStruct == 3) ? 1 : 0;               // 402EDA90/A94
    }

    std::int32_t conceal = 0;                                    // 402EDAA0/AAC/AD0
    if (picStruct == 3 &&                                        // 402EDA98/A9C
        *reinterpret_cast<std::int32_t*>(mpegObj + 396) == 0 &&  // 402EDAA4/AA8
        (*mbTypeOut & 0x0003) != 0) {                            // 402EDAB0..AB8
        conceal = _sceMpegNextBit(mpegObj, 1);                   // 402EDAC0
    }
    *concealOut = conceal;  // 402EDAD8

    std::int32_t mbFlags = *mbTypeOut;                                                  // 402EDADC
    if ((mbFlags & 0x0010) != 0) {                                                      // 402EDAE0/AE4
        *reinterpret_cast<std::int32_t*>(mpegObj + 452) = _sceMpegNextBit(mpegObj, 5);  // 402EDAEC/AF4
        mbFlags = *mbTypeOut;                                                           // 402EDAF8
    }

    if ((mbFlags & 0x0008) != 0 ||                                    // 402EDAFC/B00
        ((mbFlags & 0x0001) != 0 &&                                   // 402EDB08/B0C
         *reinterpret_cast<std::int32_t*>(mpegObj + 400) != 0)) {     // 402EDB14/B18
        if (*reinterpret_cast<std::int32_t*>(mpegObj + 2136) != 0) {  // 402EDB20/B24
            mpegDecodeMotionVectors(
                mpegObj, mv, dmvOut, mvFlags, 0, mode, secondPass, *reinterpret_cast<std::int32_t*>(mpegObj + 372) - 1,
                *reinterpret_cast<std::int32_t*>(mpegObj + 376) - 1, decodeDmv, halveField);  // 402EDB2C..B60
        } else {
            const std::int32_t rSize = *reinterpret_cast<std::int32_t*>(mpegObj + 360) - 1;  // 402EDB6C/B78
            mpegDecodeMotionVector(mpegObj, mv, dmvOut, rSize, rSize, 0, 0,
                                      *reinterpret_cast<std::int32_t*>(mpegObj + 356));
            // 402EDB70..B8C
        }
        if (*reinterpret_cast<std::int32_t*>(mpegObj + 300) != 0)
            return 0;  // 402EDB90/B94
    }

    if ((*mbTypeOut & 0x0004) != 0) {                                 // 402EDB9C/BA4
        if (*reinterpret_cast<std::int32_t*>(mpegObj + 2136) != 0) {  // 402EDBAC/BB0
            mpegDecodeMotionVectors(
                mpegObj, mv, dmvOut, mvFlags, 1, mode, secondPass, *reinterpret_cast<std::int32_t*>(mpegObj + 380) - 1,
                *reinterpret_cast<std::int32_t*>(mpegObj + 384) - 1, 0, halveField);  // 402EDBB8..BEC
        } else {
            const std::int32_t rSize = *reinterpret_cast<std::int32_t*>(mpegObj + 368) - 1;  // 402EDBF8/C04
            mpegDecodeMotionVector(mpegObj, mv + 2, dmvOut, rSize, rSize, 0, 0,
                                      *reinterpret_cast<std::int32_t*>(mpegObj + 364));
            // 402EDBFC..C18
        }
        if (*reinterpret_cast<std::int32_t*>(mpegObj + 300) != 0)
            return 0;  // 402EDC1C/C20
    }

    std::int32_t flags = *mbTypeOut;                             // 402EDC28
    if ((flags & 0x0001) != 0 &&                                 // 402EDC2C/C30
        *reinterpret_cast<std::int32_t*>(mpegObj + 400) != 0) {  // 402EDC38/C3C
        _sceMpegFlushBuf(objAddr, 1);                            // 402EDC44
        flags = *mbTypeOut;                                      // 402EDC4C
    }

    if ((flags & 0x0003) != 0) {                                                         // 402EDC50/C54
        const std::int32_t frameIdx = *reinterpret_cast<std::int32_t*>(mpegObj + 2080);  // 402EDC5C
        ipuStartFromIpuDma(
            static_cast<std::uint32_t>(*reinterpret_cast<std::int32_t*>(mpegObj + frameIdx * 320 + 1444)),
            768);  // 402EDC64..C70
        waitIpuIdle(mpegObj);
        const std::int32_t cmd =
            ((*mbTypeOut & 1) << 27) | ((*concealOut << 25) | (*reinterpret_cast<std::int32_t*>(mpegObj + 448) << 26)) |
            ((*reinterpret_cast<std::int32_t*>(mpegObj + 452) << 16) | static_cast<std::int32_t>(0x20000000u));  // BDEC
        ipu::mmioWrite32(0x10002000u, static_cast<std::uint32_t>(cmd));
        const std::int32_t cls = cmd & static_cast<std::int32_t>(0xF0000000u);
        // 402EDCC0/CC8
        *reinterpret_cast<std::int32_t*>(mpegObj + 2092) = cls;  // 402EDCD0
        *reinterpret_cast<std::int32_t*>(mpegObj + 2088) =
            (cls == static_cast<std::int32_t>(0x20000000u) || cls == static_cast<std::int32_t>(0x30000000u) ||
             cls == static_cast<std::int32_t>(0x40000000u))
                ? 0
                : 1;  // 402EDCCC..CF4
    } else {
        const std::int32_t frameIdx = *reinterpret_cast<std::int32_t*>(mpegObj + 2080);  // 402EDCF8
        *reinterpret_cast<std::int32_t*>(mpegObj + frameIdx * 320 + 1756) = 1;
        // 402EDD00..D08
    }

    const std::int32_t abortLate = *reinterpret_cast<std::int32_t*>(mpegObj + 300);  // 402EDD0C
    *reinterpret_cast<std::int32_t*>(mpegObj + 448) = 0;                             // 402EDD14
    if (abortLate != 0)
        return 0;  // 402EDD10/D18

    if ((*mbTypeOut & 0x0001) != 0) {                                // 402EDD20..D28
        if (*reinterpret_cast<std::int32_t*>(mpegObj + 400) == 0) {  // 402EDD2C/D4C
            mv[5] = 0;                                               // 402EDD54
            mv[4] = 0;                                               // 402EDD58
            mv[1] = 0;                                               // 402EDD5C
            mv[0] = 0;                                               // 402EDD60
            mv[7] = 0;                                               // 402EDD64
            mv[6] = 0;                                               // 402EDD68
            mv[3] = 0;                                               // 402EDD6C
            mv[2] = 0;                                               // 402EDD70
        }
    } else {
        *reinterpret_cast<std::int32_t*>(mpegObj + 448) = 1;  // 402EDD34
        // 0x402EDD38/D3C re-test the same bit, which cannot have changed, so the `beql` at
        // 0x402EDD40 is always taken and this arm always falls through to 0x402EDD78.
    }

    const std::int32_t ctrlMode = *reinterpret_cast<std::int32_t*>(mpegObj + 352);
    // 402EDD44/D50/D74
    if (ctrlMode != 2)
        return 1;  // 402EDD78..D80
    if ((*mbTypeOut & 0x0009) != 0)
        return 1;  // 402EDD84..D90

    mv[0] = 0;                                                   // 402EDD94
    mv[5] = 0;                                                   // 402EDD9C
    mv[4] = 0;                                                   // 402EDDA0
    mv[1] = 0;                                                   // 402EDDA4
    if (*reinterpret_cast<std::int32_t*>(mpegObj + 388) == 3) {  // 402EDDA8/DAC
        *mvFormatOut = ctrlMode;                                 // 402EDDB8
    } else {
        *mvFormatOut = 1;                                                           // 402EDDB0/DBC
        *mvFlags = (*reinterpret_cast<std::int32_t*>(mpegObj + 388) == 2) ? 1 : 0;  // 402EDDC0..DD0
    }
    return 1;  // 402EDDD4
}

}  // namespace manager

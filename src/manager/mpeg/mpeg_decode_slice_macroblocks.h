#pragma once

#include <cstdint>

#include "../manager_decls.h"
#include "../video/mpeg_backend.h"         // _sceMpegSliceA0, _sceMpegPeepBit, _sceMpegStopIpuDma,
                                           // _sceMpegErrorBdec, _sceMpegError
#include "mpeg_skip_macroblocks.h"         // mpegSkipMacroblocks
#include "mpeg_motion_compensate.h"        // mpegMotionCompensate
#include "mpeg_decode_macroblock_modes.h"  // mpegDecodeMacroblockModes
#include "mpeg_macroblock_decode.h"        // mpegMacroblockDecode
#include "mpeg_mb_address_increment.h"     // _sceMpegMbAddressIncrement

namespace manager {

// Exact port of mpegDecodeSliceMacroblocks (RETAIL MANAGER 0x402FA2E8)
// Name invented: not in the binary
// UPGRADED: mods -- mpegDecodeSliceMacroblocks is hookable
inline std::int32_t mpegDecodeSliceMacroblocks(std::uint8_t* mpegObj, std::int32_t mbCount) {
    AOM_MOD_HOOK(mpegDecodeSliceMacroblocks, mpegObj, mbCount);
    const std::int32_t objAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(mpegObj));

    static thread_local const std::uintptr_t s_scratch = ::kernel::ps2mem::createPartition(0x60, 0x10);
    std::memset(reinterpret_cast<void*>(s_scratch), 0, 0x60);
    std::int32_t* const mv = reinterpret_cast<std::int32_t*>(
        s_scratch);  // sp+0x00  mpegDecodeMacroblockModes's `mv`, mpegSkipMacroblocks's outPtr1
    std::int32_t* const mvFlags = reinterpret_cast<std::int32_t*>(
        s_scratch + 0x20);  // sp+0x20  mpegDecodeMacroblockModes's `mvFlags`, outPtr3
    std::int32_t* const dmv =
        reinterpret_cast<std::int32_t*>(s_scratch + 0x30);  // sp+0x30  mpegDecodeMacroblockModes's `dmvOut`
    std::int32_t& mbAddr = *reinterpret_cast<std::int32_t*>(s_scratch + 0x40);  // sp+0x40  402ECFD0
    std::int32_t& mbLeft = *reinterpret_cast<std::int32_t*>(s_scratch + 0x44);  // sp+0x44  402ECFD4
    std::int32_t& mbType = *reinterpret_cast<std::int32_t*>(
        s_scratch + 0x48);  // sp+0x48  mpegSkipMacroblocks calls the same cell `flagsPtr`
    std::int32_t& mvFormat = *reinterpret_cast<std::int32_t*>(s_scratch + 0x4c);  // sp+0x4C
    std::int32_t& conceal = *reinterpret_cast<std::int32_t*>(s_scratch + 0x50);   // sp+0x50

    // 402ECFF4: a0 = obj, a1 = mbCount (untouched since entry), a2 = &mbAddr, a3 = &mbLeft,
    // t0 = mv.  402ECFFC `bne v0,zero,0x402ED2C0` jumps INTO the epilogue, so v0 is the return.
    const std::int32_t slice = _sceMpegSliceA0(objAddr, mbCount, &mbAddr, &mbLeft, mv);
    if (slice != 0) {
        return slice;
    }
    *reinterpret_cast<std::int32_t*>(mpegObj + 300) = 0;  // 402ED004

    for (;;) {                      // 402ED008 loop head
        if (!(mbAddr < mbCount)) {  // 402ED00C/402ED010
            return 0;               // 402ED018/402ED01C
        }
        // 402ED014 (taken likely-delay slot) lw v0,2080(s0); 402ED02C `mult a1,v0,320` is the
        // R5900 three-operand mult, so a1 is the DESTINATION; 402ED030/402ED038 complete the store.
        const std::int32_t plane = *reinterpret_cast<std::int32_t*>(mpegObj + 2080);
        *reinterpret_cast<std::int32_t*>(mpegObj + plane * 320 + 1756) = 0;

        waitIpuIdle(mpegObj);
        std::int32_t status = 1;  // 402ED028 s5 = 1
        bool dmaStopped = false;

        if (::kernel::ipu::mmioRead32(0x1000B020u) != 0 &&
            (::kernel::ipu::mmioRead32(0x10002010u) & 0x4000u) == 0) {  // 402ED048/402ED05C
            for (;;) {                                                  // 402ED088
                std::int32_t nodata;
                if (::kernel::ipu::mmioRead32(0x1000B420u) != 0 ||
                    (::kernel::ipu::mmioRead32(0x1000B400u) & 0x0100u) != 0) {  // 402ED08C/402ED09C
                    nodata = *reinterpret_cast<std::int32_t*>(mpegObj + 2168);  // 402ED090/0A0
                } else {
                    _sceMpegDispatchMpegCbNodata(
                        *reinterpret_cast<std::int32_t*>(mpegObj + 2152));      // 402ED0A4/402ED0A8
                    nodata = *reinterpret_cast<std::int32_t*>(mpegObj + 2168);  // 402ED0AC
                }
                if (nodata != 0) {  // 402ED0B0
                    dmaStopped = true;
                    break;
                }
                if (::kernel::ipu::mmioRead32(0x1000B020u) == 0) {  // 402ED0BC
                    break;
                }
                if ((::kernel::ipu::mmioRead32(0x10002010u) & 0x4000u) != 0) {  // 402ED0CC
                    break;
                }
            }
        }

        if (dmaStopped) {
            // 402ED118: the delay slot is a `nop` and the callee first touches a0 at 0x402EB9FC
            // with `lui a0,0x0001`, a WRITE, so nothing is passed -- and its only two callees,
            // DIntr and EIntr (both reloc-NAMED sect=0 imports), take no arguments either.
            _sceMpegStopIpuDma();
            status = 0;  // 402ED124
        } else {
            const std::int32_t ipuBp = static_cast<std::int32_t>(::kernel::ipu::mmioRead32(0x10002020u));
            const std::int64_t ipuTop = static_cast<std::int64_t>(::kernel::ipu::mmioRead64(0x10002030u));
            *reinterpret_cast<std::int32_t*>(mpegObj + 2120) = static_cast<std::int32_t>(ipuTop);  // 402ED0F8
            const std::int32_t bp = ipuBp & 31;
            *reinterpret_cast<std::int32_t*>(mpegObj + 2124) =
                (ipuTop >= 0) ? 32 : (bp == 0 ? 0 : 32 - bp);               // 402ED12C
            if ((::kernel::ipu::mmioRead32(0x10002010u) & 0x4000u) != 0) {  // 402ED140
                _sceMpegErrorBdec(objAddr);                                 // 402ED148
                status = 0;                                                 // 402ED14C
            }
        }

        if (status == 0) {  // 402ED150/402ED154
            // 402ED160/402ED164/402ED16C `movn v0,v1,a0` -- 4 when *(obj+2168) is set, else 2.
            return (*reinterpret_cast<std::int32_t*>(mpegObj + 2168) != 0) ? 4 : 2;
        }

        if (mbLeft == 0) {                                            // 402ED158/402ED170
            if (_sceMpegPeepBit(objAddr, 23) == 0) {                  // 402ED17C/180/184
                *reinterpret_cast<std::int32_t*>(mpegObj + 300) = 0;  // 402ED188
                return 3;                                             // 402ED19C/402ED1A0
            }
            if (*reinterpret_cast<std::int32_t*>(mpegObj + 300) != 0) {  // 402ED18C/402ED190
                *reinterpret_cast<std::int32_t*>(mpegObj + 300) = 0;     // 402ED198
                return 3;                                                // 402ED19C/402ED1A0
            }
            mbLeft = _sceMpegMbAddressIncrement(mpegObj);                // 402ED1A4/402ED1B4
            if (*reinterpret_cast<std::int32_t*>(mpegObj + 300) != 0) {  // 402ED1AC/402ED1B0
                *reinterpret_cast<std::int32_t*>(mpegObj + 300) = 0;     // 402ED218
                return 1;                                                // 402ED21C/402ED220
            }
        }

        if (!(mbAddr < mbCount)) {               // 402ED1B8/1BC/1C0
            _sceMpegError(
                objAddr, static_cast<std::int32_t>(cell::manager::mpegErrTooManyMacroblocks));  // 402ED1C8..402ED1D4
            return 2;                            // 402ED1D8/402ED1DC
        }

        if (mbLeft == 1) {  // 402ED1E0/402ED1E4
            // 402ED208: a1/a2/a3 = &mbType/&mvFormat/&conceal, t0/t1/t2 = mv/mvFlags/dmv.
            if (mpegDecodeMacroblockModes(mpegObj, &mbType, &mvFormat, &conceal, mv, mvFlags, dmv) ==
                0) {                                                  // 402ED210
                *reinterpret_cast<std::int32_t*>(mpegObj + 300) = 0;  // 402ED218
                return 1;                                             // 402ED21C/402ED220
            }
        } else {
            // 402ED234: a1 = mv, a2 = &mvFormat, a3 = mvFlags, t0 = &mbType.  t2 is NOT an
            // argument -- nothing on this path writes it, and the callee's 0x402EE4D8
            // `mult t2,v0,v1` writes it before any read.
            if (mpegSkipMacroblocks(mpegObj, reinterpret_cast<std::uint32_t*>(mv),
                                       reinterpret_cast<std::uint32_t*>(&mvFormat),
                                       reinterpret_cast<std::uint32_t*>(mvFlags),
                                       reinterpret_cast<std::uint32_t*>(&mbType)) == 0) {  // 402ED23C
                *reinterpret_cast<std::int32_t*>(mpegObj + 300) = 0;                       // 402ED270
                return 2;                                                                  // 402ED274/402ED278
            }
        }

        // 402ED248..402ED264: a1 = mbAddr, a2 = mbLeft, a3 = mbType, t0 = mvFormat (all VALUES,
        // re-read from the frame), t1 = mv, t2 = mvFlags, t3 = dmv (all ADDRESSES).
        if (mpegMacroblockDecode(mpegObj, mbAddr, mbLeft, mbType, mvFormat, mv, mvFlags, dmv) == 0) {  // 402ED268
            *reinterpret_cast<std::int32_t*>(mpegObj + 300) = 0;                                          // 402ED270
            return 2;  // 402ED274/402ED278
        }

        if (mbAddr != 0) {  // 402ED27C
            // 402ED284 loads *(obj+2080) BEFORE the call and 402ED290 xors it in the delay slot.
            const std::int32_t prev = *reinterpret_cast<std::int32_t*>(mpegObj + 2080);
            mpegMotionCompensate(mpegObj, prev ^ 1);  // 402ED28C
        }
        // 402ED280 / 402ED298 re-read *(obj+2080) HERE, after the call, on both arms.
        *reinterpret_cast<std::int32_t*>(mpegObj + 2080) =
            *reinterpret_cast<std::int32_t*>(mpegObj + 2080) ^ 1;  // 402ED2A4/402ED2B0
        mbAddr = mbAddr + 1;                                       // 402ED29C/402ED2A8
        mbLeft = mbLeft - 1;                                       // 402ED2AC/402ED2B8
    }
}

}  // namespace manager

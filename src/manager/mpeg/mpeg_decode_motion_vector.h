#pragma once

#include <cstdint>

#include "../video/mpeg_backend.h"  // _sceMpegWaitIpuIdle64
#include "mpeg_next_bit.h"          // _sceMpegNextBit (0x402EE268)

namespace manager {

// Exact port of mpegDecodeMotionVector (RETAIL MANAGER 0x402FA618)
// Name invented: not in the binary
// UPGRADED: mods -- mpegDecodeMotionVector is hookable
inline void mpegDecodeMotionVector(std::uint8_t* mpegObj, std::int32_t* mv, std::int32_t* out, std::int32_t rSize0,
                                   std::int32_t rSize1, std::int32_t decodeDmv, std::int32_t halveField,
                                   std::int32_t fullPel) {
    AOM_MOD_HOOK(mpegDecodeMotionVector, mpegObj, mv, out, rSize0, rSize1, decodeDmv, halveField, fullPel);
    const std::int32_t objAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(mpegObj));

    waitIpuIdle(mpegObj);
    ::kernel::ipu::mmioWrite32(0x10002000u, 0x38000000u);
    *reinterpret_cast<std::int32_t*>(mpegObj + 2088) = 0;
    *reinterpret_cast<std::int32_t*>(mpegObj + 2092) = static_cast<std::int32_t>(0x30000000u);  // 402ED358
    std::int64_t vdec = _sceMpegWaitIpuIdle64(objAddr);                                         // 402ED354
    std::int32_t ipuBp = static_cast<std::int32_t>(::kernel::ipu::mmioRead32(0x10002020u));
    std::int64_t ipuTop = static_cast<std::int64_t>(::kernel::ipu::mmioRead64(0x10002030u));
    *reinterpret_cast<std::int32_t*>(mpegObj + 2120) = static_cast<std::int32_t>(ipuTop);               // 402ED384
    *reinterpret_cast<std::int32_t*>(mpegObj + 2124) = (ipuTop >= 0) ? 32 : ((0 - (ipuBp & 31)) & 31);  // 402ED388..39C
    *reinterpret_cast<std::int32_t*>(mpegObj + 300) = (static_cast<std::int32_t>(vdec) == 0) ? 1 : 0;   // 402ED3A4..3B4
    std::int32_t motionCode =
        static_cast<std::int16_t>(static_cast<std::uint16_t>(static_cast<std::uint64_t>(vdec)));  // 402ED3A0/3B0/3BC

    std::int32_t residual = 0;                        // 402ED3C4/3DC
    if (rSize0 != 0 && motionCode != 0) {             // 402ED3B8/3C0
        residual = _sceMpegNextBit(mpegObj, rSize0);  // 402ED3CC/3D8
    }

    {
        const std::int32_t range = 16 << rSize0;  // 402ED3E4/3E8
        std::int32_t pred = mv[0];                // 402ED3E0
        if (fullPel != 0)
            pred >>= 1;                                                   // 402ED3EC/3F4 movn
        if (motionCode > 0) {                                             // 402ED3F0
            pred = pred + 1 + (((motionCode - 1) << rSize0) + residual);  // 402ED3F8..408
            if (pred >= range)
                pred -= range << 1;                                      // 402ED40C..420
        } else if (motionCode < 0) {                                     // 402ED424
            pred = pred - 1 - ((((~motionCode)) << rSize0) + residual);  // 402ED42C..440
            if (pred < -range)
                pred += range << 1;  // 402ED444..450
        }
        mv[0] = (fullPel != 0) ? (pred << 1) : pred;  // 402ED454/458/460
    }

    // ---- VDEC dmvector, first component (0x402ED464..0x402ED4F0) ---------------------------
    if (decodeDmv != 0) {  // 402ED45C
        waitIpuIdle(mpegObj);
        ::kernel::ipu::mmioWrite32(0x10002000u, 0x3C000000u);
        *reinterpret_cast<std::int32_t*>(mpegObj + 2088) = 0;
        *reinterpret_cast<std::int32_t*>(mpegObj + 2092) = static_cast<std::int32_t>(0x30000000u);  // 402ED48C
        vdec = _sceMpegWaitIpuIdle64(objAddr);                                                      // 402ED488
        ipuBp = static_cast<std::int32_t>(::kernel::ipu::mmioRead32(0x10002020u));
        ipuTop = static_cast<std::int64_t>(::kernel::ipu::mmioRead64(0x10002030u));
        *reinterpret_cast<std::int32_t*>(mpegObj + 2120) = static_cast<std::int32_t>(ipuTop);  // 402ED4B8
        *reinterpret_cast<std::int32_t*>(mpegObj + 2124) =
            (ipuTop >= 0) ? 32 : ((0 - (ipuBp & 31)) & 31);  // 402ED4BC..4D0
        *reinterpret_cast<std::int32_t*>(mpegObj + 300) =
            (static_cast<std::int32_t>(vdec) == 0) ? 1 : 0;  // 402ED4D8..4E8
        out[0] = static_cast<std::int16_t>(
            static_cast<std::uint16_t>(static_cast<std::uint64_t>(vdec)));  // 402ED4D4/4E4/4EC/4F0
    }

    waitIpuIdle(mpegObj);
    ::kernel::ipu::mmioWrite32(0x10002000u, 0x38000000u);
    *reinterpret_cast<std::int32_t*>(mpegObj + 2088) = 0;
    *reinterpret_cast<std::int32_t*>(mpegObj + 2092) = static_cast<std::int32_t>(0x30000000u);  // 402ED51C
    vdec = _sceMpegWaitIpuIdle64(objAddr);                                                      // 402ED518
    ipuBp = static_cast<std::int32_t>(::kernel::ipu::mmioRead32(0x10002020u));
    ipuTop = static_cast<std::int64_t>(::kernel::ipu::mmioRead64(0x10002030u));
    *reinterpret_cast<std::int32_t*>(mpegObj + 2120) = static_cast<std::int32_t>(ipuTop);               // 402ED548
    *reinterpret_cast<std::int32_t*>(mpegObj + 2124) = (ipuTop >= 0) ? 32 : ((0 - (ipuBp & 31)) & 31);  // 402ED54C..560
    *reinterpret_cast<std::int32_t*>(mpegObj + 300) = (static_cast<std::int32_t>(vdec) == 0) ? 1 : 0;   // 402ED568..578
    motionCode =
        static_cast<std::int16_t>(static_cast<std::uint16_t>(static_cast<std::uint64_t>(vdec)));  // 402ED564/574/580

    residual = 0;                                     // 402ED59C
    if (rSize1 != 0 && motionCode != 0) {             // 402ED57C/584
        residual = _sceMpegNextBit(mpegObj, rSize1);  // 402ED58C/598
    }

    {
        if (halveField != 0)
            mv[1] >>= 1;                          // 402ED5A8..5B0
        std::int32_t pred = mv[1];                // 402ED5A4/5B4
        const std::int32_t range = 16 << rSize1;  // 402ED5B8/5BC
        if (fullPel != 0)
            pred >>= 1;                                                   // 402ED5C4/5CC movn
        if (motionCode > 0) {                                             // 402ED5C8
            pred = pred + 1 + (((motionCode - 1) << rSize1) + residual);  // 402ED5D0..5E0
            if (pred >= range)
                pred -= range << 1;                                      // 402ED5E4..5F8
        } else if (motionCode < 0) {                                     // 402ED5FC
            pred = pred - 1 - ((((~motionCode)) << rSize1) + residual);  // 402ED604..618
            if (pred < -range)
                pred += range << 1;  // 402ED61C..628
        }
        mv[1] = (fullPel != 0) ? (pred << 1) : pred;  // 402ED62C/630/638
        if (halveField != 0)
            mv[1] <<= 1;  // 402ED63C..644
    }

    // ---- VDEC dmvector, second component (0x402ED648..0x402ED6DC) --------------------------
    if (decodeDmv != 0) {  // 402ED648
        waitIpuIdle(mpegObj);
        ::kernel::ipu::mmioWrite32(0x10002000u, 0x3C000000u);
        *reinterpret_cast<std::int32_t*>(mpegObj + 2088) = 0;
        *reinterpret_cast<std::int32_t*>(mpegObj + 2092) = static_cast<std::int32_t>(0x30000000u);  // 402ED678
        vdec = _sceMpegWaitIpuIdle64(objAddr);                                                      // 402ED674
        ipuBp = static_cast<std::int32_t>(::kernel::ipu::mmioRead32(0x10002020u));
        ipuTop = static_cast<std::int64_t>(::kernel::ipu::mmioRead64(0x10002030u));
        *reinterpret_cast<std::int32_t*>(mpegObj + 2120) = static_cast<std::int32_t>(ipuTop);  // 402ED6A4
        *reinterpret_cast<std::int32_t*>(mpegObj + 2124) =
            (ipuTop >= 0) ? 32 : ((0 - (ipuBp & 31)) & 31);  // 402ED6A8..6BC
        *reinterpret_cast<std::int32_t*>(mpegObj + 300) =
            (static_cast<std::int32_t>(vdec) == 0) ? 1 : 0;  // 402ED6CC..6D4
        out[1] = static_cast<std::int16_t>(
            static_cast<std::uint16_t>(static_cast<std::uint64_t>(vdec)));  // 402ED6C0/6D0/6D8/6DC
    }
}

}  // namespace manager

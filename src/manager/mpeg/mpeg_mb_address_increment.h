#pragma once

#include <cstdint>

#include "../video/mpeg_backend.h"  // _sceMpegWaitIpuIdle64, _sceMpegPeepBit,
                                    // _sceMpegError1, _sceMpegFlushBuf

namespace manager {

// Exact port of _sceMpegMbAddressIncrement (RETAIL MANAGER 0x402FB138)
inline std::int32_t _sceMpegMbAddressIncrement(std::uint8_t* mpegObj) {
    const std::int32_t objAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(mpegObj));
    std::int32_t total = 0;  // 402EDE2C s2 = 0

    for (;;) {
        waitIpuIdle(mpegObj);
        ::kernel::ipu::mmioWrite32(0x10002000u, 0x30000000u);  // VDEC, macroblock address increment
        *reinterpret_cast<std::int32_t*>(mpegObj + 2092) = static_cast<std::int32_t>(0x30000000u);
        *reinterpret_cast<std::int32_t*>(mpegObj + 2088) = 0;
        const std::int64_t vdec = _sceMpegWaitIpuIdle64(objAddr);
        const std::int32_t ipuBp = static_cast<std::int32_t>(::kernel::ipu::mmioRead32(0x10002020u));
        const std::int64_t ipuTop = static_cast<std::int64_t>(::kernel::ipu::mmioRead64(0x10002030u));
        *reinterpret_cast<std::int32_t*>(mpegObj + 2120) = static_cast<std::int32_t>(ipuTop);  // 402EDE8C
        *reinterpret_cast<std::int32_t*>(mpegObj + 2124) =
            (ipuTop >= 0) ? 32 : ((32 - (ipuBp & 31)) & 31);  // 402EDE88..402EDEA4
        const std::int32_t code =
            static_cast<std::int16_t>(static_cast<std::uint16_t>(static_cast<std::uint64_t>(vdec)));  // 402EDEA8/B4/BC
        *reinterpret_cast<std::int32_t*>(mpegObj + 300) =
            (static_cast<std::int32_t>(vdec) == 0) ? 1 : 0;  // 402EDEAC/B8/C8

        if (code == 34) {  // 402EDEC4 -> 402EDF28
            continue;      // v0 = 1 at 402EDF2C
        }
        // 402EDECC `sltiu v0,s0,35` is an UNSIGNED compare of a sign-extended value, so a
        // negative code falls to the 402EDEE8 arm, not this one.
        if (code >= 0 && code < 35) {  // 402EDECC/D0
            if (code != 0) {           // 402EDED8
                total += code;         // 402EDEE4
                return total;          // 402EDEE0 -> 402EDF50
            }
            const std::int32_t peek = _sceMpegPeepBit(objAddr, 11);  // 402EDEFC/F00/F04
            // 402EDF0C / 402EDF14: both failures reach the same report at 402EDF34.
            if (*reinterpret_cast<std::int32_t*>(mpegObj + 2136) != 0 && peek == 15) {
                _sceMpegFlushBuf(objAddr, 11);  // 402EDF20/F24
                continue;                       // 402EDF28, v0 = 1
            }
            _sceMpegError1(objAddr, static_cast<std::int32_t>(cell::manager::mpegErrMbAddressIncrement),
                           code);                                 // 402EDF34/F38/F3C
            *reinterpret_cast<std::int32_t*>(mpegObj + 300) = 1;  // 402EDF4C
            return 1;                                             // 402EDF44/F48
        }
        if (code != 35) {   // 402EDEE8 (branch-likely)
            total += code;  // 402EDEEC
            return total;   // -> 402EDF50
        }
        total += 33;  // 402EDEF8
        continue;     // 402EDEF4, v0 = 1
    }
}

}  // namespace manager

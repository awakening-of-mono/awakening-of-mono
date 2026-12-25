#pragma once

#include <cstdint>

#include "mpeg_start_to_spr_dma_chain.h"  // mpegStartToSprDmaChain
#include "../video/mpeg_backend.h"        // _sceMpegError1
#include "mpeg_slice_decode_loop.h"

namespace manager {

// Exact port of mpegMacroblockDecode (RETAIL MANAGER 0x402F97B0)
// Name invented: not in the binary
// UPGRADED: mods -- mpegMacroblockDecode is hookable
inline int32_t mpegMacroblockDecode(uint8_t* arg_a0, int32_t arg_a1, int32_t arg_a2, int32_t arg_a3, int32_t arg_t0,
                                       const int32_t* arg_t1, const int32_t* arg_t2, const int32_t* arg_t3) {
    AOM_MOD_HOOK(mpegMacroblockDecode, arg_a0, arg_a1, arg_a2, arg_a3, arg_t0, arg_t1, arg_t2, arg_t3);
    uint8_t* const s0 = arg_a0;       // 402EC4A4
    const int32_t s8 = arg_a2;        // 402EC48C
    const int32_t s5 = arg_a3;        // 402EC49C
    const int32_t sp0 = s5 & 0x0001;  // 402EC4AC/C4C0, re-read from the frame at 402EC60C

    // 402EC4C8 `beql v0,zero` with `break` in its delay slot is the compiler's divide-by-zero
    // trap, not control flow; the host division is left as-is.
    const int32_t divisor = *reinterpret_cast<const int32_t*>(s0 + 316);  // 402EC4BC
    const int32_t s7 = arg_a1 / divisor;                                  // 402EC4D8 mflo
    const int32_t s6 = arg_a1 % divisor;                                  // 402EC4D4 mfhi

    uint8_t* s1;  // s0 + 1752
    uint8_t* s2;  // s0 + 1748
    uint8_t* s3;  // s0 + 1744
    uint8_t* s4;  // s0 + 1736

    if (sp0 != 0) {                                                          // 402EC4E4
        const int32_t plane = *reinterpret_cast<const int32_t*>(s0 + 2080);  // 402EC4EC
        s1 = s0 + 1752;                                                      // 402EC4F0
        s2 = s0 + 1748;                                                      // 402EC4F4
        s3 = s0 + 1744;                                                      // 402EC4F8
        s4 = s0 + 1736;                                                      // 402EC4FC
        while ((::kernel::ipu::mmioRead32(0x1000D400u) & 0x100u) != 0) {
        }
        *reinterpret_cast<int32_t*>(s1 + plane * 320) = 0;  // 402EC520/24/2C
    } else {
        if (static_cast<uint32_t>(arg_t0 - 1) >= 3u) {  // 402EC530..38
            _sceMpegError1(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s0)),
                           static_cast<std::int32_t>(cell::manager::mpegErrMotionTypeIgnored), arg_t0);   // 402EC54C
            *reinterpret_cast<int32_t*>(s0 + 300) = 1;                                                       // 402EC560
            return 0;  // 402EC558/5C
        }
        mpegSliceDecodeLoop(s0, s6 << 4, s7 << 4, s5, arg_t0, arg_t1, arg_t2, arg_t3);  // 402EC564
        s1 = s0 + 1752;                                                                    // 402EC570
        s2 = s0 + 1748;                                                                    // 402EC574
        s3 = s0 + 1744;                                                                    // 402EC578
        s4 = s0 + 1736;                                                                    // 402EC57C
        while ((::kernel::ipu::mmioRead32(0x1000D400u) & 0x100u) != 0) {
        }
        mpegStartToSprDmaChain(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(s0)));  // 402EC5A4
        const int32_t plane = *reinterpret_cast<const int32_t*>(s0 + 2080);                      // 402EC5AC
        *reinterpret_cast<int32_t*>(s1 + plane * 320) = 1;                                       // 402EC5B8/BC/C0
    }

    if (s8 == 1 && (s5 & 0x0002) != 0) {                                     // 402EC5C8/D4
        const int32_t plane = *reinterpret_cast<const int32_t*>(s0 + 2080);  // 402EC5DC
        *reinterpret_cast<int32_t*>(s2 + plane * 320) = s8;                  // 402EC5EC
    } else {
        const int32_t plane = *reinterpret_cast<const int32_t*>(s0 + 2080);  // 402EC5CC/F0
        *reinterpret_cast<int32_t*>(s2 + plane * 320) = 0;                   // 402EC600
    }

    {
        const int32_t plane = *reinterpret_cast<const int32_t*>(s0 + 2080);  // 402EC604
        *reinterpret_cast<int32_t*>(s3 + plane * 320) = sp0;                 // 402EC61C
    }

    const int32_t mode = *reinterpret_cast<const int32_t*>(s0 + 388);        // 402EC620
    if (mode == 3) {                                                         // 402EC624
        const int32_t plane = *reinterpret_cast<const int32_t*>(s0 + 2080);  // 402EC62C
        // 4013c634 `lw a1,464(s0)` -- 4-byte field; was an 8-byte host read.
        const int32_t* const p = ::kernel::ps2mem::ps2ptr<const int32_t>(
            static_cast<std::uint32_t>(*reinterpret_cast<const uint32_t*>(s0 + 464)));  // 402EC634
        *reinterpret_cast<int32_t*>(s4 + plane * 320) = p[0] + (s6 * p[4] + s7) * 384;  // 402EC63C..5C
    } else {
        // 4013c668/4013c664 `lw v0,496(s0)` / `lw v0,480(s0)` -- 4-byte; were 8-byte host reads.
        const int32_t* const p =
            (mode == 2) ? reinterpret_cast<const int32_t*>(
                              static_cast<uintptr_t>(*reinterpret_cast<const uint32_t*>(s0 + 496)))  // 402EC668
                        : reinterpret_cast<const int32_t*>(
                              static_cast<uintptr_t>(*reinterpret_cast<const uint32_t*>(s0 + 480)));  // 402EC664
        const int32_t plane = *reinterpret_cast<const int32_t*>(s0 + 2080);                           // 402EC674
        *reinterpret_cast<int32_t*>(s4 + plane * 320) = p[0] + (s6 * p[4] + s7) * 384;                // 402EC66C..98
    }
    return 1;  // 402EC69C
}

}  // namespace manager

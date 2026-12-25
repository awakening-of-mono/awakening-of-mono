#pragma once

#include "../kernel_decls.h"
#include "ios_dc_struct.h"
#include <intrin.h>

namespace kernel {

inline void _iosPushDC(int32_t dc, int32_t chainSub) {
    std::int32_t* depth = &dcStackDepth();
    std::int32_t* stack = ::dcStack();
    const std::int32_t d = *depth;
    *depth = d + 1;             // 400124d4 / 400124dc
    stack[d] = dc;              // 400124e8
    iosDlChainTailCurrent(dc);  // 400124ec, a0 still = the first argument
    const IosDC* const p = ::kernel::ps2mem::ps2ptr<const IosDC>(static_cast<std::uint32_t>(dc));
    if ((p->flagsLo & 1) != 0 && chainSub != 0) {
        iosDlChainTailCurrent(dc + 0xD0);  // 4001250c / 40012510
    }
    ::currentDC() = dc;  // 4001251c
}

}  // namespace kernel

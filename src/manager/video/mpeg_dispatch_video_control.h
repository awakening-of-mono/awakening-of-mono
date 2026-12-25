#pragma once
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"  // ps2ptr -- *(mpegObj+0x40) is dereferenced unguarded

namespace manager {

// Forward declarations for ported MANAGER video functions
int32_t mpegVideoControl(uint8_t* playerObj, int32_t rangeStart, int32_t rangeEnd);
int32_t mpegVideoAdvancedControl(uint8_t* playerObj, int32_t rangeStart, int32_t rangeEnd);

// Exact port of mpegDispatchVideoControl (PREVIEW MANAGER 0x402E74F0)
// Name invented: not in the binary
// UPGRADED: mods -- mpegDispatchVideoControl is hookable
inline int32_t mpegDispatchVideoControl(uint8_t* mpegObj, int32_t rangeStart, int32_t rangeEnd) {
    AOM_MOD_HOOK(mpegDispatchVideoControl, mpegObj, rangeStart, rangeEnd);
    uint8_t* const a3 = mpegObj;  // 401374f4 daddu a3,a0,zero

    const uint32_t decoderAddr =  // 40137500 lw a0,64(a3)
        *reinterpret_cast<const uint32_t*>(a3 + 0x40);

    const int32_t kind = *::kernel::ps2mem::ps2ptr<int32_t>(  // 40137504 lw v0,388(a0)
        decoderAddr + 0x184u);

    if (kind == 3) {                                        // 40137508 beq v0,v1 (v1=3)
        return mpegVideoControl(a3, rangeStart, rangeEnd);  // 40137520 jal 0x402E6DD8
    }
    return mpegVideoAdvancedControl(a3, rangeStart, rangeEnd);  // 40137510 jal 0x402E6F48
}

}  // namespace manager

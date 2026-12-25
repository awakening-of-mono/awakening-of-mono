#pragma once
#include "gcmaingp_task_decl.h"

namespace gamecore {

// Exact port of initializeStructWithZeroBuffer (PREVIEW GAMECORE 0x4010D3F8)
// Name invented: not in the binary
// UPGRADED: mods -- initializeStructWithZeroBuffer is hookable
inline void initializeStructWithZeroBuffer(uint32_t* yawPitchCntrl) {
    AOM_MOD_HOOK(initializeStructWithZeroBuffer, yawPitchCntrl);
    *yawPitchCntrl = 0;
    std::memset(yawPitchCntrl + 1, 0, 0x28);
}

}  // namespace gamecore

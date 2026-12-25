#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of PauseStageBoundaryManager (PREVIEW GAMECORE 0x4012a278)
// UPGRADED: mods -- PauseStageBoundaryManager is hookable
inline void PauseStageBoundaryManager(int pause) {
    AOM_MOD_HOOK(PauseStageBoundaryManager, pause);
    stageBoundaryPause() = pause;
    if (pause != 0)
        return;  // 0x4012a27c bne a0,zero,0x4012a2fc
    const std::uint64_t* src = &stageBoundaryInitRecord();
    std::uint64_t* dstA =
        ::kernel::ps2mem::ps2ptr<std::uint64_t>(static_cast<std::uint32_t>(cell::gamecore::stageBoundaryPlayerCtx));
    std::uint64_t* dstB = &stageBoundaryCameraCtx();
    for (int i = 0; i < 8; ++i) {  // offsets 0,8,16,24,32,40,48,56 (incl. +56 first in binary)
        dstA[i] = src[i];
        dstB[i] = src[i];
    }
}

}  // namespace gamecore

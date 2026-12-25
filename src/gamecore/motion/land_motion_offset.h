#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of getLandMotionOffset (PREVIEW GAMECORE 0x401E4F30):
// UPGRADED: mods -- getLandMotionOffset is hookable
inline void getLandMotionOffset(int32_t birdWork, uint32_t* outOffset) {
    AOM_MOD_HOOK(getLandMotionOffset, birdWork, outOffset);
    uint32_t offsetY = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(birdWork + 0xf4));
    uint32_t offsetZ = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(birdWork + 0xf8));
    uint32_t offsetW = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(birdWork + 0xfc));
    outOffset[0] = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(birdWork + 0xf0));
    outOffset[1] = offsetY;
    outOffset[2] = offsetZ;
    outOffset[3] = offsetW;
}

}  // namespace gamecore

#include "../boss/bird.h"
// === end transitional wrapper ===

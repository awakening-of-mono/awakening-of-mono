#pragma once
// Exact port of wormResetAttainLimitSeeds (PREVIEW GAMECORE 0x401F3168)
// Name invented: not in the binary

#include <cstdint>
#include "../../motion/move_ctrl_work_struct.h"

inline void wormResetAttainLimitSeeds(std::uint8_t* work) {
    // 0x4020F890, XFF sect 8 (PROGBITS) -- the R5900 most-positive float, a min-search seed.
    constexpr std::uint32_t kMaxFiniteFloatBits = 0x7FFFFFFFu;

    ::gamecore::WormCtrlWork* const workObj = reinterpret_cast<::gamecore::WormCtrlWork*>(work);
    workObj->bestAttainPos[3] = 1.0f;
    reinterpret_cast<std::uint32_t&>(workObj->bestAttainPos[2]) = kMaxFiniteFloatBits;
    workObj->approachLocked = 0;
    workObj->attainReached = 0;
    workObj->bestAttainDist = 0.0f;
    reinterpret_cast<std::uint32_t&>(workObj->bestAttainPos[0]) = kMaxFiniteFloatBits;
    reinterpret_cast<std::uint32_t&>(workObj->bestAttainPos[1]) = kMaxFiniteFloatBits;
}

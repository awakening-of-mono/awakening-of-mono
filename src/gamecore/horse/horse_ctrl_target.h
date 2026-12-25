#pragma once

// Exact port of resetHorseCtrlTarget (RETAIL GAMECORE 0x4020B278)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EBC38 -- script control work offsets

#include <cstdint>
#include <cstring>
#include "../motion/move_ctrl_work_struct.h"

namespace gamecore {

inline void resetHorseCtrlTarget(uint8_t* horseCtrlRaw) {
    ::gamecore::HorseCtrlWork* const workObj = reinterpret_cast<::gamecore::HorseCtrlWork*>(horseCtrlRaw);
    uint32_t f0_bits, f1_bits;

    f1_bits = 0x7fffffffu;

    f0_bits = 0xffffffffu;

    std::memcpy(workObj->lastPassagePos, workObj->base.passagePos, 16);

    reinterpret_cast<uint32_t&>(workObj->peakInterpSpeed) = f0_bits;

    reinterpret_cast<uint32_t&>(workObj->timeSincePeak) = f1_bits;

    reinterpret_cast<uint32_t&>(workObj->prevSteerAngle) = f1_bits;

    workObj->peakMotionSpeed = 0.0f;

    workObj->approachLocked = 0;

    std::memcpy(workObj->steerTargetPos, ::fltMaxVector, 16);
}

}  // namespace gamecore

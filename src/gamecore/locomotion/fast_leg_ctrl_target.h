#pragma once

// Exact port of resetFastLegCtrlTarget (PREVIEW GAMECORE 0x401E8A40)
// Name invented: not in the binary

// Exact port of fastLegCtrlIsTargetObj (PREVIEW GAMECORE 0x401E8A80)
// Name invented: not in the binary

#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../motion/move_ctrl_work_struct.h"

namespace gamecore {

inline void resetFastLegCtrlTarget(uint8_t* fastLegCtrlRaw) {
    FastLegCtrlWork* const work = reinterpret_cast<FastLegCtrlWork*>(fastLegCtrlRaw);
    uint32_t f0_bits, f1_bits;

    f1_bits = 0x7fffffffu;

    f0_bits = 0xffffffffu;

    // 401e8a50-401e8a5c: lq v0,16(a0) / sq v0,96(a0)
    std::memcpy(work->lastPassagePos, work->base.passagePos, 16);

    reinterpret_cast<std::uint32_t&>(work->peakInterpSpeed) = f0_bits;

    reinterpret_cast<std::uint32_t&>(work->timeSincePeak) = f1_bits;

    reinterpret_cast<std::uint32_t&>(work->prevSteerAngle) = f1_bits;

    reinterpret_cast<std::uint32_t&>(work->peakMotionSpeed) = 0;

    work->approachLocked = 0;

    // 401e8a74-401e8a7c: lq v0,0(fltMaxVector) / sq v0,256(a0) (delay slot)
    std::memcpy(work->steerTargetPos, ::fltMaxVector, 16);
}

inline bool fastLegCtrlIsTargetObj(uint8_t* tmpRaw) {
    using ::kernel::ps2mem::ps2ptr;
    const FastLegTmpWork* const tmp = reinterpret_cast<const FastLegTmpWork*>(tmpRaw);
    const FastLegCtrlWork* const fast = tmp->fastLegCtrlWork.get();
    const uint32_t curMotion = *ps2ptr<const uint32_t>(tmp->base.animationClass.addr);
    if (fast->fastTurnMotionR == curMotion || fast->fastTurnMotionL == curMotion || fast->stopTurnMotion == curMotion ||
        fast->stopTurnMotionL == curMotion || fast->runStopTurnMotion0 == curMotion ||
        fast->runStopTurnMotion1 == curMotion)
        return true;
    return false;
}

}  // namespace gamecore

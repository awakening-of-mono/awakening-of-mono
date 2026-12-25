#pragma once

#include <cstddef>
#include <cstdint>

// Filled by retail PredictMotionChangeState and setupAnimationSlot. The caller's frame holds it at sp+0, s0 saved at
// sp+0x30 (0x40257180); the last member written is +0x28, so no sizeof is asserted.
namespace manager {

struct MotionChangeState {
    std::int32_t requestedMotion;  // guess
    std::uint32_t controlMode;  // guess
    std::int32_t shiftFound;    // guess
    float shiftTime;            // guess
    float shiftFrame;           // guess
    std::uint32_t nextMotion;   // guess
    std::uint32_t shiftKind;    // guess
    std::uint32_t interpFrames;      // guess
    std::uint32_t shiftCallback;     // guess
    std::uint32_t shiftCallbackArg;  // guess
    std::int32_t shiftByFrame;       // guess
};
static_assert(offsetof(MotionChangeState, requestedMotion) == 0x0);
static_assert(offsetof(MotionChangeState, controlMode) == 0x4);
static_assert(offsetof(MotionChangeState, shiftFound) == 0x8);
static_assert(offsetof(MotionChangeState, shiftTime) == 0xC);
static_assert(offsetof(MotionChangeState, shiftFrame) == 0x10);
static_assert(offsetof(MotionChangeState, nextMotion) == 0x14);
static_assert(offsetof(MotionChangeState, shiftKind) == 0x18);
static_assert(offsetof(MotionChangeState, interpFrames) == 0x1C);
static_assert(offsetof(MotionChangeState, shiftCallback) == 0x20);
static_assert(offsetof(MotionChangeState, shiftCallbackArg) == 0x24);
static_assert(offsetof(MotionChangeState, shiftByFrame) == 0x28);

}  // namespace manager

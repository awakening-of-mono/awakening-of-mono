#pragma once

#include <cstddef>

namespace manager {

// The sheet record SetCharacterObjMotionJumpSpeedLimit's back-reference resolves to; applyMotionJumpSpeedLimitHook
// reads these six floats. Loaded data: the sheet type gives the record size, so no sizeof assert.
struct MotionJumpSpeedLimit {
    float softSpeed;   // cvt.w.s: the speed above which velocity is scaled  // guess
    float speedScale;  // guess
    float maxSpeed;    // guess
    float softRotDeg;  // degrees; scaled by pi/180  // guess
    float rotScale;    // guess
    float maxRot;      // guess
};
static_assert(offsetof(MotionJumpSpeedLimit, softSpeed) == 0x0);
static_assert(offsetof(MotionJumpSpeedLimit, speedScale) == 0x4);
static_assert(offsetof(MotionJumpSpeedLimit, maxSpeed) == 0x8);
static_assert(offsetof(MotionJumpSpeedLimit, softRotDeg) == 0xC);
static_assert(offsetof(MotionJumpSpeedLimit, rotScale) == 0x10);
static_assert(offsetof(MotionJumpSpeedLimit, maxRot) == 0x14);

}  // namespace manager

#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// moveCtrlWallJudgeFunc's user argument, built on the stack by its three callers (moveCtrlClipCollisionDirect,
// the horse wall clip, chkCurveCollision): the inverse matrix, then the slope limit in degrees.
struct WallJudgeCtx {     // guess
    float invMatrix[16];  // guess
    float slopeLimitDeg;  // guess
};
static_assert(offsetof(WallJudgeCtx, invMatrix) == 0x0);
static_assert(offsetof(WallJudgeCtx, slopeLimitDeg) == 0x40);
static_assert(sizeof(WallJudgeCtx) == 0x44);

}  // namespace gamecore

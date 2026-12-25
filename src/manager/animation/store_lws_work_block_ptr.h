#pragma once

#include <cstdint>

namespace manager {

// Forward declaration
void GetMotionNodeQuaternionPosWithFlags(float* outQuat, float* outPos, float* outOptional, int32_t nameOrId,
                                         int nodeIdx, int flags);  // GetMotionNodeQuaternionPosWithFlags

}  // namespace manager

#include "../motion/motion_includes.h"
// === end transitional wrapper ===

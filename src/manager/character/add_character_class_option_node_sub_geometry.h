#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

// Forward declarations
extern "C" {
int32_t GetMotionNodeCount(int32_t motionPtr);
int32_t GetMotionNodeIndexByName(int32_t motionPtr, int32_t nodeIdx);
}

inline void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);

}  // namespace manager

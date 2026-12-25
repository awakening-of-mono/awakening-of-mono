#pragma once
#include <cstdint>
#include <cstring>
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint, ::ZeroVector

namespace manager {
int32_t GAMEUTIL_get_node_quaternion_posi_by_id(float* outQuat, float* outPos, int32_t obj, int64_t nodeId);
void GetOffsetPositionQuaternion(float* out, const float* pos, const float* offset, const float* quat);
}

namespace gamecore {

}  // namespace gamecore

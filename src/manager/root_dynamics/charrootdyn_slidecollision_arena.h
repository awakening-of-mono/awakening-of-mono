#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);

}  // namespace manager

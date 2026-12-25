#pragma once

#include "../../ios/isys_accessors.h"
#include "../../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

#include <cstdint>
#include <cmath>
#include "../../../kernel/math/vu0_intrinsics.h"

namespace gamecore {

// Minimum time step = 1/30 second (one frame at 30fps)
// Prevents division by zero in acceleration calculations.
// From decompilation: float constant 0.0333667 â‰ˆ 1/29.97
constexpr float AI_MIN_TIME_STEP = 0.0333667f;
}  // namespace gamecore

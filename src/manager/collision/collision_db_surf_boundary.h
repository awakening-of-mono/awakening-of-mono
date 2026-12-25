#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

// Forward-declare existing faithful port by its exact signature.
void GetCollisionDBSurfBoundary(float* out, const std::int32_t* collResult);

}  // namespace manager

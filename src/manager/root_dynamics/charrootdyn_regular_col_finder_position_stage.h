#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

// Forward-declare typed body from manager/collision/collision_and_character_includes.h.
void charrootdyn_getRegularColFinderPosition(float* output, std::uint8_t* obj, const float* quat, const float* pos);

}  // namespace manager

#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

void charrootdyn_restoreposition(uint8_t* out, uint8_t* obj, uint8_t* quat, uint8_t* pos, uint8_t* vec, int flag);

}  // namespace manager

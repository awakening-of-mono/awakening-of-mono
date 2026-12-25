#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

extern "C" {}  // extern "C"

namespace manager {

inline void charrootdyn_setkeepcolhitstatus(uint8_t* charClass, const int32_t* parentObjPtr, const float* basePos,
                                            const float* hitVec, const uint8_t* keepRec, float scale);

}  // namespace manager

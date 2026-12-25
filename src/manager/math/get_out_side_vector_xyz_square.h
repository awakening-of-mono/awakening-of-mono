#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

// Exact port of getOutSideVectorXYZSquare (PREVIEW MANAGER 0x4026b678):
//   Finds max of 3 floats at obj+[0x30,0x34,0x38], returns 3*max².
float getOutSideVectorXYZSquare(
    const uint8_t* obj);  // re-emit collapsed -> canonical in src/manager/lighting/fog_col_man.h (disasm-RE PICK_FAITHFUL)

}  // namespace manager

#pragma once

#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/kernel_decls.h"  // ::kernel:: math surface (iosGetATan2fExact, iosGetACosfExact)
#include "../../math/attain_pos_and_motion_property_xz.h"
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {

// Forward declarations for camera functions
//
// transformVectorWithNegation -- exact port of GAMECORE 0x401E5088.
// Declared here because this subsystem calls it.
void transformVectorWithNegation(uint8_t* tmpRaw, uint8_t* dir, uint8_t* outPos);
}  // namespace gamecore

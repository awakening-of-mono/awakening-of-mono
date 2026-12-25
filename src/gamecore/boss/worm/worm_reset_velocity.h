#pragma once

#include "../../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include "../../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

extern "C" void GetMotionMatrix(void* p1, void* p2, void* p3, void* p4, void* p5, void* p6);

// Forward declarations for nico_calcWormGenealogicalNodeHeadBase dependencies
extern "C" float getValueInterp(float a, float b, float c, float d);  // Interpolation

// External function declarations for SCRFuncSetObstacleWormCtrl
extern "C" {}

// --- Worm Control Work Setters (retail-only) ---

#include "../../nico/nico_common.h"

#include "../worm.h"
// === end transitional wrapper ===

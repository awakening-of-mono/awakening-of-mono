#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../audio/bgm.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

extern "C" {}

namespace gamecore {
// UNRECOVERABLE: obj's ORDER relative to the six floats (independent GPR/FP pools make
// every interleaving byte-identical on PS2).  CHOICE: obj first, as the
// definition (gameflow/gameflow_accessors.h) has it.
void gameflowSetPos(void* obj, float posX, float posY, float posZ, float rotYDeg, float rotXDeg, float rotZDeg);
}

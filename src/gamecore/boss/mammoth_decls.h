#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {

extern void bootTexAlphaAnim(float goalAlpha, float step, uint64_t ownerThread, uint64_t animWork);

}  // namespace gamecore

#include "../nico/nico_common.h"

#include "mammoth.h"
// === end transitional wrapper ===

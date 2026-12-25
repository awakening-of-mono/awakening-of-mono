#pragma once
#include <cstdint>
#include "../ios/isys_accessors.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"

namespace manager {
int GetCharacterClassInitParamNbOptionNodes(int objPtr);
}

namespace gamecore {

// (GetCharacterClassInitParamNbOptionNodes was declared here as `extern "C" ...(uint64_t)`, which
//  named a symbol nothing defines. Moved above `namespace gamecore` at the real spelling.)

// Forward declarations for unresolved dependencies
extern "C" {}

// External global data references
extern float g_neg_value_for_quat;  // At some address - loaded as negative value

// Forward declarations for motion analysis dependencies
extern "C" {}

// External global index reference
}  // namespace gamecore

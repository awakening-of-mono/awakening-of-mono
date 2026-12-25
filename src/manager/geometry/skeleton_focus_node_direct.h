#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

// The DldSysUndefSymbol word; the binary compares the loaded word, never its address.
namespace manager {
extern int DldSysUndefSymbol;
}

// Forward declarations for unknown MANAGER functions

extern int32_t objectManagerResourceInfo;

// Exact port of GetSkeletonFocusNodeDirect (PREVIEW MANAGER 0x4027e4a8):
//   Returns field at offset +0x8, or -1 if pointer is null.
int GetSkeletonFocusNodeDirect(
    int32_t ptr);

extern "C" int64_t SearchLayoutObjDefByName(int32_t param1, uint32_t param2);  // 0x4027e4c0

#include "../animation/animation.h"
// === end transitional wrapper ===

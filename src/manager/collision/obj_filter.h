#pragma once

#include <cstdint>

namespace manager {

// Exact port of objfilter (PREVIEW MANAGER 0x402a43f8):
// UPGRADED: mods -- objfilter is hookable
inline int32_t objfilter(int32_t a, int32_t b) {
    AOM_MOD_HOOK(objfilter, a, b);
    return (a ^ b) != 0 ? 1 : 0;
}

}  // namespace manager

#include "collision_db.h"
// === end transitional wrapper ===

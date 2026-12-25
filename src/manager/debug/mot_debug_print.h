#pragma once

#include <cstdint>

namespace manager {

// Exact port of motdebugprint (PREVIEW MANAGER 0x403100A4)
inline uint32_t motdebugprint = 0;

// Exact port of motdebugtarget (PREVIEW MANAGER 0x403100A8)
inline int32_t motdebugtarget = 0;

// Debug trigger callback storage (global at 0x403138dc)
static void (*g_debugTrigFunc)(void) = nullptr;

}  // namespace manager

#include "debug_includes.h"
// === end transitional wrapper ===

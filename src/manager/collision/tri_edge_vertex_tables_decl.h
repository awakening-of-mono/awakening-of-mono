#pragma once
#include <cstdint>

// MANAGER unnamed functions in 0x402a2000-0x402a2fff range

// Global lookup tables
namespace manager {
extern uint32_t triEdgeNextVertex[4];  // Index mapping table 1
extern uint32_t triEdgePrevVertex[4];  // Index mapping table 2
}  // namespace manager

#include "collision_db.h"
// === end transitional wrapper ===

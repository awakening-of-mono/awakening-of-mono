#pragma once

#include <cstdint>

namespace manager {

// Exact port of getJumpSpeedLimitEnableFlag (PREVIEW MANAGER 0x402538E0)
// UPGRADED: mods -- getJumpSpeedLimitEnableFlag is hookable
inline int* getJumpSpeedLimitEnableFlag() {
    AOM_MOD_HOOK(getJumpSpeedLimitEnableFlag);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::jumpSpeedLimitEnableFlag));
}

}  // namespace manager

#include "motion_includes.h"
// === end transitional wrapper ===

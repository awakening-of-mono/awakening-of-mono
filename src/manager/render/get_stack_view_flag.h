#pragma once

#include <cstdint>

namespace manager {

// Exact port of getStackViewFlag (PREVIEW MANAGER 0x402803C0)
// UPGRADED: mods -- getStackViewFlag is hookable
inline int* getStackViewFlag() {
    AOM_MOD_HOOK(getStackViewFlag);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::stackViewFlag));
}

}  // namespace manager

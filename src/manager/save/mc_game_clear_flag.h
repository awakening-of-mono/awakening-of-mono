#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"

namespace manager {

// Exact port of mcSetGameClearFlag (RETAIL MANAGER 0x402D1500)
// UPGRADED: mods -- mcSetGameClearFlag is hookable
inline void mcSetGameClearFlag() {
    AOM_MOD_HOOK(mcSetGameClearFlag);
    mcGameClearFlag() = 1;
}

// Exact port of mcGetGameClearFlag (RETAIL MANAGER 0x402D14F0)
// UPGRADED: mods -- mcGetGameClearFlag is hookable
inline int32_t mcGetGameClearFlag() {
    AOM_MOD_HOOK(mcGetGameClearFlag);
    return mcGameClearFlag();
}

}  // namespace manager

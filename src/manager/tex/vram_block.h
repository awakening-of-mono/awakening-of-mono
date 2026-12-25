#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"

namespace manager {

// Exact port of vramEnd (RETAIL MANAGER 0x40231290)
// UPGRADED: mods -- vramEnd is hookable
inline void vramEnd() {
    AOM_MOD_HOOK(vramEnd);
    ::kernel::iosFree(reinterpret_cast<void*>(static_cast<uintptr_t>(  // 40231294..a4
        vramNodeBlock())));                                            // vramInit's node block
}

// Exact port of vramDeleteBlock (RETAIL MANAGER 0x40231198)
// UPGRADED: mods -- vramDeleteBlock is hookable
inline void vramDeleteBlock(uint8_t* block) {
    AOM_MOD_HOOK(vramDeleteBlock, block);
    ::kernel::iosFree(block);
}

}  // namespace manager

#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"

namespace manager {

// Exact port of modelResetSurface (RETAIL MANAGER 0x4021E338)
// UPGRADED: mods -- modelResetSurface is hookable
inline void modelResetSurface(int32_t index) {
    AOM_MOD_HOOK(modelResetSurface, index);
    // RETAIL sect 6 + 0x62E8 = 0x4031F568 (reloc at retail 0x4021e340).
    uint32_t entry = static_cast<uint32_t>(index) * 4u + modelArray();
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(entry)) = 0;
}

// Exact port of modelResetLayer (RETAIL MANAGER 0x4021E350)
// UPGRADED: mods -- modelResetLayer is hookable
inline void modelResetLayer(int32_t index) {
    AOM_MOD_HOOK(modelResetLayer, index);
    // RETAIL sect 6 + 0x62EC = 0x4031F56C (reloc at retail 0x4021e358).
    uint32_t slot = static_cast<uint32_t>(index) * 4u + modelLayerArray();
    int32_t entry = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(slot));
    if (entry == 0)
        return;
    ::kernel::iosDlChainTail(index, entry);
}

}  // namespace manager

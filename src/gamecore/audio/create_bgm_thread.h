#pragma once

#include "../gamecore_cells_scalar.h"

namespace gamecore {

// Exact port of CreateBgmThread (RETAIL GAMECORE 0x40131058)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012D068 -- no thread: the BGM tick goes to adpcmScriptTickProc
// UPGRADED: mods -- CreateBgmThread is hookable
int32_t CreateBgmThread(int32_t partition) {
    AOM_MOD_HOOK(CreateBgmThread, partition);
    adpcmScriptTickProc() = static_cast<uint32_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::bgmScriptThreadEntry));
    std::memset(bgmSlots(), 0, 3 * sizeof(BgmSlot));
    return 0;
}

}  // namespace gamecore

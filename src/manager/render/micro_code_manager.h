#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>

namespace manager {

// Forward-declare frameState::vuSlots to avoid a circular include
// (graph_frame.h defines it inline and includes this file).
namespace frameState {
extern int32_t (&vuSlots)[0x20];
}

// Exact port of transMicroCode (RETAIL MANAGER 0x4029A530)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40290260 -- chains the FLUSHA packet before every program check
// UPGRADED: mods -- transMicroCode is hookable
inline void transMicroCode(int32_t microcodeId) {
    AOM_MOD_HOOK(transMicroCode, microcodeId);
    static const uint32_t* const tableBase = &MicroCode();

    int32_t* const cacheSlot = &frameState::vuSlots[::kernel::iosDlGetLayer()];
    // sect10 + 0x5630: a qwc-0 DMA `ret` tag carrying VIF FLUSHA.
    ::kernel::iosDlChainTailCurrent(static_cast<std::int32_t>(cell::manager::microCodeFlushTag));

    if (*cacheSlot != microcodeId) {
        ::kernel::iosDlChainTailCurrent(static_cast<int32_t>(tableBase[microcodeId]));
        *cacheSlot = microcodeId;
    }
}

// Exact port of resetMicroCodeManager (RETAIL MANAGER 0x4029A610)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402902C0 -- 32 layers, sentinel 13 (one past the 13-program table)
// UPGRADED: mods -- resetMicroCodeManager is hookable
inline void resetMicroCodeManager() {
    AOM_MOD_HOOK(resetMicroCodeManager);
    for (int i = 0; i < 32; i++) {
        frameState::vuSlots[i] = 13;
    }
}

// Exact port of getMicroCodeAddress (PREVIEW MANAGER 0x40290248):
// UPGRADED: mods -- getMicroCodeAddress is hookable
inline uint32_t getMicroCodeAddress(int index) {
    AOM_MOD_HOOK(getMicroCodeAddress, index);
    static uint32_t* microCodeTable = &MicroCode();
    return microCodeTable[index];
}

}  // namespace manager

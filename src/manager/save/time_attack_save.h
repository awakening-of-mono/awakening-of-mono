#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>

namespace manager {

// PS2 memory card constants (from decompilation)
constexpr int MC_MAX_SAVE_SLOTS = 10;  // max save entries (from mcGetLastSaveGameDataIndex loop)
constexpr int MC_SLOT_STRIDE = 0x98;   // bytes per slot in save table (from decompilation)

// Global wait callback function pointer (PS2 global at 0x67f4)
void (*g_mcWaitFunc)() = nullptr;

// Exact port of mcSetCompleteTimeAttack (RETAIL MANAGER 0x402D1530)
// UPGRADED: mods -- mcSetCompleteTimeAttack is hookable
inline void mcSetCompleteTimeAttack(int32_t completeFlag1, int32_t completeFlag2) {
    AOM_MOD_HOOK(mcSetCompleteTimeAttack, completeFlag1, completeFlag2);
    if (completeFlag1 != 0) {
        mcCompleteTimeAttack1() = 1;
    }
    if (completeFlag2 != 0) {
        mcCompleteTimeAttack2() = 1;
    }
}

}  // namespace manager

#include "memory_card.h"
#include "../input/mouse_status.h"
// === end transitional wrapper ===

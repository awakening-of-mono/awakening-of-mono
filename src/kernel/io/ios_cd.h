#pragma once
#include "../kernel_cells_scalar.h"
#include "../../link/data_cells.h"
#include <cstdint>

namespace kernel {
extern std::uint32_t& g_cdCallback1;  // 0x40032bf0

extern std::uint32_t& g_cdCallback2;  // 0x40032bf4

// Exact port of iosCdSetErrorCallback (PREVIEW KERNEL 0x40000620):
// UPGRADED: mods -- iosCdSetErrorCallback is hookable
inline void iosCdSetErrorCallback(void* callback1, void* callback2) {
    AOM_MOD_HOOK(iosCdSetErrorCallback, callback1, callback2);
    g_cdCallback1 = static_cast<std::uint32_t>(  // sw a0,11248(v0)
        reinterpret_cast<std::uintptr_t>(callback1));
    g_cdCallback2 = static_cast<std::uint32_t>(  // sw a1,11252(v1)
        reinterpret_cast<std::uintptr_t>(callback2));
}

// Exact port of iosCdSetMode (PREVIEW KERNEL 0x40000638):
// UPGRADED: mods -- iosCdSetMode is hookable
inline void iosCdSetMode(int mode) {
    AOM_MOD_HOOK(iosCdSetMode, mode);
    auto* slot = &cdStreamModePtr();
    if (mode == 1) {
        *slot = cell::kernel::cdRModePrimary;
    } else {
        *slot = cell::kernel::cdRModeAlt;
    }
}

// Exact port of iosCdStStop (PREVIEW KERNEL 0x40000490)
// UPGRADED: mods -- iosCdStStop is hookable
inline void iosCdStStop() {
    AOM_MOD_HOOK(iosCdStStop);
    /* original is jr ra; nop — verified empty at 0x40000490 */
}

}  // namespace kernel

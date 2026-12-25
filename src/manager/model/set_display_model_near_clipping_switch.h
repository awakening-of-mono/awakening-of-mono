#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>

namespace manager {

// Exact port of SetDisplayModelNearClippingSwitch (RETAIL MANAGER 0x4021E6C8)
// UPGRADED: mods -- SetDisplayModelNearClippingSwitch is hookable
// THERE IS NO PREVIEW COPY
inline void SetDisplayModelNearClippingSwitch(int value) {
    AOM_MOD_HOOK(SetDisplayModelNearClippingSwitch, value);
    modelNearClippingSwitch() = value;  // retail reloc truetarget, symBase+0x62f4
}

}  // namespace manager

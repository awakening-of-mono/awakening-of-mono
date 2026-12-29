#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"

namespace gamecore {

bool aom_netWearPowerless();  // link/bridges/net_world.h

// Exact port of equipmentInvisibilityCloak (PREVIEW GAMECORE 0x40200B58).
// UPGRADED: online -- 0 while the host keeps masks and cloaks to their looks
// UPGRADED: mods -- equipmentInvisibilityCloak is hookable
inline std::int32_t equipmentInvisibilityCloak() {
    AOM_MOD_HOOK(equipmentInvisibilityCloak);
    if (aom_netWearPowerless())
        return 0;
    return _omakeSelectFlagChk(7);  // 40200b68 j (tail call)
}

}  // namespace gamecore

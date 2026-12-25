#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"

namespace gamecore {

// Exact port of equipmentInvisibilityCloak (PREVIEW GAMECORE 0x40200B58).
// UPGRADED: mods -- equipmentInvisibilityCloak is hookable
inline std::int32_t equipmentInvisibilityCloak() {
    AOM_MOD_HOOK(equipmentInvisibilityCloak);
    return _omakeSelectFlagChk(7);  // 40200b68 j (tail call)
}

}  // namespace gamecore

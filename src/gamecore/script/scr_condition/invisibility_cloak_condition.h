#pragma once

#include "scr_condition_decls.h"
#include <cstdint>

namespace gamecore {
// Exact port of SCRConditionInvisibilityCloak (RETAIL GAMECORE 0x40220870)
// UPGRADED: mods -- SCRConditionInvisibilityCloak is hookable
//   void SCRConditionInvisibilityCloak(void) { _omakeSelectFlagChk(7); return; }
//   MIPS: addiu a0,zero,7 ; j _omakeSelectFlagChk — tail-call with a0 = 7.
// Condition: true when the invisibility-cloak omake select-flag (bit 7) is set.
inline uint32_t SCRConditionInvisibilityCloak() {
    AOM_MOD_HOOK(SCRConditionInvisibilityCloak);
    extern std::int32_t _omakeSelectFlagChk(int id);  // 0x40113a08 free-shim (TU-canonical signature)
    return static_cast<uint32_t>(_omakeSelectFlagChk(7));
}

}  // namespace gamecore

#pragma once

#include "scr_condition_decls.h"

namespace gamecore {
inline bool nico_GetCharacterAttackedFlag(void* param);
// Exact port of SCRConditionAttacked (RETAIL GAMECORE 0x4021D228)
// UPGRADED: mods -- SCRConditionAttacked is hookable
// Tail-call to nico_GetCharacterAttackedFlag; forwards script object parameter (a0).
inline uint32_t SCRConditionAttacked(void* selfObj) {
    AOM_MOD_HOOK(SCRConditionAttacked, selfObj);
    return nico_GetCharacterAttackedFlag(selfObj) ? 1u : 0u;
}

}  // namespace gamecore

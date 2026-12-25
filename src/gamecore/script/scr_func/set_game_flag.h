#pragma once

#include "scr_func_decls.h"

namespace gamecore {
// Exact port of SCRFuncSetGameFlag (RETAIL GAMECORE 0x40218530)
// UPGRADED: mods -- SCRFuncSetGameFlag is hookable
inline void SCRFuncSetGameFlag(intptr_t param1, intptr_t flagId) {
    AOM_MOD_HOOK(SCRFuncSetGameFlag, param1, flagId);
    _gameFlagSet(flagId);
}

}  // namespace gamecore

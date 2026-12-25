#pragma once

#include "scr_func_decls.h"

namespace gamecore {
// Exact port of SCRFuncSubFunc (RETAIL GAMECORE 0x40217958)
// UPGRADED: mods -- SCRFuncSubFunc is hookable
inline void SCRFuncSubFunc(intptr_t param1, intptr_t funcId) {
    AOM_MOD_HOOK(SCRFuncSubFunc, param1, funcId);
    execSCRBaseFunc(reinterpret_cast<void*>(static_cast<std::uintptr_t>(param1)),
                    reinterpret_cast<void*>(static_cast<std::uintptr_t>(funcId)));
}

}  // namespace gamecore

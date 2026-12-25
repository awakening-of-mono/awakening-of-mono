#pragma once
#include "../scr_functions_unresolved_decls.h"

namespace gamecore {

// Exact port of SCRHorseKick (PREVIEW GAMECORE 0x40171F30)
// UPGRADED: mods -- SCRHorseKick is hookable
inline void SCRHorseKick(void* selfObj) {
    AOM_MOD_HOOK(SCRHorseKick, selfObj);
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setHorseForceKeyIfRiding));
}

}  // namespace gamecore

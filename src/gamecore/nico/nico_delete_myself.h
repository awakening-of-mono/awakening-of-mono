#pragma once
#include "../script/scr_functions_unresolved_decls.h"

namespace gamecore {

// Exact port of nico_deleteMyself (PREVIEW GAMECORE 0x4010A978)
// UPGRADED: mods -- nico_deleteMyself is hookable
inline void nico_deleteMyself(void* selfObj) {
    AOM_MOD_HOOK(nico_deleteMyself, selfObj);
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::poseidonTailCallWrapper));
}

}  // namespace gamecore

#pragma once
#include "../scr_functions_unresolved_decls.h"

namespace gamecore {

// Exact port of SCRPowerReset (PREVIEW GAMECORE 0x4011BA38)
// UPGRADED: mods -- SCRPowerReset is hookable
// a1 = 0x4011BA58, a 3-instruction leaf that zeroes a global
// (`lui v0,hi16 / jr ra / sw zero,18944(v0)`, hi16 left 0 = unresolved import), unported.
// (link/link_bridges.h already records this exact pair.)
inline void SCRPowerReset(void* selfObj) {
    AOM_MOD_HOOK(SCRPowerReset, selfObj);
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::clearMotionShiftGlobal));
}

}  // namespace gamecore

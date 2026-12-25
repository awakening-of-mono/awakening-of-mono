#pragma once

#include "../script/scr_functions_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom (KERNEL 0x400117F8)

namespace gamecore {
// Exact port of SCRFallRockSub (RETAIL GAMECORE 0x401CB5F0) -- retail-only.
// UPGRADED: mods -- SCRFallRockSub is hookable
inline void SCRFallRockSub(void* selfObj) {
    AOM_MOD_HOOK(SCRFallRockSub, selfObj);
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::decrementKameRockCountUnlessDemo));
}

}  // namespace gamecore

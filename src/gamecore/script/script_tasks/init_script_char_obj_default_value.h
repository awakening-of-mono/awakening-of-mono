#pragma once

#include "../../../kernel/math/ios_math_constants.h"
#include "script_tasks_boss_decls.h"

namespace gamecore {
// Exact port of nico_InitScriptCharObjDefaultValue (PREVIEW GAMECORE 0x40111648):
// UPGRADED: mods -- nico_InitScriptCharObjDefaultValue is hookable
//   Empty function â€” no-op.
// This is a stub function for initialization, likely overridden or unused.
inline void nico_InitScriptCharObjDefaultValue() {
    AOM_MOD_HOOK(nico_InitScriptCharObjDefaultValue);
    // Empty body (decompiler shows immediate return)
}

}  // namespace gamecore

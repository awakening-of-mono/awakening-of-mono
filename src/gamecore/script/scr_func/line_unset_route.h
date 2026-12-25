#pragma once

#include "../scr_functions_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"

namespace gamecore {
// Exact port of SCRFuncLineUnsetRoute (RETAIL GAMECORE 0x40216748)
// retail-only
// UPGRADED: mods -- SCRFuncLineUnsetRoute is hookable
//   NICO script wrapper: calls getSCRDataCtrlWork(selfObj) then tail-calls
//   unsetEventLineAttr with (result, lineEventId, 2).
//   Delay slot: s0 = a1 (lineEventId) preserved across the first call.
inline void SCRFuncLineUnsetRoute(void* selfObj, int16_t lineEventId) {
    AOM_MOD_HOOK(SCRFuncLineUnsetRoute, selfObj, lineEventId);
    uint64_t scrWork = reinterpret_cast<uint64_t>(getSCRDataCtrlWork(selfObj));
    unsetEventLineAttr(scrWork, lineEventId, 2);
}
}  // namespace gamecore

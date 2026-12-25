#pragma once

#include "../scr_functions_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"

namespace gamecore {
// Exact port of SCRFuncSetMyselfMotionSpeedRatio (PREVIEW GAMECORE 0x401F6BE0).
// UPGRADED: mods -- SCRFuncSetMyselfMotionSpeedRatio is hookable
inline int32_t SCRFuncSetMyselfMotionSpeedRatio(float speedRatio, char* objData) {
    AOM_MOD_HOOK(SCRFuncSetMyselfMotionSpeedRatio, speedRatio, objData);
    return SCRSetCharaMotionPlaySpeedRatio(speedRatio, objData);
}

}  // namespace gamecore

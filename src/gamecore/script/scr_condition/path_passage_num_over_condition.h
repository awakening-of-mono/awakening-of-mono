#pragma once

#include "script_conditions_path_decls.h"

namespace gamecore {
// Exact port of SCRConditionPathPassageNumOver (RETAIL GAMECORE 0x4021E970):
// UPGRADED: mods -- SCRConditionPathPassageNumOver is hookable
inline int SCRConditionPathPassageNumOver(void* scriptCtx, int threshold) {
    AOM_MOD_HOOK(SCRConditionPathPassageNumOver, scriptCtx, threshold);
    extern SCRDataCtrlWork* getSCRDataCtrlWork(void* ctx);  // Get path work from script context

    void* pathWork = getSCRDataCtrlWork(scriptCtx);
    int passageNum = getPassageNum(pathWork);
    return (passageNum >= threshold) ? 1 : 0;
}

}  // namespace gamecore

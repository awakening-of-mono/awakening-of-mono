#pragma once

#include "scr_condition_decls.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionModeLapsedTime (RETAIL GAMECORE 0x4021EE80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FCBE0 -- script control work offsets
// UPGRADED: mods -- SCRConditionModeLapsedTime is hookable
// UNRECOVERABLE: the order of scriptObj (a0) against threshold (f12) -- independent EABI pools.
//   CHOICE: object first, as the distance conditions above.
inline bool SCRConditionModeLapsedTime(void* scriptObj, float threshold) {
    AOM_MOD_HOOK(SCRConditionModeLapsedTime, scriptObj, threshold);
    const ::gamecore::SCRDataCtrlWork* scrWork = getSCRDataCtrlWork(scriptObj);
    return threshold <= scrWork->modeTime;
}

// Exact port of SCRConditionOrientLapsedTime (RETAIL GAMECORE 0x4021EEB8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FCC18 -- script control work offsets
// UPGRADED: mods -- SCRConditionOrientLapsedTime is hookable
inline bool SCRConditionOrientLapsedTime(float threshold, const char* scrWorkRaw) {
    AOM_MOD_HOOK(SCRConditionOrientLapsedTime, threshold, scrWorkRaw);
    const ::gamecore::SCRDataCtrlWork* const scrWork = reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(scrWorkRaw);
    return threshold <= scrWork->orientLapsedTime;
}

}  // namespace gamecore

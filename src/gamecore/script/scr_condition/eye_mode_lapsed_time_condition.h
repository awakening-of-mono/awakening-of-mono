#pragma once

#include "../../../kernel/math/ios_math_constants.h"
#include "scr_condition_decls.h"
#include "../../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr — sub-64KB routes to the low-RAM shadow
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionEyeModeLapsedTime (RETAIL GAMECORE 0x402204C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FDF60 -- script control work offsets
// UPGRADED: mods -- SCRConditionEyeModeLapsedTime is hookable
inline bool SCRConditionEyeModeLapsedTime(float threshold, const char* scrWorkRaw) {
    AOM_MOD_HOOK(SCRConditionEyeModeLapsedTime, threshold, scrWorkRaw);
    const ::gamecore::SCRDataCtrlWork* const scrWork = reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(scrWorkRaw);
    return threshold <= scrWork->eyeModeLapsedTime;
}
}  // namespace gamecore

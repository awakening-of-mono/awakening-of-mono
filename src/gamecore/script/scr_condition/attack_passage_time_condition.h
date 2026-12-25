#pragma once

#include "scr_condition_decls.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {

// Exact port of SCRConditionAttackPassageTime (RETAIL GAMECORE 0x4021FAA8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FD558 -- script control work offsets
// UPGRADED: mods -- SCRConditionAttackPassageTime is hookable
inline bool SCRConditionAttackPassageTime(float threshold, const char* scrWorkRaw) {
    AOM_MOD_HOOK(SCRConditionAttackPassageTime, threshold, scrWorkRaw);
    const ::gamecore::SCRDataCtrlWork* const scrWork = reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(scrWorkRaw);
    return threshold <= scrWork->attackPassageTime;
}

}  // namespace gamecore

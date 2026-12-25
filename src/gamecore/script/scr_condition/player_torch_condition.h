#pragma once

#include "scr_condition_decls.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionPlayerTorch (RETAIL GAMECORE 0x4021E6D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FC438 -- script control work offsets
// UPGRADED: mods -- SCRConditionPlayerTorch is hookable
inline uint8_t SCRConditionPlayerTorch(void* ctx) {
    AOM_MOD_HOOK(SCRConditionPlayerTorch, ctx);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    return getTorchInfo(ctrl->playerObj.addr);
}

}  // namespace gamecore

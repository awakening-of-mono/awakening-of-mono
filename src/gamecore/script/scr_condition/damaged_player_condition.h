#pragma once

#include "scr_condition_decls.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionDamagedPlayer (RETAIL GAMECORE 0x4021DCE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FBCB8 -- script control work offsets
// UPGRADED: mods -- SCRConditionDamagedPlayer is hookable
inline bool SCRConditionDamagedPlayer(void* ctx) {
    AOM_MOD_HOOK(SCRConditionDamagedPlayer, ctx);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    uint32_t playerID = ctrl->playerObj.addr;
    int* damage = reinterpret_cast<int*>(
        ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerID))));
    return *damage != 0;
}

}  // namespace gamecore

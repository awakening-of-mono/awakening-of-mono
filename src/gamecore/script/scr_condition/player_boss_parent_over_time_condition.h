#pragma once

#include "scr_condition_decls.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../character_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionPlayerBossParentOverTime (RETAIL GAMECORE 0x40220A40)
// UPGRADED: mods -- SCRConditionPlayerBossParentOverTime is hookable
inline uint32_t SCRConditionPlayerBossParentOverTime(void* ctx, float threshold) {
    AOM_MOD_HOOK(SCRConditionPlayerBossParentOverTime, ctx, threshold);
    ::gamecore::SCRDataCtrlWork* scrWork = getSCRDataCtrlWork(ctx);
    int32_t playerHandle = static_cast<int32_t>(scrWork->playerObj.addr);
    void* colCont2 =
        reinterpret_cast<void*>(static_cast<intptr_t>(getPlayerColCont2(static_cast<uint32_t>(playerHandle))));
    float stored = static_cast<const ::gamecore::ColCont2*>(colCont2)->colStatusTime;
    return (threshold <= stored) ? 1u : 0u;  // 0x40220A64 bc1t keeps the delay slot's 1
}

}  // namespace gamecore

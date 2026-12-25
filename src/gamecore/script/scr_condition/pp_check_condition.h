#pragma once

#include "../../../kernel/math/ios_math_constants.h"
#include "scr_condition_decls.h"
#include "../../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr — sub-64KB routes to the low-RAM shadow
#include "../../path/user_path_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionPPCheck (RETAIL GAMECORE 0x40220450)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FDEF0 -- script control work offsets
// UPGRADED: mods -- SCRConditionPPCheck is hookable
inline bool SCRConditionPPCheck(void* ctx) {
    AOM_MOD_HOOK(SCRConditionPPCheck, ctx);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(ctx));
    ::gamecore::UserPathWorkEx* const pathWork = reinterpret_cast<::gamecore::UserPathWorkEx*>(ctrlWork);
    uint32_t pointIdx = static_cast<uint32_t>(pathWork->gpIdx);
    uint32_t areaIdx = static_cast<uint32_t>(pathWork->gpAreaType);
    intptr_t connectCount = getConnectPPointIdx(reinterpret_cast<void*>(ctrlWork), pointIdx, areaIdx);
    return connectCount > 1;
}

}  // namespace gamecore

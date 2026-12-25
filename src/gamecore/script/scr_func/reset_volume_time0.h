#pragma once

#include "scr_func_decls.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRFuncResetVolumeTime0 (RETAIL GAMECORE 0x40217488)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F5DB0 -- script control work offsets
// UPGRADED: mods -- SCRFuncResetVolumeTime0 is hookable
inline void SCRFuncResetVolumeTime0(void* selfObj) {
    AOM_MOD_HOOK(SCRFuncResetVolumeTime0, selfObj);
    // 401f5db8/bc: getSCRDataCtrlWork(selfObj) -- arity 1, empty delay slot.
    ::gamecore::SCRDataCtrlWork* const scrWork = getSCRDataCtrlWork(selfObj);
    reinterpret_cast<int32_t&>(scrWork->volumeTime0) = 0;
}

}  // namespace gamecore

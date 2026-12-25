#pragma once
#include "scr_func_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {

// Exact port of SCRFuncSetAttainPlayer (RETAIL GAMECORE 0x40216830)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F5188 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAttainPlayer is hookable
inline void SCRFuncSetAttainPlayer(void* ctx, float yOffset) {
    AOM_MOD_HOOK(SCRFuncSetAttainPlayer, ctx, yOffset);
    uint8_t* dataCtrl = reinterpret_cast<uint8_t*>(getSCRDataCtrlWork(ctx));
    ::gamecore::SCRDataCtrlWork* const dataCtrlObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dataCtrl);

    if (yOffset == 0.0f) {
        setAttainmentObj(reinterpret_cast<intptr_t>(dataCtrl), dataCtrlObj->playerObj.addr);
    } else {
        // 0x401F51C0 `sqc2 vf0,0(sp)` then `swc1 f20,4(sp)`: {0, y, 0, 1.0f}.
        alignas(16) float offset[4] = {0.0f, yOffset, 0.0f, 1.0f};
        setAttainmentObjAndOffset(reinterpret_cast<intptr_t>(dataCtrl), dataCtrlObj->playerObj.addr, offset);
    }
}

}  // namespace gamecore

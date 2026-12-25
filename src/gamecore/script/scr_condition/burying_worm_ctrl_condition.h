#pragma once
#include "script_conditions_path_decls.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {

// Exact port of SCRConditionCheckBuryingWormCtrl (RETAIL GAMECORE 0x40220A88).
// UPGRADED: mods -- SCRConditionCheckBuryingWormCtrl is hookable
inline int32_t SCRConditionCheckBuryingWormCtrl(void* scriptVM) {
    AOM_MOD_HOOK(SCRConditionCheckBuryingWormCtrl, scriptVM);
    ::gamecore::SCRDataCtrlWork* entity = getSCRDataCtrlWork(scriptVM);

    const int32_t wormMode = entity->ctrlType;

    if (wormMode == ::gamecore::kMoveCtrlWorm) {
        return getBuryingWormCtrlWork(entity->moveCtrlWork);
    }

    return 0;
}

}  // namespace gamecore

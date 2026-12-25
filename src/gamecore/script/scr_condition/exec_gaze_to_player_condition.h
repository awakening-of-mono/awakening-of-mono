#pragma once

#include "scr_condition_decls.h"
#include <cstdint>
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/animation/gaze_ik_work_struct.h"
#include "../../path/user_path_work_struct.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionExecGazeToPlayer (RETAIL GAMECORE 0x4021FD10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FD700 -- script control work and character class offsets
// UPGRADED: mods -- SCRConditionExecGazeToPlayer is hookable
inline uint32_t SCRConditionExecGazeToPlayer(void* selfObj) {
    AOM_MOD_HOOK(SCRConditionExecGazeToPlayer, selfObj);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(selfObj));
    char* ctrlBytes = reinterpret_cast<char*>(ctrlWork);
    ::gamecore::SCRDataCtrlWork* const ctrl = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(ctrlBytes);
    ::gamecore::UserPathWork* const pathWork = reinterpret_cast<::gamecore::UserPathWork*>(ctrlBytes);

    ::manager::CharacterClass* charaClass = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(selfObj));
    int gazeWork = static_cast<int>(charaClass->workModules[0]);

    int targetObj, checkObj;
    if (ctrl->gazeValidPos == 0) {
        std::int32_t passageNum = getPassageNum(reinterpret_cast<void*>(ctrlWork));
        if (1 < passageNum)
            return 0;
        if (pathWork->userPathMode != kUserPathModeAttain)
            return 0;
        targetObj = static_cast<int>(ctrl->playerObj.addr);
        checkObj = pathWork->attainObj;
    } else {
        targetObj = ctrl->gazeObj;
        checkObj = static_cast<int>(ctrl->playerObj.addr);
    }

    uint32_t executed;
    if (checkObj == targetObj) {
        executed = static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::GazeIKWork>(static_cast<std::uint32_t>(gazeWork))->gazeExecuted);
    } else {
        executed = 0;
    }
    return executed;
}

}  // namespace gamecore

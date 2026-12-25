#pragma once

#include "scr_condition_decls.h"
#include "../../../manager/character/character_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionPlayerWaterIn (RETAIL GAMECORE 0x4021DCA0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FBC70 -- script control work and character class offsets
// UPGRADED: mods -- SCRConditionPlayerWaterIn is hookable
inline bool SCRConditionPlayerWaterIn(void* ctx) {
    AOM_MOD_HOOK(SCRConditionPlayerWaterIn, ctx);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    int horseObj = nico_GetPlayerCharacterRidingHorseObject(ctrl->playerObj.addr);
    uint32_t objID = ctrl->playerObj.addr;
    if (horseObj != 0) {
        objID = static_cast<uint32_t>(horseObj);
    }
    ::manager::CharacterClass* charaClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objID)));
    return static_cast<uint8_t>(charaClass->waterIn) != 0;
}

}  // namespace gamecore

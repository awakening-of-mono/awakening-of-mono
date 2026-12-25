#pragma once

#include "game_util_decls.h"
#include "../script/character_work_struct.h"
#include "../../manager/character/script_class_struct.h"

namespace gamecore {
// Exact port of getArrowInfo (RETAIL GAMECORE 0x40179A78)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170F48 -- the container tail word is +0x1200 (preview +0x1120)
// UPGRADED: mods -- getArrowInfo is hookable
inline void getArrowInfo(uint32_t objId, uint32_t infoValue) {
    AOM_MOD_HOOK(getArrowInfo, objId, infoValue);
    using ::kernel::ps2mem::ps2ptr;
    if (objId == 0)
        return;
    ::manager::ScriptCharacterClass* const cls =
        ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(reinterpret_cast<std::uintptr_t>(
            reinterpret_cast<uint8_t*>(::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(objId)))));
    const ::manager::ScriptCharacterClass* const clsp = cls;
    if (clsp->aiWork.addr == 0)
        return;
    ::gamecore::PlayerWork* const aiWork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(
        reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(ps2ptr<void>(objId))));
    aiWork->arrowInfo = infoValue;
}

// Exact port of getArrowPos (RETAIL GAMECORE 0x40179A20)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170EF0 -- the container tail word is +0x1200 (preview +0x1120)
// UPGRADED: mods -- getArrowPos is hookable
inline void getArrowPos(uint32_t objId, const float* posVec4) {
    AOM_MOD_HOOK(getArrowPos, objId, posVec4);
    using ::kernel::ps2mem::ps2ptr;
    if (objId == 0)
        return;
    ::manager::ScriptCharacterClass* const cls =
        ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(reinterpret_cast<std::uintptr_t>(
            reinterpret_cast<uint8_t*>(::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(objId)))));
    const ::manager::ScriptCharacterClass* const clsp = cls;
    if (clsp->aiWork.addr == 0)
        return;
    ::gamecore::PlayerWork* const aiWork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(
        reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(ps2ptr<void>(objId))));
    float* const dst = &aiWork->arrowPos[0];
    dst[0] = posVec4[0];
    dst[1] = posVec4[1];
    dst[2] = posVec4[2];
    dst[3] = posVec4[3];
}

}  // namespace gamecore

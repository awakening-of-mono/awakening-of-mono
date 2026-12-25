#pragma once

#include "script_conditions_path_decls.h"
#include "../../boss/boss_chara_work_struct.h"

namespace gamecore {
// Exact port of SCRFuncKameMoveTimeMain (RETAIL GAMECORE 0x401CBA60)
// UPGRADED: mods -- SCRFuncKameMoveTimeMain is hookable
// 0x401cba8c is R_MIPS_LO16 on 'gcGlobalVar' + 0x180 -> retail 0x4022C670, the dt cell.
inline void SCRFuncKameMoveTimeMain(void* ctx) {
    AOM_MOD_HOOK(SCRFuncKameMoveTimeMain, ctx);
    ::gamecore::TortoiseWork* const aiWork = static_cast<::gamecore::TortoiseWork*>(GetSCRCharaAIWorkPtr(ctx));
    float* timerPtr = &aiWork->moveTime;
    float timer = *timerPtr;
    if (0.0f <= timer) {  // 401cba7c c.ole.s f0,f1: zero decrements too
        *timerPtr = timer - gcGlobal()->gameDelta;
    }
}
}  // namespace gamecore

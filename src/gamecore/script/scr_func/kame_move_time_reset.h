#pragma once

#include "../scr_functions_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"
#include "../../boss/boss_chara_work_struct.h"

namespace gamecore {
// Exact port of SCRFuncKameMoveTimeReset (RETAIL GAMECORE 0x401CBA40)
// retail-anchored
// UPGRADED: mods -- SCRFuncKameMoveTimeReset is hookable
inline void SCRFuncKameMoveTimeReset(void* obj) {
    AOM_MOD_HOOK(SCRFuncKameMoveTimeReset, obj);
    extern void* GetSCRCharaAIWorkPtr(void* obj);
    void* aiWork = GetSCRCharaAIWorkPtr(obj);                         // 401cba48 (reloc name): a0 forwarded
    static_cast<::gamecore::TortoiseWork*>(aiWork)->moveTime = 0.0f;  // 401cba54
}

}  // namespace gamecore

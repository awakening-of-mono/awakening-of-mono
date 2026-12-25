#pragma once

#include "scr_func_decls.h"
#include <cstdint>

namespace gamecore {
// Exact port of SCRFuncSetDPGroupID (PREVIEW GAMECORE 0x401F5120):
// UPGRADED: mods -- SCRFuncSetDPGroupID is hookable
inline void SCRFuncSetDPGroupID(void* selfObj, void* dpRelateRef) {
    AOM_MOD_HOOK(SCRFuncSetDPGroupID, selfObj, dpRelateRef);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(selfObj));
    std::int32_t groupID = getDPGroupID(selfObj, dpRelateRef);
    if (groupID != -1) {
        setUserPathGroupID(static_cast<int>(ctrlWork), static_cast<uint32_t>(groupID), 0xffffffffu);
    }
}

}  // namespace gamecore

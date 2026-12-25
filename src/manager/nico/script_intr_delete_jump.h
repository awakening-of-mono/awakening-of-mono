#pragma once

#include <cstdint>

#include "scr_intr_def_struct.h"

namespace manager {

// Exact port of scriptIntrDeleteJump (PREVIEW MANAGER 0x402805c0):
// UPGRADED: mods -- scriptIntrDeleteJump is hookable
inline void scriptIntrDeleteJump(uint8_t* obj, uint8_t* param2) {
    AOM_MOD_HOOK(scriptIntrDeleteJump, obj, param2);
    if ((reinterpret_cast<ScrIntrDef*>(obj)->groupFlags & ::manager::kScrIntrJumpGroupInit) != 0) {
        kernel::isysDeleteGroupWithLinkParam(
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(param2)),
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(reinterpret_cast<ScrIntrDef*>(obj)->jumpGroup)), 0,
            0);
    }
}

}  // namespace manager

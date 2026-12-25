#pragma once

#include "../../../kernel/math/ios_math_constants.h"
#include "scr_condition_decls.h"
#include "../../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr — sub-64KB routes to the low-RAM shadow

namespace gamecore {
// Exact port of SCRConditionSegmentLoad (RETAIL GAMECORE 0x40220488)
// UPGRADED: mods -- SCRConditionSegmentLoad is hookable
inline uint16_t SCRConditionSegmentLoad(uint32_t stackArg) {
    AOM_MOD_HOOK(SCRConditionSegmentLoad, stackArg);
    // 0x40220490 `lw a0,16(sp)`, 0x40220498 `j stagemanager_checkstageAlreadyLoadedByStrptr`: a tail
    // jump, so the callee's v0 is the answer. The callee dereferences 0 unguarded.
    return stagemanager_checkstageAlreadyLoadedByStrptr(::kernel::ps2mem::ps2ptr<const uint32_t>(stackArg));
}

}  // namespace gamecore

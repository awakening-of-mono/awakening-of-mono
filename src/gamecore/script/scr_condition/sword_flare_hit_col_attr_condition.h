#pragma once

#include "../../../kernel/math/ios_math_constants.h"
#include "scr_condition_decls.h"
#include "../../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr — sub-64KB routes to the low-RAM shadow

namespace gamecore {
// Exact port of SCRConditionSwordFlareHitColAttr (PREVIEW GAMECORE 0x401FDC50):
// UPGRADED: mods -- SCRConditionSwordFlareHitColAttr is hookable
inline bool SCRConditionSwordFlareHitColAttr(uint64_t planeAttrMask, uint64_t planeAttrExpected) {
    AOM_MOD_HOOK(SCRConditionSwordFlareHitColAttr, planeAttrMask, planeAttrExpected);
    // GetSwordFlareHitPlaneAttribute declared at namespace scope above
    bool matches;
    if (planeAttrExpected == 0xFFFFFFFFFFFFFFFFULL) {
        uint64_t planeAttr = GetSwordFlareHitPlaneAttribute();
        matches = (planeAttr & planeAttrMask) != 0;
    } else {
        uint64_t planeAttr = GetSwordFlareHitPlaneAttribute();
        matches = planeAttrExpected == (planeAttr & planeAttrMask);
    }
    return matches;
}

}  // namespace gamecore

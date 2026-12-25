#pragma once

#include "scr_condition_decls.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRConditionOverRandomVal (RETAIL GAMECORE 0x4021FF30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FD920 -- script control work offsets
// UPGRADED: mods -- SCRConditionOverRandomVal is hookable
inline bool SCRConditionOverRandomVal(float threshold, const char* scrWorkRaw) {
    AOM_MOD_HOOK(SCRConditionOverRandomVal, threshold, scrWorkRaw);
    const ::gamecore::SCRDataCtrlWork* const scrWork = reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(scrWorkRaw);
    return threshold <= scrWork->randomVal;
}

// Exact port of SCRConditionLessRandomVal (RETAIL GAMECORE 0x4021FF68)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FD958 -- script control work offsets
// UPGRADED: mods -- SCRConditionLessRandomVal is hookable
// UNRECOVERABLE: the source-level ORDER of scriptObj against threshold.  a0 is a GPR and f12 an
// FP register, and the PS2-EABI pools are INDEPENDENT, so either order compiles to byte-identical
// PS2 code.  CHOICE: the script object first.  Tie-breaker: no call sites exist to keep
// consistent, and the object-first order is FORCED in the one member of this restored set whose
// two arguments share a pool (SCRConditionYamoriBBellyDamageCheck, a0/a1), so matching it is the
// only non-arbitrary rule available.  ⚠ A ported caller, not this file, decides the real order.
// The 1-argument getSCRDataCtrlWork spelling is already the one this file uses at :96 and :194.
inline bool SCRConditionLessRandomVal(void* scriptObj, float threshold) {
    AOM_MOD_HOOK(SCRConditionLessRandomVal, scriptObj, threshold);
    const ::gamecore::SCRDataCtrlWork* scrWork = getSCRDataCtrlWork(scriptObj);
    return scrWork->randomVal <= threshold;
}

}  // namespace gamecore

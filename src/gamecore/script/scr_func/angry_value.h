#pragma once
#include "scr_func_decls.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {

// Exact port of SCRFuncAddAngryValue (RETAIL GAMECORE 0x40218FB8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7638 -- script control work offsets
// UPGRADED: mods -- SCRFuncAddAngryValue is hookable
inline void SCRFuncAddAngryValue(void* ctx, float angryDelta) {
    AOM_MOD_HOOK(SCRFuncAddAngryValue, ctx, angryDelta);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    ctrl->angryValue += angryDelta;
}

}  // namespace gamecore

namespace gamecore {
// Exact port of SCRFuncSetAngryValue (RETAIL GAMECORE 0x40218F90)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7610 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAngryValue is hookable
// UNRECOVERABLE: the host parameter ORDER between `value` and `scriptObj` is undecidable from
// the disassembly.  PS2 EABI draws GPR (a0 = the object) and FP (f12 = the value) argument
// registers from independent pools, so (float, void*) and (void*, float) compile to
// byte-identical PS2 code.  CHOICE: float first.  Tie-breaker: it keeps the order this body
// already carried and matches the sibling SCRCondition*AngryValue pair repaired the same way,
// and there are no call sites to disagree with it.
inline void SCRFuncSetAngryValue(float value, void* scriptObj) {
    AOM_MOD_HOOK(SCRFuncSetAngryValue, value, scriptObj);
    // 401f761c/20: getSCRDataCtrlWork(scriptObj) -- arity 1, a0 forwarded past the FP delay slot.
    ::gamecore::SCRDataCtrlWork* const scrWork = getSCRDataCtrlWork(scriptObj);
    scrWork->angryValue = value;
}

}  // namespace gamecore

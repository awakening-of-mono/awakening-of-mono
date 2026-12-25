#pragma once

#include "../../../kernel/memory/ps2_memory.h"
#include "scr_func_decls.h"

namespace gamecore {
// Exact port of SCRFuncLineCut (PREVIEW GAMECORE 0x401F50A0):
// UPGRADED: mods -- SCRFuncLineCut is hookable
inline void SCRFuncLineCut(intptr_t param1, intptr_t lineId) {
    AOM_MOD_HOOK(SCRFuncLineCut, param1, lineId);
    intptr_t scrWork = reinterpret_cast<intptr_t>(
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1))));
    // lineId narrows to int16_t: 0x401DA46C/78 compare it against `lh` loads, so the signed
    // halfword IS the comparison the binary performs.
    setEventLineAttr(static_cast<uint64_t>(scrWork), static_cast<int16_t>(lineId), 4);
}

// Exact port of SCRFuncLineConnect (RETAIL GAMECORE 0x402166E8)
// UPGRADED: mods -- SCRFuncLineConnect is hookable
inline void SCRFuncLineConnect(intptr_t param1, intptr_t lineId) {
    AOM_MOD_HOOK(SCRFuncLineConnect, param1, lineId);
    intptr_t scrWork = reinterpret_cast<intptr_t>(
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1))));
    unsetEventLineAttr(static_cast<uint64_t>(scrWork), static_cast<int16_t>(lineId), 4);
}

// Exact port of SCRFuncLineAllReset (RETAIL GAMECORE 0x402167A8)
// UPGRADED: mods -- SCRFuncLineAllReset is hookable
inline void SCRFuncLineAllReset(void* ctx) {
    AOM_MOD_HOOK(SCRFuncLineAllReset, ctx);
    intptr_t scrWork = reinterpret_cast<intptr_t>(getSCRDataCtrlWork(ctx));
    allResetLineAttr(scrWork);
}

}  // namespace gamecore

#pragma once

#include "../../../kernel/memory/ps2_memory.h"
#include "../scr_functions_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
// Exact port of SCRFuncUpdatePathSystem (RETAIL GAMECORE 0x40216BB8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F54D0 -- script control work offsets
// UPGRADED: mods -- SCRFuncUpdatePathSystem is hookable
//   Gets the SCR data control work and calls updateUserPathWorkEx with the
//   control work target as the third argument.
inline void SCRFuncUpdatePathSystem(uint64_t selfObj) {
    AOM_MOD_HOOK(SCRFuncUpdatePathSystem, selfObj);
    uint8_t* scrWork = reinterpret_cast<uint8_t*>(
        ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj))));
    ::gamecore::SCRDataCtrlWork* const scrWorkObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(scrWork);
    // a0 = the owner object, a1 = the path work, a2 = the target -- the register mapping is
    // unchanged; only the spellings move onto the one body's (void*, void*, int32_t).
    updateUserPathWorkEx(reinterpret_cast<void*>(static_cast<uintptr_t>(selfObj)), scrWork,
                         static_cast<int32_t>(scrWorkObj->playerObj.addr));
}

}  // namespace gamecore

#include "scr_func_decls.h"

namespace gamecore {
// Exact port of SCRFuncResetPathSystem (RETAIL GAMECORE 0x40216D58)
// UPGRADED: mods -- SCRFuncResetPathSystem is hookable
inline void SCRFuncResetPathSystem(void* ctx) {
    AOM_MOD_HOOK(SCRFuncResetPathSystem, ctx);
    ::gamecore::UserPathWork* pathWork = reinterpret_cast<::gamecore::UserPathWork*>(
        reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(ctx)));  // 401f5668, a0 forwarded
    resetPassageWork(pathWork);
}

}  // namespace gamecore

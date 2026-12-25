#pragma once

#include "scr_func_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"

namespace gamecore {
// Exact port of SCRFuncSetGpCalcDist (PREVIEW GAMECORE 0x401F6140):
// UPGRADED: mods -- SCRFuncSetGpCalcDist is hookable
inline void SCRFuncSetGpCalcDist(void* ctx, float gpCalcDist) {
    AOM_MOD_HOOK(SCRFuncSetGpCalcDist, ctx, gpCalcDist);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(ctx));
    setGpCalcDist(gpCalcDist, static_cast<int>(ctrlWork));
}

}  // namespace gamecore

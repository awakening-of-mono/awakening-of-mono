#pragma once

#include <cstdint>
#include "scr_func_decls.h"

namespace gamecore {
inline void setPassageRangeData(float min, float max, ::gamecore::UserPathWork* pathWork);

// Exact port of SCRFuncSetPassageRangeData (RETAIL GAMECORE 0x40219C60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7FC8 -- both builds tail-call setPassageRangeData; the port had inlined it at the preview offsets
// UPGRADED: mods -- SCRFuncSetPassageRangeData is hookable
inline void SCRFuncSetPassageRangeData(void* ctx, float rangeMin, float rangeMax) {
    AOM_MOD_HOOK(SCRFuncSetPassageRangeData, ctx, rangeMin, rangeMax);
    setPassageRangeData(rangeMin, rangeMax, reinterpret_cast<::gamecore::UserPathWork*>(getSCRDataCtrlWork(ctx)));
}

}  // namespace gamecore

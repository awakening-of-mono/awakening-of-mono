#pragma once

#include <cstdint>
#include "../character/character_class_struct.h"

namespace manager {

// Exact port of SetLayoutClassScaleElem (PREVIEW MANAGER 0x402704C0):
// UPGRADED: mods -- SetLayoutClassScaleElem is hookable
inline void SetLayoutClassScaleElem(::manager::LayoutClass* layoutClass, const float* scaleVec, int flag = 0) {
    AOM_MOD_HOOK(SetLayoutClassScaleElem, layoutClass, scaleVec, flag);
    std::memcpy(layoutClass->scale, scaleVec, 16);

    float* scale = &layoutClass->scale[0];
    float maxScale = scale[0];
    if (scale[1] > maxScale)
        maxScale = scale[1];
    if (scale[2] > maxScale)
        maxScale = scale[2];
    scale[3] = maxScale;

    if (flag == 0) {
        // reloc symbol `ZeroPoint` = (0,0,0,1)  (0x400c0538/0x400c053c -> lq/sq at +0xA0)
        std::memcpy(layoutClass->invScale, ::ZeroPoint, 16);
    } else {
        ::kernel::iosGetScaleInverseVector(&layoutClass->invScale[0], scale);
    }
}

}  // namespace manager

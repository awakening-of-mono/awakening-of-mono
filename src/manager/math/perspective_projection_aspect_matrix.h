#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>

namespace kernel {
float iosGetTanf(float rad);
}

namespace manager {

// Exact port of calcFocalLengthFromFOV (RETAIL MANAGER 0x402EB880)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DD138 -- one multiply by the pi/180 constant replaces mul pi, div 180
// UPGRADED: mods -- calcFocalLengthFromFOV is hookable
inline float calcFocalLengthFromFOV(float fovDegrees, int width) {
    AOM_MOD_HOOK(calcFocalLengthFromFOV, fovDegrees, width);
    float halfFOV_rad = (fovDegrees * 0.5f) * 0x1.1df46ap-6f;  // 0x3C8EFA35
    float tanHalfFOV = kernel::iosGetTanf(halfFOV_rad);

    float halfWidth = static_cast<float>(width) * 0.5f;
    return ::vu0::ps2_div(halfWidth, tanHalfFOV);
}

}  // namespace manager

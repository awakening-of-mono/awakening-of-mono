#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of iosFastPowf (RETAIL KERNEL 0x4000DD20)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4000DA78 -- the tail call to powf (0x4000DD2C), not the host libm
// UPGRADED: mods -- iosFastPowf is hookable
inline float iosFastPowf(float base, float exp) {
    AOM_MOD_HOOK(iosFastPowf, base, exp);
    return kernel::powf(base, exp);
}

// Exact port of iosFloatModulo (PREVIEW KERNEL 0x4000CAD8):
// UPGRADED: mods -- iosFloatModulo is hookable
inline float iosFloatModulo(float a, float b) {
    AOM_MOD_HOOK(iosFloatModulo, a, b);
    if (b == 0.0f)
        return 0.0f;
    float div = ::vu0::ps2_div(a, b);
    int32_t trunc = static_cast<int32_t>(div);  // cvt.w.s = truncate
    return a - b * static_cast<float>(trunc);
}

}  // namespace kernel

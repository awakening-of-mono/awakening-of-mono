#pragma once
#include "../script/scr_functions_decls.h"

namespace gamecore {

// Exact port of spriteIsVertexOutOfRange (PREVIEW MANAGER 0x402250B8)
// Name invented: not in the binary
// UPGRADED: mods -- spriteIsVertexOutOfRange is hookable
// Checks 13 consecutive floats at ptr[0..12] against range [0.0f, 4096.0f).
// Returns 1 if any value is outside [0, 4096), 0 if all are within range.
// Contains dead double-bc1t checks (compiler artifact) after ptr[3], ptr[6], ptr[9].
inline int32_t spriteIsVertexOutOfRange(float* ptr) {
    AOM_MOD_HOOK(spriteIsVertexOutOfRange, ptr);
    float f0 = 0.0f;
    if (ptr[0] < f0) {
        return 1;
    }
    if (ptr[1] < f0) {
        return 1;
    }
    if (ptr[2] < f0) {
        return 1;
    }
    if (ptr[3] < f0) {
        return 1;
    }
    if (ptr[4] < f0) {
        return 1;
    }
    if (ptr[5] < f0) {
        return 1;
    }
    if (ptr[6] < f0) {
        return 1;
    }
    if (ptr[7] < f0) {
        return 1;
    }
    if (ptr[8] < f0) {
        return 1;
    }
    if (ptr[9] < f0) {
        return 1;
    }
    if (ptr[10] < f0) {
        return 1;
    }
    if (ptr[11] < f0) {
        return 1;
    }
    if (ptr[12] < f0) {
        return 1;
    }

    f0 = 4096.0f;  // $at = 0x45800000 -> mtc1
    if (ptr[0] >= f0) {
        return 1;
    }
    if (ptr[1] >= f0) {
        return 1;
    }
    if (ptr[2] >= f0) {
        return 1;
    }
    if (ptr[3] >= f0) {
        return 1;
    }
    if (ptr[4] >= f0) {
        return 1;
    }
    if (ptr[5] >= f0) {
        return 1;
    }
    if (ptr[6] >= f0) {
        return 1;
    }
    if (ptr[7] >= f0) {
        return 1;
    }
    if (ptr[8] >= f0) {
        return 1;
    }
    if (ptr[9] >= f0) {
        return 1;
    }
    if (ptr[10] >= f0) {
        return 1;
    }
    if (ptr[11] >= f0) {
        return 1;
    }
    if (ptr[12] >= f0) {
        return 1;
    }

    return 0;
}

// Exact port of spriteIsOffScreen (RETAIL MANAGER 0x402271A0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40225270 -- bounds from the draw-buffer size (getDrawScreenWidth/Height), not the display size
// UPGRADED: mods -- spriteIsOffScreen is hookable
inline int32_t spriteIsOffScreen(float* ptr) {
    AOM_MOD_HOOK(spriteIsOffScreen, ptr);
    int32_t w1 = ::kernel::getDrawScreenWidth();
    int32_t w2 = ::kernel::getDrawScreenWidth();
    int32_t h1 = ::kernel::getDrawScreenHeight();
    int32_t h2 = ::kernel::getDrawScreenHeight();

    int32_t bound_left = 2048 - (w1 >> 1);
    int32_t bound_right = (w2 >> 1) + 2048;
    int32_t bound_top = 2048 - (h1 >> 1);
    int32_t bound_bottom = (h2 >> 1) + 2048;

    float f_left = static_cast<float>(bound_left);
    float f_top = static_cast<float>(bound_top);
    float f_right = static_cast<float>(bound_right);
    float f_bottom = static_cast<float>(bound_bottom);

    // Section 1: Group A {0,2,3,5,6,8,9,11} all < bound_left?
    if (ptr[0] < f_left && ptr[2] < f_left && ptr[3] < f_left && ptr[5] < f_left && ptr[6] < f_left &&
        ptr[8] < f_left && ptr[9] < f_left && ptr[11] < f_left) {
        return 1;
    }

    // Section 2: Group B {1,3,4,6,7,9,10,12} all < bound_top?
    if (ptr[1] < f_top && ptr[3] < f_top && ptr[4] < f_top && ptr[6] < f_top && ptr[7] < f_top && ptr[9] < f_top &&
        ptr[10] < f_top && ptr[12] < f_top) {
        return 1;
    }

    // Section 3: bound_right < Group A all?
    if (f_right < ptr[0] && f_right < ptr[2] && f_right < ptr[3] && f_right < ptr[5] && f_right < ptr[6] &&
        f_right < ptr[8] && f_right < ptr[9] && f_right < ptr[11]) {
        return 1;
    }

    // Section 4: bound_bottom < Group B all?
    if (f_bottom < ptr[1] && f_bottom < ptr[3] && f_bottom < ptr[4] && f_bottom < ptr[6] && f_bottom < ptr[7] &&
        f_bottom < ptr[9] && f_bottom < ptr[10] && f_bottom < ptr[12]) {
        return 1;
    }

    if (spriteIsVertexOutOfRange(ptr) == 0) {
        return 0;
    }
    return 1;
}
}  // namespace gamecore

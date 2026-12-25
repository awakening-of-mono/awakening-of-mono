#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of iosMakeLightColorMatrix (PREVIEW KERNEL 0x4000CD68).
// UPGRADED: mods -- iosMakeLightColorMatrix is hookable
inline void iosMakeLightColorMatrix(float* out, const float* color0, const float* color1, const float* color2,
                                    const float* color3) {
    AOM_MOD_HOOK(iosMakeLightColorMatrix, out, color0, color1, color2, color3);
    std::memcpy(out + 0, color0, 16);
    std::memcpy(out + 4, color1, 16);
    std::memcpy(out + 8, color2, 16);
    std::memcpy(out + 12, color3, 16);
}

// Exact port of iosMakeNormalLightMatrix (PREVIEW KERNEL 0x4000CC38).
// UPGRADED: mods -- iosMakeNormalLightMatrix is hookable
inline void iosMakeNormalLightMatrix(float* out, const float* dir0, const float* dir1, const float* dir2,
                                     const float* dir3) {
    AOM_MOD_HOOK(iosMakeNormalLightMatrix, out, dir0, dir1, dir2, dir3);
    const float negOne = vu0::VF00.x - vu0::VF00.w;  // vsubbc.x.w vf5,vf0,vf0 = -1
    const float* const src[4] = {dir0, dir1, dir2, dir3};
    vu0::vec4f vf[4];
    for (int i = 0; i < 4; i++) {
        vf[i] = vu0::load(src[i]);  // lqc2 vf24..27
        vf[i].x *= negOne;          // vmulbc.xyz.x (w untouched)
        vf[i].y *= negOne;
        vf[i].z *= negOne;
    }
    for (int i = 0; i < 4; i++) {
        const float dot = vf[i].x * vf[i].x + vf[i].y * vf[i].y + vf[i].z * vf[i].z;
        const float q = vu0::vrsqrt(vu0::VF00.w, dot);
        vf[i].x *= q;  // vmulq.xyz (w untouched)
        vf[i].y *= q;
        vf[i].z *= q;
    }
    auto lane = [](const vu0::vec4f& a, int i) -> float { return i == 0 ? a.x : i == 1 ? a.y : i == 2 ? a.z : a.w; };
    for (int r = 0; r < 4; r++) {
        out[r * 4 + 0] = lane(vf[0], r);
        out[r * 4 + 1] = lane(vf[1], r);
        out[r * 4 + 2] = lane(vf[2], r);
        out[r * 4 + 3] = lane(vf[3], r);
    }
}

}  // namespace kernel

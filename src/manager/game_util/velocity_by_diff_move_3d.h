#pragma once

#include "../../kernel/math/vu0_intrinsics.h"

// Exact port of GAMEUTIL_get_velocity_by_diff_move3D (PREVIEW MANAGER 0x40204840)
// image
// UPGRADED: mods -- GAMEUTIL_get_velocity_by_diff_move3D is hookable
// UNRECOVERABLE: cross-pool argument ORDER.  a0/a1 and f12/f13 are drawn from INDEPENDENT PS2
// EABI pools, so every interleaving compiles to byte-identical PS2 code.  CHOICE: floats
// first, pointers last -- the order the surviving body already used, and the order the rest of
// the GAMEUTIL family in this tree uses (GAMEUTIL_get_limit_clip_yaw_abs, GAMEUTIL_increase_
// pitch: floats, then the GPR out-parameters).  No call site exists, so the choice moves
// nothing.
inline float GAMEUTIL_get_velocity_by_diff_move3D(float fallback, float timeScale, const float* posA,
                                                  const float* posB) {
    AOM_MOD_HOOK(GAMEUTIL_get_velocity_by_diff_move3D, fallback, timeScale, posA, posB);
    float result = fallback;  // 4005484c, the plain delay slot
    if (timeScale == 0.0f) {  // 40054844 c.eq.s / 40054848 bc1t
        return result;
    }
    const vu0::vec4f vf5 = vu0::load(posA);  // 40054850
    const vu0::vec4f vf6 = vu0::load(posB);  // 40054854
    vu0::vec4f vf7;                          // 40054858 vsub.xyzw
    vf7.x = vf5.x - vf6.x;
    vf7.y = vf5.y - vf6.y;
    vf7.z = vf5.z - vf6.z;
    vf7.w = vf5.w - vf6.w;  // computed, then overwritten at 40054868
    vf7.x = vf7.x * vf7.x;  // 4005485c vmul.xyz
    vf7.y = vf7.y * vf7.y;
    vf7.z = vf7.z * vf7.z;
    vf7.w = vf7.x + vf7.y + vf7.z;             // 40054860..68, vf0.w == 1.0f
    result = vu0::vsqrt(vf7.w);                // 4005486c vsqrt Q / 40054874 cfc2
    return ::vu0::ps2_div(result, timeScale);  // 40054884 div.s
}

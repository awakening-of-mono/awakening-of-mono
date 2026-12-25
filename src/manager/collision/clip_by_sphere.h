#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

struct CameraContext;  // Forward declaration

// Forward declaration - returns pointer to camera context
CameraContext* iosgluGetCameraContext();

// Exact port of clipBySphere (RETAIL MANAGER 0x4020BF98)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020BA40 -- the world->clip matrix is at camera context +0x5A0
// input = {centre.xyz, radius}; returns the vclipw flags & 0x3F (0 = on screen).
// UPGRADED: mods -- clipBySphere is hookable
inline uint32_t clipBySphere(const vu0::vec4f* input) {
    AOM_MOD_HOOK(clipBySphere, input);
    using namespace vu0;
    CameraContext* ctx = iosgluGetCameraContext();
    const vec4f* const m1 = reinterpret_cast<const vec4f*>(ctx->clipMatrix);
    const vec4f* const m2 = reinterpret_cast<const vec4f*>(ctx->matrix5A0);
    const vec4f v = *input;

    // 4020bfc4 vaddbc.x.w / 4020bfcc vmove.yzw: vf26 = {radius, 0, 0, 1}
    const vec4f rad = {v.w, 0.0f, 0.0f, 1.0f};
    vec4f acc = vmulabc_x(m1[0], rad);
    acc = vmaddabc_y(acc, m1[1], rad);
    acc = vmaddabc_z(acc, m1[2], rad);
    const vec4f r = vmaddbc_w(acc, m1[3], rad);

    acc = vmulabc_x(m2[0], v);
    acc = vmaddabc_y(acc, m2[1], v);
    acc = vmaddabc_z(acc, m2[2], v);
    vec4f c = vmaddbc_w(acc, m2[3], VF00);

    c.w = c.w + r.x;  // 4020c000 vaddbc.w.x: only w widens
    return vclipw(c) & 0x3F;
}

}  // namespace manager

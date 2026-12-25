#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of iosCubicBezier (PREVIEW KERNEL 0x4000B348):
// UPGRADED: mods -- iosCubicBezier is hookable
inline float iosCubicBezier(const float* control, float t) {
    AOM_MOD_HOOK(iosCubicBezier, control, t);
    float t2 = t * t;
    float omt = 1.0f - t;
    float omt2 = omt * omt;
    float c = 2.0f * omt * t;
    return omt2 * control[0] + c * control[1] + t2 * control[2];
}

// Exact port of iosCubicBezierVectorXYZ (PREVIEW KERNEL 0x4000B458)
// UPGRADED: mods -- iosCubicBezierVectorXYZ is hookable
//   Quadratic blend of the three qwords at src; every step is .xyz-masked, so out.w is src[0].w
//   (the 0x4000B47C sqc2 of `vmulbc.xyz.x vf5` still carries the lqc2'd w).
inline void iosCubicBezierVectorXYZ(float* out, const float* src, float t) {
    AOM_MOD_HOOK(iosCubicBezierVectorXYZ, out, src, t);
    const float omt = 1.0f - t;
    const float w0 = omt * omt;        // 0x4000B468
    const float w1 = (omt + omt) * t;  // 0x4000B480 add.s / 0x4000B488 mul.s
    const float w2 = t * t;            // 0x4000B4B0
    float o[4] = {src[0] * w0, src[1] * w0, src[2] * w0, src[3]};
    for (int i = 0; i < 3; i++)
        o[i] = o[i] + src[4 + i] * w1;  // vadd.xyz 0x4000B4A8
    for (int i = 0; i < 3; i++)
        o[i] = o[i] + src[8 + i] * w2;  // vadd.xyz 0x4000B4D4
    out[0] = o[0];
    out[1] = o[1];
    out[2] = o[2];
    out[3] = o[3];
}

// Exact port of iosCubicInterVectorXYZ (PREVIEW KERNEL 0x4000B388)
// UPGRADED: mods -- iosCubicInterVectorXYZ is hookable
//   s = iosCubicBezier's scalar over weights[0..2] (same instructions, 0x4000B388..C0), then
//   out.xyz = a*s + b*(1-s) (vmulabc.xyz.x / vmaddbc.xyz.w, 0x4000B3D8/DC); out.w = a.w.
inline void iosCubicInterVectorXYZ(float* out, const float* a, const float* b, const float* weights, float t) {
    AOM_MOD_HOOK(iosCubicInterVectorXYZ, out, a, b, weights, t);
    const float omt = 1.0f - t;
    const float s = ((omt * omt) * weights[0] + ((omt + omt) * t) * weights[1]) + (t * t) * weights[2];
    const float r = 1.0f - s;  // 0x4000B3D4 vsubbc.w.x vf8,vf0,vf7
    const float aw = a[3];
    const float ox = a[0] * s + b[0] * r, oy = a[1] * s + b[1] * r, oz = a[2] * s + b[2] * r;
    out[0] = ox;
    out[1] = oy;
    out[2] = oz;
    out[3] = aw;
}

// Exact port of iosFourthBezier (PREVIEW KERNEL 0x4000B3F0):
// UPGRADED: mods -- iosFourthBezier is hookable
inline float iosFourthBezier(const float* control, float t) {
    AOM_MOD_HOOK(iosFourthBezier, control, t);
    float t2 = t * t;
    float t3 = t2 * t;
    float omt = 1.0f - t;
    float omt2 = omt * omt;
    float omt3 = omt2 * omt;
    return omt3 * control[0] + 3.0f * omt2 * t * control[1] + 3.0f * omt * t2 * control[2] + t3 * control[3];
}

}  // namespace kernel

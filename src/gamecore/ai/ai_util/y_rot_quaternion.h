#pragma once
#include "../../../kernel/math/ios_math_constants.h"
#include "ai_util_decls.h"

namespace gamecore {

// ========================================================================
// Geometry utility functions â€” ported from GAMECORE VU0 decompilation
// ========================================================================


void AI_GetRandomCylinderOfs(float minR, float maxR, float minH, float maxH, float* out);

// Exact port of AI_GetYRotQuaternion (PREVIEW GAMECORE 0x4018AE70)
// UPGRADED: mods -- AI_GetYRotQuaternion is hookable
// The yaw-only part of the quaternion at a1: rotate ZUnitVector by it, flatten y, normalise,
// and rebuild a rotation about Y from the cosine (fwd.z) with the side picked by fwd.x.
inline void AI_GetYRotQuaternion(float* outQuat, const float* dir) {
    AOM_MOD_HOOK(AI_GetYRotQuaternion, outQuat, dir);
    using namespace vu0;
    const vec4f vf8 = load(::ZUnitVector);  // 0x4018AE88
    vec4f vf11 = load(dir);                 // 0x4018AE90, all 4 lanes
    // 0x4018AE8C..0x4018AEF8: the quaternion->matrix block times vf8, dest-masked lanes kept.
    const vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};
    vec4f vf14 = {0.0f, 0.0f, 0.0f, 0.0f}, vf15 = vf14, vf16 = vf14;
    vec4f ACC = vopmula(vf11, vf12);
    vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
    vec4f vf10 = {ACC.x + vf11.x * vf12.x, ACC.y + vf11.y * vf12.y, ACC.z + vf11.z * vf12.z, 0.0f};
    const vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
    ACC = vopmula(vf11, vf10);
    vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};
    vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};
    ACC = vopmula(vf13, vf12);
    vec4f vf17 = {ACC.x + vf13.x * vf12.x, ACC.y + vf13.y * vf12.y, ACC.z + vf13.z * vf12.z, 0.0f};
    ACC = vopmula(vf15, vf12);
    vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};
    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);
    ACC = vmulabc_x(vf14, vf8);
    ACC = vmaddabc_y(ACC, vf15, vf8);
    ACC = vmaddabc_z(ACC, vf16, vf8);
    vec4f fwd = vmaddbc_w(ACC, VF00, vf8);
    // 0x4018AF00..0x4018AF24: y cleared, xyz normalised with vrsqrt (w kept).
    fwd.y = 0.0f;
    const float q = vrsqrt(1.0f, (fwd.x * fwd.x + fwd.y * fwd.y) + fwd.z * fwd.z);
    fwd = {fwd.x * q, fwd.y * q, fwd.z * q, fwd.w};
    // 0x4018AF30..0x4018AF50: cosine = fwd . ZUnitVector.
    const vec4f z = load(::ZUnitVector);
    const float cosine = (fwd.x * z.x + fwd.y * z.y) + fwd.z * z.z;
    // 0x4018AF54..0x4018AF98: `lwc1 f1,0(sp)` is fwd.x; <= 0 rotates about YUnitVector.
    if (fwd.x <= 0.0f) {
        ::kernel::SetQuaternionByCosineAxisRotateVWithNoRegularize(outQuat, ::YUnitVector, cosine);
    } else {
        ::kernel::SetQuaternionByCosineAxisRotateVWithNoRegularize(outQuat, ::YUnitVectorInv, cosine);
    }
}

// Exact port of AI_GetYRotQuaternionFromVector (PREVIEW GAMECORE 0x4018C848):
// UPGRADED: mods -- AI_GetYRotQuaternionFromVector is hookable
inline void AI_GetYRotQuaternionFromVector(float* outQuat, const float* dirVec) {
    AOM_MOD_HOOK(AI_GetYRotQuaternionFromVector, outQuat, dirVec);
    using namespace vu0;

    // Constants (same as AI_GetYRotQuaternion)
    const vec4f Y_UP = {0.0f, 1.0f, 0.0f, 0.0f};     // 0x3060
    const vec4f Y_DOWN = {0.0f, -1.0f, 0.0f, 0.0f};  // 0x30b0

    // Load input vector (line 4018c850: lq v0,0(a1))
    vec4f vf5 = {dirVec[0], dirVec[1], dirVec[2], 0.0f};
    // Line 4018c858: afa00004 sw zero,4(sp) â€” explicitly zero w

    // Normalize (lines 4018c860-4018c878)
    // vmul vf7, vf5, vf5 â†’ square
    vec4f vf7 = vmul(vf5, vf5);

    // Dot product sum (lines 4018c864-4018c86c)
    // vmulabc.x ACC, vf0, vf7 â†’ ACC = vf7.x
    vec4f ACC = vmulabc_x(VF00, vf7);
    // vmaddabc.y ACC, vf0, vf7 â†’ ACC += vf7.y
    ACC = vmaddabc_y(ACC, VF00, vf7);
    // vmaddbc.z vf7, vf0, vf7 â†’ vf7 = ACC + vf7.z
    vf7 = vmaddbc_z(ACC, VF00, vf7);

    // vrsqrt Q, vf0w, vf7w â†’ Q = 1/sqrt(lenÂ²)
    float Q = vrsqrt(VF00.w, vf7.x);

    // vmulq vf5, vf5, Q â†’ normalize
    vf5 = vmulq(vf5, Q);

    // Dot with Y-up vector (lines 4018c888-4018c8a4)
    // 0x4018c884 names ZUnitVector -- same shape as the sibling above.
    const ::vu0::vec4f kZUnitVector = ::vu0::load(::ZUnitVector);
    vec4f vf6 = kZUnitVector;
    // vaddbc.w vf7, vf0, vf0 â†’ vf7 = {0,0,0,1}
    vf7 = vaddbc_w(VF00, VF00);
    // vmul vf6, vf5, vf6
    vf6 = vmul(vf5, vf6);

    // Dot sum (lines 4018c898-4018c8a0)
    // vaddabc.x ACC, vf0, vf6
    ACC = vmulabc_x(VF00, vf6);
    // vmaddabc.y ACC, vf7, vf6
    ACC = vmaddabc_y(ACC, vf7, vf6);
    // vmaddbc.z vf6, vf7, vf6
    vf6 = vmaddbc_z(ACC, vf7, vf6);

    // Extract dot result (line 4018c8a4: qmfc2 v0, vf6)
    float cosAngle = qmfc2_x(vf6);

    // Line 4018c8ac: lwc1 f1,0(sp) â€” load Y component
    float yComponent = vf5.y;

    if (yComponent <= 0.0f) {
        // Use Y-up axis (line 4018c8c4: addiu a1,a1,12384 â†’ 0x3060)
        alignas(16) float axis[4] = {Y_UP.x, Y_UP.y, Y_UP.z, Y_UP.w};  // YUnitVector, read as a quadword
        ::kernel::SetQuaternionByCosineAxisRotateVWithNoRegularize(outQuat, axis, cosAngle);
    } else {
        // Use Y-down axis (line 4018c8e4: addiu a1,a1,12464 â†’ 0x30b0)
        alignas(16) float axis[4] = {Y_DOWN.x, Y_DOWN.y, Y_DOWN.z, Y_DOWN.w};  // YUnitVectorInv
        ::kernel::SetQuaternionByCosineAxisRotateVWithNoRegularize(outQuat, axis, cosAngle);
    }
}
}  // namespace gamecore

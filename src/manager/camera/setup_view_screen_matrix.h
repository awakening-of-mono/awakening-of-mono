#pragma once
// Exact port of setupViewScreenMatrix (PREVIEW MANAGER 0x402D90C0)
// Name invented: not in the binary

#include "camera_context_struct.h"
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_matrix.h"  // ::kernel::Mat4 / iosUnitMatrix (KERNEL 0x4000C970)
#include "../../kernel/kernel_decls.h"     // ::kernel::getDrawScreenWidth / getDrawScreenHeight

namespace manager {

// Exact port of setupViewScreenMatrix (RETAIL MANAGER 0x402E70D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D90C0 -- the half extents come from the DRAW screen size
// UPGRADED: mods -- setupViewScreenMatrix is hookable
//   View matrix setup — called as tail from SetVSMatrix.
inline void setupViewScreenMatrix(uint8_t* ctx) {
    AOM_MOD_HOOK(setupViewScreenMatrix, ctx);
    using namespace vu0;
    CameraContext* const c = reinterpret_cast<CameraContext*>(ctx);

    // Get input dimensions/parameters
    int32_t val1 = ::kernel::getDrawScreenWidth() >> 1;
    float fval1 = static_cast<float>(val1);

    int32_t val2 = ::kernel::getDrawScreenHeight() >> 1;
    float fval2 = static_cast<float>(val2);

    // Load context floats
    float zMax = c->zBufMax;     // 40
    float nearZ = c->nearClipZ;  // 44
    float farZ = c->farClipZ;    // 48
    float zMin = c->zBufMin;     // 36

    // Compute intermediate values
    constexpr float c1 = 1.0f;  // 0x3f80
    float negZMax = -zMax;
    float f21 = ::vu0::ps2_div((farZ * nearZ * (zMax - zMin)), (farZ - nearZ));
    float zOffset = ::vu0::ps2_div((negZMax * nearZ + zMin * farZ), (farZ - nearZ));

    alignas(16) float drawHalf[4];      // sp+0
    alignas(16) float screenHalf[4];    // sp+16
    alignas(16) float screenMtx[4][4];  // sp+32

    // Set up sp+0..31
    drawHalf[0] = fval1;
    drawHalf[1] = fval2;
    *reinterpret_cast<uint32_t*>(&drawHalf[2]) = 0;
    *reinterpret_cast<uint32_t*>(&drawHalf[3]) = 0;

    constexpr float kScreenHalfExtent[4] = {512.0f, 512.0f, 0.0f, 0.0f};  // 0x4032A3A0
    std::memcpy(screenHalf, kScreenHalfExtent, sizeof(kScreenHalfExtent));

    // Call helper with ctx+192
    uint8_t* ctx192 = reinterpret_cast<uint8_t*>(c->matrixC0);
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(ctx192));

    // Set initial values in ctx
    float f0_ctx16 = c->projectionDistance;
    c->matrixC0[0] = f0_ctx16;
    c->matrixC0[10] = 0.0f;      // 232
    c->matrixC0[15] = 0.0f;      // 252
    c->matrixC0[14] = c1;        // 248
    c->matrixC0[11] = c1;        // 236
    c->matrixC0[5] = -f0_ctx16;  // 212

    // Build transform matrix on stack at sp+32
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(screenMtx));

    // Copy values from ctx to stack matrix
    screenMtx[0][0] = c->screenScaleX;   // +20
    screenMtx[1][1] = c->screenScaleY;   // +24
    screenMtx[3][0] = c->screenOffsetX;  // +28
    screenMtx[3][1] = c->screenOffsetY;  // +32
    screenMtx[2][2] = f21;
    screenMtx[3][2] = zOffset;

    vec4f row0 = load(screenMtx[0]);
    vec4f row1 = load(screenMtx[1]);
    vec4f row2 = load(screenMtx[2]);
    vec4f row3 = load(screenMtx[3]);

    vec4f col0 = load(ctx192 + 0);
    vec4f col1 = load(ctx192 + 16);
    vec4f col2 = load(ctx192 + 32);
    vec4f col3 = load(ctx192 + 48);

    // Use the 4x4 matrix multiply helper
    vec4f result0 = mat4_mul_vec4(row0, row1, row2, row3, col0);
    vec4f result1 = mat4_mul_vec4(row0, row1, row2, row3, col1);
    vec4f result2 = mat4_mul_vec4(row0, row1, row2, row3, col2);
    vec4f result3 = mat4_mul_vec4(row0, row1, row2, row3, col3);

    store(ctx192 + 0, result0);
    store(ctx192 + 16, result1);
    store(ctx192 + 32, result2);
    store(ctx192 + 48, result3);

    // Continue with more calculations and buffer setups...
    uint8_t* ctx64 = reinterpret_cast<uint8_t*>(c->matrix40);
    uint8_t* ctx128 = reinterpret_cast<uint8_t*>(c->matrix80);
    uint8_t* ctx256 = reinterpret_cast<uint8_t*>(c->matrix100);

    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(ctx64));

    // More complex float calculations
    float f0_2c = c->nearClipZ;  // 44
    float drawHalfX = drawHalf[0];
    float drawHalfY = drawHalf[1];

    constexpr float c_neg2 = -2.0f;  // 0xc000
    float f21_calc = ::vu0::ps2_div(f0_2c * drawHalfX, c->projectionDistance);
    float projScaleY = ::vu0::ps2_div(f0_2c * drawHalfY, c->projectionDistance);

    c->matrix40[0] = ::vu0::ps2_div(f0_2c, f21_calc);
    c->matrix40[11] = c1;  // 108

    float f1_2c_v2 = c->nearClipZ;
    float f0_30 = c->farClipZ;
    float matYScale = ::vu0::ps2_div(f1_2c_v2, projScaleY);
    c->matrix40[15] = 0.0f;  // 124

    float f2_calc = ::vu0::ps2_div(f0_30 * f1_2c_v2 * c_neg2, (f0_30 - f1_2c_v2));
    float f0_calc = ::vu0::ps2_div((f0_30 + f1_2c_v2), (f0_30 - f1_2c_v2));

    c->matrix40[5] = matYScale;  // 84
    c->matrix40[10] = f0_calc;   // 104
    c->matrix40[14] = f2_calc;   // 120

    // The binary issues exactly FIVE iosUnitMatrix calls (0x402d9198/1c8/2ac/318/3d0); this is
    // the fourth, and ctx+0x78 above is its delay slot. Do not add a sixth.
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(ctx128));

    // Final calculations
    float f0_10 = c->projectionDistance;  // 16
    float f1_14 = c->screenScaleX;        // 20
    float f2_2c_v3 = c->nearClipZ;        // 44

    float f0_final = ::vu0::ps2_div(f0_10 * f1_14 * f21_calc, f2_2c_v3);
    c->matrix80[0] = f0_final;
    c->matrix80[15] = c1;  // 188

    float f8_10_v2 = c->projectionDistance;  // 16
    float f1_18 = c->screenScaleY;           // 24
    float f3_2c_v4 = c->nearClipZ;           // 44
    float f6_28 = c->zBufMax;                // 40
    float f2_24 = c->zBufMin;                // 36
    float f4_1c = c->screenOffsetX;          // 28
    float f5_20 = c->screenOffsetY;          // 32

    float screenHalfX = screenHalf[0];
    float screenHalfY = screenHalf[1];
    constexpr float c_half = 0.5f;  // 0x3f00

    float f7_mul = f3_2c_v4 * screenHalfX;
    float f9_mul = f3_2c_v4 * screenHalfY;
    float f0_neg = ::vu0::ps2_div(-f8_10_v2 * f1_18 * projScaleY, f3_2c_v4);
    float f1_sum = (f6_28 + f2_24) * c_half;
    float f2_diff = (f2_24 - f6_28) * c_half;

    c->matrix80[12] = f4_1c;  // 176
    c->matrix80[13] = f5_20;  // 180

    float f21_div = ::vu0::ps2_div(f7_mul, f8_10_v2);
    float f23_div = ::vu0::ps2_div(f9_mul, f8_10_v2);

    c->matrix80[14] = f1_sum;   // 184
    c->matrix80[10] = f2_diff;  // 168
    c->matrix80[5] = f0_neg;    // 148

    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(ctx256));

    // Final results
    c->matrix100[0] = ::vu0::ps2_div(f0_2c, f21_div);
    c->matrix100[11] = c1;  // 300

    float f1_2c_final = c->nearClipZ;
    float f0_30_final = c->farClipZ;
    float f4_final = ::vu0::ps2_div(f1_2c_final, f23_div);
    c->matrix100[15] = 0.0f;  // 316

    float f2_final = ::vu0::ps2_div(f0_30_final * f1_2c_final * c_neg2, (f0_30_final - f1_2c_final));
    float f0_final2 = ::vu0::ps2_div((f0_30_final + f1_2c_final), (f0_30_final - f1_2c_final));

    c->matrix100[5] = f4_final;    // 276
    c->matrix100[10] = f0_final2;  // 296
    c->matrix100[14] = f2_final;   // 312
}

}  // namespace manager

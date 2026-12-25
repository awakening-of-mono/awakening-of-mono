#pragma once

#include <cstring>
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"

// Forward declarations for callees already ported in camera_default_angle.h
inline float compute_squared_array_diff(const float* arr1, const float* arr2, int32_t index);
inline float compute_hermite_coefficient(const float* arr1, const float* arr2, const float* arr3, int32_t index);
inline int32_t is_param_in_unit_range(float param);

namespace manager {
int GAMEUTIL_get_answer_of_2jihouteishiki(float a, float b, float c, float* outRoot1, float* outRoot2);
}

// Exact port of camera_hermite_interpolation_with_distance_check (PREVIEW GAMECORE 0x401B7BB8)
// Name invented: not in the binary
// UPGRADED: mods -- camera_hermite_interpolation_with_distance_check is hookable
inline int32_t camera_hermite_interpolation_with_distance_check(
    uint8_t* result,     // a0 = s3 - output position vector
    uint8_t* pos2,       // a1 = s2 - second input position
    uint8_t* pos1,       // a2 = s1 - first input position
    uint8_t* pos0,       // a3 = s0 - third input position (start of stack locals)
    float adjustedParam  // f12 - parameter adjusted by constant (~0.01)
) {
    AOM_MOD_HOOK(camera_hermite_interpolation_with_distance_check, result, pos2, pos1, pos0, adjustedParam);
    using namespace vu0;

    // MIPS register variables (declared once at function scope)
    // s0..s3 hold the four pointer arguments; callers pass host stack buffers, so pointer-width.
    std::uintptr_t s0, s1, s2, s3;
    bool found;
    float d10Sq, cross, d21Sq, cross2, d21Sq2, d10Sq1, cross1, d21Sq1, f28, tParam;

    // Entry: load constant 0x3c23d70a (401b7bb8-401b7bc0)
    //   lui at,0x3c23 / ori at,at,0xd70a / mtc1 at,f0
    uint32_t constBits = 0x3c23d70au;
    float kThreshold;
    std::memcpy(&kThreshold, &constBits, 4);  // ≈ 0.00999999978 (approximately 0.01)

    // Setup (401b7bc4-401b7c04)
    s3 = reinterpret_cast<uintptr_t>(result);
    s2 = reinterpret_cast<uintptr_t>(pos2);
    s1 = reinterpret_cast<uintptr_t>(pos1);
    s0 = reinterpret_cast<uintptr_t>(pos0);
    found = false;  // return value, initialized to 0

    f28 = 0.0f;                                  // mtc1 zero,f28
    adjustedParam = adjustedParam - kThreshold;  // sub.s f12,f12,f0

    if (adjustedParam < f28) {
        adjustedParam = f28;  // 401b7c2c mov.s f12,f28
    }

    f28 = adjustedParam * adjustedParam;  // 401b7c30: mul.s f28,f12,f12

    // VU0 distance check 1: ||pos0 - pos2||^2  (401b7c34-401b7c58)
    vec4f vf5 = load(reinterpret_cast<uint8_t*>(s0));
    vec4f vf6 = load(reinterpret_cast<uint8_t*>(s2));
    vec4f vf7 = vsub(vf5, vf6);
    vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
    vf7.x = vaddbc_y(vf7, vf7).x;                      // vaddbc.x.y vf7,vf7,vf7
    vf7.x = vaddbc_z(vf7, vf7).x;                      // vaddbc.x.z vf7,vf7,vf7
    float distSq0_2 = vf7.x;                           // qmfc2 v0,vf7 / mtc1 v0,f0

    if (!(f28 <= distSq0_2)) {
        // VU0 distance check 2: ||pos0 - pos1||^2  (401b7c60-401b7c84)
        vf5 = load(reinterpret_cast<uint8_t*>(s0));  // lqc2 vf5,0(s0)
        vf6 = load(reinterpret_cast<uint8_t*>(s1));  // lqc2 vf6,0(s1)
        vf7 = vsub(vf5, vf6);                        // vsub.xyzw vf7,vf5,vf6
        vf7 = vmove_xyz(vf7, vmul(vf7, vf7));        // 401b7c6c vmul.xyz
        vf7.x = vaddbc_y(vf7, vf7).x;                // 401b7c70 vaddbc.x.y
        vf7.x = vaddbc_z(vf7, vf7).x;                // 401b7c74 vaddbc.x.z
        float distSq0_1 = vf7.x;

        if (distSq0_1 <= f28) {
            // Early exit: copy pos1 to result (401b7c8c-401b7c94)
            vec4f v0_vec = load(reinterpret_cast<uint8_t*>(s1));  // lq v0,0(s1)
            found = true;                                         // addiu s4,zero,1
            store(reinterpret_cast<uint8_t*>(s3), v0_vec);        // (deferred to 401b7de8)
            return static_cast<int32_t>(found);                   // (jump to epilogue)
        }

        // Hermite spline coefficient computation (401b7c98-401b7d5c)
        // Computes weighted sum of squared differences and cross terms for 3 control points.
        // Pattern: 3 iterations over indices 0,1,2, each calling all 3 helper functions.

        const float* p2 = reinterpret_cast<const float*>(s2);
        const float* p1 = reinterpret_cast<const float*>(s1);
        const float* p0 = reinterpret_cast<const float*>(s0);

        // Load -1.0 for coefficient adjustments (401b7c9c-401b7ca0)
        uint32_t negOneBits = 0xbf800000u;  // -1.0f
        std::memcpy(&tParam, &negOneBits, 4);

        d21Sq = compute_squared_array_diff(p2, p1, 0);
        cross = compute_hermite_coefficient(p2, p1, p0, 0);
        d10Sq = compute_squared_array_diff(p1, p0, 0);
        d21Sq1 = compute_squared_array_diff(p2, p1, 1);
        cross1 = compute_hermite_coefficient(p2, p1, p0, 1);
        d10Sq1 = compute_squared_array_diff(p1, p0, 1);
        d10Sq = d10Sq + d10Sq1;  // 0x401B7D2C
        d21Sq2 = compute_squared_array_diff(p2, p1, 2);
        cross2 = compute_hermite_coefficient(p2, p1, p0, 2);
        const float sq2 = compute_squared_array_diff(p1, p0, 2);  // 0x401B7D54
        d21Sq = d21Sq + d21Sq1;                                   // 0x401B7D5C
        d10Sq = d10Sq + sq2;                                      // 0x401B7D60
        cross = cross + cross1;                                   // 0x401B7D68

        float coef_a = d21Sq + d21Sq2;  // 0x401B7D70 f12
        float coef_b = d10Sq - f28;     // 0x401B7D74 f14
        float coef_c = cross + cross2;  // 0x401B7D7C f13

        float param1, param2;
        ::manager::GAMEUTIL_get_answer_of_2jihouteishiki(coef_a, coef_c, coef_b, &param1, &param2);

        // Validate parameters with is_param_in_unit_range (401b7d80-401b7da8)
        // Tries param1 first, then param2 if param1 fails, defaults to tParam (-1.0) if both fail
        int32_t valid1 = is_param_in_unit_range(param1);  // jal 401b8e60
        if (valid1 != 0) {
            tParam = param1;  // c7bd0000: lwc1 f29,0(sp)
        } else {
            int32_t valid2 = is_param_in_unit_range(param2);  // jal 401b8e60 again
            if (valid2 != 0) {
                tParam = param2;  // c7bd0004: lwc1 f29,4(sp)
            }
            // else tParam stays -1.0
        }

        // Final validation and VU0 lerp (401b7da8-401b7de0)
        int32_t finalValid = is_param_in_unit_range(tParam);  // jal 401b8e60
        if (finalValid == 1) {
            vf7 = qmtc2(tParam);                                 // 401b7dc0 qmtc2 t0,vf7
            vf5 = load(reinterpret_cast<uint8_t*>(s2));          // lqc2 vf5,0(s2)
            vf6 = load(reinterpret_cast<uint8_t*>(s1));          // lqc2 vf6,0(s1)
            const vec4f vf8 = vsubbc_x(VF00, vf7);               // 401b7dcc vsubbc.w.x: only .w is read
            const vec4f acc = vmulabc_x(vf5, vf7);               // 401b7dd0 vmulabc.xyz.x
            vf5 = vmove_xyz(vf5, vmaddbc_xyz_w(acc, vf6, vf8));  // 401b7dd4 vmaddbc.xyz.w

            store(reinterpret_cast<uint8_t*>(s3), vf5);  // sqc2 vf5,0(s3)
            found = true;                                // addiu s4,zero,1
            return static_cast<int32_t>(found);
        }
    }

    // Fallback: copy pos2 to result (401b7de8)
    vec4f v0_final = load(reinterpret_cast<uint8_t*>(s2));  // lq v0,0(s2)
    store(reinterpret_cast<uint8_t*>(s3), v0_final);        // sq v0,0(s3)

    // Epilogue (401b7dec-401b7e34): return s4
    return static_cast<int32_t>(found);
}

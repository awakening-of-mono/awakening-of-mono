#pragma once

#include "../kernel_decls.h"
#include <intrin.h>

namespace kernel {

// Exact port of GetQuaternionByEulerYXZ (PREVIEW KERNEL 0x40010180):
// UPGRADED: mods -- GetQuaternionByEulerYXZ is hookable
inline void GetQuaternionByEulerYXZ(float* q, float pitchX, float yawY, float rollZ) {
    AOM_MOD_HOOK(GetQuaternionByEulerYXZ, q, pitchX, yawY, rollZ);
    const float* const yAxis = ::YUnitVector;
    const float* const xAxis = ::XUnitVector;
    const float* const zAxis = ::ZUnitVector;

    q[0] = 0.0f;
    q[1] = 0.0f;
    q[2] = 0.0f;
    q[3] = 1.0f;           // sqc2 vf0,0(s0)   [0x400101a8]
    bool touched = false;  // v0              [0x40010184]

    // ---- block 1: Y axis, angle f13 ----                                  [0x400101b8-e234]
    if (yawY != 0.0f) {
        const int32_t raw = static_cast<int32_t>((yawY * 32768.0f) / 3.1415925f);   // cvt.w.s
        const int16_t ang = static_cast<int16_t>(0u - static_cast<uint32_t>(raw));  // subu+sra
        float rot[4];
        SetQuaternionByAxisRotateVWithNoRegularize(rot, ang, yAxis);         // jal 0x4000f9d8
        ::vu0::store(q, ::vu0::quat_mul(::vu0::load(rot), ::vu0::load(q)));  // vf12 (x) vf11
        touched = true;                                                      // [0x40010234]
    }

    // ---- block 2: X axis, angle f12 ----                                  [0x40010238-e2c0]
    if (pitchX != 0.0f) {
        const int32_t raw = static_cast<int32_t>((pitchX * 32768.0f) / 3.1415925f);
        const int16_t ang = static_cast<int16_t>(0u - static_cast<uint32_t>(raw));
        float rot[4];
        SetQuaternionByAxisRotateVWithNoRegularize(rot, ang, xAxis);         // jal 0x4000f9d8
        ::vu0::store(q, ::vu0::quat_mul(::vu0::load(rot), ::vu0::load(q)));  // vf12 (x) vf11
        touched = true;                                                      // [0x400102c0]
    }

    // ---- block 3: Z axis, angle f14 ----                                  [0x400102c4-e34c]
    if (rollZ != 0.0f) {
        const int32_t raw = static_cast<int32_t>((rollZ * 32768.0f) / 3.1415925f);
        const int16_t ang = static_cast<int16_t>(0u - static_cast<uint32_t>(raw));
        float rot[4];
        SetQuaternionByAxisRotateVWithNoRegularize(rot, ang, zAxis);         // jal 0x4000f9d8
        ::vu0::store(q, ::vu0::quat_mul(::vu0::load(rot), ::vu0::load(q)));  // vf12 (x) vf11
        touched = true;                                                      // [0x4001034c]
    }

    // ---- normalize all four lanes, ONLY if a block ran ----               [0x40010350-e378]
    if (touched) {
        const ::vu0::vec4f v = ::vu0::load(q);
        ::vu0::store(q, ::vu0::vmulq(v, ::vu0::vrsqrt(::vu0::VF00.w, ::vu0::dot4(v, v))));
    }
}

}  // namespace kernel

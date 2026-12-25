#ifndef AOM_PLAYER_CAMSPACE_RE_H
#define AOM_PLAYER_CAMSPACE_RE_H

#include <cstdint>
#include <cmath>

#include "../../kernel/math/vu0_intrinsics.h"

namespace kernel {
// KERNEL 0x4000F990 / 0x4000F9D8 (src/kernel/math/quaternion.h).
void SetQuaternionByAxisRotateV(float* q, std::int16_t angle, const float* axis);
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle, const float* axis);
}

namespace manager {
inline void iosRotMatrixAxis(float* outMat, const float* axis, int32_t selector, float angleRad);  // 0x402AD650
}

namespace gamecore {

// Exact port of CAM_get_camera_space_axisXY (PREVIEW GAMECORE 0x401C1CB0)
// UPGRADED: mods -- CAM_get_camera_space_axisXY is hookable
inline int CAM_get_camera_space_axisXY(void* outAxisX, void* outAxisY, const void* basisIn, float angle) {
    AOM_MOD_HOOK(CAM_get_camera_space_axisXY, outAxisX, outAxisY, basisIn, angle);
    using namespace vu0;

    const float* s1 = reinterpret_cast<const float*>(basisIn);

    // 401c1cdc iosRotMatrixAxis(angle, sp(rotMat), basisIn, 1)
    alignas(16) float rotMat[16];  // sp[0..63]
    ::manager::iosRotMatrixAxis(rotMat, s1, 1, angle);

    vec4f vf5 = vec4f{0.0f, 1.0f, 0.0f, 0.0f};  // YUnitVector world-up
    alignas(16) float s0buf[4];                 // sp+64

    // 401c1cf4-d04 vf7 = cross(YUnitVector, basisIn), w = 0.
    {
        vec4f vf6 = load(s1);                    // lqc2 vf6,0(s1)
        {                                        // cross(YUnitVector, basisIn)
            vec4f acc = vopmula(vf5, vf6);       // vopmula.xyz ACC,vf5,vf6
            vec4f vf7 = vopmsub(acc, vf6, vf5);  // vopmsub.xyz vf7,vf6,vf5
            vf7.w = vf7.w - vf7.w;               // vsub.w vf7,vf7,vf7 -> 0
            store(s0buf, vf7);                   // sqc2 vf7,0(dst)
        }
    }

    // 401c1d08-d28 normalize the cross product (matches vrsqrt/vmulq exactly).
    {
        vec4f v = load(s0buf);  // lqc2 vf5,0(s0)
        // vmul.xyz vf7,vf5,vf5 ; vmulabc.w.x/vmaddabc.w.y/vmaddbc.w.z -> .w dot
        float dot = v.x * v.x + v.y * v.y + v.z * v.z;
        float q = vrsqrt(1.0f, dot);           // vrsqrt Q,vf0w,vf7w ; vwaitq
        v = {v.x * q, v.y * q, v.z * q, v.w};  // vmulq.xyz vf5,vf5,Q
        store(s0buf, v);                       // sqc2 vf5,0(s0)
    }

    // 401c1d2c-d3c if (outAxisX != 0) outAxisX = rotMat * normCross.
    if (outAxisX != nullptr) {
        // jal 0xc940 iosApplyRotMatrix : a0=outAxisX, a1=rotMat(sp), a2=s0(normCross)
        ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(reinterpret_cast<float*>(outAxisX)),
                                    *reinterpret_cast<const ::kernel::Mat4*>(rotMat),
                                    *reinterpret_cast<const ::kernel::Mat4*>(s0buf));
    }

    // 401c1d40-d68 if (outAxisY != 0) outAxisY = rotMat * cross(basisIn, normCross).
    if (outAxisY != nullptr) {
        alignas(16) float spVec[4];          // sp+80 (a2)
        vec4f a = load(s1);                  // lqc2 vf5,0(s1) (basisIn)
        vec4f b = load(s0buf);               // lqc2 vf6,0(s0) (normCross)
        {                                    // cross(basisIn, normCross), w=0
            vec4f acc = vopmula(a, b);
            vec4f vf7 = vopmsub(acc, b, a);
            vf7.w = vf7.w - vf7.w;
            store(spVec, vf7);
        }
        // jal 0xc940 iosApplyRotMatrix : a0=outAxisY, a1=rotMat(sp), a2=spVec
        ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(reinterpret_cast<float*>(outAxisY)),
                                    *reinterpret_cast<const ::kernel::Mat4*>(rotMat),
                                    *reinterpret_cast<const ::kernel::Mat4*>(spVec));
    }

    // 401c1d6c-dbc pole-flag from basisIn.y vs +/-0.9998999834060669.
    float y = s1[1];  // lwc1 f1,4(s1)
    if (y < 0.0f) {   // c.olt.s f1,0 ; bc1f
        // 401c1d80 bf7ff972 = -0.9998999834 ; if (-0.9999 <= y) v0=1 else v0=0
        return (-0.9998999834060669f <= y) ? 1 : 0;
    }
    // 401c1da0 3f7ff972 = 0.9998999834 ; if (y <= 0.9999) v0=0 else v0=1
    return (y <= 0.9998999834060669f) ? 0 : 1;
}

}  // namespace gamecore

#endif  // AOM_PLAYER_CAMSPACE_RE_H

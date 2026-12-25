#pragma once
#include <cstdint>
#include "../ios/isys_accessors.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"
#include "../../manager/motion/motion_ik_struct.h"

namespace gamecore {

// Exact port of _setRootXYZHPB (PREVIEW GAMECORE 0x4013DAB0)
// UPGRADED: mods -- _setRootXYZHPB is hookable
inline void _setRootXYZHPB(float posX, float posY, float posZ, float heading, float pitch, float bank,
                           uint8_t* boneChain, uint8_t* boneData, float* baseQuat, float* outPos, float* scale) {
    AOM_MOD_HOOK(_setRootXYZHPB, posX, posY, posZ, heading, pitch, bank, boneChain, boneData, baseQuat, outPos, scale);
    using namespace vu0;

    const uint8_t* boneList = ::kernel::ps2mem::ps2ptr<const uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::SkeletonRec*>(boneChain)->nodes));

    alignas(16) float conj[4];
    {
        vec4f vf11 = load(baseQuat);
        const vec4f vf5 = {VF00.x - VF00.w, 0.0f, 0.0f, 0.0f};  // vsubbc.x.w: only .x written
        vf11 = vmulbc_xyz_x(vf11, vf5);
        store(conj, vf11);
    }

    constexpr float kDegToAngle = 182.04443f;  // 0x43360B60
    const float negPitch = -pitch;
    const int32_t headingCvt = ::vu0::ps2_cvt_w_s(::vu0::ps2_fmul(heading, kDegToAngle));
    const int16_t headingAngle = static_cast<int16_t>(0u - static_cast<uint32_t>(headingCvt));

    alignas(16) float accum[4];
    alignas(16) float quatH[4];
    alignas(16) float quatP[4];
    alignas(16) float quatB[4];

    int32_t bone = 0;
    do {
        float* q = reinterpret_cast<float*>(boneData + bone * 0x10);

        store(accum, quat_mul(load(q), load(conj)));
        std::memcpy(q, baseQuat, 16);

        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatH, headingAngle, ::YUnitVector);
        store(q, quat_mul(load(quatH), load(q)));

        const int32_t pitchCvt = ::vu0::ps2_cvt_w_s(::vu0::ps2_fmul(negPitch, kDegToAngle));
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            quatP, static_cast<int16_t>(0u - static_cast<uint32_t>(pitchCvt)), ::XUnitVector);
        store(q, quat_mul(load(quatP), load(q)));

        const int32_t bankCvt = ::vu0::ps2_cvt_w_s(::vu0::ps2_fmul(bank, kDegToAngle));
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            quatB, static_cast<int16_t>(0u - static_cast<uint32_t>(bankCvt)), ::ZUnitVector);
        store(q, quat_mul(load(quatB), load(q)));

        store(q, quat_mul(load(accum), load(q)));

        const vec4f vf14 = load(q);
        store(q, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));  // 0x4013dce0..dd00

        bone = reinterpret_cast<const ::manager::SkeletonNode*>(boneList + bone * 0x40)->nextSibling;
    } while (bone >= 0);

    // sp+32 is reused for the offset: (-x, y, -z, 0), scaled in xyz only.
    vec4f vf8 = {-posX, posY, -posZ, 0.0f};
    vf8 = vmove_xyz(vf8, vmul(vf8, load(scale)));  // 0x4013dd40 vmul.xyz
    vec4f r0, r1, r2;
    quat_matrix_rows(load(baseQuat), r0, r1, r2);  // 0x4013dd50..ddac
    const vec4f vf10 = mat4_mul_vec4(r0, r1, r2, VF00, vf8);
    const vec4f vf5 = load(outPos);
    store(outPos, vmove_xyz(vf5, vadd(vf5, vf10)));  // 0x4013ddd0 vadd.xyz
}
}  // namespace gamecore

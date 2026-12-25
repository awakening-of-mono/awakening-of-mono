#pragma once
#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::XUnitVector / ::YUnitVector / ::ZUnitVector
#include "../../manager/geometry/layout_class_struct.h"

namespace kernel {
inline std::int32_t isysGetThisSubThread();  // 0x4001C5D8
inline void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle,
                                                       const float* axis);  // 0x4000F9D8
}
namespace gamecore {
inline void AI_GetYRotQuaternion(float* outQuat, const float* dir);  // 0x4018AE70
}

// Exact port of applyQuaternionRotationChain (PREVIEW GAMECORE 0x4018F690), unnamed FUN_4018f690
// Name invented: not in the binary
// UPGRADED: mods -- applyQuaternionRotationChain is hookable
// The three axis operands are sect=0 DATA imports whose decoded addresses are +0x10 stale; the
// relocation names are YUnitVector (0x4018F760), ZUnitVector (0x4018F7AC), XUnitVector (0x4018F838).
inline std::int32_t applyQuaternionRotationChain(float yawRate, float pitch, float roll) {
    AOM_MOD_HOOK(applyQuaternionRotationChain, yawRate, pitch, roll);
    using namespace vu0;

    ::manager::LayoutClass* const selfLayout = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));

    // 0x4018F6D4..0x4018F754: yaw degrees = yawRate * 90 * dt (gcGlobalVar+0x190), clamped to +-170.
    float yaw = ::vu0::ps2_fmul(::vu0::ps2_fmul(yawRate, 90.0f), gcGlobal()->animeDelta);
    const bool over = (yaw < 0.0f) ? (yaw < -170.0f) : (170.0f < yaw);
    if (over)
        yaw = (yaw < 0.0f) ? -170.0f : 170.0f;

    const float kFixed = 32768.0f;  // 0x47000000
    const float kPi = 3.14159250f;  // 0x40490FDA
    alignas(16) float axisRotQuat[4], zAxisQuat[4], xAxisQuat[4], yRotQuat[4];
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
        axisRotQuat,
        static_cast<std::int16_t>(::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(yaw, kFixed), 180.0f))),
        ::YUnitVector);
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
        zAxisQuat, static_cast<std::int16_t>(::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(roll, kFixed), kPi))),
        ::ZUnitVector);

    // 0x4018F7D8..0x4018F810: sp+0x20 = yaw quat combined with the layout quaternion.
    vec4f sp20 = quat_mul(load(::kernel::ps2mem::ps2ptr<float>(selfLayout->quatPtr.addr)), load(axisRotQuat));
    ::gamecore::AI_GetYRotQuaternion(yRotQuat, reinterpret_cast<const float*>(&sp20));  // 0x4018F81C

    if (pitch == 0.0f) {
        sp20 = load(zAxisQuat);  // 0x4018F8A0
    } else {
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            xAxisQuat,
            static_cast<std::int16_t>(::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(pitch, kFixed), kPi))),
            ::XUnitVector);
        sp20 = quat_mul(load(zAxisQuat), load(xAxisQuat));  // 0x4018F864
    }
    sp20 = quat_mul(sp20, load(yRotQuat));  // 0x4018F8A8
    store(::kernel::ps2mem::ps2ptr<float>(selfLayout->quatPtr.addr),
          sp20);  // 0x4018F910
    return 1;
}

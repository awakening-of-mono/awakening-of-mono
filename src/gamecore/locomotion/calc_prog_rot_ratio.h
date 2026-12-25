#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "../motion/move_ctrl_work_struct.h"

namespace gamecore {

// Exact port of calcProgRotRatio (RETAIL GAMECORE 0x4020CC08)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ED538 -- the epsilon is 0x3C8EFA35 (preview 0x3C8EFA34); the 0x7FFFFFFF seed reads as FLT_MAX
// UPGRADED: mods -- calcProgRotRatio is hookable
inline float calcProgRotRatio(float angle, float motionRotLimit, float animeDelta, float rotLimit,
                              float rotInterpTime) {
    AOM_MOD_HOOK(calcProgRotRatio, angle, motionRotLimit, animeDelta, rotLimit, rotInterpTime);
    const float epsilon = 0x1.1df46ap-6f;  // 0x3C8EFA35
    // 0x3D088888 -- note `0.033333335f` is 0x3D088889, one ULP high.
    const float kOneThirtieth = 0x1.111110p-5f;

    // 4020cc54: the .rodata word 0x40233D90 holds 0x7FFFFFFF, FLT_MAX to the PS2 FPU and a NaN as a host
    // float; read as the FPU does.
    float globalRotOffset;
    {
        const std::uint32_t bits = 0x7FFFFFFFu;
        std::memcpy(&globalRotOffset, &bits, sizeof(bits));
        globalRotOffset = ::vu0::detail_vu0::flushIn(globalRotOffset);
    }
    float lerpFactor = ::manager::getRatioFromInterp(rotInterpTime, kOneThirtieth);  // 4020cc50, 0x3d088888
    float accumulatedRot = 0.0f;

    // If rotation velocity is significant, blend it toward zero
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    if ((kOneThirtieth <= rotInterpTime) && (epsilon < ::fabsf(ps2_fsub(0.0f, rotLimit)))) {
        accumulatedRot = ps2_fadd(ps2_fmul(rotLimit, kOneThirtieth), 0.0f);
        while (epsilon < ::fabsf(ps2_fadd(accumulatedRot, globalRotOffset))) {
            // Blend angular velocity toward 0
            rotLimit = ps2_fadd(ps2_fmul(lerpFactor, 0.0f), ps2_fmul(rotLimit, ps2_fsub(1.0f, lerpFactor)));
            if (!(epsilon < ::fabsf(ps2_fsub(0.0f, rotLimit))))
                break;
            accumulatedRot = ps2_fadd(accumulatedRot, ps2_fmul(rotLimit, kOneThirtieth));
        }
    }

    float ratio = 0.0f;
    if (0.0f < motionRotLimit) {
        accumulatedRot = ps2_fadd(accumulatedRot, angle);

        if (epsilon < ::fabsf(accumulatedRot)) {
            // Ratio = (angle / (time * range)) * 0.9, clamped to [-1, 1]
            ratio = ps2_fmul(::vu0::ps2_div(::fabsf(accumulatedRot), ps2_fmul(motionRotLimit, animeDelta)),
                             0x1.cccccc0p-1f);
            if (1.0f < ratio) {
                ratio = 1.0f;
            }

            // Sign correction based on angle and accumulatedRot signs
            if ((angle <= 0.0f) || (0.0f <= accumulatedRot)) {
                if ((angle < 0.0f) && (0.0f < accumulatedRot)) {
                    ratio = -ratio;
                }
            } else {
                ratio = -ratio;
            }
        }
    }

    return ratio;
}

// Exact port of calcProgRotRatioForMove2 (PREVIEW GAMECORE 0x401df7f8).
// UPGRADED: mods -- calcProgRotRatioForMove2 is hookable
// f14 is gcGlobalVar+0x190 (reloc at 0x401df804), and f16 comes through TWO `lw`s
// (0x401df808 `lw v1,28(a0)` then 0x401df810 `lw a1,0(v1)`), not one.
inline float calcProgRotRatioForMove2(float angle, void* moveObj) {
    AOM_MOD_HOOK(calcProgRotRatioForMove2, angle, moveObj);
    const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(moveObj);
    ::gamecore::BaseMoveTmpWork* const tmp = reinterpret_cast<::gamecore::BaseMoveTmpWork*>(base);
    const std::uintptr_t animClassAddr =
        static_cast<std::uintptr_t>(static_cast<uint32_t>(reinterpret_cast<std::int32_t&>(tmp->animationClass.addr)));
    const std::uintptr_t curMotion =
        static_cast<std::uintptr_t>(static_cast<uint32_t>(*reinterpret_cast<int32_t*>(animClassAddr)));
    return calcProgRotRatio(angle, tmp->motionRotationLimit, gcGlobal()->animeDelta, tmp->rotationLimit,
                            reinterpret_cast<::manager::MotionKind*>(curMotion)->rotationInterpTime);
}

}  // namespace gamecore

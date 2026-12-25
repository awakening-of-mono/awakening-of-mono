#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/vec.h"
#include <cstdint>
#include <cmath>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "move_ctrl_work_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_kind_struct.h"

// Canonical spellings of the leaves called below, copied verbatim from their defining
// headers.  Each is `inline` at its definition; none has C linkage.
namespace manager {
inline void PredictMotionGeometryPotentialWithScaleElem(uint8_t* outQuat, uint8_t* outPos, uint8_t* obj,
                                                        uint8_t* motionData, float frameA, float frameB);
inline float getRatioFromInterp(float total, float current);
}  // namespace manager

namespace gamecore {

// Exact port of calcNextMotRatio (RETAIL GAMECORE 0x4020C708)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ED078 -- an angle against headingAngle ignores headingAngle and saturates from 150 degrees
// UPGRADED: mods -- calcNextMotRatio is hookable
// UNRECOVERABLE: the ORDER of the two FP and two GPR arguments in the host signature. The PS2
//   EABI draws them from independent pools, so (float,float,gpr,gpr) and any interleaving
//   compile to identical PS2 code. CHOICE: floats first, as written. Tie-breaker: every
//   existing call site already spells it this way.
inline float calcNextMotRatio(float headingAngle, float turnScale, uint64_t charaObj, int* animClass) {
    AOM_MOD_HOOK(calcNextMotRatio, headingAngle, turnScale, charaObj, animClass);
    using namespace kernel;

    int curMotion = *animClass;
    ::manager::GetMotionResourceFrames(curMotion + 0x50);

    // Compute motion frames at -1.0 (previous) and target (next)
    alignas(16) uint8_t stack[0xb0];
    uint8_t* prevPos = &stack[0x00];   // sp+0
    uint8_t* prevDir = &stack[0x10];   // sp+16
    uint8_t* prevQuat = &stack[0x20];  // sp+32
    uint8_t* nextPos = &stack[0x30];   // sp+48
    uint8_t* nextDir = &stack[0x40];   // sp+64
    uint8_t* nextQuat = &stack[0x50];  // sp+80

    ::manager::PredictMotionGeometryPotentialWithScaleElem(
        prevQuat, prevPos, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(charaObj)),
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(curMotion)), 0.0f, -1.0f);
    ::kernel::GetZDirFromQuaternion(reinterpret_cast<float*>(prevDir), reinterpret_cast<const float*>(prevQuat));

    // Clear Y component
    float* vec90 = reinterpret_cast<float*>(prevDir);
    vec90[1] = 0.0f;

    // vrsqrt has no zero guard: a zero vector gives Q = FLT_MAX, as on the VU.
    ::vu0::store(prevDir, ::vu0::normalize3(::vu0::load(prevDir)));

    // Compute angle from normalized vector
    float prevAngle = ::kernel::iosGetATan2fExact(vec90[0], vec90[2]);
    prevAngle = -prevAngle;

    ::manager::PredictMotionGeometryPotentialWithScaleElem(
        nextQuat, nextPos, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(charaObj)),
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(*animClass)), 0.0f,
        *reinterpret_cast<float*>(&animClass[3]));
    ::kernel::GetZDirFromQuaternion(reinterpret_cast<float*>(nextDir), reinterpret_cast<const float*>(nextQuat));

    // Clear Y component
    float* vec60 = reinterpret_cast<float*>(nextDir);
    vec60[1] = 0.0f;

    ::vu0::store(nextDir, ::vu0::normalize3(::vu0::load(nextDir)));

    // Compute target angle
    float nextAngle = ::kernel::iosGetATan2fExact(vec60[0], vec60[2]);
    turnScale = ::vu0::ps2_fmul(-nextAngle, turnScale);

    if (0.0001f < std::fabsf(prevAngle)) {  // 4020c820
        float ratio;
        // 4020c830..4020c874: when headingAngle and the angle differ in sign, headingAngle is left out, and from
        // 0x40278D36 (150 degrees) on the ratio is 1.
        const bool opposite = (0.0f <= headingAngle) ? (prevAngle < 0.0f) : !(prevAngle < 0.0f);
        if (opposite) {
            if (0x1.4f1a6cp+1f <= std::fabsf(headingAngle))
                ratio = 1.0f;  // 4020c890
            else
                ratio = std::fabsf(::vu0::ps2_div(turnScale, prevAngle));  // 4020c884
        } else {
            ratio = std::fabsf(::vu0::ps2_div(::vu0::ps2_fadd(headingAngle, turnScale), prevAngle));
        }
        if (ratio <= 1.0f)
            return ratio;
    }

    return 1.0f;
}

// Exact port of calcMoveAngle (RETAIL GAMECORE 0x4020C9D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ED300 -- the epsilon is 0x3C8EFA35 (preview 0x3C8EFA34)
// UPGRADED: mods -- calcMoveAngle is hookable
inline float calcMoveAngle(float targetRate, float rate, float interpTime, float angleDelta,
                           std::intptr_t outTimeAddr) {
    AOM_MOD_HOOK(calcMoveAngle, targetRate, rate, interpTime, angleDelta, outTimeAddr);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    constexpr float kStep = 0x1.111110p-5f;     // 0x3D088888
    constexpr float kEpsilon = 0x1.1df46ap-6f;  // 0x3C8EFA35
    const float ratio = ::manager::getRatioFromInterp(interpTime, kStep);

    float angle = 0.0f;
    float time = 0.0f;
    if (kStep <= interpTime && kEpsilon < std::fabs(ps2_fsub(targetRate, rate))) {
        time = kStep;
        angle = ps2_fadd(ps2_fmul(rate, kStep), angle);
        while (kEpsilon < std::fabs(ps2_fadd(angle, angleDelta))) {
            rate = ps2_fadd(ps2_fmul(targetRate, ratio), ps2_fmul(rate, ps2_fsub(1.0f, ratio)));
            if (!(kEpsilon < std::fabs(ps2_fsub(targetRate, rate))))
                break;
            time = ps2_fadd(time, kStep);
            angle = ps2_fadd(angle, ps2_fmul(rate, kStep));
        }
    }

    if (outTimeAddr != 0) {
        *reinterpret_cast<float*>(outTimeAddr) = time;
    }
    return angle;
}

// Exact port of calcMoveTurnAngle2 (PREVIEW GAMECORE 0x401DF7C0):
// UPGRADED: mods -- calcMoveTurnAngle2 is hookable
inline void calcMoveTurnAngle2(uint32_t targetRateBits, int moveTmpWorkAddr) {
    AOM_MOD_HOOK(calcMoveTurnAngle2, targetRateBits, moveTmpWorkAddr);
    calcMoveAngle(
        *reinterpret_cast<float*>(&targetRateBits),
        ::kernel::ps2mem::ps2ptr<::gamecore::BaseMoveTmpWork>(static_cast<std::uint32_t>(moveTmpWorkAddr))
            ->rotationLimit,
        ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(
            ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(
                ::kernel::ps2mem::ps2ptr<::gamecore::BaseMoveTmpWork>(static_cast<std::uint32_t>(moveTmpWorkAddr))
                    ->animationClass.addr)
                ->curAnimation.addr)
            ->rotationInterpTime,
        // .rodata 0x40233BB8 holds 0x7FFFFFFF: FLT_MAX to the PS2 FPU, a NaN as a host float.
        ::vu0::detail_vu0::flushIn(moveTurnAngleNoLimit()),
        0  // 0x401DF7D4 daddu a0,zero,zero
    );
}

}  // namespace gamecore

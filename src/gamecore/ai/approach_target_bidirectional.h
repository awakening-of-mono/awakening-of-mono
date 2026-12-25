#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetRandom (KERNEL 0x400117F8)

#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"

/// Exact port of updateRotationPositionVU0 (RETAIL GAMECORE 0x401A7BC8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401979A8 -- kite work offsets; the motion speed folds in +0x28C, kite-advertise (mode 6) roll smoothing, +0x5F0 hold, +0x8F0 offset
// UPGRADED: mods -- updateRotationPositionVU0 is hookable
inline void updateRotationPositionVU0(::gamecore::KiteWork* obj) {
    AOM_MOD_HOOK(updateRotationPositionVU0, obj);
    using namespace vu0;
    ::gamecore::KiteWork* const s1 = obj;
    // quat_matrix_mul below is the quaternion->matrix block times a vector, inlined six times in the binary.
    const std::int32_t thisThread = ::kernel::isysGetThisSubThread();
    if (!(s1->moveRequest < ::gamecore::kKiteMoveDeath))
        return;

    void* const self = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(thisThread));
    const std::uint8_t* const p20 = ::kernel::ps2mem::ps2ptr<std::uint8_t>(s1->editWorkInitData.addr);
    float speed = (s1->motionSpeedRatio - 1.0f) * *reinterpret_cast<const float*>(p20) + 1.0f;
    speed = speed + s1->motionSpeedBonus;
    reinterpret_cast<std::int32_t&>(s1->motionSpeedBonus) = 0;
    if (speed < 0.1f)  // 0x3DCCCCCC
        speed = 0.1f;
    ::gamecore::SCRSetCharaMotionPlaySpeedRatioDirect(self, speed);

    std::uint8_t* const velocity = reinterpret_cast<std::uint8_t*>(&s1->velocity[0]);
    const vec4f d = load(velocity);
    const float velLen = vsqrt((d.x * d.x + d.y * d.y) + d.z * d.z);
    const ::gamecore::KiteEditWorkInitData* p = s1->editWorkInitData.get();
    float rollRate = p->rollVel;
    float targetRoll = 0.0f;
    const float turnRate = s1->turnRate;
    const std::int32_t mode = s1->mode;
    if (mode == ::gamecore::kKiteModePass || mode == ::gamecore::kKiteModePassSlow) {
        // f12 = -(+0x760) * f4 / p+0x28, clamped to +-1.256582 (0x3FA0D97A).
        targetRoll = ::vu0::ps2_div((-s1->goalCornerAngle * velLen), p->baseVelocity);
        const float kTurn = 1.256582f;
        const bool over = (targetRoll < 0.0f) ? (kTurn < -targetRoll) : (kTurn < targetRoll);
        if (over)
            targetRoll = (targetRoll < 0.0f) ? -kTurn : kTurn;
    }
    // f0 = -f5 * pi * f4 / p+0x28, clamped to +-1.099614 (0x3F8CBE4B).
    const float kPi = 3.14159250f;  // 0x40490FDA
    const float kLimit = 1.099614f;
    float turnRoll = ::vu0::ps2_div(((-turnRate * kPi) * velLen), p->baseVelocity);
    if (kLimit < turnRoll) {
        turnRoll = kLimit;
    } else if (turnRoll < -kLimit) {
        turnRoll = -kLimit;
    }
    targetRoll = targetRoll + turnRoll;
    const bool over = (targetRoll < 0.0f) ? (targetRoll < -kLimit) : (kLimit < targetRoll);
    if (over)
        targetRoll = (targetRoll < 0.0f) ? -kLimit : kLimit;
    // rate = p+0xB8 * (1 + |+0x308 - f12|).
    const float diff = s1->roll - targetRoll;
    const float k = (diff < 0.0f) ? (1.0f - diff) : (diff + 1.0f);
    rollRate = rollRate * k;
    ::gamecore::AI_UpdateVelocity(targetRoll, rollRate, &s1->roll);

    // The roll: +0x308 plus +0x8E0 times its distance from the limit, smoothed into +0x8E4 in mode 6.
    const float roll = s1->roll;
    const float room = (roll < 0.0f) ? (roll + kLimit) : (kLimit - roll);
    float target = roll + s1->swayBank * ::vu0::ps2_div(room, kLimit);
    if (s1->animal.type == ::gamecore::kAnimalKiteAdvertise) {
        const float dt = gcGlobal()->animeDelta;  // gcGlobalVar+0x190
        float smoothed = s1->smoothedRoll;
        smoothed = smoothed + ((target - smoothed) * 3.0f) * dt;
        s1->smoothedRoll = smoothed;
        ::applyQuaternionRotationChain(s1->turnRate, s1->smoothedPitch, smoothed);
    } else {
        ::applyQuaternionRotationChain(s1->turnRate, s1->smoothedPitch, target);
    }

    ::manager::LayoutClass* const lay =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisThread)));
    const std::int32_t self2 = ::kernel::isysGetThisSubThread();
    if (speed < 0.1f)
        speed = 0.1f;
    const float invSpeed = ::vu0::ps2_div(1.0f, (speed - 1.0f) + 1.0f);
    // sp+0 = the character class's +0x9E0 quad times f20 (all four lanes).
    const vec4f rootMove =
        vmulbc_x(load(::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self2)))
                          ->motionBasicVelocity),
                 qmtc2(invSpeed));

    const std::int32_t state = s1->moveRequest;
    const float* const dtCell = &gcGlobal()->animeDelta;
    float* const pos = reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(lay->posPtr.addr));
    auto moveCapped = [&](vec4f move) {
        const float cap = s1->heightCap;
        store(pos, vadd_xyz(load(pos), move));
        if (cap <= pos[1])
            pos[1] = cap;
    };
    const vec4f q = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(lay->quatPtr.addr));
    if (static_cast<std::uint32_t>(state - ::gamecore::kKiteMoveLand) < 2u) {
        vec4f step = vmulbc_x(load(::ZeroVector), qmtc2(*dtCell));
        const vec4f zeroStep = vmulbc_x(load(::ZeroVector), qmtc2(*dtCell));
        step = quat_matrix_mul(q, step);
        const vec4f rotatedRootMove = quat_matrix_mul(q, rootMove);
        step = vadd_xyz(step, rotatedRootMove);
        moveCapped(vadd_xyz(step, zeroStep));
    } else if (state == ::gamecore::kKiteMoveHold) {
    } else if (s1->surprised == 0) {
        std::memcpy(pos, s1->homePos, 16);
    } else {
        alignas(16) float yq[4];
        ::gamecore::AI_GetYRotQuaternion(
            yq, reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(lay->quatPtr.addr)));
        const vec4f yawDir = quat_matrix_mul(load(yq), load(velocity));
        vec4f yawedStep = vmulbc_x(load(::ZeroVector), qmtc2(*dtCell));
        const vec4f yawStep = vmulbc_x(yawDir, qmtc2(*dtCell));
        yawedStep = quat_matrix_mul(q, yawedStep);
        const vec4f rotatedRootMove = quat_matrix_mul(q, rootMove);
        yawedStep = vadd_xyz(yawedStep, rotatedRootMove);
        moveCapped(vadd_xyz(yawedStep, yawStep));
    }
    ::manager::LayoutClass* const lay2 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisThread)));
    float* const pos2 = reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(lay2->posPtr.addr));
    store(pos2, vadd_xyz(load(pos2), load(s1->swayOffset)));
}

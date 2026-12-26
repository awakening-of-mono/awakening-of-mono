#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../ai/ai_util/kinematics.h"  // gamecore::AI_GetAccel{A,B,C}3XYZ
#include "../effects/death_tentacle_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

// Unknown GAMECORE functions in 0x4013fxxx range

extern "C" {}

// Exact port of updateCharacterAcceleration (PREVIEW GAMECORE 0x4013FD08)
// Name invented: not in the binary
// UPGRADED: mods -- updateCharacterAcceleration is hookable
inline void updateCharacterAcceleration(uint8_t* nodeWork, uint8_t* curveRaw) {
    AOM_MOD_HOOK(updateCharacterAcceleration, nodeWork, curveRaw);
    ::gamecore::DeathTentacleCurve* const curve = reinterpret_cast<::gamecore::DeathTentacleCurve*>(curveRaw);
    using namespace vu0;

    ::gamecore::DeathTentacleCurve* curveWork = curve;
    ::gamecore::DeathTentacleNodeWork* nodeWorkObj = reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(nodeWork);

    float speed = nodeWorkObj->moveSpeed;

    // Copy curve+0x80 → curve+0x50 (save previous position)
    reinterpret_cast<uint64_t&>(curveWork->startPos[0]) = reinterpret_cast<uint64_t&>(curveWork->position[0]);
    reinterpret_cast<uint64_t&>(curveWork->startPos[2]) = reinterpret_cast<uint64_t&>(curveWork->position[2]);

    // Get controller work from obj+8 via GetLayoutClass
    uint8_t* const ctrlWork = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<uint32_t>(nodeWorkObj->playerObj)))));
    vec4f ctrlPos = load(reinterpret_cast<const void*>(
        static_cast<uintptr_t>(reinterpret_cast<const ::manager::LayoutClass*>(ctrlWork)->posPtr.addr)));

    // Store current position at s1+0x60
    store(curveWork->endPos, ctrlPos);

    // s7 = s1+0x30: velocity vector
    // Scale velocity at s1+0x90 by (s3+0x354/s3+0x350)
    float intensity = ::vu0::ps2_div(nodeWorkObj->prevTimeScale, nodeWorkObj->stateTimeScale);
    vec4f velVec = load(curveWork->velocity);
    velVec = vmulbc_x(velVec, qmtc2(intensity));
    store(curveWork->startVel, velVec);  // s7

    // delta = s1+0x60 (current) - s1+0x50 (previous)
    vec4f curPos = load(curveWork->endPos);     // s5
    vec4f prevPos = load(curveWork->startPos);  // s4
    vec4f delta = vsub(curPos, prevPos);

    // Normalize delta → stack (sp+0)
    vec4f dir = normalize3(delta);
    vec4f normDir = dir;  // stored at sp+0

    // s2 = s1+0x40: acceleration/direction vector
    // Lerp: normDir * 0.7 + (s3+0xf0) * (1-0.7)
    const float LERP_FACTOR = 0.7f;
    vec4f target = load(nodeWorkObj->randomDir);
    vec4f accel = lerp(target, normDir, LERP_FACTOR);  // wait, lerp(a,b,t) = a*(1-t)+b*t

    store(curveWork->startAccel, accel);  // s2

    // Normalize s1+0x40
    vec4f accelNorm = normalize3(load(curveWork->startAccel));
    store(curveWork->startAccel, accelNorm);

    // Scale s1+0x40 by speed (s3+0x358)
    vec4f scaledAccel = vmulbc_x(accelNorm, qmtc2(speed));
    store(curveWork->startAccel, scaledAccel);

    // s6 = s1+0x70: resulting velocity
    // sqrt length of s3+0x60 (velocity field)
    vec4f velField = load(nodeWorkObj->playerVelocity);
    float velLen = length3(velField);

    if (velLen > 0.0f) {
        // Compute 1/velLen and normalize velField
        vec4f normVel = vmulbc_x(velField, qmtc2(::vu0::ps2_div(1.0f, velLen)));

        // dot3(normVel, normDir) = projection
        float dot = dot3(normVel, normDir);
        if (dot > 0.0f) {
            speed += velLen * dot;
        }
    }

    store(curveWork->endVel, VF00);  // 4013fed0 sqc2 vf0

    // Distance between previous and current positions
    vec4f posDelta = vsub(prevPos, curPos);
    float moveDist = length3(posDelta);

    // s1+0xa0 = moveDist / speed
    float accelTime = ::vu0::ps2_div(moveDist, speed);
    curveWork->curveTime = accelTime;

    // Compute distance between controller position and s3+0xd0
    uint8_t* const ctrlWork2 = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<uint32_t>(nodeWorkObj->playerObj)))));
    vec4f ctrlPos2 = load(reinterpret_cast<const void*>(
        static_cast<uintptr_t>(reinterpret_cast<const ::manager::LayoutClass*>(ctrlWork2)->posPtr.addr)));
    vec4f targetPos = load(nodeWorkObj->originPos);
    ctrlPos2.y = 0.0f;  // 4013ff40/44: the distance is taken in XZ
    targetPos.y = 0.0f;

    vec4f toTarget = vsub(ctrlPos2, targetPos);
    float distToTarget = length3(toTarget);

    float fade = 1.0f;
    const float DIST_FAR = 150.0f;
    if (DIST_FAR < distToTarget) {
        if (200.0f <= distToTarget) {
            fade = 0.0f;
        } else {
            fade = 1.0f - (distToTarget - DIST_FAR) / 50.0f;
        }
        accelTime = curveWork->curveTime;
    }
    accelTime *= fade;
    curveWork->curveTime = accelTime;

    float minVal = *reinterpret_cast<float*>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animeDelta)) *
                   nodeWorkObj->stateTimeScale;
    curveWork->elapsedTime = minVal;
    if (accelTime < minVal) {
        curveWork->curveTime = minVal;
    }

    // Call AI acceleration updates
    float finalTime = curveWork->curveTime;
    float* outC3 = &curveWork->accelC[0];  // s0
    float* outB3 = &curveWork->accelB[0];

    ::gamecore::AI_GetAccelC3XYZ(finalTime, outC3, &curveWork->startVel[0], &curveWork->startAccel[0],
                                 &curveWork->startPos[0], &curveWork->endPos[0], &curveWork->endVel[0]);

    ::gamecore::AI_GetAccelA3XYZ(finalTime, &curve->accelA[0], &curveWork->startVel[0], &curveWork->startPos[0],
                                 &curveWork->endPos[0], &curveWork->endVel[0], outC3);

    ::gamecore::AI_GetAccelB3XYZ(finalTime, outB3, &curveWork->startVel[0], &curveWork->startAccel[0],
                                 &curveWork->startPos[0], &curveWork->endPos[0], outC3);
}

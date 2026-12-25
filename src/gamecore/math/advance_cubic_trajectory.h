#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

#include "../ai/ai_util.h"
#include "../ai/ai_acceleration_direction.h"  // computeAIAccelPipeline, setupCameraViewDualBasis
#include "../physics/physics_interpolation.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../effects/death_tentacle_work_struct.h"

// Unknown GAMECORE functions in 0x40141xxx range

// Exact port of advanceCubicTrajectory (PREVIEW GAMECORE 0x40141798), unnamed FUN_40141798
// Name invented: not in the binary
// UPGRADED: mods -- advanceCubicTrajectory is hookable
inline bool advanceCubicTrajectory(uint8_t* nodeBytes) {
    AOM_MOD_HOOK(advanceCubicTrajectory, nodeBytes);
    ::gamecore::DeathTentacleNodeWork* const node = reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(nodeBytes);
    float elapsed = node->motion.curve00.elapsedTime;
    float total = node->motion.curve00.curveTime;

    float* accel_c = &node->motion.curve00.accelA[0];
    float* accel_b = &node->motion.curve00.accelB[0];
    float* accel_a = &node->motion.curve00.accelC[0];
    float* velocity = &node->motion.curve00.startVel[0];
    float* position0 = &node->motion.curve00.startPos[0];
    float* out_position = &node->motion.curve00.position[0];
    float* out_velocity = &node->motion.curve00.velocity[0];

    if (elapsed <= total) {
        ::gamecore::AI_GetPosition3XYZ(elapsed, out_position, accel_c, accel_b, accel_a, position0, velocity);
        ::gamecore::AI_GetVelocity3XYZ(elapsed, out_velocity, accel_c, accel_b, accel_a, velocity);
        return true;
    }

    ::gamecore::AI_GetPosition3XYZ(total, out_position, accel_c, accel_b, accel_a, position0, velocity);
    ::gamecore::AI_GetVelocity3XYZ(total, out_velocity, accel_c, accel_b, accel_a, velocity);
    return false;
}

// Exact port of updateTrajectoryDistanceCheck (PREVIEW GAMECORE 0x401418a8), unnamed FUN_401418a8
// Name invented: not in the binary
// UPGRADED: mods -- updateTrajectoryDistanceCheck is hookable
inline void updateTrajectoryDistanceCheck(uint8_t* nodeBytes) {
    AOM_MOD_HOOK(updateTrajectoryDistanceCheck, nodeBytes);
    // gcGlobalVar (preview GAMECORE XFF sym#449, sect=5, symBase=0x40209000); the per-frame
    // delta cell is +0x190, which the image decodes as the bare `lui 0x4021` / -28272 pair.

    uint8_t* s0 = nodeBytes;
    ::gamecore::DeathTentacleNodeWork* const s0Obj = reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(s0);
    uint8_t* curveBytes = reinterpret_cast<uint8_t*>(&s0Obj->motion.curve00.accelA[0]);
    ::gamecore::DeathTentacleCurve* const s1Obj = reinterpret_cast<::gamecore::DeathTentacleCurve*>(curveBytes);

    // 401418dc sits in the branch-delay slot of the call, so the count is sampled BEFORE it.
    const std::int32_t prevPointIndex = s0Obj->motion.curPointIndex;
    ::gamecore::AI_UpdateVelocity(25.0f, 10.0f, &s0Obj->moveSpeed);

    const float elapsed = s0Obj->motion.curve00.elapsedTime;
    const float curveTime = s0Obj->motion.curve00.curveTime;

    const float distToEnd =
        vu0::length3(vu0::vsub(vu0::load(s0Obj->motion.curve00.position), vu0::load(s0Obj->motion.curve00.endPos)));
    const float stepLen =
        vu0::length3(vu0::load(s0Obj->motion.curve00.velocity)) * (gcGlobal()->animeDelta * s0Obj->stateTimeScale);

    bool advance = true;
    if (!(distToEnd <= stepLen) && !(curveTime < elapsed)) {
        advance = false;
    }

    if (advance) {
        s0Obj->motion.curPointIndex = s0Obj->motion.curPointIndex + 1;
    }
    std::int32_t pointIndex = s0Obj->motion.curPointIndex;

    if (!(pointIndex < s0Obj->pointCount)) {
        return;
    }

    if (pointIndex == prevPointIndex) {
        ::gamecore::computeAIAccelPipeline(s0Obj, curveBytes);
    } else {
        std::memcpy(s1Obj->startVel, s1Obj->velocity, 16);

        if (!(s0Obj->motion.curPointIndex < s0Obj->pointCount)) {
            return;
        }

        std::int32_t count;
        for (;;) {
            uint8_t* entry = ::kernel::ps2mem::ps2ptr<uint8_t>(s0Obj->points.addr) + pointIndex * 16;
            std::memcpy(s1Obj->startPos, entry, 16);

            const float dist = ::vu0::ps2_div(
                vu0::length3(vu0::vsub(vu0::load(s1Obj->startPos), vu0::load(s1Obj->endPos))), s0Obj->moveSpeed);
            s0Obj->motion.curve00.curveTime = dist;

            const float limit = gcGlobal()->animeDelta * s0Obj->stateTimeScale;
            s0Obj->motion.curve00.elapsedTime = limit;

            if (limit <= dist) {
                count = s0Obj->motion.curPointIndex;
                break;
            }

            const std::int32_t cap = s0Obj->pointCount;
            pointIndex = s0Obj->motion.curPointIndex + 1;
            s0Obj->motion.curPointIndex = pointIndex;
            if (!(pointIndex < cap)) {
                count = s0Obj->motion.curPointIndex;
                break;
            }
        }

        if (!(count < s0Obj->pointCount)) {
            return;
        }

        std::memcpy(s0Obj->motion.originPos, s1Obj->startPos, 16);
        ::gamecore::setupCameraViewDualBasis(s0Obj, curveBytes);
    }

    advanceCubicTrajectory(s0);

    const float rnd = ::gamecore::AI_GetRandomRange(0.3f, 0.6f);
    ::gamecore::physicsAnimInterpolate(s0Obj, reinterpret_cast<uint8_t*>(&s0Obj->motion.curve160.accelA[0]), rnd,
                                       rnd * 3.14159274f / 20.0f, 20.0f);
}

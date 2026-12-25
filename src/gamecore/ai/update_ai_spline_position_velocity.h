#pragma once
#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"

// Unknown GAMECORE functions in 0x40194f80 range

namespace gamecore {
float AI_GetVelocity3(float accelA, float accelB, float accelC, float vel0, float time);
float AI_GetPosition3(float accelA, float accelB, float accelC, float pos0, float vel, float time);
}

extern "C" float AI_GetRotVelocity(float curVelocity, float angleDelta, float maxTime, float minTime);

// Exact port of updateAISplinePositionVelocity (RETAIL GAMECORE 0x401A3F88)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40194F80 -- kite work offsets
// UPGRADED: mods -- updateAISplinePositionVelocity is hookable
//   AI position/velocity update with spline interpolation and direction dot product.
inline void updateAISplinePositionVelocity(::gamecore::KiteWork* kite) {
    AOM_MOD_HOOK(updateAISplinePositionVelocity, kite);
    using namespace vu0;

    uintptr_t handle = ::kernel::isysGetThisSubThread();
    float tParam = kite->moveStateTime;
    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(handle)));

    kite->motionSpeedRatio = 1.0f;

    if (tParam <= kite->splineDuration) {
        // Get velocity from AI spline
        alignas(16) float velVec[4], posVec[4];
        ::gamecore::AI_GetVelocity3XYZ(tParam, velVec, &kite->splineAccelA[0], &kite->splineAccelB[0],
                                       &kite->splineAccelC[0], &kite->splineVel0[0]);
        ::gamecore::AI_GetPosition3XYZ(tParam, posVec, &kite->splineAccelA[0], &kite->splineAccelB[0],
                                       &kite->splineAccelC[0], &kite->splinePos0[0], &kite->splineVel0[0]);

        ::gamecore::AI_GetVelocity3(kite->splineAccelAY, kite->splineAccelBY, kite->splineAccelCY, 0.0f, tParam);

        float posY = ::gamecore::AI_GetPosition3(kite->splineAccelAY, kite->splineAccelBY, kite->splineAccelCY, 0.0f,
                                                 0.0f, tParam);

        posVec[1] = posVec[1] + posY;  // y-component add

        // Store position to object
        float* pos = ::kernel::ps2mem::ps2ptr<float>(objData->posPtr.addr);
        pos[0] = posVec[0];
        pos[1] = posVec[1];
        pos[2] = posVec[2];
        pos[3] = 1.0f;

        // Store velocity to kite+0x730
        kite->splineVel[0] = velVec[0];
        kite->splineVel[1] = velVec[1];
        kite->splineVel[2] = velVec[2];
        kite->splineVel[3] = velVec[3];

        // Build velocity vector (y = 0)
        alignas(16) float velNorm[4] = {velVec[0], 0.0f, velVec[2], velVec[3]};

        vec4f vDir = load(velNorm);
        {
            const float q = vrsqrt(1.0f, (vDir.x * vDir.x + vDir.y * vDir.y) + vDir.z * vDir.z);
            vDir = {vDir.x * q, vDir.y * q, vDir.z * q, vDir.w};
        }
        store(velNorm, vDir);

        // Dot product with forward direction
        vec4f fwdDir = load(kite->forwardFlat);
        float dotVal = dot3(vDir, fwdDir);

        float acosVal = ::kernel::iosGetACosfExact(dotVal);
        int32_t sideSignal = ::gamecore::AI_GetSideSignalFromDirLev(&kite->forwardFlat[0], velNorm);

        kite->facingDot = dotVal;

        float rotVel =
            AI_GetRotVelocity((kite->turnRate * 90.0f * 3.1415925f) / 180.0f, acosVal * static_cast<float>(sideSignal),
                              1.0f, 0.099999994f);  // f15 = 0x3DCCCCCC

        kite->targetPitch = 0.0f;
        kite->turnRate = (rotVel * 180.0f) / 282.74332f;

        ::gamecore::AI_UpdateVelocity(0.0f, 1.0f, &kite->smoothedPitch);

        // Normalize velocity again for heading computation
        alignas(16) float velVec2[4] = {velVec[0], velVec[1], velVec[2], velVec[3]};
        vec4f vDir2 = load(velVec2);
        {
            const float q = vrsqrt(1.0f, (vDir2.x * vDir2.x + vDir2.y * vDir2.y) + vDir2.z * vDir2.z);
            vDir2 = {vDir2.x * q, vDir2.y * q, vDir2.z * q, vDir2.w};
        }
        store(velVec2, vDir2);

        float heading = ::kernel::iosGetASinfExact(velVec2[1]);
        kite->pitch = heading;
    } else {
        ::gamecore::AI_UpdateVelocity(0.0f, 1.0f, &kite->turnRate);
    }

    // Copy global constants to output (ZeroVector -> kite+0x2E0)
    kite->velocity[0] = ZeroVector[0];
    kite->velocity[1] = ZeroVector[1];
    kite->velocity[2] = ZeroVector[2];
    kite->velocity[3] = ZeroVector[3];
}

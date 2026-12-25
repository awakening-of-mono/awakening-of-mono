#pragma once
#include "geom_vu0_decls.h"
#include "../../kernel/math/ios_math_constants.h"  // ::XUnitVector, ::YUnitVector
#include "../effects/death_tentacle_work_struct.h"

namespace gamecore {

// Exact port of transformPositionViaQuaternion (PREVIEW GAMECORE 0x4013E828)
// Name invented: not in the binary
// UPGRADED: mods -- transformPositionViaQuaternion is hookable
inline void transformPositionViaQuaternion(void* nodeWork, void* motion) {
    AOM_MOD_HOOK(transformPositionViaQuaternion, nodeWork, motion);
    using namespace vu0;

    ::gamecore::DeathTentacleNodeWork* src = reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(nodeWork);
    ::gamecore::DeathTentacleMotion* dst = reinterpret_cast<::gamecore::DeathTentacleMotion*>(motion);

    alignas(16) float stack[256];  // 240-byte frame + alignment

    float* velDir1 = reinterpret_cast<float*>(stack + 0);
    float* rotatedPos1 = reinterpret_cast<float*>(stack + 16);
    float* refAxis1 = reinterpret_cast<float*>(stack + 32);
    float* diffQuat1 = reinterpret_cast<float*>(stack + 48);
    float* conjQuat1 = reinterpret_cast<float*>(stack + 64);
    float* velDir2 = reinterpret_cast<float*>(stack + 80);
    float* rotatedPos2 = reinterpret_cast<float*>(stack + 96);
    float* refAxis2 = reinterpret_cast<float*>(stack + 112);
    float* diffQuat2 = reinterpret_cast<float*>(stack + 128);
    float* conjQuat2 = reinterpret_cast<float*>(stack + 144);

    const float threshold = src->baseDir[0];

    // === Pass 1: Transform position at dst+0x130 → dst+0x220 ===

    // Normalize dst+0x90 → velDir1
    vec4f dir90 = load(dst->curve00.velocity);
    dir90 = vmove_xyz(dir90, vmulq(dir90, vrsqrt(1.0f, dot3(dir90, dir90))));
    store(velDir1, dir90);

    // Select reference vector by threshold
    const float* refVecPtr;
    if (threshold < 0.0f) {
        if (threshold > -0.5f) {
            refVecPtr = ::XUnitVector;
        } else {
            refVecPtr = ::YUnitVector;
        }
    } else {
        if (threshold < 0.5f) {
            refVecPtr = ::XUnitVector;
        } else {
            refVecPtr = ::YUnitVector;
        }
    }
    vec4f refVec1 = load(refVecPtr);
    store(refAxis1, refVec1);

    ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat1, velDir1, &src->baseDir[0], refAxis1);

    // Quaternion multiply: src+0xa0 × diffQuat1 → diffQuat1
    // VU0 vopmula+vopmsub chain computes cross(b,a) where b=src+0xa0, a=diffQuat1,
    // producing b*a (not a*b). quat_mul(b,a) = b*a.
    vec4f quat1 = load(diffQuat1);
    vec4f quat2 = load(src->orientQuat);
    vec4f quatProd1 = quat_mul(quat2, quat1);
    store(diffQuat1, quatProd1);

    // Negate xyz of product (stored to conjQuat1, unused internally)
    {
        vec4f neg = quatProd1;
        neg.x = -neg.x;
        neg.y = -neg.y;
        neg.z = -neg.z;
        store(conjQuat1, neg);
    }

    // Transform position: dst+0x130 by quatProd1 rotation
    vec4f pos130 = load(dst->curveB0.position);
    vec4f rotated1 = quat_matrix_mul(quatProd1, pos130);
    store(rotatedPos1, rotated1);

    // Result: dst+0x80 + rotated → dst+0x220, w=1.0
    vec4f basePos80 = load(dst->curve00.position);
    vec4f outPos1 = vadd_xyz(basePos80, rotated1);
    outPos1.w = 1.0f;
    store(dst->targetPos, outPos1);

    // === Pass 2: Transform position at dst+0x140 → dst+0x230 ===

    // Normalize dst+0x90 again → velDir2
    dir90 = load(dst->curve00.velocity);
    dir90 = vmove_xyz(dir90, vmulq(dir90, vrsqrt(1.0f, dot3(dir90, dir90))));
    store(velDir2, dir90);

    // Same threshold selection → refAxis2
    vec4f refVec2 = (threshold <= -0.5f || threshold >= 0.5f) ? load(::YUnitVector) : load(::XUnitVector);
    store(refAxis2, refVec2);

    ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat2, velDir2, &src->baseDir[0], refAxis2);

    // Quaternion multiply: src+0xa0 × diffQuat2 → diffQuat2 (same order as pass 1)
    quat1 = load(diffQuat2);
    quat2 = load(src->orientQuat);
    vec4f quatProd2 = quat_mul(quat2, quat1);
    store(diffQuat2, quatProd2);

    // Negate xyz → conjQuat2
    {
        vec4f neg = quatProd2;
        neg.x = -neg.x;
        neg.y = -neg.y;
        neg.z = -neg.z;
        store(conjQuat2, neg);
    }

    // Transform position: dst+0x140 by quatProd2 rotation
    vec4f pos140 = load(dst->curveB0.velocity);
    vec4f rotated2 = quat_matrix_mul(quatProd2, pos140);
    store(rotatedPos2, rotated2);

    // Result: dst+0x90 + rotated → dst+0x230, w=1.0
    dir90 = load(dst->curve00.velocity);
    vec4f outPos2 = vadd_xyz(dir90, rotated2);
    outPos2.w = 1.0f;
    store(dst->targetVel, outPos2);

    // === Distance computation: |dst+0x220 - dst+0x210| -> dst+0x244 ===
    vec4f res1 = load(dst->targetPos);
    vec4f refPos = load(dst->originPos);
    // vsqrt Q,vf7.w then cfc2 vc22: vi22 is the Q register, so the stored word is the root.
    dst->targetDist = length3(vsub(res1, refPos));
}
}  // namespace gamecore

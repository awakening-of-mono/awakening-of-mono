#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "../../manager/geometry/layout_class_struct.h"
#include "../effects/death_tentacle_work_struct.h"

// Forward declarations for kernel functions called from this file.
namespace kernel {
inline void iosGetDRandomVector(float* out);  // KERNEL 0x40011868, kernel/math/ios_math.h:267
}

// Forward declarations for gamecore functions used in this file.
// These are defined in other gamecore headers but included locally here
// to avoid include cascades (following the pattern measured 21/22 correct).
void calcCameraTargetBasis(::gamecore::DeathTentacleNodeWork* node, uint8_t* outEndPos,
                           uint8_t* outDir);                               // ai/update_ai_state_machine.h
void buildCameraProjectionBasis(uint8_t* nodeBytes, uint8_t* curveBytes);  // ai/update_ai_state_machine.h
inline void aiAccelWorkInit(::gamecore::DeathTentacleMotion* param);       // 0x4013E6F0, ai/update_ai_state_machine.h
namespace gamecore {
void transformPositionViaQuaternion(void* nodeWork, void* motion);
}
void updateAiStateMachine(::gamecore::DeathTentacleNodeWork* node);  // ai/update_ai_state_machine.h
namespace gamecore {
inline float AI_GetRandomRange(float minVal, float maxVal);
}  // 0x4018B0A0
namespace gamecore {
inline int32_t AI_UpdateVelocity(float target, float rate, float* current);
}  // 0x4018AFA8
bool advanceCubicTrajectory(uint8_t* node);  // math/advance_cubic_trajectory.h
namespace gamecore {
void physicsAnimInterpolate(::gamecore::DeathTentacleNodeWork* params, uint8_t* work, float amplitude, float duration,
                            float brakeAccel);
}  // physics/physics_interpolation.h
void updateCharacterAcceleration(uint8_t* nodeWork, uint8_t* curveRaw);
void updateTrajectoryDistanceCheck(uint8_t* nodeBytes);  // math/advance_cubic_trajectory.h
float updateAccelFromTargetPos(::gamecore::DeathTentacleNodeWork*, uint8_t*, const uint8_t*, float,
                               float);  // ai/update_ai_state_machine.h:1033

namespace gamecore {

// UNRECOVERABLE: the PS2 EABI draws GPR and FP arguments from independent pools, so
//   (float, ptr x6) and (ptr, float, ptr x5) compile to byte-identical PS2 code -- the
//   binary cannot decide which the source said.  CHOICE: float first, which is what the
//   canonical definitions use and what 6 of this file's 9 XYZ call sites already wrote.
float AI_GetTimeFromAccelC3(float vel0, float vel1, float accelB, float minTime);
void AI_GetAccelC3XYZ(float time, float* out, const float* vel, const float* accel, const float* pos0,
                      const float* pos1, const float* endVel);
void AI_GetAccelA3XYZ(float time, float* out, const float* vel, const float* pos0, const float* pos1,
                      const float* accel, const float* endVel);
void AI_GetAccelB3XYZ(float time, float* out, const float* vel, const float* accel, const float* pos0,
                      const float* pos1, const float* endVel);

int32_t AI_GetSideSignalFromDirLev(const float* dir, const float* level);
void AI_GetNegaVector(float* dst, const float* src);

// Exact port of transformDirectionVector (PREVIEW GAMECORE 0x401405F0)
// Name invented: not in the binary
// UPGRADED: mods -- transformDirectionVector is hookable
inline void transformDirectionVector(::gamecore::DeathTentacleNodeWork* objPtr, uint8_t* workPtrRaw) {
    AOM_MOD_HOOK(transformDirectionVector, objPtr, workPtrRaw);
    ::gamecore::DeathTentacleCurve* const workPtr = reinterpret_cast<::gamecore::DeathTentacleCurve*>(workPtrRaw);
    using namespace vu0;

    alignas(16) float stack[24];  // 6 × vec4 = 96 bytes
    float* sp_0 = stack + 0;      // sp+0: object position
    float* sp_16 = stack + 4;     // sp+16: transformed global basis
    float* sp_32 = stack + 8;     // sp+32: transformed direction
    float* sp_48 = stack + 12;    // sp+48: normalized scaled1
    float* sp_64 = stack + 16;    // sp+64: normalized scaled2
    float* sp_80 = stack + 20;    // sp+80: diff/normalized direction

    uint32_t objId = static_cast<uint32_t>(objPtr->playerObj);
    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));

    uint8_t* posPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objData->posPtr.addr));
    uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objData->quatPtr.addr));

    // Load position to sp+0
    vec4f objPos = load(posPtr);
    store(sp_0, objPos);

    const float* kAILocalOffsetVec =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::aiLocalOffsetVec));
    memcpy(sp_32, kAILocalOffsetVec, 8);          // -0.02, 0.1
    memcpy(sp_32 + 2, kAILocalOffsetVec + 2, 8);  // 0, 0

    vec4f dirVec = load(sp_32);  // vf8

    vec4f quat = load(quatPtr);
    vec4f transformedDir = quat_matrix_mul(quat, dirVec);  // 4014065c..401406c8
    store(sp_32, transformedDir);

    // --- Add position to transformed direction (vadd.xyz) ---
    // 401406d0-401406e0
    vec4f updatedPos = vadd_xyz(objPos, transformedDir);
    store(sp_0, updatedPos);

    // --- Step 5: Load ZUnitVectorInv (0,0,-1,0) from KERNEL table ---
    // 401406e4-401406f0: reloc ZUnitVectorInv stale=0x330c0, TRUE=0x400330B0
    vec4f constVec =
        load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::kernel::ZUnitVectorInv)));
    store(sp_16, constVec);

    vec4f transformedConst = quat_matrix_mul(quat, constVec);  // 401406fc..4014076c
    store(sp_16, transformedConst);

    // --- Set w=1.0 on the transformed constant ---
    // 40140770-40140778
    sp_16[3] = 1.0f;

    // --- Step 7: Normalize the transformed constant vector ---
    // 4014077c-4014079c: Standard vmul→dot→vrsqrt→vmulq normalize sequence
    vec4f tfConst = load(sp_16);
    tfConst = normalize3(tfConst);
    store(sp_16, tfConst);

    // --- Step 8: Scale direction vectors by object params ---
    // 401407a0-401407cc: Scale workPtr+0x90 by objPtr[0x354]/objPtr[0x350]
    float scaleA = objPtr->stateTimeScale;
    float scaleB = objPtr->prevTimeScale;
    float scaleC = objPtr->moveSpeed;

    float ratio = ::vu0::ps2_div(scaleB, scaleA);

    vec4f srcVec90 = load(workPtr->velocity);
    srcVec90 = vmulbc_x(srcVec90, {ratio, ratio, ratio, ratio});
    store(workPtr->startVel, srcVec90);  // workPtr[0x30] = scaled vector A

    // --- Scale normalized const by scaleC ---
    // 401407d0-401407ec
    vec4f scaledNorm = vmulbc_x(tfConst, {scaleC, scaleC, scaleC, scaleC});
    store(workPtr->startAccel, scaledNorm);  // workPtr[0x40] = scaled vector B

    // --- Store position to workPtr+0x60 ---
    // 401407f0-40140808
    vec4f storedPos = load(sp_0);
    store(workPtr->endPos, storedPos);

    // --- Store workPtr[0x80] to workPtr[0x50] ---
    vec4f srcVec80 = load(workPtr->position);
    store(workPtr->startPos, srcVec80);

    vec4f constVec2 = load(::ZeroVector);
    store(workPtr->endVel, constVec2);

    float doubleScaleC = scaleC + scaleC;  // 2 * scaleC

    vec4f posAt60 = load(workPtr->endPos);
    vec4f vecAt80 = load(workPtr->position);
    vec4f diff = vsub(posAt60, vecAt80);
    store(sp_80, diff);

    // Get length of diff via vsqrt
    float diffLen = length3(diff);

    // --- Step 10: Normalize diff ---
    // 40140860-40140880
    diff = load(sp_80);
    diff = normalize3(diff);
    store(sp_80, diff);

    // --- Step 11: Normalize scaled vector A ---
    // 40140884-401408a8
    vec4f scaled1 = load(workPtr->startVel);
    scaled1 = normalize3(scaled1);
    store(sp_48, scaled1);

    // --- Step 12: Normalize scaled vector B ---
    // 401408ac-401408d0
    vec4f scaled2 = load(workPtr->startAccel);
    scaled2 = normalize3(scaled2);
    store(sp_64, scaled2);

    // --- Step 13: Compute length of scaled1 ---
    // 401408d4-401408f4
    vec4f origScaled1 = load(workPtr->startVel);
    float lenScaled1 = length3(origScaled1);

    // --- Step 14: Dot product: normalized_scaled1 · normalized_diff ---
    // 401408f8-4014091c
    vec4f normScaled1 = load(sp_48);
    vec4f normDiff = load(sp_80);
    float dot1 = dot3(normScaled1, normDiff);
    float combined1 = lenScaled1 * dot1;

    // --- Step 15: Compute length of scaled2 ---
    // 40140920-40140940
    vec4f origScaled2 = load(workPtr->startAccel);
    float lenScaled2 = length3(origScaled2);

    // --- Step 16: Dot product: normalized_scaled2 · normalized_diff ---
    // 40140944-4014096c
    vec4f normScaled2 = load(sp_64);
    float dot2 = dot3(normScaled2, normDiff);
    float combined2 = lenScaled2 * dot2;

    float angleResult = AI_GetTimeFromAccelC3(combined1, combined2, diffLen, doubleScaleC);
    workPtr->curveTime = angleResult;

    float deltaVal = gcGlobal()->animeDelta * scaleA;
    workPtr->elapsedTime = deltaVal;

    constexpr float TWO_PI = 0x1.921fb40000000p+2;  // 0x40c90fda

    // 401464fc bc1tl: its swc1 f3,160(s3) slot stores the cap only when cap < time.
    float clampVal = ::vu0::ps2_div(TWO_PI, scaleC);
    if (clampVal < angleResult) {
        workPtr->curveTime = clampVal;
    }
    if (workPtr->curveTime < deltaVal) {
        workPtr->curveTime = deltaVal;
    }

    float finalAngle = workPtr->curveTime;

    // --- Step 19: Call external transform functions ---
    // 401409e0-401409f8: AI_GetAccelC3XYZ(work+0x20, scaled1, scaled2, work+0x50, work+0x60, work+0x70)
    // f12 = *(workPtr+0xa0) (401409bc lwc1 f12,160(s3)) -- the DROPPED first argument.
    AI_GetAccelC3XYZ(finalAngle, &workPtr->accelC[0], &workPtr->startVel[0], &workPtr->startAccel[0],
                     &workPtr->startPos[0], &workPtr->endPos[0], &workPtr->endVel[0]);

    // 401409fc-40140a18: AI_GetAccelA3XYZ(workPtr, angle, scaled1, work+0x50, work+0x60, work+0x70, work+0x20)
    AI_GetAccelA3XYZ(finalAngle, &workPtr->accelA[0], &workPtr->startVel[0], &workPtr->startPos[0], &workPtr->endPos[0],
                     &workPtr->endVel[0], &workPtr->accelC[0]);

    // 40140a1c-40140a38: AI_GetAccelB3XYZ(work+0x10, angle, scaled1, scaled2, work+0x50, work+0x60, work+0x20)
    AI_GetAccelB3XYZ(finalAngle, &workPtr->accelB[0], &workPtr->startVel[0], &workPtr->startAccel[0],
                     &workPtr->startPos[0], &workPtr->endPos[0], &workPtr->accelC[0]);
}

// Exact port of computeAIAccelerationDirection (PREVIEW GAMECORE 0x401400A0)
// Name invented: not in the binary
// UPGRADED: mods -- computeAIAccelerationDirection is hookable
inline void computeAIAccelerationDirection(::gamecore::DeathTentacleNodeWork* objPtr, uint8_t* workPtrRaw) {
    AOM_MOD_HOOK(computeAIAccelerationDirection, objPtr, workPtrRaw);
    ::gamecore::DeathTentacleCurve* const workPtr = reinterpret_cast<::gamecore::DeathTentacleCurve*>(workPtrRaw);
    using namespace vu0;

    const float scale_factor = 2.0f;  // 0x40000000

    // --- Step 1: Get object data by ID ---
    uint32_t objId = static_cast<uint32_t>(objPtr->playerObj);
    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));

    // --- Step 2: Load position and quaternion ---
    uint8_t* posPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objData->posPtr.addr));
    uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objData->quatPtr.addr));

    vec4f objPos = load(posPtr);
    vec4f quat = load(quatPtr);

    // --- Step 3: Load ZUnitVector (0,0,1,0) from KERNEL table ---
    // Reloc stale=0x33070, TRUE=0x40033060
    vec4f dirConst = load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::kernel::ZUnitVector)));

    vec4f quatDir = quat_matrix_mul(quat, dirConst);

    // --- Step 6: Normalize quatDir → stack_e0 ---
    quatDir = normalize3(quatDir);

    // --- Step 7: Compute diff direction = objPtr+0x180 - objPos → normalize → stack_a0 ---
    vec4f targetDir = load(objPtr->motion.curve00.position);
    vec4f diffDir = vsub(targetDir, objPos);
    diffDir = normalize3(diffDir);

    // --- Step 8: Side signal check → select side vector ---
    int32_t sideSignal =
        AI_GetSideSignalFromDirLev(reinterpret_cast<const float*>(&quatDir), reinterpret_cast<const float*>(&diffDir));

    // Side vectors from KERNEL table: YUnitVector (0,1,0,0) and YUnitVectorInv (0,-1,0,0)
    // stale=0x33060 → TRUE=0x40033050 (YUnitVector), stale=0x330b0 → TRUE=0x400330A0 (YUnitVectorInv)
    vec4f sideVec;
    if (sideSignal > 0) {
        sideVec = load(::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(cell::kernel::YUnitVectorInv)));  // YUnitVectorInv
    } else {
        sideVec = load(::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(cell::kernel::YUnitVector)));  // YUnitVector
    }

    vec4f crossVec = normalize3(cross3(sideVec, quatDir));

    // 40145dd4 c.ole.s / bc1f: the side flips when the dot is >= 0, the dot with it (neg.s in the jal delay slot).
    float dotVal = dot3(quatDir, diffDir);
    if (0.0f <= dotVal) {
        AI_GetNegaVector(reinterpret_cast<float*>(&crossVec), reinterpret_cast<float*>(&crossVec));
        dotVal = -dotVal;
    }

    const float blendT = dotVal * 0x1.333332p-2f + 0x1.999998p-1f;  // 0x3E999999, 0x3F4CCCCC
    vec4f blended = lerp(crossVec, quatDir, blendT);
    blended = normalize3(blended);
    blended = vmulbc_x(blended, {scale_factor, scale_factor, scale_factor, scale_factor});

    // 40145c48 copies the position to sp+0 and 40145e74 stores the sum there: the player is never moved.
    const vec4f finalPos = vadd(objPos, blended);

    float scaleA = objPtr->stateTimeScale;
    float scaleB = objPtr->prevTimeScale;
    float scaleC = objPtr->moveSpeed;

    float ratio = ::vu0::ps2_div(scaleB, scaleA);
    vec4f srcVec90 = load(workPtr->velocity);
    srcVec90 = vmulbc_x(srcVec90, {ratio, ratio, ratio, ratio});
    store(workPtr->startVel, srcVec90);

    const float negC = -scaleC;  // 40145e80 neg.s
    store(workPtr->startAccel, vmulbc_x(crossVec, {negC, negC, negC, negC}));
    store(workPtr->endPos, finalPos);
    store(workPtr->startPos, load(workPtr->position));
    store(workPtr->endVel, VF00);

    // 40145f00..54: the dots are taken against endPos - position (sp+128), its length before the normalize.
    vec4f toEnd = vsub(load(workPtr->endPos), load(workPtr->position));
    const float diffLen = length3(toEnd);
    toEnd = normalize3(toEnd);

    const vec4f normScaled1 = normalize3(load(workPtr->startVel));
    const vec4f normScaled2 = normalize3(load(workPtr->startAccel));
    const float lenScaled1 = length3(load(workPtr->startVel));
    const float lenScaled2 = length3(load(workPtr->startAccel));

    float combinedA = lenScaled1 * dot3(normScaled1, toEnd);
    float combinedB = lenScaled2 * dot3(normScaled2, toEnd);

    float accelTime = AI_GetTimeFromAccelC3(combinedA, combinedB, diffLen, scaleC);
    workPtr->curveTime = accelTime;

    float deltaVal = gcGlobal()->animeDelta * scaleA;  // 0x40140510
    workPtr->elapsedTime = deltaVal;

    constexpr float kSixPi = 18.849554f;  // 0x4196CBE3
    float clampMax = ::vu0::ps2_div(kSixPi, scaleC);
    if (clampMax < accelTime) {
        workPtr->curveTime = clampMax;
        accelTime = clampMax;
    }

    float clampMin = gcGlobal()->animeDelta * scaleA;  // 0x40140538
    if (accelTime < clampMin) {
        workPtr->curveTime = clampMin;
        accelTime = clampMin;
    }

    // --- Step 24: External acceleration functions ---
    AI_GetAccelC3XYZ(accelTime, &workPtr->accelC[0], &workPtr->startVel[0], &workPtr->startAccel[0],
                     &workPtr->startPos[0], &workPtr->endPos[0], &workPtr->endVel[0]);
    AI_GetAccelA3XYZ(accelTime, &workPtr->accelA[0], &workPtr->startVel[0], &workPtr->startPos[0], &workPtr->endPos[0],
                     &workPtr->endVel[0], &workPtr->accelC[0]);
    AI_GetAccelB3XYZ(accelTime, &workPtr->accelB[0], &workPtr->startVel[0], &workPtr->startAccel[0],
                     &workPtr->startPos[0], &workPtr->endPos[0], &workPtr->accelC[0]);
}

// Exact port of computeAIAccelPipeline (PREVIEW GAMECORE 0x40140A68)
// Name invented: not in the binary
// UPGRADED: mods -- computeAIAccelPipeline is hookable
inline void computeAIAccelPipeline(::gamecore::DeathTentacleNodeWork* node, uint8_t* curveBytes) {
    AOM_MOD_HOOK(computeAIAccelPipeline, node, curveBytes);
    ::gamecore::DeathTentacleCurve* const curve = reinterpret_cast<::gamecore::DeathTentacleCurve*>(curveBytes);
    using namespace vu0;

    // Step 1: Get object data by ID (0x40140aa0)
    uint32_t objId = static_cast<uint32_t>(node->playerObj);
    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));

    // Step 2: Load position, quaternion, and global direction (0x40140aa8-0x40140ad4)
    uint8_t* posPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objData->posPtr.addr));
    uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objData->quatPtr.addr));

    const float* kAILocalOffsetVec =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::aiLocalOffsetVec));
    alignas(16) float basisVec[4];
    std::memcpy(&basisVec[0], kAILocalOffsetVec, 8);
    std::memcpy(&basisVec[2], kAILocalOffsetVec + 2, 8);
    vec4f dirVec = load(basisVec);

    vec4f objPos = load(posPtr);  // sp+0x20
    vec4f quat = load(quatPtr);

    vec4f rotatedDir = quat_matrix_mul(quat, dirVec);  // 0x40140ad8..0x40140b5c
    objPos = vadd_xyz(objPos, rotatedDir);

    // Step 4: Load ZUnitVectorInv (0,0,-1,0) from KERNEL table (0x40140b60-0x40140be8)
    // Reloc stale=0x330c0, TRUE=0x400330B0
    vec4f constVec =
        load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::kernel::ZUnitVectorInv)));

    vec4f rotatedConst = quat_matrix_mul(quat, constVec);

    // 0x40140bf4 swc1 f0,20(sp) with s0 = sp+16: the y lane, not w.
    rotatedConst.y = 1.0f;
    vec4f normConst = normalize3(rotatedConst);

    // Step 6: Copy data (0x40140c1c-0x40140c30)
    store(curve->endPos, objPos);                   // world position
    store(curve->startPos, load(curve->position));  // reference from +0x80

    // Step 7: Delta = pos - reference, normalize, scale by scaleC (0x40140c34-0x40140ca0)
    vec4f refPos = load(curve->startPos);
    vec4f delta = vsub(objPos, refPos);

    const float deltaLen = vsqrt(dot3(delta, delta));
    const vec4f normDelta = vmulbc_x(delta, qmtc2(::vu0::ps2_div(1.0f, deltaLen)));

    float scaleC = node->moveSpeed;
    store(curve->startAccel, vmulbc_x(normDelta, qmtc2(scaleC)));

    // Step 8: Copy direction and global constant (0x40140ca4-0x40140cd4)
    store(curve->startVel, load(curve->velocity));  // direction copy

    // reloc at 40140ca8/cac names ZeroVector (sym_idx 3984). Same symbol as above.
    store(curve->endVel, load(::ZeroVector));

    // Step 9: Compute time factor and clamp (0x40140ce4-0x40140d24)
    float timeFactor = ::vu0::ps2_div(deltaLen, scaleC);
    curve->curveTime = timeFactor;

    float scaleA = node->stateTimeScale;
    float deltaMin = gcGlobal()->animeDelta * scaleA;
    curve->elapsedTime = deltaMin;

    // c.olt.s: if timeFactor < deltaMin, clamp to deltaMin
    if (timeFactor < deltaMin) {
        timeFactor = deltaMin;
        curve->curveTime = timeFactor;
    }

    // Step 10: External acceleration pipeline (0x40140d24-0x40140d68)
    // s3+0x20, s3+0x30, s3+0x40, s3+0x50, s3+0x60, s3+0x70
    AI_GetAccelC3XYZ(timeFactor, &curve->accelC[0], &curve->startVel[0], &curve->startAccel[0], &curve->startPos[0],
                     &curve->endPos[0], &curve->endVel[0]);

    // curve(=s3), s3+0x30, s3+0x50, s3+0x60, s3+0x70, s3+0x20
    AI_GetAccelA3XYZ(timeFactor, &curve->accelA[0], &curve->startVel[0], &curve->startPos[0], &curve->endPos[0],
                     &curve->endVel[0], &curve->accelC[0]);

    // s3+0x10, s3+0x30, s3+0x40, s3+0x50, s3+0x60, s3+0x20
    AI_GetAccelB3XYZ(timeFactor, &curve->accelB[0], &curve->startVel[0], &curve->startAccel[0], &curve->startPos[0],
                     &curve->endPos[0], &curve->accelC[0]);
}

// Exact port of setupCameraViewDualBasis (PREVIEW GAMECORE 0x40140D98)
// Name invented: not in the binary
// UPGRADED: mods -- setupCameraViewDualBasis is hookable
inline void setupCameraViewDualBasis(::gamecore::DeathTentacleNodeWork* node, uint8_t* curveBytes) {
    AOM_MOD_HOOK(setupCameraViewDualBasis, node, curveBytes);
    ::gamecore::DeathTentacleCurve* const curve = reinterpret_cast<::gamecore::DeathTentacleCurve*>(curveBytes);
    using namespace vu0;

    // Step 1: Get object data by ID (40140dd0)
    uint32_t objId = static_cast<uint32_t>(node->playerObj);
    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));

    const float* kAILocalOffsetVec =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::aiLocalOffsetVec));
    alignas(16) float basisVec[4];
    std::memcpy(&basisVec[0], kAILocalOffsetVec, 8);
    std::memcpy(&basisVec[2], kAILocalOffsetVec + 2, 8);
    vec4f dirVec = load(basisVec);  // vf8

    // Step 3: Load position from object+0x134 (40140df4)
    // +0x134 is a 4-byte PS2 pointer field
    uint8_t* posPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objData->posPtr.addr));
    vec4f objPos = load(posPtr);  // sp+16

    // Step 4: Load quaternion from object+0x13c (40140e0c)
    uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objData->quatPtr.addr));
    vec4f quat = load(quatPtr);  // vf11

    vec4f rotatedDir = quat_matrix_mul(quat, dirVec);  // 40140e08..40140e78

    // Step 7: Add rotated direction to position (40140e84-40140e8c)
    vec4f worldPos = vadd_xyz(objPos, rotatedDir);  // sp+16 updated

    // Step 8: Load ZUnitVectorInv (0,0,-1,0) from KERNEL table (40140e90-40140e9c)
    // Reloc stale=0x330c0, TRUE=0x400330B0
    vec4f constVec = load(::kernel::ps2mem::ps2ptr<const float>(
        static_cast<std::uint32_t>(cell::kernel::ZUnitVectorInv)));  // sp+32 / vf8

    vec4f rotatedConst = quat_matrix_mul(quat, constVec);  // 40140ea8..40140f18

    // 0x40140f24 swc1 f1,36(sp) with s0 = sp+32: the y lane, not w.
    rotatedConst.y = 1.0f;
    vec4f normConst = normalize3(rotatedConst);  // sp+32 / vf5

    // Step 12: Store world position to work+0x60 (40140f4c-40140f58)
    store(curve->endPos, worldPos);

    // Step 13: Compute delta = work+0x60 - work+0x50 (40140f5c-40140f70)
    float* pos60 = &curve->endPos[0];    // s5
    float* pos50 = &curve->startPos[0];  // s0
    vec4f p60 = load(pos60);
    vec4f p50 = load(pos50);
    vec4f delta = vsub(p60, p50);  // vf7 / sp+0

    // Step 14: Get delta length via vsqrt (40140f70-40140f8c)
    float deltaLen = length3(delta);

    const vec4f normDelta = vmulbc_x(delta, qmtc2(::vu0::ps2_div(1.0f, deltaLen)));

    // Step 16: Scale normalized delta by scaleC (40140fb0-40140fc8)
    float scaleC = node->moveSpeed;
    vec4f scaledDelta = vmulbc_x(normDelta, {scaleC, scaleC, scaleC, scaleC});
    store(curve->startAccel, scaledDelta);  // s1

    // Step 17: Copy work+0x90 to work+0x30 (40140fcc-40140fe0)
    // lq v0,144(s3); sq v0,48(s3) -- quadword copy
    float* src90 = &curve->velocity[0];
    float* dst30 = &curve->startVel[0];
    std::memcpy(dst30, src90, 16);

    // Step 18: Load time factor from work+0xA0 (40140fd4)
    float timeFactor = curve->curveTime;

    // Step 19: Compute delta min and clamp (40140fec-4014101c)
    // 40140fec lwc1 f1,-28272(v1) is gcGlobalVar+0x190 (0x40209190)
    // Ghidra shows fRam40100210 which is the bare-base artifact; real address is gcGlobalVar+0x190
    float scaleA = node->stateTimeScale;
    float deltaMin = gcGlobal()->animeDelta * scaleA;

    // c.olt.s f12,f1: if timeFactor < deltaMin, use deltaMin
    if (timeFactor < deltaMin) {
        curve->curveTime = deltaMin;
        timeFactor = deltaMin;
    }

    // Step 20: Call external acceleration functions (4014101c-40141060)
    // AI_GetAccelC3XYZ(f12, s6=work+0x20, s4=work+0x30, s1=work+0x40, s0=work+0x50, s5=work+0x60, s7=work+0x70)
    AI_GetAccelC3XYZ(timeFactor, &curve->accelC[0], &curve->startVel[0], &curve->startAccel[0], &curve->startPos[0],
                     &curve->endPos[0], &curve->endVel[0]);

    AI_GetAccelA3XYZ(timeFactor, &curve->accelA[0], &curve->startVel[0], &curve->startPos[0], &curve->endPos[0],
                     &curve->endVel[0], &curve->accelC[0]);

    // AI_GetAccelB3XYZ(f12, s3+0x10=work+0x10, s4=work+0x30, s1=work+0x40, s0=work+0x50, s5=work+0x60, s6=work+0x20)
    AI_GetAccelB3XYZ(timeFactor, &curve->accelB[0], &curve->startVel[0], &curve->startAccel[0], &curve->startPos[0],
                     &curve->endPos[0], &curve->accelC[0]);
}

// Exact port of aiStateTransitionInit (PREVIEW GAMECORE 0x40141090)
// Name invented: not in the binary
// UPGRADED: mods -- aiStateTransitionInit is hookable
// On a state change (+0x38 != +0x3C), the entry work of the new state; jump table 0x4020B9C0.
inline void aiStateTransitionInit(uint8_t* objPtr) {
    AOM_MOD_HOOK(aiStateTransitionInit, objPtr);
    ::gamecore::DeathTentacleNodeWork* const objPtrObj = reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(objPtr);
    using namespace vu0;
    const float gameDelta = gcGlobal()->animeDelta;  // gcGlobalVar+0x190
    const int32_t state = objPtrObj->state;
    if (state == objPtrObj->prevState)
        return;                                            // 401410c8
    reinterpret_cast<int32_t&>(objPtrObj->stateTime) = 0;  // 401410d8
    const uint32_t idx = static_cast<uint32_t>(state - 1);
    if (idx >= 10u)
        return;

    switch (idx) {
    case ::gamecore::kDeathTentacleExtend - 1: {  // 401410f8
        objPtrObj->endPointIndex = 0;
        objPtrObj->emergingFromBase = 1;
        reinterpret_cast<int32_t&>(objPtrObj->endPointPos) = 0;
        reinterpret_cast<int32_t&>(objPtrObj->startPointPos) = 0;
        objPtrObj->startPointIndex = 0;
        objPtrObj->advanceStartPoint = 0;
        ::aiAccelWorkInit(
            reinterpret_cast<::gamecore::DeathTentacleMotion*>(&objPtrObj->motion.curve00.accelA[0]));  // 40141118
        objPtrObj->finished = 0;
        const float scale = -objPtrObj->segmentLength;  // 4014113c
        objPtrObj->unused_80 = 2;
        reinterpret_cast<uint32_t&>(objPtrObj->prevTimeScale) = 0x3DCCCCCCu;  // 0.1
        objPtrObj->stateDuration = 5.0f;
        reinterpret_cast<uint32_t&>(objPtrObj->stateTimeScale) = 0x3DCCCCCCu;
        reinterpret_cast<int32_t&>(objPtrObj->moveSpeed) = 0;
        reinterpret_cast<int32_t&>(objPtrObj->wiggleAccel) = 0;
        reinterpret_cast<int32_t&>(objPtrObj->wiggleAmplitude) = 0;
        uint8_t* const buf1 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objPtrObj->points.addr));
        uint8_t* const buf2 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objPtrObj->prevPoints.addr));
        const vec4f c0 = load(objPtrObj->baseDir);
        const vec4f step = {c0.x * scale, c0.y * scale, c0.z * scale, c0.w * scale};  // 4014117c
        store(buf1, load(objPtrObj->basePos));                                        // 40141194
        *reinterpret_cast<float*>(buf1 + 12) = 0.5f;
        std::memcpy(buf2, buf1, 16);                                      // 401411bc..c4
        for (int32_t i = 1; i < objPtrObj->pointCount; ++i) {             // 401411c8..d0
            store(buf1 + i * 16, vadd(load(buf1 + (i - 1) * 16), step));  // 401411ac
            *reinterpret_cast<float*>(buf1 + i * 16 + 12) = 0.5f;
            std::memcpy(buf2 + i * 16, buf1 + i * 16, 16);
        }
        std::memcpy(objPtrObj->motion.curve00.startVel, objPtrObj->baseDir, 16);  // 401411e0
        std::memcpy(objPtrObj->motion.curve00.startPos, objPtrObj->basePos, 16);  // 401411e8
        store(objPtrObj->motion.curve00.endVel, VF00);                            // 401411ec
        alignas(16) uint8_t basis[16];                                            // sp+16
        calcCameraTargetBasis(objPtrObj, reinterpret_cast<uint8_t*>(&objPtrObj->motion.curve00.endPos[0]),
                              basis);  // 401411fc
        const vec4f b = load(basis);
        store(reinterpret_cast<uint8_t*>(&objPtrObj->motion.curve00.startAccel[0]),
              {b.x * 2.0f, b.y * 2.0f, b.z * 2.0f, b.w * 2.0f});                        // 40141220
        std::memcpy(objPtrObj->motion.curve00.position, objPtrObj->basePos, 16);        // 40141238
        std::memcpy(objPtrObj->motion.curve00.velocity, ::ZeroVector, 16);              // 40141244
        objPtrObj->motion.curve00.curveTime = objPtrObj->stateDuration;                 // 4014124c
        objPtrObj->motion.curve00.elapsedTime = gameDelta * objPtrObj->stateTimeScale;  // 4014125c
        const float minTime = gameDelta * objPtrObj->stateTimeScale;                    // 40141268
        if (objPtrObj->motion.curve00.curveTime < minTime)
            objPtrObj->motion.curve00.curveTime = minTime;  // 4014126c..74
        AI_GetAccelC3XYZ(objPtrObj->motion.curve00.curveTime, &objPtrObj->motion.curve00.accelC[0],
                         &objPtrObj->motion.curve00.startVel[0], &objPtrObj->motion.curve00.startAccel[0],
                         &objPtrObj->motion.curve00.startPos[0], &objPtrObj->motion.curve00.endPos[0],
                         &objPtrObj->motion.curve00.endVel[0]);  // 4014129c
        AI_GetAccelA3XYZ(objPtrObj->motion.curve00.curveTime, &objPtrObj->motion.curve00.accelA[0],
                         &objPtrObj->motion.curve00.startVel[0], &objPtrObj->motion.curve00.startPos[0],
                         &objPtrObj->motion.curve00.endPos[0], &objPtrObj->motion.curve00.endVel[0],
                         &objPtrObj->motion.curve00.accelC[0]);  // 401412bc
        AI_GetAccelB3XYZ(objPtrObj->motion.curve00.curveTime, &objPtrObj->motion.curve00.accelB[0],
                         &objPtrObj->motion.curve00.startVel[0], &objPtrObj->motion.curve00.startAccel[0],
                         &objPtrObj->motion.curve00.startPos[0], &objPtrObj->motion.curve00.endPos[0],
                         &objPtrObj->motion.curve00.accelC[0]);                            // 401412dc
        std::memcpy(objPtrObj->motion.originPos, objPtrObj->motion.curve00.position, 16);  // 401412ec
        return;
    }
    case ::gamecore::kDeathTentacleRise - 1:  // 401412f0
        objPtrObj->stateDuration = 5.0f;
        buildCameraProjectionBasis(objPtr, reinterpret_cast<uint8_t*>(&objPtrObj->motion.curve00.accelA[0]));
        return;
    case ::gamecore::kDeathTentacleSway - 1:  // 40141310
        objPtrObj->advanceStartPoint = 1;
        if (objPtrObj->emergingFromBase != 0)
            objPtrObj->startPointIndex = objPtrObj->motion.curPointIndex;
        objPtrObj->wiggleAccel = 3.0f;
        objPtrObj->stateDuration = 5.0f;
        objPtrObj->stateTimeScale = 3.0f;
        transformPositionViaQuaternion(objPtr,
                                       reinterpret_cast<uint8_t*>(&objPtrObj->motion.curve00.accelA[0]));  // 40141444
        store(objPtrObj->motion.curveB0.accelA, VF00);
        store(objPtrObj->motion.curveB0.accelB, VF00);
        store(objPtrObj->motion.curveB0.accelC, VF00);
        store(objPtrObj->motion.curveB0.startVel, VF00);
        store(objPtrObj->motion.curveB0.startAccel, VF00);
        store(objPtrObj->motion.curveB0.startPos, VF00);
        store(objPtrObj->motion.curveB0.endPos, VF00);
        store(objPtrObj->motion.curveB0.endVel, VF00);
        store(objPtrObj->motion.curveB0.position, VF00);
        store(objPtrObj->motion.curveB0.velocity, VF00);
        reinterpret_cast<int32_t&>(objPtrObj->motion.curveB0.curveTime) = 0;
        reinterpret_cast<uint32_t&>(objPtrObj->motion.curveB0.elapsedTime) = 0x3D08AB85u;  // 1/30
        std::memcpy(objPtrObj->motion.curve00.velocity, objPtrObj->motion.targetVel, 16);
        std::memcpy(objPtrObj->motion.curve00.position, objPtrObj->motion.targetPos, 16);
        return;
    case ::gamecore::kDeathTentacleReach - 1: {  // 40141350
        objPtrObj->stateTimeScale = 3.0f;
        objPtrObj->wiggleAccel = 3.0f;
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objPtrObj->playerObj)));  // 4014136c
        alignas(16) uint8_t target[16];                                                       // sp+16
        std::memcpy(target, ::kernel::ps2mem::ps2ptr<const void>(lc->posPtr.addr),
                    16);  // 4014138c
        objPtrObj->stateDuration =
            ::updateAccelFromTargetPos(objPtrObj, reinterpret_cast<uint8_t*>(&objPtrObj->motion.curve00.accelA[0]),
                                       target, 2.0f, 3.0f);  // 40141394
        return;
    }
    case ::gamecore::kDeathTentacleNearPlayer - 1: {  // 401413b0
        objPtrObj->stateTimeScale = 1.0f;
        objPtrObj->stateDuration = 5.0f;
        objPtrObj->emergingFromBase = 0;
        reinterpret_cast<int32_t&>(objPtrObj->wiggleAmplitude) = 0;
        reinterpret_cast<int32_t&>(objPtrObj->wiggleAccel) = 0;
        const vec4f v = load(objPtrObj->motion.targetVel);  // 401413d8
        const float len = vsqrt(dot3(v, v));
        objPtrObj->moveSpeed = len * objPtrObj->prevTimeScale;  // 40141408
        return;
    }
    case ::gamecore::kDeathTentacleCurl - 1:  // 40141410
        objPtrObj->stateTimeScale = 1.0f;
        objPtrObj->stateDuration = objPtrObj->motion.curve00.curveTime;
        return;
    case ::gamecore::kDeathTentacleToEnd - 1:  // 40141428
        objPtrObj->stateDuration = objPtrObj->motion.curve00.curveTime;
        objPtrObj->stateTimeScale = 1.0f;
        transformPositionViaQuaternion(objPtr, reinterpret_cast<uint8_t*>(&objPtrObj->motion.curve00.accelA[0]));
        store(objPtrObj->motion.curveB0.accelA, VF00);
        store(objPtrObj->motion.curveB0.accelB, VF00);
        store(objPtrObj->motion.curveB0.accelC, VF00);
        store(objPtrObj->motion.curveB0.startVel, VF00);
        store(objPtrObj->motion.curveB0.startAccel, VF00);
        store(objPtrObj->motion.curveB0.startPos, VF00);
        store(objPtrObj->motion.curveB0.endPos, VF00);
        store(objPtrObj->motion.curveB0.endVel, VF00);
        store(objPtrObj->motion.curveB0.position, VF00);
        store(objPtrObj->motion.curveB0.velocity, VF00);
        reinterpret_cast<int32_t&>(objPtrObj->motion.curveB0.curveTime) = 0;
        reinterpret_cast<uint32_t&>(objPtrObj->motion.curveB0.elapsedTime) = 0x3D08AB85u;  // 1/30
        std::memcpy(objPtrObj->motion.curve00.velocity, objPtrObj->motion.targetVel, 16);
        std::memcpy(objPtrObj->motion.curve00.position, objPtrObj->motion.targetPos, 16);
        return;
    case ::gamecore::kDeathTentacleFollowPoints - 1:  // 401414dc
        return;
    case ::gamecore::kDeathTentacleFinish - 1:  // 401414c8
        reinterpret_cast<int32_t&>(objPtrObj->stateDuration) = 0;
        return;
    default:  // 401414d0
        objPtrObj->stateDuration = 3.0f;
        return;
    }
}

// Exact port of aiCameraTargetingTick (RETAIL GAMECORE 0x40147678)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40141B28 -- same eight states; pi is 0x40490FDA in every state
// UPGRADED: mods -- aiCameraTargetingTick is hookable
inline void aiCameraTargetingTick(uint8_t* objPtr) {
    AOM_MOD_HOOK(aiCameraTargetingTick, objPtr);
    ::gamecore::DeathTentacleNodeWork* const objPtrObj = reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(objPtr);
    using namespace vu0;

    // First update the AI state machine and camera targeting state machine
    updateAiStateMachine(objPtrObj);
    aiStateTransitionInit(objPtr);

    // Read state and compute switch index
    int32_t state = objPtrObj->state;
    int32_t switchIndex = state - 1;

    uint8_t* workPtr = reinterpret_cast<uint8_t*>(&objPtrObj->motion.curve00.accelA[0]);  // s3
    float* ptr350 = &objPtrObj->stateTimeScale;                                           // s0 for some cases
    float* ptr35c = &objPtrObj->wiggleAccel;                                              // s0 or s1
    float* ptr360 = &objPtrObj->wiggleAmplitude;                                          // s1

    float f20 = 0.0f;  // Saved FP register
    float f21 = 0.0f;  // Saved FP register
    float f22 = 0.0f;  // Saved FP register

    if (switchIndex >= 0 && switchIndex < 8) {
        switch (switchIndex) {
        case ::gamecore::kDeathTentacleExtend - 1: {
            // State 1: Random range + velocity update + trajectory
            // 40141b88-40141d04
            f21 = AI_GetRandomRange(0.7f, 0.9f);     // 0x3f333333, 0x3f666666
            AI_UpdateVelocity(3.0f, 10.0f, ptr350);  // 0x40400000, 0x41200000

            // Clamp ptr350 to minimum 0.1
            float val = *ptr350;
            if (val < 0x1.999998p-4f) {  // 0x3dcccccc
                *ptr350 = 0x1.999998p-4f;
            }

            advanceCubicTrajectory(objPtr);
            AI_UpdateVelocity(2.0f, 2.0f, ptr35c);  // 0x40000000, 0x40000000
            f20 = *ptr35c;
            AI_UpdateVelocity(f21, 1.0f, ptr360);  // f21, 0x3f800000
            f21 = *ptr360;

            float ratio = f21 * 0x1.921fb4p+1f;  // 0x40490fda = pi
            f20 = f20;                           // f14
            ratio = ::vu0::ps2_div(ratio, f20);  // f13 = f21 * pi / f20

            physicsAnimInterpolate(objPtrObj, reinterpret_cast<uint8_t*>(&objPtrObj->motion.curveB0.accelA[0]), f21,
                                   ratio, f20);

            // Copy obj+0xD0 to obj+0x370 and obj+0x184 to obj+0x374
            std::memcpy(objPtrObj->interestPos, objPtrObj->originPos, 16);
            objPtrObj->interestPos[1] = objPtrObj->motion.curve00.position[1];
            break;
        }

        case ::gamecore::kDeathTentacleRise - 1: {
            // State 2: Similar to case 0 with different constants
            // 40141c48-40141d04
            f21 = AI_GetRandomRange(0.5f, 1.0f);    // 0x3f000000, 0x3f800000
            AI_UpdateVelocity(2.5f, 3.0f, ptr35c);  // 0x40200000, 0x40400000
            f20 = *ptr35c;
            AI_UpdateVelocity(3.0f, 10.0f, ptr350);  // 0x40400000, 0x41200000

            float val = *ptr350;
            if (val < 0x1.999998p-4f) {  // 0x3dcccccc (40147718), one ulp below 0.1f
                *ptr350 = 0x1.999998p-4f;
            }

            advanceCubicTrajectory(objPtr);

            float ratio = ::vu0::ps2_div(f21 * 0x1.921fb4p+1f, f20);
            physicsAnimInterpolate(objPtrObj, reinterpret_cast<uint8_t*>(&objPtrObj->motion.curveB0.accelA[0]), f21,
                                   ratio, f20);

            std::memcpy(objPtrObj->interestPos, objPtrObj->originPos, 16);
            objPtrObj->interestPos[1] = objPtrObj->motion.curve00.position[1];
            break;
        }

        case ::gamecore::kDeathTentacleSway - 1: {
            // State 3: Random range + optional trajectory via updateAccelFromTargetPos
            // 40141d08-40141e50
            f21 = AI_GetRandomRange(1.3f, 1.3f);  // 0x3fa66666, 0x3fa66666
            f22 = *ptr35c;

            float timeA = objPtrObj->motion.curve00.curveTime;
            float timeB = objPtrObj->motion.curve00.elapsedTime;

            if (timeA < timeB) {
                // Compute distance to target and potentially call iosGetDRandomVector
                float* pos0xe0 = &objPtrObj->targetPos[0];          // a0
                float* pos0x320 = &objPtrObj->motion.targetPos[0];  // s0

                f20 = f21 * 6.0f;  // 0x40c00000

                // VU0: compute distance = length(pos0xe0 - pos0x320)
                vec4f delta = vsub(load(pos0xe0), load(pos0x320));
                float dist = length3(delta);

                alignas(16) float tempVec[4];
                if (dist < f20) {
                    // Get random direction
                    ::kernel::iosGetDRandomVector(tempVec);
                } else {
                    store(tempVec, delta);
                }

                vec4f dir = load(tempVec);
                const float len = vsqrt(dot3(dir, dir));
                const float scale = ::vu0::ps2_div(f20, len);  // 40141dd8
                dir = vmulbc_x(dir, {scale, scale, scale, scale});

                // Add to position
                vec4f newPos = vadd(load(pos0x320), dir);
                store(tempVec, newPos);
                tempVec[3] = 1.0f;

                // 40141e14/08/18 set a0,a1,a2 and 40141e0c/10 set f12,f13; f0 is dead after
                // the call here, so the return is discarded.
                ::updateAccelFromTargetPos(objPtrObj, workPtr, reinterpret_cast<const uint8_t*>(tempVec), f21, f22);
            }

            advanceCubicTrajectory(objPtr);

            std::memcpy(objPtrObj->interestPos, objPtrObj->originPos, 16);
            objPtrObj->interestPos[1] = objPtrObj->motion.curve00.position[1];
            break;
        }

        case ::gamecore::kDeathTentacleReach - 1: {
            // State 4: 40141e30
            advanceCubicTrajectory(objPtr);
            std::memcpy(objPtrObj->interestPos, objPtrObj->originPos, 16);
            objPtrObj->interestPos[1] = objPtrObj->motion.curve00.position[1];
            break;
        }

        case ::gamecore::kDeathTentacleNearPlayer - 1: {
            // State 5: 40141e58-40141f18
            f21 = AI_GetRandomRange(0x1.999998p-1f, 1.0f);  // 0x3f4ccccc, 0x3f800000
            AI_UpdateVelocity(1.0f, 3.0f, ptr360);          // 0x3f800000, 0x40400000
            f20 = *ptr360;
            AI_UpdateVelocity(15.0f, 50.0f, ptr35c);  // 0x41700000, 0x42480000
            f21 = *ptr35c;
            AI_UpdateVelocity(25.0f, 3.0f, &objPtrObj->moveSpeed);  // 0x41c80000, 0x40400000

            updateCharacterAcceleration(objPtr, workPtr);
            advanceCubicTrajectory(objPtr);

            float ratio = ::vu0::ps2_div(f20 * 0x1.921fb4p+1f, f21);
            physicsAnimInterpolate(objPtrObj, reinterpret_cast<uint8_t*>(&objPtrObj->motion.curveB0.accelA[0]), f20,
                                   ratio, f21);

            std::memcpy(objPtrObj->interestPos, objPtrObj->motion.curve00.position, 16);
            break;
        }

        case ::gamecore::kDeathTentacleCurl - 1: {
            // State 6: 40141f20-40142028
            f21 = 20.0f;                                              // 0x41a00000
            f20 = AI_GetRandomRange(0x1.333332p-2f, 0x1.333332p-1f);  // 0x3e999999, 0x3f199999
            AI_UpdateVelocity(25.0f, 10.0f, &objPtrObj->moveSpeed);   // 0x41c80000, 0x41200000

            computeAIAccelerationDirection(objPtrObj, workPtr);
            advanceCubicTrajectory(objPtr);

            float ratio = ::vu0::ps2_div(f20 * 0x1.921fb4p+1f, f21);
            physicsAnimInterpolate(objPtrObj, reinterpret_cast<uint8_t*>(&objPtrObj->motion.curveB0.accelA[0]), f20,
                                   ratio, f21);
            break;
        }

        case ::gamecore::kDeathTentacleToEnd - 1: {
            // State 7: 40141fa0-40142028
            f21 = 20.0f;                                              // 0x41a00000
            f20 = AI_GetRandomRange(0x1.333332p-2f, 0x1.333332p-1f);  // 0x3e999999, 0x3f199999
            AI_UpdateVelocity(25.0f, 10.0f, &objPtrObj->moveSpeed);   // 0x41c80000, 0x41200000

            transformDirectionVector(objPtrObj, workPtr);
            advanceCubicTrajectory(objPtr);

            float ratio = ::vu0::ps2_div(f20 * 0x1.921fb4p+1f, f21);
            physicsAnimInterpolate(objPtrObj, reinterpret_cast<uint8_t*>(&objPtrObj->motion.curve160.accelA[0]), f20,
                                   ratio, f21);
            break;
        }

        case ::gamecore::kDeathTentacleFollowPoints - 1: {
            // State 8: 40142038
            updateTrajectoryDistanceCheck(objPtr);
            break;
        }
        }
    }

    // Final transform via quaternion (all paths converge here)
    transformPositionViaQuaternion(objPtr, workPtr);
}

}  // namespace gamecore

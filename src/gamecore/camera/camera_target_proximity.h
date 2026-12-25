#pragma once
#include "cameraman_struct.h"
#include <cstdint>
#include "camera_control_block_struct.h"

int32_t collisionCheckWithScaledAdjustment(uint8_t* obj, uint8_t* obj2, uint8_t* obj3);

inline int32_t collisionCheckWithScaledAdjustment(uint8_t* obj, uint8_t* obj2, uint8_t* obj3);
// Exact port of checkProximityWithVectorDiff (RETAIL GAMECORE 0x401DBB70)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BD658 -- CAM target +0x23C, visibility +0x520/+0x530, limit 0x3FBDE44E
// UPGRADED: mods -- checkProximityWithVectorDiff is hookable
inline void checkProximityWithVectorDiff(uint8_t* outputState, const uint8_t* checkMode, uint8_t* targetObj, void* arg3,
                                         float defaultYaw) {
    AOM_MOD_HOOK(checkProximityWithVectorDiff, outputState, checkMode, targetObj, arg3, defaultYaw);
    ::gamecore::CameraControlBlock* const targetObjObj = reinterpret_cast<::gamecore::CameraControlBlock*>(targetObj);
    using namespace vu0;

    // External dependencies
    // Reloc at 0x401bd7b0: R_MIPS_26 truetarget=0x401bd940 (collisionCheckWithScaledAdjustment)

    uint32_t checkResult = CAM_get_ground_contact_obj(reinterpret_cast<std::uint8_t*>(&targetObjObj->camTarget));
    // 0x401bd6ac jal 0x40109170 [R_MIPS_26 sym_idx=3933 name='GAMEUTIL_is_boss_obj' sect=1]:
    // 0x401bd6a8 `daddu a0,v0` forwards CAM_get_ground_contact_obj's result, 0x401bd6b0
    // `addiu a1,zero,1` in the delay slot.
    const bool isBoss = ::gamecore::GAMEUTIL_is_boss_obj(static_cast<std::int32_t>(checkResult), 1);

    bool near = false;

    // 0x401bd6b4 `beq v0,s2` with s2 = 1 (0x401bd680) skips the VU0 block on a boss.
    if (!isBoss) {
        // VU0: compute vector difference
        vec4f pos1 = load(targetObjObj->targetVisibility.visibilityPos);
        vec4f pos2 = load(targetObjObj->targetVisibility.filterPos);
        vec4f diff = vsub(pos1, pos2);

        uint8_t stackDiff[16];
        store(stackDiff, diff);

        // Conditional second subtraction if checkMode[0] == 2
        if (*reinterpret_cast<const int32_t*>(checkMode) == 2) {
            vec4f offset = load(checkMode + 80);
            diff = vsub(diff, offset);
            store(stackDiff, diff);
        }

        // Stack buffers
        uint8_t stackVec[16];      // sp+0x10
        uint8_t stackYawPitch[8];  // sp+0x20 (2 floats)

        int32_t checkResult2 = ::manager::GAMEUTIL_check_and_get_normalize_vector(
            reinterpret_cast<float*>(stackVec), nullptr, reinterpret_cast<const float*>(stackDiff));

        if (checkResult2 == 1) {
            float* yawPtr = reinterpret_cast<float*>(stackYawPitch);
            float* pitchPtr = reinterpret_cast<float*>(stackYawPitch + 4);
            int32_t hasResult = ::manager::GAMEUTIL_get_yaw_pitch_by_direction(
                yawPtr, pitchPtr, reinterpret_cast<const float*>(stackVec));

            if (hasResult == 0) {
                *yawPtr = defaultYaw;
            }

            // Clamp pitch to +-85 degrees (1.48353 rad).
            float pitch = *pitchPtr;
            const float maxPitch = 0x1.7bc89cp+0f;   // 0x3FBDE44E
            const float minPitch = -0x1.7bc89cp+0f;  // 0xBFBDE44E

            if (pitch > maxPitch) {
                pitch = maxPitch;
            }
            if (pitch < minPitch) {
                pitch = minPitch;
            }
            *pitchPtr = pitch;

            float yaw = *yawPtr;
            ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(stackVec), yaw, pitch);

            // Store results to output
            vec4f resultVec = load(stackVec);
            store(reinterpret_cast<::gamecore::CameraTargetLostAngle*>(outputState)->lostDir, resultVec);
            reinterpret_cast<::gamecore::CameraTargetLostAngle*>(outputState)->yaw = yaw;
            reinterpret_cast<::gamecore::CameraTargetLostAngle*>(outputState)->pitch = pitch;

            near = true;
        }

        if (near) {
            // Call collision check with scaled adjustment
            int32_t dispatchResult =
                collisionCheckWithScaledAdjustment(outputState, targetObj, reinterpret_cast<uint8_t*>(arg3));

            if (dispatchResult == 1) {
                int32_t check2 =
                    ::gamecore::CAM_is_target_float(reinterpret_cast<const char*>(&targetObjObj->camTarget), -1);
                if (check2 != dispatchResult) {  // 0x401dbce8 bnel: the slot stores 1 when taken
                    reinterpret_cast<::gamecore::CameraTargetLostAngle*>(outputState)->attr = dispatchResult;
                } else {
                    reinterpret_cast<::gamecore::CameraTargetLostAngle*>(outputState)->attr = 2;
                }
                return;
            }
        }
    }

    // Default: mark as inactive
    reinterpret_cast<::gamecore::CameraTargetLostAngle*>(outputState)->attr = 0;
}

// Exact port of vectorSubtractAndDispatch (PREVIEW GAMECORE 0x401BD820)
// Name invented: not in the binary
// UPGRADED: mods -- vectorSubtractAndDispatch is hookable
// UNRECOVERABLE: defaultYaw's position.  The GPR and FP pools are independent on the R5900, so
// nothing in the disassembly orders it against a0..t0.  CHOICE: trailing, matching the callee
// normalizeAndClampDirectionYawPitch's own spelling; tie-breaker is that this function had no
// call site until now, so nothing else constrains it.
inline void vectorSubtractAndDispatch(uint8_t* dirOut, uint8_t* yawOut, uint8_t* pitchOut, const uint8_t* posA,
                                      const uint8_t* posB, float defaultYaw) {
    AOM_MOD_HOOK(vectorSubtractAndDispatch, dirOut, yawOut, pitchOut, posA, posB, defaultYaw);
    using namespace vu0;

    // VU0: compute vector difference
    vec4f vecA = load(posB);  // t0
    vec4f vecB = load(posA);  // a3
    vec4f diff = vsub(vecA, vecB);

    uint8_t stackDiff[16];
    store(stackDiff, diff);

    // 0x401BD838 tail call, a3 = sp (the difference) in its delay slot; f12 passes through.
    ::gamecore::normalizeAndClampDirectionYawPitch(dirOut, reinterpret_cast<float*>(yawOut),
                                                   reinterpret_cast<float*>(pitchOut),
                                                   reinterpret_cast<const float*>(stackDiff), defaultYaw);
}

// Exact port of copyObjPosDirToResult (PREVIEW GAMECORE 0x401BA730)
// Name invented: not in the binary
// UPGRADED: mods -- copyObjPosDirToResult is hookable
inline void copyObjPosDirToResult(uint8_t* dest, uint8_t* source) {
    AOM_MOD_HOOK(copyObjPosDirToResult, dest, source);
    using namespace vu0;

    using ::gamecore::CameraDistToLookAt;
    CameraDistToLookAt* const rewind =
        reinterpret_cast<CameraDistToLookAt*>(dest - offsetof(CameraDistToLookAt, rewindStatus));
    const ::gamecore::CameraData& cam = reinterpret_cast<::gamecore::CameraControlBlock*>(source)->camData[0];

    vec4f quad1 = load(cam.lookAt);
    vec4f quad2 = load(cam.direction);

    store(rewind->savedLookAt, quad1);
    store(rewind->savedDirection, quad2);

    rewind->visibleTime = 0.0f;
}

// Exact port of computeDistanceOrFallback (PREVIEW GAMECORE 0x401BA750)
// Name invented: not in the binary
// UPGRADED: mods -- computeDistanceOrFallback is hookable
inline float computeDistanceOrFallback(uint8_t* obj1, ::gamecore::CameraControlBlock* obj2, uint8_t* obj3,
                                       float deltaTime) {
    AOM_MOD_HOOK(computeDistanceOrFallback, obj1, obj2, obj3, deltaTime);
    using namespace vu0;

    const int result1 = ::get_cur_using_lws_anime_mode_base_class(static_cast<int>(reinterpret_cast<uintptr_t>(obj3)));
    int32_t status = is_reset_or_lws_movie_or_cutout_game_camera(reinterpret_cast<char*>(obj3));

    if (status == 1) {
        ::reset_time_interp_param_camera_dist_to_look_at(reinterpret_cast<::gamecore::CameraDistToLookAt*>(obj1));
    }

    float distance;

    if (result1 != 0) {
        uint8_t* lwsObj = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(result1));
        // VU0 path: compute distance between two positions
        vec4f pos1 = load(lwsObj + 560);  // offset 0x230
        vec4f pos2 = load(lwsObj + 576);  // offset 0x240
        vec4f diff = vsub(pos1, pos2);

        // Compute length using VU0 (vsub, vmul, dot sum, vsqrt)
        distance = length3(diff);
    } else {
        // Fallback path: manual calculation
        float val1 =
            reinterpret_cast<float&>(reinterpret_cast<::gamecore::CameraDistToLookAt*>(obj1)->interpElapsed);  // +0x74
        float val2 = val1 + deltaTime;
        reinterpret_cast<float&>(reinterpret_cast<::gamecore::CameraDistToLookAt*>(obj1)->interpElapsed) = val2;

        float val3 = reinterpret_cast<::gamecore::CameraDistToLookAt*>(obj1)->interpTime;  // +0x70 -> f14 (401ba7f4)
        float result2 = ::manager::GAMEUTIL_get_dist_ratio(val2, 0.0f, val3);

        float val4 = obj2->modeLocalParam[7];                                                    // +0x30
        float val5 = reinterpret_cast<::gamecore::CameraDistToLookAt*>(obj1)->interpTargetDist;  // +0x78
        distance = ::manager::GAMEUTIL_get_interp_value(val4, val5, result2);
    }

    return distance;
}

inline float get_mode_common_data_filter_base_dist_to_look_at(const int* obj);
// Exact port of collisionCheckWithScaledAdjustment (RETAIL GAMECORE 0x401DBE58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BD940 -- visibility +0x520, CAM target +0x23C
// UPGRADED: mods -- collisionCheckWithScaledAdjustment is hookable
inline int32_t collisionCheckWithScaledAdjustment(uint8_t* obj, uint8_t* obj2, uint8_t* obj3) {
    AOM_MOD_HOOK(collisionCheckWithScaledAdjustment, obj, obj2, obj3);
    ::gamecore::CameraControlBlock* const obj2Obj = reinterpret_cast<::gamecore::CameraControlBlock*>(obj2);
    using namespace vu0;

    vec4f direction = load(reinterpret_cast<::gamecore::CameraTargetLostAngle*>(obj)->lostDir);
    vec4f offset = load(obj2Obj->targetVisibility.visibilityPos);

    // Get negated distance scale
    float distScale = get_mode_common_data_filter_base_dist_to_look_at(reinterpret_cast<const int*>(obj2));
    distScale = -distScale;

    // Scale direction by negated distance
    vec4f scaledDir;
    scaledDir.x = direction.x * distScale;
    scaledDir.y = direction.y * distScale;
    scaledDir.z = direction.z * distScale;
    scaledDir.w = direction.w;  // w unchanged

    // Add offset to scaledDir to get end position
    vec4f endPos;
    endPos.x = offset.x + scaledDir.x;
    endPos.y = offset.y + scaledDir.y;
    endPos.z = offset.z + scaledDir.z;
    endPos.w = offset.w;

    // Get camera data (jal 0x401c26a8 = global-scope CAM_get_target_riding_obj(void*) -> uint32_t)
    uint32_t cameraData = CAM_get_target_riding_obj(reinterpret_cast<std::uint8_t*>(&obj2Obj->camTarget));

    // sp+0 is a 48-byte collision-dynamics record (the next local is sp+48); only its first
    // quad, the hit point, is read back.
    alignas(16) uint8_t resultBuf[48];

    int32_t collisionStatus = ::gamecore::CAM_act_ray_check_for_camera(
        resultBuf, &offset, &endPos, obj3, false, reinterpret_cast<void*>(static_cast<uintptr_t>(cameraData)));

    if (collisionStatus == 1) {
        // Disasm-confirmed (0x401bd9d8..e4): the "clear" (no-hit) return path stores endPos,
        // not the dynamicsOut buffer ("result") -- ConvertFromCollisionPointToDynamics only
        // ever writes into "result" on the HIT path below.
        store(reinterpret_cast<::gamecore::CameraTargetLostAngle*>(obj)->lostPos, endPos);
        return 1;
    }

    // No collision - check distance threshold
    const vec4f result = load(resultBuf);
    vec4f diff = vsub(offset, result);

    // Compute distance squared
    vec4f diffSquared = vmul(diff, diff);
    diffSquared.x = diffSquared.x + diffSquared.y;  // vaddbc.x.y
    diffSquared.x = diffSquared.x + diffSquared.z;  // vaddbc.x.z
    float distSq = diffSquared.x;

    const float minDistSqThreshold = 0x1.a36e2c0000000p-12;  // 0x39d1b716
    const float adjustScale = 0.01f;                         // 0x3c23d70a

    if (distSq <= minDistSqThreshold) {
        // Distance too small, no adjustment
        return 0;
    }

    // Distance above threshold - apply scaled adjustment
    vec4f adjustment;
    adjustment.x = direction.x * adjustScale;
    adjustment.y = direction.y * adjustScale;
    adjustment.z = direction.z * adjustScale;
    adjustment.w = direction.w;

    vec4f adjustedPos;
    adjustedPos.x = result.x + adjustment.x;
    adjustedPos.y = result.y + adjustment.y;
    adjustedPos.z = result.z + adjustment.z;
    adjustedPos.w = result.w;

    store(reinterpret_cast<::gamecore::CameraTargetLostAngle*>(obj)->lostPos, adjustedPos);
    return 1;
}

namespace gamecore {
bool acted_camera_warp(int32_t state);
}

// Exact port of checkProximityWithTimeAccumulation (RETAIL GAMECORE 0x401D8150)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BA630 -- visibility +0x520, final-update flag +0x1838, CAM target +0x23C
// UPGRADED: mods -- checkProximityWithTimeAccumulation is hookable
inline int32_t checkProximityWithTimeAccumulation(uint8_t* playerObj, ::gamecore::CameraControlBlock* targetObj,
                                                  float deltaTime) {
    AOM_MOD_HOOK(checkProximityWithTimeAccumulation, playerObj, targetObj, deltaTime);
    using namespace vu0;
    ::gamecore::CameraDistToLookAt* const rewind = reinterpret_cast<::gamecore::CameraDistToLookAt*>(
        playerObj - offsetof(::gamecore::CameraDistToLookAt, rewindStatus));

    bool visible =
        ::gamecore::CAM_is_visible_now_target_visibility(reinterpret_cast<const char*>(&targetObj->targetVisibility));

    int32_t flag = targetObj->collisionWarped;
    bool warped = ::gamecore::acted_camera_warp(flag);

    // Disasm-confirmed (0x401ba66c beql v0,v1,0x401ba714, v1=1): when acted_camera_warp(flag)==1
    // the function returns 1 immediately, not 0.
    if (warped) {
        return 1;
    }

    // 0x401d8194 bnel s2,1: any state other than 1 resets the accumulated time.
    if (visible) {
        rewind->visibleTime += deltaTime;
    } else {
        rewind->visibleTime = 0.0f;
    }

    float accumulatedTime = rewind->visibleTime;

    const float timeThreshold = 0x1.9999980000000p-3;  // 0x3e4ccccc
    if (timeThreshold <= accumulatedTime) {            // 0x401d81b8 c.ole.s; bc1t returns 1
        return 1;
    }
    if (!visible) {  // 0x401d81c4 bnel s2,1
        return 0;
    }

    uint32_t posData = CAM_get_target_obj(reinterpret_cast<std::uint8_t*>(&targetObj->camTarget));
    float scalarValue =
        ::gamecore::GAMEUTIL_get_object_move_noise(reinterpret_cast<const void*>(static_cast<uintptr_t>(posData)));

    // Compute squared threshold
    float threshold = scalarValue * scalarValue;

    // VU0: compute vector difference
    vec4f playerPos = load(rewind->savedLookAt);
    vec4f targetPos = load(targetObj->camData[0].position);         // +0x60
    vec4f diff = vmove_xyz(playerPos, vsub(playerPos, targetPos));  // vsub.xyz: w stays the player's

    // Store difference to stack for transform
    uint8_t stackVec[16];
    store(stackVec, diff);

    ::kernel::iosGetExceptAxisVector(reinterpret_cast<float*>(stackVec), reinterpret_cast<const float*>(stackVec),
                                     rewind->savedDirection);

    // Load transformed vector
    vec4f transformedDiff = load(stackVec);

    // Compute distance squared using VU0
    vec4f diffSq = vmul(transformedDiff, transformedDiff);
    diffSq.x = diffSq.x + diffSq.y;  // vaddbc.x.y
    diffSq.x = diffSq.x + diffSq.z;  // vaddbc.x.z
    float distSq = diffSq.x;

    return (threshold <= distSq) ? 1 : 0;  // 0x401d8220 c.ole.s f20,f0
}

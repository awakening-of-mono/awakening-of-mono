#pragma once

#include "game_camera_struct.h"
#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "cameraman_struct.h"
#include "camera_lws_boot_target.h"   // cameraLwsBootTarget
#include "camera_direction_adjust.h"  // adjustCameraDirectionByState
#include "camera_control_block_struct.h"

namespace manager {
inline float GAMEUTIL_get_spring_damp_offset(float springK, float target, float deadzone, float current, float velocity,
                                             float velScale, float maxSpeed, float epsilon, float timeScale);
}

namespace gamecore {
inline void CAM_doit_target_offset(::gamecore::CameraTargetOffset* work, uint8_t* targetGeom, uint8_t* gameCam,
                                   uint8_t* extraData, float angleParam);
}

inline int32_t CAM_doit_follow_rot(float deltaTime, ::gamecore::CameraFollowRot* followRot,
                                   ::gamecore::CameraControlBlock* controlBlock, ::gamecore::GameCamera* gameCamera);

// Exact port of updateCameraInterpolation (RETAIL GAMECORE 0x401E7088)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C8788 -- retail offsets; CAM_doit_follow_rot's result replaces CAM_act_follow_rot
// UPGRADED: mods -- updateCameraInterpolation is hookable
inline void updateCameraInterpolation(void* cameraWork, ::gamecore::GameCamera* gameCam, uint8_t* targetWork) {
    AOM_MOD_HOOK(updateCameraInterpolation, cameraWork, gameCam, targetWork);
    ::gamecore::CameraControlBlock* const cameraWorkObj = reinterpret_cast<::gamecore::CameraControlBlock*>(cameraWork);
    using namespace vu0;

    ::gamecore::CameraControlBlock* camWork = cameraWorkObj;
    ::gamecore::GameCamera* const s1Obj = gameCam;
    bool positionMoved = false;  // sp+0xA4

    alignas(16) float targetPos[4];
    std::memcpy(targetPos, camWork->baseLookAt.lookAt, 16);

    const int32_t state = s1Obj->curMode;
    bool useDirectPos = (state == ::gamecore::kGameCameraModeReset || state == ::gamecore::kGameCameraModeLwsMovie);
    if (!useDirectPos) {
        useDirectPos = ::act_camera_cutout_game_camera_param_manager(
                           static_cast<int32_t>(reinterpret_cast<uintptr_t>(&s1Obj->paramManager)),
                           static_cast<int32_t>(reinterpret_cast<uintptr_t>(gameCam))) == 1;
    }

    if (useDirectPos) {
        if (s1Obj->curMode == ::gamecore::kGameCameraModeLwsMovie) {
            std::memcpy(targetPos, gameCam->lwsMovie.curBaseData.lookAtPosi, 16);
        }
        std::memcpy(camWork->smoothLookAt, targetPos, 16);
    } else {
        alignas(16) float curPos[4];  // sp+0x50
        std::memcpy(curPos, camWork->camData[1].direction, 16);

        alignas(16) float axisX[4];  // sp+0x30
        alignas(16) float axisY[4];  // sp+0x40
        ::gamecore::CAM_get_camera_space_axisXY(axisX, axisY, curPos, camWork->rollSpring.value);

        // Every dot product is three lanes: `vmul.xyz` then the .x/.y/.z accumulates.
        const vec4f lookAtVel = load(camWork->baseLookAt.lookAtVelocity);
        const vec4f axisXVal = load(axisX);
        const vec4f axisYVal = load(axisY);
        const vec4f curPosVec = load(curPos);
        const float dotX = lookAtVel.x * axisXVal.x + lookAtVel.y * axisXVal.y + lookAtVel.z * axisXVal.z;
        const float dotY = lookAtVel.x * axisYVal.x + lookAtVel.y * axisYVal.y + lookAtVel.z * axisYVal.z;
        const float dotPos = lookAtVel.x * curPosVec.x + lookAtVel.y * curPosVec.y + lookAtVel.z * curPosVec.z;

        vec4f deltaVec = load(targetPos);
        {
            const vec4f stored = load(camWork->smoothLookAt);
            deltaVec.x -= stored.x;
            deltaVec.y -= stored.y;
            deltaVec.z -= stored.z;
        }
        const float projX = deltaVec.x * axisXVal.x + deltaVec.y * axisXVal.y + deltaVec.z * axisXVal.z;
        const float projY = deltaVec.x * axisYVal.x + deltaVec.y * axisYVal.y + deltaVec.z * axisYVal.z;
        const float projPos = deltaVec.x * curPosVec.x + deltaVec.y * curPosVec.y + deltaVec.z * curPosVec.z;

        const float* const frameDelta = &cameraFrameDelta();
        const float springEpsilon = 0.00099999993f;  // 0x3A83126E, NOT 0.001f (0x3A83126F)

        alignas(16) float smoothVals[4] = {};  // sp+0x70
        smoothVals[0] = ::manager::GAMEUTIL_get_spring_damp_offset(camWork->lookAtSpring.spring[1].value[0], projX,
                                                                   camWork->lookAtSpring.spring[0].value[0], 0, 0, dotX,
                                                                   -1.0f, springEpsilon, *frameDelta);
        smoothVals[1] = ::manager::GAMEUTIL_get_spring_damp_offset(camWork->lookAtSpring.spring[1].value[1], projY,
                                                                   camWork->lookAtSpring.spring[0].value[1], 0, 0, dotY,
                                                                   -1.0f, springEpsilon, *frameDelta);
        smoothVals[2] = ::manager::GAMEUTIL_get_spring_damp_offset(camWork->lookAtSpring.spring[1].value[2], projPos,
                                                                   camWork->lookAtSpring.spring[0].value[2], 0, 0,
                                                                   dotPos, -1.0f, springEpsilon, *frameDelta);

        if (::is_leave_camera_dist_to_look_at(static_cast<const int32_t*>(cameraWork)) == 1) {
            camWork->camData[1].distance += smoothVals[2];
        }

        (void)::manager::GAMEUTIL_get_offset_position_by_option_space(&camWork->smoothLookAt[0],
                                                                      &camWork->smoothLookAt[0], smoothVals,
                                                                      static_cast<int32_t>(1), axisX, axisY, curPos);
    }

    {
        const vec4f camPos = load(camWork->smoothLookAt);
        const vec4f lookAt = load(camWork->camData[1].position);
        const vec4f diff = vsub(camPos, lookAt);
        const vec4f distSq = vmul(diff, diff);
        const float sumSq = ::vu0::ps2_fadd(::vu0::ps2_fadd(distSq.x, distSq.y), distSq.z);
        camWork->smoothLookAtDist = ::vu0::vsqrt(sumSq);
    }

    ::gamecore::CAM_doit_target_offset(&camWork->targetOffset, reinterpret_cast<uint8_t*>(cameraWork),
                                       reinterpret_cast<uint8_t*>(gameCam), targetWork, cameraFrameDelta());

    alignas(16) float offsetPos[4];  // sp+0x20
    {
        vec4f combined = load(camWork->smoothLookAt);  // vadd.xyz: w stays +0x101C
        const vec4f offset = load(camWork->targetOffset.totalOffset);
        combined.x += offset.x;
        combined.y += offset.y;
        combined.z += offset.z;
        store(offsetPos, combined);
    }

    float* const b0Ptr = &camWork->camData[1].lookAt[0];
    if (::manager::GAMEUTIL_is_diff_nearly_equal_zero3D(0.00099999993f, b0Ptr, offsetPos) == 0) {
        positionMoved = true;
        std::memcpy(b0Ptr, offsetPos, 16);
    }

    const int32_t followMoved = CAM_doit_follow_rot(cameraFrameDelta(), &camWork->followRot, camWork, s1Obj);
    if (followMoved == 1 || positionMoved) {
        ::gamecore::CAM_get_camera_position_by_look_at(camWork->camData[1].distance, &camWork->camData[1].position[0],
                                                       &camWork->camData[1].direction[0], b0Ptr);
    }
}

inline void resetCameraCollisionWork(::gamecore::CameraControlBlock* controlBlock);  // 0x401CF558  a0
inline void doit_camera_target_lost_angle(int32_t* lostAngle, char* camTarget, char* gameCam, char* targetWork);
inline void doit_camera_target_approach(float deltaTime, char* targetApproach, int32_t* camTarget, char* gameCam,
                                        char* targetWork);
// 0x401BCC78  a0..a3 + f12; same file :47, GLOBAL
inline void doit_camera_default_angle(float deltaTime, ::gamecore::CameraDefaultAngle* defaultAngle,
                                      int32_t* controlBlock, char* gameCam, char* targetWork);
inline void CAM_doit_obstacle_avoid_cntrl(float deltaTime, int32_t* avoidWork, int32_t camWork, char* gameCam);
namespace gamecore {
inline void CAM_doit_base_look_at(float deltaTime, void* baseLookAt, ::gamecore::CameraControlBlock* cameraWork,
                                  char* gameCam, void* camObjPtr);
}
inline void doit_camera_dist_to_look_at(float deltaTime, ::gamecore::CameraDistToLookAt* distLookAt, int32_t* camTarget,
                                        char* gameCam, char* targetWork);
namespace gamecore {
inline void CAM_doit_look_at_spring(void* springCtx, int32_t* lookAtWork, char* gameCam, float springK);
inline void copyCameraPositionData(void* controlBlockAddr, void* gameCamera, void* unreadTargetWork);
inline void applyDebugCameraVelocity(::gamecore::CameraControlBlock* camWork);
inline void CAM_set_param_view_cut_avoid_cntrl(float angle, float dist, char* viewCutWork);
inline void CAM_reset_view_cut_avoid_cntrl(int32_t* viewCutCntrl, int32_t initMode);
inline void CAM_doit_view_cut_avoid_cntrl(float deltaTime, int32_t* viewCutWork,
                                          ::gamecore::CameraControlBlock* cameraWork, int32_t* camParams);
}  // namespace gamecore
// ---------------------------------------------------------------------------

// Exact port of doit_game_camera_controller_chain (RETAIL GAMECORE 0x401E6EA8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C85A8 -- retail control block and game camera offsets
// UPGRADED: mods -- doit_game_camera_controller_chain is hookable
// UNRECOVERABLE: PS2 EABI draws the GPR and FP argument registers from independent pools, so
//   the position of a float relative to the GPRs in each C signature is a choice, not a
//   derivation.  This body takes NO float itself (its f12 uses are all loads from the
//   0x4022E3C0 global), so the choice only affects the call sites, and every one of them
//   adopts the order its already-existing callee declaration fixed.
inline void doit_game_camera_controller_chain(void* cameraWork, void* gameCamera, void* targetWork) {
    AOM_MOD_HOOK(doit_game_camera_controller_chain, cameraWork, gameCamera, targetWork);
    char* camWork = reinterpret_cast<char*>(cameraWork);
    ::gamecore::CameraControlBlock* const camWorkObj = reinterpret_cast<::gamecore::CameraControlBlock*>(camWork);
    char* gameCam = reinterpret_cast<char*>(gameCamera);
    ::gamecore::GameCamera* const gameCamObj = reinterpret_cast<::gamecore::GameCamera*>(gameCam);
    ::gamecore::GameCamera* const gc = gameCamObj;
    char* targetWk = reinterpret_cast<char*>(targetWork);
    char* viewCut = reinterpret_cast<char*>(camWorkObj->viewCutAvoidCntrl);

    const float* const frameDelta = &cameraFrameDelta();

    resetCameraCollisionWork(camWorkObj);

    doit_camera_target_lost_angle(reinterpret_cast<int32_t*>(&camWorkObj->targetLostAngle), camWork, gameCam, targetWk);
    doit_camera_target_approach(*frameDelta, reinterpret_cast<char*>(camWorkObj->targetApproach),
                                reinterpret_cast<int32_t*>(camWork), gameCam, targetWk);
    ::gamecore::CAM_doit_base_look_at(*frameDelta, reinterpret_cast<char*>(&camWorkObj->baseLookAt), camWorkObj,
                                      gameCam, targetWk);
    ::doit_camera_dist_to_look_at(*frameDelta, &camWorkObj->distToLookAt, reinterpret_cast<int32_t*>(camWork), gameCam,
                                  targetWk);
    ::gamecore::CAM_doit_look_at_spring(reinterpret_cast<char*>(&camWorkObj->lookAtSpring),
                                        reinterpret_cast<int32_t*>(camWork), gameCam, *frameDelta);
    // `int32_t camWork` in this callee's declaration is the PS2-width (4-byte) pointer the
    // binary passes in a1; the narrowing cast is explicit so the truncation is visible.
    CAM_doit_obstacle_avoid_cntrl(*frameDelta, reinterpret_cast<int32_t*>(&camWorkObj->obstacleAvoidCntrl),
                                  static_cast<int32_t>(reinterpret_cast<uintptr_t>(camWork)), gameCam);
    doit_camera_default_angle(*frameDelta, &camWorkObj->defaultAngle, reinterpret_cast<int32_t*>(camWork), gameCam,
                              targetWk);

    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(&camWorkObj->defaultDir[0]),
                                                   camWorkObj->defaultAngle.interpYaw,
                                                   camWorkObj->defaultAngle.interpPitch);

    camWorkObj->defaultYaw = camWorkObj->defaultAngle.interpYaw;
    camWorkObj->defaultPitch = camWorkObj->defaultAngle.interpPitch;
    camWorkObj->pitchMoving = 0;
    camWorkObj->yawMoving = 0;

    ::gamecore::copyCameraPositionData(camWork, gameCam, targetWk);
    updateCameraInterpolation(camWork, gc, reinterpret_cast<uint8_t*>(targetWk));
    ::gamecore::applyDebugCameraVelocity(camWorkObj);

    const int32_t mode = gc->curMode;
    // The delay slot of the `beq`, so this load happens on BOTH paths.
    const ::gamecore::SCameraNormalModeParam* const viewCutParams =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraNormalModeParam>(
            static_cast<std::uint32_t>(gc->ctrl2C44.modeParam));

    if (mode >= ::gamecore::kGameCameraModeLwsFixedPoint || mode <= ::gamecore::kGameCameraModeReset) {
        ::gamecore::CAM_reset_view_cut_avoid_cntrl(reinterpret_cast<int32_t*>(viewCut), 0);
        return;
    }

    if (mode == ::gamecore::kGameCameraModeNormal) {
        ::gamecore::CAM_set_param_view_cut_avoid_cntrl(viewCutParams->viewCutYawInterpStart,
                                                       viewCutParams->viewCutPitchInterpStart, viewCut);
    } else {
        ::gamecore::CAM_set_param_view_cut_avoid_cntrl(0.0f, 0.0f, viewCut);
    }

    ::gamecore::CAM_doit_view_cut_avoid_cntrl(*frameDelta, reinterpret_cast<int32_t*>(viewCut), camWorkObj,
                                              reinterpret_cast<int32_t*>(&gc->ctrl2C44));
}

#pragma once
#include "game_camera_struct.h"
#include "cameraman_struct.h"
#include "camera_control_block_struct.h"

namespace gamecore {
// Exact port of updateCameraTargetAngles (RETAIL GAMECORE 0x401D6D88)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B9258 -- common-param fields +0xA8..+0xD0; deg->rad by 0x3C8EFA35
// UPGRADED: mods -- updateCameraTargetAngles is hookable
// UNRECOVERABLE: `deltaTime` is the f12 argument, and PS2 EABI draws GPR and FP argument registers
// from independent pools, so its ordinal position among the five GPR parameters cannot be recovered from
// the disassembly. CHOICE: 2nd, right after defaultAngleAddr. Tie-breaker: it is the position already
// standing, and the sole caller (doit_camera_default_angle) agrees with it.
// ARITY: the prologue copies a0..a3 and t0 only, plus f12 -- five GPR arguments. `defaultAngleAddr` is a
// uintptr_t: every use of it is a struct base.
inline void updateCameraTargetAngles(uintptr_t defaultAngleAddr, float deltaTime, uintptr_t controlBlockAddr,
                                     uintptr_t gameCamAddr, uintptr_t targetWork, uintptr_t resetMode) {
    AOM_MOD_HOOK(updateCameraTargetAngles, defaultAngleAddr, deltaTime, controlBlockAddr, gameCamAddr, targetWork,
                 resetMode);
    ::gamecore::CameraDefaultAngle* const defaultAngle =
        reinterpret_cast<::gamecore::CameraDefaultAngle*>(defaultAngleAddr);
    ::gamecore::StatusManager* const statusMgr = &defaultAngle->status00;
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockAddr);
    constexpr float kDegToRad = 0.017453292f;  // 0x3C8EFA35
    uint8_t stack70[16];
    float stack60;
    float stack5c;
    float stack58 = 0.0f;
    float stack54 = 0.0f;
    char status = 0;
    ::gamecore::cameraDirectionBlend(stack70, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(defaultAngleAddr)),
                                     reinterpret_cast<uint8_t*>(controlBlockAddr));
    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&stack60, &stack5c, reinterpret_cast<const float*>(stack70));
    ::gamecore::SCameraModeCommonParam* cfg = controlBlock->commonParam.get();
    if (cfg->baseDirectionYawOnly == 1) {
        stack5c = 0.0f;
    }
    updateCameraLostStatus(&stack58, &stack54, defaultAngleAddr, controlBlockAddr, gameCamAddr);
    float yaw = ::manager::GAMEUTIL_increase_yaw(stack60, stack58, nullptr);
    defaultAngle->aimYaw = yaw;
    cfg = controlBlock->commonParam.get();
    float pitch = ::manager::GAMEUTIL_increase_pitch_limit_clip(stack5c, stack54, cfg->targetPitchMaxUp * kDegToRad,
                                                                cfg->targetPitchMaxDown * kDegToRad, nullptr, 0);
    defaultAngle->aimPitch = pitch;
    pitch = ::gamecore::get_upper_limit_clip_default_pitch_camera_target_approach(
        pitch, reinterpret_cast<void*>(controlBlock->targetApproach));
    defaultAngle->aimPitch = pitch;
    updateCameraTargetVisibleAngle(reinterpret_cast<char*>(static_cast<uintptr_t>(defaultAngleAddr)),
                                   reinterpret_cast<char*>(controlBlockAddr), reinterpret_cast<char*>(gameCamAddr),
                                   reinterpret_cast<char*>(targetWork), defaultAngle->aimYaw, pitch, deltaTime,
                                   static_cast<int32_t>(resetMode));
    cfg = controlBlock->commonParam.get();
    if (cfg->targetLostAngleEnable == 1) {
        float* const yawF = &defaultAngle->aimYaw;
        float* const pitchF = &defaultAngle->aimPitch;
        uintptr_t lost = static_cast<uintptr_t>(::gamecore::get_yaw_pitch_camera_target_lost_angle(
            yawF, pitchF, &controlBlock->targetLostAngle, controlBlock, *yawF, *pitchF));
        if (lost == 1) {
            status = ::gamecore::kCameraDefaultAttrLostAngle;
        } else if (defaultAngle->visibleRayStatus != 1) {
            uintptr_t visible = static_cast<uintptr_t>(is_must_reach_normal_default_angle(controlBlock));
            if (visible == 1) {
                status = ::gamecore::kCameraDefaultAttrVisibleAngle;
                // The callee stores yaw/pitch with `swc1` and reads them with `mov.s`: floats on both sides.
                if (static_cast<uintptr_t>(
                        ::gamecore::begin_and_update_get_yaw_pitch_camera_target_visible_angle_manager(
                            *yawF, *pitchF, yawF, pitchF, reinterpret_cast<uint8_t*>(&defaultAngle->visibleAngleMgr),
                            reinterpret_cast<uint8_t*>(controlBlockAddr))) != visible) {
                    status = ::gamecore::kCameraDefaultAttrBlocked;
                }
            } else {
                status = ::gamecore::kCameraDefaultAttrBlocked;
            }
        }
    } else {
        status = defaultAngle->visibleRayStatus != 1;
    }
    if (status != ::gamecore::kCameraDefaultAttrVisibleAngle) {
        ::gamecore::end_get_yaw_pitch_camera_target_visible_angle_manager(
            reinterpret_cast<char*>(&defaultAngle->visibleAngleMgr));
    }
    ::gamecore::GAMEUTIL_doit_status_manager(deltaTime, *statusMgr, static_cast<int32_t>(status), 0);
}
}  // namespace gamecore

// Exact port of updateCameraLostStatus (RETAIL GAMECORE 0x401D77C0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B9C70 -- retail control block and records; deg->rad by 0x3C8EFA35
// UPGRADED: mods -- updateCameraLostStatus is hookable
inline void updateCameraLostStatus(float* outYawOfs, float* outPitchOfs, uintptr_t defaultAngleAddr,
                                   uintptr_t controlBlockAddr, uintptr_t gameCamAddr) {
    AOM_MOD_HOOK(updateCameraLostStatus, outYawOfs, outPitchOfs, defaultAngleAddr, controlBlockAddr, gameCamAddr);
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockAddr);
    constexpr float kDegToRad = 0.017453292f;  // 0x3C8EFA35
    *outPitchOfs = 0.0f;
    *outYawOfs = 0.0f;
    float pitch = CAM_get_interp_slope_pitch_ofst(reinterpret_cast<const char*>(
        &reinterpret_cast<::gamecore::CameraDefaultAngle*>(defaultAngleAddr)->slopeCntrl));
    *outPitchOfs = *outPitchOfs + pitch;
    int32_t needAvoid = ::gamecore::CAM_is_need_obstacle_avoid_ofst(reinterpret_cast<void*>(gameCamAddr));
    if (needAvoid == 1) {
        const uintptr_t rec1e0 = reinterpret_cast<::gamecore::GameCamera*>(gameCamAddr)->ctrl2C44.modeParam;
        const float limit =
            reinterpret_cast<const ::gamecore::SCameraNormalModeParam*>(rec1e0)->obstacleAvoidPitchDeg * kDegToRad;
        *outPitchOfs = *outPitchOfs + controlBlock->obstacleAvoidCntrl.height * limit;
    }
    ::gamecore::SCameraModeCommonParam* cfg = controlBlock->commonParam.get();
    *outYawOfs = *outYawOfs + cfg->yawOffset * kDegToRad;
    cfg = controlBlock->commonParam.get();
    *outPitchOfs = *outPitchOfs + cfg->pitchOffset * kDegToRad;
}

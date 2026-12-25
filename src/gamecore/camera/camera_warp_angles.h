#pragma once
#include "lws_anime_mode_base_struct.h"
#include "camera_yaw_pitch_tracking_block_struct.h"

#include <cmath>
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/math/vu0_intrinsics.h"   // lqc2/sqc2/vsub.xyz/vsqrt/vmulbc blocks
#include "cam_target_accessors.h"               // ::CAM_get_target_obj (0x401c26a0), global scope by design
#include "../nico/yaw_pitch_cntrl.h"            // ::begin_nico_yaw_pitch_cntrl / YawPitchCntrl
#include "camera_options_backend.h"
#include "cameraman_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "game_camera_struct.h"

namespace gamecore {
extern void set_yaw_pitch_input_border_parameter_nico_yaw_pitch_cntrl(float left, float right, float down, float up,
                                                                      YawPitchCntrl* controller);
}
namespace gamecore {
extern void set_offset_yaw_parameter_nico_yaw_pitch_cntrl(float a, float b, float c, float d, float e, float f, float g,
                                                          float h, YawPitchCntrl* controller, float i);
extern void set_offset_pitch_parameter_nico_yaw_pitch_cntrl(float a, float b, float c, float d, float e, float f,
                                                            float g, float h, YawPitchCntrl* controller, float i);
}
namespace gamecore {
extern void set_base_yaw_parameter_nico_yaw_pitch_cntrl(float a, float b, float c, float d, float e, float f,
                                                        YawPitchCntrl* controller, std::uint32_t mode);
}
namespace gamecore {
extern void set_base_pitch_parameter_nico_yaw_pitch_cntrl(float a, float b, float c, float d, float e, float f,
                                                          YawPitchCntrl* controller, std::uint32_t mode);
}
namespace gamecore {
extern void set_max_min_pitch_parameter_nico_yaw_pitch_cntrl(float maxPitchDeg, float minPitchDeg,
                                                             YawPitchCntrl* controller);
}

namespace gamecore {
extern void CAM_set_all_camera_base_data(float scalar1, float scalar2, float scalar3, float* baseDataOut,
                                         const float* positionIn, const float* directionIn);
}
extern "C" std::int32_t GAMEUTIL_get_player_look_around_direction(void* out, std::uint64_t cam);

// Exact port of computeCameraWarpAngles (RETAIL GAMECORE 0x401E9218)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CB158 -- control-block right-stick +0xC/+0x10 and CAM target +0x23C; degrees scaled by 0x3C8EFA35
// UPGRADED: mods -- computeCameraWarpAngles is hookable
inline void computeCameraWarpAngles(::gamecore::LookAroundCameraModeCtrl* modeCtrl,
                                    ::gamecore::CameraControlBlock* controlBlock) {
    AOM_MOD_HOOK(computeCameraWarpAngles, modeCtrl, controlBlock);
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
    const ::gamecore::SCameraLookAroundModeParam* const config =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraLookAroundModeParam>(modeCtrl->modeParam);
    float yawRad = config->lookAroundYawSpeedDeg * kDegToRad;
    float pitchRad = config->lookAroundPitchSpeedDeg * kDegToRad;

    if (yawRad < 0.0f)
        yawRad = 0.0f;
    if (pitchRad < 0.0f)
        pitchRad = 0.0f;

    std::uint64_t cam =
        static_cast<std::uint64_t>(CAM_get_target_obj(reinterpret_cast<const void*>(&controlBlock->camTarget)));

    std::uint8_t dirBuf[16];
    std::int32_t res = GAMEUTIL_get_player_look_around_direction(dirBuf, cam);

    if (res == 1) {
        // sp+16 / sp+20: two float out slots above the 16-byte direction quad.
        float angleBuf;
        float pitchOut;
        res = ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&angleBuf, &pitchOut,
                                                             reinterpret_cast<const float*>(dirBuf));
        if (res == 1) {
            modeCtrl->lookAroundTarget[0] =
                ::manager::GAMEUTIL_increase_yaw(angleBuf, controlBlock->yawInput * yawRad, nullptr);
        } else {
            modeCtrl->lookAroundTarget[0] = modeCtrl->springA0.value[0];
        }
    } else {
        modeCtrl->lookAroundTarget[0] = modeCtrl->springA0.value[0];
    }

    // Stored as a FLOAT into modeCtrl+0xE4, like the yaw slot at +0xE0.
    modeCtrl->lookAroundTarget[1] = ::manager::GAMEUTIL_increase_pitch(
        0.0f, controlBlock->pitchInput * pitchRad, config->lookAroundPitchMaxDeg * kDegToRad,
        config->lookAroundPitchMinDeg * kDegToRad, nullptr, 0);

    ::manager::set_param_double_spring_interp_common(config->springKA, config->springMaxSpeedADeg * kDegToRad,
                                                     config->springKB, -1.0f,
                                                     reinterpret_cast<float*>(&modeCtrl->springA0));

    ::doit_double_spring_interp_cntrl3D(reinterpret_cast<std::uint8_t*>(&modeCtrl->springA0),
                                        reinterpret_cast<std::uint8_t*>(modeCtrl->lookAroundTarget), 0,
                                        cameraFrameDelta());
}

extern void updateCameraYawPitchTracking(void* controlBlockRaw, void* aimTrackWork, void* trackingBlock,
                                         void* cameraman);  // 0x401ca540

// Exact port of updateCameraYawPitchFromConfigBlock (RETAIL GAMECORE 0x401E9080)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CAF70 -- degrees scaled by 0x3C8EFA35 instead of *pi/180
// UPGRADED: mods -- updateCameraYawPitchFromConfigBlock is hookable
inline void updateCameraYawPitchFromConfigBlock(::gamecore::CameraControlBlock* controlBlock,
                                                ::gamecore::LookAroundCameraModeCtrl* modeCtrl, void* cameraman) {
    AOM_MOD_HOOK(updateCameraYawPitchFromConfigBlock, controlBlock, modeCtrl, cameraman);
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
    computeCameraWarpAngles(modeCtrl, controlBlock);

    const float yaw = modeCtrl->springA0.value[0];    // 208
    const float pitch = modeCtrl->springA0.value[1];  // 212

    alignas(16) std::uint8_t dir[16];  // sp+144, the lq source
    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(dir), yaw, pitch);

    // The by-pointer parameter block at sp+0..sp+0x88 (0x8C bytes).
    alignas(16)::gamecore::CameraYawPitchTrackingBlock blk;
    ::vu0::store(blk.direction, ::vu0::load(dir));
    blk.yaw = yaw;
    blk.pitch = pitch;
    blk.yawStartFlag = 1;
    blk.pitchStartFlag = 1;

    const ::gamecore::SCameraLookAroundModeParam* const cfg =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraLookAroundModeParam>(modeCtrl->modeParam);

    // Straight copies, then three degree->radian groups.  The source offsets are NOT contiguous
    // with the destination: cfg+0x4C and cfg+0x7C..0x84 are never read, so the deltas change
    // twice (dst = src+4 up to src 0x48, dst = src for 0x50..0x78, dst = src-12 for 0x88/0x8C).
    blk.regionHoldTime = cfg->regionHoldTime;
    blk.yawOuterWidth = (cfg->yawOuterWidthDeg) * kDegToRad;
    blk.yawInnerWidth = (cfg->yawInnerWidthDeg) * kDegToRad;
    blk.yawRegionWidth = (cfg->yawRegionWidthDeg) * kDegToRad;
    blk.yawRateFar0 = cfg->yawRateFar0;
    blk.yawRateNear0 = cfg->yawRateNear0;
    blk.yawBlendRange0 = cfg->yawBlendRange0;
    blk.yawBlendExp0 = cfg->yawBlendExp0;
    blk.yawRateFar1 = cfg->yawRateFar1;
    blk.yawRateNear1 = cfg->yawRateNear1;
    blk.yawBlendRange1 = cfg->yawBlendRange1;
    blk.yawBlendExp1 = cfg->yawBlendExp1;
    blk.pitchOuterWidth = (cfg->pitchOuterWidthDeg) * kDegToRad;
    blk.pitchInnerWidth = (cfg->pitchInnerWidthDeg) * kDegToRad;
    blk.pitchRegionSize = (cfg->pitchRegionSizeDeg) * kDegToRad;
    blk.pitchRateFar0 = cfg->pitchRateFar0;
    blk.pitchRateNear0 = cfg->pitchRateNear0;
    blk.pitchBlendRange0 = cfg->pitchBlendRange0;
    blk.pitchBlendExp0 = cfg->pitchBlendExp0;
    blk.pitchRateFar1 = cfg->pitchRateFar1;
    blk.pitchRateNear1 = cfg->pitchRateNear1;
    blk.pitchBlendRange1 = cfg->pitchBlendRange1;
    blk.pitchBlendExp1 = cfg->pitchBlendExp1;
    blk.warpDistThresh = cfg->warpDistThresh;
    blk.warpAngleThresh = cfg->warpAngleThresh;
    blk.yawMoving = 0;
    blk.pitchMoving = 0;

    updateCameraYawPitchTracking(controlBlock, modeCtrl->rec04, &blk, cameraman);
}

// Exact port of initYawPitchControllerFromConfig (RETAIL GAMECORE 0x401E99A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CBA98 -- control-block warp cntrl +0x1800 -> +0x1840
// UPGRADED: mods -- initYawPitchControllerFromConfig is hookable
//   Loads yaw/pitch controller parameters from the data block referenced by
//   modeCtrl[0], begins the controller from camera yaw/pitch at +0xd0/+0xd4,
//   then initializes the warp controller.
inline void initYawPitchControllerFromConfig(::gamecore::CameraControlBlock* controlBlock,
                                             ::gamecore::FreeCameraModeCtrl* modeCtrl) {
    AOM_MOD_HOOK(initYawPitchControllerFromConfig, controlBlock, modeCtrl);
    const ::gamecore::SCameraFreeModeParam* const config =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraFreeModeParam>(modeCtrl->modeParam);
    ::gamecore::YawPitchCntrl* controller = &modeCtrl->yawPitch04;

    float yaw = controlBlock->camData[1].yaw;
    float pitch = controlBlock->camData[1].pitch;

    // Each config word feeds two FP slots (0x401CBADC, 0x401CBAE8).
    gamecore::set_yaw_pitch_input_border_parameter_nico_yaw_pitch_cntrl(
        config->inputBorderYaw, config->inputBorderYaw, config->inputBorderPitch, config->inputBorderPitch, controller);
    // 401cbafc `mov.s f12,f20` (f20 = 0.0f), 401cbaec..401cbb0c `lwc1 f13..f19` off config
    // +0x18..+0x30, and 401cbb10 / 401cbb18 `lwc1 f0,52(s0)` / `swc1 f0,0(sp)` -- the jal's
    // delay slot -- hand config+0x34 over as the ninth float on the stack.
    gamecore::set_offset_yaw_parameter_nico_yaw_pitch_cntrl(
        0.0f, config->offsetYawMaxDeg, config->offsetYawMinDeg, config->offsetYawMoveInitVelocityDeg,
        config->offsetYawMoveAccelDeg, config->offsetYawMoveSlowDownAngleDeg, config->offsetYawMoveSlowDownPower,
        config->offsetYawMoveMaxVelocityDeg, controller, config->offsetYawMoveSlowMaxVelocityDeg);
    // 401cbb20 f12 = 0.0f, 401cbb1c..401cbb40 f13..f19 off config +0x38..+0x50, and
    // 401cbb2c / 401cbb48 config+0x54 on the stack.
    gamecore::set_offset_pitch_parameter_nico_yaw_pitch_cntrl(
        0.0f, config->offsetPitchMaxDeg, config->offsetPitchMinDeg, config->offsetPitchMoveInitVelocityDeg,
        config->offsetPitchMoveAccelDeg, config->offsetPitchMoveSlowDownAngleDeg, config->offsetPitchMoveSlowDownPower,
        config->offsetPitchMoveMaxVelocityDeg, controller, config->offsetPitchMoveSlowMaxVelocityDeg);
    // 401cbb50/58/60/70 `lwc1 f12..f15` off s0 = config; 401cbb54 f16 = f20 = 0.0f (401cbac0
    // `mtc1 zero,f20`), 401cbb64/68 f17 = 1.0f, 401cbb4c a0 = controller, 401cbb5c a1 = 1.
    gamecore::set_base_yaw_parameter_nico_yaw_pitch_cntrl(config->baseYawWeight0Deg, config->baseYawWeight1Deg,
                                                          config->baseYawWeight2Deg, config->baseYawWeight3Deg, 0.0f,
                                                          1.0f, controller, 1);
    // 401cbb8c/94/78/80/84/88 `lwc1 f12..f17` off s0 = config; 401cbb74 a0 = controller,
    // 401cbb7c a1 = 1.
    gamecore::set_base_pitch_parameter_nico_yaw_pitch_cntrl(
        config->basePitchWeight0Deg, config->basePitchWeight1Deg, config->basePitchWeight2Deg,
        config->basePitchWeight3Deg, config->basePitchLimitRangeDeg, config->basePitchLimitExp, controller, 1);
    gamecore::set_max_min_pitch_parameter_nico_yaw_pitch_cntrl(  // 401cbba0
        config->maxPitchDeg,                                     // 401cbb9c lwc1 f12,128(s0)
        config->minPitchDeg,                                     // 401cbba4 lwc1 f13,132(s0)
        controller);
    ::gamecore::begin_nico_yaw_pitch_cntrl(*controller, yaw, pitch);
    ::gamecore::CAM_init_camera_warp_cntrl(reinterpret_cast<std::int32_t*>(&controlBlock->warpCntrl), 2, 0, 0);
}

// Forward declaration for manager::constructor_camera_lws_anime_data (MANAGER 0x402DA918).
// Defined in manager/animation/predict_motion_orient.h inside namespace manager.
namespace manager {
inline void constructor_camera_lws_anime_data(std::uint32_t* data);
}

namespace gamecore {

// Exact port of initCameraWorkStruct (PREVIEW GAMECORE 0x401CC130)
// Name invented: not in the binary
// UPGRADED: mods -- initCameraWorkStruct is hookable
inline void initCameraWorkStruct(std::uint32_t* lwsCntrl) {
    AOM_MOD_HOOK(initCameraWorkStruct, lwsCntrl);
    ::gamecore::LwsAnimeModeBase* const w = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(lwsCntrl);
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.posi[0]) = reinterpret_cast<const uint32_t*>(::ZeroPoint)[0];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.posi[1]) = reinterpret_cast<const uint32_t*>(::ZeroPoint)[1];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.posi[2]) = reinterpret_cast<const uint32_t*>(::ZeroPoint)[2];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.posi[3]) = reinterpret_cast<const uint32_t*>(::ZeroPoint)[3];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisX[0]) = ZeroVector[0];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisX[1]) = ZeroVector[1];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisX[2]) = ZeroVector[2];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisX[3]) = ZeroVector[3];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisY[0]) = ZeroVector[0];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisY[1]) = ZeroVector[1];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisY[2]) = ZeroVector[2];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisY[3]) = ZeroVector[3];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisZ[0]) = ZeroVector[0];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisZ[1]) = ZeroVector[1];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisZ[2]) = ZeroVector[2];
    reinterpret_cast<uint32_t&>(w->eyeBaseSpace.axisZ[3]) = ZeroVector[3];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.posi[0]) = reinterpret_cast<const uint32_t*>(::ZeroPoint)[0];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.posi[1]) = reinterpret_cast<const uint32_t*>(::ZeroPoint)[1];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.posi[2]) = reinterpret_cast<const uint32_t*>(::ZeroPoint)[2];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.posi[3]) = reinterpret_cast<const uint32_t*>(::ZeroPoint)[3];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisX[0]) = ZeroVector[0];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisX[1]) = ZeroVector[1];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisX[2]) = ZeroVector[2];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisX[3]) = ZeroVector[3];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisY[0]) = ZeroVector[0];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisY[1]) = ZeroVector[1];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisY[2]) = ZeroVector[2];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisY[3]) = ZeroVector[3];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisZ[0]) = ZeroVector[0];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisZ[1]) = ZeroVector[1];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisZ[2]) = ZeroVector[2];
    reinterpret_cast<uint32_t&>(w->lookAtBaseSpace.axisZ[3]) = ZeroVector[3];
    w->interpState = kLwsInterpEnd;
    reinterpret_cast<uint32_t&>(w->collisionMinRadius) = 0x3dcccccc;
    reinterpret_cast<uint32_t&>(w->collisionBaseRadius) = 0x3ecccccc;
    w->aimYawLimitNeg = 0.0f;
    w->gameModeSetCount = 0;
    w->cutStart = 0;
    w->bgmDemoPending = 0;
    w->lwsAnimation.addr = 0;
    w->streamMoviePlaying = 0;
    w->noInterp = 0;
    w->keepTarget = 0;
    w->demoBar = 0;
    w->aimYawLimitPos = 0.0f;
    reinterpret_cast<uint32_t&>(w->interpTime2) = 0xbf800000;
    w->aimPitchLimitDown = 0.0f;
    w->aimPitchLimitUp = 0.0f;
    reinterpret_cast<uint32_t&>(w->zoomScale) = 0x3f800000;
    reinterpret_cast<uint32_t&>(w->interpCurvePower) = 0x3f800000;
    w->dirValueZ = 0.0f;
    w->dirValueY = 0.0f;
    w->dirValueX = 0.0f;
    w->outDirTime = 0.0f;
    w->outDistTime = 0.0f;
    w->baseDistToLookAt = 0.0f;
    w->interpTime = 0.0f;
    w->collisionCheck = 0;
    w->gameModeSetFlag = 0;
    w->attentionHeadActFlag = 0;
    w->parentObj.addr = 0;
    w->interpMode = 0;
    w->outInterpType = 0;
    w->directionMode = 0;
    w->bootByScript = 0;
    w->holdAtEnd = 0;
    gamecore::CAM_set_all_camera_base_data(0.0f, 0.0f, 1.0f,          // f12=f13=f20(0), f14=f21(1.0)
                                           w->startBaseData.camPosi,  // a0 = s0+272
                                           ::ZeroPoint,
                                           ::ZeroPoint);                 // a1 = a2 = s1 = 0x40033080
    gamecore::CAM_set_all_camera_base_data(0.0f, 0.0f, 1.0f,             // f12=f13=f20(0), f14=f21(1.0)
                                           w->outStartBaseData.camPosi,  // a0 = s0+320
                                           ::ZeroPoint,
                                           ::ZeroPoint);  // a1 = a2 = s1 = 0x40033080
    ::manager::constructor_camera_lws_anime_data(reinterpret_cast<std::uint32_t*>(&w->lwsAnimeData));
    gamecore::CAM_set_all_camera_base_data(0.0f, 0.0f, 1.0f,        // f12=f13=f20(0), f14=f21(1.0)
                                           w->lwsBaseData.camPosi,  // a0 = s0+512
                                           ::ZeroPoint,
                                           ::ZeroPoint);            // a1 = a2 = s1 = 0x40033080
    gamecore::CAM_set_all_camera_base_data(0.0f, 0.0f, 1.0f,        // f12=f13=f20(0), f14=f21(1.0)
                                           w->curBaseData.camPosi,  // a0 = s0+560
                                           ::ZeroPoint,
                                           ::ZeroPoint);  // a1 = a2 = s1 = 0x40033080
    w->collisionStatus = 0;
}

// Exact port of constructFixedPointLwsCameraCntrl (PREVIEW GAMECORE 0x401CE6A8)
// Name invented: not in the binary
// UPGRADED: mods -- constructFixedPointLwsCameraCntrl is hookable
//   Tail-call thunk that forwards to initCameraWorkStruct.
inline void constructFixedPointLwsCameraCntrl(std::uint32_t* lwsCntrl) {
    AOM_MOD_HOOK(constructFixedPointLwsCameraCntrl, lwsCntrl);
    initCameraWorkStruct(lwsCntrl);
}

// Exact port of constructMainLwsCameraCntrl (PREVIEW GAMECORE 0x401CE6C0)
// Name invented: not in the binary
// UPGRADED: mods -- constructMainLwsCameraCntrl is hookable
//   Tail-call thunk that forwards to initCameraWorkStruct.
inline void constructMainLwsCameraCntrl(std::uint32_t* lwsCntrl) {
    AOM_MOD_HOOK(constructMainLwsCameraCntrl, lwsCntrl);
    initCameraWorkStruct(lwsCntrl);
}

}  // namespace gamecore

// UNRECOVERABLE: the INTERLEAVING of float and pointer parameters in the callee signatures below.
// PS2 EABI draws GPR (a0-a3,t0-t3) and FP (f12-f19) argument registers from INDEPENDENT pools, so
// `f(float,void*)` and `f(void*,float)` compile to byte-identical PS2 code and no disassembly can
// order them.  CHOICE: every FP parameter first, then the GPR ones in a0..t3 order, then the stack
// slots.  Tie-breaker: that is already the shape of these same callees' declarations elsewhere in
// this tree (camera_collision/warp_collision_update.h), so this call site stays
// consistent with them.  What is NOT a choice and IS derived is HOW MANY come from each pool --
// each count was read off the CALLEE's own prologue:
//   0x401beb70 CAM_get_safety_cam_and_look_at_posi        7 GPR (a0..t2), 0 FP
//   0x401bf7f0 CAM_doit_subjective_target_visibility_...  6 GPR (a0..t1), 2 FP (0x401bf83c
//                                                         `mov.s f22,f13`)
//   0x401b82c0 create_camera_collisionDB                  7 GPR (a0..t2), 3 FP (0x401b8308/10/18
//                                                         `mov.s f22,f14`/`f21,f13`/`f20,f12`)
//   0x401c2ad8 CAM_doit_camera_warp_cntrl                 2 GPR (a0,a1),  4 FP (f15,f14,f13,f12
//                                                         saved at 0x401c2af0/afc/b04/b10)
//   0x401c1c78 CAM_get_camera_position_by_look_at         3 GPR (a0..a2), 1 FP (opens `neg.s f12`)
//   0x402039b8 GAMEUTIL_is_diff_nearly_equal_zero3D       2 GPR, 1 FP -- confirmed against the
//                                                         real port, manager/game_util/pitch.h:110
//   0x401c2b70 CAM_act_warp_camera_warp_cntrl             3 GPR, 2 FP, and **a1 IS A PARAMETER
//     SLOT THE CALLEE IGNORES**: 0x401c2b70 takes a0 (s0<-a0) and a2 (0x401c2b7c `daddu a0,a2,zero`
//     feeding get_game_camera) and f12/f13, and over its whole 63-instruction extent the token
//     `a1` never appears.  An argument register cannot be skipped, so a1 is declared and unused.
//     (camera_collision/warp_collision_update.h declares this callee WITHOUT the a2
//     slot, which puts that call's context into a1 where nothing reads it.  That is a defect in
//     that file; it is not the shape to copy.)
//
// The float global at 0x4020A970 [0x401c9af0 `lui v1,0x4021` R_MIPS_HI16 sym_idx=2 sect=5 symBase
// 0x40208df0 + 0x401c9af8 R_MIPS_LO16 addend 0x1b80] is spelled with the SAME absolute deref this
// tree already uses for it (camera_target_visibility.h) so the
// cell keeps ONE host storage.  It is read four times here: 0x401c9af8, 0x401c9cb4, 0x401c9e14,
// 0x401c9f3c and 0x401c9fbc.
// =============================================================================================
extern void* get_game_camera(void* cameraman);  // 0x401c5388
extern std::int32_t act_camera_cutout_game_camera_param_manager(std::int32_t paramMgr,
                                                                std::int32_t gameCam);  // 0x401d4ef8
namespace gamecore {
extern void CAM_get_safety_cam_and_look_at_posi(  // 0x401beb70
    void* a0, void* a1, void* a2, void* a3, void* t0, void* t1, std::int32_t t2);
}  // namespace gamecore
namespace gamecore {
extern std::int32_t CAM_doit_subjective_target_visibility_and_update_cam_data(  // 0x401bf7f0
    float f12, float f13, ::gamecore::CameraTargetVisibility* a0, std::uint8_t* a1, ::gamecore::CameraControlBlock* a2,
    std::uint8_t* a3, std::uint8_t* t0, std::uint8_t* t1);
extern std::int32_t CAM_act_warp_camera_warp_cntrl(  // 0x401c2b70
    float f12, float f13, void* a0, void* a1_unused, void* a2);
}  // namespace gamecore
// ⚠ SCOPE + TYPE CORRECTED 2026-09-02 (found while porting updateCameraWarpAimAngles, which also calls this):
// the real definition (camera/cam.h:398, `inline void CAM_get_camera_position_by_look_at(float
// distance, float* camPosOut, const float* direction, const float* lookAtPos)`) is inside
// `namespace gamecore {}` there (opens :214, closes :1781), and takes `float*`/`const float*`,
// not `void*`. A same-named GLOBAL-scope `void*` declaration is a different symbol with no
// definition anywhere -- a latent LNK2019. Fixed here and at the one existing call site below
// (resetCameraWarpAimOrSolveCollision), which already passes float-vec4 buffers through
// uint8_t[16] locals; casting them to float* only makes that explicit.
namespace gamecore {
extern void CAM_get_camera_position_by_look_at(  // 0x401c1c78
    float f12, float* a0, const float* a1, const float* a2);
}
namespace gamecore {
extern void reset_pitch_rot_cntrl_camera_target_approach(std::int32_t a0);       // 0x401bcee0
extern float get_camera_collision_data_base_filter_radius(float, float, float);  // 0x401b8400
}  // namespace gamecore

// UNRECOVERABLE: the POSITION of the float in the C parameter list.  It is decided here as a
// CHOICE, not as a derivation.  ⚠ It is not a free choice on the host: x64 does NOT have
// independent pools, so the two orders generate different code and every call site must agree.
// TIE-BREAKER -- the spelling that can actually LINK.  Of the four spellings in the tree, the
// float-LAST one is the DEFINITION plus the one consumer already written against it
// (camera/update_camera_yaw_pitch_tracking.h:276 and :474); the float-FIRST one appears only in
// two bodyless `extern` declarations (this line, and the block-scope one at
// camera_collision/warp_collision_update.h) that no definition can ever
// satisfy.  A count of 2-vs-2 is misleading; the definition breaks the tie by itself.
// The parameter TYPES move with it -- float*/const float*, not void* -- because the definition
// dereferences all four as float quads.
namespace manager {
extern void GetCollisionDBRegion(float* outMidpoint, float* outRadius,  // 0x4029ffb0
                                 const float* pointA, const float* pointB, float regionOffset);
}  // namespace manager

extern std::int32_t get_camera_move_collision_group(const char* cameraman);  // 0x401c5368

extern uint32_t CAM_get_target_riding_obj(const void* obj);  // 0x401c26a8
namespace gamecore {
extern void create_camera_collisionDB(  // 0x401b82c0
    float f12, float f13, float f14, void* finder, void* cameraman, void* listHandle, void* exceptionObj,
    std::int32_t addTarget, void* pos1, void* pos2);
}  // namespace gamecore
// RETURN TYPE + PARAMETER TYPE CORRECTED 2026-09-06 against the definition,
// ::get_cur_camera_target at camera/cameraman_manager.h:1188 -- which sits AFTER that file's
// `namespace gamecore` closes at :1168, deliberately (its own note explains the relocation to
// global scope), so this stays at global scope.  The PS2 function is `jr ra` / `lw v0,28(a0)`:
// a 32-bit load, so int32_t, not void*.
extern std::int32_t get_cur_camera_target(const char* cameraman);  // 0x401c5390
namespace gamecore {
extern std::int32_t get_camera_collision_data(  // 0x401b7788
    float f12, float f13, float f14, void* a0, void* a1, void* a2, void* a3, void* t0, void* t1, void* t2,
    std::int32_t t3, std::int32_t sp00, std::int32_t sp08, void* sp16);
}  // namespace gamecore
namespace manager {
extern int GAMEUTIL_is_diff_nearly_equal_zero3D(float eps, const float* a,  // 0x402039b8
                                                const float* b);
}  // namespace manager
// PARAMETER TYPE CORRECTED 2026-09-06 against the definition,
// ::get_mode_common_data_filter_base_dist_to_look_at in
// game_camera_param_manager.h, `inline float (const int*)` at global scope.
extern float get_mode_common_data_filter_base_dist_to_look_at(const int* a0);  // 0x401d50d8
namespace gamecore {
// orders.  UNRECOVERABLE: the interleaving.  CHOICE: the definition's GPR-first order, tie-broken
// because it is the only spelling with a body, and because update_camera_yaw_pitch_tracking.h
// is already written against it.
extern void CAM_doit_camera_warp_cntrl(void* warpWork, void* gameCam,  // 0x401c2ad8
                                       float targetYaw, float targetPitch, float nearLookAtDist, float deltaTime);
}  // namespace gamecore
// Callees needed ONLY by updateCameraWarpAimAngles (below), not already declared above.
extern bool is_safety_camera_default_angle(::gamecore::CameraDefaultAngle* defaultAngle);  // GLOBAL scope
extern std::int32_t
is_must_reach_normal_default_angle(::gamecore::CameraControlBlock* camWork);  // same file, GLOBAL scope
extern void clearBufferAndFillFloats(float, void*, float*,
                                     std::int32_t);  // GLOBAL
extern std::int32_t findMaxValueFromArrays(float, float*, std::int32_t, const float*,
                                           const float*);  // same file, GLOBAL
extern float act_pitch_rot_camera_target_approach(void*, float, float,
                                                  float);  // GLOBAL
namespace gamecore {
int CAM_motion_kind_is_accept_auto_rot_motion_target(const ::gamecore::CameraTarget* motionWork);  // cam.h
int CAM_motion_kind_act_auto_yaw_rot_target(const ::gamecore::CameraTarget* motionWork);           // cam.h
void CAM_interp_reset_aim_rot_common(char* aimRot);                                                // cam.h
void CAM_set_interp_param_extend_aim_rot_common(char* aimRot, float startTime, float duration, float negTimeScale);
void CAM_set_interp_param_aim_rot_common(char* aimRot, float startTime, float duration);              // same file
std::int32_t CAM_act_avoid_rot_obstacle_avoid_cntrl(const ::gamecore::CameraControlBlock* cameraMan,  // same file
                                                    const std::uint8_t* const* targetWork);
float CAM_doit_aim_angle_rot(float angle, float aimAngle, float widthOuter,  // cam_view_cut_avoid_cntrl.h
                             float widthInner, float rateFarDeg, float rateNearDeg, float blendRangeDeg,
                             float blendExponent, float deltaTime, std::int32_t* work, std::int32_t startFlag);
float CAM_get_update_yaw_by_view_cut_avoid_cntrl(float angle, float aimAngle,  // same file
                                                 float deltaTime, std::int32_t* viewCutWords,
                                                 std::int32_t controlBlockAddr, std::int32_t* camParamsRef);
float CAM_get_update_pitch_by_view_cut_avoid_cntrl(float angle, float aimAngle,  // same file
                                                   float deltaTime, std::int32_t* viewCutWords,
                                                   ::gamecore::CameraControlBlock* controlBlock,
                                                   std::int32_t* camParamsRef);
}

// Exact port of updateCameraWarpAimAngles (RETAIL GAMECORE 0x401E81F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CA008 -- retail control-block offsets; record pitch-avoid block at +0xB4..+0xC8; degrees scaled by 0x3C8EFA35
// UPGRADED: AOM_CAM_NO_RECENTER -- the yaw holds (no default or view-cut step) and the pitch steps back to its held value, not while aiming (param +0x8C == 7)
// UPGRADED: mods -- updateCameraWarpAimAngles is hookable
// UNRECOVERABLE: none new -- the float/pointer positions all resolved from the raw disasm or an
// already-corrected sibling signature; clearBufferAndFillFloats's own float-position choice
// (already marked UNRECOVERABLE at its definition) is inherited, not re-decided here.
inline void updateCameraWarpAimAngles(::gamecore::CameraControlBlock* controlBlock,
                                      ::gamecore::NormalCameraModeCtrl* modeCtrl, void* cameraman) {
    AOM_MOD_HOOK(updateCameraWarpAimAngles, controlBlock, modeCtrl, cameraman);
    constexpr float kDegToRad = 0x1.1df46ap-6f;             // 0x3C8EFA35
    const ::gamecore::SCameraNormalModeParam* normalParam;  // s2 = *(modeCtrl)
    float aimYaw, curYaw, aimPitch, curPitch;
    bool autoRotAllowed;
    float angleDiffs[4];  // alignas via vu0 usage elsewhere in this TU; two adjacent vec4 slots
    float candAngles[4];
    std::int32_t yawMaxResult;
    std::int32_t* curPitchPtr;  // modeCtrl + 0x35 (int32 units) = modeCtrl byte-offset 0xd4

    normalParam = ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraNormalModeParam>(modeCtrl->modeParam);
    aimYaw = controlBlock->defaultYaw;
    aimPitch = controlBlock->defaultPitch;
    curYaw = controlBlock->camData[1].yaw;
    curPitch = controlBlock->camData[1].pitch;

    autoRotAllowed = true;
    if (::gamecore::CAM_is_visible_now_target_visibility(
            reinterpret_cast<const char*>(&controlBlock->targetVisibility)) != 0 &&
        !is_safety_camera_default_angle(&controlBlock->defaultAngle)) {
        // The game camera goes out in a1, which is_must_reach_normal_default_angle never reads.
        get_game_camera(cameraman);
        if (is_must_reach_normal_default_angle(controlBlock) != 0 &&
            controlBlock->commonParam->defaultAngleMode != ::gamecore::kCameraDefaultAngleStageStart) {
            autoRotAllowed = false;
        }
    }
    clearBufferAndFillFloats(curYaw, angleDiffs, candAngles, 4);

    {
        bool yawFlag = false;
        if (autoRotAllowed) {
            std::int32_t attr20 = normalParam->yawAutoRotMode;
            // The three motion-kind tests take the CAM target in the control block.
            if (attr20 == 0) {
                std::int32_t attr24 = normalParam->yawAutoRotAccept;
                if (attr24 == 1 || (attr24 == 2 && ::gamecore::CAM_motion_kind_is_accept_auto_rot_motion_target(
                                                       &controlBlock->camTarget) == 1)) {
                    yawFlag = true;
                }
            } else if (attr20 == 1) {
                yawFlag = (::gamecore::CAM_motion_kind_act_auto_yaw_rot_target(&controlBlock->camTarget) == 1);
            }
        }

        float aimStartTime;
        if (yawFlag) {
            ::gamecore::GameCamera* cam1 = static_cast<::gamecore::GameCamera*>(get_game_camera(cameraman));
            aimStartTime = normalParam->yawAimStartTime;
            if (cam1->paramManager.baseModeManagerUpdate != 0 && 0.0f < aimStartTime) {
                ::gamecore::CAM_interp_reset_aim_rot_common(reinterpret_cast<char*>(modeCtrl->aimRot04));
                aimStartTime = normalParam->yawAimStartTime;
            }
        } else {
            aimStartTime = normalParam->yawAimStartTime;
        }

        std::uint8_t* viewCutAvoid = controlBlock->viewCutAvoidCntrl;

        ::gamecore::CAM_set_interp_param_extend_aim_rot_common(
            reinterpret_cast<char*>(modeCtrl->aimRot04), aimStartTime, normalParam->yawAimDuration,
            0x1.333332p-2f /* 0x3e999999, embedded literal at both call sites */);

        std::int32_t* work1 = reinterpret_cast<std::int32_t*>(reinterpret_cast<char*>(modeCtrl->aimRot04));
        candAngles[0] = ::gamecore::CAM_doit_aim_angle_rot(
            curYaw, aimYaw, normalParam->yawAimWidthOuterDeg * kDegToRad, normalParam->yawAimWidthInnerDeg * kDegToRad,
            normalParam->yawAimRateFarDeg, normalParam->yawAimRateNearDeg, normalParam->yawAimBlendRangeDeg,
            normalParam->yawAimBlendExponent, cameraFrameDelta(), work1, yawFlag ? 1 : 0);
        candAngles[1] = ::gamecore::CAM_get_update_yaw_by_view_cut_avoid_cntrl(
            curYaw, aimYaw, cameraFrameDelta(), reinterpret_cast<std::int32_t*>(viewCutAvoid),
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(controlBlock)),  // a1 = controlBlock
            reinterpret_cast<std::int32_t*>(modeCtrl));
        const bool holdAngles = ::gamecore::CameraOptionsBackend::holdsAngles(controlBlock);
        if (holdAngles) {
            candAngles[0] = curYaw;
            candAngles[1] = curYaw;
        }
        float aimRotYaw = candAngles[0];
        float viewCutYaw = candAngles[1];
        angleDiffs[0] = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(curYaw, aimRotYaw);
        angleDiffs[1] = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(curYaw, viewCutYaw);
        yawMaxResult = findMaxValueFromArrays(curYaw, &controlBlock->camData[1].yaw, 4, angleDiffs, candAngles);
        clearBufferAndFillFloats(curPitch, angleDiffs, candAngles, 4);

        bool pitchFlag = false;
        if (autoRotAllowed) {
            std::int32_t attr48 = normalParam->pitchAutoRotAccept;
            if (attr48 == 1 || (attr48 == 2 && ::gamecore::CAM_motion_kind_is_accept_auto_rot_motion_target(
                                                   &controlBlock->camTarget) == 1)) {
                pitchFlag = true;
            }
        }

        if (pitchFlag) {
            ::gamecore::GameCamera* cam2 = static_cast<::gamecore::GameCamera*>(get_game_camera(cameraman));
            aimStartTime = normalParam->pitchAimStartTime;
            if (cam2->paramManager.baseModeManagerUpdate != 0 && 0.0f < aimStartTime) {
                ::gamecore::CAM_interp_reset_aim_rot_common(reinterpret_cast<char*>(modeCtrl->aimRot48));
                aimStartTime = normalParam->pitchAimStartTime;
            }
        } else {
            aimStartTime = normalParam->pitchAimStartTime;
        }

        ::gamecore::CAM_set_interp_param_extend_aim_rot_common(reinterpret_cast<char*>(modeCtrl->aimRot48),
                                                               aimStartTime, normalParam->pitchAimDuration,
                                                               0x1.333332p-2f /* 0x3e999999 */);

        curPitchPtr = reinterpret_cast<std::int32_t*>(&controlBlock->camData[1].pitch);
        std::int32_t* work2 = reinterpret_cast<std::int32_t*>(reinterpret_cast<char*>(modeCtrl->aimRot48));
        ::gamecore::CameraOptionsBackend::PitchHold& pitchHold = ::gamecore::CameraOptionsBackend::pitchHold();
        if (pitchHold.settling) {
            if (pitchHold.valid && std::fabs(curPitch - pitchHold.last) > 0.001f) {
                pitchHold.held = true;
                pitchHold.target = curPitch;
            } else {
                pitchHold.settling = false;
            }
        }
        if (!holdAngles) {
            pitchHold.held = false;
        } else if (!pitchHold.held) {
            pitchHold.held = true;
            pitchHold.target = curPitch;
        }
        const bool holdPitch = holdAngles;
        float pitchAim1 = ::gamecore::CAM_doit_aim_angle_rot(
            curPitch, holdPitch ? pitchHold.target : aimPitch, normalParam->pitchAimWidthOuterDeg * kDegToRad,
            normalParam->pitchAimWidthInnerDeg * kDegToRad, normalParam->pitchAimRateFarDeg,
            normalParam->pitchAimRateNearDeg, normalParam->pitchAimBlendRangeDeg, normalParam->pitchAimBlendExponent,
            cameraFrameDelta(), work2, pitchFlag ? 1 : 0);
        float pitchViewCut = ::gamecore::CAM_get_update_pitch_by_view_cut_avoid_cntrl(
            curPitch, aimPitch, cameraFrameDelta(), reinterpret_cast<std::int32_t*>(viewCutAvoid), controlBlock,
            reinterpret_cast<std::int32_t*>(modeCtrl));

        std::int32_t avoidState = ::gamecore::CAM_act_avoid_rot_obstacle_avoid_cntrl(
            controlBlock, reinterpret_cast<const std::uint8_t* const*>(modeCtrl));
        modeCtrl->avoidRotState = avoidState;
        ::gamecore::CAM_set_interp_param_aim_rot_common(reinterpret_cast<char*>(modeCtrl->aimRot8C), 0.0f,
                                                        0x1.999998p-1f /* 0x3f4ccccc */);

        float pitchAim2 = ::gamecore::CAM_doit_aim_angle_rot(
            curPitch, aimPitch, normalParam->avoidAimWidthOuterDeg * kDegToRad,
            normalParam->avoidAimWidthInnerDeg * kDegToRad, normalParam->avoidAimRateFarDeg,
            normalParam->avoidAimRateNearDeg, normalParam->avoidAimBlendRangeDeg, normalParam->avoidAimBlendExponent,
            cameraFrameDelta(), reinterpret_cast<std::int32_t*>(reinterpret_cast<char*>(modeCtrl->aimRot8C)),
            avoidState);

        float pitchApproach =
            act_pitch_rot_camera_target_approach(controlBlock->targetApproach, curPitch, aimPitch, cameraFrameDelta());

        candAngles[0] = pitchAim1;
        candAngles[1] = pitchViewCut;
        candAngles[2] = pitchAim2;
        candAngles[3] = pitchApproach;
        angleDiffs[0] = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(curPitch, pitchAim1);
        angleDiffs[1] = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(curPitch, pitchViewCut);
        angleDiffs[2] = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(curPitch, pitchAim2);
        angleDiffs[3] = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(curPitch, pitchApproach);
        std::int32_t maxResult =
            findMaxValueFromArrays(curPitch, reinterpret_cast<float*>(curPitchPtr), 4, angleDiffs, candAngles);
        pitchHold.last = *reinterpret_cast<float*>(curPitchPtr);
        pitchHold.valid = true;

        if (yawMaxResult != 1 && maxResult != 1) {
            return;
        }
        ::manager::GAMEUTIL_get_direction_by_yaw_pitch(
            reinterpret_cast<::vu0::vec4f*>(&controlBlock->camData[1].direction[0]), controlBlock->camData[1].yaw,
            *reinterpret_cast<float*>(curPitchPtr));
        // distance=*(controlBlock+0xd8), camPosOut=controlBlock+0xa0 (also the base the distance load is read
        // through -- s8), direction=controlBlock+0xc0 (just written above), lookAtPos=controlBlock+0xb0.
        ::gamecore::CAM_get_camera_position_by_look_at(
            controlBlock->camData[1].distance, &controlBlock->camData[1].position[0],
            &controlBlock->camData[1].direction[0], &controlBlock->camData[1].lookAt[0]);
        controlBlock->pitchMoving = maxResult;
        controlBlock->yawMoving = yawMaxResult;
    }
}

namespace gamecore {
inline void CAM_doit_post_update_new_camera_data_target_offset(::gamecore::CameraTargetOffset* work,
                                                               ::gamecore::CameraControlBlock* camWork,
                                                               std::uint8_t* gameCam, std::uint8_t* extraData,
                                                               float dt);  // camera_target_visibility.h
}

// Exact port of resetCameraWarpAimOrSolveCollision (RETAIL GAMECORE 0x401E7B58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C99E8 -- retail control-block offsets; every visibility update is followed by CAM_doit_post_update_new_camera_data_target_offset; the collision filter radius takes constants
// UPGRADED: AOM_CAM_NO_RECENTER -- the lost-camera warp re-places the camera at the current yaw/pitch, not the default angle
// UPGRADED: mods -- resetCameraWarpAimOrSolveCollision is hookable
inline void resetCameraWarpAimOrSolveCollision(::gamecore::CameraControlBlock* controlBlock,
                                               ::gamecore::NormalCameraModeCtrl* modeCtrl, void* cameraman) {
    AOM_MOD_HOOK(resetCameraWarpAimOrSolveCollision, controlBlock, modeCtrl, cameraman);
    using namespace vu0;

    ::gamecore::CameraData* const poseA = &controlBlock->camData[1];  // s5
    std::uint8_t* const lookAt = reinterpret_cast<std::uint8_t*>(&controlBlock->camData[1].lookAt[0]);
    ::gamecore::CameraData* const poseB = &controlBlock->camData[2];  // s4
    std::uint8_t* const dirOut =
        reinterpret_cast<std::uint8_t*>(&controlBlock->camData[2].direction[0]);  // == poseB+0x20
    std::uint8_t* const camPos = reinterpret_cast<std::uint8_t*>(&controlBlock->camData[2].lookAt[0]);
    std::uint8_t* const warp = reinterpret_cast<std::uint8_t*>(&controlBlock->warpCntrl);
    std::uint8_t* const camWork = static_cast<std::uint8_t*>(cameraman);

    const float tuning = cameraFrameDelta();

    // dir = camPos - poseB (w kept from camPos), |dir| -> poseB+0x38, then normalise with the
    // unconditional div.s the binary has (no len != 0 guard).
    auto refreshDirection = [&](std::uint8_t* out) {
        const vec4f a = load(camPos), b = load(poseB->position);
        store(out, vec4f{a.x - b.x, a.y - b.y, a.z - b.z, a.w});
        const float len = length3(load(out));
        poseB->distance = len;
        store(out, vmulbc_xyz_x(load(out), qmtc2(::vu0::ps2_div(1.0f, len))));
    };
    // Visibility update, the retail target-offset post-update, then the three collision flags.
    auto updateVisibility = [&]() {
        std::uint8_t* const gameCam = static_cast<std::uint8_t*>(get_game_camera(cameraman));
        ::gamecore::CAM_doit_subjective_target_visibility_and_update_cam_data(
            poseB->distance, tuning, &controlBlock->targetVisibility, reinterpret_cast<std::uint8_t*>(poseB),
            controlBlock, reinterpret_cast<std::uint8_t*>(poseB), camPos, camWork);
        ::gamecore::CAM_doit_post_update_new_camera_data_target_offset(&controlBlock->targetOffset, controlBlock,
                                                                       gameCam, camWork, tuning);
        const std::int32_t st = static_cast<std::int32_t>(controlBlock->collisionData.hitResult);
        controlBlock->collisionHit = st;
        const std::int32_t md = static_cast<std::int32_t>(controlBlock->collisionData.warped);
        controlBlock->collisionClear = (st == 1 && md != 1 && controlBlock->collisionData.pathCrossed == 0) ? 0 : 1;
        controlBlock->collisionWarped = md;
    };
    auto resetAim = [&]() {
        ::gamecore::CAM_init_aim_angle_rot(reinterpret_cast<std::int32_t*>(modeCtrl->aimRot04), 0);
        ::gamecore::CAM_init_aim_angle_rot(reinterpret_cast<std::int32_t*>(modeCtrl->aimRot48), 1);
        ::gamecore::CAM_init_aim_angle_rot(reinterpret_cast<std::int32_t*>(modeCtrl->aimRot8C), 1);
        modeCtrl->avoidRotState = 0;
        ::gamecore::CAM_init_camera_warp_cntrl(reinterpret_cast<std::int32_t*>(warp), 2, 3, 1);
        ::gamecore::reset_pitch_rot_cntrl_camera_target_approach(
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(controlBlock->targetApproach)));
    };

    void* cam1 = get_game_camera(cameraman);
    void* cam2 = get_game_camera(cameraman);
    if (act_camera_cutout_game_camera_param_manager(
            static_cast<std::int32_t>(
                reinterpret_cast<std::uintptr_t>(&static_cast<::gamecore::GameCamera*>(cam1)->paramManager)),
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(cam2))) == 1) {
        // ---- (A) cut-out: re-seat the camera from the safety position -------------------
        ::gamecore::CAM_get_safety_cam_and_look_at_posi(poseB, camPos, poseA, lookAt, controlBlock, cameraman, 0);
        refreshDirection(dirOut);
        ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&controlBlock->camData[2].yaw, &controlBlock->camData[2].pitch,
                                                       reinterpret_cast<const float*>(dirOut));
        updateVisibility();
        resetAim();
        return;
    }

    // ---- (B) the TAKEN `bnel`'s delay slot loads cfg on this edge only -------------------
    const ::gamecore::SCameraNormalModeParam* const cfg =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraNormalModeParam>(modeCtrl->modeParam);
    const std::int32_t warpState = ::gamecore::CAM_act_warp_camera_warp_cntrl(cfg->warpDistThresh, cfg->warpAngleThresh,
                                                                              warp, controlBlock, cameraman);
    updateCameraWarpAimAngles(controlBlock, modeCtrl, cameraman);

    if (warpState == 1) {
        const std::int32_t mode = cfg->warpAngleMode;
        if (mode != 0) {
            float yaw = controlBlock->defaultYaw;
            float pitch = controlBlock->defaultPitch;  // delay slot
            if (mode == 2)
                yaw = poseA->yaw;
            if (::gamecore::CameraOptionsBackend::holdsAngles(controlBlock)) {
                yaw = poseA->yaw;
                pitch = poseA->pitch;
            }
            alignas(16) std::uint8_t dirBuf[16];  // sp+32
            ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(dirBuf), yaw, pitch);
            alignas(16) std::uint8_t posBuf[16];  // sp+48
            ::gamecore::CAM_get_camera_position_by_look_at(poseA->distance, reinterpret_cast<float*>(posBuf),
                                                           reinterpret_cast<const float*>(dirBuf),
                                                           reinterpret_cast<const float*>(lookAt));
            ::gamecore::CAM_get_safety_cam_and_look_at_posi(poseB, camPos, posBuf, lookAt, controlBlock, cameraman, 0);
            refreshDirection(dirOut);
            ::manager::GAMEUTIL_get_yaw_pitch_by_direction(
                &controlBlock->camData[2].yaw, &controlBlock->camData[2].pitch, reinterpret_cast<const float*>(dirOut));
            updateVisibility();
            resetAim();
            return;
        }
    }

    // ---- (C) collision solve ----------------------------------------------------------
    std::uint8_t* const colBuf = reinterpret_cast<std::uint8_t*>(&controlBlock->camData[0]);     // s1
    std::uint8_t* const colDB = controlBlock->collisionFinder1800;                               // s2
    std::uint8_t* const colOut = reinterpret_cast<std::uint8_t*>(&controlBlock->collisionData);  // s7

    constexpr float kFilterA = 0x1.aaaaaap-1f;  // 0x3F555555
    constexpr float kFilterB = 0x1.999998p-4f;  // 0x3DCCCCCC
    constexpr float kFilterC = 0x1.999998p-2f;  // 0x3ECCCCCC
    const float radius = ::gamecore::get_camera_collision_data_base_filter_radius(kFilterA, kFilterB, kFilterC);

    alignas(16) std::uint8_t regionBuf[16];  // sp+64
    float regionDist = 0.0f;                 // sp+96
    ::manager::GetCollisionDBRegion(reinterpret_cast<float*>(regionBuf), &regionDist,
                                    reinterpret_cast<const float*>(colBuf), poseA->position, radius);

    // A PS2 collision-group word, handed on as create_camera_collisionDB's a2.
    const std::int32_t moveGroup = get_camera_move_collision_group(reinterpret_cast<const char*>(cameraman));
    void* const riding = reinterpret_cast<void*>(
        static_cast<uintptr_t>(CAM_get_target_riding_obj(static_cast<const void*>(&controlBlock->camTarget))));
    ::gamecore::create_camera_collisionDB(
        kFilterA, kFilterB, kFilterC, colDB, cameraman,
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(moveGroup))), riding, 1, colBuf,
        poseA);

    // get_cur_camera_target is a 32-bit load (`lw v0,28(a0)`).
    const std::int32_t target = get_cur_camera_target(reinterpret_cast<const char*>(cameraman));
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target)));
    ::gamecore::get_camera_collision_data(regionDist, poseA->distance, tuning, colOut, controlBlock, colBuf, poseA,
                                          colDB, regionBuf, lookAt, static_cast<std::int32_t>(layout->posPtr.addr), 0,
                                          warpState, cameraman);  // sp+0 / sp+8 / sp+16

    // Copy the 0x3C-byte pose block poseA -> poseB (3 quads + 3 floats).
    store(poseB->position, load(poseA->position));
    store(poseB->lookAt, load(poseA->lookAt));
    store(poseB->direction, load(poseA->direction));
    poseB->yaw = poseA->yaw;
    poseB->pitch = poseA->pitch;
    poseB->distance = poseA->distance;

    if (controlBlock->collisionData.hitResult == 1) {
        store(poseB->position, load(controlBlock->collisionData.clipPos));
        alignas(16) std::uint8_t dirQuad[16];  // sp+80
        refreshDirection(dirQuad);
        if (::manager::GAMEUTIL_is_diff_nearly_equal_zero3D(9.999999747378752e-05f,  // 0x38D1B717
                                                            reinterpret_cast<const float*>(dirOut),
                                                            reinterpret_cast<const float*>(dirQuad)) == 0) {
            store(dirOut, load(dirQuad));  // delay slot
            ::manager::GAMEUTIL_get_yaw_pitch_by_direction(
                &controlBlock->camData[2].yaw, &controlBlock->camData[2].pitch, reinterpret_cast<const float*>(dirOut));
        }
    }

    updateVisibility();
    const float filt = get_mode_common_data_filter_base_dist_to_look_at(reinterpret_cast<const int*>(controlBlock));
    ::gamecore::CAM_doit_camera_warp_cntrl(warp, controlBlock, controlBlock->defaultYaw, controlBlock->defaultPitch,
                                           cfg->warpNearDistRatio * filt, tuning);
}

float GAMEUTIL_get_difference_pitch_and_pitch(float a, float b);

// Exact port of advanceCameraYawPitchTrackingState (RETAIL GAMECORE 0x401E8D48)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CAB78 -- retail control-block offsets (+0xF20, +0xF38, +0x520, +0x1838); degrees and the settle epsilon are 0x3C8EFA35
// UPGRADED: mods -- advanceCameraYawPitchTrackingState is hookable
inline void advanceCameraYawPitchTrackingState(::gamecore::CameraControlBlock* controlBlock,
                                               ::gamecore::InterestCameraModeCtrl* modeCtrl, void* cameraman) {
    AOM_MOD_HOOK(advanceCameraYawPitchTrackingState, controlBlock, modeCtrl, cameraman);
    using namespace vu0;
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35

    // The cfg load is the delay slot of the state test and therefore always runs.
    const ::gamecore::SCameraInterestModeParam* const cfg =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraInterestModeParam>(modeCtrl->modeParam);

    if (modeCtrl->resetState == ::gamecore::kInterestDirResetRequested) {
        float* const yawSlot = &modeCtrl->targetYaw;      // s0
        float* const pitchSlot = &modeCtrl->targetPitch;  // s3
        // Loaded into callee-saved f-regs BEFORE the call.
        const float cfg40 = cfg->yawOffsetDeg;
        const float cfg70 = cfg->pitchMaxUpDeg;
        const float cfg74 = cfg->pitchMaxDownDeg;
        const float cfg78 = cfg->pitchOffsetDeg;

        if (::manager::GAMEUTIL_get_yaw_pitch_by_direction(yawSlot, pitchSlot, &controlBlock->defaultDir[0]) == 1) {
            *yawSlot = ::manager::GAMEUTIL_increase_yaw(*yawSlot, cfg40 * kDegToRad, nullptr);  // a0 = 0
            *pitchSlot = ::manager::GAMEUTIL_increase_pitch_limit_clip(*pitchSlot, cfg78 * kDegToRad, cfg70 * kDegToRad,
                                                                       cfg74 * kDegToRad, nullptr,
                                                                       0);  // a0 = a1 = 0
            ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(&modeCtrl->targetDir[0]),
                                                           *yawSlot, *pitchSlot);
        }
    }

    // Both edges reload the same word (one of them in the taken bnel's delay slot).
    const std::int32_t mode = modeCtrl->resetAxes;

    // The 0x8C-byte by-pointer block at sp+0..sp+0x88.
    alignas(16)::gamecore::CameraYawPitchTrackingBlock blk;
    store(blk.direction, load(modeCtrl->targetDir));
    blk.yaw = modeCtrl->targetYaw;
    blk.pitch = modeCtrl->targetPitch;
    blk.yawStartFlag = (mode != ::gamecore::kInterestDirResetPitch) ? 1 : 0;
    blk.pitchStartFlag = (mode != ::gamecore::kInterestDirResetYaw) ? 1 : 0;

    blk.regionHoldTime = cfg->regionHoldTime;
    blk.yawOuterWidth = cfg->yawOuterWidthDeg * kDegToRad;
    blk.yawInnerWidth = cfg->yawInnerWidthDeg * kDegToRad;
    blk.yawRegionWidth = cfg->yawRegionWidthDeg * kDegToRad;
    blk.yawRateFar0 = cfg->yawRateFar0;
    blk.yawRateNear0 = cfg->yawRateNear0;
    blk.yawBlendRange0 = cfg->yawBlendRange0;
    blk.yawBlendExp0 = cfg->yawBlendExp0;
    blk.yawRateFar1 = cfg->yawRateFar1;
    blk.yawRateNear1 = cfg->yawRateNear1;
    blk.yawBlendRange1 = cfg->yawBlendRange1;
    blk.yawBlendExp1 = cfg->yawBlendExp1;
    // cfg+0x40 is SKIPPED here (it is the yaw step consumed above).
    blk.pitchOuterWidth = cfg->pitchOuterWidthDeg * kDegToRad;
    blk.pitchInnerWidth = cfg->pitchInnerWidthDeg * kDegToRad;
    blk.pitchRegionSize = cfg->pitchRegionSizeDeg * kDegToRad;
    blk.pitchRateFar0 = cfg->pitchRateFar0;
    blk.pitchRateNear0 = cfg->pitchRateNear0;
    blk.pitchBlendRange0 = cfg->pitchBlendRange0;
    blk.pitchBlendExp0 = cfg->pitchBlendExp0;
    blk.pitchRateFar1 = cfg->pitchRateFar1;
    blk.pitchRateNear1 = cfg->pitchRateNear1;
    blk.pitchBlendRange1 = cfg->pitchBlendRange1;
    blk.pitchBlendExp1 = cfg->pitchBlendExp1;
    // cfg+0x70..0x78 are SKIPPED here (the pitch limits consumed above).
    blk.warpDistThresh = cfg->warpDistThresh;
    blk.warpAngleThresh = cfg->warpAngleThresh;
    blk.yawMoving = 0;
    blk.pitchMoving = 0;

    updateCameraYawPitchTracking(controlBlock, modeCtrl->rec04, &blk, cameraman);
    // The block's two trailing words are read BACK -- they are OUT parameters.
    controlBlock->yawMoving = blk.yawMoving;
    controlBlock->pitchMoving = blk.pitchMoving;

    if (modeCtrl->resetState != ::gamecore::kInterestDirResetReleasing)
        return;

    std::uint8_t* const vis = reinterpret_cast<std::uint8_t*>(&controlBlock->targetVisibility);
    const ::gamecore::CameraData* const pose = &controlBlock->camData[2];
    const float eps = kDegToRad;  // f20 still holds the degree factor: one degree

    bool settled;
    if (controlBlock->collisionWarped == 1) {
        settled = true;
    } else if (::gamecore::CAM_is_visible_now_target_visibility(reinterpret_cast<const char*>(vis)) == 0) {
        settled = true;
    } else if (::gamecore::CAM_is_return_cam_posi_target_visibility(reinterpret_cast<const char*>(vis)) == 1) {
        settled = true;
    } else if (mode == ::gamecore::kInterestDirResetPitch) {
        settled = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(pose->pitch, modeCtrl->targetPitch) <= eps;
    } else if (mode == ::gamecore::kInterestDirResetYaw) {
        settled = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(pose->yaw, modeCtrl->targetYaw) <= eps;
    } else if (mode == ::gamecore::kInterestDirResetYawPitch) {
        // The yaw test's `bc1f` short-circuits before the pitch test, so this really is `&&`.
        settled = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(pose->yaw, modeCtrl->targetYaw) <= eps &&
                  ::manager::GAMEUTIL_get_difference_pitch_and_pitch(pose->pitch, modeCtrl->targetPitch) <= eps;
    } else {
        // Every mode outside {1,2,3} settles unconditionally.
        settled = true;
    }
    if (settled)
        modeCtrl->resetState = ::gamecore::kInterestDirResetIdle;
}

extern int getAimTargetObjectPos(void* outPos, const char* srcObj);  // 0x401cfc68

// Exact port of updateCameraAimSpringFromBossInterest (RETAIL GAMECORE 0x401E9380)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CB310 -- control-block look-at spring +0xF20; degrees scaled by 0x3C8EFA35 instead of *pi/180
// UPGRADED: mods -- updateCameraAimSpringFromBossInterest is hookable
inline void updateCameraAimSpringFromBossInterest(::gamecore::CameraControlBlock* controlBlock,
                                                  ::gamecore::BossInterestCameraModeCtrl* modeCtrl, void* cameraman) {
    AOM_MOD_HOOK(updateCameraAimSpringFromBossInterest, controlBlock, modeCtrl, cameraman);
    using namespace vu0;
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35

    std::uint8_t* const aim = reinterpret_cast<std::uint8_t*>(&modeCtrl->targetAcquired);  // s0
    alignas(16) std::uint8_t refPos[16];                                                   // sp+160

    // `lw s2,0(s3)` is the producer call's delay slot, so it runs first.
    const ::gamecore::SCameraBossInterestModeParam* const cfg =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraBossInterestModeParam>(modeCtrl->modeParam);
    const std::int32_t ok = ::gamecore::GAMEUTIL_get_boss_interest_position(refPos, 1);

    // sp+0..sp+0x0F -- the spring's four float parameters, written AFTER the producer returns.
    alignas(16) float springArgs[4];
    springArgs[0] = cfg->aimSpringK1;
    springArgs[1] = cfg->aimSpringK2;
    springArgs[2] = cfg->aimSpringMaxSpeed1;
    springArgs[3] = cfg->aimDirRadius;

    ::gamecore::reset_and_doit_aim_double_spring_interp3D(aim, springArgs, ok, refPos);
    ::gamecore::computeDirectionAndTestCollision(aim, reinterpret_cast<std::uint8_t*>(springArgs), controlBlock);

    // The four callee-saved config floats are read BEFORE the branch.
    const float cfg50 = cfg->yawOffsetDeg;               // f23
    const float cfg80 = cfg->pitchMaxUpDeg;              // f25
    const float cfg84 = cfg->pitchMaxDownDeg;            // f24
    const float cfg88 = cfg->pitchOffsetDeg;             // f22 (delay slot)
    const std::int32_t aimMode = modeCtrl->aimDirValid;  // `lw s0,96(s0)`

    // sp+192 / sp+196: written by GAMEUTIL_get_yaw_pitch_by_direction (MANAGER 0x40206368), which
    // stores both on every path. dir[] at sp+176 stays unwritten when neither call returns 1.
    float yaw;                         // s1 = sp+192
    float pitch;                       // s5 = sp+196
    alignas(16) std::uint8_t dir[16];  // sp+176

    bool seeded = false;  // s6
    if (aimMode == 1) {
        if (::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch,
                                                           reinterpret_cast<const float*>(modeCtrl->aimDir)) == 1) {
            seeded = true;
            yaw = ::manager::GAMEUTIL_increase_yaw(yaw, cfg50 * kDegToRad, nullptr);
            pitch = ::manager::GAMEUTIL_increase_pitch_limit_clip(pitch,
                                                                  cfg88 * kDegToRad,  // f13
                                                                  cfg80 * kDegToRad,  // f14
                                                                  cfg84 * kDegToRad,  // f15
                                                                  nullptr, 0);
            ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(dir), yaw, pitch);
        }
    }
    if (!seeded) {  // `bne s6,zero`
        if (::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch, &controlBlock->defaultDir[0]) == 1) {
            yaw = ::manager::GAMEUTIL_increase_yaw(yaw, 0.0f, nullptr);
            pitch = ::manager::GAMEUTIL_increase_pitch_limit_clip(pitch, 0.0f,
                                                                  cfg80 * kDegToRad,  // f14
                                                                  cfg84 * kDegToRad,  // f15
                                                                  nullptr, 0);
            ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(dir), yaw, pitch);
        }
    }

    // The 0x8C-byte by-pointer block, based at sp+16 here.
    alignas(16)::gamecore::CameraYawPitchTrackingBlock blk;
    store(blk.direction, load(dir));
    blk.yaw = yaw;
    blk.pitch = pitch;
    // Unlike case 2, BOTH flags are the constant 1 here: v1 is 1 on every edge that reaches the
    // block (both incoming edges `addiu v1,zero,1`).
    blk.yawStartFlag = 1;
    blk.pitchStartFlag = 1;

    blk.regionHoldTime = cfg->regionHoldTime;
    blk.yawOuterWidth = (cfg->yawOuterWidthDeg) * kDegToRad;
    blk.yawInnerWidth = (cfg->yawInnerWidthDeg) * kDegToRad;
    blk.yawRegionWidth = (cfg->yawRegionWidthDeg) * kDegToRad;
    blk.yawRateFar0 = cfg->yawRateFar0;
    blk.yawRateNear0 = cfg->yawRateNear0;
    blk.yawBlendRange0 = cfg->yawBlendRange0;
    blk.yawBlendExp0 = cfg->yawBlendExp0;
    blk.yawRateFar1 = cfg->yawRateFar1;
    blk.yawRateNear1 = cfg->yawRateNear1;
    blk.yawBlendRange1 = cfg->yawBlendRange1;
    blk.yawBlendExp1 = cfg->yawBlendExp1;
    // cfg+0x50 is SKIPPED -- it is the yaw step already consumed as f23.
    blk.pitchOuterWidth = (cfg->pitchOuterWidthDeg) * kDegToRad;
    blk.pitchInnerWidth = (cfg->pitchInnerWidthDeg) * kDegToRad;
    blk.pitchRegionSize = (cfg->pitchRegionSizeDeg) * kDegToRad;
    blk.pitchRateFar0 = cfg->pitchRateFar0;
    blk.pitchRateNear0 = cfg->pitchRateNear0;
    blk.pitchBlendRange0 = cfg->pitchBlendRange0;
    blk.pitchBlendExp0 = cfg->pitchBlendExp0;
    blk.pitchRateFar1 = cfg->pitchRateFar1;
    blk.pitchRateNear1 = cfg->pitchRateNear1;
    blk.pitchBlendRange1 = cfg->pitchBlendRange1;
    blk.pitchBlendExp1 = cfg->pitchBlendExp1;
    // cfg+0x80..0x88 are SKIPPED -- the pitch limits already consumed as f25/f24/f22.
    blk.warpDistThresh = cfg->warpDistThresh;
    blk.warpAngleThresh = cfg->warpAngleThresh;
    blk.yawMoving = 0;
    blk.pitchMoving = 0;

    // Unlike case 2 this body does NOT read blk+0x84/0x88 back afterwards.
    updateCameraYawPitchTracking(controlBlock, modeCtrl->rec90, &blk, cameraman);
}

// Exact port of updateCameraAimSpringFromObjectPos (RETAIL GAMECORE 0x401E9698)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CB6D8 -- control-block look-at spring +0xF20; degrees scaled by 0x3C8EFA35 instead of *pi/180
// UPGRADED: mods -- updateCameraAimSpringFromObjectPos is hookable
inline void updateCameraAimSpringFromObjectPos(::gamecore::CameraControlBlock* controlBlock,
                                               ::gamecore::ObjectInterestCameraModeCtrl* modeCtrl, void* cameraman) {
    AOM_MOD_HOOK(updateCameraAimSpringFromObjectPos, controlBlock, modeCtrl, cameraman);
    using namespace vu0;
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35

    std::uint8_t* const aim = reinterpret_cast<std::uint8_t*>(&modeCtrl->targetAcquired);  // s0
    alignas(16) std::uint8_t refPos[16];                                                   // sp+160

    // `lw s2,0(s3)` is the producer call's delay slot, so it runs first.
    const ::gamecore::SCameraBossInterestModeParam* const cfg =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraBossInterestModeParam>(modeCtrl->modeParam);
    // a1 is NEVER written in this prologue, so it is still the trampoline's modeCtrl.
    const std::int32_t ok = getAimTargetObjectPos(refPos, reinterpret_cast<const char*>(modeCtrl));

    alignas(16) float springArgs[4];
    springArgs[0] = cfg->aimSpringK1;
    springArgs[1] = cfg->aimSpringK2;
    springArgs[2] = cfg->aimSpringMaxSpeed1;
    springArgs[3] = cfg->aimDirRadius;

    ::gamecore::reset_and_doit_aim_double_spring_interp3D(aim, springArgs, ok, refPos);
    ::gamecore::computeDirectionAndTestCollision(aim, reinterpret_cast<std::uint8_t*>(springArgs), controlBlock);

    // The four callee-saved config floats are read BEFORE the branch.
    const float cfg50 = cfg->yawOffsetDeg;               // f23
    const float cfg80 = cfg->pitchMaxUpDeg;              // f25
    const float cfg84 = cfg->pitchMaxDownDeg;            // f24
    const float cfg88 = cfg->pitchOffsetDeg;             // f22 (delay slot)
    const std::int32_t aimMode = modeCtrl->aimDirValid;  // `lw s0,96(s0)`

    // sp+192 / sp+196: written by GAMEUTIL_get_yaw_pitch_by_direction (MANAGER 0x40206368), which
    // stores both on every path. dir[] at sp+176 stays unwritten when neither call returns 1.
    float yaw;                         // s1 = sp+192
    float pitch;                       // s5 = sp+196
    alignas(16) std::uint8_t dir[16];  // sp+176

    bool seeded = false;  // s6
    if (aimMode == 1) {
        if (::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch,
                                                           reinterpret_cast<const float*>(&modeCtrl->aimDirX)) == 1) {
            seeded = true;
            yaw = ::manager::GAMEUTIL_increase_yaw(yaw, cfg50 * kDegToRad, nullptr);
            pitch = ::manager::GAMEUTIL_increase_pitch_limit_clip(pitch,
                                                                  cfg88 * kDegToRad,  // f13
                                                                  cfg80 * kDegToRad,  // f14
                                                                  cfg84 * kDegToRad,  // f15
                                                                  nullptr, 0);
            ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(dir), yaw, pitch);
        }
    }
    if (!seeded) {  // `bne s6,zero`
        if (::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch, &controlBlock->defaultDir[0]) == 1) {
            yaw = ::manager::GAMEUTIL_increase_yaw(yaw, 0.0f, nullptr);
            pitch = ::manager::GAMEUTIL_increase_pitch_limit_clip(pitch, 0.0f,
                                                                  cfg80 * kDegToRad,  // f14
                                                                  cfg84 * kDegToRad,  // f15
                                                                  nullptr, 0);
            ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(dir), yaw, pitch);
        }
    }

    // The 0x8C-byte by-pointer block, based at sp+16 here.
    alignas(16)::gamecore::CameraYawPitchTrackingBlock blk;
    store(blk.direction, load(dir));
    blk.yaw = yaw;
    blk.pitch = pitch;
    // Unlike case 2, BOTH flags are the constant 1 here: v1 is 1 on every edge that reaches the
    // block (both incoming edges `addiu v1,zero,1`).
    blk.yawStartFlag = 1;
    blk.pitchStartFlag = 1;

    blk.regionHoldTime = cfg->regionHoldTime;
    blk.yawOuterWidth = (cfg->yawOuterWidthDeg) * kDegToRad;
    blk.yawInnerWidth = (cfg->yawInnerWidthDeg) * kDegToRad;
    blk.yawRegionWidth = (cfg->yawRegionWidthDeg) * kDegToRad;
    blk.yawRateFar0 = cfg->yawRateFar0;
    blk.yawRateNear0 = cfg->yawRateNear0;
    blk.yawBlendRange0 = cfg->yawBlendRange0;
    blk.yawBlendExp0 = cfg->yawBlendExp0;
    blk.yawRateFar1 = cfg->yawRateFar1;
    blk.yawRateNear1 = cfg->yawRateNear1;
    blk.yawBlendRange1 = cfg->yawBlendRange1;
    blk.yawBlendExp1 = cfg->yawBlendExp1;
    // cfg+0x50 is SKIPPED -- it is the yaw step already consumed as f23.
    blk.pitchOuterWidth = (cfg->pitchOuterWidthDeg) * kDegToRad;
    blk.pitchInnerWidth = (cfg->pitchInnerWidthDeg) * kDegToRad;
    blk.pitchRegionSize = (cfg->pitchRegionSizeDeg) * kDegToRad;
    blk.pitchRateFar0 = cfg->pitchRateFar0;
    blk.pitchRateNear0 = cfg->pitchRateNear0;
    blk.pitchBlendRange0 = cfg->pitchBlendRange0;
    blk.pitchBlendExp0 = cfg->pitchBlendExp0;
    blk.pitchRateFar1 = cfg->pitchRateFar1;
    blk.pitchRateNear1 = cfg->pitchRateNear1;
    blk.pitchBlendRange1 = cfg->pitchBlendRange1;
    blk.pitchBlendExp1 = cfg->pitchBlendExp1;
    // cfg+0x80..0x88 are SKIPPED -- the pitch limits already consumed as f25/f24/f22.
    blk.warpDistThresh = cfg->warpDistThresh;
    blk.warpAngleThresh = cfg->warpAngleThresh;
    blk.yawMoving = 0;
    blk.pitchMoving = 0;

    // Unlike case 2 this body does NOT read blk+0x84/0x88 back afterwards.
    updateCameraYawPitchTracking(controlBlock, modeCtrl->rec90, &blk, cameraman);
}

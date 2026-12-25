#pragma once
#include "camera_decls.h"
#include "camera_yaw_pitch_tracking_block_struct.h"
#include "cameraman_struct.h"
#include "../game_util/game_main_loop.h"
#include "camera_control_block_struct.h"
#include "game_camera_struct.h"
#include "aim_angle_rot_struct.h"

inline int32_t get_cur_attr_camera_default_angle(::gamecore::CameraDefaultAngle* defaultAngle);
inline int32_t get_attr_camera_target_lost_angle(const int32_t* lostAngle);

namespace gamecore {
// Exact port of CAM_doit_view_cut_avoid_cntrl (RETAIL GAMECORE 0x401DF348)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C0770 -- a hold timer at +0x4 gates state 1 -> 2; 85 deg is 0x3FBDE44E
// UPGRADED: mods -- CAM_doit_view_cut_avoid_cntrl is hookable
inline void CAM_doit_view_cut_avoid_cntrl(float deltaTime, int32_t* viewCutWork,
                                          ::gamecore::CameraControlBlock* cameraWork, int32_t* camParams) {
    AOM_MOD_HOOK(CAM_doit_view_cut_avoid_cntrl, deltaTime, viewCutWork, cameraWork, camParams);
    constexpr float kPos85 = 1.4835298f;  // 0x3FBDE44E
    constexpr float kNeg85 = -1.4835298f;

    char* vc = reinterpret_cast<char*>(viewCutWork);
    int32_t params = *camParams;
    ViewCutAvoidCntrl* const vcObj = reinterpret_cast<ViewCutAvoidCntrl*>(vc);

    if (cameraWork->collisionWarped == 1) {
        vcObj->state = 0;
        vcObj->elapsed = 0.0f;
        vcObj->holdTime = 0.0f;

        vcObj->yawRot.pitchMode = 0;
        vcObj->yawRot.rotating = 0;
        vcObj->yawRot.reached = 0;
        vcObj->yawRot.clipMaxRotVel = -1.0f;
        vcObj->yawRot.yawShortestRotFlag = 1;
        vcObj->yawRot.pitchBoundPos = kPos85;
        vcObj->yawRot.pitchBoundNeg = kNeg85;
        vcObj->yawRot.pitchAllowCross = 1;
        vcObj->yawRot.interpReset = 0;
        ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(
            reinterpret_cast<uint8_t*>(&reinterpret_cast<ViewCutAvoidCntrl*>(vc)->yawRot.interp));
        ::manager::GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(
            reinterpret_cast<int32_t*>(&reinterpret_cast<ViewCutAvoidCntrl*>(vc)->yawRot.interp), 1);
        vcObj->yawRot.pitchMode = 0;
        CAM_reset_aim_angle_rot(reinterpret_cast<char*>(&reinterpret_cast<ViewCutAvoidCntrl*>(vc)->yawRot));

        vcObj->pitchRot.pitchMode = 0;
        vcObj->pitchRot.clipMaxRotVel = -1.0f;
        vcObj->pitchRot.pitchBoundPos = kPos85;
        vcObj->pitchRot.pitchBoundNeg = kNeg85;
        vcObj->pitchRot.rotating = 0;
        vcObj->pitchRot.reached = 0;
        vcObj->pitchRot.yawShortestRotFlag = 1;
        vcObj->pitchRot.pitchAllowCross = 1;
        vcObj->pitchRot.interpReset = 0;
        ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(
            reinterpret_cast<uint8_t*>(&reinterpret_cast<ViewCutAvoidCntrl*>(vc)->pitchRot.interp));
        ::manager::GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(
            reinterpret_cast<int32_t*>(&reinterpret_cast<ViewCutAvoidCntrl*>(vc)->pitchRot.interp), 1);
        vcObj->pitchRot.pitchMode = 1;
        CAM_reset_aim_angle_rot(reinterpret_cast<char*>(&reinterpret_cast<ViewCutAvoidCntrl*>(vc)->pitchRot));
        return;
    }

    int32_t state = vcObj->state;
    bool special =
        ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(params))->viewCutMode ==
        kCameraViewCutDelayed;

    if (state == 1) {
        if (!special) {
            state = 2;
            vcObj->state = 2;
        } else {
            float held = vcObj->holdTime + deltaTime;
            vcObj->holdTime = held;
            if (cameraWork->targetVisibility.visibleWord == 0 && 0.25f <= held) {
                state = 2;
                vcObj->state = 2;
            }
        }
        if (state == 2) {
            vcObj->elapsed = 0.0f;
        }
        return;
    }

    if (special && cameraWork->targetVisibility.visibleWord != 0) {
        vcObj->state = 1;
        vcObj->holdTime = 0.0f;
        vcObj->elapsed = 0.0f;
        return;
    }

    if (state != 2) {
        return;
    }
    float elapsed = vcObj->elapsed + deltaTime;
    vcObj->elapsed = elapsed;
    if (::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(params))
                ->viewCutYawInterpNegScale <= elapsed &&
        ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(params))
                ->viewCutPitchInterpNegScale <= elapsed) {
        vcObj->state = 0;
        vcObj->holdTime = 0.0f;
        vcObj->elapsed = 0.0f;
    }
}

// Exact port of blendRatioSaturated (PREVIEW GAMECORE 0x401C33C8)
// Name invented: not in the binary
// UPGRADED: mods -- blendRatioSaturated is hookable
// unnamed static, whole body (8 instructions):
inline float blendRatioSaturated(float value, float range) {
    AOM_MOD_HOOK(blendRatioSaturated, value, range);
    if (range <= value) {  // 401c33c8 c.ole.s f13,f12 / 401c33d4 bc1t
        return 1.0f;       // 401c33cc/d0
    }
    return ::vu0::ps2_div(value, range);  // 401c33e4 div.s f0,f12,f13
}

// Exact port of clearAimAngleDirection (PREVIEW GAMECORE 0x401C3420)
// Name invented: not in the binary
// UPGRADED: mods -- clearAimAngleDirection is hookable
// unnamed static, whole body (2 instructions):
inline void clearAimAngleDirection(int32_t* work) {
    AOM_MOD_HOOK(clearAimAngleDirection, work);
    work[1] = 0;  // 401c3424 sw zero,4(a0)
}

// Exact port of clampAndDispatchAngle (RETAIL GAMECORE 0x401E2098)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C3428 -- the minimum width is 0x3D0EFA35 (preview 0x3D0EFA34)
// UPGRADED: mods -- clampAndDispatchAngle is hookable
inline int32_t clampAndDispatchAngle(int32_t* work, float angle, float aimAngle, float widthOuter, float widthInner) {
    AOM_MOD_HOOK(clampAndDispatchAngle, work, angle, aimAngle, widthOuter, widthInner);
    if (work[1] != 0) {
        return 0;
    }
    if (widthOuter - widthInner < 0.034906585f) {
        widthOuter = widthInner + 0.034906585f;
    }
    if (CAM_is_inside_of_region_aim_angle_rot(nullptr, nullptr, work, angle, aimAngle, widthOuter) != 0) {
        return 0;
    }
    update_direction_state(angle, aimAngle, work, true);
    return 1;
}

// Exact port of viewCutAngleStepper (PREVIEW GAMECORE 0x401BF238)
// Name invented: not in the binary
// UPGRADED: mods -- viewCutAngleStepper is hookable
// unnamed static, 0x401BF238..0x401BF3C0 (99 instructions
inline int32_t viewCutAngleStepper(float* outAngle, int32_t* work, float angle, float step, float aimAngle) {
    AOM_MOD_HOOK(viewCutAngleStepper, outAngle, work, angle, step, aimAngle);
    AimAngleRot* const rot = reinterpret_cast<AimAngleRot*>(work);
    *outAngle = angle;  // 401bf268 swc1 f20,0(s2)

    if (rot->pitchMode == 0) {               // 401bf26c/70 lw v0,0(s0) / bne
        int32_t dir;                         // s1
        if (rot->yawShortestRotFlag == 1) {  // 401bf278/7c/80 lw v0,16(s0)
            rot->rotating = 1;               // 401bf288 sw v1,4(s0)
            dir = 1;                         // 401bf290 addiu s1,zero,1
        } else {
            dir = rot->rotating;  // 401bf284 lw s1,4(s0)
            if (dir == 1) {       // 401bf298 bne s1,v1
                // f12 = angle, f13 = 1.0f (0x3f800000 built 401bf2a0/a4), f14 = aimAngle,
                // a0 = 0 (401bf2ac) -> no out-angle.  Returns +1 / -1 / 0.
                int32_t r =
                    ::manager::GAMEUTIL_inc_or_dec_for_near_to_aim_yaw(angle, 1.0f, aimAngle, nullptr);  // 401bf2a8
                if (r == 1) {           // 401bf2b4 bne v1,s1 (s1 == 1)
                    dir = 2;            // 401bf2c0
                    rot->rotating = 2;  // 401bf2bc/c8
                } else if (r == -1) {   // 401bf2d0 bnel v1,v0 (v0 == -1)
                    dir = 3;            // 401bf2dc
                    rot->rotating = 3;  // 401bf2d8/e4
                } else {
                    rot->rotating = 0;  // 401bf2d4 (bnel delay, taken)
                    dir = 0;            // 401bf2e8 daddu s1,zero,zero
                }
            }
        }

        if (dir == 1) {  // 401bf2f0
            // f12 = angle, f13 = step, f14 = aimAngle, a0 = out.  Return discarded here.
            ::manager::GAMEUTIL_inc_or_dec_for_near_to_aim_yaw(angle, step, aimAngle, outAngle);  // 401bf304
        } else if (dir == 2) {                                                                    // 401bf318
            // a0 = 0 (401bf334) -> the int* outChanged slot is null; f12 = angle, f13 = +step.
            *outAngle = ::manager::GAMEUTIL_increase_yaw(angle, step, nullptr);   // 401bf338/44
        } else if (dir == 3) {                                                    // 401bf328
            *outAngle = ::manager::GAMEUTIL_increase_yaw(angle, -step, nullptr);  // 401bf330 neg.s
        } else {
        }

        // 401bf350..401bf37c tail jump: f12 = angle (f20), f13 = *out (401bf364 lwc1 f13,0(a0)),
        // f14 = aimAngle (f22), a0 = out.
        return ::manager::GAMEUTIL_is_reach_aim_yaw_angle(angle, *outAngle, aimAngle, outAngle);
    }

    ::manager::GAMEUTIL_inc_or_dec_for_near_to_aim_pitch(angle, step, aimAngle, rot->pitchBoundPos, rot->pitchBoundNeg,
                                                         outAngle,
                                                         rot->pitchAllowCross);  // 401bf388
    // 401bf390..401bf3c0 tail jump, same register shape as the yaw arm.
    return ::manager::GAMEUTIL_is_reach_aim_pitch_angle(angle, *outAngle, aimAngle, outAngle);
}

// Exact port of CAM_doit_aim_angle_rot (RETAIL GAMECORE 0x401DD3E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BEEE8 -- degrees convert by one multiply by 0x3C8EFA35, not *PI/180
// UPGRADED: mods -- CAM_doit_aim_angle_rot is hookable
inline float CAM_doit_aim_angle_rot(float angle, float aimAngle, float widthOuter, float widthInner, float rateFarDeg,
                                    float rateNearDeg, float blendRangeDeg, float blendExponent, float deltaTime,
                                    int32_t* work, int32_t startFlag) {
    AOM_MOD_HOOK(CAM_doit_aim_angle_rot, angle, aimAngle, widthOuter, widthInner, rateFarDeg, rateNearDeg,
                 blendRangeDeg, blendExponent, deltaTime, work, startFlag);
    constexpr float kDegToRad = 0.017453292f;  // 0x3C8EFA35

    uint8_t* interp = reinterpret_cast<uint8_t*>(&reinterpret_cast<::gamecore::AimAngleRot*>(work)->interp);

    float result = angle;
    int32_t state;

    if (startFlag == 1 && work[8] == 0) {
        ::manager::GAMEUTIL_doit_interp_ratio_cntrl(deltaTime, reinterpret_cast<int32_t*>(interp));
    } else {
        float back = ::manager::GAMEUTIL_doit_interp_ratio_cntrl(-deltaTime, reinterpret_cast<int32_t*>(interp));
        if (back <= 0.0f) {
            work[8] = 0;
            ::manager::GAMEUTIL_reset_interp_ratio_cntrl(reinterpret_cast<int32_t*>(interp));
        }
    }

    clampAndDispatchAngle(work, angle, aimAngle, widthOuter, widthInner);

    if (work[1] == 0) {
        work[2] = 1;
        state = 0;
    } else {
        work[2] = 0;

        // f14 is the fourth float (widthInner), not the third.
        float regionHigh;
        float regionLow;
        int32_t inside =
            CAM_is_inside_of_region_aim_angle_rot(&regionHigh, &regionLow, work, angle, aimAngle, widthInner);

        if (inside == 1) {
            work[2] = inside;
            work[1] = 0;
            state = 0;
        } else {
            float t = ::manager::GAMEUTIL_get_interp_ratio_interp_ratio_cntrl(interp);
            float scaledNear = t * rateNearDeg;
            float scaledFar = t * rateFarDeg;

            float closer = select_closer_value(regionHigh, regionLow, angle, work);

            float rate;
            if (work[0] == 0) {
                float halfRange = blendRangeDeg * 0.5f;
                float nearRad = scaledNear * kDegToRad;
                float farRad = scaledFar * kDegToRad;
                halfRange = halfRange * kDegToRad;
                float diff = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(angle, closer);
                float span = farRad - nearRad;
                float ratio = blendRatioSaturated(diff, halfRange);
                float p = ::kernel::powf(ratio, blendExponent);
                rate = nearRad + span * p;
            } else {
                float halfRange = blendRangeDeg * 0.5f;
                float farRad = scaledFar * kDegToRad;
                float nearRad = scaledNear * kDegToRad;
                halfRange = halfRange * kDegToRad;
                float diff = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(angle, closer);
                float ratio = 1.0f;
                if (!(halfRange <= diff)) {
                    ratio = ::vu0::ps2_div(diff, halfRange);
                }
                float p = ::kernel::powf(ratio, blendExponent);
                rate = nearRad + (farRad - nearRad) * p;
            }

            float rateClamp = *reinterpret_cast<const float*>(&work[3]);
            if (0.0f <= rateClamp) {
                if (rateClamp < rate) {
                    rate = rateClamp;
                }
            }
            int32_t reached = viewCutAngleStepper(&result, work, angle, rate * deltaTime, closer);

            if (reached == 1) {
                work[2] = reached;
                work[1] = 0;
            }

            float tail = ::manager::GAMEUTIL_get_interp_ratio_interp_ratio_cntrl(interp);
            if (tail <= 0.0f) {
                work[1] = 0;
                state = 0;
            } else {
                state = work[1];
            }
        }
    }

    if (state == 0) {
        if (work[2] == 1) {
            clearAimAngleDirection(work);
            work[8] = 0;
            ::manager::GAMEUTIL_reset_interp_ratio_cntrl(reinterpret_cast<int32_t*>(interp));
        }
    }
    // The return is the stack slot viewCutAngleStepper writes through its out-pointer.
    return result;
}

// Exact port of CAM_get_update_yaw_by_view_cut_avoid_cntrl (RETAIL GAMECORE 0x401E1A60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2E08 -- the view-cut control's fields after +0x8 sit 4 bytes later
// UPGRADED: mods -- CAM_get_update_yaw_by_view_cut_avoid_cntrl is hookable
inline float CAM_get_update_yaw_by_view_cut_avoid_cntrl(float angle, float aimAngle, float deltaTime,
                                                        int32_t* viewCutWords, int32_t controlBlockAddr,
                                                        int32_t* camParamsRef) {
    AOM_MOD_HOOK(CAM_get_update_yaw_by_view_cut_avoid_cntrl, angle, aimAngle, deltaTime, viewCutWords, controlBlockAddr,
                 camParamsRef);
    ViewCutAvoidCntrl* const viewCut = reinterpret_cast<ViewCutAvoidCntrl*>(viewCutWords);
    int32_t camParams = *camParamsRef;
    int32_t viewCutState = *viewCutWords;
    int32_t* aimRot = reinterpret_cast<int32_t*>(&viewCut->yawRot);

    if (viewCut->yawRot.interpReset == 0) {
        ::manager::GAMEUTIL_set_param_extend_interp_ratio_cntrl(
            reinterpret_cast<uint8_t*>(&viewCut->yawRot.interp), viewCut->yawInterpStart,
            ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
                ->viewCutYawInterpDuration,
            ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
                ->viewCutYawInterpNegScale);
    }

    return CAM_doit_aim_angle_rot(
        angle, aimAngle, 0.0f, 0.0f,
        ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
            ->viewCutYawRateFarDeg,
        ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
            ->viewCutYawRateNearDeg,
        ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
            ->viewCutYawBlendRangeDeg,
        ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
            ->viewCutYawBlendExponent,
        deltaTime, aimRot, (viewCutState == 1) ? 1 : 0);
}

// Exact port of CAM_get_update_pitch_by_view_cut_avoid_cntrl (RETAIL GAMECORE 0x401E1B18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2EC0 -- retail view-cut control and control-block offsets
// UPGRADED: mods -- CAM_get_update_pitch_by_view_cut_avoid_cntrl is hookable
inline float CAM_get_update_pitch_by_view_cut_avoid_cntrl(float angle, float aimAngle, float deltaTime,
                                                          int32_t* viewCutWords,
                                                          ::gamecore::CameraControlBlock* controlBlock,
                                                          int32_t* camParamsRef) {
    AOM_MOD_HOOK(CAM_get_update_pitch_by_view_cut_avoid_cntrl, angle, aimAngle, deltaTime, viewCutWords, controlBlock,
                 camParamsRef);
    ViewCutAvoidCntrl* const viewCut = reinterpret_cast<ViewCutAvoidCntrl*>(viewCutWords);
    bool useDefaultAngle = false;
    int32_t camParams = *camParamsRef;
    int32_t viewCutState = *viewCutWords;
    int32_t* aimRot = reinterpret_cast<int32_t*>(&viewCut->pitchRot);

    if (viewCutState == 1) {
        int32_t curAttr = ::get_cur_attr_camera_default_angle(&controlBlock->defaultAngle);
        if (curAttr != 2) {
            useDefaultAngle = true;
        } else {
            int32_t lostAttr =
                ::get_attr_camera_target_lost_angle(reinterpret_cast<const int32_t*>(&controlBlock->targetLostAngle));
            if (lostAttr == curAttr) {
                useDefaultAngle = true;
            }
        }
    }

    if (aimRot[8] == 0) {
        ::manager::GAMEUTIL_set_param_extend_interp_ratio_cntrl(
            reinterpret_cast<uint8_t*>(&viewCut->pitchRot.interp), viewCut->pitchInterpStart,
            ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
                ->viewCutPitchInterpDuration,
            ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
                ->viewCutPitchInterpNegScale);
    }

    return CAM_doit_aim_angle_rot(
        angle, aimAngle, 0.0f, 0.0f,
        ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
            ->viewCutPitchRateFarDeg,
        ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
            ->viewCutPitchRateNearDeg,
        ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
            ->viewCutPitchBlendRangeDeg,
        ::kernel::ps2mem::ps2ptr<const SCameraNormalModeParam>(static_cast<std::uint32_t>(camParams))
            ->viewCutPitchBlendExponent,
        deltaTime, aimRot, useDefaultAngle);
}

// Exact port of driveAimRotationInterp (PREVIEW GAMECORE 0x401CF850)
// Name invented: not in the binary
// UPGRADED: mods -- driveAimRotationInterp is hookable
inline void driveAimRotationInterp(float* outYaw, float* outPitch, char* aimRotContext,
                                   CameraYawPitchTrackingBlock* configBlock, std::int32_t* dataSourceRaw) {
    AOM_MOD_HOOK(driveAimRotationInterp, outYaw, outPitch, aimRotContext, configBlock, dataSourceRaw);
    ::gamecore::CameraControlBlock* const dataSource = reinterpret_cast<::gamecore::CameraControlBlock*>(dataSourceRaw);
    int mode = reinterpret_cast<const ::gamecore::CameraAimTrackWork*>(aimRotContext)->aimRegionHeld;

    // Select rate params for yaw based on mode
    float rateFarYaw, rateNearYaw, blendRangeYaw, blendExpYaw;
    if (mode == 0) {
        // 0x401cf8a8..0x401cf8b8: loads from s0+0x30..0x3c
        rateFarYaw = configBlock->yawRateFar0;        // +0x30
        rateNearYaw = configBlock->yawRateNear0;      // +0x34
        blendRangeYaw = configBlock->yawBlendRange0;  // +0x38
        blendExpYaw = configBlock->yawBlendExp0;      // +0x3c
    } else {
        // 0x401cf8c0..0x401cf8cc: loads from s0+0x40..0x4c
        rateFarYaw = configBlock->yawRateFar1;        // +0x40
        rateNearYaw = configBlock->yawRateNear1;      // +0x44
        blendRangeYaw = configBlock->yawBlendRange1;  // +0x48
        blendExpYaw = configBlock->yawBlendExp1;      // +0x4c
    }

    // 0x401cf8d0..0x401cf8e0: CAM_set_interp_param_aim_rot_common(aimRotContext, 0.0f, 0.8f)
    CAM_set_interp_param_aim_rot_common(aimRotContext, 0.0f, 0.8f);

    // 0x401cf8e8..0x401cf918: call CAM_doit_aim_angle_rot for yaw
    float yawResult = CAM_doit_aim_angle_rot(dataSource->camData[1].yaw,  // f12: angle from dataSource+0xd0
                                             configBlock->yaw,            // f13: aimAngle from configBlock+0x10
                                             configBlock->yawOuterWidth,  // f14: widthOuter from configBlock+0x24
                                             configBlock->yawInnerWidth,  // f15: widthInner from configBlock+0x28
                                             rateFarYaw, rateNearYaw, blendRangeYaw, blendExpYaw,
                                             cameraFrameDelta(),  // lwc1 f0,-22160(s5)
                                             reinterpret_cast<std::int32_t*>(aimRotContext),
                                             configBlock->yawStartFlag);  // startFlag from configBlock+0x18

    // 0x401cf91c: store result to outYaw
    *outYaw = yawResult;

    // Second pass: pitch
    char* pitchAimRot = aimRotContext + 0x44;  // s4 = s1 + 0x44

    // Select rate params for pitch based on mode
    float rateFarPitch, rateNearPitch, blendRangePitch, blendExpPitch;
    if (mode == 0) {
        // 0x401cf93c..0x401cf94c: loads from s0+0x5c..0x68
        rateFarPitch = configBlock->pitchRateFar0;        // +0x5c
        rateNearPitch = configBlock->pitchRateNear0;      // +0x60
        blendRangePitch = configBlock->pitchBlendRange0;  // +0x64
        blendExpPitch = configBlock->pitchBlendExp0;      // +0x68
    } else {
        // 0x401cf950..0x401cf95c: loads from s0+0x6c..0x78
        rateFarPitch = configBlock->pitchRateFar1;        // +0x6c
        rateNearPitch = configBlock->pitchRateNear1;      // +0x70
        blendRangePitch = configBlock->pitchBlendRange1;  // +0x74
        blendExpPitch = configBlock->pitchBlendExp1;      // +0x78
    }

    // 0x401cf960: CAM_set_interp_param_aim_rot_common(pitchAimRot, 0.0f, 0.8f)
    CAM_set_interp_param_aim_rot_common(pitchAimRot, 0.0f, 0.8f);

    // 0x401cf968..0x401cf998: call CAM_doit_aim_angle_rot for pitch
    float pitchResult = CAM_doit_aim_angle_rot(dataSource->camData[1].pitch,  // f12: angle from dataSource+0xd4
                                               configBlock->pitch,            // f13: aimAngle from configBlock+0x14
                                               configBlock->pitchOuterWidth,  // f14: widthOuter from configBlock+0x50
                                               configBlock->pitchInnerWidth,  // f15: widthInner from configBlock+0x54
                                               rateFarPitch, rateNearPitch, blendRangePitch, blendExpPitch,
                                               cameraFrameDelta(),  // lwc1 f0,-22160(s5)
                                               reinterpret_cast<std::int32_t*>(pitchAimRot),
                                               configBlock->pitchStartFlag);  // startFlag from configBlock+0x1c

    // 0x401cf99c: store result to outPitch
    *outPitch = pitchResult;
}
}  // namespace gamecore

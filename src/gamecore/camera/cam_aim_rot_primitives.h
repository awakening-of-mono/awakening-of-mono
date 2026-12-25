#pragma once
#include "camera_decls.h"
#include "cameraman_struct.h"
#include "cam_target_accessors.h"
#include "../game_util/status_manager.h"
#include "../game_util/record_info.h"
#include "camera_control_block_struct.h"
#include "game_camera_struct.h"
#include "aim_angle_rot_struct.h"
#include "../../manager/motion/motion_kind_struct.h"

namespace gamecore {
inline void clearAimAngleDirection(int32_t* work);           // body: cam_view_cut_avoid_cntrl.h:245
inline float blendRatioSaturated(float value, float range);  // body: cam_view_cut_avoid_cntrl.h
}

namespace manager {
inline void ConvertFromCollisionPointToDynamics(void* outDynamics, const void* collisionPoint);
}  // namespace manager

namespace gamecore {

// Exact port of CAM_set_interp_param_aim_rot_common (PREVIEW GAMECORE 0x401C22A0) — the whole function:
// UPGRADED: mods -- CAM_set_interp_param_aim_rot_common is hookable
inline void CAM_set_interp_param_aim_rot_common(char* aimRot, float startTime, float duration) {
    AOM_MOD_HOOK(CAM_set_interp_param_aim_rot_common, aimRot, startTime, duration);
    AimAngleRot* const rot = reinterpret_cast<AimAngleRot*>(aimRot);
    if (rot->interpReset == 0) {
        ::manager::GAMEUTIL_set_param_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(&rot->interp), startTime, duration);
    }
}

// Exact port of CAM_set_interp_param_extend_aim_rot_common (PREVIEW GAMECORE 0x401C22D0) — same shape:
// UPGRADED: mods -- CAM_set_interp_param_extend_aim_rot_common is hookable
inline void CAM_set_interp_param_extend_aim_rot_common(char* aimRot, float startTime, float duration,
                                                       float negTimeScale) {
    AOM_MOD_HOOK(CAM_set_interp_param_extend_aim_rot_common, aimRot, startTime, duration, negTimeScale);
    AimAngleRot* const rot = reinterpret_cast<AimAngleRot*>(aimRot);
    if (rot->interpReset == 0) {
        ::manager::GAMEUTIL_set_param_extend_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(&rot->interp), startTime,
                                                                duration, negTimeScale);
    }
}

// Exact port of CAM_reset_aim_angle_rot (PREVIEW GAMECORE 0x401C23A8):
// UPGRADED: mods -- CAM_reset_aim_angle_rot is hookable
inline void CAM_reset_aim_angle_rot(char* aimAngleRot) {
    AOM_MOD_HOOK(CAM_reset_aim_angle_rot, aimAngleRot);
    clearAimAngleDirection(reinterpret_cast<int32_t*>(aimAngleRot));  // 0x401c23b4 jal → 0x401C3420
    reinterpret_cast<AimAngleRot*>(aimAngleRot)->interpReset = 0;
    ::manager::GAMEUTIL_reset_interp_ratio_cntrl(
        reinterpret_cast<int32_t*>(&reinterpret_cast<AimAngleRot*>(aimAngleRot)->interp));
}

// Exact port of CAM_is_inside_of_region_aim_angle_rot (PREVIEW GAMECORE 0x401C23D8) — the whole function:
// UPGRADED: mods -- CAM_is_inside_of_region_aim_angle_rot is hookable
inline int32_t CAM_is_inside_of_region_aim_angle_rot(float* outMax, float* outMin, const int32_t* mode, float value,
                                                     float center, float width) {
    AOM_MOD_HOOK(CAM_is_inside_of_region_aim_angle_rot, outMax, outMin, mode, value, center, width);
    if (*mode == 0) {
        return static_cast<int32_t>(::manager::GAMEUTIL_is_inside_of_region_yaw(value, center, width, outMax, outMin));
    }
    return static_cast<int32_t>(::manager::GAMEUTIL_is_inside_of_region_pitch(value, center, width, outMax, outMin));
}

// Exact port of CAM_get_motion_kind_follow_rot_axis_attr_target (PREVIEW GAMECORE 0x401C2570) —
// UPGRADED: mods -- CAM_get_motion_kind_follow_rot_axis_attr_target is hookable
inline uint32_t CAM_get_motion_kind_follow_rot_axis_attr_target(void* camTarget) {
    AOM_MOD_HOOK(CAM_get_motion_kind_follow_rot_axis_attr_target, camTarget);
    uint32_t groundObj = ::CAM_get_ground_contact_obj(camTarget);
    if (groundObj == 0) {
        return 1;
    }
    intptr_t motionKind = ::manager::GAMEUTIL_get_motion_kind(static_cast<int32_t>(groundObj));
    if (motionKind == 0) {
        return 1;
    }
    return static_cast<uint32_t>(reinterpret_cast<const ::manager::MotionKind*>(motionKind)->cameraFlags) &
           ::manager::kMotionCameraFollowRotAxisMask;
}

// Exact port of CAM_get_motion_kind_interp_timer_target (RETAIL GAMECORE 0x401E1238)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2500 -- the CAM target interp ratio control is at +0x8
// UPGRADED: mods -- CAM_get_motion_kind_interp_timer_target is hookable
inline float CAM_get_motion_kind_interp_timer_target(char* motionWork) {
    AOM_MOD_HOOK(CAM_get_motion_kind_interp_timer_target, motionWork);
    return ::manager::GAMEUTIL_get_interp_timer_interp_ratio_cntrl(
        reinterpret_cast<const uint8_t*>(reinterpret_cast<const CameraTarget*>(motionWork)->interpRatioCntrl08));
}

// Exact port of CAM_get_motion_kind_interp_ratio_target (RETAIL GAMECORE 0x401E1250)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2518 -- the CAM target interp ratio control is at +0x8
// UPGRADED: mods -- CAM_get_motion_kind_interp_ratio_target is hookable
inline float CAM_get_motion_kind_interp_ratio_target(char* motionWorkRaw) {
    AOM_MOD_HOOK(CAM_get_motion_kind_interp_ratio_target, motionWorkRaw);
    ::gamecore::CameraTarget* const motionWork = reinterpret_cast<::gamecore::CameraTarget*>(motionWorkRaw);
    return ::manager::GAMEUTIL_get_interp_ratio_interp_ratio_cntrl(motionWork->interpRatioCntrl08);
}

// Exact port of CAM_constructor_look_at_spring (PREVIEW GAMECORE 0x401C3178):
// UPGRADED: mods -- CAM_constructor_look_at_spring is hookable
inline void CAM_constructor_look_at_spring(::gamecore::CameraLookAtSpring* lookAtSpring) {
    AOM_MOD_HOOK(CAM_constructor_look_at_spring, lookAtSpring);
    ::manager::constructor_double_spring_interp_cntrl3D(0x1.0624dcp-10f, 0.0f, lookAtSpring->spring[0]);
    ::manager::constructor_double_spring_interp_cntrl3D(0x1.0624dcp-10f, 0.0f, lookAtSpring->spring[1]);

    // GAMECORE .data 0x4020F2F0, read out of the PREVIEW image (see note above).
    const float initialValue[4] = {2.0f, 2.0f, 2.0f, 0.0f};
    ::manager::reset_double_spring_interp_cntrl3D(lookAtSpring->spring[1], initialValue);
}

// Exact port of CAM_constructor_target (RETAIL GAMECORE 0x401E0F08)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2408 -- the 0x2E4-byte target: no INVALID_OBJ words, vectors or interp value
// UPGRADED: mods -- CAM_constructor_target is hookable
inline void CAM_constructor_target(uint32_t* targetWords, ::kernel::Partition partition) {
    AOM_MOD_HOOK(CAM_constructor_target, targetWords, partition);
    ::gamecore::CameraTarget* const tgt = reinterpret_cast<::gamecore::CameraTarget*>(targetWords);
    tgt->targetObj = 0;
    tgt->motionKindChange = 0;
    ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(tgt->interpRatioCntrl08);
    tgt->prevBlendValid = 0;
    tgt->blendValid = 0;
    tgt->motionKind = 0;
    tgt->ridingObj = 0;
    GAMEUTIL_init_record_info(tgt->recordInfo, 4, 0x1e, partition, 0);
}

extern "C" void GAMEUTIL_constructor_position_filter(uint8_t* work);

// Exact port of CAM_constructor_target_visibility (PREVIEW GAMECORE 0x401C27F8) — the whole function, every
// UPGRADED: mods -- CAM_constructor_target_visibility is hookable
inline void CAM_constructor_target_visibility(::gamecore::CameraTargetVisibility* visibility) {
    AOM_MOD_HOOK(CAM_constructor_target_visibility, visibility);
    auto* filterPtr = visibility->ratio110;

    // 0x401c280c `jal 0x00109860` with a0 = s0 = visibility; the delay slot 0x401c2810
    // `addiu s1,s0,272` computes filterPtr for LATER use and does not change a0.  The
    // previous zero-argument call dropped the object pointer entirely.
    GAMEUTIL_constructor_position_filter(reinterpret_cast<uint8_t*>(visibility));

    visibility->returnFilterActive = 0;
    // The inlined body of GAMEUTIL_reset_status_manager.
    GAMEUTIL_reset_status_manager(visibility->status, 0);

    visibility->visibleWord = 0;

    ::manager::GAMEUTIL_reset_collision_info(reinterpret_cast<int32_t*>(&visibility->collisionInfo));
    ::manager::GAMEUTIL_reset_collision_info(reinterpret_cast<int32_t*>(&visibility->collisionInfoB0));

    ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(filterPtr);
    ::manager::GAMEUTIL_set_param_interp_ratio_cntrl(filterPtr, 0.0f, 1.5f);               // 0x401c284c
    ::manager::GAMEUTIL_forward_timer_still_one_ratio_time_interp_ratio_cntrl(filterPtr);  // 0x401c2854

    visibility->returnCamPosi = 0;
}

// Exact port of CAM_get_pitch_velocity (RETAIL GAMECORE 0x401E0410)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C1908 -- one multiply by the pi/180 word replaces pi then /180
// UPGRADED: mods -- CAM_get_pitch_velocity is hookable
inline float CAM_get_pitch_velocity(float curPitch, float aimPitch, float maxDeg, float minDeg, float rangeDeg,
                                    float exponent) {
    AOM_MOD_HOOK(CAM_get_pitch_velocity, curPitch, aimPitch, maxDeg, minDeg, rangeDeg, exponent);
    const float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35

    const float maxRad = maxDeg * kDegToRad;
    const float minRad = minDeg * kDegToRad;
    const float halfRad = (rangeDeg * 0.5f) * kDegToRad;

    const float dist = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(curPitch, aimPitch);

    float ratio = 1.0f;
    if (!(halfRad <= dist)) {
        ratio = ::vu0::ps2_div(dist, halfRad);
    }
    const float eased = ::kernel::powf(ratio, exponent);

    return minRad + (maxRad - minRad) * eased;
}

// Exact port of CAM_get_yaw_velocity (RETAIL GAMECORE 0x401E0388)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C1858 -- one multiply by the pi/180 word replaces pi then /180
// UPGRADED: mods -- CAM_get_yaw_velocity is hookable
inline float CAM_get_yaw_velocity(float curYaw, float aimYaw, float maxDeg, float minDeg, float rangeDeg,
                                  float exponent) {
    AOM_MOD_HOOK(CAM_get_yaw_velocity, curYaw, aimYaw, maxDeg, minDeg, rangeDeg, exponent);
    const float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35

    const float maxRad = maxDeg * kDegToRad;
    const float minRad = minDeg * kDegToRad;
    const float halfRad = (rangeDeg * 0.5f) * kDegToRad;

    const float dist = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(curYaw, aimYaw);

    const float ratio = blendRatioSaturated(dist, halfRad);
    const float eased = ::kernel::powf(ratio, exponent);

    return minRad + (maxRad - minRad) * eased;
}

// Exact port of CAM_near_to_aim_yaw (PREVIEW GAMECORE 0x401C1AC8)
// UPGRADED: mods -- CAM_near_to_aim_yaw is hookable
inline float CAM_near_to_aim_yaw(float currentYaw, float delta, float targetYaw, int32_t* outDirection) {
    AOM_MOD_HOOK(CAM_near_to_aim_yaw, currentYaw, delta, targetYaw, outDirection);
    constexpr float TWO_PI = 6.283185f;  // 0x40c90fda
    float interpYaw = 0.0f;              // 401c1af8 sw zero,0(sp)
    const int32_t direction = ::manager::GAMEUTIL_inc_or_dec_for_near_to_aim_yaw(
        currentYaw, delta, targetYaw, &interpYaw);  // 401c1af4 jal, reloc-NAMED

    // Check if already at target
    if (currentYaw == targetYaw || interpYaw == targetYaw) {
        interpYaw = targetYaw;
    } else {
        float adjustedTarget;
        bool reachedTarget = false;

        if (direction == 1) {
            // Positive rotation direction
            adjustedTarget = targetYaw;
            if (targetYaw < currentYaw) {
                adjustedTarget = targetYaw + TWO_PI;
            }
            reachedTarget = (adjustedTarget < currentYaw + delta);
        } else if (direction == -1) {
            // Negative rotation direction
            adjustedTarget = targetYaw;
            if (currentYaw < targetYaw) {
                adjustedTarget = targetYaw - TWO_PI;
            }
            reachedTarget = (currentYaw - delta < adjustedTarget);
        }

        if (reachedTarget) {
            interpYaw = targetYaw;
        }
        // else interpYaw remains as the callee wrote it
    }

    // Output direction if requested
    if (outDirection != nullptr) {
        *outDirection = direction;
    }

    return interpYaw;
}

// Exact port of CAM_near_to_aim_pitch (PREVIEW GAMECORE 0x401C1BC8)
// UPGRADED: mods -- CAM_near_to_aim_pitch is hookable
// UNRECOVERABLE: cross-pool argument ORDER.  a0/a1 and f12..f16 are drawn from INDEPENDENT
// PS2 EABI pools, so every interleaving of the two GPRs among the five floats compiles to
// byte-identical PS2 code.  CHOICE: floats first, GPRs last.  Tie-breakers, in order: it is
// the order this declaration already used; it is the order of the callee
// GAMEUTIL_inc_or_dec_for_near_to_aim_pitch; and it is the order the sibling call site at
// camera/cam_view_cut_avoid_cntrl.h:357 already passes.  This function has NO call sites in
// the tree, so the choice moves nothing.
inline float CAM_near_to_aim_pitch(float currentPitch, float speed, float targetPitch, float boundPos, float boundNeg,
                                   int32_t* outDirection, int32_t allowCross) {
    AOM_MOD_HOOK(CAM_near_to_aim_pitch, currentPitch, speed, targetPitch, boundPos, boundNeg, outDirection, allowCross);
    float interpPitch = 0.0f;  // 401c1bf0 sw zero,0(sp)
    const int32_t direction = ::manager::GAMEUTIL_inc_or_dec_for_near_to_aim_pitch(
        currentPitch, speed, targetPitch, boundPos, boundNeg, &interpPitch, allowCross);  // 401c1bec jal, reloc-NAMED

    // Check if already at target
    if (currentPitch != targetPitch && interpPitch != targetPitch) {
        // Check if we've overshot based on direction
        bool overshoot = false;
        if (direction == 1) {
            overshoot = (targetPitch < interpPitch);
        } else if (direction == -1) {
            overshoot = (interpPitch < targetPitch);
        }

        if (!overshoot) {
            // Not overshot, keep interpPitch as-is
            if (outDirection != nullptr) {
                *outDirection = direction;
            }
            return interpPitch;
        }
    }

    // Reached target or overshot
    interpPitch = targetPitch;

    // Output direction if requested
    if (outDirection != nullptr) {
        *outDirection = direction;
    }

    return interpPitch;
}

// Exact port of CAM_act_avoid_rot_obstacle_avoid_cntrl (RETAIL GAMECORE 0x401E1CB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C3058 -- obstacle avoid at control block +0x174C, pitch at +0xF34
// UPGRADED: mods -- CAM_act_avoid_rot_obstacle_avoid_cntrl is hookable
inline int32_t CAM_act_avoid_rot_obstacle_avoid_cntrl(const ::gamecore::CameraControlBlock* cameraMan,
                                                      const uint8_t* const* targetWork) {
    AOM_MOD_HOOK(CAM_act_avoid_rot_obstacle_avoid_cntrl, cameraMan, targetWork);
    const SCameraNormalModeParam* target = reinterpret_cast<const SCameraNormalModeParam*>(
        static_cast<uintptr_t>(reinterpret_cast<const ::gamecore::NormalCameraModeCtrl*>(targetWork)->modeParam));
    if (target->obstacleAvoidRotEnable == 0)
        return 0;
    if (cameraMan->obstacleAvoidCntrl.heightRose == 0)
        return 0;

    const float radi =
        ::manager::GAMEUTIL_get_move_radi_from_pitch1_to_pitch2(cameraMan->defaultPitch, cameraMan->camData[1].pitch);
    if (radi <= 0.0f)
        return 0;
    return 1;
}

std::int64_t camera_collision_check_direct(void* resultOut, void* rayStart, void* rayEnd, void* cameraman,
                                           bool useMoveGroup, bool useDescendExcept, std::uint32_t exceptionObj,
                                           bool addTarget);
// Exact port of CAM_act_ray_check_for_camera (PREVIEW GAMECORE 0x401C2038) — the address was only ever written
// UPGRADED: mods -- CAM_act_ray_check_for_camera is hookable
inline std::int32_t CAM_act_ray_check_for_camera(void* dynamicsOut, void* rayStart, void* rayEnd, void* cameraman,
                                                 bool useMoveGroup, void* exceptionObj) {
    AOM_MOD_HOOK(CAM_act_ray_check_for_camera, dynamicsOut, rayStart, rayEnd, cameraman, useMoveGroup, exceptionObj);
    // 0x401C2038 `addiu sp,sp,-112`; a0 = sp is the collision record the callee fills.
    // In the low-4GB arena: 0x402AC758 takes the record as a word.
    static thread_local const std::uintptr_t s_collRecord = ::kernel::ps2mem::createPartition(112, 0x10);
    std::uint8_t* const collRecord = reinterpret_cast<std::uint8_t*>(s_collRecord);
    std::memset(collRecord, 0, 112);

    // 0x401C2058: t1 = 0 (useDescendExcept), t2 = incoming t1 (exceptionObj), t3 = 1 (addTarget).
    const std::int64_t hit =
        camera_collision_check_direct(collRecord, rayStart, rayEnd, cameraman, useMoveGroup, false,
                                      static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(exceptionObj)), true);

    // 0x401C2060 `sltiu s0,v0,1` -- unsigned, so s0 = (hit == 0).
    const bool clear = static_cast<std::uint64_t>(hit) < 1u;

    if (clear) {
        return clear;
    }

    // 0x401C206C..0x401C2078: on a hit, convert into the caller's dynamics record when given.
    if (dynamicsOut != nullptr) {
        ::manager::ConvertFromCollisionPointToDynamics(dynamicsOut, collRecord);
    }

    // 0x401C207C `daddu v0,s0,zero` -- the hit arm returns 0.
    return clear;
}

}  // namespace gamecore

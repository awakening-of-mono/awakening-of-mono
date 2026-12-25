#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint / ::ZeroVector (KERNEL .rodata quads)
#include "cameraman_struct.h"
#include "../../kernel/math/vu0_intrinsics.h"  // ::vu0::vec4f -- the out-parameter type of
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "lws_anime_mode_base_struct.h"
#include "camera_follow_rot_struct.h"
#include "../../manager/camera/s_camera_lws_animation_param_struct.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "aim_angle_rot_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
// ::manager::GAMEUTIL_get_direction_by_yaw_pitch

void* get_game_camera(void* cameraman);  // 0x401C5388

inline uint32_t CAM_get_target_obj(const void* obj);         // 0x401C26A0
inline uint32_t CAM_get_target_riding_obj(const void* obj);  // 0x401C26A8
inline uint32_t CAM_get_ground_contact_obj(void* obj);       // 0x401C26B0

namespace gamecore {
inline std::int64_t GAMEUTIL_get_horse_move_status(std::uint8_t* outStruct, std::uint32_t horse);  // 0x40109020
}

namespace manager {
float GAMEUTIL_get_cos_ratio(float power, float val, float near, float far);

int GAMEUTIL_get_motion_kind(int objHandle);

void GAMEUTIL_constructor_interp_ratio_cntrl(uint8_t* ctrl);

void GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(int32_t* ctrl, int32_t flag);

void GAMEUTIL_set_param_interp_ratio_cntrl(uint8_t* ctrl, float start, float duration);

float GAMEUTIL_reset_interp_value_cntrl(uint8_t* work, float val);

// UNRECOVERABLE: the C ARGUMENT ORDER between the ctrl POINTER and the FLOAT
//   parameters of the two functions above.  PS2 EABI draws GPR and FP argument
//   registers from INDEPENDENT pools, so `f(uint8_t*, float, float)` and
//   `f(float, float, uint8_t*)` compile to byte-identical PS2 code -- the
//   pointer lands in a0 and the values in f12/f13 either way.  The disassembly
//   settles only WHICH REGISTER holds what, never the source-level order.
//   CHOICE (a choice, not a derived fact), INHERITED from the definitions in
//   game_util/interp_cntrl.h and repeated here so the two agree: pointer
//   FIRST, values after.  TIE-BREAKER: it matches every ctrl-taking free
//   function already in interp_cntrl.h and the majority of existing call sites.
//   ⚠ On the x64 host the pools are NOT independent, so this choice DOES change
//   the generated call -- the call sites in CAM_constructor_follow_rot below are
//   written pointer-first to match, and any future re-ordering must move BOTH.

int GAMEUTIL_check_and_get_normalize_vector(float* out, float* outLen, const float* in);

int32_t GAMEUTIL_get_yaw_pitch_by_direction(float* yaw_out, float* pitch_out, const float* dir);

float GAMEUTIL_get_interp_value(float a, float b, float t);

float GAMEUTIL_get_interp_yaw(float yaw1, float yaw2, float t);

float GAMEUTIL_get_interp_pitch(float pitch1, float pitch2, float t);

void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw, float pitch);

void getDivideVectorValue(float* outX, float* outY, float* outZ, const float* input, const float* axisX,
                          const float* axisY, const float* axisZ);
}

// GAMECORE 0x401c33f0; defined at global scope in cam_follow.h.
inline void resetViewCutAimState(uintptr_t aimRotAddr);

namespace gamecore {

inline void* getBossCloudObj();
inline uint32_t GAMEUTIL_get_obj_from_stagelayout_sheet(uint32_t);

inline int32_t GAMEUTIL_get_boss_obj();
inline void* getBossCloudObj();
inline uint32_t GAMEUTIL_get_obj_from_stagelayout_sheet(uint32_t);
// Exact port of CAM_get_parent_obj_by_base_space (RETAIL GAMECORE 0x401E0290)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C1758 -- an unknown base space returns 0 instead of trapping
// UPGRADED: mods -- CAM_get_parent_obj_by_base_space is hookable
inline void* CAM_get_parent_obj_by_base_space(int32_t baseSpace, int32_t layoutSheetId, void* explicitPtr,
                                              void* camTargetPtr) {
    AOM_MOD_HOOK(CAM_get_parent_obj_by_base_space, baseSpace, layoutSheetId, explicitPtr, camTargetPtr);
    if (baseSpace == 1) {
        return nullptr;
    }
    if (baseSpace == 2 || baseSpace == 8) {
        return reinterpret_cast<void*>(static_cast<uintptr_t>(
            static_cast<uint32_t>(::get_cur_camera_target(reinterpret_cast<const char*>(camTargetPtr)))));
    }
    if (baseSpace == 3) {
        return reinterpret_cast<void*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(::gamecore::GAMEUTIL_get_boss_obj())));
    }
    if (baseSpace == 4) {
        return getBossCloudObj();
    }
    if (baseSpace == 7) {
        int32_t boss = ::gamecore::GAMEUTIL_get_boss_obj();
        if (boss != 0) {
            return reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(boss)));
        }
        return getBossCloudObj();
    }
    if (baseSpace == 5) {
        return reinterpret_cast<void*>(
            static_cast<uintptr_t>(GAMEUTIL_get_obj_from_stagelayout_sheet(static_cast<uint32_t>(layoutSheetId))));
    }
    if (baseSpace == 6) {
        return explicitPtr;
    }
    return nullptr;
}

// Exact port of CAM_is_reach_aim_yaw (PREVIEW GAMECORE 0x401C19C8):
// UPGRADED: mods -- CAM_is_reach_aim_yaw is hookable
inline int32_t CAM_is_reach_aim_yaw(float startYaw, float speed, float currentYaw, float aimYaw, float* outYaw,
                                    int32_t direction) {
    AOM_MOD_HOOK(CAM_is_reach_aim_yaw, startYaw, speed, currentYaw, aimYaw, outYaw, direction);
    constexpr float TWO_PI = 6.283185f;
    bool reached = false;
    if (startYaw != aimYaw && currentYaw != aimYaw) {
        bool overshoot = false;
        if (direction == 1) {
            float wrapped = aimYaw;
            if (aimYaw < startYaw)
                wrapped = aimYaw + TWO_PI;
            overshoot = (wrapped < startYaw + speed);
        } else if (direction == -1) {
            float wrapped = aimYaw;
            if (startYaw < aimYaw)
                wrapped = aimYaw - TWO_PI;
            overshoot = (startYaw - speed < wrapped);
        }
        if (!overshoot) {
            if (outYaw)
                *outYaw = currentYaw;
            return 0;
        }
    }
    reached = true;
    currentYaw = aimYaw;
    if (outYaw)
        *outYaw = currentYaw;
    return reached;
}

// Exact port of CAM_is_reach_aim_pitch (PREVIEW GAMECORE 0x401C1A68):
// UPGRADED: mods -- CAM_is_reach_aim_pitch is hookable
inline int32_t CAM_is_reach_aim_pitch(float startPitch, int32_t unused, float currentPitch, float aimPitch,
                                      float* outPitch, int32_t direction) {
    AOM_MOD_HOOK(CAM_is_reach_aim_pitch, startPitch, unused, currentPitch, aimPitch, outPitch, direction);
    bool reached = false;
    if (startPitch != aimPitch && currentPitch != aimPitch) {
        bool overshoot = false;
        if (direction == 1) {
            overshoot = (aimPitch < currentPitch);
        } else if (direction == -1) {
            overshoot = (currentPitch < aimPitch);
        }
        if (!overshoot) {
            if (outPitch)
                *outPitch = currentPitch;
            return 0;
        }
    }
    reached = true;
    currentPitch = aimPitch;
    if (outPitch)
        *outPitch = currentPitch;
    return reached;
}

// Exact port of CAM_get_camera_position_by_look_at (PREVIEW GAMECORE 0x401C1C78):
// UPGRADED: mods -- CAM_get_camera_position_by_look_at is hookable
// UNRECOVERABLE: where the distance FLOAT sits among the three pointer arguments.  PS2 EABI
// draws GPR and FP argument registers from independent pools, so every interleaving of
// (f12, a0, a1, a2) compiles to the same PS2 code; the host pools are NOT independent, so the
// choice is real.  CHOICE: distance first.  Tie-breaker: the ::gamecore::-qualified call sites
// already agree with it (camera_warp_angles.h, update_camera_yaw_pitch_tracking.h).
inline void CAM_get_camera_position_by_look_at(float distance, float* camPosOut, const float* direction,
                                               const float* lookAtPos) {
    AOM_MOD_HOOK(CAM_get_camera_position_by_look_at, distance, camPosOut, direction, lookAtPos);
    float scaled[3];
    scaled[0] = direction[0] * (-distance);
    scaled[1] = direction[1] * (-distance);
    scaled[2] = direction[2] * (-distance);

    camPosOut[0] = lookAtPos[0] + scaled[0];
    camPosOut[1] = lookAtPos[1] + scaled[1];
    camPosOut[2] = lookAtPos[2] + scaled[2];
    camPosOut[3] = lookAtPos[3];  // w lane untouched by vadd.xyz — carried from a2
}

// Exact port of CAM_add_plane_offset_in_position (PREVIEW GAMECORE 0x401C2098):
// UPGRADED: mods -- CAM_add_plane_offset_in_position is hookable
inline void CAM_add_plane_offset_in_position(float scalar, float* offsetOut, const float* position,
                                             const float* planeOffset) {
    AOM_MOD_HOOK(CAM_add_plane_offset_in_position, scalar, offsetOut, position, planeOffset);
    using namespace ::vu0;
    const vec4f scaled = vmulbc_xyz_x(load(planeOffset), qmtc2(scalar));  // 0x401c20a8
    store(offsetOut, vadd_xyz(load(position), scaled));                   // 0x401c20b8
}

// Exact port of CAM_set_all_camera_base_data (PREVIEW GAMECORE 0x401C2238):
// UPGRADED: mods -- CAM_set_all_camera_base_data is hookable
inline void CAM_set_all_camera_base_data(float scalar1, float scalar2, float scalar3, float* baseDataOut,
                                         const float* positionIn, const float* directionIn) {
    AOM_MOD_HOOK(CAM_set_all_camera_base_data, scalar1, scalar2, scalar3, baseDataOut, positionIn, directionIn);
    // Copy position (4 floats)
    baseDataOut[0] = positionIn[0];
    baseDataOut[1] = positionIn[1];
    baseDataOut[2] = positionIn[2];
    baseDataOut[3] = positionIn[3];

    // Copy direction (4 floats)
    baseDataOut[4] = directionIn[0];
    baseDataOut[5] = directionIn[1];
    baseDataOut[6] = directionIn[2];
    baseDataOut[7] = directionIn[3];

    // Store scalars
    baseDataOut[8] = scalar1;
    baseDataOut[9] = scalar2;
    baseDataOut[10] = scalar3;
}

// Exact port of CAM_interp_reset_aim_rot_common (PREVIEW GAMECORE 0x401C2258)
// UPGRADED: mods -- CAM_interp_reset_aim_rot_common is hookable
inline void CAM_interp_reset_aim_rot_common(char* aimRot) {
    AOM_MOD_HOOK(CAM_interp_reset_aim_rot_common, aimRot);
    reinterpret_cast<::gamecore::AimAngleRot*>(aimRot)->interpReset = 1;
}

// Exact port of CAM_set_clip_max_rot_vel_aim_rot_common (RETAIL GAMECORE 0x401E0D80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2268 -- one multiply by 0x3C8EFA35 instead of *pi/180
// UPGRADED: mods -- CAM_set_clip_max_rot_vel_aim_rot_common is hookable
inline void CAM_set_clip_max_rot_vel_aim_rot_common(float degrees, char* aimRot) {
    AOM_MOD_HOOK(CAM_set_clip_max_rot_vel_aim_rot_common, degrees, aimRot);
    reinterpret_cast<::gamecore::AimAngleRot*>(aimRot)->clipMaxRotVel = degrees * 0x1.1df46ap-6f;  // 0x3C8EFA35
}

// Exact port of CAM_set_yaw_shortest_rot_flag_aim_rot_common (PREVIEW GAMECORE 0x401C2298):
// UPGRADED: mods -- CAM_set_yaw_shortest_rot_flag_aim_rot_common is hookable
inline void CAM_set_yaw_shortest_rot_flag_aim_rot_common(char* aimRot, int32_t flag) {
    AOM_MOD_HOOK(CAM_set_yaw_shortest_rot_flag_aim_rot_common, aimRot, flag);
    reinterpret_cast<::gamecore::AimAngleRot*>(aimRot)->yawShortestRotFlag = flag;
}

// Exact port of CAM_is_inside_of_stop_region_aim_rot_common (PREVIEW GAMECORE 0x401C2300):
// UPGRADED: mods -- CAM_is_inside_of_stop_region_aim_rot_common is hookable
inline int32_t CAM_is_inside_of_stop_region_aim_rot_common(const char* aimRot) {
    AOM_MOD_HOOK(CAM_is_inside_of_stop_region_aim_rot_common, aimRot);
    return reinterpret_cast<const ::gamecore::AimAngleRot*>(aimRot)->reached;
}

// Exact port of GAMEUTIL_destructor_record_info (PREVIEW GAMECORE 0x40109A78)
// UPGRADED: mods -- GAMEUTIL_destructor_record_info is hookable
inline void GAMEUTIL_destructor_record_info(uint32_t* recordInfo) {
    AOM_MOD_HOOK(GAMEUTIL_destructor_record_info, recordInfo);
    if (recordInfo[2] != 0) {
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(recordInfo[2])));
    }
    recordInfo[3] = 0;
    recordInfo[0] = 0;
    recordInfo[1] = 0;
    recordInfo[2] = 0;
}

// Exact port of CAM_destructor_target (RETAIL GAMECORE 0x401E0F68)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C24A0 -- record info +0x330 -> +0x2CC
// UPGRADED: mods -- CAM_destructor_target is hookable
inline void CAM_destructor_target(::gamecore::CameraTarget* target) {
    AOM_MOD_HOOK(CAM_destructor_target, target);
    ::gamecore::CameraTarget* const tgt = target;
    GAMEUTIL_destructor_record_info(tgt->recordInfo);
}

// Exact port of CAM_is_motion_kind_change_target (RETAIL GAMECORE 0x401E1230)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C24B8 -- field +0xC -> +0x4
// UPGRADED: mods -- CAM_is_motion_kind_change_target is hookable
inline int32_t CAM_is_motion_kind_change_target(const char* motionKind) {
    AOM_MOD_HOOK(CAM_is_motion_kind_change_target, motionKind);
    return reinterpret_cast<const ::gamecore::CameraTarget*>(motionKind)->motionKindChange;
}

// Exact port of CAM_motion_kind_is_look_around_motion_target (RETAIL GAMECORE 0x401E1268)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2530 -- flag word +0x174 bit 28
// UPGRADED: mods -- CAM_motion_kind_is_look_around_motion_target is hookable
inline int CAM_motion_kind_is_look_around_motion_target(const char* motionWorkRaw) {
    AOM_MOD_HOOK(CAM_motion_kind_is_look_around_motion_target, motionWorkRaw);
    const ::gamecore::CameraTarget* const motionWork = reinterpret_cast<const ::gamecore::CameraTarget*>(motionWorkRaw);
    return static_cast<int>((static_cast<const uint32_t>(motionWork->blendedMotionKind.motionFlags) >> 28) & 1);
}

// Exact port of CAM_motion_kind_act_auto_yaw_rot_target (RETAIL GAMECORE 0x401E1278)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2540 -- flag word +0x174 bit 29
// UPGRADED: mods -- CAM_motion_kind_act_auto_yaw_rot_target is hookable
inline int CAM_motion_kind_act_auto_yaw_rot_target(const ::gamecore::CameraTarget* motionWork) {
    AOM_MOD_HOOK(CAM_motion_kind_act_auto_yaw_rot_target, motionWork);
    return static_cast<int>((static_cast<const uint32_t>(motionWork->blendedMotionKind.motionFlags) >> 29) & 1);
}

// Exact port of CAM_motion_kind_is_accept_auto_rot_motion_target (RETAIL GAMECORE 0x401E1288)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2550 -- flag word +0x174 bit 30
// UPGRADED: mods -- CAM_motion_kind_is_accept_auto_rot_motion_target is hookable
inline int CAM_motion_kind_is_accept_auto_rot_motion_target(const ::gamecore::CameraTarget* motionWork) {
    AOM_MOD_HOOK(CAM_motion_kind_is_accept_auto_rot_motion_target, motionWork);
    return static_cast<int>((static_cast<const uint32_t>(motionWork->blendedMotionKind.motionFlags) >> 30) & 1);
}

// Exact port of CAM_motion_kind_is_accept_follow_rot_motion_target (RETAIL GAMECORE 0x401E1298)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2560 -- flag word +0x174 bit 31
// UPGRADED: mods -- CAM_motion_kind_is_accept_follow_rot_motion_target is hookable
inline int CAM_motion_kind_is_accept_follow_rot_motion_target(const char* motionWork) {
    AOM_MOD_HOOK(CAM_motion_kind_is_accept_follow_rot_motion_target, motionWork);
    return static_cast<int>(
        static_cast<uint32_t>(
            reinterpret_cast<const ::gamecore::CameraTarget*>(motionWork)->blendedMotionKind.motionFlags) >>
        31);
}

// Exact port of CAM_motion_kind_is_mode_lock_target (RETAIL GAMECORE 0x401E12F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C25B8 -- flag word +0x178 bit 5
// UPGRADED: mods -- CAM_motion_kind_is_mode_lock_target is hookable
inline int CAM_motion_kind_is_mode_lock_target(const char* motionWork) {
    AOM_MOD_HOOK(CAM_motion_kind_is_mode_lock_target, motionWork);
    return static_cast<int>(
        (reinterpret_cast<const ::gamecore::CameraTarget*>(motionWork)->blendedMotionKind.cameraFlags >> 5) & 1);
}

// Exact port of CAM_motion_kind_get_interest_dir_reset_attr_target (RETAIL GAMECORE 0x401E1300)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C25D0 -- bits 6..7 of byte +0x178; riding target +0x2C8; motion bits 6..7
// UPGRADED: mods -- CAM_motion_kind_get_interest_dir_reset_attr_target is hookable
inline uint64_t CAM_motion_kind_get_interest_dir_reset_attr_target(const char* motionWorkRaw) {
    AOM_MOD_HOOK(CAM_motion_kind_get_interest_dir_reset_attr_target, motionWorkRaw);
    const ::gamecore::CameraTarget* const motionWork = reinterpret_cast<const ::gamecore::CameraTarget*>(motionWorkRaw);
    uint64_t result = static_cast<uint64_t>(static_cast<uint8_t>(motionWork->blendedMotionKind.cameraFlags) >>
                                            ::manager::kMotionCameraInterestDirResetShift);
    if (result != 0) {
        return result;
    }

    uint32_t ridingObj = motionWork->ridingObj;
    if (ridingObj == 0) {
        return 0;
    }

    intptr_t resolved = ::manager::GAMEUTIL_get_motion_kind(static_cast<int32_t>(ridingObj));
    if (resolved == 0) {
        return 0;
    }

    intptr_t resolvedAgain = ::manager::GAMEUTIL_get_motion_kind(static_cast<int32_t>(ridingObj));
    return (static_cast<uint32_t>(reinterpret_cast<const ::manager::MotionKind*>(resolvedAgain)->cameraFlags) >>
            ::manager::kMotionCameraInterestDirResetShift) &
           ::manager::kMotionCameraInterestDirResetMask;
}

// Exact port of CAM_set_target_display_flag (RETAIL GAMECORE 0x401E1370)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2648 -- retail writes bit 10 of +0x260 as a HIDE flag (set when displayOn == 0)
// UPGRADED: mods -- CAM_set_target_display_flag is hookable
inline void CAM_set_target_display_flag(const int32_t* targetWork, uint64_t displayOn) {
    AOM_MOD_HOOK(CAM_set_target_display_flag, targetWork, displayOn);
    int32_t obj = static_cast<int32_t>(reinterpret_cast<const ::gamecore::CameraTarget*>(targetWork)->targetObj);
    if (obj == 0)
        return;
    ::manager::LayoutClass* layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    ::manager::DispModelClass* render = layout->dispBlock.get();
    uint64_t* flags = &render->dispFlags;
    *flags = (*flags & ~::manager::kDispModelCameraHidden) | (static_cast<uint64_t>(displayOn == 0) << 10);
}

inline void* GAMEUTIL_get_data_record_info(uint32_t* work, int32_t index);
// Exact port of CAM_is_target_float (RETAIL GAMECORE 0x401E13F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C26C8 -- record info +0x330 -> +0x2CC
// UPGRADED: mods -- CAM_is_target_float is hookable
inline int32_t CAM_is_target_float(const char* work, int32_t count) {
    AOM_MOD_HOOK(CAM_is_target_float, work, count);
    ::gamecore::CameraTarget* const tgt = reinterpret_cast<::gamecore::CameraTarget*>(const_cast<char*>(work));
    uint32_t* const recordInfo = tgt->recordInfo;
    const int32_t maxCount = static_cast<int32_t>(recordInfo[3]);
    if (count < 1)
        count = maxCount;
    else if (count > maxCount)
        count = maxCount;
    for (int32_t i = 0; i < count; i++) {
        if (*static_cast<const int32_t*>(GAMEUTIL_get_data_record_info(recordInfo, i)) == 1)
            return 1;
    }
    return 0;
}

// Exact port of CAM_is_target_fast_moving (RETAIL GAMECORE 0x401E1490)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2768 -- riding target +0x2C8; flag bit 4 of word +0x178
// UPGRADED: mods -- CAM_is_target_fast_moving is hookable
inline int32_t CAM_is_target_fast_moving(const int32_t* targetWork) {
    AOM_MOD_HOOK(CAM_is_target_fast_moving, targetWork);
    const ::gamecore::CameraTarget* const target = reinterpret_cast<const ::gamecore::CameraTarget*>(targetWork);
    int32_t obj = static_cast<int32_t>(target->ridingObj);
    if (obj == 0)
        obj = static_cast<int32_t>(target->targetObj);

    if (::gamecore::GAMEUTIL_is_horse_obj(static_cast<uint32_t>(obj)) == 1) {
        int32_t status = 0;
        ::gamecore::GAMEUTIL_get_horse_move_status(reinterpret_cast<std::uint8_t*>(&status),
                                                   static_cast<uint32_t>(obj));
        const uint32_t s = static_cast<uint32_t>(status);
        if (s >= 5u)
            return 0;
        if (s >= 3u)
            return 1;
        return 0;
    }

    return static_cast<int32_t>((target->blendedMotionKind.cameraFlags >> 4) & 1u);
}

// Exact port of CAM_is_visible_now_target_visibility (PREVIEW GAMECORE 0x401C2970):
// UPGRADED: mods -- CAM_is_visible_now_target_visibility is hookable
inline bool CAM_is_visible_now_target_visibility(const char* visWork) {
    AOM_MOD_HOOK(CAM_is_visible_now_target_visibility, visWork);
    return reinterpret_cast<const ::gamecore::CameraTargetVisibility*>(visWork)->visibleWord == 0;
}

// Exact port of CAM_is_return_cam_posi_target_visibility (PREVIEW GAMECORE 0x401C2980)
// UPGRADED: mods -- CAM_is_return_cam_posi_target_visibility is hookable
inline int32_t CAM_is_return_cam_posi_target_visibility(const char* visWork) {
    AOM_MOD_HOOK(CAM_is_return_cam_posi_target_visibility, visWork);
    return reinterpret_cast<const ::gamecore::CameraTargetVisibility*>(visWork)->returnCamPosi;
}

inline void CAM_reset_camera_warp_cntrl(uint8_t* warpCntrl);

// Exact port of CAM_init_camera_warp_cntrl (RETAIL GAMECORE 0x401E16A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2A60 -- angle constant 0x3DB2B8C1 -> 0x3DB2B8C2
// UPGRADED: mods -- CAM_init_camera_warp_cntrl is hookable
inline void CAM_init_camera_warp_cntrl(int32_t* work, int32_t p1, int32_t p2, int32_t p3) {
    AOM_MOD_HOOK(CAM_init_camera_warp_cntrl, work, p1, p2, p3);
    ::gamecore::CameraWarpCntrl* const workObj = reinterpret_cast<::gamecore::CameraWarpCntrl*>(work);
    workObj->collisionWarpEnable = p1;
    workObj->invisibleWarpApplyRange[1] = 0x1.657184p-4f;  // 0x3DB2B8C2
    workObj->invisibleWarpMode = p2;
    workObj->nearWarpEnable = p3;
    workObj->invisibleWarpApplyRange[0] = 0x1.657184p-4f;
    CAM_reset_camera_warp_cntrl(reinterpret_cast<uint8_t*>(work));
}

// Exact port of CAM_reset_camera_warp_cntrl (PREVIEW GAMECORE 0x401C2A98).
// UPGRADED: mods -- CAM_reset_camera_warp_cntrl is hookable
inline void CAM_reset_camera_warp_cntrl(uint8_t* warpCntrl) {
    AOM_MOD_HOOK(CAM_reset_camera_warp_cntrl, warpCntrl);
    // 0x7F7FFFFF, written as the exactly-round-tripping decimal (see the note above).
    ::gamecore::CameraWarpCntrl* const warpCntrlObj = reinterpret_cast<::gamecore::CameraWarpCntrl*>(warpCntrl);
    const float defaultVal = 3.4028235e38f;    // 401c2aa4 lwc1 f1,-3328(v0) = *(0x4020F300)
    warpCntrlObj->trackedPos[3] = 1.0f;        // 401c2aa8 swc1 f0,60(a0) -- f0, really 1.0f
    warpCntrlObj->trackedPos[0] = defaultVal;  // 401c2aac swc1 f1,48(a0)
    warpCntrlObj->unused_collisionWarped = 0.0f;
    warpCntrlObj->collisionWarpTime = 0.0f;
    warpCntrlObj->invisibleWarpTime = 0.0f;
    warpCntrlObj->nearTime = 0.0f;
    warpCntrlObj->nearActive = 0;
    warpCntrlObj->warpOrder = 0;
    warpCntrlObj->trackingActive = 0;
    warpCntrlObj->trackedPos[2] = defaultVal;
    warpCntrlObj->trackedPos[1] = defaultVal;
}

// Exact port of CAM_act_warp_camera_warp_cntrl (PREVIEW GAMECORE 0x401C2B70):
// UPGRADED: mods -- CAM_act_warp_camera_warp_cntrl is hookable
//   ⚠ UNRECOVERABLE: int/float ARGUMENT ORDER. The PS2 EABI draws integer and FP arguments
//   from independent pools, so (f12,f13,a0,a1,a2) can be spelled in any interleaving and compile
//   to identical PS2 code. The existing order (distThresh, angleThresh, warpWork, unused_a1,
//   cameraman) is kept as a CHOICE, tie-broken by leaving current call sites valid.
//   Gate check (gamecam+0x40) and global float stores (0x4020F304) NOW IMPLEMENTED.
inline int32_t CAM_act_warp_camera_warp_cntrl(float distThresh, float angleThresh, void* warpWork, void* unused_a1,
                                              void* cameraman) {
    AOM_MOD_HOOK(CAM_act_warp_camera_warp_cntrl, distThresh, angleThresh, warpWork, unused_a1, cameraman);
    void* gameCam = get_game_camera(cameraman);
    int32_t gate = static_cast<::gamecore::GameCamera*>(gameCam)->etcCondition.leavePosUsed;
    if (gate != 0) {
        return 0;  // warp disabled
    }

    ::gamecore::CameraWarpCntrl* const work = reinterpret_cast<::gamecore::CameraWarpCntrl*>(warpWork);

    float workDist = work->collisionWarpTime;
    if (!(distThresh > 0.0f && distThresh <= workDist) &&
        !(angleThresh > 0.0f && angleThresh <= work->invisibleWarpTime)) {
        float workNearTime = work->nearTime;
        if (workNearTime < 0x1.a36e2ep-14f && work->warpOrder != 1) {
            return 0;  // no warp
        }
    }
    // Reset warp work state (0x401c2c10..0x401c2c48)
    // Global float at 0x4020F304 loaded at 0x401c2c18: lwc1 f1,-3324(v1) where v1=0x40210000
    const float globalFloat = camWarpResetFltMax();

    work->trackedPos[3] = 1.0f;
    work->unused_collisionWarped = 0.0f;
    work->collisionWarpTime = 0.0f;
    work->invisibleWarpTime = 0.0f;
    work->nearTime = 0.0f;
    work->nearActive = 0;
    work->warpOrder = 0;
    work->trackingActive = 0;
    work->trackedPos[0] = globalFloat;
    work->trackedPos[2] = globalFloat;
    work->trackedPos[1] = globalFloat;
    return 1;  // warp triggered
}

// Exact port of CAM_set_invisible_warp_apply_range_camera_warp_cntrl (PREVIEW GAMECORE 0x401C2C70)
// UPGRADED: mods -- CAM_set_invisible_warp_apply_range_camera_warp_cntrl is hookable
inline void CAM_set_invisible_warp_apply_range_camera_warp_cntrl(float rangeMin, float rangeMax, char* warpCntrl) {
    AOM_MOD_HOOK(CAM_set_invisible_warp_apply_range_camera_warp_cntrl, rangeMin, rangeMax, warpCntrl);
    ::gamecore::CameraWarpCntrl* const warpCntrlObj = reinterpret_cast<::gamecore::CameraWarpCntrl*>(warpCntrl);
    warpCntrlObj->invisibleWarpApplyRange[0] = rangeMin;
    warpCntrlObj->invisibleWarpApplyRange[1] = rangeMax;
}

// Exact port of CAM_act_warp_order_camera_warp_cntrl (PREVIEW GAMECORE 0x401C2C80):
// UPGRADED: mods -- CAM_act_warp_order_camera_warp_cntrl is hookable
inline void CAM_act_warp_order_camera_warp_cntrl(char* warpCntrl) {
    AOM_MOD_HOOK(CAM_act_warp_order_camera_warp_cntrl, warpCntrl);
    reinterpret_cast<::gamecore::CameraWarpCntrl*>(warpCntrl)->warpOrder = 1;
}

void CAM_set_param_view_cut_avoid_cntrl(float angle, float dist, char* viewCutWork);

// Exact port of CAM_reset_view_cut_avoid_cntrl (RETAIL GAMECORE 0x401E18D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2C90 -- retail zeroes a second float at +0x8, both avoid blocks one word later, angles 0x3FBDE44E
// UPGRADED: mods -- CAM_reset_view_cut_avoid_cntrl is hookable
inline void CAM_reset_view_cut_avoid_cntrl(int32_t* viewCutCntrl, int32_t initMode) {
    AOM_MOD_HOOK(CAM_reset_view_cut_avoid_cntrl, viewCutCntrl, initMode);
    constexpr uint32_t NEG_ANGLE = 0xbfbde44eu;
    constexpr uint32_t POS_ANGLE = 0x3fbde44eu;
    constexpr uint32_t NEG_ONE = 0xbf800000u;

    ViewCutAvoidCntrl* const cntrl = reinterpret_cast<ViewCutAvoidCntrl*>(viewCutCntrl);
    viewCutCntrl[0] = 0;
    viewCutCntrl[2] = 0;  // 0.0f
    viewCutCntrl[1] = 0;  // 0.0f

    int32_t* const blockA = reinterpret_cast<int32_t*>(&cntrl->yawRot);
    blockA[0] = 0;
    blockA[1] = 0;
    blockA[2] = 0;
    blockA[3] = static_cast<int32_t>(NEG_ONE);
    blockA[4] = 1;
    blockA[5] = static_cast<int32_t>(POS_ANGLE);
    blockA[6] = static_cast<int32_t>(NEG_ANGLE);
    blockA[7] = 1;
    blockA[8] = 0;
    ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(&cntrl->yawRot.interp));
    ::manager::GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(reinterpret_cast<int32_t*>(&cntrl->yawRot.interp),
                                                                      1);
    blockA[0] = 0;
    ::resetViewCutAimState(reinterpret_cast<uintptr_t>(blockA));

    int32_t* const blockB = reinterpret_cast<int32_t*>(&cntrl->pitchRot);
    blockB[0] = 0;
    blockB[3] = static_cast<int32_t>(NEG_ONE);
    blockB[5] = static_cast<int32_t>(POS_ANGLE);
    blockB[6] = static_cast<int32_t>(NEG_ANGLE);
    blockB[1] = 0;
    blockB[2] = 0;
    blockB[4] = 1;
    blockB[7] = 1;
    blockB[8] = 0;
    ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(&cntrl->pitchRot.interp));
    ::manager::GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(
        reinterpret_cast<int32_t*>(&cntrl->pitchRot.interp), 1);
    blockB[0] = 1;
    ::resetViewCutAimState(reinterpret_cast<uintptr_t>(blockB));

    if (initMode == 1) {
        CAM_set_param_view_cut_avoid_cntrl(0.0f, 0.0f, reinterpret_cast<char*>(viewCutCntrl));
    }
}

// Exact port of CAM_is_acting_view_cut_avoid_cntrl (PREVIEW GAMECORE 0x401C2FC8)
// UPGRADED: mods -- CAM_is_acting_view_cut_avoid_cntrl is hookable
inline bool CAM_is_acting_view_cut_avoid_cntrl(const int32_t* viewCutAvoid) {
    AOM_MOD_HOOK(CAM_is_acting_view_cut_avoid_cntrl, viewCutAvoid);
    return viewCutAvoid[0] != 0;
}

// Exact port of CAM_set_param_view_cut_avoid_cntrl (RETAIL GAMECORE 0x401E1C30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2FD8 -- fields +0x90/+0x94 -> +0x94/+0x98
// UPGRADED: mods -- CAM_set_param_view_cut_avoid_cntrl is hookable
inline void CAM_set_param_view_cut_avoid_cntrl(float angle, float dist, char* viewCutWork) {
    AOM_MOD_HOOK(CAM_set_param_view_cut_avoid_cntrl, angle, dist, viewCutWork);
    reinterpret_cast<::gamecore::ViewCutAvoidCntrl*>(viewCutWork)->pitchInterpStart = dist;
    reinterpret_cast<::gamecore::ViewCutAvoidCntrl*>(viewCutWork)->yawInterpStart = angle;
}

// Exact port of CAM_reset_obstacle_avoid_cntrl (PREVIEW GAMECORE 0x401C2FE8):
// UPGRADED: mods -- CAM_reset_obstacle_avoid_cntrl is hookable
inline void CAM_reset_obstacle_avoid_cntrl(int32_t* obstacleAvoidCntrl) {
    AOM_MOD_HOOK(CAM_reset_obstacle_avoid_cntrl, obstacleAvoidCntrl);
    obstacleAvoidCntrl[4] = 0;
    obstacleAvoidCntrl[0] = 0;
    obstacleAvoidCntrl[1] = 0;
    obstacleAvoidCntrl[2] = 0;
    obstacleAvoidCntrl[3] = 0;
}

// Exact port of CAM_is_use_obstacle_target_ofst_interp_coe (PREVIEW GAMECORE 0x401C30B0).
// UPGRADED: mods -- CAM_is_use_obstacle_target_ofst_interp_coe is hookable
inline bool CAM_is_use_obstacle_target_ofst_interp_coe(float a, float b) {
    AOM_MOD_HOOK(CAM_is_use_obstacle_target_ofst_interp_coe, a, b);
    return a < b;
}

// Exact port of CAM_constructor_base_look_at (PREVIEW GAMECORE 0x401C30C8).
// UPGRADED: mods -- CAM_constructor_base_look_at is hookable
inline void CAM_constructor_base_look_at(int32_t* work) {
    AOM_MOD_HOOK(CAM_constructor_base_look_at, work);
    ::gamecore::CameraBaseLookAt* p = reinterpret_cast<::gamecore::CameraBaseLookAt*>(work);
    std::memcpy(p->prevLookAt, ::ZeroPoint, 16);
    std::memcpy(p->lookAt, ::ZeroPoint, 16);
    std::memcpy(p->lookAtVelocity, ::ZeroVector, 16);
    std::memcpy(p->lookAtVelocityLocal, ::ZeroVector, 16);
    p->viewHalfWidth = 0.0f;
    p->viewHalfHeight = 0.0f;
}

// Exact port of CAM_get_interp_ratio_by_time (PREVIEW GAMECORE 0x401C1FA8).
// UPGRADED: mods -- CAM_get_interp_ratio_by_time is hookable
// UNRECOVERABLE: the int parameter's POSITION in the C prototype.
//   PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, so a0 and f12..f15 carry
//   no relative ordering -- f(int, float, float, float, float) and f(float, float, float, float,
//   int) compile to byte-identical PS2 code. No amount of disassembly can decide this one; only a
//   surviving prototype, a varargs use, or a struct-passing site could. It is therefore NOT a
//   defect to be "verified against the binary" (rule 7 has nothing to say here) and must not be
//   silently re-ordered by a later pass on the grounds that it "looks wrong".
//   CHOICE MADE (and it is a choice, not a derivation): four floats then the GPR, because both
//   surviving Ghidra comments in this tree already spell it that way (invertFlag 5th, "== 0";
//   "CAM_get_interp_ratio_by_time(ratio, paramType, time, 0, 1)"). Consistency with the existing
//   call sites is the only tie-breaker available.
//   ⚠ HOST CONSEQUENCE: the pools are NOT independent on x64, so this choice DOES change the
//   generated call. Every call site must therefore agree with the order chosen here.
inline float CAM_get_interp_ratio_by_time(float curvePower, float value, float range, float minRatio,
                                          int32_t invertFlag) {
    AOM_MOD_HOOK(CAM_get_interp_ratio_by_time, curvePower, value, range, minRatio, invertFlag);
    // 0x401c1fac: ratio = 1.0
    float ratio = 1.0f;
    if (0.0f < range) {
        // f12/f13 are passed through untouched; f14 <- 0.0, f15 <- range.
        ratio = ::manager::GAMEUTIL_get_cos_ratio(curvePower, value, 0.0f, range);
    }
    if (invertFlag == 0) {
        ratio = 1.0f - ratio;
    }
    if (0.0f < minRatio) {
        ratio = ratio * (1.0f - minRatio) + minRatio;
    }
    return ratio;
}

// Exact port of CAM_constructor_follow_rot (RETAIL GAMECORE 0x401DF950)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C0D00 -- retail also constructs a 3D double spring at +0x1C0 and zeroes the quad at +0x200
// UPGRADED: mods -- CAM_constructor_follow_rot is hookable
inline void CAM_constructor_follow_rot(::gamecore::CameraFollowRot* work) {
    AOM_MOD_HOOK(CAM_constructor_follow_rot, work);
    ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(work->visibleRatio);
    ::manager::GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(reinterpret_cast<int32_t*>(work->visibleRatio),
                                                                      1);
    ::manager::GAMEUTIL_set_param_interp_ratio_cntrl(work->visibleRatio, 0.0f, 0.5f);

    ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(work->modeRatio);
    ::manager::GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(reinterpret_cast<int32_t*>(work->modeRatio), 1);

    ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(work->motionKindRatio);
    ::manager::GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(reinterpret_cast<int32_t*>(work->motionKindRatio),
                                                                      1);
    ::manager::GAMEUTIL_set_param_interp_ratio_cntrl(work->motionKindRatio, 0.0f, 0.5f);

    // Six (ratio ctrl, value ctrl) pairs, 44-byte stride; reset_interp_value_cntrl's result is unread.
    for (int i = 0; i < 6; ++i) {
        ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(work->motionFilter[i].ratio);
        ::manager::GAMEUTIL_reset_interp_value_cntrl(work->motionFilter[i].value, 0.0f);
    }

    std::memcpy(work->lookAtPos, ::ZeroPoint, 16);
    std::memcpy(work->yawAimPos, ::ZeroPoint, 16);
    work->visibleWeight = 0.0f;
    std::memcpy(work->pitchAimPos, ::ZeroPoint, 16);
    work->modeWeight = 0.0f;
    work->motionKindWeight = 0.0f;
    work->lookAtDistWeight = 0.0f;
    work->targetAngle = 0.0f;
    work->targetAngleRatio = 0.0f;
    work->yawOffset = 0.0f;
    ::manager::constructor_double_spring_interp_cntrl3D(0x1.0624dcp-10f, 0.0f, work->targetSpring);  // 0x3A83126E
    std::memcpy(work->springGoal, ::ZeroVector, 16);
}

// Exact port of CAM_get_interp_cam_and_look_at_posi (PREVIEW GAMECORE 0x401BE920)
// UPGRADED: mods -- CAM_get_interp_cam_and_look_at_posi is hookable
// UNRECOVERABLE: whether f12/f13 sit before or after the GPR arguments in the C signature. PS2
// EABI draws the FP and GPR argument registers from independent pools. Choice: after the six
// pointers, matching the two call sites in dispatchAnimationInterpState.

inline void CAM_get_interp_cam_and_look_at_posi(float* outEye, float* outLookAt, const float* fromEye,
                                                const float* fromLookAt, const float* toEye, const float* toLookAt,
                                                float dirRatio, float distRatio, int mode) {
    AOM_MOD_HOOK(CAM_get_interp_cam_and_look_at_posi, outEye, outLookAt, fromEye, fromLookAt, toEye, toLookAt, dirRatio,
                 distRatio, mode);
    // 401be980 / 401be98c
    if (dirRatio <= 0.0f && distRatio <= 0.0f) {
        std::memcpy(reinterpret_cast<::gamecore::CameraBaseData*>(outEye)->camPosi,
                    reinterpret_cast<const ::gamecore::CameraBaseData*>(fromEye)->camPosi,
                    16);                         // 401be994 lq 0(s5) / sq 0(s1)
        std::memcpy(outLookAt, fromLookAt, 16);  // 401be99c lq 0(s6) / sq 0(s2)
        return;
    }
    // 401be9b4 / 401be9c0
    if (1.0f <= dirRatio && 1.0f <= distRatio) {
        std::memcpy(reinterpret_cast<::gamecore::CameraBaseData*>(outEye)->camPosi, toEye,
                    16);                       // 401be9c8 lq 0(s3) / sq 0(s1)
        std::memcpy(outLookAt, toLookAt, 16);  // 401be9d0 lq 0(s4) / sq 0(s2)
        return;
    }

    // 401be9e0..401bea0c: vsub.xyz keeps the minuend's w.
    alignas(16) float fromDir[4] = {fromLookAt[0] - fromEye[0], fromLookAt[1] - fromEye[1], fromLookAt[2] - fromEye[2],
                                    fromLookAt[3]};  // sp+0
    float fromLen, fromYaw, fromPitch;               // sp+80/84/88
    ::manager::GAMEUTIL_check_and_get_normalize_vector(fromDir, &fromLen, fromDir);
    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&fromYaw, &fromPitch, fromDir);

    // 401bea10..401bea40
    alignas(16) float toDir[4] = {toLookAt[0] - toEye[0], toLookAt[1] - toEye[1], toLookAt[2] - toEye[2],
                                  toLookAt[3]};  // sp+16
    float toLen, toYaw, toPitch;                 // sp+92/96/100
    ::manager::GAMEUTIL_check_and_get_normalize_vector(toDir, &toLen, toDir);
    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&toYaw, &toPitch, toDir);

    const float len = ::manager::GAMEUTIL_get_interp_value(toLen, fromLen, distRatio);       // 401bea4c
    const float yaw = ::manager::GAMEUTIL_get_interp_yaw(fromYaw, toYaw, dirRatio);          // 401bea60
    const float pitch = ::manager::GAMEUTIL_get_interp_pitch(fromPitch, toPitch, dirRatio);  // 401bea74

    alignas(16) float dir[4];  // sp+32
    // a0 = sp+0x20, a 16-byte-aligned quad the callee writes IN PLACE; the ported
    // body types it ::vu0::vec4f (four floats, no padding), so the cast is layout-exact.
    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(dir), yaw, pitch);

    // vmulabc.xyz / vmaddbc.xyz and vadd.xyz write xyz only: each result keeps the w of the
    // vector it was loaded over (vf5 = the "to" point).
    if (mode == 0) {
        // 401bea98..401beab4: eye = to * r + from * (1 - r), r = distRatio.
        const float r = 1.0f - distRatio;
        for (int i = 0; i < 3; i++)
            outEye[i] = toEye[i] * distRatio + fromEye[i] * r;
        outEye[3] = toEye[3];
        // 401beab8..401beadc: look-at = eye + dir * len.
        for (int i = 0; i < 3; i++)
            outLookAt[i] = outEye[i] + dir[i] * len;
        outLookAt[3] = outEye[3];
    } else {
        // 401beae8..401beb04: look-at = to * r + from * (1 - r), r = dirRatio.
        const float r = 1.0f - dirRatio;
        for (int i = 0; i < 3; i++)
            outLookAt[i] = toLookAt[i] * dirRatio + fromLookAt[i] * r;
        outLookAt[3] = toLookAt[3];
        // 401beb08..401beb30: eye = look-at + dir * -len.
        const float negLen = -len;
        for (int i = 0; i < 3; i++)
            outEye[i] = outLookAt[i] + dir[i] * negLen;
        outEye[3] = outLookAt[3];
    }
}

// Exact port of CAM_get_mul_ratio_offset_per_axis (PREVIEW GAMECORE 0x401C20C8)
// UPGRADED: mods -- CAM_get_mul_ratio_offset_per_axis is hookable
// UNRECOVERABLE: Float argument order (f12-f17 pool independent).
//   Choice: f12/f13 = axis1 ratios, f14/f15 = axis2, f16/f17 = axis3.

inline void CAM_get_mul_ratio_offset_per_axis(float* outVec, const float* direction, const float* axis1,
                                              const float* axis2, const float* axis3, float ratio1Pos, float ratio1Neg,
                                              float ratio2Pos, float ratio2Neg, float ratio3Pos, float ratio3Neg) {
    AOM_MOD_HOOK(CAM_get_mul_ratio_offset_per_axis, outVec, direction, axis1, axis2, axis3, ratio1Pos, ratio1Neg,
                 ratio2Pos, ratio2Neg, ratio3Pos, ratio3Neg);
    // 401c20f0-401c213c: call GAMEUTIL_get_divide_vector_value with rearranged args
    alignas(16) float divResult[4];  // stack+0x10, +0x14, +0x18
    ::manager::getDivideVectorValue(&divResult[0], &divResult[1], &divResult[2], direction, axis1, axis2, axis3);

    // 401c2144-401c215c: scale axis1 component
    // if (divResult[0] > 0) scaled[0] = divResult[0] * ratio1Neg; else scaled[0] = divResult[0] * ratio1Pos;
    // NOTE: bc1fl at 401c2150 - if comparison TRUE (0 <= f1), delay slot nullified
    float scaled1;
    if (0.0f <= divResult[0]) {
        scaled1 = divResult[0] * ratio1Pos;  // 401c2158 mul.s f0,f1,f21
    } else {
        scaled1 = divResult[0] * ratio1Neg;  // 401c2154 mul.s f0,f1,f20
    }

    // 401c2160-401c2178: scale axis2 component
    float scaled2;
    if (0.0f <= divResult[1]) {
        scaled2 = divResult[1] * ratio2Pos;  // 401c2174 mul.s f0,f1,f23
    } else {
        scaled2 = divResult[1] * ratio2Neg;  // 401c2170 mul.s f0,f1,f22
    }

    // 401c217c-401c2194: scale axis3 component
    float scaled3;
    if (0.0f <= divResult[2]) {
        scaled3 = divResult[2] * ratio3Pos;  // 401c2190 mul.s f0,f1,f25
    } else {
        scaled3 = divResult[2] * ratio3Neg;  // 401c218c mul.s f0,f1,f24
    }

    // 401c2198-401c21ac: VU0 outVec = axis1 * scaled1
    outVec[0] = axis1[0] * scaled1;
    outVec[1] = axis1[1] * scaled1;
    outVec[2] = axis1[2] * scaled1;
    outVec[3] = axis1[3] * scaled1;

    // 401c21b0-401c21d4: VU0 outVec += axis2 * scaled2
    outVec[0] += axis2[0] * scaled2;
    outVec[1] += axis2[1] * scaled2;
    outVec[2] += axis2[2] * scaled2;

    // 401c21d8-401c21fc: VU0 outVec += axis3 * scaled3
    outVec[0] += axis3[0] * scaled3;
    outVec[1] += axis3[1] * scaled3;
    outVec[2] += axis3[2] * scaled3;
}

// Exact port of copyCameraLwsAnimationParams (RETAIL GAMECORE 0x401EA3A0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CFCB0 -- retail LWS animation record: five flags packed in word +0x10, fields moved
// UPGRADED: mods -- copyCameraLwsAnimationParams is hookable
inline void copyCameraLwsAnimationParams(uint8_t* dest, uint64_t handle, uint64_t param3) {
    AOM_MOD_HOOK(copyCameraLwsAnimationParams, dest, handle, param3);
    ::gamecore::LwsAnimeModeBase* const d = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(dest);
    extern int DldSysUndefSymbol;

    int32_t srcBase =
        ::manager::get_camera_lws_animation_param(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(handle)));
    const ::manager::SCameraLwsAnimationParam* const src =
        ::kernel::ps2mem::ps2ptr<const ::manager::SCameraLwsAnimationParam>(static_cast<std::uint32_t>(srcBase));
    auto flags = [src]() { return src->flags; };

    reinterpret_cast<uint32_t&>(d->keepTarget) = (flags() >> 6) & 1u;
    reinterpret_cast<uint32_t&>(d->demoBar) = static_cast<uint32_t>(static_cast<uint8_t>(src->flags) >> 7);
    d->aimYawLimitPos = src->aimYawLimitPos;
    d->aimYawLimitNeg = src->aimYawLimitNeg;
    d->aimPitchLimitUp = src->aimPitchLimitUp;
    d->aimPitchLimitDown = src->aimPitchLimitDown;
    d->zoomScale = src->zoomScale;
    reinterpret_cast<uint32_t&>(d->collisionCheck) = (flags() >> 8) & 1u;
    d->collisionMinRadius = src->collisionMinRadius;
    d->collisionBaseRadius = src->collisionBaseRadius;
    reinterpret_cast<uint32_t&>(d->gameModeSetFlag) = (flags() >> 9) & 1u;
    reinterpret_cast<uint32_t&>(d->attentionHeadActFlag) = (flags() >> 10) & 1u;

    int32_t parentHandle = ::manager::get_boot_obj_camera_lws_animation(static_cast<int>(handle));
    void* parentObj =
        CAM_get_parent_obj_by_base_space(src->interestBaseSpace,
                                         static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                             &src->interestLayoutSheet)),  // the ref's address, not its value
                                         reinterpret_cast<void*>(static_cast<uintptr_t>(parentHandle)),
                                         reinterpret_cast<void*>(static_cast<uintptr_t>(param3)));
    d->parentObj.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(parentObj));

    d->interpMode = src->interpMode;
    d->interpCurvePower = src->interpCurvePower;
    d->outInterpType = src->outInterpType;
    d->directionMode = src->directionMode;
    d->dirValueX = src->dirValueX;
    d->dirValueY = src->dirValueY;
    d->dirValueZ = src->dirValueZ;
    d->outDirTime = src->outDirTime;
    d->outDistTime = src->outDistTime;
    d->baseDistToLookAt = src->baseDistToLookAt;

    uint32_t raw = src->bootByScriptRef;
    uint32_t offset = raw & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t scriptObj = 0;
    int32_t resolvedEntry = 0;
    if (offset != 0) {
        scriptObj = *reinterpret_cast<const int32_t*>(reinterpret_cast<const char*>(&src->bootByScriptRef) - offset);
    }
    if (scriptObj != 0 && scriptObj != DldSysUndefSymbol) {
        int32_t dataBase = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(scriptObj))->dataAdrs);
        uint32_t index = (raw >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        int32_t stride = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(scriptObj))->type->recordSize);
        resolvedEntry = dataBase + static_cast<int32_t>(index) * stride;
    }
    d->bootByScript = resolvedEntry;
    d->holdAtEnd = src->holdAtEnd;
}

}  // namespace gamecore

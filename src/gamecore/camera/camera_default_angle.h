#pragma once
#include "game_camera_struct.h"
#include <cstdint>
#include "camera_decls.h"
#include "cameraman_struct.h"

#include "../game_util/status_manager.h"
#include "camera_control_block_struct.h"

inline void CAM_reset_slope_cntrl(uint8_t* slopeCntrl);
// definition: src/gamecore/camera/camera_target_approach.h
// (constructor_camera_target_visible_angle_manager).
inline void constructor_camera_target_visible_angle_manager(char* visAngleMgr);
inline void interpolate_camera_values(uintptr_t defaultAngle);

inline void CAM_doit_slope_cntrl(uint8_t* camWork, uint8_t* cameraman, uint8_t* param3, float deltaTime);
inline int32_t is_base_default_dir_attr_change_game_camera_param_manager(int32_t* paramMgr);
inline float get_interp_time_game_camera_param_manager(const char* paramMgr);
inline int32_t is_cut_default_pitch_interp_camera_target_approach(void* statusMgr);
inline int32_t is_reset_or_lws_movie_or_cutout_game_camera(char* gameCam);
namespace gamecore {
inline void updateCameraTargetAngles(uintptr_t defaultAngleAddr, float deltaTime, uintptr_t controlBlockAddr,
                                     uintptr_t gameCamAddr, uintptr_t targetWork, uintptr_t resetMode);
}  // namespace gamecore
namespace manager {
struct AimAngleInterpCntrl;
inline void reset_aim_angle_interp_cntrl(float angle, AimAngleInterpCntrl& ctrl);
inline void set_interp_param_aim_angle_interp_cntrl(float speed, float maxAngle, AimAngleInterpCntrl& ctrl);
inline float doit_aim_angle_interp_cntrl(float aimAngle, float deltaTime, float gameTime, AimAngleInterpCntrl& ctrl,
                                         bool reset);
inline void GAMEUTIL_set_act_interp_flag_interp_ratio_cntrl(int* ctrl, int flag);
inline void GAMEUTIL_set_param_interp_ratio_cntrl(uint8_t* ctrl, float start, float duration);
inline void GAMEUTIL_reset_interp_ratio_cntrl(int32_t* ctrl);
inline float GAMEUTIL_doit_interp_ratio_cntrl(float deltaTime, int32_t* ctrl);
// GAMEUTIL_forward_timer_still_one_ratio_time_interp_ratio_cntrl (MANAGER 0x40208F78) has no
// definition under its PS2 name anywhere in src/; this host spelling is its only body.
inline void GAMEUTIL_forward_timer_still_one_ratio_time_interp_ratio_cntrl(uint8_t* cntrl);
inline void constructor_aim_angle_interp_cntrl(int32_t* ctrl, int32_t param2);  // 0x40209528
void GAMEUTIL_constructor_interp_ratio_cntrl(uint8_t* ctrl);                    // 0x40208F08
void constructor_double_spring_interp_cntrl(float epsilon, float* ctrl);        // 0x402091D0
struct DoubleSpringInterpCntrl;
inline float* reset_double_spring_interp_cntrl(DoubleSpringInterpCntrl* ctrl, float val);  // 0x40209238
}  // namespace manager
// definition: src/gamecore/ai/trigger_ai_state_from_position.h (0x401B9A88).
inline void resetDefaultAngleStatus(int32_t defaultAngle);

// Exact port of setZoomKey (PREVIEW GAMECORE 0x401CE2E0)
// UPGRADED: mods -- setZoomKey is hookable
inline void setZoomKey(uint32_t key) {
    AOM_MOD_HOOK(setZoomKey, key);
    ::zoomKey() = key;
}

// Exact port of begin_time_interp_camera_dist_to_look_at (PREVIEW GAMECORE 0x401BA488).
// UPGRADED: mods -- begin_time_interp_camera_dist_to_look_at is hookable
inline void begin_time_interp_camera_dist_to_look_at(float time, float dist, char* camWork) {
    AOM_MOD_HOOK(begin_time_interp_camera_dist_to_look_at, time, dist, camWork);
    ::gamecore::CameraDistToLookAt* const camWorkObj = reinterpret_cast<::gamecore::CameraDistToLookAt*>(camWork);
    camWorkObj->interpTime = time;
    camWorkObj->interpElapsed = 0;
    camWorkObj->interpTargetDist = dist;
}

// Exact port of begin_stream_lws_movie_playing_game_camera (RETAIL GAMECORE 0x401EBF48)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDEF0 -- the second mode work sits at gameCam+0x34E0
// UPGRADED: mods -- begin_stream_lws_movie_playing_game_camera is hookable
inline void begin_stream_lws_movie_playing_game_camera(char* gameCam) {
    AOM_MOD_HOOK(begin_stream_lws_movie_playing_game_camera, gameCam);
    ::gamecore::LwsAnimeModeBase* const modeBase = &reinterpret_cast<::gamecore::GameCamera*>(gameCam)->lwsMovie;
    modeBase->streamMoviePlaying = 1;
}

// Exact port of get_attr_camera_target_lost_angle (PREVIEW GAMECORE 0x401BD558):
// UPGRADED: mods -- get_attr_camera_target_lost_angle is hookable
inline int32_t get_attr_camera_target_lost_angle(const int32_t* lostAngle) {
    AOM_MOD_HOOK(get_attr_camera_target_lost_angle, lostAngle);
    return reinterpret_cast<const ::gamecore::CameraTargetLostAngle*>(lostAngle)->attr;
}

// Exact port of compute_squared_array_diff (PREVIEW GAMECORE 0x401B8DF0)
// Name invented: not in the binary
// UPGRADED: mods -- compute_squared_array_diff is hookable
//   Computes squared difference: (arr1[index] - arr2[index])^2
//   Used for camera interpolation distance calculations.
inline float compute_squared_array_diff(const float* arr1, const float* arr2, int32_t index) {
    AOM_MOD_HOOK(compute_squared_array_diff, arr1, arr2, index);
    float elemA = arr1[index];
    float elemB = arr2[index];
    float diff = elemA - elemB;
    return diff * diff;
}

// Exact port of compute_hermite_coefficient (PREVIEW GAMECORE 0x401B8E10)
// Name invented: not in the binary
// UPGRADED: mods -- compute_hermite_coefficient is hookable
//   Computes 2 * (arr1[idx] - arr2[idx]) * (arr2[idx] - arr3[idx])
//   Used for Hermite spline coefficient calculation in camera curves.
inline float compute_hermite_coefficient(const float* arr1, const float* arr2, const float* arr3, int32_t index) {
    AOM_MOD_HOOK(compute_hermite_coefficient, arr1, arr2, arr3, index);
    float elemA = arr1[index];
    float elemB = arr2[index];
    float elemC = arr3[index];
    float diff1 = elemA - elemB;
    float diff2 = elemB - elemC;
    return 2.0f * diff1 * diff2;
}

// Exact port of is_param_in_unit_range (PREVIEW GAMECORE 0x401B8E60)
// Name invented: not in the binary
// UPGRADED: mods -- is_param_in_unit_range is hookable
//   Validates that parameter is in normalized range [0, 1).
//   Returns 1 if in range, 0 otherwise.
inline int32_t is_param_in_unit_range(float param) {
    AOM_MOD_HOOK(is_param_in_unit_range, param);
    if (param < 0.0f) {
        return 0;
    }
    if (param < 1.0f) {
        return 1;
    }
    return 0;
}

// Exact port of constructor_camera_default_angle (PREVIEW GAMECORE 0x401B8E90)
// UPGRADED: mods -- constructor_camera_default_angle is hookable
inline void constructor_camera_default_angle(::gamecore::CameraDefaultAngle* defaultAngle) {
    AOM_MOD_HOOK(constructor_camera_default_angle, defaultAngle);
    ::gamecore::StatusManager* const defaultAngleObj = &defaultAngle->status00;
    ::gamecore::GAMEUTIL_reset_status_manager(*defaultAngleObj, 0);
    ::manager::constructor_aim_angle_interp_cntrl(reinterpret_cast<int32_t*>(&defaultAngle->yawCntrl), 1);  // 401b8eb4
    ::manager::constructor_aim_angle_interp_cntrl(reinterpret_cast<int32_t*>(&defaultAngle->pitchCntrl),
                                                  2);  // 401b8ec0
    defaultAngle->aimPitch = 0.0f;
    defaultAngle->aimYaw = 0.0f;
    defaultAngle->interpStartPitch = 0.0f;
    defaultAngle->interpStartYaw = 0.0f;
    defaultAngle->interpPitch = 0.0f;
    defaultAngle->interpYaw = 0.0f;
    std::memcpy(defaultAngle->prevBaseDefaultDir, ::ZUnitVector, 16);  // 401b8ef4 (delay slot)
    ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(
        reinterpret_cast<uint8_t*>(&defaultAngle->ratioCntrl));  // 401b8ef0
    defaultAngle->unused_80 = 0;
    CAM_reset_slope_cntrl(reinterpret_cast<uint8_t*>(&defaultAngle->slopeCntrl));  // 401b8efc
    defaultAngle->aimTargetPitch = 0.0f;
    defaultAngle->aimTargetYaw = 0.0f;
    ::manager::constructor_aim_angle_interp_cntrl(reinterpret_cast<int32_t*>(&defaultAngle->visibleYawCntrl),
                                                  0);  // 401b8f10
    ::manager::constructor_aim_angle_interp_cntrl(reinterpret_cast<int32_t*>(&defaultAngle->visiblePitchCntrl),
                                                  2);                                                // 401b8f1c
    resetDefaultAngleStatus(static_cast<int32_t>(reinterpret_cast<uintptr_t>(defaultAngle)));        // 401b8f24
    constructor_camera_target_visible_angle_manager(reinterpret_cast<char*>(defaultAngle) + 0x390);  // 401b8f2c
    defaultAngle->unused_780 = 0;
    std::memcpy(defaultAngle->unused_790, ::IdentityQuaternion, 16);
    defaultAngle->unused_7B0 = 0;
    std::memcpy(defaultAngle->unused_7A0, ::ZeroPoint, 16);
    std::memcpy(defaultAngle->unused_7C0, ::ZeroPoint, 16);
    std::memcpy(defaultAngle->unused_7D0, ::ZeroPoint, 16);
    std::memcpy(defaultAngle->visibleCheckCamPos, ::ZeroPoint, 16);
}

/// Exact port of doit_camera_default_angle (RETAIL GAMECORE 0x401D6AE0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B8F88 -- retail control block and common param; deg->rad by 0x3C8EFA35
// UPGRADED: mods -- doit_camera_default_angle is hookable
// UNRECOVERABLE: the C parameter ORDER between the float and the four pointers.  PS2 EABI draws
// GPR and FP argument registers from independent pools, so (float, ptr, ptr, ptr, ptr) and any
// interleaving that keeps a0..a3 in order compile to byte-identical PS2 code.  CHOICE: leave the
// float first, as written.  Tie-breaker: it is the order already standing here and at the call
// sites, and the pools are NOT independent on the x64 host, so every caller must agree with it.
inline void doit_camera_default_angle(float deltaTime, ::gamecore::CameraDefaultAngle* defaultAngle,
                                      int32_t* controlBlock, char* gameCam, char* targetWork) {
    AOM_MOD_HOOK(doit_camera_default_angle, deltaTime, defaultAngle, controlBlock, gameCam, targetWork);
    ::gamecore::StatusManager* const defaultAngleObj = &defaultAngle->status00;
    ::gamecore::CameraControlBlock* const controlBlockObj =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlock);
    constexpr float kDegToRad = 0.017453292f;  // 0x3C8EFA35
    ::gamecore::CameraControlBlock* const ctrl = controlBlockObj;
    const int32_t resetMode = ::is_reset_or_lws_movie_or_cutout_game_camera(gameCam);

    if (resetMode == 1) {
        ::CAM_reset_slope_cntrl(reinterpret_cast<uint8_t*>(&defaultAngle->slopeCntrl));
    } else {
        ::CAM_doit_slope_cntrl(reinterpret_cast<uint8_t*>(&defaultAngle->slopeCntrl),
                               reinterpret_cast<uint8_t*>(controlBlock), reinterpret_cast<uint8_t*>(targetWork),
                               deltaTime);
    }

    ::gamecore::updateCameraTargetAngles(reinterpret_cast<uintptr_t>(defaultAngle), deltaTime,
                                         reinterpret_cast<uintptr_t>(controlBlock),
                                         reinterpret_cast<uintptr_t>(gameCam), reinterpret_cast<uintptr_t>(targetWork),
                                         // `daddu` copies the sign-extended int32 v0, not a zero-extension.
                                         static_cast<uintptr_t>(static_cast<int64_t>(resetMode)));

    int32_t* const ratioCntrl = reinterpret_cast<int32_t*>(&defaultAngle->ratioCntrl);
    ::manager::AimAngleInterpCntrl& yawCntrl = defaultAngle->yawCntrl;
    ::manager::AimAngleInterpCntrl& pitchCntrl = defaultAngle->pitchCntrl;

    if (resetMode == 1) {
        ::manager::GAMEUTIL_set_act_interp_flag_interp_ratio_cntrl(ratioCntrl, 0);
        ::manager::reset_aim_angle_interp_cntrl(defaultAngle->aimYaw, yawCntrl);
        ::manager::reset_aim_angle_interp_cntrl(defaultAngle->aimPitch, pitchCntrl);
    } else {
        char* const paramMgr =
            reinterpret_cast<char*>(&reinterpret_cast<::gamecore::GameCamera*>(gameCam)->paramManager);
        ::gamecore::CameraData* const lookAtWork = &ctrl->camData[1];
        bool snapPitch = false;
        bool snapYaw = false;

        ::manager::GAMEUTIL_set_act_interp_flag_interp_ratio_cntrl(ratioCntrl, 1);

        if (::is_base_default_dir_attr_change_game_camera_param_manager(reinterpret_cast<int32_t*>(paramMgr)) == 1) {
            ::manager::GAMEUTIL_reset_interp_ratio_cntrl(ratioCntrl);
            ::manager::GAMEUTIL_set_param_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(ratioCntrl), 0.0f,
                                                             ::get_interp_time_game_camera_param_manager(paramMgr));
            defaultAngle->interpStartYaw = defaultAngle->interpYaw;
            defaultAngle->interpStartPitch = defaultAngle->interpPitch;
        }

        ::gamecore::SCameraModeCommonParam* cfg = ctrl->commonParam.get();
        ::manager::set_interp_param_aim_angle_interp_cntrl(cfg->defaultYawInterpSpeed,
                                                           cfg->defaultYawInterpMaxAngle * kDegToRad, yawCntrl);
        cfg = ctrl->commonParam.get();
        ::manager::set_interp_param_aim_angle_interp_cntrl(cfg->defaultPitchInterpSpeed,
                                                           cfg->defaultPitchInterpMaxAngle * kDegToRad, pitchCntrl);

        // The status-change test runs only on status 2 (`bnel` nullifies its delay slot).
        if (gamecore::getCurStatus(*defaultAngleObj) == 2 && gamecore::isStatusChange(*defaultAngleObj)) {
            snapPitch = true;
            snapYaw = true;
        }

        if (snapYaw || ctrl->yawMoving == 0) {
            ::manager::reset_aim_angle_interp_cntrl(defaultAngle->aimYaw, yawCntrl);
        } else {
            ::manager::doit_aim_angle_interp_cntrl(defaultAngle->aimYaw, lookAtWork->yaw, deltaTime, yawCntrl, false);
        }

        // `movz` only ever SETS snapPitch, never clears it; the yaw side has no equivalent.
        if (::is_cut_default_pitch_interp_camera_target_approach(reinterpret_cast<char*>(ctrl->targetApproach)) == 1) {
            snapPitch = true;
        }

        if (snapPitch || ctrl->pitchMoving == 0) {
            ::manager::reset_aim_angle_interp_cntrl(defaultAngle->aimPitch, pitchCntrl);
        } else {
            ::manager::doit_aim_angle_interp_cntrl(defaultAngle->aimPitch, lookAtWork->pitch, deltaTime, pitchCntrl,
                                                   false);
        }

        // getCurStatus is not issued when the record word is zero.
        cfg = ctrl->commonParam.get();
        if (cfg->defaultAngleRatioInterp == 0 || gamecore::getCurStatus(*defaultAngleObj) == 2) {
            ::manager::GAMEUTIL_forward_timer_still_one_ratio_time_interp_ratio_cntrl(
                reinterpret_cast<uint8_t*>(ratioCntrl));
        }
        ::manager::GAMEUTIL_doit_interp_ratio_cntrl(deltaTime, ratioCntrl);
    }

    interpolate_camera_values(reinterpret_cast<uintptr_t>(defaultAngle));
}

// Exact port of get_cur_attr_camera_default_angle (PREVIEW GAMECORE 0x401B99F0):
// UPGRADED: mods -- get_cur_attr_camera_default_angle is hookable
inline int32_t get_cur_attr_camera_default_angle(::gamecore::CameraDefaultAngle* defaultAngle) {
    AOM_MOD_HOOK(get_cur_attr_camera_default_angle, defaultAngle);
    return gamecore::getCurStatus(defaultAngle->status00);
}

// Exact port of is_safety_camera_default_angle (PREVIEW GAMECORE 0x401B9A08):
// UPGRADED: mods -- is_safety_camera_default_angle is hookable
inline bool is_safety_camera_default_angle(::gamecore::CameraDefaultAngle* defaultAngle) {
    AOM_MOD_HOOK(is_safety_camera_default_angle, defaultAngle);
    int32_t status = gamecore::getCurStatus(defaultAngle->status00);
    return status != ::gamecore::kCameraDefaultAttrBlocked;
}

inline uint32_t CAM_get_ground_contact_obj(void* obj);
namespace gamecore {
inline bool GAMEUTIL_is_boss_obj(std::int32_t charaObj, std::int32_t followParents);
}

// Exact port of is_must_reach_normal_default_angle (RETAIL GAMECORE 0x401D7580)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B9A30 -- the CAM target is control block +0x23C
// UPGRADED: mods -- is_must_reach_normal_default_angle is hookable
inline int32_t is_must_reach_normal_default_angle(::gamecore::CameraControlBlock* camWork) {
    AOM_MOD_HOOK(is_must_reach_normal_default_angle, camWork);
    uint32_t groundObj = CAM_get_ground_contact_obj(reinterpret_cast<std::uint8_t*>(&camWork->camTarget));

    // `addiu a1,zero,2` is the delay slot of the plain `beq` above it, so a1 becomes 2 on both arms.
    if (gamecore::GAMEUTIL_is_boss_obj(static_cast<std::int32_t>(groundObj), 1) == true) {
        return 1;
    }

    const ::gamecore::SCameraModeCommonParam* const target = camWork->commonParam.get();
    return (target->defaultAngleMode == ::gamecore::kCameraDefaultAngleStageStart) ? 1 : 0;
}

inline void reset_time_interp_param_camera_dist_to_look_at(::gamecore::CameraDistToLookAt* distWork);

// Exact port of constructor_camera_dist_to_look_at (PREVIEW GAMECORE 0x401BA278)
// UPGRADED: mods -- constructor_camera_dist_to_look_at is hookable

inline void constructor_camera_dist_to_look_at(::gamecore::CameraDistToLookAt* distLookAt) {
    AOM_MOD_HOOK(constructor_camera_dist_to_look_at, distLookAt);
    // 401ba29c constructor_double_spring_interp_cntrl(f12 = 0x3a83126e, a0 = self);
    // 401ba2a8 reset_double_spring_interp_cntrl(a0 = self, f12 = 4.5f).
    const uint32_t kEpsBits = 0x3a83126eu;  // one ulp below 0.001f
    float eps;
    std::memcpy(&eps, &kEpsBits, 4);
    ::manager::constructor_double_spring_interp_cntrl(eps, reinterpret_cast<float*>(distLookAt));
    ::manager::reset_double_spring_interp_cntrl(&distLookAt->spring00, 4.5f);
    distLookAt->distance = 4.5f;  // 401ba2b0 swc1 f20,32(s0)
    distLookAt->rewindStatus = ::gamecore::kCameraRewindIdle;
    distLookAt->rewindBeginDistToTarget = 1.0f;  // 0x3f800000
    distLookAt->rewindWaitTime = 0.0f;

    // ZeroPoint (0,0,0,1) at +0x40 -- reloc NAME at 0x401ba2c4/2cc
    distLookAt->savedLookAt[0] = 0.0f;
    distLookAt->savedLookAt[1] = 0.0f;
    distLookAt->savedLookAt[2] = 0.0f;
    distLookAt->savedLookAt[3] = 1.0f;

    // ZUnitVector (0,0,1,0) at +0x50 -- reloc NAME at 0x401ba2d4/2d8
    distLookAt->savedDirection[0] = 0.0f;
    distLookAt->savedDirection[1] = 0.0f;
    distLookAt->savedDirection[2] = 1.0f;
    distLookAt->savedDirection[3] = 0.0f;

    distLookAt->visibleTime = 0.0f;
    reset_time_interp_param_camera_dist_to_look_at(distLookAt);
    distLookAt->stretchPhaseRatio = 0.0f;
}

inline float computeDistanceOrFallback(uint8_t* obj1, ::gamecore::CameraControlBlock* obj2, uint8_t* obj3,
                                       float deltaTime);
// definition: below in this file (is_leave_camera_dist_to_look_at,
// GAMECORE PREVIEW 0x401BA4E0).
inline bool is_leave_camera_dist_to_look_at(const int32_t* distWorkPtr);
extern "C" void doit_double_spring_interp_cntrl(uint8_t* ctx, float in, float springK, int32_t mode);
namespace gamecore {
inline void checkEventDistanceState(uint8_t* result, uint8_t* obj, float deltaTime, uint8_t* gameCam,
                                    uint8_t* targetWork);
inline void CAM_get_camera_position_by_look_at(float distance, float* camPosOut, const float* direction,
                                               const float* lookAtPos);
}
namespace manager {
inline void set_param_double_spring_interp_common(float springK_A, float maxSpeed_A, float springK_B, float maxSpeed_B,
                                                  float* params);
inline int GAMEUTIL_is_diff_nearly_equal_zero(float a, float b, float epsilon);
}

// Exact port of doit_camera_dist_to_look_at (RETAIL GAMECORE 0x401D7E30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BA310 -- the spring parameters are common-param +0x144..+0x14C
// UPGRADED: mods -- doit_camera_dist_to_look_at is hookable
//
// UNRECOVERABLE: where the float sits among the four pointer parameters.  PS2 EABI draws GPR
// and FP argument registers from independent pools, so every interleaving that keeps a0..a3 in
// order compiles to byte-identical PS2 code; the host pools are not independent, so the choice
// is real.  CHOICE: the float first.  Tie-breaker: the sole call site and its declaration
// (camera/update_camera_interpolation.h:520 and :400) already use that order, as do the four
// sibling doit_camera_* calls beside it.
inline void doit_camera_dist_to_look_at(float deltaTime, ::gamecore::CameraDistToLookAt* distLookAt, int32_t* camTarget,
                                        char* gameCam, char* targetWork) {
    AOM_MOD_HOOK(doit_camera_dist_to_look_at, deltaTime, distLookAt, camTarget, gameCam, targetWork);
    ::gamecore::CameraControlBlock* const camTargetObj = reinterpret_cast<::gamecore::CameraControlBlock*>(camTarget);
    ::gamecore::CameraData* const lookAtWork = &camTargetObj->camData[1];         // s3
    char* const rewindWork = reinterpret_cast<char*>(&distLookAt->rewindStatus);  // s4

    // 401ba350/58: the load happens before the call, the store is its delay slot.
    distLookAt->spring00.value = lookAtWork->distance;

    distLookAt->distance = ::computeDistanceOrFallback(reinterpret_cast<uint8_t*>(distLookAt), camTargetObj,
                                                       reinterpret_cast<uint8_t*>(gameCam), deltaTime);

    ::gamecore::checkEventDistanceState(reinterpret_cast<uint8_t*>(rewindWork), reinterpret_cast<uint8_t*>(camTarget),
                                        deltaTime, reinterpret_cast<uint8_t*>(gameCam),
                                        reinterpret_cast<uint8_t*>(targetWork));

    if (::is_leave_camera_dist_to_look_at(camTarget)) {
        distLookAt->distance = lookAtWork->distance;
    } else if (distLookAt->rewindStatus == ::gamecore::kCameraRewindActive) {
        // 0x3dcccccc, which is ONE ULP BELOW the literal `0.1f` (0x3dcccccd).
        distLookAt->distance = 0.099999994f;
    }
    // 401ba3a4 is a branch-LIKELY, so when the rewind state IS 2 its `lw v0,0(s2)` is
    // nullified and re-issued at 401ba3bc -- both paths reload the config pointer here.

    const ::gamecore::SCameraModeCommonParam* const targetCfg =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraModeCommonParam>(static_cast<uint32_t>(*camTarget));
    // f12/f13/f14 come from +0x144/+0x14C/+0x148: the two middle fields are crossed against the
    // callee's (springK_A, maxSpeed_A, springK_B, maxSpeed_B) order.
    ::manager::set_param_double_spring_interp_common(targetCfg->distSpringK1, targetCfg->distMaxSpeed1,
                                                     targetCfg->distSpringK2, -1.0f,
                                                     reinterpret_cast<float*>(distLookAt));

    const int32_t isResetOrLws = ::is_reset_or_lws_movie_or_cutout_game_camera(gameCam);
    doit_double_spring_interp_cntrl(reinterpret_cast<uint8_t*>(distLookAt), distLookAt->distance, deltaTime,
                                    isResetOrLws);

    // 0x3a83126e, ONE ULP BELOW the literal `0.001f` (0x3a83126f).
    if (::manager::GAMEUTIL_is_diff_nearly_equal_zero(lookAtWork->distance, distLookAt->spring00.value,
                                                      0.0009999999f) != 0) {
        return;
    }

    const float newDist = distLookAt->spring00.value;
    lookAtWork->distance = newDist;
    ::gamecore::CAM_get_camera_position_by_look_at(newDist, lookAtWork->position, lookAtWork->direction,
                                                   lookAtWork->lookAt);
}

// Exact port of reset_time_interp_param_camera_dist_to_look_at (PREVIEW GAMECORE 0x401BA470):
// UPGRADED: mods -- reset_time_interp_param_camera_dist_to_look_at is hookable
inline void reset_time_interp_param_camera_dist_to_look_at(::gamecore::CameraDistToLookAt* distWork) {
    AOM_MOD_HOOK(reset_time_interp_param_camera_dist_to_look_at, distWork);
    distWork->interpTime = 0.0f;
    distWork->interpElapsed = 0;
    distWork->interpTargetDist = 1.0f;  // 0x3f800000
}

// Exact port of set_stretch_phase_ratio_camera_dist_to_look_at (PREVIEW GAMECORE 0x401BA498):
// UPGRADED: mods -- set_stretch_phase_ratio_camera_dist_to_look_at is hookable
inline void set_stretch_phase_ratio_camera_dist_to_look_at(float ratio, char* distWork) {
    AOM_MOD_HOOK(set_stretch_phase_ratio_camera_dist_to_look_at, ratio, distWork);
    reinterpret_cast<::gamecore::CameraDistToLookAt*>(distWork)->stretchPhaseRatio = ratio;
}

// Exact port of get_stretch_phase_ratio_camera_dist_to_look_at (PREVIEW GAMECORE 0x401BA4A0):
// UPGRADED: mods -- get_stretch_phase_ratio_camera_dist_to_look_at is hookable
inline float get_stretch_phase_ratio_camera_dist_to_look_at(const char* distWork) {
    AOM_MOD_HOOK(get_stretch_phase_ratio_camera_dist_to_look_at, distWork);
    return reinterpret_cast<const ::gamecore::CameraDistToLookAt*>(distWork)->stretchPhaseRatio;
}

// Exact port of is_acting_rewind_camera_dist_to_look_at (PREVIEW GAMECORE 0x401BA4A8):
// UPGRADED: mods -- is_acting_rewind_camera_dist_to_look_at is hookable
inline bool is_acting_rewind_camera_dist_to_look_at(const char* distWork) {
    AOM_MOD_HOOK(is_acting_rewind_camera_dist_to_look_at, distWork);
    return reinterpret_cast<const ::gamecore::CameraDistToLookAt*>(distWork)->rewindStatus ==
           ::gamecore::kCameraRewindActive;
}

// Exact port of get_rewind_begin_dist_to_target_camera_dist_to_look_at (PREVIEW GAMECORE 0x401BA4B8):
// UPGRADED: mods -- get_rewind_begin_dist_to_target_camera_dist_to_look_at is hookable
inline float get_rewind_begin_dist_to_target_camera_dist_to_look_at(float defaultDist, const char* distWork) {
    AOM_MOD_HOOK(get_rewind_begin_dist_to_target_camera_dist_to_look_at, defaultDist, distWork);
    const ::gamecore::CameraDistToLookAt* const distWorkObj =
        reinterpret_cast<const ::gamecore::CameraDistToLookAt*>(distWork);
    if (distWorkObj->rewindStatus == ::gamecore::kCameraRewindActive) {
        return distWorkObj->rewindBeginDistToTarget;
    }
    return defaultDist;
}

// Exact port of end_rewind_camera_dist_to_look_at (PREVIEW GAMECORE 0x401BA4D8):
// UPGRADED: mods -- end_rewind_camera_dist_to_look_at is hookable
inline void end_rewind_camera_dist_to_look_at(char* distWork) {
    AOM_MOD_HOOK(end_rewind_camera_dist_to_look_at, distWork);
    reinterpret_cast<::gamecore::CameraDistToLookAt*>(distWork)->rewindStatus = ::gamecore::kCameraRewindIdle;
}

// Exact port of is_leave_camera_dist_to_look_at (RETAIL GAMECORE 0x401D8000)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BA4E0 -- the common-param word is +0x140
// UPGRADED: mods -- is_leave_camera_dist_to_look_at is hookable
inline bool is_leave_camera_dist_to_look_at(const int32_t* distWorkPtr) {
    AOM_MOD_HOOK(is_leave_camera_dist_to_look_at, distWorkPtr);
    const ::gamecore::SCameraModeCommonParam* const innerPtr =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraModeCommonParam>(static_cast<uint32_t>(*distWorkPtr));
    return innerPtr->baseDistToLookAtMode == ::gamecore::kCameraBaseDistToLookAtLeave;
}

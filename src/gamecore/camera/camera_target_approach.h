#pragma once
#include "game_camera_struct.h"
#include "camera_decls.h"
#include "cameraman_struct.h"

#include "../game_util/status_manager.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "camera_target_approach_struct.h"

namespace gamecore {
inline void CAM_init_aim_angle_rot(int32_t* work, int32_t modeParam);

inline bool CAM_is_acting_view_cut_avoid_cntrl(const int32_t* viewCutAvoid);
}  // namespace gamecore

inline int32_t is_approach_rise_ok_camera_place_status(const ::gamecore::CameraPlaceStatus* placeStatus);  // 0x401BBC20
inline int32_t is_reset_or_lws_movie_or_cutout_game_camera(char* gameCam);                                 // 0x401CDA80
inline uint32_t CAM_get_target_obj(const void* obj);                                                       // 0x401C26A0
inline void GAMEUTIL_set_parameter_position_filter(float coeff, char* work);                               // 0x401098B8
extern "C" void GAMEUTIL_constructor_position_filter(uint8_t* work);                                       // 0x40109860
namespace gamecore {
inline bool CAM_is_visible_now_target_visibility(const char* visWork);  // 0x401C2970
inline float GAMEUTIL_get_object_move_noise(const void* obj);           // 0x401089D8
inline void checkTargetingAngleStatus(uint32_t targetApproach, void* cameraWork, uint8_t* gameCam, void* cameraman,
                                      void* unreadT0, float dt);
}  // namespace gamecore
namespace manager {
inline int32_t GAMEUTIL_doit_position_filter(float* filterCurrent, const float* newPos,
                                             int32_t resetFlag);           // 0x401098C0
inline float GAMEUTIL_get_difference_yaw_and_yaw(float yaw1, float yaw2);  // 0x40205608
}  // namespace manager

// Exact port of doit_camera_target_approach (RETAIL GAMECORE 0x401DB190)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BCC78 -- common param +0x118, place status +0x1270, visibility +0x520, CAM target +0x23C
// UPGRADED: mods -- doit_camera_target_approach is hookable
//
// UNRECOVERABLE: deltaTime's position among the parameters.  401BCCBC `mov.s f20,f12` captures
// the incoming f12 before anything touches it and 401BCDA4 feeds it back unmodified, so it is a
// real argument, but PS2 EABI draws GPR and FP arguments from independent pools and the four GPRs
// (a0..a3) fix nothing about where the float sits.  CHOICE: first, because the only call site --
// camera/update_camera_interpolation.h:516 (401C860C) -- and the declaration at :364 already
// spell it that way, and on the host the pools are NOT independent.
inline void doit_camera_target_approach(float deltaTime, char* targetApproach, int32_t* camTarget, char* gameCam,
                                        char* targetWork) {
    AOM_MOD_HOOK(doit_camera_target_approach, deltaTime, targetApproach, camTarget, gameCam, targetWork);
    ::gamecore::CameraTargetApproach* const targetApproachObj =
        reinterpret_cast<::gamecore::CameraTargetApproach*>(targetApproach);
    char* const camTargetB = reinterpret_cast<char*>(camTarget);
    ::gamecore::CameraControlBlock* const camTargetBObj = reinterpret_cast<::gamecore::CameraControlBlock*>(camTargetB);

    const ::gamecore::SCameraModeCommonParam* const targetData = camTargetBObj->commonParam.get();

    // Four tests, each falling to the same reset arm with a1 already 0.
    if (targetData->approachRiseEnable == 1 &&
        is_approach_rise_ok_camera_place_status(&camTargetBObj->placeStatus) == 1 &&
        is_reset_or_lws_movie_or_cutout_game_camera(gameCam) == 0 &&
        ::gamecore::CAM_is_visible_now_target_visibility(reinterpret_cast<char*>(&camTargetBObj->targetVisibility))) {
        const uint32_t targetObj = CAM_get_target_obj(reinterpret_cast<char*>(&camTargetBObj->camTarget));
        const ::gamecore::CameraData* const targetPart = &camTargetBObj->camData[0];  // 401BCCFC

        ::manager::LayoutClass* const layoutClass =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));  // 401BCD04
        // 401BCD10/14/1C  lw v1,308(v0) / lq v0,0(v1) / sq v0,0(sp)
        const int32_t posPtr = static_cast<const int32_t>(layoutClass->posPtr.addr);
        const float* const srcPos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(posPtr));
        alignas(16) float pos[4] = {srcPos[0], srcPos[1], srcPos[2], srcPos[3]};

        const int32_t status = ::gamecore::getCurStatus(  // 401BCD18
            targetApproachObj->status00);

        if (status == 0) {
            ::manager::GAMEUTIL_doit_position_filter(  // 401BCD30
                reinterpret_cast<float*>(targetApproachObj->filter10), pos, 1);
            // 401BCD38 jumps into the store at 401BCD8C with f0 loaded in its delay slot, so
            // this arm stores unconditionally.
            targetApproachObj->targetYaw = targetPart->yaw;
        } else {
            const float noise = ::gamecore::GAMEUTIL_get_object_move_noise(  // 401BCD40
                reinterpret_cast<const void*>(static_cast<uintptr_t>(targetObj)));
            GAMEUTIL_set_parameter_position_filter(noise,
                                                   reinterpret_cast<char*>(targetApproachObj->filter10));  // 401BCD4C
            ::manager::GAMEUTIL_doit_position_filter(                                                      // 401BCD5C
                reinterpret_cast<float*>(targetApproachObj->filter10), pos, 0);
            const float diff = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(  // 401BCD68
                targetApproachObj->targetYaw, targetPart->yaw);
            if (0x1.acee9ep-5f <= diff) {  // 0x3D56774F
                targetApproachObj->targetYaw = targetPart->yaw;
            }
        }

        ::gamecore::checkTargetingAngleStatus(  // 401BCDA0
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(targetApproach)), camTarget,
            reinterpret_cast<uint8_t*>(gameCam), targetWork, nullptr, deltaTime);
        return;
    }

    // 401BCDB0..D0  the reset arm.  GAMEUTIL_reset_status_manager (0x40109C70) is four stores,
    // not one -- see the note on constructor_camera_target_approach below, which is this same
    // sequence as a standalone symbol.
    ::gamecore::GAMEUTIL_reset_status_manager(targetApproachObj->status00, 0);                       // 401BCDB4
    GAMEUTIL_constructor_position_filter(targetApproachObj->filter10);                               // 401BCDBC
    targetApproachObj->targetYaw = 0.0f;                                                             // 401BCDC4
    ::gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(targetApproachObj->aimRot44), 1);  // 401BCDCC
}

extern "C" void GAMEUTIL_constructor_position_filter(uint8_t* work);

// Exact port of constructor_camera_target_approach (PREVIEW GAMECORE 0x401BCE00): all 15
// UPGRADED: mods -- constructor_camera_target_approach is hookable
inline void constructor_camera_target_approach(char* targetApproach) {
    AOM_MOD_HOOK(constructor_camera_target_approach, targetApproach);
    ::gamecore::CameraTargetApproach* const targetApproachObj =
        reinterpret_cast<::gamecore::CameraTargetApproach*>(targetApproach);
    // 401bce04 a1 = 0; 401bce10 jal GAMEUTIL_reset_status_manager with a0 = self (the delay slot
    // `daddu s0,a0,zero` copies a0, it does not change it).
    gamecore::GAMEUTIL_reset_status_manager(targetApproachObj->status00, 0);

    GAMEUTIL_constructor_position_filter(targetApproachObj->filter10);

    targetApproachObj->targetYaw = 0.0f;

    gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(targetApproachObj->aimRot44), 1);
}

// Exact port of get_upper_limit_clip_default_pitch_camera_target_approach (RETAIL GAMECORE 0x401DB358)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BCE40 -- the limit is 0xBFBDE44E, two ulp from preview
namespace gamecore {
inline float get_upper_limit_clip_default_pitch_camera_target_approach(float pitch, void* statusMgrRaw) {
    ::gamecore::StatusManager* const statusMgr = reinterpret_cast<::gamecore::StatusManager*>(statusMgrRaw);
    int32_t status = gamecore::getCurStatus(*statusMgr);
    if (status == 1 && pitch > -0x1.7bc89cp+0f) {
        return -0x1.7bc89cp+0f;
    }
    return pitch;
}
}  // namespace gamecore

// Exact port of is_cut_default_pitch_interp_camera_target_approach (PREVIEW GAMECORE 0x401BCE90):
// UPGRADED: mods -- is_cut_default_pitch_interp_camera_target_approach is hookable
inline int32_t is_cut_default_pitch_interp_camera_target_approach(void* statusMgrRaw) {
    AOM_MOD_HOOK(is_cut_default_pitch_interp_camera_target_approach, statusMgrRaw);
    ::gamecore::StatusManager* const statusMgr = reinterpret_cast<::gamecore::StatusManager*>(statusMgrRaw);
    // 0x40109CF8 -> gamecore::getCurStatus (see the note above).
    int32_t status = gamecore::getCurStatus(*statusMgr);
    if (status != 1) {
        return 0;
    }
    if (!gamecore::isStatusChange(*statusMgr)) {
        return 0;
    }
    return 1;
}

// Exact port of act_pitch_rot_camera_target_approach (PREVIEW GAMECORE 0x401BCEF8), 49
// UPGRADED: mods -- act_pitch_rot_camera_target_approach is hookable
inline float act_pitch_rot_camera_target_approach(void* targetApproach, float pitch, float aimPitch, float deltaTime) {
    AOM_MOD_HOOK(act_pitch_rot_camera_target_approach, targetApproach, pitch, aimPitch, deltaTime);
    ::gamecore::CameraTargetApproach* const targetApproachObj =
        reinterpret_cast<::gamecore::CameraTargetApproach*>(targetApproach);
    char* pitchAimRot = reinterpret_cast<char*>(targetApproachObj->aimRot44);  // 401bcf00/08

    // 401bcf2c -- s0 = (current status == 1) ? 1 : 0, via xori/sltiu.
    const bool startFlag = gamecore::getCurStatus(targetApproachObj->status00) == 1;

    // 401bcf4c -- start 0.0f, duration 0x3E999999.
    gamecore::CAM_set_interp_param_aim_rot_common(pitchAimRot, 0.0f, 0x1.333332p-2f);

    // 401bcf90 -- the eight FP-register arguments, then the stack slot.
    return gamecore::CAM_doit_aim_angle_rot(pitch, aimPitch, 0.0f, 0.0f, 0x1.9p+6f, 0x1.0p+0f, 0x1.4p+5f,
                                            0x1.999998p-1f, deltaTime, reinterpret_cast<std::int32_t*>(pitchAimRot),
                                            startFlag);
}

namespace manager {
inline void GAMEUTIL_get_direction_by_yaw(float yaw, float* outDir);
}
inline float getTargetDistanceScale(uintptr_t camTargetAddr, intptr_t status);
inline uint32_t CAM_get_target_obj(const void* obj);
namespace gamecore {
inline void CAM_get_camera_position_by_look_at(float distance, float* camPosOut, const float* direction,
                                               const float* lookAtPos);
}
namespace gamecore {
std::int32_t CAM_act_ray_check_for_camera(void* dynamicsOut, void* rayStart, void* rayEnd, void* cameraman,
                                          bool useMoveGroup, void* exceptionObj);
}  // namespace gamecore

// Exact port of act_approach_judge_ray_check_camera_target_approach (RETAIL GAMECORE 0x401DB4D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BCFC0 -- the CAM target is at +0x23C
// UPGRADED: mods -- act_approach_judge_ray_check_camera_target_approach is hookable
inline std::int32_t act_approach_judge_ray_check_camera_target_approach(void* dynamicsOut, float* outRayStart,
                                                                        float* outRayEnd, const float* targetApproach,
                                                                        int32_t cameraWorkAddr, void* cameraman) {
    AOM_MOD_HOOK(act_approach_judge_ray_check_camera_target_approach, dynamicsOut, outRayStart, outRayEnd,
                 targetApproach, cameraWorkAddr, cameraman);
    ::gamecore::CameraControlBlock* const cameraWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraControlBlock>(static_cast<std::uint32_t>(cameraWorkAddr));
    uintptr_t camTargetAddr = reinterpret_cast<uintptr_t>(&cameraWork->camTarget);
    const ::gamecore::CameraTargetApproach* const targetApproachObj =
        reinterpret_cast<const ::gamecore::CameraTargetApproach*>(targetApproach);
    const float* sourcePos = reinterpret_cast<const float*>(targetApproachObj->filter10);

    // Step 1: Get direction from yaw, then negate it
    alignas(16) float dirBuf[4];
    float yaw = targetApproachObj->targetYaw;
    ::manager::GAMEUTIL_get_direction_by_yaw(yaw, dirBuf);  // jal 0x400061a0

    // Negate direction: multiply by -1.0f (0xBF800000)
    dirBuf[0] *= -1.0f;
    dirBuf[1] *= -1.0f;
    dirBuf[2] *= -1.0f;
    // dirBuf[3] stays (vmulbc.xyz preserves w)

    // Step 2: Get target object and its layout class position
    int32_t targetObj = CAM_get_target_obj(
        reinterpret_cast<const void*>(static_cast<std::uintptr_t>(camTargetAddr)));  // jal 0x401c26a0
    ::manager::LayoutClass* layoutClass = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));  // jal 0x4006f1a0

    // Get position from *(layoutClass + 0x134)
    const float* targetPos = ::kernel::ps2mem::ps2ptr<const float>(  // 401bd03c lw v1,308(v0)
        layoutClass->posPtr.addr);

    // Step 3: Compute diff = targetPos - sourcePos
    alignas(16) float diff[4];
    diff[0] = targetPos[0] - sourcePos[0];
    diff[1] = targetPos[1] - sourcePos[1];
    diff[2] = targetPos[2] - sourcePos[2];
    diff[3] = targetPos[3];  // vsub.xyz preserves w from first operand

    float dotX = diff[0] * dirBuf[0];
    float dotY = diff[1] * dirBuf[1];
    float dotZ = diff[2] * dirBuf[2];
    float dotProduct = dotX + dotY + dotZ;

    // Step 5: Scale direction by dot product
    alignas(16) float scaledDir[4];
    scaledDir[0] = dirBuf[0] * dotProduct;
    scaledDir[1] = dirBuf[1] * dotProduct;
    scaledDir[2] = dirBuf[2] * dotProduct;
    scaledDir[3] = dirBuf[3];

    // Step 6: Intermediate position = sourcePos + scaledDir
    outRayStart[0] = sourcePos[0] + scaledDir[0];
    outRayStart[1] = sourcePos[1] + scaledDir[1];
    outRayStart[2] = sourcePos[2] + scaledDir[2];
    outRayStart[3] = sourcePos[3];  // vadd.xyz preserves w from first operand

    outRayStart[1] += 0x1.333332p-1f;  // 0x3F199999

    intptr_t status = gamecore::getCurStatus(targetApproachObj->status00);  // jal 0x40109cf8
    float distScale = getTargetDistanceScale(camTargetAddr, status);        // jal 0x401bd288

    // Step 9: Scale direction by distance scale
    scaledDir[0] = dirBuf[0] * distScale;
    scaledDir[1] = dirBuf[1] * distScale;
    scaledDir[2] = dirBuf[2] * distScale;

    // Step 10: Final position = intermediate + scaledDir
    outRayEnd[0] = outRayStart[0] + scaledDir[0];
    outRayEnd[1] = outRayStart[1] + scaledDir[1];
    outRayEnd[2] = outRayStart[2] + scaledDir[2];
    outRayEnd[3] = outRayStart[3];

    // Step 11: Get riding object and call ray check.  401bd108 `jal 0x401c2038` with
    // 401bd104 `daddu t0,zero,zero` (useMoveGroup = 0) and t1 = the riding object; its v0 is
    // this function's return value (401bd10c/401bd134, nothing rewrites v0 in between).
    int32_t ridingObj = CAM_get_target_riding_obj(
        reinterpret_cast<const void*>(static_cast<std::uintptr_t>(camTargetAddr)));  // jal 0x401c26a8
    return ::gamecore::CAM_act_ray_check_for_camera(
        dynamicsOut, outRayStart, outRayEnd, cameraman, false,
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(ridingObj))));  // jal 0x401c2038
}

// Exact port of get_status_camera_target_approach (PREVIEW GAMECORE 0x401BD140):
// UPGRADED: mods -- get_status_camera_target_approach is hookable
inline int32_t get_status_camera_target_approach(void* statusMgrRaw) {
    AOM_MOD_HOOK(get_status_camera_target_approach, statusMgrRaw);
    ::gamecore::StatusManager* const statusMgr = reinterpret_cast<::gamecore::StatusManager*>(statusMgrRaw);
    // 0x40109CF8 -> gamecore::getCurStatus (see the note on
    // get_upper_limit_clip_default_pitch_camera_target_approach above).
    return gamecore::getCurStatus(*statusMgr);
}

// Forward declaration for get_yaw_pitch_camera_target_lost_angle
namespace gamecore {
int computeCameraAnglesFromOffset(float* out_angle1, float* out_angle2, ::gamecore::CameraTargetLostAngle* obj,
                                  ::gamecore::CameraControlBlock* camera_work);
}

// Exact port of get_yaw_pitch_camera_target_lost_angle (PREVIEW GAMECORE 0x401BD4E0)
namespace gamecore {
inline int32_t get_yaw_pitch_camera_target_lost_angle(float* yawOut, float* pitchOut,
                                                      ::gamecore::CameraTargetLostAngle* lostAngleStruct,
                                                      ::gamecore::CameraControlBlock* cameraWork, float defaultYaw,
                                                      float defaultPitch) {
    ::gamecore::CameraTargetLostAngle* const lostAngleStructObj = lostAngleStruct;
    // Store defaults first (0x401BD4F0, 0x401BD4F8)
    *yawOut = defaultYaw;
    *pitchOut = defaultPitch;

    int32_t mode = lostAngleStructObj->attr;

    if (mode == 1) {
        // Mode 1: compute angles from offset (0x401BD50C jal 0x401bda80)
        // Call with: (yawOut, stackBuffer, lostAngleStruct, cameraWork)
        // The stack buffer output is discarded; only yawOut matters
        alignas(16) float unusedBuffer[4];
        ::gamecore::computeCameraAnglesFromOffset(yawOut, unusedBuffer, lostAngleStruct, cameraWork);
        return 1;
    } else if (mode == 2) {
        // Mode 2: use stored angles (0x401BD52C..0x401BD548)
        *yawOut = lostAngleStructObj->yaw;
        float storedPitch = lostAngleStructObj->pitch;
        // Use stored pitch only if it's less than current pitch (bc1tl at 0x401BD540)
        if (storedPitch < *pitchOut) {
            *pitchOut = storedPitch;
        }
        return 1;
    }

    // Other modes: return 0, defaults remain (0x401BD528)
    return 0;
}
}  // namespace gamecore

inline uint32_t isWithinAngularThreshold(int32_t* lostAngleWords, uintptr_t controlBlock);       // 0x401BD5A8
inline int32_t get_cur_attr_camera_default_angle(::gamecore::CameraDefaultAngle* defaultAngle);  // 0x401B99F0
inline int32_t is_must_reach_normal_default_angle(::gamecore::CameraControlBlock* camWork);      // 0x401B9A30
inline uint32_t CAM_get_target_riding_obj(const void* obj);                                      // 0x401C26A8
inline void checkProximityWithVectorDiff(uint8_t* outputState, const uint8_t* checkMode, uint8_t* targetObj, void* arg3,
                                         float defaultYaw);  // 0x401BD658
inline void vectorSubtractAndDispatch(uint8_t* dirOut, uint8_t* yawOut, uint8_t* pitchOut, const uint8_t* posA,
                                      const uint8_t* posB,
                                      float defaultYaw);  // 0x401BD820
namespace gamecore {
inline int32_t isTargetLostAngleOverLimit(uintptr_t obj);           // 0x401BD570
inline void CAM_act_warp_order_camera_warp_cntrl(char* warpCntrl);  // 0x401C2C80
inline void GAMEUTIL_set_data_by_dynamics_collision_info(int32_t* collisionInfo, const uint8_t* dynamicsResult,
                                                         int32_t mode);  // 0x401099A8
}  // namespace gamecore

// Exact port of doit_camera_target_lost_angle (RETAIL GAMECORE 0x401DB808)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BD2F0 -- retail control block and game camera offsets
// UPGRADED: mods -- doit_camera_target_lost_angle is hookable
inline void doit_camera_target_lost_angle(int32_t* lostAngle, char* camTarget, char* gameCam, char* targetWork) {
    AOM_MOD_HOOK(doit_camera_target_lost_angle, lostAngle, camTarget, gameCam, targetWork);
    ::gamecore::CameraControlBlock* const camTargetObj = reinterpret_cast<::gamecore::CameraControlBlock*>(camTarget);
    char* const targetVis = reinterpret_cast<char*>(&camTargetObj->targetVisibility);
    uint8_t* const lost = reinterpret_cast<uint8_t*>(lostAngle);
    ::gamecore::CameraTargetLostAngle* const lostAngleObj =
        reinterpret_cast<::gamecore::CameraTargetLostAngle*>(lostAngle);

    if (camTargetObj->targetVisibility.visibleWord == 0) {  // 401BD320/24
        // 401BD334/40/50 -- three `bnel`/`bne`, and only all three passing skips the store.
        if (lostAngleObj->attr == 1 &&
            reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->curMode == ::gamecore::kGameCameraModeNormal &&
            ::gamecore::CAM_is_acting_view_cut_avoid_cntrl(
                reinterpret_cast<const int32_t*>(camTargetObj->viewCutAvoidCntrl))) {
            return;
        }
        lostAngleObj->attr = 0;
        return;
    }

    // 401BD360  a0/a1 still hold the incoming lostAngle/camTarget.
    if (isWithinAngularThreshold(lostAngle, reinterpret_cast<uintptr_t>(camTarget)) == 1) {
        // a1 = gameCam is set before the call, but the callee reads only a0 -- a dead EABI slot.
        if (get_cur_attr_camera_default_angle(&camTargetObj->defaultAngle) == ::gamecore::kCameraDefaultAttrLostAngle &&
            ::gamecore::isTargetLostAngleOverLimit(reinterpret_cast<uintptr_t>(lostAngle)) == 1) {
            ::gamecore::CAM_act_warp_order_camera_warp_cntrl(reinterpret_cast<char*>(&camTargetObj->warpCntrl));
        }
        lostAngleObj->attr = 0;  // all three arms store
        return;
    }

    if (is_must_reach_normal_default_angle(camTargetObj) == 0                    // 401BD3B0
        && ::gamecore::getCurStatus(camTargetObj->targetVisibility.status) == 0  // 401BD3C0
        && camTargetObj->targetVisibility.visibleWord == 1) {                    // 401BD3CC
        checkProximityWithVectorDiff(lost,                                       // 401BD3E4
                                     reinterpret_cast<uint8_t*>(&camTargetObj->targetVisibility.collisionInfo),
                                     reinterpret_cast<uint8_t*>(camTarget), targetWork, camTargetObj->camData[0].yaw);
        return;
    }

    if (lostAngleObj->attr == 0) {  // 401BD3F8
        return;
    }

    alignas(16) uint8_t dynamics[48];       // sp+0
    alignas(16) uint8_t collisionInfo[96];  // sp+48
    const uint32_t ridingObj = CAM_get_target_riding_obj(reinterpret_cast<char*>(&camTargetObj->camTarget));
    // 401BD420  a0=sp, a1=s0(targetVis), a2=lostAngle+0x30, a3=targetWork, t0=0, t1=ridingObj.
    if (::gamecore::CAM_act_ray_check_for_camera(
            dynamics, targetVis, reinterpret_cast<uint8_t*>(lostAngleObj->lostPos), targetWork, false,
            reinterpret_cast<void*>(static_cast<uintptr_t>(ridingObj))) != 0) {  // 401BD428
        // 401BD468..78.  a1 still holds lostAngle+0x20 from the 401BD42C delay slot, and t0 is
        // still s0 = targetVis -- 401BD430 (which would retarget s0) is on the other arm.
        vectorSubtractAndDispatch(
            reinterpret_cast<uint8_t*>(lostAngleObj->lostDir), reinterpret_cast<uint8_t*>(&lostAngleObj->yaw),
            reinterpret_cast<uint8_t*>(&lostAngleObj->pitch), reinterpret_cast<const uint8_t*>(lostAngleObj->lostPos),
            reinterpret_cast<const uint8_t*>(targetVis), lostAngleObj->yaw);
        return;
    }
    ::gamecore::GAMEUTIL_set_data_by_dynamics_collision_info(  // 401BD43C
        reinterpret_cast<int32_t*>(collisionInfo), dynamics, 0);
    checkProximityWithVectorDiff(lost, collisionInfo,  // 401BD454
                                 reinterpret_cast<uint8_t*>(camTarget), targetWork, lostAngleObj->yaw);
}

// Exact port of constructor_camera_target_lost_angle (PREVIEW GAMECORE 0x401BD4A8)
// UPGRADED: mods -- constructor_camera_target_lost_angle is hookable
inline void constructor_camera_target_lost_angle(int32_t* lostAngle) {
    AOM_MOD_HOOK(constructor_camera_target_lost_angle, lostAngle);
    ::gamecore::CameraTargetLostAngle* const lostAngleObj =
        reinterpret_cast<::gamecore::CameraTargetLostAngle*>(lostAngle);
    lostAngleObj->attr = 0;

    // ZUnitVector (0,0,1,0) -- reloc NAME at 0x401bd4ac/b0
    lostAngleObj->lostDir[0] = 0.0f;
    lostAngleObj->lostDir[1] = 0.0f;
    lostAngleObj->lostDir[2] = 1.0f;
    lostAngleObj->lostDir[3] = 0.0f;

    lostAngleObj->yaw = 0.0f;
    lostAngleObj->pitch = 0.0f;

    // ZeroPoint (0,0,0,1) -- reloc NAME at 0x401bd4bc/c4
    lostAngleObj->lostPos[0] = 0.0f;
    lostAngleObj->lostPos[1] = 0.0f;
    lostAngleObj->lostPos[2] = 0.0f;
    lostAngleObj->lostPos[3] = 1.0f;
}

// Exact port of is_exist_camera_target_lost_angle (PREVIEW GAMECORE 0x401BD560):
// UPGRADED: mods -- is_exist_camera_target_lost_angle is hookable
inline bool is_exist_camera_target_lost_angle(const int32_t* lostAngle) {
    AOM_MOD_HOOK(is_exist_camera_target_lost_angle, lostAngle);
    return reinterpret_cast<const ::gamecore::CameraTargetLostAngle*>(lostAngle)->attr != 0;
}

// Exact port of is_exist_camera_target_visible_angle (PREVIEW GAMECORE 0x401BDFB0):
// UPGRADED: mods -- is_exist_camera_target_visible_angle is hookable
inline int32_t is_exist_camera_target_visible_angle(const int32_t* visibleAngle) {
    AOM_MOD_HOOK(is_exist_camera_target_visible_angle, visibleAngle);
    return *visibleAngle;
}

inline void reset_camera_target_visible_angle_manager(int32_t* mgr);
inline void set_parameter_camera_target_visible_angle_manager(float angleDeg, float param2, char* mgr, int32_t count);

// Exact port of constructor_camera_target_visible_angle_manager (RETAIL GAMECORE 0x401DC4D0)
// UPGRADED: mods -- constructor_camera_target_visible_angle_manager is hookable
inline void constructor_camera_target_visible_angle_manager(char* visAngleMgr) {
    AOM_MOD_HOOK(constructor_camera_target_visible_angle_manager, visAngleMgr);
    reset_camera_target_visible_angle_manager(reinterpret_cast<int32_t*>(visAngleMgr));
    set_parameter_camera_target_visible_angle_manager(180.0f, 2.0f, visAngleMgr, 15);
}

// Exact port of set_parameter_camera_target_visible_angle_manager (RETAIL GAMECORE 0x401DC510)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BDFF8 -- one multiply by the pi/180 word replaces pi then /180
// UPGRADED: mods -- set_parameter_camera_target_visible_angle_manager is hookable
inline void set_parameter_camera_target_visible_angle_manager(float angleDeg, float param2, char* mgr, int32_t count) {
    AOM_MOD_HOOK(set_parameter_camera_target_visible_angle_manager, angleDeg, param2, mgr, count);
    ::gamecore::CameraTargetVisibleAngleManager* const mgrObj =
        reinterpret_cast<::gamecore::CameraTargetVisibleAngleManager*>(mgr);
    mgrObj->probeCount = count;
    // Ensure count is even (round up if odd)
    if (((count / 2) << 1) == (count - 1)) {
        mgrObj->probeCount = count + 1;
    }
    int32_t finalCount = mgrObj->probeCount;
    // Clamp to max 20
    if (finalCount > 0x14) {
        finalCount = 0x14;
        mgrObj->probeCount = 0x14;
    }
    mgrObj->keepTime = param2;
    float angleRad = angleDeg * 0x1.1df46ap-6f;  // 0x3C8EFA35
    mgrObj->angleRange = angleRad;
    mgrObj->angleStep = ::vu0::ps2_div(angleRad, static_cast<float>(finalCount));
}

// Exact port of reset_camera_target_visible_angle_manager (PREVIEW GAMECORE 0x401BE080)
// UPGRADED: mods -- reset_camera_target_visible_angle_manager is hookable
inline void reset_camera_target_visible_angle_manager(int32_t* mgr) {
    AOM_MOD_HOOK(reset_camera_target_visible_angle_manager, mgr);
    ::gamecore::CameraTargetVisibleAngleManager* const mgrObj =
        reinterpret_cast<::gamecore::CameraTargetVisibleAngleManager*>(mgr);
    mgrObj->probeIndex = 0;

    for (int i = 0; i < 20; i++) {
        ::gamecore::CameraTargetVisibleAngle* const entry = &mgrObj->entries[i];
        entry->visible = 0;  // Clear flags
        entry->yaw = 0.0f;
        entry->pitch = 0.0f;
        entry->time = 0.0f;
        // ZeroPoint (0,0,0,1) -> vec10
        entry->visibilityPos[0] = 0.0f;
        entry->visibilityPos[1] = 0.0f;
        entry->visibilityPos[2] = 0.0f;
        entry->visibilityPos[3] = 1.0f;
        // ZeroPoint (0,0,0,1) -> vec20
        entry->camPos[0] = 0.0f;
        entry->camPos[1] = 0.0f;
        entry->camPos[2] = 0.0f;
        entry->camPos[3] = 1.0f;
    }

    mgrObj->heldAngleValid = 0;
    mgrObj->heldYaw = 0.0f;
    mgrObj->unused_heldPitch = 0.0f;
}

namespace manager {
inline float GAMEUTIL_increase_yaw(float yaw, float delta, int* outChanged);
inline void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw, float pitch);
}  // namespace manager

// Exact port of probeVisibleAngleCandidate (RETAIL GAMECORE 0x401DC100), unnamed FUN_401bdbe8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BDBE8 -- visibility +0x520, CAM target +0x23C, yaw/pitch +0xA94/+0xAA4
// UPGRADED: mods -- probeVisibleAngleCandidate is hookable
inline void probeVisibleAngleCandidate(char* visAngleMgr, ::gamecore::CameraControlBlock* ctrl, void* cameraman) {
    AOM_MOD_HOOK(probeVisibleAngleCandidate, visAngleMgr, ctrl, cameraman);
    ::gamecore::CameraTargetVisibleAngleManager* const mgr =
        reinterpret_cast<::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr);
    const float baseYaw = ctrl->defaultAngle.visibleYawCntrl.currentAngle;
    const float pitch = ctrl->defaultAngle.visiblePitchCntrl.currentAngle;

    int32_t count = mgr->probeIndex;
    if (!(count < mgr->probeCount)) {
        mgr->probeIndex = 0;
        count = 0;
    }
    float step = mgr->angleStep * static_cast<float>((count + 2) / 2);
    if (count % 2 == 1) {
        step = -step;
    }
    const float yaw = ::manager::GAMEUTIL_increase_yaw(baseYaw, step, nullptr);

    alignas(16) float camPos[4];
    alignas(16)::vu0::vec4f dir;
    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(&dir, yaw, pitch);
    ::gamecore::CAM_get_camera_position_by_look_at(ctrl->camData[0].distance, camPos,
                                                   reinterpret_cast<const float*>(&dir), &ctrl->camData[0].lookAt[0]);

    ::gamecore::CameraTargetVisibleAngle* const entry = &mgr->entries[mgr->probeIndex];
    entry->visible = 0;
    entry->pitch = 0.0f;
    entry->yaw = 0.0f;
    entry->time = 0.0f;
    std::memcpy(entry->visibilityPos, ::ZeroPoint, 16);
    std::memcpy(entry->camPos, ::ZeroPoint, 16);
    const uint32_t ridingObj = ::CAM_get_target_riding_obj(reinterpret_cast<char*>(&ctrl->camTarget));
    const int32_t visible = ::gamecore::CAM_act_ray_check_for_camera(
        nullptr, reinterpret_cast<char*>(&ctrl->targetVisibility), camPos, cameraman, false,
        reinterpret_cast<void*>(static_cast<uintptr_t>(ridingObj)));
    entry->visible = visible;
    if (visible == 1) {
        entry->yaw = yaw;
        entry->pitch = pitch;
        entry->time = 0.0f;
        std::memcpy(entry->visibilityPos, ctrl->targetVisibility.visibilityPos, 16);
        std::memcpy(entry->camPos, camPos, 16);
    }
    mgr->probeIndex = mgr->probeIndex + 1;
}

// Exact port of doit_camera_target_visible_angle_manager (PREVIEW GAMECORE 0x401BE0D8)
// UPGRADED: mods -- doit_camera_target_visible_angle_manager is hookable
inline void doit_camera_target_visible_angle_manager(float deltaTime, char* visAngleMgr,
                                                     ::gamecore::CameraControlBlock* camTarget, char* gameCam,
                                                     char* targetWork) {
    AOM_MOD_HOOK(doit_camera_target_visible_angle_manager, deltaTime, visAngleMgr, camTarget, gameCam, targetWork);
    ::gamecore::CameraTargetVisibleAngleManager* const mgrObj =
        reinterpret_cast<::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr);
    ::gamecore::CameraTargetVisibleAngle* entry = mgrObj->entries;
    float maxTime = mgrObj->keepTime;

    for (int i = 0; i < 20; i++) {
        if (entry->visible == 1) {
            // Active entry: update timer
            float timer = entry->time;
            timer += deltaTime;
            entry->time = timer;

            if (timer >= maxTime) {
                // Timer expired: reset entry
                entry->visible = 0;
                entry->yaw = 0.0f;
                entry->pitch = 0.0f;
                entry->time = 0.0f;

                // ZeroPoint (0,0,0,1) -> vec10 and vec20
                std::memset(entry->visibilityPos, 0, 16);
                std::memset(entry->camPos, 0, 16);
                entry->visibilityPos[3] = 1.0f;
                entry->camPos[3] = 1.0f;
            }
        }
        ++entry;
    }

    probeVisibleAngleCandidate(visAngleMgr, camTarget, targetWork);
}

// Exact port of end_get_yaw_pitch_camera_target_visible_angle_manager (PREVIEW GAMECORE 0x401BE150):
namespace gamecore {
inline void end_get_yaw_pitch_camera_target_visible_angle_manager(char* mgr) {
    reinterpret_cast<::gamecore::CameraTargetVisibleAngleManager*>(mgr)->heldAngleValid = 0;
}
}  // namespace gamecore

// Exact port of get_view_angle_camera_view_angle_cntrl (PREVIEW GAMECORE 0x401C4EE8):
// UPGRADED: mods -- get_view_angle_camera_view_angle_cntrl is hookable
inline float get_view_angle_camera_view_angle_cntrl(const char* viewAngleCntrl) {
    AOM_MOD_HOOK(get_view_angle_camera_view_angle_cntrl, viewAngleCntrl);
    return reinterpret_cast<const ::gamecore::CameraViewAngleCntrl*>(viewAngleCntrl)->spring00.value;
}

float setAimTargetYawPitch(void* camWork, float yaw, float pitch, float deltaTime, int32_t mode);

void updateCameraAngleFromYawPitch(char* a0, char* a1, char* a2, int32_t a3, float f12);

inline float setAimTargetYawPitch(void* camWork, float yaw, float pitch, float deltaTime, int32_t mode);
inline void updateCameraAngleFromYawPitch(char* a0, char* a1, char* a2, int32_t a3, float f12);
// Exact port of updateCameraTargetVisibleAngle (PREVIEW GAMECORE 0x401B9D80)
// Name invented: not in the binary
// UPGRADED: mods -- updateCameraTargetVisibleAngle is hookable
inline void updateCameraTargetVisibleAngle(char* camWork,    // a0 -> s4
                                           char* target1,    // a1 -> s1
                                           char* target2,    // a2 -> s3
                                           char* target3,    // a3 -> s2
                                           float yaw,        // f12, forwarded (see banner above)
                                           float pitch,      // f13, forwarded (see banner above)
                                           float deltaTime,  // f14 -> f20
                                           int32_t mode      // t0 -> s0
) {
    AOM_MOD_HOOK(updateCameraTargetVisibleAngle, camWork, target1, target2, target3, yaw, pitch, deltaTime, mode);
    ::gamecore::CameraControlBlock* const target1Obj = reinterpret_cast<::gamecore::CameraControlBlock*>(target1);
    setAimTargetYawPitch(camWork, yaw, pitch, deltaTime, mode);

    // jal 0x401b9f90 with a0=s4, a1=s1, a2=s2, a3=s0, f12=f20
    updateCameraAngleFromYawPitch(camWork, target1, target3, mode, deltaTime);

    // Setup args for tail call: a0 = s4+0x390, a1 = s1, a2 = s3, a3 = s2, f12 = f20
    char* visAngleMgr = camWork + 0x390;

    if (mode == 1) {
        // j 0x401be080 (reset_camera_target_visible_angle_manager)
        reset_camera_target_visible_angle_manager(reinterpret_cast<int32_t*>(visAngleMgr));
    } else {
        doit_camera_target_visible_angle_manager(deltaTime, visAngleMgr, target1Obj, target2, target3);
    }
}

namespace manager {
struct AimAngleInterpCntrl;
float doit_aim_angle_interp_cntrl(float aimAngle, float deltaTime, float gameTime, AimAngleInterpCntrl& ctrl,
                                  bool reset);
}

// Exact port of setAimTargetYawPitch (PREVIEW GAMECORE 0x401B9F10), unnamed FUN_401b9f10
// Name invented: not in the binary
// UPGRADED: mods -- setAimTargetYawPitch is hookable
inline float setAimTargetYawPitch(void* camWork, float yaw, float pitch, float deltaTime, int32_t mode) {
    AOM_MOD_HOOK(setAimTargetYawPitch, camWork, yaw, pitch, deltaTime, mode);
    uint8_t* s0 = static_cast<uint8_t*>(camWork);
    ::gamecore::CameraDefaultAngle* const s0Obj = reinterpret_cast<::gamecore::CameraDefaultAngle*>(s0);
    s0Obj->aimTargetYaw = yaw;      // 0x401b9f48 swc1 f12,848(s0)
    s0Obj->aimTargetPitch = pitch;  // 0x401b9f54 swc1 f20,852(s0)  (f20 = f13)

    ::manager::doit_aim_angle_interp_cntrl(yaw, 0.0f, deltaTime, s0Obj->visibleYawCntrl, mode == 1);

    return ::manager::doit_aim_angle_interp_cntrl(pitch, 0.0f, deltaTime, s0Obj->visiblePitchCntrl, mode == 1);
}

namespace manager {
inline void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw, float pitch);
}
// Exact port of updateCameraAngleFromYawPitch (RETAIL GAMECORE 0x401D7AB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B9F90 -- visibility +0x520, CAM target +0x23C
// UPGRADED: mods -- updateCameraAngleFromYawPitch is hookable
// UNRECOVERABLE: the unnamed constant `1` GAMEUTIL_get_direction_by_yaw_pitch's call receives
// in its own a1 GPR slot (0x401b9fec `addiu a1,zero,1`, still live at the 0x400061e0 call
// because nothing overwrites a1 in between) plays no role in the canonical, widely-verified
// 3-argument signature (out, yaw, pitch) already established at
// manager/game_util/extend.h:570 and used at dozens of other call sites in this tree; treated
// here as a dead leftover, the same shape setAimTargetYawPitch above forwards an unread a1.
inline void updateCameraAngleFromYawPitch(char* camWork, char* target1, char* target3, int32_t mode, float deltaTime) {
    AOM_MOD_HOOK(updateCameraAngleFromYawPitch, camWork, target1, target3, mode, deltaTime);
    ::gamecore::CameraDefaultAngle* const camWorkObj = reinterpret_cast<::gamecore::CameraDefaultAngle*>(camWork);
    ::gamecore::CameraControlBlock* const target1Obj = reinterpret_cast<::gamecore::CameraControlBlock*>(target1);
    gamecore::StatusManager& statusMgr = camWorkObj->visibleStatus;

    if (mode == 1) {
        camWorkObj->visibleRayStatus = 1;                       // 0x401b9ff0
        gamecore::GAMEUTIL_reset_status_manager(statusMgr, 1);  // 0x401b9ff4 jal 0x40109c70
        return;
    }

    // 0x401ba00c: direction from yaw (camWork+0x364) / pitch (camWork+0x374).
    alignas(16) float dirBuf[4] = {};
    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(dirBuf),
                                                   camWorkObj->visibleYawCntrl.currentAngle,
                                                   camWorkObj->visiblePitchCntrl.currentAngle);

    // 0x401c1c78: camPos = lookAt + dir*(-distance).
    float* camPos = &camWorkObj->visibleCheckCamPos[0];
    float distance = target1Obj->camData[0].distance;
    float* lookAt = target1Obj->camData[0].lookAt;
    ::gamecore::CAM_get_camera_position_by_look_at(distance, camPos, dirBuf, lookAt);

    // Ray check from the target visibility to camPos against target3, excepting the riding object.
    uint32_t ridingObj = ::CAM_get_target_riding_obj(reinterpret_cast<char*>(&target1Obj->camTarget));
    int32_t rayResult = ::gamecore::CAM_act_ray_check_for_camera(
        nullptr, reinterpret_cast<char*>(&target1Obj->targetVisibility), camPos, target3, false,
        reinterpret_cast<void*>(static_cast<uintptr_t>(ridingObj)));

    gamecore::GAMEUTIL_doit_status_manager(deltaTime, statusMgr, rayResult, 0);

    if (gamecore::GAMEUTIL_get_status_continue_time_status_manager(statusMgr) >= 1.0f) {
        camWorkObj->visibleRayStatus = gamecore::getCurStatus(statusMgr);
    }
}

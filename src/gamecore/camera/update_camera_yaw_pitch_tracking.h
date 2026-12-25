#pragma once
// UNRECOVERABLE: none new.  Every argument position in this function was decided by a register
// number plus an already-settled callee signature; nothing was left to a coin flip.

#include "game_camera_struct.h"
#include "camera_yaw_pitch_tracking_block_struct.h"
#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "cameraman_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"

namespace gamecore {
void CAM_set_invisible_warp_apply_range_camera_warp_cntrl(float rangeMin, float rangeMax, char* warpCntrl);
std::int32_t CAM_act_warp_camera_warp_cntrl(float distThresh, float angleThresh, void* warpWork, void* unused_a1,
                                            void* cameraman);
bool CAM_is_visible_now_target_visibility(const char* visWork);
std::int32_t CAM_is_return_cam_posi_target_visibility(const char* visWork);
void CAM_init_aim_angle_rot(std::int32_t* work, std::int32_t modeParam);
void CAM_reset_view_cut_avoid_cntrl(std::int32_t* viewCutCntrl, std::int32_t initMode);
void driveAimRotationInterp(float* outYaw, float* outPitch, char* aimRotContext,
                            CameraYawPitchTrackingBlock* configBlock, std::int32_t* dataSource);
float CAM_get_update_yaw_by_view_cut_avoid_cntrl(float angle, float aimAngle, float deltaTime,
                                                 std::int32_t* viewCutWords, std::int32_t controlBlockAddr,
                                                 std::int32_t* camParamsRef);
float CAM_get_update_pitch_by_view_cut_avoid_cntrl(float angle, float aimAngle, float deltaTime,
                                                   std::int32_t* viewCutWords,
                                                   ::gamecore::CameraControlBlock* controlBlock,
                                                   std::int32_t* camParamsRef);
void CAM_get_camera_position_by_look_at(float distance, float* camPosOut, const float* direction,
                                        const float* lookAtPos);
// --- the five gamecore:: providers that are in NO TU (see BLOCKERS) ---
float get_camera_collision_data_base_filter_radius(float radius, float minRadius, float baseRadius);
void create_camera_collisionDB(float p1, float p2, float p3, void* finder, void* cameraman, void* listHandle,
                               void* exceptionObj, std::int32_t addTarget, void* pos1, void* pos2);
std::int32_t get_camera_collision_data(float param_f12, float param_f13, float param_f14, void* outBuf, void* camTarget,
                                       void* srcQuadA, void* srcQuadB, void* collArray, void* pathBasis,
                                       void* targetPos, std::int32_t layoutWord, std::int32_t sp00,
                                       std::int32_t warpMode, void* cameraman);
std::int32_t CAM_doit_subjective_target_visibility_and_update_cam_data(
    float dist, float dt, ::gamecore::CameraTargetVisibility* visWork, std::uint8_t* camData,
    ::gamecore::CameraControlBlock* cameraWork, std::uint8_t* toPos, std::uint8_t* origin, std::uint8_t* cameraman);
void CAM_doit_camera_warp_cntrl(void* warpWork, void* gameCam, float targetYaw, float targetPitch, float nearLookAtDist,
                                float deltaTime);
inline void CAM_doit_post_update_new_camera_data_target_offset(::gamecore::CameraTargetOffset* work,
                                                               ::gamecore::CameraControlBlock* camWork,
                                                               std::uint8_t* gameCam, std::uint8_t* extraData,
                                                               float dt);
}  // namespace gamecore

namespace manager {
float GAMEUTIL_get_difference_yaw_and_yaw(float yaw1, float yaw2);
float GAMEUTIL_get_difference_pitch_and_pitch(float pitch1, float pitch2);
int GAMEUTIL_is_nearly_equal_zero(float val, float epsilon);
int GAMEUTIL_is_diff_nearly_equal_zero3D(float epsilon, const float* a, const float* b);
std::int32_t GAMEUTIL_get_yaw_pitch_by_direction(float* yaw_out, float* pitch_out, const float* dir);
void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw, float pitch);
void GetCollisionDBRegion(float* outMidpoint, float* outRadius, const float* pointA, const float* pointB,
                          float regionOffset);
}  // namespace manager

bool is_safety_camera_default_angle(::gamecore::CameraDefaultAngle* defaultAngle);
void* get_game_camera(void* cameraman);
std::int32_t get_cur_camera_target(const char* cameraman);
std::uint32_t CAM_get_target_riding_obj(const void* obj);
std::int32_t get_camera_move_collision_group(const char* cameraman);
std::int32_t accumulateAimRegionHoldTimer(char* trackWork, const ::gamecore::CameraControlBlock* controlBlock,
                                          const ::gamecore::CameraYawPitchTrackingBlock* trackingBlock);

// Exact port of updateCameraYawPitchTracking (RETAIL GAMECORE 0x401E86D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CA540 -- retail control block; fixed filter radii; target-offset post update
// UPGRADED: mods -- updateCameraYawPitchTracking is hookable
inline void updateCameraYawPitchTracking(void* controlBlockRaw, void* aimTrackWork, void* trackingBlock,
                                         void* cameraman) {
    AOM_MOD_HOOK(updateCameraYawPitchTracking, controlBlockRaw, aimTrackWork, trackingBlock, cameraman);
    using namespace vu0;

    std::uint8_t* const controlBlockBytes = static_cast<std::uint8_t*>(controlBlockRaw);  // the control block
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockBytes);
    ::gamecore::CameraData* const slot1CamData = &controlBlock->camData[1];
    ::gamecore::CameraYawPitchTrackingBlock* const tracking =
        static_cast<::gamecore::CameraYawPitchTrackingBlock*>(trackingBlock);
    void* const savedAimTrackWork = aimTrackWork;
    void* const savedCameraman = cameraman;

    // The four alloca slices, one contiguous region.
    alignas(16) std::uint8_t allocaFrame[64];
    float* const pitchSlot = reinterpret_cast<float*>(allocaFrame + 0);
    float* const slotC = reinterpret_cast<float*>(allocaFrame + 16);
    float* const yawSlot = reinterpret_cast<float*>(allocaFrame + 32);
    float* const slotA = reinterpret_cast<float*>(allocaFrame + 48);

    alignas(16) std::uint8_t regionBuf[16];
    alignas(16) std::uint8_t dirQuad[16];
    float regionDist = 0.0f;  // GetCollisionDBRegion always writes it.
    bool defaultAngleApplied = false;

    const float tuning = cameraFrameDelta();

    const float startYaw = slot1CamData->yaw;
    const float startPitch = slot1CamData->pitch;

    std::memset(slotA, 0, 8);
    yawSlot[1] = startYaw;
    yawSlot[0] = startYaw;
    std::uint8_t* const warpWork = reinterpret_cast<std::uint8_t*>(&controlBlock->warpCntrl);
    std::memset(slotC, 0, 8);
    std::uint8_t* const visWork = reinterpret_cast<std::uint8_t*>(&controlBlock->targetVisibility);
    pitchSlot[1] = startPitch;
    pitchSlot[0] = startPitch;

    ::gamecore::CAM_set_invisible_warp_apply_range_camera_warp_cntrl(tracking->yawInnerWidth, tracking->pitchInnerWidth,
                                                                     reinterpret_cast<char*>(warpWork));

    // Consumed once, as get_camera_collision_data's sp+8.
    const std::int32_t warpState = ::gamecore::CAM_act_warp_camera_warp_cntrl(
        tracking->warpDistThresh, tracking->warpAngleThresh, warpWork, controlBlockBytes, savedCameraman);

    // A visible target, or a non-safety default angle, both take the else block.
    if (!::gamecore::CAM_is_visible_now_target_visibility(reinterpret_cast<const char*>(visWork)) &&
        is_safety_camera_default_angle(&controlBlock->defaultAngle)) {
        defaultAngleApplied = true;
        tracking->yaw = controlBlock->defaultYaw;
        tracking->pitch = controlBlock->defaultPitch;
    } else {
        if (::gamecore::CAM_is_return_cam_posi_target_visibility(reinterpret_cast<const char*>(visWork)) == 1 &&
            controlBlock->targetVisibility.collisionInfoB0.state == ::gamecore::kDynCollisionInfoOffPlane) {
            ::gamecore::CAM_init_aim_angle_rot(reinterpret_cast<std::int32_t*>(savedAimTrackWork), 0);
            ::gamecore::CAM_init_aim_angle_rot(
                reinterpret_cast<std::int32_t*>(
                    static_cast<::gamecore::CameraAimTrackWork*>(savedAimTrackWork)->aimRot44),
                1);
        }
        ::gamecore::CAM_reset_view_cut_avoid_cntrl(reinterpret_cast<std::int32_t*>(controlBlock->viewCutAvoidCntrl), 0);
    }

    // Writes yawSlot[0] and pitchSlot[0] only; the [1] elements keep the f20/f21 seeds unless the
    // block below overwrites them.
    ::gamecore::driveAimRotationInterp(yawSlot, pitchSlot, static_cast<char*>(savedAimTrackWork), tracking,
                                       reinterpret_cast<std::int32_t*>(controlBlockBytes));

    if (defaultAngleApplied) {
        std::uint8_t* const viewCut = controlBlock->viewCutAvoidCntrl;
        void* const gameCam = get_game_camera(savedCameraman);
        std::int32_t* const camParams =
            reinterpret_cast<std::int32_t*>(&static_cast<::gamecore::GameCamera*>(gameCam)->ctrl2C44);
        // a1: the callee declares this parameter and never reads it, so the narrowing is inert.
        yawSlot[1] = ::gamecore::CAM_get_update_yaw_by_view_cut_avoid_cntrl(
            startYaw, tracking->yaw, tuning, reinterpret_cast<std::int32_t*>(viewCut),
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(controlBlockBytes)), camParams);
        pitchSlot[1] = ::gamecore::CAM_get_update_pitch_by_view_cut_avoid_cntrl(
            startPitch, tracking->pitch, tuning, reinterpret_cast<std::int32_t*>(viewCut), controlBlock, camParams);
    }

    // Yaw: the larger of the two candidate deltas, tested against 0x38D1B717.
    slotA[0] = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(startYaw, yawSlot[0]);
    slotA[1] = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(startYaw, yawSlot[1]);
    float yawErr = slotA[0];
    slot1CamData->yaw = yawSlot[0];
    if (yawErr < slotA[1]) {
        yawErr = slotA[1];
        slot1CamData->yaw = yawSlot[1];
    }
    bool yawMoving = true;
    if (::manager::GAMEUTIL_is_nearly_equal_zero(yawErr, 9.999999747378752e-05f) == 1) {
        slot1CamData->yaw = startYaw;
        yawMoving = false;
    }
    tracking->yawMoving = yawMoving;

    // Pitch: the same shape.
    slotC[0] = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(startPitch, pitchSlot[0]);
    slotC[1] = ::manager::GAMEUTIL_get_difference_pitch_and_pitch(startPitch, pitchSlot[1]);
    float pitchErr = slotC[0];
    slot1CamData->pitch = pitchSlot[0];
    if (pitchErr < slotC[1]) {
        pitchErr = slotC[1];
        slot1CamData->pitch = pitchSlot[1];
    }
    bool pitchMoving = true;
    if (::manager::GAMEUTIL_is_nearly_equal_zero(pitchErr, 9.999999747378752e-05f) == 1) {
        slot1CamData->pitch = startPitch;
        pitchMoving = false;
    }
    tracking->pitchMoving = pitchMoving;

    if (tracking->yawMoving == 1 || pitchMoving) {
        ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(slot1CamData->direction),
                                                       slot1CamData->yaw, slot1CamData->pitch);
        ::gamecore::CAM_get_camera_position_by_look_at(slot1CamData->distance, slot1CamData->position,
                                                       slot1CamData->direction, slot1CamData->lookAt);
    }

    // Collision solve.
    std::uint8_t* const colBuf = reinterpret_cast<std::uint8_t*>(&controlBlock->camData[0]);
    std::uint8_t* const colDB = controlBlock->collisionFinder1800;
    std::uint8_t* const colOut = reinterpret_cast<std::uint8_t*>(&controlBlock->collisionData);
    // s5 is rebound here and is the camera pose from now on.
    ::gamecore::CameraData* const poseB = &controlBlock->camData[2];

    // 0x3F555555, 0x3DCCCCCC, 0x3ECCCCCC: each one ulp below 2/3, 0.1 and 0.4.
    constexpr float kRadiusRatio = 0x1.aaaaaap-1f;
    constexpr float kMinRadius = 0x1.999998p-4f;
    constexpr float kBaseRadius = 0x1.999998p-2f;
    const float radius =
        ::gamecore::get_camera_collision_data_base_filter_radius(kRadiusRatio, kMinRadius, kBaseRadius);
    ::manager::GetCollisionDBRegion(reinterpret_cast<float*>(regionBuf), &regionDist,
                                    reinterpret_cast<const float*>(colBuf), slot1CamData->position, radius);
    const std::int32_t moveGroup = get_camera_move_collision_group(static_cast<const char*>(savedCameraman));
    const std::uint32_t riding = CAM_get_target_riding_obj(reinterpret_cast<std::uint8_t*>(&controlBlock->camTarget));
    ::gamecore::create_camera_collisionDB(
        kRadiusRatio, kMinRadius, kBaseRadius, colDB, savedCameraman,
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(moveGroup))),
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(riding)), 1, colBuf, slot1CamData);

    const std::int32_t curTarget = get_cur_camera_target(static_cast<const char*>(savedCameraman));
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(curTarget)));
    const std::int32_t layoutWord = static_cast<const std::int32_t>(layout->posPtr.addr);

    ::gamecore::get_camera_collision_data(
        regionDist, slot1CamData->distance, tuning, colOut, controlBlockBytes, colBuf, slot1CamData, colDB, regionBuf,
        reinterpret_cast<std::uint8_t*>(&controlBlock->camData[1].lookAt[0]), layoutWord, 1, warpState, savedCameraman);

    // Copy the 0x3C-byte pose block s6 -> poseB (3 quads + 3 floats).
    store(poseB->position, load(slot1CamData->position));
    store(poseB->lookAt, load(slot1CamData->lookAt));
    store(poseB->direction, load(slot1CamData->direction));
    poseB->yaw = slot1CamData->yaw;
    poseB->pitch = slot1CamData->pitch;
    poseB->distance = slot1CamData->distance;

    if (*reinterpret_cast<const std::int32_t*>(colOut) == 1) {
        float* const dirOut = poseB->direction;
        store(poseB->position, load(controlBlock->collisionData.clipPos));
        {
            const vec4f a = load(controlBlock->camData[2].lookAt);
            const vec4f b = load(poseB->position);
            store(dirQuad, vec4f{a.x - b.x, a.y - b.y, a.z - b.z, a.w});  // vsub.xyz keeps w
            const float len = length3(load(dirQuad));
            poseB->distance = len;
            // The `div.s` is unconditional: no len != 0 guard.
            store(dirQuad, vmulbc_xyz_x(load(dirQuad), qmtc2(::vu0::ps2_div(1.0f, len))));
        }
        if (::manager::GAMEUTIL_is_diff_nearly_equal_zero3D(9.999999747378752e-05f,
                                                            reinterpret_cast<const float*>(dirOut),
                                                            reinterpret_cast<const float*>(dirQuad)) == 0) {
            // The 16-byte copy sits in the jal's delay slot: it lands before the callee reads a2.
            store(dirOut, load(dirQuad));
            ::manager::GAMEUTIL_get_yaw_pitch_by_direction(
                &controlBlock->camData[2].yaw, &controlBlock->camData[2].pitch, reinterpret_cast<const float*>(dirOut));
        }
    }

    std::uint8_t* const gameCam = static_cast<std::uint8_t*>(get_game_camera(savedCameraman));
    ::gamecore::CAM_doit_subjective_target_visibility_and_update_cam_data(
        poseB->distance, tuning, &controlBlock->targetVisibility, reinterpret_cast<std::uint8_t*>(poseB), controlBlock,
        reinterpret_cast<std::uint8_t*>(poseB), reinterpret_cast<std::uint8_t*>(&controlBlock->camData[2].lookAt[0]),
        static_cast<std::uint8_t*>(savedCameraman));
    ::gamecore::CAM_doit_post_update_new_camera_data_target_offset(&controlBlock->targetOffset, controlBlock, gameCam,
                                                                   static_cast<std::uint8_t*>(savedCameraman), tuning);

    {
        const std::int32_t st = *reinterpret_cast<const std::int32_t*>(colOut);
        controlBlock->collisionHit = st;
        const std::int32_t md = static_cast<std::int32_t>(controlBlock->collisionData.warped);
        controlBlock->collisionClear = (st == 1 && md != 1 && controlBlock->collisionData.pathCrossed == 0) ? 0 : 1;
        controlBlock->collisionWarped = md;
    }

    ::gamecore::CAM_doit_camera_warp_cntrl(warpWork, controlBlockBytes, tracking->yaw, tracking->pitch, -1.0f, tuning);

    accumulateAimRegionHoldTimer(static_cast<char*>(savedAimTrackWork), controlBlock, tracking);

    controlBlock->aimRegionHeld = static_cast<const ::gamecore::CameraAimTrackWork*>(savedAimTrackWork)->aimRegionHeld;
    controlBlock->aimRegionHoldTime =
        static_cast<const ::gamecore::CameraAimTrackWork*>(savedAimTrackWork)->regionHoldTime;

    if (defaultAngleApplied) {
        controlBlock->yawMoving = tracking->yawMoving;
        controlBlock->pitchMoving = tracking->pitchMoving;
    }
}

#pragma once
#include "../game_camera_struct.h"
#include "camera_collision_decls.h"
#include "../cameraman_struct.h"
#include "../../audio/bgm_demo_package.h"  // 0x401CFF50
#include "../cam_aim_controllers.h"        // 0x401D0040
#include "../cam.h"                        // 0x401C2970 / 0x401C2980
#include "../../nico/yaw_pitch_cntrl.h"    // ::gamecore::begin_nico_yaw_pitch_cntrl / YawPitchCntrl
#include "../camera_options_backend.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../camera_control_block_struct.h"

namespace manager {
void ConvertFromCollisionPointToDynamics(void* outDynamics, const void* collisionPoint);
void GetCollisionDBRegion(float* outMidpoint, float* outRadius, const float* pointA, const float* pointB,
                          float regionOffset);
float GAMEUTIL_get_difference_yaw_and_yaw(float yaw1, float yaw2);
float GAMEUTIL_get_difference_pitch_and_pitch(float pitch1, float pitch2);
int GAMEUTIL_is_nearly_equal_zero(float val, float epsilon);
void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* outDir, float yaw, float pitch);
}  // namespace manager

void* get_game_camera(void* cameraman);  // 0x401C5388

namespace gamecore {

inline std::int32_t GAMEUTIL_get_game_camera_free_mode_reverse_cntrlLR_bool(void);
inline std::int32_t GAMEUTIL_get_game_camera_free_mode_reverse_cntrlUD_bool(void);
inline float GAMEUTIL_get_game_camera_free_mode_angle_vel_ratio_float(void);

inline std::int32_t get_camera_collision_data(float, float, float, void*, void*, void*, void*, void*, void*, void*,
                                              std::int32_t, std::int32_t, std::int32_t, void*);

inline std::int32_t CAM_act_warp_camera_warp_cntrl(float distThresh, float angleThresh, void* warpWork, void*,
                                                   void* cameraman);
inline void set_reverse_input_yaw_flag_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl, uint32_t reverse);
inline void set_reverse_input_pitch_flag_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl, uint32_t reverse);
inline void set_yaw_parameter_effective_ratio_nico_yaw_pitch_cntrl(float ratio, YawPitchCntrl* cntrl);
inline void set_pitch_parameter_effective_ratio_nico_yaw_pitch_cntrl(float ratio, YawPitchCntrl* cntrl);
inline void set_base_yaw_nico_yaw_pitch_cntrl(float baseYaw, YawPitchCntrl* cntrl);
inline void set_base_pitch_nico_yaw_pitch_cntrl(float basePitch, YawPitchCntrl* cntrl);
inline void doit_nico_yaw_pitch_cntrl(float inX, float inZ, YawPitchCntrl* yp);
// 0x401C5388 ends `jr ra` with delay slot `addiu v0,a0,32`: takes a pointer, returns one.
inline float get_merge_yaw_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl);
inline float get_merge_pitch_nico_yaw_pitch_cntrl(YawPitchCntrl* cntrl);
// Third parameter is the f14 FLOAT the calls below fill from `*(float*)0x4020A970`; the fifth,
// controlBlockAddr / controlBlock (the a1 register), is declared-but-never-read in both bodies -- the yaw
// variant types it int32_t and the pitch variant char*, hence the two calls cast the same pointer two ways.
inline float CAM_get_update_yaw_by_view_cut_avoid_cntrl(float angle, float aimAngle, float deltaTime,
                                                        int32_t* viewCutWords, int32_t, int32_t* camParamsRef);
inline float CAM_get_update_pitch_by_view_cut_avoid_cntrl(float angle, float aimAngle, float deltaTime,
                                                          int32_t* viewCutWords,
                                                          ::gamecore::CameraControlBlock* controlBlock,
                                                          int32_t* camParamsRef);
inline float get_camera_collision_data_base_filter_radius(float radius, float minRadius, float baseRadius);
inline void create_camera_collisionDB(float p1, float p2, float p3, void* finder, void* cameraman, void* listHandle,
                                      void* exceptionObj, std::int32_t addTarget, void* pos1, void* pos2);
inline std::int32_t CAM_doit_subjective_target_visibility_and_update_cam_data(
    float dist, float dt, ::gamecore::CameraTargetVisibility* visWork, std::uint8_t* camData,
    ::gamecore::CameraControlBlock* cameraWork, std::uint8_t* toPos, std::uint8_t* origin, std::uint8_t* cameraman);
inline void CAM_doit_camera_warp_cntrl(void* warpWork, void* gameCam, float targetYaw, float targetPitch,
                                       float nearLookAtDist, float deltaTime);
inline void CAM_doit_post_update_new_camera_data_target_offset(::gamecore::CameraTargetOffset* work,
                                                               ::gamecore::CameraControlBlock* camWork,
                                                               std::uint8_t* gameCam, std::uint8_t* extraData,
                                                               float dt);
inline bool get_camera_position_float_by_hit_collision(float p1, float p2, float* posOut, const float* startPos,
                                                       const float* endPos, void* finder, void* cameraman,
                                                       void* exceptionObj, int32_t addTarget);
inline int32_t check_camera_position_float_by_collision(float posX, float posY, uint8_t* outResult,
                                                        uint8_t* optionalDynamicsPtr, uint8_t* collisionFinderState,
                                                        const uint8_t* basisInputVec, const char* cameraman,
                                                        void* optionalObjPtr, int32_t useCurrentTarget);

// Exact port of updateCameraWarpCollision (RETAIL GAMECORE 0x401E9B00)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CBBF0 -- retail control block; fixed filter radii; target-offset post update
// UPGRADED: AOM_CAM_SWAP_INVERT -- the two reverse-control flags are negated, so Normal and Reverse swap
// UPGRADED: mouse_look -- with the target in view, the frame's mouse counts turn the yaw and pitch by angle after the stick's turn, within the controller's limits
// UPGRADED: mods -- updateCameraWarpCollision is hookable
inline void updateCameraWarpCollision(void* controlBlockBytes, int32_t* modeCtrlWords, void* cameraman) {
    AOM_MOD_HOOK(updateCameraWarpCollision, controlBlockBytes, modeCtrlWords, cameraman);
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockBytes);
    using namespace vu0;

    uint8_t* ctrl = reinterpret_cast<uint8_t*>(controlBlockBytes);
    ::gamecore::CameraControlBlock* const ctrlObj = reinterpret_cast<::gamecore::CameraControlBlock*>(ctrl);
    int32_t* p2_1 = modeCtrlWords + 1;
    auto word = [ctrl](int off) -> int32_t& { return *reinterpret_cast<int32_t*>(ctrl + off); };
    auto real = [ctrl](int off) -> float& { return *reinterpret_cast<float*>(ctrl + off); };
    const float frameDelta = cameraFrameDelta();
    bool safety = false;
    bool changed = false;

    int32_t* viewCut = reinterpret_cast<int32_t*>(ctrlObj->viewCutAvoidCntrl);
    uint8_t* visibility = reinterpret_cast<std::uint8_t*>(&ctrlObj->targetVisibility);

    // The result is the twelfth argument of get_camera_collision_data below.
    const int32_t warpResult = CAM_act_warp_camera_warp_cntrl(
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraFreeModeParam>(static_cast<uint32_t>(*modeCtrlWords))
            ->warpDistThresh,
        -1.0f, reinterpret_cast<std::uint8_t*>(&ctrlObj->warpCntrl), controlBlockBytes, cameraman);
    const float baseYaw = ctrlObj->camData[1].yaw;
    const float basePitch = ctrlObj->camData[1].pitch;
    float curYaw = baseYaw;
    float curPitch = basePitch;

    const std::int32_t swap = CameraOptionsBackend::swapInvert() ? 1 : 0;
    set_reverse_input_yaw_flag_nico_yaw_pitch_cntrl(
        reinterpret_cast<YawPitchCntrl*>(p2_1),
        static_cast<uint32_t>(GAMEUTIL_get_game_camera_free_mode_reverse_cntrlLR_bool() ^ swap));
    set_reverse_input_pitch_flag_nico_yaw_pitch_cntrl(
        reinterpret_cast<YawPitchCntrl*>(p2_1),
        static_cast<uint32_t>(GAMEUTIL_get_game_camera_free_mode_reverse_cntrlUD_bool() ^ swap));
    float ratio = GAMEUTIL_get_game_camera_free_mode_angle_vel_ratio_float();
    set_yaw_parameter_effective_ratio_nico_yaw_pitch_cntrl(ratio, reinterpret_cast<YawPitchCntrl*>(p2_1));
    ratio = GAMEUTIL_get_game_camera_free_mode_angle_vel_ratio_float();
    set_pitch_parameter_effective_ratio_nico_yaw_pitch_cntrl(ratio, reinterpret_cast<YawPitchCntrl*>(p2_1));
    set_base_yaw_nico_yaw_pitch_cntrl(curYaw, reinterpret_cast<YawPitchCntrl*>(p2_1));
    set_base_pitch_nico_yaw_pitch_cntrl(curPitch, reinterpret_cast<YawPitchCntrl*>(p2_1));

    doit_nico_yaw_pitch_cntrl(-ctrlObj->yawInput, -ctrlObj->pitchInput, reinterpret_cast<YawPitchCntrl*>(p2_1));

    if (::gamecore::CAM_is_visible_now_target_visibility(reinterpret_cast<const char*>(visibility)) == 1) {
        if (::gamecore::CAM_is_return_cam_posi_target_visibility(reinterpret_cast<const char*>(visibility)) == 1 &&
            ctrlObj->targetVisibility.collisionInfoB0.state == ::gamecore::kDynCollisionInfoOffPlane) {
            ::gamecore::begin_nico_yaw_pitch_cntrl(*reinterpret_cast<::gamecore::YawPitchCntrl*>(p2_1), curYaw,
                                                   curPitch);
        }
        curYaw = get_merge_yaw_nico_yaw_pitch_cntrl(reinterpret_cast<YawPitchCntrl*>(p2_1));
        curPitch = get_merge_pitch_nico_yaw_pitch_cntrl(reinterpret_cast<YawPitchCntrl*>(p2_1));
        if (CameraOptionsBackend::mouseLookMoves()) {
            const YawPitchCntrl* const yp = reinterpret_cast<const YawPitchCntrl*>(p2_1);
            const float dYaw = CameraOptionsBackend::mouseLookYaw(yp->reverseInputYawFlag);
            const float yawWas = curYaw, pitchWas = curPitch;
            if (yp->maxMinYawFlag1 == 1 || yp->maxMinYawFlag2 == 1)
                curYaw = ::manager::GAMEUTIL_increase_yaw_limit_clip_extend(
                    0, static_cast<uint32_t>(yp->maxMinYawFlag1), static_cast<uint32_t>(yp->maxMinYawFlag2), 0, curYaw,
                    dYaw, yp->maxMinYawMax, yp->maxMinYawMin);
            else
                curYaw = ::manager::GAMEUTIL_increase_yaw(curYaw, dYaw, nullptr);
            curPitch = ::manager::GAMEUTIL_increase_pitch(
                curPitch, CameraOptionsBackend::mouseLookPitch(yp->reverseInputPitchFlag), yp->maxMinPitchMax,
                yp->maxMinPitchMin, nullptr, 0);
            CameraOptionsBackend::mouseLook().yawMoved =
                ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(yawWas, curYaw);
            CameraOptionsBackend::mouseLook().pitchMoved = curPitch - pitchWas;
        }
        CAM_reset_view_cut_avoid_cntrl(viewCut, 0);
    } else if (::is_safety_camera_default_angle(&ctrlObj->defaultAngle) != 1) {
        CAM_reset_view_cut_avoid_cntrl(viewCut, 0);
    } else {
        int32_t* camParams =
            reinterpret_cast<int32_t*>(&static_cast<::gamecore::GameCamera*>(get_game_camera(cameraman))->ctrl2C44);
        curYaw = CAM_get_update_yaw_by_view_cut_avoid_cntrl(
            curYaw, ctrlObj->defaultYaw, frameDelta, viewCut,
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(controlBlockBytes)), camParams);
        curPitch = CAM_get_update_pitch_by_view_cut_avoid_cntrl(curPitch, ctrlObj->defaultPitch, frameDelta, viewCut,
                                                                controlBlock, camParams);
        safety = true;
    }

    if (::manager::GAMEUTIL_is_nearly_equal_zero(::manager::GAMEUTIL_get_difference_yaw_and_yaw(baseYaw, curYaw),
                                                 1.0e-4f) == 0) {
        changed = true;
        ctrlObj->camData[1].yaw = curYaw;
        if (safety) {
            ctrlObj->yawMoving = 1;
        }
    }
    if (::manager::GAMEUTIL_is_nearly_equal_zero(
            ::manager::GAMEUTIL_get_difference_pitch_and_pitch(basePitch, curPitch), 1.0e-4f) == 0) {
        changed = true;
        ctrlObj->camData[1].pitch = curPitch;
        if (safety) {
            ctrlObj->pitchMoving = 1;
        }
    }

    uint8_t* camPos = reinterpret_cast<std::uint8_t*>(&ctrlObj->camData[1]);
    if (changed) {
        ::manager::GAMEUTIL_get_direction_by_yaw_pitch(
            reinterpret_cast<::vu0::vec4f*>(&ctrlObj->camData[1].direction[0]), ctrlObj->camData[1].yaw,
            ctrlObj->camData[1].pitch);
        ::gamecore::CAM_get_camera_position_by_look_at(ctrlObj->camData[1].distance, reinterpret_cast<float*>(camPos),
                                                       &ctrlObj->camData[1].direction[0],
                                                       &ctrlObj->camData[1].lookAt[0]);
    }

    uint8_t* lookAt = reinterpret_cast<std::uint8_t*>(&ctrlObj->camData[0]);
    uint8_t* collisionFinder = ctrlObj->collisionFinder1800;
    uint8_t* collisionData = reinterpret_cast<std::uint8_t*>(&ctrlObj->collisionData);
    uint8_t* result = reinterpret_cast<std::uint8_t*>(&ctrlObj->camData[2]);

    // 0x3F555555, 0x3DCCCCCC, 0x3ECCCCCC: each one ulp below 2/3, 0.1 and 0.4.
    constexpr float kRadiusRatio = 0x1.aaaaaap-1f;
    constexpr float kMinRadius = 0x1.999998p-4f;
    constexpr float kBaseRadius = 0x1.999998p-2f;
    float radius = get_camera_collision_data_base_filter_radius(kRadiusRatio, kMinRadius, kBaseRadius);
    alignas(16) uint8_t region[16];
    alignas(16) uint8_t dir[16];
    float regionRadius;
    ::manager::GetCollisionDBRegion(reinterpret_cast<float*>(region), &regionRadius,
                                    reinterpret_cast<const float*>(lookAt), reinterpret_cast<const float*>(camPos),
                                    radius);

    int32_t moveGroup = get_camera_move_collision_group(reinterpret_cast<const char*>(cameraman));
    void* riding = reinterpret_cast<void*>(static_cast<uintptr_t>(
        static_cast<uint32_t>(::CAM_get_target_riding_obj(reinterpret_cast<const char*>(&ctrlObj->camTarget)))));
    create_camera_collisionDB(kRadiusRatio, kMinRadius, kBaseRadius, collisionFinder, cameraman,
                              reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(moveGroup))), riding,
                              1, lookAt, camPos);

    int32_t camTarget = ::get_cur_camera_target(reinterpret_cast<const char*>(cameraman));
    ::manager::LayoutClass* layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camTarget)));
    get_camera_collision_data(regionRadius, ctrlObj->camData[1].distance, frameDelta, collisionData, controlBlockBytes,
                              lookAt, camPos, collisionFinder, region,
                              reinterpret_cast<uint8_t*>(&ctrlObj->camData[1].lookAt[0]),
                              static_cast<int32_t>(layout->posPtr.addr), 0, warpResult, cameraman);

    std::memcpy(result, camPos, 0x30);
    ctrlObj->camData[2].yaw = ctrlObj->camData[1].yaw;
    ctrlObj->camData[2].pitch = ctrlObj->camData[1].pitch;
    ctrlObj->camData[2].distance = ctrlObj->camData[1].distance;

    if (*reinterpret_cast<int32_t*>(collisionData) == 1) {
        std::memcpy(result, ctrlObj->collisionData.clipPos, 16);
        store(dir, vmove_xyz(load(ctrlObj->camData[2].lookAt), vsub(load(ctrlObj->camData[2].lookAt), load(result))));
        float dist = length3(load(dir));
        ctrlObj->camData[2].distance = dist;
        store(dir, vmulbc_xyz_x(load(dir), qmtc2(::vu0::ps2_div(1.0f, dist))));

        if (::manager::GAMEUTIL_is_diff_nearly_equal_zero3D(1.0e-4f, &ctrlObj->camData[2].direction[0],
                                                            reinterpret_cast<const float*>(dir)) == 0) {
            std::memcpy(ctrlObj->camData[2].direction, dir, 16);
            ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&ctrlObj->camData[2].yaw, &ctrlObj->camData[2].pitch,
                                                           &ctrlObj->camData[2].direction[0]);
        }
    }

    uint8_t* gameCam = static_cast<uint8_t*>(get_game_camera(cameraman));
    CAM_doit_subjective_target_visibility_and_update_cam_data(
        ctrlObj->camData[2].distance, frameDelta, &ctrlObj->targetVisibility, result, ctrlObj, result,
        reinterpret_cast<uint8_t*>(&ctrlObj->camData[2].lookAt[0]), reinterpret_cast<uint8_t*>(cameraman));
    CAM_doit_post_update_new_camera_data_target_offset(&ctrlObj->targetOffset, ctrlObj, gameCam,
                                                       reinterpret_cast<uint8_t*>(cameraman), frameDelta);

    const int32_t hit = *reinterpret_cast<int32_t*>(collisionData);
    const int32_t hitWordC = static_cast<int32_t>(ctrlObj->collisionData.warped);
    ctrlObj->collisionHit = hit;
    if (hit == 1 && hitWordC != 1 && ctrlObj->collisionData.pathCrossed == 0) {
        ctrlObj->collisionClear = 0;
    } else {
        ctrlObj->collisionClear = 1;
    }
    ctrlObj->collisionWarped = hitWordC;

    CAM_doit_camera_warp_cntrl(reinterpret_cast<std::uint8_t*>(&ctrlObj->warpCntrl), controlBlockBytes, -1.0f, -1.0f,
                               -1.0f, frameDelta);
}

// Exact port of cameraMode8TargetVisibilityUpdate (RETAIL GAMECORE 0x401EB560)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CD568 -- retail control block and game camera; target-offset post update
// UPGRADED: mods -- cameraMode8TargetVisibilityUpdate is hookable
inline void cameraMode8TargetVisibilityUpdate(void* controlBlockBytes, void* lwsModeBytes, void* cameraman) {
    AOM_MOD_HOOK(cameraMode8TargetVisibilityUpdate, controlBlockBytes, lwsModeBytes, cameraman);
    using namespace vu0;

    uint8_t* ctrl = reinterpret_cast<uint8_t*>(controlBlockBytes);
    ::gamecore::CameraControlBlock* const ctrlObj = reinterpret_cast<::gamecore::CameraControlBlock*>(ctrl);
    ::gamecore::LwsAnimeModeBase* const work = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(lwsModeBytes);
    auto word = [ctrl](int off) -> int32_t& { return *reinterpret_cast<int32_t*>(ctrl + off); };
    auto real = [ctrl](int off) -> float& { return *reinterpret_cast<float*>(ctrl + off); };
    const float frameDelta = cameraFrameDelta();

    uint8_t* from = reinterpret_cast<std::uint8_t*>(&ctrlObj->camData[1]);
    uint8_t* to = reinterpret_cast<uint8_t*>(&ctrlObj->camData[1].lookAt[0]);
    uint8_t* result = reinterpret_cast<std::uint8_t*>(&ctrlObj->camData[2]);
    uint8_t* finder = ctrlObj->collisionFinder1814;

    const ::gamecore::GameCamera* const gameCam =
        static_cast<const ::gamecore::GameCamera*>(get_game_camera(cameraman));
    bgmDemoPackageTick(reinterpret_cast<int32_t*>(lwsModeBytes), gameCam->curMode != gameCam->prevMode);

    std::memcpy(to, work->curBaseData.lookAtPosi, 16);
    std::memcpy(from, work->curBaseData.camPosi, 16);

    store(ctrlObj->camData[1].direction, vmove_xyz(load(to), vsub(load(to), load(from))));
    float dLen = length3(load(ctrlObj->camData[1].direction));
    ctrlObj->camData[1].distance = dLen;
    store(ctrlObj->camData[1].direction,
          vmulbc_xyz_x(load(ctrlObj->camData[1].direction), qmtc2(::vu0::ps2_div(1.0f, dLen))));
    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&ctrlObj->camData[1].yaw, &ctrlObj->camData[1].pitch,
                                                   &ctrlObj->camData[1].direction[0]);

    if (work->collisionCheck == 1) {
        // In the low-4GB arena: the callee takes the 0x50-byte scratch as a word.
        static thread_local const std::uintptr_t s_temp = ::kernel::ps2mem::createPartition(80, 0x10);
        std::uint8_t* const temp = reinterpret_cast<std::uint8_t*>(s_temp);
        int32_t slot0xCC = reinterpret_cast<int32_t&>(work->parentObj.addr);
        void* exceptionObj = reinterpret_cast<void*>(static_cast<intptr_t>(slot0xCC));
        if (cameraCollisionCheckWrapper(temp, from, to, cameraman, exceptionObj) == 1) {
            uint8_t dynamics[48];
            ::manager::ConvertFromCollisionPointToDynamics(dynamics, temp);
            get_camera_position_float_by_hit_collision(
                work->collisionMinRadius, work->collisionBaseRadius, reinterpret_cast<float*>(result),
                reinterpret_cast<const float*>(to), reinterpret_cast<const float*>(dynamics), finder, cameraman,
                exceptionObj, 0);
            work->collisionStatus = 1;
        } else if (check_camera_position_float_by_collision(
                       work->collisionMinRadius, work->collisionBaseRadius, result, nullptr, finder, from,
                       reinterpret_cast<const char*>(cameraman), exceptionObj, 0) == 1) {
            work->collisionStatus = 1;
        }
    } else {
        std::memcpy(result, from, 16);
    }

    std::memcpy(ctrlObj->camData[2].lookAt, to, 16);

    store(ctrlObj->camData[2].direction,
          vmove_xyz(load(ctrlObj->camData[2].lookAt), vsub(load(ctrlObj->camData[2].lookAt), load(result))));
    float dLen2 = length3(load(ctrlObj->camData[2].direction));
    ctrlObj->camData[2].distance = dLen2;
    store(ctrlObj->camData[2].direction,
          vmulbc_xyz_x(load(ctrlObj->camData[2].direction), qmtc2(::vu0::ps2_div(1.0f, dLen2))));
    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&ctrlObj->camData[2].yaw, &ctrlObj->camData[2].pitch,
                                                   &ctrlObj->camData[2].direction[0]);

    uint8_t* gameCam2 = static_cast<uint8_t*>(get_game_camera(cameraman));
    CAM_doit_subjective_target_visibility_and_update_cam_data(
        ctrlObj->camData[2].distance, frameDelta, &ctrlObj->targetVisibility, result, ctrlObj, result,
        reinterpret_cast<uint8_t*>(&ctrlObj->camData[2].lookAt[0]), reinterpret_cast<uint8_t*>(cameraman));
    CAM_doit_post_update_new_camera_data_target_offset(&ctrlObj->targetOffset, ctrlObj, gameCam2,
                                                       reinterpret_cast<uint8_t*>(cameraman), frameDelta);

    uint8_t* collisionData = reinterpret_cast<std::uint8_t*>(&ctrlObj->collisionData);
    const int32_t hit = *reinterpret_cast<int32_t*>(collisionData);
    const int32_t hitWordC = static_cast<int32_t>(ctrlObj->collisionData.warped);
    ctrlObj->collisionHit = hit;
    if (hit == 1 && hitWordC != 1 && ctrlObj->collisionData.pathCrossed == 0) {
        ctrlObj->collisionClear = 0;
    } else {
        ctrlObj->collisionClear = 1;
    }
    ctrlObj->collisionWarped = hitWordC;

    CAM_doit_camera_warp_cntrl(reinterpret_cast<std::uint8_t*>(&ctrlObj->warpCntrl), controlBlockBytes, -1.0f, -1.0f,
                               -1.0f, frameDelta);
}
}  // namespace gamecore

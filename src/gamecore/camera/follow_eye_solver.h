#pragma once

#include "game_camera_struct.h"
#include <cstdint>
#include "cameraman_struct.h"
#include "../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::createPartition
#include "../../kernel/platform/coop_whistle_backend.h"  // calledHorse (UPGRADED)
#include "camera_options_backend.h"
#include "camera_colossus_turn_backend.h"
#include "camera_control_block_struct.h"

inline int32_t hasValidCurrentObject(const char* cameraman);        // 0x401CE750
inline void setModeOnCondition(char* gameCamera, void* camTarget);  // 0x401CE790
inline void updateCameraControlByMode(::gamecore::CameraControlBlock* controlBlock,
                                      const char* gameCamera);  // 0x401CE7D0
inline void trampolineToDispatcher(std::uintptr_t lwsModeAddr, std::uintptr_t controlBlockAddr,
                                   std::uintptr_t cameraTargetAddr);  // 0x401CE8D0
inline void dispatchWithCameraAnimationStatus(std::uintptr_t lwsModeAddr, std::uintptr_t controlBlockAddr,
                                              std::uintptr_t cameraTargetAddr);                     // 0x401CE8E8
inline int32_t isGameCameraModeWorkActive(void* obj);                                               // 0x401CE938
inline void dualStateMachineDispatcher(uint8_t* gameCamBytes, uint8_t* cameraman);                  // 0x401C7EB8
inline void dispatchStateTrampoline(::gamecore::GameCamera* gameCam, uint8_t* scriptCtx);           // 0x401C81D0
inline void doit_game_camera_controller_chain(void* camSubStruct, void* gameCam, void* scriptCtx);  // 0x401C85A8
namespace gamecore {
void updateStateWithXZDistance(::gamecore::CameraControlBlock* camSubStruct, ::gamecore::GameCamera* gameCam,
                               void* scriptCtx);  // 0x401C9610
inline void doit_camera_final_update(void* finalUpdate, ::gamecore::CameraControlBlock* controlBlock, void* gameCam,
                                     uint32_t cameraman,
                                     float deltaTime);  // RETAIL 0x401D87C0, camera_aim_control.h
}

namespace gamecore {

// 0x401c70a8 — mode selector, returns mode value
int32_t followEyeModeDetect(void* gameCamera, void* cameramanWork);

// 0x401ce840 — follow-param build
void driveCameraParamManager(void* camSubStruct, ::gamecore::GameCamera* gameCam, void* scriptCtx);

// 0x401ce9a0 — state update
void driveRollDoubleSpring(::gamecore::CameraControlBlock* camSubStruct, void* gameCam, int32_t stateFlag);

// 0x401cea88 — time scale ratio spring
void driveTimeScaleRatioDoubleSpring(::gamecore::CameraControlBlock* camSubStruct, void* gameCam, int32_t stateFlag);

void setCameraFinalParameters(void* scriptCtx, ::gamecore::CameraControlBlock* camSubStruct);

}  // namespace gamecore

// Callees with existing bodies — declarations to wire them up
namespace gamecore {
void CAM_doit_target(::gamecore::CameraTarget* camTarget, int32_t targetObj, float deltaTime);
}

inline int32_t get_cur_camera_target(const char* cameraman);

namespace gamecore {
inline void GAMEUTIL_get_1p_right_analog_input(float* outX, float* outY);
}

// GAMEUTIL_constructor_col_plane_info (0x40109690)
void GAMEUTIL_constructor_col_plane_info(void* self);

int32_t act_camera_cutout_game_camera_param_manager(int32_t paramMgr, int32_t gameCam);

// doit_camera_place_status (0x401bb9d0)
void doit_camera_place_status(float deltaTime, int32_t* placeStatus, std::uintptr_t scriptCtx,
                              std::uintptr_t forwardedCtx);

// CAM_doit_objective_target_visibility (0x401c2878)
namespace gamecore {
void CAM_doit_objective_target_visibility(::gamecore::CameraTargetVisibility* visWork, uint8_t* param2,
                                          ::gamecore::CameraControlBlock* controlBlock, uint8_t* param4,
                                          uint8_t* param5);
}

namespace gamecore {
inline void doit_camera_view_angle_cntrl(::gamecore::CameraViewAngleCntrl* viewAngleCntrl, void* gameCam, int resetFlag,
                                         float deltaTime);
}

// SetCameraResetSw (PREVIEW MANAGER 0x40272D78); the body is manager/camera/camera_reset_sw.h.
namespace manager {
inline void SetCameraResetSw(int value);
}

namespace gamecore {
namespace player_input_leaves_re {
inline std::int32_t GAMEUTIL_is_push_or_down_1p_button(std::int32_t mode, std::int32_t bit);
}
}
void updateTimerByDistanceCheck(::gamecore::CameraControlBlock* obj);     // 0x401cec00
std::uintptr_t setLwsModeFlag(void* obj, std::uintptr_t value);           // 0x401ce2f0
std::int32_t isCameraTimerPositive(::gamecore::CameraControlBlock* obj);  // 0x401ce3a8
// camera/get_camera_obj.h
uint32_t get_camera_obj(void* obj);  // 0x401c5298
// camera/cam_target_accessors.h
uint32_t CAM_get_target_obj(const void* obj);  // 0x401c26a0
// camera/cam.h -- both inside `namespace gamecore {` there (opens :214, closes :1781)
namespace gamecore {
int CAM_motion_kind_is_look_around_motion_target(const char* motionWork);             // 0x401c2530
uint64_t CAM_motion_kind_get_interest_dir_reset_attr_target(const char* motionWork);  // 0x401c25d0
}
namespace gamecore {
namespace player_input_leaves_re {
std::uintptr_t GetPlayerControlButtonContext();  // 0x4010b818
}
}
namespace gamecore {
int32_t GAMEUTIL_get_boss_interest_position(uint8_t* outPos, int32_t which);  // 0x40107730
}
namespace gamecore {
inline int32_t GAMEUTIL_get_riding_horse_object(uint32_t obj);  // 0x40108F38
}
namespace manager {
struct DoubleSpringInterpCntrl;
inline float* reset_double_spring_interp_cntrl(DoubleSpringInterpCntrl* ctrl, float val);  // 0x40209238
}
namespace gamecore {
int32_t CheckSwordIndicateAimPoint(std::uint32_t obj);
}  // 0x401af150
// game_util/gameutil_queries.h
namespace gamecore {
int32_t GAMEUTIL_get_horse_obj();
}  // 0x40108ea8
// manager/camera/camera_lws_animation.h (via manager/camera/camera_context.h)
namespace manager {
void* get_fixed_point_type_camera_lws_animation();  // MANAGER 0x402dae90
void* get_main_type_camera_lws_animation();         // MANAGER 0x402dae60
uint8_t* get_camera_position(uint8_t* cameraObj);   // MANAGER 0x402dba38
}

namespace gamecore {

// Exact port of followEyeModeDetect (RETAIL GAMECORE 0x401E5960)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C70A8 -- retail control block; button gates read the gameCam+0x3110 pair
// UPGRADED: AOM_CAM_NO_RECENTER -- the player or ridden motion's direction-reset attribute no longer selects mode 2
// UPGRADED: mouse_look -- the mouse moving this frame selects the free camera as the stick does, unless the focus key is held
// UPGRADED: coop -- while the free horse answers the player's whistle, the view turns to that horse
// UPGRADED: mods -- followEyeModeDetect is hookable
inline int32_t followEyeModeDetect(void* gameCamera, void* cameramanWork) {
    AOM_MOD_HOOK(followEyeModeDetect, gameCamera, cameramanWork);
    using ::gamecore::player_input_leaves_re::GAMEUTIL_is_push_or_down_1p_button;
    using ::gamecore::player_input_leaves_re::GetPlayerControlButtonContext;

    uint8_t* const gameCam = static_cast<uint8_t*>(gameCamera);
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(gameCam);
    uint8_t* const cameraman = static_cast<uint8_t*>(cameramanWork);
    uint8_t* const camSub = reinterpret_cast<uint8_t*>(&gc->controlBlock);
    ::gamecore::CameraControlBlock* const camSubObj = reinterpret_cast<::gamecore::CameraControlBlock*>(camSub);
    uint8_t* const camTarget = reinterpret_cast<uint8_t*>(&gc->controlBlock.camTarget);
    auto word = [](uint8_t* base, int off) -> int32_t& { return *reinterpret_cast<int32_t*>(base + off); };
    const uint32_t& buttonA = bossInterestKey();
    uint32_t& buttonLatch = bossInterestButtonLatch();
    const uint32_t& buttonB = interestKey();
    const float frameDelta = cameraFrameDelta();
    // `ld` of the two words at gameCam+0x3110 (low word +0x3110, high word +0x3114).
    auto pair3110 = [gc]() -> uint64_t {
        return *reinterpret_cast<const uint64_t*>(&gc->ctrl2FF0.objectInterestTarget);
    };

    int32_t result;

    if (GAMEUTIL_is_push_or_down_1p_button(0, buttonA) == 0) {
        buttonLatch = 0;
    }
    ::updateTimerByDistanceCheck(camSubObj);

    // The mode cascade; the first mode that takes returns to `decided`.
    [&]() {
        if (0 < word(gameCam, 0x2C40)) {
            result = kGameCameraModeReset;
        } else {
            result = kGameCameraModeLwsFixedPoint;
            if (::setLwsModeFlag(
                    reinterpret_cast<std::uint8_t*>(&gc->lwsFixedPoint),
                    reinterpret_cast<std::uintptr_t>(::manager::get_fixed_point_type_camera_lws_animation())) == 1) {
                return;
            }
            result = kGameCameraModeLwsMovie;
            if (::setLwsModeFlag(reinterpret_cast<std::uint8_t*>(&gc->lwsMovie),
                                 reinterpret_cast<std::uintptr_t>(::manager::get_main_type_camera_lws_animation())) ==
                1) {
                return;
            }
            result = kGameCameraModeLookAround;
            if (::gamecore::CAM_motion_kind_is_look_around_motion_target(reinterpret_cast<const char*>(camTarget)) !=
                1) {
                {
                    bool stick = false;
                    if (camSubObj->manualAllowed == 1) {
                        stick = camSubObj->yawInput != 0.0f || camSubObj->pitchInput != 0.0f;
                        if (!stick && ::gamecore::CameraOptionsBackend::mouseLookMoves())
                            stick = GAMEUTIL_is_push_or_down_1p_button(0, buttonA) == 0;
                    }
                    result = kGameCameraModeManual;
                    if (stick) {
                        return;
                    }
                }

                {
                    const int32_t prevMode = gc->prevMode;
                    bool interest = false;
                    if (static_cast<std::uint32_t>(camSubObj->interestAllowed) == 1 &&
                        ::isCameraTimerPositive(camSubObj) == 0 && buttonLatch == 0) {
                        bool pressed;
                        if (GAMEUTIL_is_push_or_down_1p_button(0, buttonA) == 1) {
                            pressed = true;
                        } else if (pair3110() != 0x0000000100000001ULL) {
                            pressed = false;
                        } else {
                            const std::uintptr_t ctx = GetPlayerControlButtonContext();
                            pressed =
                                GAMEUTIL_is_push_or_down_1p_button(
                                    0, *reinterpret_cast<const uint32_t*>(static_cast<std::uintptr_t>(ctx + 0x14))) ==
                                1;
                        }
                        if (pressed) {
                            alignas(16) uint8_t interestPos[16];
                            if (prevMode == kGameCameraModeBossInterest) {
                                interest = true;
                            } else if (::gamecore::GAMEUTIL_get_boss_interest_position(interestPos, 0) == 1) {
                                interest = true;
                            } else {
                                interest = ::gamecore::CheckSwordIndicateAimPoint(::CAM_get_target_obj(camTarget)) > 0;
                            }
                        }
                    }
                    result = kGameCameraModeBossInterest;
                    if (interest) {
                        return;
                    }
                }

                {
                    const uint32_t target =
                        static_cast<uint32_t>(::get_cur_camera_target(reinterpret_cast<const char*>(cameraman)));
                    bool horse = false;
                    if (static_cast<std::uint32_t>(camSubObj->interestAllowed) == 1 &&
                        ::isCameraTimerPositive(camSubObj) == 0 && ::gamecore::GAMEUTIL_get_horse_obj() != 0 &&
                        ::gamecore::GAMEUTIL_get_riding_horse_object(target) == 0) {
                        bool pressed = false;
                        if (pair3110() == 0x0000000100000000ULL) {
                            const std::uintptr_t ctx = GetPlayerControlButtonContext();
                            pressed =
                                GAMEUTIL_is_push_or_down_1p_button(
                                    0, *reinterpret_cast<const uint32_t*>(static_cast<std::uintptr_t>(ctx + 0x14))) ==
                                1;
                        }
                        if (pressed) {
                            horse = true;
                            word(gameCam, 0x3118) = static_cast<std::int32_t>(::kernel::platform::coop::calledHorse(
                                static_cast<std::uint32_t>(::gamecore::GAMEUTIL_get_horse_obj())));
                        }
                    }
                    if (!horse) {
                        word(gameCam, 0x3114) = 0;
                        word(gameCam, 0x3118) = 0;
                    }
                    result = kGameCameraModeObjectInterest;
                    if (horse) {
                        return;
                    }
                }

                {
                    ::gamecore::InterestCameraModeCtrl* const subCtrl = &gc->ctrl2D20;
                    bool reset = false;
                    if (0.0f < frameDelta) {
                        if (GAMEUTIL_is_push_or_down_1p_button(0, buttonB) == 1) {
                            subCtrl->resetState = ::gamecore::kInterestDirResetRequested;
                            subCtrl->resetAxes = ::gamecore::kInterestDirResetYawPitch;
                            reset = true;
                        } else if (!::gamecore::CameraOptionsBackend::recenterOff() &&
                                   ::gamecore::CAM_motion_kind_get_interest_dir_reset_attr_target(
                                       reinterpret_cast<const char*>(camTarget)) != 0) {
                            subCtrl->resetState = ::gamecore::kInterestDirResetRequested;
                            if (subCtrl->resetAxes == 0) {
                                subCtrl->resetAxes =
                                    static_cast<int32_t>(::gamecore::CAM_motion_kind_get_interest_dir_reset_attr_target(
                                        reinterpret_cast<const char*>(camTarget)));
                            }
                            reset = true;
                        }
                    }
                    if (!reset) {
                        if (subCtrl->resetState != ::gamecore::kInterestDirResetIdle) {
                            reset = true;
                            subCtrl->resetState = ::gamecore::kInterestDirResetReleasing;
                        }
                        if (!reset) {
                            subCtrl->resetAxes = 0;
                            subCtrl->resetState = ::gamecore::kInterestDirResetIdle;
                        }
                    }
                    result = reset ? kGameCameraModeInterestDirReset : kGameCameraModeNormal;
                }
            }
        }
    }();
    {
        const int32_t curMode = gc->curMode;
        bool clearLatch = curMode == kGameCameraModeReset || curMode == kGameCameraModeLwsMovie;
        if (!clearLatch) {
            clearLatch = ::act_camera_cutout_game_camera_param_manager(
                             static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gc->paramManager)),
                             static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(gameCam))) == 1;
        }
        if (clearLatch) {
            buttonLatch = 0;
            word(camSub, 0x1828) = 0;
        }
    }
    return result;
}

}  // namespace gamecore (closes the block opened above followEyeModeDetect)

namespace gamecore {

// Exact port of followEyeSolverMain (RETAIL GAMECORE 0x401E56E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C6E38 -- retail game camera / control block; doit_camera_final_update replaces updatePositionMovementVU0
// UPGRADED: AOM_CAM_NO_RECENTER -- notes right-stick pitch input for updateCameraWarpAimAngles's pitch hold; drops the hold on modes 0, 7, 8
// UPGRADED: AOM_AIM_RIGHT_STICK -- no right-stick input while the aim reads the right stick
// UPGRADED: mouse_look -- takes the mouse counts banked since the last frame for the free camera
// UPGRADED: AOM_CAM_TURN_WITH_COLOSSUS -- on a colossus the yaw it starts from turns with the colossus's root
// UPGRADED: mods -- followEyeSolverMain is hookable
inline void followEyeSolverMain(void* param_gameCam, void* param_cameraman) {
    AOM_MOD_HOOK(followEyeSolverMain, param_gameCam, param_cameraman);
    uint8_t* gameCam = static_cast<uint8_t*>(param_gameCam);
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(gameCam);
    uint8_t* cameraman = static_cast<uint8_t*>(param_cameraman);

    uint8_t* camSubStruct = reinterpret_cast<uint8_t*>(&gc->controlBlock);
    ::gamecore::CameraControlBlock* const camSubStructObj =
        reinterpret_cast<::gamecore::CameraControlBlock*>(camSubStruct);
    int32_t* const curModeCell = &gc->curMode;

    const float* pDeltaTime = &cameraFrameDelta();

    int32_t isControlled = ::hasValidCurrentObject(reinterpret_cast<const char*>(cameraman));

    if (isControlled == 1) {
        gc->standbyOk = 1;

        ::setModeOnCondition(reinterpret_cast<char*>(gameCam), cameraman);

        float* pYaw = &camSubStructObj->yawInput;
        float* pPitch = &camSubStructObj->pitchInput;
        ::gamecore::GAMEUTIL_get_1p_right_analog_input(pYaw, pPitch);
        if (::gamecore::CameraOptionsBackend::aimingWithRightStick())
            *pYaw = *pPitch = 0.0f;
        ::gamecore::CameraOptionsBackend::takeMouseLook();
        if (*pPitch != 0.0f || ::gamecore::CameraOptionsBackend::mouseLook().dy != 0.0f)
            ::gamecore::CameraOptionsBackend::pitchHold().settling = true;

        *curModeCell = followEyeModeDetect(gameCam, cameraman);
        ::gamecore::CameraColossusTurnBackend::step(camSubStructObj, *curModeCell);
        if (*curModeCell == kGameCameraModeReset || *curModeCell >= kGameCameraModeLwsFixedPoint)
            ::gamecore::CameraOptionsBackend::pitchHold().held = false;

        int32_t targetObj = ::get_cur_camera_target(reinterpret_cast<const char*>(cameraman));

        ::gamecore::CAM_doit_target(&camSubStructObj->camTarget, targetObj, *pDeltaTime);

        ::gamecore::CAM_doit_objective_target_visibility(
            &camSubStructObj->targetVisibility,                             // a0
            reinterpret_cast<std::uint8_t*>(&camSubStructObj->camData[0]),  // a1
            camSubStructObj,                                                // a2
            gameCam,                                                        // a3
            cameraman);                                                     // t0

        ::updateCameraControlByMode(camSubStructObj, reinterpret_cast<const char*>(gameCam));

        ::doit_camera_place_status(*pDeltaTime, reinterpret_cast<int32_t*>(&camSubStructObj->placeStatus),
                                   reinterpret_cast<std::uintptr_t>(gameCam),
                                   reinterpret_cast<std::uintptr_t>(cameraman));

        driveCameraParamManager(camSubStruct, gc, cameraman);

        ::dualStateMachineDispatcher(reinterpret_cast<uint8_t*>(gameCam), reinterpret_cast<uint8_t*>(cameraman));

        int32_t curMode = *curModeCell;
        if (curMode == kGameCameraModeLwsFixedPoint) {
            ::trampolineToDispatcher(
                reinterpret_cast<std::uintptr_t>(reinterpret_cast<std::uint8_t*>(&gc->lwsFixedPoint)),
                reinterpret_cast<std::uintptr_t>(camSubStruct), reinterpret_cast<std::uintptr_t>(cameraman));
        } else if (curMode == kGameCameraModeLwsMovie) {
            ::dispatchWithCameraAnimationStatus(
                reinterpret_cast<std::uintptr_t>(reinterpret_cast<std::uint8_t*>(&gc->lwsMovie)),
                reinterpret_cast<std::uintptr_t>(camSubStruct), reinterpret_cast<std::uintptr_t>(cameraman));
        }

        ::doit_game_camera_controller_chain(camSubStruct, gameCam, cameraman);

        ::dispatchStateTrampoline(gc, reinterpret_cast<uint8_t*>(cameraman));

        int32_t stateFlag = ::isGameCameraModeWorkActive(gameCam);

        driveRollDoubleSpring(camSubStructObj, gameCam, stateFlag);

        ::gamecore::doit_camera_view_angle_cntrl(&camSubStructObj->viewAngleCntrl, gameCam, stateFlag, *pDeltaTime);

        driveTimeScaleRatioDoubleSpring(camSubStructObj, gameCam, stateFlag);

        ::gamecore::doit_camera_final_update(camSubStructObj->finalUpdate, camSubStructObj, gameCam,
                                             static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(cameraman)),
                                             *pDeltaTime);

        setCameraFinalParameters(cameraman, camSubStructObj);

        curMode = *curModeCell;
        ::gamecore::LwsAnimeModeBase* modeWork = nullptr;
        if (curMode == kGameCameraModeLwsFixedPoint) {
            modeWork = &gc->lwsFixedPoint;
        } else if (curMode == kGameCameraModeLwsMovie) {
            modeWork = &gc->lwsMovie;
        }

        bool needsReset = false;
        if (camSubStructObj->collisionWarped == 1) {
            needsReset = true;
        } else if (curMode == kGameCameraModeReset) {
            needsReset = true;
        } else if (modeWork != nullptr && modeWork->noInterp == 1) {
            needsReset = true;
        } else if (::act_camera_cutout_game_camera_param_manager(
                       static_cast<int32_t>(reinterpret_cast<std::intptr_t>(&gc->paramManager)),
                       static_cast<int32_t>(reinterpret_cast<std::intptr_t>(gameCam))) == 1) {
            needsReset = true;
        }

        ::manager::SetCameraResetSw(needsReset ? 1 : 0);

        ::gamecore::updateStateWithXZDistance(camSubStructObj, gc, cameraman);
    } else {
        ::GAMEUTIL_constructor_col_plane_info(camSubStructObj->colPlaneInfo);

        setCameraFinalParameters(cameraman, camSubStructObj);
        ::gamecore::CameraColossusTurnBackend::reset();
    }

    gc->prevMode = *curModeCell;
}

}  // namespace gamecore

namespace gamecore {
int CAM_get_camera_space_axisXY(void* outAxisX, void* outAxisY, const void* basisIn, float angle);
}
float get_view_angle_camera_view_angle_cntrl(const char* viewAngleCntrl);
namespace gamecore {
inline void set_camera_parameter_cameraman(uint32_t* cameraman, float fov, const void* eye, const void* dir,
                                           const void* up);
}

namespace gamecore {

// Exact port of setCameraFinalParameters (PREVIEW GAMECORE 0x401CEB90)
// Name invented: not in the binary
// UPGRADED: mods -- setCameraFinalParameters is hookable
inline void setCameraFinalParameters(void* scriptCtx, ::gamecore::CameraControlBlock* camSubStruct) {
    AOM_MOD_HOOK(setCameraFinalParameters, scriptCtx, camSubStruct);
    ::gamecore::CameraControlBlock* camSub = camSubStruct;

    // 401ceba0: s1 = camSubStruct + 0x140 — the committed direction the integrator wrote.
    const void* dir = reinterpret_cast<uint8_t*>(&camSub->camData[3].direction[0]);

    // 401cebb0-c0: up = axisY of the camera space around `dir`, rolled by *(camSub+0x1C4).
    // outAxisX is a hard 0 in the binary, so the X axis is never produced.
    alignas(16) float up[4] = {};  // sp+0..15
    CAM_get_camera_space_axisXY(nullptr, up, dir, camSub->roll);

    // 401cebc4-c8: the field-of-view for this frame.
    float fov = ::get_view_angle_camera_view_angle_cntrl(reinterpret_cast<const char*>(&camSub->viewAngleCntrl));

    // 401cebcc-e0: eye/dir/up/fov onto the cameraman — the last write of the mode-0 chain.
    set_camera_parameter_cameraman(reinterpret_cast<uint32_t*>(scriptCtx), fov,
                                   reinterpret_cast<std::uint8_t*>(&camSub->camData[3]), dir, up);
}

}  // namespace gamecore

void constructor_game_camera_param_update_data_manager(int32_t* updateDataMgr);
void cameraModeConditionMatcher(void* updateDataMgr, void* controlBlock, void* gameCamera, void* paramMgr,
                                void* targetWork);
namespace gamecore {
void doit_game_camera_param_manager(float deltaTime, std::uint8_t* paramMgr, std::int32_t* camTarget,
                                    std::uint8_t* gameCam, std::uint64_t targetWork);
}
void get_game_camera_mode_local_parameter(int32_t* paramOut, char* gameCam);

namespace gamecore {

// Exact port of driveCameraParamManager (RETAIL GAMECORE 0x401EC8A0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE840 -- the mode local parameter is gameCam+0x1384
// UPGRADED: mods -- driveCameraParamManager is hookable
inline void driveCameraParamManager(void* camSubStruct, ::gamecore::GameCamera* gameCam, void* scriptCtx) {
    AOM_MOD_HOOK(driveCameraParamManager, camSubStruct, gameCam, scriptCtx);
    std::uint8_t* cam = reinterpret_cast<std::uint8_t*>(gameCam);

    static thread_local const std::uintptr_t s_updateData = ::kernel::ps2mem::createPartition(0x10, 0x10);
    std::int32_t* const updateData = reinterpret_cast<std::int32_t*>(s_updateData);
    ::constructor_game_camera_param_update_data_manager(updateData);

    // s1 = gameCam + 0x50 — the game-camera PARAM manager.
    std::uint8_t* paramMgr = cam + 0x50;

    // the mode-condition matcher, five GPR arguments (a0-a3 then t0).
    ::cameraModeConditionMatcher(updateData, camSubStruct, gameCam, paramMgr, scriptCtx);

    // drive the param manager for this frame.
    doit_game_camera_param_manager(cameraFrameDelta(), paramMgr, updateData,
                                   reinterpret_cast<std::uint8_t*>(camSubStruct),
                                   static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(gameCam)));

    ::get_game_camera_mode_local_parameter(reinterpret_cast<std::int32_t*>(gameCam->controlBlock.modeLocalParam),
                                           reinterpret_cast<char*>(cam));
}

}  // namespace gamecore

float getTargetRollAngle(::gamecore::CameraControlBlock* obj);

namespace gamecore {

// Exact port of driveRollDoubleSpring (RETAIL GAMECORE 0x401ECA00)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE9A0 -- retail game camera mode fields; spring params at common param +0x174..+0x17C
// UPGRADED: mods -- driveRollDoubleSpring is hookable
inline void driveRollDoubleSpring(::gamecore::CameraControlBlock* camSubStruct, void* gameCam, int32_t stateFlag) {
    AOM_MOD_HOOK(driveRollDoubleSpring, camSubStruct, gameCam, stateFlag);
    ::gamecore::CameraControlBlock* sub = camSubStruct;
    std::uint8_t* cam = reinterpret_cast<std::uint8_t*>(gameCam);
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(cam);

    // the roll double-spring control block.
    std::uint8_t* springCtx = reinterpret_cast<std::uint8_t*>(&sub->rollSpring);

    // Which per-mode work block, if any, supplies the target roll.
    const int32_t mode = gc->curMode;
    std::uint8_t* modeWork;
    if (mode == kGameCameraModeLwsFixedPoint) {
        modeWork = reinterpret_cast<std::uint8_t*>(&gc->lwsFixedPoint);
    } else if (mode == kGameCameraModeLwsMovie) {
        modeWork = reinterpret_cast<std::uint8_t*>(&gc->lwsMovie);  // movz s0,a3,(mode ^ 8)
    } else {
        modeWork = nullptr;
    }

    // the target roll for this frame.
    float value;
    if (modeWork != nullptr) {
        value = getCameraModeWorkRoll(modeWork);
    } else {
        value = ::getTargetRollAngle(sub);
    }

    // reload the four spring constants from the param block at camSubStruct+0.
    const ::gamecore::SCameraModeCommonParam* params = sub->commonParam.get();
    ::manager::set_param_double_spring_interp_common(params->rollSpringK1, params->rollMaxSpeed1, params->rollSpringK2,
                                                     -1.0f, reinterpret_cast<float*>(springCtx));

    // the two tail calls.
    if (stateFlag != 0 || modeWork != nullptr) {
        ::manager::reset_double_spring_interp_cntrl(reinterpret_cast<::manager::DoubleSpringInterpCntrl*>(springCtx),
                                                    value);
    } else {
        ::doit_double_spring_interp_cntrl(springCtx, value, cameraFrameDelta(), 0);
    }
}

}  // namespace gamecore

namespace gamecore {

// Exact port of driveTimeScaleRatioDoubleSpring (RETAIL GAMECORE 0x401ECAE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CEA88 -- retail game camera mode fields; common param +0x180..+0x18C
// UPGRADED: mods -- driveTimeScaleRatioDoubleSpring is hookable
inline void driveTimeScaleRatioDoubleSpring(::gamecore::CameraControlBlock* camSubStruct, void* gameCam,
                                            int32_t stateFlag) {
    AOM_MOD_HOOK(driveTimeScaleRatioDoubleSpring, camSubStruct, gameCam, stateFlag);
    ::gamecore::CameraControlBlock* sub = camSubStruct;
    std::uint8_t* cam = reinterpret_cast<std::uint8_t*>(gameCam);
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(cam);

    // Which per-mode work block, if any, supplies the target time scale ratio.
    const int32_t mode = gc->curMode;
    std::uint8_t* modeWork;
    if (mode == kGameCameraModeLwsFixedPoint) {
        modeWork = reinterpret_cast<std::uint8_t*>(&gc->lwsFixedPoint);
    } else if (mode == kGameCameraModeLwsMovie) {
        modeWork = reinterpret_cast<std::uint8_t*>(&gc->lwsMovie);
    } else {
        modeWork = nullptr;
    }

    // the target time scale ratio.  The param-block load lives in the branch-likely
    // delay slot, so it happens only on the modeWork == 0 arm.
    float ratio;
    const ::gamecore::SCameraModeCommonParam* params = nullptr;
    if (modeWork != nullptr) {
        ratio = getCameraModeWorkTimeScaleRatio(modeWork);
    } else {
        params = sub->commonParam.get();
        ratio = params->timeScaleRatio;
    }

    // clamp to the binary's 0x3DCCCCCC, which is 0.099999994f (not 0.1f).
    if (ratio < 0.099999994f) {
        ratio = 0.099999994f;
    }

    // the time scale ratio double-spring control block.
    std::uint8_t* springCtx = reinterpret_cast<std::uint8_t*>(&sub->timeScaleRatioSpring);

    if (stateFlag != 0 || modeWork != nullptr) {
        ::manager::reset_double_spring_interp_cntrl(reinterpret_cast<::manager::DoubleSpringInterpCntrl*>(springCtx),
                                                    ratio);
        ChangeGameTimeScaleRatio(ratio);
    } else {
        // the second `lw v0,0(s1)`, in the branch-likely delay slot.
        params = sub->commonParam.get();
        ::manager::set_param_double_spring_interp_common(params->timeScaleSpringK1, params->timeScaleMaxSpeed1,
                                                         params->timeScaleSpringK2, -1.0f,
                                                         reinterpret_cast<float*>(springCtx));
        ::doit_double_spring_interp_cntrl(springCtx, ratio, cameraFrameDelta(), 0);
        // f0 == the word doit just stored at ctx+0x1C (see the note above).
        ChangeGameTimeScaleRatio(reinterpret_cast<const ::manager::DoubleSpringInterpCntrl*>(springCtx)->value);
    }
}

}  // namespace gamecore

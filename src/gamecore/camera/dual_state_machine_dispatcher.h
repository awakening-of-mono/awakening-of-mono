#pragma once

#include "game_camera_struct.h"
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "cameraman_doit.h"                     // ::CAM_* leaf accessors + the gamecore:: camera work
#include "camera_control_block_struct.h"

void* get_game_camera(void* cameraman);

inline uint32_t CAM_get_target_obj(const void* obj);

namespace gamecore {
// ---- jump table 1 @0x4020F4A0 (jal, then falls through to CAM_reset_mode_ratio_follow_rot)
void cameraMode0HandlerNoop(uint8_t*, uint8_t*);  // camera/init_camera_warp_fields.h
void normalCameraModeHandlerReset(void*, ::gamecore::NormalCameraModeCtrl*);
void interestCameraModeHandlerReset(uint8_t*, ::gamecore::InterestCameraModeCtrl*);  // camera/init_camera_warp_fields.h
void lookAroundCameraModeHandlerNoop(uint8_t*, uint8_t*);                            // camera/init_camera_warp_fields.h
void bossInterestCameraModeHandlerNoop(uint8_t*, uint8_t*);                          // camera/init_camera_warp_fields.h
void initCameraAimControllerDefaults(void*, ::gamecore::ObjectInterestCameraModeCtrl*);
void freeCameraModeHandlerNoop(uint8_t*, uint8_t*);  // camera/init_camera_warp_fields.h
void transitionCameraDemoMode(int, ::gamecore::LwsAnimeModeBase*);
void transitionCameraDemoMode2(::gamecore::CameraControlBlock*,
                               ::gamecore::LwsAnimeModeBase*);  // camera/init_camera_warp_fields.h

// ---- jump table 2 @0x4020F4D0 (j, after the frame is torn down -- tail calls)
void initCameraWarpFields(uint8_t*, uint8_t*, uint8_t*);  // camera/init_camera_warp_fields.h
void initCameraFilters(::gamecore::CameraControlBlock*, ::gamecore::NormalCameraModeCtrl*);
void initCameraFiltersShort(::gamecore::CameraControlBlock*, ::gamecore::InterestCameraModeCtrl*);
void initAimControllerWithWarp(::gamecore::CameraControlBlock*, ::gamecore::LookAroundCameraModeCtrl*);
void initCameraAimFromBossInterest(::gamecore::CameraControlBlock*, int*);
void initAimControllerFromDispatch(::gamecore::CameraControlBlock*, int*);
void initCameraWarpControl(::gamecore::CameraControlBlock*, ::gamecore::LwsAnimeModeBase*,
                           void*);  // camera/init_camera_warp_fields.h
void resetCameraControllerParams(::gamecore::CameraControlBlock*, ::gamecore::LwsAnimeModeBase*,
                                 void*);  // camera/init_camera_warp_fields.h
}
void initYawPitchControllerFromConfig(::gamecore::CameraControlBlock*, ::gamecore::FreeCameraModeCtrl*);  // 0x401cba98

namespace gamecore {
inline void CAM_reset_mode_ratio_follow_rot(::gamecore::CameraFollowRot*, int32_t, uint8_t*);

inline void updateObjectStateWith3DDistance(void*, int32_t*, void*);
inline void updateCameraWarpCollision(void*, int32_t*, void*);
inline void cameraMode7TargetVisibilityUpdate(::gamecore::CameraControlBlock*, ::gamecore::LwsAnimeModeBase*, uint8_t*);
inline void cameraMode8TargetVisibilityUpdate(void*, void*, void*);
}
inline void resetCameraWarpAimOrSolveCollision(::gamecore::CameraControlBlock*, ::gamecore::NormalCameraModeCtrl*,
                                               void*);  // case 1, 0x401C99E8
inline void advanceCameraYawPitchTrackingState(::gamecore::CameraControlBlock*, ::gamecore::InterestCameraModeCtrl*,
                                               void*);  // case 2, 0x401CAB78
inline void updateCameraYawPitchFromConfigBlock(::gamecore::CameraControlBlock*, ::gamecore::LookAroundCameraModeCtrl*,
                                                void*);  // case 3, 0x401CAF70
inline void updateCameraAimSpringFromBossInterest(::gamecore::CameraControlBlock*,
                                                  ::gamecore::BossInterestCameraModeCtrl*,
                                                  void*);  // case 4, 0x401CB310
inline void updateCameraAimSpringFromObjectPos(::gamecore::CameraControlBlock*,
                                               ::gamecore::ObjectInterestCameraModeCtrl*,
                                               void*);  // case 5, 0x401CB6D8

// Exact port of dualStateMachineDispatcher (RETAIL GAMECORE 0x401E67F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C7EB8 -- game camera mode and sub-control offsets
// UPGRADED: mods -- dualStateMachineDispatcher is hookable
inline void dualStateMachineDispatcher(uint8_t* gameCamBytes, uint8_t* cameraman) {
    AOM_MOD_HOOK(dualStateMachineDispatcher, gameCamBytes, cameraman);
    ::gamecore::GameCamera* const gameCamera = reinterpret_cast<::gamecore::GameCamera*>(gameCamBytes);
    ::gamecore::GameCamera* const gc = gameCamera;
    uint8_t* ctrlBlockRaw = reinterpret_cast<uint8_t*>(&gc->controlBlock);
    ::gamecore::CameraControlBlock* const ctrlBlock = reinterpret_cast<::gamecore::CameraControlBlock*>(ctrlBlockRaw);

    ::gamecore::GameCamera* global_state = static_cast<::gamecore::GameCamera*>(get_game_camera(cameraman));

    int32_t state_A = global_state->curMode;
    int32_t state_B = global_state->prevMode;

    if (state_A != state_B) {
        uint32_t leavingMode = static_cast<uint32_t>(gc->prevMode);
        switch (leavingMode) {
        case ::gamecore::kGameCameraModeReset:
            gamecore::cameraMode0HandlerNoop(ctrlBlockRaw, gameCamBytes + 0x0000);
            break;
        case ::gamecore::kGameCameraModeNormal:
            gamecore::normalCameraModeHandlerReset(ctrlBlockRaw, &gc->ctrl2C44);
            break;
        case ::gamecore::kGameCameraModeInterestDirReset:
            gamecore::interestCameraModeHandlerReset(ctrlBlockRaw, &gc->ctrl2D20);
            break;
        case ::gamecore::kGameCameraModeLookAround:
            gamecore::lookAroundCameraModeHandlerNoop(ctrlBlockRaw, reinterpret_cast<uint8_t*>(&gc->ctrl2DE0));
            break;
        case ::gamecore::kGameCameraModeBossInterest:
            gamecore::bossInterestCameraModeHandlerNoop(ctrlBlockRaw, reinterpret_cast<uint8_t*>(&gc->ctrl2ED0));
            break;
        case ::gamecore::kGameCameraModeObjectInterest:
            gamecore::initCameraAimControllerDefaults(ctrlBlockRaw, &gc->ctrl2FF0);
            break;
        case ::gamecore::kGameCameraModeManual:
            gamecore::freeCameraModeHandlerNoop(ctrlBlockRaw, reinterpret_cast<uint8_t*>(&gc->ctrl3120));
            break;
        // transitionCameraDemoMode's a0 is typed int at its home; this cast truncates the pointer
        case ::gamecore::kGameCameraModeLwsFixedPoint:
            gamecore::transitionCameraDemoMode(static_cast<int>(reinterpret_cast<intptr_t>(ctrlBlockRaw)),
                                               &gc->lwsFixedPoint);
            break;
        case ::gamecore::kGameCameraModeLwsMovie:
            gamecore::transitionCameraDemoMode2(ctrlBlock, &gc->lwsMovie);
            break;
        default:
            break;
        }

        gamecore::CAM_reset_mode_ratio_follow_rot(&ctrlBlock->followRot, gc->prevMode, gameCamBytes);

        reinterpret_cast<int32_t&>(ctrlBlock->modeTime) = 0;
        ctrlBlock->modeEnterYawSpeed = ctrlBlock->yawSpeed;
        ctrlBlock->modeEnterPitchSpeed = ctrlBlock->pitchSpeed;

        uint32_t s0_stateA = static_cast<uint32_t>(gc->curMode);
        switch (s0_stateA) {
        case ::gamecore::kGameCameraModeReset:
            gamecore::initCameraWarpFields(ctrlBlockRaw, gameCamBytes + 0x0000, cameraman);
            return;
        case ::gamecore::kGameCameraModeNormal:
            gamecore::initCameraFilters(ctrlBlock, &gc->ctrl2C44);
            return;
        case ::gamecore::kGameCameraModeInterestDirReset:
            gamecore::initCameraFiltersShort(ctrlBlock, &gc->ctrl2D20);
            return;
        case ::gamecore::kGameCameraModeLookAround:
            gamecore::initAimControllerWithWarp(ctrlBlock, &gc->ctrl2DE0);
            return;
        case ::gamecore::kGameCameraModeBossInterest:
            gamecore::initCameraAimFromBossInterest(ctrlBlock, reinterpret_cast<int*>(&gc->ctrl2ED0));
            return;
        case ::gamecore::kGameCameraModeObjectInterest:
            gamecore::initAimControllerFromDispatch(ctrlBlock, reinterpret_cast<int*>(&gc->ctrl2FF0));
            return;
        case ::gamecore::kGameCameraModeManual:
            ::initYawPitchControllerFromConfig(ctrlBlock, &gc->ctrl3120);
            return;
        case ::gamecore::kGameCameraModeLwsFixedPoint:
            gamecore::initCameraWarpControl(ctrlBlock, &gc->lwsFixedPoint, cameraman);
            return;
        case ::gamecore::kGameCameraModeLwsMovie:
            gamecore::resetCameraControllerParams(ctrlBlock, &gc->lwsMovie, cameraman);
            return;
        default:
            break;
        }
    } else {
        float* timer = &ctrlBlock->modeTime;
        *timer += cameraFrameDelta();
    }
}

// Exact port of dispatchStateTrampoline (RETAIL GAMECORE 0x401E6B10)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C81D0 -- game camera mode and sub-control offsets
// UPGRADED: mods -- dispatchStateTrampoline is hookable
inline void dispatchStateTrampoline(::gamecore::GameCamera* obj, uint8_t* cameraman) {
    AOM_MOD_HOOK(dispatchStateTrampoline, obj, cameraman);
    uint32_t state = static_cast<uint32_t>(obj->curMode);
    if (state >= 9u)
        return;

    uint8_t* a0 = reinterpret_cast<uint8_t*>(obj) + 0x1370;

    switch (state) {
    case ::gamecore::kGameCameraModeReset:
        gamecore::updateObjectStateWith3DDistance(a0, &obj->resetCountdown, cameraman);
        break;
    case ::gamecore::kGameCameraModeNormal:
        ::resetCameraWarpAimOrSolveCollision(&obj->controlBlock, &obj->ctrl2C44, cameraman);
        break;
    case ::gamecore::kGameCameraModeInterestDirReset:
        ::advanceCameraYawPitchTrackingState(&obj->controlBlock, &obj->ctrl2D20, cameraman);
        break;
    case ::gamecore::kGameCameraModeLookAround:
        ::updateCameraYawPitchFromConfigBlock(&obj->controlBlock, &obj->ctrl2DE0, cameraman);
        break;
    case ::gamecore::kGameCameraModeBossInterest:
        ::updateCameraAimSpringFromBossInterest(&obj->controlBlock, &obj->ctrl2ED0, cameraman);
        break;
    case ::gamecore::kGameCameraModeObjectInterest:
        ::updateCameraAimSpringFromObjectPos(&obj->controlBlock, &obj->ctrl2FF0, cameraman);
        break;
    case ::gamecore::kGameCameraModeManual:
        gamecore::updateCameraWarpCollision(a0, reinterpret_cast<int32_t*>(&obj->ctrl3120), cameraman);
        break;
    case ::gamecore::kGameCameraModeLwsFixedPoint:
        gamecore::cameraMode7TargetVisibilityUpdate(&obj->controlBlock, &obj->lwsFixedPoint, cameraman);
        break;
    case ::gamecore::kGameCameraModeLwsMovie:
        gamecore::cameraMode8TargetVisibilityUpdate(a0, reinterpret_cast<uint8_t*>(obj) + 0x34E0, cameraman);
        break;
    default:
        return;
    }
}

#include "cameraman_doit.h"
// === end transitional wrapper ===

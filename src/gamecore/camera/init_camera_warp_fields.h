#pragma once

#include "game_camera_struct.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "cameraman_struct.h"
#include "camera_control_block_struct.h"

inline uint32_t CAM_get_target_obj(const void* obj);  // 0x401C26A0

namespace gamecore {
void initCameraWorkStruct(std::uint32_t* work);
}

namespace gamecore {

// Forward declaration for unported dependency

// Exact port of computeDirectionAndTestCollision (RETAIL GAMECORE 0x401EDCA0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CFB78 -- control-block word +0x1888 -> +0x18C8
// `c.ole.s f0,f1` (f0 = r*r, f1 = XZ distance squared) / `bc1fl` to the epilogue: with obj+0x60
// set, the function returns when the target is INSIDE the radius.
// UPGRADED: mods -- computeDirectionAndTestCollision is hookable
inline void computeDirectionAndTestCollision(uint8_t* aimWorkRaw, uint8_t* springArgs,
                                             ::gamecore::CameraControlBlock* controlBlock) {
    AOM_MOD_HOOK(computeDirectionAndTestCollision, aimWorkRaw, springArgs, controlBlock);
    using namespace vu0;

    ::gamecore::AimSpringDirWork* const work = reinterpret_cast<::gamecore::AimSpringDirWork*>(aimWorkRaw);
    const uint32_t state = static_cast<uint32_t>(work->aim.targetAcquired);
    if (state != 1) {
        return;
    }

    const vec4f target = load(controlBlock->camData[1].lookAt);
    const vec4f source = load(work->aim.spring.value);

    if (work->aimDirValid != 0) {
        const vec4f diff = vsub(source, target);
        const float distSqXZ = diff.x * diff.x + diff.z * diff.z;
        const float radius = reinterpret_cast<const float*>(springArgs)[3];
        if (!(radius * radius <= distSqXZ)) {
            return;
        }
    }

    // vsub.xyz / vmulq.xyz: w keeps obj+0x5C.
    vec4f direction = source;
    direction.x = source.x - target.x;
    direction.y = source.y - target.y;
    direction.z = source.z - target.z;
    const float lenSq = direction.x * direction.x + direction.y * direction.y + direction.z * direction.z;
    const float invLen = ::vu0::vrsqrt(1.0f, lenSq);
    direction.x *= invLen;
    direction.y *= invLen;
    direction.z *= invLen;

    const int result = ::manager::GAMEUTIL_is_yaw_pitch_get_direction(reinterpret_cast<const float*>(&direction));

    if (result == static_cast<int>(state)) {
        work->aimDirValid = static_cast<uint32_t>(result);
        std::memcpy(work->aimDir, &direction, 16);
        controlBlock->yawPitchGettable = static_cast<uint32_t>(result);
    }
}

// Exact port of cameraMode0HandlerNoop (PREVIEW GAMECORE 0x401CEDA0)
// (extent 0x401ceda0..0x401ceda7; next entry 0x401ceda8):
// Name invented: not in the binary
// UPGRADED: mods -- cameraMode0HandlerNoop is hookable
inline void cameraMode0HandlerNoop(uint8_t* work, uint8_t* modeBlock) {
    AOM_MOD_HOOK(cameraMode0HandlerNoop, work, modeBlock);
}

// Exact port of interestCameraModeHandlerReset (PREVIEW GAMECORE 0x401CEDF0)
// (extent 0x401cedf0..0x401cedfb; next entry 0x401cee00):
// Name invented: not in the binary
// UPGRADED: mods -- interestCameraModeHandlerReset is hookable
inline void interestCameraModeHandlerReset(uint8_t* work, ::gamecore::InterestCameraModeCtrl* modeBlock) {
    AOM_MOD_HOOK(interestCameraModeHandlerReset, work, modeBlock);
    modeBlock->resetAxes = 0;                                   // 152, stored first
    modeBlock->resetState = ::gamecore::kInterestDirResetIdle;  // 148, the delay slot
}

// Exact port of lookAroundCameraModeHandlerNoop (PREVIEW GAMECORE 0x401CEE00)
// (extent 0x401cee00..0x401cee07; next entry 0x401cee08):
// Name invented: not in the binary
// UPGRADED: mods -- lookAroundCameraModeHandlerNoop is hookable
inline void lookAroundCameraModeHandlerNoop(uint8_t* work, uint8_t* modeBlock) {
    AOM_MOD_HOOK(lookAroundCameraModeHandlerNoop, work, modeBlock);
}

// Exact port of bossInterestCameraModeHandlerNoop (PREVIEW GAMECORE 0x401CEE08)
// (extent 0x401cee08..0x401cee0f; next entry 0x401cee10):
// Name invented: not in the binary
// UPGRADED: mods -- bossInterestCameraModeHandlerNoop is hookable
inline void bossInterestCameraModeHandlerNoop(uint8_t* work, uint8_t* modeBlock) {
    AOM_MOD_HOOK(bossInterestCameraModeHandlerNoop, work, modeBlock);
}

// Exact port of freeCameraModeHandlerNoop (PREVIEW GAMECORE 0x401CEEB8)
// (extent 0x401ceeb8..0x401ceebf; next entry 0x401ceec0):
// Name invented: not in the binary
// UPGRADED: mods -- freeCameraModeHandlerNoop is hookable
inline void freeCameraModeHandlerNoop(uint8_t* work, uint8_t* modeBlock) {
    AOM_MOD_HOOK(freeCameraModeHandlerNoop, work, modeBlock);
}

void copyCameraLwsAnimationParams(uint8_t* dest, uint64_t handle, uint64_t param3);  // cam.h:1661
float GetGameTimeScaleRatio();  // ui/time_attack.h:1604 (ns=gamecore, so this one is already right)
void CAM_set_all_camera_base_data(float scalar1, float scalar2, float scalar3, float* baseDataOut,
                                  const float* positionIn, const float* directionIn);  // camera/cam.h:472
void CAM_shuffle_lws_base_space_target_boss_interest_axis_X();                         // UNREACHED, see above
void nico_playerSetAttentionHeadActFlag(void* obj, uint32_t f);                        // 0x40170a48
}  // namespace gamecore (temporarily closed: the next two bodies are at GLOBAL scope)
float get_view_angle_camera_view_angle_cntrl(const char* viewAngleCntrl);  // ns=(global)
void unwindGameModeRefs(char* lwsMode);                                    // ns=(global)
inline int32_t is_camera_target_debug_move();
inline int32_t act_camera_cutout_game_camera_param_manager(int32_t paramMgr, int32_t gameCam);
inline float get_mode_common_data_filter_base_dist_to_look_at(const int* commonParamRef);
namespace gamecore {

// Exact port of setCameraWarpBaseData (RETAIL GAMECORE 0x401EA240)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CC2F0 -- control-block CAM target +0x240 -> +0x23C
// UPGRADED: mods -- setCameraWarpBaseData is hookable
inline void setCameraWarpBaseData(void* lwsModeAddr, ::gamecore::CameraControlBlock* controlBlock, void* cameraTarget) {
    AOM_MOD_HOOK(setCameraWarpBaseData, lwsModeAddr, controlBlock, cameraTarget);
    // In binary: a0->s1 (work), a1->s2 (base)
    // But callers pass (lwsModeAddr, controlBlock), so work=lwsModeAddr, base=controlBlock
    ::gamecore::LwsAnimeModeBase* work = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(lwsModeAddr);
    ::gamecore::CameraControlBlock* base = controlBlock;

    uint8_t* camTarget = reinterpret_cast<std::uint8_t*>(&base->camTarget);
    uint8_t* camData = reinterpret_cast<std::uint8_t*>(&base->camData[0]);

    work->interpState = kLwsInterpIn;

    uint64_t handle = work->lwsAnimation.addr;
    work->noInterp = 0;
    copyCameraLwsAnimationParams(reinterpret_cast<uint8_t*>(work), handle,
                                 static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(cameraTarget)));

    work->interpTime = 0.0f;

    // 401cc330-401cc340: work[0x104] = -1.0f, call get_view_angle
    work->interpTime2 = -1.0f;  // 0xbf80 = -1.0f
    float viewAngle = ::get_view_angle_camera_view_angle_cntrl(reinterpret_cast<const char*>(&base->viewAngleCntrl));

    // 401cc344-401cc350: call GetGameTimeScaleRatio, setup floats
    float timeScale = GetGameTimeScaleRatio();
    float roll = base->rollSpring.value;
    float f13 = viewAngle;

    // 401cc35c-401cc364: call CAM_set_all_camera_base_data
    // a0 = work + 0x110 (the vec4 pair written by `sq`), a1 = s0 = base + 0x60 (`lq v0,0(a1)`),
    // a2 = base + 0x70 (`lq v1,0(a2)`), f12/f13/f14 = the three `swc1` scalars.
    CAM_set_all_camera_base_data(roll, f13, timeScale, work->startBaseData.camPosi,
                                 reinterpret_cast<const float*>(camData), &base->camData[0].lookAt[0]);

    // 401cc368: call CAM_shuffle_lws_base_space_target_boss_interest_axis_X
    CAM_shuffle_lws_base_space_target_boss_interest_axis_X();

    // 401cc370-401cc3a8: if work[0xA0] != 0, setDemoBar(1.0, 2.0) else setDemoBar(0.0, 2.0)
    uint32_t flagA0 = reinterpret_cast<uint32_t&>(work->demoBar);
    if (flagA0 != 0) {
        setDemoBar(1.0f, 2.0f);
    } else {
        setDemoBar(0.0f, 2.0f);
    }

    // 401cc3ac: the body is at GLOBAL scope
    ::unwindGameModeRefs(reinterpret_cast<char*>(work));

    // 401cc3b4-401cc3ec: check work[0xC4]
    uint32_t flagC4 = reinterpret_cast<uint32_t&>(work->gameModeSetFlag);
    if (flagC4 == 1) {
        // 401cc3c4: gameModeSet(1)
        gameModeSet(1);
        // 401cc3cc-401cc3d8: CAM_get_target_obj(s3) -> CharaCtrlResetPlayableCtrlStatus
        int32_t targetObj = CAM_get_target_obj(reinterpret_cast<const int32_t*>(camTarget));
        ::manager::CharaCtrlResetPlayableCtrlStatus(targetObj);
        // 401cc3dc-401cc3e8: work[0x80]++
        work->gameModeSetCount += 1;
    } else {
        // 401cc3f0-401cc40c: if work[0x80] > 0
        int32_t counter = work->gameModeSetCount;
        if (counter > 0) {
            // 401cc3fc: gameModeCls(1)
            gameModeCls(1);
            // 401cc404-401cc40c: work[0x80]--
            work->gameModeSetCount -= 1;
        }
    }

    // 401cc410-401cc420: CAM_get_target_obj(s3) -> nico_playerSetAttentionHeadActFlag
    int32_t targetObj2 = CAM_get_target_obj(reinterpret_cast<const int32_t*>(camTarget));
    ::gamecore::nico_playerSetAttentionHeadActFlag(
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(targetObj2))),
        reinterpret_cast<uint32_t&>(work->attentionHeadActFlag));

    // 401cc424-401cc428: work[0x84] = 1
    work->cutStart = 1;
}

void setDemoBar(float target, float duration);                   // 0x4010bbf8 demo/demo_bar.h
void gameModeSet(int bits);                                      // 0x40116108
void gameModeCls(int bits);                                      // 0x40116160
void nico_playerSetAttentionHeadActFlag(void* obj, uint32_t f);  // 0x40170a48
void normalCameraModeHandlerReset(void* work, ::gamecore::NormalCameraModeCtrl* modeBlock);  // 0x401ceda8
void initCameraAimControllerDefaults(void* work,
                                     ::gamecore::ObjectInterestCameraModeCtrl* mb);  // 0x401cee10
void CAM_init_camera_warp_cntrl(int32_t* work, int32_t p1, int32_t p2, int32_t p3);  // 0x401c2a60 camera/cam.h

// Exact port of transitionCameraDemoMode2 (RETAIL GAMECORE 0x401ED090)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CEF68 -- control-block CAM target +0x240 -> +0x23C
// UPGRADED: mods -- transitionCameraDemoMode2 is hookable
inline void transitionCameraDemoMode2(::gamecore::CameraControlBlock* work, ::gamecore::LwsAnimeModeBase* modeBlock) {
    AOM_MOD_HOOK(transitionCameraDemoMode2, work, modeBlock);
    setDemoBar(0.0f, 2.0f);

    int32_t modeCounter = modeBlock->gameModeSetCount;
    while (modeCounter != 0) {
        if (modeCounter <= 0) {  // 0x401cefa0 blez
            gameModeSet(1);
            modeCounter = modeBlock->gameModeSetCount + 1;
        } else {
            gameModeCls(1);
            modeCounter = modeBlock->gameModeSetCount - 1;
        }
        modeBlock->gameModeSetCount = modeCounter;
        modeCounter = modeBlock->gameModeSetCount;
    }

    // cam.h types CAM_get_target_obj's return as the 32-bit word the PS2 loads (`lw v0,0(a0)`);
    // the callee takes a host pointer, so the widening cast is at this boundary.
    int32_t targetObj = CAM_get_target_obj(reinterpret_cast<const int32_t*>(&work->camTarget));
    ::gamecore::nico_playerSetAttentionHeadActFlag(
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(targetObj))), 0u);

    ::gamecore::initCameraWorkStruct(reinterpret_cast<std::uint32_t*>(modeBlock));
}

// Exact port of initCameraWarpFields (RETAIL GAMECORE 0x401ED138)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF010 -- retail game-camera sub-controller links (-0x10), warp cntrl +0x1840
// UPGRADED: mods -- initCameraWarpFields is hookable
inline void initCameraWarpFields(uint8_t* controlBlockBytes, uint8_t* gameCameraBytes, uint8_t* unread) {
    AOM_MOD_HOOK(initCameraWarpFields, controlBlockBytes, gameCameraBytes, unread);
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(gameCameraBytes);
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockBytes);
    cameraMode0HandlerNoop(controlBlockBytes, gameCameraBytes + 0x0000);  // a1 untouched
    normalCameraModeHandlerReset(controlBlockBytes, &gc->ctrl2C44);
    interestCameraModeHandlerReset(controlBlockBytes, &gc->ctrl2D20);
    lookAroundCameraModeHandlerNoop(controlBlockBytes, reinterpret_cast<std::uint8_t*>(&gc->ctrl2DE0));
    bossInterestCameraModeHandlerNoop(controlBlockBytes, reinterpret_cast<std::uint8_t*>(&gc->ctrl2ED0));
    initCameraAimControllerDefaults(controlBlockBytes, &gc->ctrl2FF0);
    freeCameraModeHandlerNoop(controlBlockBytes, reinterpret_cast<std::uint8_t*>(&gc->ctrl3120));

    // A tail call with a1 = a2 = a3 = 0.
    CAM_init_camera_warp_cntrl(reinterpret_cast<int32_t*>(&controlBlock->warpCntrl), 0, 0, 0);
}

inline void CAM_init_camera_warp_cntrl(int32_t*, int32_t, int32_t, int32_t);
// Exact port of initCameraWarpControl (RETAIL GAMECORE 0x401ED590)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF468 -- control-block warp cntrl +0x1800 -> +0x1840
// UPGRADED: mods -- initCameraWarpControl is hookable
inline void initCameraWarpControl(::gamecore::CameraControlBlock* controlBlock, ::gamecore::LwsAnimeModeBase* lwsMode,
                                  void* cameraTarget) {
    AOM_MOD_HOOK(initCameraWarpControl, controlBlock, lwsMode, cameraTarget);
    lwsMode->gameModeSetCount = 0;
    lwsMode->collisionStatus = 0;
    setCameraWarpBaseData(lwsMode, controlBlock, cameraTarget);
    CAM_init_camera_warp_cntrl(reinterpret_cast<int32_t*>(&controlBlock->warpCntrl), 0, 0, 0);
}

inline void CAM_get_camera_position_by_look_at(float, float*, const float*, const float*);
// Exact port of copyCameraPositionData (RETAIL GAMECORE 0x401ED6A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF580 -- retail game-camera mode, base look-at +0xFD0 and look-at spring +0xF20..+0xF34
// UPGRADED: mods -- copyCameraPositionData is hookable
inline void copyCameraPositionData(void* controlBlockAddr, void* gameCamera, void* unreadTargetWork) {
    AOM_MOD_HOOK(copyCameraPositionData, controlBlockAddr, gameCamera, unreadTargetWork);
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockAddr);
    // is_camera_target_debug_move() forward-declared at this file's GLOBAL-scope window above
    // (this function is ambient ns=gamecore; a block-scope redeclaration here would mint a
    // second, gamecore-scoped phantom instead of reaching the one already declared).

    ::gamecore::GameCamera* const gc = static_cast<::gamecore::GameCamera*>(gameCamera);
    int32_t mode = gc->curMode;
    bool flag = (mode == kGameCameraModeReset || mode == kGameCameraModeLwsMovie);
    if (!flag) {
        int32_t result = ::act_camera_cutout_game_camera_param_manager(
            static_cast<int>(reinterpret_cast<std::uintptr_t>(&gc->paramManager)),
            static_cast<int32_t>(reinterpret_cast<intptr_t>(gameCamera)));
        if (result != 1) {
            return;
        }
    }

    ::gamecore::CameraControlBlock* base = controlBlock;
    // base+0xFD0 (16 bytes) -> base+0xB0
    int64_t srcVec4 = reinterpret_cast<int64_t&>(base->baseLookAt.lookAt[0]);
    reinterpret_cast<int32_t&>(base->camData[1].lookAt[0]) = static_cast<int32_t>(srcVec4);
    reinterpret_cast<int32_t&>(base->camData[1].lookAt[1]) = static_cast<int32_t>(srcVec4 >> 32);
    reinterpret_cast<int32_t&>(base->camData[1].lookAt[2]) = reinterpret_cast<int32_t&>(base->baseLookAt.lookAt[2]);
    reinterpret_cast<int32_t&>(base->camData[1].lookAt[3]) = reinterpret_cast<int32_t&>(base->baseLookAt.lookAt[3]);

    // The third argument is dead: the callee below takes none.
    if (::is_camera_target_debug_move() == 0) {
        int64_t srcVec4_2 = reinterpret_cast<int64_t&>(base->defaultDir[0]);
        reinterpret_cast<int32_t&>(base->camData[1].direction[0]) = static_cast<int32_t>(srcVec4_2);
        reinterpret_cast<int32_t&>(base->camData[1].direction[1]) = static_cast<int32_t>(srcVec4_2 >> 32);
        reinterpret_cast<int32_t&>(base->camData[1].direction[2]) = reinterpret_cast<int32_t&>(base->defaultDir[2]);
        reinterpret_cast<int32_t&>(base->camData[1].direction[3]) = reinterpret_cast<int32_t&>(base->defaultDir[3]);
        reinterpret_cast<int32_t&>(base->camData[1].yaw) = reinterpret_cast<int32_t&>(base->defaultYaw);
        reinterpret_cast<int32_t&>(base->camData[1].pitch) = reinterpret_cast<int32_t&>(base->defaultPitch);
    }

    float modeData = ::get_mode_common_data_filter_base_dist_to_look_at(reinterpret_cast<const int*>(controlBlockAddr));
    base->camData[1].distance = modeData;
    CAM_get_camera_position_by_look_at(modeData, &base->camData[1].position[0], &base->camData[1].direction[0],
                                       &base->camData[1].lookAt[0]);
}

inline void CAM_init_camera_warp_cntrl(int32_t*, int32_t, int32_t, int32_t);
// Exact port of resetCameraControllerParams (RETAIL GAMECORE 0x401ED5D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF4B0 -- control-block warp cntrl +0x1800 -> +0x1840
// UPGRADED: mods -- resetCameraControllerParams is hookable
inline void resetCameraControllerParams(::gamecore::CameraControlBlock* controlBlock,
                                        ::gamecore::LwsAnimeModeBase* lwsMode, void* cameraTarget) {
    AOM_MOD_HOOK(resetCameraControllerParams, controlBlock, lwsMode, cameraTarget);
    lwsMode->gameModeSetCount = 0;
    lwsMode->collisionStatus = 0;
    setCameraWarpBaseData(lwsMode, controlBlock, cameraTarget);
    CAM_init_camera_warp_cntrl(reinterpret_cast<int32_t*>(&controlBlock->warpCntrl), 0, 0, 0);
}

}  // namespace gamecore

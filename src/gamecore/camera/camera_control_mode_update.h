#pragma once
#include "game_camera_struct.h"
#include "camera_yaw_pitch_tracking_block_struct.h"
#include "camera_decls.h"
#include "../ios/isys_accessors.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>                                   // std::sqrt -- the `vsqrt Q` in setupCameraLwsBaseSpace
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint (setupCameraLwsBaseSpace's one data reloc)
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "cameraman_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "../../manager/camera/s_camera_lws_animation_param_struct.h"
#include "../../manager/motion/motion_kind_struct.h"

extern void constructor_nico_yaw_pitch_cntrl(void* ptr);

// Exact port of initYawPitchCntrl (PREVIEW GAMECORE 0x401CE688)
// Name invented: not in the binary

inline uint32_t CAM_get_target_obj(const void* obj);  // 0x401C26A0

namespace gamecore {
namespace player_input_leaves_re {
inline std::int32_t GAMEUTIL_is_push_or_down_1p_button(std::int32_t mode, std::int32_t bit);
inline void GAMEUTIL_get_1p_left_analog_input(float* outX, float* outZ);
}
inline int32_t GAMEUTIL_get_character_type(std::int32_t charaObj);
}
namespace manager {
inline int GAMEUTIL_get_motion_kind(int objHandle);
}
int32_t is_pass_camera_etc_condition(uint32_t conditionId, int32_t etcCondWork);

// Exact port of resetCameraControlSections (PREVIEW GAMECORE 0x401CE3D0)
// Name invented: not in the binary

// Exact port of hasValidCurrentObject (PREVIEW GAMECORE 0x401CE750)
// Name invented: not in the binary
// UPGRADED: mods -- hasValidCurrentObject is hookable
inline int32_t hasValidCurrentObject(const char* cameraman) {
    AOM_MOD_HOOK(hasValidCurrentObject, cameraman);
    int32_t value = get_cur_camera_target(cameraman);
    bool valid = false;
    if (value != 0 &&
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(value))) != nullptr) {
        valid = true;
    }
    return valid;
}

// Exact port of setModeOnCondition (RETAIL GAMECORE 0x401EC7F0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE790 -- game-camera word +0x2C50 -> +0x2C40
// UPGRADED: mods -- setModeOnCondition is hookable
inline void setModeOnCondition(char* gameCamera, void* camTarget) {
    AOM_MOD_HOOK(setModeOnCondition, gameCamera, camTarget);
    if (is_camera_target_change(static_cast<const char*>(camTarget)) == 1) {
        reinterpret_cast<::gamecore::GameCamera*>(gameCamera)->resetCountdown = 5;
    }
}

// Exact port of updateCameraControlByMode (RETAIL GAMECORE 0x401EC830)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE7D0 -- retail game-camera mode and control-block offsets
// UPGRADED: mods -- updateCameraControlByMode is hookable
inline void updateCameraControlByMode(::gamecore::CameraControlBlock* controlBlock, const char* gameCamera) {
    AOM_MOD_HOOK(updateCameraControlByMode, controlBlock, gameCamera);
    int32_t mode = reinterpret_cast<const ::gamecore::GameCamera*>(gameCamera)->curMode;
    bool use_direct = false;
    if (mode == ::gamecore::kGameCameraModeReset || mode == ::gamecore::kGameCameraModeLwsMovie) {
        use_direct = true;
    }
    if (use_direct) {
        GAMEUTIL_constructor_col_plane_info(reinterpret_cast<char*>(controlBlock->colPlaneInfo));
        return;
    }
    std::uintptr_t value = CAM_get_ground_contact_obj(reinterpret_cast<char*>(&controlBlock->camTarget));
    GAMEUTIL_set_col_plane_info(reinterpret_cast<char*>(controlBlock->colPlaneInfo), value);
}

// Exact port of getCameraCondCharaKeys (RETAIL GAMECORE 0x401ECD78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CED18 -- retail keys off the character type and the motion kind (+0x90), with the left stick deciding kinds 26/27 and an etc condition kind 9; a3 is the etc-condition work
// UPGRADED: mods -- getCameraCondCharaKeys is hookable
inline void getCameraCondCharaKeys(int32_t* outCharaType, int32_t* outMotionKind, int32_t charaObj,
                                   int32_t etcCondWork) {
    AOM_MOD_HOOK(getCameraCondCharaKeys, outCharaType, outMotionKind, charaObj, etcCondWork);
    const int motion = ::manager::GAMEUTIL_get_motion_kind(charaObj);
    *outCharaType = ::gamecore::GAMEUTIL_get_character_type(charaObj);
    if (motion == 0) {
        *outMotionKind = 0;
        return;
    }
    float stick[2];  // sp+0 / sp+4
    ::gamecore::player_input_leaves_re::GAMEUTIL_get_1p_left_analog_input(&stick[0], &stick[1]);
    const int32_t kind = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(motion))->motionType);
    *outMotionKind = kind;
    if (kind == 26) {
        if (stick[0] <= 0.0f) {
            *outMotionKind = 37;
        }
    } else if (kind == 27) {
        if (0.0f <= stick[0]) {
            *outMotionKind = 37;
        }
    } else if (kind == 9) {
        if (::is_pass_camera_etc_condition(::kCamEtcCondNoGround, etcCondWork + 16) == 0) {
            *outMotionKind = 0;
        }
    }
}

// Exact port of getCameraCondLayoutMode (PREVIEW GAMECORE 0x401CED68)
// Name invented: not in the binary
// UPGRADED: mods -- getCameraCondLayoutMode is hookable
inline int32_t getCameraCondLayoutMode(int32_t layoutHandle) {
    AOM_MOD_HOOK(getCameraCondLayoutMode, layoutHandle);
    if (layoutHandle == 0) {
        return 1000000;
    }
    ::manager::LayoutClass* obj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutHandle)));
    return static_cast<int32_t>(obj->cameraCondMode);
}

// Exact port of normalCameraModeHandlerReset (PREVIEW GAMECORE 0x401CEDA8)
// Name invented: not in the binary
//   401cedbc/dc8/dd4 jal R_MIPS_26 'CAM_init_aim_angle_rot' sym.sect=1 -> 0x401C2308.
namespace gamecore {
inline void normalCameraModeHandlerReset(void*, ::gamecore::NormalCameraModeCtrl* modeCtrl) {
    gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->aimRot04), 0);
    gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->aimRot48), 1);
    gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->aimRot8C), 1);
    modeCtrl->avoidRotState = 0;
}
}  // namespace gamecore

namespace gamecore {
inline void CAM_init_camera_warp_cntrl(int32_t* work, int32_t p1, int32_t p2, int32_t p3);
inline void reset_pitch_rot_cntrl_camera_target_approach(int32_t approachWork);
}  // namespace gamecore

namespace gamecore {
// Exact port of initCameraFilters (RETAIL GAMECORE 0x401ED1E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF0C0 -- control-block warp cntrl +0x1840, target approach +0x6A0
// UPGRADED: mods -- initCameraFilters is hookable
inline void initCameraFilters(::gamecore::CameraControlBlock* controlBlock,
                              ::gamecore::NormalCameraModeCtrl* modeCtrl) {
    AOM_MOD_HOOK(initCameraFilters, controlBlock, modeCtrl);
    gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->aimRot04), 0);
    gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->aimRot48), 1);
    gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->aimRot8C), 1);
    modeCtrl->avoidRotState = 0;
    ::gamecore::CAM_init_camera_warp_cntrl(reinterpret_cast<int32_t*>(&controlBlock->warpCntrl), 2, 3, 1);
    ::gamecore::reset_pitch_rot_cntrl_camera_target_approach(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<char*>(controlBlock->targetApproach))));
}
}  // namespace gamecore

// Exact port of initCameraFiltersShort (RETAIL GAMECORE 0x401ED258)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF130 -- control-block warp cntrl +0x1800 -> +0x1840
namespace gamecore {
inline void initCameraFiltersShort(::gamecore::CameraControlBlock* controlBlock,
                                   ::gamecore::InterestCameraModeCtrl* modeCtrl) {
    gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->rec04), 0);
    gamecore::CAM_init_aim_angle_rot(
        reinterpret_cast<int32_t*>(reinterpret_cast<::gamecore::CameraAimTrackWork*>(modeCtrl->rec04)->aimRot44), 1);
    modeCtrl->regionReached = 0;
    modeCtrl->regionHoldTime = 0.0f;
    ::gamecore::CAM_init_camera_warp_cntrl(reinterpret_cast<int32_t*>(&controlBlock->warpCntrl), 2, 3, 0);
    modeCtrl->resetState = ::gamecore::kInterestDirResetRequested;
}
}  // namespace gamecore

// Exact port of abortIfMemcpyFails (PREVIEW GAMECORE 0x401CF4F8)
// Name invented: not in the binary
// UPGRADED: mods -- abortIfMemcpyFails is hookable
inline void abortIfMemcpyFails(void* finder, uint32_t partition) {
    AOM_MOD_HOOK(abortIfMemcpyFails, finder, partition);
    if (::manager::InitCollisionFinder(reinterpret_cast<uint32_t*>(finder), partition, 1024) == 0) {
        std::abort();
    }
}

// Exact port of resetCameraCollisionWork (RETAIL GAMECORE 0x401ED680)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF558 -- control-block fields +0x18C0..+0x18C8, collision data +0x17B0
// UPGRADED: mods -- resetCameraCollisionWork is hookable
inline void resetCameraCollisionWork(::gamecore::CameraControlBlock* controlBlock) {
    AOM_MOD_HOOK(resetCameraCollisionWork, controlBlock);
    controlBlock->aimRegionHeld = 0;
    controlBlock->aimRegionHoldTime = 0.0f;
    controlBlock->yawPitchGettable = 0;
    gamecore::reset_camera_collision_data_except_slide_move_ratio(&controlBlock->collisionData);
}

// Exact port of updateCameraTimeoutState (RETAIL GAMECORE 0x401ED7A0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF678 -- retail game-camera and control-block offsets
// UPGRADED: mods -- updateCameraTimeoutState is hookable
inline void updateCameraTimeoutState(::gamecore::CameraControlBlock* controlBlock, char* gameCamera) {
    AOM_MOD_HOOK(updateCameraTimeoutState, controlBlock, gameCamera);
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(gameCamera);
    int32_t mode = gc->curMode;
    bool ready = mode == ::gamecore::kGameCameraModeReset || mode == ::gamecore::kGameCameraModeLwsMovie;
    if (!ready) {
        ready = act_camera_cutout_game_camera_param_manager(
                    static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gc->paramManager)),
                    static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(gameCamera))) == 1;
    }
    if (ready) {
        controlBlock->collisionStuckCount = 0;
    } else {
        int32_t state = controlBlock->collisionWarped;
        if (state == 1) {
            controlBlock->collisionStuckCount = 0;
        } else if (state == 2) {  // dead in retail too: every writer of collisionWarped stores 0 or 1
            ++controlBlock->collisionStuckCount;
        }
    }
    if (controlBlock->collisionStuckCount >= 10) {
        gc->resetCountdown = 5;
    }
}

// Exact port of clearBufferAndFillFloats (PREVIEW GAMECORE 0x401CF730)
// Name invented: not in the binary
// UPGRADED: mods -- clearBufferAndFillFloats is hookable
//   UNRECOVERABLE: the float's position among the C parameters.  PS2 EABI takes GPR and FP
//   arguments from independent pools, so (float,void*,float*,int) and (void*,float*,int,float)
//   compile to byte-identical code and the binary cannot decide between them.  CHOICE: float
//   first, matching this file's sibling findMaxValueFromArrays (0x401CF7A8) directly below,
//   which is the only other float+GPR mixed-pool signature in this neighbourhood.  There are
//   no existing host call sites to contradict it.
inline void clearBufferAndFillFloats(float fillValue, void* clearBuf, float* fillDst, int32_t count) {
    AOM_MOD_HOOK(clearBufferAndFillFloats, fillValue, clearBuf, fillDst, count);
    std::memset(clearBuf, 0, static_cast<unsigned int>(count << 2));
    if (count > 0) {
        float* dst = fillDst;
        int32_t remaining = count;
        do {
            --remaining;
            *dst = fillValue;
            ++dst;  // 401cf788 addiu a1,a1,4 -- ordinary delay slot, always runs
        } while (remaining != 0);
    }
}

// Exact port of findMaxValueFromArrays (PREVIEW GAMECORE 0x401CF7A8)
// Name invented: not in the binary
// UPGRADED: mods -- findMaxValueFromArrays is hookable
inline int32_t findMaxValueFromArrays(float defaultValue, float* outValue, int32_t count, const float* keys,
                                      const float* values) {
    AOM_MOD_HOOK(findMaxValueFromArrays, defaultValue, outValue, count, keys, values);
    float best_value = keys[0];
    *outValue = values[0];
    for (int32_t i = 1; i < count; ++i) {
        if (best_value < keys[i]) {
            best_value = keys[i];
            *outValue = values[i];
        }
    }
    if (::manager::GAMEUTIL_is_nearly_equal_zero(best_value, 0.0001f) == 1) {
        *outValue = defaultValue;
        return 0;
    }
    return 1;
}

// Exact port of accumulateAimRegionHoldTimer (PREVIEW GAMECORE 0x401CF9D8)
// Name invented: not in the binary
// UPGRADED: mods -- accumulateAimRegionHoldTimer is hookable
inline int32_t accumulateAimRegionHoldTimer(char* trackWork, const ::gamecore::CameraControlBlock* controlBlock,
                                            const ::gamecore::CameraYawPitchTrackingBlock* trackingBlock) {
    AOM_MOD_HOOK(accumulateAimRegionHoldTimer, trackWork, controlBlock, trackingBlock);
    ::gamecore::CameraAimTrackWork* const track = reinterpret_cast<::gamecore::CameraAimTrackWork*>(trackWork);
    int32_t latched = track->aimRegionHeld;  // 401cf a00
    if (latched != 0) {
        return latched;  // 401cfa04 bne v0,zero -> epilogue
    }

    // 401cfa18 jal GAMEUTIL_is_inside_of_region_yaw
    //   f12 = *(float*)(a1+0x110), f13 = *(float*)(a2+0x10), f14 = *(float*)(a2+0x2C),
    //   a0 = a1 = 0 (both out-params null).
    if (!::manager::GAMEUTIL_is_inside_of_region_yaw(controlBlock->camData[2].yaw, trackingBlock->yaw,
                                                     trackingBlock->yawRegionWidth, nullptr, nullptr)) {
        track->regionHoldTime = 0.0f;  // 401cfa70 sw zero,140(s1)
        return 0;
    }

    // 401cfa34 jal GAMEUTIL_is_inside_of_region_pitch
    //   f12 = *(float*)(a1+0x114), f13 = f20 = *(float*)(a2+0x14) (kept across the yaw call by
    //   the 401cfa1c delay slot), f14 = *(float*)(a2+0x58), a0 = a1 = 0.
    if (::manager::GAMEUTIL_is_inside_of_region_pitch(controlBlock->camData[2].pitch, trackingBlock->pitch,
                                                      trackingBlock->pitchRegionSize, nullptr, nullptr) == 0) {
        track->regionHoldTime = 0.0f;  // 401cfa70
        return 0;
    }

    // 401cfa44..401cfa50: accumulator += the 0x4020A970 delta-time global.
    const float elapsed = track->regionHoldTime + cameraFrameDelta();
    track->regionHoldTime = elapsed;

    if (trackingBlock->regionHoldTime <= elapsed) {
        track->aimRegionHeld = 1;  // 401cfa6c sw v0,136(s1)
        return 1;
    }
    return 1;  // v0 still holds the pitch check's non-zero result
}

// Exact port of getAimTargetObjectPos (RETAIL GAMECORE 0x401EDD90)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CFC68 -- aim-controller object word +0x124 -> +0x128
// UPGRADED: mods -- getAimTargetObjectPos is hookable
inline int getAimTargetObjectPos(void* outPos, const char* modeCtrlBytes) {
    AOM_MOD_HOOK(getAimTargetObjectPos, outPos, modeCtrlBytes);
    const ::gamecore::ObjectInterestCameraModeCtrl* const modeCtrl =
        reinterpret_cast<const ::gamecore::ObjectInterestCameraModeCtrl*>(modeCtrlBytes);
    // +0x128 holds a flat 32-bit PS2 object address.
    ::manager::LayoutClass* obj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(modeCtrl->interestObject)));
    if (obj == nullptr) {
        return 0;
    }
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    void* src = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj->posPtr.addr));
    std::memcpy(outPos, src, 16);
    return 1;
}

// Exact port of unwindGameModeRefs (PREVIEW GAMECORE 0x401CFE30)
// Name invented: not in the binary
// UPGRADED: mods -- unwindGameModeRefs is hookable
inline void unwindGameModeRefs(char* lwsMode) {
    AOM_MOD_HOOK(unwindGameModeRefs, lwsMode);
    ::gamecore::LwsAnimeModeBase* const w = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(lwsMode);
    int32_t value = w->gameModeSetCount;
    while (value != 0) {
        if (value > 0) {
            gamecore::gameModeCls(1);
            value = w->gameModeSetCount - 1;
        } else {
            gamecore::gameModeSet(1);
            value = w->gameModeSetCount + 1;
        }
        w->gameModeSetCount = value;
    }
}

// Exact port of initCameraFromHandle (RETAIL GAMECORE 0x401EDE48)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CFEA0 -- retail no longer looks up the camera object first
// UPGRADED: mods -- initCameraFromHandle is hookable
inline int32_t initCameraFromHandle(char* lwsMode) {
    AOM_MOD_HOOK(initCameraFromHandle, lwsMode);
    ::gamecore::LwsAnimeModeBase* const w = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(lwsMode);
    if (reinterpret_cast<int32_t&>(w->lwsAnimation.addr) == 0) {
        std::uintptr_t handle = reinterpret_cast<uint32_t&>(w->bootByScript);
        if (handle != 0) {
            ::manager::boot_camera_lws_animation_by_script(handle);
            std::uintptr_t lwsAnimation =
                reinterpret_cast<std::uintptr_t>(::manager::get_main_type_camera_lws_animation());
            reinterpret_cast<int32_t&>(w->lwsAnimation.addr) = static_cast<int32_t>(lwsAnimation);
            return 1;
        }
    }
    return 0;
}

#include "../../kernel/math/vu0_intrinsics.h"

// Exact port of updateTimerByDistanceCheck (RETAIL GAMECORE 0x401ECC60)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CEC00 -- retail control-block offsets (approach +0x6A0, CAM target +0x23C, timer +0x1828)
// UPGRADED: mods -- updateTimerByDistanceCheck is hookable
inline void updateTimerByDistanceCheck(::gamecore::CameraControlBlock* obj) {
    AOM_MOD_HOOK(updateTimerByDistanceCheck, obj);
    using namespace vu0;

    int32_t cameraState = get_status_camera_target_approach(obj->targetApproach);

    if (cameraState == 1) {
        int32_t positionState =
            ::gamecore::CAM_is_target_fast_moving(reinterpret_cast<const int32_t*>(&obj->camTarget));

        bool conditionMet = false;

        if (positionState == 1) {
            uint32_t targetObj = CAM_get_target_obj(reinterpret_cast<std::uint8_t*>(&obj->camTarget));

            // Copy to stack
            uint8_t stackVec[16];
            ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(stackVec),
                                                     static_cast<int32_t>(targetObj));

            // VU0: compute dot product
            vec4f vec1 = load(stackVec);                   // Load from stack
            vec4f vec2 = load(obj->camData[0].direction);  // Load transform matrix row at +0x80 (128)

            // vaddbc.x.w vf7,vf0,vf0 → vf7.x = 1.0
            vec4f vf7;
            vf7.x = 1.0f;

            // vmul.xyz vf6,vf5,vf6 → component-wise multiply
            vec4f product;
            product.x = vec1.x * vec2.x;
            product.y = vec1.y * vec2.y;
            product.z = vec1.z * vec2.z;

            float dotResult = product.x + product.y + product.z;

            const float thresholdRad = 2.0943949222564697f;  // 0x40060A91 == 2*pi/3
            float threshold = ::kernel::iosGetCosf(thresholdRad);

            if (dotResult <= threshold) {  // 401cec9c c.ole.s / 401ceca0 bc1tl
                conditionMet = true;
            }
        }

        // Update timer based on condition
        if (conditionMet) {
            // Set timer to 3.8
            const float timerMax = 0x1.e66666p+1f;  // 0x40733333
            obj->timer = timerMax;
        } else {
            // Decrement timer by time delta
            float currentTimer = obj->timer;
            float timeDelta = cameraFrameDelta();

            currentTimer -= timeDelta;

            // Clamp to 0.0
            if (currentTimer < 0.0f) {
                currentTimer = 0.0f;
            }

            obj->timer = currentTimer;
        }
    } else {
        // Camera state not active, reset timer
        reinterpret_cast<int32_t&>(obj->timer) = 0;
    }
}

// Callees needed ONLY by driveCameraLwsCut (below), not already declared/defined above.
namespace gamecore {
// camera/init_camera_warp_fields.h -- gamecore:: scope (opens :15, never closes before it)
void setCameraWarpBaseData(void* lwsModeAddr, ::gamecore::CameraControlBlock* controlBlock, void* cameraTarget);
inline void copyCameraLwsAnimationParams(uint8_t* dest, uint64_t handle, uint64_t param3);  // cam.h
inline void CAM_copy_camera_base_data(void* dest, const void* src);                         // camera_aim_control.h
void CAM_set_all_camera_base_data(float scalar1, float scalar2, float scalar3, float* baseDataOut,
                                  const float* positionIn, const float* directionIn);
extern std::int32_t DldSysUndefSymbol;
}
namespace manager {
int32_t get_camera_lws_animation_param(uint8_t* param);
int get_boot_obj_camera_lws_animation(int animData);
}
// GLOBAL scope
float get_view_angle_camera_view_angle_cntrl(const char* viewAngleCntrl);
namespace gamecore {
float GetGameTimeScaleRatio();
}
// camera/cam.h -- gamecore:: scope (opens :214, closes :1781)
namespace gamecore {
void* CAM_get_parent_obj_by_base_space(int32_t baseSpace, int32_t layoutSheetId, void* explicitPtr, void* camTargetPtr);
}
void dispatchAnimationInterpState(uint8_t* lwsModeRaw, uint8_t* controlBlockRaw, uint8_t* cameraTargetRaw);
inline void setupCameraLwsBaseSpace(void* lwsMode, ::gamecore::CameraControlBlock* controlBlock, void* cameraTarget);

// Exact port of driveCameraLwsCut (RETAIL GAMECORE 0x401EA540)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CC450 -- retail LWS record (+0x8C/+0x90 times); the field copy is copyCameraLwsAnimationParams; the cut-out end copies base data instead of rebuilding it
// UPGRADED: mods -- driveCameraLwsCut is hookable
inline void driveCameraLwsCut(std::uintptr_t lwsModeAddr, std::uintptr_t controlBlockAddr,
                              std::uintptr_t cameraTargetAddr, std::int32_t forceBaseData) {
    AOM_MOD_HOOK(driveCameraLwsCut, lwsModeAddr, controlBlockAddr, cameraTargetAddr, forceBaseData);
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockAddr);
    ::gamecore::LwsAnimeModeBase* const p1 = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(lwsModeAddr);
    const float dt = cameraFrameDelta();

    if (initCameraFromHandle(reinterpret_cast<char*>(p1)) == 1 || forceBaseData == 1) {
        ::gamecore::setCameraWarpBaseData(reinterpret_cast<void*>(lwsModeAddr), controlBlock,
                                          reinterpret_cast<void*>(cameraTargetAddr));
    }
    const int32_t animHandle = reinterpret_cast<int32_t&>(p1->lwsAnimation.addr);
    p1->noInterp = 0;

    if (animHandle != 0) {
        uint8_t* lws =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(::manager::get_camera_lws_animation_param(
                reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(animHandle))))));
        if (p1->interpTime <= 0.0f &&
            reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->inDirTime <= 0.0f &&
            reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->inDistTime <= 0.0f) {
            p1->noInterp = 1;
        }
        ::gamecore::copyCameraLwsAnimationParams(
            reinterpret_cast<uint8_t*>(p1),
            static_cast<uint64_t>(static_cast<std::uint32_t>(reinterpret_cast<int32_t&>(p1->lwsAnimation.addr))),
            static_cast<uint64_t>(cameraTargetAddr));

        const float elapsed = p1->interpTime + dt;
        reinterpret_cast<std::uint32_t&>(p1->interpTime2) = 0xBF800000u;  // -1.0f
        p1->interpTime = elapsed;
        if (p1->interpState == ::gamecore::kLwsInterpIn &&
            reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->inDirTime <= elapsed &&
            reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->inDistTime <= elapsed &&
            p1->noInterp == 0) {
            p1->interpState = ::gamecore::kLwsInterpInDone;
        }
        setupCameraLwsBaseSpace(reinterpret_cast<void*>(lwsModeAddr), controlBlock,
                                reinterpret_cast<void*>(cameraTargetAddr));
    } else if (p1->streamMoviePlaying != 0 || p1->holdAtEnd != 0 || p1->bootByScript != 0) {
        p1->interpState = ::gamecore::kLwsInterpHold;
    } else if (p1->outInterpType == 0) {
        p1->interpState = ::gamecore::kLwsInterpEnd;
    } else {
        float t = p1->interpTime2;
        if (t < 0.0f) {
            if (p1->outDirTime <= 0.0f && p1->outDistTime <= 0.0f) {
                p1->noInterp = 1;
            }
            p1->interpTime2 = 0.0f;
            ::gamecore::CAM_copy_camera_base_data(&p1->outStartBaseData, &p1->curBaseData);
            p1->interpState = ::gamecore::kLwsInterpOut;
            t = p1->interpTime2;
        }
        t = t + dt;
        p1->interpTime2 = t;
        if (p1->outDirTime <= t && p1->outDistTime <= t && p1->noInterp == 0) {
            p1->interpState = ::gamecore::kLwsInterpEnd;
        }
    }
    dispatchAnimationInterpState(reinterpret_cast<uint8_t*>(lwsModeAddr), reinterpret_cast<uint8_t*>(controlBlockAddr),
                                 reinterpret_cast<uint8_t*>(cameraTargetAddr));
    p1->cutStart = 0;
}

namespace manager {
int32_t get_camera_lws_animation_data(int32_t* out, int32_t animSlot, int32_t probeA, int32_t probeB, int32_t posIdx,
                                      int32_t refArg, int32_t rotIdx);
int32_t GAMEUTIL_get_offset_position_by_option_space(float* outPos, const float* pos, const float* offset,
                                                     int32_t space, const float* axisX, const float* axisY,
                                                     const float* axisZ);
}
namespace gamecore {
void CAM_get_base_space_posi_and_axisXYZ(::gamecore::CamBaseSpace* posiOut, uint8_t* axisXOut, uint8_t* axisYOut,
                                         uint8_t* axisZOut, int32_t baseSpace, uint64_t layoutSheetId,
                                         uint32_t* explicitPtr, uint64_t param8, uint32_t param9, uint32_t param10,
                                         uint32_t param11, int32_t param12);
int CAM_get_new_look_at_posi_from_camera_posi_and_rotXY(float* outPos, float rotX, float rotY, float distance, int flag,
                                                        const float* copySrc, const float* inPos,
                                                        const float* directionVec);
void GAMEUTIL_get_camera_target_look_at_position(float* lookAtOut, uint32_t targetObj);
uint32_t isLwsType2378(uint32_t lwsType);
}
namespace kernel {
inline void GetQuaternionByEulerYXZExact(float* q, float pitchX, float yawY, float rollZ);
void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);
void GetEulerYXZFromQuaternion(float* euler, const float* q);
}

// Exact port of setupCameraLwsBaseSpace (RETAIL GAMECORE 0x401EA768)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CC7F0 -- retail LWS record (base spaces at +0x3C/+0x4C) and CAM target +0x23C; record flag bit 12 mirrors the eye and re-seats the look-at 4.5 units down the camera Z axis; exact Euler quaternion
// UPGRADED: mods -- setupCameraLwsBaseSpace is hookable
inline void setupCameraLwsBaseSpace(void* lwsMode, ::gamecore::CameraControlBlock* controlBlock, void* cameraTarget) {
    AOM_MOD_HOOK(setupCameraLwsBaseSpace, lwsMode, controlBlock, cameraTarget);
    ::gamecore::LwsAnimeModeBase* const work = static_cast<::gamecore::LwsAnimeModeBase*>(lwsMode);  // s4
    ::gamecore::CameraControlBlock* const camObj = controlBlock;                                     // s0 on entry
    ::gamecore::CameraLwsAnimeData* const lwsHdr = &work->lwsAnimeData;                              // s6
    void* const baseSpaceCtx = cameraTarget;                                                         // s8

    const std::int32_t* const camTargetSlot = reinterpret_cast<const std::int32_t*>(&camObj->camTarget);  // sp+120

    // get_camera_lws_animation_param(*(work+0x90)) treats the field as a pointer VALUE.
    std::uint8_t* const lws = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(
        ::manager::get_camera_lws_animation_param(reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(
            static_cast<std::uint32_t>(reinterpret_cast<std::int32_t&>(work->lwsAnimation.addr))))))));  // s5

    // work+0x90 is re-read for this call.
    const std::int32_t bootObj =
        ::manager::get_boot_obj_camera_lws_animation(reinterpret_cast<std::int32_t&>(work->lwsAnimation.addr));  // s7
    void* const bootObjPtr = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(bootObj)));

    // The eye base space, then the target base space.
    void* const parentEye = ::gamecore::CAM_get_parent_obj_by_base_space(
        reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->eyeBaseSpace,
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(lws)) +
            static_cast<std::int32_t>(offsetof(::manager::SCameraLwsAnimationParam, eyeLayoutSheet)),
        bootObjPtr, baseSpaceCtx);  // -> s2
    void* const parentTgt = ::gamecore::CAM_get_parent_obj_by_base_space(
        reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->interestBaseSpace,
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(lws)) +
            static_cast<std::int32_t>(offsetof(::manager::SCameraLwsAnimationParam, interestLayoutSheet)),
        bootObjPtr, baseSpaceCtx);  // -> s1

    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::CAM_get_target_obj(camTargetSlot))));
    const std::int32_t layoutField134 = static_cast<std::int32_t>(layout->posPtr.addr);

    // a0=work+0x170, a1=*(work+0x90), a2=camObj+0x60, a3=layout+0x134, t0=parentEye,
    // t1=camObj+0x70, t2=parentTgt.
    const std::int32_t sampled = ::manager::get_camera_lws_animation_data(
        reinterpret_cast<std::int32_t*>(lwsHdr), reinterpret_cast<std::int32_t&>(work->lwsAnimation.addr),
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&camObj->camData[0])), layoutField134,
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(parentEye)),
        static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(reinterpret_cast<std::uint8_t*>(&camObj->camData[0].lookAt[0]))),
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(parentTgt)));
    if (sampled == 0) {
        __debugbreak();  // `break`
    }

    // Re-derive the EYE base space when the record's +0x44 selector is 0, or when work+0x84 is
    // the reset flag.
    if (reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->eyeBaseSpaceKeep == 0 ||
        work->cutStart == 1) {
        ::gamecore::CAM_get_base_space_posi_and_axisXYZ(
            &work->eyeBaseSpace, reinterpret_cast<std::uint8_t*>(work->eyeBaseSpace.axisX),
            reinterpret_cast<std::uint8_t*>(work->eyeBaseSpace.axisY),
            reinterpret_cast<std::uint8_t*>(work->eyeBaseSpace.axisZ),                        // a0..a3
            reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->eyeBaseSpace,  // t0
            static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(
                &reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->eyeLayoutSheet)),  // t1
            reinterpret_cast<std::uint32_t*>(bootObjPtr),                                              // t2
            static_cast<std::uint64_t>(reinterpret_cast<std::uint32_t&>(lwsHdr->baseSpaceNodeId0)),    // t3
            0u,                                                                                        // sp+0
            1u,                                                                                        // sp+8
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(baseSpaceCtx)),                // sp+16
            reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->eyeBaseSpaceOption);    // sp+24
    }

    // The same for the TARGET base space, off +0x54/+0x4C/+0x50/+0x58 and lwsHdr+0x54.
    if (reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->interestBaseSpaceKeep == 0 ||
        work->cutStart == 1) {
        ::gamecore::CAM_get_base_space_posi_and_axisXYZ(
            &work->lookAtBaseSpace, reinterpret_cast<std::uint8_t*>(work->lookAtBaseSpace.axisX),
            reinterpret_cast<std::uint8_t*>(work->lookAtBaseSpace.axisY),
            reinterpret_cast<std::uint8_t*>(work->lookAtBaseSpace.axisZ),
            reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->interestBaseSpace,
            static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(
                &reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->interestLayoutSheet)),
            reinterpret_cast<std::uint32_t*>(bootObjPtr),
            static_cast<std::uint64_t>(reinterpret_cast<std::uint32_t&>(lwsHdr->baseSpaceNodeId1)), 0u, 1u,
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(baseSpaceCtx)),
            reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->interestBaseSpaceOption);
    }

    // Record flag bit 12 mirrors the LWS-local eye in x and z.
    const bool mirrored = ((reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->flags >> 12) & 1u) == 1u;
    if (mirrored) {
        lwsHdr->eyePos[0] = -lwsHdr->eyePos[0];
        lwsHdr->eyePos[2] = -lwsHdr->eyePos[2];
    }

    float* const eyeWorld = work->lwsBaseData.camPosi;  // s1 from here on
    float* const lookAtWorld = work->lwsBaseData.lookAtPosi;

    // The LWS-local eye (lwsHdr+0x40) into the eye base space.
    ::manager::GAMEUTIL_get_offset_position_by_option_space(eyeWorld, work->eyeBaseSpace.posi, lwsHdr->eyePos, 1,
                                                            work->eyeBaseSpace.axisX, work->eyeBaseSpace.axisY,
                                                            work->eyeBaseSpace.axisZ);

    float scratch[4] = {0.0f, 0.0f, 0.0f, 0.0f};  // sp+32
    float dist;                                   // f14

    // lwsHdr+0x00 is get_camera_lws_animation_data's "this slot has a target" flag.  0 = derive the look-at from the eye and the record's rotation; non-zero = the
    // record carries its own look-at, which then gets re-seated at the clamped distance.
    if (lwsHdr->hasInterest == 0) {
        if (::gamecore::isLwsType2378(static_cast<std::uint32_t>(
                reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->eyeBaseSpace)) == 1) {
            // Distance from the eye base-space ORIGIN (work+0x00).
            const float* const from = work->eyeBaseSpace.posi;
            const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(from), ::vu0::load(eyeWorld));
            dist = ::vu0::vsqrt(::vu0::dot3(d, d));
        } else {
            // Distance from the camera target's look-at point.
            ::gamecore::GAMEUTIL_get_camera_target_look_at_position(
                scratch, static_cast<std::uint32_t>(::CAM_get_target_obj(camTargetSlot)));
            const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(scratch), ::vu0::load(eyeWorld));
            dist = ::vu0::vsqrt(::vu0::dot3(d, d));
        }
        // Clamp to [1, 100].
        if (dist < 1.0f) {
            dist = 1.0f;
        }
        if (100.0f < dist) {
            dist = 100.0f;
        }

        // a2 = ZeroPoint by the relocation's symbol name.
        ::gamecore::CAM_get_new_look_at_posi_from_camera_posi_and_rotXY(lookAtWorld, lwsHdr->eyeEuler[0],
                                                                        lwsHdr->eyeEuler[1], dist, 0, ::ZeroPoint,
                                                                        eyeWorld, work->lookAtBaseSpace.axisZ);
    } else {
        // The record's own look-at (lwsHdr+0x70) into the TARGET base space.
        ::manager::GAMEUTIL_get_offset_position_by_option_space(
            lookAtWorld, work->lookAtBaseSpace.posi, lwsHdr->interestPos, 1, work->lookAtBaseSpace.axisX,
            work->lookAtBaseSpace.axisY, work->lookAtBaseSpace.axisZ);

        if (::gamecore::isLwsType2378(static_cast<std::uint32_t>(
                reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws)->interestBaseSpace)) == 1) {
            const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(lookAtWorld), ::vu0::load(eyeWorld));
            dist = ::vu0::vsqrt(::vu0::dot3(d, d));
        } else {
            ::gamecore::GAMEUTIL_get_camera_target_look_at_position(
                scratch, static_cast<std::uint32_t>(::CAM_get_target_obj(camTargetSlot)));
            const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(scratch), ::vu0::load(eyeWorld));
            dist = ::vu0::vsqrt(::vu0::dot3(d, d));
        }
        // The same [1, 100] clamp.
        if (dist < 1.0f) {
            dist = 1.0f;
        }
        if (100.0f < dist) {
            dist = 100.0f;
        }

        const ::vu0::vec4f look = ::vu0::load(lookAtWorld), eye = ::vu0::load(eyeWorld);
        const ::vu0::vec4f d = ::vu0::vmove_xyz(look, ::vu0::vsub(look, eye));
        const float scale = ::vu0::ps2_div(dist, ::vu0::vsqrt(::vu0::dot3(d, d)));
        ::vu0::store(scratch, ::vu0::vmulbc_xyz_x(d, ::vu0::qmtc2(scale)));
        ::vu0::store(lookAtWorld, ::vu0::vmove_xyz(eye, ::vu0::vadd(eye, ::vu0::load(scratch))));
    }

    // The record's Euler rotation (lwsHdr+0x20/0x24/0x28).
    float eulerQuat[4];  // sp+96
    ::kernel::GetQuaternionByEulerYXZExact(eulerQuat, lwsHdr->eyeEuler[0], lwsHdr->eyeEuler[1], lwsHdr->eyeEuler[2]);

    // The EYE base space's own orientation: zDir = work+0x30 (axisZ),
    // yDir = work+0x20 (axisY), both written by CAM_get_base_space_posi_and_axisXYZ above.
    float axisQuat[4];  // sp+80
    ::kernel::GetQuaternionByAxisDirZY(axisQuat, work->eyeBaseSpace.axisZ, work->eyeBaseSpace.axisY);

    // The quaternion product, A = axisQuat (vf11), B = eulerQuat (vf12), lane by lane in the
    // binary's own operand and addition order.
    const float ax = axisQuat[0], ay = axisQuat[1], az = axisQuat[2], aw = axisQuat[3];
    const float bx = eulerQuat[0], by = eulerQuat[1], bz = eulerQuat[2], bw = eulerQuat[3];
    float prodQuat[4];  // sp+64
    prodQuat[0] = (bx * aw + ax * bw) + (by * az - ay * bz);
    prodQuat[1] = (by * aw + ay * bw) + (bz * ax - az * bx);
    prodQuat[2] = (bz * aw + az * bw) + (bx * ay - ax * by);
    prodQuat[3] = aw * bw - (ax * bx + ay * by + az * bz);

    // Only the THIRD euler component is consumed.
    float euler[4];  // sp+48
    ::kernel::GetEulerYXZFromQuaternion(euler, prodQuat);
    work->lwsBaseData.roll = euler[2];

    if (mirrored) {
        // The camera's Z axis from prodQuat, 4.5 units out from the eye, is the new look-at.
        const float qx = prodQuat[0], qy = prodQuat[1], qz = prodQuat[2], qw = prodQuat[3];
        const float zx = (qz * qx - qw * qy) * 2.0f;
        const float zy = (qz * qy + qx * qw) * 2.0f;
        const float zz = (-(qx * qx) - qy * qy) * 2.0f + 1.0f;
        const ::vu0::vec4f eye = ::vu0::load(eyeWorld);
        ::vu0::vec4f look = eye;
        look.x = eye.x + zx * 4.5f;
        look.y = eye.y + zy * 4.5f;
        look.z = eye.z + zz * 4.5f;
        scratch[0] = zx * 4.5f;
        scratch[1] = zy * 4.5f;
        scratch[2] = zz * 4.5f;
        scratch[3] = 0.0f;
        ::vu0::store(lookAtWorld, look);
    }

    // lwsHdr+0x80 selects between the record's own value and -1.0f.
    if (lwsHdr->hasViewAngle == 1) {
        work->lwsBaseData.viewAngle = lwsHdr->viewAngle;
    } else {
        work->lwsBaseData.viewAngle = -1.0f;
    }
    work->lwsBaseData.timeScaleRatio = lwsHdr->timeScaleRatio;
}

// Exact port of trampolineToDispatcher (PREVIEW GAMECORE 0x401CE8D0)
// Name invented: not in the binary
// UPGRADED: mods -- trampolineToDispatcher is hookable
inline void trampolineToDispatcher(std::uintptr_t lwsModeAddr, std::uintptr_t controlBlockAddr,
                                   std::uintptr_t cameraTargetAddr) {
    AOM_MOD_HOOK(trampolineToDispatcher, lwsModeAddr, controlBlockAddr, cameraTargetAddr);
    driveCameraLwsCut(lwsModeAddr, controlBlockAddr, cameraTargetAddr,
                      0);  // 401ce8e0 j 0x401CC450, with a3 = 0 from 401ce8d4
}

// Exact port of dispatchWithCameraAnimationStatus (PREVIEW GAMECORE 0x401CE8E8)
// Name invented: not in the binary
// UPGRADED: mods -- dispatchWithCameraAnimationStatus is hookable
inline void dispatchWithCameraAnimationStatus(std::uintptr_t lwsModeAddr, std::uintptr_t controlBlockAddr,
                                              std::uintptr_t cameraTargetAddr) {
    AOM_MOD_HOOK(dispatchWithCameraAnimationStatus, lwsModeAddr, controlBlockAddr, cameraTargetAddr);
    const std::int32_t lwsUpdating = ::manager::is_main_type_camera_lws_animation_update();  // 401ce904 jal
    driveCameraLwsCut(lwsModeAddr, controlBlockAddr, cameraTargetAddr,
                      lwsUpdating);  // 401ce92c j 0x401CC450, a3 from 401ce928
}

// Exact port of isGameCameraModeWorkActive (RETAIL GAMECORE 0x401EC998)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE938 -- retail game-camera mode and mode-work offsets
// UPGRADED: mods -- isGameCameraModeWorkActive is hookable
inline int32_t isGameCameraModeWorkActive(void* obj) {
    AOM_MOD_HOOK(isGameCameraModeWorkActive, obj);
    ::gamecore::GameCamera* const gc = static_cast<::gamecore::GameCamera*>(obj);
    int32_t mode = gc->curMode;
    ::gamecore::LwsAnimeModeBase* ptr;

    if (mode == ::gamecore::kGameCameraModeLwsFixedPoint) {
        ptr = &gc->lwsFixedPoint;
    } else if (mode == ::gamecore::kGameCameraModeLwsMovie) {
        ptr = &gc->lwsMovie;
    } else {
        ptr = nullptr;
    }

    if (mode == ::gamecore::kGameCameraModeReset)
        return 1;
    if (ptr == nullptr)
        return 0;

    int32_t curInterpState = ptr->interpState;
    if (curInterpState == ::gamecore::kLwsInterpIn || curInterpState == ::gamecore::kLwsInterpOut)
        return 1;

    int32_t noInterpFlag = ptr->noInterp;
    if (noInterpFlag == 0)
        return 0;

    return 1;
}

#include "cameraman_doit.h"
#include "../demo/demo_common.h"
// === end transitional wrapper ===

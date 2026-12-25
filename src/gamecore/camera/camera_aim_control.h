#pragma once
#include "camera_decls.h"
#include "../../kernel/math/ios_math_constants.h"  // XUnitVector, YUnitVector, ZUnitVector (KERNEL constants)
#include "cam_aim_rot_primitives.h"
#include "../../kernel/math/vu0_intrinsics.h"  // ::vu0::vec4f -- the parameter type of the one
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "game_camera_struct.h"
// manager::GAMEUTIL_get_direction_by_yaw_pitch
// body (manager/game_util/extend.h:578)
#include "camera_lws_boot_target.h"
#include "lws_anime_mode_base_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {
int32_t GAMEUTIL_is_yaw_pitch_get_direction(const float* dir);
int32_t GAMEUTIL_get_offset_position_by_option_space(float* outPos, const float* pos, const float* offset,
                                                     int32_t space, const float* axisX, const float* axisY,
                                                     const float* axisZ);
int GAMEUTIL_is_nearly_equal_zero(float val, float epsilon);

inline int GAMEUTIL_is_nearly_equal_zero3D(float epsilon, const float* vec);  // pitch.h:22
inline int32_t GAMEUTIL_get_yaw_pitch_by_direction(float* yaw_out, float* pitch_out,
                                                   const float* dir);  // pitch.h:1444
inline float GAMEUTIL_increase_pitch(float current, float delta, float upperLimit, float lowerLimit,
                                     int32_t* changeFlag,
                                     int32_t applyLimits);  // pitch.h
inline void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw,
                                                float pitch);  // extend.h:578
inline void iosRotMatrixAxis(float* outMat, const float* axis, int32_t selector, float angleRad);
inline void SetGeometryPointerGlobalStatePointer(::manager::GeometryPointer* geoPtr, uint32_t nodeId, uint32_t boneId,
                                                 uint32_t* rotVec, uint32_t* posVec);
extern int DldSysUndefSymbol;
void set_param_double_spring_interp_common(float a, float b, float c, float d, float* params);
struct DoubleSpringInterpCntrl3D;
inline void constructor_double_spring_interp_cntrl3D(float threshold, float param2, DoubleSpringInterpCntrl3D& ctrl);
}

namespace manager {
inline int get_blend_sub_camera_lws_animation(uint8_t* out, int32_t probeA, int32_t probeB, int32_t probeTarget);
}

extern "C" inline void doit_double_spring_interp_cntrl3D(std::uint8_t* ctxRaw, std::uint8_t* valVecRaw, int mode,
                                                         float springK);

inline int get_cur_using_lws_anime_mode_base_class(int gameCamObj);

inline void copy_mode_common_camera_data(int32_t* dst, const int32_t* src);

namespace gamecore {

// Exact port of CAM_init_aim_angle_rot (RETAIL GAMECORE 0x401E0E08)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C2308 -- pitch limits 0x3FBDE44C -> 0x3FBDE44E
// UPGRADED: mods -- CAM_init_aim_angle_rot is hookable
inline void CAM_init_aim_angle_rot(int32_t* work, int32_t modeParam) {
    AOM_MOD_HOOK(CAM_init_aim_angle_rot, work, modeParam);
    uint32_t* words = reinterpret_cast<uint32_t*>(work);
    words[3] = 0xbf800000;  // -1.0f
    words[5] = 0x3fbde44e;
    words[6] = 0xbfbde44e;
    words[7] = 1;
    words[4] = 1;
    *words = 0;
    words[1] = 0;
    words[2] = 0;
    words[8] = 0;
    auto* const rot = reinterpret_cast<AimAngleRot*>(work);
    ::manager::GAMEUTIL_constructor_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(&rot->interp));
    ::manager::GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(reinterpret_cast<int32_t*>(&rot->interp), 1);
    *words = static_cast<uint32_t>(modeParam);

    CAM_reset_aim_angle_rot(reinterpret_cast<char*>(work));
}

// Exact port of initCameraAimControl (PREVIEW GAMECORE 0x401CE538)
// Name invented: not in the binary
// UPGRADED: mods -- initCameraAimControl is hookable
inline void initCameraAimControl(uint32_t* ctrlWords) {
    AOM_MOD_HOOK(initCameraAimControl, ctrlWords);
    auto* const ctrl = reinterpret_cast<BossInterestCameraModeCtrl*>(ctrlWords);
    auto* const track = reinterpret_cast<CameraAimTrackWork*>(ctrl->rec90);
    ctrl->modeParam = 0;
    ctrl->targetAcquired = 0;
    ctrl->targetPosX = reinterpret_cast<const uint32_t*>(::ZeroPoint)[0];
    ctrl->targetPosY = reinterpret_cast<const uint32_t*>(::ZeroPoint)[1];
    ctrl->targetPosZ = reinterpret_cast<const uint32_t*>(::ZeroPoint)[2];
    ctrl->targetPosW = reinterpret_cast<const uint32_t*>(::ZeroPoint)[3];
    ::manager::constructor_double_spring_interp_cntrl3D(
        0x1.0624dcp-10f, 1.0f, *reinterpret_cast<::manager::DoubleSpringInterpCntrl3D*>(ctrl->interestSpring));
    ctrl->aimDirValid = 0;
    ctrl->aimDir[0] = ZeroVector[0];
    ctrl->aimDir[1] = ZeroVector[1];
    ctrl->aimDir[2] = ZeroVector[2];
    ctrl->aimDir[3] = ZeroVector[3];
    CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot00), 0);
    CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot44), 1);
    track->aimRegionHeld = 0;
    track->regionHoldTime = 0.0f;
}

// Exact port of initCameraAimControlSmall (PREVIEW GAMECORE 0x401CE428)
// Name invented: not in the binary
// UPGRADED: mods -- initCameraAimControlSmall is hookable
// Initializes a smaller camera aim control structure (0x2e uint32 = 184 bytes).
// Structure has aim angle rot at +1 and +0x12, zero-fills several fields,
// and copies identity direction from uRam00033070-uRam0003307c.
inline void initCameraAimControlSmall(uint32_t* ctrlWords) {
    AOM_MOD_HOOK(initCameraAimControlSmall, ctrlWords);
    auto* const ctrl = reinterpret_cast<InterestCameraModeCtrl*>(ctrlWords);
    auto* const track = reinterpret_cast<CameraAimTrackWork*>(ctrl->rec04);
    ctrl->modeParam = 0;
    CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot00), 0);
    CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot44), 1);
    ctrl->regionReached = 0;
    ctrl->regionHoldTime = 0.0f;
    ctrl->resetState = kInterestDirResetIdle;
    ctrl->resetAxes = 0;
    reinterpret_cast<uint32_t*>(ctrl->targetDir)[0] = reinterpret_cast<const uint32_t*>(ZUnitVector)[0];
    reinterpret_cast<uint32_t*>(ctrl->targetDir)[1] = reinterpret_cast<const uint32_t*>(ZUnitVector)[1];
    reinterpret_cast<uint32_t*>(ctrl->targetDir)[2] = reinterpret_cast<const uint32_t*>(ZUnitVector)[2];
    reinterpret_cast<uint32_t*>(ctrl->targetDir)[3] = reinterpret_cast<const uint32_t*>(ZUnitVector)[3];
    ctrl->targetYaw = 0.0f;
    ctrl->targetPitch = 0.0f;
}

// Exact port of initAimControlWithSpring (PREVIEW GAMECORE 0x401CE4A0)
// Name invented: not in the binary
// UPGRADED: mods -- initAimControlWithSpring is hookable
// Initializes a camera aim control structure with spring filters.
// Same base layout as initCameraAimControlSmall but includes spring filter initialization
// at offset +0x24 with spring constant 0x38d1b717.
inline void initAimControlWithSpring(uint32_t* ctrlWords) {
    AOM_MOD_HOOK(initAimControlWithSpring, ctrlWords);
    auto* const ctrl = reinterpret_cast<LookAroundCameraModeCtrl*>(ctrlWords);
    auto* const track = reinterpret_cast<CameraAimTrackWork*>(ctrl->rec04);
    ctrl->modeParam = 0;
    CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot00), 0);
    CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot44), 1);
    ctrl->regionReached = 0;
    ctrl->regionHoldTime = 0.0f;
    ::manager::constructor_double_spring_interp_cntrl3D(0x1.a36e2ep-14f, ctrl->regionHoldTime, ctrl->springA0);
    ::manager::set_rot_radi_value_flag_double_spring_interp_cntrl3D(ctrl->springA0, 1, 0, 0);
    ctrl->lookAroundTarget[0] = ZeroVector[0];
    ctrl->lookAroundTarget[1] = ZeroVector[1];
    ctrl->lookAroundTarget[2] = ZeroVector[2];
    ctrl->lookAroundTarget[3] = ZeroVector[3];
}

// Exact port of initCameraAimControlStruct (RETAIL GAMECORE 0x401EC630)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE5D8 -- retail also clears the word at +0x128
// UPGRADED: mods -- initCameraAimControlStruct is hookable
inline void initCameraAimControlStruct(uint32_t* ctrlWords, int32_t clearModeParam) {
    AOM_MOD_HOOK(initCameraAimControlStruct, ctrlWords, clearModeParam);
    auto* const ctrl = reinterpret_cast<ObjectInterestCameraModeCtrl*>(ctrlWords);
    auto* const track = reinterpret_cast<CameraAimTrackWork*>(ctrl->rec90);
    if (clearModeParam == 1) {
        ctrl->modeParam = 0;
    }
    ctrl->targetAcquired = 0;
    ctrl->targetPosX = reinterpret_cast<const uint32_t*>(::ZeroPoint)[0];
    ctrl->targetPosY = reinterpret_cast<const uint32_t*>(::ZeroPoint)[1];
    ctrl->targetPosZ = reinterpret_cast<const uint32_t*>(::ZeroPoint)[2];
    ctrl->targetPosW = reinterpret_cast<const uint32_t*>(::ZeroPoint)[3];
    ::manager::constructor_double_spring_interp_cntrl3D(
        0x1.0624dcp-10f, 1.0f, *reinterpret_cast<::manager::DoubleSpringInterpCntrl3D*>(ctrl->interestSpring));
    ctrl->aimDirValid = 0;
    ctrl->aimDirX = static_cast<uint32_t>(ZeroVector[0]);
    ctrl->aimDirY = static_cast<uint32_t>(ZeroVector[1]);
    ctrl->aimDirZ = ZeroVector[2];
    ctrl->aimDirW = ZeroVector[3];
    CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot00), 0);
    CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot44), 1);
    ctrl->regionReached = 0;
    ctrl->regionHoldTime = 0.0f;
    ctrl->interestObject = 0;
    ctrl->objectInterestTarget = 0;
    ctrl->objectInterestBegun = 0;
}

struct YawPitchCntrl;
inline void constructYawPitchCntrl(YawPitchCntrl& ypc);

// Exact port of resetCameraControlSections (PREVIEW GAMECORE 0x401CE3D0)
// Name invented: not in the binary
// UPGRADED: mods -- resetCameraControlSections is hookable
//   The five jals at 0x401CE3F0/3FC/408/448/454 are all one symbol:
//   R_MIPS_26 name=CAM_init_aim_angle_rot sym.addr=0x000c2308 sym.sect=1 -> 0x401C2308.
inline void resetCameraControlSections(::gamecore::NormalCameraModeCtrl* modeCtrl, int32_t clearModeParam) {
    AOM_MOD_HOOK(resetCameraControlSections, modeCtrl, clearModeParam);
    if (clearModeParam == 1) {
        modeCtrl->modeParam = 0;
    }
    CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->aimRot04), 0);
    CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->aimRot48), 1);
    CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->aimRot8C), 1);
    modeCtrl->avoidRotState = 0;
}

// Exact port of initYawPitchCntrl (PREVIEW GAMECORE 0x401CE688)
// Name invented: not in the binary
// UPGRADED: mods -- initYawPitchCntrl is hookable
//     sw zero, 0(a0)     ; param[0] = 0
//     addiu a0, a0, 4    ; a0 = &param[1]
//     j constructor_nico_yaw_pitch_cntrl   (tail call)
inline void initYawPitchCntrl(int32_t* param) {
    AOM_MOD_HOOK(initYawPitchCntrl, param);
    auto* const ctrl = reinterpret_cast<FreeCameraModeCtrl*>(param);
    ctrl->modeParam = 0;                       // sw zero,0(a0)
    constructYawPitchCntrl(ctrl->yawPitch04);  // j 0x4010be70, a0 + 4
}
// ===========================================================================================

// Exact port of updateCameraAimSpring (RETAIL GAMECORE 0x401D8A78)
// Name invented: not in the binary
// UPGRADED: mods -- updateCameraAimSpring is hookable
inline void updateCameraAimSpring(void* finalUpdate, ::gamecore::CameraControlBlock* controlBlock, void* gameCam,
                                  uint32_t unread /* a3: set by the caller, never read -- see banner */,
                                  float deltaTime) {
    AOM_MOD_HOOK(updateCameraAimSpring, finalUpdate, controlBlock, gameCam, unread, deltaTime);
    // ---- stack frame (208 bytes).  Only the lanes the binary uses are modelled. ----
    alignas(16) float springTarget[4];  // sp+0x00, memset to 0 at 0x401D8AB8
    alignas(16) float axisY[4];         // sp+0x10
    alignas(16) float rotated[4];       // sp+0x20 (also the VU0 scratch at 0x401D8CA8)
    alignas(16) float rotMat[16];       // sp+0x30 .. sp+0x6F, a 4x4 matrix
    float yaw;                          // sp+0x70  -- written by the callee at 0x401D8C3C
    float pitch;                        // sp+0x74  -- ditto; deliberately not pre-zeroed

    // 0x401D8A94..0x401D8ABC: memset(sp, 0, 16), with f20 = f12 staged in the delay slot.
    std::memset(springTarget, 0, sizeof(springTarget));
    const float f20 = deltaTime;

    // 0x401D8AC4: a0 = gameCam.  s0 is zeroed in the delay slot, so the spring MODE stays 0
    // unless the LWS-anime mode object exists AND its +0x98 word is non-zero.
    const int lwsObj =
        ::get_cur_using_lws_anime_mode_base_class(static_cast<int>(reinterpret_cast<uintptr_t>(gameCam)));

    int32_t mode = 0;   // 0x401D8AC8 daddu s0,zero
    if (lwsObj != 0) {  // 0x401D8ACC beq v0,zero
        const uint8_t* const lws = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(lwsObj));
        mode = reinterpret_cast<const ::gamecore::LwsAnimeModeBase*>(lws)->noInterp;
        if (mode == 0) {
            // 0x3C8EFA35 built by `lui at,0x3c8e / ori at,at,0xfa35` at 0x401D8AF8, 0x401D8B2C,
            // 0x401D8B60 and 0x401D8B90 -- the same word four times.  0.017453292f round-trips
            // to that pattern exactly (verified), i.e. degrees -> radians.
            const float kDegToRad = 0.017453292f;

            // ---- lane 0, from controlBlock[+0x0C].  The two arms use DIFFERENT limit fields AND
            // opposite signs; that asymmetry is in the binary, not a transcription slip. ----
            const float x = controlBlock->yawInput;  // 0x401D8AE0
            if (0.0f < x) {                          // 0x401D8AE8 c.olt.s f0,f2
                springTarget[0] =                    // 0x401D8B10 swc1 f0,0(sp)
                    x * (reinterpret_cast<const ::gamecore::LwsAnimeModeBase*>(lws)->aimYawLimitPos * kDegToRad);
            } else if (x < 0.0f) {  // 0x401D8B18 c.olt.s f2,f0
                springTarget[0] =   // 0x401D8B40 swc1 f1,0(sp)
                    -x * (reinterpret_cast<const ::gamecore::LwsAnimeModeBase*>(lws)->aimYawLimitNeg * kDegToRad);
            }
            // ---- lane 1, from controlBlock[+0x10].  0x401D8B20 is the delay slot of a bc1fL, so the
            // load is duplicated at 0x401D8B44 for the fall-through; one host read covers both.
            const float y = controlBlock->pitchInput;  // 0x401D8B44
            if (0.0f < y) {                            // 0x401D8B4C
                springTarget[1] =                      // 0x401D8B78 swc1 f1,4(sp)
                    -y * (reinterpret_cast<const ::gamecore::LwsAnimeModeBase*>(lws)->aimPitchLimitUp * kDegToRad);
            } else if (y < 0.0f) {  // 0x401D8B80
                springTarget[1] =   // 0x401D8BA4 swc1 f0,4(sp)
                    y * (reinterpret_cast<const ::gamecore::LwsAnimeModeBase*>(lws)->aimPitchLimitDown * kDegToRad);
            }
            // Lanes 2 and 3 are never written: they keep the memset's zeros.
        }
    }

    // 0x401D8BB0/0x401D8BB4/0x401D8BB8: (a0 = finalUpdate+0x10, a1 = sp+0, a2 = mode, f12 = f20).
    ::doit_double_spring_interp_cntrl3D(
        reinterpret_cast<std::uint8_t*>(&static_cast<::gamecore::CameraFinalUpdateWork*>(finalUpdate)->aimSpring),
        reinterpret_cast<std::uint8_t*>(springTarget), static_cast<int>(mode), f20);

    const float* const springOut = static_cast<::gamecore::CameraFinalUpdateWork*>(finalUpdate)->aimSpring.value;
    if (::manager::GAMEUTIL_is_nearly_equal_zero3D(0.0001f, springOut) != 0)
        return;

    float* const dir = &controlBlock->camData[3].direction[0];  // s2, 0x401D8BE0
    float* const posB = &controlBlock->camData[3].position[0];  // s1, 0x401D8C04

    if (CAM_get_camera_space_axisXY(nullptr, axisY, dir, 0.0f) != 1)
        return;

    // 0x401D8C08..0x401D8C18: (a0 = sp+0x30, a1 = sp+0x10, a2 = 1, f12 = springOut[0]).
    ::manager::iosRotMatrixAxis(rotMat, axisY, 1, springOut[0]);

    ::kernel::iosApplyRotMatrix(reinterpret_cast<::kernel::Mat4&>(rotated),
                                reinterpret_cast<const ::kernel::Mat4&>(rotMat),
                                *reinterpret_cast<const ::kernel::Mat4*>(dir));

    // 0x401D8C38..0x401D8C44: (a0 = sp+0x70, a1 = sp+0x74, a2 = sp+0x20); status compared with
    // s3, which 0x401D8BF8 set from the axisXY call and 0x401D8BFC/0x401D8C00 proved to be 1.
    if (::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch, rotated) != 1)
        return;

    controlBlock->camData[3].yaw = yaw;  // 0x401D8C5C swc1 f0,48(s1)

    const float newPitch = ::manager::GAMEUTIL_increase_pitch(pitch, springOut[1], 1.4835298f, -1.4835298f, nullptr, 0);
    controlBlock->camData[3].pitch = newPitch;  // 0x401D8C84 swc1 f0,52(s1)

    // 0x401D8C80..0x401D8C90: (a0 = dir, f12 = controlBlock[+0x150], f13 = the value just stored).
    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(dir), controlBlock->camData[3].yaw,
                                                   newPitch);

    const float scale = controlBlock->camData[3].distance;
    rotated[0] = dir[0] * scale;
    rotated[1] = dir[1] * scale;
    rotated[2] = dir[2] * scale;
    rotated[3] = dir[3];
    float* const lookAt = &controlBlock->camData[3].lookAt[0];  // 0x401D8CAC addiu v0,s4,304
    lookAt[0] = posB[0] + rotated[0];
    lookAt[1] = posB[1] + rotated[1];
    lookAt[2] = posB[2] + rotated[2];
    lookAt[3] = posB[3];
}

// Exact port of refreshCameraTargetGeometry (RETAIL GAMECORE 0x401D8D58)
// Name invented: not in the binary
// UPGRADED: mods -- refreshCameraTargetGeometry is hookable
inline void refreshCameraTargetGeometry(void* finalUpdate, ::gamecore::CameraControlBlock* controlBlock, void* gameCam,
                                        uint32_t unread /* a3: set by the caller, never read -- see banner */) {
    AOM_MOD_HOOK(refreshCameraTargetGeometry, finalUpdate, controlBlock, gameCam, unread);
    int32_t* const animSlot = &static_cast<::gamecore::CameraFinalUpdateWork*>(finalUpdate)->lwsSlot;  // s1

    // 0x401D8DA8 / 0x401D8DB8 / 0x401D8D98 form the cells; their addresses leave here as 4-byte words.
    std::uint8_t* const g_geomBuf1 =
        reinterpret_cast<std::uint8_t*>(std::uintptr_t{cell::gamecore::cameraTargetGeomBuf1});
    std::uint8_t* const g_geomBuf2 =
        reinterpret_cast<std::uint8_t*>(std::uintptr_t{cell::gamecore::cameraTargetGeomBuf2});
    std::uint8_t* const g_quatBuffer =
        reinterpret_cast<std::uint8_t*>(std::uintptr_t{cell::gamecore::cameraTargetQuatBuf});

    // 0x401D8D6C/0x401D8D80: CAM_get_target_obj(controlBlock + 0x23C).  ::global scope by design --
    // the same spelling and the same reasoning as doit_camera_final_update's use below.
    const int32_t targetObj =
        static_cast<int32_t>(::CAM_get_target_obj(reinterpret_cast<char*>(&controlBlock->camTarget)));
    // 0x401D8D88: GetLayoutClass(v0).  4-byte PS2 handle in and out.
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));
    const ::manager::LayoutClass* const layoutPtr = layout;
    // 0x401D8D94 `lw a0,308(v0)` / 0x401D8DA4 `lq v0,0(a0)` / 0x401D8DB4 `sq v0,0(v1)`:
    // one quadword from *(layout+0x134) into the quaternion cell (retail 0x4022E310).
    const void* const xform =
        ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(static_cast<const int32_t>(layoutPtr->posPtr.addr)));
    std::memcpy(g_quatBuffer, xform, 16);

    ::manager::SetGeometryPointerGlobalStatePointer(
        reinterpret_cast<::manager::GeometryPointer*>(g_geomBuf1),
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_geomBuf2)),
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_quatBuffer)),
        const_cast<uint32_t*>(reinterpret_cast<const uint32_t*>(::IdentityQuaternion)),
        const_cast<uint32_t*>(reinterpret_cast<const uint32_t*>(::ZeroPoint)));

    if (::is_base_mode_manager_update_game_camera_param_manager(
            reinterpret_cast<const int32_t*>(&reinterpret_cast<::gamecore::GameCamera*>(gameCam)->paramManager)) != 1)
        return;

    const ::gamecore::SCameraModeCommonParam* const work = controlBlock->commonParam.get();
    const int32_t slotAddr = work->lwsAnimRefSlot;
    const uint32_t* const slot =
        reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(slotAddr)));
    const uint32_t packed = *slot;
    const uint32_t off = packed & ::kernel::ps2mem::kBackRefOffsetMask;  // 0x401D8DE0..0x401D8DF0
    int32_t base = 0;                                                    // 0x401D8E08 daddu a0,zero,zero
    if (off != 0)                                                        // 0x401D8DF4 beq v0,zero
        base = *reinterpret_cast<const int32_t*>(                        // 0x401D8DF8/0x401D8E00
            reinterpret_cast<const uint8_t*>(slot) - off);

    int32_t geomData = 0;  // 0x401D8E40 daddu s0,zero,zero
    // 0x401D8E10/0x401D8E14 `lui v0,0x4003 / lw v1,20628(v0)` is reloc-NAMED DldSysUndefSymbol
    // (sym.addr 0x00035094, the +0x30-stale form of retail KERNEL 0x40035064).  The WORD AT that
    // cell is the null sentinel; DldSysUndefSymbol is this tree's canonical host storage for it.
    if (base != 0 && base != ::manager::DldSysUndefSymbol) {  // 0x401D8E0C / 0x401D8E18
        const ::kernel::SheetHeader* const b =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(base));
        const int32_t info = static_cast<int32_t>(b->type.addr);  // 0x401D8E20
        const int32_t table = static_cast<int32_t>(b->dataAdrs);  // 0x401D8E28
        const int32_t stride = static_cast<int32_t>(              // 0x401D8E2C
            reinterpret_cast<const ::kernel::SheetType*>(static_cast<uintptr_t>(static_cast<uint32_t>(info)))
                ->recordSize);
        const int32_t index = static_cast<int32_t>((packed >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                   ::kernel::ps2mem::kBackRefIndexMask);  // 0x401D8E1C/0x401D8E24
        geomData = table + index * stride;                                                // 0x401D8E30/0x401D8E38
    }

    // 0x401D8E44..0x401D8E50: nothing to do while the resolved resource is the one already bound.
    if (::manager::is_same_camera_lws_animation(*animSlot, geomData) != 0)
        return;
    // 0x401D8E58/0x401D8E5C: a0 is re-loaded from *(finalUpdate), not reused from the call above.
    ::manager::end_camera_lws_animation(*animSlot);
    *animSlot = ::manager::boot_camera_lws_animation(
        0.0f, geomData, static_cast<int32_t>(reinterpret_cast<uintptr_t>(g_geomBuf1)), 0, 0, 0);
}

inline int CAM_get_new_look_at_posi_from_camera_posi_and_rotXY(float* outPos, float rotX, float rotY, float distance,
                                                               int flag, const float* copySrc, const float* inPos,
                                                               const float* directionVec);

inline int32_t camera_collision_check_with_keep(void* finder, int32_t* camTarget, void* startPos, void* endPos,
                                                void* cameraman, int32_t keepMode);
inline void update_by_cam_and_look_at_posi_mode_common_camera_data(::gamecore::CameraData* param);

inline int CAM_get_camera_space_axisXY(void* outAxisX, void* outAxisY, const void* basisIn, float angle);
// Exact port of doit_camera_final_update (RETAIL GAMECORE 0x401D87C0)
// UPGRADED: mods -- doit_camera_final_update is hookable
inline void doit_camera_final_update(void* finalUpdate, ::gamecore::CameraControlBlock* controlBlock, void* gameCam,
                                     uint32_t cameraman, float deltaTime) {
    AOM_MOD_HOOK(doit_camera_final_update, finalUpdate, controlBlock, gameCam, cameraman, deltaTime);
    alignas(16) uint8_t blendWork[0x90];                               // sp+0x00
    float* const lane20 = reinterpret_cast<float*>(blendWork + 0x20);  // sp+0x20 -> +0x1880
    float* const lane40 = reinterpret_cast<float*>(blendWork + 0x40);  // sp+0x40 -> +0x1890
    float* const lane70 = reinterpret_cast<float*>(blendWork + 0x70);  // sp+0x70 -> +0x18B0
    alignas(16) float axisX[4];                                        // sp+0x90  (s7)
    alignas(16) float axisY[4];                                        // sp+0xA0  (s8)
    alignas(16) float keepPos[4];                                      // sp+0xB0  (s5)
    alignas(16) float vuScratch[4];                                    // sp+0xC0
    alignas(16) float collOut[12];                                     // sp+0xD0..0xFF (keep finder writes 0x28)

    float* const posA = &controlBlock->camData[2].position[0];  // 0x401D87DC -> sp+0x100
    float* const posB = &controlBlock->camData[3].position[0];  // s3
    float* const lookAt = &controlBlock->camData[3].lookAt[0];  // s4  (0x401D8878)
    float* const dir = &controlBlock->camData[3].direction[0];  // s0  (0x401D88AC)

    // 0x401D8810: a0 = gameCam alone; v0 -> s4 in the 0x401D8824 delay slot.
    const int lwsObj =
        ::get_cur_using_lws_anime_mode_base_class(static_cast<int>(reinterpret_cast<uintptr_t>(gameCam)));

    // 0x401D8818/0x401D8820: a0 = posB, a1 = sp+0x100 (the posA staged in the delay slot).
    ::copy_mode_common_camera_data(reinterpret_cast<int32_t*>(posB), reinterpret_cast<const int32_t*>(posA));

    // 0x401D8828/0x401D8834: controlBlock[+0x1C4] = controlBlock[+0x1C0].
    controlBlock->roll = controlBlock->rollSpring.value;

    updateCameraAimSpring(finalUpdate, controlBlock, gameCam, cameraman, deltaTime);  // 0x401D8840, f12 = deltaTime
    refreshCameraTargetGeometry(finalUpdate, controlBlock, gameCam, cameraman);       // 0x401D8854

    // 0x401D885C..0x401D8870: the refinement runs unless (s4 != 0 && s4[+0x9C] != 0).
    const uint8_t* const lwsPtr = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(lwsObj));
    if (!(lwsObj != 0 && reinterpret_cast<const ::gamecore::LwsAnimeModeBase*>(lwsPtr)->keepTarget != 0)) {
        // 0x401D8874: a0 = controlBlock+0x23C.   0x401D8878: s4 = controlBlock+0x130.
        const int targetObj = static_cast<int>(::CAM_get_target_obj(reinterpret_cast<char*>(&controlBlock->camTarget)));
        // 0x401D887C: GetLayoutClass(v0).  4-byte PS2 handle in and out.
        ::manager::LayoutClass* const layout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));
        const ::manager::LayoutClass* const layoutPtr = layout;
        // 0x401D8888 `lw a2,308(v0)` -- a 4-byte PS2 field, not a host pointer.
        const int32_t blendArg = static_cast<const int32_t>(layoutPtr->posPtr.addr);

        if (::manager::get_blend_sub_camera_lws_animation(
                blendWork, static_cast<int32_t>(reinterpret_cast<uintptr_t>(posB)), blendArg,
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(lookAt))) == 1) {
            int recheck = 1;  // 0x401D88C4 `addiu s1,zero,1`, the delay slot of the call below

            // 0x401D88B0/0x401D88C0: f12 = controlBlock[+0x1C0].
            CAM_get_camera_space_axisXY(axisX, axisY, dir, controlBlock->rollSpring.value);

            // 0x401D88E4: (sp+0xB0, posB, sp+0x40, 1, sp+0x90, sp+0xA0, controlBlock+0x140).
            // Lane +0x40 is the OFFSET INPUT here, already filled by the blend call.
            if (::manager::GAMEUTIL_get_offset_position_by_option_space(keepPos, posB, lane40, 1, axisX, axisY, dir) ==
                1) {
                // 0x401D8908: (sp+0xD0, controlBlock, posB, sp+0xB0, cameraman, 0).
                const int keep = camera_collision_check_with_keep(
                    collOut, reinterpret_cast<int32_t*>(controlBlock), posB, keepPos,
                    ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cameraman)), 0);

                // 0x401D8910..0x401D891C: sq (keep == 1 ? sp+0xD0 : sp+0xB0) -> posB.
                const float* const src = (keep == 1) ? collOut : keepPos;
                posB[0] = src[0];
                posB[1] = src[1];
                posB[2] = src[2];
                posB[3] = src[3];

                const float scale = controlBlock->camData[3].distance;
                vuScratch[0] = dir[0] * scale;
                vuScratch[1] = dir[1] * scale;
                vuScratch[2] = dir[2] * scale;
                vuScratch[3] = dir[3];
                lookAt[0] = posB[0] + vuScratch[0];
                lookAt[1] = posB[1] + vuScratch[1];
                lookAt[2] = posB[2] + vuScratch[2];
                lookAt[3] = posB[3];
            }

            const int look = CAM_get_new_look_at_posi_from_camera_posi_and_rotXY(
                lookAt, lane20[0], lane20[1], controlBlock->camData[3].distance, 1, lookAt, posB, dir);

            // 0x401D8974 `bne v0,v1` with v1 = 1.  NOTE: when this branch IS taken, `recheck`
            // still holds the 1 from 0x401D88C4 (s1 is callee-saved and untouched since), so the
            // block below is entered on BOTH paths -- only the reassignment is conditional.
            if (look == 1) {
                update_by_cam_and_look_at_posi_mode_common_camera_data(&controlBlock->camData[3]);  // 0x401D897C
                // 0x401D8990/0x401D8998: recheck takes this call's RETURN value.
                recheck = CAM_get_camera_space_axisXY(axisX, axisY, dir, controlBlock->rollSpring.value);
            }

            bool restore = true;  // the 0x401D8A20 copy_mode_common_camera_data arm
            if (recheck == 1) {   // 0x401D89A0 `bne s1,s5` with s5 = 1
                // 0x401D89C0: (controlBlock+0x130, controlBlock+0x130, sp+0x70, 1, sp+0x90, sp+0xA0,
                // controlBlock+0x140).  Lane +0x70 is again the offset INPUT.
                if (::manager::GAMEUTIL_get_offset_position_by_option_space(lookAt, lookAt, lane70, 1, axisX, axisY,
                                                                            dir) == 1) {                // 0x401D89C8
                    update_by_cam_and_look_at_posi_mode_common_camera_data(&controlBlock->camData[3]);  // 0x401D89D0
                    // 0x401D89D8: a0 = s0 = controlBlock+0x140; v0 -> s1.
                    recheck = ::manager::GAMEUTIL_is_yaw_pitch_get_direction(dir);
                }
                if (recheck == 1) {  // 0x401D89E4 `bne s1,s5`
                    // 0x401D89F8: f12 = 40(sp) = lane20[2], f13 = 0x38D1B717.
                    if (::manager::GAMEUTIL_is_nearly_equal_zero(lane20[2], 0.0001f) == 0) {
                        // 0x401D8A08..0x401D8A18: controlBlock[+0x1C4] += lane20[2].
                        controlBlock->roll += lane20[2];
                    }
                    // Both arms reach the tail WITHOUT the restore copy.
                    restore = false;
                }
            }
            if (restore) {
                // 0x401D8A20: a0 = posB, a1 = lw 256(sp) = posA.
                ::copy_mode_common_camera_data(reinterpret_cast<int32_t*>(posB),
                                               reinterpret_cast<const int32_t*>(posA));
            }
        }
    }

    // 0x401D8A28..0x401D8A40: three `lq`/`sq` pairs publish the work-struct lanes.
    float* const out1880 = &controlBlock->unused_1880[0];
    float* const out1890 = &controlBlock->unused_1890[0];
    float* const out18b0 = &controlBlock->unused_18B0[0];
    for (int i = 0; i < 4; ++i) {
        out1880[i] = lane20[i];
        out1890[i] = lane40[i];
        out18b0[i] = lane70[i];
    }
}

// Debug camera globals (retail-only at 0x4022e338, 0x4022e33c)
extern float g_debugCameraMoveDiffX;
extern float g_debugCameraMoveDiffY;

// Exact port of constructor_camera_final_update (RETAIL GAMECORE 0x401D8CF0)
// UPGRADED: mods -- constructor_camera_final_update is hookable
inline void constructor_camera_final_update(int32_t* work) {
    AOM_MOD_HOOK(constructor_camera_final_update, work);
    work[0] = -1;
    uint8_t* const spring =
        reinterpret_cast<uint8_t*>(&reinterpret_cast<::gamecore::CameraFinalUpdateWork*>(work)->aimSpring);
    ::manager::DoubleSpringInterpCntrl3D* const springObj =
        reinterpret_cast<::manager::DoubleSpringInterpCntrl3D*>(spring);
    ::manager::constructor_double_spring_interp_cntrl3D(9.999999747e-05f, 0.0f, *springObj);
    ::manager::set_param_double_spring_interp_common(6.0f, -1.0f, 3.0f, -1.0f, reinterpret_cast<float*>(spring));
}

// Exact port of CAM_copy_camera_base_data (RETAIL GAMECORE 0x401E0D18)
// UPGRADED: mods -- CAM_copy_camera_base_data is hookable
inline void CAM_copy_camera_base_data(void* dest, const void* src) {
    AOM_MOD_HOOK(CAM_copy_camera_base_data, dest, src);
    // Copy 6 x 8-byte chunks (48 bytes total)
    const uint64_t* src64 = reinterpret_cast<const uint64_t*>(src);
    uint64_t* dest64 = reinterpret_cast<uint64_t*>(dest);

    dest64[0] = src64[0];  // bytes 0-7
    dest64[1] = src64[1];  // bytes 8-15
    dest64[2] = src64[2];  // bytes 16-23
    dest64[3] = src64[3];  // bytes 24-31
    dest64[4] = src64[4];  // bytes 32-39
    dest64[5] = src64[5];  // bytes 40-47
}
}  // namespace gamecore

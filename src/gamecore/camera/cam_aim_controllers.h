#pragma once
#include "game_camera_struct.h"
#include "camera_decls.h"
#include "cameraman_struct.h"
#include <cstring>  // std::memcpy -- the two `lq`/`sq` quad moves in cameraCollisionCheckWrapper
#include "camera_control_block_struct.h"

int getAimTargetObjectPos(void* dest16, const char* aimWork);

namespace gamecore {

// Exact port of CAM_reset_mode_ratio_follow_rot (RETAIL GAMECORE 0x401E1ED0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C3278 -- retail game-camera sub-controller links (-0x10)
// UPGRADED: mods -- CAM_reset_mode_ratio_follow_rot is hookable
inline void CAM_reset_mode_ratio_follow_rot(::gamecore::CameraFollowRot* cameraman, int32_t mode, uint8_t* modeParams) {
    AOM_MOD_HOOK(CAM_reset_mode_ratio_follow_rot, cameraman, mode, modeParams);
    float targetRatio = 0.0f;   // f21 init
    float currentRatio = 1.0f;  // f20 init

    uint32_t idx = static_cast<uint32_t>(mode - 2);
    if (idx < 5u) {
        static const int32_t offsets[5] = {static_cast<int32_t>(offsetof(::gamecore::GameCamera, ctrl2D20)),
                                           static_cast<int32_t>(offsetof(::gamecore::GameCamera, ctrl2DE0)),
                                           static_cast<int32_t>(offsetof(::gamecore::GameCamera, ctrl2ED0)),
                                           static_cast<int32_t>(offsetof(::gamecore::GameCamera, ctrl2FF0)),
                                           static_cast<int32_t>(offsetof(::gamecore::GameCamera, ctrl3120))};
        // `lw v0,<off>(a2)` loads a POINTER out of modeParams, then reads +0x0C / +0x08 from it.
        uint8_t* slot = ::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<std::uint32_t>(*reinterpret_cast<const std::uint32_t*>(modeParams + offsets[idx])));
        currentRatio = *reinterpret_cast<float*>(slot + 0x0c);
        targetRatio = *reinterpret_cast<float*>(slot + 0x08);
    }

    const float minRatio = 0.099999994f;  // 0x3DCCCCCC
    if (currentRatio < minRatio) {
        currentRatio = minRatio;
    }

    ::manager::GAMEUTIL_reset_interp_ratio_cntrl(reinterpret_cast<int32_t*>(cameraman->modeRatio));     // 0x401c3308
    ::manager::GAMEUTIL_set_param_interp_ratio_cntrl(cameraman->modeRatio, targetRatio, currentRatio);  // 0x401c332c
}

inline int64_t camera_collision_check_direct(void* resultOut, void* rayStart, void* rayEnd, void* cameraman,
                                             bool useMoveGroup, bool useDescendExcept, std::uint32_t exceptionObj,
                                             bool addTarget);

// Exact port of cameraCollisionCheckWrapper (PREVIEW GAMECORE 0x401D0040)
// Name invented: not in the binary
// UPGRADED: mods -- cameraCollisionCheckWrapper is hookable
inline int cameraCollisionCheckWrapper(void* resultOut, void* basePos, void* endPos, void* cameraman,
                                       void* exceptionObj) {
    AOM_MOD_HOOK(cameraCollisionCheckWrapper, resultOut, basePos, endPos, cameraman, exceptionObj);
    alignas(16) uint8_t firstOut[80];  // sp+0..sp+79
    alignas(16) uint8_t rayStart[16];  // sp+80..sp+95

    // 0x401D0080
    const int64_t firstStatus = camera_collision_check_direct(
        firstOut, basePos, endPos, cameraman, true, true,
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(exceptionObj)), false);

    if (firstStatus == 1) {
        std::memcpy(rayStart, firstOut + 64, 16);  // 0x401D00B4 `lq v0,64(sp)`
    } else {
        std::memcpy(rayStart, endPos, 16);  // 0x401D00B8 `lq v0,0(s4)`
    }  // 0x401D00C0 `sq v0,80(sp)`

    // 0x401D00BC -- v0 is untouched from here to `jr ra`, so this is the return value.
    return static_cast<int>(camera_collision_check_direct(
        resultOut, rayStart, basePos, cameraman, true, true,
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(exceptionObj)), false));
}

// Exact port of initCameraAimControllerDefaults (RETAIL GAMECORE 0x401ECF38)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CEE10 -- retail also clears the word at +0x128
// UPGRADED: mods -- initCameraAimControllerDefaults is hookable
inline void initCameraAimControllerDefaults(void* controlBlock, ::gamecore::ObjectInterestCameraModeCtrl* modeCtrl) {
    AOM_MOD_HOOK(initCameraAimControllerDefaults, controlBlock, modeCtrl);
    modeCtrl->targetAcquired = 0;
    modeCtrl->targetPosX = reinterpret_cast<const uint32_t*>(::ZeroPoint)[0];
    modeCtrl->targetPosY = reinterpret_cast<const uint32_t*>(::ZeroPoint)[1];
    modeCtrl->targetPosZ = reinterpret_cast<const uint32_t*>(::ZeroPoint)[2];
    modeCtrl->targetPosW = reinterpret_cast<const uint32_t*>(::ZeroPoint)[3];
    ::manager::constructor_double_spring_interp_cntrl3D(
        0x1.0624dcp-10f, 1.0f, *reinterpret_cast<::manager::DoubleSpringInterpCntrl3D*>(modeCtrl->interestSpring));
    modeCtrl->aimDirValid = 0;
    modeCtrl->aimDirX = ZeroVector[0];
    modeCtrl->aimDirY = ZeroVector[1];
    modeCtrl->aimDirZ = ZeroVector[2];
    modeCtrl->aimDirW = ZeroVector[3];
    ::gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->rec90), 0);
    ::gamecore::CAM_init_aim_angle_rot(
        reinterpret_cast<int32_t*>(reinterpret_cast<::gamecore::CameraAimTrackWork*>(modeCtrl->rec90)->aimRot44), 1);
    modeCtrl->regionReached = 0;
    modeCtrl->regionHoldTime = 0.0f;
    modeCtrl->interestObject = 0;
    modeCtrl->objectInterestTarget = 0;
    modeCtrl->objectInterestBegun = 0;
}

// Exact port of initAimControllerWithWarp (RETAIL GAMECORE 0x401ED2D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF1A8 -- control-block warp cntrl +0x1800 -> +0x1840
// UPGRADED: mods -- initAimControllerWithWarp is hookable
inline void initAimControllerWithWarp(::gamecore::CameraControlBlock* controlBlock,
                                      ::gamecore::LookAroundCameraModeCtrl* modeCtrl) {
    AOM_MOD_HOOK(initAimControllerWithWarp, controlBlock, modeCtrl);
    // ONE 16-byte stack vector, not four scattered locals: the callee reads srcVec[0..2] through
    // a single pointer, so the old `&uStack_40` (whose siblings' adjacency C++ does not
    // guarantee) is replaced by the array the binary's sp+0..15 slot actually is.
    float srcVec[4];
    srcVec[0] = controlBlock->camData[1].yaw;
    srcVec[1] = controlBlock->camData[1].pitch;
    srcVec[2] = 0.0f;
    srcVec[3] = 0.0f;

    ::gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(modeCtrl->rec04), 0);
    ::gamecore::CAM_init_aim_angle_rot(
        reinterpret_cast<int32_t*>(reinterpret_cast<::gamecore::CameraAimTrackWork*>(modeCtrl->rec04)->aimRot44), 1);
    modeCtrl->regionReached = 0;
    modeCtrl->regionHoldTime = 0.0f;
    CAM_init_camera_warp_cntrl(reinterpret_cast<int32_t*>(&controlBlock->warpCntrl), 2, 3, 0);
    ::manager::reset_double_spring_interp_cntrl3D(modeCtrl->springA0,
                                                  reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(srcVec)));
}

// Exact port of reset_and_doit_aim_double_spring_interp3D (PREVIEW GAMECORE 0x401CFA90), unnamed FUN_401cfa90
// Name invented: not in the binary
// UPGRADED: mods -- reset_and_doit_aim_double_spring_interp3D is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools, so the
//   ORDER of the block pointer (a0) relative to the four floats (f12..f15) in
//   set_param_double_spring_interp_common's C signature is not decidable from any disassembly of
//   0x402091B8 or of this caller.  It is not a free choice here, though: the callee already
//   exists as ::manager::set_param_double_spring_interp_common(float,float,float,float,float*)
//   -- declared manager/game_util/double_spring_interp_decl.h:12, defined
//   manager/game_util/interp_cntrl.h:182 as the four stores 0x402091B8 performs -- so the
//   tie-breaker is that existing callee's own order (pointer LAST), which this call site adopts.
//   The tie-breaker is this callee's declaration, not any other function's call sites.
inline void reset_and_doit_aim_double_spring_interp3D(uint8_t* springTargetBytes, const float* springParams,
                                                      int targetFound, uint8_t* targetPos) {
    AOM_MOD_HOOK(reset_and_doit_aim_double_spring_interp3D, springTargetBytes, springParams, targetFound, targetPos);
    auto* const work = reinterpret_cast<::gamecore::AimSpringTargetWork*>(springTargetBytes);
    ::manager::set_param_double_spring_interp_common(springParams[0], springParams[2], springParams[1], -1.0f,
                                                     reinterpret_cast<float*>(&work->spring));

    if (work->targetAcquired == 0) {
        if (targetFound != 1) {
            return;
        }
        work->targetAcquired = targetFound;  // 401cfaf8 `sw s0,0(s1)`
        work->targetPos[0] = reinterpret_cast<uint64_t*>(targetPos)[0];
        work->targetPos[1] = reinterpret_cast<uint64_t*>(targetPos)[1];
        ::manager::reset_double_spring_interp_cntrl3D(work->spring, reinterpret_cast<const float*>(targetPos));
        return;
    }

    if (targetFound == 1) {  // 401cfb28 `bne s0,v1`
        work->targetPos[0] = reinterpret_cast<uint64_t*>(targetPos)[0];
        work->targetPos[1] = reinterpret_cast<uint64_t*>(targetPos)[1];
    }
    ::doit_double_spring_interp_cntrl3D(reinterpret_cast<uint8_t*>(&work->spring),
                                        reinterpret_cast<uint8_t*>(work->targetPos), 0, cameraFrameDelta());
}

// Exact port of initAimControllerFromDispatch (RETAIL GAMECORE 0x401ED488)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CF360 -- control-block warp cntrl +0x1800 -> +0x1840
// UPGRADED: mods -- initAimControllerFromDispatch is hookable
inline void initAimControllerFromDispatch(::gamecore::CameraControlBlock* controlBlock, int* modeCtrlWords) {
    AOM_MOD_HOOK(initAimControllerFromDispatch, controlBlock, modeCtrlWords);
    uint64_t aimTargetPos[2];
    int copied = getAimTargetObjectPos(aimTargetPos, reinterpret_cast<const char*>(modeCtrlWords));

    const ::gamecore::SCameraBossInterestModeParam* const cfg =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraBossInterestModeParam>(static_cast<uint32_t>(*modeCtrlWords));
    float springParams[4];
    springParams[0] = cfg->aimSpringK1;
    springParams[1] = cfg->aimSpringK2;
    springParams[2] = cfg->aimSpringMaxSpeed1;
    springParams[3] = cfg->aimDirRadius;

    const uint32_t* zp = reinterpret_cast<const uint32_t*>(ZeroPoint);
    const uint32_t* zv = reinterpret_cast<const uint32_t*>(ZeroVector);

    auto* const ctrl = reinterpret_cast<::gamecore::ObjectInterestCameraModeCtrl*>(modeCtrlWords);
    auto* const track = reinterpret_cast<::gamecore::CameraAimTrackWork*>(ctrl->rec90);
    ctrl->targetAcquired = 0;
    ctrl->targetPosX = zp[0];
    ctrl->targetPosY = zp[1];
    ctrl->targetPosZ = zp[2];
    ctrl->targetPosW = zp[3];
    ::manager::constructor_double_spring_interp_cntrl3D(
        0x1.0624dcp-10f, 1.0f, *reinterpret_cast<::manager::DoubleSpringInterpCntrl3D*>(ctrl->interestSpring));
    ctrl->aimDirValid = 0;
    ctrl->aimDirX = zv[0];
    ctrl->aimDirY = zv[1];
    ctrl->aimDirZ = zv[2];
    ctrl->aimDirW = zv[3];
    reset_and_doit_aim_double_spring_interp3D(reinterpret_cast<uint8_t*>(&ctrl->targetAcquired), springParams, copied,
                                              reinterpret_cast<uint8_t*>(aimTargetPos));
    ::gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot00), 0);
    ::gamecore::CAM_init_aim_angle_rot(reinterpret_cast<int32_t*>(track->aimRot44), 1);
    ctrl->regionReached = 0;
    ctrl->regionHoldTime = 0.0f;
    CAM_init_camera_warp_cntrl(reinterpret_cast<int32_t*>(&controlBlock->warpCntrl), 2, 3, 0);
}
}  // namespace gamecore

#pragma once
#include "game_camera_struct.h"
#include "../ios/isys_accessors.h"

#include <cstdint>
#include <cstring>                              // std::memset -- 401c478c `jal 0x401283d0` carries reloc name='memset'
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "cam.h"                                // CAM_get_ground_contact_obj (0x401c26b0)
#include "cameraman_struct.h"
#include "camera_options_backend.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "camera_targeting_state_struct.h"
#include "aim_angle_rot_struct.h"
#include "../../manager/geometry/camera_target_params_struct.h"

// GAMEUTIL_get_boss_obj (GAMECORE 0x40109118), no parameters -- see collectValidTargetThreads.
// At FILE scope deliberately: a block-scope `extern` hides a matching inline definition and
// turns the call into an unsatisfiable external reference.
namespace gamecore {
extern int32_t GAMEUTIL_get_boss_obj();
}

// Exact port of initCameraTargetingState (RETAIL GAMECORE 0x401DE500)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C0098 -- a fourth base word, the type word at +0x14, retail offsets
// UPGRADED: mods -- initCameraTargetingState is hookable
inline void initCameraTargetingState(uint32_t* stateWords, uintptr_t targetOffsetAddr, uintptr_t controlBlockAddr,
                                     uintptr_t gameCameraAddr) {
    AOM_MOD_HOOK(initCameraTargetingState, stateWords, targetOffsetAddr, controlBlockAddr, gameCameraAddr);
    ::gamecore::CameraTargetOffset* const targetOffset =
        reinterpret_cast<::gamecore::CameraTargetOffset*>(targetOffsetAddr);
    ::gamecore::GameCamera* const gc = reinterpret_cast<::gamecore::GameCamera*>(gameCameraAddr);
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockAddr);
    const ::gamecore::SCameraModeCommonParam* const rec = controlBlock->commonParam.get();
    const int32_t mode = gc->curMode;
    const uint32_t* sub = nullptr;
    const ::gamecore::SCameraBossInterestModeParam* aim = nullptr;
    ::gamecore::CameraTargetingState* const state = reinterpret_cast<::gamecore::CameraTargetingState*>(stateWords);

    state->maxSpeed1 = -1.0f;
    state->springK1 = 1.0f;
    state->springK2 = 1.0f;
    state->sideSpringScale = 1.0f;
    state->unused_10 = 0;
    state->farDist = 0.0f;
    state->offsetType = ::gamecore::kCameraTargetOffsetNone;
    state->vsOfstMinAngleDeg = 0.0f;
    state->vsOfstBlendStartDeg = 0.0f;
    state->vsOfstBlendRangeDeg = 0.0f;
    state->vsOfstNearRatio = 0.0f;
    state->targetAcquired = 0;
    std::memcpy(state->interestPos, ::ZeroPoint, 16);

    std::memcpy(&state->springK1, &rec->targetOfstSpringK1, 4);
    std::memcpy(&state->springK2, &rec->targetOfstSpringK2, 4);
    std::memcpy(&state->maxSpeed1, &rec->targetOfstMaxSpeed1, 4);
    std::memcpy(&state->sideSpringScale, &rec->targetOfstSideSpringScale, 4);
    std::memcpy(&state->farDist, &controlBlock->modeLocalParam[7], 4);

    if (mode == ::gamecore::kGameCameraModeBossInterest) {
        sub = reinterpret_cast<const uint32_t*>(&gc->ctrl2ED0.targetAcquired);
        state->offsetType = ::gamecore::kCameraTargetOffsetBoss;
        aim = ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraBossInterestModeParam>(gc->ctrl2ED0.modeParam);
    } else if (mode == ::gamecore::kGameCameraModeObjectInterest) {
        state->offsetType = ::gamecore::kCameraTargetOffsetObject;
        sub = reinterpret_cast<const uint32_t*>(&gc->ctrl2FF0.targetAcquired);
        aim = ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraBossInterestModeParam>(gc->ctrl2FF0.modeParam);
    } else {
        const int32_t kind = rec->targetOfstInterestKind;
        if (kind == 1) {
            state->offsetType = ::gamecore::kCameraTargetOffsetBoss;
            const ::gamecore::SCameraBossInterestModeParam* const a =
                ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraBossInterestModeParam>(gc->ctrl2ED0.modeParam);
            std::memcpy(&state->vsOfstMinAngleDeg, &a->vsOfstMinAngleDeg, 4);
            std::memcpy(&state->vsOfstBlendStartDeg, &a->vsOfstBlendStartDeg, 4);
            std::memcpy(&state->vsOfstBlendRangeDeg, &a->vsOfstBlendRangeDeg, 4);
            std::memcpy(&state->vsOfstNearRatio, &a->vsOfstNearRatio, 4);
            state->targetAcquired = static_cast<int32_t>(
                ::gamecore::GAMEUTIL_get_boss_interest_position(reinterpret_cast<uint8_t*>(state->interestPos), 1));
            return;
        }
        if (kind == 2) {
            state->offsetType = ::gamecore::kCameraTargetOffsetObject;
            aim = ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraBossInterestModeParam>(gc->ctrl2FF0.modeParam);
        } else {
            const int32_t vsMode = targetOffset->prevOffsetType;
            const int32_t local = ::act_local_vs_ofst_camera_place_status(&controlBlock->placeStatus,
                                                                          reinterpret_cast<int32_t*>(controlBlockAddr));
            uint32_t type = ::gamecore::kCameraTargetOffsetVs;
            if (local == 1) {
                ::manager::LayoutClass* const layout =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(controlBlock->camTarget.targetObj));
                if (::get_nearest_camera_vs_ofst_cntrl_position(
                        &targetOffset->vsOfstCntrlPos[0],
                        reinterpret_cast<const float*>(static_cast<uintptr_t>(layout->posPtr.addr)),
                        vsMode == ::gamecore::kCameraTargetOffsetVsLocal, &targetOffset->vsOfstCntrlPos[0]) == local) {
                    type = ::gamecore::kCameraTargetOffsetVsLocal;
                }
            }
            state->offsetType = type;
            std::memcpy(&state->vsOfstMinAngleDeg, &rec->vsOfstMinAngleDeg, 4);
            std::memcpy(&state->vsOfstBlendStartDeg, &rec->vsOfstBlendStartDeg, 4);
            std::memcpy(&state->vsOfstBlendRangeDeg, &rec->vsOfstBlendRangeDeg, 4);
            std::memcpy(&state->vsOfstNearRatio, &rec->vsOfstNearRatio, 4);
            return;
        }
    }
    std::memcpy(&state->vsOfstMinAngleDeg, &aim->vsOfstMinAngleDeg, 4);
    std::memcpy(&state->vsOfstBlendStartDeg, &aim->vsOfstBlendStartDeg, 4);
    std::memcpy(&state->vsOfstBlendRangeDeg, &aim->vsOfstBlendRangeDeg, 4);
    std::memcpy(&state->vsOfstNearRatio, &aim->vsOfstNearRatio, 4);

    if (sub != nullptr) {
        state->targetAcquired = static_cast<int32_t>(sub[0]);
        std::memcpy(state->interestPos, sub + 0x14, 16);
    }
}

// Exact port of updateParametersByObjectType (RETAIL GAMECORE 0x401DFAD0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C0E58 -- the CAM target is at control block +0x23C
inline void interpFilterAndApply(float hopeValue, float deltaTime, std::uint8_t* ratioCntrl, std::uint8_t* valueCntrl);

inline void updateParametersByObjectType(float deltaTime, ::gamecore::CameraFollowRot* followRot,
                                         ::gamecore::CameraControlBlock* controlBlock) {
    uintptr_t groundObj =
        static_cast<uintptr_t>(CAM_get_ground_contact_obj(reinterpret_cast<void*>(&controlBlock->camTarget)));
    uint32_t cameraKind;
    if (groundObj == 0) {
        cameraKind = 1;
    } else {
        const uintptr_t motionKind = static_cast<uintptr_t>(
            static_cast<uint32_t>(::manager::GAMEUTIL_get_motion_kind(static_cast<int>(groundObj))));
        if (motionKind == 0) {
            cameraKind = 1;
        } else {
            cameraKind = ::kernel::ps2mem::ps2ptr<const ::manager::MotionKind>(static_cast<std::uint32_t>(motionKind))
                             ->cameraFlags &
                         ::manager::kMotionCameraFollowRotAxisMask;
        }
    }

    // 0x401c0ebc, 0x401c0eec, 0x401c0f1c, 0x401c0f4c, 0x401c0f7c, (more) jal 0x401c4948
    // = interpFilterAndApply (ported in this file below).  targetBits is 0 or 0x3f800000 (bit
    // patterns for 0.0f / 1.0f), passed as the first float; deltaTime is the second float.
    uint32_t targetBits = 0;
    if (cameraKind - 1 < 2) {
        targetBits = 0x3f800000;
    }
    interpFilterAndApply(*reinterpret_cast<float*>(&targetBits), deltaTime, followRot->motionFilter[0].ratio,
                         followRot->motionFilter[0].value);

    targetBits = 0;
    if ((cameraKind == 1) || (cameraKind == 3)) {
        targetBits = 0x3f800000;
    }
    interpFilterAndApply(*reinterpret_cast<float*>(&targetBits), deltaTime, followRot->motionFilter[1].ratio,
                         followRot->motionFilter[1].value);

    targetBits = 0;
    if ((cameraKind == 1) || (cameraKind == 4)) {
        targetBits = 0x3f800000;
    }
    interpFilterAndApply(*reinterpret_cast<float*>(&targetBits), deltaTime, followRot->motionFilter[2].ratio,
                         followRot->motionFilter[2].value);

    targetBits = 0;
    if ((cameraKind == 1) || (cameraKind == 5)) {
        targetBits = 0x3f800000;
    }
    interpFilterAndApply(*reinterpret_cast<float*>(&targetBits), deltaTime, followRot->motionFilter[3].ratio,
                         followRot->motionFilter[3].value);

    targetBits = 0;
    if ((cameraKind == 1) || (cameraKind == 6)) {
        targetBits = 0x3f800000;
    }
    interpFilterAndApply(*reinterpret_cast<float*>(&targetBits), deltaTime, followRot->motionFilter[4].ratio,
                         followRot->motionFilter[4].value);

    targetBits = 0;
    if ((cameraKind == 1) || (cameraKind == 7)) {
        targetBits = 0x3f800000;
    }
    interpFilterAndApply(*reinterpret_cast<float*>(&targetBits), deltaTime, followRot->motionFilter[5].ratio,
                         followRot->motionFilter[5].value);
}

// Exact port of resetViewCutAimState (PREVIEW GAMECORE 0x401C33F0)
// Name invented: not in the binary
// UPGRADED: mods -- resetViewCutAimState is hookable
//   clearAimAngleDirection(aimRotAddr); *(aimRotAddr+0x20)=0; tail-call GAMEUTIL_reset_interp_ratio_cntrl(aimRotAddr+0x24).
//   0x401c3420 is a 2-instruction function: `jr ra; sw zero,4(a0)` -- writes 0 to aimRotAddr+4.
inline void resetViewCutAimState(uintptr_t aimRotAddr) {
    AOM_MOD_HOOK(resetViewCutAimState, aimRotAddr);
    ::gamecore::AimAngleRot* const rot = reinterpret_cast<::gamecore::AimAngleRot*>(aimRotAddr);
    rot->rotating = 0;
    rot->interpReset = 0;
    ::manager::GAMEUTIL_reset_interp_ratio_cntrl(reinterpret_cast<int32_t*>(&rot->interp));
}

int32_t CAM_is_inside_of_region_aim_angle_rot(float* outMax, float* outMin, const int32_t* mode, float value,
                                              float center, float width);
void update_direction_state(float val1, float val2, int32_t* work, bool forceUpdate);

// UNRECOVERABLE: 0x401C3660's argument ORDER across the GPR/FP pools.  PS2 EABI draws GPR and FP
//   argument registers from independent pools, so the four GPRs (a0..a3) and the one float (f12)
//   compile identically whatever their C order.  CHOICE: float first, matching the ordering this
//   codebase already uses for mixed-pool callees (update_direction_state, chkAttainExecOffsetData).
//   Both call sites below are the only ones in the program, and they agree with it.
// (Same no-wrapper reasoning as the block above.)
float CAM_get_motion_kind_interp_ratio_target(char* motionWork);
inline void blendCameraTargetBlock(float ratio, int32_t* out, int32_t* work, int32_t* selector, int32_t* src);
namespace gamecore {
int32_t CAM_is_need_obstacle_avoid_ofst(void* cameraObj);
}
bool CAM_is_use_obstacle_target_ofst_interp_coe(float a, float b);

// Exact port of updateDispatchStateFromField (RETAIL GAMECORE 0x401E2260)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C35F0 -- retail CAM target offsets
// UPGRADED: mods -- updateDispatchStateFromField is hookable
inline void updateDispatchStateFromField(uint64_t cameraTargetAddr) {
    AOM_MOD_HOOK(updateDispatchStateFromField, cameraTargetAddr);
    int32_t targetAddr = static_cast<int32_t>(cameraTargetAddr);
    ::gamecore::CameraTarget* const target =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraTarget>(static_cast<std::uint32_t>(targetAddr));

    if (target->motionKind == 0) {
        target->blendValid = 0;
    } else {
        float ratio = ::gamecore::CAM_get_motion_kind_interp_ratio_target(
            reinterpret_cast<char*>(static_cast<uintptr_t>(cameraTargetAddr)));

        if (target->prevBlendValid == 0) {
            blendCameraTargetBlock(ratio, reinterpret_cast<int32_t*>(&target->blendedMotionKind),
                                   ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(targetAddr)), nullptr,
                                   reinterpret_cast<int32_t*>(&target->motionKindCopy));
        } else {
            blendCameraTargetBlock(ratio, reinterpret_cast<int32_t*>(&target->blendedMotionKind),
                                   ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(targetAddr)),
                                   reinterpret_cast<int32_t*>(&target->prevMotionKind),
                                   reinterpret_cast<int32_t*>(&target->motionKindCopy));
        }
        target->blendValid = 1;
    }
}

// UNRECOVERABLE: the SOURCE ORDER of GAMEUTIL_doit_interp_ratio_cntrl's two arguments.  MANAGER
// 0x40207F50 reads a0 (`lw v0,0(a0)`) and f12 (`c.ole.s f0,f12` at 0x40057F74); PS2 EABI draws
// GPR and FP argument registers from independent pools, so (float, ctrl) and (ctrl, float)
// compile to byte-identical PS2 code.  CHOICE: float FIRST, tie-broken on call-site consistency
// -- the order of the canonical definition (manager/game_util/interp_ratio_cntrl.h) and of the
// five ::manager::-qualified sites already in the tree, against the five ptr-first sites in this
// file (all corrected here).
namespace manager {
inline float GAMEUTIL_doit_interp_ratio_cntrl(float deltaTime, int32_t* ctrl);
}
extern "C" void doit_double_spring_interp_cntrl(uint8_t* ctx, float in, float springK, int32_t mode);
namespace manager {
inline float GAMEUTIL_is_inside_of_region_ratio(int32_t regionType, const float* testPos, const float* center,
                                                const float* quat, float innerX, float innerY, float innerZ,
                                                float outerX, float outerY, float outerZ);
}
inline const float& kCameraShakeHeightScale =
    *::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::cameraShakeHeightScale));

namespace gamecore {
int32_t camera_collision_check_with_keep(void* finder, int32_t* camTarget, void* startPos, void* endPos,
                                         void* cameraman, int32_t keepMode);
void update_by_cam_and_look_at_posi_mode_common_camera_data(::gamecore::CameraData* param);
}
bool is_acting_rewind_camera_dist_to_look_at(const char* distWork);
void update_by_yaw_pitch_mode_common_camera_data(::gamecore::CameraData* commonData);

namespace gamecore {}

// Exact port of blendCameraTargetBlock (RETAIL GAMECORE 0x401E22D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C3660 -- retail only copies the 0xDC-byte block; f12/a1/a2 are not read
// UPGRADED: mods -- blendCameraTargetBlock is hookable
inline void blendCameraTargetBlock(float ratio, int32_t* out, int32_t* work, int32_t* selector, int32_t* src) {
    AOM_MOD_HOOK(blendCameraTargetBlock, ratio, out, work, selector, src);
    std::memcpy(out, src, 0xDC);
}

namespace manager {
inline void ConvertFromCollisionPointToDynamics(void* outDynamics, const void* collisionPoint);
}
namespace gamecore {
inline std::int64_t camera_collision_check_direct(void* resultOut, void* rayStart, void* rayEnd, void* cameraman,
                                                  bool useMoveGroup, bool useDescendExcept, std::uint32_t exceptionObj,
                                                  bool addTarget);
}

// Exact port of updateCameraPositionWithCollision (RETAIL GAMECORE 0x401DDDE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C38D0 -- with keep off, a direct ray check when the base point is nearer
// UPGRADED: mods -- updateCameraPositionWithCollision is hookable
inline void updateCameraPositionWithCollision(float deltaTime, uint64_t camDataAddr, int32_t visibilityAddr,
                                              uint64_t controlBlockAddr, int64_t modeWord, int64_t updated,
                                              uint64_t returnPosAddr, uint64_t cameramanAddr) {
    AOM_MOD_HOOK(updateCameraPositionWithCollision, deltaTime, camDataAddr, visibilityAddr, controlBlockAddr, modeWord,
                 updated, returnPosAddr, cameramanAddr);
    using namespace vu0;
    uint8_t* const camData = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(camDataAddr));
    uint8_t* const pos = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(visibilityAddr));
    ::gamecore::CameraTargetVisibility* const posObj = reinterpret_cast<::gamecore::CameraTargetVisibility*>(pos);
    ::gamecore::CameraData* const camDataObj = reinterpret_cast<::gamecore::CameraData*>(camData);
    uint8_t* const ctrl = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(controlBlockAddr));
    ::gamecore::CameraControlBlock* const ctrlObj = reinterpret_cast<::gamecore::CameraControlBlock*>(ctrl);
    uint8_t* const target = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(returnPosAddr));
    void* const cameraman = reinterpret_cast<void*>(static_cast<uintptr_t>(cameramanAddr));

    if (updated == 1) {
        // The frame's sp+0..0x7F: ClipCollisionDirectCallBack fills 0x50 bytes at sp+48 (its +0x40 record).
        alignas(16) uint8_t dynamics[0x30];
        alignas(16) uint8_t collisionRec[0x50];
        const uint8_t* result = target;
        if (posObj->visibleWord == 0) {
            const vec4f dT = vsub(load(posObj->visibilityPos), load(target));
            const vec4f dB = vsub(load(posObj->visibilityPos), load(ctrlObj->camData[0].position));
            if (dot3(dB, dB) < dot3(dT, dT)) {
                const int64_t hit = ::gamecore::camera_collision_check_direct(
                    collisionRec, pos, target, cameraman, true, false, ctrlObj->camTarget.ridingObj, true);
                if (hit != 0) {
                    ::manager::ConvertFromCollisionPointToDynamics(dynamics, collisionRec);
                    result = reinterpret_cast<std::uint8_t*>(&ctrlObj->camData[0]);
                }
            }
        } else {
            if (::gamecore::camera_collision_check_with_keep(dynamics, reinterpret_cast<int32_t*>(ctrl), camData,
                                                             target, cameraman, 0) == 1) {
                result = dynamics;
            }
        }
        std::memcpy(camData, result, 16);
        ::gamecore::update_by_cam_and_look_at_posi_mode_common_camera_data(camDataObj);
        ::manager::GAMEUTIL_reset_interp_ratio_cntrl(reinterpret_cast<int32_t*>(posObj->ratio110));
        return;
    }

    if (modeWord == 1 &&
        ::is_acting_rewind_camera_dist_to_look_at(reinterpret_cast<const char*>(&ctrlObj->distToLookAt)) == 0) {
        const float ratio =
            ::manager::GAMEUTIL_doit_interp_ratio_cntrl(deltaTime, reinterpret_cast<int32_t*>(posObj->ratio110));
        if (!(ratio < 1.0f)) {
            return;
        }
        static thread_local const std::uintptr_t s_start = ::kernel::ps2mem::createPartition(0x10, 0x10);
        uint8_t* const start = reinterpret_cast<uint8_t*>(s_start);
        std::memcpy(start, camData, 16);

        camDataObj->yaw = ::manager::GAMEUTIL_get_interp_yaw(ctrlObj->camData[0].yaw, camDataObj->yaw, ratio);
        camDataObj->pitch = ::manager::GAMEUTIL_get_interp_pitch(ctrlObj->camData[0].pitch, camDataObj->pitch, ratio);
        ::update_by_yaw_pitch_mode_common_camera_data(camDataObj);

        alignas(16) uint8_t sp[0x30];
        if (::gamecore::camera_collision_check_with_keep(sp, reinterpret_cast<int32_t*>(ctrl), start, camData,
                                                         cameraman, 0) != 1) {
            return;
        }
        std::memcpy(camData, sp, 16);
        ::gamecore::update_by_cam_and_look_at_posi_mode_common_camera_data(camDataObj);
        return;
    }
    ::manager::GAMEUTIL_forward_timer_still_one_ratio_time_interp_ratio_cntrl(posObj->ratio110);
}

// Exact port of validateObjectTypeRange (RETAIL GAMECORE 0x401E25A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4030 -- retail CAM target +0x2C8 and character class +0x578
// UPGRADED: mods -- validateObjectTypeRange is hookable
inline uint32_t validateObjectTypeRange(int32_t objHandle, const ::gamecore::CameraControlBlock* controlBlock) {
    AOM_MOD_HOOK(validateObjectTypeRange, objHandle, controlBlock);
    // Both words are read before the loop, so the second is read even when objHandle already wins.
    int32_t handles[2];
    handles[0] = objHandle;
    handles[1] = static_cast<const int32_t>(controlBlock->camTarget.ridingObj);

    for (int32_t i = 0; i < 2; i++) {
        int32_t handle = handles[i];
        if (handle == 0) {
            continue;
        }
        ::manager::CharacterClass* cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(handle)));
        if (cc == 0) {
            continue;
        }
        int32_t motionAddr = cc->latestMotion;
        if (motionAddr == 0) {
            continue;
        }
        const int32_t motionType =
            ::kernel::ps2mem::ps2ptr<const ::manager::MotionKind>(static_cast<uint32_t>(motionAddr))->motionType;
        if (motionType >= 38) {
            continue;
        }
        if (motionType >= 35) {
            return 1;
        }
    }
    return 0;
}

// Exact port of accumulateCameraDistance (PREVIEW GAMECORE 0x401C42B8)
// Name invented: not in the binary
// UPGRADED: mods -- accumulateCameraDistance is hookable
// UNRECOVERABLE: the INTERLEAVING of the two pools in the original source.  The PS2 EABI draws
// GPR and FP argument registers from INDEPENDENT pools, so any interleaving of these 2 ints and
// 3 floats compiles to byte-identical code.  Recoverable and NOT a choice: the count per pool
// (2 and 3) and the order within each pool (a0,a1 and f12,f13,f14) -- which is why a 4+1 split
// is a defect rather than an instance of this ambiguity.  THE CHOICE MADE HERE is to keep the
// existing parameter POSITIONS and change only the two types.  Tie-breaker: rule 8 prefers
// whatever keeps existing call sites consistent, and there are NONE (the name appears in src/
// only in this definition and in two comments), so the next-best anchor is
// the declaration that already exists -- this way nothing in the body has to be re-mapped.
//
// CALLEES, all four named by the preview GAMECORE.XFF relocations (dump_xff_reloc.py over
// 0x401c42b8..0x401c43a8), not by the decoded operand:
//   401c42fc  sym_idx=1  addend=0x000C4428 truetarget=0x401C4428  (unnamed local leaf)
//   401c430c  sym_idx=3171 'is_leave_camera_dist_to_look_at'      truetarget=0x401BA4E0
//   401c432c  sym_idx=1311 'GAMEUTIL_is_nearly_equal_yaw'   sym.addr 0x76A0 -> MANAGER 0x402076A0
//   401c4350  sym_idx=4101 'GAMEUTIL_is_nearly_equal_pitch'  sym.addr 0x76F8 -> MANAGER 0x402076F8
// The last two are runtime-linked (sect=0), so their decoded `jal 0x400076a0`/`0x400076f8` are
// IMPORT OFFSETS in KERNEL-looking space, not KERNEL addresses.
//
// ⚠ jr-ra delay slot (401c43a0 `addiu sp,sp,64`) is frame teardown only.
inline void accumulateCameraDistance(float targetYaw, float targetPitch, float deltaTime, int32_t warpWorkAddr,
                                     uint64_t controlBlockAddr) {
    AOM_MOD_HOOK(accumulateCameraDistance, targetYaw, targetPitch, deltaTime, warpWorkAddr, controlBlockAddr);
    ::gamecore::CameraControlBlock* const controlBlock =
        reinterpret_cast<::gamecore::CameraControlBlock*>(controlBlockAddr);
    ::gamecore::CameraWarpCntrl* const warp =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraWarpCntrl>(static_cast<std::uint32_t>(warpWorkAddr));
    bool countWarpTime = false;

    if (warp->invisibleWarpMode != ::gamecore::kCameraInvisibleWarpOff) {
        int64_t visibleNow = static_cast<int64_t>(::gamecore::isTargetVisibleNowGameCamera(controlBlock));
        if (visibleNow != 1) {
            const int64_t leaving = ::is_leave_camera_dist_to_look_at(
                                        reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(controlBlockAddr)))
                                        ? 1
                                        : 0;
            if (leaving == 1) {
                countWarpTime = true;
            } else {
                countWarpTime = [&]() {
                    if (warp->invisibleWarpMode != ::gamecore::kCameraInvisibleWarpAlways) {
                        const int64_t yawNear =
                            ::manager::GAMEUTIL_is_nearly_equal_yaw(  // 401c432c
                                controlBlock->camData[2].yaw, targetYaw, warp->invisibleWarpApplyRange[0])
                                ? 1
                                : 0;
                        if (yawNear == 0) {
                            return false;
                        }
                        if (warp->invisibleWarpMode != ::gamecore::kCameraInvisibleWarpYawPitch) {
                            return true;
                        }
                        const int64_t pitchNear =
                            ::manager::GAMEUTIL_is_nearly_equal_pitch(  // 401c4350
                                controlBlock->camData[2].pitch, targetPitch, warp->invisibleWarpApplyRange[1])
                                ? 1
                                : 0;
                        if (pitchNear == 0) {
                            return false;
                        }
                    }
                    return true;
                }();
            }
        }
    }

    if (countWarpTime) {
        warp->invisibleWarpTime += deltaTime;
    } else {
        warp->invisibleWarpTime = 0.0f;
    }
}

// Exact port of computeClampedLookAtDistance (RETAIL GAMECORE 0x401E2918)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4438 -- the CAM target is at control block +0x23C
// UPGRADED: mods -- computeClampedLookAtDistance is hookable
inline float computeClampedLookAtDistance(uint64_t targetObj, uint64_t layoutAddr, uint32_t* avoidParam,
                                          int32_t controlBlockAddr) {
    AOM_MOD_HOOK(computeClampedLookAtDistance, targetObj, layoutAddr, avoidParam, controlBlockAddr);
    ::gamecore::CameraControlBlock* const controlBlock =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraControlBlock>(static_cast<std::uint32_t>(controlBlockAddr));
    uint8_t regionPos[16];
    uint8_t regionQuat[16];

    // 401c4468 a0=sp+16 / 401c4458 a1=targetObj / 401c446c,70,78 f12..f14 = avoidParam[0..2]
    ::manager::GAMEUTIL_add_local_offset_root_position(
        regionPos, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(targetObj)),
        *reinterpret_cast<float*>(&avoidParam[0]), *reinterpret_cast<float*>(&avoidParam[1]),
        *reinterpret_cast<float*>(&avoidParam[2]));
    ::manager::GAMEUTIL_get_local_quaternion(reinterpret_cast<float*>(regionQuat), static_cast<int32_t>(targetObj));

    // 401c448c `lq v0,160(s1)` + 401c4498 `sq v0,0(sp)` is ONE 16-byte copy and 401c44b4
    // passes `sp` itself, so these four words must be contiguous -- four separate locals are
    // not.  401c44b0/44d0 then overwrite lane 1 only.
    float camPos[4];
    camPos[0] = controlBlock->camData[1].position[0];
    camPos[1] = controlBlock->camData[1].position[1];
    camPos[2] = controlBlock->camData[1].position[2];
    camPos[3] = controlBlock->camData[1].position[3];

    ::manager::LayoutClass* targetLayout = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(controlBlock->camTarget.targetObj)));
    camPos[1] = targetLayout->posPtr.get()[1];

    // 401c449c a0=avoidParam[3] (`lw`, the int selector) / 401c44b4 a1=sp / 401c44a4 a2=sp+16 /
    // 401c44ac a3=sp+32 / 401c44b8..44c8 + 44a8 f12..f17 = avoidParam[4..9] (`lwc1`, six floats).
    float ratio = ::manager::GAMEUTIL_is_inside_of_region_ratio(
        static_cast<int32_t>(avoidParam[3]), camPos, reinterpret_cast<const float*>(regionPos),
        reinterpret_cast<const float*>(regionQuat), *reinterpret_cast<float*>(&avoidParam[4]),
        *reinterpret_cast<float*>(&avoidParam[5]), *reinterpret_cast<float*>(&avoidParam[6]),
        *reinterpret_cast<float*>(&avoidParam[7]), *reinterpret_cast<float*>(&avoidParam[8]),
        *reinterpret_cast<float*>(&avoidParam[9]));
    if (ratio < 0.0f) {
        ratio = 0.0f;
    }
    return ratio;
}

extern float get_view_angle_lws_anime_mode_base(int param);

namespace gamecore {
namespace player_input_leaves_re {
inline std::int32_t GAMEUTIL_is_push_or_down_1p_button(std::int32_t mode, std::int32_t bit);
}
}

// Exact port of is_view_angle_zoom_game_camera (PREVIEW GAMECORE 0x401CE108):
// UPGRADED: control_style -- a zoom key on Cross (Modern's Camera Zoom) does not zoom while the title menu owns Cross
// UPGRADED: mods -- is_view_angle_zoom_game_camera is hookable
inline int32_t is_view_angle_zoom_game_camera(void* unread /* a0 -- zeroed at 0x401CE11C, never read */) {
    AOM_MOD_HOOK(is_view_angle_zoom_game_camera, unread);
    const uint32_t zoomKey = ::zoomKey();  // lw a1
    const uint64_t pressed =
        static_cast<uint64_t>(::gamecore::player_input_leaves_re::GAMEUTIL_is_push_or_down_1p_button(
            0, static_cast<std::int32_t>(zoomKey)));  // jal, a0=0
    if (::gamecore::CameraOptionsBackend::titleMenuTakesZoomKey(pressed != 0))
        return 0;
    return static_cast<int32_t>((pressed ^ 1u) < 1u);  // xori + sltiu
}

// Identified as: get_view_angle_value
// Exact port of get_view_angle_value (PREVIEW GAMECORE 0x401C4EF0)
// Name invented: not in the binary
// UPGRADED: mods -- get_view_angle_value is hookable
//   If isLwsAnime == 1, returns get_view_angle_lws_anime_mode_base(lwsModeAddr).
//   Otherwise returns controlBlock+0x4c.
inline float get_view_angle_value(int32_t isLwsAnime, int32_t controlBlockAddr, void* lwsModeAddr) {
    AOM_MOD_HOOK(get_view_angle_value, isLwsAnime, controlBlockAddr, lwsModeAddr);
    ::gamecore::CameraControlBlock* const controlBlock =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraControlBlock>(static_cast<std::uint32_t>(controlBlockAddr));
    if (isLwsAnime == 1) {
        return get_view_angle_lws_anime_mode_base(static_cast<int32_t>(reinterpret_cast<intptr_t>(lwsModeAddr)));
    }
    return controlBlock->modeLocalParam[14];
}

// Exact port of get_zoom_scale (RETAIL GAMECORE 0x401E35F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4F20 -- the game camera's zoom scale is at +0x13C0
// UPGRADED: mods -- get_zoom_scale is hookable
inline float get_zoom_scale(intptr_t isLwsAnime, void* gameCamera, int32_t lwsModeAddr) {
    AOM_MOD_HOOK(get_zoom_scale, isLwsAnime, gameCamera, lwsModeAddr);
    int32_t isZoomCamera = is_view_angle_zoom_game_camera(gameCamera);
    if (isZoomCamera == 1) {
        if (isLwsAnime == 1) {
            return ::kernel::ps2mem::ps2ptr<::gamecore::LwsAnimeModeBase>(static_cast<std::uint32_t>(lwsModeAddr))
                ->zoomScale;
        } else {
            return static_cast<::gamecore::GameCamera*>(gameCamera)->controlBlock.modeLocalParam[15];
        }
    }
    return 1.0f;
}

// Exact port of adjust_params_by_velocity_ratio (RETAIL GAMECORE 0x401E3128), unnamed FUN_401e3128
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C49D8 -- the common param gates are at +0x68/+0x80
// UPGRADED: mods -- adjust_params_by_velocity_ratio is hookable
inline void adjust_params_by_velocity_ratio(float yawWeight, float pitchWeight, float* outYawWeight,
                                            float* outPitchWeight, float* velocity,
                                            const ::gamecore::CameraControlBlock* controlBlock) {
    AOM_MOD_HOOK(adjust_params_by_velocity_ratio, yawWeight, pitchWeight, outYawWeight, outPitchWeight, velocity,
                 controlBlock);
    const ::gamecore::SCameraModeCommonParam* const basePtr = controlBlock->commonParam.get();

    // Check if both fields are positive
    if ((0.0f < basePtr->followYawWeight) && (0.0f < basePtr->followPitchWeight)) {
        // Compute horizontal velocity squared (x^2 + z^2)
        float horizVelSq = velocity[0] * velocity[0] + velocity[2] * velocity[2];
        // Compute vertical velocity squared (y^2)
        float vertVelSq = velocity[1] * velocity[1];

        if ((0.0f < horizVelSq) || (0.0f < vertVelSq)) {
            if (vertVelSq < horizVelSq) {
                // Vertical is smaller, adjust outPitchWeight
                float ratio = ::manager::GAMEUTIL_get_dist_ratio(::vu0::ps2_div(vertVelSq, horizVelSq), 0.5f, 1.0f);
                *outPitchWeight = ratio * pitchWeight;
            } else {
                // Horizontal is smaller, adjust outYawWeight
                float ratio = ::manager::GAMEUTIL_get_dist_ratio(::vu0::ps2_div(horizVelSq, vertVelSq), 0.5f, 1.0f);
                *outYawWeight = ratio * yawWeight;
            }
        }
    }
}

// Exact port of getSignedInterpolation (RETAIL GAMECORE 0x401E2D00)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C48A8 -- the target visibility word is at +0x564
// UPGRADED: mods -- getSignedInterpolation is hookable
inline float getSignedInterpolation(float deltaTime, ::gamecore::CameraFollowRot* followRot,
                                    ::gamecore::CameraControlBlock* controlBlock) {
    AOM_MOD_HOOK(getSignedInterpolation, deltaTime, followRot, controlBlock);
    if (controlBlock->targetVisibility.visibleWord != 0) {
        deltaTime = -deltaTime;
    }
    return ::manager::GAMEUTIL_doit_interp_ratio_cntrl(deltaTime, reinterpret_cast<int32_t*>(followRot->visibleRatio));
}

// Exact port of applyFilteredYaw (RETAIL GAMECORE 0x401E2D20)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C48C8 -- the game camera's current mode is at +0x1360
// UPGRADED: mods -- applyFilteredYaw is hookable
inline float applyFilteredYaw(float deltaTime, ::gamecore::CameraFollowRot* followRot,
                              ::gamecore::GameCamera* gameCamera) {
    AOM_MOD_HOOK(applyFilteredYaw, deltaTime, followRot, gameCamera);
    if (gameCamera->curMode != ::gamecore::kGameCameraModeNormal) {
        deltaTime = -deltaTime;
    }
    return ::manager::GAMEUTIL_doit_interp_ratio_cntrl(deltaTime, reinterpret_cast<int32_t*>(followRot->modeRatio));
}

// Exact port of getSignedInterpolationByBit61 (RETAIL GAMECORE 0x401E2D48)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C48F0 -- the flag is the sign bit of the word at +0x3B0
// UPGRADED: mods -- getSignedInterpolationByBit61 is hookable
inline float getSignedInterpolationByBit61(float deltaTime, ::gamecore::CameraFollowRot* followRot,
                                           ::gamecore::CameraControlBlock* controlBlock) {
    AOM_MOD_HOOK(getSignedInterpolationByBit61, deltaTime, followRot, controlBlock);
    if (static_cast<int32_t>(controlBlock->camTarget.blendedMotionKind.motionFlags) >= 0) {
        deltaTime = -deltaTime;
    }
    return ::manager::GAMEUTIL_doit_interp_ratio_cntrl(deltaTime,
                                                       reinterpret_cast<int32_t*>(followRot->motionKindRatio));
}

// Exact port of getClampedValueFromBase (RETAIL GAMECORE 0x401E2D70)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4920 -- the common-param limit is at +0x150
// UPGRADED: mods -- getClampedValueFromBase is hookable
inline float getClampedValueFromBase(::gamecore::CameraControlBlock* controlBlock) {
    AOM_MOD_HOOK(getClampedValueFromBase, controlBlock);
    return ::manager::GAMEUTIL_get_dist_ratio(controlBlock->lookAtXZDist, 0.0f,
                                              controlBlock->commonParam->filterBaseDistToLookAt);
}

inline void projectDirectionOntoBasis(uint8_t* obj, uint8_t* vec1, uint8_t* vec2, uint8_t* outObj, uint32_t objHandle);
namespace gamecore {
inline void computeCameraVectorRotation(uint8_t* out_vec, ::gamecore::CameraFollowRot* output_struct, uint8_t* matrix,
                                        ::gamecore::CameraControlBlock* camera_struct);
}  // namespace gamecore
namespace manager {
struct DoubleSpringInterpCntrl3D;
inline float* reset_double_spring_interp_cntrl3D(DoubleSpringInterpCntrl3D& ctrl, const float* src);
inline void set_param_double_spring_interp_common(float springK_A, float maxSpeed_A, float springK_B, float maxSpeed_B,
                                                  float* params);
inline int GAMEUTIL_is_nearly_equal_zero3D(float epsilon, const float* vec);
inline int GAMEUTIL_is_nearly_equal_zero(float val, float epsilon);
inline float GAMEUTIL_convert_from_cos_to_linear_ratio(float angle);
inline void GAMEUTIL_get_direction_by_yaw(float yaw, float* outDir);
inline float GAMEUTIL_get_interp_value(float a, float b, float t);
inline int32_t GAMEUTIL_divide_yaw_pitch_dir(float* outYaw, float* outPitch, const float* dir);
inline float GAMEUTIL_get_yaw_by_direction(const float* dir);
inline float GAMEUTIL_get_pitch_radi(const float* dir);
inline float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);
inline float GAMEUTIL_increase_yaw_region(float currentYaw, float increment, float centreYaw, float width,
                                          int32_t allowCross);
}  // namespace manager
extern "C" void doit_double_spring_interp_cntrl3D(uint8_t* ctx, uint8_t* valVec, int mode, float springK);

// Exact port of updateFollowRotTargetSpring (RETAIL GAMECORE 0x401E2E28), unnamed FUN_401e2e28
// Name invented: not in the binary
// RETAIL-UPGRADE: retail-only (no PREVIEW twin) -- the follow-rot target spring CAM_doit_follow_rot drives
inline void updateFollowRotTargetSpring(::gamecore::CameraFollowRot* work, uint8_t* basisA, uint8_t* basisB,
                                        uint32_t targetObj, ::gamecore::CameraControlBlock* ctrl,
                                        ::gamecore::GameCamera* gameCam, float dt) {
    ::manager::DoubleSpringInterpCntrl3D* const springObj = &work->targetSpring;
    uint8_t* const goal = reinterpret_cast<uint8_t*>(work->springGoal);
    if (gameCam->curMode != ::gamecore::kGameCameraModeNormal) {
        ::manager::reset_double_spring_interp_cntrl3D(*springObj, ::ZeroVector);
        return;
    }
    ::projectDirectionOntoBasis(goal, basisA, basisB, reinterpret_cast<uint8_t*>(work), targetObj);
    const ::gamecore::SCameraModeCommonParam* const rec = ctrl->commonParam.get();
    const float k = rec->followTargetSpringK;
    ::manager::set_param_double_spring_interp_common(k, -1.0f, k * 0.5f, -1.0f, reinterpret_cast<float*>(springObj));
    doit_double_spring_interp_cntrl3D(reinterpret_cast<uint8_t*>(springObj), goal, 0, dt);
}

inline float compute2DDirectionAngle(const uint8_t* param1, uint8_t* param2);

// Exact port of computeFollowRotAimPoints (RETAIL GAMECORE 0x401E2EF8), unnamed FUN_401e2ef8
// Name invented: not in the binary
// RETAIL-UPGRADE: retail-only (no PREVIEW twin) -- the yaw and pitch aim points at work +0x180/+0x190
inline void computeFollowRotAimPoints(int32_t* yawActive, int32_t* pitchActive, ::gamecore::CameraFollowRot* work,
                                      ::gamecore::CameraControlBlock* ctrlObj, ::gamecore::GameCamera* gameCam,
                                      float dt) {
    using namespace vu0;
    const ::gamecore::SCameraModeCommonParam* const rec = ctrlObj->commonParam.get();
    const float blend = work->visibleWeight * work->modeWeight * work->motionKindWeight * work->lookAtDistWeight;
    float yawWeight = blend * rec->followYawWeight;      // sp+48
    float pitchWeight = blend * rec->followPitchWeight;  // sp+52
    alignas(16) float dir[4];                            // sp+0
    if (dt == 0.0f) {
        std::memcpy(dir, ::ZeroVector, 16);
    } else {
        std::memcpy(dir, work->targetSpring.value, 16);
    }
    adjust_params_by_velocity_ratio(yawWeight, pitchWeight, &yawWeight, &pitchWeight, dir, ctrlObj);
    alignas(16) float rotated[4];  // sp+16
    ::gamecore::computeCameraVectorRotation(reinterpret_cast<uint8_t*>(rotated), work, reinterpret_cast<uint8_t*>(dir),
                                            ctrlObj);
    yawWeight = yawWeight *
                compute2DDirectionAngle(reinterpret_cast<const uint8_t*>(rotated), reinterpret_cast<uint8_t*>(ctrlObj));

    const float kEps = 0x1.89374ap-9f;  // 0x3B449BA5
    uint8_t* const base = reinterpret_cast<uint8_t*>(&ctrlObj->camData[0].lookAt[0]);
    alignas(16) float off[4];  // sp+32
    store(off, vmulbc_xyz_x(load(rotated), qmtc2(yawWeight)));
    off[1] = 0.0f;
    *yawActive = (::manager::GAMEUTIL_is_nearly_equal_zero3D(kEps, off) == 0) ? 1 : 0;
    store(work->yawAimPos, vadd_xyz(load(base), load(off)));

    store(off, vmulbc_xyz_x(load(dir), qmtc2(pitchWeight)));
    off[0] = 0.0f;
    off[2] = 0.0f;
    *pitchActive = (::manager::GAMEUTIL_is_nearly_equal_zero(off[1], kEps) == 0) ? 1 : 0;
    store(work->pitchAimPos, vadd_xyz(load(base), load(off)));
    std::memcpy(work->lookAtPos, base, 16);
}

// Exact port of doitFollowRotAim (RETAIL GAMECORE 0x401DFC40), unnamed FUN_401dfc40
// Name invented: not in the binary
// RETAIL-UPGRADE: retail-only (no PREVIEW twin) -- CAM_doit_follow_rot's retail tail: turns the eye yaw/pitch toward the aim points
// UPGRADED: AOM_CAM_NO_RECENTER -- the eye yaw/pitch no longer turn toward the aim points, not while aiming
inline bool doitFollowRotAim(::gamecore::CameraFollowRot* work, ::gamecore::CameraControlBlock* ctrlObj,
                             ::gamecore::GameCamera* gameCam, float dt) {
    using namespace vu0;
    ::gamecore::CameraData* const eye = &ctrlObj->camData[1];
    ::gamecore::CameraData* const aim = &ctrlObj->camData[0];
    const ::gamecore::SCameraModeCommonParam* const rec = ctrlObj->commonParam.get();
    const float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35

    updateFollowRotTargetSpring(work, reinterpret_cast<uint8_t*>(&ctrlObj->camData[1].lookAt[0]),
                                reinterpret_cast<uint8_t*>(&ctrlObj->camData[0].lookAt[0]),
                                ctrlObj->camTarget.targetObj, ctrlObj, gameCam, dt);
    int32_t yawActive = 0;    // sp+48
    int32_t pitchActive = 0;  // sp+52
    computeFollowRotAimPoints(&yawActive, &pitchActive, work, ctrlObj, gameCam, dt);
    if (::gamecore::CameraOptionsBackend::holdsAngles(ctrlObj)) {
        yawActive = 0;
        pitchActive = 0;
    }

    bool moved = false;
    alignas(16) float toAim[4];  // sp+32
    if (yawActive == 1) {
        const vec4f d = load(work->yawAimPos);
        store(toAim, normalize3(vmove_xyz(d, vsub(d, load(eye->position)))));
        alignas(16) float yawDir[4];  // sp+0
        ::manager::GAMEUTIL_divide_yaw_pitch_dir(yawDir, nullptr, toAim);
        moved = true;
        const float targetYaw = ::manager::GAMEUTIL_get_yaw_by_direction(yawDir);
        const float width = rec->followYawRegionWidthDeg;
        if (width < 0.0f) {
            eye->yaw = targetYaw;
        } else {
            const float step = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(aim->yaw, targetYaw);
            eye->yaw =
                ::manager::GAMEUTIL_increase_yaw_region(aim->yaw, step, ctrlObj->defaultYaw, width * kDegToRad, 0);
        }
    }
    if (pitchActive == 1) {
        const vec4f d = load(work->pitchAimPos);
        store(toAim, normalize3(vmove_xyz(d, vsub(d, load(eye->position)))));
        alignas(16) float pitchDir[4];  // sp+16
        ::manager::GAMEUTIL_divide_yaw_pitch_dir(nullptr, pitchDir, toAim);
        const float targetPitch = ::manager::GAMEUTIL_get_pitch_radi(pitchDir);
        const float step = ::manager::GAMEUTIL_get_move_radi_from_pitch1_to_pitch2(aim->pitch, targetPitch);
        moved = true;
        eye->pitch = ::manager::GAMEUTIL_increase_pitch(aim->pitch, step, rec->followPitchUpperLimit * kDegToRad,
                                                        rec->followPitchLowerLimit * kDegToRad, nullptr, 0);
    }
    if (moved) {
        ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(eye->direction), eye->yaw,
                                                       eye->pitch);
    }
    return moved;
}

// Exact port of CAM_doit_follow_rot (RETAIL GAMECORE 0x401E1F90)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C3338 -- after the five filters it tail-calls doitFollowRotAim
// UPGRADED: mods -- CAM_doit_follow_rot is hookable
// UNRECOVERABLE: PS2 EABI draws the GPR and FP argument registers from independent pools, so
//   the position of the f12 float relative to the three GPRs in the C signature is not
//   decidable from the disassembly.  CHOICE: float first, matching every sibling in this file
//   (getSignedInterpolation / applyFilteredYaw / getSignedInterpolationByBit61 /
//   interpFilterAndApply all lead with their FP-pool arguments) and matching the sole call
//   site's existing GPR order in camera/update_camera_interpolation.h.
inline int32_t CAM_doit_follow_rot(float deltaTime, ::gamecore::CameraFollowRot* followRot,
                                   ::gamecore::CameraControlBlock* controlBlock, ::gamecore::GameCamera* gameCamera) {
    AOM_MOD_HOOK(CAM_doit_follow_rot, deltaTime, followRot, controlBlock, gameCamera);
    followRot->visibleWeight = getSignedInterpolation(deltaTime, followRot, controlBlock);
    followRot->modeWeight = applyFilteredYaw(deltaTime, followRot, gameCamera);
    followRot->motionKindWeight = getSignedInterpolationByBit61(deltaTime, followRot, controlBlock);
    followRot->lookAtDistWeight = getClampedValueFromBase(controlBlock);
    updateParametersByObjectType(deltaTime, followRot, controlBlock);
    return doitFollowRotAim(followRot, controlBlock, gameCamera, deltaTime);
}

// Exact port of interpFilterAndApply (PREVIEW GAMECORE 0x401C4948)
// Name invented: not in the binary
// UPGRADED: mods -- interpFilterAndApply is hookable
inline void interpFilterAndApply(float hopeValue, float deltaTime, std::uint8_t* ratioCntrl, std::uint8_t* valueCntrl) {
    AOM_MOD_HOOK(interpFilterAndApply, hopeValue, deltaTime, ratioCntrl, valueCntrl);
    if (::manager::GAMEUTIL_get_hope_value_interp_value_cntrl(reinterpret_cast<const uint8_t*>(valueCntrl)) !=
        hopeValue) {
        ::manager::GAMEUTIL_reset_interp_ratio_cntrl(reinterpret_cast<int32_t*>(ratioCntrl));
        ::manager::GAMEUTIL_set_param_interp_ratio_cntrl(reinterpret_cast<uint8_t*>(ratioCntrl), 0.0f, 1.0f);
    }
    ::manager::GAMEUTIL_doit_interp_ratio_cntrl(  // 401c49a4 jal 0x40007f50
        deltaTime, reinterpret_cast<int32_t*>(ratioCntrl));
    ::manager::GAMEUTIL_doit_interp_value_cntrl(  // 401c49cc j 0x402090f8
        reinterpret_cast<uint8_t*>(valueCntrl), reinterpret_cast<const uint8_t*>(ratioCntrl), hopeValue);
}

// Exact port of getDirectionalSpeed (PREVIEW GAMECORE 0x401C4BD8)
// Name invented: not in the binary
// UPGRADED: mods -- getDirectionalSpeed is hookable
inline float getDirectionalSpeed(float speed, uintptr_t positiveCntrlAddr, uintptr_t negativeCntrlAddr) {
    AOM_MOD_HOOK(getDirectionalSpeed, speed, positiveCntrlAddr, negativeCntrlAddr);
    if (speed == 0.0f) {
        return 0.0f;
    }

    float interpValue;
    if (0.0f < speed) {
        interpValue = ::manager::GAMEUTIL_get_interp_value_interp_value_cntrl(  // 401c4c04
            reinterpret_cast<const uint8_t*>(positiveCntrlAddr));
    } else {
        interpValue = ::manager::GAMEUTIL_get_interp_value_interp_value_cntrl(  // 401c4c18
            reinterpret_cast<const uint8_t*>(negativeCntrlAddr));
    }
    return ::manager::GAMEUTIL_mul_ratio(1, speed, interpValue);  // 401c4c34
}

// Exact port of updateCameraShakeEffect (RETAIL GAMECORE 0x401E3660)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4F88 -- the cameraman timer is at +0x37C4
// UPGRADED: mods -- updateCameraShakeEffect is hookable
inline void updateCameraShakeEffect(uintptr_t cameramanAddr, int64_t restartDisplay) {
    AOM_MOD_HOOK(updateCameraShakeEffect, cameramanAddr, restartDisplay);
    ::gamecore::Cameraman* const cameraman = reinterpret_cast<::gamecore::Cameraman*>(cameramanAddr);
    alignas(16) uint8_t printCtx[64] = {};  // sp+0..0x3F

    if (restartDisplay == 0) {
        cameraman->targetNameDispTime = cameraman->targetNameDispTime - (gcGlobal()->systemDelta);
    } else {
        cameraman->targetNameDispTime = 2.0f;
    }

    if (0.0f < cameraman->targetNameDispTime) {
        ::kernel::iosDlPushLayer(3);
        // -0.19999999f (0xBE4CCCCC) is an immediate; the height scale beside it is a memory read.
        float textX = static_cast<float>(::kernel::getDrawScreenWidth()) * -0.19999999f;              // mul.s f21
        float textY = static_cast<float>(::kernel::getDrawScreenHeight()) * kCameraShakeHeightScale;  // mul.s f20
        uint64_t targetChara = static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cameraman->curCameraTarget)))));

        if (targetChara == 0) {
            ::manager::iosInitKPrintfContext(textX, textY, 1.0f, 0.59999996f, 0.59999996f, 1.0f, printCtx, 0, 1);
        } else {
            ::manager::iosInitKPrintfContext(textX, textY, 0.59999996f, 0.59999996f, 1.0f, 1.0f, printCtx, 0, 1);
        }

        ::manager::iosSetKPrintfLocateContext(textX, textY, *reinterpret_cast<::manager::KPrintfContext*>(printCtx));
        ::manager::LayoutClass* targetLayout = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cameraman->curCameraTarget)));
        ::manager::kprintfContext(
            printCtx,
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strCameraTargetFmt)),
            reinterpret_cast<const char*>(static_cast<uintptr_t>(targetLayout->name.addr)));
        ::kernel::iosDlPopLayer();
    }
}

#include "../../kernel/math/vu0_intrinsics.h"

// Exact port of updatePositionTracking (RETAIL GAMECORE 0x401E2678)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4198 -- retail control block +0x1838 and +0x23C
// UPGRADED: mods -- updatePositionTracking is hookable
inline void updatePositionTracking(uint8_t* warpWork, ::gamecore::CameraControlBlock* controlBlock) {
    AOM_MOD_HOOK(updatePositionTracking, warpWork, controlBlock);
    using namespace vu0;
    ::gamecore::CameraWarpCntrl* const warp = reinterpret_cast<::gamecore::CameraWarpCntrl*>(warpWork);

    int32_t trigger = controlBlock->collisionWarped;
    uint32_t entityHandle = controlBlock->camTarget.targetObj;

    if (trigger == 1) {
        // Activate tracking: store current entity position
        warp->trackingActive = 1;

        ::manager::LayoutClass* entityPtr =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entityHandle)));
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        uint8_t* sourcePos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(entityPtr->posPtr.addr));

        // Load 16 bytes (vec4) from entity position to warpWork+0x30
        vec4f position = load(sourcePos);
        store(warp->trackedPos, position);
    } else {
        // Check if tracking is active
        if (warp->trackingActive != 1) {
            return;
        }

        // Get threshold from GAMEUTIL_get_object_move_noise
        float threshold = ::gamecore::GAMEUTIL_get_object_move_noise(
            reinterpret_cast<const void*>(static_cast<uintptr_t>(entityHandle)));

        ::manager::LayoutClass* entityPtr =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entityHandle)));
        uint8_t* currentPosPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(entityPtr->posPtr.addr));

        // Load current and stored positions
        vec4f currentPos = load(currentPosPtr);
        vec4f storedPos = load(warp->trackedPos);

        // VU0: compute distance squared
        // vsub.xyzw vf7, vf5, vf6
        vec4f diff;
        diff.x = currentPos.x - storedPos.x;
        diff.y = currentPos.y - storedPos.y;
        diff.z = currentPos.z - storedPos.z;
        diff.w = currentPos.w - storedPos.w;

        // vmul.xyz vf7, vf7, vf7  (square components)
        vec4f diffSq;
        diffSq.x = diff.x * diff.x;
        diffSq.y = diff.y * diff.y;
        diffSq.z = diff.z * diff.z;

        // vaddbc.x.y vf7, vf7, vf7  (sum y into x)
        // vaddbc.x.z vf7, vf7, vf7  (sum z into x)
        float distSq = diffSq.x + diffSq.y + diffSq.z;

        // Square the threshold for comparison
        float thresholdSq = threshold * threshold;

        // Check if distance squared >= threshold squared
        if (thresholdSq <= distSq) {
            // Distance exceeded, clear tracking flag
            warp->trackingActive = 0;
        }
    }
}

// Exact port of compute2DDirectionAngle (RETAIL GAMECORE 0x401E3230), unnamed FUN_401e3230
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4AE0 -- the interp base is common param +0x6C
// UPGRADED: mods -- compute2DDirectionAngle is hookable
inline float compute2DDirectionAngle(const uint8_t* param1, uint8_t* param2Raw) {
    AOM_MOD_HOOK(compute2DDirectionAngle, param1, param2Raw);
    ::gamecore::CameraControlBlock* const param2 = reinterpret_cast<::gamecore::CameraControlBlock*>(param2Raw);
    using namespace vu0;

    // Build input vector from param1 components
    vec4f inputVec;
    inputVec.x = *reinterpret_cast<const float*>(param1 + 0);
    inputVec.y = 0.0f;
    inputVec.z = *reinterpret_cast<const float*>(param1 + 8);
    inputVec.w = 0.0f;

    // 0x401c4b28 `sd v0,0(sp)` / 0x401c4b30 `sd v1,8(sp)` copy the quad from sp+16 to sp+0,
    // and 0x401c4b2c's a0 AND a2 are both sp -- the normalize is IN PLACE.  a1 is zero
    // (0x401c4b04 `daddu a1,zero,zero`), so the length is not stored.
    vec4f normIn = inputVec;
    int checkResult = ::manager::GAMEUTIL_check_and_get_normalize_vector(reinterpret_cast<float*>(&normIn), nullptr,
                                                                         reinterpret_cast<const float*>(&normIn));

    // If check fails, return 1.0
    if (checkResult != 1) {
        return 1.0f;
    }

    // Call function with param2 offset (0x000061a0)
    float param2Value = param2->camData[1].yaw;
    vec4f normalizedVec;
    ::manager::GAMEUTIL_get_direction_by_yaw(param2Value, reinterpret_cast<float*>(&normalizedVec));

    // 0x401c4b4c `lqc2 vf5,0(sp)`  -- sp+0 is the NORMALIZED input, not the raw one
    // 0x401c4b50 `lqc2 vf6,0(s0)`  -- s0 = sp+16, overwritten above by get_direction_by_yaw
    vec4f vf5 = normIn;
    vec4f vf6 = normalizedVec;

    // vaddbc.x.w vf7,vf0,vf0 → vf7.x = 0.0 + 1.0
    vec4f vf7;
    vf7.x = 1.0f;

    // vmul.xyz vf6,vf5,vf6 → vf6.xyz = vf5.xyz * vf6.xyz
    vf6.x = vf5.x * vf6.x;
    vf6.y = vf5.y * vf6.y;
    vf6.z = vf5.z * vf6.z;

    float dotProduct = vf6.x + vf6.y + vf6.z;

    // Extract to GPR: qmfc2 v0,vf6 → v0 = vf6.x
    float angleInput = -dotProduct;  // neg.s f12,f12

    // Call acos-like function (0x00004d30)
    float angle = ::manager::GAMEUTIL_convert_from_cos_to_linear_ratio(angleInput);

    float clampedAngle = ::manager::GAMEUTIL_get_dist_ratio(angle, 0x1.999998p-2f, 1.0f);  // f13 = 0x3ecccccc = 0.4f

    const ::gamecore::SCameraModeCommonParam* baseObj = param2->commonParam.get();
    float baseValue = baseObj->followYawDirScale;
    float result = ::manager::GAMEUTIL_get_interp_value(baseValue, 1.0f, clampedAngle);

    return result;
}

// Exact port of collectValidTargetThreads (PREVIEW GAMECORE 0x401C4508)
// Name invented: not in the binary
// UPGRADED: mods -- collectValidTargetThreads is hookable
inline void collectValidTargetThreads(int32_t* countPtr, uintptr_t* arrayPtr) {
    AOM_MOD_HOOK(collectValidTargetThreads, countPtr, arrayPtr);
    uintptr_t threadObj = static_cast<uintptr_t>(::gamecore::GAMEUTIL_get_boss_obj());

    // Initialize count to 0
    *countPtr = 0;

    // If thread object is null, exit
    if (threadObj == 0) {
        return;
    }

    // Get layout class from thread object (0x4006f1a0)
    ::manager::LayoutClass* aiWork =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(threadObj)));

    // Check if field at +0x1a8 (offset 424) exists
    uintptr_t field1a8 = aiWork->cameraTargetParams.addr;  // 401c4540 lw
    if (field1a8 == 0) {
        return;
    }

    // Check if field +0x1a8->+4 exists
    uintptr_t field1a8_4 = static_cast<uint32_t>(
        reinterpret_cast<const ::manager::CameraTargetParams*>(field1a8)->obstacleAvoidParam);  // 401c454c lw
    if (field1a8_4 == 0) {
        return;
    }

    // Store thread object in array at current count index
    int32_t currentCount = *countPtr;
    arrayPtr[currentCount] = threadObj;

    // Increment count
    *countPtr = currentCount + 1;
}

inline int32_t is_reset_or_lws_movie_or_cutout_game_camera(char* gameCam);

// Exact port of CAM_doit_obstacle_avoid_cntrl (PREVIEW GAMECORE 0x401C0908)
// UPGRADED: mods -- CAM_doit_obstacle_avoid_cntrl is hookable
// UNRECOVERABLE: PS2 EABI draws the GPR and FP argument pools independently, so the source
// order of the f12 float against a0/a1/a2 is not decidable from the code.  CHOICE (a choice,
// not a derived fact): float first, matching the address-adjacent sibling
// CAM_doit_view_cut_avoid_cntrl (0x401C0770),
// which has the identical f12+a0..a2 register shape.  No call site exists in the tree yet.
//
// avoidWork layout (all five words are written by this function):
//   [0] currently tracked target object   [1] float distance   [2] float hold timer
//   [3] "distance rose this frame" flag   [4] float running max distance
inline void CAM_doit_obstacle_avoid_cntrl(float deltaTime, int32_t* avoidWork, int32_t camWork, char* gameCam) {
    AOM_MOD_HOOK(CAM_doit_obstacle_avoid_cntrl, deltaTime, avoidWork, camWork, gameCam);
    float* avoidF = reinterpret_cast<float*>(avoidWork);

    // 0x401C0948..0x401C0974
    if (is_reset_or_lws_movie_or_cutout_game_camera(gameCam) == 1) {
        avoidWork[4] = 0;
        avoidWork[0] = 0;
        avoidWork[1] = 0;
        avoidWork[2] = 0;
        avoidWork[3] = 0;
        return;
    }

    int32_t count = 0;         // sp+0
    uintptr_t targetArray[1];  // sp+4  -- 0x401C4508 stores at most one entry, so count is 0 or 1
    int32_t foundFlags[2];     // sp+8 / sp+12
    foundFlags[0] = 0;         // 0x401C0988, the jal's delay slot -- runs before the call returns

    collectValidTargetThreads(&count, targetArray);

    for (int32_t i = 0; i < count; ++i) {
        bool handled = false;  // a1

        // 0x401C09A8..0x401C09B8: does the tracked target still appear in this frame's list?
        if (avoidWork[0] == static_cast<int32_t>(targetArray[i])) {
            ::manager::LayoutClass* const layoutObj =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(avoidWork[0])));
            uint8_t* layout = reinterpret_cast<uint8_t*>(layoutObj);
            uintptr_t attrBase = layoutObj->cameraTargetParams.addr;
            uint32_t* attr = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(
                reinterpret_cast<const ::manager::CameraTargetParams*>(attrBase)->obstacleAvoidParam)));
            const float* attrF = reinterpret_cast<const float*>(attr);

            float dist = computeClampedLookAtDistance(static_cast<uint64_t>(static_cast<uint32_t>(avoidWork[0])),
                                                      reinterpret_cast<uintptr_t>(layout), attr, camWork);

            int32_t flagValue;          // v0
            if (!(0.0f < avoidF[1])) {  // 0x401C09EC c.olt.s f21,f0 + bc1fl
                avoidF[1] = dist;
                avoidWork[2] = 0;
                flagValue = 1;
            } else if (avoidF[1] <= dist) {  // 0x401C09F8 c.ole.s f0,f2 + bc1tl
                avoidF[1] = dist;
                avoidWork[2] = 0;
                flagValue = 1;
            } else if (attrF[10] <= dist) {  // +0x28 release threshold
                avoidWork[2] = 0;
                flagValue = 1;
            } else {
                avoidF[2] += deltaTime;       // 0x401C0A14..0x401C0A1C
                if (attrF[11] < avoidF[2]) {  // +0x2C hold time
                    avoidF[1] = dist;
                }
                flagValue = 1;
            }
            foundFlags[0] = flagValue;  // s3 = s8, i.e. flag slot 0
            handled = true;
        }

        // 0x401C0A48..0x401C0AC0: not the tracked target -- claim the first free record.
        if (!handled) {
            int32_t* flagSlot = foundFlags;  // s3
            int32_t* rec = avoidWork;        // s1
            int32_t j = 0;                   // v1
            while (!(j > 0)) {               // 0x401C0A70 bgtz
                if (rec[0] != 0) {           // 0x401C0A84 bnel -- slot occupied
                    flagSlot += 1;           // delay slot, taken arm only
                    rec += 3;
                    j += 1;
                    continue;
                }
                uintptr_t target = targetArray[i];
                ::manager::LayoutClass* const layoutObj =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target)));
                uint8_t* layout = reinterpret_cast<uint8_t*>(layoutObj);
                uintptr_t attrBase = layoutObj->cameraTargetParams.addr;
                uint32_t* attr = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(
                    reinterpret_cast<const ::manager::CameraTargetParams*>(attrBase)->obstacleAvoidParam)));
                rec[0] = static_cast<int32_t>(target);  // 0x401C0AB0, the jal's delay slot
                float dist = computeClampedLookAtDistance(static_cast<uint64_t>(static_cast<uint32_t>(target)),
                                                          reinterpret_cast<uintptr_t>(layout), attr, camWork);
                rec[2] = 0;
                reinterpret_cast<float*>(rec)[1] = dist;
                flagSlot[0] = 1;  // s4
                break;
            }
        }
    }

    if (foundFlags[0] != 0) {
        avoidWork[4] = 0;  // 0x401C0AE8, delay slot, taken arm only
    } else {
        avoidWork[0] = 0;
        avoidWork[1] = 0;
        avoidWork[2] = 0;
        avoidWork[4] = 0;
    }

    // 0x401C0AFC..0x401C0B2C: running max, and "did it rise" into [3].
    float w1 = avoidF[1];
    float prev = avoidF[4];  // f2, from the plain bc1f's delay slot -- read on both arms
    float cur = prev;
    if (prev < w1) {
        avoidF[4] = w1;
        cur = w1;
    }
    avoidWork[3] = (prev < cur) ? 1 : 0;
}

// Exact port of computeAngularOffsetVU0 (RETAIL GAMECORE 0x401E2A70)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C4590 -- one multiply by the pi/180 word replaces pi then /180
// UPGRADED: mods -- computeAngularOffsetVU0 is hookable
inline void computeAngularOffsetVU0(uint8_t* resultObjRaw, ::gamecore::CameraControlBlock* transformObj,
                                    void* camObjPtr) {
    AOM_MOD_HOOK(computeAngularOffsetVU0, resultObjRaw, transformObj, camObjPtr);
    ::gamecore::CameraBaseLookAt* const resultObj = reinterpret_cast<::gamecore::CameraBaseLookAt*>(resultObjRaw);
    using namespace vu0;

    // Get object from ID
    uint32_t dataObj = get_camera_obj(camObjPtr);

    // 0x401C45C0/CC/D8: get_clip_screen's RESULT is the a0 of both accessors below.
    uint8_t* clipScreen = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(::manager::get_clip_screen(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(dataObj)))));

    float angleValue = ::manager::get_view_angle(clipScreen);
    float scaleValue = ::manager::get_aspect_ratio(clipScreen);

    // VU0: load position vectors
    vec4f pos1 = load(resultObj->lookAt);                  // +0x10
    vec4f pos2 = load(transformObj->camData[1].position);  // +0xa0 = 160
    vec4f diff = vsub(pos1, pos2);

    // Store difference temporarily
    uint8_t stackDiff[16];
    store(stackDiff, diff);

    // VU0: load rotation matrix (one row) from transformObj+0xc0
    vec4f rotationRow = load(transformObj->camData[1].direction);  // +0xc0 = 192

    // Reload difference vector
    vec4f diffVec = load(stackDiff);

    // VU0: compute dot product (matrix multiply, one component)
    // vaddbc.x.w vf7,vf0,vf0 → vf7.x = 1.0
    vec4f vf7;
    vf7.x = 1.0f;

    // vmul.xyz vf6,vf5,vf6 → component-wise multiply
    vec4f product;
    product.x = rotationRow.x * diffVec.x;
    product.y = rotationRow.y * diffVec.y;
    product.z = rotationRow.z * diffVec.z;

    float dotResult = product.x + product.y + product.z;

    const float degToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
    float angleRad = (angleValue * 0.5f) * degToRad;

    float sinValue = ::kernel::iosGetTanf(angleRad);

    // Multiply by dot result
    float finalOffset = sinValue * dotResult;

    // Store results
    resultObj->viewHalfHeight = finalOffset;
    resultObj->viewHalfWidth = scaleValue * finalOffset;
}

namespace gamecore {
inline float updateCameraLookAtVsOffset(::gamecore::CameraTargetOffset* a0, void* a1,
                                        ::gamecore::CameraControlBlock* a2, float f12);
}
extern "C" {
// UNRECOVERABLE: the pointer's POSITION -- independent GPR/FP argument pools on PS2 make
// (ptr, floats) and (floats, ptr) byte-identical.  CHOICE: pointer LAST, tie-broken on
// call-site consistency -- the only position with a definition behind it.
}
namespace manager {
inline int32_t GAMEUTIL_get_offset_position_by_option_space(float* outPos, const float* pos, const float* offset,
                                                            int32_t space, const float* axisX, const float* axisY,
                                                            const float* axisZ);
}

#include "cameraman_doit.h"
// === end transitional wrapper ===

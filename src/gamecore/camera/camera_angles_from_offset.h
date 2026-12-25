#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include "cameraman_struct.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "camera_targeting_state_struct.h"

// Resolved from initNicoEntity placeholder — unnamed GAMECORE statics in 0x401c4xxx range

// 0x401c4010 / 0x401c4020
namespace gamecore {
inline uint32_t isTargetOffsetType3or4(uint32_t offsetType);
inline uint32_t isTargetOffsetType1or2(uint32_t offsetType);
}

// 0x401c4030: ported as validateObjectTypeRange (global scope).
uint32_t validateObjectTypeRange(int32_t obj, const ::gamecore::CameraControlBlock* camWork);

namespace gamecore {

// Exact port of buildCameraBasisFromLookAt (RETAIL GAMECORE 0x401DF7B8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C0B68 -- the CAM target is at control block +0x23C
// UPGRADED: mods -- buildCameraBasisFromLookAt is hookable
inline void buildCameraBasisFromLookAt(uint8_t* obj, ::gamecore::CameraControlBlock* cam_data, int mode,
                                       float angle_param) {
    AOM_MOD_HOOK(buildCameraBasisFromLookAt, obj, cam_data, mode, angle_param);
    ::gamecore::CameraBaseLookAt* const objObj = reinterpret_cast<::gamecore::CameraBaseLookAt*>(obj);
    using namespace vu0;

    uint8_t* out_basis = obj;                                                            // s1
    uint8_t* out_at_20 = reinterpret_cast<uint8_t*>(&objObj->lookAtVelocity[0]);         // s4
    uint8_t* look_dir = reinterpret_cast<uint8_t*>(&cam_data->camData[1].direction[0]);  // s2 = s3 + 192

    uint8_t stack[208];
    uint8_t* stack_base = stack;
    uint8_t* stack_30 = stack + 0x30;
    uint8_t* stack_70 = stack + 0x70;
    uint8_t* stack_80 = stack + 0x80;

    // Get some initial data
    GAMEUTIL_get_camera_target_look_at_position(reinterpret_cast<float*>(stack_base), cam_data->camTarget.targetObj);

    const ::vu0::vec4f kZeroPoint = ::vu0::load(::ZeroPoint);
    const ::vu0::vec4f kZeroVector = ::vu0::load(::ZeroVector);

    if (mode == 1) {
        vec4f lookAt = load(stack_base);
        store(objObj->prevLookAt, kZeroPoint);  // dead store: overwritten below
        store(objObj->lookAt, kZeroPoint);      // dead store: overwritten below
        store(objObj->lookAtVelocity, kZeroVector);
        store(objObj->lookAt, lookAt);
        store(objObj->lookAtVelocityLocal, kZeroVector);
        reinterpret_cast<uint32_t&>(objObj->viewHalfHeight) = 0;
        reinterpret_cast<uint32_t&>(objObj->viewHalfWidth) = 0;
        store(objObj->prevLookAt, lookAt);
        return;
    }

    // Standard mode: build basis from look direction
    // Copy previous basis
    vec4f prev_up = load(objObj->lookAt);
    store(objObj->prevLookAt, prev_up);  // sq v0, 0(s1)
    vec4f from_stack = load(stack_base);
    store(objObj->lookAt, from_stack);  // sq v1, 16(s1)

    ::manager::GAMEUTIL_get_vector_velocity_by_diff_move3D(angle_param,                                // f12
                                                           reinterpret_cast<float*>(out_at_20),        // a0
                                                           reinterpret_cast<const float*>(out_at_20),  // a1
                                                           reinterpret_cast<const float*>(obj),        // a2
                                                           &objObj->lookAt[0]);                        // a3

    // ⚠ UNRECOVERABLE: the ORDER of the three GPR args versus the one FP arg is not
    // recoverable from PS2 code — EABI draws GPR and FP argument registers from
    // INDEPENDENT pools, so (ptr,ptr,int,float) and (float,ptr,ptr,int) compile to
    // byte-identical MIPS.  CHOICE: keep the existing definition's order
    // (outMat, axis, selector, angleRad).  TIE-BREAKER: that definition is the only
    // compiled body of 0x402AD650 in the tree, so every other spelling would have to
    // change it; this call site adapts instead.  (Both sites in this file now agree.)
    float roll_angle = cam_data->rollSpring.value;
    ::manager::iosRotMatrixAxis(reinterpret_cast<float*>(stack_30), reinterpret_cast<const float*>(look_dir), 1,
                                roll_angle);

    const ::vu0::vec4f kYUnitVector = ::vu0::load(::YUnitVector);
    vec4f vf5 = kYUnitVector;
    vec4f vf6 = load(look_dir);
    vec4f vf7 = cross3(vf5, vf6);  // vopmula + vopmsub
    vf7.w = 0.0f;                  // vsub.w vf7, vf7, vf7
    store(stack_70, vf7);          // sqc2 vf7, 0(s0)

    vf5 = load(stack_70);   // lqc2 vf5, 0(s0)
    vf5 = normalize3(vf5);  // 0x401c0c60-0x401c0c78
    store(stack_70, vf5);   // sqc2 vf5, 0(s0)

    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(reinterpret_cast<float*>(stack + 0x10)),
                                *reinterpret_cast<const ::kernel::Mat4*>(reinterpret_cast<const float*>(stack_30)),
                                *reinterpret_cast<const ::kernel::Mat4*>(reinterpret_cast<const float*>(stack_70)));

    // Compute up vector: cross(look_dir, right)
    vf5 = load(look_dir);    // lqc2 vf5, 0(s2)
    vf6 = load(stack_70);    // lqc2 vf6, 0(s0)
    vf7 = cross3(vf5, vf6);  // vopmula + vopmsub
    vf7.w = 0.0f;            // vsub.w vf7, vf7, vf7
    store(stack_80, vf7);    // sqc2 vf7, 0(a2)

    // 0x401c0cb0 — same callee (KERNEL 0x4000C940, same reloc sym_idx=3399);
    // a0=sp+32 (out), a1=sp+48 (rot matrix), a2=sp+128 (in-vector).
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(reinterpret_cast<float*>(stack + 0x20)),
                                *reinterpret_cast<const ::kernel::Mat4*>(reinterpret_cast<const float*>(stack_30)),
                                *reinterpret_cast<const ::kernel::Mat4*>(reinterpret_cast<const float*>(stack_80)));

    ::manager::getDivideVectorValue(
        &objObj->lookAtVelocityLocal[0], &objObj->lookAtVelocityLocal[1], &objObj->lookAtVelocityLocal[2],
        reinterpret_cast<const float*>(out_at_20), reinterpret_cast<const float*>(stack + 0x10),
        reinterpret_cast<const float*>(stack + 0x20), reinterpret_cast<const float*>(look_dir));
}

// Exact port of computeCameraAnglesFromOffset (RETAIL GAMECORE 0x401DBF98)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BDA80 -- target visibility at +0x520, pitch limit 0x3FBDE44E
// UPGRADED: mods -- computeCameraAnglesFromOffset is hookable
inline int computeCameraAnglesFromOffset(float* out_angle1, float* out_angle2, ::gamecore::CameraTargetLostAngle* obj,
                                         ::gamecore::CameraControlBlock* camera_work) {
    AOM_MOD_HOOK(computeCameraAnglesFromOffset, out_angle1, out_angle2, obj, camera_work);
    using namespace vu0;

    uint8_t* cam_vec = reinterpret_cast<uint8_t*>(&obj->lostDir[0]);  // v1 = a2 + 16
    uint8_t* pos_580 = reinterpret_cast<std::uint8_t*>(&camera_work->targetVisibility);
    uint8_t* pos_70 = reinterpret_cast<uint8_t*>(camera_work->camData[0].lookAt);  // s1 = a3 + 112

    float stack[20];
    uint8_t* stack_base = reinterpret_cast<uint8_t*>(stack);
    uint8_t* stack_20 = stack_base + 0x20;
    uint8_t* stack_10 = stack_base + 0x10;

    // Early exit if obj[0] == 0
    if (static_cast<uint32_t>(obj->attr) == 0) {
        return 0;
    }

    // Negate the input vector
    vec4f vf5 = load(cam_vec);        // lqc2 vf5, 0(v1)
    constexpr float neg_one = -1.0f;  // 0x401bdab8: lui at,0xbf80 -> 0xBF800000
    vec4f vf6{neg_one, 0, 0, 0};
    vec4f negated = vmulbc_x(vf5, vf6);  // vmulbc.xyz.x vf5, vf5, vf6
    store(stack_20, negated);            // sqc2 vf5, 0(s0)

    // Add to position
    vf5 = load(pos_580);
    vec4f vf6_add = load(stack_20);
    vf5 = vadd_xyz(vf5, vf6_add);
    store(stack_base, vf5);

    float angle_weight;  // sp+48
    float other_param;   // sp+52
    ::manager::GAMEUTIL_get_cross_position_coefficient_t_by_dist_factor(
        camera_work->camData[0].distance,             // f12 dist
        &angle_weight, &other_param,                  // a0, a1
        reinterpret_cast<const float*>(pos_70),       // a2 origin
        reinterpret_cast<const float*>(pos_580),      // a3 from
        reinterpret_cast<const float*>(stack_base));  // t0 to

    // Weighted interpolation (lerp): result = a*t + b*(1-t)
    vec4f vf7{angle_weight, 0, 0, 0};   // qmtc2 t0, vf7
    vec4f vf5_base = load(stack_base);  // lqc2 vf5, 0(sp)
    vec4f vf6_pos = load(pos_580);      // lqc2 vf6, 0(s2)

    // vf8.w = 1 - t
    vec4f vf8 = vsubbc_x(VF00, vf7);  // vsubbc.w.x vf8, vf0, vf7

    // ACC = vf5 * t
    vec4f acc = vmulabc_x(vf5_base, vf7);  // vmulabc.xyz.x ACC, vf5, vf7

    // vf5 = ACC + vf6 * (1-t)
    vf5 = vmaddbc_w(acc, vf6_pos, vf8);  // vmaddbc.xyz.w vf5, vf6, vf8
    store(stack_10, vf5);                // sqc2 vf5, 0(v1)

    // Compute difference vector
    vec4f vf5_diff = load(pos_70);
    vec4f vf6_interp = load(stack_10);
    vf5_diff = vsub(vf5_diff, vf6_interp);
    store(stack_20, vf5_diff);

    int test_result = ::manager::GAMEUTIL_check_and_get_normalize_vector(reinterpret_cast<float*>(stack_20), nullptr,
                                                                         reinterpret_cast<const float*>(stack_20));
    if (test_result != 1) {
        return 0;
    }

    ::manager::GAMEUTIL_get_yaw_pitch_by_direction(reinterpret_cast<float*>(stack_base + 56),
                                                   reinterpret_cast<float*>(stack_base + 60),
                                                   reinterpret_cast<const float*>(stack_20));

    float angle_y = *reinterpret_cast<float*>(stack_base + 60);
    constexpr float max_angle = 0x1.7bc89cp+0f;   // 0x3FBDE44E
    constexpr float min_angle = -0x1.7bc89cp+0f;  // 0xBFBDE44E
    if (angle_y > max_angle) {
        angle_y = max_angle;
    } else if (angle_y < min_angle) {
        angle_y = min_angle;
    }

    float angle_x = *reinterpret_cast<float*>(stack_base + 56);  // lwc1 f0,56(sp) @0x401bdbb0
    *out_angle1 = angle_x;
    *out_angle2 = angle_y;

    return 1;
}

// Exact port of isLookAtDistanceReachedUnlessLost (RETAIL GAMECORE 0x401E2650), unnamed FUN_401e2650
// Name invented: not in the binary
// RETAIL-UPGRADE: retail-only (no PREVIEW twin) -- the look-at distance test updateCameraLookAtVsOffset gained
inline bool isLookAtDistanceReachedUnlessLost(const ::gamecore::CameraControlBlock* camWork, float minDist) {
    if (camWork->targetVisibility.visibleWord != 0) {
        return false;
    }
    return minDist <= camWork->camData[1].distance;
}

// Exact port of updateCameraLookAtVsOffset (RETAIL GAMECORE 0x401DEAE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C0308 -- retail offsets; the distance tests go through isLookAtDistanceReachedUnlessLost
// UPGRADED: mods -- updateCameraLookAtVsOffset is hookable
inline float updateCameraLookAtVsOffset(::gamecore::CameraTargetOffset* targetOffset, void* targetingState,
                                        ::gamecore::CameraControlBlock* cameraWork, float camParam) {
    AOM_MOD_HOOK(updateCameraLookAtVsOffset, targetOffset, targetingState, cameraWork, camParam);
    using namespace vu0;

    uint8_t* s4 = reinterpret_cast<uint8_t*>(targetOffset);
    ::gamecore::CameraTargetOffset* const s4Obj = targetOffset;
    ::gamecore::CameraTargetingState* const state = static_cast<::gamecore::CameraTargetingState*>(targetingState);
    ::gamecore::CameraControlBlock* s1 = cameraWork;
    uint8_t* const camData1 = reinterpret_cast<std::uint8_t*>(&s1->camData[1]);
    uint8_t* const camDir = reinterpret_cast<uint8_t*>(&s1->camData[1].direction[0]);

    float f22 = camParam;

    float viewAngle = ::get_view_angle_camera_view_angle_cntrl(reinterpret_cast<const char*>(&s1->viewAngleCntrl));

    float f21 = 1.0f;

    // sp+16 = (0, 1, 0, 0)
    alignas(16) uint8_t spBuf1[16];
    std::memset(spBuf1, 0, 16);
    const uint32_t targetObj = s1->camTarget.targetObj;
    *reinterpret_cast<float*>(spBuf1 + 4) = 1.0f;

    alignas(16) uint8_t spBuf2[64];
    ::manager::iosRotMatrixAxis(reinterpret_cast<float*>(spBuf2), reinterpret_cast<const float*>(camDir), 1,
                                s1->rollSpring.value);

    float sideChangeAngle = 0.0f;

    alignas(16) uint8_t spVec1[16];
    {
        vec4f crossAB = cross3(load(::YUnitVector), load(camDir));
        store(spVec1, crossAB);
        store(spVec1, normalize3(load(spVec1)));
    }

    alignas(16) uint8_t spVec2[16];
    store(spVec2, cross3(load(camDir), load(spVec1)));

    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(reinterpret_cast<float*>(spBuf1)),
                                *reinterpret_cast<const ::kernel::Mat4*>(reinterpret_cast<const float*>(spBuf2)),
                                *reinterpret_cast<const ::kernel::Mat4*>(reinterpret_cast<const float*>(spVec2)));

    alignas(16) uint8_t spCamTgt[16];
    GAMEUTIL_get_camera_target_look_at_position(reinterpret_cast<float*>(spCamTgt), targetObj);

    uint8_t* vsOffset = reinterpret_cast<uint8_t*>(&s4Obj->lookAtVsOffset);
    ::manager::GAMEUTIL_set_parameter_look_at_vs_offset(state->vsOfstMinAngleDeg, state->vsOfstBlendStartDeg,
                                                        state->vsOfstBlendRangeDeg, state->vsOfstNearRatio, 1.0f,
                                                        reinterpret_cast<char*>(vsOffset));

    if (isTargetOffsetType3or4(static_cast<uint32_t>(state->offsetType)) == 1) {
        if (state->targetAcquired == 1) {
            if (isLookAtDistanceReachedUnlessLost(s1, 1.0f) == 1) {
                sideChangeAngle = 0x1.38c352p-1f;  // 0x3F1C61A9
            }
            uint32_t needDirRatio = validateObjectTypeRange(static_cast<int32_t>(targetObj), s1);
            ::manager::GAMEUTIL_set_need_dir_ratio_flag_look_at_vs_offset(reinterpret_cast<char*>(vsOffset),
                                                                          static_cast<int32_t>(needDirRatio));
            ::manager::GAMEUTIL_set_enable_side_change_angle_look_at_vs_offset(sideChangeAngle,
                                                                               reinterpret_cast<char*>(vsOffset));
            // UNRECOVERABLE: the ORDER of the 7 GPR args relative to the 2 FP args is not
            // recoverable from PS2 code -- EABI draws GPR and FP argument registers from
            // INDEPENDENT pools, so every interleaving compiles to byte-identical MIPS.
            // CHOICE: both FP args first, then a0..t2 in register order.  TIE-BREAKER: this file
            // holds ALL THREE call sites of this two-function family, so FP-first keeps the three
            // sites mutually consistent so one declaration can serve them all.
            f21 = GAMEUTIL_doit_look_at_vs_offset(viewAngle, f22, vsOffset, camData1, camData1 + 0x20, spCamTgt,
                                                  reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(targetObj)),
                                                  reinterpret_cast<uint8_t*>(state->interestPos), spBuf1);
        }
        s4Obj->prevOffsetType = static_cast<uint32_t>(state->offsetType);
    } else {
        if (isTargetOffsetType1or2(static_cast<uint32_t>(state->offsetType)) != 1) {
            return ::vu0::ps2_fmul(f21, s4Obj->lookAtVsOffset.dirRatio);
        }

        {
            intptr_t s0_val = 1;
            alignas(16) uint8_t spVec3[16];  // sp+128

            if (state->offsetType == ::gamecore::kCameraTargetOffsetVsLocal) {
                ::manager::LayoutClass* obj = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(targetObj));
                vec4f ctrlPos = load(s4Obj->vsOfstCntrlPos);
                vec4f v2 = load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj->posPtr.addr)));
                store(spVec3, vmove_xyz(ctrlPos, vsub(ctrlPos, v2)));
                s0_val = ::manager::GAMEUTIL_check_and_get_normalize_vector(reinterpret_cast<float*>(spVec3), nullptr,
                                                                            reinterpret_cast<const float*>(spVec3));
            } else {
                ::manager::GAMEUTIL_get_local_directionZ(reinterpret_cast<float*>(spVec3),
                                                         static_cast<int32_t>(targetObj));
            }

            if (s0_val == 1) {
                float angleX, angleY;
                const int32_t r = ::manager::GAMEUTIL_get_yaw_pitch_by_direction(
                    &angleX, &angleY, reinterpret_cast<const float*>(spVec3));
                if (r == 1) {
                    const bool flag = (state->offsetType != s4Obj->prevOffsetType);

                    ::manager::doit_aim_angle_interp_cntrl(angleX, 0.0f, f22, s4Obj->aimYawCntrl, flag);
                    ::manager::doit_aim_angle_interp_cntrl(angleY, 0.0f, f22, s4Obj->aimPitchCntrl, flag);

                    alignas(16) uint8_t spVec4[16];  // sp+144
                    // UNRECOVERABLE: EABI draws GPR and FP argument registers from independent pools, so
                    // (out,yaw,pitch) and (yaw,pitch,out) compile to byte-identical MIPS.  CHOICE:
                    // (out,yaw,pitch).  TIE-BREAKER: it is the order the only body of
                    // GAMEUTIL_get_direction_by_yaw_pitch in the tree has.
                    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(spVec4),
                                                                   s4Obj->aimYawCntrl.currentAngle,
                                                                   s4Obj->aimPitchCntrl.currentAngle);

                    alignas(16) uint8_t spVec5[16];  // sp+160
                    {
                        vec4f a = load(spCamTgt);
                        store(spVec5, vmove_xyz(a, vsub(a, load(camData1))));
                    }

                    ::manager::GAMEUTIL_set_need_dir_ratio_flag_look_at_vs_offset(reinterpret_cast<char*>(vsOffset), 0);

                    if (isLookAtDistanceReachedUnlessLost(s1, 2.0f) == 1) {
                        alignas(16) uint8_t spWork[84];  // sp+176
                        std::memcpy(spWork, vsOffset, 84);

                        f21 = 0x1.38c352p+1f;  // 0x401C61A9
                        ::manager::GAMEUTIL_set_enable_side_change_angle_look_at_vs_offset(
                            f21, reinterpret_cast<char*>(spWork));

                        float f20_local = *reinterpret_cast<float*>(spWork);
                        float tmp = GAMEUTIL_doit_look_at_vs_offset_vec(
                            viewAngle, f22, spWork, reinterpret_cast<uint8_t*>(&s1->camData[1].direction[0]), spVec5,
                            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(targetObj)), spVec3, spBuf1);

                        if (::vu0::ps2_fmul(f20_local, tmp) <= 0.0f) {
                            sideChangeAngle = f21;
                        }
                    }

                    ::manager::GAMEUTIL_set_enable_side_change_angle_look_at_vs_offset(
                        sideChangeAngle, reinterpret_cast<char*>(vsOffset));
                    f21 = GAMEUTIL_doit_look_at_vs_offset_vec(
                        viewAngle, f22, vsOffset, reinterpret_cast<uint8_t*>(&s1->camData[1].direction[0]), spVec5,
                        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(targetObj)), spVec4, spBuf1);

                    s4Obj->prevOffsetType = static_cast<uint32_t>(state->offsetType);
                    return ::vu0::ps2_fmul(f21, s4Obj->lookAtVsOffset.dirRatio);
                }
            }
            if (state->offsetType != s4Obj->prevOffsetType) {
                s4Obj->prevOffsetType = 0;
            }
        }
    }
    return ::vu0::ps2_fmul(f21, s4Obj->lookAtVsOffset.dirRatio);
}

// Exact port of normalizeAndClampDirectionYawPitch (RETAIL GAMECORE 0x401DBD68)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BD850 -- the pitch limit is 0x3FBDE44E, two ulp above preview
// UPGRADED: mods -- normalizeAndClampDirectionYawPitch is hookable
// UNRECOVERABLE: the PS2 EABI draws GPR and FP argument registers from independent pools, so
//   the position of `defaultYaw` relative to the four pointers is not decidable from the
//   instruction stream.  CHOICE (and it is a choice): the four GPR arguments keep their
//   register order and the single FP argument goes last.  Tie-breaker -- there is exactly one
//   call site and it is itself unported, so no existing host caller constrains it, and
//   "GPRs then FPs" is what the sibling ports in this file use.
//
// The `sq`/`lq` pair moves all four lanes, so w is carried through from whatever
// GAMEUTIL_get_direction_by_yaw_pitch leaves at sp+0x0C -- it is NOT masked to xyz here.
inline int32_t normalizeAndClampDirectionYawPitch(void* dirOut, float* yawOut, float* pitchOut, const float* srcVec,
                                                  float defaultYaw) {
    AOM_MOD_HOOK(normalizeAndClampDirectionYawPitch, dirOut, yawOut, pitchOut, srcVec, defaultYaw);
    using namespace vu0;

    alignas(16) float dir[4];  // sp+0x00
    float yaw;                 // sp+0x10
    float pitch;               // sp+0x14

    // 0x401BD880: a0 = sp+0x00, a1 = 0, a2 = srcVec.
    if (::manager::GAMEUTIL_check_and_get_normalize_vector(dir, nullptr, srcVec) != 1) {
        return 0;  // 0x401BD894 -> 0x401BD920
    }

    // 0x401BD89C: a0 = &yaw, a1 = &pitch, a2 = the normalized vector.
    const int32_t converted = ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch, dir);

    const float kPitchLimit = 0x1.7bc89cp+0f;  // 0x3FBDE44E

    if (converted == 0) {  // 0x401BD8BC branch-likely
        yaw = defaultYaw;  // 0x401BD8C0
    }

    if (kPitchLimit < pitch) {  // 0x401BD8C8
        pitch = kPitchLimit;    // 0x401BD8D8
    }
    if (pitch < -kPitchLimit) {  // 0x401BD8DC
        pitch = -kPitchLimit;    // 0x401BD8EC
    }

    // 0x401BD8F4: rebuilds the direction from the (possibly defaulted) yaw and the clamped
    // pitch, writing over sp+0x00.
    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(dir), yaw, pitch);

    store(dirOut, load(dir));  // 0x401BD900 / 0x401BD90C
    *yawOut = yaw;             // 0x401BD910
    *pitchOut = pitch;         // 0x401BD918

    return 1;  // 0x401BD8FC
}

}  // namespace gamecore

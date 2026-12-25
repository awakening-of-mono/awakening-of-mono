#pragma once
#include "../../manager/collision/collision_point_struct.h"
#include "game_camera_struct.h"
#include "camera_decls.h"
#include "cameraman_struct.h"
#include "../../kernel/math/vu0_intrinsics.h"  // VU0 math for is_hit_cam_opt_leave_collision_attribute
#include "../../manager/collision/collision_and_character_includes.h"  // ClipCollisionDirectCallBack declaration
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/motion/motion_kind_struct.h"

float get_view_angle_camera_view_angle_cntrl(const char* viewAngleCntrl);
extern "C" void glDrawNull(const float* a0, const float* a1, uint64_t a2, float f12);

inline uint32_t CAM_get_target_obj(const void* obj);  // 0x401C26A0

namespace gamecore {
int32_t GAMEUTIL_is_boss_booting();  // GAMECORE 0x40109250
}
int32_t get_player_collision_group_cameraman(const char* cameraman);

namespace manager {
inline float GAMEUTIL_get_interp_value(float a, float b, float t);
}
namespace manager {
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);
inline float GAMEUTIL_get_interp_yaw(float yaw1, float yaw2, float t);
inline float GAMEUTIL_get_interp_pitch(float pitch1, float pitch2, float t);
inline int GAMEUTIL_check_and_get_normalize_vector(float* out, float* outLen, const float* in);
}
namespace kernel {
inline void GetQuaternionByEulerYXZ(float* q, float pitchX, float yawY, float rollZ);
}
namespace gamecore {  // body: camera/cam.h:406 (GAMECORE 0x401C1C78)
inline void CAM_get_camera_position_by_look_at(float distance, float* camPosOut, const float* direction,
                                               const float* lookAtPos);
}
// UNRECOVERABLE: the position of the `viewAngle` FLOAT relative to the four pointer arguments is
// not derivable from the disassembly.  PS2 EABI draws GPR and FP argument registers from
// independent pools, so `(char*, float*, float, float*, float*)` and
// `(uint32_t*, float, const void*, const void*, const void*)` compile to byte-identical PS2 code.
// The registers themselves are NOT in doubt (RETAIL 0x401D94A8..0x401D94BC): f12 = *(pauseRise +
// 0x48), a0 = cameraman, a1 = cameraPos (delay slot), a2/a3 = the two directions.
// CHOICE: float SECOND, matching the definition.  Tie-breaker: that is the order of the one
// compiled body and of the tree's other declaration of this address (follow_eye_solver.h),
// so this spelling was the only one out of step.
// The pools are NOT independent on the x64 host, so this choice does change generated code and
// every call site must agree with it -- the call below is reordered to match.
namespace gamecore {
inline void set_camera_parameter_cameraman(uint32_t* cameraman, float f_param, const void* eye, const void* dir,
                                           const void* up);
}
// for, PREVIEW GAMECORE 0x401BB1E0, is a real padded function entry that is ALREADY PORTED under

inline int32_t is_reset_or_lws_movie_or_cutout_game_camera(char* gameCam);
inline int32_t get_on_boss_camera_col_attr_camera_place_status(uint64_t* flagsOut,
                                                               const ::gamecore::CameraPlaceStatus* placeStatus);
inline int32_t is_hit_cam_opt_leave_collision_attribute(float* outHitPos, const float* posA, const float* posB,
                                                        const char* cameraman);
namespace gamecore {
inline int32_t GAMEUTIL_is_horse_obj_contact_ground(int32_t* outParam, int32_t contextId);
}

namespace gamecore {
inline int32_t player_collision_check_direct_water_surface_plus(void* resultOut, void* rayStart, void* rayEnd,
                                                                void* cameraman, intptr_t exceptionObj,
                                                                intptr_t addTarget);
}
inline uint32_t CAM_get_target_riding_obj(const void* obj);

// Exact port of camConditionGroundRaycast (RETAIL GAMECORE 0x401D86C0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BAAA0 -- the ray is player_collision_check_direct_water_surface_plus
// UPGRADED: mods -- camConditionGroundRaycast is hookable
inline int32_t camConditionGroundRaycast(int32_t* camEtcCond, int32_t targetObj, const int32_t* camTarget,
                                         char* targetWork) {
    AOM_MOD_HOOK(camConditionGroundRaycast, camEtcCond, targetObj, camTarget, targetWork);
    alignas(16) uint8_t hitRecord[0x50];
    alignas(16) float sp50[4];
    alignas(16) float sp60[4];
    ::gamecore::CameraEtcCondition* const cond = reinterpret_cast<::gamecore::CameraEtcCondition*>(camEtcCond);

    const int32_t onHorse = ::gamecore::GAMEUTIL_is_horse_obj_contact_ground(nullptr, targetObj);

    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));
    const float* srcPos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layoutClass->posPtr.addr));

    float* rayStart = sp50;
    float* rayEnd = sp60;
    for (int32_t i = 0; i < 4; ++i) {
        rayEnd[i] = srcPos[i];
        rayStart[i] = srcPos[i];
    }

    float drop;
    if (cond->offGround == 1) {
        drop = (onHorse == 1) ? 2.0f : 1.0f;
    } else {
        drop = (onHorse == 1) ? 3.5f : 2.5f;
    }
    rayEnd[1] -= drop;

    const uint32_t ridingObj = ::CAM_get_target_riding_obj(camTarget);

    const int32_t hit = ::gamecore::player_collision_check_direct_water_surface_plus(
        hitRecord, rayStart, rayEnd, targetWork, static_cast<intptr_t>(ridingObj), 1);

    cond->offGround = static_cast<int32_t>(hit != 1);
    return cond->offGround;
}

// Global data
extern float g_pauseRiseTimeThreshold;

// Exact port of resetCameraEtcConditionLeaveHold (RETAIL GAMECORE 0x401D86A0)
// Name invented: not in the binary
inline void resetCameraEtcConditionLeaveHold(int32_t* camEtcCond) {
    ::gamecore::CameraEtcCondition* const cond = reinterpret_cast<::gamecore::CameraEtcCondition*>(camEtcCond);
    cond->leaveHit = 0;
    cond->leaveHoldTime = 0.0f;
    std::memcpy(cond->leaveHitPos, ::ZeroPoint, 16);
    cond->leavePosUsed = 0;
}

// Exact port of doit_camera_etc_condition (RETAIL GAMECORE 0x401D8350)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BA858 -- the leave hit latches; a 30 s timer on the parent collision releases it
// UPGRADED: mods -- doit_camera_etc_condition is hookable
// UNRECOVERABLE: where the float sits among the three pointers. PS2 EABI draws GPR and FP argument
// registers from independent pools, so every order that keeps a0..a2 in sequence compiles to the
// same code. CHOICE: the float first. Tie-breaker: the sibling doit_camera_default_angle and
// doit_camera_dist_to_look_at spell it first, and the only call site (camera_mode_condition_matcher.h)
// is written to agree.
inline void doit_camera_etc_condition(float deltaTime, int32_t* camEtcCond, char* gameCam, char* targetWork) {
    AOM_MOD_HOOK(doit_camera_etc_condition, deltaTime, camEtcCond, gameCam, targetWork);
    ::gamecore::CameraEtcCondition* const cond = reinterpret_cast<::gamecore::CameraEtcCondition*>(camEtcCond);
    if (is_reset_or_lws_movie_or_cutout_game_camera(gameCam) == 1) {
        cond->offGround = 0;
        cond->horseOnGround = 0;
        cond->onBossCamColl = 0;
        resetCameraEtcConditionLeaveHold(camEtcCond);
        return;
    }

    ::gamecore::CameraControlBlock* const ctrl = &reinterpret_cast<::gamecore::GameCamera*>(gameCam)->controlBlock;
    int32_t* camTarget = reinterpret_cast<int32_t*>(&ctrl->camTarget);
    int32_t targetObj = static_cast<int32_t>(CAM_get_target_obj(camTarget));
    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));
    camConditionGroundRaycast(camEtcCond, targetObj, camTarget, targetWork);

    ::manager::LayoutClass* lc = layoutClass;
    const float* posA = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(lc->prevPosPtr.addr));
    const float* posB = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(lc->posPtr.addr));
    alignas(16) float hitPos[4];
    if (is_hit_cam_opt_leave_collision_attribute(hitPos, posA, posB, targetWork) == 1) {
        if (cond->leaveHit != 1) {
            cond->leaveHit = 1;
            std::memcpy(cond->leaveHitPos, hitPos, 16);
            cond->leavePosUsed = 0;
        }
        cond->leaveHoldTime = 0.0f;
    } else if (cond->leaveHit != 1) {
        resetCameraEtcConditionLeaveHold(camEtcCond);
    } else {
        const int32_t motionKind = ::manager::GAMEUTIL_get_motion_kind(targetObj);
        uint64_t parentAttr = 0;
        if (motionKind != 0 &&
            static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(motionKind))->motionType) !=
                4 &&
            ::manager::GAMEUTIL_get_parent_collision_attribute(
                &parentAttr, static_cast<uint64_t>(static_cast<int64_t>(targetObj))) == 1) {
            float held = cond->leaveHoldTime + deltaTime;
            cond->leaveHoldTime = held;
            if (30.0f <= held) {
                resetCameraEtcConditionLeaveHold(camEtcCond);
            }
        }
    }

    cond->horseOnGround = ::gamecore::GAMEUTIL_is_horse_obj_contact_ground(nullptr, targetObj);

    uint64_t placeFlags = 0;
    int32_t onBoss = get_on_boss_camera_col_attr_camera_place_status(&placeFlags, &ctrl->placeStatus);
    cond->onBossCamColl = (onBoss == 1 && (placeFlags & 1) != 0) ? onBoss : 0;
}

extern "C" std::int32_t (*aomcc_clip_ccdFilterFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*,
                                                                          void*);  // link/bridges/aomcc_dispatch.h

// Exact port of is_hit_cam_opt_leave_collision_attribute (PREVIEW GAMECORE 0x401B81B8):
// UPGRADED: mods -- is_hit_cam_opt_leave_collision_attribute is hookable
inline int32_t is_hit_cam_opt_leave_collision_attribute(float* outHitPos, const float* posA, const float* posB,
                                                        const char* cameraman) {
    AOM_MOD_HOOK(is_hit_cam_opt_leave_collision_attribute, outHitPos, posA, posB, cameraman);
    using namespace vu0;

    // Local buffers: direction(sp+128), startPt(sp+96), endPt(sp+112), outResult(sp+16)
    alignas(16) float direction[4];
    alignas(16) float startPt[4];
    alignas(16) float endPt[4];
    alignas(16) uint8_t outResult[0x50];  // ClipCollisionDirectCallBack output, hit pos at +0x40

    // vf5 = posB; vf6 = posA; vf5.xyz = posB - posA
    vec4f vf5 = load(posB);
    vec4f vf6 = load(posA);
    vf5 = vmove_xyz(vf5, vsub(vf5, vf6));
    store(direction, vf5);

    // Compute length = sqrt(dir.x^2 + dir.y^2 + dir.z^2) via dot product in W
    vec4f vf7 = load(direction);
    vf7 = vmove_xyz(vf7, vmul(vf7, vf7));  // squared components
    vf7.w = vmaddbc_z(vmaddabc_y(vmulabc_x(VF00, vf7), VF00, vf7), VF00, vf7)
                .w;  // vmulabc.w.x ; vmaddabc.w.y ; vmaddbc.w.z
    float lenSq = vf7.w;
    float length = ::vu0::vsqrt(lenSq);  // 0x401B81FC vsqrt Q,vf7w

    // scaleFactor = 0.5f / length
    float scaleFactor = ::vu0::ps2_div(0.5f, length);

    // Scale direction by scaleFactor
    vf5 = load(direction);
    vec4f vf6_scale = {scaleFactor, scaleFactor, scaleFactor, scaleFactor};
    vf5 = vmulbc_xyz_x(vf5, vf6_scale);  // vf5.xyz *= scaleFactor
    store(direction, vf5);

    // startPt = posA - scaledDir
    vec4f vfA = load(posA);
    vec4f vfDir = load(direction);
    vec4f vfStart = vmove_xyz(vfA, vsub(vfA, vfDir));
    store(startPt, vfStart);

    // endPt = posB + scaledDir
    vec4f vfB = load(posB);
    vec4f vfEnd = vadd_xyz(vfB, vfDir);
    store(endPt, vfEnd);

    // Get collision group
    int32_t collGroup = ::get_player_collision_group_cameraman(cameraman);

    // t0 = 0x401B8AA8 (sect=1 reloc 0x401B8264/8278); t3 = the MANAGER import named
    // CollisionPlaneJudgeCallbackCameraLeave (0x401B8268/827C), preview 0x4029E9C8.
    std::int64_t result = ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(outResult), startPt, endPt, collGroup,
        aomcc_clip_ccdFilterFn(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::checkNoTarget)),  // checkNoTarget
        nullptr,                                                                                       // preCb
        nullptr,                                                                                       // sweepCb
        aomcc_clip_ccdRecFn(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                CollisionPlaneJudgeCallbackCameraLeave)),  // CollisionPlaneJudgeCallbackCameraLeave
        nullptr                                            // userArg
    );

    // If hit (result == 1), copy hit position from outResult+0x40 to outHitPos
    if (result == 1) {
        const float* hitPos = reinterpret_cast<const ::manager::CollisionPoint*>(outResult)->hitPoint;
        outHitPos[0] = hitPos[0];
        outHitPos[1] = hitPos[1];
        outHitPos[2] = hitPos[2];
        outHitPos[3] = hitPos[3];
    }

    return static_cast<int32_t>(result);
}

// Exact port of checkNoTarget (PREVIEW GAMECORE 0x401B8AA8)
// Name invented: not in the binary
// UPGRADED: mods -- checkNoTarget is hookable
// The per-object filter is_hit_cam_opt_leave_collision_attribute passes as filterCb above.
//   jal GetCharacterClass with a0 FORWARDED (nop delay); sltiu v0,v0,1 →
//   returns 1 when the handle resolves to NO character class.
inline int32_t checkNoTarget(int32_t objHandle) {
    AOM_MOD_HOOK(checkNoTarget, objHandle);
    return (::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle))) == 0) ? 1
                                                                                                                    : 0;
}

// Exact port of is_pass_camera_etc_condition (RETAIL GAMECORE 0x401D8508)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BA990 -- a thirteenth condition: 7 and 4 both pass
// UPGRADED: mods -- is_pass_camera_etc_condition is hookable
inline int32_t is_pass_camera_etc_condition(uint32_t conditionId, int32_t etcCondWork) {
    AOM_MOD_HOOK(is_pass_camera_etc_condition, conditionId, etcCondWork);
    if (conditionId >= 13)
        return 0;

    // a1, a flat 32-bit PS2 address widened to a host pointer.
    const int32_t* const work = ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(etcCondWork));
    const int32_t opflowAdvertiseDemoStat = ::opflowAdvertiseDemoStat();

    switch (conditionId) {
    case ::kCamEtcCondNever:
        return 0;
    case ::kCamEtcCondAlways:
        return 1;
    case ::kCamEtcCondNoGround:
        return work[0];
    case ::kCamEtcCondLeavePlane:
        return work[1];
    case ::kCamEtcCondBossBooting:
        return ::gamecore::GAMEUTIL_is_boss_booting();
    case ::kCamEtcCondPostBossDeadPlayable:
        return work[2];
    case ::kCamEtcCondHorseOnGround:
        return work[3];
    case ::kCamEtcCondHorseOffGround:
        return (work[3] == 0) ? 1 : 0;
    case ::kCamEtcCondAttractHorse:
        return (opflowAdvertiseDemoStat == 1) ? 1 : 0;
    case ::kCamEtcCondAttractKite:
        return (opflowAdvertiseDemoStat == 2) ? 1 : 0;
    case ::kCamEtcCondOnBoss:
        return work[4];
    case ::kCamEtcCondNotOnBoss:
        return (work[4] == 0) ? 1 : 0;
    default: {
        const int32_t first = is_pass_camera_etc_condition(::kCamEtcCondHorseOffGround, etcCondWork);
        if (first != 1) {
            return 0;
        }
        return (is_pass_camera_etc_condition(::kCamEtcCondBossBooting, etcCondWork) == first) ? 1 : 0;
    }
    }
}

// Exact port of set_post_boss_dead_playable_flag_camera_etc_condition (PREVIEW GAMECORE 0x401BAA50)
// UPGRADED: mods -- set_post_boss_dead_playable_flag_camera_etc_condition is hookable
inline void set_post_boss_dead_playable_flag_camera_etc_condition(void* cameraman, int32_t flag) {
    AOM_MOD_HOOK(set_post_boss_dead_playable_flag_camera_etc_condition, cameraman, flag);
    static_cast<::gamecore::GameCamera*>(get_game_camera(cameraman))->etcCondition.postBossDeadPlayable = flag;
}

inline int32_t (&s_vsOfstSegments)[10] =
    *reinterpret_cast<int32_t (*)[10]>(static_cast<std::uintptr_t>(cell::gamecore::vsOfstSegments));

// Exact port of get_nearest_camera_vs_ofst_cntrl_position (RETAIL GAMECORE 0x401D8EC8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BABC8 -- the near-entry bias is 64.0 (preview 225.0)
// UPGRADED: mods -- get_nearest_camera_vs_ofst_cntrl_position is hookable
inline int get_nearest_camera_vs_ofst_cntrl_position(float* outPos, const float* refPos, int checkNorm,
                                                     const float* inPos) {
    AOM_MOD_HOOK(get_nearest_camera_vs_ofst_cntrl_position, outPos, refPos, checkNorm, inPos);
    using namespace vu0;

    float bestDist = 3.4028235e38f;  // 0x7F7FFFFF, the rodata cell 0x40233714

    // Copy input position to local
    alignas(16) float localIn[4];
    localIn[0] = inPos[0];
    localIn[1] = inPos[1];
    localIn[2] = inPos[2];
    localIn[3] = inPos[3];

    bool found = false;

    for (int tableIdx = 0; tableIdx < 10; tableIdx++) {
        const int32_t segment = s_vsOfstSegments[tableIdx];  // 401bac38 lw s1,0(a2)
        if (segment == 0)
            continue;
        const ::kernel::SheetHeader* tablePtr =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(segment));

        int entryCount = static_cast<int>(tablePtr->count);
        if (entryCount <= 0)
            continue;

        const float* entriesBase = ::kernel::ps2mem::ps2ptr<const float>(tablePtr->dataAdrs);

        // Loop over entries (each is 3 floats = 12 bytes)
        for (int entryIdx = 0; entryIdx < entryCount; entryIdx++) {
            const float* entry = entriesBase + entryIdx * 3;

            // Copy entry to local with w=1
            alignas(16) float localEntry[4];
            localEntry[0] = entry[0];
            localEntry[1] = entry[1];
            localEntry[2] = entry[2];
            localEntry[3] = 1.0f;

            // Compute distance squared: refPos - localEntry
            vec4f vRef = load(refPos);
            vec4f vEntry = load(localEntry);
            vec4f vDiff = vsub(vRef, vEntry);

            // dot(vDiff, vDiff) = x*x + y*y + z*z
            float distSq = vDiff.x * vDiff.x + vDiff.y * vDiff.y + vDiff.z * vDiff.z;

            // If checkNorm, call GAMEUTIL_is_diff_nearly_equal_zero3D
            if (checkNorm == 1) {
                int isNearZero = ::manager::GAMEUTIL_is_diff_nearly_equal_zero3D(0x1.0624dcp-10f, localEntry, localIn);
                if (isNearZero == 1) {
                    distSq = distSq - 64.0f;
                    if (distSq < 0.0f)
                        distSq = 0.0f;
                }
            }

            // Update best if this is closer
            if (distSq < bestDist) {
                bestDist = distSq;
                found = true;
                // Copy entry position to output
                outPos[0] = localEntry[0];
                outPos[1] = localEntry[1];
                outPos[2] = localEntry[2];
                outPos[3] = localEntry[3];
            }
        }
    }

    return found;
}

// Exact port of disp_camera_vs_ofst_cntrl_position (PREVIEW GAMECORE 0x401BAD90):
// UPGRADED: mods -- disp_camera_vs_ofst_cntrl_position is hookable
// UNRECOVERABLE: the order of a0 (drawMode) and f12 (alpha) -- independent EABI pools, and no
// caller in the preview image.  CHOICE: GPR first, the order glDrawNull's family carries.
inline void disp_camera_vs_ofst_cntrl_position(std::uint64_t drawMode, float alpha) {
    AOM_MOD_HOOK(disp_camera_vs_ofst_cntrl_position, drawMode, alpha);
    alignas(16) float color[4] = {1.0f, 0.5f, 0.5f, alpha};  // sp+0

    for (int segIdx = 0; segIdx < 10; segIdx++) {
        int32_t segmentPtr = s_vsOfstSegments[segIdx];
        if (segmentPtr == 0) {
            continue;
        }
        if (static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(segmentPtr))->count) <= 0) {
            continue;
        }
        const float* entry = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(segmentPtr))->dataAdrs));

        int32_t i = 0;
        do {
            alignas(16) float pos[4] = {entry[0], entry[1], entry[2], 1.0f};  // sp+16
            ++i;
            entry += 3;
            glDrawNull(pos, color, drawMode, 2.0f);  // 401bae58
        } while (i < *::kernel::ps2mem::ps2ptr<int32_t>(
                         static_cast<std::uint32_t>(segmentPtr + 0xc)));  // 401bae60 count re-read
    }
}

// Exact port of add_camera_vs_ofst_cntrl_param_segment (PREVIEW GAMECORE 0x401BAEA8):
// UPGRADED: mods -- add_camera_vs_ofst_cntrl_param_segment is hookable
inline void add_camera_vs_ofst_cntrl_param_segment(int32_t segmentPtr) {
    AOM_MOD_HOOK(add_camera_vs_ofst_cntrl_param_segment, segmentPtr);
    // Global array of 10 int32 pointers (same as free_camera_vs_ofst_cntrl_param_segment),
    // declared above -- ONE array, so what this stores is what free_ can find.

    for (int i = 0; i < 10; i++) {
        if (s_vsOfstSegments[i] == 0) {
            s_vsOfstSegments[i] = segmentPtr;
            return;
        }
    }
    // Array full — original calls trap(0)
}

// Exact port of free_camera_vs_ofst_cntrl_param_segment (PREVIEW GAMECORE 0x401BAEF0):
// UPGRADED: mods -- free_camera_vs_ofst_cntrl_param_segment is hookable
inline void free_camera_vs_ofst_cntrl_param_segment(int32_t segmentPtr) {
    AOM_MOD_HOOK(free_camera_vs_ofst_cntrl_param_segment, segmentPtr);
    // The one shared array declared above.  The old comment here said "Original uses global
    // array at address 0" -- that is the bare-base reading of an UNAPPLIED HI16/LO16 pair; the
    // relocation names section 11 offset 0x1B788, the same cell add_ writes.

    for (int i = 0; i < 10; i++) {
        if (s_vsOfstSegments[i] == segmentPtr) {
            s_vsOfstSegments[i] = 0;
            return;
        }
    }
    // Not found — original calls trap(0)
}

// Exact port of init_camera_pause_rise (RETAIL GAMECORE 0x401D9568)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BB350 -- the game camera's control block is at +0x1370
// UPGRADED: mods -- init_camera_pause_rise is hookable
inline void init_camera_pause_rise(int32_t* pauseRise, int32_t* gameCam) {
    AOM_MOD_HOOK(init_camera_pause_rise, pauseRise, gameCam);
    const ::gamecore::CameraControlBlock* const ctrl =
        &reinterpret_cast<const ::gamecore::GameCamera*>(gameCam)->controlBlock;
    const char* const base = reinterpret_cast<const char*>(&ctrl->camData[3]);

    pauseRise[0] = 1;
    pauseRise[1] = 0;

    const float* camPos = reinterpret_cast<const float*>(base);
    const float* lookAt = ctrl->camData[3].lookAt;
    std::memcpy(&pauseRise[4], camPos, 16);
    std::memcpy(&pauseRise[8], lookAt, 16);

    pauseRise[12] = reinterpret_cast<const int32_t&>(ctrl->camData[3].yaw);
    pauseRise[13] = reinterpret_cast<const int32_t&>(ctrl->camData[3].pitch);
    pauseRise[14] = reinterpret_cast<const int32_t&>(ctrl->roll);
    pauseRise[15] = 0;
    pauseRise[16] = reinterpret_cast<const int32_t&>(ctrl->camData[3].distance);

    float dx = camPos[0] - lookAt[0];
    float dz = camPos[2] - lookAt[2];
    *reinterpret_cast<float*>(&pauseRise[17]) = ::vu0::ps2_sqrt(dx * dx + dz * dz);

    *reinterpret_cast<float*>(&pauseRise[18]) =
        get_view_angle_camera_view_angle_cntrl(reinterpret_cast<const char*>(&ctrl->viewAngleCntrl));
}

// Exact port of request_end_camera_pause_rise (PREVIEW GAMECORE 0x401BB3F0):
// UPGRADED: mods -- request_end_camera_pause_rise is hookable
inline void request_end_camera_pause_rise(int32_t* pauseRise) {
    AOM_MOD_HOOK(request_end_camera_pause_rise, pauseRise);
    *pauseRise = 2;
    pauseRise[1] = 0;
}

// Exact port of is_end_camera_pause_rise (PREVIEW GAMECORE 0x401BB400):
// UPGRADED: mods -- is_end_camera_pause_rise is hookable
inline bool is_end_camera_pause_rise(const int32_t* pauseRise) {
    AOM_MOD_HOOK(is_end_camera_pause_rise, pauseRise);
    return *pauseRise == 0;
}

// Exact port of get_begin_interp_finish_time_camera_pause_rise (PREVIEW GAMECORE 0x401BB410)
// UPGRADED: mods -- get_begin_interp_finish_time_camera_pause_rise is hookable
inline float get_begin_interp_finish_time_camera_pause_rise() {
    AOM_MOD_HOOK(get_begin_interp_finish_time_camera_pause_rise);
    return pauseRiseBeginInterpTime();
}

// Exact port of get_end_interp_finish_time_camera_pause_rise (PREVIEW GAMECORE 0x401BB420):
// UPGRADED: mods -- get_end_interp_finish_time_camera_pause_rise is hookable
inline float get_end_interp_finish_time_camera_pause_rise() {
    AOM_MOD_HOOK(get_end_interp_finish_time_camera_pause_rise);
    return pauseRiseEndInterpTime();  // lwc1 0x401BB428
}

// Exact port of pauseRiseCurveValue (RETAIL GAMECORE 0x401D9798)
// Name invented: not in the binary
inline float pauseRiseCurveValue(const float* curve, int32_t count, const int32_t* pauseRise) {
    const float time = *reinterpret_cast<const float*>(&pauseRise[1]);
    int32_t index = 0;
    if (count - 1 > 0 && !(time <= curve[0])) {
        for (index = 1; index < count - 1; index++) {
            if (time <= curve[index * 2]) {
                break;
            }
        }
    }
    if (index <= 0) {
        return curve[1];
    }
    const float ratio = ::manager::GAMEUTIL_get_dist_ratio(time, curve[(index - 1) * 2], curve[index * 2]);
    return ::manager::GAMEUTIL_get_interp_value(curve[index * 2 + 1], curve[(index - 1) * 2 + 1], ratio);
}

// Exact port of pauseRiseMoveRatio (RETAIL GAMECORE 0x401D9648)
// Name invented: not in the binary
inline float pauseRiseMoveRatio(const int32_t* pauseRise) {
    if (pauseRise[0] == 1) {
        return pauseRiseCurveValue(
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::pauseRiseMoveCurveUp)), 6,
            pauseRise);
    }
    if (pauseRise[0] == 2) {
        return pauseRiseCurveValue(
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::pauseRiseMoveCurveDown)),
            8, pauseRise);
    }
    return 0.0f;
}

// Exact port of pauseRiseRollRatio (RETAIL GAMECORE 0x401D96C0)
// Name invented: not in the binary
inline float pauseRiseRollRatio(const int32_t* pauseRise) {
    if (pauseRise[0] == 1) {
        return pauseRiseCurveValue(
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::pauseRiseRollCurveUp)), 7,
            pauseRise);
    }
    if (pauseRise[0] == 2) {
        return pauseRiseCurveValue(
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::pauseRiseRollCurveDown)),
            6, pauseRise);
    }
    return 0.0f;
}

// Exact port of pauseRiseAimAngles (RETAIL GAMECORE 0x401D9738)
// Name invented: not in the binary
inline void pauseRiseAimAngles(float* aimOut, const int32_t* pauseRise) {
    const float baseYaw = *reinterpret_cast<const float*>(&pauseRise[12]);
    std::memcpy(aimOut, ::ZeroVector, 16);
    aimOut[1] = -0x1.921fb4p+0f;  // 0xBFC90FDA
    aimOut[0] = baseYaw;
    aimOut[2] = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(0x1.921fb4p+1f, baseYaw);  // 0x40490FDA
}

// Exact port of doit_camera_pause_rise (RETAIL GAMECORE 0x401D9238)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BAF38 -- separate move and roll curves; the roll aims at a turn of the yaw
// UPGRADED: coop -- under the pause's held split picture the timing runs but the camera stays at its start
// UPGRADED: mods -- doit_camera_pause_rise is hookable
inline void doit_camera_pause_rise(int32_t* pauseRise, char* gameCam, char* cameraman) {
    AOM_MOD_HOOK(doit_camera_pause_rise, pauseRise, gameCam, cameraman);
    using namespace vu0;

    alignas(16) float eulerAngles[4];
    alignas(16) float aim[4];
    float length = 4.5f;
    std::memset(eulerAngles, 0, 16);
    std::memset(aim, 0, 16);

    if (pauseRise[0] == 0) {
        pauseRise[1] = 0;
    } else {
        *reinterpret_cast<float*>(&pauseRise[1]) += gcGlobal()->systemDelta;
    }

    const bool stayPut = ::kernel::platform::coopOn() && ::kernel::platform::coop::view().picture;
    const float moveRatio = stayPut ? 0.0f : pauseRiseMoveRatio(pauseRise);
    const float rollRatio = stayPut ? 0.0f : pauseRiseRollRatio(pauseRise);
    const float eyeDistance =
        ::manager::GAMEUTIL_get_interp_value(100.0f, *reinterpret_cast<float*>(&pauseRise[0x40 / 4]), moveRatio);
    pauseRiseAimAngles(aim, pauseRise);

    eulerAngles[0] =
        ::manager::GAMEUTIL_get_interp_yaw(*reinterpret_cast<float*>(&pauseRise[0x30 / 4]), aim[0], moveRatio);
    eulerAngles[1] =
        ::manager::GAMEUTIL_get_interp_pitch(*reinterpret_cast<float*>(&pauseRise[0x34 / 4]), aim[1], moveRatio);
    eulerAngles[2] =
        ::manager::GAMEUTIL_get_interp_yaw(*reinterpret_cast<float*>(&pauseRise[0x38 / 4]), aim[2], rollRatio);

    alignas(16) float quat[4];
    ::kernel::GetQuaternionByEulerYXZ(quat, -eulerAngles[1], eulerAngles[0], eulerAngles[2]);

    // The VU0 expansion of the quaternion into rows (row 3 = vf0).
    alignas(16) float rotMatrix[16];
    {
        const float x = quat[0], y = quat[1], z = quat[2], w = quat[3];
        const float x2 = x + x, y2 = y + y, z2 = z + z;
        rotMatrix[0] = 1.0f - (z * z2 + y * y2);
        rotMatrix[1] = x * y2 - z2 * w;
        rotMatrix[2] = z * x2 + y2 * w;
        rotMatrix[3] = 0.0f;
        rotMatrix[4] = x * y2 + z2 * w;
        rotMatrix[5] = 1.0f - (x * x2 + z * z2);
        rotMatrix[6] = y * z2 - x2 * w;
        rotMatrix[7] = 0.0f;
        rotMatrix[8] = z * x2 - y2 * w;
        rotMatrix[9] = y * z2 + x2 * w;
        rotMatrix[10] = 1.0f - (y * y2 + x * x2);
        rotMatrix[11] = 0.0f;
        rotMatrix[12] = 0.0f;
        rotMatrix[13] = 0.0f;
        rotMatrix[14] = 0.0f;
        rotMatrix[15] = 1.0f;
    }

    alignas(16) float direction1[4];
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(direction1),
                                *reinterpret_cast<const ::kernel::Mat4*>(rotMatrix),
                                *reinterpret_cast<const ::kernel::Mat4*>(::ZUnitVector));
    alignas(16) float direction2[4];
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(direction2),
                                *reinterpret_cast<const ::kernel::Mat4*>(rotMatrix),
                                *reinterpret_cast<const ::kernel::Mat4*>(::YUnitVector));

    alignas(16) float cameraPos[4];
    float* lookAtPos = reinterpret_cast<float*>(&pauseRise[0x20 / 4]);
    ::gamecore::CAM_get_camera_position_by_look_at(eyeDistance, cameraPos, direction1, lookAtPos);

    // The offset is flattened: its y word is zeroed before the normalise.
    alignas(16) float delta[4];
    store(delta, vmove_xyz(load(cameraPos), vsub(load(cameraPos), load(lookAtPos))));
    delta[1] = 0.0f;
    if (::manager::GAMEUTIL_check_and_get_normalize_vector(delta, &length, delta) == 1) {
        const float maxDist = *reinterpret_cast<float*>(&pauseRise[0x44 / 4]);
        if (maxDist < length) {
            vec4f offset = vmove_xyz(load(cameraPos), vsub(load(cameraPos), load(lookAtPos)));
            offset = vmulbc_xyz_x(offset, qmtc2(::vu0::ps2_div(maxDist, length)));
            store(cameraPos, vmove_xyz(load(lookAtPos), vadd(load(lookAtPos), offset)));
        }
    }

    // a0 = cameraman, f12 = *(pauseRise + 0x48), a1 = cameraPos, a2/a3 = the two directions; spelled
    // in the definition's parameter order (float second).
    ::gamecore::set_camera_parameter_cameraman(reinterpret_cast<uint32_t*>(cameraman),
                                               *reinterpret_cast<float*>(&pauseRise[0x48 / 4]), cameraPos, direction1,
                                               direction2);

    if (pauseRise[0] == 2 && pauseRiseEndInterpTime() <= *reinterpret_cast<float*>(&pauseRise[1])) {
        pauseRise[0] = 0;
    }
}

#include <cstring>
#include <cstdint>
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint

namespace gamecore {}  // namespace gamecore

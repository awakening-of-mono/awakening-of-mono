#pragma once

// UNRECOVERABLE: the C source ORDER of the two integer parameters against the float one.  PS2
// EABI draws GPR and FP argument registers from independent pools, so (ptr, int, float),
// (float, ptr, int) and (ptr, float, int) all compile to byte-identical PS2 code -- the
// disassembly settles only that the work block is a0, the target object a1 and the delta f12.
// CHOICE (a choice, not a derived fact): pointer first, then the int, then the float.
// TIE-BREAKER: there is no existing call site in the tree to keep consistent, and this matches
// the ptr-first convention cam.h already fixed for the GAMEUTIL interp-controller set.
// The pools are NOT independent on the x64 host, so any future re-order must move the caller.
#include <cstdint>
#include <cstring>

#include "cam.h"                       // ::gamecore::CAM_get_ground_contact_obj   (0x401C26B0)
#include "../game_util/record_info.h"  // ::gamecore::GAMEUTIL_add_data_record_info (0x40109B60)
#include "cameraman_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "game_camera_struct.h"

inline void updateDispatchStateFromField(uint64_t cameraTargetAddr);

namespace manager {
int32_t GetSkeletonFocusNode(uint32_t* refAddr);
inline int GAMEUTIL_get_motion_kind(int objHandle);
void GAMEUTIL_reset_interp_ratio_cntrl(int32_t* ctrl);
float GAMEUTIL_doit_interp_ratio_cntrl(float deltaTime, int32_t* ctrl);
void GAMEUTIL_set_param_interp_ratio_cntrl(uint8_t* ctrl, float start, float duration);
}  // namespace manager

namespace gamecore {

namespace cam_doit_target_re {
void updateDispatchStateFromField(uint64_t camTarget);  // GAMECORE 0x401C35F0 (a0)
}  // namespace cam_doit_target_re

inline int32_t GAMEUTIL_get_riding_horse_object(uint32_t obj);

extern "C" std::int64_t GAMEUTIL_is_floating_now(std::uint32_t obj);

// Exact port of CAM_doit_target (RETAIL GAMECORE 0x401E0F80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BF3C8 -- the 0x2E4-byte target: motion kind record, no focus node, fixed 1.0 duration
// UPGRADED: mods -- CAM_doit_target is hookable
inline void CAM_doit_target(::gamecore::CameraTarget* camTarget, int32_t targetObj, float deltaTime) {
    AOM_MOD_HOOK(CAM_doit_target, camTarget, targetObj, deltaTime);
    ::gamecore::CameraTarget* const tgt = camTarget;
    tgt->targetObj = static_cast<std::uint32_t>(targetObj);
    if (targetObj == 0)
        return;

    const int32_t kind = ::manager::GAMEUTIL_get_motion_kind(targetObj);
    uint8_t* const interp = tgt->interpRatioCntrl08;

    if (kind != tgt->motionKind) {
        tgt->motionKindChange = 1;
        ::manager::GAMEUTIL_reset_interp_ratio_cntrl(reinterpret_cast<int32_t*>(interp));

        if (tgt->blendValid != 0) {
            std::memcpy(&camTarget->prevMotionKind, &camTarget->blendedMotionKind, 0xDC);
            tgt->prevBlendValid = 1;
        } else {
            tgt->prevBlendValid = 0;
        }

        tgt->motionKind = kind;
        if (kind != 0) {
            std::memcpy(&tgt->motionKindCopy, ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(kind)), 0xDC);
        }
    } else {
        tgt->motionKindChange = 0;
    }

    ::manager::GAMEUTIL_set_param_interp_ratio_cntrl(interp, 0.0f, 1.0f);
    ::manager::GAMEUTIL_doit_interp_ratio_cntrl(deltaTime, reinterpret_cast<int32_t*>(interp));
    ::updateDispatchStateFromField(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(camTarget)));

    // The +0x2C8 store sits in the next jal's delay slot: CAM_get_ground_contact_obj reads it.
    const int32_t horse = ::gamecore::GAMEUTIL_get_riding_horse_object(tgt->targetObj);
    tgt->ridingObj = static_cast<std::uint32_t>(horse);
    const int32_t ground = ::CAM_get_ground_contact_obj(const_cast<char*>(reinterpret_cast<const char*>(camTarget)));

    int32_t floating = static_cast<int32_t>(::GAMEUTIL_is_floating_now(static_cast<uint32_t>(ground)));
    ::gamecore::GAMEUTIL_add_data_record_info(tgt->recordInfo, &floating);
}

}  // namespace gamecore

// UNRECOVERABLE: the C source ORDER of the nine integer parameters against the two float ones.
// PS2 EABI draws GPR and FP argument registers from independent pools, so any interleaving
// compiles to byte-identical PS2 code.  CHOICE (a choice, not a derived fact): the nine integer
// parameters in EE register order, then the two floats last.  TIE-BREAKER: it leaves the leading
// argument order of the one existing (blocked, and separately wrong -- see below) call site
// intact.  The pools are NOT independent on the x64 host, so any
// re-order must move every call site with it.
//
// FINDING, not fixed here: that call site passes ten arguments with t2/t3 SWAPPED against the
// binary (0x401B8C48 `daddu t2,v0` is the CAM_get_target_riding_obj result and 0x401B8C44
// `addiu t3,s5,6096` is player+0x17D0) and omits both floats entirely.
#include <cstdint>
#include <cstring>

#include "../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::createPartition

namespace gamecore {

std::int64_t camera_collision_check_direct(void* resultOut, void* rayStart, void* rayEnd, void* cameraman,
                                           bool useMoveGroup, bool useDescendExcept, std::uint32_t exceptionObj,
                                           bool addTarget);
bool get_camera_position_float_by_hit_collision(float p1, float p2, float* posOut, const float* startPos,
                                                const float* endPos, void* finder, void* cameraman, void* exceptionObj,
                                                std::int32_t addTarget);
std::int32_t check_camera_position_float_by_collision(float p1, float p2, std::uint8_t* posOut, std::uint8_t* colDynOut,
                                                      std::uint8_t* finder, const std::uint8_t* pos,
                                                      const char* cameraman, void* exceptionObj,
                                                      std::int32_t addTarget);  // GAMECORE 0x401B8608

// Exact port of CAM_get_warp_position (PREVIEW GAMECORE 0x401BE6D8).
// UPGRADED: mods -- CAM_get_warp_position is hookable
inline std::int32_t CAM_get_warp_position(float* posOut, void* colDynOut, const void* srcPos, void* posA, void* posB,
                                          void* cameraman, void* exceptionObj, void* colData,
                                          std::int32_t enableFloatCheck, float p1, float p2) {
    AOM_MOD_HOOK(CAM_get_warp_position, posOut, colDynOut, srcPos, posA, posB, cameraman, exceptionObj, colData,
                 enableFloatCheck, p1, p2);
    // 0x401BE738: a0 = t1 (set at 0x401BE6F0 from s1); 0x401BE76C `addiu s8,v0,16` is the delay
    // slot, so the game camera pointer is biased by +0x10 for every later access.
    ::gamecore::CameraEtcCondition* const etcCond =
        &static_cast<::gamecore::GameCamera*>(::get_game_camera(cameraman))->etcCondition;

    // The frame lives in the arena: frame+48 reaches collConstraintSolver's a3 as a 4-byte word.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(240, 0x10);
    std::uint8_t* const frame = reinterpret_cast<std::uint8_t*>(s_frame);
    std::uint8_t* const dynamics = frame;
    std::uint8_t* const srcPosCopy = frame + 0x30;
    std::uint8_t* const firstHitRec = frame + 0x40;
    std::uint8_t* const hitRec = frame + 0x90;
    std::memcpy(srcPosCopy, srcPos, 16);  // 0x401BE740 lq / 0x401BE764 sq

    std::int32_t result = 0;  // 0x401BE6F8 daddu s2,zero,zero

    // ---- attempt 1: posB -> posA ---------------------------------------------------------
    std::int64_t hit =
        camera_collision_check_direct(firstHitRec, posB, posA, cameraman, true, false,
                                      static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(exceptionObj)), true);
    // 0x401BE768
    if (hit == 0) {  // 0x401BE770
        // ---- attempt 2: posA -> the srcPos copy ------------------------------------------
        hit = camera_collision_check_direct(hitRec, posA, srcPosCopy, cameraman, true, false,
                                            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(exceptionObj)),
                                            true);
        // 0x401BE790
        if (hit != 0) {                                                        // 0x401BE798/9C
            ::manager::ConvertFromCollisionPointToDynamics(dynamics, hitRec);  // 0x401BE7A4
            get_camera_position_float_by_hit_collision(
                p1, p2, reinterpret_cast<float*>(dynamics), reinterpret_cast<const float*>(posA),
                reinterpret_cast<const float*>(dynamics), colData, cameraman, exceptionObj, true);  // 0x401BE7D4
            result = 1;                                                                             // 0x401BE7D8
        }
    }

    // ---- attempt 3: posB -> the srcPos copy ----------------------------------------------
    if (result == 0) {  // 0x401BE7DC
        hit = camera_collision_check_direct(hitRec, posB, srcPosCopy, cameraman, true, false,
                                            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(exceptionObj)),
                                            true);
        // 0x401BE800
        if (hit != 0) {                                                        // 0x401BE808/0C
            ::manager::ConvertFromCollisionPointToDynamics(dynamics, hitRec);  // 0x401BE818
            get_camera_position_float_by_hit_collision(
                p1, p2, reinterpret_cast<float*>(dynamics), reinterpret_cast<const float*>(posB),
                reinterpret_cast<const float*>(dynamics), colData, cameraman, exceptionObj, true);  // 0x401BE84C
            result = 1;                                                                             // 0x401BE850
        }
    }

    std::int32_t camFlag;                   // v1
    if (result == 1) {                      // 0x401BE858
        std::memcpy(posOut, dynamics, 16);  // 0x401BE860/86C (both arms)
        if (colDynOut != nullptr) {         // 0x401BE868
            ::manager::CopyCollisionDynamics(reinterpret_cast<std::int32_t*>(colDynOut),
                                             reinterpret_cast<const std::int64_t*>(dynamics));  // 0x401BE874
        }
        camFlag = etcCond->leaveHit;  // 0x401BE880 / 8BC
    } else {
        if (enableFloatCheck == 1) {  // 0x401BE888
            result = check_camera_position_float_by_collision(p1, p2, reinterpret_cast<std::uint8_t*>(posOut),
                                                              reinterpret_cast<std::uint8_t*>(colDynOut),
                                                              reinterpret_cast<std::uint8_t*>(colData), srcPosCopy,
                                                              reinterpret_cast<const char*>(cameraman), exceptionObj,
                                                              true);  // 0x401BE8B0/B8
        }
        camFlag = etcCond->leaveHit;  // 0x401BE88C / 8BC
    }

    // ---- 0x401BE8C0: the camera's own stored quad wins when gameCamera[+0x14] == 1 --------
    if (camFlag == 1) {                                 // 0x401BE8C4
        std::memcpy(posOut, etcCond->leaveHitPos, 16);  // 0x401BE8D4/D8
        etcCond->leavePosUsed = camFlag;                // 0x401BE8DC
        result = 1;                                     // 0x401BE8D0 / 8E0
    }
    return result;  // 0x401BE8C8 / 8E0
}

}  // namespace gamecore

// UNRECOVERABLE: whether this function RETURNS a value.  v0 at `jr ra` is whatever
//   CAM_get_warp_position left there (0x401BEEA8 is the last call and nothing between it and
//   0x401BEEDC touches v0), and the `jr ra` delay slot is the frame teardown, neither the
//   `daddu v0,zero,zero` that would prove a deliberate zero nor a `nop`.  A C
//   source of `void f(){ ...; CAM_get_warp_position(...); }` and one of
//   `int f(){ ...; return CAM_get_warp_position(...); }` compile to byte-identical code here.
//   CHOICE (a choice, not a derivation): `void`.  Tie-breaker: BOTH in-binary call sites
//   discard v0 -- 0x401C9A7C and 0x401C9C38 are the jals' delay slots and each is
//   `daddu t2,zero,zero`, argument setup for the NEXT call, with no use of v0 afterwards -- and
//   the declarations already in the tree (camera_warp_angles.h,
//   animation/dispatch_animation_interp_state.h) spell it void.
#include <cstdint>
#include <cmath>

#include "../../kernel/math/vu0_intrinsics.h"  // vec4f / load / store / vsub / vadd / length3

namespace gamecore {

// Exact port of CAM_get_safety_cam_and_look_at_posi (RETAIL GAMECORE 0x401DD068)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BEB70 -- CAM target at +0x23C, retail tables and limits, fixed 0.1/0.4 warp floats, +0x1814
// UPGRADED: mods -- CAM_get_safety_cam_and_look_at_posi is hookable
inline void CAM_get_safety_cam_and_look_at_posi(void* eyeOut, void* lookAtOut, void* srcEye, void* srcLookAt,
                                                void* cameraWork, void* cameraman, std::int32_t safetyMode) {
    AOM_MOD_HOOK(CAM_get_safety_cam_and_look_at_posi, eyeOut, lookAtOut, srcEye, srcLookAt, cameraWork, cameraman,
                 safetyMode);
    using namespace vu0;

    ::gamecore::CameraControlBlock* const camWork = reinterpret_cast<::gamecore::CameraControlBlock*>(cameraWork);
    std::uint8_t* const lookAtQ = static_cast<std::uint8_t*>(lookAtOut);  // s5
    std::uint8_t* const srcEyeQ = static_cast<std::uint8_t*>(srcEye);     // s2

    std::uint8_t* const camTarget = reinterpret_cast<std::uint8_t*>(&camWork->camTarget);

    ::manager::LayoutClass* const layoutClass = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(::CAM_get_target_obj(reinterpret_cast<const std::int32_t*>(camTarget)))));
    // Both loads are 32-bit `lw`s of PS2 addresses; widened rather than read as host pointers.
    const std::uint32_t targetPosAddr = layoutClass->posPtr.addr;
    const void* const targetPosSrc = ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(targetPosAddr));

    // 0x401BEBDC + 0x401BEBEC: lookAtOut = *srcLookAt (a full 128-bit lq/sq).
    alignas(16) std::uint8_t chosenEye[16];  // sp+0x10
    alignas(16) std::uint8_t targetPos[16];  // sp+0x20
    store(lookAtQ, load(srcLookAt));
    // 0x401BEBF4 is the delay slot of the PLAIN `bne s1,a1` above it, so this runs on BOTH arms.
    store(targetPos, load(targetPosSrc));

    if (safetyMode == 1) {  // 0x401BEBF0 `bne s1,a1` (a1 = 1)
        // The two 12-byte tables at 0x40233800 / 0x40233810, read out of the retail image.
        const float yawDelta[3] = {0.0f, 0x1.921fb4p+1f, 0.0f};     // 0x40490FDA
        const float pitchDelta[3] = {0.0f, 0.0f, -0x1.921fb4p+0f};  // 0xBFC90FDA
        // 0x401BEC48 memset(sp+0x50, 0, 12) -- the three squared distances.
        float dist[3] = {0.0f, 0.0f, 0.0f};
        std::int32_t best = -1;  // 0x401BEC4C `addiu s7,zero,-1`

        // 0x401BEC54..0x401BEC60: dir = lookAtOut - srcEye, .xyz only (vsub.xyz keeps w).
        alignas(16) std::uint8_t dirBuf[16];  // sp+0x90
        {
            const vec4f a = load(lookAtQ);
            const vec4f b = load(srcEyeQ);
            vec4f d = vsub(a, b);
            d.w = a.w;
            store(dirBuf, d);
        }

        // 0x401BEC64..0x401BEC98: len = ||dir.xyz|| via vmul.xyz + the three-lane w accumulate
        // + `vsqrt Q,vf7w` + `cfc2 v0,vc22`, then 1/len through the FPU `div.s`.  There is no
        // len != 0 guard in the binary and none is added here.
        const float len = length3(load(dirBuf));
        const float invLen = ::vu0::ps2_div(1.0f, len);
        // 0x401BECA0..0x401BECAC: normalise .xyz, w untouched.
        store(dirBuf, vmulbc_xyz_x(load(dirBuf), qmtc2(invLen)));
        // 0x401BECB0 `neg.s f1,f1` + 0x401BECBC `mfc1 s6,f1`: the NEGATED length, carried in an
        // integer register to 0x401BED40 `qmtc2 s6,vf6` and broadcast there.
        const float negLen = -len;

        // 0x401BECC0: a0 = sp+0x140 (yaw), a1 = sp+0x144 (pitch), a2 = sp+0x90.
        float yawIn = 0.0f;    // sp+0x140
        float pitchIn = 0.0f;  // sp+0x144
        ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yawIn, &pitchIn, reinterpret_cast<const float*>(dirBuf));

        alignas(16) std::uint8_t candidates[3][16];  // sp+0x60 / 0x70 / 0x80
        // sp+0xF0, in the low-4GB arena: 0x402AC758 takes it as a word.
        static thread_local const std::uintptr_t s_colResult = ::kernel::ps2mem::createPartition(80, 0x10);
        std::uint8_t* const colResult = reinterpret_cast<std::uint8_t*>(s_colResult);
        alignas(16) std::uint8_t colDynamics[48];  // sp+0xA0

        std::int32_t i = 0;  // 0x401BECC4 `daddu s2,zero,zero`
        while (i < 3) {      // 0x401BEDDC `slti v1,s2,3`
            // 0x401BECE4..0x401BECEC: a0 = 0 (the jal's delay slot), so no outChanged pointer.
            const float yaw = ::manager::GAMEUTIL_increase_yaw(yawIn, yawDelta[i], nullptr);
            // 0x401BECF4 `daddu a1,zero,zero` (clampToLimit = 0) and 0x401BED04 `daddu a0,zero,zero`.
            // f14/f15 are the +-0x3FBDE44E limits.
            const float pitch =
                ::manager::GAMEUTIL_increase_pitch(pitchIn, pitchDelta[i], 0x1.7bc89cp+0f, -0x1.7bc89cp+0f, nullptr, 0);

            // 0x401BED28 `mov.s f20,f0` is the delay slot of 0x401BED24, so f20 captures
            // GAMEUTIL_increase_yaw's result -- the value computed BEFORE increase_pitch runs --
            // and 0x401BED38 `mov.s f13,f0` then takes increase_pitch's own result.
            vec4f dirRot{};  // sp+0xD0
            ::manager::GAMEUTIL_get_direction_by_yaw_pitch(&dirRot, yaw, pitch);

            // 0x401BED3C..0x401BED58: scaled = dirRot * (-len) on .xyz, then
            // candidate = lookAtOut + scaled on .xyz (w kept from lookAtOut).
            alignas(16) std::uint8_t scaled[16];  // sp+0xE0
            store(scaled, vmulbc_xyz_x(dirRot, qmtc2(negLen)));
            {
                const vec4f a = load(lookAtQ);
                const vec4f b = load(scaled);
                vec4f c = vadd(a, b);
                c.w = a.w;
                store(candidates[i], c);
            }

            // 0x401BED5C..0x401BED84: a0 = sp+0xF0, a1 = sp+0x20, a2 = the candidate,
            // a3 = cameraman, t0 = 1, t1 = 0, t2 = CAM_get_target_riding_obj(camTarget),
            // t3 = 1 (the jal's delay slot).
            const std::int32_t ridingObj = ::CAM_get_target_riding_obj(reinterpret_cast<const char*>(camTarget));
            const std::int64_t hit =
                ::gamecore::camera_collision_check_direct(colResult, targetPos, candidates[i], cameraman, true, false,
                                                          static_cast<std::uint32_t>(ridingObj), true);

            // 0x401BED88 `sltiu s0,v0,1` -- s0 is 1 exactly when the check returned 0.
            const bool noHit = hit < 1;

            // 0x401BED90 `bne s0,zero` -- the convert runs only when something WAS hit.
            if (!noHit) {
                ::manager::ConvertFromCollisionPointToDynamics(colDynamics, colResult);
            }
            // 0x401BEDA4 `beq s0,a1` (a1 = 1) -> 0x401BEE58, whose delay slot is
            // `daddu s7,s2,zero`: the first unobstructed candidate wins and the loop ends with
            // the index NOT incremented.
            if (noHit) {
                best = i;
                break;
            }

            // 0x401BEDB0..0x401BEDE8: d = targetPos - dynamics (vsub.xyzw, all four lanes),
            // then vmul.xyz and two `vaddbc.x` folds -- x + y + z of the squared components.
            {
                const vec4f a = load(targetPos);
                const vec4f b = load(colDynamics);
                const vec4f d = {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w};
                dist[i] = d.x * d.x + d.y * d.y + d.z * d.z;
            }
            ++i;  // 0x401BEDD0
        }

        if (best < 0) {  // 0x401BEDEC `bgez s7`
            // 0x401BEDF8..0x401BEE38: linear scan for the LARGEST squared distance.  The test
            // is `c.olt.s dist[best],dist[j]` + `bc1f` (a PLAIN bc1f -- its delay slot
            // `addiu v1,v1,4` runs on both arms), so best moves only on a strict increase.
            best = 0;
            for (std::int32_t j = 1; j < 3; ++j) {
                if (dist[best] < dist[j])
                    best = j;
            }
        }
        // 0x401BEE40..0x401BEE50: `lq v1,80(v0)` with v0 = sp+0x10 + best*16, i.e. the chosen
        // candidate at sp+0x60 + best*16.
        store(chosenEye, load(candidates[best]));
    } else {
        // 0x401BEE60/0x401BEE64: flag != 1 -- the source eye passes straight through.
        store(chosenEye, load(srcEyeQ));
    }

    const std::int32_t tailRidingObj = ::CAM_get_target_riding_obj(reinterpret_cast<const char*>(camTarget));
    CAM_get_warp_position(
        static_cast<float*>(eyeOut), nullptr, chosenEye, lookAtQ, targetPos, cameraman,
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(tailRidingObj))),
        camWork->collisionFinder1814, 1, 0x1.999998p-4f, 0x1.999998p-2f);
}

}  // namespace gamecore

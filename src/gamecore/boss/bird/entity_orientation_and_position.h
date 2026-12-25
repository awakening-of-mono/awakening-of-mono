#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

#include "../../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion, ::YUnitVector, ::ZUnitVector
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/isys/xff_import_backend.h"
#include "../../../kernel/memory/ps2_memory.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../motion/move_ctrl_work_struct.h"
#include "../../script/scr_mode_status_struct.h"

inline float getValueInterp(float fromValue, float toValue, float total, float current);  // 0x401EE7E8

namespace manager {
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_POS_FREE;  // sect=0 DATA imports, link_globals.cpp
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB;
inline float getRatioFromInterp(float total, float current);          // 0x40253650
inline std::int32_t GetMotionResourceFrames(std::int32_t motionPtr);  // 0x40237528
}  // namespace manager

namespace gamecore {

inline std::uint64_t SCRGetFirstObj(std::uint32_t listAddr);                     // 0x4013C3A0
inline std::uint32_t birdCtrlIsFlapMotionPlaying(std::uint8_t* obj);             // 0x401E50F0
inline float adjustAngleForLimit(float angle, float limit);                      // 0x401EDED8
void getTurnAndPitchFromDir(const float* dir, float* outTurn, float* outPitch);  // 0x401EDF00
inline void analyzeMotionPropertyXZ(std::uint8_t* src1, std::uint8_t* src2, float scale1, float scale2,
                                    float* out_magnitude, float* out_ratio, float* out_angle);  // 0x401ED938
inline void analyzeMotionProperty2XZ(std::uint8_t* charaObj, std::uint8_t* motionKind, float* out_magnitude,
                                     float* out_ratio, float* out_angle, float playbackRate, float startFrame,
                                     float endFrame);  // 0x401EDBF8

// Exact port of updateEntityOrientationAndPosition (RETAIL GAMECORE 0x40202698)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E3388 -- both squared distance ratios are capped at 1.0; dead zone 0x3DB2B8C2; character class offsets
// UPGRADED: mods -- updateEntityOrientationAndPosition is hookable
inline void updateEntityOrientationAndPosition(void* birdTmpWork) {
    AOM_MOD_HOOK(updateEntityOrientationAndPosition, birdTmpWork);
    using namespace vu0;
    using u32 = std::uint32_t;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) float stabQuat[4];
    alignas(16) float goalPos[4];
    alignas(16) float targetQuat[4];
    alignas(16) float hoverVel[4];
    alignas(16) float moveRotRow0[4];
    alignas(16) float velRotRow0[4];
    alignas(16) float passageOffset[4];
    alignas(16) float radialOffset[4];
    alignas(16) float moveRotRow1[4];
    alignas(16) float velRotRow1[4];
    alignas(16) float dirToPassage[4];
    alignas(16) float turnDir[4];
    alignas(16) float moveRotRow2[4];
    alignas(16) float velRotRow2[4];
    alignas(16) float dirToGoal[4];
    alignas(16) float dirToFirstObj[4];
    alignas(16) float stepDir[4];
    alignas(16) float moveRotRow3[4];
    alignas(16) float velRotRow3[4];
    alignas(16) float basePos[4];
    alignas(16) float stepPos[4];
    alignas(16) float levelQuat[4];
    alignas(16) float worldVel[4];
    alignas(16) float goalQuat[4];
    alignas(16) float faceObjQuat[4];
    alignas(16) float startQuat[4];
    alignas(16) float forwardStep[4];
    alignas(16) float flatZAxis[4];
    alignas(16) float fromQuat[4];
    alignas(16) float turnQuat[4];
    alignas(16) float stepOffset[4];
    alignas(16) float easedRotQuat[4];
    alignas(16) float curBasePos[4];
    alignas(16) float rollQuat[4];
    alignas(16) float stepRotRow0[4];
    alignas(16) float identityQuat[4];
    alignas(16) float localVel[4];
    alignas(16) float stepRotRow1[4];
    alignas(16) float flatRotZ[4];
    alignas(16) float stepRotRow2[4];
    alignas(16) float moveStep[4];
    alignas(16) float stepRotRow3[4];
    alignas(16) float moveDir[4];
    float magnitude;
    float dirTurn;
    float dirPitch;
    float stepTurn;
    float stepPitch;

    std::uint8_t* const s3 = static_cast<std::uint8_t*>(birdTmpWork);
    BirdTmpWork* const tmp = static_cast<BirdTmpWork*>(birdTmpWork);
    BirdCtrlWork* const birdCtrl = tmp->birdCtrlWork.get();
    auto* const gcg = gcGlobal();  // gcGlobalVar

    [&]() {
        ::manager::CharacterClass* const c14 = tmp->base.characterClass.get();  // a1, 0x401E33C8
        const u32 kind = c14->curMotionRootDyn;                                 // a0

        if (::manager::MotRootDyn_NOROOTDYNAMICS_POS_FREE != kind) {        // 0x401E33D0
            if (::manager::MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB == kind) {  // 0x401E4688
                ::kernel::GetStabYRotQuaternion(stabQuat, tmp->base.layoutClass->quatPtr.get());
                {
                    vec4f r0, r1, r2;
                    quat_matrix_rows(load(stabQuat), r0, r1, r2);
                    store(velRotRow0, r0);
                    store(velRotRow1, r1);
                    store(velRotRow2, r2);
                    store(velRotRow3, VF00);
                }
                store(worldVel, mat4_mul_vec4(load(velRotRow0), load(velRotRow1), load(velRotRow2), load(velRotRow3),
                                              load(tmp->base.characterClass.get()->motionBasicVelocity)));
                store(tmp->base.layoutClass->posPtr.get(),
                      vadd_xyz(load(tmp->base.layoutClass->posPtr.get()), load(worldVel)));
                store(tmp->base.layoutClass->velocity, VF00);
                return;
            }
            if (static_cast<u32>(ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr)->lastMotion) ==
                    birdCtrl->stopMotion.addr  // 0x401E4788
                && c14->motionShifted != 0) {  // 0x401E4794
                std::memcpy(tmp->base.layoutClass->posPtr.get(), birdCtrl->stopGoalPos, 16);
            }
            birdCtrl->moveSpeed = vu0::vsqrt(dot3(load(tmp->base.characterClass.get()->motionBasicVelocity),
                                                  load(tmp->base.characterClass.get()->motionBasicVelocity))) *
                                  gcg->animeDeltaInv;
            store(birdCtrl->routeQuat, VF00);
            return;
        }

        const u32 tgt0 =
            ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr)->curAnimation.addr;  // a0, 0x401E33E0
        if (tgt0 == birdCtrl->stopMotion.addr || tgt0 == birdCtrl->hoverAttackMotion.addr) {      // 0x401E33E4 / F0
            if (c14->motionShifted != 0) {                                                        // 0x401E33FC
                const float rootHeight = c14->rootOffset[1];
                birdCtrl->stopRootHeight = rootHeight;
                std::memcpy(birdCtrl->stopStartPos, tmp->base.layoutClass->posPtr.get(), 16);
                birdCtrl->stopStartPos[1] = birdCtrl->stopStartPos[1] - rootHeight;
                ::manager::AnimationClass* const tgt = ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr);
                ::gamecore::analyzeMotionPropertyXZ(
                    ps2ptr<std::uint8_t>(tmp->base.object.addr), ps2ptr<std::uint8_t>(tgt->curAnimation.addr), 1.0f,
                    tgt->pastAnimationFrame, &birdCtrl->stopRemainDist, nullptr, nullptr);  // 0x401E3444
                const float pastFrame =
                    ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr)->pastAnimationFrame;
                birdCtrl->stopTime = 0.0f;
                birdCtrl->stopStartFrame = pastFrame;
                std::memcpy(birdCtrl->stopStartQuat, tmp->base.layoutClass->quatPtr.get(), 16);
            }

            const u32 cref = tmp->base.passageWork[0].addr;
            if (cref == 0u)
                return;  // 0x401E3470
            float* const startPos = birdCtrl->stopStartPos;

            {
                vec4f d = vsub(load(ps2ptr<std::uint8_t>(cref)), load(startPos));
                d.y = 0.0f;
                {
                    const vec4f vf5 = d;
                    store(dirToPassage, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, dot3(vf5, vf5)))));
                }
            }
            dirToPassage[3] = 1.0f;
            {
                const vec4f d = load(dirToPassage);
                const float k = birdCtrl->stopMotionRoot[2];
                store(passageOffset, {d.x * k, d.y * k, d.z * k, d.w * k});
            }
            store(goalPos, vadd_xyz(load(ps2ptr<std::uint8_t>(tmp->base.passageWork[0].addr)), load(passageOffset)));
            goalPos[3] = 1.0f;
            std::memcpy(birdCtrl->stopGoalPos, goalPos, 16);
            birdCtrl->stopGoalPos[1] = birdCtrl->stopGoalPos[1] + birdCtrl->stopMotionRoot[1];
            birdCtrl->stopTime = birdCtrl->stopTime + gcg->animeDelta;

            std::memcpy(basePos, tmp->base.layoutClass->posPtr.get(), 16);
            basePos[1] = basePos[1] - birdCtrl->stopRootHeight;
            {
                vec4f d = vsub(load(goalPos), load(basePos));
                d.y = 0.0f;
                d.w = 1.0f;
                {
                    const vec4f vf5 = d;
                    store(dirToGoal, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, dot3(vf5, vf5)))));
                }
            }
            ::kernel::GetQuaternionByAxisDirZY(goalQuat, dirToGoal,
                                               ::YUnitVector);  // 0x401E35A0

            {
                const float turnTime = birdCtrl->stopTurnTime;
                const float elapsed = birdCtrl->stopTime;
                if (elapsed < turnTime) {  // 0x401E35B0
                    const float r = ::manager::getRatioFromInterp(turnTime, elapsed);
                    float* const q = tmp->base.layoutClass->quatPtr.get();
                    std::memcpy(fromQuat, birdCtrl->stopStartQuat, 16);
                    if ((__builtin_bit_cast(u32, dot4(load(goalQuat), load(fromQuat))) & 0x80000000u) != 0u)
                        store(fromQuat, vmulbc_x(load(fromQuat), qmtc2(-1.0f)));
                    store(q, vmaddbc_w(vmulabc_x(load(goalQuat), qmtc2(r)), load(fromQuat), vsubbc_x(VF00, qmtc2(r))));
                    {
                        const vec4f vf14 = load(q);
                        store(q, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
                    }
                    ::manager::AnimationClass* const tgt =
                        ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr);
                    ::gamecore::analyzeMotionPropertyXZ(ps2ptr<std::uint8_t>(tmp->base.object.addr),
                                                        ps2ptr<std::uint8_t>(tgt->curAnimation.addr), 1.0f,
                                                        tgt->pastAnimationFrame, &birdCtrl->stopRemainDist, nullptr,
                                                        nullptr);  // 0x401E368C
                    std::memcpy(startPos, basePos, 16);
                    birdCtrl->stopStartFrame =
                        ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr)->pastAnimationFrame;
                } else if (birdCtrl->hoverAttack == 1u) {  // 0x401E36B4
                    ::manager::LayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
                            static_cast<uint32_t>(::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
                                reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))))))));  // gcGlobalVar+0x2B0
                    {
                        vec4f d = vsub(load(ps2ptr<std::uint8_t>(lc->posPtr.addr)),
                                       load(tmp->base.layoutClass->posPtr.get()));
                        d.w = 1.0f;
                        d.y = 0.0f;
                        {
                            const vec4f vf5 = d;
                            store(dirToFirstObj, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, dot3(vf5, vf5)))));
                        }
                    }
                    ::kernel::GetQuaternionByAxisDirZY(faceObjQuat, dirToFirstObj, ::YUnitVector);
                    ::kernel::DivQuaternion(turnQuat, faceObjQuat, tmp->base.layoutClass->quatPtr.get());
                    const u32 kLimitBits = 0x3DB2B8C2u;  // 40202a50/54, 5 degrees
                    float kLimit;
                    std::memcpy(&kLimit, &kLimitBits, 4);
                    ::kernel::GetLimitationQuaternion(turnQuat, turnQuat, gcg->animeDelta * kLimit);
                    {
                        float* const q = tmp->base.layoutClass->quatPtr.get();
                        store(q, quat_mul(load(turnQuat), load(q)));
                    }
                    {
                        float* const q = tmp->base.layoutClass->quatPtr.get();
                        {
                            const vec4f vf14 = load(q);
                            store(q, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
                        }
                    }
                } else {
                    std::memcpy(tmp->base.layoutClass->quatPtr.get(), goalQuat, 16);  // 0x401E37D0
                }
            }

            store(birdCtrl->routeQuat, VF00);  // 0x401E37E0
            birdCtrl->roll = 0.0f;
            std::memcpy(birdCtrl->rotQuat, ::IdentityQuaternion, 16);

            const float distRatio =
                vu0::vdiv(vu0::vsqrt(dot3(vsub(load(goalPos), load(startPos)), vsub(load(goalPos), load(startPos)))),
                          birdCtrl->stopRemainDist);
            float rootHeight;
            if (birdCtrl->stopTime < birdCtrl->stopTurnTime) {  // 0x401E3830
                std::memcpy(curBasePos, tmp->base.layoutClass->posPtr.get(), 16);
                curBasePos[1] = curBasePos[1] - birdCtrl->stopRootHeight;
                store(stepOffset, VF00);
                stepOffset[2] = tmp->base.characterClass.get()->motionBasicVelocity[2] * distRatio;
                {
                    vec4f r0, r1, r2;
                    quat_matrix_rows(load(tmp->base.layoutClass->quatPtr.get()), r0, r1, r2);
                    store(stepRotRow0, r0);
                    store(stepRotRow1, r1);
                    store(stepRotRow2, r2);
                    store(stepRotRow3, VF00);
                }
                store(stepOffset, mat4_mul_vec4(load(stepRotRow0), load(stepRotRow1), load(stepRotRow2),
                                                load(stepRotRow3), load(stepOffset)));
                store(tmp->base.layoutClass->posPtr.get(), vadd_xyz(load(curBasePos), load(stepOffset)));
                rootHeight = tmp->base.characterClass.get()->rootOffset[1];
            } else {
                float* const s0 = moveDir;
                {
                    const vec4f vf5 = vsub(load(goalPos), load(startPos));
                    store(s0, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, dot3(vf5, vf5)))));
                }
                moveDir[3] = 1.0f;
                ::manager::AnimationClass* const tgt = ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr);
                ::gamecore::analyzeMotionProperty2XZ(ps2ptr<std::uint8_t>(tmp->base.object.addr),
                                                     ps2ptr<std::uint8_t>(tgt->curAnimation.addr), &magnitude, nullptr,
                                                     nullptr, 1.0f, birdCtrl->stopStartFrame,
                                                     tgt->animationFrame);  // 0x401E39B4
                magnitude = magnitude * distRatio;
                store(s0, vmulbc_xyz_x(load(s0), qmtc2(magnitude)));
                store(tmp->base.layoutClass->posPtr.get(), vadd_xyz(load(startPos), load(s0)));
                rootHeight = tmp->base.characterClass.get()->rootOffset[1];
            }
            birdCtrl->stopRootHeight = rootHeight;  // 0x401E39FC
            {
                float* const p = tmp->base.layoutClass->posPtr.get();
                p[1] = p[1] + rootHeight;
            }
            birdCtrl->moveSpeed =
                (distRatio * vu0::vsqrt(dot3(load(tmp->base.characterClass.get()->motionBasicVelocity),
                                             load(tmp->base.characterClass.get()->motionBasicVelocity)))) *
                gcg->animeDeltaInv;
            return;
        }

        if (birdCtrl->routeAttackMode == 3u) {  // 0x401E3A5C
            birdCtrl->attackModeTime = birdCtrl->attackModeTime + gcg->animeDelta;
            {
                const float newSpeed = birdCtrl->moveSpeed + birdCtrl->moveAccel * gcg->animeDelta;
                birdCtrl->moveSpeed = newSpeed;
                if (newSpeed < 0.0f)
                    birdCtrl->moveSpeed = 0.0f;
            }
            float* const attackPos = birdCtrl->routeAttackPos;
            float attackRadius;
            {
                const vec4f d = vsub(load(attackPos), load(birdCtrl->attackStartPos));
                const vec4f vf7 = vmul(d, d);
                attackRadius = vsqrt(vaddbc_z(vf7, vf7).x);
            }
            float* const pos = tmp->base.layoutClass->posPtr.get();
            float approachRatio;
            {
                const vec4f d = vsub(load(attackPos), load(pos));
                const vec4f vf7 = vmul(d, d);
                approachRatio = vu0::vdiv(vsqrt(vaddbc_z(vf7, vf7).x), attackRadius);
            }
            approachRatio = approachRatio * approachRatio;
            if (1.0f < approachRatio)  // 40202e2c
                approachRatio = 1.0f;
            if (birdCtrl->attackModeTime < birdCtrl->attackDelay) {  // 0x401E3B18
                const float heightStep = vu0::vdiv(pos[1] - birdCtrl->routeAttackPos[1], approachRatio);
                vec4f d = vsub(load(pos), load(attackPos));
                d.y = 0.0f;
                d = vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d))));
                store(radialOffset, {d.x * attackRadius, d.y * attackRadius, d.z * attackRadius, d.w * attackRadius});
                birdCtrl->attackStartPos[0] = birdCtrl->routeAttackPos[0] + radialOffset[0];
                birdCtrl->attackStartPos[1] = birdCtrl->routeAttackPos[1] + heightStep;
                birdCtrl->attackStartPos[2] = birdCtrl->routeAttackPos[2] + radialOffset[2];
            }
            {
                const vec4f vf5 = vsub(load(attackPos), load(tmp->base.layoutClass->posPtr.get()));
                store(turnDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, dot3(vf5, vf5)))));
            }
            ::gamecore::getTurnAndPitchFromDir(turnDir, &dirTurn,
                                               &dirPitch);  // 0x401E3BFC
            store(stepPos, quat_axis_z(load(tmp->orientQuat)));
            store(stepPos, vmulbc_xyz_x(load(stepPos), qmtc2(birdCtrl->moveSpeed * gcg->animeDelta)));
            store(stepPos, vadd_xyz(load(stepPos), load(tmp->base.layoutClass->posPtr.get())));
            {
                const vec4f d = vsub(load(attackPos), load(stepPos));
                const vec4f vf7 = vmul(d, d);
                const float r = vu0::vdiv(vsqrt(vaddbc_z(vf7, vf7).x), attackRadius);
                float* const p = tmp->base.layoutClass->posPtr.get();
                const float heightDelta = birdCtrl->attackStartPos[1] - birdCtrl->routeAttackPos[1];
                float r2 = r * r;
                if (1.0f < r2)  // 40202fdc
                    r2 = 1.0f;
                stepPos[1] = p[1] - heightDelta * (approachRatio - r2);
            }
            {
                const vec4f vf5 = vsub(load(stepPos), load(tmp->base.layoutClass->posPtr.get()));
                store(stepDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, dot3(vf5, vf5)))));
            }
            ::gamecore::getTurnAndPitchFromDir(stepDir, &stepTurn,
                                               &stepPitch);  // 0x401E3D1C
            ::kernel::GetQuaternionByEulerYXZ(targetQuat, stepPitch, dirTurn, 0.0f);
            {
                const float delay = birdCtrl->attackDelay;
                const float elapsed = birdCtrl->attackModeTime;
                if (elapsed < delay) {  // 0x401E3D40
                    const float r = ::manager::getRatioFromInterp(delay, elapsed);
                    float* const q = tmp->base.layoutClass->quatPtr.get();
                    std::memcpy(startQuat, birdCtrl->attackStartQuat, 16);
                    if ((__builtin_bit_cast(u32, dot4(load(targetQuat), load(startQuat))) & 0x80000000u) != 0u)
                        store(startQuat, vmulbc_x(load(startQuat), qmtc2(-1.0f)));
                    store(q,
                          vmaddbc_w(vmulabc_x(load(targetQuat), qmtc2(r)), load(startQuat), vsubbc_x(VF00, qmtc2(r))));
                    {
                        const vec4f vf14 = load(q);
                        store(q, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
                    }
                } else {
                    std::memcpy(tmp->base.layoutClass->quatPtr.get(), targetQuat, 16);  // 0x401E3E10
                }
            }
            store(forwardStep, quat_axis_z(load(tmp->base.layoutClass->quatPtr.get())));
            store(forwardStep, vmulbc_xyz_x(load(forwardStep), qmtc2(birdCtrl->moveSpeed * gcg->animeDelta)));
            store(tmp->base.layoutClass->posPtr.get(),
                  vadd_xyz(load(tmp->base.layoutClass->posPtr.get()), load(forwardStep)));
            store(birdCtrl->routeQuat, VF00);
            birdCtrl->roll = 0.0f;
            std::memcpy(birdCtrl->rotQuat, ::IdentityQuaternion, 16);
            return;
        }

        if (birdCtrl->hoverAttack == 2u) {  // 0x401E3EC4
            ::manager::CharaCtrlSetScriptCtrlStatus(
                ps2ptr<std::uint8_t>(tmp->base.object.addr),
                ::kernel::xff_import::importedRecordField(
                    "ScriptCtrlDef_SCRHovering", offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // 0x401E3ED8
            birdCtrl->moveSpeed = 0.0f;
            std::memcpy(hoverVel, tmp->base.characterClass.get()->motionBasicVelocity, 16);
            hoverVel[3] = 1.0f;
            *reinterpret_cast<u32*>(&hoverVel[2]) = 0u;
            {
                vec4f r0, r1, r2;
                quat_matrix_rows(load(tmp->base.layoutClass->quatPtr.get()), r0, r1, r2);
                store(velRotRow0, r0);
                store(velRotRow1, r1);
                store(velRotRow2, r2);
                store(velRotRow3, VF00);
            }
            store(hoverVel, mat4_mul_vec4(load(velRotRow0), load(velRotRow1), load(velRotRow2), load(velRotRow3),
                                          load(hoverVel)));
            store(tmp->base.layoutClass->posPtr.get(),
                  vadd_xyz(load(tmp->base.layoutClass->posPtr.get()), load(hoverVel)));
            return;
        }

        if (tgt0 == birdCtrl->lookBackMotion) {  // 0x401E3FD0
            const float lookBackRatio = ::manager::getRatioFromInterp(
                static_cast<float>(::manager::GetMotionResourceFrames(
                    static_cast<std::int32_t>(tgt0 + offsetof(::manager::MotionKind, resource50)))),
                ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr)->animationFrame);  // 0x401E3FD8 / 3FEC
            if (tmp->base.characterClass.get()->motionShifted != 0) {
                const float shiftSpeed = birdCtrl->moveSpeed;
                std::memcpy(birdCtrl->motionShiftQuat, birdCtrl->lastQuat, 16);
                birdCtrl->motionShiftSpeed = shiftSpeed;
            }
            store(flatZAxis, quat_axis_z(load(tmp->base.layoutClass->quatPtr.get())));
            flatZAxis[1] = 0.0f;  // 0x401E4070, delay slot
            ::kernel::GetQuaternionByAxisDirZY(levelQuat, flatZAxis,
                                               ::YUnitVector);  // 0x401E406C
            const std::int32_t frames = ::manager::GetMotionResourceFrames(static_cast<std::int32_t>(
                ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr)->curAnimation.addr +
                offsetof(::manager::MotionKind, resource50)));
            const float v = ::getValueInterp(
                birdCtrl->motionShiftSpeed, 0.0f, static_cast<float>(frames),
                ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr)->animationFrame);  // 0x401E4098
            std::memcpy(fromQuat, birdCtrl->motionShiftQuat, 16);
            birdCtrl->moveSpeed = v;
            float* const q = tmp->base.layoutClass->quatPtr.get();
            if ((__builtin_bit_cast(u32, dot4(load(levelQuat), load(fromQuat))) & 0x80000000u) != 0u)
                store(fromQuat, vmulbc_x(load(fromQuat), qmtc2(-1.0f)));
            store(q, vmaddbc_w(vmulabc_x(load(levelQuat), qmtc2(lookBackRatio)), load(fromQuat),
                               vsubbc_x(VF00, qmtc2(lookBackRatio))));
            {
                const vec4f vf14 = load(q);
                store(q, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
            }
            {
                vec4f r0, r1, r2;
                quat_matrix_rows(load(tmp->base.layoutClass->quatPtr.get()), r0, r1, r2);
                store(moveRotRow0, r0);
                store(moveRotRow1, r1);
                store(moveRotRow2, r2);
                store(moveRotRow3, VF00);
            }
            store(birdCtrl->routeQuat, VF00);
            birdCtrl->roll = 0.0f;
            std::memcpy(birdCtrl->rotQuat, ::IdentityQuaternion, 16);
        } else {
            const float maxRollSpeed = birdCtrl->maxTurnRate * birdCtrl->turnRollRatio;  // 0x401E41F8
            float* const rotQuat = birdCtrl->rotQuat;
            {
                const vec4f vf14 = load(rotQuat);
                store(rotQuat, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
            }
            std::memcpy(identityQuat, ::IdentityQuaternion, 16);
            const float dt = gcg->animeDelta;
            if ((__builtin_bit_cast(u32, dot4(load(rotQuat), load(identityQuat))) & 0x80000000u) != 0u)
                store(identityQuat, vmulbc_x(load(identityQuat), qmtc2(-1.0f)));
            store(easedRotQuat,
                  vmaddbc_w(vmulabc_x(load(rotQuat), qmtc2(dt)), load(identityQuat), vsubbc_x(VF00, qmtc2(dt))));
            {
                const vec4f vf14 = load(easedRotQuat);
                store(easedRotQuat, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
            }
            {
                float* const q = tmp->base.layoutClass->quatPtr.get();
                store(q, quat_mul(load(easedRotQuat), load(tmp->orientQuat)));
            }
            {
                float* const q = tmp->base.layoutClass->quatPtr.get();
                {
                    const vec4f vf14 = load(q);
                    store(q, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
                }
            }
            {
                vec4f r0, r1, r2;
                quat_matrix_rows(load(tmp->base.layoutClass->quatPtr.get()), r0, r1, r2);
                store(moveRotRow0, r0);
                store(moveRotRow1, r1);
                store(moveRotRow2, r2);
                store(moveRotRow3, VF00);
            }

            float targetRoll = 0.0f;
            if (::gamecore::birdCtrlIsFlapMotionPlaying(s3) == 0u) {  // 0x401E43D0
                vec4f z = quat_axis_z(load(rotQuat));
                z.y = 0.0f;
                {
                    const vec4f vf5 = z;
                    store(flatRotZ, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, dot3(vf5, vf5)))));
                }
                const float a = ::kernel::iosGetATan2fExact(flatRotZ[0],
                                                            flatRotZ[2]);  // 0x401E444C
                targetRoll = ::gamecore::adjustAngleForLimit(a * birdCtrl->turnRollRatio, birdCtrl->rollLimit);
            }
            const float clearance = tmp->groundClearance;
            if (0.0f < clearance && 0.0f < birdCtrl->rollClearanceDist &&
                clearance < birdCtrl->rollClearanceDist) {  // 0x401E4470..90
                const float as =
                    ::kernel::iosGetASinfExact(::vu0::ps2_div(clearance, birdCtrl->rollClearanceDist));  // 0x401E44A4
                targetRoll = ::gamecore::adjustAngleForLimit(targetRoll, std::fabs(as));
            }

            float t = ::gamecore::adjustAngleForLimit(targetRoll - birdCtrl->roll, maxRollSpeed);  // 0x401E44CC
            birdCtrl->rollSpeed = t;
            t = ::gamecore::adjustAngleForLimit(t, maxRollSpeed);
            birdCtrl->rollSpeed = t;
            const float nv = birdCtrl->roll + t * gcg->animeDelta;
            birdCtrl->roll = nv;
            const float lim = ::gamecore::adjustAngleForLimit(nv, birdCtrl->rollLimit);  // 0x401E44FC
            birdCtrl->roll = lim;
            ::kernel::GetQuaternionByEulerYXZ(rollQuat, 0.0f, 0.0f, -lim);
            {
                float* const q = tmp->base.layoutClass->quatPtr.get();
                store(q, quat_mul(load(rollQuat), load(q)));
            }
            {
                float* const q = tmp->base.layoutClass->quatPtr.get();
                {
                    const vec4f vf14 = load(q);
                    store(q, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
                }
            }
            const float newSpeed = birdCtrl->moveSpeed + birdCtrl->moveAccel * gcg->animeDelta;
            birdCtrl->moveSpeed = newSpeed;
            if (newSpeed < 0.0f)
                birdCtrl->moveSpeed = 0.0f;
        }

        // 0x401E45AC
        std::memcpy(localVel, tmp->base.characterClass.get()->motionBasicVelocity, 16);
        float forwardVel = localVel[2];
        if (forwardVel < 0.0f) {
            forwardVel = 0.0f;
            localVel[2] = forwardVel;
        }
        localVel[2] = forwardVel * (birdCtrl->rootVelScale * birdCtrl->moveSpeed);
        {
            const vec4f a = vmulbc_xyz_x(load(::ZUnitVector), qmtc2(birdCtrl->moveSpeed * gcg->animeDelta));
            const vec4f b = load(localVel);
            store(moveStep, {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w});
        }
        moveStep[3] = 1.0f;
        store(moveStep, mat4_mul_vec4(load(moveRotRow0), load(moveRotRow1), load(moveRotRow2), load(moveRotRow3),
                                      load(moveStep)));
        store(tmp->base.layoutClass->posPtr.get(), vadd_xyz(load(tmp->base.layoutClass->posPtr.get()), load(moveStep)));
    }();

    std::memcpy(birdCtrl->lastQuat, tmp->base.layoutClass->quatPtr.get(),
                16);  // 0x401E47F4
}

}  // namespace gamecore

#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/character/character_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {

inline void computeCharacterTurnAngles(uint8_t* obj);
inline void computeMovementDirectionCollision(uint32_t targetPos, uint32_t targetDir, int32_t steerActive,
                                              int32_t approachLocked, int32_t finalAttain, int32_t attainExec,
                                              uint32_t fastLegTmpWork);

// Exact port of updateFastLegCtrlWork (RETAIL GAMECORE 0x40204E88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E5BC0 -- user path work and character class offsets
// UPGRADED: mods -- updateFastLegCtrlWork is hookable
inline void updateFastLegCtrlWork(void* obj, std::uint8_t* moveWork, std::uint8_t* legWork) {
    AOM_MOD_HOOK(updateFastLegCtrlWork, obj, moveWork, legWork);
    using namespace vu0;
    using u32 = std::uint32_t;
    using ::kernel::ps2mem::ps2ptr;

    static thread_local std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(704, 0x40);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    std::uint8_t* const rebaseMtx = sp + 0x1c0;
    float* const localTarget = reinterpret_cast<float*>(sp + 0x1c0);
    std::uint8_t* const savedAttainRange = sp + 0x1c0;
    float* const sp1D0 = reinterpret_cast<float*>(sp + 0x1d0);
    float* const sp1E0 = reinterpret_cast<float*>(sp + 0x1e0);
    std::uint8_t* const clipRecord = sp + 0x200;
    u32& sp250 = *reinterpret_cast<u32*>(sp + 0x250);
    u32& activeFlag = *reinterpret_cast<u32*>(sp + 0x254);

    std::uint8_t* const tmpWork = sp + 16;
    ::gamecore::FastLegTmpWork* const s1Tmp = reinterpret_cast<::gamecore::FastLegTmpWork*>(tmpWork);
    std::uint8_t* const s2 = moveWork;
    ::gamecore::FastLegCtrlWork* const s2Fast = reinterpret_cast<::gamecore::FastLegCtrlWork*>(s2);
    std::uint8_t* const s6 = legWork;
    ::gamecore::UserPathWork* const s6Obj = reinterpret_cast<::gamecore::UserPathWork*>(s6);
    bool stopTurnPending = false;

    ::gamecore::_initBaseMoveTmpWork(obj, reinterpret_cast<u32*>(tmpWork), reinterpret_cast<u32*>(s2), s6);

    {
        const vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};
        const vec4f q = load(ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->rootQuaternion);
        const vec4f vf11 = {q.y, q.z, q.x, q.w};
        const vec4f vf10 = {q.y + vf11.x * vf12.x, q.z + vf11.y * vf12.y, q.x + vf11.z * vf12.z, 0.0f};
        const vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
        const vec4f acc = {vf11.y * vf10.z, vf11.z * vf10.x, vf11.x * vf10.y, 0.0f};
        vec4f vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, 0.0f};
        vec4f vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, 0.0f};
        vec4f vf17 = {vf13.y + vf13.x, vf13.z + vf13.y, vf13.x + vf13.z, 0.0f};
        vf15 = {vf15.y, vf15.z, vf15.x, 0.0f};
        vec4f vf14 = {1.0f - vf17.x, 1.0f - vf17.y, 1.0f - vf17.z, 0.0f};
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        store(s1Tmp->base.invRotMatrix[0], vf14);
        store(s1Tmp->base.invRotMatrix[1], vf15);
        store(s1Tmp->base.invRotMatrix[2], vf16);
        store(s1Tmp->base.invRotMatrix[3], VF00);
    }

    // 0x401E5C9C: 3x3 transpose (MMI; t3 = qmfc2 vf0) and translation -R^T * row3.
    {
        std::uint8_t* const invRot = reinterpret_cast<std::uint8_t*>(s1Tmp->base.invRotMatrix);
        const vec4f vf24 = load(invRot + 48);
        const float neg = VF00.x - VF00.w;
        vec4f vf28 = {vf24.x * neg, vf24.y * neg, vf24.z * neg, 0.0f};
        vec4i t3;
        std::memcpy(&t3, &VF00, 16);
        const vec4i t0 = load_i(invRot), t1 = load_i(invRot + 16), t2 = load_i(invRot + 32);
        const vec4i t4 = pextlw(t1, t0), t5 = pextuw(t1, t0);
        const vec4i t6 = pextlw(t3, t2), t7 = pextuw(t3, t2);
        const vec4i c0 = pcpyld(t6, t4), c1 = pcpyud(t4, t6), c2 = pcpyld(t7, t5);
        vec4f r0, r1, r2;
        std::memcpy(&r0, &c0, 16);
        std::memcpy(&r1, &c1, 16);
        std::memcpy(&r2, &c2, 16);
        vec4f vf29 = mat4_mul_vec4(r0, r1, r2, VF00, vf28);
        vf29.w = 0.0f + VF00.w;
        store(invRot, r0);
        store(invRot + 16, r1);
        store(invRot + 32, r2);
        store(invRot + 48, vf29);
    }

    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(s1Tmp->base.rotMatrix),
                       reinterpret_cast<std::uint8_t*>(s1Tmp->base.invRotMatrix));
    s1Tmp->fastLegCtrlWork.addr = static_cast<u32>(reinterpret_cast<std::uintptr_t>(s2));
    ::gamecore::computeCharacterTurnAngles(tmpWork);

    if (s1Tmp->wantBack != 0u) {
        const vec4f d = vsub(load(s1Tmp->localAttainPos), load(s1Tmp->localSelfPos));
        const float dist = vu0::vsqrt(d.x * d.x + d.z * d.z);
        const float reach = s6Obj->attainRange[5] + s6Obj->attainRange[2];
        bool rebase = true;
        if (s1Tmp->base.passageWork[0].addr != 0u && s1Tmp->base.passageWork[1].addr == 0u &&
            std::fabs(s1Tmp->targetDirAngle) <= 0x1.921fb4p+0f && dist < reach) {
            rebase = false;
        }
        if (rebase) {
            std::uint8_t* const s0 = rebaseMtx;
            ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(s0));
            *reinterpret_cast<float*>(rebaseMtx + 0x28) = -1.0f;
            for (int r = 0; r < 4; ++r) {
                std::uint8_t* const row = reinterpret_cast<std::uint8_t*>(s1Tmp->base.invRotMatrix[r]);
                store(row, mat4_mul_vec4(load(s0), load(s0 + 16), load(s0 + 32), load(s0 + 48), load(row)));
            }
            ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(s1Tmp->base.rotMatrix),
                               reinterpret_cast<std::uint8_t*>(s1Tmp->base.invRotMatrix));
            ::gamecore::computeCharacterTurnAngles(tmpWork);
            s1Tmp->facingFlipped = 1u;
        }
    }

    ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->variablePlaybackRate = 1.0f;
    ::gamecore::SCRCharaTurnDirectInput(static_cast<std::uint8_t*>(obj), 0.0f);
    if (::gamecore::fastLegCtrlIsTargetObj(tmpWork) == 0u) {
        s2Fast->rootTurnScaleRatio = 1.0f;
        ::gamecore::SCRSetCharaRootTurnScaleRatio(1.0f, obj);
    } else {
        float ratio = s2Fast->rootTurnScaleRatio;
        if (!(0.0f <= ratio) || !(ratio <= 1.0f))
            ratio = 1.0f;
        ::gamecore::SCRSetCharaRootTurnScaleRatio(ratio, obj);
    }
    s2Fast->interpSpeed = ::getValueInterp(s2Fast->interpSpeed, s1Tmp->speedXZ, 0x1.333332p-3f,
                                           gcGlobal()->animeDelta);  // gcGlobalVar+0x190
    ::gamecore::_initMovePathWork(tmpWork, &s1Tmp->base.movePathWork, s2Fast->pathReachRadius);

    {
        const u32 target = s2Fast->stopMotion;
        if (target != 0u &&
            target != ps2ptr<::manager::AnimationClass>(s1Tmp->base.animationClass.addr)->curAnimation.addr) {
            if (s2Fast->runStopTurnMotion0 == target || s2Fast->runStopTurnMotion1 == target)
                stopTurnPending = true;
            s2Fast->stopMotion = 0u;
        }
    }

    if (::gamecore::_compPassagePos(tmpWork) != 0u) {
        std::memcpy(s2Fast->base.passagePos, ps2ptr<std::uint8_t>(s1Tmp->base.passageWork[0].addr), 16);
        ::gamecore::resetFastLegCtrlTarget(s2);
    }

    // The 0x4020F700 / 0x4020F704 cells hold 0x7FFFFFFF / 0xFFFFFFFF, the R5900's +max and -max
    // (NaN on the host), the "unset" values 0x401E8A40 stores at +0x70 / +0xE8: compare the bits.
    if (reinterpret_cast<std::uint32_t&>(s2Fast->prevSteerAngle) == reinterpret_cast<u32&>(fastLegTargetUnset()))
        s2Fast->prevSteerAngle = s1Tmp->targetDirAngle;

    if (reinterpret_cast<std::uint32_t&>(s2Fast->base.exec) == 0u) {
        std::memcpy(s2Fast->base.passagePos, ::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::gamecore::fltMaxVector),
                    16);  // fltMaxVector
        ::gamecore::resetFastLegCtrlTarget(s2);
        return;
    }
    if (s1Tmp->base.passageWork[0].addr == 0u)
        return;

    if (s1Tmp->base.passageWork[1].addr != 0u) {
        if (!(0.0f < s1Tmp->base.motionRotationLimit)) {
            ::gamecore::computeCharacterTurnAngle(static_cast<u32>(reinterpret_cast<std::uintptr_t>(tmpWork)), 0, 0);
            return;
        }
        std::uint8_t* const s0 = reinterpret_cast<std::uint8_t*>(localTarget);
        sp250 = 0u;
        ::gamecore::computeSpiralPathRotation(reinterpret_cast<float*>(s0), tmpWork);
        activeFlag = 1u;
        std::uint8_t* const s4p = reinterpret_cast<std::uint8_t*>(sp1D0);
        std::uint8_t* const rotMat = reinterpret_cast<std::uint8_t*>(s1Tmp->base.rotMatrix);
        std::uint8_t* const footVec = reinterpret_cast<std::uint8_t*>(sp1E0);
        std::uint8_t* const attainPos = reinterpret_cast<std::uint8_t*>(s1Tmp->localAttainPos);
        std::uint8_t* const targetDir = reinterpret_cast<std::uint8_t*>(s1Tmp->localTargetDir);
        store(s4p, mat4_mul_vec4(load(rotMat), load(rotMat + 16), load(rotMat + 32), load(rotMat + 48), load(s0)));

        const std::int64_t hit = ::manager::ClipCollisionDirectCallBackDoubleSide(
            reinterpret_cast<std::int32_t*>(clipRecord),
            ::kernel::ps2mem::ps2ptr<float>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(s1Tmp->base.layoutClass.addr)->posPtr.addr),
            reinterpret_cast<float*>(s4p),
            static_cast<std::int32_t>(
                reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)),  // gcGlobalVar+0x238
            1, nullptr, static_cast<std::int32_t (*)(void*, void*, void*, void*, float)>(nullptr), nullptr,
            static_cast<std::int32_t (*)(void*, void*)>(nullptr), nullptr);
        if (hit != 0) {
            store(s0, mat4_mul_vec4(load(s1Tmp->base.invRotMatrix[0]), load(s1Tmp->base.invRotMatrix[1]),
                                    load(s1Tmp->base.invRotMatrix[2]), load(s1Tmp->base.invRotMatrix[3]),
                                    load(clipRecord + 0x40)));
            ::gamecore::CalcFootVec(reinterpret_cast<float*>(footVec), reinterpret_cast<const float*>(s0),
                                    reinterpret_cast<const float*>(attainPos),
                                    reinterpret_cast<const float*>(targetDir));
            const float footLen = vsqrt(dot3(load(footVec), load(footVec)));
            if (ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->collisionSphereRadius <= footLen) {
                const vec4f v = load(footVec);
                store(footVec, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
                const float excess =
                    footLen - ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->collisionSphereRadius;
                store(footVec, vmulbc_xyz_x(load(footVec), qmtc2(excess)));
                store(s0, vadd(load(s0), load(footVec)));
                localTarget[3] = 1.0f;
            } else {
                activeFlag = 0u;
                std::memcpy(localTarget, attainPos, 16);
            }
            store(s4p, mat4_mul_vec4(load(rotMat), load(rotMat + 16), load(rotMat + 32), load(rotMat + 48), load(s0)));
        }

        u32 active = activeFlag;
        if (ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->controlMode == s2Fast->backCtrlMode)
            active = 0u;
        activeFlag = active;
        if (active != 0u) {
            if (s2Fast->approachLocked != 0u) {
                std::memcpy(s4p, s2Fast->steerTargetPos, 16);
                store(s0,
                      mat4_mul_vec4(load(s1Tmp->base.invRotMatrix[0]), load(s1Tmp->base.invRotMatrix[1]),
                                    load(s1Tmp->base.invRotMatrix[2]), load(s1Tmp->base.invRotMatrix[3]), load(s4p)));
            } else {
                const float distToLine = ::gamecore::CalcDistancePointAndLine(
                    reinterpret_cast<const float*>(s0), reinterpret_cast<const float*>(attainPos),
                    reinterpret_cast<const float*>(targetDir));
                if (distToLine <= s1Tmp->base.movePathWork.reachRadius) {
                    const float curInterp = s2Fast->interpSpeed;
                    // +0xE8 can hold the R5900 -max 0xFFFFFFFF, which is below every value there.
                    const bool below = (reinterpret_cast<std::uint32_t&>(s2Fast->peakInterpSpeed) == 0xFFFFFFFFu)
                                           ? (reinterpret_cast<std::uint32_t&>(s2Fast->interpSpeed) != 0xFFFFFFFFu)
                                           : (s2Fast->peakInterpSpeed < curInterp);
                    if (below) {
                        s2Fast->peakInterpSpeed = curInterp;
                        std::memcpy(s2Fast->steerTargetPos, s4p, 16);
                    } else {
                        std::memcpy(s4p, s2Fast->steerTargetPos, 16);
                        store(s0, mat4_mul_vec4(load(s1Tmp->base.invRotMatrix[0]), load(s1Tmp->base.invRotMatrix[1]),
                                                load(s1Tmp->base.invRotMatrix[2]), load(s1Tmp->base.invRotMatrix[3]),
                                                load(s4p)));
                    }
                    if (s2Fast->peakMotionSpeed < s1Tmp->base.motionSpeed)
                        s2Fast->peakMotionSpeed = s1Tmp->base.motionSpeed;
                    reinterpret_cast<std::uint32_t&>(s2Fast->timeSincePeak) = 0u;
                } else {
                    const float peakInterp = s2Fast->peakInterpSpeed;
                    if (reinterpret_cast<std::uint32_t&>(s2Fast->peakInterpSpeed) ==
                        reinterpret_cast<u32&>(fastLegFootUnset())) {
                        ::gamecore::CalcFootVec(reinterpret_cast<float*>(footVec), reinterpret_cast<const float*>(s0),
                                                reinterpret_cast<const float*>(attainPos),
                                                reinterpret_cast<const float*>(targetDir));
                        const float ratio =
                            ::vu0::ps2_div((distToLine - s1Tmp->base.movePathWork.reachRadius), distToLine);
                        store(footVec, vmulbc_xyz_x(load(footVec), qmtc2(ratio)));
                        store(s0, vadd(load(s0), load(footVec)));
                        localTarget[3] = 1.0f;
                        store(s4p, mat4_mul_vec4(load(rotMat), load(rotMat + 16), load(rotMat + 32), load(rotMat + 48),
                                                 load(s0)));
                        sp250 = 1u;
                        std::memcpy(s2Fast->steerTargetPos, s4p, 16);
                    } else {
                        std::memcpy(s4p, s2Fast->steerTargetPos, 16);
                        store(s0, mat4_mul_vec4(load(s1Tmp->base.invRotMatrix[0]), load(s1Tmp->base.invRotMatrix[1]),
                                                load(s1Tmp->base.invRotMatrix[2]), load(s1Tmp->base.invRotMatrix[3]),
                                                load(s4p)));
                        const float curInterp = s2Fast->interpSpeed;
                        if (peakInterp < curInterp) {
                            const float sincePeak = s2Fast->timeSincePeak;
                            float decelDist = peakInterp - curInterp;
                            decelDist = ::vu0::ps2_div(decelDist, sincePeak);
                            decelDist = decelDist * 0.5f;
                            decelDist = decelDist * sincePeak;
                            decelDist = decelDist * sincePeak;
                            const float reachDist = (curInterp * sincePeak + decelDist) * 0x1.0cccccp+0f;  // 0x3F866666
                            const vec4f d =
                                vsub(load(s4p),
                                     load(ps2ptr<std::uint8_t>(
                                         ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(s1Tmp->base.layoutClass.addr)
                                             ->posPtr.addr)));
                            if (vsqrt(dot3(d, d)) < reachDist) {
                                if (s2Fast->peakMotionSpeed < s1Tmp->base.motionSpeed * 0x1.0cccccp+0f ||
                                    peakInterp * 1.25f < curInterp) {
                                    sp250 = 1u;
                                }
                            }
                        }
                    }
                }
            }
        }

        {
            vec4f off = vsub(load(s0), load(s1Tmp->localSelfPos));
            store(footVec, off);
            *reinterpret_cast<u32*>(&sp1E0[1]) = 0u;
            const float len = vsqrt(dot3(load(footVec), load(footVec)));
            store(footVec, vmulbc_xyz_x(load(footVec), qmtc2(::vu0::ps2_div(1.0f, len))));
            off = load(footVec);
            const vec4f dir = load(targetDir);
            const float dot = off.x * dir.x + off.y * dir.y + off.z * dir.z;

            u32 locked = s2Fast->approachLocked;
            if (locked == 0u && !(len < s6Obj->passageRange) && !(dot <= 0.0f) &&
                !(len < s2Fast->interpSpeed * 0x1.555554p-3f) && activeFlag != 0u) {
                ::gamecore::computeMovementDirectionCollision(
                    static_cast<u32>(reinterpret_cast<std::uintptr_t>(s0)),
                    static_cast<u32>(reinterpret_cast<std::uintptr_t>(targetDir)), static_cast<std::int32_t>(sp250), 0,
                    0, 0, static_cast<u32>(reinterpret_cast<std::uintptr_t>(tmpWork)));
                return;
            }
            if (activeFlag != 0u) {
                locked = 1u;
                s2Fast->approachLocked = 1u;
            }
            std::uint8_t* const toward = (s1Tmp->base.movePathWork.passage1HasRadius != 0u)
                                             ? reinterpret_cast<std::uint8_t*>(s1Tmp->localPathDir)
                                             : reinterpret_cast<std::uint8_t*>(s1Tmp->localBisectDir);
            ::gamecore::computeMovementDirectionCollision(
                static_cast<u32>(reinterpret_cast<std::uintptr_t>(s1Tmp->localAttainPos)),
                static_cast<u32>(reinterpret_cast<std::uintptr_t>(toward)), static_cast<std::int32_t>(sp250),
                static_cast<std::int32_t>(locked), 0, 0, static_cast<u32>(reinterpret_cast<std::uintptr_t>(tmpWork)));
        }
        return;
    }

    if (stopTurnPending) {
        ::gamecore::setLockPassageWork(static_cast<int>(static_cast<u32>(reinterpret_cast<std::uintptr_t>(s6))), 0);
        ::gamecore::forceSetWayFinish(static_cast<int>(static_cast<u32>(reinterpret_cast<std::uintptr_t>(s6))));
        return;
    }

    // a1 is forwarded, not set: *(s1+0x0C) from the 0x401E5F74 delay slot.
    std::int32_t layout =
        ::chkAttainExecLayout(s6, ps2ptr<std::uint8_t>(s1Tmp->base.passageWork[0].addr),
                              ps2ptr<const ::manager::LayoutClass>(s1Tmp->base.layoutClass.addr),
                              ps2ptr<const ::manager::CharacterClass>(s1Tmp->base.characterClass.addr));
    if (static_cast<u32>(s6Obj->attainMode) == 0u) {
        ::gamecore::setLockPassageWork(static_cast<int>(static_cast<u32>(reinterpret_cast<std::uintptr_t>(s6))), 1);
    } else if (s2Fast->runStopTurnMotion0 != s2Fast->stopMotion && s2Fast->runStopTurnMotion1 != s2Fast->stopMotion) {
        ::gamecore::setLockPassageWork(static_cast<int>(static_cast<u32>(reinterpret_cast<std::uintptr_t>(s6))), 0);
    }

    if (ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->controlMode == s2Fast->base.stopCtrlMode &&
        ::gamecore::fastLegCtrlIsTargetObj(tmpWork) == 0u && layout == ::gamecore::kAttainExecInside &&
        (static_cast<u32>(s6Obj->attainDirOn) == 0u || static_cast<u32>(s6Obj->attainMode) != 0u ||
         std::fabs(s1Tmp->attainDirAngle) < 0x1.657182p-4f)) {
        ::gamecore::setLockPassageWork(static_cast<int>(static_cast<u32>(reinterpret_cast<std::uintptr_t>(s6))), 0);
        ::gamecore::_setAttainFlagBaseMoveWork(reinterpret_cast<std::int32_t*>(s2), 1);
        return;
    }

    if (s1Tmp->attainRangeHit != 0u) {
        std::uint8_t* const pathAttainRange = reinterpret_cast<std::uint8_t*>(&s6Obj->attainRange[0]);
        std::memcpy(savedAttainRange, pathAttainRange, 32);
        std::memcpy(pathAttainRange, s1Tmp->attainRange, 32);
        layout = ::chkAttainExecLayout(s6, reinterpret_cast<std::uint8_t*>(s1Tmp->attainPos),
                                       ps2ptr<const ::manager::LayoutClass>(s1Tmp->base.layoutClass.addr),
                                       ps2ptr<const ::manager::CharacterClass>(s1Tmp->base.characterClass.addr));
        std::memcpy(pathAttainRange, savedAttainRange, 32);
    }

    if (0.0f < s1Tmp->base.motionRotationLimit) {
        std::uint8_t* const toward = (s1Tmp->hasAttainDir != 0u)
                                         ? reinterpret_cast<std::uint8_t*>(s1Tmp->localAttainDir)
                                         : reinterpret_cast<std::uint8_t*>(s1Tmp->localTargetDir);
        ::gamecore::computeMovementDirectionCollision(
            static_cast<u32>(reinterpret_cast<std::uintptr_t>(s1Tmp->localAttainPos)),
            static_cast<u32>(reinterpret_cast<std::uintptr_t>(toward)), 0, 0, 1, layout,
            static_cast<u32>(reinterpret_cast<std::uintptr_t>(tmpWork)));
    } else {
        std::memcpy(s2Fast->lastPassagePos, s1Tmp->attainPos, 16);
        s2Fast->prevSteerAngle = s1Tmp->targetDirAngle;
        ::gamecore::computeCharacterTurnAngle(static_cast<u32>(reinterpret_cast<std::uintptr_t>(tmpWork)), 1, layout);
    }
}

}  // namespace gamecore

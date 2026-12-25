#pragma once
#include "horse_common_decls.h"
#include "../path/user_path_work_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "horse_move_data_struct.h"
#include "../script/scr_mode_status_struct.h"

extern void analyzeCharacterMotionDirection(::gamecore::HorseTmpWork* tmp);
extern void checkArcAngleThreshold(uint8_t* tmpRaw, uint8_t* attainFlag);
extern void traceRotatedMovementPath(float* outPos, int32_t horseTmpWorkAddr);
extern void updateMovementSteering(uint32_t attainFlag, uint32_t horseTmpAddr, uint8_t* targetPos, uint8_t* targetDir,
                                   uint32_t a2, uint32_t lockedFlag);

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

inline void SetObjectGeoAndUnparent(uint32_t objId, uint32_t rootQuat, uint8_t* geoSource);
namespace manager {
inline float getRatioFromInterp(float total, float current);
}  // namespace manager
namespace kernel {
inline void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);
}  // namespace kernel

namespace gamecore {
inline void* getLineDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);
inline void resetHorseCtrlTarget(uint8_t* horseCtrlRaw);
inline bool moveCtrlWallJudgeFunc(void* collisionRec, const void* wallJudgeCtx);
inline void setAttainRadPathWork(uint32_t radiusBits, int pathWork);

// Exact port of updateHorseCtrlWork (RETAIL GAMECORE 0x40208E60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E9B50 -- character class offsets (+0x470 / +0x5E4 / +0x400 / +0x3E4 / +0x750); the forward rows are built and inverted in the frame (no iosInverseMatrix); the work +0x3C gate; the class +0xCEC byte replaces the area test, and its off arm turns toward the passage through SetObjectGeoAndUnparent and raises SCRStop
// UPGRADED: mods -- updateHorseCtrlWork is hookable
inline void updateHorseCtrlWork(void* horseObj, uint8_t* horseCtrlWork, uint8_t* userPathWork) {
    AOM_MOD_HOOK(updateHorseCtrlWork, horseObj, horseCtrlWork, userPathWork);
    using namespace vu0;

    // The R5900 FPU compares (c.eq.s / c.lt.s) have no NaN: an exponent-255 operand reads as
    // +-FLT_MAX and a zero-exponent one as +-0 (vu0::detail_vu0::flushIn). resetHorseCtrlTarget
    // seeds s2+0x60/+0xa8 with 0x7FFFFFFF and s2+0xa4 with 0xFFFFFFFF, which a host float compare reads as NaN.

    // The frame lives in the low-4GB arena: s3 (sp+16) and the quaternion at sp+416 go to callees as 4-byte words.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(752, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
    std::uint8_t* const sp10 = sp + 0x10;
    std::uint8_t* const sp180 = sp + 0x180;
    std::uint8_t* const sp190 = sp + 0x190;
    std::uint8_t* const sp1A0 = sp + 0x1a0;
    std::uint8_t* const sp1B0 = sp + 0x1b0;
    std::uint8_t* const sp1C0 = sp + 0x1c0;
    std::uint8_t* const clipRecord = sp + 0x1d0;
    float* const hitPos = reinterpret_cast<float*>(sp + 0x210);
    std::uint8_t* const wallJudgeCtx = sp + 0x220;
    float& turnLimitDeg = *reinterpret_cast<float*>(sp + 0x260);
    float* const sp270 = reinterpret_cast<float*>(sp + 0x270);
    int32_t& sp280 = *reinterpret_cast<int32_t*>(sp + 0x280);

    uint8_t* const s1 = reinterpret_cast<uint8_t*>(horseObj);
    uint8_t* const s2 = horseCtrlWork;
    ::gamecore::HorseCtrlWork* const s2Obj = reinterpret_cast<::gamecore::HorseCtrlWork*>(s2);
    uint8_t* const tmpBytes = sp10;
    ::gamecore::HorseTmpWork* const tmp = reinterpret_cast<::gamecore::HorseTmpWork*>(tmpBytes);
    uint8_t* const s6 = userPathWork;
    ::gamecore::UserPathWork* const s6Obj = reinterpret_cast<::gamecore::UserPathWork*>(s6);
    const auto at = [](uint32_t addr) -> uint8_t* { return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(addr)); };
    const auto mul4 = [](const uint8_t* m, const vec4f& v) {
        return mat4_mul_vec4(load(m), load(m + 16), load(m + 32), load(m + 48), v);
    };
    const auto norm3 = [](uint8_t* p) { store(p, normalize3(load(p))); };
    const auto xzDist = [](const vec4f& a, const vec4f& b) {
        const vec4f d = vsub(a, b);
        return vsqrt(detail_vu0::vuAdd(detail_vu0::vuMul(d.x, d.x), detail_vu0::vuMul(d.z, d.z)));
    };
    const auto dot3s = [](const vec4f& a,
                          const vec4f& b) {  // vaddbc.x.w vf7 = 1; vaddabc.x.x; vmaddabc.x.y; vmaddbc.x.z
        const vec4f p = vmul(a, b);
        return detail_vu0::vuAdd(detail_vu0::vuAdd(detail_vu0::vuAdd(VF00.x, p.x), p.y), p.z);
    };

    _initBaseMoveTmpWork(s1, reinterpret_cast<uint32_t*>(tmpBytes), reinterpret_cast<uint32_t*>(s2), s6);

    uint8_t* const cc = ::kernel::ps2mem::ps2ptr<uint8_t>(tmp->base.characterClass.addr);
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(cc + 0x470), r0, r1, r2);
        store(tmp->base.rotMatrix[0], r0);
        store(tmp->base.rotMatrix[1], r1);
        store(tmp->base.rotMatrix[2], r2);
        store(tmp->base.rotMatrix[3], VF00);
        // s3+32: the rigid inverse (rotation transposed with vf0 as the 4th row, translation -R^T t, w = 1).
        const vec4f t = load(tmp->base.rotMatrix[3]);
        const vec4f negT = {-t.x, -t.y, -t.z, 0.0f};
        const vec4f c0 = {r0.x, r1.x, r2.x, VF00.x};
        const vec4f c1 = {r0.y, r1.y, r2.y, VF00.y};
        const vec4f c2 = {r0.z, r1.z, r2.z, VF00.z};
        vec4f c3 = mat4_mul_vec4(c0, c1, c2, VF00, negT);
        c3.w = vadd(vsub(c3, c3), VF00).w;
        store(tmp->base.invRotMatrix[0], c0);
        store(tmp->base.invRotMatrix[1], c1);
        store(tmp->base.invRotMatrix[2], c2);
        store(tmp->base.invRotMatrix[3], c3);
    }
    const float playbackRate = 1.0f;
    tmp->horseCtrlWork.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(s2));
    ::analyzeCharacterMotionDirection(tmp);
    reinterpret_cast<::manager::CharacterClass*>(cc)->variablePlaybackRate = playbackRate;
    SCRCharaTurnDirectInput(s1, 0.0f);
    analyzeMotionProperty(s1, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(*tmp->base.animationClass.get())),
                          sp270, &sp270[1], &tmp->motionDirAngle, playbackRate, 0.0f);
    s2Obj->interpSpeed = ::vu0::ps2_fmul(::vu0::ps2_div(sp270[0], sp270[1]), tmp->base.motionSpeed);
    _initMovePathWork(tmpBytes, &tmp->base.movePathWork, s2Obj->pathReachRadius);

    if (s2Obj->stopMotion != 0 && s2Obj->stopMotion != *tmp->base.animationClass.get())
        s2Obj->stopMotion = 0;

    if (_compPassagePos(tmpBytes) != 0) {
        store(s2Obj->base.passagePos, load(tmp->base.passageWork[0].get()));
        resetHorseCtrlTarget(s2);
    }
    // .data 0x40233D3C holds 0x7FFFFFFF, the sentinel resetHorseCtrlTarget stores to s2+0x60.
    if (::vu0::detail_vu0::flushIn(s2Obj->prevSteerAngle) == ::vu0::detail_vu0::flushIn(horseCtrlTargetUnset()))
        s2Obj->prevSteerAngle = tmp->targetDirAngle;

    if (s2Obj->base.exec == 0) {
        std::memcpy(s2Obj->base.passagePos,
                    ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::gamecore::fltMaxVector)),
                    16);  // fltMaxVector
        resetHorseCtrlTarget(s2);
        return;
    }
    if (s2Obj->freeze != 0)
        return;

    uint8_t* const lc = ::kernel::ps2mem::ps2ptr<uint8_t>(tmp->base.layoutClass.addr);
    const ::manager::LayoutClass* const lcObj = reinterpret_cast<const ::manager::LayoutClass*>(lc);
    uint8_t* const passage = tmp->base.passageWork[0].get();
    if (static_cast<std::int8_t>(reinterpret_cast<const ::manager::CharacterClass*>(cc)->preprocessDone) == 0) {
        if (tmp->base.passageWork[0].addr == 0)
            return;
        const ::gamecore::PassageWork* const passageObj = reinterpret_cast<const ::gamecore::PassageWork*>(passage);
        const ::gamecore::UserPathLineData* const line =
            static_cast<const ::gamecore::UserPathLineData*>(getLineDataByAreaIdx(
                s6Obj, static_cast<uint32_t>(static_cast<int32_t>(passageObj->lineIdx)), passageObj->areaIdx));
        if (line != nullptr && (line->eventLineIdA == 512 || line->eventLineIdB == 512))
            return;
        uint8_t* const dir = sp180;
        uint8_t* const quat = sp1A0;
        store(dir, vsub(load(passage), load(at(lcObj->posPtr.addr))));
        norm3(dir);
        store(sp1B0, load(dir));
        *reinterpret_cast<int32_t*>(sp1B0 + 0x4) = 0;
        ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(quat), reinterpret_cast<const float*>(sp1B0),
                                           ::YUnitVector);
        const float animDt = gcGlobal()->animeDelta;
        const float t = ::manager::getRatioFromInterp(1.0f, animDt);
        vec4f cur = load(at(lcObj->quatPtr.addr));
        if (static_cast<int32_t>(__builtin_bit_cast(uint32_t, dot4(load(quat), cur))) < 0)
            cur = vmulbc_x(cur, qmtc2(-1.0f));
        const vec4f l = vmaddbc_w(vmulabc_x(load(quat), qmtc2(t)), cur, vmove_w(VF00, vsubbc_x(VF00, qmtc2(t))));
        store(quat, vmulq(l, vrsqrt(VF00.w, dot4(l, l))));
        store(dir, vmulbc_xyz_x(load(dir), qmtc2(::vu0::ps2_fmul(s2Obj->moveSpeed, animDt))));
        store(sp190, vadd_xyz(load(dir), load(at(lcObj->posPtr.addr))));
        *reinterpret_cast<float*>(sp190 + 0xc) = 1.0f;
        ::SetObjectGeoAndUnparent(tmp->base.object.addr, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(quat)),
                                  sp190);
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr),
            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStop",
                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    }

    if (tmp->base.passageWork[0].addr == 0)
        return;

    if (tmp->base.passageWork[1].addr != 0) {
        if (!(0.0f < tmp->base.motionRotationLimit)) {
            ::checkArcAngleThreshold(tmpBytes, nullptr);
            return;
        }
        uint8_t* const localTarget = sp180;
        uint8_t* const worldTarget = sp190;
        uint8_t* const toTargetDir = sp1A0;
        uint8_t* const inv = reinterpret_cast<uint8_t*>(tmp->base.invRotMatrix);
        uint8_t* const fwd = reinterpret_cast<uint8_t*>(tmp->base.rotMatrix);
        uint8_t* const lineBase = reinterpret_cast<uint8_t*>(tmp->localAttainPos);
        uint8_t* const lineDir = reinterpret_cast<uint8_t*>(tmp->localTargetDir);
        ::traceRotatedMovementPath(reinterpret_cast<float*>(localTarget),
                                   static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(tmpBytes)));
        *reinterpret_cast<int32_t*>(&sp270[3]) = 0;
        sp280 = 1;
        store(worldTarget, mul4(fwd, load(localTarget)));

        // sp+544: moveCtrlWallJudgeFunc's context, the inverse matrix then the turn limit in degrees.
        turnLimitDeg = ::vu0::ps2_fmul(reinterpret_cast<const ::manager::CharacterClass*>(cc)->slopeLimitAngle,
                                       __builtin_bit_cast(float, 0x42652EE0u));
        ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(wallJudgeCtx),
                                *reinterpret_cast<const ::kernel::Mat4*>(inv));
        const int hit = static_cast<int>(::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(clipRecord), reinterpret_cast<float*>(at(lcObj->posPtr.addr)),
            reinterpret_cast<float*>(worldTarget),
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseColiGroup)), nullptr, nullptr,
            nullptr, reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::moveCtrlWallJudgeFunc), wallJudgeCtx));
        if (hit != 0) {
            store(localTarget, mul4(inv, load(hitPos)));
            CalcFootVec(reinterpret_cast<float*>(toTargetDir), reinterpret_cast<const float*>(localTarget),
                        reinterpret_cast<const float*>(lineBase), reinterpret_cast<const float*>(lineDir));
            const float len = vsqrt(dot3(load(toTargetDir), load(toTargetDir)));
            if (!(reinterpret_cast<const ::manager::CharacterClass*>(cc)->collisionSphereRadius <= len)) {
                sp280 = 0;
                store(localTarget, load(lineBase));
            } else {
                norm3(toTargetDir);
                store(toTargetDir,
                      vmulbc_xyz_x(
                          load(toTargetDir),
                          qmtc2(::vu0::ps2_fsub(
                              len, reinterpret_cast<const ::manager::CharacterClass*>(cc)->collisionSphereRadius))));
                store(localTarget, vadd(load(localTarget), load(toTargetDir)));
                *reinterpret_cast<float*>(sp180 + 0xc) = 1.0f;
            }
            store(worldTarget, mul4(fwd, load(localTarget)));
        }

        if (sp280 != 0) {
            if (s2Obj->approachLocked != 0) {
                store(worldTarget, load(s2Obj->steerTargetPos));
                store(localTarget, mul4(inv, load(worldTarget)));
            } else {
                const float distToLine = CalcDistancePointAndLine(reinterpret_cast<const float*>(localTarget),
                                                                  reinterpret_cast<const float*>(lineBase),
                                                                  reinterpret_cast<const float*>(lineDir));
                const float reachR = tmp->base.movePathWork.reachRadius;
                if (distToLine <= reachR) {
                    const float d0 = s2Obj->interpSpeed;
                    if (::vu0::detail_vu0::flushIn(s2Obj->peakInterpSpeed) < ::vu0::detail_vu0::flushIn(d0)) {
                        s2Obj->peakInterpSpeed = d0;
                        store(s2Obj->steerTargetPos, load(worldTarget));
                    } else {
                        store(worldTarget, load(s2Obj->steerTargetPos));
                        store(localTarget, mul4(inv, load(worldTarget)));
                    }
                    if (s2Obj->peakMotionSpeed < tmp->base.motionSpeed)
                        s2Obj->peakMotionSpeed = tmp->base.motionSpeed;
                    s2Obj->timeSincePeak = 0.0f;
                } else {
                    const float peakSpeed = s2Obj->peakInterpSpeed;
                    // .data 0x40233D40 holds 0xFFFFFFFF, resetHorseCtrlTarget's sentinel.
                    if (::vu0::detail_vu0::flushIn(peakSpeed) == ::vu0::detail_vu0::flushIn(horseCtrlFootUnset())) {
                        CalcFootVec(reinterpret_cast<float*>(toTargetDir), reinterpret_cast<const float*>(localTarget),
                                    reinterpret_cast<const float*>(lineBase), reinterpret_cast<const float*>(lineDir));
                        const float t =
                            ::vu0::ps2_div(::vu0::ps2_fsub(distToLine, tmp->base.movePathWork.reachRadius), distToLine);
                        store(toTargetDir, vmulbc_xyz_x(load(toTargetDir), qmtc2(t)));
                        store(localTarget, vadd(load(localTarget), load(toTargetDir)));
                        *reinterpret_cast<float*>(sp180 + 0xc) = 1.0f;
                        store(worldTarget, mul4(fwd, load(localTarget)));
                        *reinterpret_cast<int32_t*>(&sp270[3]) = 1;
                        store(s2Obj->steerTargetPos, load(worldTarget));
                    } else {
                        store(worldTarget, load(s2Obj->steerTargetPos));
                        store(localTarget, mul4(inv, load(worldTarget)));
                        const float d0 = s2Obj->interpSpeed;
                        if (::vu0::detail_vu0::flushIn(peakSpeed) < ::vu0::detail_vu0::flushIn(d0)) {
                            const float peakTime = s2Obj->timeSincePeak;
                            const float frac = ::vu0::ps2_div(::vu0::ps2_fsub(peakSpeed, d0), peakTime);
                            const float reach = ::vu0::ps2_fadd(
                                ::vu0::ps2_fmul(d0, peakTime),
                                ::vu0::ps2_fmul(::vu0::ps2_fmul(::vu0::ps2_fmul(frac, 0.5f), peakTime), peakTime));
                            const float k105 = __builtin_bit_cast(float, 0x3F866666u);
                            if (xzDist(load(worldTarget), load(at(lcObj->posPtr.addr))) <
                                ::vu0::ps2_fmul(reach, k105)) {
                                uint8_t* const toEnd = sp1B0;
                                uint8_t* const fromSelf = sp1C0;
                                store(toEnd, vsub(load(tmp->attainPos), load(worldTarget)));
                                store(fromSelf, vsub(load(worldTarget), load(at(lcObj->posPtr.addr))));
                                *reinterpret_cast<int32_t*>(sp1B0 + 0x4) = 0;
                                *reinterpret_cast<int32_t*>(sp1C0 + 0x4) = 0;
                                norm3(toEnd);
                                norm3(fromSelf);
                                const float cosLimit = ::kernel::iosGetCosf(__builtin_bit_cast(float, 0x3F060A91u));
                                if (dot3s(load(toEnd), load(fromSelf)) < cosLimit) {
                                    if (s2Obj->peakMotionSpeed < ::vu0::ps2_fmul(tmp->base.motionSpeed, k105))
                                        *reinterpret_cast<int32_t*>(&sp270[3]) = 1;
                                    else if (::vu0::ps2_fmul(peakSpeed, 1.25f) < s2Obj->interpSpeed)
                                        *reinterpret_cast<int32_t*>(&sp270[3]) = 1;
                                }
                            }
                        }
                    }
                }
            }
        }

        store(toTargetDir, vsub(load(localTarget), load(tmp->localSelfPos)));
        *reinterpret_cast<int32_t*>(sp1A0 + 0x4) = 0;
        norm3(toTargetDir);
        const float distToTarget = xzDist(load(worldTarget), load(at(lcObj->posPtr.addr)));
        const float facing = dot3s(load(toTargetDir), load(lineDir));
        const float radius = s6Obj->passageRange;
        int32_t locked = s2Obj->approachLocked;
        const int32_t noHit = sp280;
        if (locked == 0 && !(distToTarget < radius) && !(facing <= 0.0f) &&
            !(distToTarget < ::vu0::ps2_fmul(s2Obj->interpSpeed, __builtin_bit_cast(float, 0x3E2AAAAAu))) &&
            noHit != 0) {
            updateMovementSteering(0, static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(tmpBytes)), localTarget,
                                   lineDir, 0, 0);
        } else {
            if (noHit != 0 && (distToTarget < radius || facing <= 0.0f)) {
                locked = 1;
                s2Obj->approachLocked = 1;
            }
            uint8_t* const dirArg = (tmp->base.movePathWork.passage1HasRadius != 0)
                                        ? reinterpret_cast<uint8_t*>(tmp->localPathDir)
                                        : reinterpret_cast<uint8_t*>(tmp->localBisectDir);
            updateMovementSteering(0, static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(tmpBytes)), lineBase,
                                   dirArg, static_cast<uint32_t>(*reinterpret_cast<int32_t*>(&sp270[3])),
                                   static_cast<uint32_t>(locked));
        }
        return;
    }

    std::memcpy(sp180, s6Obj->attainRange, 32);
    if (s6Obj->attainMode == 0) {
        setLockPassageWork(static_cast<int>(reinterpret_cast<std::uintptr_t>(s6)), 1);
        const float lim = __builtin_bit_cast(float, 0x3DB2B8C2u);
        if (lim < s6Obj->attainRange[6])
            s6Obj->attainRange[6] = lim;
    } else {
        setLockPassageWork(static_cast<int>(reinterpret_cast<std::uintptr_t>(s6)), 0);
    }

    bool attained = false;
    if (reinterpret_cast<const ::manager::CharacterClass*>(cc)->controlMode == s2Obj->base.stopCtrlMode &&
        ::chkAttainExecLayout(s6, passage, lcObj, reinterpret_cast<const ::manager::CharacterClass*>(cc)) ==
            ::gamecore::kAttainExecInside) {
        setLockPassageWork(static_cast<int>(reinterpret_cast<std::uintptr_t>(s6)), 0);
        attained = true;
    }
    if (!attained) {
        if (0.0f < tmp->base.motionRotationLimit) {
            uint8_t* dirArg = reinterpret_cast<uint8_t*>(tmp->localTargetDir);
            if (tmp->hasAttainDir != 0) {
                dirArg = sp1A0;
                store(dirArg, mul4(reinterpret_cast<uint8_t*>(tmp->base.invRotMatrix), load(tmp->attainDir)));
                *reinterpret_cast<float*>(sp1A0 + 0x4) = 0.0f;
                norm3(dirArg);
            }
            updateMovementSteering(1, static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(tmpBytes)),
                                   reinterpret_cast<uint8_t*>(tmp->localAttainPos), dirArg, 0, 0);
        } else {
            if (std::memcmp(s2Obj->lastPassagePos, passage, 0xc) != 0) {
                store(s2Obj->lastPassagePos, load(passage));
                s2Obj->prevSteerAngle = tmp->targetDirAngle;
            }
            ::checkArcAngleThreshold(tmpBytes, reinterpret_cast<uint8_t*>(1));
        }
    }
    if (s6Obj->attainMode == 0)
        std::memcpy(s6Obj->attainRange, sp180, 32);
}

// Exact port of setDashHorseCtrlWork (PREVIEW GAMECORE 0x401EBBA8):
// UPGRADED: mods -- setDashHorseCtrlWork is hookable
static void setDashHorseCtrlWork(char* horseCtrlWork, uint32_t dash) {
    AOM_MOD_HOOK(setDashHorseCtrlWork, horseCtrlWork, dash);
    reinterpret_cast<::gamecore::HorseCtrlWork*>(horseCtrlWork)->dash = static_cast<int32_t>(dash);
}

// Exact port of setLimitModeHorseCtrlWork (RETAIL GAMECORE 0x4020B1F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EBBB8 -- script control work offsets
// UPGRADED: mods -- setLimitModeHorseCtrlWork is hookable
static void setLimitModeHorseCtrlWork(char* horseCtrlWork, uint32_t limitMode) {
    AOM_MOD_HOOK(setLimitModeHorseCtrlWork, horseCtrlWork, limitMode);
    reinterpret_cast<::gamecore::HorseCtrlWork*>(horseCtrlWork)->limitMode = static_cast<int32_t>(limitMode);
}

// Exact port of setFinalAttainWalkHorseCtrlWork (PREVIEW GAMECORE 0x401EBBC0):
// UPGRADED: mods -- setFinalAttainWalkHorseCtrlWork is hookable
static void setFinalAttainWalkHorseCtrlWork(char* horseCtrlWork, uint32_t finalAttainWalk) {
    AOM_MOD_HOOK(setFinalAttainWalkHorseCtrlWork, horseCtrlWork, finalAttainWalk);
    reinterpret_cast<::gamecore::HorseCtrlWork*>(horseCtrlWork)->finalAttainWalk =
        static_cast<int32_t>(finalAttainWalk);
}

// Exact port of setConditionResultHorse (PREVIEW GAMECORE 0x401FB190):
// UPGRADED: mods -- setConditionResultHorse is hookable
inline void setConditionResultHorse(uint32_t conditionResult) {
    AOM_MOD_HOOK(setConditionResultHorse, conditionResult);
    horseConditionResult() = conditionResult;
}

// Exact port of SCRConditionResultHorse (PREVIEW GAMECORE 0x401FB1B0): return the global.
// UPGRADED: mods -- SCRConditionResultHorse is hookable
inline uint32_t SCRConditionResultHorse() {
    AOM_MOD_HOOK(SCRConditionResultHorse);
    return horseConditionResult();
}
// Exact port of setWallStopHorseCtrlWork (PREVIEW GAMECORE 0x401EBBB0).
// UPGRADED: mods -- setWallStopHorseCtrlWork is hookable
inline void setWallStopHorseCtrlWork(void* work, int32_t mode) {
    AOM_MOD_HOOK(setWallStopHorseCtrlWork, work, mode);
    static_cast<::gamecore::HorseCtrlWork*>(work)->wallStop = mode;
}

// Exact port of setAllowMaxSpeedHorseCtrlWork (RETAIL GAMECORE 0x4020B200)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EBBC8 -- horse move control work offset (+0x3C -> +0x40)
// UPGRADED: mods -- setAllowMaxSpeedHorseCtrlWork is hookable
// UNRECOVERABLE: the source-level PARAMETER ORDER.  The pointer arrives in a0 and the value in
// f12, and PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, so
// f(float, void*) and f(void*, float) compile to these same six instructions.  CHOICE:
// (float, void*).  Tie-breaker: the order horse.h already documents for this symbol, which the
// one host call site (update_script_data_system.h) follows.
inline void setAllowMaxSpeedHorseCtrlWork(float speed, void* work) {
    AOM_MOD_HOOK(setAllowMaxSpeedHorseCtrlWork, speed, work);
    ::gamecore::HorseCtrlWork* const w = static_cast<::gamecore::HorseCtrlWork*>(work);
    if (::kernel::ps2mem::ps2ptr<const HorseLimitModeDef>(static_cast<std::uint32_t>(w->limitMode1Def.addr))
            ->speedLimit < speed) {
        w->allowMaxSpeed = speed;
    }
}

// Exact port of player_AutoHorseCtrlOff (PREVIEW GAMECORE 0x40170FB8).
// UPGRADED: mods -- player_AutoHorseCtrlOff is hookable
inline void player_AutoHorseCtrlOff(int32_t value) {
    AOM_MOD_HOOK(player_AutoHorseCtrlOff, value);
    // sect 5 base 0x40208DF0 + addend 0x1518.
    playerAutoHorseCtrlOff() = value;
}

// Exact port of player_IsHorseCtrlOff (PREVIEW GAMECORE 0x40171388).
// UPGRADED: mods -- player_IsHorseCtrlOff is hookable
inline int32_t player_IsHorseCtrlOff() {
    AOM_MOD_HOOK(player_IsHorseCtrlOff);
    // sect 5 base 0x40208DF0 + addend 0x1518.
    return playerAutoHorseCtrlOff();
}

void initModeFieldsAndDispatch(void* /* a0: unused */, void* baseMoveWork);

void _setStopCtrlModeBaseMoveWork(char* moveWork, int32_t value);

inline void initModeFieldsAndDispatch(void* /* a0: unused */, void* baseMoveWork);
inline void _setStopCtrlModeBaseMoveWork(char* moveWork, int32_t value);
inline void analyzeMotionProperty(uint8_t*, uint8_t*, float*, float*, float*, float, float);
// Exact port of createHorseCtrlWork (RETAIL GAMECORE 0x40208858)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E95A8 -- stores the new horse +0xB4/+0xC0/+0xD0 fields; degrees scaled by 0x3C8EFA35
// UPGRADED: mods -- createHorseCtrlWork is hookable
inline void createHorseCtrlWork(uint8_t* charaObj, uint8_t* horseWorkBytes, uint32_t* defRef, uint8_t* pathWorkBytes) {
    AOM_MOD_HOOK(createHorseCtrlWork, charaObj, horseWorkBytes, defRef, pathWorkBytes);
    using ::kernel::ps2mem::ps2ptr;
    uint8_t* s2 = charaObj;
    uint8_t* s1 = horseWorkBytes;
    ::gamecore::HorseCtrlWork* const s1Obj = reinterpret_cast<::gamecore::HorseCtrlWork*>(s1);
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    uint32_t moveData;
    {
        const uint32_t tag = *defRef;
        const uint32_t base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                                  ? *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(defRef) -
                                                                       (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                                  : 0u;
        moveData = (base != 0 && base != undef) ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs : 0u;
    }

    ::gamecore::setAttainRadPathWork(0x40490FDAu, static_cast<int>(reinterpret_cast<std::uintptr_t>(pathWorkBytes)));

    initModeFieldsAndDispatch(s2, s1);

    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, limitMode1Def));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        s1Obj->limitMode1Def.addr = (base != 0 && base != undef)
                                        ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                              tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                        : 0u;
    }
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, limitMode2Def));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        s1Obj->limitMode2Def = (base != 0 && base != undef)
                                   ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                         tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                   : 0u;
    }
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, limitMode3Def));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        s1Obj->limitMode3Def.addr = (base != 0 && base != undef)
                                        ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                              tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                        : 0u;
    }
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, surfaceNormalMotion));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        s1Obj->surfaceNormalMotion = (base != 0 && base != undef)
                                         ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                         : 0u;
    }

    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, unusedRef40));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        s1Obj->unused_B4 = (base != 0 && base != undef)
                               ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                     tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                               : 0u;
    }
    {
        alignas(16) static const uint32_t kVf0[4] = {0u, 0u, 0u, 0x3F800000u};
        std::memcpy(s1Obj->latchedSurfaceNormal, kVf0, 16);
    }
    s1Obj->surfaceNormalLatched = 0;

    s1Obj->rotationLimit = ps2ptr<HorseMoveData>(moveData)->rotationLimitDeg * 0x1.1df46ap-6f;  // 0x3C8EFA35
    s1Obj->pathReachRadius = ps2ptr<HorseMoveData>(moveData)->pathReachRadius;
    {
        uint32_t stopModeRec;
        {
            const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, stopCtrlMode));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            stopModeRec = (base != 0 && base != undef)
                              ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                              : 0u;
        }
        _setStopCtrlModeBaseMoveWork(reinterpret_cast<char*>(s1), static_cast<int32_t>(stopModeRec));  // jal 0x401DF3E8
    }

    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, fastTurnMode));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        s1Obj->fastTurnMode = (base != 0 && base != undef)
                                  ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                  : 0u;
    }
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, unusedRef1C));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        s1Obj->unused_94 = (base != 0 && base != undef)
                               ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                     tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                               : 0u;
    }
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, wallStopMode0));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        s1Obj->wallStopMode0 = (base != 0 && base != undef)
                                   ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                         tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                   : 0u;
    }
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, wallStopMode1));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        s1Obj->wallStopMode1 = (base != 0 && base != undef)
                                   ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                         tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                   : 0u;
    }

    s1Obj->estimateScale = ps2ptr<HorseMoveData>(moveData)->estimateScale;
    s1Obj->stopEstimateAngle = ps2ptr<HorseMoveData>(moveData)->stopEstimateAngle;
    s1Obj->moveEstimateTime = ps2ptr<HorseMoveData>(moveData)->moveEstimateTime;
    s1Obj->moveEstimateAngle = ps2ptr<HorseMoveData>(moveData)->moveEstimateAngle;

    // The s0+56 ref is decoded twice: once for the zero test, once for analyzeMotionProperty's a1.
    uint32_t entry;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, moveMotion));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        entry = (base != 0 && base != undef) ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                             : 0u;
    }
    if (entry == 0)
        return;
    {
        const uint32_t ref = moveData + static_cast<uint32_t>(offsetof(HorseMoveData, moveMotion));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        entry = (base != 0 && base != undef) ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                             : 0u;
    }
    {
        float out_mag, out_ratio;
        analyzeMotionProperty(s2, ps2ptr<uint8_t>(entry), &out_mag, &out_ratio, nullptr, 1.0f, 0.0f);

        const uint32_t limitMode3 = s1Obj->limitMode3Def.addr;
        const float speedScale = ::vu0::ps2_div(out_mag, out_ratio);
        s1Obj->moveSpeed = ps2ptr<HorseLimitModeDef>(limitMode3)->motionMaxSpeed * speedScale;
        s1Obj->unused_8C = ps2ptr<HorseLimitModeDef>(limitMode3)->speedLimit * speedScale;
    }
}

}  // namespace gamecore

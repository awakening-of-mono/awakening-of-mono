#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../path/user_path_work_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../script/scr_mode_status_struct.h"

// Callee bodies are expected earlier in the TU (the file is written for a position after
// gamecore_active.h); nothing is declared here that a definition does not already spell.

namespace gamecore {

extern int DldSysUndefSymbol;

// Exact port of computeCharacterTurnAngles (RETAIL GAMECORE 0x40205A60)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E6798 -- user path work offsets
// UPGRADED: mods -- computeCharacterTurnAngles is hookable
inline void computeCharacterTurnAngles(std::uint8_t* tmpRaw) {
    AOM_MOD_HOOK(computeCharacterTurnAngles, tmpRaw);
    ::gamecore::FastLegTmpWork* const fastTmp = reinterpret_cast<::gamecore::FastLegTmpWork*>(tmpRaw);
    using namespace vu0;
    using u32 = std::uint32_t;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) float toTarget[4];
    alignas(16) float pathDir[4];
    alignas(16) float bisectDir[4];
    alignas(16) float localVel[4];
    alignas(16) float attainPos[4];
    alignas(16) float attainDir[4];
    alignas(16) uint8_t volumeRecord[0x60];
    std::uint32_t scaleFlag;
    std::uint8_t* const invRotMat = reinterpret_cast<std::uint8_t*>(fastTmp->base.invRotMatrix);
    std::uint8_t* const workAttainDir = reinterpret_cast<std::uint8_t*>(fastTmp->attainDir);

    fastTmp->facingFlipped = 0u;
    fastTmp->wantBack = 0u;
    fastTmp->hasAttainDir = 0u;
    std::uint8_t* const fastLegCtrlPtr = ps2ptr<std::uint8_t>(fastTmp->fastLegCtrlWork.addr);
    ::gamecore::FastLegCtrlWork* const s8Fast = reinterpret_cast<::gamecore::FastLegCtrlWork*>(fastLegCtrlPtr);
    store(workAttainDir, VF00);
    fastTmp->attainRangeHit = 0u;
    std::memcpy(fastTmp->attainRange, ps2ptr<::gamecore::UserPathWork>(fastTmp->base.pathWork.addr)->attainRange, 32);

    store(localVel, mat4_mul_vec4(load(invRotMat), load(invRotMat + 16), load(invRotMat + 32), load(invRotMat + 48),
                                  load(ps2ptr<::manager::LayoutClass>(fastTmp->base.layoutClass.addr)->velocity)));
    *reinterpret_cast<u32*>(&localVel[1]) = 0u;
    {
        vec4f vf7 = load(localVel);
        vf7 = vmul(vf7, vf7);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        fastTmp->speedXZ = vsqrt(vf7.w);
    }

    const u32 target = fastTmp->base.passageWork[0].addr;
    if (target == 0u)
        return;

    std::uint8_t* const workAttainPos = reinterpret_cast<std::uint8_t*>(fastTmp->attainPos);
    if (fastTmp->base.passageWork[1].addr != 0u) {
        std::memcpy(workAttainPos, ps2ptr<std::uint8_t>(target), 16);
        store(toTarget, vsub(load(workAttainPos),
                             load(ps2ptr<::gamecore::UserPathWork>(fastTmp->base.pathWork.addr)->passageStartPos)));
        store(pathDir, vsub(load(ps2ptr<std::uint8_t>(fastTmp->base.passageWork[1].addr)),
                            load(ps2ptr<std::uint8_t>(fastTmp->base.passageWork[0].addr))));
    } else {
        const std::uint64_t hit =
            ::calcAttainPosForAttainRange(reinterpret_cast<std::int32_t*>(tmpRaw), &scaleFlag, attainPos, attainDir,
                                          ps2ptr<std::uint8_t>(target), 0, 0);
        if (hit != 0u) {
            fastTmp->attainRangeHit = 1u;
            fastTmp->hasAttainDir = 1u;
            std::memcpy(fastTmp->attainRange,
                        ps2ptr<::gamecore::UserPathWork>(fastTmp->base.pathWork.addr)->attainRange, 32);
            std::memcpy(workAttainDir, attainDir, 16);
            std::memcpy(workAttainPos, attainPos, 16);
            ::gamecore::calcAttainRangeData(
                reinterpret_cast<std::intptr_t>(fastTmp->attainRange),
                reinterpret_cast<std::uint8_t*>(
                    &reinterpret_cast<::gamecore::UserPathWork*>(ps2ptr<std::uint8_t>(fastTmp->base.pathWork.addr))
                         ->attainRange),
                static_cast<int>(scaleFlag));
        } else {
            std::memcpy(workAttainPos, ps2ptr<std::uint8_t>(fastTmp->base.passageWork[0].addr), 16);
            std::memcpy(workAttainDir, ps2ptr<::gamecore::UserPathWork>(fastTmp->base.pathWork.addr)->attainDir, 16);
            fastTmp->hasAttainDir =
                static_cast<u32>(ps2ptr<::gamecore::UserPathWork>(fastTmp->base.pathWork.addr)->attainDirOn);
        }
        store(toTarget, vsub(load(workAttainPos),
                             load(ps2ptr<std::uint8_t>(
                                 ps2ptr<::manager::LayoutClass>(fastTmp->base.layoutClass.addr)->posPtr.addr))));
        std::memcpy(pathDir, toTarget, 16);
    }

    toTarget[3] = 1.0f;
    pathDir[3] = 1.0f;
    {
        const vec4f vf5 = load(toTarget);
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        store(toTarget, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
    }
    {
        const vec4f vf5 = load(pathDir);
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        store(pathDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
    }
    store(bisectDir, vadd(load(toTarget), load(pathDir)));
    bisectDir[3] = 1.0f;
    {
        const vec4f vf5 = load(bisectDir);
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        store(bisectDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
    }

    store(fastTmp->localBisectDir, mat4_mul_vec4(load(invRotMat), load(invRotMat + 16), load(invRotMat + 32),
                                                 load(invRotMat + 48), load(bisectDir)));
    store(fastTmp->localTargetDir, mat4_mul_vec4(load(invRotMat), load(invRotMat + 16), load(invRotMat + 32),
                                                 load(invRotMat + 48), load(toTarget)));
    store(fastTmp->localPathDir, mat4_mul_vec4(load(invRotMat), load(invRotMat + 16), load(invRotMat + 32),
                                               load(invRotMat + 48), load(pathDir)));
    store(fastTmp->localAttainPos, mat4_mul_vec4(load(invRotMat), load(invRotMat + 16), load(invRotMat + 32),
                                                 load(invRotMat + 48), load(workAttainPos)));
    store(fastTmp->localSelfPos,
          mat4_mul_vec4(
              load(invRotMat), load(invRotMat + 16), load(invRotMat + 32), load(invRotMat + 48),
              load(ps2ptr<std::uint8_t>(ps2ptr<::manager::LayoutClass>(fastTmp->base.layoutClass.addr)->posPtr.addr))));
    reinterpret_cast<std::uint32_t&>(fastTmp->localBisectDir[1]) = 0u;
    reinterpret_cast<std::uint32_t&>(fastTmp->localTargetDir[1]) = 0u;
    reinterpret_cast<std::uint32_t&>(fastTmp->localPathDir[1]) = 0u;
    {
        const vec4f vf5 = load(fastTmp->localBisectDir);
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        store(fastTmp->localBisectDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
    }
    {
        const vec4f vf5 = load(fastTmp->localTargetDir);
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        store(fastTmp->localTargetDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
    }
    {
        const vec4f vf5 = load(fastTmp->localPathDir);
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        store(fastTmp->localPathDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
    }

    const float bisectAngle = ::kernel::iosGetATan2fExact(fastTmp->localBisectDir[0], fastTmp->localBisectDir[2]);
    fastTmp->targetDirAngle = ::kernel::iosGetATan2fExact(fastTmp->localTargetDir[0], fastTmp->localTargetDir[2]);
    fastTmp->pathDirAngle = ::kernel::iosGetATan2fExact(fastTmp->localPathDir[0], fastTmp->localPathDir[2]);
    fastTmp->bisectTurnAngle = bisectAngle - fastTmp->targetDirAngle;
    {
        const vec4f d = vsub(load(fastTmp->localSelfPos), load(fastTmp->localAttainPos));
        fastTmp->attainDist = vu0::vsqrt(d.x * d.x + d.z * d.z);
    }

    store(fastTmp->localAttainDir, mat4_mul_vec4(load(invRotMat), load(invRotMat + 16), load(invRotMat + 32),
                                                 load(invRotMat + 48), load(workAttainDir)));
    reinterpret_cast<std::uint32_t&>(fastTmp->localAttainDir[1]) = 0u;
    {
        const vec4f vf5 = load(fastTmp->localAttainDir);
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        store(fastTmp->localAttainDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
    }
    fastTmp->attainDirAngle = ::kernel::iosGetATan2fExact(fastTmp->localAttainDir[0], fastTmp->localAttainDir[2]);

    if (s8Fast->back != 0u) {
        fastTmp->wantBack = 1u;
        return;
    }
    const u32 backVolumeAddr = reinterpret_cast<std::uint32_t&>(s8Fast->base.backVolume);
    if (backVolumeAddr == 0u)
        return;
    const u32 entry = *ps2ptr<u32>(backVolumeAddr);
    const u32 off = entry & ::kernel::ps2mem::kBackRefOffsetMask;
    const u32 backSheetAddr = (off != 0u) ? *ps2ptr<u32>(backVolumeAddr - off) : 0u;
    if (backSheetAddr == 0u || backSheetAddr == static_cast<u32>(::gamecore::DldSysUndefSymbol))
        return;
    const u32 elem = ps2ptr<::kernel::SheetHeader>(backSheetAddr)->dataAdrs +
                     ((entry >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                         ps2ptr<::kernel::SheetHeader>(backSheetAddr)->type->recordSize;
    if (elem == 0u)
        return;
    if (::manager::CheckPositionInsideOfJudgeVolumeObject(
            reinterpret_cast<std::int32_t*>(volumeRecord), static_cast<std::int32_t>(fastTmp->base.object.addr),
            reinterpret_cast<const u32*>(ps2ptr<std::uint8_t>(backVolumeAddr)),
            reinterpret_cast<const float*>(workAttainPos)) != 0) {
        fastTmp->wantBack = 1u;
    }
}

// Exact port of computeMovementDirectionCollision (RETAIL GAMECORE 0x40205FD8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E6D10 -- character class offsets, 0x3FB2B8C2 wall limit
// UPGRADED: mods -- computeMovementDirectionCollision is hookable
inline void computeMovementDirectionCollision(std::uint32_t targetPos, std::uint32_t targetDir,
                                              std::int32_t steerActive, std::int32_t approachLocked,
                                              std::int32_t finalAttain, std::int32_t attainExec,
                                              std::uint32_t fastLegTmpWork) {
    AOM_MOD_HOOK(computeMovementDirectionCollision, targetPos, targetDir, steerActive, approachLocked, finalAttain,
                 attainExec, fastLegTmpWork);
    using namespace vu0;
    using u32 = std::uint32_t;
    using ::kernel::ps2mem::ps2ptr;
    namespace xi = ::kernel::xff_import;
    constexpr std::int32_t kCollParams = static_cast<std::int32_t>(
        cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, bossColiGroup));  // gcGlobalVar+0x238

    // Low-4GB arena: sp goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(sizeof(std::uint8_t) * 336, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_sp);
    u32& sp0 = *reinterpret_cast<u32*>(sp);
    u32& sp8 = *reinterpret_cast<u32*>(sp + 0x8);
    float* const goalPos = reinterpret_cast<float*>(sp + 0x10);
    float* const goalDir = reinterpret_cast<float*>(sp + 0x20);
    float* const toTargetDir = reinterpret_cast<float*>(sp + 0x30);
    float* const probeStep = reinterpret_cast<float*>(sp + 0x40);
    float* const bisectDir = reinterpret_cast<float*>(sp + 0x50);
    float* const candidatePos = reinterpret_cast<float*>(sp + 0x60);
    float* const candidateDir = reinterpret_cast<float*>(sp + 0x70);
    float* const localCandidate = reinterpret_cast<float*>(sp + 0x80);
    std::uint8_t* const blockRecord = sp + 0x90;
    std::uint8_t* const estimatedPos = sp + 0x90;
    std::uint8_t* const wallRecord = sp + 0x90;
    std::uint8_t* const latchedLocalNormal = sp + 0x90;
    std::uint8_t* const confirmRecord = sp + 0xe0;
    std::uint8_t* const localWallNormal = sp + 0xe0;
    float* const rayFrom = reinterpret_cast<float*>(sp + 0x130);
    float* const motionProps = reinterpret_cast<float*>(sp + 0x140);
    std::uint8_t* const s1 = ps2ptr<std::uint8_t>(fastLegTmpWork);
    ::gamecore::FastLegTmpWork* const s1Tmp = reinterpret_cast<::gamecore::FastLegTmpWork*>(s1);
    const float* const s0 = ps2ptr<const float>(targetDir);
    std::uint8_t* const s6 = ps2ptr<std::uint8_t>(targetPos);
    std::uint8_t* const fastLegCtrlPtr = ps2ptr<std::uint8_t>(s1Tmp->fastLegCtrlWork.addr);
    ::gamecore::FastLegCtrlWork* const s3Fast = reinterpret_cast<::gamecore::FastLegCtrlWork*>(fastLegCtrlPtr);
    std::uint8_t* const selfPos = reinterpret_cast<std::uint8_t*>(s1Tmp->localSelfPos);
    std::uint8_t* const rotMat = reinterpret_cast<std::uint8_t*>(s1Tmp->base.rotMatrix);
    const u32 obj = s1Tmp->base.pathWork.addr;
    bool flagA = false, flagB = false, flagC = false;

    const float inDirAngle = ::kernel::iosGetATan2fExact(s0[0], s0[2]);

    bool search = true;
    if (s3Fast->runMaxSpeed == ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->motionMaximumSpeed &&
        s3Fast->runStopTurn != 0u && finalAttain != 0 &&
        static_cast<u32>(ps2ptr<::gamecore::UserPathWork>(obj)->attainMode) == 0u) {
        search = (s1Tmp->hasAttainDir == 0u);
    }

    store(toTargetDir, vsub(load(s6), load(selfPos)));
    *reinterpret_cast<u32*>(&toTargetDir[1]) = 0u;
    float targetDist;
    {
        vec4f vf7 = load(toTargetDir);
        vf7 = vmul(vf7, vf7);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        targetDist = vsqrt(vf7.w);
    }
    const float f25a = ::vu0::ps2_div(targetDist, s3Fast->interpSpeed);
    {
        const vec4f vf5 = load(toTargetDir);
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        store(toTargetDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
    }
    float d1;
    {  // 0x401E6E58: vf7.x = 1, then vaddax/vmadday/vmaddz on the .x lane
        const vec4f vf7 = vmove_x(VF00, vaddbc_w(VF00, VF00));
        const vec4f vf6 = vmul(load(toTargetDir), load(s0));
        vec4f acc = vaddabc_x(VF00, vf6);
        acc = vmaddabc_y(acc, vf7, vf6);
        d1 = vmaddbc_z(acc, vf7, vf6).x;
    }
    {
        const vec4f vf5 = vadd(load(toTargetDir), load(s0));
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        store(bisectDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
    }
    float d2;
    {  // 0x401E6EB4
        const vec4f vf7 = vmove_x(VF00, vaddbc_w(VF00, VF00));
        const vec4f vf6 = vmul(load(bisectDir), load(s0));
        vec4f acc = vaddabc_x(VF00, vf6);
        acc = vmaddabc_y(acc, vf7, vf6);
        d2 = vmaddbc_z(acc, vf7, vf6).x;
    }
    float f23 = ::vu0::ps2_div((targetDist * d1), d2);
    store(probeStep, vmove_xyz(load(bisectDir), vmulbc_x(load(bisectDir), qmtc2(-f23))));
    f23 = std::fabs(f23);
    std::memcpy(goalPos, s6, 16);

    if (search) {
        float probeRatio = 0x1.999998p-3f;
        do {
            const float probeDist = f23 * probeRatio;
            const float ratio = ::vu0::ps2_div(probeDist, s3Fast->interpSpeed);
            if (!(ratio < 1.0f) && !(f25a - ratio < 1.0f) && !(targetDist - probeDist < 1.0f)) {
                store(candidatePos,
                      vadd(vmove_xyz(load(probeStep), vmulbc_x(load(probeStep), qmtc2(probeRatio))), load(s6)));
                store(localCandidate, mat4_mul_vec4(load(rotMat), load(rotMat + 16), load(rotMat + 32),
                                                    load(rotMat + 48), load(candidatePos)));
                sp0 = 0u;
                const std::int64_t blocked = ::manager::ClipCollisionDirectCallBack(
                    reinterpret_cast<std::int32_t*>(blockRecord),
                    ::kernel::ps2mem::ps2ptr<float>(
                        ps2ptr<::manager::LayoutClass>(s1Tmp->base.layoutClass.addr)->posPtr.addr),
                    localCandidate, kCollParams, nullptr, nullptr, nullptr, &::gamecore::isCollisionTypeNotSpecific,
                    nullptr);
                if (blocked == 0) {
                    store(candidateDir, vsub(load(candidatePos), load(selfPos)));
                    *reinterpret_cast<u32*>(&candidateDir[1]) = 0u;
                    {
                        const vec4f vf5 = load(candidateDir);
                        vec4f vf7 = vmul(vf5, vf5);
                        vec4f acc = vmulabc_x(VF00, vf7);
                        acc = vmaddabc_y(acc, VF00, vf7);
                        vf7 = vmaddbc_z(acc, VF00, vf7);
                        store(candidateDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
                    }
                    const float ang = ::kernel::iosGetATan2fExact(candidateDir[0], candidateDir[2]);
                    if (::gamecore::calcTurnTime2(s1, ang - inDirAngle) < ratio) {
                        std::memcpy(goalPos, candidatePos, 16);
                        goalPos[3] = 1.0f;
                        break;
                    }
                }
            }
            probeRatio += 0x1.999998p-4f;
        } while (probeRatio <= 0x1.999998p-1f);
    }

    store(goalDir, vsub(load(goalPos), load(selfPos)));
    *reinterpret_cast<u32*>(&goalDir[1]) = 0u;
    float f20len;
    {
        vec4f vf7 = load(goalDir);
        vf7 = vmul(vf7, vf7);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        f20len = vsqrt(vf7.w);
    }
    {
        const vec4f vf5 = load(goalDir);
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        store(goalDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
    }
    f23 = ::kernel::iosGetATan2fExact(goalDir[0], goalDir[2]);
    if (s3Fast->curveCollision != 0u) {
        f23 = ::gamecore::adjustCurveAngleForCollision(s1, f23, 0x1.921fb2p+0f, 2.0f);
    }
    store(s3Fast->lastPassagePos,
          mat4_mul_vec4(load(rotMat), load(rotMat + 16), load(rotMat + 32), load(rotMat + 48), load(goalPos)));
    s3Fast->prevSteerAngle = f23;
    const float goalTime = ::vu0::ps2_div(f20len, s3Fast->interpSpeed);

    {
        const float t = ::gamecore::calcTurnTime2(s1, f23);
        const float absTurnAngle = std::fabs(f23);
        const bool ownerMatch =
            (s3Fast->runMaxSpeed ==
             ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->motionMaximumSpeed);
        if (t <= goalTime) {
            const float rotLimit = s1Tmp->base.motionRotationLimit;
            if (s3Fast->turnRate == rotLimit) {
                const float fastTurnRate = s3Fast->fastTurnRate;
                if (!(absTurnAngle <= fastTurnRate * 0.5f) || !(absTurnAngle <= goalTime * fastTurnRate))
                    flagB = true;
            } else if (rotLimit <= absTurnAngle) {
                if (ownerMatch || s3Fast->walkStopTurn != 0u)
                    flagB = true;
            }
            if (absTurnAngle <= rotLimit * 0.5f * goalTime)
                flagA = true;
        } else {
            float chk;
            std::memcpy(&chk, &::chkTime2Int[0], 4);
            if (!(goalTime < chk * 10.0f) || !(absTurnAngle <= s1Tmp->base.motionRotationLimit * goalTime)) {
                if (ownerMatch) {
                    flagB = true;
                } else if (s3Fast->walkStopTurn != 0u && 0x1.0c1522p+0f <= absTurnAngle) {
                    flagB = true;
                }
            }
        }
    }

    if (flagB && !(s3Fast->runMaxSpeed ==
                   ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->motionMaximumSpeed)) {
        if (::gamecore::fastLegCtrlIsNearTarget(s1, static_cast<u32>(finalAttain)) != 0u &&
            s3Fast->walkStopTurn == 0u) {
            flagB = false;
            flagA = false;
        }
    }
    if (s3Fast->allowMaxSpeed < s1Tmp->base.motionSpeed)
        flagA = false;

    if (finalAttain != 0) {
        const u32 mode = static_cast<u32>(ps2ptr<::gamecore::UserPathWork>(obj)->attainMode);
        if (mode == 0u) {
            motionProps[1] = 0.0f;
            motionProps[0] = 0.0f;
            u32 stopCtrlBit =
                xi::importedRecordField("ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit));
            if (s3Fast->runMaxSpeed ==
                    ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->motionMaximumSpeed &&
                s3Fast->runStopTurn != 0u && s1Tmp->hasAttainDir != 0u) {
                const float lim = s3Fast->runStopTurnAngle;
                if (lim < inDirAngle) {
                    stopCtrlBit = xi::importedRecordField("ScriptCtrlDef_SCRStopR",
                                                          offsetof(::gamecore::ScriptCtrlDef, statusBit));
                } else if (inDirAngle < -lim) {
                    stopCtrlBit = xi::importedRecordField("ScriptCtrlDef_SCRStopL",
                                                          offsetof(::gamecore::ScriptCtrlDef, statusBit));
                }
            }
            const int s0r = ::gamecore::analyzeMotionPropertyFromKey2(
                static_cast<int>(reinterpret_cast<std::uintptr_t>(s1)),
                reinterpret_cast<void*>(static_cast<std::uintptr_t>(stopCtrlBit)), motionProps, &motionProps[1],
                nullptr);
            if (s0r == 0) {
                if (ps2ptr<::manager::AnimationClass>(s1Tmp->base.animationClass.addr)->curAnimation.addr == 0u)
                    flagC = true;
            } else {
                ::gamecore::estimateAttainPos2(s1, estimatedPos, motionProps[1]);
                const std::int32_t r = ::chkAttainExecOffsetRadius(
                    motionProps[0] * 0.75f, ps2ptr<std::uint8_t>(obj), estimatedPos,
                    ps2ptr<const ::manager::CharacterClass>(s1Tmp->base.layoutClass.addr),
                    ps2ptr<const ::manager::CharacterClass>(s1Tmp->base.characterClass.addr));
                if (r == ::gamecore::kAttainExecInside || r == ::gamecore::kAttainExecFacingAway)
                    flagC = true;
                if (flagC) {
                    s3Fast->stopMotion = static_cast<u32>(s0r);
                    if (xi::importedRecordField("ScriptCtrlDef_SCRStop",
                                                offsetof(::gamecore::ScriptCtrlDef, statusBit)) != stopCtrlBit) {
                        reinterpret_cast<std::uint32_t&>(s3Fast->rootTurnScaleRatio) =
                            reinterpret_cast<u32&>(movementDirUnsetSentinel());
                        ::gamecore::setLockPassageWork(static_cast<int>(obj), 1);
                    }
                    ::manager::CharaCtrlSetScriptCtrlStatus(ps2ptr<std::uint8_t>(s1Tmp->base.object.addr), stopCtrlBit);
                } else if (s3Fast->stopMotion == static_cast<u32>(s0r)) {
                    flagC = true;
                }
            }
        } else if (mode == 1u &&
                   s3Fast->runMaxSpeed ==
                       ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->motionMaximumSpeed &&
                   s3Fast->runStopTurn != 0u) {
            const float lim = s3Fast->runStopTurnAngle;
            if (lim < f23) {
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ps2ptr<std::uint8_t>(s1Tmp->base.object.addr),
                    xi::importedRecordField("ScriptCtrlDef_SCRStopR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            } else if (f23 < -lim) {
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ps2ptr<std::uint8_t>(s1Tmp->base.object.addr),
                    xi::importedRecordField("ScriptCtrlDef_SCRStopL", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            }
        }
    }

    bool hit = false;
    if (s3Fast->wallCheckDist == 0.0f) {
        if (::manager::ClipCollisionDirect(
                reinterpret_cast<std::int32_t*>(wallRecord),
                ::kernel::ps2mem::ps2ptr<float>(
                    ps2ptr<::manager::LayoutClass>(s1Tmp->base.layoutClass.addr)->posPtr.addr),
                s1Tmp->attainPos, kCollParams) != 0) {
            hit = (::gamecore::nico_GetGeometryPointerAttr(wallRecord) & ::manager::kCollisionAttrActionMask) ==
                  ::manager::kCollisionActJumpWall;
        }
        if (!hit && finalAttain != 0 &&
            ::manager::ClipCollisionDirect(
                reinterpret_cast<std::int32_t*>(wallRecord),
                ::kernel::ps2mem::ps2ptr<float>(
                    ps2ptr<::manager::LayoutClass>(s1Tmp->base.layoutClass.addr)->posPtr.addr),
                ::kernel::ps2mem::ps2ptr<float>(s1Tmp->base.passageWork[0].addr), kCollParams) != 0) {
            if ((::gamecore::nico_GetGeometryPointerAttr(wallRecord) & ::manager::kCollisionAttrActionMask) ==
                ::manager::kCollisionActJumpWall)
                hit = true;
        }
    } else if (::manager::ClipCollisionDirect(
                   reinterpret_cast<std::int32_t*>(wallRecord),
                   ::kernel::ps2mem::ps2ptr<float>(
                       ps2ptr<::manager::LayoutClass>(s1Tmp->base.layoutClass.addr)->posPtr.addr),
                   ::kernel::ps2mem::ps2ptr<float>(s1Tmp->base.passageWork[0].addr), kCollParams) != 0) {
        const std::uint64_t s4a =
            ::gamecore::nico_GetGeometryPointerAttr(wallRecord) & ::manager::kCollisionAttrActionMask;
        if (s4a == ::manager::kCollisionActJumpWall) {
            const vec4f d = vsub(
                load(wallRecord + 0x40),
                load(ps2ptr<std::uint8_t>(ps2ptr<::manager::LayoutClass>(s1Tmp->base.layoutClass.addr)->posPtr.addr)));
            if (vu0::vsqrt(d.x * d.x + d.z * d.z) <= s3Fast->wallCheckDist) {
                store(rayFrom,
                      vsub(load(ps2ptr<std::uint8_t>(s1Tmp->base.passageWork[0].addr)), load(wallRecord + 0x40)));
                rayFrom[1] = 0.0f;
                {
                    const vec4f vf5 = load(rayFrom);
                    vec4f vf7 = vmul(vf5, vf5);
                    vec4f acc = vmulabc_x(VF00, vf7);
                    acc = vmaddabc_y(acc, VF00, vf7);
                    vf7 = vmaddbc_z(acc, VF00, vf7);
                    store(rayFrom, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
                }
                store(rayFrom, vmove_xyz(load(rayFrom), vmulbc_x(load(rayFrom), qmtc2(0x1.999998p-5f))));
                {
                    const vec4f a = load(rayFrom), b = load(wallRecord + 0x40);
                    store(rayFrom, vec4f{a.x + b.x, a.y + b.y, a.z + b.z, a.w});
                }
                rayFrom[3] = 1.0f;
                sp0 = 0u;
                sp8 = 0u;
                if (::manager::ClipCollisionDirectCallBackDoubleSide(
                        reinterpret_cast<std::int32_t*>(confirmRecord), rayFrom,
                        ::kernel::ps2mem::ps2ptr<float>(s1Tmp->base.passageWork[0].addr), kCollParams, 1, nullptr,
                        nullptr, nullptr, nullptr, nullptr) != 0) {
                    hit = (::gamecore::nico_GetGeometryPointerAttr(confirmRecord) &
                           ::manager::kCollisionAttrActionMask) == s4a;
                }
            }
        }
    }

    if (hit) {
        std::memcpy(
            s3Fast->latchedWallNormal,
            ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(wallRecord)), 16);
        reinterpret_cast<std::uint32_t&>(s3Fast->latchedWallNormal[1]) = 0u;
        {
            const vec4f vf5 = load(s3Fast->latchedWallNormal);
            vec4f vf7 = vmul(vf5, vf5);
            vec4f acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7 = vmaddbc_z(acc, VF00, vf7);
            store(s3Fast->latchedWallNormal, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
        }
        store(s3Fast->latchedWallNormal,
              vmove_xyz(load(s3Fast->latchedWallNormal), vmulbc_x(load(s3Fast->latchedWallNormal), qmtc2(-1.0f))));
        store(localWallNormal, mat4_mul_vec4(load(s1Tmp->base.invRotMatrix[0]), load(s1Tmp->base.invRotMatrix[1]),
                                             load(s1Tmp->base.invRotMatrix[2]), load(s1Tmp->base.invRotMatrix[3]),
                                             load(s3Fast->latchedWallNormal)));
        const float wall = ::kernel::iosGetATan2fExact(*reinterpret_cast<float*>(localWallNormal),
                                                       *reinterpret_cast<float*>(localWallNormal + 0x8));
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ps2ptr<std::uint8_t>(s1Tmp->base.object.addr),
            xi::importedRecordField(std::fabs(wall) < 0x1.657184p+0f ? "ScriptCtrlDef_SCRJump"
                                                                     : "ScriptCtrlDef_SCRStop",
                                    offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    } else {
        motionProps[2] = 0.0f;
        if (::gamecore::analyzeMotionPropertyFromKey2(
                static_cast<int>(reinterpret_cast<std::uintptr_t>(s1)),
                reinterpret_cast<void*>(static_cast<std::uintptr_t>(
                    xi::importedRecordField("ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit)))),
                &motionProps[2], nullptr, nullptr) == 0) {
            if (::check_estimated_collision(s1, static_cast<u32>(finalAttain),
                                            s3Fast->moveEstimateTime * s3Fast->interpSpeed,
                                            s3Fast->moveEstimateAngle) != 0u) {
                flagA = false;
            }
        } else {
            const std::int64_t r = static_cast<std::int64_t>(::check_estimated_collision(
                s1, static_cast<u32>(finalAttain), motionProps[2] * 0x1.4ccccc0p+0f, s3Fast->stopEstimateAngle));
            if (r == 1) {
                flagC = true;
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ps2ptr<std::uint8_t>(s1Tmp->base.object.addr),
                    xi::importedRecordField("ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            } else if (r > 0 && r < 4) {
                if (::check_estimated_collision(s1, static_cast<u32>(finalAttain), motionProps[2] * 0.5f,
                                                s3Fast->stopEstimateAngle) != 0u) {
                    flagC = true;
                    ::manager::CharaCtrlSetScriptCtrlStatus(
                        ps2ptr<std::uint8_t>(s1Tmp->base.object.addr),
                        xi::importedRecordField("ScriptCtrlDef_SCRStop",
                                                offsetof(::gamecore::ScriptCtrlDef, statusBit)));
                }
            }
        }
    }

    if (flagC) {
        flagB = false;
    } else {
        const float f24t = ::gamecore::calcTurnTime2(s1, f23);
        if (s1Tmp->wantBack == 0u &&
            ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->controlMode == s3Fast->backCtrlMode) {
            ::CharaCtrlDispatchMovementScript(s1, static_cast<u32>(finalAttain));
        } else if (steerActive != 0 || !flagA) {
            ::manager::CharacterClass* const chara = ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr);
            float playbackRate = 1.0f;
            const float speedGradient = ::vu0::ps2_div((chara->motionMinimumSpeed - chara->motionMaximumSpeed),
                                                       chara->variablePlaybackGradient);
            bool viaTop = false;
            if (s3Fast->runMaxSpeed == chara->motionMaximumSpeed &&
                chara->speedAtMinThreshold < s1Tmp->base.motionSpeed &&
                s1Tmp->base.motionSpeed - chara->speedAtMinThreshold <= -(speedGradient * s1Tmp->base.deltaTime) &&
                ::gamecore::fastLegCtrlIsNearTarget(s1, static_cast<u32>(finalAttain)) != 0u) {
                ::manager::CharacterClass* const c2 =
                    ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr);
                playbackRate = ::gamecore::calcDownSpeedRatio(s1Tmp->base.motionSpeed - c2->speedAtMinThreshold,
                                                              speedGradient, s1Tmp->base.deltaTime);
                viaTop = true;
            }
            if (!viaTop) {
                const ::manager::AnimationClass* const mot =
                    ps2ptr<::manager::AnimationClass>(s1Tmp->base.animationClass.addr);
                const float deltaTime = s1Tmp->base.deltaTime;
                const float speedDrop = speedGradient * deltaTime;
                const float minAllowMax = s3Fast->minAllowMaxSpeed;
                const float animSpeed = mot->motionSpeed;
                if (minAllowMax < animSpeed + speedDrop) {
                    const float minSpeed =
                        ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->motionMinimumSpeed;
                    if (minAllowMax == minSpeed) {
                        const float curSpeed = s1Tmp->base.motionSpeed;
                        if (minSpeed < curSpeed && curSpeed - minSpeed <= -speedDrop) {
                            playbackRate =
                                ::gamecore::calcDownSpeedRatio(curSpeed - minSpeed, speedGradient, deltaTime);
                        } else {
                            playbackRate = 0.0f;
                        }
                    } else {
                        const float speedToThreshold =
                            ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->speedAtMinThreshold -
                            animSpeed;
                        const float lead = ::vu0::ps2_div(speedToThreshold, speedGradient);
                        if (speedToThreshold < 0.0f && lead + 0.25f < f24t) {
                            const float start = mot->animationFrame;
                            const std::int32_t frames = ::manager::GetMotionResourceFrames(
                                static_cast<std::int32_t>(mot->curAnimation.addr + 80u));
                            const ::manager::AnimationClass* const mot2 =
                                ps2ptr<::manager::AnimationClass>(s1Tmp->base.animationClass.addr);
                            float remainTime = (static_cast<float>(frames) - start) * mot2->invMotionStretchRatio;
                            remainTime = ::vu0::ps2_div(remainTime, static_cast<float>(static_cast<std::int32_t>(
                                                                        mot2->curAnimation->frameRate)));
                            playbackRate =
                                ::vu0::ps2_div((::vu0::ps2_div(speedToThreshold, remainTime)), speedGradient);
                            if (playbackRate < 1.0f)
                                playbackRate = 1.0f;
                        }
                    }
                }
            }
            if (0.0f < playbackRate) {
                ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->variablePlaybackRate = playbackRate;
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ps2ptr<std::uint8_t>(s1Tmp->base.object.addr),
                    xi::importedRecordField("ScriptCtrlDef_SCRSlowDown",
                                            offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            }
        } else if (approachLocked == 0 && s1Tmp->base.motionSpeed <= s3Fast->allowMaxSpeed) {
            ::manager::CharacterClass* const chara = ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr);
            const float maxSpeed = chara->motionMaximumSpeed;
            if (!(s3Fast->runMaxSpeed == maxSpeed)) {
                const ::manager::AnimationClass* const mot =
                    ps2ptr<::manager::AnimationClass>(s1Tmp->base.animationClass.addr);
                const float speedToThreshold = chara->speedAtMaxThreshold - mot->motionSpeed;
                const float accelGradient =
                    ::vu0::ps2_div((maxSpeed - chara->motionMinimumSpeed), chara->variablePlaybackAccelGradient);
                if (0.0f < speedToThreshold &&
                    ::vu0::ps2_div(speedToThreshold, accelGradient) + 2.0f < goalTime - f24t) {
                    const float start = mot->animationFrame;
                    const std::int32_t frames =
                        ::manager::GetMotionResourceFrames(static_cast<std::int32_t>(mot->curAnimation.addr + 80u));
                    const ::manager::AnimationClass* const mot2 =
                        ps2ptr<::manager::AnimationClass>(s1Tmp->base.animationClass.addr);
                    float f0 = (static_cast<float>(frames) - start) * mot2->invMotionStretchRatio;
                    f0 = ::vu0::ps2_div(f0,
                                        static_cast<float>(static_cast<std::int32_t>(mot2->curAnimation->frameRate)));
                    f0 = ::vu0::ps2_div((::vu0::ps2_div(speedToThreshold, f0)), accelGradient);
                    if (1.0f < f0)
                        ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->variablePlaybackRate = f0;
                }
            }
            ::CharaCtrlDispatchMovementScript(s1, static_cast<u32>(finalAttain));
            // c.eq.s against a cell holding 0x7FFFFFFF (max-finite; NaN on the host): compare the bits.
            if (!(std::bit_cast<u32>(s3Fast->timeSincePeak) == reinterpret_cast<u32&>(movementDirNoHeading()))) {
                s3Fast->timeSincePeak =
                    s3Fast->timeSincePeak +
                    ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->variablePlaybackGradient *
                        gcGlobal()->animeDelta;  // gcGlobalVar+0x190
            }
        }
    }

    float turnAngle = f23;
    if (static_cast<u32>(ps2ptr<::gamecore::UserPathWork>(obj)->attainMode) == 0u && attainExec == 1 &&
        s1Tmp->hasAttainDir != 0u)
        turnAngle = inDirAngle;
    if (s3Fast->wallNormalMotion ==
        ps2ptr<::manager::AnimationClass>(s1Tmp->base.animationClass.addr)->curAnimation.addr) {
        store(latchedLocalNormal, mat4_mul_vec4(load(s1Tmp->base.invRotMatrix[0]), load(s1Tmp->base.invRotMatrix[1]),
                                                load(s1Tmp->base.invRotMatrix[2]), load(s1Tmp->base.invRotMatrix[3]),
                                                load(s3Fast->latchedWallNormal)));
        turnAngle = ::kernel::iosGetATan2fExact(*reinterpret_cast<float*>(latchedLocalNormal),
                                                *reinterpret_cast<float*>(latchedLocalNormal + 0x8));
    }

    float turnRatio = ::gamecore::calcProgRotRatioForMove2(turnAngle, s1);
    if (turnRatio == 0.0f)
        return;
    if (ps2ptr<::manager::CharacterClass>(s1Tmp->base.characterClass.addr)->controlMode == s3Fast->backCtrlMode &&
        s1Tmp->facingFlipped != 0u)
        turnRatio = -turnRatio;
    if (0x1.acee9cp-5f < turnAngle) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ps2ptr<std::uint8_t>(s1Tmp->base.object.addr),
            xi::importedRecordField("ScriptCtrlDef_SCRGoR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        ::gamecore::SCRCharaTurnDirectInput(ps2ptr<std::uint8_t>(s1Tmp->base.object.addr), turnRatio);
        if (flagB)
            ::manager::CharaCtrlSetScriptCtrlStatus(
                ps2ptr<std::uint8_t>(s1Tmp->base.object.addr),
                xi::importedRecordField("ScriptCtrlDef_SCRFastR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    } else if (turnAngle < -0x1.acee9cp-5f) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ps2ptr<std::uint8_t>(s1Tmp->base.object.addr),
            xi::importedRecordField("ScriptCtrlDef_SCRGoL", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        ::gamecore::SCRCharaTurnDirectInput(ps2ptr<std::uint8_t>(s1Tmp->base.object.addr), -turnRatio);
        if (flagB)
            ::manager::CharaCtrlSetScriptCtrlStatus(
                ps2ptr<std::uint8_t>(s1Tmp->base.object.addr),
                xi::importedRecordField("ScriptCtrlDef_SCRFastL", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    }
}

}  // namespace gamecore

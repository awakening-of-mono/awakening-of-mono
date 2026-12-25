#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/isys/xff_import_backend.h"        // importedRecordField
#include "../../kernel/math/ios_math.h"                  // kernel::iosGetATan2fExact
#include "../../manager/animation/animation.h"           // manager::GetLayoutClass
#include "../../manager/motion/motion_includes.h"        // manager::GetMotionNodeQuaternionPos
#include "../../manager/collision/judge_volume_class.h"  // manager::CheckPositionInsideOfJudgeVolumeObject
#include "../ai/attain_pos_range.h"                      // ::calcAttainPosForAttainRange
#include "../script/script_tasks/attainment_setters.h"   // calcAttainRangeData
#include "../script/script_tasks/create_perception_work.h"
#include "../motion/analyze_motion_property.h"          // gamecore::analyzeMotionProperty
#include "../motion/base_move_work.h"                   // gamecore::analyzeMotionPropertyFromKey2
#include "../motion/move_ctrl_clip_collision_direct.h"  // gamecore::moveCtrlClipCollisionDirect
#include "../motion/motion_ratio_and_move_angle.h"      // gamecore::calcNextMotRatio
#include "../motion/reset_base_move_fields.h"           // ::calc_angle_time, ::update_root_scale_from_motion
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../script/scr_mode_status_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

namespace gamecore {
extern int DldSysUndefSymbol;
}  // link/link_globals.cpp

// Exact port of analyzeCameraDirectionVU0 (RETAIL GAMECORE 0x4020EB00), unnamed FUN_401ef448
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EF448 -- the attain-range block is at +0x3E0, the word at +0xA8
// UPGRADED: mods -- analyzeCameraDirectionVU0 is hookable
inline void analyzeCameraDirectionVU0(uint8_t* tmpRaw) {
    AOM_MOD_HOOK(analyzeCameraDirectionVU0, tmpRaw);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) float toTarget[4];
    alignas(16) float pathDir[4];
    alignas(16) float bisectDir[4];
    alignas(16) float localVel[4];
    alignas(16) float attainPos[4];
    alignas(16) float attainDir[4];
    alignas(16) float toLayoutDir[4];
    alignas(16) float nodePos[4];
    alignas(16) float nodeQuat[4];
    alignas(16) float rayEnd[4];
    uint32_t scaleFlag;
    uint8_t* const tmpBytes = tmpRaw;
    ::gamecore::SlowLegTmpWork* const slowTmp = reinterpret_cast<::gamecore::SlowLegTmpWork*>(tmpBytes);
    uint8_t* const workAttainDir = reinterpret_cast<std::uint8_t*>(slowTmp->attainDir);
    uint8_t* const m = reinterpret_cast<std::uint8_t*>(slowTmp->base.invRotMatrix);

    slowTmp->hasAttainDir = 0;
    uint8_t* const slowLegCtrlPtr = ps2ptr<uint8_t>(slowTmp->slowLegCtrlWork.addr);
    ::gamecore::SlowLegCtrlWork* const s2Slow = reinterpret_cast<::gamecore::SlowLegCtrlWork*>(slowLegCtrlPtr);
    store(workAttainDir, VF00);
    slowTmp->attainRangeHit = 0;
    uint8_t* const pathWork = ps2ptr<uint8_t>(slowTmp->base.pathWork.addr);
    const uint32_t passage0 = slowTmp->base.passageWork[0].addr;
    std::memcpy(slowTmp->attainRange, pathWork + 0x3E0, 32);
    if (passage0 == 0)
        return;

    if (slowTmp->base.passageWork[1].addr != 0) {
        std::memcpy(slowTmp->attainPos, ps2ptr<uint8_t>(passage0), 16);
        store(toTarget, vsub(load(slowTmp->attainPos), load(pathWork + 0x30)));
        store(pathDir, vsub(load(ps2ptr<uint8_t>(slowTmp->base.passageWork[1].addr)), load(slowTmp->attainPos)));
    } else {
        const uint64_t hit = ::calcAttainPosForAttainRange(
            reinterpret_cast<int32_t*>(tmpBytes), &scaleFlag, attainPos, attainDir, ps2ptr<uint8_t>(passage0),
            static_cast<int64_t>(static_cast<int32_t>(s2Slow->stabilizeY)), 1);
        if (hit != 0) {
            slowTmp->attainRangeHit = 1;
            slowTmp->hasAttainDir = 1;
            std::memcpy(workAttainDir, attainDir, 16);
            std::memcpy(slowTmp->attainPos, attainPos, 16);
            ::gamecore::calcAttainRangeData(reinterpret_cast<intptr_t>(slowTmp->attainRange),
                                            ps2ptr<uint8_t>(slowTmp->base.pathWork.addr) + 0x3E0,
                                            static_cast<int>(scaleFlag));
        } else {
            std::memcpy(slowTmp->attainPos, ps2ptr<uint8_t>(slowTmp->base.passageWork[0].addr), 16);
            uint8_t* const w = ps2ptr<uint8_t>(slowTmp->base.pathWork.addr);
            slowTmp->hasAttainDir =
                static_cast<uint32_t>(reinterpret_cast<const ::gamecore::UserPathWork*>(w)->attainDirOn);
            std::memcpy(workAttainDir, w + 0xB0, 16);
        }
        store(
            toTarget,
            vsub(load(slowTmp->attainPos),
                 load(ps2ptr<uint8_t>(
                     ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(slowTmp->base.layoutClass.addr)->posPtr.addr))));
        std::memcpy(pathDir, toTarget, 16);
    }

    toTarget[3] = 1.0f;
    pathDir[3] = 1.0f;
    store(toTarget, normalize3(load(toTarget)));
    store(pathDir, normalize3(load(pathDir)));
    store(bisectDir, vadd(load(toTarget), load(pathDir)));
    bisectDir[3] = 1.0f;
    store(bisectDir, normalize3(load(bisectDir)));

    store(slowTmp->localBisectDir, mat4_mul_vec4(load(m), load(m + 16), load(m + 32), load(m + 48), load(bisectDir)));
    store(slowTmp->localTargetDir, mat4_mul_vec4(load(m), load(m + 16), load(m + 32), load(m + 48), load(toTarget)));
    store(slowTmp->localPathDir, mat4_mul_vec4(load(m), load(m + 16), load(m + 32), load(m + 48), load(pathDir)));
    store(slowTmp->localAttainPos,
          mat4_mul_vec4(load(m), load(m + 16), load(m + 32), load(m + 48), load((tmpBytes + 0x190))));
    store(slowTmp->localSelfPos,
          mat4_mul_vec4(
              load(m), load(m + 16), load(m + 32), load(m + 48),
              load(ps2ptr<uint8_t>(
                  ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(slowTmp->base.layoutClass.addr)->posPtr.addr))));
    store(localVel, mat4_mul_vec4(load(m), load(m + 16), load(m + 32), load(m + 48),
                                  load((ps2ptr<uint8_t>(slowTmp->base.layoutClass.addr) +
                                        0x30))));  // 0x4020EDF4: written, never read

    reinterpret_cast<std::uint32_t&>(slowTmp->localBisectDir[1]) = 0;
    reinterpret_cast<std::uint32_t&>(slowTmp->localTargetDir[1]) = 0;
    reinterpret_cast<std::uint32_t&>(slowTmp->localPathDir[1]) = 0;
    store(slowTmp->localBisectDir, normalize3(load(slowTmp->localBisectDir)));
    store(slowTmp->localTargetDir, normalize3(load(slowTmp->localTargetDir)));
    store(slowTmp->localPathDir, normalize3(load(slowTmp->localPathDir)));

    if (slowTmp->hasAttainDir != 0) {
        store(slowTmp->localAttainDir,
              mat4_mul_vec4(load(m), load(m + 16), load(m + 32), load(m + 48), load(workAttainDir)));
        reinterpret_cast<std::uint32_t&>(slowTmp->localAttainDir[1]) = 0;
        store(slowTmp->localAttainDir, normalize3(load(slowTmp->localAttainDir)));
        slowTmp->attainDirAngle = ::kernel::iosGetATan2fExact(slowTmp->localAttainDir[0], slowTmp->localAttainDir[2]);
    } else {
        reinterpret_cast<std::uint32_t&>(slowTmp->attainDirAngle) = 0;
    }

    {
        uint8_t* const animClass = ps2ptr<uint8_t>(slowTmp->base.animationClass.addr);
        for (uint32_t off = 0x140; off <= 0x150; off += 4)
            *reinterpret_cast<uint32_t*>(tmpBytes + off) = 0;
        ::gamecore::analyzeMotionProperty(
            ps2ptr<uint8_t>(slowTmp->base.object.addr), ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(animClass)),
            &slowTmp->curMotionMagnitude, &slowTmp->curMotionRatio, nullptr, slowTmp->base.invMotionRate,
            reinterpret_cast<::manager::AnimationClass*>(animClass)->pastAnimationFrame);
    }
    ::gamecore::analyzeMotionPropertyFromKey2(
        static_cast<int>(reinterpret_cast<uintptr_t>(tmpBytes)),
        ps2ptr<uint8_t>(::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStop",
                                                                  offsetof(::gamecore::ScriptCtrlDef, statusBit))),
        tmpBytes + 0x14C, tmpBytes + 0x150, nullptr);
    ::gamecore::analyzeMotionProperty(
        ps2ptr<uint8_t>(slowTmp->base.object.addr),
        ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(ps2ptr<uint8_t>(slowTmp->base.animationClass.addr))),
        nullptr, nullptr, &slowTmp->curMotionAngle, 1.0f, 0.0f);

    if (s2Slow->dash != 0) {
        slowTmp->moveMotionMagnitude = s2Slow->dashMotionMagnitude;
        slowTmp->moveMotionRatio = s2Slow->dashMotionRatio;
        slowTmp->moveMotion2Magnitude = s2Slow->dashMotion2Magnitude;
        slowTmp->moveMotion2Angle = s2Slow->dashMotion2Angle;
    } else {
        slowTmp->moveMotionMagnitude = s2Slow->walkMotionMagnitude;
        slowTmp->moveMotionRatio = s2Slow->walkMotionRatio;
        slowTmp->moveMotion2Magnitude = s2Slow->walkMotion2Magnitude;
        slowTmp->moveMotion2Angle = s2Slow->walkMotion2Angle;
    }

    const uint32_t layout = slowTmp->playerObj;
    if (layout == 0) {
        reinterpret_cast<std::uint32_t&>(slowTmp->layoutAngle) = 0;
    } else {
        ::manager::LayoutClass* const cls = reinterpret_cast<::manager::LayoutClass*>((reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layout))))));
        store(
            toLayoutDir,
            vsub(load(ps2ptr<uint8_t>(cls->posPtr.addr)),
                 load(ps2ptr<uint8_t>(
                     ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(slowTmp->base.layoutClass.addr)->posPtr.addr))));
        toLayoutDir[1] = 0.0f;
        store(toLayoutDir, normalize3(load(toLayoutDir)));
        store(toLayoutDir, mat4_mul_vec4(load(m), load(m + 16), load(m + 32), load(m + 48), load(toLayoutDir)));
        slowTmp->layoutAngle = ::kernel::iosGetATan2fExact(toLayoutDir[0], toLayoutDir[2]);
    }

    const uint32_t node = s2Slow->motionNode;
    if (node == 0) {
        slowTmp->nodeRayHit = 0;
        return;
    }
    uint8_t* const s0 = reinterpret_cast<uint8_t*>(nodePos);
    ::manager::GetMotionNodeQuaternionPos(nodeQuat, reinterpret_cast<float*>(s0),
                                          ps2ptr<uint8_t>(slowTmp->base.object.addr),
                                          ps2ptr<::manager::SkelFocusDef>(node)->focusNode, 1);

    // 0x4020F074..0x4020F0A4: the quaternion's local Z axis.
    const vec4f q = load(ps2ptr<uint8_t>(
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(slowTmp->base.layoutClass.addr)->quatPtr.addr));
    vec4f vf5 = vmul(q, q);
    vec4f vf6 = vmr32(q);
    const vec4f vf7 = vmul(vf6, q);
    vf6 = vmr32(vf6);
    const vec4f vf8 = vmul(vf6, q);
    vf6.z = VF00.z - vf5.x;
    vf6.z = vf6.z - vf5.y;
    vf6.y = vf7.y + vf7.w;
    vf6.x = vf8.x - vf8.y;
    vf6.w = VF00.w - VF00.w;
    vf5.w = VF00.w + VF00.w;
    vf6.x *= vf5.w;
    vf6.y *= vf5.w;
    vf6.z *= vf5.w;
    vf6.z += VF00.w;
    store(rayEnd, vf6);

    vec4f scale = VF00;
    scale.x = s2Slow->nodeRayLength;  // 0x4020F0B8 qmtc2: only .x is read
    store(rayEnd, vmulbc_x(load(rayEnd), scale));
    store(rayEnd, vadd(load(rayEnd), load(s0)));

    reinterpret_cast<std::int32_t&>(slowTmp->nodeRayHit) = static_cast<int32_t>(::gamecore::moveCtrlClipCollisionDirect(
        s0, reinterpret_cast<uint8_t*>(rayEnd),
        reinterpret_cast<uint8_t*>(&gcGlobal()->bossColiGroup),  // gcGlobalVar+0x238
        ps2ptr<::manager::CharacterClass>(slowTmp->base.characterClass.addr),
        ps2ptr<uint8_t>(slowTmp->base.layoutClass.addr)));
}

// Exact port of computeMotionRatioAndAction (RETAIL GAMECORE 0x4020F118), unnamed FUN_401efa60
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EFA60 -- retail motion-work offsets; three angle constants one ulp up
// UPGRADED: mods -- computeMotionRatioAndAction is hookable
inline int32_t computeMotionRatioAndAction(uint8_t* work, int32_t finalAttain, int32_t attainExec) {
    AOM_MOD_HOOK(computeMotionRatioAndAction, work, finalAttain, attainExec);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) uint8_t sp[0x60];
    uint8_t* const s0 = work;
    ::gamecore::SlowLegTmpWork* const s0Tmp = reinterpret_cast<::gamecore::SlowLegTmpWork*>(s0);
    int32_t action = ::gamecore::kSlowLegMoveStop;

    constexpr float k5deg = 0x1.657184p-4f;   // 0x3DB2B8C2
    constexpr float k10deg = 0x1.657184p-3f;  // 0x3E32B8C2
    constexpr float k6deg = 0x1.acee9ep-4f;   // 0x3DD6774F
    constexpr float k30deg = 0x1.0c1522p-1f;  // 0x3F060A91
    constexpr float k60deg = 0x1.0c1522p+0f;  // 0x3F860A91
    constexpr float k08 = 0x1.999998p-1f;     // 0x3F4CCCCC, one ulp below 0.8f

    const float goalDist = s0Tmp->goalDist;
    const float moveTime = ::vu0::ps2_div(s0Tmp->moveMotionRatio, s0Tmp->base.invMotionRate);
    uint8_t* const charaClass = ps2ptr<uint8_t>(s0Tmp->base.characterClass.addr);
    uint8_t* const animClass = ps2ptr<uint8_t>(s0Tmp->base.animationClass.addr);
    float f1 = ::vu0::ps2_div(goalDist, s0Tmp->moveMotionMagnitude);
    uint8_t* const pathWork = ps2ptr<uint8_t>(s0Tmp->base.pathWork.addr);
    uint8_t* const slowLegCtrlPtr = ps2ptr<uint8_t>(s0Tmp->slowLegCtrlWork.addr);
    ::gamecore::SlowLegCtrlWork* const s1Slow = reinterpret_cast<::gamecore::SlowLegCtrlWork*>(slowLegCtrlPtr);
    float motionMag = s0Tmp->curMotionMagnitude;
    const ::manager::CharacterClass* const a3Chara = reinterpret_cast<const ::manager::CharacterClass*>(charaClass);
    const float playSpeed =
        (a3Chara->motionSpeedScale * reinterpret_cast<const ::manager::AnimationClass*>(animClass)->motionSpeed) *
        a3Chara->motionPlaySpeedRatio;
    float timeLimit = ::vu0::ps2_div((moveTime * f1), playSpeed);
    float motionRatio = s0Tmp->curMotionRatio;
    float stepMagnitude = 0.0f;
    float distToGoal = 0.0f;
    float f3v = 0.0f;
    float turnAngle = 0.0f;

    if (finalAttain != 0) {
        motionMag = motionMag + s0Tmp->stopMotionMagnitude;
        motionRatio = motionRatio + s0Tmp->stopMotionRatio;
        if (attainExec == ::gamecore::kAttainExecInside) {
            if (0.0f < s0Tmp->base.motionRotationLimit) {
                const uint32_t controlMode =
                    reinterpret_cast<const ::manager::CharacterClass*>(charaClass)->controlMode;
                if (controlMode == s1Slow->slideCtrlMode) {
                    ::update_root_scale_from_motion(motionMag, s0, s0Tmp->localGoalOffset);
                    return ::gamecore::kSlowLegMoveStop;
                }
                if (controlMode == s1Slow->backCtrlMode)
                    s0Tmp->motScale =
                        (0.0f <= s0Tmp->localGoalOffset[2]) ? s1Slow->motScaleMin : ::vu0::ps2_div(goalDist, motionMag);
                else
                    s0Tmp->motScale =
                        (0.0f <= s0Tmp->localGoalOffset[2]) ? ::vu0::ps2_div(goalDist, motionMag) : s1Slow->motScaleMin;
                if (reinterpret_cast<const ::manager::CharacterClass*>(charaClass)->controlMode ==
                    s1Slow->base.stopCtrlMode) {
                    if (a3Chara->rootScaleRatio == 0.0f || goalDist < s0Tmp->attainMaxDist * 0.5f)
                        s0Tmp->goalAngle = s0Tmp->attainDirAngle;
                }
            } else if (s1Slow->hasWalkMotion2 != 0 &&
                       reinterpret_cast<const ::manager::CharacterClass*>(charaClass)->controlMode !=
                           s1Slow->turnCtrlMode &&
                       k5deg < std::fabs(s0Tmp->curMotionAngle)) {
                const float r = ::gamecore::calcNextMotRatio(
                    s0Tmp->goalAngle, s0Tmp->base.rootTurnScaleRatio,
                    static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(s0Tmp->base.object.addr))),
                    reinterpret_cast<int*>(animClass));
                const float lim = ::vu0::ps2_div(s0Tmp->goalDist, s0Tmp->curMotionMagnitude);
                s0Tmp->motScale = (lim < r) ? lim : r;
            } else {
                turnAngle = s0Tmp->attainDirAngle;
                s0Tmp->goalAngle = turnAngle;
                s0Tmp->motScale = ::gamecore::calcNextMotRatio(
                    turnAngle, s0Tmp->base.rootTurnScaleRatio,
                    static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(s0Tmp->base.object.addr))),
                    reinterpret_cast<int*>(animClass));
            }
            if (reinterpret_cast<const ::gamecore::UserPathWork*>(pathWork)->attainRad <
                std::fabs(s0Tmp->attainDirAngle))
                return ::gamecore::kSlowLegMoveStopTurn;
            if (ps2ptr<::manager::CharacterClass>(s0Tmp->base.characterClass.addr)->controlMode != s1Slow->backCtrlMode)
                return ::gamecore::kSlowLegMoveStop;
            if (s0Tmp->localGoalOffset[2] < 0.0f)
                return ::gamecore::kSlowLegMoveBackStop;
            return ::gamecore::kSlowLegMoveStop;
        }
    }
    if (s1Slow->moveMode == 1) {
        if (reinterpret_cast<const ::manager::CharacterClass*>(charaClass)->controlMode != s1Slow->slideCtrlMode) {
            s0Tmp->motScale = s1Slow->motScaleMin;
            return ::gamecore::kSlowLegMoveTrans;
        }
        ::update_root_scale_from_motion(motionMag, s0, s0Tmp->localGoalOffset);
        return ::gamecore::kSlowLegMoveTrans;
    }
    if (s1Slow->backCtrlMode != 0) {
        const uint32_t volumeAddr = reinterpret_cast<const std::uint32_t&>(s1Slow->base.backVolume);
        uint32_t a2rec = 0;
        if (volumeAddr != 0) {
            const uint32_t back = *ps2ptr<uint32_t>(volumeAddr) & ::kernel::ps2mem::kBackRefOffsetMask;  // 401efd24
            const uint32_t base = back != 0 ? *ps2ptr<uint32_t>(volumeAddr - back) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                a2rec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        ((*ps2ptr<uint32_t>(volumeAddr) >> ::kernel::ps2mem::kBackRefIndexShift) &
                         ::kernel::ps2mem::kBackRefIndexMask) *
                            ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (a2rec != 0 && s0Tmp->localGoalOffset[2] < 0.0f) {
            if (::manager::CheckPositionInsideOfJudgeVolumeObject(
                    reinterpret_cast<int32_t*>(sp), static_cast<int32_t>(s0Tmp->base.object.addr),
                    reinterpret_cast<const uint32_t*>(ps2ptr<uint8_t>(volumeAddr)), s0Tmp->goalPos) != 0)
                action = ::gamecore::kSlowLegMoveBack;
        }
    }
    if (action == ::gamecore::kSlowLegMoveBack) {
        // 0x4020F494..0x4020F4A8: (0 + x) + 1*y + 1*z of D0 * 180
        if (s0Tmp->hasAttainDir != 0 && 0.0f < dot3(load(s0Tmp->localTargetDir), load(s0Tmp->localAttainDir)))
            action = ::gamecore::kSlowLegMoveStop;
    }
    if (action != ::gamecore::kSlowLegMoveBack && s1Slow->slideCtrlMode != 0) {
        const uint32_t volumeAddr = reinterpret_cast<const std::uint32_t&>(s1Slow->base.slideVolume);
        uint32_t a2rec = 0;
        if (volumeAddr != 0) {
            const uint32_t back = *ps2ptr<uint32_t>(volumeAddr) & ::kernel::ps2mem::kBackRefOffsetMask;  // 401efe2c
            const uint32_t base = back != 0 ? *ps2ptr<uint32_t>(volumeAddr - back) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                a2rec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        ((*ps2ptr<uint32_t>(volumeAddr) >> ::kernel::ps2mem::kBackRefIndexShift) &
                         ::kernel::ps2mem::kBackRefIndexMask) *
                            ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (a2rec != 0 &&
            ps2ptr<::manager::CharacterClass>(s0Tmp->base.characterClass.addr)->controlMode != s1Slow->turnCtrlMode) {
            if (::manager::CheckPositionInsideOfJudgeVolumeObject(
                    reinterpret_cast<int32_t*>(sp), static_cast<int32_t>(s0Tmp->base.object.addr),
                    reinterpret_cast<const uint32_t*>(ps2ptr<uint8_t>(volumeAddr)), s0Tmp->goalPos) != 0)
                action = ::gamecore::kSlowLegMoveTrans;
            if (action == ::gamecore::kSlowLegMoveTrans && s0Tmp->hasAttainDir != 0 &&
                k30deg <= std::fabs(s0Tmp->attainDirAngle))
                action = ::gamecore::kSlowLegMoveStop;
        }
    }
    if (action != ::gamecore::kSlowLegMoveBack) {
        if (action == ::gamecore::kSlowLegMoveTrans) {
            if (ps2ptr<::manager::CharacterClass>(s0Tmp->base.characterClass.addr)->controlMode !=
                s1Slow->slideCtrlMode) {
                s0Tmp->motScale = s1Slow->motScaleMin;
                return action;
            }
            ::update_root_scale_from_motion(motionMag, s0, s0Tmp->localGoalOffset);
            return action;
        }

        if (0.0f < s0Tmp->base.motionRotationLimit) {
            f1 = ::vu0::ps2_div(s0Tmp->moveMotionRatio, s0Tmp->base.invMotionRate);
            const float moveMag = s0Tmp->moveMotionMagnitude;
            if (finalAttain != 0)
                motionMag = motionMag + s0Tmp->stopMotionMagnitude;
            f3v = s1Slow->motScaleMax;
            distToGoal = s0Tmp->goalDist;
            if (distToGoal <= (f3v * k08) * motionMag ||
                ps2ptr<::manager::CharacterClass>(s0Tmp->base.characterClass.addr)->controlMode ==
                    s1Slow->base.stopCtrlMode) {
                s0Tmp->motScale = ::vu0::ps2_div(distToGoal, motionMag);
                if (finalAttain != 0)
                    return (::calc_angle_time(s0Tmp->goalAngle, s0) <= motionRatio) ? ::gamecore::kSlowLegMoveStop
                                                                                    : ::gamecore::kSlowLegMoveStopTurn;
                turnAngle = s0Tmp->goalAngle;
                if (s0Tmp->nodeRayHit != 0 && k10deg <= turnAngle)
                    return ::gamecore::kSlowLegMoveStopTurn;
                return (::calc_angle_time(turnAngle, s0) <= motionRatio) ? ::gamecore::kSlowLegMoveGo
                                                                         : ::gamecore::kSlowLegMoveStopTurn;
            }
            stepMagnitude = motionMag + moveMag;
            if (distToGoal <= f3v * stepMagnitude) {
                turnAngle = s0Tmp->goalAngle;
                if (s0Tmp->nodeRayHit != 0 && k10deg <= turnAngle)
                    return ::gamecore::kSlowLegMoveStopTurn;
                timeLimit = motionRatio + f1;
                if (::calc_angle_time(turnAngle, s0) <= timeLimit) {
                    s0Tmp->motScale = ::vu0::ps2_div(s0Tmp->goalDist, stepMagnitude);
                    return ::gamecore::kSlowLegMoveGo;
                }
                if (finalAttain != 0)
                    return ::gamecore::kSlowLegMoveStopTurn;
                if (s1Slow->hasWalkMotion2 == 0)
                    return ::gamecore::kSlowLegMoveStopTurn;
                const float g1 = s0Tmp->goalDist;
                if (g1 < motionMag + s0Tmp->moveMotionMagnitude)
                    return ::gamecore::kSlowLegMoveStopTurn;
                const float g0 = motionMag + s0Tmp->moveMotion2Magnitude;
                if (g1 < g0)
                    return ::gamecore::kSlowLegMoveStopTurn;
                if (!(g0 <= g1))
                    return ::gamecore::kSlowLegMoveStopTurn;
                const float a = std::fabs(s0Tmp->goalAngle);
                if (!(s0Tmp->moveMotion2Angle <= a))
                    return ::gamecore::kSlowLegMoveStopTurn;
                return (a <= k60deg) ? ::gamecore::kSlowLegMoveFastTurn : ::gamecore::kSlowLegMoveStopTurn;
            }
            turnAngle = s0Tmp->goalAngle;
            if (s0Tmp->nodeRayHit != 0 && k10deg <= turnAngle)
                return ::gamecore::kSlowLegMoveStopTurn;
            if (s1Slow->hasWalkMotion2 == 0) {
                const float a = std::fabs(turnAngle);
                if (a <= timeLimit * s1Slow->rotationLimit) {
                    s0Tmp->motScale = f3v;
                    return ::gamecore::kSlowLegMoveGo;
                }
                const float g58 = s1Slow->motScaleMin;
                if (!(a < std::fabs(s1Slow->turnMotionAngle) * g58))
                    return ::gamecore::kSlowLegMoveStopTurn;
                s0Tmp->motScale = g58;
                return ::gamecore::kSlowLegMoveGo;
            }
            if (finalAttain != 0) {
                const float f4b = s0Tmp->moveMotion2Angle;
                const float a = std::fabs(turnAngle);
                if (a < std::fabs(f4b) * k08) {
                    s0Tmp->motScale = f3v;
                    return ::gamecore::kSlowLegMoveGo;
                }
                if (!(motionMag + (s0Tmp->moveMotion2Magnitude + s0Tmp->moveMotion2Magnitude) <= distToGoal))
                    return ::gamecore::kSlowLegMoveStopTurn;
                if (!(f4b <= a))
                    return ::gamecore::kSlowLegMoveStopTurn;
                return (a <= k60deg) ? ::gamecore::kSlowLegMoveFastTurn : ::gamecore::kSlowLegMoveStopTurn;
            }
            const float g = s0Tmp->moveMotion2Angle;
            const float a = std::fabs(turnAngle);
            if (a < std::fabs(g)) {
                s0Tmp->motScale = f3v;
                return ::gamecore::kSlowLegMoveGo;
            }
            if (!(motionMag + s0Tmp->moveMotion2Magnitude <= distToGoal))
                return ::gamecore::kSlowLegMoveStopTurn;
            if (!(g <= a))
                return ::gamecore::kSlowLegMoveStopTurn;
            return (a <= k60deg) ? ::gamecore::kSlowLegMoveFastTurn : ::gamecore::kSlowLegMoveStopTurn;
        }

        if (s1Slow->hasWalkMotion2 != 0) {
            turnAngle = s0Tmp->goalAngle;
            if (ps2ptr<::manager::CharacterClass>(s0Tmp->base.characterClass.addr)->controlMode !=
                    s1Slow->turnCtrlMode &&
                k5deg < std::fabs(s0Tmp->curMotionAngle) && s0Tmp->nodeRayHit != 0 && k10deg <= turnAngle) {
                action = ::gamecore::kSlowLegMoveStopTurn;
            } else {
                const float a = std::fabs(turnAngle);
                if (finalAttain != 0) {
                    if (s0Tmp->curMotionMagnitude + (s0Tmp->moveMotion2Magnitude + s0Tmp->moveMotion2Magnitude) <=
                            s0Tmp->goalDist &&
                        s0Tmp->moveMotion2Angle <= a && a <= k60deg)
                        action = ::gamecore::kSlowLegMoveFastTurn;
                    else if (a <= (timeLimit * s1Slow->rotationLimit) * k08)
                        action = ::gamecore::kSlowLegMoveGo;
                    else
                        action = (a < k6deg) ? ::gamecore::kSlowLegMoveGo : ::gamecore::kSlowLegMoveStopTurn;
                } else {
                    if (s0Tmp->curMotionMagnitude + s0Tmp->moveMotion2Magnitude <= s0Tmp->goalDist &&
                        s0Tmp->moveMotion2Angle <= a && a <= k60deg)
                        action = ::gamecore::kSlowLegMoveFastTurn;
                    else if (a <= timeLimit * s1Slow->rotationLimit)
                        action = ::gamecore::kSlowLegMoveGo;
                    else
                        action = (a < k6deg) ? ::gamecore::kSlowLegMoveGo : ::gamecore::kSlowLegMoveStopTurn;
                }
            }
            const float r = ::gamecore::calcNextMotRatio(
                turnAngle, s0Tmp->base.rootTurnScaleRatio,
                static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(s0Tmp->base.object.addr))),
                reinterpret_cast<int*>(ps2ptr<uint8_t>(s0Tmp->base.animationClass.addr)));
            const float lim = ::vu0::ps2_div(s0Tmp->goalDist, s0Tmp->curMotionMagnitude);
            s0Tmp->motScale = (lim < r) ? lim : r;
            return action;
        }
        {
            turnAngle = s0Tmp->goalAngle;
            const float a = std::fabs(turnAngle);
            if (std::fabs(s1Slow->turnMotionAngle) <= a) {
                s0Tmp->motScale = s1Slow->motScaleMax;
                return ::gamecore::kSlowLegMoveStopTurn;
            }
            const float lim =
                (finalAttain != 0) ? (timeLimit * s1Slow->rotationLimit) * 0.5f : timeLimit * s1Slow->rotationLimit;
            if (a <= lim)
                action = ::gamecore::kSlowLegMoveGo;
            else
                action = (a < k6deg) ? ::gamecore::kSlowLegMoveGo : ::gamecore::kSlowLegMoveStopTurn;
            s0Tmp->motScale = ::gamecore::calcNextMotRatio(
                turnAngle, s0Tmp->base.rootTurnScaleRatio,
                static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(s0Tmp->base.object.addr))),
                reinterpret_cast<int*>(ps2ptr<uint8_t>(s0Tmp->base.animationClass.addr)));
            return action;
        }
    }
    {
        const float d = s0Tmp->curMotionMagnitude + s0Tmp->stopMotionMagnitude;
        const uint32_t controlMode = ps2ptr<::manager::CharacterClass>(s0Tmp->base.characterClass.addr)->controlMode;
        if (controlMode == s1Slow->backCtrlMode) {
            s0Tmp->motScale = ::vu0::ps2_div(s0Tmp->goalDist, d);
            return action;
        }
        if (0.0f < s0Tmp->base.motionRotationLimit ||
            (s1Slow->hasWalkMotion2 != 0 && controlMode != s1Slow->turnCtrlMode &&
             k5deg < std::fabs(s0Tmp->curMotionAngle))) {
            s0Tmp->motScale = s1Slow->motScaleMin;
            return action;
        }
        s0Tmp->motScale = ::gamecore::calcNextMotRatio(
            -s0Tmp->goalAngle, s0Tmp->base.rootTurnScaleRatio,
            static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(s0Tmp->base.object.addr))),
            reinterpret_cast<int*>(ps2ptr<uint8_t>(s0Tmp->base.animationClass.addr)));
        return action;
    }
}

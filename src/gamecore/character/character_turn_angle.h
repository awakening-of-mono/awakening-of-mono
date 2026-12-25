#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cmath>
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../kernel/isys/xff_import_backend.h"  // importedRecordField (XFF import read)
#include "../../manager/character/character_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_mode_status_struct.h"

std::uint64_t check_estimated_collision(std::uint8_t* object, std::uint32_t flag, float estimateRadius,
                                        float estimateAngle);

inline void CharaCtrlDispatchMovementScript(std::uint8_t* tmpWorkBytes, std::uint32_t finalAttain);

inline void dispatchScriptCtrlStatus(std::uint8_t* tmpWorkBytes, std::uint32_t moveMode, float turnAngle);

namespace gamecore {

extern float adjustCurveAngleForCollision(uint8_t* obj, float angle, float baseMoveWork, float scale);
// calcNextMotRatio (GAMECORE 0x401ED078): f12, f13, a0, a1 -- the SECOND argument is a FLOAT
// (0x401e8398 `lwc1 f13,180(s0)` in the delay slot of the jal), not a uint32_t.  Reading the
// bit pattern as an integer and converting it made every call pass a garbage blend factor.
extern float calcNextMotRatio(float headingAngle, float turnScale, uint64_t charaObj, int* animClass);
extern bool SCRSetCharaRootTurnScaleRatio(float scale, void* obj);

// GAMECORE 0x401E8C70
inline uint32_t fastLegCtrlIsNearTarget(uint8_t* obj, uint32_t mode);

// Exact port of computeCharacterTurnAngle (RETAIL GAMECORE 0x40207110)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E7E48 -- character class and user path work offsets
// UPGRADED: mods -- computeCharacterTurnAngle is hookable
//   Transforms a body-to-target delta through a 4x4 rotation matrix to compute
//   a horizontal direction angle, then applies threshold-based state transitions
//   to update the character's turn rate.
inline void computeCharacterTurnAngle(uint32_t tmpWorkAddr, int32_t finalAttain, int32_t attainExec) {
    AOM_MOD_HOOK(computeCharacterTurnAngle, tmpWorkAddr, finalAttain, attainExec);
    using namespace vu0;

    int32_t fastAddr;
    ::gamecore::UserPathWork* pathWork;
    int32_t stopCtrlMode;
    bool isTurnMotion;
    int32_t charaAddr;
    int32_t notFastTurn;
    ::manager::CharacterClass* chara = nullptr;
    int32_t nearTarget;
    int32_t estimatedHit;
    int32_t* animClass;
    float travelTime;
    float stopDist;
    float targetDist;
    float turnDeadZone;
    float heading;
    float headingStep;
    uint32_t charaObj = 0;
    const char* key = "ScriptCtrlDef_SCRStop";

    ::gamecore::FastLegTmpWork* const tmp =
        ::kernel::ps2mem::ps2ptr<::gamecore::FastLegTmpWork>(static_cast<std::uint32_t>(tmpWorkAddr));
    fastAddr = reinterpret_cast<std::int32_t&>(tmp->fastLegCtrlWork.addr);
    ::gamecore::FastLegCtrlWork* const fast =
        ::kernel::ps2mem::ps2ptr<::gamecore::FastLegCtrlWork>(static_cast<std::uint32_t>(fastAddr));
    pathWork = ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(
        static_cast<std::uint32_t>(reinterpret_cast<std::int32_t&>(tmp->base.pathWork.addr)));

    alignas(16) uint8_t toTarget[16];
    alignas(16) uint8_t attainDirLocal[16];

    // === VU0 Block 1: body→target delta, mat4*vec4, XZ length + normalize ===
    {
        vec4f vf5 = load(reinterpret_cast<void*>(fast->lastPassagePos));
        // +0x134 is a 4-byte PS2 pointer field (`lw`): the 8-byte host read carried +0x138.
        vec4f vf6 = load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
            reinterpret_cast<const ::manager::LayoutClass*>(static_cast<std::uintptr_t>(tmp->base.layoutClass.addr))
                ->posPtr.addr)));
        vec4f toTargetWorld = vsub(vf5, vf6);
        store(toTarget, toTargetWorld);
        *reinterpret_cast<float*>(toTarget + 12) = 1.0f;

        vec4f vf8 = load(toTarget);
        vec4f vf14m = load(reinterpret_cast<void*>(tmp->base.invRotMatrix[0]));
        vec4f vf15m = load(reinterpret_cast<void*>(tmp->base.invRotMatrix[1]));
        vec4f vf16m = load(reinterpret_cast<void*>(tmp->base.invRotMatrix[2]));
        vec4f vf17m = load(reinterpret_cast<void*>(tmp->base.invRotMatrix[3]));
        vec4f vf10 = mat4_mul_vec4(vf14m, vf15m, vf16m, vf17m, vf8);
        store(toTarget, vf10);
        *reinterpret_cast<float*>(toTarget + 4) = 0.0f;

        vec4f vf7 = load(toTarget);
        vec4f vf7sq = vmul(vf7, vf7);
        float xzLenSq = ::vu0::ps2_fadd(::vu0::ps2_fadd(vf7sq.x, vf7sq.y), vf7sq.z);
        targetDist = ::vu0::vsqrt(xzLenSq);

        vf5 = load(toTarget);
        vec4f vf5sq = vmul(vf5, vf5);
        float xzLenSq2 = ::vu0::ps2_fadd(::vu0::ps2_fadd(vf5sq.x, vf5sq.y), vf5sq.z);
        float invLen = ::vu0::vrsqrt(1.0f, xzLenSq2);
        vf5 = vmove_xyz(vf5, vmulq(vf5, invLen));  // 0x401e7f24 vmulq.xyz
        store(toTarget, vf5);
    }

    // === Heading angle ===
    if ((finalAttain == 0) || (reinterpret_cast<std::int32_t&>(tmp->hasAttainDir) == 0) ||
        (attainExec != ::gamecore::kAttainExecInside)) {
        heading = ::kernel::iosGetATan2fExact(*reinterpret_cast<float*>(toTarget + 0),
                                              *reinterpret_cast<float*>(toTarget + 8));
    } else {
        heading = tmp->attainDirAngle;
    }

    if (reinterpret_cast<std::int32_t&>(fast->curveCollision) != 0) {
        heading = adjustCurveAngleForCollision(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(tmpWorkAddr)), heading,
                                               0x1.921fb2p+0f, 2.0f);  // 0x3FC90FD9 (pi/2), 0x40000000
    }

    // === headingStep = heading delta ratio; travelTime = distance threshold ===
    headingStep = (::vu0::ps2_div((heading - fast->prevSteerAngle), (gcGlobal()->animeDelta))) * tmp->base.deltaTime;

    if (fast->allowMaxSpeed < fast->speedAtMaxThreshold) {
        travelTime = fast->walkMotionSpeed;
    } else {
        travelTime = fast->runMotionSpeed;
    }
    travelTime = ::vu0::ps2_div(targetDist, (::vu0::ps2_div(travelTime, tmp->base.invMotionRate)));
    fast->prevSteerAngle = heading;

    // === Target ID check across bodyRef fields ===
    animClass = ::kernel::ps2mem::ps2ptr<int32_t>(tmp->base.animationClass.addr);
    const int32_t fastReloadAddr = reinterpret_cast<std::int32_t&>(tmp->fastLegCtrlWork.addr);
    ::gamecore::FastLegCtrlWork* const fastReload =
        ::kernel::ps2mem::ps2ptr<::gamecore::FastLegCtrlWork>(static_cast<std::uint32_t>(fastReloadAddr));
    const int32_t curMotion = *animClass;

    if (static_cast<int32_t>(fastReload->fastTurnMotionR) == curMotion) {
        isTurnMotion = true;
    } else if (static_cast<int32_t>(fastReload->fastTurnMotionL) == curMotion) {
        isTurnMotion = true;
    } else if (static_cast<int32_t>(fastReload->stopTurnMotion) == curMotion) {
        isTurnMotion = true;
    } else if (static_cast<int32_t>(fastReload->stopTurnMotionL) == curMotion) {
        isTurnMotion = true;
    } else if (static_cast<int32_t>(fastReload->runStopTurnMotion0) == curMotion) {
        isTurnMotion = true;
    } else {
        isTurnMotion = false;
        if (static_cast<int32_t>(fastReload->runStopTurnMotion1) == curMotion)
            isTurnMotion = true;
    }

    // =========================================================================
    // PATH B: ID matches — recompute heading via VU0 Block 2, set turn ratio
    // =========================================================================
    if (isTurnMotion) {
        float turnScale = fast->rootTurnScaleRatio;

        // .rodata 0x40233C60 holds 0xFFFFFFFF (the same cell at all five sites), -FLT_MAX to the PS2 FPU:
        // through flushIn c.eq.s matches the sentinel the stores below copy into +0x110.
        if (detail_vu0::flushIn(turnScale) == detail_vu0::flushIn(turnAngleUnsetSentinel())) {
            if (reinterpret_cast<std::int32_t&>(fast->stopMotion) == *animClass) {
                // VU0 Block 2: subObj+0xB0 → mat4*vec4 → normalize XZ → atan2
                {
                    vec4f vf8b = load(pathWork->attainDir);
                    vec4f r0 = load(reinterpret_cast<void*>(tmp->base.invRotMatrix[0]));
                    vec4f r1 = load(reinterpret_cast<void*>(tmp->base.invRotMatrix[1]));
                    vec4f r2 = load(reinterpret_cast<void*>(tmp->base.invRotMatrix[2]));
                    vec4f r3 = load(reinterpret_cast<void*>(tmp->base.invRotMatrix[3]));
                    vec4f attainDirRot = mat4_mul_vec4(r0, r1, r2, r3, vf8b);
                    store(attainDirLocal, attainDirRot);
                    *reinterpret_cast<float*>(attainDirLocal + 4) = 0.0f;

                    vec4f vf5b = load(attainDirLocal);
                    vec4f vf7sb = vmul(vf5b, vf5b);
                    float xzLen = ::vu0::ps2_fadd(::vu0::ps2_fadd(vf7sb.x, vf7sb.y), vf7sb.z);
                    float invLen = ::vu0::vrsqrt(1.0f, xzLen);
                    vf5b = vmove_xyz(vf5b, vmulq(vf5b, invLen));  // vmulq.xyz
                    store(attainDirLocal, vf5b);
                }
                heading = ::kernel::iosGetATan2fExact(*reinterpret_cast<float*>(attainDirLocal + 0),
                                                      *reinterpret_cast<float*>(attainDirLocal + 8));
                animClass = ::kernel::ps2mem::ps2ptr<int32_t>(tmp->base.animationClass.addr);
                charaObj = tmp->base.object.addr;
            } else {
                charaObj = tmp->base.object.addr;
            }
            turnScale = calcNextMotRatio(heading, tmp->base.rootTurnScaleRatio, charaObj, animClass);
            fast->rootTurnScaleRatio = turnScale;
        }
        SCRSetCharaRootTurnScaleRatio(
            turnScale, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(tmp->base.object.addr)));
        return;
    }

    // =========================================================================
    // PATH A: No ID match — full state machine logic
    // =========================================================================

    // sendCtrlStatus: the tail of every arm that picks a key.
    const auto sendCtrlStatus = [&]() {
        ::manager::CharaCtrlSetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(charaObj),
                                                ::kernel::xff_import::importedRecordField(
                                                    key, offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // 4020756C
    };

    turnDeadZone = 0.05235987f;

    if ((reinterpret_cast<std::int32_t&>(tmp->wantBack) != 0) &&
        (reinterpret_cast<std::int32_t&>(tmp->facingFlipped) != 0)) {
        charaObj = tmp->base.object.addr;
        key = "ScriptCtrlDef_SCRBack";  // 40207334
        sendCtrlStatus();
        return;
    }

    if (finalAttain == 0) {
        turnDeadZone = fast->fastTurnRate * 0.5f;
    }

    nearTarget = static_cast<int64_t>(
        ::gamecore::fastLegCtrlIsNearTarget(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(tmpWorkAddr)),
                                            static_cast<uint32_t>(finalAttain)));

    stopDist = (nearTarget == 0) ? fast->stopDistFar    // 401e80a4 (beql delay, taken path)
                                 : fast->stopDistNear;  // 401e80a8

    estimatedHit = static_cast<int64_t>(
        ::check_estimated_collision(reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(tmpWorkAddr)),
                                    static_cast<std::uint32_t>(finalAttain), stopDist * 1.3f, fast->stopEstimateAngle));

    // Every arm ends on the same notFastTurn load (readNotFastTurn); only the stop-mode dispatch leaves early.
    if (::vu0::ps2_div(std::fabs(heading), fast->fastTurnRate) < travelTime &&
        (finalAttain == 0 || pathWork->attainRange[5] < targetDist)) {
        charaAddr = reinterpret_cast<std::int32_t&>(tmp->base.characterClass.addr);
        chara = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charaAddr));
        // checkStopMode
        if (static_cast<int32_t>(chara->controlMode) == reinterpret_cast<std::int32_t&>(fast->base.stopCtrlMode) &&
            estimatedHit == 0) {
            ::CharaCtrlDispatchMovementScript(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(tmpWorkAddr)),
                static_cast<uint32_t>(finalAttain));
            return;
        }
    }
    notFastTurn = reinterpret_cast<std::int32_t&>(fast->notFastTurn);

    if (notFastTurn == 0) {
        if (fast->fastTurnAngle < heading) {
            fast->rootTurnScaleRatio = turnAngleUnsetSentinel();
            charaObj = tmp->base.object.addr;
            key = "ScriptCtrlDef_SCRFastR";  // 40207418
            sendCtrlStatus();
            return;
        }
        if (heading < -fast->fastTurnAngle) {
            fast->rootTurnScaleRatio = turnAngleUnsetSentinel();
            charaObj = tmp->base.object.addr;
            key = "ScriptCtrlDef_SCRFastL";  // 40207440
            sendCtrlStatus();
            return;
        }
        charaAddr = reinterpret_cast<std::int32_t&>(tmp->base.characterClass.addr);
        chara = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charaAddr));
    } else {
        charaAddr = reinterpret_cast<std::int32_t&>(tmp->base.characterClass.addr);
        chara = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charaAddr));
    }

    stopCtrlMode = reinterpret_cast<std::int32_t&>(fast->base.stopCtrlMode);

    if (static_cast<int32_t>(chara->controlMode) == stopCtrlMode) {
        if ((turnDeadZone < heading) && (heading < fast->stopTurnAngle)) {
            fast->rootTurnScaleRatio = turnAngleUnsetSentinel();
            charaObj = tmp->base.object.addr;
            key = "ScriptCtrlDef_SCRStopR";  // 40207488
            sendCtrlStatus();
            return;
        }
        if ((static_cast<int32_t>(chara->controlMode) == stopCtrlMode) &&
            (heading < -turnDeadZone && (-fast->stopTurnAngle < heading))) {
            fast->rootTurnScaleRatio = turnAngleUnsetSentinel();
            charaObj = tmp->base.object.addr;
            key = "ScriptCtrlDef_SCRStopL";  // 402074C8
            sendCtrlStatus();
            return;
        }
    }

    if ((heading <= turnDeadZone) || (heading + headingStep < -turnDeadZone)) {
        if ((-turnDeadZone <= heading) || (turnDeadZone < heading + headingStep)) {
            if (finalAttain == 0) {
                if ((static_cast<int32_t>(chara->controlMode) != stopCtrlMode) &&
                    (static_cast<int32_t>(chara->controlMode) != reinterpret_cast<std::int32_t&>(fast->turnCtrlMode))) {
                    return;
                }
                ::CharaCtrlDispatchMovementScript(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(tmpWorkAddr)), 0u);
                return;
            }
            if ((pathWork->attainMode != 0) || (attainExec != ::gamecore::kAttainExecInside)) {
                ::dispatchScriptCtrlStatus(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(tmpWorkAddr)),
                                           static_cast<uint32_t>(attainExec), heading);
                return;
            }
            charaObj = tmp->base.object.addr;
        } else {
            charaObj = tmp->base.object.addr;
            key = "ScriptCtrlDef_SCRGoL";  // 4020752C
        }
    } else {
        charaObj = tmp->base.object.addr;
        key = "ScriptCtrlDef_SCRGoR";  // 402074FC
    }

    sendCtrlStatus();
}

}  // namespace gamecore

#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/isys/xff_import_backend.h"  // importedRecordField
#include "ai_util/animal_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace kernel {
inline std::int32_t isysGetThisSubThread();
}  // namespace kernel
namespace manager {
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj,
                                                int bitIndex);  // character/chara_ctrl_outside_script_ctrl_status.h
}  // namespace manager

inline void updateAIDirectionVelocity(::gamecore::KiteWork* kite, ::gamecore::SmallAnimalAIParam* fromParam,
                                      ::gamecore::SmallAnimalAIParam* toParam, std::uint8_t* flightParams,
                                      std::uint8_t* gainParamsSrc);
// ⚠ UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, so
//   `f(float, uint8_t*)` and `f(uint8_t*, float)` compile to byte-identical PS2 code and no
//   disassembly can separate them.  CHOICE: float first -- the tie-breaker is that this is the
//   existing definition's spelling and the spelling both other in-tree call sites use
//   (ai/steering_params_and_pair_search.h).  The choice
//   DOES change generated code on the x64 host, so every call site must agree with it.
inline float computeKiteSteeringDirection(float ratioLimit, ::gamecore::KiteWork* kiteWork);
inline void buildSteeringParams(std::uintptr_t kiteWorkAddr);

namespace gamecore {

inline void updateAIVelocityRotationAlt(::gamecore::KiteWork* kite, void* pointAIParam);
inline void updateAIVelocityRotation(::gamecore::KiteWork* kite, void* pointAIParam);
inline void aiVelocityRotationUpdateV2(::gamecore::KiteWork* kite, void* pointAIParam);
inline void aiMovementStateUpdate(int kiteWorkAddr);
inline void SCRSetCharaMotionPlaySpeedRatioDirect(void* obj, float speedRatio);

}  // namespace gamecore

inline void updateAITurnAndVelocity(::gamecore::KiteWork* kite, ::gamecore::SmallAnimalAIParam* aiParam);
inline void updateAISplinePositionVelocity(::gamecore::KiteWork* kite);

namespace gamecore {}

namespace gamecore {

/// Exact port of smallKiteScriptCtrlDispatch (RETAIL GAMECORE 0x401A7570)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401972E8 -- 21 states on +0x26C, controls 21..27, retail kite work, landing-hit state 19
// UPGRADED: mods -- smallKiteScriptCtrlDispatch is hookable
// Jump tables 0x40232360 (by state) and 0x402323C0 (by control - 21).
inline void smallKiteScriptCtrlDispatch(std::uint8_t* work) {
    AOM_MOD_HOOK(smallKiteScriptCtrlDispatch, work);
    ::gamecore::KiteWork* const workObj = reinterpret_cast<::gamecore::KiteWork*>(work);
    const std::int32_t subThread = ::kernel::isysGetThisSubThread();
    void* const subThreadObj =
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(subThread)));
    auto record = [workObj]() { return workObj->editWorkInitData.get(); };
    constexpr float kDegToRad = 0.0174532924f;  // 0x3C8EFA35

    const std::int32_t state = workObj->moveRequest;

    // The nine-float argument block the binary builds at sp+0x00..sp+0x20 and passes as a3.
    // Slots 5 and 6 are never written here and never read by the callee.
    float params[9];
    ::gamecore::KiteEditWorkInitData* rec;
    std::int32_t ctrl;
    std::int32_t* const out = &workObj->ctrlRequest;

    if (static_cast<std::uint32_t>(state) < 21u) {
        switch (state) {
        case kKiteMoveStand:
            *out = (workObj->request != kKiteMoveTakeoff) ? kKiteRequestStop : kKiteRequestJump;
            break;

        case kKiteMoveTakeoff: {
            const std::int32_t flag = workObj->playerParented;
            params[3] = 2.0f;
            workObj->randomSpeedRatio = 1.0f;
            params[0] = 0.0f;
            params[1] = 1.0f;
            params[2] = 1.0f;
            params[4] = 0.0f;
            if (flag != 0) {
                rec = record();
                params[7] = rec->pParentForceScale;
            } else {
                params[7] = 1.0f;
                rec = record();
            }
            params[8] = 0.0f;
            ::updateAIDirectionVelocity(workObj, &workObj->goalAIParam, &workObj->goalLineAIParam,
                                        reinterpret_cast<std::uint8_t*>(params),
                                        reinterpret_cast<std::uint8_t*>(rec->takeoffForce));
            workObj->motionSpeedRatio = 1.0f;
            *out = kKiteRequestFlapWing;
            break;
        }

        case kKiteMoveFly: {
            if (workObj->mode == ::gamecore::kKiteModeCircle) {
                ::gamecore::updateAIVelocityRotation(workObj,
                                                     reinterpret_cast<std::uint8_t*>(&workObj->curPointAIParam));
            } else if (workObj->hasPathPoint == 0) {
                ::gamecore::updateAIVelocityRotation(workObj,
                                                     reinterpret_cast<std::uint8_t*>(&workObj->curPointAIParam));
            } else {
                ::buildSteeringParams(reinterpret_cast<std::uintptr_t>(work));
            }
            ctrl = workObj->request;
            *out = (ctrl == kKiteMoveDive || ctrl == kKiteMoveSurf || ctrl == kKiteMoveLandApproach) ? kKiteRequestGlide
                                                                                                     : kKiteRequestFly;
            break;
        }

        case kKiteMoveDive: {
            if (workObj->mode == ::gamecore::kKiteModeCircle) {
                ::gamecore::updateAIVelocityRotation(workObj,
                                                     reinterpret_cast<std::uint8_t*>(&workObj->curPointAIParam));
            } else if (workObj->hasPathPoint == 0) {
                ::gamecore::aiVelocityRotationUpdateV2(workObj,
                                                       reinterpret_cast<std::uint8_t*>(&workObj->curPointAIParam));
            } else {
                workObj->randomSpeedRatio = 1.0f;
                ::gamecore::KiteEditWorkInitData* const rec0 = record();
                params[1] = rec0->divePitchScale;
                const float dir = ::computeKiteSteeringDirection(rec0->diveGroupForceMax, workObj);
                params[2] = workObj->randomSpeedRatio + dir;
                params[3] = 0.5f;
                rec = record();
                const std::int32_t flag = workObj->playerParented;
                params[4] = rec->diveMotPitchScale;
                if (flag != 0) {
                    params[0] = rec->pParentDiveYThetaOfs * kDegToRad;
                    params[7] = rec->pParentForceScale;
                    params[8] = rec->pParentAddMotRatio;
                } else {
                    params[0] = rec->diveYThetaOfs * kDegToRad;
                    params[7] = 1.0f;
                    params[8] = 0.0f;
                }
                ::updateAIDirectionVelocity(workObj, &workObj->goalAIParam, &workObj->goalLineAIParam,
                                            reinterpret_cast<std::uint8_t*>(params),
                                            reinterpret_cast<std::uint8_t*>(rec->diveForce));
            }
            *out = (workObj->request == kKiteMoveFly) ? kKiteRequestFly : kKiteRequestGlide;
            break;
        }

        case kKiteMoveSurf:
            ::gamecore::updateAIVelocityRotationAlt(workObj,
                                                    reinterpret_cast<std::uint8_t*>(&workObj->curPointAIParam));
            *out = (workObj->request == kKiteMoveFly) ? kKiteRequestFly : kKiteRequestGlide;
            break;

        case kKiteMoveFlyToPoint: {
            workObj->randomSpeedRatio = 1.0f;
            params[1] = 1.0f;
            ::gamecore::KiteEditWorkInitData* const rec0 = record();
            const float dir = ::computeKiteSteeringDirection(rec0->diveGroupForceMax, workObj);
            params[2] = workObj->randomSpeedRatio + dir;
            params[3] = 2.0f;
            rec = record();
            const std::int32_t flag = workObj->playerParented;
            params[4] = rec->flyMotPitchScale;
            if (flag != 0) {
                params[0] = rec->pParentFlyYThetaOfs * kDegToRad;
                params[7] = rec->pParentForceScale;
                params[8] = rec->pParentAddMotRatio;
            } else {
                params[7] = 1.0f;
                params[0] = 0.0f;
                params[8] = 0.0f;
            }
            ::updateAIDirectionVelocity(workObj, &workObj->goalAIParam, &workObj->goalLineAIParam,
                                        reinterpret_cast<std::uint8_t*>(params),
                                        reinterpret_cast<std::uint8_t*>(rec->flyForce));
            if (workObj->request == kKiteMoveFly)
                *out = kKiteRequestFly;
            break;
        }

        case kKiteMoveLandApproach: {
            ::updateAITurnAndVelocity(workObj, &workObj->aiParamB0);
            ctrl = workObj->request;
            // Unreachable: nothing writes 10 to request (retail or preview), and no kite table has an arm for 10.
            if (ctrl == 10) {
                *out = kKiteRequestGlide;
            } else if (ctrl == kKiteMoveFly) {
                *out = kKiteRequestFly;
            } else if (ctrl == kKiteMoveLand) {
                *out = kKiteRequestStop;
            } else if (ctrl == kKiteMovePerch) {
                *out = kKiteRequestGlide;
            } else if (ctrl == kKiteMoveLandAbort) {
                *out = kKiteRequestFly;
            } else {
                // Two different comparisons feed one `bc1tl`.
                const float v = workObj->turnRate;
                const bool outside = (v < 0.0f) ? (v < -0.5f) : (0.5f < v);
                *out = outside ? kKiteRequestFly : kKiteRequestGlide;
            }
            break;
        }

        case kKiteMoveLandAbort:
            ::buildSteeringParams(reinterpret_cast<std::uintptr_t>(work));
            ctrl = workObj->request;
            if (ctrl == kKiteMoveLandApproach)
                *out = kKiteRequestGlide;
            else if (ctrl == kKiteMoveLand)
                *out = kKiteRequestStop;
            else
                *out = kKiteRequestFly;
            break;

        case kKiteMoveLand:
            // The `addiu a1,s0,176` in the jal's delay slot is scheduler fill: 0x401A3F88 takes only a0.
            ::updateAISplinePositionVelocity(workObj);
            *out = (workObj->request != kKiteMoveStand) ? kKiteRequestStop : kKiteRequestNone;
            break;

        case kKiteMovePerch:
            // Same delay-slot fill as case 14; both arms of the +0x27C == 16 test store 25.
            ::gamecore::aiMovementStateUpdate(
                static_cast<int>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(work))));
            *out = kKiteRequestGlide;
            break;

        case kKiteMoveLeave: {
            const std::int32_t flag = workObj->playerParented;
            params[3] = 2.0f;
            workObj->randomSpeedRatio = 1.0f;
            params[1] = 1.0f;
            params[2] = 1.0f;
            params[4] = 1.0f;
            if (flag != 0) {
                params[0] = 0.0f;
                rec = record();
                params[7] = rec->pParentForceScale;
                params[8] = rec->pParentAddMotRatio;
            } else {
                params[7] = 1.0f;
                std::uint32_t bits = 0x3E32B8C2u;
                std::memcpy(&params[0], &bits, 4);
                params[8] = 0.0f;
                rec = record();
            }
            ::updateAIDirectionVelocity(workObj, &workObj->goalAIParam, &workObj->goalLineAIParam,
                                        reinterpret_cast<std::uint8_t*>(params),
                                        reinterpret_cast<std::uint8_t*>(rec->flyForce));
            *out = kKiteRequestFly;
            break;
        }

        case kKiteMoveDeath:
            ::gamecore::SCRSetCharaMotionPlaySpeedRatioDirect(subThreadObj, 1.0f);
            *out = kKiteRequestDeath;
            break;

        case kKiteMoveDeathLandHit:
            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                reinterpret_cast<std::uint8_t*>(
                    static_cast<std::uintptr_t>(static_cast<std::uint32_t>(workObj->playerObj))),
                static_cast<int>(::kernel::xff_import::importedRecordField(
                    "ScriptCtrlDef_SCRPlayerAnimalLandHit", offsetof(::gamecore::ScriptCtrlDef, statusBit))));
            ::gamecore::SCRSetCharaMotionPlaySpeedRatioDirect(subThreadObj, 1.0f);
            *out = kKiteRequestDeath;
            break;

        case kKiteMoveHold:
            if (workObj->request == kKiteMoveFly)
                *out = kKiteRequestFly;
            break;

        default:
            break;
        }
    }

    // The frame counter, then the second dispatch. `slti` and `blezl` are signed.
    const std::int32_t counter = workObj->damageFrames;
    if (counter >= 2)
        *out = kKiteRequestDeath;
    if (counter > 0)
        workObj->damageFrames = counter + 1;
    const std::uint32_t idx = static_cast<std::uint32_t>(*out - kKiteRequestNone);
    if (idx >= 7u)
        return;

    // Each arm reads a runtime-linked ScriptCtrlDef_* import and passes the record's +4 word.
    const char* def;
    switch (idx) {
    case kKiteRequestNone - kKiteRequestNone:
        return;
    case kKiteRequestJump - kKiteRequestNone:
        def = "ScriptCtrlDef_SCRJump";
        break;
    case kKiteRequestFlapWing - kKiteRequestNone:
        def = "ScriptCtrlDef_SCRFlapWing";
        break;
    case kKiteRequestFly - kKiteRequestNone:
        def = "ScriptCtrlDef_SCRFly";
        break;
    case kKiteRequestGlide - kKiteRequestNone:
        def = "ScriptCtrlDef_SCRGlide";
        break;
    case kKiteRequestStop - kKiteRequestNone:
        def = "ScriptCtrlDef_SCRStop";
        break;
    default:
        def = "ScriptCtrlDef_SCRDeath";
        break;
    }
    ::manager::CharaCtrlSetScriptCtrlStatus(
        subThreadObj, ::kernel::xff_import::importedRecordField(def, offsetof(::gamecore::ScriptCtrlDef, statusBit)));
}

}  // namespace gamecore

#pragma once
#include "entity_judge_decls.h"
#include "kite_path_state_gate.h"            // gamecore::checkStateFieldConditions / checkNestedLinkRecordMatch
#include "entity_judge_state_exit.h"         // gamecore::driveEntityJudgeState5Exit / driveEntityJudgeState0Exit
#include "ik_positioning_with_quaternion.h"  // ::computeIKPositioningWithQuaternion
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"

/// Exact port of driveEntityStateMachine (RETAIL GAMECORE 0x401A1508)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40191F98 -- 21 states on +0x268, request at +0x27C; retail judges and the mode-7 arms
// UPGRADED: mods -- driveEntityStateMachine is hookable
// Jump table 0x40232110, indexed by the state.
inline void driveEntityStateMachine(uint8_t* entity) {
    AOM_MOD_HOOK(driveEntityStateMachine, entity);
    ::gamecore::KiteWork* const entityObj = reinterpret_cast<::gamecore::KiteWork*>(entity);
    using namespace vu0;
    auto request = [&](std::int32_t v) { entityObj->request = v; };
    // The six ground modes; mode 7 has a sub-state at +0x7E0.
    auto groundMode = [](std::int32_t m) {
        return m == ::gamecore::kKiteModeLand2 || m == ::gamecore::kKiteModeLand4 || m == ::gamecore::kKiteModeLand6 ||
               m == ::gamecore::kKiteModeSpline3 || m == ::gamecore::kKiteModeSpline5 || m == ::gamecore::kKiteModeRest;
    };
    // Mode 7, sub-state 2, within 5 units of the point +0x830 (squared distance <= 25).
    auto nearPoint830 = [&](std::int32_t mode) {
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
        if (mode != ::gamecore::kKiteModeNearPlayer || entityObj->subState != ::gamecore::kKiteNearOnFoot)
            return false;
        const vec4f pos = load(::kernel::ps2mem::ps2ptr<uint8_t>(layout->posPtr.addr));
        const vec4f d = vsub(load(entityObj->approachGoalPos), pos);
        const vec4f dd = vmul(d, d);
        const float distSq = vaddbc_z(vaddbc_y(dd, dd), dd).x;
        return !(25.0f < distSq);
    };

    ::kernel::isysGetThisSubThread();

    const std::uint32_t state = static_cast<std::uint32_t>(entityObj->moveState);
    if (state >= 21u)
        return;

    switch (state) {
    case ::gamecore::kKiteMoveStand:
        if (entityObj->surprised == 0)
            entityObj->surprised = ::gamecore::Kite_JudgeSurprised(reinterpret_cast<std::uintptr_t>(entity));
        if (::gamecore::driveEntityJudgeState0Exit(entityObj) != 0)
            request(::gamecore::kKiteMoveTakeoff);
        return;

    case ::gamecore::kKiteMoveTakeoff:
    case ::gamecore::kKiteMoveLandAbort:
    case ::gamecore::kKiteMoveLeave:
        request(::gamecore::kKiteMoveFly);
        return;

    case ::gamecore::kKiteMoveFly: {
        const std::int32_t mode = entityObj->mode;
        if (groundMode(mode)) {
            request(::gamecore::kKiteMoveLandApproach);
            return;
        }
        if (mode == ::gamecore::kKiteModeNearPlayer && entityObj->subState == ::gamecore::kKiteNearCircle) {
            request(::gamecore::kKiteMoveSurf);
            return;
        }
        if (nearPoint830(mode)) {
            request(::gamecore::kKiteMoveFlyToPoint);
            return;
        }
        if (::gamecore::checkStateFieldConditions(entityObj) != 0) {
            request(::gamecore::kKiteMoveDive);
            return;
        }
        if (entityObj->mode != ::gamecore::kKiteModeCircle)
            return;
        if (5.0f < entityObj->moveStateTime)
            request(::gamecore::kKiteMoveSurf);
        return;
    }

    case ::gamecore::kKiteMoveDive: {
        if (entityObj->playerParented != 0) {
            request(::gamecore::kKiteMoveFly);
            return;
        }
        const std::int32_t mode = entityObj->mode;
        if (groundMode(mode)) {
            request(::gamecore::kKiteMoveLandApproach);
            return;
        }
        if (mode == ::gamecore::kKiteModeNearPlayer && entityObj->subState == ::gamecore::kKiteNearCircle) {
            request(::gamecore::kKiteMoveSurf);
            return;
        }
        if (nearPoint830(mode)) {
            request(::gamecore::kKiteMoveFlyToPoint);
            return;
        }
        if (::gamecore::driveEntityJudgeState5Exit(entityObj) != 0) {
            request(::gamecore::kKiteMoveFly);
            return;
        }
        if (entityObj->mode != ::gamecore::kKiteModeCircle)
            return;
        if (entityObj->modeTimer < 5.0f)
            request(::gamecore::kKiteMoveSurf);
        return;
    }

    case ::gamecore::kKiteMoveFlyToPoint:
        if (entityObj->mode == ::gamecore::kKiteModeNearPlayer)
            request(::gamecore::kKiteMoveFly);
        return;

    case ::gamecore::kKiteMoveSurf: {
        if (entityObj->animal.type == ::gamecore::kAnimalKiteSpecial) {
            const bool leave = (entityObj->mode == ::gamecore::kKiteModeNearPlayer)
                                   ? (entityObj->subState != ::gamecore::kKiteNearCircle)
                                   : true;
            if (leave)
                request(::gamecore::kKiteMoveDive);
            return;
        }
        if (entityObj->mode != ::gamecore::kKiteModeCircle) {
            request(::gamecore::kKiteMoveFly);
            return;
        }
        if (::gamecore::driveEntityJudgeState5Exit(entityObj) != 0) {
            request(::gamecore::kKiteMoveFly);
            return;
        }
        if (::gamecore::checkStateFieldConditions(entityObj) == 0)
            return;
        if (entityObj->mode != ::gamecore::kKiteModeCircle) {
            request(::gamecore::kKiteMoveDive);
            return;
        }
        if (5.0f < entityObj->modeTimer)
            request(::gamecore::kKiteMoveDive);
        return;
    }

    case ::gamecore::kKiteMoveLandApproach: {
        const std::int32_t mode = entityObj->mode;
        if (!groundMode(mode)) {
            request(::gamecore::kKiteMoveLandAbort);
            return;
        }
        uint8_t* const aiParam = reinterpret_cast<std::uint8_t*>(&entityObj->aiParamB0);
        const float height = entityObj->aiParamB0.dist;
        bool climb = false;
        if (!(15.0f < height) && (mode == ::gamecore::kKiteModeLand2 || mode == ::gamecore::kKiteModeLand4 ||
                                  mode == ::gamecore::kKiteModeLand6 || mode == ::gamecore::kKiteModeRest)) {
            if (10.0f < entityObj->moveStateTime) {
                climb = true;
            } else {
                const float reach = ::computeIKPositioningWithQuaternion(
                    entityObj, aiParam, reinterpret_cast<uint8_t*>(&entityObj->splineAccelA[0]));
                climb = !(entityObj->landMotionTime < reach);
            }
        }
        if (climb) {
            request(::gamecore::kKiteMoveLand);
            return;
        }
        bool fit;
        const std::int32_t mode2 = entityObj->mode;
        if (mode2 == ::gamecore::kKiteModeNearPlayer)
            fit = height < 10.0f;
        else if (mode2 == ::gamecore::kKiteModeSpline3 || mode2 == ::gamecore::kKiteModeSpline5)
            fit = !(15.0f < entityObj->aiParamB0.dist);
        else
            fit = false;
        if (fit)
            request(::gamecore::kKiteMovePerch);
        return;
    }

    case ::gamecore::kKiteMoveLand:
        if (entityObj->splineDuration <= entityObj->moveStateTime)
            request(::gamecore::kKiteMoveStand);
        return;

    case ::gamecore::kKiteMovePerch: {
        const std::int32_t mode = entityObj->mode;
        const bool subState3Done = mode == ::gamecore::kKiteModeNearPlayer &&
                                   entityObj->moveRequest == ::gamecore::kKiteMovePerch &&
                                   entityObj->subState == ::gamecore::kKiteNearLeave;
        const bool leave =
            subState3Done || !(mode == ::gamecore::kKiteModeSpline3 || mode == ::gamecore::kKiteModeSpline5);
        if (leave)
            request(::gamecore::kKiteMoveLeave);
        return;
    }

    case ::gamecore::kKiteMoveDeath:
        if (::gamecore::checkNestedLinkRecordMatch())
            request(::gamecore::kKiteMoveDeathLandHit);
        return;

    case ::gamecore::kKiteMoveHold:
        if (entityObj->moveStateDuration < entityObj->moveStateTime || entityObj->playerParented != 0)
            request(::gamecore::kKiteMoveFly);
        return;

    default:
        return;
    }
}

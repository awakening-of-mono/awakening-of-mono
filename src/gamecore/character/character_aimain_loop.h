#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"  // importedRecordField
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"
#include "../script/scr_mode_status_struct.h"

inline void updateSmallAnimalRecord(std::uint8_t* record);       // 0x4018E5E0
inline void evaluatePlayerAIState(::gamecore::BatWork* entity);  // 0x4018CE40
inline void applyQuatRotationLerp(::gamecore::BatWork* obj);     // 0x4018D798
inline void updatePlayerRotationWithQuaternion(::gamecore::BatWork* playerState,
                                               const ::gamecore::SmallAnimalAIParam* params);  // 0x4018D8C0

namespace manager {}

namespace gamecore {

inline void mapActionToStateField(std::uintptr_t bat);              // 0x4018D080
inline void AI_UpdateWanderScatterState(::gamecore::BatWork* bat);  // 0x4018D368
inline void SmallBat_UpdateLeader(std::uintptr_t work);             // wildlife/small_bat.h

// Exact port of characterAIMainLoop (RETAIL GAMECORE 0x4019CB50)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018EAC8 -- 0x5A0 bat work: path work by pointer, leader succession, fall-out park, collision flag per state
// UPGRADED: mods -- characterAIMainLoop is hookable
// The bat frame loop. It never returns: the binary has no `jr ra`.
inline void characterAIMainLoop(std::uint8_t* work) {
    AOM_MOD_HOOK(characterAIMainLoop, work);
    ::gamecore::BatWork* const workObj = reinterpret_cast<::gamecore::BatWork*>(work);
    using namespace vu0;
    const float* const frameDelta = &gcGlobal()->animeDelta;

    const std::int32_t self = ::kernel::isysGetThisSubThread();
    void* const selfp = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(self)));
    std::uint8_t* const kitePathWork = reinterpret_cast<std::uint8_t*>(&workObj->kitePathWork);
    alignas(16) float velStep[4];  // sp+0x10

    for (;;) {
        while (1.0f <= *frameDelta)
            ::nico::scrRunM(1);
        for (;;) {
            const uint64_t obj = ::gamecore::SCRGetFirstObj(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
            workObj->playerObj = static_cast<std::int32_t>(obj);
            if (obj != 0)
                break;
            scrRun();
        }
        {
            ::manager::LayoutClass* const layout =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
            const float* const pos = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(layout->posPtr.addr));
            if (pos[1] < -1000.0f) {  // 0xC47A0000
                ::manager::SetLayoutObjAccessSwitch(self, 0);
                for (;;)
                    ::nico::scrRunM(1);
            }
        }

        const std::int32_t obj = ::kernel::isysGetThisSubThread();
        ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));
        ::gamecore::SCRCharaTurnDirectInput(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))), 0.0f);
        ::gamecore::Kite_ResetEventFrameCheck(&workObj->eventCheck);

        const bool onPath = workObj->mode == ::gamecore::kBatModeSelectNext ||
                            workObj->curPathPoint.pointIdx == workObj->pendingPathPoint.pointIdx;
        std::uint8_t* const userPathWork = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(
            static_cast<std::uint32_t>(static_cast<std::int32_t>(workObj->userPathWork.addr))));
        if (workObj->isLeader != 0 && onPath)
            AI_UpdateLeaderPathWork(userPathWork, kitePathWork);
        else if (userPathWork != nullptr)
            setDataHeaderFromAreaIdx(userPathWork);
        if (workObj->isLeader == 0 && (workObj->mode == ::gamecore::kBatModeSelectNext ||
                                       workObj->curPathPoint.pointIdx == workObj->pendingPathPoint.pointIdx))
            AI_UpdateChildPathWork(kitePathWork);

        SmallBat_UpdateLeader(reinterpret_cast<std::uintptr_t>(work));
        ::updateSmallAnimalRecord(work);
        ::evaluatePlayerAIState(workObj);
        ::gamecore::mapActionToStateField(reinterpret_cast<std::uintptr_t>(work));
        ::gamecore::AI_UpdateWanderScatterState(workObj);  // a1 = 0; the body reads only a0

        {
            const std::int32_t cur = ::kernel::isysGetThisSubThread();
            const std::int32_t state = workObj->state;
            bool flag;
            if (state == ::gamecore::kBatStateLand || state == ::gamecore::kBatStateDamage) {
                flag = true;
            } else {
                const std::int32_t mode = workObj->mode;
                if (static_cast<std::uint32_t>(mode - ::gamecore::kBatModeRest) < 3u)
                    flag = state != ::gamecore::kBatStateRest;
                else if (mode != ::gamecore::kBatModeAttack)
                    flag = false;
                else
                    flag = workObj->playerNearPoint != 0;
            }
            ::manager::setCharacterObjCollisionProcFlag(
                reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(cur))), flag);
        }

        // Jump table 0x40232090 on +0x19C; each arm may set the request at +0x1B4.
        const float* const init = ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(static_cast<std::int32_t>(workObj->editWorkInitData.addr)));
        switch (static_cast<std::uint32_t>(workObj->state)) {
        case ::gamecore::kBatStateRest:
            if (workObj->request == ::gamecore::kBatStateDrop)
                workObj->ctrlRequest = kBatRequestFly;
            break;
        case ::gamecore::kBatStateDrop:
            ::gamecore::AI_UpdateVelocity(workObj->targetVelocity[0], init[4], &workObj->velocity[0]);
            ::gamecore::AI_UpdateVelocity(workObj->targetVelocity[1], init[4], &workObj->velocity[1]);
            ::gamecore::AI_UpdateVelocity(workObj->targetVelocity[2], init[4], &workObj->velocity[2]);
            if (workObj->request == ::gamecore::kBatStateTurnUp)
                workObj->ctrlRequest = kBatRequestFly;
            break;
        case ::gamecore::kBatStateTurnUp:
            ::applyQuatRotationLerp(workObj);
            if (workObj->request == ::gamecore::kBatStateFly)
                workObj->ctrlRequest = kBatRequestFly;
            break;
        case ::gamecore::kBatStateFly:
            ::updatePlayerRotationWithQuaternion(workObj, &workObj->aiParamA0);
            if (workObj->request == ::gamecore::kBatStateLand)
                workObj->ctrlRequest = kBatRequestFly;
            break;
        case ::gamecore::kBatStateLand:
            if (workObj->stateTime <= workObj->stateDuration) {
                ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
                const float vel =
                    ::gamecore::AI_GetVelocity2(workObj->turnAccelA, workObj->turnAccelB, 0.0f, workObj->stateTime);
                const float turn = ::vu0::ps2_div(::vu0::ps2_fmul(::vu0::ps2_fmul(vel, *frameDelta), 32768.0f),
                                                  3.1415925f);  // 0x47000000, 0x40490FDA
                alignas(16) float rot[4];                       // sp+0x00
                ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                    rot, static_cast<std::int16_t>(::vu0::ps2_cvt_w_s(turn)), &workObj->turnAxis[0]);
                float* const quat = ::kernel::ps2mem::ps2ptr<float>(layout->quatPtr.addr);
                store(quat, quat_mul(load(quat), load(rot)));
            }
            reinterpret_cast<std::int32_t&>(workObj->turnRate) = 0;
            store(workObj->velocity, load(::ZeroVector));
            if (workObj->request == ::gamecore::kBatStateRest)
                workObj->ctrlRequest = kBatRequestStop;
            break;
        case ::gamecore::kBatStateDamage:
            workObj->ctrlRequest = kBatRequestDeath;
            break;
        case ::gamecore::kBatStateDead:
            workObj->ctrlRequest = kBatRequestNone;
            break;
        default:
            break;
        }

        switch (workObj->ctrlRequest) {
        case kBatRequestFly:
            ::manager::CharaCtrlSetScriptCtrlStatus(
                selfp, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRFly",
                                                                 offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            break;
        case kBatRequestStop:
            ::manager::CharaCtrlSetScriptCtrlStatus(
                selfp, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStop",
                                                                 offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            break;
        case kBatRequestDeath:
            ::manager::CharaCtrlSetScriptCtrlStatus(
                selfp, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRDeath",
                                                                 offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            break;
        default:
            break;
        }

        if (workObj->state < 5) {
            ::manager::LayoutClass* const layout =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
            ::manager::CharacterClass* const chara =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
            store(velStep, vmulbc_x(load(workObj->velocity), vec4f{*frameDelta, 0.0f, 0.0f, 0.0f}));
            const vec4f turned = quat_matrix_mul(
                load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->quatPtr.addr))),
                load(chara->motionBasicVelocity));  // sp+0x20
            store(velStep, vadd_xyz(load(velStep), turned));
            float* const pos = reinterpret_cast<float*>(static_cast<std::uintptr_t>(layout->posPtr.addr));
            store(pos, vadd_xyz(load(pos), load(velStep)));
        }

        {
            const std::int32_t cur = ::kernel::isysGetThisSubThread();
            ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur))));
            ::gamecore::AI_OptFloatFrameSample(cur, reinterpret_cast<std::uint8_t*>(&workObj->optimize));
            std::uint8_t* const curp =
                reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(cur)));
            if (workObj->state == ::gamecore::kBatStateDamage) {
                ::manager::setCharacterObjCollisionProcFlag(curp, 1);
                cc->isFar = 0;
            } else {
                ::manager::setCharacterObjCollisionProcFlag(curp, 0);
                cc->isFar = 1;
            }
        }
        workObj->prevMode = workObj->mode;
        workObj->prevState = workObj->state;
        workObj->prevRequest = workObj->request;
        workObj->prevControlMode = workObj->controlMode;
        workObj->stateTime = workObj->stateTime + *frameDelta;
        workObj->modeTimer = workObj->modeTimer + *frameDelta;
        workObj->wanderRerollTimer = workObj->wanderRerollTimer + *frameDelta;
        workObj->wanderTargetTime = workObj->wanderTargetTime + *frameDelta;
        ::kernel::isysGetThisSubThread();
        ::nico::scrRunM(1);
    }
}

}  // namespace gamecore

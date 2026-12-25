#pragma once
#include <cstdint>
#include <cstring>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"

namespace kernel {
inline std::int32_t isysGetThisSubThread();
}  // namespace kernel

namespace manager {
inline std::int32_t SetLayoutObjAccessSwitch(std::int32_t obj, std::int32_t flag);
}  // namespace manager

inline void initPairSearchState(std::int32_t* searchState);
inline void updateEntityMovementCollision(std::uintptr_t work);
inline void driveEntityStateMachine(std::uint8_t* entity);
inline void updateRotationPositionVU0(::gamecore::KiteWork* obj);

namespace gamecore {

inline void kiteSelectMoveRequest(::gamecore::KiteWork* kiteWork);
inline void aiStateVelocityHandler(std::uint8_t* work);
inline std::int32_t AI_OptFloatFrameSample(std::int32_t obj, void* out);

// 0x401972E8
inline void smallKiteScriptCtrlDispatch(std::uint8_t* work);

inline void Kite_RefreshPathWork(std::uintptr_t work);        // ai/kite_path_state_gate.h
inline void Kite_UpdateParentAndLeader(std::uintptr_t work);  // ai/kite_ai.h

// Exact port of smallKiteFrameBody (RETAIL GAMECORE 0x401A8368)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401980C0 -- 0x920 kite work: re-reads the +0x24 owner, skips zero-delta frames, Kite_RefreshPathWork path refresh and Kite_UpdateParentAndLeader succession
// UPGRADED: mods -- smallKiteFrameBody is hookable
// It never returns: the binary has no `jr ra` and never restores the registers it saved.
inline void smallKiteFrameBody(std::uint8_t* work) {
    AOM_MOD_HOOK(smallKiteFrameBody, work);
    ::gamecore::KiteWork* const workObj = reinterpret_cast<::gamecore::KiteWork*>(work);
    const float* const frameDelta = &gcGlobal()->animeDelta;

    for (;;) {
        const std::int32_t self = ::kernel::isysGetThisSubThread();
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
            const float* const pos =
                ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->posPtr.addr));
            if (pos[1] < -1000.0f) {  // 0xC47A0000
                ::manager::SetLayoutObjAccessSwitch(self, 0);
                for (;;)
                    ::nico::scrRunM(1);
            }
        }
        while (1.0f <= *frameDelta || *frameDelta == 0.0f)
            ::nico::scrRunM(1);

        const std::uintptr_t w = reinterpret_cast<std::uintptr_t>(work);
        Kite_RefreshPathWork(w);
        ::initPairSearchState(reinterpret_cast<std::int32_t*>(work));
        Kite_UpdateParentAndLeader(w);
        ::updateEntityMovementCollision(w);
        ::driveEntityStateMachine(work);
        kiteSelectMoveRequest(workObj);
        aiStateVelocityHandler(work);  // a1 = 0; the body reads only a0

        const std::int32_t state = workObj->moveRequest;
        if ((state == kKiteMoveFly || state == kKiteMoveDive || state == kKiteMoveSurf) &&
            workObj->controlMode == kKiteCtrlDefault) {
            workObj->moveRequest = kKiteMoveStand;
            workObj->request = kKiteMoveTakeoff;
        }

        smallKiteScriptCtrlDispatch(work);
        ::updateRotationPositionVU0(workObj);

        const std::int32_t cur = ::kernel::isysGetThisSubThread();
        ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur))));
        AI_OptFloatFrameSample(cur, reinterpret_cast<std::uint8_t*>(&workObj->optimize));
        if (workObj->animal.type != ::gamecore::kAnimalKiteAdvertise) {
            std::uint8_t* const curp =
                reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(cur)));
            const std::int32_t s = workObj->moveRequest;
            if ((workObj->wasPlayerParented != 0 && s < kKiteMoveDeath) || s == kKiteMoveDeath ||
                (s != kKiteMoveDeathLandHit && workObj->damageFrames > 0)) {
                ::manager::setCharacterObjCollisionProcFlag(curp, 1);
                cc->isFar = 0;
            } else {
                ::manager::setCharacterObjCollisionProcFlag(curp, 0);
                cc->isFar = 80.0f < workObj->playerAIParam.dist ? 1 : 0;
            }
        }

        ::manager::LayoutClass* const owner =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(workObj->playerObj)));
        std::memcpy(reinterpret_cast<std::uint8_t*>(&workObj->playerPrevPos[0]),
                    ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(owner->posPtr.addr)), 16);
        std::memcpy(reinterpret_cast<std::uint8_t*>(&workObj->playerPrevQuat[0]),
                    ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(owner->quatPtr.addr)), 16);
        (void)::kernel::isysGetThisSubThread();
        ::nico::scrRunM(1);

        workObj->moveStateTime = workObj->moveStateTime + *frameDelta;
        workObj->modeTimer = workObj->modeTimer + *frameDelta;
        workObj->pathOfsTime = workObj->pathOfsTime + *frameDelta;
        workObj->rerollTimers[0] = workObj->rerollTimers[0] + *frameDelta;
        workObj->rerollTimers[1] = workObj->rerollTimers[1] + *frameDelta;
        workObj->rerollTimers[2] = workObj->rerollTimers[2] + *frameDelta;
        workObj->rerollTimers[3] = workObj->rerollTimers[3] + *frameDelta;
        {
            const std::int32_t s26c = workObj->moveRequest;
            const std::int32_t s274 = workObj->mode;
            const std::int32_t s27c = workObj->request;
            const std::int32_t s260 = workObj->controlMode;
            workObj->landTime = workObj->landTime + *frameDelta;
            workObj->moveState = s26c;
            workObj->prevMode = s274;
            workObj->prevRequest = s27c;
            workObj->prevControlMode = s260;
        }
        workObj->prevSubState = workObj->subState;
        workObj->approachTime = workObj->approachTime + *frameDelta;
        workObj->velocityScale = 1.0f;
        workObj->goalRearmTime = workObj->goalRearmTime + *frameDelta;
        workObj->velXRerollTimer = workObj->velXRerollTimer + *frameDelta;
        workObj->velYRerollTimer = workObj->velYRerollTimer + *frameDelta;
    }
}

}  // namespace gamecore

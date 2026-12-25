#pragma once
#include "animal_ai_decls.h"
#include "ai_util/animal_work_struct.h"
#include "../../manager/character/script_class_struct.h"

inline float computeKiteSteeringDirection(float ratioLimit, ::gamecore::KiteWork* kiteWork);
inline void updateAIDirectionVelocity(::gamecore::KiteWork* kite, ::gamecore::SmallAnimalAIParam* fromParam,
                                      ::gamecore::SmallAnimalAIParam* toParam, uint8_t* flightParams,
                                      uint8_t* gainParamsSrc);

// Exact port of buildSteeringParams (RETAIL GAMECORE 0x401A2DC0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40193870 -- kite work offsets; the angle is scaled by the constant 0x3C8EFA35
// UPGRADED: mods -- buildSteeringParams is hookable
//   Builds the steering parameter block from the animal parameter record, refreshes random
//   velocity when the steering ratio is zero, then dispatches the movement helper.
inline void buildSteeringParams(std::uintptr_t kiteWorkAddr) {
    AOM_MOD_HOOK(buildSteeringParams, kiteWorkAddr);
    ::gamecore::KiteWork* const kiteWork = reinterpret_cast<::gamecore::KiteWork*>(kiteWorkAddr);
    ::gamecore::KiteWork* work = kiteWork;
    const ::gamecore::KiteEditWorkInitData* animal_param = work->editWorkInitData.get();

    float callback_value = ::computeKiteSteeringDirection(animal_param->flyGroupForceMax, work);
    if (callback_value == 0.0f) {
        float range = animal_param->motRatioRandRange;
        gamecore::AI_GetRandomVelocity(1.0f - range, range + 1.0f, 1.0f, 5.0f, &work->randomSpeedRatio,
                                       &work->rerollPeriods[2], &work->rerollTimers[2]);
    } else {
        reinterpret_cast<std::uint32_t&>(work->randomSpeedRatio) = 0x3f800000;
    }

    animal_param = work->editWorkInitData.get();
    callback_value = work->randomSpeedRatio + callback_value;

    struct SteeringParams {
        float angle;
        std::uint32_t pitchScale;     // updateAIDirectionVelocity: scales the smoothed pitch // guess
        float baseMotRate;            // guess
        float motRateSpeed;           // AI_UpdateVelocity rate of the motion-rate step // guess
        std::uint32_t motPitchScale;  // guess
        std::uint32_t pad_14;
        std::uint32_t pad_18;
        std::uint32_t forceScale;   // Kite_UpdateGlideSpeed argument // guess
        std::uint32_t addMotRatio;  // guess
    } params;

    params.pitchScale = __builtin_bit_cast(std::uint32_t, animal_param->flyPitchScale);
    params.baseMotRate = callback_value;
    params.motRateSpeed = 2.0f;
    params.motPitchScale = __builtin_bit_cast(std::uint32_t, animal_param->flyMotPitchScale);

    float angle_degrees;
    if (static_cast<std::uint32_t>(work->playerParented) == 0) {
        angle_degrees = animal_param->flyYThetaOfs;
        params.forceScale = 0x3f800000;
        params.addMotRatio = 0;
    } else {
        angle_degrees = animal_param->pParentFlyYThetaOfs;
        params.forceScale = __builtin_bit_cast(std::uint32_t, animal_param->pParentForceScale);
        params.addMotRatio = __builtin_bit_cast(std::uint32_t, animal_param->pParentAddMotRatio);
    }

    params.angle = angle_degrees * 0.0174532924f;  // 0x3C8EFA35
    ::updateAIDirectionVelocity(work, &work->goalAIParam, &work->goalLineAIParam, reinterpret_cast<uint8_t*>(&params),
                                reinterpret_cast<uint8_t*>(const_cast<float*>(animal_param->flyForce)));
}

namespace gamecore {
inline void Kite_CreatePathWork(std::uintptr_t work);  // ai/kite_ai.h
inline void deleteUserPathWork(int pathWorkAddr);      // path/path_work_ops.h
}

// Exact port of initPairSearchState (RETAIL GAMECORE 0x401A5FF0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401964A0 -- types 6/8 lead alone; a new leader allocates the user path work (Kite_CreatePathWork), a demoted one frees it
// UPGRADED: mods -- initPairSearchState is hookable
inline void initPairSearchState(std::int32_t* searchState) {
    AOM_MOD_HOOK(initPairSearchState, searchState);
    const std::uintptr_t work = reinterpret_cast<std::uintptr_t>(searchState);
    ::gamecore::KiteWork* const workObj = reinterpret_cast<::gamecore::KiteWork*>(work);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    const std::int32_t wasLeader = workObj->isLeader;
    if (workObj->animal.type == ::gamecore::kAnimalKiteSpecial ||
        workObj->animal.type == ::gamecore::kAnimalKiteAdvertise) {
        workObj->flockState = ::gamecore::kKiteFlockLeader;
        workObj->isLeader = 1;
        workObj->leaderObj = self;
        workObj->leaderWork.addr = static_cast<std::int32_t>(static_cast<std::uint32_t>(work));
        return;
    }

    std::int32_t leader = ::kernel::isysGetThisSubThread();
    if (workObj->animal.group08 != -1) {
        std::int32_t obj = 0;
        for (std::int32_t it = ::kernel::isysGroupForFirst(
                 static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animalGroup)));
             it != 0; it = ::kernel::isysGroupForNext(it)) {
            obj = it;
            const std::uintptr_t other =
                ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                    ->aiWork.addr;
            ::gamecore::KiteWork* const otherObj = reinterpret_cast<::gamecore::KiteWork*>(other);
            if (other == 0 || otherObj->animal.type != ::gamecore::kAnimalKite)
                continue;
            if (otherObj->animal.group08 != workObj->animal.group08 ||
                otherObj->animal.group04 != workObj->animal.group04)
                continue;
            if (otherObj->flockState == ::gamecore::kKiteFlockOnPlayer ||
                otherObj->moveRequest >= ::gamecore::kKiteMoveDeath)
                continue;
            leader = obj;
            break;
        }
        if (obj != 0)
            ::kernel::isysGroupForExit(obj);
    }
    workObj->leaderObj = leader;
    const std::uint32_t leaderWork =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(leader)))
            ->aiWork.addr;
    workObj->leaderWork.addr = static_cast<std::int32_t>(leaderWork);

    if (workObj->moveRequest < ::gamecore::kKiteMoveDeath) {
        if (workObj->flockState == ::gamecore::kKiteFlockOnPlayer) {
            workObj->isLeader = 0;
            return;
        }
        const std::int32_t leaderId = workObj->leaderObj;
        if (leaderId == self || leaderId == 0 || leaderWork == 0) {
            workObj->flockState = ::gamecore::kKiteFlockLeader;
            workObj->ownPath = 1;
            workObj->isLeader = 1;
            if (wasLeader == 0)
                ::gamecore::Kite_CreatePathWork(work);
            return;
        }
    }
    workObj->isLeader = 0;
    workObj->flockState = ::gamecore::kKiteFlockFollower;
    if (wasLeader != 0 && workObj->kitePathWork.userPathId >= 0 &&
        static_cast<std::int32_t>(workObj->userPathWork.addr) != 0) {
        ::gamecore::deleteUserPathWork(static_cast<std::int32_t>(workObj->userPathWork.addr));
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(static_cast<std::int32_t>(workObj->userPathWork.addr))));
        workObj->userPathWork.addr = 0;
    }
}

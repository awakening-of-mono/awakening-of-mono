#pragma once
#include "animal_ai_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/character/character_class_struct.h"
#include "ai_util/animal_work_struct.h"

// Exact port of workStateDispatch7 (RETAIL GAMECORE 0x401A99A0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401993F8 -- character class offsets
// picks the next state at +0x264 from +0x258 (jump table 0x4020E550). The return value is v0, which no caller reads.
// UPGRADED: mods -- workStateDispatch7 is hookable
inline std::uint32_t workStateDispatch7(std::uintptr_t workAddr) {
    AOM_MOD_HOOK(workStateDispatch7, workAddr);
    ::gamecore::KiteMinoWork* const work = reinterpret_cast<::gamecore::KiteMinoWork*>(workAddr);
    ::kernel::isysGetThisSubThread();

    switch (static_cast<const std::uint32_t>(work->prevState)) {
    case ::gamecore::kMinoKiteStateWait:
        return work->stateDuration < work->stateTime
                   ? (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateTakeoff)
                   : 0;
    case ::gamecore::kMinoKiteStateTakeoff:
        return (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateFly);
    case ::gamecore::kMinoKiteStateFly:
        // The partner colossus is dying: count the time at +0x290 (4019945c..94).
        if (static_cast<const std::uint32_t>(work->hasBoss) != 0) {
            ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(
                static_cast<uint32_t>(static_cast<const std::uint32_t>(work->bossObj))));
            if (cc->controlMode ==
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_MINOTOUR_DEATH"))) {
                work->bossDeathTime = work->bossDeathTime + gcGlobal()->animeDelta;
                return (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateBossDeath);
            }
        }
        // 401994a0..c8: the +0x220 record's x limit, against the +0x34 record's offset and width.
        if ((work->targetAIParam->dY - work->editWorkInitData->targetHeightOfs <
             -work->editWorkInitData->targetHeightRange))
            return (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateFly);
        if ((work->editWorkInitData->targetHeightRange <
             work->targetAIParam->dY - work->editWorkInitData->targetHeightOfs))
            return (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateRise);
        return work->stateDuration < work->stateTime
                   ? (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateSurf)
                   : 0;
    case ::gamecore::kMinoKiteStateSurf:
        if (static_cast<const std::uint32_t>(work->hasBoss) != 0) {
            ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(
                static_cast<uint32_t>(static_cast<const std::uint32_t>(work->bossObj))));
            if (cc->controlMode ==
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_MINOTOUR_DEATH"))) {
                work->bossDeathTime = work->bossDeathTime + gcGlobal()->animeDelta;
                return (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateBossDeath);
            }
        }
        if ((work->targetAIParam->dY - work->editWorkInitData->targetHeightOfs <
             -work->editWorkInitData->targetHeightRange))
            return (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateFly);
        if ((work->editWorkInitData->targetHeightRange <
             work->targetAIParam->dY - work->editWorkInitData->targetHeightOfs))
            return (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateRise);
        return work->stateDuration < work->stateTime
                   ? (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateFly)
                   : 0;
    case ::gamecore::kMinoKiteStateRise:
        if (static_cast<const std::uint32_t>(work->hasBoss) != 0) {
            ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(
                static_cast<uint32_t>(static_cast<const std::uint32_t>(work->bossObj))));
            if (cc->controlMode ==
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_MINOTOUR_DEATH"))) {
                work->bossDeathTime = work->bossDeathTime + gcGlobal()->animeDelta;
                return (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateBossDeath);
            }
        }
        if ((work->targetAIParam->dY - work->editWorkInitData->targetHeightOfs <
             -work->editWorkInitData->targetHeightRange) ||
            work->stateDuration < work->stateTime)
            return (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateFly);
        return 0;
    case ::gamecore::kMinoKiteStateBossDeath:
        return work->targetAIParam->distXZ < 10.0f
                   ? (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateBossDeathArrived)
                   : 6;
    case ::gamecore::kMinoKiteStateBossDeathArrived:
        return 0;
    default:
        return (reinterpret_cast<std::uint32_t&>(work->requestState) = ::gamecore::kMinoKiteStateFly);
    }
}

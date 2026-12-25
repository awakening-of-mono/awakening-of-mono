#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/thread/thread_backend.h"                          // kernel::isysGetThisSubThread()
#include "../../kernel/math/ios_math.h"                                  // kernel::iosGetRandom()
#include "../../manager/animation/animation.h"                           // manager::GetLayoutClass
#include "../../manager/animation/script_animation_obj_access_switch.h"  // manager::SetLayoutObjAccessSwitch
#include "small_manager.h"                                               // getSObjNode (0x401A1B18)
#include "../save/save_data.h"                                           // gexsFlagSet (0x40113760)
#include "../../kernel/isys/xff_import_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "../../manager/character/script_class_struct.h"

namespace manager {
inline uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr);  // 0x402A04D0
}
namespace gamecore {
inline float AI_GetInterRatioOutCut(float value, float rangeMin, float rangeMax, float outMin, float outMax);
}

namespace gamecore {

// Exact port of initSmallAnimalStateOnChange (RETAIL GAMECORE 0x401AE750)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019D6B8 -- 30 states, the work cells +0x10 (+0x190 / +0x194 / +0x1D0), new timer formulas and the gex fall / plane states
// UPGRADED: mods -- initSmallAnimalStateOnChange is hookable
inline void initSmallAnimalStateOnChange(std::uint8_t* gexWork) {
    AOM_MOD_HOOK(initSmallAnimalStateOnChange, gexWork);
    ::gamecore::GexWork* const gex = reinterpret_cast<::gamecore::GexWork*>(gexWork);
    // The layout's ground plane normal Y, 1.0 when not parented (sp+16, y at sp+20).
    auto groundNormalY = [](uint8_t* lc) {
        alignas(16) float plane[4] = {0.0f, 1.0f, 0.0f, 0.0f};
        if (static_cast<const std::uint32_t>(reinterpret_cast<const ::manager::LayoutClass*>(lc)->hasGeometryPointer) !=
            0)
            std::memcpy(plane, ::manager::GetCollisionDBPlane(lc + 0xC0), 16);
        return plane[1];
    };
    auto timerOverRate = [&](float base) { gex->stateDuration = ::vu0::ps2_div(base, gex->stateTimeRate); };

    const std::int32_t self = ::kernel::isysGetThisSubThread();  // s0

    const std::int32_t oldState = gex->prevState;
    const std::int32_t newState = gex->state;
    if (oldState == newState)
        return;
    reinterpret_cast<std::int32_t&>(gex->turnRerollPeriod) = 0;
    gex->motionSpeedRatio = 1.0f;
    reinterpret_cast<std::int32_t&>(gex->stateTime) = 0;  // delay slot, unconditional
    if (static_cast<std::uint32_t>(newState - 1) >= 30u)
        return;

    switch (newState) {
    case ::gamecore::kGexStateIdle: {
        if (oldState == ::gamecore::kGexStateOutOfBounds)
            reinterpret_cast<std::int32_t&>(gex->outOfBoundsTime) = 0;  // beql delay slot
        const float r = ::kernel::iosGetRandom();
        const float* const p = ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(static_cast<std::int32_t>(gex->editWorkInitData.addr)));
        gex->stateDuration = p[1] + p[0] * r;
        break;
    }
    case ::gamecore::kGexStateTurn:
        reinterpret_cast<std::int32_t&>(gex->onAttrGroundTime) = 0;
        gex->stateDuration = ::kernel::iosGetRandom() * 5.0f + 3.0f;
        break;
    case ::gamecore::kGexStateDash:
        gex->stateDuration = ::gamecore::AI_GetInterRatioOutCut(gex->playerSpeed, 3.0f, 10.0f, 1.0f, 1.5f) * 5.0f;
        break;
    case ::gamecore::kGexStatePlayerOn:
        gex->stateDuration = 30.0f;
        break;
    case ::gamecore::kGexStateReturn:
        timerOverRate(1.5f);
        break;
    case ::gamecore::kGexStateFlee:
        gex->stateDuration = ::gamecore::AI_GetInterRatioOutCut(gex->playerSpeed, 3.0f, 10.0f, 1.0f, 1.5f) * 5.0f;
        if (gex->prevState == ::gamecore::kGexStateOutOfBounds)
            reinterpret_cast<std::int32_t&>(gex->outOfBoundsTime) = 0;
        break;
    case ::gamecore::kGexStateOnSurface:
    case ::gamecore::kGexStateOutOfBounds:
    case ::gamecore::kGexStateOnAttrGround:
        timerOverRate(5.0f);
        break;
    case ::gamecore::kGexStateWanderOut:
        if (oldState == ::gamecore::kGexStateOutOfBounds)
            reinterpret_cast<std::int32_t&>(gex->outOfBoundsTime) = 0;  // beql delay slot
        timerOverRate(5.0f);
        break;
    case ::gamecore::kGexStateBackAway: {
        if (gex->animal.type == ::gamecore::kAnimalLizard)
            gex->stateDuration = 5.0f;
        else
            timerOverRate(1.5f);
        // lq -> sq 0(sp) -> lwc1 0(sp): only the X word of the chosen quad is read back.
        const float x = (gex->targetOffsetOn != 0 ? gex->targetOffset : gex->fallbackTargetOffset)[0];
        gex->turn = (0.0f <= x) ? 7 : 6;
        break;
    }
    case ::gamecore::kGexStateBackStop:
        timerOverRate(1.0f);
        break;
    case ::gamecore::kGexStateTailShot: {
        ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
        const std::int32_t mode = static_cast<const std::int32_t>(cc->controlMode);
        auto modeIs = [mode](const char* name) {
            return mode ==
                   static_cast<std::int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(name)));
        };
        if (modeIs("ControlMode_GEX_RE_FALL") || modeIs("ControlMode_GEX_RE_FALL_DEATH") ||
            modeIs("ControlMode_GEX_RE_CUT_TAIL") || modeIs("ControlMode_GEX_RE_FALL_CUT_TAIL")) {
            // The tail-cut flag, as GexCutTail sets it (container +0x1200, then +0x10).
            ::manager::ScriptCharacterClass* const work =
                ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
            const std::uint32_t tailOwner = work->aiWork.addr;
            if (tailOwner != 0) {
                const std::uint32_t tailFlag = static_cast<std::uint32_t>(
                    ::kernel::ps2mem::ps2ptr<const ::gamecore::AnimalWork>(tailOwner)->param);
                if (tailFlag != 0)
                    ::kernel::ps2mem::ps2ptr<::gamecore::GexCommonWork>(tailFlag)->tailCut = 1;
            }
            return;
        }
        gex->motion = ::gamecore::kGexMotionAccel;
        break;
    }
    case ::gamecore::kGexStateShot: {
        uint8_t* const lc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()))));
        // 0x3F3504F1: two ulps below 1/sqrt(2).
        gex->motion =
            (groundNormalY(lc) <= 0x1.6a09e2p-1f) ? ::gamecore::kGexMotionReFall : ::gamecore::kGexMotionShock;
        break;
    }
    case ::gamecore::kGexStateDeath: {
        ::kernel::isysGetThisSubThread();
        gex->gexCommon.unused_dead = 1;
        gex->deathStarted = 1;
        uint8_t* const lc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()))));
        if (!(groundNormalY(lc) <= 0x1.6a09e2p-1f))
            gex->motion = ::gamecore::kGexMotionDeath;
        break;
    }
    case ::gamecore::kGexStateSink: {
        const std::int32_t obj = ::kernel::isysGetThisSubThread();
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        const float* const pos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(lc->posPtr.addr));
        // The store sits in getSObjNode's delay slot, so it lands BEFORE the call result is tested.
        gex->sinkStartY = pos[1] + 0x1.eb851ep-6f;  // 0x3CF5C28F
        const std::int32_t* const node = getSObjNode(obj);
        if (node != nullptr) {
            gexsFlagSet(reinterpret_cast<const SmallManagerNode*>(node)->area,
                        reinterpret_cast<const SmallManagerNode*>(node)->flagId);
        }
        break;
    }
    case ::gamecore::kGexStateHidden:
        ::manager::SetLayoutObjAccessSwitch(::kernel::isysGetThisSubThread(), static_cast<char>(0));
        break;
    default:
        // 3, 5..9, 11..13, 15, 24, 25, 27 -- the table sends them to the epilogue.
        break;
    }
}

}  // namespace gamecore

#pragma once

#include <cstddef>
#include "../../manager/character/control_def_rec_struct.h"
#include "../../kernel/isys/xff_import_backend.h"  // importedRecordField

#include <cstdint>
#include "../../manager/character/character_class_struct.h"
#include "../script/character_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {

// Exact port of calculateSteeringRotation (RETAIL GAMECORE 0x401591C8), unnamed FUN_401591c8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40152C08 -- held GoR/GoL keys skip the turn; each turn key clears the other
// charaObj the horse object, stateRec the control state record (s8), controlInputAddr the control work
// (+0x1C0 key bits).
// UPGRADED: mods -- calculateSteeringRotation is hookable
inline uint32_t calculateSteeringRotation(float turnInput, std::uintptr_t charaObj, std::uintptr_t stateRec,
                                          std::uintptr_t controlInputAddr) {
    AOM_MOD_HOOK(calculateSteeringRotation, turnInput, charaObj, stateRec, controlInputAddr);
    namespace xi = ::kernel::xff_import;
    HorseWork* const horse = reinterpret_cast<HorseWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(charaObj))));
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)));
    uint64_t& keys = reinterpret_cast<uint64_t&>(
        reinterpret_cast<::manager::CharaControlInput*>(controlInputAddr)->scriptCtrlStatus);
    float& steer = reinterpret_cast<::manager::CharaControlInput*>(
                       stateRec - offsetof(::manager::CharaControlInput, stickLengthSq))
                       ->stickX;
    int32_t& turnState = reinterpret_cast<int32_t&>(horse->turnState);
    const int32_t prevState = static_cast<int32_t>(horse->prevTurnState);
    float& turnTime = horse->turnTime;
    const float maxSteer = *::kernel::ps2mem::ps2ptr<float>(horse->editData.addr);
    const uint64_t goR =
        1ULL << (xi::importedRecordField("ScriptCtrlDef_SCRGoR", offsetof(::gamecore::ScriptCtrlDef, statusBit)) & 63u);
    const uint64_t goL =
        1ULL << (xi::importedRecordField("ScriptCtrlDef_SCRGoL", offsetof(::gamecore::ScriptCtrlDef, statusBit)) & 63u);
    const float frameTime = gcGlobal()->gameDelta;  // gcGlobalVar+0x180

    auto noHeading = [&]() -> uint32_t {
        horse->targetHeading = steeringRotationNoHeading();
        return 0;
    };
    // The two arms share the state step: s = 1 turning right, 2 left; a reversal waits 2.0 in the opposite state.
    auto stepState = [&](int32_t want, int32_t opposite) {
        if (prevState == opposite) {
            const float t = turnTime;
            if (t < 2.0f) {
                turnState = opposite;
                turnTime = t + frameTime;
                return;
            }
        }
        turnTime = 0.0f;
        turnState = want;
    };

    if ((keys & (goR | goL)) != 0)
        return noHeading();

    ::manager::MotionKind* motion = cc->animation.curAnimation.get();
    const float turnDeg = static_cast<float>(motion->rotationLimit);
    if (turnDeg != 0.0f) {
        const float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
        const float kDeadZone = 0x1.1df46ap-7f;  // 0x3C0EFA35
        const float ratio = calcProgRotRatio(turnInput, turnDeg * kDegToRad, gcGlobal()->animeDelta,
                                             cc->rotationLimit * kDegToRad, motion->rotationInterpTime);
        if (ratio == 0.0f)
            return noHeading();
        turnState = 0;
        if (kDeadZone < turnInput) {
            const float s = steer;
            if (::fabsf(s) <= maxSteer && s <= ratio)
                stepState(1, 2);
        } else if (turnInput < -kDeadZone) {
            const float s = steer;
            if (::fabsf(s) <= maxSteer && -ratio <= s)
                stepState(2, 1);
        }
        if (turnState == 1) {
            keys |= goR;
            keys &= ~goL;
            steer = ratio;
        } else if (turnState == 2) {
            keys |= goL;
            keys &= ~goR;
            steer = -ratio;
        }
        return 1;
    }

    if (xi::rd32(xi::resolveImport("ControlMode_HORSE_TURN_WALK")) != cc->controlMode)
        return noHeading();
    turnState = 0;
    const float kWalkDeadZone = 0x1.acee9ep-5f;  // 0x3D56774F
    if (kWalkDeadZone < turnInput) {
        if (::fabsf(steer) <= maxSteer)
            stepState(1, 2);
    } else if (turnInput < -kWalkDeadZone) {
        if (::fabsf(steer) <= maxSteer)
            stepState(2, 1);
    }
    if (turnState == 1) {
        keys |= goR;
        keys &= ~goL;
        steer = 1.0f;
        return 1;
    }
    if (turnState == 2) {
        keys |= goL;
        keys &= ~goR;
        steer = -1.0f;
        return 1;
    }
    return noHeading();
}

}  // namespace gamecore

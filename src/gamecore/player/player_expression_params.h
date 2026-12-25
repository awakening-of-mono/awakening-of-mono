#pragma once
#include <cstdint>
#include <cstring>
#include "../../kernel/isys/xff_import_backend.h"
#include "player_expression_params_struct.h"

namespace gamecore {

// Exact port of initPlayerExpressionParams (RETAIL GAMECORE 0x401809B8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401752B0 -- expressions 20..23 get their own range (65 / -125), the default weight is 0x3F22F983
// UPGRADED: mods -- initPlayerExpressionParams is hookable
// Fills the 40-byte record at a0. Case labels are the targets read out of the two jump tables at
// 0x40230900 (kind-1, 26 words) and 0x40230970 (kind-2, 25 words). The TurnLeft/TurnRight reads
// are sect-0 imports (`lui rX,0` + `lw v,0(rX)`), one dereference each.
inline void initPlayerExpressionParams(PlayerExpressionParams* params, uint32_t expressionType) {
    AOM_MOD_HOOK(initPlayerExpressionParams, params, expressionType);
    const float c3f22 = __builtin_bit_cast(float, 0x3f22f983u);
    params->yawScalePos = c3f22;
    params->interpDuration = __builtin_bit_cast(float, 0x40a00000u);
    params->baseYaw = 0.0f;
    params->posDeltaLimit = 0.0f;
    params->posMotion = 0;
    params->negDeltaLimit = 0.0f;
    params->negMotion = 0;
    params->pitchScaleNeg = c3f22;
    params->pitchScalePos = c3f22;
    params->yawScaleNeg = c3f22;

    if (expressionType - 1u < 26u) {
        switch (expressionType) {
        case kPlayerExpressionBow:
        case kPlayerExpressionHorseBow:
        case kPlayerExpressionHorseBowLeft:
        case kPlayerExpressionHorseBowRight:
        case kPlayerExpressionHorseStandBow:
        case kPlayerExpressionHorseStandBowBack:
        case kPlayerExpressionHorseHarpoon:
        case kPlayerExpressionHorseHarpoonLeft:
        case kPlayerExpressionHorseHarpoonRight:
        case kPlayerExpressionHorseStandHarpoon:
        case kPlayerExpressionHorseStandHarpoonBack:
            params->interpDuration = __builtin_bit_cast(float, 0x3f800000u);
            break;
        case kPlayerExpressionHarpoon:
        case kPlayerExpressionSwordHoist:
        case kPlayerExpressionHorseSwordHoist:
        case kPlayerExpressionHorseStandSwordHoist:
            params->interpDuration = __builtin_bit_cast(float, 0x3f000000u);
            break;
        default:
            params->interpDuration = __builtin_bit_cast(float, 0x3e999999u);
            break;
        }
    }

    if (expressionType - 2u < 25u) {
        switch (expressionType) {
        case kPlayerExpressionHarpoon:
            params->yawScalePos = c3f22;
            params->yawScaleNeg = c3f22;
            break;
        case kPlayerExpressionHorseBow:
        case kPlayerExpressionHorseBowEnd:
        case kPlayerExpressionHorseHarpoon:
        case kPlayerExpressionHorseHarpoonEnd:
            params->baseYaw = 0.0f;
            params->posDeltaLimit = __builtin_bit_cast(float, 0x42a00000u);
            // -70.0 is still in f0 at the merge, so it lands in +0x10, not +0x04.
            params->negDeltaLimit = __builtin_bit_cast(float, 0xc28c0000u);
            params->posMotion = ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerExpressionTurnLeft"));
            params->yawScalePos = __builtin_bit_cast(float, 0x3f4bb7e5u);
            params->negMotion = ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerExpressionTurnRight"));
            params->yawScaleNeg = __builtin_bit_cast(float, 0x3f4bb7e5u);
            break;
        case kPlayerExpressionHorseBowLeft:
        case kPlayerExpressionHorseBowLeftEnd:
        case kPlayerExpressionHorseHarpoonLeft:
        case kPlayerExpressionHorseHarpoonLeftEnd:
        case kPlayerExpressionHorseBowRight:
        case kPlayerExpressionHorseBowRightEnd:
        case kPlayerExpressionHorseHarpoonRight:
        case kPlayerExpressionHorseHarpoonRightEnd: {
            const bool wide = expressionType == kPlayerExpressionHorseBowLeft ||
                              expressionType == kPlayerExpressionHorseBowLeftEnd ||
                              expressionType == kPlayerExpressionHorseHarpoonLeft ||
                              expressionType == kPlayerExpressionHorseHarpoonLeftEnd;
            params->baseYaw = __builtin_bit_cast(float, wide ? 0x43100000u : 0xc2900000u);
            params->posDeltaLimit = __builtin_bit_cast(float, wide ? 0x42a00000u : 0x42200000u);
            params->negDeltaLimit = __builtin_bit_cast(float, 0xc2a00000u);
            params->posMotion = ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerExpressionTurnLeft"));
            params->yawScalePos = __builtin_bit_cast(float, 0x3f4bb7e5u);
            params->negMotion = ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerExpressionTurnRight"));
            params->yawScaleNeg = __builtin_bit_cast(float, 0x3f4bb7e5u);
            break;
        }
        case kPlayerExpressionHorseStandBow:
        case kPlayerExpressionHorseStandBowEnd:
        case kPlayerExpressionHorseStandBowBack:
        case kPlayerExpressionHorseStandBowBackEnd:
        case kPlayerExpressionHorseStandHarpoon:
        case kPlayerExpressionHorseStandHarpoonEnd:
        case kPlayerExpressionHorseStandHarpoonBack:
        case kPlayerExpressionHorseStandHarpoonBackEnd: {
            const bool late = expressionType >= kPlayerExpressionHorseStandHarpoon;
            if (expressionType == kPlayerExpressionHorseStandBow ||
                expressionType == kPlayerExpressionHorseStandBowEnd ||
                expressionType == kPlayerExpressionHorseStandHarpoon ||
                expressionType == kPlayerExpressionHorseStandHarpoonEnd) {
                params->baseYaw = 0.0f;
            } else {
                params->baseYaw = __builtin_bit_cast(float, 0x43340000u);
            }
            params->posDeltaLimit = __builtin_bit_cast(float, late ? 0x42820000u : 0x42c80000u);
            params->negDeltaLimit = __builtin_bit_cast(float, late ? 0xc2fa0000u : 0xc2c80000u);
            params->posMotion = ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerExpressionTurnLeft"));
            params->negMotion = ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerExpressionTurnRight"));
            break;
        }
        case kPlayerExpressionBow:
        case kPlayerExpressionSwordHoist:
            params->yawScalePos = __builtin_bit_cast(float, 0x3ff47646u);
            params->yawScaleNeg = __builtin_bit_cast(float, 0x3ff47646u);
            break;
        case kPlayerExpressionHorseSwordHoist:
        case kPlayerExpressionHorseStandSwordHoist:
            params->posDeltaLimit = __builtin_bit_cast(float, 0x42aa0000u);
            params->negDeltaLimit = __builtin_bit_cast(float, 0xc2aa0000u);
            break;
        default:
            break;
        }
    }

    const float posDelta = params->posDeltaLimit;
    const float negBaseYaw = -params->baseYaw;
    const float newPosDelta = -params->negDeltaLimit;
    const float newNegDelta = -posDelta;
    const uint32_t posMotion = params->posMotion;
    const uint32_t negMotion = params->negMotion;
    const float scalePos = params->yawScalePos;
    const float scaleNeg = params->yawScaleNeg;
    params->baseYaw = negBaseYaw;
    params->yawScaleNeg = scalePos;
    params->posDeltaLimit = newPosDelta;
    params->negDeltaLimit = newNegDelta;
    params->posMotion = negMotion;
    params->negMotion = posMotion;
    params->yawScalePos = scaleNeg;
}

}  // namespace gamecore

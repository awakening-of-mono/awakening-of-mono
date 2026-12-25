#pragma once
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"
#include "../player/weapon/weapon_sprite_status.h"  // ::gamecore::getPlayerMaxGripRatio
#include "../player/player_vitals.h"                // ::gamecore::getNowPowerRatio
#include "../gamestat/game_mode.h"                  // ::gamecore::gStatGetPlayerAccessoriesDamgeRaitoToBoss

namespace gamecore {

// Exact port of calcDamageClassWeightOutput (RETAIL GAMECORE 0x4013CF48)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40137D88 -- the output factor is a constant per damage kind (1.0 / 0.2 / 0.8 / 0), not a weak-point field
// UPGRADED: mods -- calcDamageClassWeightOutput is hookable
inline float calcDamageClassWeightOutput(std::int32_t charaObj, std::int32_t weightTable, std::int32_t damageMode,
                                         float* outWeight) {
    AOM_MOD_HOOK(calcDamageClassWeightOutput, charaObj, weightTable, damageMode, outWeight);
    const auto field = [weightTable](std::uint32_t ofs) {
        return *::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(weightTable) + ofs);
    };
    const auto damageClassScale = [charaObj]() {
        return ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(charaObj)))
            ->attackParam;
    };

    float weight = 0.0f;
    float output = 0.0f;
    switch (static_cast<std::uint32_t>(damageMode + 1)) {
    case ::manager::kDamageWeaponNone + 1:
        weight = field(4);
        output = 1.0f;
        break;
    case ::manager::kDamageWeaponSword + 1:
    case ::manager::kDamageWeaponDive + 1: {
        const float base = field(4);
        weight = base * (damageMode == ::manager::kDamageWeaponDive ? getPlayerMaxGripRatio() : getNowPowerRatio());
        if (damageClassScale() == 2.0f) {
            weight *= 0.5f;
        } else if (damageClassScale() == 3.0f) {
            weight *= 3.0f;
        }
        output = 1.0f;
        break;
    }
    case ::manager::kDamageWeaponBow + 1:
        weight = field(8);
        if (0.0f < damageClassScale()) {
            weight *= 0.5f;
        }
        output = 0x1.999998p-3f;  // 0x3E4CCCCC
        break;
    case ::manager::kDamageWeaponHarpoon + 1:
        output = 0x1.999998p-1f;  // 0x3F4CCCCC
        weight = field(12);
        break;
    case ::manager::kDamageWeaponWhistleBow + 1:
        break;
    case ::manager::kDamageWeaponExplosiveBow + 1:
        output = 0x1.999998p-1f;
        weight = field(16);
        break;
    default:
        break;
    }

    *outWeight = output;
    return weight * gStatGetPlayerAccessoriesDamgeRaitoToBoss();
}

}  // namespace gamecore

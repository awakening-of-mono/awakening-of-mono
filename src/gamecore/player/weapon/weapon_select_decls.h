#pragma once

#include <cstdint>

extern "C" void CancelSwordEffect();
extern "C" void setWeaponSpriteStatus(std::int32_t newWeapon, std::int32_t oldWeapon);

extern uint32_t g_weaponSelectGlobal1;  // at 0x4010xxxx (relocated)
extern uint32_t g_weaponSelectGlobal2;  // at 0x4010xxxx (relocated)

#include "../player_common.h"
// === end transitional wrapper ===

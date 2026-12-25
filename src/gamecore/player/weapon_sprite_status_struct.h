#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// One of the nine weapon-icon records at gWeaponSpriteStatus (initWeaponSpriteStatus clears them 0x20 apart):
// updateWeaponSpriteEffect grows (state 1) or shrinks the icon sprite from these values.
struct WeaponSpriteStatus {
    std::int32_t state;  // guess
    float posX;          // guess
    float posY;          // guess
    float scale;         // guess
    float colour;        // guess
    float fade;          // guess
    std::int32_t unused_18;  // written, never read: initWeaponSpriteStatus stores 1
    float stateTime;  // setWeaponSpriteStatus stamps it with gcGlobal()->gameTime on a state change  // guess
};
static_assert(offsetof(WeaponSpriteStatus, state) == 0x0);
static_assert(offsetof(WeaponSpriteStatus, posX) == 0x4);
static_assert(offsetof(WeaponSpriteStatus, posY) == 0x8);
static_assert(offsetof(WeaponSpriteStatus, scale) == 0xC);
static_assert(offsetof(WeaponSpriteStatus, colour) == 0x10);
static_assert(offsetof(WeaponSpriteStatus, fade) == 0x14);
static_assert(offsetof(WeaponSpriteStatus, unused_18) == 0x18);
static_assert(offsetof(WeaponSpriteStatus, stateTime) == 0x1C);
static_assert(sizeof(WeaponSpriteStatus) == 0x20);

}  // namespace gamecore

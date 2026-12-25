#pragma once

#include <cstddef>
#include <cstdint>

// Sprite bar animation work: the attack-effect records (cell::gamecore::attackEffectWork / attackEffectRecordB).
struct SpriteBarWork {
    int32_t active;       // +0x00
    float duration;       // +0x04
    float amplitude;      // +0x08
    float ratio;          // +0x0c, startAttackEffect stores its argument  // guess
    float startTime;      // +0x10
    float currentValue;   // +0x14
};
static_assert(offsetof(SpriteBarWork, active) == 0x0);
static_assert(offsetof(SpriteBarWork, duration) == 0x4);
static_assert(offsetof(SpriteBarWork, amplitude) == 0x8);
static_assert(offsetof(SpriteBarWork, ratio) == 0xC);
static_assert(offsetof(SpriteBarWork, startTime) == 0x10);
static_assert(offsetof(SpriteBarWork, currentValue) == 0x14);
static_assert(sizeof(SpriteBarWork) == 0x18);

struct SpriteGlobalData {
    uint8_t padding[0x24];
    float weaponAlpha;  // +0x24
};
static_assert(offsetof(SpriteGlobalData, weaponAlpha) == 0x24);

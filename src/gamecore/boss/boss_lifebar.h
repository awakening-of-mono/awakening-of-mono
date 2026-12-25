#pragma once
#include "../gamecore_cells_scalar.h"
#include "boss_common_decls.h"

static constexpr std::uintptr_t BOSS_DAMAGE_FLOOR_A4C0 = cell::gamecore::bossHpRatioBase;
static constexpr std::uintptr_t BOSS_ANGLE_FLOOR_A4B8 = cell::gamecore::swordLineChangeThreshold;
static constexpr std::uintptr_t BOSS_DAMAGE_SCALE_A4B0 = cell::gamecore::swordLineWidthMax;
static constexpr std::uintptr_t BOSS_HIT_RESULT_A4D0 = cell::gamecore::swordLineWidthTarget;
static constexpr std::uintptr_t kGcGameDeltaAddr =
    (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, gameDelta));

namespace gamecore {

// Exact port of bosslifebar_display (PREVIEW GAMECORE 0x401AA990)
// UPGRADED: mods -- bosslifebar_display is hookable
inline uint32_t bosslifebar_display() {
    AOM_MOD_HOOK(bosslifebar_display);
    const float ratio1 = bossLifebarSecondRatio();
    const float ratio2 = bossLifebarDispRatio();
    if (ratio1 > 0.0f || ratio2 > 0.0f) {
        return 1;
    }
    return 0;
}

// Exact port of bosslifebar_resethp (PREVIEW GAMECORE 0x401AA9C8):
// UPGRADED: mods -- bosslifebar_resethp is hookable
// The lifebar block is 0x4020A428 (sect 5); the fifth store is 0x401AA9F4 `swc1 f12,-23492(v1)`
// = 0x4020A43C.  f12 is the divisor, f13 the dividend; `div.s` has no zero guard.
inline void bosslifebar_resethp(float maxHp, float currentHp) {
    AOM_MOD_HOOK(bosslifebar_resethp, maxHp, currentHp);
    float* const bar = &bossLifebarRatio();
    const float ratio = ::vu0::ps2_div(currentHp, maxHp);                             // 401aa9d0
    const float scaled = maxHp * 0.0099999998f;                                       // 401aa9e8, 0x3C23D70A
    reinterpret_cast<std::uint32_t&>(bossLifebarResetWord()) = 0;                  // 401aa9f0
    bossLifebarHpScale() = scaled;                                                 // 401aa9f4
    bar[0] = ratio;                                                                   // 401aa9f8
    bar[2] = ratio;                                                                   // 401aa9fc
    bar[1] = ratio;                                                                   // 401aaa04
}

// Exact port of getBossHPRatioBase (PREVIEW GAMECORE 0x401AF2C0)
// UPGRADED: mods -- getBossHPRatioBase is hookable
inline void* getBossHPRatioBase() {
    AOM_MOD_HOOK(getBossHPRatioBase);
    return reinterpret_cast<void*>(&bossHpRatioBase());
}

}  // namespace gamecore

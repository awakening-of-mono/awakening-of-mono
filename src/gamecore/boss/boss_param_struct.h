#pragma once
#include <cstddef>
#include <cstdint>

namespace gamecore {

// A row of the boss_param sheet (_BossParam, matched by its 0x24 size): the boss definition's +0xC link, kept in
// BossWork +0x4. SCRCharaInitBossWork passes bloodCount and bloodParams to effect_blood_init in order.
struct BossParam {            // guess
    float life[2];            // normal, hard  // guess
    float bloodParams[6];     // guess
    std::int32_t bloodCount;  // guess
};
static_assert(offsetof(BossParam, life) == 0x0);
static_assert(offsetof(BossParam, bloodParams) == 0x8);
static_assert(offsetof(BossParam, bloodCount) == 0x20);
static_assert(sizeof(BossParam) == 0x24);

}  // namespace gamecore

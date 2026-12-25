#pragma once
#include <cstdint>
#include <cstddef>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../boss/boss_chara_work_struct.h"

// Unknown GAMECORE functions in 0x40137xxx range

namespace gamecore {
void _gameIWorkSet(int32_t index, int32_t value);  // GAMECORE 0x40113008
}

// Exact port of calculateEntryWeights (RETAIL GAMECORE 0x4013C238)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40137130 -- weak-point records are 0x58 bytes (flags +0x28, weights +0x14/+0x18/+0x1C), save area at +0xE8, game I-work 14
// UPGRADED: mods -- calculateEntryWeights is hookable
inline void calculateEntryWeights(::gamecore::BossWork* bossWork, int64_t hasEntry) {
    AOM_MOD_HOOK(calculateEntryWeights, bossWork, hasEntry);
    using ::gamecore::BossPartsDamage;
    float normal_total = 0.0f;
    float special_total = 0.0f;
    float previous_total = bossWork->maxLife;
    float scaled_total = previous_total * 0.39999998f;

    if (hasEntry == 0) {
        std::memset(::kernel::ps2mem::ps2ptr<::gamecore::BossSaveArea>(bossWork->saveArea)->parts, 0,
                    static_cast<uint32_t>(bossWork->partCount << 3));
        ::gamecore::_gameIWorkSet(14, -1);
    }

    int32_t count = bossWork->partCount;
    BossPartsDamage* const entries = bossWork->partDefs.get();

    for (int32_t i = 0; i < count; ++i) {
        const BossPartsDamage* const entry = entries + i;
        uint64_t flags = entry->weakAttr;
        if ((flags & ::manager::kCollisionAttrWeakMask) == 0) {
            normal_total += entry->lifeWeight;
        } else {
            special_total += entry->vitalLife;
        }
    }

    if (special_total < previous_total) {
        bossWork->maxLife = special_total;
    }

    for (int32_t i = 0; i < bossWork->partCount; ++i) {
        BossPartsDamage* const entry = bossWork->partDefs.get() + i;
        uint64_t flags = entry->weakAttr;
        if ((flags & ::manager::kCollisionAttrWeakMask) == 0) {
            if (0.0f < normal_total) {
                entry->maxLife = scaled_total * (::vu0::ps2_div(entry->lifeWeight, normal_total));
            } else {
                entry->maxLife = 0.0f;
            }
        } else {
            entry->maxLife = entry->vitalLife;
        }
    }
}

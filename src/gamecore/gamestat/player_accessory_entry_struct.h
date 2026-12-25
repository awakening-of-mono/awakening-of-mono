#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// A 16-byte row of the playerAccessorySetA/B tables: gStatLoadPlayerAccessories steps them by 16 and stops on
// the first row whose omake select flag is set or zero; playerAccessoryCurA/CurB point at the row chosen.
struct PlayerAccessoryEntry {      // guess
    std::int32_t omakeSelectFlag;  // guess
    std::int32_t stageCore;        // guess
    float damageRatioToPlayer;     // guess
    float damageRatioToBoss;       // guess
};
static_assert(offsetof(PlayerAccessoryEntry, omakeSelectFlag) == 0x0);
static_assert(offsetof(PlayerAccessoryEntry, stageCore) == 0x4);
static_assert(offsetof(PlayerAccessoryEntry, damageRatioToPlayer) == 0x8);
static_assert(offsetof(PlayerAccessoryEntry, damageRatioToBoss) == 0xC);
static_assert(sizeof(PlayerAccessoryEntry) == 0x10);

}  // namespace gamecore

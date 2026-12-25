#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// One row of SH_ItemMenuDEFAULT, stride 0x20 (`addiu s2,s2,32` at 0x401C56E0).
struct ItemMenu {
    std::uint8_t pad00[0x4];
    std::uint32_t nameHash;           // guess
    std::uint32_t hardNameHash;       // guess
    std::uint32_t partsDefValue;      // guess
    std::uint32_t hardPartsDefValue;  // guess
    std::uint8_t pad14[0x4];
    std::int32_t flagId;       // guess
    std::uint32_t weaponLink;  // guess
};
static_assert(offsetof(ItemMenu, nameHash) == 0x04);
static_assert(offsetof(ItemMenu, hardNameHash) == 0x08);
static_assert(offsetof(ItemMenu, partsDefValue) == 0x0C);
static_assert(offsetof(ItemMenu, hardPartsDefValue) == 0x10);
static_assert(offsetof(ItemMenu, flagId) == 0x18);
static_assert(offsetof(ItemMenu, weaponLink) == 0x1C);
static_assert(sizeof(ItemMenu) == 0x20);

// One row of SH_TimeAttackItemListDEFAULT, stride 0x14 (checkTimeAttackCompletion).
struct TimeAttackItemListEntry {
    std::uint32_t flagId;                         // guess
    ::kernel::ps2mem::BackRef<void> charDef;      // guess
    std::uint32_t hardFlagId;                     // guess
    ::kernel::ps2mem::BackRef<void> hardCharDef;  // guess
    std::uint32_t
        gameObjectStatus;  // the SH_GameObjectStatusDEFAULT row, stored by time_attack_init_gstat_adrs  // guess
};
static_assert(offsetof(TimeAttackItemListEntry, flagId) == 0x00);
static_assert(offsetof(TimeAttackItemListEntry, charDef) == 0x04);
static_assert(offsetof(TimeAttackItemListEntry, hardFlagId) == 0x08);
static_assert(offsetof(TimeAttackItemListEntry, hardCharDef) == 0x0C);
static_assert(offsetof(TimeAttackItemListEntry, gameObjectStatus) == 0x10);
static_assert(sizeof(TimeAttackItemListEntry) == 0x14);

}  // namespace gamecore

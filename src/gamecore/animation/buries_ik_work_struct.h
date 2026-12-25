#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// One 0x20-byte option-node entry of the buries IK work (getSizeBuriesIKWork: count * 32 + 16).
// initBuriesIKWork zeroes +0x10..+0x18; nothing reads them.
struct BuriesIkEntry {  // guess
    std::uint8_t pad00[0x10];
    std::uint32_t unused_10;  // only zeroed
    std::uint32_t unused_14;  // only zeroed
    std::uint32_t unused_18;  // only zeroed
    std::uint8_t pad1C[0x4];
};
static_assert(offsetof(BuriesIkEntry, unused_10) == 0x10);
static_assert(offsetof(BuriesIkEntry, unused_14) == 0x14);
static_assert(offsetof(BuriesIkEntry, unused_18) == 0x18);
static_assert(sizeof(BuriesIkEntry) == 0x20);

// The buries IK work header: a pointer to its own entry array (+0x10) and the option-node count.
struct BuriesIkWork {                                // guess
    ::kernel::ps2mem::Ptr32<BuriesIkEntry> entries;  // guess
    std::int32_t entryCount;                         // GetCharacterClassInitParamNbOptionNodes  // guess
    std::uint8_t pad08[0x8];
    BuriesIkEntry entryArray[1];  // entryCount entries  // guess
};
static_assert(offsetof(BuriesIkWork, entries) == 0x0);
static_assert(offsetof(BuriesIkWork, entryCount) == 0x4);
static_assert(offsetof(BuriesIkWork, entryArray) == 0x10);

}  // namespace gamecore

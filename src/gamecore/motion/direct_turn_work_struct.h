#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The 0x20-byte block at PlayerWork::directTurn. DirectTurn_Reset is its only accessor, in the port and retail.
struct DirectTurnWork {  // guess
    std::uint8_t pad00[0x10];
    std::int32_t unused_10;  // only zeroed
    std::uint8_t unused_14;  // only zeroed
    std::uint8_t pad15[0xB];
};
static_assert(offsetof(DirectTurnWork, unused_10) == 0x10);
static_assert(offsetof(DirectTurnWork, unused_14) == 0x14);
static_assert(offsetof(DirectTurnWork, pad15) == 0x15);
static_assert(sizeof(DirectTurnWork) == 0x20);

}  // namespace gamecore

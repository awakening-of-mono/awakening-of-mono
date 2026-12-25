#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// One PSM row, 12 bytes: retail scales the format by 3 then 4 before the load.
struct TexPsmInfo {
    std::uint32_t pixelShift;  // guess
    std::uint32_t unused_04;   // static data, never read
    std::uint32_t unused_08;   // static data, never read
};

static_assert(sizeof(TexPsmInfo) == 0xC);
static_assert(offsetof(TexPsmInfo, pixelShift) == 0x00);
static_assert(offsetof(TexPsmInfo, unused_04) == 0x04);
static_assert(offsetof(TexPsmInfo, unused_08) == 0x08);

}  // namespace manager

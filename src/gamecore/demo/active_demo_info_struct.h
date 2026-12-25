#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The cell at cell::gamecore::activedemoInfo (retail: 0x10 bytes, id at +8, handle at +0xC).
struct ActiveDemoInfo {
    std::uint32_t flags;  // bit0 start, bit1 end, bit2 cancel
    std::uint8_t pad04[0x4];
    std::uint32_t demoId;  // the demo id, also read as its stage
    std::int32_t handle;   // the demo task handle
};
static_assert(offsetof(ActiveDemoInfo, flags) == 0x0);
static_assert(offsetof(ActiveDemoInfo, pad04) == 0x4);
static_assert(offsetof(ActiveDemoInfo, demoId) == 0x8);
static_assert(offsetof(ActiveDemoInfo, handle) == 0xC);
static_assert(sizeof(ActiveDemoInfo) == 0x10);

}  // namespace gamecore

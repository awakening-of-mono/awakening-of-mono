#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/pad/ios_pad_data_struct.h"

namespace manager {

// One port's block of padManagerData (0x1F30 = 2 x 0xF98; FlushPadHistory loops to +0x1F30 by 0xF98).
// The per-button tables are indexed by the bit number; stickStableFrames has one entry per stick byte.
struct PadManagerChannel {
    ::kernel::IosPadData state;         // guess
    ::kernel::IosPadData history[30];   // guess
    std::uint32_t holdFrames[32];       // guess
    std::uint32_t maxHoldFrames[32];    // guess
    std::int32_t stickStableFrames[4];  // guess
};
static_assert(offsetof(PadManagerChannel, state) == 0x00);
static_assert(offsetof(PadManagerChannel, history) == 0x78);
static_assert(offsetof(PadManagerChannel, holdFrames) == 0xE88);
static_assert(offsetof(PadManagerChannel, maxHoldFrames) == 0xF08);
static_assert(offsetof(PadManagerChannel, stickStableFrames) == 0xF88);
static_assert(sizeof(PadManagerChannel) == 0xF98);

}  // namespace manager

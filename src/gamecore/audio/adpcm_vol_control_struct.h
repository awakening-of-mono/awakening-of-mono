#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A record of the adpcm-volume-control sheet (_AdpcmVolControl, 0x2C): the volume curve a playing AdpcmOrient
// references at +0x2C. The channel's state-4 tick scales volume by the player's distance between nearDist and
// farDist (distance mode 0), then by each condition's scale when it holds.
struct AdpcmVolControlCondition {               // guess
    ::kernel::ps2mem::BackRef<void> condition;  // guess
    float scale;                                // guess
};
static_assert(sizeof(AdpcmVolControlCondition) == 0x8);

struct AdpcmVolControl {
    std::int32_t distanceMode;               // guess
    std::int32_t volume;                     // guess
    float volRate;                           // guess
    float nearDist;                          // guess
    float farDist;                           // guess
    AdpcmVolControlCondition conditions[3];  // guess
};
static_assert(offsetof(AdpcmVolControl, distanceMode) == 0x0);
static_assert(offsetof(AdpcmVolControl, volume) == 0x4);
static_assert(offsetof(AdpcmVolControl, volRate) == 0x8);
static_assert(offsetof(AdpcmVolControl, nearDist) == 0xC);
static_assert(offsetof(AdpcmVolControl, farDist) == 0x10);
static_assert(offsetof(AdpcmVolControl, conditions) == 0x14);
static_assert(sizeof(AdpcmVolControl) == 0x2C);

}  // namespace gamecore

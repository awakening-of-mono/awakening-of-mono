#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The work GAMEUTIL_constructor_position_filter builds and GAMEUTIL_doit_position_filter steps: the latest position,
// the one before it, whether the last step moved it, and the distance a step must reach to count.
struct PositionFilter {
    float current[4];
    float previous[4];
    std::int32_t moved;
    float threshold;
};
static_assert(offsetof(PositionFilter, previous) == 0x10);
static_assert(offsetof(PositionFilter, moved) == 0x20);
static_assert(offsetof(PositionFilter, threshold) == 0x24);
static_assert(sizeof(PositionFilter) == 0x28);

}  // namespace gamecore

#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// One 0x30-byte record of a path point array (getPointData: array + 0x10 + index * 0x30).
struct PathPointData {        // guess
    float pos[4];             // guess
    std::uint32_t lineCount;  // entries of its getConnectLineArray list  // guess
    std::uint8_t pad14[0x4];
    std::uint32_t routeFlags;  // bit 0 normal route, bit 1 forced route  // guess
    std::int16_t eventId;      // guess
    std::uint8_t pad1E[0x12];
};
static_assert(offsetof(PathPointData, pos) == 0x0);
static_assert(offsetof(PathPointData, lineCount) == 0x10);
static_assert(offsetof(PathPointData, routeFlags) == 0x18);
static_assert(offsetof(PathPointData, eventId) == 0x1C);
static_assert(sizeof(PathPointData) == 0x30);

// One 0x30-byte record of a path line array (getLineData: array + 0x10 + index * 0x30).
struct PathLineData {  // guess
    std::uint8_t pad00[0x8];
    std::uint32_t routeFlags;  // bit 0 normal route, bit 1 forced route, bit 2 closed  // guess
    std::uint8_t pad0C[0x24];
};
static_assert(offsetof(PathLineData, routeFlags) == 0x8);
static_assert(sizeof(PathLineData) == 0x30);

}  // namespace gamecore

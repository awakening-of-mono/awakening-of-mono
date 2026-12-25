#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The file loadPathData reads. Each word is the byte offset of a sub-header from the file start, 0 when
// absent; the field names are the retail get<Name>DataHeader getters'. No size.
struct PathData {
    std::uint8_t pad00[0x8];
    std::int32_t pointDataHeader;
    std::int32_t lineDataHeader;
    std::int32_t rootDataHeader;
    std::int32_t goalDataHeader;
    std::int32_t subDataHeader;
    std::uint8_t pad1C[0x4];
    std::int32_t interestDataHeader;
    std::int32_t deadDataHeader;
    std::int32_t layoutDataHeader;
};
static_assert(offsetof(PathData, pointDataHeader) == 0x08);
static_assert(offsetof(PathData, lineDataHeader) == 0x0C);
static_assert(offsetof(PathData, rootDataHeader) == 0x10);
static_assert(offsetof(PathData, goalDataHeader) == 0x14);
static_assert(offsetof(PathData, subDataHeader) == 0x18);
static_assert(offsetof(PathData, interestDataHeader) == 0x20);
static_assert(offsetof(PathData, deadDataHeader) == 0x24);
static_assert(offsetof(PathData, layoutDataHeader) == 0x28);

}  // namespace manager

#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"
#include "../../kernel/memory/ps2_memory.h"

namespace gamecore {

// The record pathData points at; areaType is the id getPointDataByAreaIdx matches.
struct PathDataHead {     // guess
    std::uint32_t magic;  // guess
    std::uint8_t pad04[0x18];
    std::int32_t areaType;  // guess
};
static_assert(offsetof(PathDataHead, magic) == 0x0);
static_assert(offsetof(PathDataHead, areaType) == 0x1C);

// One 36-byte entry of PathInfo::rec00.
struct PathAreaInfo {                                        // guess
    ::kernel::ps2mem::Ptr32<PathDataHead> pathData;          // guess
    ::kernel::ps2mem::Ptr32<std::uint32_t> pointDataHeader;  // guess
    ::kernel::ps2mem::Ptr32<std::uint32_t> lineDataHeader;   // guess
    ::kernel::ps2mem::Ptr32<std::uint32_t> rootDataHeader;   // guess
    ::kernel::ps2mem::Ptr32<std::uint32_t> goalDataHeader;   // guess
    ::kernel::ps2mem::Ptr32<std::uint32_t> subDataHeader;    // guess
    std::int32_t interestDataHeader;                         // guess
    ::kernel::ps2mem::Ptr32<std::uint32_t> deadDataHeader;   // guess
    std::int32_t layoutDataHeader;                           // guess
};
static_assert(offsetof(PathAreaInfo, pathData) == 0x0);
static_assert(offsetof(PathAreaInfo, pointDataHeader) == 0x4);
static_assert(offsetof(PathAreaInfo, lineDataHeader) == 0x8);
static_assert(offsetof(PathAreaInfo, rootDataHeader) == 0xC);
static_assert(offsetof(PathAreaInfo, goalDataHeader) == 0x10);
static_assert(offsetof(PathAreaInfo, subDataHeader) == 0x14);
static_assert(offsetof(PathAreaInfo, interestDataHeader) == 0x18);
static_assert(offsetof(PathAreaInfo, deadDataHeader) == 0x1C);
static_assert(offsetof(PathAreaInfo, layoutDataHeader) == 0x20);
static_assert(sizeof(PathAreaInfo) == 0x24);

// One record of pathAreaTable: getPathInfo returns table + index * 152, and four records end at the next cell.
struct PathInfo {
    PathAreaInfo rec00[4];
    std::int32_t entryCount;  // guess
    std::int32_t pointTotal;  // guess
};

static_assert(sizeof(PathInfo) == 0x98);
static_assert(offsetof(PathInfo, rec00) == 0x00);
static_assert(offsetof(PathInfo, entryCount) == 0x90);
static_assert(offsetof(PathInfo, pointTotal) == 0x94);

}  // namespace gamecore

inline ::gamecore::PathInfo* pathAreaTable() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::PathInfo>(cell::gamecore::pathAreaTable);
}

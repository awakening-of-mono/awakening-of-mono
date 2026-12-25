#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The stream descriptor sheetFileRead advances: sheetFileMapLoadCallback builds it at s8+32.
struct SheetStreamDesc {   // guess
    std::uint32_t stream;  // guess
    std::uint32_t size;    // guess
    std::uint32_t cursor;  // guess
};
static_assert(offsetof(SheetStreamDesc, stream) == 0x0);
static_assert(offsetof(SheetStreamDesc, size) == 0x4);
static_assert(offsetof(SheetStreamDesc, cursor) == 0x8);

// The 16-byte argument block a sheet file loader gets as a0 (sheetFileMapLoadCallback builds it at s8+48 / s8+80):
// sheetFileRead reads the stream descriptor, sheetFileGetDataAdrs the sheet and the record index.
struct SheetFileLoadArg {      // guess
    std::uint32_t streamDesc;  // a SheetStreamDesc  // guess
    std::uint32_t sheet;       // a SheetHeader  // guess
    std::int32_t index;        // guess
    std::uint32_t fieldOffset;  // SheetTypeEntry::fieldOffset (sheetFileLoadStream)  // guess
};
static_assert(offsetof(SheetFileLoadArg, streamDesc) == 0x0);
static_assert(offsetof(SheetFileLoadArg, sheet) == 0x4);
static_assert(offsetof(SheetFileLoadArg, index) == 0x8);
static_assert(offsetof(SheetFileLoadArg, fieldOffset) == 0xC);
static_assert(sizeof(SheetFileLoadArg) == 0x10);

}  // namespace manager

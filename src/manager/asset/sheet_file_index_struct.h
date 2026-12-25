#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// One 12-byte entry of the sub-table sheetFsInit reads after each file index entry.
struct SheetFileSubEntry {  // guess
    std::uint8_t pad00[0x8];
    std::int32_t segIndex;  // what sheetFsGetStageTexSegIndex returns  // guess
};
static_assert(offsetof(SheetFileSubEntry, segIndex) == 0x8);
static_assert(sizeof(SheetFileSubEntry) == 0xC);

// sheetFileIndex: fileCount entries of 12 bytes, built by sheetFsInit.
struct SheetFileIndexEntry {   // guess
    std::int32_t fileId;       // copied from the file table entry's word 0  // guess
    std::int32_t subCount;     // guess
    std::uint32_t subEntries;  // subCount SheetFileSubEntry  // guess
};
static_assert(offsetof(SheetFileIndexEntry, fileId) == 0x0);
static_assert(offsetof(SheetFileIndexEntry, subCount) == 0x4);
static_assert(offsetof(SheetFileIndexEntry, subEntries) == 0x8);
static_assert(sizeof(SheetFileIndexEntry) == 0xC);

}  // namespace manager

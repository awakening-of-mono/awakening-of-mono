#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// SheetFsKey::type, as the two retail key builders set it. Types 3 and 4 (48-byte descriptors, one sector per
// language) have no builder; the retail NICO.DAT index carries no special-fs table to tell them apart.
enum SheetFsKeyType : std::int8_t {
    kSheetFsKeyStageSegment = 0,  // sheetFsLoadSegmentIndex, name "stage"
    kSheetFsKeySegment = 1,       // sheetFsLoadSegmentIndex, any other name
    kSheetFsKeyMap = 2,           // sheetFsLoadMap
};

// The 8-byte key sheetFsFindDescriptorByKey matches: the callers build it on the frame (type 2: data/block type and
// the quality index; types 0/1: the segment index).
struct SheetFsKey {           // guess
    std::int8_t type;         // guess
    std::uint8_t dataType;    // guess
    std::uint8_t blockType;   // guess
    std::uint8_t subKey;      // guess
    std::int16_t segIndex;    // guess
    std::int16_t qualityIdx;  // guess
};
static_assert(offsetof(SheetFsKey, type) == 0x0);
static_assert(offsetof(SheetFsKey, dataType) == 0x1);
static_assert(offsetof(SheetFsKey, blockType) == 0x2);
static_assert(offsetof(SheetFsKey, subKey) == 0x3);
static_assert(offsetof(SheetFsKey, segIndex) == 0x4);
static_assert(offsetof(SheetFsKey, qualityIdx) == 0x6);
static_assert(sizeof(SheetFsKey) == 0x8);

// One descriptor of the sheetFsSpecialFs table: 0x30 bytes for the language types 3/4 (one sector per
// sheetFsLanguageCode), 0x10 for the rest (sectors[0] only).
struct SheetFsDescriptor {  // guess
    SheetFsKey key;         // guess
    struct {
        std::int32_t sector;  // guess
        std::uint8_t pad04[0x4];
    } sectors[5];  // guess
};
static_assert(offsetof(SheetFsDescriptor, key) == 0x0);
static_assert(offsetof(SheetFsDescriptor, sectors) == 0x8);
static_assert(sizeof(SheetFsDescriptor) == 0x30);

// The table sheetFsSpecialFs returns.
struct SheetFsDescTable {  // guess
    std::uint8_t pad00[0x4];
    std::int32_t count;         // guess
    std::uint32_t descriptors;  // guess
};
static_assert(offsetof(SheetFsDescTable, count) == 0x4);
static_assert(offsetof(SheetFsDescTable, descriptors) == 0x8);

}  // namespace manager

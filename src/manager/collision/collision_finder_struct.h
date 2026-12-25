#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// Size: CopyCollisionFinder copies 0x14 bytes, InitialCollisionFinder is 0x14, and the cloth chain's next member
// follows at finder + 0x14. Entries are 8 bytes, two-way links 12.
namespace manager {

struct CollisionFinder {
    std::int32_t entryCount;
    std::int32_t capacity;  // guess
    std::int32_t relyNumber;
    ::kernel::ps2mem::Ptr32<std::uint8_t> entryArray;
    ::kernel::ps2mem::Ptr32<std::uint8_t> twoWayLinkArray;
};
static_assert(offsetof(CollisionFinder, entryCount) == 0x0);
static_assert(offsetof(CollisionFinder, capacity) == 0x4);
static_assert(offsetof(CollisionFinder, relyNumber) == 0x8);
static_assert(offsetof(CollisionFinder, entryArray) == 0xC);
static_assert(offsetof(CollisionFinder, twoWayLinkArray) == 0x10);
static_assert(sizeof(CollisionFinder) == 0x14);

// One 8-byte entryArray element: the object and its packed surface word (bits 0-23 the surface, 24-30 the
// node, bit 31 node-local), as clipTestsEdgeIntersect and MakeCollisionPointCollisionInfo decode it.
struct CollisionFinderEntry {    // guess
    std::int32_t object;         // guess
    std::int32_t packedSurface;  // guess
};
static_assert(offsetof(CollisionFinderEntry, object) == 0x0);
static_assert(offsetof(CollisionFinderEntry, packedSurface) == 0x4);
static_assert(sizeof(CollisionFinderEntry) == 0x8);

}  // namespace manager

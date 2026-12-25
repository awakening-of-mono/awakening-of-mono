#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// InitCollisionEdgeLinkDB allocates the header (0x30, 16-aligned) and numEdges * 0x14 of entries.
namespace manager {

struct CollisionEdgeLinkEntry {     // guess
    std::int32_t layoutObj;         // guess
    std::int32_t packedSurface;     // guess
    std::int32_t edgeIndex;         // guess
    std::int32_t vertex0LinkEntry;  // guess
    std::int32_t vertex1LinkEntry;  // guess
};
static_assert(offsetof(CollisionEdgeLinkEntry, layoutObj) == 0x0);
static_assert(offsetof(CollisionEdgeLinkEntry, packedSurface) == 0x4);
static_assert(offsetof(CollisionEdgeLinkEntry, edgeIndex) == 0x8);
static_assert(offsetof(CollisionEdgeLinkEntry, vertex0LinkEntry) == 0xC);
static_assert(offsetof(CollisionEdgeLinkEntry, vertex1LinkEntry) == 0x10);
static_assert(sizeof(CollisionEdgeLinkEntry) == 0x14);

struct CollisionEdgeLinkDB {
    float vWallDirection[4];  // guess
    union {
        std::int32_t capacityWord;  // InitCollisionEdgeLinkDB stores numEdges as a word, over the +0x12 byte
        struct {
            std::int16_t capacity;       // the collect callbacks read lh  // guess
            std::uint8_t collectStatus;  // SetCollisionEdgeLinkDBFinderCollectStatus sb a2  // guess
            std::uint8_t pad13[0x1];
        };
    };
    std::int32_t planeSource;   // 0: collisionMultiDepSurfBoundary clips against vWallDirection  // guess
    float planeOffset;          // collisionMultiDepSurfBoundary scales the clip plane normal by it  // guess
    std::uint32_t collectFunc;  // a PS2 code address, installed by SetCollisionEdgeLinkDBFinderCollectStatus // guess
    std::int32_t entryCount;    // guess
    ::kernel::ps2mem::Ptr32<CollisionEdgeLinkEntry> entries;  // guess
    std::uint8_t pad28[0x8];
};
static_assert(offsetof(CollisionEdgeLinkDB, vWallDirection) == 0x0);
static_assert(offsetof(CollisionEdgeLinkDB, capacityWord) == 0x10);
static_assert(offsetof(CollisionEdgeLinkDB, capacity) == 0x10);
static_assert(offsetof(CollisionEdgeLinkDB, collectStatus) == 0x12);
static_assert(offsetof(CollisionEdgeLinkDB, planeSource) == 0x14);
static_assert(offsetof(CollisionEdgeLinkDB, planeOffset) == 0x18);
static_assert(offsetof(CollisionEdgeLinkDB, collectFunc) == 0x1C);
static_assert(offsetof(CollisionEdgeLinkDB, entryCount) == 0x20);
static_assert(offsetof(CollisionEdgeLinkDB, entries) == 0x24);
static_assert(sizeof(CollisionEdgeLinkDB) == 0x30);

}  // namespace manager

#pragma once

#include <cstddef>
#include <cstdint>

// Sizes: GetCollisionWorkSize is 0x90 + groups * 0x60, RelocateCollisionWork sets buf = work + 0x90 and steps the
// group array by 0x60; four ModifiedManagers fill one group, each next member 0x18 on.
namespace manager {

struct ModifiedManager {
    std::int32_t entryCount;  // guess
    std::int32_t unused_04;   // only zeroed (InitModifiedManager)
    std::int32_t modifiedFlags;  // guess
    std::int32_t indexWidth;     // guess
    std::int32_t entryIndices;   // guess
    std::int32_t elements;       // guess
};
static_assert(offsetof(ModifiedManager, entryCount) == 0x0);
static_assert(offsetof(ModifiedManager, unused_04) == 0x4);
static_assert(offsetof(ModifiedManager, modifiedFlags) == 0x8);
static_assert(offsetof(ModifiedManager, indexWidth) == 0xC);
static_assert(offsetof(ModifiedManager, entryIndices) == 0x10);
static_assert(offsetof(ModifiedManager, elements) == 0x14);
static_assert(sizeof(ModifiedManager) == 0x18);

struct CollisionWorkGroup {        // guess
    ModifiedManager vertexPoints;  // guess
    ModifiedManager vertexNormals;      // guess
    ModifiedManager surfacePlanes;      // guess
    ModifiedManager surfaceBoundaries;  // guess
};
static_assert(offsetof(CollisionWorkGroup, vertexPoints) == 0x0);
static_assert(offsetof(CollisionWorkGroup, vertexNormals) == 0x18);
static_assert(offsetof(CollisionWorkGroup, surfacePlanes) == 0x30);
static_assert(offsetof(CollisionWorkGroup, surfaceBoundaries) == 0x48);
static_assert(sizeof(CollisionWorkGroup) == 0x60);

struct LayoutCollisionWork {               // guess
    float moveBoundSphere[4];              // guess
    std::uint8_t twoWayLinkHeader10[0xC];  // InitTwoWayLink stores +0, +4, +8
    std::int32_t moveBoundSphereValid;     // guess
    std::int32_t collisionDepth;  // EntryObjectManagerCollisionGroup stores the group depth and sorts by it  // guess
    std::int32_t groups;                        // guess
    ModifiedManager multiDepVertexPoints;       // guess
    ModifiedManager multiDepVertexNormals;      // guess
    ModifiedManager multiDepSurfacePlanes;      // guess
    ModifiedManager multiDepSurfaceBoundaries;  // guess
    std::int32_t owner;                         // guess
    std::uint8_t pad8C[0x4];
};
static_assert(offsetof(LayoutCollisionWork, moveBoundSphere) == 0x0);
static_assert(offsetof(LayoutCollisionWork, twoWayLinkHeader10) == 0x10);
static_assert(offsetof(LayoutCollisionWork, moveBoundSphereValid) == 0x1C);
static_assert(offsetof(LayoutCollisionWork, collisionDepth) == 0x20);
static_assert(offsetof(LayoutCollisionWork, groups) == 0x24);
static_assert(offsetof(LayoutCollisionWork, multiDepVertexPoints) == 0x28);
static_assert(offsetof(LayoutCollisionWork, multiDepVertexNormals) == 0x40);
static_assert(offsetof(LayoutCollisionWork, multiDepSurfacePlanes) == 0x58);
static_assert(offsetof(LayoutCollisionWork, multiDepSurfaceBoundaries) == 0x70);
static_assert(offsetof(LayoutCollisionWork, owner) == 0x88);
static_assert(offsetof(LayoutCollisionWork, pad8C) == 0x8C);
static_assert(sizeof(LayoutCollisionWork) == 0x90);

}  // namespace manager

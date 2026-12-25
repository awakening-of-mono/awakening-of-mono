#pragma once

#include <cstddef>
#include <cstdint>
#include "../geometry/geometry_pointer_struct.h"

// ConstructorCollisionPoint clears 0x50 bytes; CopyCollisionPoint copies 0x40 + the quad at +0x40.
// InitCollisionWideAreaSearchInfo copies 0xF0; DebugTestWideAreaSearch passes +0xA0 to ClipCollisionDirect.
namespace manager {

struct CollisionPoint {
    GeometryPointer geometryPointer00;
    float hitPoint[4];  // guess
};
static_assert(offsetof(CollisionPoint, geometryPointer00) == 0x0);
static_assert(offsetof(CollisionPoint, hitPoint) == 0x40);
static_assert(sizeof(CollisionPoint) == 0x50);

// What ClipEdgeLinkDBFinder leaves in its workPt on a hit: collisionEdgeIntersectionTest stores the point
// (`sq v0,0(a0)`) and the plane (`sq v1,16(a0)`).
struct CollisionEdgeHit {
    float point[4];  // guess
    float plane[4];  // guess
};
static_assert(offsetof(CollisionEdgeHit, point) == 0x0);
static_assert(offsetof(CollisionEdgeHit, plane) == 0x10);
static_assert(sizeof(CollisionEdgeHit) == 0x20);

struct CollisionWideAreaSearchInfo {
    std::int32_t result;      // guess
    std::int32_t waitFrames;  // guess
    std::uint8_t pad08[0x18];
    GeometryPointer geometryPointer20;
    GeometryPointer geometryPointer60;
    CollisionPoint collisionPointA0;
};
static_assert(offsetof(CollisionWideAreaSearchInfo, result) == 0x0);
static_assert(offsetof(CollisionWideAreaSearchInfo, waitFrames) == 0x4);
static_assert(offsetof(CollisionWideAreaSearchInfo, geometryPointer20) == 0x20);
static_assert(offsetof(CollisionWideAreaSearchInfo, geometryPointer60) == 0x60);
static_assert(offsetof(CollisionWideAreaSearchInfo, collisionPointA0) == 0xA0);
static_assert(sizeof(CollisionWideAreaSearchInfo) == 0xF0);

}  // namespace manager

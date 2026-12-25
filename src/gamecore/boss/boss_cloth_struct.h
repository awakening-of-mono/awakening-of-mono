#pragma once

#include <cstddef>
#include <cstdint>

// The collider block the boss cloth exec functions build on their frame and pass to getClothDynamics as
// clothParams; minotaurClothConstraint / guardAClothConstraint step its colliders by 0x90.
namespace gamecore {

struct ClothCylinderCollider {  // guess
    float toWorld[4][4];        // guess
    float toLocal[4][4];        // guess
    float radiusSq;             // guess
    float zLimit;               // guess
    std::uint8_t pad88[0x8];
};
static_assert(offsetof(ClothCylinderCollider, toWorld) == 0x0);
static_assert(offsetof(ClothCylinderCollider, toLocal) == 0x40);
static_assert(offsetof(ClothCylinderCollider, radiusSq) == 0x80);
static_assert(offsetof(ClothCylinderCollider, zLimit) == 0x84);
static_assert(sizeof(ClothCylinderCollider) == 0x90);

struct ClothColliderSet {  // guess
    ClothCylinderCollider colliders[2];
    std::int32_t count;  // guess
    std::uint8_t pad124[0xC];
};
static_assert(offsetof(ClothColliderSet, colliders) == 0x0);
static_assert(offsetof(ClothColliderSet, count) == 0x120);
static_assert(sizeof(ClothColliderSet) == 0x130);

}  // namespace gamecore

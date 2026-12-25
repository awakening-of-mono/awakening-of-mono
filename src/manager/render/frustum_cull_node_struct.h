#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// One node of the array frustumCullBoundingBox walks: a child index selects base + index * 0x30. Offset names;
// the type name follows the function's invented name.
struct FrustumCullNode {       // guess
    float bboxMin[4];          // guess
    float bboxMax[4];          // guess
    std::int32_t childIndexA;  // guess
    std::int32_t childIndexB;  // guess
    std::uint8_t pad28[0x4];
    std::int32_t cullResult;  // guess
};
static_assert(offsetof(FrustumCullNode, bboxMin) == 0x00);
static_assert(offsetof(FrustumCullNode, bboxMax) == 0x10);
static_assert(offsetof(FrustumCullNode, childIndexA) == 0x20);
static_assert(offsetof(FrustumCullNode, childIndexB) == 0x24);
static_assert(offsetof(FrustumCullNode, pad28) == 0x28);
static_assert(offsetof(FrustumCullNode, cullResult) == 0x2C);
static_assert(sizeof(FrustumCullNode) == 0x30);

}  // namespace manager

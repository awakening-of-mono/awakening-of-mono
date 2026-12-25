#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The .bss cell playerDemoClothCollision: the nico_setPlayerDemoAdditionClothCollision* setters fill it and
// hand it to the demo cloth collision handlers as their argument.
struct PlayerDemoClothCollision {  // guess
    std::int32_t obj;              // GetLayoutClass's object  // guess
    float radius;                  // guess
};
static_assert(offsetof(PlayerDemoClothCollision, obj) == 0x0);
static_assert(offsetof(PlayerDemoClothCollision, radius) == 0x4);

}  // namespace gamecore

#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The 0x60 block GAMEUTIL_reset_collision_info clears (the camera blocks' collisionInfo arrays).
struct GameUtilCollisionInfo {  // guess
    std::int32_t status;        // cleared in the ConstructorCollisionDynamics delay slot  // guess
    std::uint8_t pad04[0xC];
    std::uint8_t collisionDynamics[0x30];  // ConstructorCollisionDynamics zeroes it  // guess
    float position[4];                     // reset to ZeroPoint  // guess
    float direction[4];                    // reset to ZeroVector  // guess
};
static_assert(offsetof(GameUtilCollisionInfo, status) == 0x0);
static_assert(offsetof(GameUtilCollisionInfo, collisionDynamics) == 0x10);
static_assert(offsetof(GameUtilCollisionInfo, position) == 0x40);
static_assert(offsetof(GameUtilCollisionInfo, direction) == 0x50);
static_assert(sizeof(GameUtilCollisionInfo) == 0x60);

}  // namespace manager

#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// One 0x20-byte entry of the GAMECORE table poseidon hands computePlayerMovementDirection
// (poseidonGp2AttainPosTable): the two root-point groups it applies to, then three [lo, hi] degree ranges.
// A lo word of 0xFFFFFFFF marks an unused range.
struct MovementDirectionRanges {    // guess
    std::uint32_t rootGroupIds[2];  // guess
    float degRanges[3][2];          // guess
};
static_assert(offsetof(MovementDirectionRanges, rootGroupIds) == 0x0);
static_assert(offsetof(MovementDirectionRanges, degRanges) == 0x8);
static_assert(sizeof(MovementDirectionRanges) == 0x20);

}  // namespace gamecore

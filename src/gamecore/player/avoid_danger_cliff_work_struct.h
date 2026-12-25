#pragma once

#include <cstddef>
#include <cstdint>
#include "../../manager/geometry/geometry_pointer_struct.h"

namespace gamecore {

// PlayerWork::avoidDangerCliffWork: player_initAvoidDangerCliffWork fills it, player_AvoidDangerCliff and
// player_HellDangerDetect probe from it, player_setDangerEdgePoint / player_setHellDangerPoint hand its two
// geometry pointers to the character root.
struct AvoidDangerCliffWork {  // guess
    std::uint32_t unused_00;   // only zeroed
    std::uint8_t pad04[0xC];
    ::manager::GeometryPointer edgePoint;  // the cliff ray hit  // guess
    float lastPos[4];                      // refreshed when the player moved; the hell-danger ray origin  // guess
    float hellDangerNormal[4];             // the negated hit normal  // guess
    ::manager::GeometryPointer hellDangerPoint;  // guess
};
static_assert(offsetof(AvoidDangerCliffWork, unused_00) == 0x0);
static_assert(offsetof(AvoidDangerCliffWork, edgePoint) == 0x10);
static_assert(offsetof(AvoidDangerCliffWork, lastPos) == 0x50);
static_assert(offsetof(AvoidDangerCliffWork, hellDangerNormal) == 0x60);
static_assert(offsetof(AvoidDangerCliffWork, hellDangerPoint) == 0x70);
static_assert(sizeof(AvoidDangerCliffWork) == 0xB0);

}  // namespace gamecore

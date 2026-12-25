#pragma once

#include <cstddef>
#include <cstdint>

// The records around initGeometryWorkBlock; the block it fills is SpecialEffectSysWork.
namespace gamecore {

// One of the seven sample records initGeometryWorkBlock clears, 0x20 apart.
struct GeometryWorkSample {  // guess
    float pos[4];    // guess
    float strength;  // guess
    float radius;    // guess
    std::uint8_t pad18[0x8];
};
static_assert(offsetof(GeometryWorkSample, pos) == 0x00);
static_assert(offsetof(GeometryWorkSample, strength) == 0x10);
static_assert(offsetof(GeometryWorkSample, radius) == 0x14);
static_assert(sizeof(GeometryWorkSample) == 0x20);

}  // namespace gamecore

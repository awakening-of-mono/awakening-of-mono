#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The block at +0 of lizardOrientBodyPart's frame that lizardProbeBodySurface fills through a3.
struct LizardSurfaceProbe {     // guess
    std::uint32_t parentIndex;  // guess
    std::uint32_t childIndex;   // guess
    std::int32_t hitKind;       // guess
    std::uint8_t pad0C[0x4];
    float parentPos[4];     // guess
    float nodePos[4];       // guess
    float childPos[4];      // guess
    float frameX[4];        // guess
    float frameY[4];        // guess
    float frameZ[4];        // guess
    float invFrameQuat[4];  // guess
    float frameQuat[4];     // guess
};
static_assert(offsetof(LizardSurfaceProbe, parentIndex) == 0x00);
static_assert(offsetof(LizardSurfaceProbe, childIndex) == 0x04);
static_assert(offsetof(LizardSurfaceProbe, hitKind) == 0x08);
static_assert(offsetof(LizardSurfaceProbe, parentPos) == 0x10);
static_assert(offsetof(LizardSurfaceProbe, nodePos) == 0x20);
static_assert(offsetof(LizardSurfaceProbe, childPos) == 0x30);
static_assert(offsetof(LizardSurfaceProbe, frameX) == 0x40);
static_assert(offsetof(LizardSurfaceProbe, frameY) == 0x50);
static_assert(offsetof(LizardSurfaceProbe, frameZ) == 0x60);
static_assert(offsetof(LizardSurfaceProbe, invFrameQuat) == 0x70);
static_assert(offsetof(LizardSurfaceProbe, frameQuat) == 0x80);

}  // namespace gamecore

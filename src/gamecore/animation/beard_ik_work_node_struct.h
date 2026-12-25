#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// One node of the beard IK work at CharacterClass::workModules[0]: stride 96 (`counter * 96`; initBeardIKWork clears ten
// of them from +0x3B0 stepping -0x60).
struct BeardIkWorkNode {        // guess
    float pos[4];               // guess
    float quat[4];              // guess
    float localQuat[4];         // guess
    float unused_30[4];         // written, never read
    float velocity[4];          // guess
    std::uint32_t initialized;  // guess
    std::uint8_t pad54[0xC];
};
static_assert(offsetof(BeardIkWorkNode, pos) == 0x00);
static_assert(offsetof(BeardIkWorkNode, quat) == 0x10);
static_assert(offsetof(BeardIkWorkNode, localQuat) == 0x20);
static_assert(offsetof(BeardIkWorkNode, unused_30) == 0x30);
static_assert(offsetof(BeardIkWorkNode, velocity) == 0x40);
static_assert(offsetof(BeardIkWorkNode, initialized) == 0x50);
static_assert(sizeof(BeardIkWorkNode) == 0x60);

// The sheet record MotIkCtrlWork::typeParameterRef resolves to; nico_BeardNext reads +0x00..+0x14. No size is proved.
struct BeardResourceRec {
    float maxAngleDeg;      // guess
    float pullScale;        // guess
    float childVelScale;    // guess
    float turnSpeedDeg;     // guess
    float parentRayLength;  // guess
    float worldRayLength;   // guess
};
static_assert(offsetof(BeardResourceRec, maxAngleDeg) == 0x00);
static_assert(offsetof(BeardResourceRec, pullScale) == 0x04);
static_assert(offsetof(BeardResourceRec, childVelScale) == 0x08);
static_assert(offsetof(BeardResourceRec, turnSpeedDeg) == 0x0C);
static_assert(offsetof(BeardResourceRec, parentRayLength) == 0x10);
static_assert(offsetof(BeardResourceRec, worldRayLength) == 0x14);

}  // namespace gamecore

#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The tail IK work (getSizeTailIKWork: 0x3D0) at CharacterClass::workModules[3], cleared by initTailIKWork and
// filled one node per call by nico_calcTailGenealogicalNodeHead/Next.
struct TailIKWork {
    float nodePos[20][4];       // guess
    float nodeQuat[20][4];      // guess
    float nodeWorldPos[20][4];  // guess
    std::int32_t chainStarted;  // guess
    std::int32_t blending;      // guess
    float blend;                // guess
    std::uint8_t pad3CC[0x4];
};
static_assert(offsetof(TailIKWork, nodePos) == 0x0);
static_assert(offsetof(TailIKWork, nodeQuat) == 0x140);
static_assert(offsetof(TailIKWork, nodeWorldPos) == 0x280);
static_assert(offsetof(TailIKWork, chainStarted) == 0x3C0);
static_assert(offsetof(TailIKWork, blending) == 0x3C4);
static_assert(offsetof(TailIKWork, blend) == 0x3C8);
static_assert(offsetof(TailIKWork, pad3CC) == 0x3CC);
static_assert(sizeof(TailIKWork) == 0x3D0);

}  // namespace gamecore

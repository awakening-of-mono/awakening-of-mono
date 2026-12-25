#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The object stagemanager_GetStageAlignParam returns.
struct StageAlignParam {
    std::uint8_t pad00[0x14];
    float chipWidth;   // guess
    float chipHeight;  // guess
    std::uint8_t pad1c[0x34 - 0x1C];
    std::int32_t chipCountX;  // guess
    std::int32_t chipCountZ;  // guess
    std::int32_t subDivX;     // guess
    std::int32_t subDivZ;     // guess
};

static_assert(offsetof(StageAlignParam, chipWidth) == 0x14);
static_assert(offsetof(StageAlignParam, chipHeight) == 0x18);
static_assert(offsetof(StageAlignParam, chipCountX) == 0x34);
static_assert(offsetof(StageAlignParam, chipCountZ) == 0x38);
static_assert(offsetof(StageAlignParam, subDivX) == 0x3C);
static_assert(offsetof(StageAlignParam, subDivZ) == 0x40);

}  // namespace gamecore

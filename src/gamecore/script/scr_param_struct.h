#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// A row of the scr_param sheet (_ScrParam, 0x8): one named script tuning value (ScrParam_bow_range, ...).
struct ScrParam {
    std::uint8_t pad00[0x4];
    float value;  // guess
};
static_assert(offsetof(ScrParam, value) == 0x4);
static_assert(sizeof(ScrParam) == 0x8);

}  // namespace gamecore

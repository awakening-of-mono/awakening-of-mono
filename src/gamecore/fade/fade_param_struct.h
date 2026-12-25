#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

struct FadeParam {
    float startTime;
    float endTime;
    float startValue;
    float targetValue;
    float currentValue;
    std::int32_t layer;  // the display-list layer
};
static_assert(offsetof(FadeParam, startTime) == 0x00);
static_assert(offsetof(FadeParam, endTime) == 0x04);
static_assert(offsetof(FadeParam, startValue) == 0x08);
static_assert(offsetof(FadeParam, targetValue) == 0x0C);
static_assert(offsetof(FadeParam, currentValue) == 0x10);
static_assert(offsetof(FadeParam, layer) == 0x14);
static_assert(sizeof(FadeParam) == 0x18);

}  // namespace gamecore

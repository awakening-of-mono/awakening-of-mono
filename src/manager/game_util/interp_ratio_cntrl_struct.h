#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The record behind the GAMEUTIL_*_interp_ratio_cntrl functions. The callers embed it in larger works, so no size.
struct InterpRatioCntrl {
    std::int32_t actInterpFlag;
    std::int32_t actMaxZeroClipFlag;
    std::uint8_t pad08[0x4];
    float timer;        // guess
    float ratio;        // guess
    float startTime;    // guess
    float duration;     // guess
    float extendScale;  // guess
};
static_assert(offsetof(InterpRatioCntrl, actInterpFlag) == 0x00);
static_assert(offsetof(InterpRatioCntrl, actMaxZeroClipFlag) == 0x04);
static_assert(offsetof(InterpRatioCntrl, timer) == 0x0C);
static_assert(offsetof(InterpRatioCntrl, ratio) == 0x10);
static_assert(offsetof(InterpRatioCntrl, startTime) == 0x14);
static_assert(offsetof(InterpRatioCntrl, duration) == 0x18);
static_assert(offsetof(InterpRatioCntrl, extendScale) == 0x1C);

// The record GAMEUTIL_reset_interp_value_cntrl writes. Offset names, no size.
struct InterpValueCntrl {
    float prevValue;     // guess
    float currentValue;  // guess
    float hopeValue;     // guess
};
static_assert(offsetof(InterpValueCntrl, prevValue) == 0x00);
static_assert(offsetof(InterpValueCntrl, currentValue) == 0x04);
static_assert(offsetof(InterpValueCntrl, hopeValue) == 0x08);

}  // namespace manager

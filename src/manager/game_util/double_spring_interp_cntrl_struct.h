#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

struct DoubleSpringInterpCntrl {
    float springRate1 = 0.0f;    // guess
    float maxStep1 = 0.0f;       // guess
    float springRate2 = 0.0f;    // guess
    float maxStep2 = 0.0f;       // guess
    float epsilon = 0.0f;        // guess
    std::int32_t valueMode = 0;  // guess
    float midValue = 0.0f;       // guess
    float value = 0.0f;          // guess
};
static_assert(offsetof(DoubleSpringInterpCntrl, springRate1) == 0x00);
static_assert(offsetof(DoubleSpringInterpCntrl, maxStep1) == 0x04);
static_assert(offsetof(DoubleSpringInterpCntrl, springRate2) == 0x08);
static_assert(offsetof(DoubleSpringInterpCntrl, maxStep2) == 0x0C);
static_assert(offsetof(DoubleSpringInterpCntrl, epsilon) == 0x10);
static_assert(offsetof(DoubleSpringInterpCntrl, valueMode) == 0x14);
static_assert(offsetof(DoubleSpringInterpCntrl, midValue) == 0x18);
static_assert(offsetof(DoubleSpringInterpCntrl, value) == 0x1C);
static_assert(sizeof(DoubleSpringInterpCntrl) == 0x20);

struct DoubleSpringInterpCntrl3D {
    float springParams[4] = {};       // springRate1, maxStep1, springRate2, maxStep2  // guess
    float threshold = 0.0f;           // guess
    std::int32_t valueModes[3] = {};  // guess
    float midValue[3] = {};           // guess
    float midValueW = 0.0f;           // the w lane of the midValue quad  // guess
    float value[3] = {};  // guess
    float valueW = 0.0f;  // the w lane of the value quad  // guess
};
static_assert(offsetof(DoubleSpringInterpCntrl3D, springParams) == 0x00);
static_assert(offsetof(DoubleSpringInterpCntrl3D, threshold) == 0x10);
static_assert(offsetof(DoubleSpringInterpCntrl3D, valueModes) == 0x14);
static_assert(offsetof(DoubleSpringInterpCntrl3D, midValue) == 0x20);
static_assert(offsetof(DoubleSpringInterpCntrl3D, midValueW) == 0x2C);
static_assert(offsetof(DoubleSpringInterpCntrl3D, value) == 0x30);
static_assert(offsetof(DoubleSpringInterpCntrl3D, valueW) == 0x3C);
static_assert(sizeof(DoubleSpringInterpCntrl3D) == 0x40);

}  // namespace manager

#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// Per-core DSP record, 24 bytes: Sg2DspEffectSetDepth indexes it with core * 3 << 3.
struct Sg2DspCoreParams {
    std::int32_t masterVolume;
    std::int32_t type;
    std::int32_t endAdr;
    std::int16_t depthL;  // guess
    std::int16_t depthR;  // guess
    std::int32_t delay;
    std::int32_t feedBack;
};

static_assert(sizeof(Sg2DspCoreParams) == 0x18);
static_assert(offsetof(Sg2DspCoreParams, masterVolume) == 0x00);
static_assert(offsetof(Sg2DspCoreParams, type) == 0x04);
static_assert(offsetof(Sg2DspCoreParams, endAdr) == 0x08);
static_assert(offsetof(Sg2DspCoreParams, depthL) == 0x0C);
static_assert(offsetof(Sg2DspCoreParams, depthR) == 0x0E);
static_assert(offsetof(Sg2DspCoreParams, delay) == 0x10);
static_assert(offsetof(Sg2DspCoreParams, feedBack) == 0x14);

}  // namespace kernel

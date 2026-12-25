#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// NICO type _BuriesParam (buries_param_def, 0x18, no refs): the type parameter nico_Meet2Main reads through
// MotIkCtrlWork::typeParameterRef: every nico_Meet2Main row of retail NICO.DAT (TORTOISE, KIRIN, YAMORI) names one.
struct BuriesParam {
    float probeUp;                         // the ground ray reaches this far above the tip  // guess
    float blendOutTime;                    // guess
    float probeDown;                       // and this far below it  // guess
    float turnLimitDeg;                    // degrees per second  // guess
    std::uint32_t noProbeWhenFlagged;      // skips the probe while the motion's flag bit 1 is set  // guess
    std::uint32_t useCharType15ColiGroup;  // else the boss collision group  // guess
};
static_assert(offsetof(BuriesParam, probeUp) == 0x0);
static_assert(offsetof(BuriesParam, blendOutTime) == 0x4);
static_assert(offsetof(BuriesParam, probeDown) == 0x8);
static_assert(offsetof(BuriesParam, turnLimitDeg) == 0xC);
static_assert(offsetof(BuriesParam, noProbeWhenFlagged) == 0x10);
static_assert(offsetof(BuriesParam, useCharType15ColiGroup) == 0x14);
static_assert(sizeof(BuriesParam) == 0x18);

}  // namespace gamecore

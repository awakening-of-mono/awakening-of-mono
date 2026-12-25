#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// A _MotSpdCtrlDef record (motion-speedctrl-def, 28 bytes, no refs); FastLegMoveData +8/+0xC point here.
struct MotSpdCtrlDef {
    float minAllowMaxSpeed;  // guess
    std::uint32_t word04;
    float speedAtMaxThreshold;  // guess
    float runMaxSpeed;          // guess
    std::uint32_t word10;
    std::uint32_t word14;
    std::uint32_t word18;
};
static_assert(offsetof(MotSpdCtrlDef, minAllowMaxSpeed) == 0x0);
static_assert(offsetof(MotSpdCtrlDef, word04) == 0x4);
static_assert(offsetof(MotSpdCtrlDef, speedAtMaxThreshold) == 0x8);
static_assert(offsetof(MotSpdCtrlDef, runMaxSpeed) == 0xC);
static_assert(offsetof(MotSpdCtrlDef, word10) == 0x10);
static_assert(offsetof(MotSpdCtrlDef, word14) == 0x14);
static_assert(offsetof(MotSpdCtrlDef, word18) == 0x18);
static_assert(sizeof(MotSpdCtrlDef) == 0x1C);

}  // namespace gamecore

#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The work the MotSpdCtrl_* functions step (the boss's is the cell bossMotSpdCtrl): a cosine dip of the
// character's motion play speed over 2*pi of phase, restored to savedSpeed when the phase runs out. config
// points at the motion's speed block (minimum speed, first-half and second-half times).
struct MotSpdCtrlWork {
    float phase;             // guess
    float savedSpeed;        // guess
    float restartSpeed;      // guess
    float scale;             // guess
    std::uint8_t active;     // guess
    std::uint8_t restarted;  // guess
    std::uint8_t pad12[0x2];
    std::int32_t config;  // guess
};
static_assert(offsetof(MotSpdCtrlWork, phase) == 0x0);
static_assert(offsetof(MotSpdCtrlWork, savedSpeed) == 0x4);
static_assert(offsetof(MotSpdCtrlWork, restartSpeed) == 0x8);
static_assert(offsetof(MotSpdCtrlWork, scale) == 0xC);
static_assert(offsetof(MotSpdCtrlWork, active) == 0x10);
static_assert(offsetof(MotSpdCtrlWork, restarted) == 0x11);
static_assert(offsetof(MotSpdCtrlWork, config) == 0x14);
static_assert(sizeof(MotSpdCtrlWork) == 0x18);

}  // namespace gamecore

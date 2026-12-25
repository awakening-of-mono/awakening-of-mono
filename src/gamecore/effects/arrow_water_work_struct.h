#pragma once

#include <cstddef>
#include <cstdint>
#include "discharge_work_struct.h"

// The 25-entry slot table steps by 20 in arrowWaterInit and arrowWaterMain.
namespace gamecore {

struct ArrowWaterSlot {       // guess
    std::int32_t enabled;     // guess
    std::int32_t wasEnabled;  // guess
    std::int32_t handle;      // guess
    float timer;              // guess
    std::int32_t onWater;     // guess
};
static_assert(offsetof(ArrowWaterSlot, enabled) == 0x0);
static_assert(offsetof(ArrowWaterSlot, wasEnabled) == 0x4);
static_assert(offsetof(ArrowWaterSlot, handle) == 0x8);
static_assert(offsetof(ArrowWaterSlot, timer) == 0xC);
static_assert(offsetof(ArrowWaterSlot, onWater) == 0x10);
static_assert(sizeof(ArrowWaterSlot) == 0x14);

// getSpecialEffectObjWork's block for the arrow-water effect; the particle table starts at +0x170.
struct ArrowWaterWork {
    ::kernel::ps2mem::Ptr32<SpecialEffectSysWork> sys;         // guess
    ::kernel::ps2mem::Ptr32<SpecialEffectParticle> particles;  // guess
    ::kernel::ps2mem::Ptr32<SpecialEffectNode> nodes;          // guess
    std::uint8_t pad0C[0x4];
    SpecialEffectSysWork sysWork;  // guess
    std::uint8_t pad164[0xC];
    SpecialEffectParticle particleTable[1];  // guess
};
static_assert(offsetof(ArrowWaterWork, sys) == 0x0);
static_assert(offsetof(ArrowWaterWork, particles) == 0x4);
static_assert(offsetof(ArrowWaterWork, nodes) == 0x8);
static_assert(offsetof(ArrowWaterWork, sysWork) == 0x10);
static_assert(offsetof(ArrowWaterWork, particleTable) == 0x170);

}  // namespace gamecore

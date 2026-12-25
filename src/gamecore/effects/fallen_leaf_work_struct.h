#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"
#include "discharge_work_struct.h"

namespace gamecore {

// fallenLeafInit's work: the block at +0x10 is what initGeometryWorkBlock fills, the particle array starts at +0x170
// and the timed node array follows the particles.
struct FallenLeafWork {
    ::kernel::ps2mem::Ptr32<SpecialEffectSysWork> sys;         // guess
    ::kernel::ps2mem::Ptr32<SpecialEffectParticle> particles;  // guess
    ::kernel::ps2mem::Ptr32<SpecialEffectNode> nodes;          // guess
    std::uint8_t pad0C[0x4];
    SpecialEffectSysWork sysWork;  // guess
    std::uint8_t pad164[0xC];
    SpecialEffectParticle particleTable[1];  // guess
};
static_assert(offsetof(FallenLeafWork, sys) == 0x00);
static_assert(offsetof(FallenLeafWork, particles) == 0x04);
static_assert(offsetof(FallenLeafWork, nodes) == 0x08);
static_assert(offsetof(FallenLeafWork, sysWork) == 0x10);
static_assert(offsetof(FallenLeafWork, particleTable) == 0x170);

}  // namespace gamecore

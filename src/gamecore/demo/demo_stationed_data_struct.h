#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of the demo_stationed sheet (_SDemoStationedData): the param a demo starter's script layout def names.
// The refs resolve to demo_stationed_mot_ori, demo_seq_def and stage rows.
struct SDemoStationedData {
    std::uint32_t name;                             // guess
    ::kernel::ps2mem::BackRef<void> motOrient;      // guess
    ::kernel::ps2mem::BackRef<void> firstSequence;  // guess
    ::kernel::ps2mem::BackRef<void> stage;          // guess
    float playSpeed;                                // guess
    std::uint32_t unused_14;                        // sheet data, never read
};
static_assert(offsetof(SDemoStationedData, name) == 0x0);
static_assert(offsetof(SDemoStationedData, motOrient) == 0x4);
static_assert(offsetof(SDemoStationedData, firstSequence) == 0x8);
static_assert(offsetof(SDemoStationedData, stage) == 0xC);
static_assert(offsetof(SDemoStationedData, playSpeed) == 0x10);
static_assert(offsetof(SDemoStationedData, unused_14) == 0x14);
static_assert(sizeof(SDemoStationedData) == 0x18);

}  // namespace gamecore

#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// NICO type _SDemoSequenceData (demo_seq_def, 0x14, refs +0x4/+0x8/+0xC/+0x10): DemoManWork::cutRec, a linked
// list of demo cuts that SDemoStationedData::firstSequence starts.
struct SDemoSequenceData {
    std::uint32_t word00;
    std::uint32_t motionListRef;  // the _SDemoMotionData rows averagePackedInt16Values sums  // guess
    std::uint32_t nextSequence;   // the cut that follows  // guess
    std::uint32_t ref0C;
    std::uint32_t stageRef;  // stagemanager_getStageNumberWithStageDataStrptr's argument  // guess
};
static_assert(offsetof(SDemoSequenceData, word00) == 0x0);
static_assert(offsetof(SDemoSequenceData, motionListRef) == 0x4);
static_assert(offsetof(SDemoSequenceData, nextSequence) == 0x8);
static_assert(offsetof(SDemoSequenceData, ref0C) == 0xC);
static_assert(offsetof(SDemoSequenceData, stageRef) == 0x10);
static_assert(sizeof(SDemoSequenceData) == 0x14);

}  // namespace gamecore

#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The demo manager's work: ScriptLayoutClass::work of the manager object (demoManStart, ForwardTime__DemoMan).
struct DemoManWork {
    std::int32_t state;               // guess
    std::int32_t bootRequest;         // guess
    std::int32_t bootReady;           // guess
    std::int32_t startRequest;        // guess
    std::int32_t endRequest;          // guess
    std::uint32_t scriptLayoutClass;  // initStageDataLoader  // guess
    std::uint32_t stationedDataRec;   // initStageDataLoader  // guess
    std::uint32_t cutRec;             // guess
    std::int32_t cutSegment1;         // guess
    float elapsedTime;                // guess
    float cutEndTime;                 // guess
    std::int32_t cutSegment2;         // guess
    float nextCutTime;                // guess
    float time;                       // guess
    float gameTime;                   // guess
    float frame;                      // guess
    float endTime;                    // guess
    std::int32_t startCount;          // guess
    std::uint32_t orientWork;         // guess
    std::int32_t orientCutIndex;      // guess
    std::int32_t loadedCutCount;      // guess
};
static_assert(offsetof(DemoManWork, state) == 0x00);
static_assert(offsetof(DemoManWork, bootRequest) == 0x04);
static_assert(offsetof(DemoManWork, bootReady) == 0x08);
static_assert(offsetof(DemoManWork, startRequest) == 0x0C);
static_assert(offsetof(DemoManWork, endRequest) == 0x10);
static_assert(offsetof(DemoManWork, scriptLayoutClass) == 0x14);
static_assert(offsetof(DemoManWork, stationedDataRec) == 0x18);
static_assert(offsetof(DemoManWork, cutRec) == 0x1C);
static_assert(offsetof(DemoManWork, cutSegment1) == 0x20);
static_assert(offsetof(DemoManWork, elapsedTime) == 0x24);
static_assert(offsetof(DemoManWork, cutEndTime) == 0x28);
static_assert(offsetof(DemoManWork, cutSegment2) == 0x2C);
static_assert(offsetof(DemoManWork, nextCutTime) == 0x30);
static_assert(offsetof(DemoManWork, time) == 0x34);
static_assert(offsetof(DemoManWork, gameTime) == 0x38);
static_assert(offsetof(DemoManWork, frame) == 0x3C);
static_assert(offsetof(DemoManWork, endTime) == 0x40);
static_assert(offsetof(DemoManWork, startCount) == 0x44);
static_assert(offsetof(DemoManWork, orientWork) == 0x48);
static_assert(offsetof(DemoManWork, orientCutIndex) == 0x4C);
static_assert(offsetof(DemoManWork, loadedCutCount) == 0x50);
static_assert(sizeof(DemoManWork) == 0x54);
// DemoManWork::state, the segment loader demo_common steps: 0 picks the next cut's stage (6 when it has none), 1 waits
// for the segment load, 2 waits for the cut to end, 3 has swapped to the next cut, 4 waits three frames, 5 unloads the
// previous segment. In 6 the cut's end sets endRequest.
enum DemoManState : std::int32_t {
    kDemoManLoadNext = 0,
    kDemoManLoading = 1,
    kDemoManLoaded = 2,
    kDemoManCutSwapped = 3,
    kDemoManSettle = 4,
    kDemoManUnloadPrev = 5,
    kDemoManLastCut = 6,
};

}  // namespace gamecore

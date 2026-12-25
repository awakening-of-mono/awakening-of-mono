#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// One {time, callback} pair of a cut record: aom_co_demoOrientBuildHelper calls each non-zero callback with time
// when the cut starts. Retail rows hold small code words (1, 2) in callback.
struct DemoCutTrigger {
    float time;              // guess
    std::uint32_t callback;  // guess
};
static_assert(offsetof(DemoCutTrigger, time) == 0x0);
static_assert(offsetof(DemoCutTrigger, callback) == 0x4);
static_assert(sizeof(DemoCutTrigger) == 0x8);

// NICO type _SDemoMotionData (demo_motion, 0x30, refs +0x4/+0x8/+0xC/+0x2C): the cut record a _DemoMotionOrient
// node refers to; the camera-orient task fires its +0x24 callback (aomcc_demo_cutCallback) once per cut.
struct SDemoMotionData {
    std::uint32_t unused_00;        // sheet data, never read
    std::uint32_t cameraMotionRef;  // the camera LWS motion aom_co_demoOrientBuildHelper boots  // guess
    std::uint32_t captionTableRef;  // DisplayCaptionTableChild's caption table  // guess
    std::uint32_t demoEffectRef;  // fsEffectManagerSetDemoParam's record  // guess
    DemoCutTrigger cutTriggers[2];  // guess
    float cutCallbackTime;          // seconds before the cut's end the callback fires  // guess
    std::uint32_t cutCallback;      // guess
    std::int32_t cutCallbackFired;  // guess
    std::uint32_t unused_2C;        // sheet ref, never resolved
};
static_assert(offsetof(SDemoMotionData, unused_00) == 0x0);
static_assert(offsetof(SDemoMotionData, cameraMotionRef) == 0x4);
static_assert(offsetof(SDemoMotionData, captionTableRef) == 0x8);
static_assert(offsetof(SDemoMotionData, demoEffectRef) == 0xC);
static_assert(offsetof(SDemoMotionData, cutTriggers) == 0x10);
static_assert(offsetof(SDemoMotionData, cutCallbackTime) == 0x20);
static_assert(offsetof(SDemoMotionData, cutCallback) == 0x24);
static_assert(offsetof(SDemoMotionData, cutCallbackFired) == 0x28);
static_assert(offsetof(SDemoMotionData, unused_2C) == 0x2C);
static_assert(sizeof(SDemoMotionData) == 0x30);

}  // namespace gamecore

#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// PlayDemoCameraOrient's 0x50 work (iosMallocAlign 0x50), the argument of aom_cameraOrientTask.
struct DemoCameraOrientWork {     // guess
    std::uint8_t group00[0x10];   // isysInitGroup's group header  // guess
    std::int32_t quat[4];         // copied from quatSrcPtr, handed to SetDemoMotionOrientInfo  // guess
    std::int32_t cameraObj;       // guess
    std::int32_t motoriRec;       // guess
    std::int32_t scriptObj;       // the child script object FinishDemoCameraOrient deletes  // guess
    std::int32_t lwsSlot;         // guess
    std::int32_t forwardPending;  // cleared once ForwardTime__DemoMan runs  // guess
    std::uint32_t demoWork;       // guess
    std::int32_t finished;        // set when GetDemoOrientNext runs out  // guess
    float clock;                  // guess
    std::int32_t cutCount;        // guess
    float speed;                  // guess
    std::uint8_t pad48[0x8];
};
static_assert(offsetof(DemoCameraOrientWork, group00) == 0x0);
static_assert(offsetof(DemoCameraOrientWork, quat) == 0x10);
static_assert(offsetof(DemoCameraOrientWork, cameraObj) == 0x20);
static_assert(offsetof(DemoCameraOrientWork, motoriRec) == 0x24);
static_assert(offsetof(DemoCameraOrientWork, scriptObj) == 0x28);
static_assert(offsetof(DemoCameraOrientWork, lwsSlot) == 0x2C);
static_assert(offsetof(DemoCameraOrientWork, forwardPending) == 0x30);
static_assert(offsetof(DemoCameraOrientWork, demoWork) == 0x34);
static_assert(offsetof(DemoCameraOrientWork, finished) == 0x38);
static_assert(offsetof(DemoCameraOrientWork, clock) == 0x3C);
static_assert(offsetof(DemoCameraOrientWork, cutCount) == 0x40);
static_assert(offsetof(DemoCameraOrientWork, speed) == 0x44);
static_assert(sizeof(DemoCameraOrientWork) == 0x50);

}  // namespace gamecore

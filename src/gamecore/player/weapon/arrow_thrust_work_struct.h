#pragma once

#include <cstddef>
#include <cstdint>
#include "../../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A `_SCRArrowThrustMotList` record (csv scr_arrowthrustmotlist, 0x14, ref 0): one motion and the frame window
// in which updateArrowThrustWork re-arms the thrust timer.
struct SCRArrowThrustMotList {
    ::kernel::ps2mem::BackRef<void> motionRef;  // matched against AnimationClass::curAnimation  // guess
    float intervalBase;                         // guess
    float intervalRandom;                       // scaled by iosGetRandom  // guess
    float startFrame;                           // guess
    float endFrame;                             // <= 0: open-ended  // guess
};
static_assert(offsetof(SCRArrowThrustMotList, motionRef) == 0x0);
static_assert(offsetof(SCRArrowThrustMotList, intervalBase) == 0x4);
static_assert(offsetof(SCRArrowThrustMotList, intervalRandom) == 0x8);
static_assert(offsetof(SCRArrowThrustMotList, startFrame) == 0xC);
static_assert(offsetof(SCRArrowThrustMotList, endFrame) == 0x10);
static_assert(sizeof(SCRArrowThrustMotList) == 0x14);

// createArrowThrustWork's 8 bytes (SCRDataCtrlWork::arrowThrustWork, HintWork +0x10).
struct ArrowThrustWork {   // guess
    std::int32_t motList;  // the SH_SCRArrowThrustMotList* sheet header  // guess
    float timer;           // guess
};
static_assert(offsetof(ArrowThrustWork, motList) == 0x0);
static_assert(offsetof(ArrowThrustWork, timer) == 0x4);
static_assert(sizeof(ArrowThrustWork) == 0x8);

}  // namespace gamecore

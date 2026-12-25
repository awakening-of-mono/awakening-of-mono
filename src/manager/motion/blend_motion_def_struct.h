#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// A row of the blend_mot_def sheet (_BlendMotionDef): one motion of a blend list, which runs until a row with an
// empty motionRef. getBlendBaseMotion picks the first row with flags bit 0 set; motionFloatFrameSkeletonFocus hands
// the ref at 4 to GetSkeletonFocusNode and reads flags bit 1.
struct BlendMotionDef {
    ::kernel::ps2mem::BackRef<void> motionRef;  // guess
    ::kernel::ps2mem::BackRef<void> skelFocusRef;  // guess
    std::uint32_t flags;  // guess
};
static_assert(offsetof(BlendMotionDef, motionRef) == 0x0);
static_assert(offsetof(BlendMotionDef, skelFocusRef) == 0x4);
static_assert(offsetof(BlendMotionDef, flags) == 0x8);
static_assert(sizeof(BlendMotionDef) == 0xC);

}  // namespace manager

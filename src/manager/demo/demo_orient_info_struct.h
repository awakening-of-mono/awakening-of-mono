#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// The cursor SetDemoMotionOrientInfo fills and GetDemoOrientNext advances by one 12-byte entry: the entry's position,
// the packed handle of the orient sheet and the current entry. CharacterClass carries one at demoOrientPos.
struct DemoOrientInfo {    // guess
    float pos[4];          // guess
    std::uint32_t handle;  // guess
    std::uint32_t entry;   // guess
};
static_assert(offsetof(DemoOrientInfo, pos) == 0x0);
static_assert(offsetof(DemoOrientInfo, handle) == 0x10);
static_assert(offsetof(DemoOrientInfo, entry) == 0x14);
static_assert(sizeof(DemoOrientInfo) == 0x18);

// A NICO.DAT demo_motion_orient record (`_DemoMotionOrient`, 12 bytes, ref at 0): one entry DemoOrientInfo::entry
// steps through. A duration of -2.0 marks an entry ExecLwsDemoOrientManagerObj skips to after a cut.
struct DemoMotionOrient {
    ::kernel::ps2mem::BackRef<void>
        motion;      // SetDemoMotionOrientInfo rejects the entry when it is unresolved  // guess
    float duration;  // guess
    std::uint8_t pad08[0x4];
};
static_assert(offsetof(DemoMotionOrient, motion) == 0x0);
static_assert(offsetof(DemoMotionOrient, duration) == 0x4);
static_assert(sizeof(DemoMotionOrient) == 0xC);

}  // namespace manager

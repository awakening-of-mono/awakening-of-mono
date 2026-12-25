#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// A NICO.DAT `_MotSyncDef` record (motion-sync-def, 0x4C by its type descriptor, refs 0 and 4 + 8k). findMotionSlotByKind
// matches the partner's motion against `motion` and returns the address of slots[kind].
namespace manager {

struct MotSyncDefSlot {                      // guess
    ::kernel::ps2mem::BackRef<void> motion;  // guess
    std::uint8_t loop;                       // resolveAndCopyMotionSlot wraps the frames instead of clamping  // guess
    std::uint8_t restartCrossfade;           // the kSyncModeAdd dispatch restarts the sync crossfade  // guess
    std::uint8_t pad06[0x2];
};
static_assert(offsetof(MotSyncDefSlot, motion) == 0x0);
static_assert(offsetof(MotSyncDefSlot, loop) == 0x4);
static_assert(offsetof(MotSyncDefSlot, restartCrossfade) == 0x5);
static_assert(sizeof(MotSyncDefSlot) == 0x8);

struct MotSyncDef {
    ::kernel::ps2mem::BackRef<void> motion;  // guess
    MotSyncDefSlot slots[9];                 // guess
};
static_assert(offsetof(MotSyncDef, motion) == 0x0);
static_assert(offsetof(MotSyncDef, slots) == 0x4);
static_assert(sizeof(MotSyncDef) == 0x4C);

}  // namespace manager

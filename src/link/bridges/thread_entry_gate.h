namespace gamecore {

// ============================================================================
// THREAD-ENTRY GATE: namespace/sig adapters and host equivalents for initializeGameSubsystems deps.
// ============================================================================

// (6) isysInitGroup (caller gamecore::(int)) -> KERNEL 0x40019BD8 (sh zero,0/2(a0)).
void isysInitGroup(int groupId) {
    ::kernel::isysInitGroup(static_cast<int32_t>(groupId));
}

}  // namespace gamecore

#include "../../gamecore/audio/create_bgm_thread.h"

namespace gamecore {

// Host fiber entry for resolveHostThreadEntry's st_activedemo case: demo_last_battle1 hands its
// sub-thread to st_activedemo with isysJumpSubThread.
void aom_hostEntry_st_activedemo(void* work) {
    st_activedemo(reinterpret_cast<uint32_t*>(work));
}
}  // namespace gamecore

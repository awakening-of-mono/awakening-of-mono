#pragma once
#include <cstdint>
#include "../motion/move_ctrl_work_struct.h"

// Exact port of clearBaseMoveTargetRef (PREVIEW GAMECORE 0x401F0F40), unnamed FUN_401f0f40
// Name invented: not in the binary
// UPGRADED: mods -- clearBaseMoveTargetRef is hookable
// +0x94 of the leg-control base-move work: the resolved packed ref fast_leg_ctrl_work_create.h stores.
inline void clearBaseMoveTargetRef(uint8_t* moveWork) {
    AOM_MOD_HOOK(clearBaseMoveTargetRef, moveWork);
    ::gamecore::SlowLegCtrlWork* const work = reinterpret_cast<::gamecore::SlowLegCtrlWork*>(moveWork);
    work->unused_94 = 0u;
}

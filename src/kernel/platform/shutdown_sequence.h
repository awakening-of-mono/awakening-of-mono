#pragma once

#include "../kernel_decls.h"
#include <intrin.h>

namespace kernel {

// Exact port of shutdownSequence (PREVIEW KERNEL 0x40006CB8), unnamed FUN_40006cb8:
// Name invented: not in the binary
// UPGRADED: mods -- shutdownSequence is hookable
inline void shutdownSequence() {
    AOM_MOD_HOOK(shutdownSequence);
    IosLoadIrxSimulation();
    initSound();
    iosMcInit();
    bootSchedulerThread();
    iosMouseInit();
    iosKeybdInit();
    IosCdvdManagerSimulation();
    iosDeleteThread(0);
}

}  // namespace kernel

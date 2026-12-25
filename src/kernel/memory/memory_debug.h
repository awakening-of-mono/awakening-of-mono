#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of addMemoryDebugCallback (PREVIEW KERNEL 0x40003EB8):
// UPGRADED: mods -- addMemoryDebugCallback is hookable
inline void addMemoryDebugCallback(void (*callback)(void*)) {
    AOM_MOD_HOOK(addMemoryDebugCallback, callback);
    ::ios::g_memoryDebugCallback = callback;
}

// Exact port of getMemorySafetyLockFlag (PREVIEW KERNEL 0x40003EC8):
// UPGRADED: mods -- getMemorySafetyLockFlag is hookable
inline int32_t& getMemorySafetyLockFlag() {
    AOM_MOD_HOOK(getMemorySafetyLockFlag);
    return *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::kernel::memorySafetyLockFlag));
}

}  // namespace kernel

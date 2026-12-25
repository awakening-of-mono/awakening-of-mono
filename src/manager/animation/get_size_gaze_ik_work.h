#pragma once

#include <cstdint>

namespace manager {

#ifndef MANAGER_GETSIZEGAZEIKWORK_DEFINED
#define MANAGER_GETSIZEGAZEIKWORK_DEFINED
// Exact port of getSizeGazeIKWork (RETAIL MANAGER 0x4023FA70)
// UPGRADED: mods -- getSizeGazeIKWork is hookable
inline int32_t getSizeGazeIKWork() {
    AOM_MOD_HOOK(getSizeGazeIKWork);
    return 0xc0;  // 192 bytes
}
#endif

}  // namespace manager

#include "animation.h"
// === end transitional wrapper ===

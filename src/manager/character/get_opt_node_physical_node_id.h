#pragma once

#include <cstdint>

namespace manager {

// Exact port of getoptnodephysicalnodeid (PREVIEW MANAGER 0x40243f90):
// UPGRADED: mods -- getoptnodephysicalnodeid is hookable
inline int32_t getoptnodephysicalnodeid(int32_t unused, int32_t nodeType, int32_t nodePtr, int32_t index) {
    AOM_MOD_HOOK(getoptnodephysicalnodeid, unused, nodeType, nodePtr, index);
    if (nodePtr == 0)
        return -1;                       // 40093fa0 beq a2,zero
    int32_t offsetPtr = nodePtr + 0x50;  // 40093fa4 addiu a1,a2,80
    if (offsetPtr == 0)
        return -1;  // 40093fa8 beql a1,zero
    return GetOptionNodePhysicalNodeId(nodeType, offsetPtr, index);
}

}  // namespace manager

#include "set_inertia_rot_interp_mode.h"

#include "character_obj.h"

#include "character_class.h"
#include "../motion/motion_includes.h"
// === end transitional wrapper ===

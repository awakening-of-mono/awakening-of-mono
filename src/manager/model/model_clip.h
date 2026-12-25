#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../camera/camera_context.h"
#include <cstdint>
#include <cmath>

namespace manager {

// Software emulation of vclipw instruction.
// PS2 vclipw tests a vector against clip planes and sets flag bits in vc18.
// We emulate this by computing which clip planes are exceeded.
inline int vclipw_emulate(vu0::vec4f pos) {
    int flags = 0;
    if (pos.x < -pos.w)
        flags |= (1 << 0);
    if (pos.x > pos.w)
        flags |= (1 << 1);
    if (pos.y < -pos.w)
        flags |= (1 << 2);
    if (pos.y > pos.w)
        flags |= (1 << 3);
    if (pos.z < 0.0f)
        flags |= (1 << 4);  // Near plane (z<0 in PS2 clip space)
    if (pos.z > pos.w)
        flags |= (1 << 5);
    return flags;
}

}  // namespace manager

#include "model.h"
// === end transitional wrapper ===

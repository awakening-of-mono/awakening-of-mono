#pragma once

#include "../kernel_decls.h"
#include <intrin.h>

namespace kernel {

// Exact port of iosClearTransCurrentMatrix (PREVIEW KERNEL 0x4000C078):
// UPGRADED: mods -- iosClearTransCurrentMatrix is hookable
inline void iosClearTransCurrentMatrix() {
    AOM_MOD_HOOK(iosClearTransCurrentMatrix);
    Mat4& m = getMatrixState().current;
    m.m[3][0] = 0.0f;
    m.m[3][1] = 0.0f;
    m.m[3][2] = 0.0f;
    m.m[3][3] = 1.0f;  // vmove is .xyzw, and vf0.w == 1.0
}

}  // namespace kernel

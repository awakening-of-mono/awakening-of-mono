#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "user_path_work_struct.h"

// Unknown GAMECORE functions in 0x401f9xxx range

// Exact port of setReductionCosUserPathWork (RETAIL GAMECORE 0x401F9608):
// UPGRADED: mods -- setReductionCosUserPathWork is hookable
// Sets reduction cosine for user path work at +0x3c8.
// If angle == π (0x40490fda), sets to -1.0, otherwise calls cosf() and stores result.
inline void setReductionCosUserPathWork(::gamecore::UserPathWork* pathWork, float angle) {
    AOM_MOD_HOOK(setReductionCosUserPathWork, pathWork, angle);
    constexpr float PI = 3.14159250f;  // 0x40490fda

    if (angle == PI) {
        pathWork->reductionCos = -1.0f;
    } else {
        float cosValue = ::kernel::iosGetCosf(angle);  // KERNEL 0x40011048
        pathWork->reductionCos = cosValue;
    }
}

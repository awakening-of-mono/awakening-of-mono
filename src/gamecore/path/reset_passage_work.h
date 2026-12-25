#pragma once

#include <cstdint>
#include "user_path_work_struct.h"

namespace gamecore {

// Exact port of resetPassageWork (PREVIEW GAMECORE 0x401DABC0):
// UPGRADED: mods -- resetPassageWork is hookable
inline void resetPassageWork(::gamecore::UserPathWork* pathWork) {
    AOM_MOD_HOOK(resetPassageWork, pathWork);
    ::gamecore::UserPathWork* base = pathWork;
    base->passageCount = 0;
}

}  // namespace gamecore

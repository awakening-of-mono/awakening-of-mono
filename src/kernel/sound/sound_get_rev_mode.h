#pragma once

#include "../kernel_decls.h"
#include <intrin.h>

namespace kernel {

// Exact port of soundGetRevMode (PREVIEW KERNEL 0x4001D830)
// UPGRADED: mods -- soundGetRevMode is hookable
inline int32_t soundGetRevMode() {
    AOM_MOD_HOOK(soundGetRevMode);
    return sg2NicoReverbMode();  // sg2NicoReverbMode
}

}  // namespace kernel

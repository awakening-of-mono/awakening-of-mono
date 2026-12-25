#pragma once

#include "../game_util/game_util_decls.h"
#include "../math/time_float_speed.h"

namespace gamecore {

// Exact port of DebugGetMutekiMode (PREVIEW GAMECORE 0x40106DE8)
// UPGRADED: mods -- DebugGetMutekiMode is hookable
//   lui v1,0x4021 / jr ra / lw v0,-29176(v1) -> 0x40208E08
inline int32_t DebugGetMutekiMode() {
    AOM_MOD_HOOK(DebugGetMutekiMode);
    return mutekiMode();
}

}  // namespace gamecore

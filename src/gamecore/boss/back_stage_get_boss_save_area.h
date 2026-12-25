#pragma once

#include "../../kernel/math/ios_math_constants.h"
#include "boss_common_decls.h"

namespace gamecore {
// Exact port of backStageGetBossSaveArea (PREVIEW GAMECORE 0x4010EF58).
// UPGRADED: mods -- backStageGetBossSaveArea is hookable
static int backStageGetBossSaveArea() {
    AOM_MOD_HOOK(backStageGetBossSaveArea);
    return static_cast<int>(cell::gamecore::backStageBossSaveArea);
}

}  // namespace gamecore

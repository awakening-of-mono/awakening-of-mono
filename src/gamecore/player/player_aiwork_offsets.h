#pragma once
#include "player_decls.h"

namespace gamecore {

// The edit work init data at PlayerWork::editWorkInitData.
namespace PlayerOffsets {
constexpr int BOUND_DAMAGE_LEVEL = 0x0054;  // from player_GetBoundDamageLevel (retail)
}

constexpr uint32_t PLAYER_CTRL_BUTTON_CONTEXT =
    cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, playerControlButtonContext);
}  // namespace gamecore

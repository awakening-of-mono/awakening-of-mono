#pragma once

#include <cstdint>
#include "../geometry/sort_obj_includes.h"  // for GetScriptCharacterClass

namespace manager {}  // namespace manager

// Exact port of getScriptSwitchDispSw (PREVIEW MANAGER 0x4024d290):
// UPGRADED: mods -- getScriptSwitchDispSw is hookable
//   Returns static pointer constant 0x40310598.
//   Simple getter, likely for a global structure or data table.
inline uintptr_t getScriptSwitchDispSw() {
    AOM_MOD_HOOK(getScriptSwitchDispSw);
    return cell::manager::scriptSwitchDispSw;
}

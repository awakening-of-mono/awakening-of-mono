#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>

namespace manager {

// Exact port of getRootFittingEnableFlag (PREVIEW MANAGER 0x40261E58)
// UPGRADED: mods -- getRootFittingEnableFlag is hookable
inline int* getRootFittingEnableFlag() {
    AOM_MOD_HOOK(getRootFittingEnableFlag);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::rootFittingEnableFlag));
}

// Exact port of getRootFittingMode (PREVIEW MANAGER 0x40261E68)
// UPGRADED: mods -- getRootFittingMode is hookable
inline int* getRootFittingMode() {
    AOM_MOD_HOOK(getRootFittingMode);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::rootFittingMode));
}

// Exact port of getIkExpressionSw (PREVIEW MANAGER 0x40261E78):
// UPGRADED: mods -- getIkExpressionSw is hookable
inline int* getIkExpressionSw() {
    AOM_MOD_HOOK(getIkExpressionSw);
    return &ikExpressionSw();
}

// Exact port of getIkExpressionSwBool (PREVIEW MANAGER 0x40261E48):
// UPGRADED: mods -- getIkExpressionSwBool is hookable
inline int32_t getIkExpressionSwBool() {
    AOM_MOD_HOOK(getIkExpressionSwBool);
    return ikExpressionSw();
}

}  // namespace manager

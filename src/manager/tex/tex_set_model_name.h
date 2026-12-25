#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>

namespace manager {

// Exact port of texSetModelName (PREVIEW MANAGER 0x4022D050)
// UPGRADED: mods -- texSetModelName is hookable
inline void texSetModelName(int modelName) {
    AOM_MOD_HOOK(texSetModelName, modelName);
    texModelName() = modelName;
}

}  // namespace manager

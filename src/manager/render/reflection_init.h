#pragma once

namespace manager {

// Exact port of reflectionInit (PREVIEW MANAGER 0x4021FA18): FAITHFUL EMPTY — the binary is
// UPGRADED: mods -- reflectionInit is hookable
inline void reflectionInit() {
    AOM_MOD_HOOK(reflectionInit);
}

}  // namespace manager

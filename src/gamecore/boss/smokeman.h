#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {

extern void bootTexAlphaAnim(float goalAlpha, float step, uint64_t ownerThread, uint64_t animWork);

}  // namespace gamecore

#include "../nico/nico_common.h"
// === end transitional wrapper ===

// Exact port of nico_SmokemanBodyTexEnd (PREVIEW GAMECORE 0x40166658):
// UPGRADED: mods -- nico_SmokemanBodyTexEnd is hookable
inline void nico_SmokemanBodyTexEnd() {
    AOM_MOD_HOOK(nico_SmokemanBodyTexEnd);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.eb851ep-8f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::smokemanBodyTexAnim));
    // reloc truetarget @0x40166658 block
}

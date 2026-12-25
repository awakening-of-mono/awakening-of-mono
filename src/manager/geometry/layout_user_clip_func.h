#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::ps2lowp — low-RAM shadow
#include "../particle/particle_effect_struct.h"

namespace manager {

// Exact port of SetLayoutUserClipFunc (PREVIEW MANAGER 0x4026F230):
// UPGRADED: mods -- SetLayoutUserClipFunc is hookable
inline void SetLayoutUserClipFunc(int32_t obj, void* func) {
    AOM_MOD_HOOK(SetLayoutUserClipFunc, obj, func);
    // 400bf23c-400bf2b0: inlined GetLayoutClass dispatch; there is NO null test on obj.
    uint8_t* const base =
        reinterpret_cast<uint8_t*>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    // 400bf2b4 `lw v0,320(v0)` is UNCONDITIONAL — the default arm (v0 = 0) falls into it.
    // HOST EQUIVALENT, reason: base == 0 makes this read PS2 address 0x140, inside Windows'
    // permanently-reserved [0,0x10000) window; route it through the low-RAM shadow.
    const uintptr_t ptrAddr = reinterpret_cast<uintptr_t>(base) + 0x140;
    const int32_t ptr = *::kernel::ps2mem::ps2ptr<int32_t>(ptrAddr);
    if (ptr != 0) {                                                         // 400bf2b8 bnel
        ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(static_cast<std::uint32_t>(ptr))
            ->visibilityFunc =  // 400bf2bc
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(func));
    }
}

}  // namespace manager

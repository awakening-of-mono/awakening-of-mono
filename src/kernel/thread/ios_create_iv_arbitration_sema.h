#pragma once

#include "../kernel_decls.h"
#include <intrin.h>

namespace kernel {

// Exact port of iosCreateIVArbitrationSema (PREVIEW KERNEL 0x40012B60). Nothing VU0 about it -- "IV" is
// UPGRADED: mods -- iosCreateIVArbitrationSema is hookable
inline void iosCreateIVArbitrationSema() {
    AOM_MOD_HOOK(iosCreateIVArbitrationSema);
    ivArbitrationSema() = iosCreateSema(0, 1);
}

}  // namespace kernel

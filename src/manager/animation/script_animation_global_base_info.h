#pragma once

#include <cstdint>

namespace manager {
int GetTwoWayLinkNext(int linkNode);
}  // MANAGER 0x402C1420

// Exact port of SetScriptAnimationGlobalBaseInfo (RETAIL MANAGER 0x4028FF50)
//   Copies 44 bytes from source to global destination at 0x40320260 (retail).
//   PS2 uses unaligned load/store (lwl/lwr/swl/swr) but we use memcpy.
void SetScriptAnimationGlobalBaseInfo(
    const uint8_t*
        src);

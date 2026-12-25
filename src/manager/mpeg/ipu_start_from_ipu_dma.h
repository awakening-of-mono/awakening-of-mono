#pragma once

#include <cstdint>

#include "../../kernel/ipu/ipu_backend.h"

namespace manager {

// Exact port of ipuStartFromIpuDma (RETAIL MANAGER 0x402FC8C8)
// Name invented: not in the binary
// Starts fromIPU into `dst` for `lengthBytes`; a scratchpad (0x7xxxxxxx) destination takes the SPR bit.
inline void ipuStartFromIpuDma(uint32_t dst, uint32_t lengthBytes) {
    namespace ipu = ::kernel::ipu;
    const int32_t was = DIntr();
    uint32_t madr = dst & 0x0FFFFFFFu;
    if ((dst >> 28) == 7u)
        madr |= 0x80000000u;
    ipu::mmioWrite32(0x1000B010u, madr);
    ipu::mmioWrite32(0x1000B020u, static_cast<uint32_t>(static_cast<int32_t>(lengthBytes) >> 4));
    ipu::mmioWrite32(0x1000B000u, 0x100);
    if (was != 0)
        EIntr();
}

}  // namespace manager

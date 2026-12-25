#pragma once

#include <cstdint>

#include "../../kernel/ipu/ipu_backend.h"

namespace manager {

// Exact port of ipuSetFromIpuDmaChcr (RETAIL MANAGER 0x402FDCE8)
// Name invented: not in the binary
// D3_CHCR = chcr with the DMAC suspended.
inline void ipuSetFromIpuDmaChcr(uint32_t chcr) {
    namespace ipu = ::kernel::ipu;
    const int32_t was = DIntr();
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) | 0x10000u);
    ipu::mmioWrite32(0x1000B000u, chcr);
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) & 0xFFFEFFFFu);
    if (was != 0)
        EIntr();
}

// Exact port of ipuSetToIpuDmaChcr (RETAIL MANAGER 0x402FDD60)
// Name invented: not in the binary
// UPGRADED: mods -- ipuSetToIpuDmaChcr is hookable
// D4_CHCR = chcr with the DMAC suspended.
inline void ipuSetToIpuDmaChcr(uint32_t chcr) {
    AOM_MOD_HOOK(ipuSetToIpuDmaChcr, chcr);
    namespace ipu = ::kernel::ipu;
    const int32_t was = DIntr();
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) | 0x10000u);
    ipu::mmioWrite32(0x1000B400u, chcr);
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) & 0xFFFEFFFFu);
    if (was != 0)
        EIntr();
}

// Exact port of ipuSetToIpuDmaChcrCopy (RETAIL MANAGER 0x402FE078)
// Name invented: not in the binary
// UPGRADED: mods -- ipuSetToIpuDmaChcrCopy is hookable
inline void ipuSetToIpuDmaChcrCopy(uint32_t chcr) {
    AOM_MOD_HOOK(ipuSetToIpuDmaChcrCopy, chcr);
    namespace ipu = ::kernel::ipu;
    const int32_t was = DIntr();
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) | 0x10000u);
    ipu::mmioWrite32(0x1000B400u, chcr);
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) & 0xFFFEFFFFu);
    if (was != 0)
        EIntr();
}

}  // namespace manager

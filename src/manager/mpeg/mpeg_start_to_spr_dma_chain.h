#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/ipu/ipu_backend.h"

namespace manager {

// Exact port of mpegStartToSprDmaChain (RETAIL MANAGER 0x402FBA58)
// Name invented: not in the binary
// UPGRADED: mods -- mpegStartToSprDmaChain is hookable
// Builds a toSPR chain of two 48-qword REF blocks per prediction entry of the current plane (REFE on
// the last) in the .bss tag buffer 0x40342CC0, and starts it into the plane's scratchpad area.
inline uint32_t mpegStartToSprDmaChain(uint32_t mpegObj) {
    AOM_MOD_HOOK(mpegStartToSprDmaChain, mpegObj);
    namespace ipu = ::kernel::ipu;
    uint8_t* const obj = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(mpegObj));
    auto cell = [obj](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(obj + off); };
    if (cell(0x87C) != 0)
        return static_cast<uint32_t>(cell(0x87C));
    constexpr uint32_t kTags = cell::manager::mpegSprDmaTags;
    const int32_t plane = cell(0x820);
    const int32_t count = cell(plane * 320 + 1740);
    uint8_t* tag = ipu::eeMirrorPtr((kTags & 0x0FFFFFFFu) | 0x20000000u);
    for (int32_t i = 0; i < count; ++i) {
        const uint64_t last = (i == count - 1) ? 0u : 3u;
        const uint64_t a = static_cast<uint32_t>(cell(1448 + plane * 320 + i * 4)) & 0x0FFFFFFFu;
        const uint64_t b = static_cast<uint32_t>(cell(1464 + plane * 320 + i * 4)) & 0x0FFFFFFFu;
        const uint64_t t0 = (a << 32) | 0x30000000u | 48u;
        const uint64_t t1 = (b << 32) | (last << 28) | 48u;
        std::memcpy(tag, &t0, 8);
        std::memcpy(tag + 16, &t1, 8);
        tag += 32;
    }
    const int32_t was = DIntr();
    ipu::mmioWrite32(0x1000D480u, static_cast<uint32_t>(cell(1440 + cell(0x820) * 320)));
    ipu::mmioWrite32(0x1000D430u, kTags);
    ipu::mmioWrite32(0x1000D420u, 0);
    ipu::mmioWrite32(0x1000D400u, 261);
    if (was != 0)
        return static_cast<uint32_t>(EIntr());
    return 0;
}

}  // namespace manager

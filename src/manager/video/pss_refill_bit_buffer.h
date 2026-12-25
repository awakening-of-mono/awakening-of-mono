#pragma once

#include <cstdint>

namespace manager {

// Exact port of pssRefillBitBuffer (RETAIL MANAGER 0x402F6118)
// Name invented: not in the binary
// UPGRADED: mods -- pssRefillBitBuffer is hookable
// Skips a PSS system header (system_header_start_code, length, 6 bytes of rate/bound fields) and its
// 3-byte stream entries, each flagged by a set top bit. The demuxer's bit reader `br`: +0 the bit
// window, MSB first; +8 bits consumed; +0x14 next byte; +0x18 bits in the window; +0x1C/+0x20 the
// ring start and end the next-byte pointer wraps between.
inline uint32_t pssRefillBitBuffer(uint8_t* br) {
    AOM_MOD_HOOK(pssRefillBitBuffer, br);
    auto window = [br]() -> uint64_t& { return *reinterpret_cast<uint64_t*>(br); };
    auto consumed = [br]() -> uint64_t& { return *reinterpret_cast<uint64_t*>(br + 8); };
    auto u32at = [br](uint32_t off) -> uint32_t& { return *reinterpret_cast<uint32_t*>(br + off); };
    auto skip = [&](int n) {
        window() <<= n;
        int32_t valid = static_cast<int32_t>(u32at(0x18)) - n;
        u32at(0x18) = static_cast<uint32_t>(valid);
        while (valid < 57) {
            const uint32_t p = u32at(0x14);
            window() |= static_cast<uint64_t>(*::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(p)))
                        << (56 - valid);
            u32at(0x14) = p + 1;
            if (!(p + 1 < u32at(0x20)))
                u32at(0x14) = u32at(0x1C);
            valid += 8;
            u32at(0x18) = static_cast<uint32_t>(valid);
        }
        consumed() += static_cast<uint64_t>(n);
    };
    skip(56);
    skip(40);
    while ((window() >> 63) == 1)
        skip(24);
    return 1;
}

}  // namespace manager

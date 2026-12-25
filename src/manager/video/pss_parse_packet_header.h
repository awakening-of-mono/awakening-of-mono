#pragma once

#include <cstdint>

namespace manager {

inline uint32_t pssRefillBitBuffer(uint8_t* br);  // MANAGER 0x402F6118

// Exact port of pssParsePacketHeader (RETAIL MANAGER 0x402F62E8)
// Name invented: not in the binary
// UPGRADED: mods -- pssParsePacketHeader is hookable
// Parses an MPEG-2 pack header at the bit reader (see pssRefillBitBuffer): `out` +0 SCR extension,
// +4 SCR bits 31..0, +8 SCR bit 32, +0xC set when a system header follows (and is skipped).
inline uint32_t pssParsePacketHeader(uint8_t* br, uint8_t* out) {
    AOM_MOD_HOOK(pssParsePacketHeader, br, out);
    auto window = [br]() -> uint64_t& { return *reinterpret_cast<uint64_t*>(br); };
    auto consumed = [br]() -> uint64_t& { return *reinterpret_cast<uint64_t*>(br + 8); };
    auto u32at = [br](uint32_t off) -> uint32_t& { return *reinterpret_cast<uint32_t*>(br + off); };
    auto o = [out](uint32_t off) -> uint32_t& { return *reinterpret_cast<uint32_t*>(out + off); };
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
    skip(34);  // pack_start_code, '01'
    const uint32_t scrHigh = static_cast<uint32_t>(window() >> 61);
    skip(3);
    const uint32_t scr32 = scrHigh >> 2;
    const uint32_t scr31_30 = scrHigh << 30;
    skip(1);
    const uint32_t scr29_15 = static_cast<uint32_t>(window() >> 49) << 15;
    skip(15);
    skip(1);
    const uint32_t scr14_0 = static_cast<uint32_t>(window() >> 49);
    skip(15);
    skip(1);
    o(0) = static_cast<uint32_t>(window() >> 55);
    skip(9);
    skip(30);  // marker, program_mux_rate, markers, reserved
    const uint32_t stuffing = static_cast<uint32_t>(window() >> 61);
    skip(3);
    o(4) = scr31_30 | scr29_15 | scr14_0;
    o(8) = scr32;
    for (uint32_t i = 0; i < stuffing; ++i)
        skip(8);
    if (static_cast<int32_t>(window() >> 32) != 0x1BB) {
        o(12) = 0;
        return 1;
    }
    o(12) = 1;
    pssRefillBitBuffer(br);
    return 1;
}

}  // namespace manager

#pragma once

#include <cstdint>

#include "../video/mpeg_backend.h"  // _sceMpegWaitIpuIdle64

namespace manager {

// Exact port of _sceMpegNextBit (RETAIL MANAGER 0x402FB598)
// UPGRADED: mods -- _sceMpegNextBit is hookable
// Returns the next `nbits` bits of the window and has the IPU (FDEC) skip them, refilling the 32-bit
// window first when it holds fewer.
inline std::int32_t _sceMpegNextBit(std::uint8_t* mpegObj, std::int32_t nbits) {
    AOM_MOD_HOOK(_sceMpegNextBit, mpegObj, nbits);
    namespace ipu = ::kernel::ipu;
    const std::int32_t objAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(mpegObj));
    auto cell = [mpegObj](std::uint32_t off) -> std::int32_t& {
        return *reinterpret_cast<std::int32_t*>(mpegObj + off);
    };
    waitIpuIdle(mpegObj);
    if (cell(0x828) != 0 || cell(0x84C) < nbits) {
        ipu::mmioWrite32(0x10002000u, 0x40000000u);
        cell(0x828) = 0;
        cell(0x82C) = static_cast<std::int32_t>(0x40000000u);
        cell(0x848) = static_cast<std::int32_t>(_sceMpegWaitIpuIdle64(objAddr));
    }
    const std::uint32_t cmd = static_cast<std::uint32_t>(nbits) | 0x40000000u;
    const std::uint32_t cls = cmd & 0xF0000000u;
    cell(0x84C) = 32;
    const std::uint32_t window = static_cast<std::uint32_t>(cell(0x848));
    ipu::mmioWrite32(0x10002000u, cmd);
    cell(0x82C) = static_cast<std::int32_t>(cls);
    const std::int32_t bits = static_cast<std::int32_t>(window >> ((32u - static_cast<std::uint32_t>(nbits)) & 31u));
    cell(0x828) = (cls == 0x20000000u || cls == 0x30000000u || cls == 0x40000000u) ? 0 : 1;
    cell(0x848) = static_cast<std::int32_t>(_sceMpegWaitIpuIdle64(objAddr));
    return bits;
}

}  // namespace manager

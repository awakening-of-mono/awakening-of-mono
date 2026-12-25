#pragma once
#include <cstdint>
#include <cstring>

namespace manager {

// Exact port of dsysGetFileStatSize (PREVIEW MANAGER 0x402D2130)
// Name invented: not in the binary
// UPGRADED: mods -- dsysGetFileStatSize is hookable
//   Formats a path using iosSPrintf, calls LoaderSysGetstat, returns stat field at +8.
//   29 instructions. Calls: strlen, iosSPrintf, LoaderSysGetstat.
inline int32_t dsysGetFileStatSize(const char* path) {
    AOM_MOD_HOOK(dsysGetFileStatSize, path);
    uint32_t s0, s1, s8, v0, a0, a1, a2;
    // In the low-4GB arena: the body keeps it in a 32-bit register.
    static thread_local const std::uintptr_t s_statBuf =
        ::kernel::ps2mem::createPartition(sizeof(uint8_t) * (128), 0x10);
    uint8_t* const statBuf = reinterpret_cast<uint8_t*>(s_statBuf);  // Fixed 128-byte stack frame

    // 4012213c-40122150: Save input, call strlen
    s0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(path));
    s1 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(statBuf));
    s8 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(statBuf));
    v0 = static_cast<uint32_t>(std::strlen(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(s0))));

    // 40122154-4012216c: Allocate buffer: (strlen + 22 + 15) & ~15
    v0 = v0 + 22;
    v0 = (v0 >> 4) << 4;  // Align to 16 bytes
    char* formatBuf = ::kernel::ps2mem::ps2ptr<char>(s8 - v0);
    a1 = cell::manager::dsysHostPathFmt;  // Format string at sect10+0x58f8

    // 40122170-40122174: Format the path string
    a0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(formatBuf));
    a2 = s0;
    ::kernel::iosSPrintf(::kernel::ps2mem::ps2ptr<char>(a0), ::kernel::ps2mem::ps2ptr<const char>(a1),
                         ::kernel::ps2mem::ps2ptr<const char>(a2));

    // 40122178-40122180: Call LoaderSysGetstat with formatted path and stat buffer
    a1 = s8;
    a0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(formatBuf));
    ::kernel::LoaderSysGetstat(::kernel::ps2mem::ps2ptr<const char>(a0), ::kernel::ps2mem::ps2ptr<void>(a1));

    // 40122188: Return stat field at offset +8
    v0 = *::kernel::ps2mem::ps2ptr<uint32_t>(s8 + 8);

    return static_cast<int32_t>(v0);
}

}  // namespace manager

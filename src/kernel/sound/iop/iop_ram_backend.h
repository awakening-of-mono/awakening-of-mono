#pragma once
#include <cstdint>
#include <cstring>

// The IOP's 2 MB of main RAM, which the EE reaches only through SIF DMA and the CD reads into.
// The SG2IOPM1 driver (src/kernel/sound/iop/) and the host libsd mixer both address it by IOP
// physical address; the KSEG mirrors (0x80000000, 0xA0000000) fold onto the same bytes.
namespace kernel {
namespace iop {

inline constexpr std::uint32_t kIopRamSize = 0x200000u;

inline std::uint8_t* iopRamBase() {
    alignas(64) static std::uint8_t s_ram[kIopRamSize];
    return s_ram;
}

inline std::uint8_t* iopRam(std::uint32_t iopAddr) {
    return iopRamBase() + (iopAddr & (kIopRamSize - 1u));
}

template <class T> inline T* iopPtr(std::uint32_t iopAddr) {
    return reinterpret_cast<T*>(iopRam(iopAddr));
}

inline std::uint32_t iopAddrOf(const void* host) {
    return static_cast<std::uint32_t>(static_cast<const std::uint8_t*>(host) - iopRamBase());
}

// The libsd m_addr argument: the IOP address itself, carried in the pointer (spu2::setIopAccessor
// resolves it through iopRam).
inline std::uint8_t* asLibsdAddr(std::uint32_t iopAddr) {
    return reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(iopAddr));
}

// Bulk copies wrap at the 2 MB boundary, as the address bus folds the mirror.
inline void iopWrite(std::uint32_t iopDst, const void* src, std::uint32_t n) {
    const std::uint8_t* s = static_cast<const std::uint8_t*>(src);
    while (n != 0u) {
        const std::uint32_t at = iopDst & (kIopRamSize - 1u);
        const std::uint32_t run = (kIopRamSize - at) < n ? (kIopRamSize - at) : n;
        std::memcpy(iopRamBase() + at, s, run);
        s += run;
        iopDst += run;
        n -= run;
    }
}

inline void iopRead(void* dst, std::uint32_t iopSrc, std::uint32_t n) {
    std::uint8_t* d = static_cast<std::uint8_t*>(dst);
    while (n != 0u) {
        const std::uint32_t at = iopSrc & (kIopRamSize - 1u);
        const std::uint32_t run = (kIopRamSize - at) < n ? (kIopRamSize - at) : n;
        std::memcpy(d, iopRamBase() + at, run);
        d += run;
        iopSrc += run;
        n -= run;
    }
}

}  // namespace iop
}  // namespace kernel

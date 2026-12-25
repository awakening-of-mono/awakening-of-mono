#pragma once

#include "../kernel_decls.h"
#include "../sound/sg2_iop_backend.h"  // sceSifAllocIopHeap / sceSifFreeIopHeap (the IOP heap)
#include "../pad/pad_sys_record_struct.h"

namespace kernel {
inline std::uint8_t* padSysGet(std::int32_t port, std::int32_t unused);

// Exact port of iosPadChkConnect (RETAIL KERNEL 0x40006108)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x400060B8 -- port states 1 and 2 both count as connected
inline int32_t iosPadChkConnect(int32_t padId) {
    const std::uint32_t state =
        static_cast<std::uint32_t>(reinterpret_cast<const PadSysRecord*>(padSysGet(padId, 0))->state);
    return state - 1u < 2u ? 1 : 0;
}

// The sceCdCLOCK the sheet servicer copies sceCdReadClock into.
inline std::int64_t& iosClock =
    *::kernel::ps2mem::ps2ptr<std::int64_t>(static_cast<std::uint32_t>(cell::kernel::iosClock));

// Exact port of iosGetClock (RETAIL KERNEL 0x40000AB8)
// UPGRADED: mods -- iosGetClock is hookable
inline void iosGetClock(std::int64_t* out) {
    AOM_MOD_HOOK(iosGetClock, out);
    *out = iosClock;
}

}  // namespace kernel

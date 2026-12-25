#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>

namespace kernel {
inline int32_t iosEE2IopRequest(int32_t eeSrc, int32_t iopDst, int32_t size);  // 0x40000F40
inline int32_t iosEE2IopEndChk();
}  // namespace kernel

namespace manager {

// Exact port of PcmOutputClear (PREVIEW MANAGER 0x402E4930)
// UPGRADED: mods -- PcmOutputClear is hookable
inline void PcmOutputClear(int32_t param) {
    AOM_MOD_HOOK(PcmOutputClear, param);
    constexpr uint32_t kPcmBuf = cell::manager::moviePcmBuf;                                    // sect6 cell (s1)
    int32_t buf = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kPcmBuf));      // 40134948
    if (buf != 0) {                                                              // 4013494c
        std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(buf)), 0,
                    0x8000);  // 40134958 jal memset
    }
    buf = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kPcmBuf));  // 40134960 reload
    // 40134970 `daddu a3,sp,zero` and 4013497c `lw a0,0(sp)` pass a scratch word the callees
    // never read (0x40000F40 stores its OWN `sw zero,12(sp)` for attr; 0x40000FB0 has no body),
    // so the host calls carry the three and zero arguments the binary's callees actually take.
    ::kernel::iosEE2IopRequest(buf, *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(param + 0x20)),
                               0x8000);         // 4013496c jal
    while (::kernel::iosEE2IopEndChk() == 0) {  // 40134978/80 spin
    }
}

// Exact port of setMovieSkip (PREVIEW MANAGER 0x402E49A8):
// UPGRADED: mods -- setMovieSkip is hookable
inline void setMovieSkip(int32_t value) {
    AOM_MOD_HOOK(setMovieSkip, value);
    movieSkip() = value;
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===

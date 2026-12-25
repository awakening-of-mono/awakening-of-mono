#pragma once

#include <cstdint>

#include "ipu_clamp_store_block.h"   // ipuAddClampBlock / ipuClampStoreBlock
#include "ipu_pel_store.h"   // the sixteen MMI prediction kernels
#include "../video/mpeg_backend.h"  // _sceMpegError

namespace manager {

// Exact port of mpegMotionCompensate (RETAIL MANAGER 0x402F9E88)
// Name invented: not in the binary
// UPGRADED: mods -- mpegMotionCompensate is hookable
inline void mpegMotionCompensate(std::uint8_t* base, std::int32_t frameIdx) {
    AOM_MOD_HOOK(mpegMotionCompensate, base, frameIdx);
    namespace fn = ::kernel::name_registry::fn;
    const std::int32_t stride = frameIdx * 320;  // 402ECB68

    if (*reinterpret_cast<const std::int32_t*>(base + 1752 + stride) != 0 &&  // 402ECB98/9C
        *reinterpret_cast<const std::int32_t*>(base + 1740 + stride) > 0) {   // 402ECBAC/B0
        std::int32_t k = 0;                                                   // 402ECBB4
        do {
            std::uint8_t* const rec = base + stride + 1440;  // 402ECBEC/F4

            const std::uint32_t fnLuma =
                *reinterpret_cast<const std::uint32_t*>(base + 1480 + stride + k * 4);  // 402ECBF0/FC
            const std::int32_t* const descLuma =
                reinterpret_cast<const std::int32_t*>(rec + 72 + k * 28);  // 402ECBF8/CC04
            switch (::kernel::name_registry::functionOf(fnLuma)) {         // 402ECC00 jalr
            case fn::manager::ipuLumaFullPelStore:
                ipuLumaFullPelStore(descLuma);
                break;
            case fn::manager::ipuLumaHalfPelVStore:
                ipuLumaHalfPelVStore(descLuma);
                break;
            case fn::manager::ipuLumaHalfPelHStore:
                ipuLumaHalfPelHStore(descLuma);
                break;
            case fn::manager::ipuLumaHalfPelBothStore:
                ipuLumaHalfPelBothStore(descLuma);
                break;
            case fn::manager::ipuLumaFullPelAccum:
                ipuLumaFullPelAccum(descLuma);
                break;
            case fn::manager::ipuLumaHalfPelVAccum:
                ipuLumaHalfPelVAccum(descLuma);
                break;
            case fn::manager::ipuLumaHalfPelHAccum:
                ipuLumaHalfPelHAccum(descLuma);
                break;
            case fn::manager::ipuLumaHalfPelBothAccum:
                ipuLumaHalfPelBothAccum(descLuma);
                break;
            default:
                // A value the 0x403145F8 table cannot produce: never run.
                ::kernel::name_registry::missingFunction("mpeg luma fn", fnLuma);
                break;
            }

            const std::uint32_t fnChroma =
                *reinterpret_cast<const std::uint32_t*>(base + 1496 + stride + k * 4);  // 402ECC08/10
            const std::int32_t* const descChroma =
                reinterpret_cast<const std::int32_t*>(rec + 184 + k * 28);  // 402ECC0C/18
            switch (::kernel::name_registry::functionOf(fnChroma)) {        // 402ECC14 jalr
            case fn::manager::ipuChromaFullPelStore:
                ipuChromaFullPelStore(descChroma);
                break;
            case fn::manager::ipuChromaHalfPelVStore:
                ipuChromaHalfPelVStore(descChroma);
                break;
            case fn::manager::ipuChromaHalfPelHStore:
                ipuChromaHalfPelHStore(descChroma);
                break;
            case fn::manager::ipuChromaHalfPelBothStore:
                ipuChromaHalfPelBothStore(descChroma);
                break;
            case fn::manager::ipuChromaFullPelAccum:
                ipuChromaFullPelAccum(descChroma);
                break;
            case fn::manager::ipuChromaHalfPelVAccum:
                ipuChromaHalfPelVAccum(descChroma);
                break;
            case fn::manager::ipuChromaHalfPelHAccum:
                ipuChromaHalfPelHAccum(descChroma);
                break;
            case fn::manager::ipuChromaHalfPelBothAccum:
                ipuChromaHalfPelBothAccum(descChroma);
                break;
            default:
                ::kernel::name_registry::missingFunction("mpeg chroma fn", fnChroma);
                break;
            }

            ++k;  // 402ECBE4
        } while (k < *reinterpret_cast<const std::int32_t*>(base + 1740 + stride));  // 402ECC20..2C
    }

    // 0x4031AF18 is the truetarget of the HI16/LO16 pair at 0x402ECC80/0x402ECC8C (sect 10,
    // symBase 0x40314740); the image reads it 0x10000 low.  It spells "intra && skip MB".
    if (*reinterpret_cast<const std::int32_t*>(base + 1744 + stride) != 0 &&  // 402ECC6C/70
        *reinterpret_cast<const std::int32_t*>(base + 1756 + stride) != 0) {  // 402ECC78/7C
        _sceMpegError(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(base)),
                      static_cast<std::int32_t>(cell::manager::mpegErrIntraSkipMb));  // 402ECC88
    }

    if (*reinterpret_cast<const std::int32_t*>(base + 1744 + stride) != 0) {  // 402ECCA4/A8
        ipuClampStoreBlock(*reinterpret_cast<const std::uint32_t*>(base + 1736 + stride),
                              *reinterpret_cast<const std::uint32_t*>(base + 1444 + stride));
        // 402ECCB8/BC, j CCE8
    } else if (*reinterpret_cast<const std::int32_t*>(base + 1756 + stride) != 0) {
        // 402ECCF0/F4
        ipuClampStoreBlock(*reinterpret_cast<const std::uint32_t*>(base + 1736 + stride),
                              *reinterpret_cast<const std::uint32_t*>(base + 2096));
        // 402ECD00/04, j CD2C
    } else {
        ipuAddClampBlock(*reinterpret_cast<const std::uint32_t*>(base + 1736 + stride),
                            *reinterpret_cast<const std::uint32_t*>(base + 2096),
                            *reinterpret_cast<const std::uint32_t*>(base + 1444 + stride));
        // 402ECD38/3C/40, j CD6C
    }
}

}  // namespace manager

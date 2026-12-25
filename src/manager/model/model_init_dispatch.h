#pragma once
#include "../manager_cells_scalar.h"

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ios_malloc.h"  // kernel::iosMallocAlign (KERNEL 0x40003848),
                                             // the partition argument is the cell 0x40032D38
#include "model.h"

namespace manager {

// Exact port of modelGetDlLayerIndex (PREVIEW MANAGER 0x4021D2A8)
// UPGRADED: mods -- modelGetDlLayerIndex is hookable
inline int32_t modelGetDlLayerIndex(int32_t modelPtr, int32_t surfaceIndex, int32_t isTransparent) {
    AOM_MOD_HOOK(modelGetDlLayerIndex, modelPtr, surfaceIndex, isTransparent);
    const int32_t surfaceBase = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<NmoModelHeader>(static_cast<uint32_t>(modelPtr))->surfaces);         // lw v1,80(a0)
    const int32_t surfacePtr = surfaceBase + surfaceIndex * 0x120;                                    // addu a1,v1,v0
    return modelGetDlLayer(modelPtr, surfacePtr, isTransparent);                                      // j 0x4021aa20
}

// Exact port of modelSetSurface (PREVIEW MANAGER 0x4021D180)
// UPGRADED: mods -- modelSetSurface is hookable
// UNRECOVERABLE: the RETURN TYPE.  4006d29c is a tail `j` into iosDlChainTailCurrent, which
// does return a value, so `void` and `int32_t` emit identical PS2 code here.  CHOICE: `void`,
// tie-breakers = the sole caller discards v0 (0x401020e8's delay slot loads a0 for the NEXT
// call and 0x401020ec never reads v0), and the host declaration this replaces said void.
//
// Modelled on modelGetDlLayerIndex above: the model handle is an `int32_t` PS2 address, and
// every field read goes through `static_cast<uintptr_t>(static_cast<uint32_t>(...))` because
// PS2 pointers are 4 bytes.  No null guard is added for g_modelArray -- the binary has none,
// and modelInit (below) is what fills it.
inline void modelSetSurface(int32_t modelPtr, int32_t surfaceIndex) {
    AOM_MOD_HOOK(modelSetSurface, modelPtr, surfaceIndex);
    const uint32_t model = static_cast<uint32_t>(modelPtr);    // s1
    const uint32_t idx = static_cast<uint32_t>(surfaceIndex);  // s2

    // 4006d19c / 4006d1ac / 4006d1b4: ((idx << 3) + idx) << 5  ==  idx * 0x120
    const uint32_t off = (((idx << 3) + idx) << 5);

    const NmoModelHeader* const hdr = ::kernel::ps2mem::ps2ptr<const NmoModelHeader>(model);
    const uint32_t surfaceBase = hdr->surfaces;  // 4006d1b8
    const uint32_t dispRec = hdr->packetInfo;    // 4006d1bc
    const uint32_t surf = surfaceBase + off;  // 4006d1c4

    const int32_t layer = ::kernel::iosDlGetLayer();  // 4006d1c0

    // 4006d1c8-d4 / 4006d1d8: the per-layer redundant-bind filter.
    const uint32_t cached = ::kernel::ps2mem::ps2ptr<uint32_t>(g_modelArray)[layer];
    if (surf != cached) {
        // 4006d1e0-ec: bit 5 of the 64-bit word at surface+0x18, spelled as the binary
        // spells it (dsll 27, then an arithmetic dsra32 0, then andi 1).
        const NmoSurface* const surfRec = ::kernel::ps2mem::ps2ptr<const NmoSurface>(surf);
        const uint64_t w = surfRec->flags;
        const int32_t bit5 = static_cast<int32_t>(static_cast<int64_t>(w << 27) >> 32) & 1;

        bool multi = false;   // -> 4006d20c
        bool single = false;  // -> 4006d248
        if (bit5 != 0) {      // 4006d1f0 bnel
            multi = true;
        } else {
            const int32_t kind = surfRec->layerMode;  // 4006d1f8
            if (kind == 2) {  // 4006d200
                multi = true;
            } else if (kind == 1) {  // 4006d240
                single = true;
            }
        }

        if (multi) {
            // 4006d1f4 / 4006d208 + 4006d210-30
            const uint32_t texIdx0 = surfRec->textureGroup0;
            const uint32_t texIdx1 = surfRec->textureGroup1;
            const uint32_t texBase = hdr->groups;                                                     // 4006d214
            const int32_t tex0 = ::kernel::ps2mem::ps2ptr<const NmoGroup>(texBase)[texIdx0].texture;  // 4006d228
            const int32_t tex1 = ::kernel::ps2mem::ps2ptr<const NmoGroup>(texBase)[texIdx1].texture;  // 4006d230
            texTransRequestMulti(tex0, tex1, 0);  // 4006d22c
        } else if (single) {
            // 4006d248-64
            const uint32_t texIdx0 = surfRec->textureGroup0;
            const uint32_t texBase = hdr->groups;                                                     // 4006d250
            const int32_t tex0 = ::kernel::ps2mem::ps2ptr<const NmoGroup>(texBase)[texIdx0].texture;  // 4006d264
            texTransRequest(tex0, 0, 0);  // 4006d260
        }

        // 4006d26c/70 -- g_modelArray is RE-LOADED here (4006d238 / 4006d244 / 4006d268),
        // after the call, so the re-read is reproduced rather than the cached pointer reused.
        ::kernel::ps2mem::ps2ptr<uint32_t>(g_modelArray)[layer] = surf;
    }

    // 4006d274 / 4006d278 / 4006d284 / 4006d29c -- reached by both paths (the beql at
    // 4006d1d8 jumps straight to 4006d278 with 4006d1dc already having loaded *(s4+4)).
    const int32_t chainBase =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const NmoPacketInfo>(dispRec)->surfacePackets);
    ::kernel::iosDlChainTailCurrent(chainBase + static_cast<int32_t>(idx << 6));
}

// Exact port of modelInit (RETAIL MANAGER 0x4021E8F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021D348 -- second array, the per-layer packet table at 0x4031F56C
// UPGRADED: mods -- modelInit is hookable
inline void modelInit(int maxModelCount) {
    AOM_MOD_HOOK(modelInit, maxModelCount);
    g_modelMaxCount = maxModelCount;
    g_modelArray = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(g_modelMaxCount << 2), 0x10)));
    modelLayerArray() = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(g_modelMaxCount << 2), 0x10)));
}

}  // namespace manager

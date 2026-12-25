#pragma once

#include <cstdint>

#include "heap_link.h"
#include "malloc_alloc_struct.h"

namespace kernel {

// Exact port of heapFreeCore (PREVIEW KERNEL 0x400026B0)
// Name invented: not in the binary
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- heapFreeCore is hookable
inline uint32_t heapFreeCore(uint32_t base, uint32_t link, uint32_t mode) {
    AOM_MOD_HOOK(heapFreeCore, base, link, mode);
    // All MIPS registers declared once at function scope
    uint32_t v0, v1, a0, a1, a2, a3, a4, a5, a6, a7;
    uint32_t s0;
    uint32_t t0, t1, t2, t3, t4, t5, t6, t7, t8, t9, descAddr, t11, mask24, maskHi, t14, dataStart;
    uint32_t ra;
    MallocAlloc* linkBlock;
    MallocAlloc* descBlock;

    t14 = base;

    a0 = 0x00ff0000;

    t8 = mode;

    a0 = 0x00ffffff;

    s0 = t8;

    descAddr = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(t14 - 4));
    descBlock = ::kernel::ps2mem::ps2ptr<MallocAlloc>(descAddr);

    a2 = (t8 < 4) ? 1 : 0;

    v1 = 4;

    t11 = link;

    v0 = heaplink::lnk(descBlock->requestWords);

    if (a2 != 0) {
        t8 = v1;
    }

    t9 = v0 << 2;

    t8 = heaplink::lnk(descBlock->size);

    if (s0 == 0) {
        t9 = t11;
        t11 = t11 + 36;
    } else {
        t9 = t11 - 36;
        // Falls through to 0x4000270c
    }
    linkBlock = ::kernel::ps2mem::ps2ptr<MallocAlloc>(t9);

    v1 = descAddr + 36;

    dataStart = descAddr + 32;

    v1 = (t9 < v1) ? 1 : 0;

    v0 = 0;

    if (v1 != 0) {
        // Early exit - bounds check failed
        return v0;
    }

    mask24 = 0x00ff0000;

    mask24 = 0x00ffffff;

    v1 = heaplink::lnk(descBlock->size) << 2;

    v1 = dataStart + v1;

    v1 = (t11 < v1) ? 1 : 0;

    if (v1 == 0) {
        // Another bounds check failed - exit
        return v0;
    }

    // Main body: complex bit-field manipulations
    // This section performs linked-list pointer updates with packed fields

    heaplink::setLnkAddr(linkBlock->prevAllocAndFlags, descAddr);

    maskHi = 0xff000000;

    a0 = static_cast<int32_t>(t9) >> 2;

    a1 = heaplink::lnk(descBlock->nextAlloc);

    heaplink::setLnk(descBlock->nextAlloc, a0);

    heaplink::setLnk(linkBlock->nextAlloc, a1);

    if (a1 != 0) {
        v1 = a1 << 2;

        heaplink::setLnk(::kernel::ps2mem::ps2ptr<MallocAlloc>(v1)->prevAllocAndFlags, a0);
    }

    a1 = t9 - descAddr;

    a1 = a1 - 32;

    a1 = static_cast<int32_t>(a1) >> 2;

    heaplink::setOwner(*linkBlock, heaplink::owner(*descBlock));

    a2 = ::kernel::rootPtn;

    v0 = heaplink::lnk(descBlock->size);

    v0 = v0 << 2;

    v0 = dataStart + v0;

    v0 = v0 - t9;

    v0 = v0 - 32;

    v0 = static_cast<int32_t>(v0) >> 2;

    heaplink::setLnk(linkBlock->size, v0);

    heaplink::setLnk(descBlock->size, a1);

    v0 = heaplink::owner(*descBlock);

    if (v0 == a2) {
        a1 = cell::kernel::rootPtnRemainWords;

        a0 = *ps2mem::ps2ptr<uint32_t>(a1);

        a0 = a0 + t8;

        *ps2mem::ps2ptr<uint32_t>(a1) = a0;

        v1 = heaplink::lnk(linkBlock->size);

        v0 = heaplink::lnk(descBlock->size);

        v1 = v1 + v0;

        a0 = a0 - v1;

        *ps2mem::ps2ptr<uint32_t>(a1) = a0;
    }

    a2 = descBlock->prevAllocAndFlags;

    a3 = 0x9fff0000;

    v1 = descBlock->nameHi;

    a3 = 0x9fffffff;

    v0 = descBlock->nameLo;

    a2 = a2 >> 29;

    a1 = descBlock->nameMid;

    a2 = a2 & 0x0003;

    a0 = linkBlock->prevAllocAndFlags;

    v1 = v1 << 18;

    a1 = a1 << 10;

    v0 = v0 << 2;

    v1 = v1 | a2;

    v0 = v0 | a1;

    v0 = v1 | v0;

    v1 = v1 << 29;

    a0 = a0 & a3;

    a2 = static_cast<int32_t>(v0) >> 18;

    a1 = static_cast<int32_t>(v0) >> 2;

    v0 = static_cast<int32_t>(v0) >> 10;

    a0 = a0 | v1;

    linkBlock->nameLo = static_cast<uint8_t>(a1);

    linkBlock->prevAllocAndFlags = a0;

    linkBlock->nameMid = static_cast<uint8_t>(v0);

    linkBlock->nameHi = static_cast<uint8_t>(a2);

    *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(t11 - 4)) = t9;

    if (s0 != 0) {
        // Path when s0 != 0: complex bit-shift loop
        // 0x400028f0-0x40002920: Calculate shift count via loop
        // 0x400028f0: sra v0,t0,3
        v0 = static_cast<int32_t>(t8) >> 3;

        s0 = t11;

        v1 = 0;

        if (v0 != 0) {
            // Loop to find highest set bit
            do {
                v1 = v1 + 1;

                v0 = v1 + 3;

                // 0x4000290c: srav v0,t0,v0
                v0 = static_cast<int32_t>(t8) >> v0;

            } while (v0 != 0);
        }

        a0 = linkBlock->prevAllocAndFlags;

        v0 = 0xe3ff0000;

        v0 = ~(kMallocAlignLog2Mask << kMallocAlignLog2Shift);

        v1 = v1 & kMallocAlignLog2Mask;

        a0 = a0 & v0;

        v0 = t14 + t9;

        v1 = v1 << kMallocAlignLog2Shift;

        a1 = linkBlock->garbageCallback;

        a0 = a0 | v1;

        a3 = 0x00ff0000;

        linkBlock->prevAllocAndFlags = a0;

        a3 = 0x00ffffff;

        t8 = 0xff000000;

        v1 = descBlock->garbageCallback;

        a1 = a1 & t8;

        v0 = v0 - t11;

        v1 = v1 & a3;

        v0 = static_cast<int32_t>(v0) >> 2;

        a1 = a1 | v1;

        linkBlock->garbageCallback = a1;

        a1 = 0xfeff0000;

        heaplink::setLnk(linkBlock->requestWords, v0);

        a0 = t14;

        a3 = 0x01000000;

        heaplink::setLnk(linkBlock->freePrev, heaplink::lnk(descBlock->freePrev));

        a1 = 0xfeffffff;

        v0 = descBlock->prevAllocAndFlags;

        v0 = v0 & a1;

        descBlock->prevAllocAndFlags = v0;

        v1 = linkBlock->prevAllocAndFlags;

        v1 = v1 | a3;

        linkBlock->prevAllocAndFlags = v1;

        heapFreeCoalesceBlock(reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(a0)));

        v0 = s0;
    } else {
        v0 = descBlock->prevAllocAndFlags;

        v1 = 0x01000000;

        a2 = 0xfeff0000;

        s0 = t14;

        v0 = v0 | v1;

        a2 = 0xfeffffff;

        descBlock->prevAllocAndFlags = v0;

        a1 = t9 - s0;

        a1 = static_cast<int32_t>(a1) >> 2;

        a0 = t11;

        v1 = linkBlock->prevAllocAndFlags;

        v1 = v1 & a2;

        linkBlock->prevAllocAndFlags = v1;

        heaplink::setLnk(descBlock->requestWords, a1);

        // Same heapFreeCoalesceBlock resolution as the call above.
        heapFreeCoalesceBlock(reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(a0)));

        v0 = s0;
    }
    return v0;

    // Early exit path that loads s0 first
    // (This was the beql delay slot that gets executed)
    // Falls through to epilogue_40002a28
    return v0;
}

}  // namespace kernel

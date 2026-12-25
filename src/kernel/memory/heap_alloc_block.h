#pragma once
#include "ps2_memory.h"
// Exact port of heapAllocBlock (PREVIEW KERNEL 0x400018D8)
// Name invented: not in the binary

// <cstdint> intentionally NOT included: this fragment is expanded inside a namespace,
// where a standard header would define std:: names in the wrong scope. ios_malloc.h has it.

// BODY FRAGMENT: included from ios_malloc.h, which is INSIDE `namespace kernel`.
// Do NOT open a namespace here.

// Exact port of heapAllocBlock (PREVIEW KERNEL 0x400018D8)
// Name invented: not in the binary
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- heapAllocBlock is hookable
static void* heapAllocBlock(MallocAlloc* freeBlock, MallocAlloc* usedBlock, MallocPtn* partition) {
    AOM_MOD_HOOK(heapAllocBlock, freeBlock, usedBlock, partition);
    constexpr uint32_t MASK_24 = 0x00FFFFFFu;
    constexpr uint32_t MASK_HI = 0xFF000000u;

    static MallocPtn* const rootPtn = ps2mem::ps2ptr<MallocPtn>(::kernel::rootPtn);
    static const int8_t* const sizeClassTable = &heapSizeClassTable();

    // PS2 registers - follow sibling convention: declare all as uint32_t, cast at use
    MallocAlloc* s2 = freeBlock;
    MallocPtn* s7 = partition;
    MallocAlloc* t4_local = usedBlock;
    MallocAlloc* remainderBlock;
    MallocAlloc* followingBlock;
    MallocAlloc* freeNextBlock;
    uint32_t s0, s1, s3, copyTail, s5, usedBlockEnd, freeTableBase;
    uint32_t v0, v1, a0, a1, a2, a3, t0, t1, t2, t3, mask24;
    int8_t sizeClass;

    // Prologue: extract packed pointers and size
    a2 = heaplink::lnk(s2->size) << 2;  // size from partition
    v1 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(rootPtn));
    freeTableBase = heaplink::lnk(s7->freeTable) << 2;

    // Branch on root vs non-root partition
    if (s7 != rootPtn) {
        a2 = a2 >> 11;     // 400019f0 srl a2,v1,11
        v1 = 1;            // 400019f8
        while (a2 != 0) {  // 40001a00..18
            a2 = static_cast<uint32_t>(static_cast<int32_t>(a2) >> 1);
            v1++;
        }
        a0 = v1;
        v0 = heaplink::lnk(s2->freePrev);
    } else if (static_cast<int32_t>(a2) >= 1025) {
        // ROOT PARTITION size class computation
        v0 = a2 + 1023;
        a0 = a2;
        if (static_cast<int32_t>(a2) < 0)
            a0 = v0;  // 40001998..a0 slti/movn
        a2 = static_cast<uint32_t>(static_cast<int32_t>(a0) >> 10);
        v0 = a2 & 0xFF00u;
        if (v0 != 0) {
            a2 = static_cast<uint32_t>(static_cast<int32_t>(a0) >> 18);
            v1 = 20;
        } else {
            v1 = 12;
        }
        a2 = static_cast<uint32_t>(static_cast<int32_t>(a2) >> 1);
        if (a2 == 0) {
            a0 = v1;
        } else {
            do {
                a2 = static_cast<uint32_t>(static_cast<int32_t>(a2) >> 1);
                v1++;
            } while (a2 != 0);
            a0 = v1;
        }
        v0 = heaplink::lnk(s2->freePrev);
    } else if (static_cast<int32_t>(a2) < 129) {
        sizeClass = sizeClassTable[a2];
        a0 = sizeClass;
        v0 = heaplink::lnk(s2->freePrev);
    } else {
        if (static_cast<int32_t>(a2) >= 193) {
            if (static_cast<int32_t>(a2) >= 257) {
                v1 = (static_cast<int32_t>(a2) < 513) ? 1u : 0u;
                a0 = (v1 == 0) ? 11 : 10;
            } else {
                a0 = 9;
            }
        } else {
            a0 = 8;
        }
        v0 = heaplink::lnk(s2->freePrev);
    }
    a0--;
    a0 <<= 3;
    v0 <<= 2;
    v1 = freeTableBase + a0;
    s5 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(s2)) + 36;
    a2 = s2->freeNext;
    if (v0 == 0) {
        ::kernel::ps2mem::ps2ptr<uint32_t>(v1)[0] = a2;
    } else {
        ps2mem::ps2ptr<MallocAlloc>(v0)->freeNext = a2;
    }
    if (a2 != 0) {
        freeNextBlock = ps2mem::ps2ptr<MallocAlloc>(a2);
        heaplink::setLnk(freeNextBlock->freePrev, heaplink::lnk(s2->freePrev));
    } else {
        ::kernel::ps2mem::ps2ptr<uint32_t>(v1)[1] = v0;
    }

    // Compute block boundaries and copy metadata
    mask24 = MASK_24;
    v1 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(t4_local)) + 32;
    v0 = heaplink::lnk(t4_local->size) << 2;
    t3 = MASK_HI;
    usedBlockEnd = v1 + v0;
    v0 = usedBlockEnd - static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(s2));
    v0 -= 32;
    v0 = static_cast<uint32_t>(static_cast<int32_t>(v0) >> 2);
    heaplink::setLnk(s2->size, v0);

    v0 = heaplink::lnk(t4_local->nextAlloc);
    heaplink::setLnk(s2->nextAlloc, v0);

    if (v0 != 0) {
        v0 <<= 2;
        heaplink::setLnk(ps2mem::ps2ptr<MallocAlloc>(v0)->prevAllocAndFlags,
                         heaplink::lnk(t4_local->prevAllocAndFlags));
    }

    // Copy packed metadata fields
    v1 = t4_local->flagByte;
    v0 = ~kMallocInUse;
    a1 = s2->prevAllocAndFlags;
    v1 &= 1;
    a0 = ~(kMallocAlignLog2Mask << kMallocAlignLog2Shift);
    a1 &= v0;
    v1 <<= 24;
    a1 |= v1;
    v1 = ~kMallocHoldsPartition;
    s2->prevAllocAndFlags = a1;
    a3 = kMallocAlignLog2Mask << kMallocAlignLog2Shift;
    v0 = t4_local->prevAllocAndFlags;
    a1 &= a0;
    v0 &= a3;
    a3 = 1;
    a1 |= v0;
    t2 = 0x02000000u;
    s2->prevAllocAndFlags = a1;
    a1 &= v1;
    a0 = s2->garbageCallback;
    v1 = 0x9FFFFFFFu;
    a0 &= t3;
    t1 = s2->pc;
    heaplink::setLnk(s2->requestWords, heaplink::lnk(t4_local->requestWords));
    t1 &= t3;
    s3 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(t4_local)) + 36;
    t3 = static_cast<uint32_t>(-16);

    v0 = t4_local->prevAllocAndFlags;
    v0 &= t2;
    a1 |= v0;
    s2->prevAllocAndFlags = a1;
    a1 &= v1;
    v0 = t4_local->garbageCallback;
    v0 &= mask24;
    a0 |= v0;
    s2->garbageCallback = a0;
    heaplink::setLnk(s2->freePrev, heaplink::lnk(t4_local->freePrev));
    v0 = t4_local->pc;
    v0 &= mask24;
    t1 |= v0;
    s2->pc = t1;

    // Extract bit-packed fields
    v1 = t4_local->prevAllocAndFlags;
    v0 = t4_local->nameHi;
    a2 = t4_local->nameLo;
    v1 >>= 29;
    a0 = t4_local->nameMid;
    v1 &= 3;
    v0 <<= 18;
    a2 <<= 2;
    a0 <<= 10;
    v0 |= v1;
    a2 |= a0;
    v1 = v0 << 29;
    v0 |= a2;
    a1 |= v1;
    a0 = static_cast<uint32_t>(static_cast<int32_t>(v0) >> 18);
    v1 = static_cast<uint32_t>(static_cast<int32_t>(v0) >> 2);
    v0 = static_cast<uint32_t>(static_cast<int32_t>(v0) >> 10);
    s2->prevAllocAndFlags = a1;
    s2->nameLo = static_cast<uint8_t>(v1);
    s2->nameMid = static_cast<uint8_t>(v0);
    s2->nameHi = static_cast<uint8_t>(a0);

    // Compute alignment and sizes for block copy
    v0 = t4_local->prevAllocAndFlags;
    v1 = heaplink::lnk(t4_local->requestWords);
    v0 >>= 26;
    v0 &= 7;
    v0 += 2;
    s1 = v1 << 2;
    a3 = a3 << v0;  // was 1
    s0 = s1 & t3;
    a3--;
    copyTail = s1 & 0xF;
    v0 = s5 + a3;
    v1 = ~a3;
    s5 = v0 & v1;
    a3 = s3 + a3;
    v0 = s5 & 0xF;
    s3 = a3 & v1;  // 40001c80 (bne delay slot)
    if (v0 != 0) {
        // Misaligned s5: use memmove
        memmove(::kernel::ps2mem::ps2ptr<void>(s5), ::kernel::ps2mem::ps2ptr<const void>(s3),
                static_cast<std::size_t>(s1));
        s3 = s5 + s1;
    } else {
        if ((s3 & 0xFu) == 0) {  // 40001c84/88
            // Both aligned - use SPR DMA copy
            FlushCache(0);
            if (s0 != 0) {
                sprBlockCopy(::kernel::ps2mem::ps2ptr<void>(s5), ::kernel::ps2mem::ps2ptr<const void>(s3),
                             static_cast<std::size_t>(s0));
            }
            if (copyTail != 0) {
                a1 = s3 + s0;
                a0 = s5 + s0;
                memmove(::kernel::ps2mem::ps2ptr<void>(a0), ::kernel::ps2mem::ps2ptr<const void>(a1),
                        static_cast<std::size_t>(copyTail));
            }
            s3 = s5 + s1;
        } else {
            // s3 misaligned
            memmove(::kernel::ps2mem::ps2ptr<void>(s5), ::kernel::ps2mem::ps2ptr<const void>(s3),
                    static_cast<std::size_t>(s1));
            s3 = s5 + s1;
        }
    }
    v0 = s3 + 32;
    if (!(v0 >= usedBlockEnd)) {
        // Free-list manipulation for remaining block
        remainderBlock = ps2mem::ps2ptr<MallocAlloc>(s3);
        heaplink::setLnkAddr(remainderBlock->prevAllocAndFlags,
                             static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(s2)));
        a3 = heaplink::lnk(s2->nextAlloc) << 2;
        t2 = s3 >> 2;
        a0 = usedBlockEnd;
        heaplink::setLnk(remainderBlock->nextAlloc, heaplink::lnk(s2->nextAlloc));
        heaplink::setLnk(s2->nextAlloc, t2);

        if (a3 != 0) {
            followingBlock = ps2mem::ps2ptr<MallocAlloc>(a3);
            v1 = followingBlock->prevAllocAndFlags;
            v0 = v1 >> 24;
            v0 &= 1;
            if (v0 != 0) {
                heaplink::setLnk(followingBlock->prevAllocAndFlags, t2);
            } else {
                // Compute next size class (similar to earlier)
                a0 = heaplink::lnk(followingBlock->size) << 2;
                if (s7 == rootPtn) {
                    // ROOT next computation
                    if (static_cast<int32_t>(a0) >= 1025) {
                        v0 = a0 + 1023;
                        a1 = a0;
                        if (static_cast<int32_t>(a0) < 0)
                            a1 = v0;  // 40001df8..e00 slti/movn
                        a0 = static_cast<uint32_t>(static_cast<int32_t>(a1) >> 10);
                        v0 = a0 & 0xFF00u;
                        if (v0 != 0) {
                            a0 = static_cast<uint32_t>(static_cast<int32_t>(a1) >> 18);
                            v1 = 20;
                        } else {
                            v1 = 12;
                        }
                        a0 = static_cast<uint32_t>(static_cast<int32_t>(a0) >> 1);
                        if (a0 == 0) {
                            a0 = v1;
                        } else {
                            do {
                                a0 = static_cast<uint32_t>(static_cast<int32_t>(a0) >> 1);
                                v1++;
                            } while (a0 != 0);
                            a0 = v1;
                        }
                    } else if (static_cast<int32_t>(a0) < 129) {
                        t1 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&sizeClassTable[a0]));
                        a0 = *::kernel::ps2mem::ps2ptr<const int8_t>(t1);
                    } else {
                        if (static_cast<int32_t>(a0) >= 193) {
                            if (static_cast<int32_t>(a0) >= 257) {
                                v1 = (static_cast<int32_t>(a0) < 513) ? 1u : 0u;
                                a1 = (v1 == 0) ? 11 : 10;
                            } else {
                                a1 = 9;
                            }
                        } else {
                            a1 = 8;
                        }
                        a0 = a1;  // 40001df0 daddu a0,a1 (delay slot of the 8-11 arm only)
                    }
                    v0 = heaplink::lnk(followingBlock->freePrev);  // 40001e80
                } else {
                    v0 = a0;        // 40001d94 daddu v0,a0 (delay slot)
                    a0 = v0 >> 11;  // 40001e50 srl
                    if (a0 == 0) {
                        v1 = 1;
                    } else {
                        v1 = 1;
                        do {
                            a0 = static_cast<uint32_t>(static_cast<int32_t>(a0) >> 1);
                            v1++;
                        } while (a0 != 0);
                    }
                    a0 = v1;
                    v0 = heaplink::lnk(followingBlock->freePrev);
                }

                a0 <<= 3;
                a0 = freeTableBase + a0;
                v0 <<= 2;
                v1 = a0 - 8;
                a2 = followingBlock->freeNext;
                if (v0 == 0) {
                    ::kernel::ps2mem::ps2ptr<uint32_t>(v1)[0] = a2;
                } else {
                    ps2mem::ps2ptr<MallocAlloc>(v0)->freeNext = a2;
                }
                if (a2 != 0) {
                    freeNextBlock = ps2mem::ps2ptr<MallocAlloc>(a2);
                    heaplink::setLnk(freeNextBlock->freePrev, heaplink::lnk(followingBlock->freePrev));
                } else {
                    ::kernel::ps2mem::ps2ptr<uint32_t>(v1)[1] = v0;
                }
                v1 = heaplink::lnk(followingBlock->nextAlloc);
                heaplink::setLnk(remainderBlock->nextAlloc, v1);
                if (v1 != 0) {
                    v0 = v1 << 2;
                    heaplink::setLnk(ps2mem::ps2ptr<MallocAlloc>(v0)->prevAllocAndFlags, t2);
                }
                v1 = a3 + 32;
                v0 = heaplink::lnk(followingBlock->size) << 2;
                a0 = v1 + v0;
            }
        }

        a0 = a0 - s3;
        a0 -= 32;
        heaplink::setOwner(*remainderBlock, heaplink::owner(*s2));
        heaplink::setLnk(remainderBlock->size, static_cast<uint32_t>(static_cast<int32_t>(a0) >> 2));
        remainderBlock->prevAllocAndFlags &= 0xFEFFFFFFu;

        // Call heapFreeLinkBlock
        a2 = s7->tableNum;
        heapFreeLinkBlock(remainderBlock, freeTableBase, static_cast<uint16_t>(a2), s7);

        v0 = s3 - static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(s2));
        v0 -= 32;
        heaplink::setLnk(s2->size, static_cast<uint32_t>(static_cast<int32_t>(v0) >> 2));
    }
    ::kernel::ps2mem::ps2ptr<uint32_t>(s5 - 4)[0] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(s2));
    return ::kernel::ps2mem::ps2ptr<void>(s5);
}

#pragma once

// Exact port of heapFreeLinkBlock (PREVIEW KERNEL 0x40001228)
// Name invented: not in the binary

// <cstdint> intentionally NOT included: this fragment is expanded inside a namespace,
// where a standard header would define std:: names in the wrong scope. ios_malloc.h has it.

// rule 4(b) seam, defined in link/link_bridges.h: [lo, hi) is going onto a free list, so host
// caches keyed by an address inside it are stale. Not in the binary.
extern "C" void aomcc_heapBlockFreed(uint32_t lo, uint32_t hi);

// Exact port of heapFreeLinkBlock (PREVIEW KERNEL 0x40001228)
// Name invented: not in the binary
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- heapFreeLinkBlock is hookable
static void heapFreeLinkBlock(MallocAlloc* blockPtr, uint32_t regionStart, uint16_t sizeClass,
                              MallocPtn* partitionPtr) {
    AOM_MOD_HOOK(heapFreeLinkBlock, blockPtr, regionStart, sizeClass, partitionPtr);

    // The descriptor heads the block; its size field counts the words after its 32 bytes.
    aomcc_heapBlockFreed(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blockPtr)),
                         static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blockPtr)) + 32u +
                             (heaplink::lnk(blockPtr->size) << 2));

    static uint32_t* const rootPtn = ::kernel::ps2mem::ps2ptr<uint32_t>(::kernel::rootPtn);
    static const int8_t* const sizeClassTable = &heapSizeClassTable();

    MallocAlloc* t0 = blockPtr;
    uint32_t v0, v1, a0, blockBytes, bucketOffset;
    uint32_t* bucketHead;
    MallocAlloc* listBlock;
    int8_t val = 0;

    // Lines 1-9
    a0 = heaplink::lnk(t0->size);
    v1 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(rootPtn));
    blockBytes = a0 << 2;

    // Line 8: branch on partition
    if (static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(partitionPtr)) != v1) {
        // NON-ROOT PATH (0x40001328)
        v1 = blockBytes >> 11;
        if (v1 == 0) {
            v0 = 1;
        } else {
            v0 = 1;
            do {
                v1 = static_cast<uint32_t>(static_cast<int32_t>(v1) >> 1);
                v0++;
            } while (v1 != 0);
        }
        v0--;
    } else {
        // ROOT PARTITION PATH
        v0 = (blockBytes < 1025) ? 1u : 0u;
        if (v0 == 0) {
            a0 = blockBytes;
            v1 = static_cast<uint32_t>(static_cast<int32_t>(a0) >> 10);
            v0 = v1 & 0xFF00u;
            if (v0 != 0) {
                v1 = static_cast<uint32_t>(static_cast<int32_t>(a0) >> 18);
                v0 = 20;
            } else {
                v0 = 12;
            }
            v1 = static_cast<uint32_t>(static_cast<int32_t>(v1) >> 1);
            if (v1 == 0) {
                v0 = v0 - 1;
            } else {
                do {
                    v1 = static_cast<uint32_t>(static_cast<int32_t>(v1) >> 1);
                    v0++;
                } while (v1 != 0);
                v0--;
            }
        } else {
            v0 = (blockBytes < 129) ? 1u : 0u;
            if (v0 == 0) {
                v0 = (blockBytes < 193) ? 1u : 0u;
                if (v0 != 0) {
                    a0 = 8;
                } else {
                    a0 = 8;
                    v0 = (blockBytes < 257) ? 1u : 0u;
                    if (v0 != 0) {
                        a0 = 9;
                    } else {
                        v1 = (blockBytes < 513) ? 1u : 0u;
                        v0 = 11;
                        a0 = 10;
                        if (v1 == 0)
                            a0 = v0;
                    }
                }
                v0 = a0;
                v0--;
            } else {
                // Table lookup
                v0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&sizeClassTable[blockBytes]));
                val = *::kernel::ps2mem::ps2ptr<const int8_t>(static_cast<std::uint32_t>(v0));
                v0 = static_cast<uint32_t>(val - 1);
            }
        }
    }

    a0 = sizeClass - 1;
    v1 = (v0 < sizeClass) ? 1u : 0u;
    if (v1 == 0)
        v0 = a0;

    bucketOffset = v0 << 3;
    bucketHead = ps2mem::ps2ptr<uint32_t>(bucketOffset + regionStart);
    if (bucketHead[0] == 0) {
        // Empty list
        uint32_t* bucket = ps2mem::ps2ptr<uint32_t>(bucketOffset + regionStart);
        bucket[0] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(t0));
        bucket[1] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(t0));
        t0->freeNext = 0;
        heaplink::setLnk(t0->freePrev, 0);
        return;
    }
    listBlock = ps2mem::ps2ptr<MallocAlloc>(bucketHead[0]);

    // Insert into list
    v1 = blockBytes >> 2;
    uint32_t* a0_ptr = bucketHead;
    uint32_t t1_cmp = v1;

    while (true) {
        v0 = heaplink::lnk(listBlock->size);
        bool cmp = t1_cmp < v0;

        if (!cmp) {
            v0 = listBlock->freeNext;
            if (v0 == 0) {
                v0 = bucketOffset + regionStart;
                v1 = static_cast<uint32_t>(
                    static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(listBlock))) >> 2);
                ps2mem::ps2ptr<uint32_t>(v0)[1] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(t0));
                listBlock->freeNext = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(t0));
                t0->freeNext = 0;
                heaplink::setLnk(t0->freePrev, v1);
                return;
            }
            listBlock = ps2mem::ps2ptr<MallocAlloc>(v0);
            continue;
        }

        v0 = heaplink::lnk(listBlock->freePrev);
        heaplink::setLnk(t0->freePrev, v0);

        if (v0 == 0) {
            a0_ptr[0] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(t0));
        } else {
            v0 = v0 << 2;
            ps2mem::ps2ptr<MallocAlloc>(v0)->freeNext = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(t0));
        }

        t0->freeNext = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(listBlock));
        heaplink::setLnkAddr(listBlock->freePrev, static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(t0)));
        return;
    }
}

// end body fragment (namespace comes from the includer)

// Exact port of heapAllocCore (PREVIEW KERNEL 0x40001428)
// Name invented: not in the binary

// BODY FRAGMENT: included from ios_malloc.h, which is INSIDE `namespace kernel`.
// Do NOT open a namespace here or include standard headers.

// Exact port of heapAllocCore (PREVIEW KERNEL 0x40001428)
// Name invented: not in the binary
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- heapAllocCore is hookable
static uint32_t* heapAllocCore(MallocPtn* partitionPtr, uint32_t requestSize1, uint32_t requestSize2,
                               uint32_t userData) {
    AOM_MOD_HOOK(heapAllocCore, partitionPtr, requestSize1, requestSize2, userData);
    constexpr uint32_t MASK_24 = kMallocWordMask;
    constexpr uint32_t MASK_HI = kMallocTopByteMask;

    static MallocPtn* const rootPtn = ps2mem::ps2ptr<MallocPtn>(::kernel::rootPtn);
    static const int8_t* const sizeClassTable = &heapSizeClassTable();
    static uint32_t* const freeWordCountCell = &rootPtnRemainWords();

    // ALL register declarations at function scope
    uint32_t allocBytes, alignment, allocWords, classCount, freeTableBase;
    MallocPtn* s5 = partitionPtr;  // Partition ptr (always pointer)
    uint32_t s6 = userData;        // User data (always value)
    MallocAlloc* block;
    uint32_t s0_link;
    MallocAlloc* remainder;
    uint32_t* userPtr;
    uint32_t t0;  // Dual-use: value (=4) then offset/pointer
    uint32_t a0_val, a1_tmp, a0_classIdx, v1_offset;
    bool v0_cmp;
    uint32_t sizeClass, t2_mask, a2_minusOne;
    uint32_t v0_blockSize, a1_blockBytes, v0_prevPtr, v0_prevAddr, a2_next;
    uint32_t a0_flags, v0_shift, v1_log2;
    uint32_t v0_endPlus32, t3_blockEnd;
    uint32_t v1_s1next, v1_nextAddr;
    uint32_t a1_sizeDiff, a2_s1meta, a1_wordDiff;
    uint32_t v0_newSize, v0_newWords, a0_blockWords, v1_freeCount;
    uint32_t a0_word6, a2_meta, a1_userPacked;

    // Function logic begins
    allocBytes = requestSize1;  // 4000142c daddu t1,a1,zero
    s6 = userData;              // 4000143c daddu s6,a3,zero
    alignment = requestSize2;   // 4000146c daddu t4,a2,zero

    // Enforce minimum size of 4
    t0 = 4;                   // 4000144c addiu t0,zero,4
    v0_cmp = allocBytes < 4;  // 40001454 sltiu v0,t1,4
    if (v0_cmp)
        allocBytes = t0;                           // 40001464 movn t1,t0,v0
    v0_cmp = static_cast<int32_t>(alignment) < 4;  // 4000147c slti v0,t4,4
    if (v0_cmp)
        alignment = t0;  // 40001488 movn t4,t0,v0

    // Load partition's first word and extract 24-bit base
    a0_val = heaplink::lnk(s5->freeTable);  // 40001480 lw a0,0(s5) / 4000148c and a0,a0,v1 (v1=0x00FFFFFF)

    // Align t1 down to 4-byte boundary
    a1_tmp = allocBytes + 3;            // 40001478 addiu a1,t1,3
    allocBytes = a1_tmp & 0xFFFFFFFCu;  // 40001494 and t1,a1,v1 (v1=-4)

    freeTableBase = a0_val << 2;  // 4000149c sll t7,a0,2

    // Check if partition is rootPtn
    bool isRootPartition = (s5 == rootPtn);  // 40001498 bne s5,a2,0x40001558

    if (isRootPartition) {
        // ROOT PARTITION: table-based size class selection
        v0_cmp = static_cast<int32_t>(allocBytes) < 1025;  // 400014a0 slti v0,t1,1025
        if (v0_cmp) {
            // Small size: check thresholds
            v0_cmp = static_cast<int32_t>(allocBytes) < 129;  // 400014ac slti v0,t1,129
            if (v0_cmp) {
                // Table lookup
                uint32_t tableIdx = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&sizeClassTable[allocBytes]));
                int8_t tableVal = *::kernel::ps2mem::ps2ptr<const int8_t>(static_cast<std::uint32_t>(tableIdx));
                sizeClass = static_cast<uint32_t>(tableVal);  // 400014c0 lb v0,11440(v0)
            } else {
                v0_cmp = static_cast<int32_t>(allocBytes) < 193;
                if (!v0_cmp) {
                    uint32_t a0_sc = 8;
                    v0_cmp = static_cast<int32_t>(allocBytes) < 257;
                    if (!v0_cmp) {
                        bool v1_cmp = static_cast<int32_t>(allocBytes) < 513;
                        uint32_t v0_tmp = 11;
                        a0_sc = 10;
                        if (!v1_cmp)
                            a0_sc = v0_tmp;  // 400014f0 movz a0,v0,v1
                    } else {
                        a0_sc = 9;  // 400014e0 addiu a0,zero,9
                    }
                    sizeClass = a0_sc;  // 400014f8 daddu v0,a0,zero
                } else {
                    sizeClass = 8;  // 400014d4 addiu a0,zero,8
                }
            }
        } else {
            // Large size: log2 calculation
            uint32_t v1_tmp = allocBytes + 1023;            // 400014a8 addiu v1,t1,1023
            uint32_t a0_sc = allocBytes;                    // 40001504 daddu a0,t1,zero
            v0_cmp = static_cast<int32_t>(allocBytes) < 0;  // 40001500 slti v0,t1,0
            if (v0_cmp)
                a0_sc = v1_tmp;  // 40001508 movn a0,v1,v0

            uint32_t v1_shift = static_cast<uint32_t>(static_cast<int32_t>(a0_sc) >> 10);  // 4000150c sra v1,a0,10
            uint32_t v0_test = v1_shift & 0xFF00u;                                         // 40001510 andi v0,v1,0xff00
            uint32_t a1_sc;
            if (v0_test == 0) {  // 40001514 beq v0,zero,0x40001524
                a1_sc = 12;      // 40001518 addiu a1,zero,12
            } else {
                v1_shift = static_cast<uint32_t>(static_cast<int32_t>(a0_sc) >> 18);  // 4000151c sra v1,a0,18
                a1_sc = 20;                                                           // 40001520 addiu a1,zero,20
            }
            v1_shift = static_cast<uint32_t>(static_cast<int32_t>(v1_shift) >> 1);  // 40001524 sra v1,v1,1
            if (v1_shift == 0) {                                                    // 40001528 beq v1,zero,0x40001598
                sizeClass = a1_sc;
            } else {
                do {
                    v1_shift = static_cast<uint32_t>(static_cast<int32_t>(v1_shift) >> 1);
                    a1_sc++;
                } while (v1_shift != 0);
                sizeClass = a1_sc;
            }
        }
    } else {
        // NON-ROOT PARTITION: simpler log2-based size class
        uint32_t v1_tmp = allocBytes + 1023;                 // 4000155c addiu a0,t1,1023
        uint32_t v0_sc = allocBytes;                         // 40001560 daddu v0,t1,zero
        bool v1_cmp = static_cast<int32_t>(allocBytes) < 0;  // 40001558 slti v1,t1,0
        if (v1_cmp)
            v0_sc = v1_tmp;  // 40001564 movn v0,a0,v1

        uint32_t v1_shift = static_cast<uint32_t>(static_cast<int32_t>(v0_sc) >> 11);  // 40001568 sra v1,v0,11
        if (v1_shift == 0) {  // 4000156c beq v1,zero,0x40001594
            sizeClass = 1;    // 40001570 addiu a1,zero,1
        } else {
            uint32_t a1_sc = 1;  // 40001570 addiu a1,zero,1
            do {
                v1_shift = static_cast<uint32_t>(static_cast<int32_t>(v1_shift) >> 1);
                a1_sc++;
            } while (v1_shift != 0);
            sizeClass = a1_sc;
        }
    }

    // Load partition's size class count
    uint16_t a1_maxClass = s5->tableNum;
    a0_classIdx = sizeClass - 1;
    v1_offset = a0_classIdx << 3;
    allocWords = allocBytes >> 2;
    v0_cmp = a0_classIdx < a1_maxClass;
    t0 = freeTableBase + v1_offset;

    if (!v0_cmp) {  // 400015ac beq v0,zero,0x4000162c
        // No suitable size class
        return nullptr;  // 40001630 daddu v0,zero,zero
    }

    // Search free list
    classCount = a1_maxClass;  // 400015b4 daddu t6,a1,zero
    while (true) {
        s0_link = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(t0));
        if (s0_link == 0) {
            a0_classIdx++;
            v0_cmp = a0_classIdx < classCount;
            if (!v0_cmp) {
                return nullptr;
            }
            t0 = t0 + 8;  // 40001628 addiu t0,t0,8
            continue;
        }

        a2_minusOne = alignment - 1;  // 400015c8 addiu a2,t4,-1
        t2_mask = ~a2_minusOne;       // 400015d0 nor t2,zero,a2

        // Check block size
        bool found = false;
        while (s0_link != 0) {
            block = ps2mem::ps2ptr<MallocAlloc>(s0_link);
            v0_blockSize = heaplink::lnk(block->size);
            a1_blockBytes = v0_blockSize << 2;
            v0_cmp = v0_blockSize < allocWords;
            if (!v0_cmp) {
                // Block is large enough, check if split fits
                uint32_t s2_tmp =
                    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(block)) + 36;  // 400015ec addiu s2,s0,36
                uint32_t v0_base =
                    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(block)) + 32;  // 400015f0 addiu v0,s0,32
                uint32_t v1_aligned = (s2_tmp + a2_minusOne) & t2_mask;              // 400015f4/400015fc addu+and
                uint32_t s2_aligned_tmp = v1_aligned;
                t3_blockEnd = v0_base + a1_blockBytes;
                uint32_t s1_tmp = s2_aligned_tmp + allocBytes;
                v0_cmp = t3_blockEnd < s1_tmp;
                if (!v0_cmp) {
                    // Found suitable block!
                    userPtr = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(s2_aligned_tmp));
                    remainder = ps2mem::ps2ptr<MallocAlloc>(s1_tmp);
                    // 4000160c (beql delay slot, taken arm only): the block header word.
                    userPtr[-1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(block));
                    found = true;
                    break;
                }
            }
            s0_link = block->freeNext;  // 40001610 lw s0,28(s0)
        }

        if (found)
            break;

        // Try next size class
        a0_classIdx++;
        v0_cmp = a0_classIdx < classCount;
        if (!v0_cmp) {
            return nullptr;
        }
        t0 = t0 + 8;
    }

    // Unlink block from free list (0x40001638-0x40001694)
    v0_prevPtr = heaplink::lnk(block->freePrev);
    v0_prevAddr = v0_prevPtr << 2;
    a2_next = block->freeNext;

    if (v0_prevAddr == 0) {  // 4000164c beq v0,zero,0x40001660
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(t0)) = a2_next;  // 40001660 sw a2,0(t0)
    } else {
        ps2mem::ps2ptr<MallocAlloc>(v0_prevAddr)->freeNext = a2_next;  // 40001658 sw a2,28(v0)
    }

    if (a2_next != 0) {  // 40001664 beq a2,zero,0x40001690
        MallocAlloc* a2_nextPtr = ps2mem::ps2ptr<MallocAlloc>(a2_next);
        heaplink::setLnk(a2_nextPtr->freePrev, heaplink::lnk(block->freePrev));  // 4000166c..4000168c
    } else {
        ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(t0))[1] = v0_prevAddr;  // 40001690 sw v0,4(t0)
    }

    // Update block metadata (0x40001694-0x40001724)
    a0_flags = block->prevAllocAndFlags;
    a0_flags |= kMallocInUse;
    a0_flags &= ~kMallocHoldsPartition;
    block->prevAllocAndFlags = a0_flags;
    heaplink::setLnk(block->requestWords, allocWords);  // 4000169c..400016d8

    // Calculate log2(t4/8) for metadata (0x400016c8-0x400016fc)
    v0_shift = alignment >> 3;  // 400016c8 sra v0,t4,3
    v1_log2 = 0;                // 400016d0 daddu v1,zero,zero
    if (v0_shift != 0) {        // 400016d4 beq v0,zero,0x400016fc
        do {
            v1_log2++;
            uint32_t v0_shiftBy = v1_log2 + 3;
            v0_shift = alignment >> v0_shiftBy;
        } while (v0_shift != 0);
    }

    // Pack log2 into metadata (0x400016fc-0x40001724)
    uint32_t a0_meta = block->prevAllocAndFlags;                                     // 400016fc lw a0,12(s0)
    a0_meta &= ~(kMallocAlignLog2Mask << kMallocAlignLog2Shift);                     // 4000170c and a0,a0,v0
    uint32_t v1_packed = (v1_log2 & kMallocAlignLog2Mask) << kMallocAlignLog2Shift;  // 40001708/40001714 andi+sll
    a0_meta |= v1_packed;                                                            // 4000171c or a0,a0,v1
    block->prevAllocAndFlags = a0_meta;                                              // 40001724 sw a0,12(s0)

    // Check if remainder should be returned to free list
    v0_endPlus32 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(remainder)) + 32;  // 40001710 addiu v0,s1,32
    v0_cmp = v0_endPlus32 < t3_blockEnd;                                                // 40001718 sltu v0,v0,t3

    if (v0_cmp) {  // 40001720 beq v0,zero,0x40001834
        // Split block: return remainder to free list via heapFreeLinkBlock

        // Link s1 and s0 (0x40001728-0x4000179c)
        heaplink::setLnkAddr(remainder->prevAllocAndFlags,
                             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(block)));  // 40001728..40001750
        heaplink::setLnk(remainder->nextAlloc, heaplink::lnk(block->nextAlloc));          // 40001744..40001768
        heaplink::setLnkAddr(block->nextAlloc,
                             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(remainder)));  // 4000176c..40001778

        v1_s1next = heaplink::lnk(remainder->nextAlloc);
        if (v1_s1next != 0) {
            v1_nextAddr = v1_s1next << 2;
            MallocAlloc* const nextBlock = ps2mem::ps2ptr<MallocAlloc>(v1_nextAddr);
            heaplink::setLnkAddr(nextBlock->prevAllocAndFlags,
                                 static_cast<uint32_t>(reinterpret_cast<uintptr_t>(remainder)));  // 4000178c..98
        }

        // Copy size bytes from s0 to s1 (0x4000179c-0x40001808)
        a1_sizeDiff =
            t3_blockEnd - static_cast<uint32_t>(reinterpret_cast<uintptr_t>(remainder));  // 400017a0 subu a1,t3,s1
        a1_sizeDiff -= 32;                                                                // 400017a8 addiu a1,a1,-32
        heaplink::setOwner(*remainder, heaplink::owner(*block));                          // 4000179c..400017f0
        a2_s1meta = remainder->prevAllocAndFlags;
        a1_wordDiff = a1_sizeDiff >> 2;
        a2_s1meta &= ~kMallocInUse;
        remainder->prevAllocAndFlags = a2_s1meta;
        heaplink::setLnk(remainder->size, a1_wordDiff);  // 400017dc..400017fc

        // Call heapFreeLinkBlock to return remainder
        MallocAlloc* a0_block = remainder;
        uint32_t a1_region = freeTableBase;
        uint16_t a2_sizeClass = s5->tableNum;
        MallocPtn* a3_partition = s5;
        heapFreeLinkBlock(a0_block, a1_region, a2_sizeClass, a3_partition);

        // Update s0's size to reflect the split
        v0_newSize = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(remainder)) -
                     static_cast<uint32_t>(reinterpret_cast<uintptr_t>(block));  // 40001814 subu v0,s1,s0
        v0_newSize -= 32;                                                        // 4000181c addiu v0,v0,-32
        v0_newWords = v0_newSize >> 2;                                           // 40001820 sra v0,v0,2
        heaplink::setLnk(block->size, v0_newWords);                              // 40001818..40001830
    }

    // Final metadata updates (0x40001834-0x400018ac)
    if (s5 == rootPtn) {  // 40001834/40001838 addiu+bnel
        // Update free word count for root partition
        a0_blockWords = heaplink::lnk(block->size);
        v1_freeCount = freeWordCountCell[0];
        v1_freeCount -= a0_blockWords;
        freeWordCountCell[0] = v1_freeCount;
    }

    // Pack userData into metadata
    a0_word6 = block->pc;                 // 40001864 lw a0,24(s0)
    a2_meta = block->prevAllocAndFlags;   // 4000186c lw a2,12(s0)
    a1_userPacked = (s6 >> 2) & MASK_24;  // 40001870/40001880 sra+and
    a0_word6 &= MASK_HI;
    a2_meta &= 0x9FFFFFFFu;
    a0_word6 |= a1_userPacked;
    block->prevAllocAndFlags = a2_meta;
    block->pc = a0_word6;

    // Clear flags
    block->nameLo = 0;   // 400018a0 sb zero,19(s0)
    block->nameHi = 0;   // 400018a4 sb zero,27(s0)
    block->nameMid = 0;  // 400018a8 sb zero,23(s0)

    // Return allocated block (aligned start)
    return userPtr;  // 40001890 daddu v0,s2,zero
}

// end body fragment

// BODY FRAGMENT: included from ios_malloc.h, which is INSIDE `namespace kernel`.

static uint32_t* heapAllocCore(MallocPtn* partitionPtr, uint32_t requestSize1, uint32_t requestSize2,
                               uint32_t userData);
extern "C" void* memcpy(void* dest, const void* src, size_t n);
static void heapFreeCoalesceBlock(uint32_t* arg_a0);

// Exact port of heapRealloc (PREVIEW KERNEL 0x40002A38), unnamed FUN_40002a38
// Name invented: not in the binary
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- heapRealloc is hookable
static uint32_t* heapRealloc(uint32_t partition, uint32_t* block, uint32_t size, uint32_t alignment) {
    AOM_MOD_HOOK(heapRealloc, partition, block, size, alignment);
    constexpr uint32_t MASK_24 = kMallocWordMask;
    constexpr uint32_t MASK_HI = kMallocTopByteMask;
    // callerPc: the return address of iosReallocAlign's jal here (its only caller), +0x50 in that body.
    const uint32_t callerPc =
        ::kernel::name_registry::kRetailSides[::kernel::name_registry::fn::kernel::iosReallocAlign].origin + 0x50u;

    MallocPtn* const ptn = ps2mem::ps2ptr<MallocPtn>(partition);
    const uint32_t align = (static_cast<int32_t>(alignment) < 4) ? 4u : alignment;  // 40002a50/64 slti
    const uint32_t alignedSize = (size + 3u) & ~3u;                                 // 40002a48/5c

    if (block == nullptr)                                         // 40002a78
        return heapAllocCore(ptn, alignedSize, align, callerPc);  // 40002c50..58

    MallocAlloc* const desc = ps2mem::ps2ptr<MallocAlloc>(block[-1]);  // 40002a80 lw s0,-4(s4)
    const uint32_t descAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(desc));
    const uint32_t owner = heaplink::owner(*desc);                                  // 40002a90..ad8
    const uint32_t dataStart = descAddr + 36u;                                      // 40002a94
    const uint32_t pad = ((dataStart + (align - 1u)) & ~(align - 1u)) - dataStart;  // 40002abc..cc
    const uint32_t room = ((heaplink::lnk(desc->size) << 2) - 4u) - pad;            // 40002ac8..dc
    const uint32_t oldSize = heaplink::lnk(desc->requestWords) << 2;                // 40002ab8 / 40002ad4/ae4

    if (partition == owner) {                                                                         // 40002ae0
        const uint32_t w3 = desc->prevAllocAndFlags;                                                  // 40002ae8
        const int32_t oldAlign = 1 << (((w3 >> kMallocAlignLog2Shift) & kMallocAlignLog2Mask) + 2u);  // 40002aec..fc
        if (!(oldAlign < static_cast<int32_t>(align)) && !(room < alignedSize)) {                     // 40002b00..10
            heaplink::setLnk(desc->requestWords,
                             static_cast<uint32_t>(static_cast<int32_t>(alignedSize) >> 2));  // 40002b18..30
            uint32_t shift = 0;                                                               // 40002b38
            if ((static_cast<int32_t>(align) >> 3) != 0) {                                    // 40002b2c/34
                do {
                    ++shift;
                } while ((static_cast<int32_t>(align) >> (shift + 3u)) != 0);  // 40002b3c..58
            }
            desc->pc = (desc->pc & MASK_HI) | ((callerPc >> 2) & MASK_24);  // 40002b5c..98
            desc->prevAllocAndFlags = (w3 & ~(kMallocAlignLog2Mask << kMallocAlignLog2Shift)) |
                                      ((shift & kMallocAlignLog2Mask) << kMallocAlignLog2Shift);  // 40002b84..a0
            return block;                                                                         // 40002b80
        }
    }

    uint32_t* const newBlock = heapAllocCore(ptn, alignedSize, align, callerPc);  // 40002ba8..b4
    memcpy(newBlock, block, (alignedSize < oldSize) ? alignedSize : oldSize);     // 40002bbc..d0 movz
    MallocAlloc* const newDesc = ps2mem::ps2ptr<MallocAlloc>(newBlock[-1]);       // 40002bd8 lw t0,-4(s2)
    // 40002bdc..c44: carry old bytes 19/23/27 and word-3 bits 29-30 over to the new descriptor.
    const uint32_t lo2 = (desc->prevAllocAndFlags >> 29) & 3u;
    const uint32_t v0 = (static_cast<uint32_t>(desc->nameHi) << 18) | lo2;
    const uint32_t v1 = v0 | (static_cast<uint32_t>(desc->nameLo) << 2) | (static_cast<uint32_t>(desc->nameMid) << 10);
    newDesc->prevAllocAndFlags = (newDesc->prevAllocAndFlags & 0x9FFFFFFFu) | (v0 << 29);  // 40002c30
    newDesc->nameHi = static_cast<uint8_t>(static_cast<int32_t>(v1) >> 18);                // 40002c34
    newDesc->nameLo = static_cast<uint8_t>(static_cast<int32_t>(v1) >> 2);                 // 40002c3c
    newDesc->nameMid = static_cast<uint8_t>(static_cast<int32_t>(v1) >> 10);               // 40002c44
    heapFreeCoalesceBlock(block);                                                          // 40002c40
    return newBlock;                                                                       // 40002c4c
}

// MSVC 19.44 (/O2 since the heap_link.h accessors, /O1, or a cold function under /USEPROFILE) spills ESI into the
// slot of a pushed callee-saved register, and every caller gets it back as the owner partition.
// Every MSVC build compiles it unoptimized; PGO overrides optimize("t").
#if defined(_MSC_VER) && !defined(__clang__)
#pragma optimize("", off)
#endif
// Exact port of heapFreeCoalesceBlock (PREVIEW KERNEL 0x40002220)
// Name invented: not in the binary
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- heapFreeCoalesceBlock is hookable

// BODY FRAGMENT: must be included at global scope inside namespace kernel.

static void heapFreeCoalesceBlock(uint32_t* arg_a0) {
    AOM_MOD_HOOK(heapFreeCoalesceBlock, arg_a0);
    static uint32_t* const rootPtn = ::kernel::ps2mem::ps2ptr<uint32_t>(::kernel::rootPtn);
    static uint32_t* const rootAllocCount = &rootPtnRemainWords();
    static const int8_t* const sizeClassTable = &heapSizeClassTable();

    // Declare all MIPS registers once at function scope
    uint32_t v0, v1, a0, a1, a2, a3;
    MallocAlloc* freedBlock;
    MallocAlloc* prevBlock;
    MallocAlloc* nextBlock;
    MallocAlloc* freeNextBlock;
    MallocPtn* ownerPtn;
    uint32_t* t1;
    uint32_t* t2;
    uint32_t* t3;
    uint32_t nextBlockAddr, ownerPtnAddr, freeTableBase, rootPtnAddr;

    // Prologue: 40002220-4000222c
    // sp-=16, save ra

    // 40002230-40002238
    rootPtnAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rootPtn));  // 40002230/38 lui+addiu: 0x40032D38

    freedBlock = ps2mem::ps2ptr<MallocAlloc>(*reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(arg_a0) - 4));

    // 4000223c-40002264: the owner partition from packed bytes at offsets 3,7,11
    ownerPtnAddr = heaplink::owner(*freedBlock);
    ownerPtn = ps2mem::ps2ptr<MallocPtn>(ownerPtnAddr);
    nextBlockAddr = heaplink::lnk(freedBlock->nextAlloc) << 2;  // offset 8
    nextBlock = ps2mem::ps2ptr<MallocAlloc>(nextBlockAddr);
    a3 = heaplink::lnk(freedBlock->prevAllocAndFlags) << 2;  // offset 12
    prevBlock = ps2mem::ps2ptr<MallocAlloc>(a3);
    freeTableBase = heaplink::lnk(ownerPtn->freeTable) << 2;

    // 4000227c: Check if size class == rootPtn
    if (ownerPtnAddr == rootPtnAddr) {
        // 40002284-4000229c: Root partition path - increment alloc count
        v1 = heaplink::lnk(freedBlock->size);
        v0 = *rootAllocCount;
        v0 = v0 + v1;
        *rootAllocCount = v0;
    }

    // 400022a0: Check if a3 (second object pointer) is null
    if (a3 != 0) {
        // 400022a8-400022b0: Check flag bit 0 at offset 15 of second object
        v0 = prevBlock->flagByte;
        v0 = v0 & 0x0001;
        if (v0 == 0) {
            // 400022b4-400022d0: Relink second object (a3)
            heaplink::setLnk(prevBlock->nextAlloc, heaplink::lnk(freedBlock->nextAlloc));  // offset 8

            // 400022cc-400022e8: If nextBlockAddr is not null, update its back pointer
            if (nextBlockAddr != 0)
                heaplink::setLnk(nextBlock->prevAllocAndFlags, heaplink::lnk(freedBlock->prevAllocAndFlags));

            // 400022ec-400022f4: Extract index from second object
            a0 = heaplink::lnk(prevBlock->size) << 2;

            // 400022f8: Check if size class == rootPtn for size calculation
            if (ownerPtnAddr != rootPtnAddr) {
                // 400023b8-400023e4: Non-root partition size class
                v0 = a0;  // 400022fc daddu v0,a0,zero (bne delay slot): a0 is already the size in bytes
                a0 = v0 >> 11;
                if (a0 == 0) {
                    v1 = 1;
                } else {
                    v1 = 1;
                    do {
                        a0 = static_cast<int32_t>(a0) >> 1;
                        v1 = v1 + 1;
                    } while (a0 != 0);
                }
                a0 = v1;
            } else {
                // 40002300-40002358: Root partition size class calculation
                v0 = (static_cast<int32_t>(a0) < 1025) ? 1 : 0;
                if (v0 == 0) {
                    // 40002360-400023b0: Large size calculation
                    v1 = (static_cast<int32_t>(a0) < 0) ? 1 : 0;
                    a1 = a0;
                    if (v1 != 0) {
                        a1 = a0 + 1023;
                    }
                    a0 = static_cast<int32_t>(a1) >> 10;
                    v0 = a0 & 0xFF00;
                    if (v0 == 0) {
                        v1 = 12;
                    } else {
                        a0 = static_cast<int32_t>(a1) >> 18;
                        v1 = 20;
                    }
                    a0 = static_cast<int32_t>(a0) >> 1;
                    if (a0 == 0) {
                        a0 = v1;
                    } else {
                        // Loop: count leading zeros
                        do {
                            a0 = static_cast<int32_t>(a0) >> 1;
                            v1 = v1 + 1;
                        } while (a0 != 0);
                        a0 = v1;
                    }
                } else {
                    v0 = (static_cast<int32_t>(a0) < 129) ? 1 : 0;
                    if (v0 == 0) {
                        // 40002310-40002328: Check range 129-192
                        v0 = (static_cast<int32_t>(a0) < 193) ? 1 : 0;
                        if (v0 != 0) {
                            a1 = 8;
                        } else {
                            a1 = 8;
                            v0 = (static_cast<int32_t>(a0) < 257) ? 1 : 0;
                            if (v0 != 0) {
                                a1 = 9;
                            } else {
                                v1 = (static_cast<int32_t>(a0) < 513) ? 1 : 0;
                                v0 = 11;
                                a1 = 10;
                                if (v1 == 0)
                                    a1 = v0;
                            }
                        }
                        a0 = a1;
                    } else {
                        // 40002318-40002328: Table lookup for small sizes
                        a0 = sizeClassTable[a0];
                    }
                }
            }

            // 400023e8-4000241c: Load next pointer and link it
            v0 = heaplink::lnk(prevBlock->freePrev);  // offset 20
            a0 = a0 - 1;
            a0 = a0 << 3;
            v0 = v0 << 2;
            v1 = a0 + freeTableBase;
            if (v0 == 0) {
                // 40002418: Store to partition list head
                a2 = prevBlock->freeNext;  // offset 28
                ps2mem::ps2ptr<uint32_t>(v1)[0] = a2;
            } else {
                // 40002410-40002414: Store to next block's back pointer
                a2 = prevBlock->freeNext;  // offset 28
                ps2mem::ps2ptr<MallocAlloc>(v0)->freeNext = a2;
            }

            // 4000241c-40002448: If next block exists, update its back pointer
            if (a2 == 0) {
                // 40002448: Store to partition tail
                ps2mem::ps2ptr<uint32_t>(v1)[1] = v0;
            } else {
                freeNextBlock = ps2mem::ps2ptr<MallocAlloc>(a2);
                heaplink::setLnk(freeNextBlock->freePrev, heaplink::lnk(prevBlock->freePrev));  // offset 20
            }

            // 4000244c-40002484: Update offset field in second object
            v0 = heaplink::lnk(freedBlock->size);
            v0 = v0 << 2;
            v0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(freedBlock)) + v0;
            freedBlock = prevBlock;
            v0 = v0 - a3;
            v0 = static_cast<int32_t>(v0) >> 2;
            heaplink::setLnk(prevBlock->size, v0);
        }
    }

    // 40002488: Check if nextBlockAddr is null
    if (nextBlockAddr != 0) {
        // 40002490-4000249c: Check flag bit 0 at offset 15 of first object
        v0 = nextBlock->flagByte;
        v0 = v0 & 0x0001;
        if (v0 == 0) {
            // 400024a0-400024ec: Relink the next block - mirror of second object logic
            heaplink::setLnk(freedBlock->nextAlloc, heaplink::lnk(nextBlock->nextAlloc));  // offset 8
            v0 = heaplink::lnk(nextBlock->size);
            v0 = v0 << 2;
            v0 = static_cast<uint32_t>(nextBlockAddr) + v0;
            v0 = v0 - static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(freedBlock));
            v0 = static_cast<int32_t>(v0) >> 2;
            heaplink::setLnk(freedBlock->size, v0);

            // 400024f0-40002514: Update linked neighbor if exists
            v0 = heaplink::lnk(nextBlock->nextAlloc);
            if (v0 != 0) {
                a0 = v0 << 2;
                heaplink::setLnk(ps2mem::ps2ptr<MallocAlloc>(a0)->prevAllocAndFlags,
                                 heaplink::lnk(nextBlock->prevAllocAndFlags));
            }

            // 40002518-40002524: Get size and check partition
            v1 = rootPtnAddr;  // t6+11576 (rootPtn)
            a0 = heaplink::lnk(nextBlock->size) << 2;

            if (ownerPtnAddr != v1) {
                v0 = a0;  // 4000252c daddu v0,a0,zero
                a0 = v0 >> 11;
                if (a0 == 0) {
                    v1 = 1;
                } else {
                    v1 = 1;
                    do {
                        a0 = static_cast<int32_t>(a0) >> 1;
                        v1 = v1 + 1;
                    } while (a0 != 0);
                }
                a0 = v1;
            } else {
                // 40002530-40002588: Root partition size class calculation (second object)
                v0 = (static_cast<int32_t>(a0) < 1025) ? 1 : 0;
                if (v0 == 0) {
                    v1 = (static_cast<int32_t>(a0) < 0) ? 1 : 0;
                    a1 = a0;
                    if (v1 != 0) {
                        a1 = a0 + 1023;
                    }
                    a0 = static_cast<int32_t>(a1) >> 10;
                    v0 = a0 & 0xFF00;
                    if (v0 == 0) {
                        v1 = 12;
                    } else {
                        a0 = static_cast<int32_t>(a1) >> 18;
                        v1 = 20;
                    }
                    a0 = static_cast<int32_t>(a0) >> 1;
                    if (a0 == 0) {
                        a0 = v1;
                    } else {
                        do {
                            a0 = static_cast<int32_t>(a0) >> 1;
                            v1 = v1 + 1;
                        } while (a0 != 0);
                        a0 = v1;
                    }
                } else {
                    v0 = (static_cast<int32_t>(a0) < 129) ? 1 : 0;
                    if (v0 == 0) {
                        v0 = (static_cast<int32_t>(a0) < 193) ? 1 : 0;
                        if (v0 != 0) {
                            a1 = 8;
                        } else {
                            a1 = 8;
                            v0 = (static_cast<int32_t>(a0) < 257) ? 1 : 0;
                            if (v0 != 0) {
                                a1 = 9;
                            } else {
                                v1 = (static_cast<int32_t>(a0) < 513) ? 1 : 0;
                                v0 = 11;
                                a1 = 10;
                                if (v1 == 0)
                                    a1 = v0;
                            }
                        }
                        a0 = a1;
                    } else {
                        a0 = sizeClassTable[a0];
                    }
                }
            }

            // 40002618-4000267c: Link second object (mirror of first object linking)
            v0 = heaplink::lnk(nextBlock->freePrev);  // offset 20
            a0 = a0 - 1;
            a0 = a0 << 3;
            v0 = v0 << 2;
            v1 = a0 + freeTableBase;
            if (v0 == 0) {
                a2 = nextBlock->freeNext;
                ps2mem::ps2ptr<uint32_t>(v1)[0] = a2;
            } else {
                a2 = nextBlock->freeNext;
                ps2mem::ps2ptr<MallocAlloc>(v0)->freeNext = a2;
            }

            if (a2 == 0) {
                ps2mem::ps2ptr<uint32_t>(v1)[1] = v0;
            } else {
                freeNextBlock = ps2mem::ps2ptr<MallocAlloc>(a2);
                heaplink::setLnk(freeNextBlock->freePrev, heaplink::lnk(nextBlock->freePrev));
            }
        }
    }
    // 4000267c-400026a8: Clear flag and tail-call heapFreeLinkBlock
    v1 = freedBlock->prevAllocAndFlags;  // offset 12
    v0 = 0xFEFFFFFFu;
    v1 = v1 & v0;
    a0 = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(freedBlock));
    freedBlock->prevAllocAndFlags = v1;
    a1 = freeTableBase;
    a3 = ownerPtnAddr;
    a2 = ownerPtn->tableNum;

    // 400026a4: Tail call to heapFreeLinkBlock (j 0x40001228)
    heapFreeLinkBlock(ps2mem::ps2ptr<MallocAlloc>(a0), a1, a2, ps2mem::ps2ptr<MallocPtn>(a3));
}
#if defined(_MSC_VER) && !defined(__clang__)
#pragma optimize("", on)
#endif

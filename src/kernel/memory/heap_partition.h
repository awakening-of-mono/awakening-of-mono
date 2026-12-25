#pragma once

// BODY FRAGMENT: included from ios_malloc.h, which is INSIDE `namespace kernel`.

// Exact port of heapCreatePartition (PREVIEW KERNEL 0x40002C88), unnamed FUN_40002c88
// Name invented: not in the binary
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- heapCreatePartition is hookable
inline void* heapCreatePartition(uint32_t parentPartition, uint32_t requestedSize, uint32_t returnAddr) {
    AOM_MOD_HOOK(heapCreatePartition, parentPartition, requestedSize, returnAddr);
    const int8_t* const sizeClassTable = &heapSizeClassTable();

    const uint32_t alignedSize = (requestedSize + 3u) & ~3u;  // 40002c88..94
    const uint32_t blockBytes = alignedSize + 4u;             // 40002ca4

    uint32_t sizeClass;                                // s4
    if (::kernel::rootPtn != 0u) {                     // 40002cc0
        int32_t v = static_cast<int32_t>(blockBytes);  // 40002d78..80
        if (v < 0)
            v += 1023;
        int32_t a1 = v >> 11;  // 40002d84
        sizeClass = 1u;        // 40002d8c
        while (a1 != 0) {
            a1 >>= 1;
            ++sizeClass;
        }  // 40002d90..a8
    } else if (static_cast<int32_t>(blockBytes) < 1025) {                   // 40002cc8
        if (static_cast<int32_t>(blockBytes) < 129)                         // 40002cd4
            sizeClass = static_cast<uint32_t>(sizeClassTable[blockBytes]);  // 40002ce8 lb
        else if (static_cast<int32_t>(blockBytes) < 193)
            sizeClass = 8u;
        else if (static_cast<int32_t>(blockBytes) < 257)
            sizeClass = 9u;
        else
            sizeClass = (static_cast<int32_t>(blockBytes) < 513) ? 10u : 11u;  // 40002d0c..1c
    } else {
        const int32_t roundedBytes = (static_cast<int32_t>(blockBytes) < 0)  // 40002d20..28
                                         ? static_cast<int32_t>(alignedSize + 1027u)
                                         : static_cast<int32_t>(blockBytes);
        int32_t a1 = roundedBytes >> 10;  // 40002d2c
        sizeClass = 12u;
        if ((a1 & 0xFF00) != 0) {
            a1 = roundedBytes >> 18;
            sizeClass = 20u;
        }  // 40002d30..40
        a1 >>= 1;  // 40002d44
        while (a1 != 0) {
            a1 >>= 1;
            ++sizeClass;
        }  // 40002d50..68
    }

    const uint32_t classOffset = sizeClass << 3;  // 40002db0
    uint32_t* const ptnBlock = heapAllocCore(     // 40002dbc
        ps2mem::ps2ptr<MallocPtn>(parentPartition), classOffset + 48u + alignedSize, 4u, returnAddr);
    if (ptnBlock == nullptr)
        return nullptr;  // 40002dc8
    const uint32_t ptnAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ptnBlock));
    MallocPtn* const ptn = ps2mem::ps2ptr<MallocPtn>(ptnAddr);

    MallocAlloc* const blockDesc = ps2mem::ps2ptr<MallocAlloc>(ptnBlock[-1]);  // 40002dd0 lw v1,-4(s2)
    const uint32_t freeTableAddr = ptnAddr + 12u;                              // 40002dd4
    const uint32_t descAddr = freeTableAddr + classOffset;                     // 40002de8
    blockDesc->prevAllocAndFlags |= kMallocHoldsPartition;                     // 40002dec/df4
    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(freeTableAddr)), 0, classOffset);  // 40002df0

    ptn->tableNum = static_cast<uint16_t>(sizeClass);     // 40002df8
    heaplink::setLnkAddr(ptn->freeTable, freeTableAddr);  // 40002dfc..24

    // The owner back-link is packed into bytes 3/7/11 BEFORE words 0 and 2 are read back, so their
    // top bytes are the link just written (0x40002E2C/34 precede the loads at 0x40002E3C/4C).
    MallocAlloc* const desc = ps2mem::ps2ptr<MallocAlloc>(descAddr);
    heaplink::setOwner(*desc, ptnAddr);             // 40002e18..6c
    heaplink::setLnk(desc->nextAlloc, 0);           // 40002e4c/74
    heaplink::setLnk(desc->size, blockBytes >> 2);  // 40002e3c/7c
    heaplink::setLnk(desc->prevAllocAndFlags, 0);   // 40002e44/84
    desc->prevAllocAndFlags &= ~kMallocInUse;
    heaplink::setLnkAddr(ptn->firstBlock, descAddr);  // 40002e8c..9c

    heapFreeLinkBlock(desc, freeTableAddr,  // 40002e98
                      static_cast<uint16_t>(sizeClass), ptn);
    return ptnBlock;  // 40002ea0
}

// BODY FRAGMENT: included from ios_malloc.h, which is INSIDE `namespace kernel`.

// Exact port of iosInitRootPartition (PREVIEW KERNEL 0x40002EC8)
// Name invented: not in the binary
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- iosInitRootPartition is hookable
inline void iosInitRootPartition(uint32_t partition, uint32_t infoAreaLow, uint32_t infoAreaHigh, uint32_t allocSize) {
    AOM_MOD_HOOK(iosInitRootPartition, partition, infoAreaLow, infoAreaHigh, allocSize);
    static const int8_t* const sizeClassTable = &heapSizeClassTable();
    constexpr uint32_t ROOT_PTN_ADDR = ::kernel::rootPtn;

    // 40002ecc..2f04: align infoAreaLow UP to 4, infoAreaHigh DOWN to 4; size = hi - lo.
    uint32_t regionLo = (infoAreaLow + 3u) & ~3u;
    uint32_t regionHi = infoAreaHigh & ~3u;
    uint32_t size = regionHi - regionLo;

    // 40002f10: root vs. non-root branch.
    uint32_t sizeClass;
    if (partition == ROOT_PTN_ADDR) {
        if (size < 1025u) {
            if (size < 129u) {
                sizeClass = static_cast<uint32_t>(static_cast<int32_t>(sizeClassTable[size]));  // 40002f30..44
            } else if (size < 193u) {
                sizeClass = 8u;  // 40002f48..4c
            } else if (size < 257u) {
                sizeClass = 9u;  // 40002f50..58
            } else if (size < 513u) {
                sizeClass = 10u;  // 40002f5c..64
            } else {
                sizeClass = 11u;  // 40002f60..6c
            }
        } else {
            // 40002f70..3000: large size, log2 bucket.
            uint32_t adjSize = size;
            if (static_cast<int32_t>(size) < 0)
                adjSize = size + 1023u;  // 40002f20/74
            uint32_t shifted = static_cast<uint32_t>(static_cast<int32_t>(adjSize) >> 10);
            uint32_t cls;
            if ((shifted & 0xFF00u) != 0u) {
                shifted = static_cast<uint32_t>(static_cast<int32_t>(adjSize) >> 18);
                cls = 20u;
            } else {
                cls = 12u;
            }
            shifted = static_cast<uint32_t>(static_cast<int32_t>(shifted) >> 1);
            while (shifted != 0u) {
                shifted = static_cast<uint32_t>(static_cast<int32_t>(shifted) >> 1);
                cls++;
            }
            sizeClass = cls;
        }
    } else {
        // 40002fc8..2ffc: non-root, log2 bucket seeded from size>>11, class starts at 1.
        uint32_t adjSize = size;
        if (static_cast<int32_t>(size) < 0)
            adjSize = size + 1023u;
        uint32_t shifted = static_cast<uint32_t>(static_cast<int32_t>(adjSize) >> 11);
        uint32_t cls = 1u;
        while (shifted != 0u) {
            shifted = static_cast<uint32_t>(static_cast<int32_t>(shifted) >> 1);
            cls++;
        }
        sizeClass = cls;
    }

    // 40003000/2f40: classOffset = sizeClass * 8; descriptor = regionLo + classOffset.
    uint32_t classOffset = sizeClass << 3;
    uint32_t descriptorAddr = regionLo + classOffset;

    // 40003008..3024: enough-room check (both branches compute the same formula -- see banner).
    uint32_t requiredEnd = descriptorAddr + 32u;
    if (regionHi < requiredEnd) {
        iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::kernel::strRootPartitionInfoArea)));  // 4000301c/20
    }
    uint32_t remainingWords =
        static_cast<uint32_t>(static_cast<int32_t>(regionHi - requiredEnd) >> 2);  // 40003024/3030 subu/sra

    // 40003028..3040: zero the new free-list array, publish the remaining word count.
    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(regionLo)), 0, classOffset);  // 4000303c
    rootPtnRemainWords() = remainingWords;                                                              // 40003040

    // 40003044..3074: partition[0] = (partition[0] & 0xFF000000) | ((regionLo>>2) & 0x00FFFFFF);
    //                 partition[4] = sizeClass (halfword).
    MallocPtn* const ptn = ps2mem::ps2ptr<MallocPtn>(partition);
    heaplink::setLnkAddr(ptn->freeTable, regionLo);
    ptn->tableNum = static_cast<uint16_t>(sizeClass);

    // 4000307c..3084: the owner bytes 03/07/0B MUST be written before the size / nextAlloc
    // read-modify-writes below, whose top bytes they are.
    MallocAlloc* const descriptor = ps2mem::ps2ptr<MallocAlloc>(descriptorAddr);
    heaplink::setOwner(*descriptor, partition);  // 40003060 (sra; positive addr, == logical)

    heaplink::setLnk(descriptor->size, remainingWords);
    heaplink::setLnk(descriptor->nextAlloc, 0);
    heaplink::setLnk(descriptor->prevAllocAndFlags, 0);
    descriptor->prevAllocAndFlags &= ~kMallocInUse;

    // 400030dc..30ec: partition[8] = (partition[8] & 0xFF000000) | ((descriptorAddr>>2) & 0x00FFFFFF).
    heaplink::setLnkAddr(ptn->firstBlock, descriptorAddr);

    // 400030e8: link the new descriptor into the free-list table at regionLo.
    heapFreeLinkBlock(descriptor, regionLo, static_cast<uint16_t>(sizeClass), ptn);

    // 400030f0: ra right after the (leaf) heapFreeLinkBlock call returns == this call site's
    // own return address, +0x228 in the RETAIL body.
    const uint32_t savedRA =
        ::kernel::name_registry::kRetailSides[::kernel::name_registry::fn::kernel::iosInitRootPartition].origin +
        0x228u;
    static int32_t* const mallocSemaCell = &mallocSema();

    iosWaitSema(*mallocSemaCell);                                             // 400030f4
    void* newPartition = heapCreatePartition(partition, allocSize, savedRA);  // 40003104
    iosSignalSema(*mallocSemaCell);                                           // 40003110
    // 40003114: captures heapCreatePartition's result (see DELAY-SLOT TRAP in the banner), NOT
    // iosSignalSema's -- ported by using the already-saved local, not a fresh call result.
    *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(::kernel::gbPtn)) =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(newPartition));  // 4000311c
}

// BODY FRAGMENT: included from ios_malloc.h, which is INSIDE `namespace kernel`.

inline void iosInitMallocSystem(uint32_t infoAreaLow, uint32_t infoAreaHigh, uint32_t allocSize) {
    static int32_t* const mallocSemaCell = &mallocSema();
    static uint32_t* const mallocStartAdrs = ::kernel::ps2mem::ps2ptr<uint32_t>(::kernel::mallocStartAdrs);

    int32_t sema = iosCreateSema(1, 1);  // 40003cf8 (a2=0 is dead, see iosCreateSema's own banner)
    *mallocSemaCell = sema;              // 40003d30
    *mallocStartAdrs = infoAreaLow;      // 40003d1c
    iosInitRootPartition(::kernel::rootPtn, infoAreaLow, infoAreaHigh, allocSize);  // 40003d34 tail call
}

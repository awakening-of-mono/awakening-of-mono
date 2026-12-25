#pragma once

#include "../kernel_decls.h"
#include "heap_link.h"
#include "malloc_alloc_struct.h"
#include <intrin.h>  // __debugbreak() -- the two R5900 BREAK traps in memoryLinkChecker (0x40003634/0x40003650)

namespace kernel {

// Exact port of partitionDumpRecursive (PREVIEW KERNEL 0x400031F8)
// (194 instructions, 0x400031F8..0x400034FC) -- the partition
// Name invented: not in the binary
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- partitionDumpRecursive is hookable
inline void partitionDumpRecursive(uint32_t partition, int32_t indent, int32_t flag, int32_t fd) {
    AOM_MOD_HOOK(partitionDumpRecursive, partition, indent, flag, fd);
    const MallocPtn* const ptn = ps2mem::ps2ptr<const MallocPtn>(partition);
    std::vector<char> indentStore(static_cast<size_t>(indent) + 1u);
    char* const indentBuf = indentStore.data();
    if (indent != 0) {  // 40003250 beq a1,zero
        std::memset(indentBuf, ' ',
                    static_cast<size_t>(indent));  // 40003260 'memset'(buf,32,n)
    }
    indentBuf[indent] = 0;  // 40003288 sb zero,0(v0)

    iosPrintfToFdOrConsole(fd, "%s|-Partition %p\n", indentBuf,  // 4000328c
                           reinterpret_cast<void*>(static_cast<uintptr_t>(partition)));
    iosPrintfToFdOrConsole(fd, "\ttableNum %d\n",                 // 400032a0
                           static_cast<int32_t>(ptn->tableNum));  // 40003298 lhu a2,4(s6)

    // 400032a8..40003338: one free list per size class.  The table base is the partition's own
    // packed word-pointer at +0; entries are 8 bytes apart (40003338 addiu s3,s3,8) but only the
    // first word of each is read.  tableNum (lhu +4) is RE-LOADED every iteration (4000332c).
    uint32_t freeTable = heaplink::lnkAddr(ptn->freeTable);
    if (ptn->tableNum != 0) {  // 400032bc beq a0,zero
        int32_t table = 0;     // s7
        do {
            uint32_t node = *::kernel::ps2mem::ps2ptr<const uint32_t>(
                static_cast<std::uint32_t>(freeTable));                                       // 400032c8 lw s0,0(s3)
            int32_t freeNum = 0;                                                              // 400032d0 s1 = 0
            if (node != 0) {                                                                  // 400032cc beq s0,zero
                uint32_t hdr = heaplink::lnk(ps2mem::ps2ptr<const MallocAlloc>(node)->size);  // 400032e0 lw a3,0(s0)
                for (;;) {
                    iosPrintfToFdOrConsole(fd, "\t\t%3d:size %d\n", freeNum,  // 400032fc
                                           static_cast<int32_t>(hdr << 2));
                    ++freeNum;                                                 // 400032f8
                    node = ps2mem::ps2ptr<const MallocAlloc>(node)->freeNext;  // 40003304 lw s0,28(s0)
                    if (node == 0)
                        break;  // 40003308 bnel
                    hdr = heaplink::lnk(ps2mem::ps2ptr<const MallocAlloc>(node)->size);
                }
            }
            iosPrintfToFdOrConsole(fd, "\t\t%d:FreeNum %d\n", table, freeNum);  // 40003324
            ++table;                                                            // 40003328
            freeTable += 8;                                                     // 40003338
        } while (table < static_cast<int32_t>(ptn->tableNum));  // 4000332c/30 slt (signed)
    }

    // 4000333c: the block chain, packed the same way at partition+8.
    uint32_t block = heaplink::lnkAddr(ptn->firstBlock);
    if (block == 0)
        return;  // 40003350 AND 40003358 -- the compiler emitted the same beql twice
    for (;;) {
        const MallocAlloc* const rec = ps2mem::ps2ptr<const MallocAlloc>(block);
        const uint32_t prevBlock = block;                     // 40003380 s2 = s0
        const uint32_t next = heaplink::lnk(rec->nextAlloc);  // 40003374/78
        const uint32_t hdr0 = heaplink::lnk(rec->size);
        const uint32_t blockEnd = block + (hdr0 << 2) + 32u;  // 40003388..98
        if (next != 0 && blockEnd != (next << 2)) {           // 4000337c / 4000339c
            iosPrintfToFdOrConsole(fd, "XX");                 // 400033a4, @0x40033E38
        }
        const uint32_t hdr12 = rec->prevAllocAndFlags;  // 400033b0
        if (((hdr12 >> 24) & 1u) != 0) {                // 400033b4..bc -- IN USE
            // 400033c4..400033e8: a 26-bit pointer packed across the spare header bytes +19, +23
            // and +27 plus hdr12's top two bits.  It is printed with %s, i.e. it is the
            // allocation's source-name pointer; 0 prints as "" (@0x40033E40, 400033ec..f8).
            const uint32_t tag = (static_cast<uint32_t>(rec->nameHi) << 18) |   // 400033c4 lbu 27 / sll 18
                                 (static_cast<uint32_t>(rec->nameMid) << 10) |  // 400033d0 lbu 23 / sll 10
                                 (static_cast<uint32_t>(rec->nameLo) << 2) |    // 400033c8 lbu 19 / sll 2
                                 ((hdr12 >> 29) & 3u);                          // 400033c0 srl 29 / andi 3
            const char* const tagStr = (tag != 0) ? reinterpret_cast<const char*>(static_cast<uintptr_t>(tag)) : "";
            const uint32_t hdr24 = rec->pc;  // 400033fc lw t3,24(s0)
            iosPrintfToFdOrConsole(
                fd, "%s|-USE  %p - %p (%p) size %8.8x pc=%8.8x %s\n",       // 40003430
                indentBuf,                                                  // a2 = 28(s8)
                reinterpret_cast<void*>(static_cast<uintptr_t>(block)),     // a3
                reinterpret_cast<void*>(static_cast<uintptr_t>(blockEnd)),  // t0
                reinterpret_cast<void*>(static_cast<uintptr_t>(heaplink::lnkAddr(rec->prevAllocAndFlags))),  // t1
                hdr0 << 2,                                                                                   // t2
                (hdr24 & kMallocWordMask) << 2,                                                              // t3
                tagStr);                                                                                     // 0(sp)
            // 40003438..40003470: hdr12 bit 25 marks a CHILD PARTITION whose descriptor starts at
            // block+36.  It is descended when it is the partition the cell at 0x40032CA4 names,
            // or unconditionally when the caller's flag is 0.  hdr12 is RE-LOADED at 40003438.
            if (((rec->prevAllocAndFlags >> 25) & 1u) != 0) {
                const uint32_t child = block + 36u;  // 4000344c addiu a0,s0,36
                if (child == *reinterpret_cast<const uint32_t*>(
                                 static_cast<uintptr_t>(::kernel::gbPtn))  // 40003448 (sect-5, applied)
                    || flag == 0) {                                        // 40003454/58 bnel
                    partitionDumpRecursive(child, indent + 1, flag, fd);   // 4000346c
                }
            }
        } else {
            iosPrintfToFdOrConsole(
                fd, "%s|-FREE %p - %p (%p) size %8.8x\n",                   // 400034a4, @0x40033E78
                indentBuf,                                                  // a2 = 28(s8)
                reinterpret_cast<void*>(static_cast<uintptr_t>(block)),     // a3
                reinterpret_cast<void*>(static_cast<uintptr_t>(blockEnd)),  // t0
                reinterpret_cast<void*>(static_cast<uintptr_t>(heaplink::lnkAddr(rec->prevAllocAndFlags))),  // t1
                hdr0 << 2);                                                                                  // t2
        }
        // 400034ac..400034c0: advance, and stop unless the chain still runs UPWARD in memory
        // (sltu s2,s0 -- the guard against a corrupt back-link).
        block = heaplink::lnkAddr(rec->nextAlloc);
        if (block == 0 || prevBlock >= block)
            break;
    }
}

// Exact port of memoryLinkChecker (PREVIEW KERNEL 0x40003500)
// (119 instructions, 0x40003500..0x400036D8) -- the recursive
// Name invented: not in the binary
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- memoryLinkChecker is hookable
inline void memoryLinkChecker(uint32_t partition, uint32_t parent, int32_t* blockCount) {
    AOM_MOD_HOOK(memoryLinkChecker, partition, parent, blockCount);
    uint32_t block = heaplink::lnkAddr(ps2mem::ps2ptr<const MallocPtn>(partition)->firstBlock);
    if (block == 0)
        return;                  // 4000354c beq s1,zero
    uint32_t prevBlock = block;  // 40003550 s3 = s1
    for (;;) {
        const MallocAlloc* const rec = ps2mem::ps2ptr<const MallocAlloc>(block);
        // 40003560..40003574: a link is bad when it runs BACKWARD (sltu s1,s3) or leaves EE main
        // RAM (sltu s7,s1 with s7 = 0x02000000 from `lui s7,0x0200`).
        if (block < prevBlock || 0x02000000u < block) {
            if (parent != 0) {                             // 40003578 beq s5,zero
                partitionDumpRecursive(parent, 0, 0, -1);  // 40003588
                LoaderSysPrintf(                           // 40003594, @0x40033EA0
                    "\x1b[34m\xa2\xac\xa4\xb3\xa4\xb3\xa4\xde\xa4\xc7\xa5\xe1\xa5\xe2\xa5\xea"
                    "\xa5\xea\xa5\xf3\xa5\xaf\xa5\xa8\xa5\xe9\xa1\xbc\xc8\xaf\xc0\xb8\xa5\xd1"
                    "\xa1\xbc\xa5\xc6\xa5\xa3\xa5\xb7\xa5\xe7\xa5\xf3\xa4\xce\xbf\xc6\xa5\xd1"
                    "\xa1\xbc\xa5\xc6\xa5\xa3\xa5\xb7\xa5\xe7\xa5\xf3\x1b[0m\n");
            }
            partitionDumpRecursive(partition, 0, 1, -1);  // 400035a8
            LoaderSysPrintf(                              // 400035b4, @0x40033EF0
                "\x1b[34m\xa2\xac\xa4\xb3\xa4\xb3\xa4\xde\xa4\xc7\xa5\xe1\xa5\xe2\xa5\xea"
                "\xa5\xea\xa5\xf3\xa5\xaf\xa5\xa8\xa5\xe9\xa1\xbc\xa4\xce\xb8\xab\xa4\xc4"
                "\xa4\xab\xa4\xc3\xa4\xbf\xa5\xd1\xa1\xbc\xa5\xc6\xa5\xa3\xa5\xb7\xa5\xe7"
                "\xa5\xf3\x1b[0m\n");
            LoaderSysPrintf(  // 400035c0, @0x40033F38
                "\n\x1b[31m\xa5\xe1\xa5\xe2\xa5\xea\xa5\xc1\xa5\xa7\xa5\xc3\xa5\xaf\xbd\xe8"
                "\xcd\xfd\xa4\xc7\xa5\xe1\xa5\xe2\xa5\xea\xa5\xea\xa5\xf3\xa5\xaf\xa4\xce"
                "\xc7\xcb\xc2\xbb\xa4\xac\xa4\xdf\xa4\xc4\xa4\xab\xa4\xea\xa4\xde\xa4\xb7"
                "\xa4\xbf\xa1\xa3\x1b[0m\n");
        }
        ++(*blockCount);  // 400035c8..d0

        // 400035d4..400035f0: bits 24 AND 25 of block[12] both set marks a CHILD PARTITION whose
        // descriptor starts at block+36.  `s3 = s1` at 400035e0 is the branch's delay slot, so it
        // runs BEFORE the recursion whether or not the branch is taken.
        const uint32_t hdr12 = rec->prevAllocAndFlags;
        prevBlock = block;  // 400035e0 (delay slot)
        if ((hdr12 & (kMallocInUse | kMallocHoldsPartition)) ==
            (kMallocInUse | kMallocHoldsPartition)) {               // 400035d8/dc bne v0,s6
            memoryLinkChecker(block + 36u, partition, blockCount);  // 400035ec
        }

        const uint32_t next = heaplink::lnkAddr(rec->nextAlloc);
        if (next != 0) {                               // 40003608 beq s0,zero
            if (next < block || 0x02000000u < next) {  // 4000360c..1c
                LoaderSysPrintf(                       // 4000362c, @0x40033F80
                    "\x1b[34malloc %p -> next_alloc %p \xa5\xea\xa5\xf3\xa5\xaf\xa4\xac\xb2"
                    "\xf5\xa4\xec\xa4\xc6\xa4\xa4\xa4\xde\xa4\xb9\x1b[0m\n",
                    reinterpret_cast<void*>(static_cast<uintptr_t>(block)),
                    reinterpret_cast<void*>(static_cast<uintptr_t>(next)));
                __debugbreak();                                       // 40003634 break
                partitionDumpRecursive(::kernel::rootPtn, 0, 0, -1);  // 40003648, a0 = rootPtn
                __debugbreak();                                       // 40003650 break
                // ...and then it FALLS THROUGH into the adjacency check below (0x40003654 is the
                // next instruction, not a branch target from a skip).
            }
            // 4000365c..40003674: two adjacent FREE blocks (bit 0 of byte +15 clear on both) mean
            // the allocator failed to coalesce.  Byte +15 is the top byte of the word at +12, so
            // this is the same in-use flag partitionDumpRecursive reads as (hdr12 >> 24) & 1.
            if ((rec->flagByte & 1u) == 0 && (ps2mem::ps2ptr<const MallocAlloc>(next)->flagByte & 1u) == 0) {
                LoaderSysPrintf(  // 40003684, @0x40033FC0
                    "\x1b[34m info %p %p \xa4\xcf\xcf\xa2\xc2\xb3\xa4\xb7\xa4\xbf\xb6\xf5"
                    "\xa4\xad\xb6\xf5\xb4\xd6\xa4\xac\xbd\xd0\xcd\xe8\xa4\xc6\xa4\xb7\xa4\xde"
                    "\xa4\xc3\xa4\xc6\xa4\xa4\xa4\xde\xa4\xb9\x1b[0m\n",
                    reinterpret_cast<void*>(static_cast<uintptr_t>(block)),
                    reinterpret_cast<void*>(static_cast<uintptr_t>(next)));
                partitionDumpRecursive(partition, 0, 1, -1);  // 40003698
            }
        }
        block = next;  // 400036a0 / 40003658 / ...
        if (block == 0)
            break;  // 400036a4 bne s1,zero
    }
}

// Exact port of iosDebugPartitionDump (PREVIEW KERNEL 0x40003DD0).  PORTED 2026-09-01 -- the blocker
// UPGRADED: mods -- iosDebugPartitionDump is hookable
inline void iosDebugPartitionDump(uint32_t partition, int32_t flag) {
    AOM_MOD_HOOK(iosDebugPartitionDump, partition, flag);
    iosWaitSema(mallocSema());                       // 40003df4 'WaitSema'
    partitionDumpRecursive(partition, 0, flag, -1);  // 40003e08
    iosSignalSema(mallocSema());                     // 40003e24 'SignalSema'
}

// Exact port of iosDebugPartitionFileDump (PREVIEW KERNEL 0x40003E30).  PORTED 2026-09-01 -- same
// UPGRADED: mods -- iosDebugPartitionFileDump is hookable
inline void iosDebugPartitionFileDump(uint32_t partition, int32_t flag, int32_t fd) {
    AOM_MOD_HOOK(iosDebugPartitionFileDump, partition, flag, fd);
    iosWaitSema(mallocSema());                       // 40003e5c 'WaitSema'
    partitionDumpRecursive(partition, 0, flag, fd);  // 40003e70
    iosSignalSema(mallocSema());                     // 40003e90 'SignalSema'
}

// Exact port of iosFollowAllLink (PREVIEW KERNEL 0x40003D78).  PORTED 2026-09-01 -- the blocker the
// UPGRADED: mods -- iosFollowAllLink is hookable
inline int32_t iosFollowAllLink(uint32_t partition) {
    AOM_MOD_HOOK(iosFollowAllLink, partition);
    int32_t blockCount = 0;                        // 40003d94 sw zero,0(sp)
    iosWaitSema(mallocSema());                     // 40003d98 'WaitSema'
    memoryLinkChecker(partition, 0, &blockCount);  // 40003da8
    iosSignalSema(mallocSema());                   // 40003db0 'SignalSema'
    return blockCount;                             // 40003db8 lw v0,0(sp)
}

// Partition dump thunk (0x40003E98)
#include "heap_partition_dump_no_lock.h"

}  // namespace kernel

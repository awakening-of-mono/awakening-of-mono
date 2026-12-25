#pragma once
#include "../kernel_decls.h"
#include "../platform/platform_backend.h"  // FlushCache, sprBlockCopy (heap_alloc_0x400018d8.h)
#include "malloc_alloc_struct.h"
#include "heap_link.h"

namespace kernel {
inline void iosFreeParts(Partition /*partition*/, void* ptr, std::int32_t /*extra*/) {
    iosFree(ptr);
}

// Exact port of iosFreePartsThunk (PREVIEW KERNEL 0x4000A878), unnamed FUN_4000a878
// Name invented: not in the binary
// UPGRADED: mods -- iosFreePartsThunk is hookable
inline void iosFreePartsThunk(Partition partition, void* ptr) {
    AOM_MOD_HOOK(iosFreePartsThunk, partition, ptr);
    iosFreeParts(partition, ptr, 0);
}

inline Partition* iosMallocPartitionCell() {
    return ::kernel::ps2mem::ps2ptr<Partition>(static_cast<std::uint32_t>(cell::kernel::isysModulePartition));
}

// Exact port of iosMallocAlignFromGlobal (PREVIEW KERNEL 0x4000A1A8), unnamed FUN_4001c220
// Name invented: not in the binary
// UPGRADED: mods -- iosMallocAlignFromGlobal is hookable
inline void* iosMallocAlignFromGlobal(std::size_t size, std::size_t alignment) {
    AOM_MOD_HOOK(iosMallocAlignFromGlobal, size, alignment);
    return iosMallocAlign(*iosMallocPartitionCell(), size, alignment);
}

// Exact port of iosMallocAlign16FromGlobal (PREVIEW KERNEL 0x4000A1D0), unnamed FUN_4001c248
// Name invented: not in the binary
// UPGRADED: mods -- iosMallocAlign16FromGlobal is hookable
inline void* iosMallocAlign16FromGlobal(std::size_t size) {
    AOM_MOD_HOOK(iosMallocAlign16FromGlobal, size);
    return iosMallocAlign(*iosMallocPartitionCell(), size, 16);
}

// Both are BODY FRAGMENTS and must be expanded BEFORE heapCreatePartition below, which calls
// them. They were included at the end of this file, so the calls saw no declaration (C3861).
// Heap free-list linker (unnamed file-static at 0x40001228)
#include "heap_block.h"

#include "../ui/sjis_encode.h"

#include "heap_partition.h"

static void* heapAllocBlock(MallocAlloc* partitionPtr, MallocAlloc* minBlock, MallocPtn* partitionCheck);
// rule 4(b): the garbage-callback code-word seam, defined in link_bridges.h.
extern "C" void aomcc_iosGarbageCallback(uint32_t cbAddr, std::int32_t param, std::int32_t newAddr);

// Exact port of iosMallocGarbageTickProc (PREVIEW KERNEL 0x40003720)
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- iosMallocGarbageTickProc is hookable
inline void iosMallocGarbageTickProc(std::int32_t (*continueFn)(std::int32_t), std::int32_t continueArg) {
    AOM_MOD_HOOK(iosMallocGarbageTickProc, continueFn, continueArg);
    constexpr uint32_t MASK_24 = 0x00FFFFFFu;
    uint32_t* const gbPtn = ::kernel::ps2mem::ps2ptr<uint32_t>(::kernel::gbPtn);  // 40003760 sect-5 cell

    iosWaitMalloc();  // 40003758 (WaitSema)

    MallocPtn* const ptn = ps2mem::ps2ptr<MallocPtn>(*gbPtn);  // 40003760
    MallocAlloc* node = reinterpret_cast<MallocAlloc*>(        // 4000376c/70/78
        static_cast<std::uintptr_t>(heaplink::lnkAddr(ptn->firstBlock)));
    MallocAlloc* next = nullptr;

    // 40003774: enters at the loop test
    while (node != nullptr && continueFn(continueArg) != 0) {  // 40003800
        next = reinterpret_cast<MallocAlloc*>(                 // 40003814 / 40003780 / 40003798
            static_cast<std::uintptr_t>(heaplink::lnkAddr(node->nextAlloc)));
        if ((node->flagByte & 1) == 0) {
            if (next == nullptr) {
                node = next;
                continue;
            }  // 4000379c/a0
            if ((next->flagByte & 1) == 0) {  // 400037a4/a8/ac
                node = next;                  // 400037b0
                continue;
            }
            {
                const uint32_t cbField = next->garbageCallback & MASK_24;  // 400037b4/b8
                if (cbField == MASK_24) {                                  // 400037bc
                    node = next;
                    continue;
                }
                const uint32_t cbAddr = cbField << 2;                             // 400037c0
                const uint32_t cbParam = heaplink::lnkAddr(next->freePrev);       // 400037c4/d4/d8
                void* const merged = heapAllocBlock(                              // 400037d0
                    node, next,                                                   // 400037c8
                    ps2mem::ps2ptr<MallocPtn>(*gbPtn));                           // 400037cc
                if (cbAddr != 0) {                                                // 400037e0
                    aomcc_iosGarbageCallback(cbAddr,                              // 400037e8 jalr s3
                                             static_cast<std::int32_t>(cbParam),  // 400037e4
                                             static_cast<std::int32_t>(static_cast<uint32_t>(
                                                 reinterpret_cast<std::uintptr_t>(merged))));  // 400037dc
                }
            }
            next = reinterpret_cast<MallocAlloc*>(  // 400037f0/f4/f8
                static_cast<std::uintptr_t>(heaplink::lnkAddr(node->nextAlloc)));
        }
        node = next;  // 400037fc
    }
    iosSignalMalloc();  // 40003840 (tail j)
}

// Exact port of iosMallocSetExecGarbageCallback (PREVIEW KERNEL 0x40003A20)
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- iosMallocSetExecGarbageCallback is hookable
// The two fields live in the block's DESCRIPTOR (`lw a2,-4(s3)` at 0x40003A5C), not the block.
// Both shifts are `sra`, so a callback of -1 packs to the 0x00FFFFFF no-callback sentinel.
// block must be a heap block: the word at block-4 is its descriptor pointer.
inline void iosMallocSetExecGarbageCallback(uint32_t block, uint32_t callbackAddr, uint32_t param) {
    AOM_MOD_HOOK(iosMallocSetExecGarbageCallback, block, callbackAddr, param);
    constexpr uint32_t MASK_24 = 0x00FFFFFFu;
    constexpr uint32_t MASK_HI = 0xFF000000u;
    const uint32_t cbWord = static_cast<uint32_t>(static_cast<int32_t>(callbackAddr) >> 2);        // 40003a4c
    const uint32_t paramWord = static_cast<uint32_t>(static_cast<int32_t>(param) >> 2);            // 40003a50
    iosWaitMalloc();                                                                               // 40003a54
    MallocAlloc* const desc = ps2mem::ps2ptr<MallocAlloc>(*ps2mem::ps2ptr<uint32_t>(block - 4u));  // 40003a5c
    const uint32_t oldCallbackWord = desc->garbageCallback;                                        // 40003a68
    heaplink::setLnk(desc->freePrev, paramWord);                                                   // 40003a70/90
    desc->garbageCallback = (oldCallbackWord & MASK_HI) | (cbWord & MASK_24);                      // 40003a94
    iosSignalMalloc();                                                                             // 40003aac
}

// Heap allocator (unnamed file-static at 0x400018D8)
#include "heap_alloc_block.h"

// The faithful entry points call these; isys.h, which also includes the dump thunk, comes later.
inline void partitionDumpRecursive(uint32_t partition, int32_t indent, int32_t flag, int32_t fd);
#include "heap_partition_dump_no_lock.h"
}  // namespace kernel
extern "C" int32_t LoaderSysPrintf(const char* fmt, ...);
namespace kernel {
#include "ios_malloc_api.h"
}  // namespace kernel

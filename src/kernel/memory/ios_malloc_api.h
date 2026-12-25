#pragma once
// UNRECOVERABLE: every entry that reads `ra` (the caller's PS2 return address, stored packed in the
// block descriptor's word 6 and printed by the failure reports) has no PS2 code address to read
// on the host. 0 is a choice, the value _isysCreateObj already passes; tie-breaker: 0 is never a
// valid code address, so no reader can mistake it for one.

// Exact port of iosMallocAlign (PREVIEW KERNEL 0x40003848)
void* iosMallocAlign(Partition partition, size_t size, size_t alignment) {
    const uint32_t callerPc = 0;  // 40003874
    MallocPtn* const ptn = ps2mem::ps2ptr<MallocPtn>(static_cast<uint32_t>(partition));
    iosWaitMalloc();                                                     // 40003880
    uint32_t* const p = heapAllocCore(ptn, static_cast<uint32_t>(size),  // 40003894
                                      static_cast<uint32_t>(alignment), callerPc);
    if (p == nullptr) {  // 400038b0
        LoaderSysPrintf(::kernel::ps2mem::ps2ptr<const char>(
                            static_cast<std::uint32_t>(cell::kernel::strMallocAlignTrace)),  // 400038b8
                        static_cast<uint32_t>(partition), static_cast<uint32_t>(size), callerPc);
        debugPartitionDumpNoLock(ptn, 1u);  // 400038c4
        LoaderSysPrintf(::kernel::ps2mem::ps2ptr<const char>(
                            static_cast<std::uint32_t>(cell::kernel::strMallocAlignPtns)),  // 400038e0
                        ::kernel::rootPtn, *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(::kernel::gbPtn)));
    }
    iosSignalMalloc();   // 400038e8
    if (p == nullptr) {  // 400038fc
        // 0x40032CA8 is addMemoryDebugCallback's cell, whose host home is ios::g_memoryDebugCallback;
        // a0 at the jalr is the hoisted HI16 of the next message (0x40003914).
        LoaderSysPrintf(::kernel::ps2mem::ps2ptr<const char>(
                            static_cast<std::uint32_t>(cell::kernel::strMallocAlignCallback)),  // 40003904
                        ::ios::g_memoryDebugCallback);
        if (::ios::g_memoryDebugCallback != nullptr)  // 40003910
            ::ios::g_memoryDebugCallback(             // 40003918 jalr v0
                reinterpret_cast<void*>(
                    static_cast<uintptr_t>((cell::kernel::strMallocAlignMemoryOver + 0x8000u) & 0xFFFF0000u)));
        iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                static_cast<std::uint32_t>(cell::kernel::strMallocAlignMemoryOver)),  // 40003930
                            static_cast<uint32_t>(partition), static_cast<uint32_t>(size), callerPc);
    }
    return p;  // 40003938
}

// Exact port of iosMallocAlignNoCheck (PREVIEW KERNEL 0x40003960)
inline void* iosMallocAlignNoCheck(Partition partition, size_t size, size_t alignment) {
    const uint32_t callerPc = 0;        // 40003988
    iosWaitMalloc();                    // 40003994
    uint32_t* const p = heapAllocCore(  // 400039a8
        ps2mem::ps2ptr<MallocPtn>(static_cast<uint32_t>(partition)), static_cast<uint32_t>(size),
        static_cast<uint32_t>(alignment), callerPc);
    iosSignalMalloc();  // 400039b4
    return p;
}

// Exact port of iosMallocInGarbagePtn (RETAIL KERNEL 0x400039D8)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x400039E0 -- no in-place compaction sweep and no recover point on failure; it returns 0 and the caller retries after a forced collection.
// UPGRADED: mods -- iosMallocInGarbagePtn is hookable
// The descriptor's callback field gets the "no callback" sentinel, so the new block cannot move
// until its owner registers one.
inline void* iosMallocInGarbagePtn(size_t size, size_t alignment) {
    AOM_MOD_HOOK(iosMallocInGarbagePtn, size, alignment);
    constexpr uint32_t MASK_24 = 0x00FFFFFFu;
    const uint32_t align = (static_cast<int32_t>(alignment) < 16)  // 40003a10 slti
                               ? 16u
                               : static_cast<uint32_t>(alignment);  // 40003a18/1c movz
    iosWaitMalloc();                                                // 40003a04
    uint32_t* const block = heapAllocCore(                          // 40003a24
        ps2mem::ps2ptr<MallocPtn>(
            *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(::kernel::gbPtn))),  // 40003a14
        static_cast<uint32_t>(size), align, 0u);                                           // a3 = ra
    if (block != nullptr) {                                                                // 40003a34
        MallocAlloc* const desc = ps2mem::ps2ptr<MallocAlloc>(block[-1]);                  // 40003a3c
        desc->garbageCallback |= MASK_24;                                                  // 40003a40..48
    }
#if AOM_DEBUG_TOOLS
    if (block == nullptr && AOM_DBG_ON(DiagHeap)) {
        static unsigned s_fail = 0;
        if (++s_fail <= 20 || s_fail % 500 == 0)
            AOM_DBG_LOG("[heap] gbPtn alloc FAIL #%u size=%u", s_fail, static_cast<unsigned>(size));
    }
#endif
    iosSignalMalloc();  // 40003a4c
    return block;       // 40003a54
}

// Exact port of iosReallocAlign (PREVIEW KERNEL 0x40003AB8)
// UPGRADED: mods -- iosReallocAlign is hookable
inline void* iosReallocAlign(Partition partition, void* ptr, size_t newSize, size_t alignment) {
    AOM_MOD_HOOK(iosReallocAlign, partition, ptr, newSize, alignment);
    iosWaitMalloc();                  // 40003aec
    uint32_t* const p = heapRealloc(  // 40003b00
        static_cast<uint32_t>(partition), static_cast<uint32_t*>(ptr), static_cast<uint32_t>(newSize),
        static_cast<uint32_t>(alignment));
    iosSignalMalloc();  // 40003b0c
    return p;
}

// Exact port of iosFree (PREVIEW KERNEL 0x40003B38)
// UPGRADED: mods -- iosFree is hookable
inline void iosFree(void* ptr) {
    AOM_MOD_HOOK(iosFree, ptr);
    iosWaitMalloc();                                     // 40003b54
    heapFreeCoalesceBlock(static_cast<uint32_t*>(ptr));  // 40003b5c
    iosSignalMalloc();                                   // 40003b74 j
}

// Exact port of iosCreatePartition (PREVIEW KERNEL 0x40003BF0)
inline Partition iosCreatePartition(Partition parent, size_t size) {
    const uint32_t callerPc = 0;                                        // 40003c10
    iosWaitMalloc();                                                    // 40003c1c
    void* const p = heapCreatePartition(static_cast<uint32_t>(parent),  // 40003c2c
                                        static_cast<uint32_t>(size), callerPc);
    iosSignalMalloc();  // 40003c38
    return static_cast<Partition>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)));
}

// Exact port of iosCreatePartitionWithPc (PREVIEW KERNEL 0x40003C60)
inline Partition iosCreatePartitionWithPc(Partition parent, size_t size, uint32_t pc) {
    iosWaitMalloc();                                                    // 40003c8c
    void* const p = heapCreatePartition(static_cast<uint32_t>(parent),  // 40003c9c
                                        static_cast<uint32_t>(size), pc);
    iosSignalMalloc();  // 40003ca8
    return static_cast<Partition>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)));
}

// Exact port of iosGetMallocPtn (PREVIEW KERNEL 0x40003D40)
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
inline Partition iosGetMallocPtn(void* block) {
    const MallocAlloc* const desc = ps2mem::ps2ptr<const MallocAlloc>(  // 40003d40
        *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(block) - 4));
    return static_cast<Partition>(heaplink::owner(*desc));  // 40003d44..64
}

// Exact port of iosGetMallocRootPtnRemainSize (PREVIEW KERNEL 0x40003D68)
inline size_t iosGetMallocRootPtnRemainSize() {
    return static_cast<size_t>(  // 40003d6c / 74
        rootPtnRemainWords() << 2);
}

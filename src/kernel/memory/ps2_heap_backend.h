#pragma once

#include <cstdint>
#include <cstddef>
#include <cstdio>

#include "ps2_memory.h"  // ps2mem::writeRegion / readRegion32 (EE main-RAM window)

namespace kernel {
namespace ps2heap {

struct Partition {
    uint32_t base = 0;      // EE addr of the partition's usable region start
    uint32_t end = 0;       // EE addr one past the usable region
    uint32_t cursor = 0;    // next-free EE addr (bump)
    uint32_t parent = 0;    // parent partition handle (0 = root arena)
    uint32_t alignArg = 0;  // the iosCreatePartition align (4 on PS2)
    bool valid = false;
};

// Up to a handful of live partitions (demo path uses ONE dedicated partition).
inline Partition g_partitions[8];

// Minimum alignment _SCRMallocAlign enforces (the movn t4 against slti<4 clamp).
inline constexpr uint32_t kMinAlign = 4;

inline uint32_t alignUp(uint32_t v, uint32_t a) {
    if (a < kMinAlign)
        a = kMinAlign;
    return (v + (a - 1u)) & ~(a - 1u);
}

// The partition HANDLE the game stores (layoutClass+0x2d4) and passes back to
// iosMallocAlign.  For the host-equiv the handle equals the partition's usable
// `base`, so every alloc address it hands out is a faithful EE-RAM address.
inline uint32_t Partition_handle(const Partition& p) {
    return p.base;
}

inline uint32_t SCRMallocAlign(uint32_t partition, uint32_t size, uint32_t align) {
    // a1 rounds up to 4 (addiu a1,t1,3 ; and t1,a1,~4) — size in 4-byte units.
    uint32_t sz = (size + 3u) & ~3u;
    if (align < kMinAlign)
        align = kMinAlign;  // movn t4 clamp (>= 4)

    // Find the partition descriptor.  Demo path: the dedicated partition.
    Partition* p = nullptr;
    for (auto& q : g_partitions)
        if (q.valid && Partition_handle(q) == partition) {
            p = &q;
            break;
        }
    if (p == nullptr) {
        return 0;
    }

    // The free-list carve from a FRESH partition is sequential+aligned (see header).
    uint32_t aligned = alignUp(p->cursor, align);
    if (aligned + sz > p->end) {
        std::fprintf(stderr,
                     "[ps2heap] SCRMallocAlign OOM ptn=0x%08x need=0x%x "
                     "cur=0x%08x end=0x%08x\n",
                     partition, sz, p->cursor, p->end);
        return 0;
    }
    p->cursor = aligned + sz;
    return aligned;
}

inline uint32_t createPartitionAt(uint32_t base, uint32_t size, uint32_t parent, uint32_t align = 4) {
    for (auto& q : g_partitions) {
        if (!q.valid) {
            q.base = alignUp(base, align);
            q.end = q.base + ((size + 3u) & ~3u);
            q.cursor = q.base;
            q.parent = parent;
            q.alignArg = align;
            q.valid = true;
            return Partition_handle(q);
        }
    }
    std::fprintf(stderr, "[ps2heap] createPartitionAt: no free partition slot\n");
    return 0;
}

inline void resetPartition(uint32_t handle) {
    for (auto& q : g_partitions)
        if (q.valid && Partition_handle(q) == handle) {
            q.cursor = q.base;
            return;
        }
}

inline Partition* partitionByHandle(uint32_t handle) {
    for (auto& q : g_partitions)
        if (q.valid && Partition_handle(q) == handle)
            return &q;
    return nullptr;
}

}
}  // namespace kernel::ps2heap

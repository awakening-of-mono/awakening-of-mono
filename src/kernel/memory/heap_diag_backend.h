#pragma once

#include <cstdint>
#include <cstdio>
#include <set>
#include <vector>

#include "heap_link.h"
#include "malloc_alloc_struct.h"
#include "ps2_memory.h"

// Host diagnostic (AOM_DIAG_HEAP), not in the binary: walks the real heap.
// For root and every partition below it: the physical chain tiles the partition (next == d+32+size, prev
// back-links round-trip, the last block ends at the partition end), every descriptor's owner is the partition, no
// two adjacent free blocks, every free block in exactly one size-class list, lists sorted with consistent prev links
// and tail; and no used block but a partition's is 64 MB or more (the four game readers that take a size word raw,
// see only blocks below that).
namespace kernel {
namespace heapdiag {

struct Walk {
    long partitions = 0, blocks = 0, faults = 0;
    char first[160] = {};
};

inline void fault(Walk& w, const char* fmt, std::uint32_t a, std::uint32_t b, std::uint32_t c) {
    if (w.faults++ == 0)
        std::snprintf(w.first, sizeof w.first, fmt, a, b, c);
}

inline void walkPartition(Walk& w, std::uint32_t p, std::uint32_t end, bool root, int depth) {
    using ps2mem::ps2ptr;
    ++w.partitions;
    const MallocPtn* const ptn = ps2ptr<const MallocPtn>(p);
    const std::uint32_t tbl = heaplink::lnkAddr(ptn->freeTable);
    const std::uint32_t n = ptn->tableNum;
    const std::uint32_t first = heaplink::lnkAddr(ptn->firstBlock);
    if (!root && tbl != p + 12)
        fault(w, "ptn %08x: table %08x != ptn+12%.0x", p, tbl, 0);
    if (first != tbl + n * 8)
        fault(w, "ptn %08x: first desc %08x, %u classes", p, first, n);
    std::set<std::uint32_t> freeSet;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> kids;
    std::uint32_t d = first, prev = 0, lastEnd = 0;
    bool prevFree = false;
    for (long guard = 0; d != 0; ++guard) {
        if (guard > 4000000 || d < ps2mem::HEAP_WINDOW_BASE || d >= ps2mem::mainRamEnd) {
            fault(w, "ptn %08x: chain leaves the window at %08x after %u blocks", p, d,
                  static_cast<std::uint32_t>(guard));
            return;
        }
        ++w.blocks;
        const MallocAlloc* const a = ps2ptr<const MallocAlloc>(d);
        const std::uint32_t sizeW = heaplink::lnk(a->size), size = sizeW << 2;
        const bool used = ((a->prevAllocAndFlags >> 24) & 1u) != 0;
        const bool holdsPtn = ((a->prevAllocAndFlags >> 25) & 1u) != 0;
        if (heaplink::owner(*a) != p)
            fault(w, "ptn %08x: desc %08x owner %08x", p, d, heaplink::owner(*a));
        if (heaplink::lnkAddr(a->prevAllocAndFlags) != prev)
            fault(w, "ptn %08x: desc %08x prev %08x", p, d, heaplink::lnkAddr(a->prevAllocAndFlags));
        if (!used && prevFree)
            fault(w, "ptn %08x: adjacent free blocks at %08x%.0x", p, d, 0);
        if (used && !holdsPtn && sizeW > kMallocWordMask)
            fault(w, "ptn %08x: used block %08x of %08x words", p, d, sizeW);
        const std::uint32_t next = heaplink::lnkAddr(a->nextAlloc);
        if (next != 0 && next != d + 32 + size)
            fault(w, "ptn %08x: desc %08x next %08x", p, d, next);
        if (used && holdsPtn)
            kids.push_back({d + 36, d + 36 + heaplink::lnkAddr(a->requestWords)});
        if (!used)
            freeSet.insert(d);
        if (next == 0)
            lastEnd = d + 32 + size;
        prevFree = !used;
        prev = d;
        d = next;
    }
    if (lastEnd != end)
        fault(w, "ptn %08x: last block ends %08x, partition ends %08x", p, lastEnd, end);
    std::size_t listed = 0;
    for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint32_t* const slot = ps2ptr<const std::uint32_t>(tbl + i * 8);
        std::uint32_t b = slot[0], bprev = 0, lastSize = 0;
        for (long k = 0; b != 0; ++k) {
            if (k > 4000000 || freeSet.erase(b) == 0) {
                fault(w, "ptn %08x: bucket %u holds %08x, not a free block of the chain", p, i, b);
                break;
            }
            ++listed;
            const MallocAlloc* const a = ps2ptr<const MallocAlloc>(b);
            if (heaplink::lnkAddr(a->freePrev) != bprev)
                fault(w, "ptn %08x: bucket %u %08x prev link", p, i, b);
            const std::uint32_t size = heaplink::lnkAddr(a->size);
            if (size < lastSize)
                fault(w, "ptn %08x: bucket %u unsorted at %08x", p, i, b);
            lastSize = size;
            bprev = b;
            b = a->freeNext;
        }
        if (slot[1] != bprev)
            fault(w, "ptn %08x: bucket %u tail %08x", p, i, slot[1]);
    }
    if (!freeSet.empty())
        fault(w, "ptn %08x: %u free blocks in no list, first %08x", p, static_cast<std::uint32_t>(freeSet.size()),
              *freeSet.begin());
    if (depth < 8)
        for (const auto& k : kids)
            walkPartition(w, k.first, k.second, false, depth + 1);
}

}  // namespace heapdiag
}  // namespace kernel

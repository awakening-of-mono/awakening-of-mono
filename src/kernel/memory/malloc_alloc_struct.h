#pragma once

#include <cstddef>
#include <cstdint>

namespace kernel {

// The packing of every MallocAlloc and MallocPtn word: bits 0..23 a word count or word address, the top byte a byte
// of its own; in prevAllocAndFlags bit 24 marks the block in use and bit 25 a block holding a partition.
inline constexpr std::uint32_t kMallocWordMask = 0x00FFFFFFu;
inline constexpr std::uint32_t kMallocTopByteMask = 0xFF000000u;
inline constexpr std::uint32_t kMallocInUse = 0x01000000u;           // guess
inline constexpr std::uint32_t kMallocHoldsPartition = 0x02000000u;  // guess
// prevAllocAndFlags bits 26..28: the block's alignment as log2 - 2 (heapRealloc reads 1 << (field + 2)).
inline constexpr int kMallocAlignLog2Shift = 26;
inline constexpr std::uint32_t kMallocAlignLog2Mask = 0x7u;

// The 32-byte descriptor in front of each heap block; the word after it points back to it. Every word
// packs a 24-bit word count or word address in its low bits, and its top byte is read and written
// as a byte of its own: bytes 03/07/0B hold the owner partition, 13/17/1B the allocation's name.
// freePrev (packed) and freeNext (plain) chain a free block into its size-class bucket {head, tail}.
struct MallocAlloc {
    union {
        std::uint32_t size;
        struct {
            std::uint8_t pad00[0x3];
            std::uint8_t ownerPartitionLo;  // guess
        };
    };
    union {
        std::uint32_t requestWords;  // guess
        struct {
            std::uint8_t pad04[0x3];
            std::uint8_t ownerPartitionMid;  // guess
        };
    };
    union {
        std::uint32_t nextAlloc;
        struct {
            std::uint8_t pad08[0x3];
            std::uint8_t ownerPartitionHi;  // guess
        };
    };
    union {
        std::uint32_t prevAllocAndFlags;  // bit 24 in use, bit 25 holds a partition  // guess
        struct {
            std::uint8_t pad0C[0x3];
            std::uint8_t flagByte;  // guess
        };
    };
    union {
        std::uint32_t garbageCallback;
        struct {
            std::uint8_t pad10[0x3];
            std::uint8_t nameLo;  // guess
        };
    };
    union {
        std::uint32_t freePrev;  // guess
        struct {
            std::uint8_t pad14[0x3];
            std::uint8_t nameMid;  // guess
        };
    };
    union {
        std::uint32_t pc;
        struct {
            std::uint8_t pad18[0x3];
            std::uint8_t nameHi;  // guess
        };
    };
    std::uint32_t freeNext;  // guess
};
static_assert(offsetof(MallocAlloc, size) == 0x0);
static_assert(offsetof(MallocAlloc, pad00) == 0x0);
static_assert(offsetof(MallocAlloc, ownerPartitionLo) == 0x3);
static_assert(offsetof(MallocAlloc, requestWords) == 0x4);
static_assert(offsetof(MallocAlloc, pad04) == 0x4);
static_assert(offsetof(MallocAlloc, ownerPartitionMid) == 0x7);
static_assert(offsetof(MallocAlloc, nextAlloc) == 0x8);
static_assert(offsetof(MallocAlloc, pad08) == 0x8);
static_assert(offsetof(MallocAlloc, ownerPartitionHi) == 0xB);
static_assert(offsetof(MallocAlloc, prevAllocAndFlags) == 0xC);
static_assert(offsetof(MallocAlloc, pad0C) == 0xC);
static_assert(offsetof(MallocAlloc, flagByte) == 0xF);
static_assert(offsetof(MallocAlloc, garbageCallback) == 0x10);
static_assert(offsetof(MallocAlloc, pad10) == 0x10);
static_assert(offsetof(MallocAlloc, nameLo) == 0x13);
static_assert(offsetof(MallocAlloc, freePrev) == 0x14);
static_assert(offsetof(MallocAlloc, pad14) == 0x14);
static_assert(offsetof(MallocAlloc, nameMid) == 0x17);
static_assert(offsetof(MallocAlloc, pc) == 0x18);
static_assert(offsetof(MallocAlloc, pad18) == 0x18);
static_assert(offsetof(MallocAlloc, nameHi) == 0x1B);
static_assert(offsetof(MallocAlloc, freeNext) == 0x1C);
static_assert(sizeof(MallocAlloc) == 0x20);

// A partition: rootPtn, or the data of a block whose prevAllocAndFlags bit 25 is set. freeTable and firstBlock hold
// their targets as 24-bit word addresses; a created partition's table follows
// at +0x0C.
struct MallocPtn {
    std::uint32_t freeTable;  // guess
    std::uint16_t tableNum;
    std::uint8_t pad06[0x2];
    std::uint32_t firstBlock;  // guess
};
static_assert(offsetof(MallocPtn, freeTable) == 0x0);
static_assert(offsetof(MallocPtn, tableNum) == 0x4);
static_assert(offsetof(MallocPtn, pad06) == 0x6);
static_assert(offsetof(MallocPtn, firstBlock) == 0x8);
static_assert(sizeof(MallocPtn) == 0xC);

}  // namespace kernel

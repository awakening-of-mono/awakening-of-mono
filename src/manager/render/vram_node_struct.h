#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

struct VramNode;
struct VramBlock;

// A node's +8: prev and next hold another node's +8, not the node.
struct VramArea {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::int32_t state;  // guess
    union {
        std::uint32_t pageSpan;           // bit 0 never freed, bits 1-15 page count, bits 16-30 first page  // guess
        std::uint16_t pageSpanHalves[2];  // [1]: the first page, read alone by texTrans  // guess
    };
    Ptr32<VramBlock> block;  // guess
    Ptr32<VramNode> node;    // guess
    Ptr32<VramArea> prev;    // guess
    Ptr32<VramArea> next;    // guess
};
static_assert(offsetof(VramArea, state) == 0x0);
static_assert(offsetof(VramArea, pageSpan) == 0x4);
static_assert(offsetof(VramArea, pageSpanHalves) == 0x4);
static_assert(offsetof(VramArea, block) == 0x8);
static_assert(offsetof(VramArea, node) == 0xC);
static_assert(offsetof(VramArea, prev) == 0x10);
static_assert(offsetof(VramArea, next) == 0x14);
static_assert(sizeof(VramArea) == 0x18);

// VramArea::pageSpan: bit 0 never freed, bits 1..15 page count, bits 16..30 first page.
inline constexpr std::uint32_t kVramSpanNeverFreed = 0x1;
inline constexpr int kVramSpanCountShift = 1;
inline constexpr int kVramSpanFirstShift = 16;
inline constexpr std::uint32_t kVramSpanFieldMask = 0x7FFF;
// VramArea::state: 0 a node merged into its neighbour, 1 a free span (removeNodeFromActiveList), 2 an allocated span
// (vramFree refuses anything else).
enum VramAreaState : std::int32_t {
    kVramAreaUnused = 0,
    kVramAreaFree = 1,
    kVramAreaAllocated = 2,
};

// vramInit: 384 nodes in 0x3000 bytes, stride 32.
struct VramNode {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    Ptr32<VramNode> prev;  // guess
    Ptr32<VramNode> next;  // guess
    VramArea area;         // guess
};
static_assert(offsetof(VramNode, prev) == 0x0);
static_assert(offsetof(VramNode, next) == 0x4);
static_assert(offsetof(VramNode, area) == 0x8);
static_assert(sizeof(VramNode) == 0x20);

// A head and a count, as the node pool cell is.
struct VramNodeList {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    Ptr32<VramNode> head;  // guess
    std::int32_t count;    // guess
};
static_assert(offsetof(VramNodeList, head) == 0x0);
static_assert(offsetof(VramNodeList, count) == 0x4);
static_assert(sizeof(VramNodeList) == 0x8);

// vramCreateBlock's type, from the blocks graphInit and graphFrameBufferReInitialize create (the only retail
// callers): "image" and "effect" pass 0, "clut" passes 1. Types 2..4 have no caller.
enum VramBlockType : std::int32_t {
    kVramBlockImage = 0,
    kVramBlockClut = 1,
};

// vramCreateBlock: iosMallocAlign of 104.
struct VramBlock {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::uint8_t pad00[0x40];
    std::int32_t unused_typeClass;  // vramCreateBlock's type 0/1 -> 0, 2..4 -> 1..3; written, never read; guess
    std::int32_t basePage;          // guess
    std::int32_t pageCount;         // guess
    std::int32_t reservedPages;     // guess
    Ptr32<VramNode> freeCursor;     // guess
    VramNodeList freeList;          // guess
    VramNodeList usedList;          // guess
    Ptr32<VramBlock> nextBlock;     // guess
};
static_assert(offsetof(VramBlock, unused_typeClass) == 0x40);
static_assert(offsetof(VramBlock, basePage) == 0x44);
static_assert(offsetof(VramBlock, pageCount) == 0x48);
static_assert(offsetof(VramBlock, reservedPages) == 0x4C);
static_assert(offsetof(VramBlock, freeCursor) == 0x50);
static_assert(offsetof(VramBlock, freeList) == 0x54);
static_assert(offsetof(VramBlock, usedList) == 0x5C);
static_assert(offsetof(VramBlock, nextBlock) == 0x64);
static_assert(sizeof(VramBlock) == 0x68);

}  // namespace manager

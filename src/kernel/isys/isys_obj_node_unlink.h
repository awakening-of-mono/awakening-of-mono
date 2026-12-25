#pragma once
// Exact port of isysObjNodeUnlink (PREVIEW KERNEL 0x40018988)
// Name invented: not in the binary
// 82 of 82 instructions (0x40018988..0x40018ACC;

#include <cstdint>
#include "isys_link_struct.h"

namespace kernel {

// Exact port of isysObjNodeUnlink (PREVIEW KERNEL 0x40018988)
// Name invented: not in the binary
// UPGRADED: mods -- isysObjNodeUnlink is hookable
inline void isysObjNodeUnlink(void* nodePtr) {
    AOM_MOD_HOOK(isysObjNodeUnlink, nodePtr);
    uint8_t* a1 = static_cast<uint8_t*>(nodePtr);
    IsysLink* const node = static_cast<IsysLink*>(nodePtr);

    const uintptr_t kNodePool = cell::kernel::isysObjNodePool;
    uint32_t* const kListHead = &isysObjNodeListHead();

    uint8_t* groupHead = reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(node->group));
    IsysObj* ownerObj = ::kernel::ps2mem::ps2ptr<IsysObj>(static_cast<std::uint32_t>(node->owner));
    uint16_t neighborIdx;

    // 4001898c..400189d0
    neighborIdx = node->groupSrhNext;
    if (neighborIdx != 0) {  // 40018994: beq v0,zero,0x400189c0
        reinterpret_cast<IsysLink*>(kNodePool + neighborIdx * sizeof(IsysLink))->groupSrhPrev = node->groupSrhPrev;
    } else if (groupHead != nullptr) {  // 400189c0: beql a2,zero,0x400189d4
        reinterpret_cast<IsysGroupHead*>(groupHead)->tail = node->groupSrhPrev;
    }

    // 400189d4..40018a10
    neighborIdx = node->groupSrhPrev;
    if (neighborIdx != 0) {  // 400189d4: beq v0,zero,0x40018a00
        reinterpret_cast<IsysLink*>(kNodePool + neighborIdx * sizeof(IsysLink))->groupSrhNext = node->groupSrhNext;
    } else if (groupHead != nullptr) {  // 40018a00: beql a2,zero,0x40018a14
        reinterpret_cast<IsysGroupHead*>(groupHead)->head = node->groupSrhNext;
    }

    // 40018a14..40018a48
    neighborIdx = node->ownerNext;
    if (neighborIdx != 0) {  // 40018a14: beq v0,zero,0x40018a40
        reinterpret_cast<IsysLink*>(kNodePool + neighborIdx * sizeof(IsysLink))->ownerPrev = node->ownerPrev;
    } else {
        ownerObj->lastLink = node->ownerPrev;
    }

    // 40018a4c..40018a80
    neighborIdx = node->ownerPrev;
    if (neighborIdx != 0) {  // 40018a4c: beq v0,zero,0x40018a78
        reinterpret_cast<IsysLink*>(kNodePool + neighborIdx * sizeof(IsysLink))->ownerNext = node->ownerNext;
    } else {
        ownerObj->firstLink = node->ownerNext;
    }
    // 40018a70 (delay slot, taken path) and 40018a80 (fallthrough): both paths
    // clear +0, so it is unconditional.
    node->owner = 0;

    node->inUse = 0;

    uint8_t* head = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(*kListHead));
    if (head != nullptr) {  // 40018a90: beq a0,zero,0x40018ac0
        uint32_t off = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(head) - kNodePool);
        uint32_t q = static_cast<uint32_t>(static_cast<int32_t>(off) >> 3);
        uint32_t index = q * 0xAAAAAAABu;
        node->groupSrhNext = static_cast<uint16_t>(index);
    } else {
        node->groupSrhNext = 0;
    }

    *kListHead = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a1));
}

}  // namespace kernel

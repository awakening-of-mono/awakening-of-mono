#pragma once

#include <cstdint>
#include <cstddef>
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::mallocAlign — low-4GB arena for the
                                             // int32-stored sort-list handles (cells sortDisplayList1/sortDisplayList2)

namespace manager {

// Exact port of InitSortObj (PREVIEW MANAGER 0x4028b228):
// UPGRADED: mods -- InitSortObj is hookable
inline void InitSortObj(SortEntry* entry, int32_t userData) {
    AOM_MOD_HOOK(InitSortObj, entry, userData);
    entry->userData = userData;
    entry->prev = 0;
    entry->next = 0;
    // sortKey is NOT initialized (left at whatever value it had)
}

// Exact port of GetFirstSortObj (PREVIEW MANAGER 0x4028b1d8):
// UPGRADED: mods -- GetFirstSortObj is hookable
inline int32_t GetFirstSortObj(int32_t list) {
    AOM_MOD_HOOK(GetFirstSortObj, list);
    SortList* const sl = ::kernel::ps2mem::ps2ptr<SortList>(static_cast<uint32_t>(list));
    int numBuckets = sl->numBuckets;
    if (numBuckets <= 0)
        return 0;
    sl->iterBucket = 0;
    int32_t* buckets = ::kernel::ps2mem::ps2ptr<int32_t>(sl->buckets);
    int32_t entry = buckets[0];
    int idx = 0;
    while (entry == 0) {
        idx++;
        if (numBuckets <= idx)
            return 0;
        sl->iterBucket = idx;
        entry = buckets[idx];
    }
    return entry;
}

// Exact port of GetNextSortObj (PREVIEW MANAGER 0x4028B128):
// UPGRADED: mods -- GetNextSortObj is hookable
inline int32_t GetNextSortObj(int32_t listAddr, int32_t currentEntry) {
    AOM_MOD_HOOK(GetNextSortObj, listAddr, currentEntry);
    SortList* const list = ::kernel::ps2mem::ps2ptr<SortList>(static_cast<uint32_t>(listAddr));
    if (currentEntry != 0) {
        int32_t next = ::kernel::ps2mem::ps2ptr<const SortEntry>(static_cast<uint32_t>(currentEntry))->prev;
        if (next == 0) {
            // End of chain — advance to next non-empty bucket
            int idx = list->iterBucket;
            while (true) {
                idx++;
                list->iterBucket = idx;
                if (idx == list->numBuckets)
                    return 0;
                int32_t* buckets = ::kernel::ps2mem::ps2ptr<int32_t>(list->buckets);
                next = buckets[idx];
                if (next != 0)
                    break;
            }
        }
        return next;
    }
    // currentEntry == 0: return first (same as GetFirstSortObj)
    return GetFirstSortObj(listAddr);
}

// Exact port of ClearSortList (PREVIEW MANAGER 0x4028b238):
// UPGRADED: mods -- ClearSortList is hookable
inline void ClearSortList(uint32_t* sortList) {
    AOM_MOD_HOOK(ClearSortList, sortList);
    SortList* const sl = reinterpret_cast<SortList*>(sortList);
    int32_t i = 0;
    int32_t count = sl->numBuckets;      // lw v0,4(a0)
    if (count > 0) {                     // blez v0
        uint32_t basePtr = sl->buckets;  // lw v0,0(a0)
        while (true) {
            uint32_t off = static_cast<uint32_t>(i) << 2;  // sll v1,a1,2
            ++i;                                           // addiu a1,a1,1
            uint32_t addr = basePtr + off;                 // addu v1,v1,v0
            const uint32_t zero = 0;
            std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(addr)), &zero,
                        sizeof(uint32_t));  // sw zero,0(v1)
            count = sl->numBuckets;         // lw v0,4(a0) (reload)
            if (!(i < count))
                break;              // slt + bnel terminate
            basePtr = sl->buckets;  // lw v0,0(a0) (reload)
        }
    }
    sl->iterBucket = 0;  // sw zero,16(a0)
}

// Exact port of CreateSortList (PREVIEW MANAGER 0x4028B270)
// UPGRADED: mods -- CreateSortList is hookable
inline void* CreateSortList(int32_t size, int32_t param, float divisor) {
    AOM_MOD_HOOK(CreateSortList, size, param, divisor);
    int32_t arraySize = 1 << (size & 0x1f);  // 1 << size (NOT size<<1)
    float step = ::vu0::ps2_div(static_cast<float>(arraySize), divisor);

    SortList* header = reinterpret_cast<SortList*>(::kernel::iosMallocAlign(::kernel::rootPtn, 0x14, 4));  // 400db2a8
    int32_t* array = reinterpret_cast<int32_t*>(
        ::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<std::size_t>(arraySize) * 4, 4));  // 400db2e4

    for (int32_t i = 0; i < arraySize; i++) {
        array[i] = 0;
    }

    header->buckets = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(array));  // 400db2f0 sw v0,0(s3)
    header->numBuckets = arraySize;
    header->invMaxDist = step;
    header->sortMode = param;
    header->iterBucket = 0;

    return header;
}

// Exact port of DeleteSortList (PREVIEW MANAGER 0x4028b348):
// UPGRADED: mods -- DeleteSortList is hookable
inline void DeleteSortList(uint8_t** obj) {
    AOM_MOD_HOOK(DeleteSortList, obj);
    // 400db35c `lw a0,0(s0)` -- FOUR bytes.  Reading obj[0] as an 8-byte pointer
    // picked up numBuckets (written at +4 by CreateSortList) as its upper word.
    ::kernel::iosFree(reinterpret_cast<void*>(
        static_cast<uintptr_t>(reinterpret_cast<const SortList*>(obj)->buckets)));  // free payload pointer
    ::kernel::iosFree(obj);  // free list struct (tail call in MIPS)
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===

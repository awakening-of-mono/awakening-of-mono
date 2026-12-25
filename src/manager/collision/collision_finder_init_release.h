#pragma once

#include <cstdint>

namespace manager {

inline int32_t DeleteTwoWayLink(int32_t nodeAddr);  // util/two_way_link.h

// Exact port of DeleteCollisionFinder (RETAIL MANAGER 0x402B1498)
// UPGRADED: mods -- DeleteCollisionFinder is hookable
inline void DeleteCollisionFinder(int32_t finderPtr, int32_t index) {
    AOM_MOD_HOOK(DeleteCollisionFinder, finderPtr, index);
    const uint32_t finder = static_cast<uint32_t>(finderPtr);
    ::manager::CollisionFinder* const finderObj =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionFinder>(static_cast<std::uint32_t>(finder));
    const uint32_t entries = finderObj->entryArray.addr;
    *::kernel::ps2mem::ps2ptr<uint32_t>(entries + static_cast<uint32_t>(index) * 8u) = 0;
    const uint32_t links = finderObj->twoWayLinkArray.addr;
    DeleteTwoWayLink(static_cast<int32_t>(links + static_cast<uint32_t>(index) * 0xCu));  // tail call
}

// Exact port of InitCollisionFinderWithRelyNumber (RETAIL MANAGER 0x402B12F0)
// UPGRADED: mods -- InitCollisionFinderWithRelyNumber is hookable
inline int32_t InitCollisionFinderWithRelyNumber(int32_t finderPtr, int32_t partition, int32_t count,
                                                 int32_t relyNumber) {
    AOM_MOD_HOOK(InitCollisionFinderWithRelyNumber, finderPtr, partition, count, relyNumber);
    uint32_t* const finder = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(finderPtr));
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    void* entries = ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(static_cast<uint32_t>(partition)),
                                             static_cast<size_t>(count * 8), 4);
    void* links = ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(static_cast<uint32_t>(partition)),
                                           static_cast<size_t>(count * 0xc), 4);

    finderObj->capacity = static_cast<uint32_t>(count);
    finderObj->relyNumber = static_cast<uint32_t>(relyNumber);
    finderObj->entryArray.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entries));
    finderObj->twoWayLinkArray.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(links));

    if (entries == nullptr || links == nullptr) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errCollisionFinderAlloc)));
        return 0;
    }

    finderObj->entryCount = 0;
    // As in InitCollisionFinder: the unlink pass covers min(capacity, 0) entries.
    const int32_t cap = static_cast<int32_t>(finderObj->capacity);
    int32_t i = (cap < 0) ? cap : 0;
    const uint8_t* entry = static_cast<const uint8_t*>(entries);
    uint32_t link = finderObj->twoWayLinkArray.addr;
    for (i = i - 1; i != -1; --i) {
        const int32_t entryVal = *reinterpret_cast<const int32_t*>(entry);
        entry += 8;
        if (entryVal != 0) {
            DeleteTwoWayLink(static_cast<int32_t>(link));
        }
        link += 0xc;
    }
    finderObj->entryCount = 0;
    return 1;
}

}  // namespace manager

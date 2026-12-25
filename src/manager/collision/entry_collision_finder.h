#pragma once

#include <cstdint>
#include "../geometry/layout_class_struct.h"
#include "collision_finder_struct.h"
#include "layout_collision_work_struct.h"

namespace manager {

struct CollisionListNode;
struct CollisionListEntry;
void InitTwoWayLink(uint8_t* link, uint8_t* owner);

int32_t AddTwoWayLinkNext(int32_t headAddr, int32_t nodeAddr);

// Exact port of EntryCollisionFinder (RETAIL MANAGER 0x402B13F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A4A40 -- collision finder: entries +0x8 -> +0xC, links +0xC -> +0x10
// UPGRADED: mods -- EntryCollisionFinder is hookable
inline void EntryCollisionFinder(int32_t* finder, int32_t obj, int32_t packedSurface) {
    AOM_MOD_HOOK(EntryCollisionFinder, finder, obj, packedSurface);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    int32_t count = finderObj->entryCount;
    int32_t maxCount = finderObj->capacity;

    if (count < maxCount) {
        uint8_t* data8Base = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(finderObj->entryArray.addr));
        uint8_t* data12Base =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(finderObj->twoWayLinkArray.addr));

        uint8_t* entry8 = data8Base + count * static_cast<int32_t>(sizeof(::manager::CollisionFinderEntry));
        uint8_t* entry12 = data12Base + count * 12;

        reinterpret_cast<::manager::CollisionFinderEntry*>(entry8)->packedSurface = packedSurface;
        reinterpret_cast<::manager::CollisionFinderEntry*>(entry8)->object = obj;

        InitTwoWayLink(reinterpret_cast<uint8_t*>(entry12), reinterpret_cast<uint8_t*>(entry8));

        ::manager::LayoutClass* layoutClass =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        uint8_t* layoutData = ::kernel::ps2mem::ps2ptr<uint8_t>(layoutClass->collisionWork);
        ::manager::AddTwoWayLinkNext(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                reinterpret_cast<::manager::LayoutCollisionWork*>(layoutData)->twoWayLinkHeader10)),
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(entry12)));

        count = finderObj->entryCount;
    }

    finderObj->entryCount = count + 1;
}

// Exact port of CopyCollisionFinder (RETAIL MANAGER 0x402B14F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A4B00 -- collision finder 0x10 -> 0x14 bytes
// UPGRADED: mods -- CopyCollisionFinder is hookable
//   two unaligned ldl/ldr + sdl/sdr doublewords, then an aligned lw/sw of the fifth word.
inline void CopyCollisionFinder(uint8_t* dst, const uint8_t* src) {
    AOM_MOD_HOOK(CopyCollisionFinder, dst, src);
    std::memcpy(dst, src, sizeof(::manager::CollisionFinder));
}

}  // namespace manager

#include "collision_db.h"
// === end transitional wrapper ===

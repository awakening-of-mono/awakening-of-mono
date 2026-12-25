#pragma once

#include "collision_edge_link_db_struct.h"

namespace manager {

// Exact port of InitCollisionEdgeLinkDB (RETAIL MANAGER 0x402B0CD0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A4430 -- the 0x30-byte header is 16-aligned
// UPGRADED: mods -- InitCollisionEdgeLinkDB is hookable
// The header is not cleared: only the fields below are written, in binary order, and +0x28..+0x2F
// keep whatever the allocator left. The +0x12 byte store is overwritten by the +0x10 word.
void* InitCollisionEdgeLinkDB(void* allocator, int numEdges) {
    AOM_MOD_HOOK(InitCollisionEdgeLinkDB, allocator, numEdges);
    if (numEdges == 0) {  // 400f444c
        return nullptr;
    }
    const ::kernel::Partition ptn =
        static_cast<::kernel::Partition>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(allocator)));
    CollisionEdgeLinkDB* header = static_cast<CollisionEdgeLinkDB*>(::kernel::iosMallocAlign(ptn, 0x30, 16));
    CollisionEdgeLinkEntry* edgeData = static_cast<CollisionEdgeLinkEntry*>(
        ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(numEdges * 0x14), 4));               // 400f4470
    header->collectStatus = 0;                                                                      // 400f447c
    header->planeSource = -1;                                                                       // 400f4480
    header->planeOffset = 0;                                                                        // 400f4488
    header->collectFunc = 0;                                                                        // 400f4490
    header->entries.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(edgeData));  // 400f4498
    std::memcpy(header->vWallDirection, ::YUnitVector, 16);  // 400f44a0 sq (reloc 'YUnitVector')
    header->capacityWord = numEdges;                         // 400f44a4
    header->entryCount = 0;                                  // 400f44ac
    return header;
}

}  // namespace manager

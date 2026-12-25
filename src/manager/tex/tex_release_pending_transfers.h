#pragma once
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "nto_header_struct.h"

// 0x4030FD54, the texture-object list head (storage in link/link_globals.cpp).
extern "C" int32_t texObjListHead;

namespace manager {

// Exact port of texReleasePendingTransfers (PREVIEW MANAGER 0x4022CFF8)
// Name invented: not in the binary
// UPGRADED: mods -- texReleasePendingTransfers is hookable
// Each list node is a texture record's +0x30 link; node+4 is the record. A record with pending
// requests (+0x24) loses its register packets (+0x10/+0x14) and VRAM allocations (+0x18/+0x1C).
inline void texReleasePendingTransfers() {
    AOM_MOD_HOOK(texReleasePendingTransfers);
    using ::kernel::ps2mem::ps2ptr;
    int32_t node = ::texObjListHead;  // 4007cffc lw a0,-684(v0)
    while (node != 0) {               // 4007d000 / 4007d030 bnel
        const TexListNode* const link = ps2ptr<const TexListNode>(static_cast<uint32_t>(node));
        TexClutRecord* const rec = ps2ptr<TexClutRecord>(link->clutRecord);  // 4007d008 / 4007d034
        if (rec->pendingRequests != 0) {                                 // 4007d010 / 4007d014 beql
            rec->texVram = 0;
            rec->regPacket[1] = 0;
            rec->regPacket[0] = 0;
            rec->clutVram = 0;
        }
        node = static_cast<int32_t>(link->next);  // 4007d018 / 4007d02c
    }
}

}  // namespace manager

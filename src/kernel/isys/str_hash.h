#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of DeleteStrHashKey (PREVIEW KERNEL 0x4001E308)
// UPGRADED: mods -- DeleteStrHashKey is hookable
inline void DeleteStrHashKey(int32_t table, int32_t entry) {
    AOM_MOD_HOOK(DeleteStrHashKey, table, entry);
    auto w = [](uint32_t a) -> int32_t& { return *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(a)); };
    const uint32_t t = static_cast<uint32_t>(table);
    const uint32_t e = static_cast<uint32_t>(entry);
    const int32_t count = w(t);                                // 4001E314
    const uint32_t buckets = static_cast<uint32_t>(w(t + 4));  // 4001E318
    const uint32_t slot =
        buckets +
        ((::kernel::ps2mem::ps2ptr<StrHashKey>(e)->strHashValue & static_cast<uint32_t>(count - 1)) << 2);  // 4001E30C..28
    int32_t cur = w(slot);                                                                            // 4001E32C
    int32_t prev = 0;                                                                                 // 4001E334 a3
    while (cur != 0) {  // 4001E330 / 4001E364
        const int32_t next =
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<uint32_t>(cur))->next);  // 4001E33C
        if (static_cast<uint32_t>(cur) == e) {  // 4001E338 bne
            if (prev == 0) {                    // 4001E340 beql
                w(slot) = next;                 // 4001E380..90
            } else {
                ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<uint32_t>(prev))->next =
                    static_cast<uint32_t>(next);  // 4001E34C
            }
            return;
        }
        prev = cur;  // 4001E350
        cur = next;  // 4001E368
    }
    iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
        static_cast<std::uint32_t>(cell::kernel::strStrHashKeyNotFound)));  // 4001E36C..78 j
}

// Exact port of GetStrHashWorkBuffer (PREVIEW KERNEL 0x4001E0C8):
// UPGRADED: mods -- GetStrHashWorkBuffer is hookable
inline int32_t GetStrHashWorkBuffer(int32_t numBuckets, int32_t numEntries) {
    AOM_MOD_HOOK(GetStrHashWorkBuffer, numBuckets, numEntries);
    return (numBuckets << 4) + (numEntries << 4) + 0x66;
}

// Exact port of InitStrHash (PREVIEW KERNEL 0x4001E0E0)
// UPGRADED: mods -- InitStrHash is hookable
// The bucket array is allocated here, from a1's partition (4001e134 jal iosMallocAlign). The
// count is 1 << (bit length of a2, minus 2), so a2 = 0x10000 gives 0x8000 buckets, not 0x10000.
inline void InitStrHash(int32_t table, int32_t partition, int32_t sizeHint) {
    AOM_MOD_HOOK(InitStrHash, table, partition, sizeHint);
    int32_t* t = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(table));
    int32_t shift = -2;      // 4001e0e4 addiu v1,zero,-2
    while (sizeHint != 0) {  // 4001e0f4 beq a2,zero
        sizeHint >>= 1;      // 4001e100 sra a2,a2,1
        ++shift;             // 4001e118 (bne delay slot)
    }
    if (shift < 0)
        shift = 0;      // 4001e11c slti / movn
    t[0] = 1 << shift;  // 4001e12c sllv / sw a1,0(s0)
    t[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        iosMallocAlign(static_cast<Partition>(partition), static_cast<size_t>(t[0]) << 2, 16)));  // 4001e134 / 4001e140
    for (int32_t i = 0; i < t[0]; ++i)  // 4001e144 blez / 4001e168 bnel
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(t[1]))[i] = 0;
}

// Exact port of ReleaseStrHashKeyAll (PREVIEW KERNEL 0x4001E2D8):
// UPGRADED: mods -- ReleaseStrHashKeyAll is hookable
inline void ReleaseStrHashKeyAll(StrHash* table) {
    AOM_MOD_HOOK(ReleaseStrHashKeyAll, table);
    // On PC: just null out (memory managed by caller)
    table->buckets = nullptr;  // 4001e2f0 sw zero,4(s0)
    table->numBuckets = 0;     // 4001e2f4 sw zero,0(s0)
}

}  // namespace kernel

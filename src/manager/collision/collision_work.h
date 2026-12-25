#pragma once

inline int32_t DeleteAllTwoWayLink(uint8_t* head, void (*callback)(int32_t));

// Exact port of collisionWorkGarbageMove (RETAIL MANAGER 0x402B0C70)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A43D0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- collisionWorkGarbageMove is hookable
// The garbage-move callback InitCollisionWork installs: a0 = the owner layout class, a1 = the
// work block's new address.
inline void collisionWorkGarbageMove(int32_t owner, int32_t newAddr) {
    AOM_MOD_HOOK(collisionWorkGarbageMove, owner, newAddr);
    const int32_t collDef = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<uint32_t>(owner))->collisionData.addr);
    RelocateCollisionWork(newAddr, static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                                            static_cast<uint32_t>(collDef))
                                                            ->header20.addr));  // 400f43e4 / 400f43e8 j
}

// Name invented: not in the binary
inline void collisionWorkNodeClear(int32_t node) {  // 0x402A43F0, file-local, unnamed
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(node)) = 0;  // 400F43F4 sw zero,0(a0)
}

// Exact port of FlushCollisionWorkImmediate (PREVIEW MANAGER 0x4029F380)
// UPGRADED: mods -- FlushCollisionWorkImmediate is hookable
inline void FlushCollisionWorkImmediate(uint8_t* work) {
    AOM_MOD_HOOK(FlushCollisionWorkImmediate, work);
    DeleteAllTwoWayLink(work + 0x10, &collisionWorkNodeClear);  // 400EF398
    ::kernel::iosMallocSetExecGarbageCallback(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(work)), 0xFFFFFFFFu,
                                              0u);  // 400EF3B4 (tail call)
}

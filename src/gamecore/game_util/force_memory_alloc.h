#pragma once
#include "game_util_decls.h"

namespace gamecore {

// Exact port of is_LwsOrientObj (RETAIL GAMECORE 0x40144230)
// UPGRADED: mods -- is_LwsOrientObj is hookable
// Checks object type byte at offset 8 == 0x16. RETAIL-ONLY: preview address interior.
inline uint32_t is_LwsOrientObj(void* obj) {
    AOM_MOD_HOOK(is_LwsOrientObj, obj);
    uint8_t type = reinterpret_cast<const ::kernel::IsysObj*>(obj)->type;
    return (type == ::kernel::kScriptLwsOrientObj) ? 1 : 0;
}

inline int g_playerLastParentObj = 0;  // RETAIL 0x4022d868

// --- Forced Memory Allocation ---

inline int32_t& g_forceMemSizeKB =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::forceMemSizeKB));  // size in KB
inline std::uint32_t& g_forceMemBuffer =
    *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(cell::gamecore::forceMemBuffer));

// Exact port of getForceMemoryAllocSize (RETAIL GAMECORE 0x40107790)
// UPGRADED: mods -- getForceMemoryAllocSize is hookable
inline int32_t* getForceMemoryAllocSize() {
    AOM_MOD_HOOK(getForceMemoryAllocSize);
    return &g_forceMemSizeKB;
}

// Exact port of forceMemoryAlloc (RETAIL GAMECORE 0x401077A0)
// UPGRADED: mods -- forceMemoryAlloc is hookable
inline void forceMemoryAlloc() {
    AOM_MOD_HOOK(forceMemoryAlloc);
    if (g_forceMemSizeKB != 0) {  // 401077b0/b8 lw a1,0(s1) ; beq
        // Free existing buffer if allocated
        if (g_forceMemBuffer != 0) {  // 401077c8/cc lw v1,0(s0) ; beq
            ::kernel::iosFree(::kernel::ps2mem::ps2ptr<std::uint8_t>(g_forceMemBuffer));  // 401077d4 jal iosFree
            g_forceMemBuffer = 0;                                                         // 401077dc sw zero,0(s0)
        }

        // 401077e0 re-reads the size cell after the free; << 10 turns KB into bytes.
        size_t sizeBytes = static_cast<size_t>(g_forceMemSizeKB) << 10;  // 401077e8 sll a1,a1,10
        g_forceMemBuffer = static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, sizeBytes, 4)));
    } else {
        // Zero size: free buffer if allocated                            // 40107800 arm
        if (g_forceMemBuffer != 0) {  // 40107808/0c lw v1,0(s0) ; beq
            ::kernel::iosFree(::kernel::ps2mem::ps2ptr<std::uint8_t>(g_forceMemBuffer));  // 40107814 jal iosFree
            g_forceMemBuffer = 0;                                                         // 4010781c sw zero,0(s0)
        }
    }
}
}  // namespace gamecore

#pragma once

// Exact port of releaseSharedResources (PREVIEW GAMECORE 0x401AF2D0)
// Name invented: not in the binary
// UPGRADED: mods -- releaseSharedResources is hookable
inline void releaseSharedResources(uint32_t* emitterSlot) {
    AOM_MOD_HOOK(releaseSharedResources, emitterSlot);
    *emitterSlot = 0;  // 0x401AF2E4 sw zero,0(a0)
    const int32_t refCount = static_cast<int32_t>(swordFxRefCount()) - 1;
    swordFxRefCount() = static_cast<uint32_t>(refCount);
    if (refCount > 0)
        return;                                                    // 0x401AF2F0 bgtz -> epilogue
    if (swordSeHandle() != 0) {                                    // 0x401AF300 lw v1,4(s0)
        ::manager::seStop(static_cast<int32_t>(swordSeHandle()));  // 0x401AF30C jal, a0 = v1
        swordSeHandle() = 0;                                       // 0x401AF314 sw zero,4(s0)
    }
    if (swordBossSeHandle() != 0) {                                    // 0x401AF318 lw a0,8(s0)
        ::manager::seStop(static_cast<int32_t>(swordBossSeHandle()));  // 0x401AF324 jal, a0 = that word
        swordBossSeHandle() = 0;                                       // 0x401AF32C sw zero,8(s0)
    }
    if (swordWeakSeHandle() != 0) {                                    // 0x401AF330 lw a0,12(s0)
        ::manager::seStop(static_cast<int32_t>(swordWeakSeHandle()));  // 0x401AF33C jal, a0 = that word
        swordWeakSeHandle() = 0;                                       // 0x401AF344 sw zero,12(s0)
    }
    fogMulCur() = 1.0f;                                     // 0x401AF360 swc1
    reinterpret_cast<uint32_t&>(swordFxBossActive()) = 0;   // 0x401AF364
    reinterpret_cast<uint32_t&>(swordFxFieldActive()) = 0;  // 0x401AF368
    swordFxCleanupDone() = 0;                               // 0x401AF36C
}

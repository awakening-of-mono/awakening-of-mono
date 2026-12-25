#pragma once
#include <cstdint>

// Exact port of isExpressionTypeUsePrev (PREVIEW GAMECORE 0x40182798)
// Name invented: not in the binary
// UPGRADED: mods -- isExpressionTypeUsePrev is hookable
// 14 of 14 instructions.
inline uint32_t isExpressionTypeUsePrev(uint32_t index) {
    AOM_MOD_HOOK(isExpressionTypeUsePrev, index);
    if (index >= 24) {
        return 0;  // 401827c8: jr ra / 401827cc: daddu v0,zero,zero
    }
    static const uint8_t kJumpTableResult[24] = {
        1, 1, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1,
    };
    return kJumpTableResult[index];
}

#pragma once

#include <cstdint>

// Exact port of setLoadMapOffset (RETAIL GAMECORE 0x401D1A28)
// UPGRADED: mods -- setLoadMapOffset is hookable
// The binary takes the place id / boss clear count in a0/a1 and the offset in f12/f13.
inline void setLoadMapOffset(float x, float y, int32_t flag1, int32_t flag2) {
    AOM_MOD_HOOK(setLoadMapOffset, x, y, flag1, flag2);
    loadMapOffsetX() = x;
    loadMapOffsetY() = y;
    loadMapOffsetPlaceId() = flag1;
    loadMapOffsetBossClearCnt() = flag2;
}

#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>

namespace manager {

// Exact port of UnlockBgColor (PREVIEW MANAGER 0x4020DE58).
// UPGRADED: mods -- UnlockBgColor is hookable
inline void UnlockBgColor() {
    AOM_MOD_HOOK(UnlockBgColor);
    ::bgColorLock() = 0;  // 4020de60
}

// Exact port of SetAndLockBgColor (RETAIL MANAGER 0x4020E808)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020DDF0 -- tail-calls iosSetClearColor (retail's iosSetBGColor slot)
// UPGRADED: mods -- SetAndLockBgColor is hookable
inline void SetAndLockBgColor(int32_t r, int32_t g, int32_t b) {
    AOM_MOD_HOOK(SetAndLockBgColor, r, g, b);
    const float fr = static_cast<float>(r);  // 4020ddf0/f4  mtc1 a0,f1 ; cvt.s.w
    const float fg = static_cast<float>(g);  // 4020ddfc/e00 mtc1 a1,f2 ; cvt.s.w
    const float fb = static_cast<float>(b);  // 4020de08/0c  mtc1 a2,f0 ; cvt.s.w

    ::bgColorLock() = 1;  // 4020de18 sect6+0x4AC
    ::bgColorR() = fr;    // 4020de28 sect13+0x118
    ::bgColorG() = fg;    // 4020de48 sect13+0x11C
    ::bgColorB() = fb;    // 4020de4c sect13+0x120

    // cvt.w.s + mfc1 back to a0/a1/a2, then the tail `j iosSetClearColor`.
    const int32_t br = static_cast<int32_t>(fr);
    const int32_t bg = static_cast<int32_t>(fg);
    const int32_t bb = static_cast<int32_t>(fb);
    ::kernel::iosSetClearColor(br, bg, bb);
}

}  // namespace manager

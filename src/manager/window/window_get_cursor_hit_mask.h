#pragma once
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "window_class_struct.h"
#include "window_system.h"

namespace manager {

// Exact port of windowGetCursorHitMask (PREVIEW MANAGER 0x402CD238), unnamed FUN_402cd238
// Name invented: not in the binary
// UPGRADED: mods -- windowGetCursorHitMask is hookable
// Hit mask of the window a0 against the cursor at 0x40313610 (x, y), plus the input flags of
// *(0x40313600+4) when bit 3 of a0+440 is set.
inline uint32_t windowGetCursorHitMask(uint8_t* window) {
    AOM_MOD_HOOK(windowGetCursorHitMask, window);
    const std::uintptr_t win = reinterpret_cast<std::uintptr_t>(window);
    ::manager::WindowClass* const winObj = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(win);
    const float* const cursor =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::manager::windowCursorX));
    const ::manager::WindowSystemState* const g = &::manager::g_windowState;

    const uint64_t winFlags = winObj->flags;
    const bool flagBit = ((winFlags >> 3) & 1) != 0;
    const std::uintptr_t winExtra = (win != 0) ? win + 596 : 0;
    uint32_t hitMask = flagBit ? kWindowHitFocused : 0u;

    if (winExtra != 0) {
        // Each box test is inlined: (x, y) <= cursor < (x + w, y + h), add.s per edge.
        {
            const float* const b = winObj->clientRect;
            const float x = (win != 0) ? ::vu0::ps2_fadd(b[0], winObj->scrollX) : b[0];
            const float y = (win != 0) ? ::vu0::ps2_fadd(b[1], winObj->scrollY) : b[1];
            if (x <= cursor[0] && y <= cursor[1] && cursor[0] < ::vu0::ps2_fadd(x, b[2]) &&
                cursor[1] < ::vu0::ps2_fadd(y, b[3]))
                hitMask |= kWindowHitClient;
        }

        const float* const moveBoxes[] = {winObj->titleLeftRect, winObj->titleRect, winObj->titleRightRect};
        for (const float* const b : moveBoxes) {
            if (b[0] <= cursor[0] && b[1] <= cursor[1] && cursor[0] < ::vu0::ps2_fadd(b[0], b[2]) &&
                cursor[1] < ::vu0::ps2_fadd(b[1], b[3])) {
                hitMask |= kWindowHitTitle;
                break;
            }
        }

        const float* const boxes[] = {winObj->resizeTopLeftRect,    winObj->resizeTopRightRect,
                                      winObj->resizeBottomLeftRect, winObj->resizeBottomRightRect,
                                      winObj->resizeTopRect,        winObj->resizeLeftRect,
                                      winObj->resizeRightRect,      winObj->resizeBottomRect};
        for (const float* const b : boxes) {
            if (b[0] <= cursor[0] && b[1] <= cursor[1] && cursor[0] < ::vu0::ps2_fadd(b[0], b[2]) &&
                cursor[1] < ::vu0::ps2_fadd(b[1], b[3])) {
                hitMask |= kWindowHitResize;
                break;
            }
        }
    }

    if (flagBit) {
        const std::uintptr_t in = static_cast<uint32_t>(g->base_addr);
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->pressed[0]) != 0)
            hitMask |= kWindowHitMouseDecide;
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->pressed[1]) != 0)
            hitMask |= kWindowHitMouseCancel;
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->pressed[2]) != 0)
            hitMask |= kWindowHitMousePress2;
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->doubleClicked[0]) != 0)
            hitMask |= kWindowHitMouseDouble0;
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->doubleClicked[1]) != 0)
            hitMask |= kWindowHitMouseDouble1;
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->doubleClicked[2]) != 0)
            hitMask |= kWindowHitMouseDouble2;
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->released[0]) != 0)
            hitMask |= kWindowHitMouseRelease0;
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->released[1]) != 0)
            hitMask |= kWindowHitMouseRelease1;
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->released[2]) != 0)
            hitMask |= kWindowHitMouseRelease2;
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->held[0]) != 0)
            hitMask |= kWindowHitMouseHeld0;
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->held[1]) != 0)
            hitMask |= kWindowHitMouseHeld1;
        if (static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(in)->held[2]) != 0)
            hitMask |= kWindowHitMouseHeld2;
    }
    if (g->mouseButton1 != 0)
        hitMask |= kWindowHitPadDecide;
    if (g->mouseButton2 != 0)
        hitMask |= kWindowHitPadCancel;
    return hitMask;
}

}  // namespace manager

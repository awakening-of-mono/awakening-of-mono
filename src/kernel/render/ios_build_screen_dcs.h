#pragma once

#include "../kernel_decls.h"
#include "ios_dc_struct.h"
#include <cstring>

namespace kernel {

// Exact port of iosBuildScreenDCs (RETAIL KERNEL 0x40014B10)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x400142B8 -- records at env+24, circuit 2 first, MAGH from the width
// UPGRADED: mods -- iosBuildScreenDCs is hookable
// Record words: 0 PMODE, 1 SMODE2, 2 DISPFB2, 3 DISPLAY2, 4 DISPFB1, 5 DISPLAY1, 6 BGCOLOR.
inline void iosBuildScreenDCs() {
    AOM_MOD_HOOK(iosBuildScreenDCs);
    std::uint64_t* const rec = crtcDispRecord(0);
    std::int32_t w = getDispScreenWidth();
    const std::int32_t h = getDispScreenHeight();
    const std::uint64_t dh = static_cast<std::uint64_t>(static_cast<std::int64_t>(h - 1)) << gsp1::DISPLAY_DH_SHIFT;
    if (getProgressiveMode() != 0) {
        const std::uint64_t dx =
            static_cast<std::uint32_t>(getCRTCoffsetU() - w + getScreenOffsetX() + 948) & gsp1::DISPLAY_DX_MASK;
        const std::uint64_t dy =
            static_cast<std::uint32_t>(getCRTCoffsetV() + getScreenOffsetY() + 52) & gsp1::DISPLAY_DY_MASK;
        const std::uint64_t dw = static_cast<std::uint64_t>((static_cast<std::int64_t>(w) << 1) - 1)
                                 << gsp1::DISPLAY_DW_SHIFT;
        const std::uint64_t display = dx | dh | (1u << gsp1::DISPLAY_MAGH_SHIFT) | (dy << gsp1::DISPLAY_DY_SHIFT) | dw;
        rec[0] = 0xFF22u;
        rec[1] = 2;
        rec[5] = display;
        rec[3] = display;
    } else {
        const std::int32_t magh = (w + 2559) / w - 1;
        const std::int64_t mag = static_cast<std::int64_t>(magh) + 1;
        const std::int64_t ofs = static_cast<std::int64_t>(getScreenOffsetX()) * mag;
        const bool pal = ::kernel::platform::displaymode() == 1;
        const std::uint64_t dx =
            static_cast<std::uint64_t>(getCRTCoffsetU() + (pal ? 656 : 636) + ofs) & gsp1::DISPLAY_DX_MASK;
        const std::uint64_t dy =
            static_cast<std::uint32_t>(getCRTCoffsetV() + getScreenOffsetY() + (pal ? 72 : 50)) & gsp1::DISPLAY_DY_MASK;
        const std::uint64_t dw = static_cast<std::uint64_t>(static_cast<std::int64_t>(w) * mag - 1)
                                 << gsp1::DISPLAY_DW_SHIFT;
        const std::uint64_t base = dx | dh | (static_cast<std::uint64_t>(static_cast<std::int64_t>(magh)) << 23);
        if (getAntiAlias() != 0) {
            rec[0] = 0x8023u;
            rec[1] = 1;
            rec[3] = base | (dy << 12) | dw;
            rec[5] = base | ((dy + 1) << 12) | dw;
        } else {
            rec[0] = 0xFF22u;
            rec[1] = 3;
            rec[5] = base | (dy << 12) | dw;
            rec[3] = base | (dy << 12) | dw;
        }
    }
    if (w < 0)
        w += 63;
    const std::uint64_t dispfb =
        (static_cast<std::uint64_t>(static_cast<std::int64_t>(w >> 6)) << gsp1::DISPFB_FBW_SHIFT) |
        (gslm::PSMCT24 << gsp1::DISPFB_PSM_SHIFT);
    rec[6] = 0;
    rec[2] = dispfb;
    rec[4] = dispfb;
    std::uint64_t* const rec1 = crtcDispRecord(1);
    std::memcpy(rec1, rec, 56);
    rec1[4] = dispfb;
    rec1[2] = dispfb;
}

// Exact port of iosSetRootContext (RETAIL KERNEL 0x40014FC0)
// The two root DCs: draw buffer after the display buffer and the Z buffer (FBP (dw*dh + w*h) >> 11),
// Z buffer right after the display buffer (dw*dh >> 11), draw size, clear on, viewport the draw size.
inline void iosSetRootContext() {
    const std::int32_t dcObj = ::kernel::iosCreateDC(static_cast<std::int32_t>(::kernel::rootPtn), 2);
    const std::int32_t dcArray = static_cast<std::int32_t>(
        ::kernel::ps2mem::ps2ptr<const ::kernel::IosDCObj>(static_cast<std::uint32_t>(dcObj))->dcArray);
    const std::int32_t* const rgb = &screenClearColor();
    std::int32_t dc = dcArray;
    for (std::int32_t n = 1; n >= 0; --n) {
        const std::int32_t w = getDrawScreenWidth();
        const std::int32_t h = getDrawScreenHeight();
        const std::int32_t frame = ((getDispScreenWidth() * getDispScreenHeight()) >> 11) + ((w * h) >> 11);
        const std::int32_t zbuf = (getDispScreenWidth() * getDispScreenHeight()) >> 11;
        ::kernel::iosSetDCParam(dc, frame, zbuf, w, h);
        ::kernel::iosSetDCClearParam(dc, 1, rgb[0], rgb[1], rgb[2], rgb[3]);
        ::kernel::iosSetDCViewPort(dc, 0, 0, getDrawScreenWidth(), getDrawScreenHeight());
        dc += 400;
    }
    // env+136: the host keeps the screen env at 0x40058450 (iosGsInitDC and iosSetClearColor read +136).
    *::kernel::ps2mem::ps2ptr<std::int32_t>(
        static_cast<std::uint32_t>(static_cast<std::uintptr_t>(cell::kernel::screenEnv) + 136)) = dcArray;
}

}  // namespace kernel

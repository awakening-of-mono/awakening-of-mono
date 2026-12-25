#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../window/window_class_struct.h"

namespace manager {

// Exact port of mouseClearStatus (PREVIEW MANAGER 0x402C42C8)
// UPGRADED: mods -- mouseClearStatus is hookable
inline void mouseClearStatus(uint8_t* mouse) {
    AOM_MOD_HOOK(mouseClearStatus, mouse);
    USBMouseState* const m = reinterpret_cast<USBMouseState*>(mouse);
    m->held[2] = 0;
    m->delta_x = 0.0f;
    m->held[1] = 0;
    m->held[0] = 0;
    m->released[2] = 0;
    m->released[1] = 0;
    m->released[0] = 0;
    m->pressed[2] = 0;
    m->pressed[1] = 0;
    m->pressed[0] = 0;
    m->doubleClicked[2] = 0;
    m->doubleClicked[1] = 0;
    m->doubleClicked[0] = 0;
    m->delta_wheel = 0.0f;
    m->delta_y = 0.0f;  // jr ra delay slot
}

// Exact port of mouseSetCursorPosition (PREVIEW MANAGER 0x402C42B0)
// UPGRADED: mods -- mouseSetCursorPosition is hookable
void mouseSetCursorPosition(float x, float y) {  // 0x402C42B0
    AOM_MOD_HOOK(mouseSetCursorPosition, x, y);
    float* cursorPos = &usbMouseState();
    cursorPos[1] = y;  // swc1 f13,4
    cursorPos[0] = x;  // swc1 f12,0
}

inline void mouseDispCursor() {
    mouseLastEventTime() =
        ::kernel::iosGetSecondFromTCount(static_cast<std::int64_t>(::kernel::platform::iosGetTCountExtension()));
}

// Exact port of usbMouseEventCallback (RETAIL MANAGER 0x402D1990)
// Name invented: not in the binary
// a0 is one USB mouse report: +0x08 buttons (bit 0 left, 1 right, 2 middle), +0x0C/+0x10/+0x14 the x, y
// and wheel counts as words. The record is the mouse state at sect13 + 0x68C8.
inline int32_t usbMouseEventCallback(const uint8_t* ev) {
    USBMouseState* const m =
        ::kernel::ps2mem::ps2ptr<USBMouseState>(static_cast<std::uint32_t>(cell::manager::usbMouseState));
    float* const stamp = &mouseLastEventTime();
    auto E = [ev](uint32_t off) { return *reinterpret_cast<const int32_t*>(ev + off); };

    *stamp = ::kernel::iosGetSecondFromTCount(
        static_cast<std::int64_t>(::kernel::platform::iosGetTCountExtension()));  // 402d19e0
    const float now = *stamp;

    m->delta_x += static_cast<float>(E(0x0C));
    m->delta_y += static_cast<float>(E(0x10));
    m->delta_wheel += static_cast<float>(E(0x14));

    const int32_t prev = m->prevButtons;
    const int32_t prevL = prev & 1, prevR = (prev & 2) != 0, prevM = (prev & 4) != 0;
    const int32_t cur = E(0x08);
    const int32_t curL = cur & 1, curR = (cur & 2) != 0, curM = (cur & 4) != 0;

    m->released[0] |= (prevL && !curL) ? 1 : 0;
    m->released[1] |= (prevR && !curR) ? 1 : 0;
    m->released[2] |= (prevM && !curM) ? 1 : 0;
    m->pressed[0] |= prevL ? 0 : curL;
    m->pressed[1] |= prevR ? 0 : curR;
    m->pressed[2] |= prevM ? 0 : curM;
    m->held[0] |= curL;
    m->held[1] |= curR;
    m->held[2] |= curM;

    // 402d1ae8..1bb8: a press within 0.25 s of the button's last click time is a double click.
    int32_t dbl = 0;
    if (!prevL && curL && now - m->lastLeftClickTime < 0.25f)
        dbl = 1;
    m->doubleClicked[0] |= dbl;
    dbl = 0;
    if (!prevR && curR && *stamp - m->lastRightClickTime < 0.25f)
        dbl = 1;
    m->doubleClicked[1] |= dbl;
    dbl = 0;
    if (!prevM && curM && *stamp - m->lastMiddleClickTime < 0.25f)
        dbl = 1;
    m->doubleClicked[2] |= dbl;

    if (m->doubleClicked[0] == 0 && m->pressed[0] != 0)
        m->lastLeftClickTime = *stamp;
    if (m->doubleClicked[1] == 0 && m->pressed[1] != 0)
        m->lastRightClickTime = *stamp;
    if (m->doubleClicked[2] == 0 && m->pressed[2] != 0)
        m->lastMiddleClickTime = *stamp;
    m->prevButtons = E(0x08);
    return 1;
}

// Exact port of mcReqSync (PREVIEW MANAGER 0x402C3B50):
// UPGRADED: mods -- mcReqSync is hookable
inline int32_t mcReqSync(const int32_t* requestPtr) {
    AOM_MOD_HOOK(mcReqSync, requestPtr);
    int32_t value = *requestPtr;
    return (value == 0) ? 1 : 0;
}

}  // namespace manager

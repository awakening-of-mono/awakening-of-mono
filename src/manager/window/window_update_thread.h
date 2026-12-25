#pragma once
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "window_class_struct.h"

extern "C" int32_t aomcc_ui_execCodeWord(const char* cell, uint32_t ps2CodeWord, int32_t a0, int32_t a1,
                                         int32_t a2);  // link_bridges.h

namespace manager {

void computeBoundingStructure(uint8_t* obj);  // 0x402CBF38

// Exact port of windowUpdateThread (PREVIEW MANAGER 0x402CD9A8)
// Name invented: not in the binary
// UPGRADED: mods -- windowUpdateThread is hookable
// The window object's sub-thread entry (windowCreate passes it to CreateWindowObj). It never
// returns: every path ends in isysSleepSubThread and loops.
inline void windowUpdateThread() {
    AOM_MOD_HOOK(windowUpdateThread);
    extern std::uint32_t& windowMouseStatus;  // 0x40313604 - mouse record pointer
    extern float& windowCursorX;              // 0x40313610 - cursor x
    extern float& windowCursorY;              // 0x40313614 - cursor y
    using ::kernel::ps2mem::ps2ptr;

    uint8_t* const win =
        GetWindowClass(ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));  // 4011d9dc / e4
    ::manager::WindowClass* const winObj = reinterpret_cast<::manager::WindowClass*>(win);

    for (;;) {
        if (winObj->closeRequest != 0) {                      // 4011da50
            windowCloseAfterChildren(win);                 // 4011da58
            ::kernel::isysSleepSubThread();
            continue;
        }
        uint64_t f = winObj->flags;
        if ((f & 1) == 0 && ((f >> 5) & 1) != 0 && ((f >> 8) & 1) == 0 && ((f >> 9) & 1) == 0) {  // 4011da68..ac
            if (((f >> 3) & 1) != 0) {                                                            // 4011dab4
                if (ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->doubleClicked[0] != 0 &&
                    static_cast<int32_t>(winObj->hasTitleBar) != 0 && (f & 0xC0) == 0x40) {  // 4011dad0..ec
                    const float* const r = &winObj->titleRect[0];
                    if (r[0] <= windowCursorX && r[1] <= windowCursorY && windowCursorX < r[0] + r[2] &&
                        windowCursorY < r[1] + r[3])
                        winObj->collapsed ^= 1;  // 4011db4c..54
                }
                if (ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->pressed[0] != 0) {  // 4011db60
                    const bool active = ((f >> 6) & 1) != 0 && winObj->collapsed == 0;  // 4011db68..80
                    // 4011db8c..deb8: eight edge rectangles, tested in this order, each test unrolled.
                    static const uint32_t kEdge[8] = {0x2D4, 0x2F4, 0x324, 0x344, 0x2E4, 0x304, 0x314, 0x334};
                    static const int32_t kMode[8] = {
                        ::manager::kWindowResizeTopLeft,    ::manager::kWindowResizeTopRight,
                        ::manager::kWindowResizeBottomLeft, ::manager::kWindowResizeBottomRight,
                        ::manager::kWindowResizeTop,        ::manager::kWindowResizeLeft,
                        ::manager::kWindowResizeRight,      ::manager::kWindowResizeBottom};
                    bool set = false;
                    for (int i = 0; active && i < 8; ++i) {
                        const float* const r = reinterpret_cast<const float*>(win + kEdge[i]);
                        if (r[0] <= windowCursorX && r[1] <= windowCursorY && windowCursorX < r[0] + r[2] &&
                            windowCursorY < r[1] + r[3]) {
                            winObj->flagWords[1] = kMode[i];  // 4011dfa8
                            set = true;
                            break;
                        }
                    }
                    if (!set && static_cast<int32_t>(winObj->hasTitleBar) != 0) {  // 4011dec0
                        const float* const rc = &winObj->closeButtonRect[0];
                        const float* const rt = &winObj->titleRect[0];
                        if (static_cast<int32_t>(winObj->hasCloseButton) != 0 && rc[0] <= windowCursorX &&
                            rc[1] <= windowCursorY && windowCursorX < rc[0] + rc[2] &&
                            windowCursorY < rc[1] + rc[3]) {  // 4011decc..30
                            if (win != nullptr)
                                winObj->closeRequest = 1;  // 4011df38/44
                        } else if (rt[0] <= windowCursorX && rt[1] <= windowCursorY && windowCursorX < rt[0] + rt[2] &&
                                   windowCursorY < rt[1] + rt[3]) {  // 4011df50..a0
                            winObj->flagWords[1] = ::manager::kWindowDragTitle;
                        }
                    }
                    f = winObj->flags;
                    if (((f >> 2) & 1) == 0)
                        winObj->raiseRequest = 1;  // 4011dfb0..c8
                }
                if (ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->pressed[2] != 0) {  // 4011dfcc..d4
                    const float* const r = &winObj->rect[0];
                    if (r[0] <= windowCursorX && r[1] <= windowCursorY && windowCursorX < r[0] + r[2] &&
                        windowCursorY < r[1] + r[3]) {  // 4011dfdc..2c
                        winObj->flagWords[1] = ::manager::kWindowDragBody;
                        f = winObj->flags;
                    }
                }
            }
            if (((f >> 2) & 1) != 0) {  // 4011e03c
                if (ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->held[2] != 0 &&
                    winObj->flagWords[1] == ::manager::kWindowDragBody) {  // 4011e058..8c
                    winObj->rect[0] += ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->delta_x;
                    winObj->rect[1] += ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->delta_y;
                }
                if (ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->held[0] != 0) {  // 4011e098
                    const float dx = ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->delta_x;
                    const float dy = ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->delta_y;
                    // Jump table 0x40319DE0, index win+0x1BC - 1 (4011e0a4..cc).
                    switch (winObj->flagWords[1]) {
                    case ::manager::kWindowDragTitle:
                        winObj->rect[0] += dx;
                        winObj->rect[1] += dy;
                        break;
                    case ::manager::kWindowResizeTop:
                        winObj->rect[1] += dy;
                        winObj->rect[3] -= dy;
                        break;
                    case ::manager::kWindowResizeLeft:
                        winObj->rect[0] += dx;
                        winObj->rect[2] -= dx;
                        break;
                    case ::manager::kWindowResizeRight:
                        winObj->rect[2] += dx;
                        break;
                    case ::manager::kWindowResizeBottom:
                        winObj->rect[3] += dy;
                        break;
                    case ::manager::kWindowResizeTopLeft:
                        winObj->rect[0] += dx;
                        winObj->rect[1] += dy;
                        winObj->rect[2] -= dx;
                        winObj->rect[3] -= dy;
                        break;
                    case ::manager::kWindowResizeTopRight:
                        winObj->rect[1] += dy;
                        winObj->rect[2] += dx;
                        winObj->rect[3] -= dy;
                        break;
                    case ::manager::kWindowResizeBottomLeft:
                        winObj->rect[0] += dx;
                        winObj->rect[2] -= dx;
                        winObj->rect[3] += dy;
                        break;
                    case ::manager::kWindowResizeBottomRight:
                        winObj->rect[2] += dx;
                        winObj->rect[3] += dy;
                        break;
                    default:
                        break;
                    }
                }
            }
            if (ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->released[2] != 0 &&
                winObj->flagWords[1] == ::manager::kWindowDragBody)
                winObj->flagWords[1] = ::manager::kWindowDragNone;  // 4011e2c0..d8
            if (ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->released[0] != 0 &&
                winObj->flagWords[1] != ::manager::kWindowDragNone) {  // 4011e2e0..f4
                winObj->flagWords[1] = ::manager::kWindowDragNone;     // 4011e310 (delay slot, both arms)
                if (winObj->rect[2] < 16.0f)
                    winObj->rect[2] = 16.0f;
                if (winObj->rect[3] < 16.0f)
                    winObj->rect[3] = 16.0f;
            }
            winObj->hitMask = 0;                           // 4011e2ec / e328
            winObj->wheelDelta = 0.0f;                     // 4011e334 (delay slot)
            computeBoundingStructure(win);              // 4011e330
            f = winObj->flags;
            if ((f & 0x84) == 0x84) {      // 4011e340
                windowSnapCursor(win);  // 4011e34c
                f = winObj->flags;
            }
            const float* const area = &winObj->clientRect[0];
            const float* const client = &winObj->clientRect[0];
            bool inClient = false;
            if (((f >> 2) & 1) != 0) {  // 4011e364
                winObj->hitMask = static_cast<int32_t>(windowGetCursorHitMask(win));  // 4011e36c/78
                winObj->cursorLocalX = windowCursorX - area[0];                       // 4011e380..8c
                winObj->cursorLocalY = windowCursorY - area[1];                       // 4011e390..9c
                winObj->wheelDelta =
                    ps2ptr<const ::manager::USBMouseState>(windowMouseStatus)->delta_wheel;  // 4011e3a0..a8
                inClient = client[0] <= windowCursorX && client[1] <= windowCursorY &&
                           windowCursorX < client[0] + client[2] &&
                           windowCursorY < client[1] + client[3];  // 4011e3ac..fc
            }
            if (inClient) {
                for (uint32_t c = winObj->controls; c != 0;) {  // 4011e400..570
                    ::manager::WindowControl* const ctl = ps2ptr<::manager::WindowControl>(c);
                    const float* const cr = &ctl->x;
                    float r[4];  // a zero width or height takes the window's (4011e434..58)
                    r[0] = area[0] + cr[0];
                    r[1] = area[1] + cr[1];
                    r[2] = (cr[2] == 0.0f) ? area[2] : cr[2];
                    r[3] = (cr[3] == 0.0f) ? area[3] : cr[3];
                    bool in;
                    if (win != nullptr) {  // 4011e47c
                        const float x = r[0] + winObj->scrollX;
                        const float y = r[1] + winObj->scrollY;
                        in = x <= windowCursorX && y <= windowCursorY && windowCursorX < x + r[2] &&
                             windowCursorY < y + r[3];
                    } else {
                        in = r[0] <= windowCursorX && r[1] <= windowCursorY && windowCursorX < r[0] + r[2] &&
                             windowCursorY < r[1] + r[3];
                    }
                    int32_t state;
                    if (in) {
                        // 4011e554: the delay-slot store is windowGetCursorHitMask's v0, not 2.
                        state = static_cast<int32_t>(windowGetCursorHitMask(win));
                    } else if ((ctl->hitFlags & 1) != 0) {
                        state = 2;
                    } else {
                        ctl->hitFlags = 0;  // 4011e568
                        c = ctl->next;
                        continue;
                    }
                    ctl->hitFlags = static_cast<uint32_t>(state);
                    const uint32_t cb = ctl->actionCallback;
                    if (cb != 0)
                        aomcc_ui_execCodeWord("control +0xC4", cb, static_cast<int32_t>(c), 0, 0);  // 4011e558
                    c = ctl->next;
                }
            } else {
                // 4011e580 (cursor outside the client rect) and 4011e5d0 (bit 2 clear): the same loop.
                for (uint32_t c = winObj->controls; c != 0;) {
                    ::manager::WindowControl* const ctl = ps2ptr<::manager::WindowControl>(c);
                    if ((ctl->hitFlags & 1) != 0) {
                        ctl->hitFlags = 2;
                        const uint32_t cb = ctl->actionCallback;
                        if (cb != 0)
                            aomcc_ui_execCodeWord("control +0xC4", cb, static_cast<int32_t>(c), 0, 0);  // 4011e5a8
                    } else {
                        ctl->hitFlags = 0;
                    }
                    c = ctl->next;
                }
            }
        }
        ::kernel::isysSleepSubThread();  // 4011e614
    }
}

}  // namespace manager

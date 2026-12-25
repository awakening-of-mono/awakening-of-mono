#pragma once
#include <cstdint>
#include "window_class_struct.h"
#include "window_system.h"

namespace manager {

// Forward declarations
void mouseSetCursorPosition(float x, float y);

// Exact port of windowSnapCursor (PREVIEW MANAGER 0x402CC7C8)
// Name invented: not in the binary
// UPGRADED: mods -- windowSnapCursor is hookable
inline void windowSnapCursor(uint8_t* win) {
    AOM_MOD_HOOK(windowSnapCursor, win);
    ::manager::WindowClass* const a0Obj = reinterpret_cast<::manager::WindowClass*>(win);
    WindowSystemState* global_cursor{};
    float sp_24_val{};
    uint32_t v1, v0_u32, a2_u32, v0_u32_2, v1_u32_2;
    float f0, f1, f2, f3, f4;
    float sp_16, sp_20, sp_24, sp_28;
    float sp_0, sp_4, sp_8, sp_12;

    v1 = 0;

    // Check flag bit at object+440
    uint64_t v0_64 = a0Obj->flags;
    v0_64 = (v0_64 << 23) >> 32;
    v0_u32 = static_cast<uint32_t>(v0_64) & 0x0001;

    if (v0_u32 == 0) {
        // Load floats from object
        f2 = a0Obj->clientRect[3];
        f0 = a0Obj->titleRect[3];

        global_cursor =
            ::kernel::ps2mem::ps2ptr<WindowSystemState>(static_cast<std::uint32_t>(cell::manager::windowState));

        f3 = a0Obj->clientRect[0];
        f0 = f0 + f2;

        sp_24_val = a0Obj->clientRect[2];
        f1 = a0Obj->titleRect[1];

        sp_24 = sp_24_val;
        sp_16 = f3;
        sp_20 = f1;
        sp_28 = f0;

        // Load current cursor X from global
        f3 = global_cursor->cursorX;

        // Copy stack values for aligned access
        sp_0 = sp_16;
        sp_4 = sp_20;
        sp_8 = sp_24;
        sp_12 = sp_28;

        // Compare and update cursor X
        f2 = sp_0;
        if (f3 <= f2) {
            f0 = sp_8;
            global_cursor->cursorX = f2;
            v1 = 1;
        } else {
            f0 = sp_8;
            f1 = 1.0f;  // 0x3f80
            f0 = f2 + f0;
            f0 = f0 - f1;

            if (!(f0 >= f3)) {
                global_cursor->cursorX = f0;
                v1 = 1;
            }
        }

        // Compare and update cursor Y
        f2 = sp_4;
        f3 = global_cursor->cursorY;

        if (f3 <= f2) {
            f0 = sp_12;
            global_cursor->cursorY = f2;
            v1 = 1;
        } else {
            f0 = sp_12;
            f1 = 1.0f;  // 0x3f80
            f0 = f2 + f0;
            f0 = f0 - f1;

            if (!(f0 >= f3)) {
                global_cursor->cursorY = f0;
                v1 = 1;
            }
        }
    }
    if (v1 == 0) {
        return;
    }

    // Update cursor: call mouseSetCursorPosition and store to record
    const WindowSystemState* const record_base =
        ::kernel::ps2mem::ps2ptr<const WindowSystemState>(static_cast<std::uint32_t>(cell::manager::windowState));

    float cursorX = record_base->cursorX;
    float cursorY = record_base->cursorY;
    mouseSetCursorPosition(cursorX, cursorY);

    // Store cursor position to record pointer
    f0 = record_base->cursorX;
    ::kernel::ps2mem::ps2ptr<USBMouseState>(static_cast<uint32_t>(  // 402da944 lw v0,4(a0)
                                                record_base->base_addr))
        ->cursor_x = f0;

    f0 = record_base->cursorY;
    ::kernel::ps2mem::ps2ptr<USBMouseState>(static_cast<uint32_t>(  // 402da94c lw v1,4(a0) re-reads the record pointer
                                                record_base->base_addr))
        ->cursor_y = f0;
}

}  // namespace manager

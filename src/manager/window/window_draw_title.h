#pragma once
#include <cstdint>
#include <cstring>
#include "window_class_struct.h"
#include "window_system.h"

// Exact port of windowDrawTitle (PREVIEW MANAGER 0x402C9ED8)
// Name invented: not in the binary
// UPGRADED: mods -- windowDrawTitle is hookable
inline void windowDrawTitle(uint8_t* arg_objRaw) {
    AOM_MOD_HOOK(windowDrawTitle, arg_objRaw);
    ::manager::WindowClass* const arg_obj = reinterpret_cast<::manager::WindowClass*>(arg_objRaw);
    using ::manager::getFontBoard;
    using ::manager::kColor;
    using ::manager::kPrintf;

    uint8_t stack[304];
    ::manager::WindowClass* s2 = arg_obj;

    const ::manager::WindowSystemState& ws = ::manager::g_windowState;

    // dsll 30 / dsra32: bit 2 of the 64-bit flags (the active window).
    uint64_t flags = s2->flags;
    uint32_t flag_bit = static_cast<uint32_t>((flags >> 2) & 1);

    float titleScale;  // Scale factor
    if (flag_bit != 0) {
        titleScale = 1.0f;
    } else {
        uint32_t index = static_cast<uint32_t>(ws.semiTransRate);
        uint32_t offset = index << 2;
        titleScale = *::kernel::ps2mem::ps2ptr<float>(
            static_cast<std::uint32_t>(cell::manager::windowPrintfModeScaleTable + offset));
    }

    // Check if rendering is enabled
    uint32_t render_enabled = s2->hasTitleBar;
    if (render_enabled == 0) {
        return;
    }

    // Get text pointer at obj+152
    uint8_t* captionBytes = reinterpret_cast<uint8_t*>(&s2->caption[0]);
    char* text = reinterpret_cast<char*>(captionBytes);

    // Check if string is non-empty
    size_t text_len = std::strlen(text);
    if (text_len == 0) {
        return;
    }

    int32_t r = ws.titleColorR;
    int32_t g = ws.titleColorG;
    int32_t b = ws.titleColorB;
    int32_t a = ws.titleColorA;

    // Convert to float and divide by 255.0
    float fr, fg, fb, fa;
    const float divisor = 255.0f;

    // R conversion with sign handling
    if (r < 0) {
        uint32_t ur = (static_cast<uint32_t>(r) >> 1) | (r & 1);
        fr = static_cast<float>(ur) * 2.0f;
    } else {
        fr = static_cast<float>(r);
    }
    fr = ::vu0::ps2_div(fr, divisor);

    // G conversion
    if (g < 0) {
        uint32_t ug = (static_cast<uint32_t>(g) >> 1) | (g & 1);
        fg = static_cast<float>(ug) * 2.0f;
    } else {
        fg = static_cast<float>(g);
    }
    fg = ::vu0::ps2_div(fg, divisor);

    // B conversion
    if (b < 0) {
        uint32_t ub = (static_cast<uint32_t>(b) >> 1) | (b & 1);
        fb = static_cast<float>(ub) * 2.0f;
    } else {
        fb = static_cast<float>(b);
    }
    fb = ::vu0::ps2_div(fb, divisor);

    // A conversion
    if (a < 0) {
        uint32_t ua = (static_cast<uint32_t>(a) >> 1) | (a & 1);
        fa = static_cast<float>(ua) * 2.0f;
    } else {
        fa = static_cast<float>(a);
    }

    // Scale alpha by f20 and factor 0.0078125 (1/128)
    const float alpha_scale = 0.0078125f;
    fa = fa * alpha_scale * titleScale;

    // Set color - 0x4011a064: a0=1, then jal with f12-f15 set to r,g,b,a
    kColor(fr, fg, fb, fa, 1);

    // Format string with iosSPrintf
    char* fmt = ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::manager::windowFmtStr));
    ::kernel::iosSPrintf(reinterpret_cast<char*>(stack), fmt, text);

    // Determine Y position based on flags
    // Only the two button arms subtract +0x284; the plain arm's beql lands past the sub.s.
    float y_pos;
    uint32_t flag238 = s2->hasMinimizeButton;
    if (flag238 != 0) {
        y_pos = s2->minimizeButtonRect[0] - s2->titleRect[0];
    } else if (s2->hasCloseButton != 0) {
        y_pos = s2->closeButtonRect[0] - s2->titleRect[0];
    } else {
        y_pos = s2->titleRect[2];
    }

    // Convert Y to line number (divide by 14 and double)
    int32_t y_int = static_cast<int32_t>(y_pos);
    int32_t line_num = y_int / 14;
    line_num = line_num * 2;

    // Null-terminate the string at the line position
    uint8_t* term_pos = stack + line_num;
    uint8_t saved_byte = *term_pos;
    *term_pos = 0;

    // Get font board - 0x4011a0d8: jal 0x40215978, returns int32_t* in v0
    int32_t* s0_font = getFontBoard();

    // Save and clear first word
    int32_t s1_saved = s0_font[0];
    s0_font[0] = 0;

    // a0 = (int)+0x264, a1 = (int)+0x288.
    const int32_t x_int = static_cast<int32_t>(s2->clientRect[0]);
    const int32_t y_int2 = static_cast<int32_t>(s2->titleRect[1]);

    kPrintf(x_int, y_int2, reinterpret_cast<char*>(stack));

    // Restore saved word
    s0_font[0] = s1_saved;
}
